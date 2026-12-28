#include "settings.h"
#include "ui_spectrum.h"
#include <Preferences.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "spectrum_model.h"
#include "spectrum_sigs.h"
#include "strip_canvas.h"
#if defined(ESP32)
#include <esp_heap_caps.h>
#include <esp32-hal-psram.h>
#endif
using namespace SpectrumModel;
namespace Sig = SpectrumSigs;
using SK = SpectrumSigs::Kind;

// ---- colours ----
constexpr uint16_t WH = rgb(255, 255, 255), BLK = 0, CY = rgb(0, 255, 255), PK = rgb(255, 113, 206), VP = rgb(255, 45, 123), VY = rgb(255, 250, 148),
                   GR = rgb(0, 255, 0), AM = rgb(255, 166, 0), RD = rgb(255, 0, 0), SH = rgb(130, 130, 140), DK = rgb(38, 34, 50), PU = rgb(173, 130, 255),
                   VB = rgb(0, 206, 255), TB = rgb(8, 0, 24);
constexpr uint16_t U_BG = rgb(8, 6, 8), U_S1 = rgb(24, 12, 14), U_S2 = rgb(45, 20, 24), U_LN = rgb(92, 34, 42), U_MU = rgb(172, 146, 150),
                   U_TX = rgb(250, 242, 243), U_ID = rgb(140, 60, 70), U_OK = rgb(98, 222, 130), U_NO = rgb(255, 180, 60);
static const uint16_t KC[] = { rgb(255, 84, 84), rgb(255, 180, 60), rgb(255, 122, 190), rgb(72, 214, 232), rgb(112, 160, 255), rgb(98, 222, 130) };   // by Sig::Kind
static const uint16_t ICON[][9] = {
    { 0x3FC, 0x7FE, 0x4F2, 0x4F2, 0x79E, 0x3FC, 0x168, 0x168, 0x000 }, { 0x000, 0x7F8, 0xFFD, 0xE1F, 0xCCF, 0xE1F, 0xFFD, 0x7F8, 0x180 },
    { 0xFFF, 0x809, 0xBE9, 0xBEB, 0xBE9, 0xBEB, 0x809, 0xFFF, 0x606 }, { 0x0F0, 0x3FC, 0x606, 0xCF3, 0x1F8, 0x30C, 0x060, 0x0F0, 0x060 },
    { 0x060, 0x070, 0x378, 0x1F8, 0x0E0, 0x1F8, 0x378, 0x070, 0x060 }, { 0x0F0, 0x1F8, 0x3FC, 0x3FC, 0x1F8, 0x0F0, 0x0F0, 0x000, 0x0F0 },
};
// ramp(): five stops, p 0..1
static uint16_t ramp(const uint16_t* st, int n, float f) {
    if (f <= 0) return st[0];
    if (f >= .999f) return st[n - 1];
    f *= n - 1; const int k = (int)f; return mixc(st[k], st[k + 1], (int)((f - k) * 32));
}
template <class T> static T clampv(T v, T a, T b) { return v < a ? a : v > b ? b : v; }

// ---- what the reader has set ----
enum { SCAN, SWEEP, PAGES };
static struct {
    float   lo = 2402, span = 80, mark = -1;   // MHz; mark < 0: none
    uint8_t page = SCAN, tab = 0;
    bool    hold = false, sheet = false;
    int8_t  press = -1;                        // the key under the finger
    uint16_t pick = 0; uint32_t pickAt = 0;    // the scanner's own choice
} V;
static float bx(float mhz, int w) { return (mhz - V.lo) / V.span * w; }
static bool  seen(float mhz, float half = 0) { return mhz + half > V.lo && mhz - half < V.lo + V.span; }
static void  pan(float d) { V.lo = clampv(V.lo + d, 2402.f, 2482 - V.span); }
static void  zoom(int d, float at = -1) {      // round the marker, or `at`
    const float c = V.mark >= 0 ? V.mark : at >= 0 ? at : V.lo + V.span / 2;
    V.span = clampv(d > 0 ? V.span / 2 : V.span * 2, 10.f, 80.f);
    V.lo = clampv(c - V.span / 2, 2402.f, 2482 - V.span);
}

// ---- histories ----
constexpr int HC = 256, RC = 128;              // a row of the past; a wave
static Strip    S;
static uint8_t* s_hist = nullptr;              // HC cells of 4 bits a row, a ring of s_histN rows
static int      s_histN = 0, s_histHead = 0, s_histHave = 0;
static uint8_t* s_ridge = nullptr;             // RC levels a wave
static int      s_ridgeN = 0, s_ridgeHead = 0, s_ridgeHave = 0;
struct Place { uint8_t magic, n; uint16_t key[Sig::MAX * 2]; uint8_t base[RC]; };
struct Say { char a[40], b[48]; uint16_t c; };
constexpr int NAMED = 24;
struct Named { uint16_t key; uint8_t name; uint8_t pad; };
// Everything SPECTRUM keeps is on the heap: these screens are a boot of their
// own, and a running board has nothing to spare for them.
#if defined(TAB5) || !defined(ESP32)
constexpr int COLS = 800;                      // the widest this is drawn: the Tab5 is 640 across, the emulator goes to 800
#else
constexpr int COLS = 480;
#endif
struct Work {
    uint16_t sm[BINS];                         // the level, smoothed, 8.8
    uint8_t  smv[BINS], top[BINS], usual[RC];
    uint8_t  a[COLS], b[COLS], c[COLS];
    int16_t  y[COLS], y2[COLS];           // (all the above: worked out once a frame)
    Named    name[NAMED];
    uint16_t lut[64];
    Place    place;
    Say      say;
};
static Work* K = nullptr;
static uint32_t s_n = 0, s_now = 0;
static float    s_t = 0;

static const uint8_t* histRow(int ago) { return s_hist + (size_t)HC / 2 * ((s_histHead + ago) % s_histN); }
static inline int cell(const uint8_t* row, int c) { return c & 1 ? row[c >> 1] & 15 : row[c >> 1] >> 4; }   // 0..15, seven half-dB each
static const uint8_t* ridgeRow(int ago) { return s_ridge + (size_t)RC * ((s_ridgeHead + ago) % s_ridgeN); }

// ---- the names people gave ----
static const char* const NAMES[] = { "MY ROUTER", "NEIGHBOR", "MY GADGET", "WATCH THIS", "WORK STUFF", "NO IDEA" };
static const char NVS_NS[] = "sqspec";
static int nameOf(uint16_t key) { for (auto& n : K->name) if (n.key == key) return n.name; return -1; }
static void nameIt(uint16_t key, int name) {
    int at = -1;
    for (int i = 0; i < NAMED && at < 0; i++) if (K->name[i].key == key) at = i;
    for (int i = 0; i < NAMED && at < 0; i++) if (!K->name[i].key) at = i;
    if (at < 0) { memmove(K->name, K->name + 1, sizeof K->name - sizeof *K->name); at = NAMED - 1; }   // full: the oldest goes
    K->name[at].key = key; K->name[at].name = (uint8_t)name;
    Preferences p; if (p.begin(NVS_NS, false)) { p.putBytes("names", K->name, sizeof K->name); p.end(); }
}

static void sweepRow(uint32_t now);
static void placeLoad();
static void pagesBegin();
static void pagesEnd();
static bool pagesReady();
static uint8_t s_lutLook;
static void* grab(size_t n) {
    void* p = nullptr;
#if defined(ESP32)
    if (psramFound()) p = heap_caps_malloc(n, MALLOC_CAP_SPIRAM);
#endif
    if (!p) p = malloc(n);
    if (p) memset(p, 0, n);
    return p;
}
void uiSpectrumEnd() {
    S.end(); free(s_hist); free(s_ridge); free(K); s_hist = s_ridge = nullptr; K = nullptr; pagesEnd();
}
bool uiSpectrumInit(TFT_eSPI* panel, int w, int h) {
    uiSpectrumEnd();
#if defined(ESP32)
    const bool roomy = psramFound();
#else
    const bool roomy = true;
#endif
    s_histN = roomy ? 192 : 96; s_ridgeN = 2;
    s_histHead = s_histHave = s_ridgeHead = s_ridgeHave = 0; s_n = 0;
    // The strip first: it is the one big piece.
    // Tall strips where there is room: the picture is painted once for each.
    if (!(w >= 640 && S.begin(panel, w, h, 40)) && !S.begin(panel, w, h, roomy && w < 480 ? 32 : 20)) return false;
    K = (Work*)malloc(sizeof(Work));
    s_hist = (uint8_t*)grab((size_t)HC / 2 * s_histN);
    s_ridge = (uint8_t*)grab((size_t)RC * s_ridgeN);
    pagesBegin();
    if (!K || !s_hist || !s_ridge || !pagesReady()) { uiSpectrumEnd(); return false; }
    memset(K, 0, sizeof *K); s_lutLook = 255;
    memset(K->name, 0, sizeof K->name);
    placeLoad();
    Preferences p;
    if (p.begin(NVS_NS, true)) {
        p.getBytes("names", K->name, sizeof K->name);
        V.page = SCAN;                              // always opens on the heatmap
        p.end();
    }
    return true;
}
static void keep(const char* k, uint8_t v) { Preferences p; if (p.begin(NVS_NS, false)) { p.putUChar(k, v); p.end(); } }

void uiSpectrumPushRow(uint32_t now) {
    s_now = now;
    if (!K || V.hold) return;
    s_n++; s_t = now / 1000.f;
    const uint8_t* lv = level(); const uint8_t* pk = peak();
    for (int b = 0; b < BINS; b++) {
        K->sm[b] = (uint16_t)(K->sm[b] + ((int)(pk[b] << 8) - (int)K->sm[b]) * 7 / 32);
        const int v = K->sm[b] >> 8; K->smv[b] = (uint8_t)(v > 100 ? 100 : v);
        if (K->smv[b] >= K->top[b]) K->top[b] = K->smv[b]; else if (!(s_n & 15) && K->top[b]) K->top[b]--;
    }
    s_histHead = (s_histHead + s_histN - 1) % s_histN; if (s_histHave < s_histN) s_histHave++;
    uint8_t* row = s_hist + (size_t)HC / 2 * s_histHead;
    for (int c = 0; c < HC; c += 2) {
        auto q = [&](int i) { int v = lv[2 * i] > lv[2 * i + 1] ? lv[2 * i] : lv[2 * i + 1]; v /= 7; return v > 15 ? 15 : v; };
        row[c >> 1] = (uint8_t)(q(c) << 4 | q(c + 1));
    }
    if (s_n % 3 == 0) {
        s_ridgeHead = (s_ridgeHead + s_ridgeN - 1) % s_ridgeN; if (s_ridgeHave < s_ridgeN) s_ridgeHave++;
        uint8_t* q = s_ridge + (size_t)RC * s_ridgeHead;
        for (int i = 0; i < RC; i++) {
            int sum = 0, n = 0;
            for (int b = i * 4 - 4; b <= i * 4 + 7; b++) if (b >= 0 && b < BINS) { sum += K->smv[b]; n++; }
            q[i] = (uint8_t)(sum / n);
            // What this stretch usually does: learned fast at first, then over minutes.
            if (s_n < 240) K->usual[i] = (uint8_t)(K->usual[i] + ((int)q[i] - K->usual[i]) / (s_n < 60 ? 2 : 6));
            else if (s_n % 48 == 0 && K->usual[i] != q[i]) K->usual[i] = (uint8_t)(K->usual[i] + (q[i] > K->usual[i] ? 1 : -1));
        }
    }
    sweepRow(now);
}

// ---- the band under each column ----
// The strongest slice under a column, or between two slices when zoomed in.
static void columns(const uint8_t* v, int n, uint8_t* out, int w) {
    const float per = (float)n / 80, step = V.span / w * per; float p = (V.lo - 2402) * per;
    for (int x = 0; x < w; x++, p += step) {
        if (step < .9f) {
            const int i = clampv((int)p, 0, n - 1), j = i + 1 < n ? i + 1 : i;
            out[x] = (uint8_t)(v[i] + (int)((v[j] - v[i]) * (p - i)));
        } else {
            const int a = clampv((int)p, 0, n - 1); int e = (int)(p + step); if (e <= a) e = a + 1; if (e > n) e = n;
            uint8_t m = 0; for (int b = a; b < e; b++) if (v[b] > m) m = v[b];
            out[x] = m;
        }
    }
}
static void soften(uint8_t* v, uint8_t* tmp, int n, int r) {
    int s = 0; for (int i = -r; i <= r; i++) s += v[clampv(i, 0, n - 1)];
    for (int i = 0; i < n; i++) { tmp[i] = (uint8_t)(s / (2 * r + 1)); s += v[i + r + 1 < n ? i + r + 1 : n - 1] - v[i - r > 0 ? i - r : 0]; }
    memcpy(v, tmp, n);
}

// ---- the keys along the bottom ----
static int zOf(int w) { return w >= 480 ? 2 : 1; }
static int barH() { return S.W >= 480 ? 42 : 30; }
static uint16_t s_acc = CY;                    // the page's own colour this frame
struct Key { int16_t x, e; };
static void barKeys(Key* k) {
    static const uint8_t wt[] = { 100, 100, 100, 130, 98, 98 };
    const int z = zOf(S.W), m = z == 2 ? 8 : 5, gp = 3 * z, room = S.W - 2 * m - 4 * gp;
    int sum = 0, x = m * 626;
    for (uint8_t w : wt) sum += w;
    for (int i = 0; i < 6; i++) { const int w = room * wt[i] * 626 / sum; k[i].x = (int16_t)((x + 313) / 626); k[i].e = (int16_t)((x + w + 313) / 626); x += w + (i == 4 ? 0 : gp * 626); }
}
static void bar() {
    static const uint16_t GLY[][7] = {
        { 0x030, 0x060, 0x0C0, 0x1FF, 0x0C0, 0x060, 0x030 }, { 0 }, { 0x010, 0x038, 0x07C, 0x0FE, 0x0F6, 0x0EE, 0x07C },
        { 0x07C, 0x082, 0x139, 0x129, 0x139, 0x082, 0x07C }, { 0x1F0, 0x108, 0x144, 0x102, 0x084, 0x048, 0x030 }, { 0x038, 0x07C, 0x06C, 0x07C, 0x038, 0x010, 0x010 }, { 0x01E, 0x01C, 0x010, 0x038, 0x07C, 0x0FE, 0x1FF } };
    static const char* const TOOL[] = { "NAME", "LOG" };
    const int W = S.W, z = zOf(W), bh = barH(), y1 = S.H - bh, pg = V.page, r = (pg == SCAN ? 6 : 4) * z;
    if (S.off(y1, bh)) return;
    const uint16_t base = U_BG, face = U_S2;
    const bool on = V.sheet;
    S.r(0, y1, W, bh, base);
    const int Y = y1 + 2, h = bh - (z == 2 ? 4 : 5), kh = h - z;
    Key k[6]; barKeys(k);
    auto key = [&](int x, int e, bool dn, uint16_t c0, bool lit, bool pink) {
        const int yy = Y + (dn ? z : 0), w = e - x;
        if (!dn) S.rr(x, Y + z, w, h, r, mixc(base, BLK, 16));
        if (lit) S.rr(x - z, yy - z, w + 2 * z, h + z, r + z, mixc(base, s_acc, 11));
        S.rr(x, yy, w, kh, r, dn ? mixc(c0, WH, 7) : c0);
        for (int j = 0; j < h / 2; j++) { const int a = (int)ceilf(Strip::inset(j, kh, r)); S.a(x + a, yy + j, w - 2 * a, 1, WH, 3 - j * 6 / h); }
        return yy;
    };
    for (int i = 0; i < 4; i++) {
        const bool tool = i == 3, dn = V.press == i;
        const int yy = key(k[i].x, k[i].e, dn, tool ? (on ? s_acc : mixc(face, s_acc, 10)) : face, tool && on, i == 0 || i == 2);
        const uint16_t tx = dn ? (tool && on ? BLK : WH) : tool ? (on ? rgb(14, 10, 24) : mixc(s_acc, WH, 11)) : mixc(U_MU, U_TX, 19);
        const int cx = (k[i].x + k[i].e) / 2, tot = 17 * z - (z == 2 ? z : 0), yt = yy + (kh - tot) / 2, gx = cx - 9 * z / 2;
        if (i == 1) for (int q = 0; q < 4; q++) {                   // MODE: a square a page, the lit one is this one
            const int X = gx + (q % 2) * 5 * z, yq = yt + (q >> 1) * 4 * z;
            S.r(X, yq, 4 * z, 3 * z, q >= PAGES ? base : q == pg ? s_acc : mixc(base, tx, 14));
            if (q < PAGES && q != pg) S.r(X + z, yq + z, 2 * z, z, base);
        } else S.bits(GLY[tool ? 4 + pg : i], 7, 9, gx, yt, z, tx);
        S.tc(i == 0 ? "BACK" : i == 1 ? "MODE" : i == 2 ? "LOOK" : TOOL[pg], cx, yt + (z == 2 ? 8 : 9) * z, z, tx);
    }
    const int a = k[4].x, e = k[5].e, mid = (a + e) / 2, yy = key(a, e, false, face, false, false);
    if (V.press >= 4) { const bool L = V.press == 4; const int X = L ? a + z : mid, w = (L ? mid : e - z) - X, R = r > z ? r - z : 1; const uint16_t c = mixc(face, WH, 7); S.rr(X, yy + z, w, h - 3 * z, R, c); S.r(L ? mid - R : mid, yy + z, R, h - 3 * z, c); }
    char t[6]; snprintf(t, sizeof t, "%dx", (int)(80 / V.span + .5f));
    const int w = Strip::tw(t, z), cy = yy + kh / 2;
    S.rr(mid - w / 2 - 3 * z, cy - 6 * z, w + 5 * z, 12 * z, 6 * z, mixc(base, BLK, 11));
    S.tc(t, mid, cy - 4 * z, z, V.span < 80 ? s_acc : U_MU);
    const int s = (mid - w / 2 - 3 * z - a) / 2, q = s - 2 * z < 4 * z ? s - 2 * z : 4 * z;
    S.r(a + s - q, cy - z, 2 * q, 2 * z, V.span >= 80 ? U_LN : U_TX);
    const uint16_t pc = V.span <= 10 ? U_LN : U_TX; S.r(e - s - q, cy - z, 2 * q, 2 * z, pc); S.r(e - s - z, cy - q, 2 * z, 2 * q, pc);
}

// Channel numbers under a picture, or MHz once zoomed right in.
static void axis(int y, int z) {
    if (S.off(y, 8 * z)) return;
    char n[6];
    if (V.span <= 20) {
        const int st = V.span > 10 ? 4 : 2;
        for (int m = ((int)V.lo / st + 1) * st; m < V.lo + V.span; m += st) { snprintf(n, sizeof n, "%d", m); const int x = (int)bx(m, S.W); if (x > 12 * z && x < S.W - 12 * z) S.tc(n, x, y, z, CY); }
        return;
    }
    const int every = S.W / 16 >= 14 * z || V.span < 80 ? 1 : 5;
    for (int c = 1; c <= 13; c += every) if (seen(2407 + 5 * c)) { snprintf(n, sizeof n, "%d", c); S.tc(n, (int)bx(2407 + 5 * c, S.W), y, z, c % 5 == 1 && c < 12 ? CY : rgb(185, 103, 255)); }
}

static void markAt(int x);
#include "ui_spectrum_scan.h"
#include "ui_spectrum_sweep.h"
static void pagesBegin() {
    N = (ScanState*)calloc(1, sizeof *N); W3 = (SweepState*)calloc(1, sizeof *W3);
    if (W3) W3->tab = -1;
}
static bool pagesReady() { return N && W3; }
static void pagesEnd() { free(N); free(W3); N = nullptr; W3 = nullptr; }

// ---- LOOK: every colour through one ramp, by how bright it is ----
// The three of the device's COLORS setting, as HUMAN SENSING shows them (H_* in
// ui_sensing_cyd.cpp, then Serious::look()). A table each, always getting
// brighter (or, in daylight, darker): this page is full of gradients, and
// look()'s own steps would cut them in half.
static const uint8_t AT[] = { 0, 3, 7, 14, 22, 30, 37, 42, 44, 49, 58, 63 };
static const uint16_t LOOKS[3][sizeof AT] = {   // ground, panel, key, line, edge, red, label, headline x2, glow, text x2
    { rgb(0, 0, 0), rgb(36, 0, 0), rgb(73, 0, 0), rgb(109, 0, 0), rgb(182, 0, 0), rgb(255, 0, 0), rgb(219, 73, 85), rgb(255, 36, 0), rgb(255, 36, 0), rgb(255, 109, 85), WH, WH },                      // UBERGUIDOZ
    { rgb(0, 0, 0), rgb(8, 0, 0), rgb(16, 0, 0), rgb(32, 0, 0), rgb(64, 0, 0), rgb(112, 0, 0), rgb(144, 0, 0), rgb(192, 0, 0), rgb(192, 0, 0), rgb(208, 0, 0), rgb(255, 0, 0), rgb(255, 0, 0) },            // NIGHT RED
    { WH, rgb(255, 238, 238), rgb(255, 220, 220), rgb(255, 200, 200), rgb(246, 160, 160), rgb(224, 108, 108), rgb(176, 62, 68), rgb(159, 22, 0), rgb(159, 22, 0), rgb(130, 24, 14), BLK, BLK } };              // DAYLIGHT
static void dress() {
    const uint8_t look = Settings::seriousLook();
    if (s_lutLook != look) {
        const uint16_t* c = LOOKS[look % 3];
        for (int i = 0, k = 0; i < 64; i++) {
            while (i > AT[k + 1]) k++;
            K->lut[i] = mixc(c[k], c[k + 1], (i - AT[k]) * 32 / (AT[k + 1] - AT[k]));
        }
        s_lutLook = look;
    }
    for (int y = S.y0; y < S.y1; y++) {
        uint16_t* q = S.p + (y - S.y0) * S.W;
        for (int x = 0; x < S.W; x++) {
            const uint16_t c = wireOrder(q[x]); const int r = c >> 11, g = c >> 5 & 63, b = c & 31;
            int v = (r * 77 * 2 + g * 140 + b * 60 * 2) >> 8;
            int m = r * 2 > g ? r * 2 : g; if (b * 2 > m) m = b * 2;
            m = m * 5 / 8; if (m > v) v = m;
            if (v > 63) v = 63;
            q[x] = wireOrder(K->lut[v]);
        }
    }
}
void uiSpectrumDraw(SpectrumOut out, uint32_t now) {
    if (!K) return;
    s_now = now;
    static void (*const PREP[])() = { scanPrep, sweepPrep }; static void (*const PAINT[])() = { scanPaint, sweepPaint };
    PREP[V.page]();
    for (int y = 0; y < S.H; y += S.rows) {
        S.at(y);
        PAINT[V.page]();
        bar();
        dress();
        out(y, S.W, S.y1 - S.y0, S.p);
    }
}

// ---- hands ----
static void tool() {
    if (V.page == SCAN) V.sheet = !V.sheet && scanHas();
    else sweepLog();
}
static float about() { return V.page == SWEEP && W3->live ? W3->mhz : -1; }
static bool act(int k) {
    switch (k) {
        case 0: return true;
        case 1: V.page = (uint8_t)((V.page + 1) % PAGES); V.sheet = false; keep("page", V.page); break;
        case 2: Settings::stepSeriousLook(); break;      // the same three as Settings > SCREEN > COLORS
        case 3: tool(); break;
        case 4: if (V.span < 80) zoom(-1, about()); break;
        case 5: if (V.span > 10) zoom(1, about()); break;
    }
    return false;
}
static void markAt(int x) {
    const float m = V.lo + (float)x / S.W * V.span;
    V.mark = V.mark >= 0 && fabsf(m - V.mark) < V.span * .03f ? -1 : m;      // the same spot again takes it off
}
static int barKeyAt(int x) {
    Key k[6]; barKeys(k); int best = 0, d = 9999;
    for (int i = 0; i < 6; i++) { const int q = x < k[i].x ? k[i].x - x : x >= k[i].e ? x - k[i].e + 1 : 0; if (q < d) { d = q; best = i; } }
    return best;
}
bool uiSpectrumTouch(bool down, int x, int y, uint32_t now) {
    static bool was = false, moved, used; static int x0, y0, lx, ly; static uint32_t t0; static float lo0;
    if (down && !was) {
        x0 = lx = x; y0 = ly = y; t0 = now; moved = used = false; lo0 = V.lo;
        V.press = y >= S.H - barH() ? (int8_t)barKeyAt(x) : -1;
        was = true;
        return false;
    }
    if (down) {
        lx = x; ly = y;
        if (V.press >= 0) return false;
        const int slop = S.W >= 480 ? 12 : 8;
        if (abs(x - x0) > slop) moved = true;
        if (moved && !V.sheet) {
            if (V.span < 80) { V.lo = lo0; pan((float)(x0 - x) / S.W * V.span); }
        } else if (!used && now - t0 > 550) { V.hold = !V.hold; used = true; }
        return false;
    }
    if (!was) return false;
    was = false;
    const int k = V.press; V.press = -1;
    if (k >= 0) return ly >= S.H - barH() - 20 && barKeyAt(lx) == k ? act(k) : false;
    if (moved || used) return false;
    if (V.page == SCAN) scanTap(x0, y0);
    else sweepTap(x0, y0);
    return false;
}
void uiSpectrumKey(char k) {
    switch (k) {
        case 'm': act(1); break;
        case 'l': act(2); break;
        case 't': act(3); break;
        case '-': act(4); break;
        case '+': act(5); break;
        case '[': pan(-V.span / 4); break;
        case ']': pan(V.span / 4); break;
        case '0': case '1': case '2': if (V.page == SWEEP) W3->tab = k - '0'; else V.tab = (uint8_t)(k - '0'); break;
    }
}
