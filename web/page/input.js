// Keys, controllers and fingers become the twelve buttons of the console, a bit for each in its order:
const B = 1, Y = 2, SELECT = 4, START = 8, UP = 16, DOWN = 32, LEFT = 64, RIGHT = 128, A = 256, X = 512, L = 1024, R = 2048;
const KEYS = { ArrowUp: UP, ArrowDown: DOWN, ArrowLeft: LEFT, ArrowRight: RIGHT, ShiftRight: SELECT, Enter: START, KeyX: A, KeyZ: B, KeyS: X, KeyA: Y, KeyC: L, KeyV: R };
const SWITCHES = { KeyH: 0, KeyM: 1, KeyE: 2, KeyF: 3 };
// The places of the standard controller: what lies at the bottom is B, as on the console
const PAD = [B, A, Y, X, L, R, 0, 0, SELECT, START, 0, 0, UP, DOWN, LEFT, RIGHT];

export function setupInput(engine, touch, settings) {
  let keys = 0, fingers = 0, pad = 0, stick = false;
  const send = () => engine._Web_Buttons(keys | fingers | pad);
  // The same places on every keyboard: on a German one Y lies where Z is meant
  addEventListener('keydown', (e) => {
    if (e.metaKey || e.ctrlKey || e.altKey) return;
    if (KEYS[e.code]) keys |= KEYS[e.code], send();
    else if (e.repeat) return;
    else if (e.code === 'Escape') settings();
    else if (e.code in SWITCHES) engine._Web_Switch(SWITCHES[e.code]);
    else return;
    e.preventDefault();
  });
  addEventListener('keyup', (e) => { if (KEYS[e.code]) keys &= ~KEYS[e.code], send(); });

  const held = new Map();  // finger -> its buttons
  const fromFingers = () => {
    fingers = 0; for (const m of held.values()) fingers |= m; send();
    for (const b of touch.querySelectorAll('[data-b]')) b.classList.toggle('on', (fingers >> b.dataset.b & 1) === 1);
  };
  const cross = touch.querySelector('#cross'), knob = cross.firstElementChild;
  const way = (e) => {
    const r = cross.getBoundingClientRect(), x = e.clientX - r.left - r.width / 2, y = e.clientY - r.top - r.height / 2, far = Math.hypot(x, y), k = Math.min(1, 44 / (far || 1));
    knob.style.transform = `translate(${x * k}px,${y * k}px)`;
    if (far < 14) return 0;
    return (Math.abs(x) > far * 0.38 ? (x < 0 ? LEFT : RIGHT) : 0) | (Math.abs(y) > far * 0.38 ? (y < 0 ? UP : DOWN) : 0);
  };
  // A finger may slide from one button to the next
  const button = (e) => { const b = document.elementFromPoint(e.clientX, e.clientY)?.closest('[data-b]'); return b ? 1 << b.dataset.b : 0; };
  touch.addEventListener('pointerdown', (e) => {
    if (e.target.closest('#settings')) { settings(); return; }
    const on = e.target.closest('#cross') ? way : e.target.closest('[data-b]') ? button : null; if (!on) return;
    e.preventDefault(); held.set(e.pointerId, on(e)); fromFingers();
    const move = (m) => { if (m.pointerId === e.pointerId) held.set(e.pointerId, on(m)), fromFingers(); };
    const up = (m) => { if (m.pointerId !== e.pointerId) return; held.delete(e.pointerId); if (on === way) knob.style.transform = ''; fromFingers(); for (const n of ['pointerup', 'pointercancel']) removeEventListener(n, up); removeEventListener('pointermove', move); };
    addEventListener('pointermove', move); for (const n of ['pointerup', 'pointercancel']) addEventListener(n, up);
  });
  touch.addEventListener('contextmenu', (e) => e.preventDefault());
  // The buttons on the screen come with the first finger and go with the first key
  addEventListener('pointerdown', (e) => { if (e.pointerType === 'touch') touch.hidden = false; });
  addEventListener('keydown', (e) => { if (KEYS[e.code]) touch.hidden = true; });
  if (matchMedia('(pointer:coarse)').matches) touch.hidden = false;

  const gamepad = () => [...navigator.getGamepads()].find((p) => p?.connected);
  const read = () => {
    const p = gamepad(); let now = 0, menu = false;
    if (p) {
      p.buttons.forEach((b, i) => { if (b.pressed) now |= PAD[i] || 0; });
      const [x = 0, y = 0] = p.axes; if (x < -0.5) now |= LEFT; if (x > 0.5) now |= RIGHT; if (y < -0.5) now |= UP; if (y > 0.5) now |= DOWN;
      menu = !!p.buttons[10]?.pressed;  // the left stick
    }
    if (menu && !stick) settings();
    stick = menu; if (now !== pad) { pad = now; send(); if (now) touch.hidden = true; }
    requestAnimationFrame(read);
  };
  read();
  return {
    letGo() { keys = fingers = 0; held.clear(); send(); },
    rumble(strength, ms) { gamepad()?.vibrationActuator?.playEffect?.('dual-rumble', { duration: ms, strongMagnitude: strength, weakMagnitude: strength }).catch?.(() => {}); },
  };
}
