// UberWatch -- the words an update over WiFi goes by (include/uw_ota_fmt.h).
//
// What this guards: everything here comes off a network that may not be ours. A
// note that is cut short, oversized or made up must read as no note at all, a file
// name must not leave its folder, and an older version must never look newer.
#include "test_util.h"
#include "uw_ota_fmt.h"
#include <string>
using namespace UwOtaFmt;

static std::string note(const char* v = "v1.56.48-Uber", const char* f = "uberwatch-cyd32c-v1.56.48-Uber.bin", const char* s = "1519241",
                        const std::string& sig = "3045022100eb5aedd34d234aff42084ee0d55e") {
    return std::string("{\n \"version\": \"") + v + "\",\n \"file\": \"" + f + "\",\n \"size\": \"" + s + "\",\n \"sig\": \"" + sig + "\"\n}";
}
int main() {
    Note n;
    suite("A good note");
    ck("reads", parseNote(note().c_str(), n));
    ck("version", !strcmp(n.version, "v1.56.48-Uber"));
    ck("size", n.size == 1519241);
    ck("signature", n.sigLen == 19 && n.sig[0] == 0x30 && n.sig[18] == 0x5e);
    suite("Anything else is no note");
    ck("nothing", !parseNote("", n));
    ck("a web page", !parseNote("<html><a href=\"version\">\"sig\"</a>", n));
    const std::string g = note();
    bool any = false;
    for (size_t i = 0; i + 2 < g.size(); i++) any |= parseNote(g.substr(0, i).c_str(), n);
    ck("cut short anywhere", !any);
    ck("a path", !parseNote(note("v1", "../x.bin").c_str(), n) && !parseNote(note("v1", "a/b").c_str(), n) && !parseNote(note("v1", "https:x").c_str(), n));
    ck("an address with more on it", !parseNote(note("v1", "x.bin?y").c_str(), n) && !parseNote(note("v1", "x bin").c_str(), n));
    ck("a size that is not one", !parseNote(note("v1", "x.bin", "-5").c_str(), n) && !parseNote(note("v1", "x.bin", "0").c_str(), n) && !parseNote(note("v1", "x.bin", "99999999999").c_str(), n));
    ck("a signature too long", !parseNote(note("v1", "x.bin", "5", std::string(400, 'a')).c_str(), n));
    ck("161 letters of it", !parseNote(note("v1", "x.bin", "5", std::string(161, 'a')).c_str(), n));
    ck("odd, or not hex", !parseNote(note("v1", "x.bin", "5", std::string(21, 'a')).c_str(), n) && !parseNote(note("v1", "x.bin", "5", "zz45022100eb5aedd34d").c_str(), n));
    ck("a version too long", !parseNote(note(std::string(60, '1').c_str()).c_str(), n));
    ck("escapes", !parseNote(note("v1\\u0041").c_str(), n));
    ck("the longest signature fits", parseNote(note("v1", "x.bin", "5", std::string(160, 'a')).c_str(), n) && n.sigLen == 80);
    suite("Addresses");
    char h[20], p[20];
    ck("host and path", split("https://a.com/b/c", h, sizeof h, p, sizeof p) && !strcmp(h, "a.com") && !strcmp(p, "/b/c"));
    ck("no path", split("https://a.com", h, sizeof h, p, sizeof p) && !strcmp(p, "/"));
    ck("never plain http", !split("http://a.com/b", h, sizeof h, p, sizeof p));
    ck("too long for its place", !split("https://aaaaaaaaaaaaaaaaaaaaaaa.com/", h, sizeof h, p, sizeof p) && !split("https://a.com/bbbbbbbbbbbbbbbbbbbbbbbb", h, sizeof h, p, sizeof p));
    ck("no port, no user", !split("https://a.com:1/b", h, sizeof h, p, sizeof p) && !split("https://x@a.com/b", h, sizeof h, p, sizeof p));
    suite("Newer");
    ck("by the last number", newer("v1.56.48-Uber", "v1.56.47-Uber"));
    ck("as a number, not letters", newer("v1.56.100-Uber", "v1.56.99-Uber") && !newer("v1.56.9-Uber", "v1.56.10-Uber"));
    ck("the same is not", !newer("v1.56.48-Uber", "v1.56.48-Uber"));
    ck("nor is older", !newer("v1.55.99-Uber", "v1.56.0-Uber"));
    ck("nonsense is not", !newer("", "v1.0.0") && !newer("v2", "v1.0.0") && !newer("vx.y.z", "v1.0.0") && !newer("v9999999.0.0", "v1.0.0"));
    return report();
}
