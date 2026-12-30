// Keeps the game smooth on every device. When fewer pictures are drawn than should be, the 3D picture gets less fine until
// it is smooth again. The game itself always runs at full speed.
// Each step: percent of the pixels in each direction, a picture for every n-th step of the game, a simpler land and shadows
const STEPS = [[100, 1, 0], [100, 1, 1], [85, 1, 1], [70, 1, 1], [58, 1, 1], [48, 1, 1], [70, 2, 1], [55, 2, 1], [42, 2, 1]];
export function setupSpeed(engine) {
  let at = matchMedia('(pointer:coarse)').matches ? 2 : 0, slow = 0, good = 0, rest = 4, never = -1, trial = false, last = null;
  const set = (n) => { at = Math.min(Math.max(n, 0), STEPS.length - 1); engine._Web_Speed(...STEPS[at]); slow = good = 0; rest = 2; };
  set(at); rest = 4;  // the first seconds do not count: the shaders are still being made
  setInterval(() => {
    const now = { t: performance.now(), steps: engine._Web_Stat(0), pictures: engine._Web_Stat(1) }, l = last; last = now;
    if (!l || document.hidden) { rest = 2; return; }
    const t = (now.t - l.t) / 1000, steps = now.steps - l.steps, pictures = now.pictures - l.pictures;
    if (steps < 3 * t) return;  // it stands still
    if (rest > 0) { rest--; return; }
    // 1: every picture it should have drawn. When even the game falls behind, the drawing takes all the time there is
    const part = Math.min(pictures * STEPS[at][1] / steps, steps < 45 * t ? steps / (60 * t) : 1);
    if (part < 0.93) slow++, good = 0; else slow = Math.max(0, slow - 0.5), good++;
    if (slow >= 2) { if (trial) never = at; trial = false; set(at + (part < 0.6 ? 2 : 1)); } else if (trial && good > 8) trial = false;
    else if (good > 12 && at > 0 && at - 1 > never) { trial = true; set(at - 1); }  // smooth for a while: one step finer
  }, 1000);
}
