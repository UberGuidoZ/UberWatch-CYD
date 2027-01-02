// The log viewer: reads the daily files the board writes to its microSD card.
// Everything happens in this page. logs.html's Content-Security-Policy lets it
// connect to nothing, so a file cannot leave the computer.
//
// A row (src/sd_row.cpp) is: time, type, signal, address, channel, maker, name,
// and on a board with GPS latitude, longitude and accuracy. The time is UTC, or
// milliseconds since power-on when the clock was not set. Channel 0 is Bluetooth.
// A row is written when a device turns up and each time it comes back.

const KINDS = {          // the board's own words (src/plain_words.cpp), and which button each is under
  FLOCK: ['Flock camera', 'police'], AXON: ['Police body camera', 'police'], ALPR: ['Plate reader', 'police'], RAVEN: ['Gunshot sensor', 'police'],
  CAMERA: ['Security camera', 'eyes'], RING: ['Ring camera', 'eyes'], META: ['Smart glasses', 'eyes'], LISTENER: ['Smart speaker', 'eyes'],
  AIRTAG: ['AirTag', 'tags'], SAMSUNG_TAG: ['Samsung tag', 'tags'], GOOGLE_TAG: ['Google tracker', 'tags'], TILE: ['Tile tracker', 'tags'],
  PHONE: ['Phone or earbuds', 'phones'],
  SKIMMER: ['Card skimmer', 'bad'], DEAUTH: ['WiFi attack', 'bad'], 'EVIL TWIN': ['Fake network', 'bad'], HACKER: ['Hacking gear', 'bad'],
  DRONE: ['Drone', 'other'], IBEACON: ['Store beacon', 'other'], LORAWAN: ['LoRaWAN network', 'other'], 'MY ALERT': ['Your alert', 'other'], UNKNOWN: ['Unknown device', 'other'],
};
const GROUPS = [['', 'Everything'], ['police', 'Police and plate cameras'], ['eyes', 'Cameras and mics'], ['tags', 'Trackers'],
                ['phones', 'Phones and earbuds'], ['bad', 'Attacks and skimmers'], ['other', 'Other']];
const HOUR = 3600e3, DAY = 24 * HOUR, PAGE = 100, MAX_BYTES = 200e6;

// ---- reading -----------------------------------------------------------------
const MAC = /^[0-9A-F]{2}(:[0-9A-F]{2}){5}$/i;
function parseLine(line) {
  const f = line.split(',');
  if (f.length < 7 || !MAC.test(f[3]) || !(f[1] in KINDS)) return null;
  const rssi = Number(f[2]), iso = /^\d{4}-\d\d-\d\dT\d\d:\d\d:\d\dZ$/.test(f[0]);
  const at = iso ? Date.parse(f[0]) : null;
  if (!Number.isFinite(rssi) || (iso ? Number.isNaN(at) : !/^\d+$/.test(f[0]))) return null;
  const r = { at, up: iso ? null : Number(f[0]), type: f[1], rssi, mac: f[3].toUpperCase(), ch: Number(f[4]) || 0, maker: f[5], name: f[6] };
  if (f[7] && f[8] && f[9] !== 'FAKE' && Math.abs(+f[7]) <= 90 && Math.abs(+f[8]) <= 180) r.pos = [+f[7], +f[8]];
  return r;
}
export function parse(text, seen = new Set()) {
  const rows = [];
  let bad = 0, start = 1, last = -1;
  for (const raw of text.split('\n')) {
    const line = raw.replace(/\r$/, '');
    if (!line.trim()) continue;
    const r = parseLine(line);
    if (!r) { bad++; continue; }
    if (r.at === null) {
      if (r.up < last) start++;            // the count began again: the board was restarted
      last = r.up; r.start = start;
    } else {
      if (seen.has(line)) continue;        // the same file, or a copy of it, opened twice
      seen.add(line);
    }
    rows.push(r);
  }
  return { rows, bad };
}
const PHONES = [['iPhone', 'iPhone or Mac'], ['AirPods', 'AirPods'], ['Headphones', 'Headphones'], ['Android', 'Android phone']];   // what the name says it is
const label = r => r.type === 'LISTENER' && r.maker === 'PLAUD' ? 'Voice recorder'
  : r.type === 'PHONE' ? (PHONES.find(([start]) => r.name.startsWith(start)) || ['', KINDS.PHONE[0]])[1] : KINDS[r.type][0];

const dayKey = ms => { const d = new Date(ms); return d.getFullYear() * 10000 + (d.getMonth() + 1) * 100 + d.getDate(); };
export function devices(rows) {
  const by = new Map();
  for (const r of rows) {
    const k = r.type + r.mac;
    let d = by.get(k);
    if (!d) by.set(k, d = { key: k, type: r.type, mac: r.mac, name: '', maker: '', rows: [], dayset: new Set(), first: null, last: null, best: -999 });
    d.rows.push(r);
    if (r.name) d.name = r.name;
    if (r.maker) d.maker = r.maker;
    if (r.rssi > d.best) d.best = r.rssi;
    if (r.at !== null) {
      d.dayset.add(dayKey(r.at));
      if (d.first === null || r.at < d.first) d.first = r.at;
      if (d.last === null || r.at > d.last) d.last = r.at;
    }
  }
  return [...by.values()].map(d => ({ ...d, kind: label(d), n: d.rows.length, days: d.dayset.size }));
}

// ---- the page ------------------------------------------------------------------
const $ = id => document.getElementById(id);
const el = (tag, cls, text) => { const e = document.createElement(tag); if (cls) e.className = cls; if (text !== undefined) e.textContent = text; return e; };   // textContent always: names come off the air
const num = n => n.toLocaleString();
const many = (n, one, more = one + 's') => num(n) + ' ' + (n === 1 ? one : more);
const day = ms => new Date(ms).toLocaleDateString(undefined, { month: 'short', day: 'numeric', ...(Math.abs(Date.now() - ms) > 300 * DAY && { year: 'numeric' }) });   // the year once it could be either
const time = ms => new Date(ms).toLocaleTimeString(undefined, { hour: 'numeric', minute: '2-digit' });
const uptime = ms => { const m = Math.floor(ms / 60000); return m < 60 ? m + ' min' : Math.floor(m / 60) + ' h ' + m % 60 + ' min'; };
const near = s => s >= -55 ? 'Very close' : s >= -74 ? 'Near' : 'Far';

let rows = [], seen = new Set(), files = new Map(), bad = 0, example = false;
let group = '', slot = null, sort = { by: 'last', up: false }, shown = PAGE, open = new Set();

function say(text, isBad = false) { $('status').textContent = text; $('status').classList.toggle('bad', isBad); }

async function read(list) {
  const fs = [...list];
  if (!fs.length) return;
  if (example) reset();
  say('Reading ' + many(fs.length, 'file'));
  const before = rows.length, empty = [];
  for (const f of fs) {
    const id = f.name + f.size + f.lastModified;
    if (files.has(id)) continue;
    if (f.size > MAX_BYTES) { empty.push(f.name); continue; }
    const got = parse(await f.text(), seen);
    if (!got.rows.length) { empty.push(f.name); continue; }
    for (const r of got.rows) { if (r.at === null) r.start = f.name + ' ' + r.start; rows.push(r); }
    bad += got.bad;
    files.set(id, f.name);
  }
  if (rows.length === before) {
    say(files.size && !empty.length ? 'Those are open already.'
      : 'There is nothing from UberWatch in ' + (fs.length === 1 ? 'that file' : 'those files') + '. Look for names like uberwatch-20270101.log.', true);
    return;
  }
  say('');
  show();
}
function reset() {
  rows = []; seen = new Set(); files = new Map(); bad = 0; example = false;
  group = ''; slot = null; shown = PAGE; open = new Set(); sort = { by: 'last', up: false };
  $('q').value = ''; $('days').checked = false; say('');
}
function show() {
  const on = rows.length > 0;
  $('open').hidden = on; $('results').hidden = !on;
  if (!on) return;
  const dated = rows.filter(r => r.at !== null);
  let lo = Infinity, hi = -Infinity;
  for (const r of dated) { if (r.at < lo) lo = r.at; if (r.at > hi) hi = r.at; }
  const span = !dated.length ? 'no dates' : day(lo) === day(hi) ? day(lo) : day(lo) + ' to ' + day(hi);
  $('loaded').textContent = (example ? 'An example, with made-up devices' : many(files.size, 'file')) + ': ' + span + (bad ? '. ' + many(bad, 'line') + ' could not be read and ' + (bad === 1 ? 'was' : 'were') + ' left out' : '');
  draw();
}

// What the filters leave. `but` names one to ignore, for that filter's own counts.
function kept(but) {
  const q = $('q').value.trim().toLowerCase(), long = $('days').checked;
  let out = rows;
  if (group && but !== 'group') out = out.filter(r => KINDS[r.type][1] === group);
  if (slot && but !== 'slot') out = out.filter(r => r.at !== null && r.at >= slot.from && r.at < slot.to);
  if (q) {
    const hit = new Set(devices(rows).filter(d => (d.kind + ' ' + d.type + ' ' + d.maker + ' ' + d.mac + ' ' + d.rows.map(r => r.name).join(' ')).toLowerCase().includes(q)).map(d => d.key));
    out = out.filter(r => hit.has(r.type + r.mac));
  }
  if (long) {                                   // over everything opened, not only the slot picked
    const hit = new Set(devices(rows).filter(d => d.days >= 3).map(d => d.key));
    out = out.filter(r => hit.has(r.type + r.mac));
  }
  return out;
}

function draw() { drawGroups(); drawChart(); drawList(); }

function drawGroups() {
  const n = {};
  const devs = new Set(kept('group').map(r => r.type + ',' + r.mac));
  for (const k of devs) { const g = KINDS[k.slice(0, k.indexOf(','))][1]; n[g] = (n[g] || 0) + 1; }
  n[''] = devs.size;
  const had = new Set(rows.map(r => KINDS[r.type][1]));
  const active = document.activeElement?.dataset?.g;
  $('groups').replaceChildren(...GROUPS.filter(([g]) => !g || had.has(g)).map(([g, name]) => {
    const b = el('button', '', name);
    b.type = 'button'; b.dataset.g = g;
    b.setAttribute('aria-pressed', group === g);
    b.append(el('span', '', num(n[g] || 0)));
    b.onclick = () => { group = g; shown = PAGE; draw(); };
    return b;
  }));
  if (active !== undefined) $('groups').querySelector(`[data-g="${active}"]`)?.focus();
}

// Hours for a few days, then days, then weeks: never more bars than `most`.
const floorTo = { hour: d => d.setMinutes(0, 0, 0), day: d => d.setHours(0, 0, 0, 0), week: d => { d.setHours(0, 0, 0, 0); d.setDate(d.getDate() - d.getDay()); } };
const stepBy = { hour: d => d.setTime(d.getTime() + HOUR), day: d => d.setDate(d.getDate() + 1), week: d => d.setDate(d.getDate() + 7) };
export function slots(at, most = 100) {
  let lo = Infinity, hi = -Infinity;
  for (const t of at) { if (t < lo) lo = t; if (t > hi) hi = t; }
  const unit = hi - lo <= Math.min(5 * DAY, (most - 1) * HOUR) ? 'hour' : hi - lo <= (most - 1) * DAY ? 'day' : 'week';
  const d = new Date(lo), out = [];
  floorTo[unit](d);
  while (d.getTime() <= hi && out.length < 600) { const from = d.getTime(); stepBy[unit](d); out.push({ from, to: d.getTime(), n: 0, unit }); }
  let sorted = Float64Array.from(at).sort(), i = 0;
  for (const s of out) while (i < sorted.length && sorted[i] < s.to) { s.n++; i++; }
  return out;
}
const slotName = s => s.unit === 'hour' ? day(s.from) + ', ' + time(s.from) + ' to ' + time(s.to)
  : s.unit === 'day' ? new Date(s.from).toLocaleDateString(undefined, { weekday: 'long', month: 'short', day: 'numeric' }) : 'Week of ' + day(s.from);
const nice = n => { const p = 10 ** Math.floor(Math.log10(n)); return [1, 2, 5, 10].map(k => k * p).find(v => v >= n); };

function drawChart() {
  const all = rows.filter(r => r.at !== null);
  $('whenbox').hidden = !all.length;
  if (!all.length) return;
  const here = kept('slot').filter(r => r.at !== null);
  const s = slots(all.map(r => r.at), Math.max(25, Math.floor(($('results').clientWidth - 38) / 8)));          // the same slots whatever is filtered, so bars stay put
  let i = 0;
  for (const x of s) x.n = 0;
  for (const t of Float64Array.from(here.map(r => r.at)).sort()) { while (t >= s[i].to) i++; s[i].n++; }
  const unit = s[0].unit, max = Math.max(1, ...s.map(x => x.n)), top = max < 5 ? max : nice(max);
  const undated = rows.length - all.length;
  const sub = $('whensub');
  sub.textContent = slot ? 'Showing ' + slotName(slot) : 'Detections each ' + unit + '. Pick a bar to see only that ' + unit + '.' + (undated ? ' ' + many(undated, 'entry', 'entries') + ' had no date, because the clock was not set.' : '');
  if (slot) { const b = el('button', '', 'Show all'); b.type = 'button'; b.onclick = () => { slot = null; draw(); }; sub.append(b); }

  const plot = el('div', 'plot');
  for (const v of [...new Set([top, Math.round(top / 2)])]) {
    const g = el('div', 'grid'); g.style.bottom = v / top * 100 + '%'; g.append(el('span', '', num(v))); plot.append(g);
  }
  // Hours are named by their day, where it starts, when there is more than one.
  const byDay = unit === 'hour' && s.length > 30;
  const room = Math.min(42, ($('results').clientWidth - 38) / s.length), every = Math.max(1, Math.ceil(64 / room));
  s.forEach((x, k) => {
    const b = el('button');
    b.type = 'button';
    b.setAttribute('aria-label', slotName(x) + ': ' + num(x.n));
    b.setAttribute('aria-pressed', !!slot && slot.from === x.from);
    if (slot && slot.from !== x.from) b.className = 'dim';
    const bar = el('i');
    bar.style.height = x.n ? 'max(2px, ' + x.n / top * 100 + '%)' : '0';
    b.append(bar);
    const named = byDay ? new Date(x.from).getHours() === 0 : k % every === 0;
    if (named && (s.length - k) * room > 44) b.append(el('span', 'x', unit === 'hour' && !byDay ? new Date(x.from).toLocaleTimeString(undefined, { hour: 'numeric' }) : day(x.from)));
    b.onclick = () => { slot = slot && slot.from === x.from ? null : x; shown = PAGE; hideTip(); draw(); $('chart').querySelectorAll('button')[k]?.focus({ preventScroll: true }); };
    b.onpointerenter = b.onfocus = () => tip(b, x);
    b.onpointerleave = b.onblur = hideTip;
    plot.append(b);
  });
  $('chart').replaceChildren(plot);
}
function tip(b, x) {
  const t = $('tip');
  t.replaceChildren(el('b', '', x.n ? many(x.n, 'detection') : 'Nothing'), document.createTextNode(slotName(x)));
  t.hidden = false;
  const r = b.getBoundingClientRect(), w = t.offsetWidth;
  t.style.left = Math.max(6, Math.min(innerWidth - w - 6, r.left + r.width / 2 - w / 2)) + 'px';
  t.style.top = Math.max(6, r.top - t.offsetHeight - 6) + 'px';
}
function hideTip() { $('tip').hidden = true; }

function sorted() {
  const list = devices(kept()), k = sort.by, s = sort.up ? 1 : -1;
  return list.sort((a, b) => {
    if (a[k] === null || b[k] === null) { if (a[k] !== b[k]) return a[k] === null ? 1 : -1; }      // no date: always last
    else if (a[k] !== b[k]) return (a[k] < b[k] ? -1 : 1) * s;
    return (b.last || 0) - (a.last || 0) || (a.key < b.key ? -1 : 1);
  });
}
function when(ms) { const td = el('td'); if (ms === null) td.textContent = 'No date'; else td.append(day(ms) + ' ', el('small', '', time(ms))); return td; }
function drawList() {
  const list = sorted(), hits = list.reduce((a, d) => a + d.n, 0);
  $('listsub').textContent = list.length ? many(list.length, 'device') + ', ' + many(hits, 'detection') + '. Pick one to see every time it was heard.' : '';
  document.querySelectorAll('[data-sort]').forEach(b => {
    const th = b.parentElement;
    if (b.dataset.sort === sort.by) th.setAttribute('aria-sort', sort.up ? 'ascending' : 'descending'); else th.removeAttribute('aria-sort');
  });
  const body = $('list'), out = [];
  for (const d of list.slice(0, shown)) {
    const tr = el('tr', open.has(d.key) ? 'open' : ''), b = el('button', '', d.kind), c = el('td');
    b.type = 'button'; b.dataset.key = d.key;
    b.setAttribute('aria-expanded', open.has(d.key));
    const words = [d.type !== 'PHONE' && d.name !== d.kind ? d.name : '', d.maker && d.maker !== d.name ? d.maker : '', d.mac].filter(Boolean);
    b.append(el('small', '', words.join(', ')));
    b.onclick = () => { open.has(d.key) ? open.delete(d.key) : open.add(d.key); drawList(); [...body.querySelectorAll('[data-key]')].find(x => x.dataset.key === d.key)?.focus({ preventScroll: true }); };
    c.append(b);
    const n = el('td', 'n', num(d.n)), dd = el('td', 'n', d.days ? num(d.days) : '-'), best = el('td', 'n');
    best.append(near(d.best) + ' ', el('small', '', d.best + ' dBm'));
    const f = when(d.first), l = when(d.last);
    [[n, 'Times'], [dd, 'Days'], [f, 'First'], [l, 'Last'], [best, 'Closest']].forEach(([td, name]) => { td.dataset.l = name; });
    tr.append(c, n, dd, f, l, best);
    out.push(tr);
    if (open.has(d.key)) out.push(detail(d));
  }
  if (!list.length) { const tr = el('tr'), td = el('td', 'none', 'Nothing matches. Try Everything, or clear the search.'); td.colSpan = 6; tr.append(td); out.push(tr); }
  body.replaceChildren(...out);
  $('next').hidden = list.length <= shown;
  $('save').disabled = !list.length;
}
function detail(d) {
  const tr = el('tr', 'detail'), td = el('td'), ul = el('ul', 'seen');
  td.colSpan = 6;
  const r = [...d.rows].sort((a, b) => (b.at || 0) - (a.at || 0));
  for (const x of r.slice(0, 500)) {
    const li = el('li', '', x.at !== null ? day(x.at) + ', ' + time(x.at) + ' ' : uptime(x.up) + ' after power-on ');
    li.append(el('span', '', near(x.rssi) + ', ' + x.rssi + ' dBm, ' + (x.ch ? 'WiFi ch. ' + x.ch : 'Bluetooth')));
    if (x.pos) {
      const a = el('a', '', 'Map'); a.target = '_blank'; a.rel = 'noopener noreferrer';
      a.href = 'https://www.openstreetmap.org/?mlat=' + x.pos[0] + '&mlon=' + x.pos[1] + '#map=17/' + x.pos[0] + '/' + x.pos[1];
      li.append(' ', a);
    }
    ul.append(li);
  }
  if (r.length > 500) ul.append(el('li', '', 'and ' + num(r.length - 500) + ' earlier'));
  td.append(ul); tr.append(td);
  return tr;
}

// A spreadsheet runs a cell that starts with one of these, and the names are strangers' own.
export const cell = v => { let s = String(v ?? ''); if (typeof v !== 'number' && /^[=+\-@\t\r]/.test(s)) s = "'" + s; return /[",\n\r]/.test(s) ? '"' + s.replace(/"/g, '""') + '"' : s; };
function save() {
  const stamp = ms => { if (ms === null) return ''; const d = new Date(ms), p = n => String(n).padStart(2, '0'); return d.getFullYear() + '-' + p(d.getMonth() + 1) + '-' + p(d.getDate()) + ' ' + p(d.getHours()) + ':' + p(d.getMinutes()); };
  const lines = [['Device', 'Name', 'Maker', 'Address', 'Times', 'Days', 'First', 'Last', 'Strongest dBm']];
  for (const d of sorted()) lines.push([d.kind, d.name, d.maker, d.mac, d.n, d.days, stamp(d.first), stamp(d.last), d.best]);
  const a = el('a');
  a.href = URL.createObjectURL(new Blob(['\ufeff' + lines.map(l => l.map(cell).join(',')).join('\r\n')], { type: 'text/csv' }));
  a.download = 'uberwatch-devices.csv';
  a.click();
  setTimeout(() => URL.revokeObjectURL(a.href), 1000);
}

// Four made-up days, in the board's own format.
function sampleText() {
  let s = 7; const rnd = n => (s = (s * 1103515245 + 12345) % 2147483648) / 2147483648 * n;
  const out = [], start = new Date(); start.setHours(0, 0, 0, 0); start.setDate(start.getDate() - 4);
  const add = (d, h, type, mac, ch, maker, name, sig) => out.push([new Date(start.getTime() + d * DAY + h * HOUR).toISOString().slice(0, 19) + 'Z', type, Math.round(sig - rnd(14)), mac, ch, maker, name].join(','));
  const mac = k => '02:00:5E:' + [k >> 8, k & 255, Math.floor(rnd(256))].map(v => v.toString(16).padStart(2, '0')).join(':').toUpperCase();
  const home = [['RING', mac(1), 6, 'Ring', '', -58], ['CAMERA', mac(2), 11, 'Wyze', '', -66], ['LISTENER', mac(3), 1, 'Sonos', 'Kitchen', -49]];
  const flock = mac(4);
  for (let d = 0; d < 4; d++) {
    for (const h of home) for (let k = 0; k < 3; k++) add(d, 7 + k * 6 + rnd(2), ...h);
    for (const h of [8.2, 17.6]) { add(d, h + rnd(0.2), 'FLOCK', flock, 1, 'Flock-MA-L', '', -62); for (let k = 0; k < 3; k++) add(d, h + rnd(0.8), 'AIRTAG', mac(20 + out.length), 0, 'Apple', '', -60); }
    for (let k = 0; k < 9; k++) add(d, 9 + rnd(9), 'PHONE', mac(300 + out.length), 0, rnd(3) < 1 ? 'Google' : 'Apple', rnd(3) < 1 ? 'Android' : 'iPhone. iPad or Mac', -64);
  }
  add(1, 12.4, 'AXON', mac(5), 0, 'Axon-BWC', '', -71); add(2, 17.9, 'AXON', mac(6), 6, 'Axon-Body3', 'AB3-X60A', -60);
  add(3, 15.2, 'DRONE', mac(7), 0, '', 'Made-up drone', -75); add(2, 13.1, 'SKIMMER', mac(8), 0, '', 'HC-05', -68);
  return out.join('\n');
}

if (typeof document !== 'undefined') {
  $('pick').onclick = $('more').onclick = () => $('files').click();
  $('files').onchange = e => { read(e.target.files).finally(() => { e.target.value = ''; }); };
  $('sample').onclick = () => { reset(); example = true; rows = parse(sampleText(), seen).rows; show(); };
  $('clear').onclick = () => { reset(); show(); $('pick').focus(); };
  $('q').oninput = $('days').onchange = () => { shown = PAGE; draw(); };
  $('next').onclick = () => { shown += PAGE; drawList(); };
  $('save').onclick = save;
  document.querySelectorAll('[data-sort]').forEach(b => { b.onclick = () => {
    sort = { by: b.dataset.sort, up: sort.by === b.dataset.sort ? !sort.up : b.dataset.sort === 'kind' };
    shown = PAGE; drawList();
  }; });
  addEventListener('dragover', e => { e.preventDefault(); $('open').classList.add('over'); });
  addEventListener('dragleave', e => { if (!e.relatedTarget) $('open').classList.remove('over'); });
  addEventListener('drop', e => { e.preventDefault(); $('open').classList.remove('over'); read(e.dataTransfer.files); });
  let was = innerWidth;
  addEventListener('resize', () => { if (innerWidth !== was && rows.length) { was = innerWidth; drawChart(); } });
  addEventListener('scroll', hideTip, { passive: true });
}
