// The game in a browser. Included by src/main.c, whose loop it replaces: a page may not be kept waiting, so the
// browser calls WebFrame for each picture. Keys, fingers and controllers are read by the page (web/page/input.js).
#include <emscripten.h>

static SDL_AudioDeviceID g_web_audio;
static int g_web_buttons, g_web_menu_buttons;
static bool g_web_stopped;

// The page defines these: Module.onSaved(), Module.onPage(what), Module.onRunning(), Module.onRumble(strength, ms).
void WebSaved(void) { EM_ASM({ if (Module.onSaved) Module.onSaved(); }); }
void WebPage(int what) { EM_ASM({ if (Module.onPage) Module.onPage($0); }, what); }

// The buttons of the controller, in the order of the console: B Y Select Start Up Down Left Right A X L R
EMSCRIPTEN_KEEPALIVE void Web_Buttons(int mask) { g_web_buttons = mask; }
EMSCRIPTEN_KEEPALIVE void Web_Settings(void) { if (Hd2dSettings_Open()) SettingsKey(SDLK_ESCAPE, 0); else Hd2dSettings_Ask(); }  // opens them, or goes back
EMSCRIPTEN_KEEPALIVE void Web_Switch(int what) { Hd2d_Switch(what), Hd2dSettings_Save(); }  // 0 the 3D view, 1 glow and depth, 2 effects, 3 frame rate
EMSCRIPTEN_KEEPALIVE void Web_Resize(int w, int h) { SDL_SetWindowSize(g_window, w, h); }
EMSCRIPTEN_KEEPALIVE void Web_Stop(int stopped) {
  g_web_stopped = stopped != 0;
  if (g_web_audio) SDL_PauseAudioDevice(g_web_audio, g_web_stopped);
}

// How fast the device is, see web/page/speed.js. scale: percent of the pixels in each direction, every: a picture for
// every n-th step of the game, lite: smaller shadows, a simpler land
extern int g_hd2d_scale, g_hd2d_lite;
static int g_web_every = 1, g_web_steps, g_web_pictures;
EMSCRIPTEN_KEEPALIVE void Web_Speed(int scale, int every, int lite) { g_hd2d_scale = IntMin(IntMax(scale, 35), 100), g_web_every = every, g_hd2d_lite = lite; }
EMSCRIPTEN_KEEPALIVE int Web_Stat(int which) { return which == 0 ? g_web_steps : which == 1 ? g_web_pictures : main_module_index; }

static void WebFrame(void) {
  static double due;
  const double now = emscripten_get_now(), kStep = 1000 / 60.0988;
  SDL_Event event;
  while (SDL_PollEvent(&event)) {}
  if (g_web_stopped) { due = now; return; }

  if (Hd2dSettings_Open()) {
    static const uint8 kControl[12] = { 7, 9, 4, 5, 0, 1, 2, 3, 6, 8, 10, 11 };  // from the order of the console to that of the settings
    for (int i = 0; i < 12; i++)
      if (g_web_buttons & ~g_web_menu_buttons & 1 << i) SettingsKey(0, kKeys_Controls + kControl[i]);
    g_web_menu_buttons = g_web_buttons, due = now;
    DrawPpuFrameWithPerf();
    return;
  }
  // What closed the settings is not also a press in the game.
  g_web_menu_buttons &= g_web_buttons;

  if (now - due > 100) due = now - kStep;  // it was asleep
  int steps = 0;
  for (; now - due >= kStep * 0.75 && steps < 4; due += kStep, steps++) {
    SDL_LockMutex(g_audio_mutex);
    ZeldaRunFrame(g_web_buttons & ~g_web_menu_buttons);
    Hd2dDrama_Frame();
    Hd2dSound_Frame();
    int ms;
    const float rumble = Hd2dDrama_Rumble(&ms);
    if (rumble > 0) EM_ASM({ if (Module.onRumble) Module.onRumble($0, $1); }, rumble, ms);
    SDL_UnlockMutex(g_audio_mutex);
    g_web_steps++;
  }
  if (!steps) return;
  // A device that cannot draw 60 pictures draws every second one, evenly. The game itself keeps its speed.
  static int turn;
  if (g_web_every > 1 && (turn += steps) < g_web_every) return;
  turn = 0;
  DrawPpuFrameWithPerf();
  g_web_pictures++;
}

static void WebRun(void) {
  Web_Stop(0);
  EM_ASM({ if (Module.onRunning) Module.onRunning(); });
  emscripten_set_main_loop(WebFrame, 0, 1);
}

// These belong to hd2d/dev.c, which has no place in a page.
int Hd2dDev_Main(int argc, char **argv) { return 1; }
void Hd2dDev_PressKeys(const char *script) {}
void Hd2dDev_Stats(double draw_ms, bool drawn) {}
