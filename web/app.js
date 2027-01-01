// The update page: writes the newest release to the board over USB, the same
// four files at the same addresses as the esptool command in the README.
// firmware/manifest.json and the files beside it are put there by
// tools/make_web.py when the page is published.
import { ESPLoader, Transport } from './vendor/esptool-js/bundle.js';

const $ = id => document.getElementById(id);
const go = $('go'), status = $('status'), mapRow = [...document.querySelectorAll('[data-part]')];
let release = null, busy = false;

const erasing = () => document.querySelector('[name=mode]:checked').value === 'erase';
function say(text, bad = false) { status.textContent = text; status.classList.toggle('bad', bad); }
const term = {
  clean() {},
  write(s) { $('log').textContent += s; },
  writeLine(s) { $('log').textContent += s + '\n'; },
};
function label() {
  go.textContent = busy ? 'Installing, keep this page open' : erasing() ? 'Choose the board, erase and install' : 'Choose the board and install';
  const s = $('settings');
  s.className = erasing() ? 'wiped' : 'kept';
  s.querySelector('em').textContent = erasing() ? 'Erased' : 'Kept';
}
function setBusy(on) {
  busy = on;
  go.disabled = on || !release;
  $('choices').disabled = $('slow').disabled = on;
  label();
}

// Something a person can act on, for what can go wrong.
class Plain extends Error {}
function explain(e, stage) {
  if (e instanceof Plain) return e.message;
  if (stage === 'open') return 'Another program is using the board. Close any serial monitor or PlatformIO, then install again.';
  if (stage === 'connect') return 'The board did not answer. Hold BOOT while plugging in the cable, then install again.';
  if (stage === 'write') return 'It stopped partway. Nothing is broken: check the cable and install again. If it keeps happening, tick the slower speed below.';
  return 'The firmware files could not be downloaded. Check your connection and reload the page.';
}

const wrongChip = l => l?.chip && l.chip.CHIP_NAME !== 'ESP32';

async function fetchPart(p) {
  const r = await fetch('firmware/' + p.file + '?' + p.sha256.slice(0, 12));
  if (!r.ok) throw new Error(p.file + ': ' + r.status);
  const data = new Uint8Array(await r.arrayBuffer());
  const sum = [...new Uint8Array(await crypto.subtle.digest('SHA-256', data))].map(b => b.toString(16).padStart(2, '0')).join('');
  if (sum !== p.sha256) throw new Plain('A file arrived damaged, so nothing was written. Reload the page and try again.');
  return { data, address: p.address };
}

async function install() {
  let port;
  try { port = await navigator.serial.requestPort(); }
  catch (e) {
    say(e.name === 'NotFoundError' ? 'No board was chosen.' : 'The browser would not open the list of boards: ' + e.message, true);
    return;
  }
  const erase = erasing(), baudrate = $('slow').checked ? 115200 : 921600;
  let stage = 'download', transport = null, loader = null, wake = null;
  $('log').textContent = '';
  mapRow.forEach(li => li.style.setProperty('--done', 0));
  setBusy(true);
  try {
    say('Downloading ' + release.version);
    const fileArray = await Promise.all(release.parts.map(fetchPart));
    wake = await navigator.wakeLock?.request('screen').catch(() => null);

    stage = 'open';
    say('Connecting to the board');
    transport = new Transport(port, false);
    loader = new ESPLoader({ transport, baudrate, romBaudrate: 115200, terminal: term });
    // main() opens the port first. One that is taken fails right there.
    const opened = port.open.bind(port);
    port.open = async o => { await opened(o); stage = 'connect'; };
    await loader.main();
    if (wrongChip(loader)) throw new Error(loader.chip.CHIP_NAME);

    stage = 'write';
    const sums = release.parts.map(p => p.md5);      // asked for once a file, in order; the board must read back the same
    say(erase ? 'Erasing the board. This can take half a minute.' : 'Writing');
    await loader.writeFlash({
      fileArray, flashMode: 'keep', flashFreq: 'keep', flashSize: 'keep', eraseAll: erase, compress: true,
      calculateMD5Hash: () => sums.shift(),
      reportProgress(i, written, total) {
        mapRow[i].style.setProperty('--done', written / total);
        const all = fileArray.reduce((n, f) => n + f.data.length, 0), before = fileArray.slice(0, i).reduce((n, f) => n + f.data.length, 0);
        const pct = Math.min(100, Math.floor(100 * (before + fileArray[i].data.length * written / total) / all)) + '%';
        if (status.dataset.pct !== pct) { status.dataset.pct = pct; say('Writing, ' + pct); }
      },
    });
    // Out of flashing mode, with esptool's own signals: BOOT released, reset held for
    // 100 ms, reset released. This esptool-js's 'hard_reset' never holds reset.
    await loader.after('custom_reset', false, 'D0|R1|W100|R0|W50');
    say('Done. The board is restarting with ' + release.version + '.' + (erase ? ' Follow its screen to set up touch and colors.' : '')
      + ' If the screen stays dark, press RST (R on the case).');
  } catch (e) {
    term.writeLine('\n' + stage + ': ' + (e.stack || e));
    say(stage === 'connect' && wrongChip(loader)
      ? 'This board has an ' + loader.chip.CHIP_NAME + ' chip. An ESP32-2432S032C has a plain ESP32, so nothing was written.'
      : explain(e, stage), true);
  } finally {
    delete port.open;
    try { await transport?.disconnect(); } catch { try { await port.close(); } catch { /* already closed */ } }
    wake?.release();
    setBusy(false);
  }
}

addEventListener('beforeunload', e => { if (busy) e.preventDefault(); });
document.querySelectorAll('[name=mode]').forEach(r => r.addEventListener('change', label));
go.addEventListener('click', install);
label();

try {
  const r = await fetch('firmware/manifest.json', { cache: 'no-store' });
  if (!r.ok) throw new Error(r.status);
  const m = await r.json();
  $('version').textContent = m.version;
  for (const n of m.notes) $('notes').append(Object.assign(document.createElement('li'), { textContent: n }));
  $('news').hidden = !m.notes.length;
  if ('serial' in navigator) { release = m; go.disabled = false; }
  else say('This browser cannot reach USB boards. Open this page in Chrome, Edge or Firefox on a computer.', true);
} catch {
  $('version').textContent = '';
  say('The firmware could not be loaded. Reload the page, or get the files from All versions and files below.', true);
}
