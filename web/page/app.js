// The start screen, and the engine in the page. What is kept lies in this browser only: the game data here in IndexedDB,
// the saves and settings in /saves, which Emscripten keeps there as well.
import { setupInput } from './input.js';
import { setupSpeed } from './speed.js';

const $ = (id) => document.getElementById(id), canvas = $('canvas');
const tell = (text) => { $('told').textContent = text; };

const db = () => new Promise((yes, no) => { const q = indexedDB.open('zelda3-hd2d', 1); q.onupgradeneeded = () => q.result.createObjectStore('files'); q.onsuccess = () => yes(q.result); q.onerror = () => no(q.error); });
const files = async (mode, f) => { const d = await db(); try { return await new Promise((yes, no) => { const t = d.transaction('files', mode), q = f(t.objectStore('files')); t.oncomplete = () => yes(q.result); t.onerror = t.onabort = () => no(t.error); }); } finally { d.close(); } };

// A game file (.sfc, .smc) or the finished data (zelda3_assets.dat) becomes the finished data.
const USA = '6d4f10a8b10e10dbe624cb23cf03b88bb8252973';
async function gameData(file) {
  let bytes = new Uint8Array(await file.arrayBuffer());
  if (new TextDecoder('latin1').decode(bytes.subarray(0, 10)) === 'Zelda3_v0 ') return bytes;
  if ((bytes.length & 0xfffff) === 512) bytes = bytes.slice(512);
  // Without https there is no crypto.subtle; the converter then checks the file itself
  const sum = crypto.subtle && [...new Uint8Array(await crypto.subtle.digest('SHA-1', bytes))].map((v) => v.toString(16).padStart(2, '0')).join('');
  if (bytes.length !== 1048576 || (sum && sum !== USA)) throw new Error('This is not the American version of the game. Choose the .sfc file of A Link to the Past (USA).');
  return new Promise((yes, no) => {
    const w = new Worker(new URL('convert.js', import.meta.url), { type: 'module' });
    w.onmessage = ({ data }) => { if (data.step) tell(data.step + '...'); else { w.terminate(); if (data.done) yes(data.done); else no(new Error(data.wrong)); } };
    w.onerror = () => { w.terminate(); no(new Error('The converter could not start. Check the internet connection and try again.')); };
    w.postMessage(bytes);
  });
}

let engine, input, data;
const stop = (on) => engine._Web_Stop(on ? 1 : 0);
// One after the other: two at the same time would get in each other's way
let keeping = Promise.resolve();
const keepSaves = () => { keeping = keeping.then(() => new Promise((done) => engine.FS.syncfs(false, (e) => { if (e) console.error('Not saved:', e); done(); }))); };
function size() {
  const r = canvas.getBoundingClientRect(), k = Math.min(devicePixelRatio || 1, (matchMedia('(pointer:coarse)').matches ? 1920 : 3840) / Math.max(r.width, r.height));
  engine._Web_Resize(Math.max(320, Math.round(r.width * k)), Math.max(240, Math.round(r.height * k)));
}
const page = (what) => {
  if (what === 0) { if (document.fullscreenElement) document.exitFullscreen(); else document.documentElement.requestFullscreen?.().catch(() => {}); return; }
  // The keys of the page are fixed: it only shows them
  stop(true); input.letGo(); tell(''); $('choose').hidden = true; $('play').textContent = 'Go on'; $('start').hidden = false; $('play').focus();
};
function running() {
  $('start').hidden = true; input = setupInput(engine, $('touch'), () => { if ($('start').hidden) engine._Web_Settings(); else goOn(); }); setupSpeed(engine); size();
  addEventListener('resize', size); addEventListener('blur', () => input.letGo());
  document.addEventListener('visibilitychange', () => { input.letGo(); if (document.hidden) keepSaves(); if ($('start').hidden) stop(document.hidden); });
}
const goOn = () => { $('start').hidden = true; stop(false); };

async function begin() {
  $('play').disabled = $('choose').disabled = true; tell('Starting...');
  try {
    if (!canvas.getContext('webgl2', { powerPreference: 'high-performance', antialias: false, depth: false, stencil: false, alpha: false })) throw new Error('This browser has no WebGL 2. Try the newest Chrome, Edge, Firefox or Safari.');
    const { default: Zelda3 } = await import('./engine/zelda3.js'), ini = new Uint8Array(await (await fetch('engine.ini')).arrayBuffer());
    engine = await Zelda3({ canvas, print: () => {}, printErr: (t) => console.warn(t), onRunning: () => setTimeout(running), onSaved: keepSaves, onPage: (what) => setTimeout(page, 0, what), onRumble: (strength, ms) => input?.rumble(strength, ms) });
    const { FS, IDBFS } = engine; FS.writeFile('/zelda3_assets.dat', data); FS.writeFile('/zelda3.ini', ini); FS.mkdir('/saves'); FS.mount(IDBFS, {}, '/saves');
    await new Promise((yes, no) => FS.syncfs(true, (e) => (e ? no(e) : yes())));
    $('play').disabled = false;
  } catch (e) { console.error(e); tell(`The game could not start. ${e.message || e}`); $('choose').disabled = false; return; }
  try { engine.callMain([]); } catch (e) { if (e !== 'unwind') { console.error(e); tell('The game could not start in this browser. Try the newest Chrome, Edge, Firefox or Safari.'); } }
}

const offer = () => { $('play').hidden = false; $('choose').disabled = false; $('choose').textContent = 'Choose another game file'; $('play').focus(); };
$('play').onclick = () => { if (engine) goOn(); else begin(); };
$('choose').onclick = () => $('file').click();
$('file').onchange = async () => {
  const file = $('file').files[0]; $('file').value = ''; if (!file) return;
  $('play').disabled = $('choose').disabled = true;
  try { data = await gameData(file); tell('Ready.'); await files('readwrite', (s) => s.put(data, 'game')).catch(() => tell('Ready. This browser keeps nothing, so the game file will be asked for again next time.')); offer(); }
  catch (e) { tell(e.message); $('choose').disabled = false; }
  $('play').disabled = false;
};
files('readonly', (s) => s.get('game')).catch(() => null).then((had) => { if (had) { data = had; offer(); } else $('choose').disabled = false; });
