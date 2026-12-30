#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <SDL.h>
#include "hd2d/clock.h"
#include "hd2d/hd2d.h"
#include "hd2d/language.h"
#include "hd2d/notice.h"
#include "hd2d/settings.h"
extern "C" {
#include "src/config.h"
#include "src/features.h"
#include "src/zelda_rtl.h"
#include "src/audio.h"
#include "src/variables.h"
#include "snes/ppu.h"
}

Hd2dPrefs g_hd2d_prefs = { 1, 1, 1, 1, 1, 1, 0, 128, 1, 100, 0, 0, 0, 0, {}, 0, 0, 0, 0, -1 };

namespace {
#if defined(__APPLE__) && !defined(TRY_BORDERLESS)
const int kScreens = 2;  // the menu bar and the Dock would lie over such a window, and full screen already behaves like one
#else
const int kScreens = 3;
#endif
const char kFile[] = "saves/hd2d_settings.txt";
bool g_open, g_ask;
unsigned g_turned;           // when something was changed that shows in the picture: for a moment only a bar covers it
int g_row, g_page, g_wait = -1, g_taken;   // g_wait: the control that gets a new key

// [ \ ] stand for the three letters with dots
enum Row { kView, kAngle, kFilters, kEffects, kDay, kHour, kCamera, kSoft, kPicture, kFps, kFull, kVolume, kPlaces, kMusic, kRumble, kItems, kGame, kLanguage, kKeyPage, kDefaults, kBack, kRows };
const char *const kNames[kRows][2] = {
  { "3D-ANSICHT", "3D VIEW" }, { "KAMERAWINKEL", "CAMERA ANGLE" }, { "LEUCHTEN UND TIEFE", "GLOW AND DEPTH" }, { "EFFEKTE...", "EFFECTS..." }, { "TAG UND NACHT", "DAY AND NIGHT" }, { "UHRZEIT", "TIME OF DAY" },
  { "BOSS-KAMERA", "BOSS CAMERA" }, { "WEICHE KAMERA", "SOFT CAMERA" }, { "BILDFILTER...", "PICTURE FILTERS..." }, { "BILDRATE ZEIGEN", "SHOW FRAME RATE" }, { "VOLLBILD", "FULL SCREEN" },
  { "LAUTST[RKE", "VOLUME" }, { "KLANG NACH ORT", "SOUND OF THE PLACE" }, { "EIGENE MUSIK", "OWN MUSIC" },
  { "VIBRATION", "RUMBLE" }, { "ITEMWECHSEL MIT L/R", "SWITCH ITEMS WITH L/R" }, { "SPRACHE DES SPIELS", "LANGUAGE OF THE GAME" }, { "SPRACHE DIESES MEN]S", "LANGUAGE OF THIS MENU" },
  { "TASTEN...", "KEYS..." }, { "ALLES ZUR]CKSETZEN", "RESET EVERYTHING" }, { "ZUR]CK ZUM SPIEL", "BACK TO THE GAME" },
};
// The filters of the emulators, and how much is drawn
enum PictureRow { kLook, kRefine, kTv, kTube, kTubeShape, kTubeFine, kScan, kGrey, kTune, kSharp = kTune + 5, kPictureReset, kPictureBack, kPictureRows };
const char *const kPictureNames[kPictureRows][2] = {
  { "STIL DER 3D-ANSICHT", "LOOK OF THE 3D VIEW" }, { "GL[TTUNG", "SMOOTHING" }, { "TV-SIGNAL", "TV SIGNAL" }, { "R\\HRE (CRT)", "TUBE (CRT)" }, { "  CRT: FORMAT", "  CRT: FORMAT" }, { "  CRT: PUNKTMUSTER", "  CRT: DOT PATTERN" }, { "SCANLINES", "SCANLINES" }, { "GRAUSTUFEN", "GRAYSCALE" },
  { "  TV: S[TTIGUNG", "  TV: SATURATION" }, { "  TV: FARBTON", "  TV: HUE" }, { "  TV: KONTRAST", "  TV: CONTRAST" }, { "  TV: HELLIGKEIT", "  TV: BRIGHTNESS" }, { "  TV: SCH[RFE", "  TV: SHARPNESS" },
  { "3D-AUFL\\SUNG", "3D RESOLUTION" }, { "FILTER ZUR]CKSETZEN", "RESET FILTERS" }, { "ZUR]CK", "BACK" },
};
// What each of them does, in one line of at most 37 letters
const char *const kPictureHelp[kPictureRows][2] = {
  { "ANDERES LICHT, ANDERE OBERFL[CHEN", "ANOTHER LIGHT, OTHER SURFACES" }, { "RUNDET DIE KANTEN DER PIXEL AB", "ROUNDS THE EDGES OF THE PIXELS" }, { "FARBS[UME UND UNSCH[RFE ALTER KABEL", "COLOR FRINGES AND BLUR OF OLD CABLES" },
  { "LEUCHTPUNKTE UND W\\LBUNG EINER R\\HRE", "GLOWING DOTS AND CURVE OF A TUBE" }, { "GANZES BILD ODER 4:3 WIE FR]HER", "THE WHOLE PICTURE OR 4:3 AS IT WAS" },
  { "WIE DEUTLICH MAN DIE PUNKTE SIEHT", "HOW CLEARLY THE DOTS SHOW" }, { "DUNKLE LINIEN ZWISCHEN DEN ZEILEN", "DARK LINES BETWEEN THE ROWS" }, { "DAS BILD OHNE FARBEN", "THE PICTURE WITHOUT COLORS" },
  { "WIE KR[FTIG DIE FARBEN SIND", "HOW STRONG THE COLORS ARE" }, { "VERSCHIEBT ALLE FARBEN", "SHIFTS ALL COLORS" }, { "UNTERSCHIED VON HELL UND DUNKEL", "BETWEEN LIGHT AND DARK" }, { "WIE HELL DAS BILD IST", "HOW BRIGHT THE PICTURE IS" }, { "WIE SCHARF DIE KANTEN SIND", "HOW SHARP THE EDGES ARE" },
  { "WENIGER IST GR\\BER, ABER SCHNELLER", "LESS IS COARSER BUT FASTER" }, { "SCHALTET ALLE FILTER AUS", "TURNS ALL FILTERS OFF" }, { "ZU DEN EINSTELLUNGEN", "TO THE SETTINGS" },
};
// All of the effects, and then each part of them in the order of kHd2dFx_...
enum EffectRow { kAll, kPart, kEffectsReset = kPart + kHd2dFx_Count, kEffectsBack, kEffectRows };
const char *const kEffectNames[kEffectRows][2] = {
  { "ALLE EFFEKTE", "ALL EFFECTS" }, { "LICHTER UND FEUER", "LIGHTS AND FIRE" }, { "LICHTSTIMMUNG", "MOOD OF THE LIGHT" }, { "LICHTSTRAHLEN", "BEAMS OF LIGHT" }, { "NEBEL UND WOLKEN", "FOG AND CLOUDS" }, { "WETTER UND WIND", "WEATHER AND WIND" },
  { "SPIEGELUNG UND PF]TZEN", "REFLECTIONS AND PUDDLES" }, { "TIERE", "ANIMALS" }, { "BL[TTER UND FUNKEN", "LEAVES AND SPARKS" }, { "RAUCH UND KLEINIGKEITEN", "SMOKE AND SMALL THINGS" }, { "SCHWERT", "SWORD" }, { "ANDERE WAFFEN", "OTHER WEAPONS" }, { "GROSSE ZAUBER", "GREAT SPELLS" },
  { "ALLE TEILE EINSCHALTEN", "TURN ALL PARTS ON" }, { "ZUR]CK", "BACK" },
};
const char *const kEffectHelp[kEffectRows][2] = {
  { "WIE DIE TASTE E", "THE SAME AS THE KEY E" }, { "FACKELN, LATERNEN, HELLE FENSTER", "TORCHES, LANTERNS, LIT WINDOWS" }, { "DIE EIGENEN FARBEN JEDES ORTES", "EACH PLACE HAS ITS OWN COLORS" }, { "SONNE IM WALD, REGENBOGEN", "SUN IN THE WOODS, RAINBOWS" },
  { "OHNE: DER NEBEL DES ORIGINALS", "WITHOUT: THE FOG OF THE ORIGINAL" }, { "SCHNEE, SANDSTURM, BLITZE", "SNOW, SANDSTORM, LIGHTNING" }, { "IM WASSER, UND NACH DEM REGEN", "IN THE WATER, AND AFTER THE RAIN" },
  { "V\\GEL, FR\\SCHE, SCHMETTERLINGE", "BIRDS, FROGS, BUTTERFLIES" }, { "BL[TTER, SAMEN, STAUB, GLITZERN", "LEAVES, SEEDS, DUST, GLITTER" }, { "SCHORNSTEINE, BLASEN, SEEROSEN", "CHIMNEYS, BUBBLES, WATER LILIES" },
  { "SPUR, AUFLADEN, WIRBEL, FUNKEN", "TRAIL, CHARGE, SPIN, SPARKS" }, { "BOMBEN, ST[BE, PFEILE, GEGNER", "BOMBS, RODS, ARROWS, ENEMIES" }, { "BOMBOS, ETHER, BEBEN", "BOMBOS, ETHER, QUAKE" },
  { "ALLES WIE AM ANFANG", "EVERYTHING AS AT THE START" }, { "ZU DEN EINSTELLUNGEN", "TO THE SETTINGS" },
};
const char *const kEffectKeys[kHd2dFx_Count] = { "fx_lamps", "fx_mood", "fx_beams", "fx_fog", "fx_weather", "fx_water", "fx_animals", "fx_drift", "fx_details", "fx_sword", "fx_weapons", "fx_magic" };  // in the file
const char *const kRefineNames[] = { nullptr, "INTERPOLATION", "BILINEAR", "2XSAI", "SUPER EAGLE", "SUPER 2XSAI", "HQ2X", "HQ3X", "HQ4X" };
const char *const kTvNames[][2] = { { nullptr, nullptr }, { "COMPOSITE", "COMPOSITE" }, { "S-VIDEO", "S-VIDEO" }, { "RGB", "RGB" }, { "MONOCHROM", "MONOCHROME" } };
const char *const kLookNames[][2] = { { "WIE IMMER", "AS ALWAYS" }, { "SPIELZEUGWELT", "TOY WORLD" }, { "FEINE PIXEL", "FINE PIXELS" } };
const char *const kControls[13][2] = {
  { "NACH OBEN", "UP" }, { "NACH UNTEN", "DOWN" }, { "NACH LINKS", "LEFT" }, { "NACH RECHTS", "RIGHT" }, { "SELECT (KARTE)", "SELECT (MAP)" }, { "START (ITEMS)", "START (ITEMS)" },
  { "A (HEBEN, LAUFEN)", "A (LIFT, DASH)" }, { "B (SCHWERT)", "B (SWORD)" }, { "X (LANDKARTE)", "X (WORLD MAP)" }, { "Y (ITEM)", "Y (ITEM)" }, { "L (ITEM ZUR]CK)", "L (ITEM BEFORE)" }, { "R (ITEM VOR)", "R (NEXT ITEM)" },
  { "ZUR]CK", "BACK" },
};
const char *T(const char *de, const char *en) { return g_hd2d_prefs.german ? de : en; }

int MusicFiles() {  // which kind of own music there is: 0 none
  static int found = -1;
  if (found >= 0) return found;
  found = 0;
  for (int i = 1; i < 128 && !found; i++)
    for (int kind : { (int)kMsuEnabled_Msu, (int)kMsuEnabled_Opuz }) {
      char name[600];
      snprintf(name, sizeof(name), "%s%d.%s", g_config.msu_path ? g_config.msu_path : "msu/alttp_msu-", i, kind == kMsuEnabled_Opuz ? "opuz" : "pcm");
      if (FILE *f = fopen(name, "rb")) { fclose(f), found = kind; break; }
    }
  return found;
}
void ApplyItems() {
  g_config.features0 = (g_config.features0 & ~kFeatures0_SwitchLR) | (g_hd2d_prefs.item_switch ? kFeatures0_SwitchLR : 0);
  g_wanted_zelda_features = g_config.features0;
}
void SwitchMusic() {
  if (!MusicFiles()) return;
  ZeldaSwitchMsu(g_hd2d_prefs.own_music ? g_config.enable_msu ? g_config.enable_msu : MusicFiles() : 0);
}
void SetPicture(int what, bool on) { if (Hd2d_IsOn(what) != on) Hd2d_Switch(what); }

void Change(int row, int by) {  // by 0: the main button
  Hd2dPrefs &p = g_hd2d_prefs;
  auto flip = [&](int &v) { v = !v; };
  if (row <= kHour && (row != kEffects || by)) g_turned = SDL_GetTicks() + 1;
  switch (row) {
  case kView: Hd2d_Switch(0); break;
  case kFilters: Hd2d_Switch(1); break;
  case kEffects: if (!by) { g_page = 3, g_row = 0; return; } Hd2d_Switch(2); break;
  case kAngle:
    p.angle = by ? std::min(std::max(p.angle + by, (int)kHd2dAngle_Least - kHd2dAngle_Usual), (int)kHd2dAngle_Most - kHd2dAngle_Usual) : 0;
    break;
  case kFps: Hd2d_Switch(3); break;
  case kDay: hd2d::ClockSet(!hd2d::ClockOn()); break;
  case kHour: hd2d::ClockSkip(by < 0 ? -1.0f : 1.0f); break;
  case kCamera: flip(p.camera); break;
  case kSoft: flip(p.soft); break;
  case kPicture: if (!by) g_page = 2, g_row = 0; return;
  case kFull: p.fullscreen = (p.fullscreen + (by < 0 ? kScreens - 1 : 1)) % kScreens; break;  // main.c looks at it
  case kVolume: p.volume = by ? std::min(std::max(p.volume + by * 8, 0), 128) : p.volume ? 0 : 128; break;
  case kPlaces: flip(p.place_sound); break;
  case kMusic: if (MusicFiles()) flip(p.own_music), SwitchMusic(); break;
  case kRumble: flip(p.rumble); break;
  case kItems: flip(p.item_switch), ApplyItems(); break;
  case kGame: Hd2dLanguage_Step(by); return;
  case kLanguage: flip(p.german); break;
  case kKeyPage: if (!by) g_page = 1, g_row = 0; return;
  case kDefaults: {
    if (by) return;
    const int german = p.german, full = p.fullscreen, game = p.game_language;
    const bool music = p.own_music != 0;
    p = Hd2dPrefs{ 1, 1, 1, 1, 1, 1, full, 128, german, 100, 0, 0, 0, 0, {}, 0, 0, 0, 0, game };
    if (!music) SwitchMusic();
    SetPicture(0, true), SetPicture(1, false), SetPicture(2, true), SetPicture(3, false), hd2d::ClockSet(true), ApplyItems(), ResetControlKeys();
    break;
  }
  case kBack: if (!by) g_open = false; return;
  }
  Hd2dSettings_Save();
}
void ChangePicture(int row, int by) {
  Hd2dPrefs &p = g_hd2d_prefs;
  auto step = [&](int &v, int count) { v = (v + (by < 0 ? count - 1 : 1)) % count; };
  if (row == kLook) step(p.look, 3);
  else if (row == kRefine) step(p.refine, 9);
  else if (row == kTv) step(p.tv, 5);
  else if (row == kTube) step(p.tube, 4);
  else if (row == kTubeShape) { if (!p.tube) return; p.tube_old = !p.tube_old; }
  else if (row == kTubeFine) { if (!p.tube) return; p.tube_fine = !p.tube_fine; }
  else if (row == kScan) step(p.scan, 4);
  else if (row == kGrey) p.grey = !p.grey;
  else if (row < kSharp) { if (!p.tv) return; int &v = p.tune[row - kTune]; v = by ? std::min(std::max(v + by, -10), 10) : 0; }
  else if (row == kSharp) p.sharp = by < 0 ? p.sharp > 75 ? 75 : 50 : by > 0 ? p.sharp < 75 ? 75 : 100 : p.sharp > 75 ? 75 : p.sharp > 50 ? 50 : 100;
  else if (by) return;
  else if (row == kPictureReset) p.look = p.refine = p.tv = p.scan = p.grey = p.tube = p.tube_old = p.tube_fine = 0, memset(p.tune, 0, sizeof(p.tune)), p.sharp = 100;
  else { g_page = 0, g_row = kPicture; return; }
  Hd2dSettings_Save();
}
void ChangeEffects(int row, int by) {
  int &off = g_hd2d_prefs.effects_off;
  if (row == kAll) Hd2d_Switch(2);
  else if (row < kEffectsReset) { if (!Hd2d_IsOn(2)) return; off ^= 1 << (row - kPart); }
  else if (by) return;
  else if (row == kEffectsReset) off = 0, SetPicture(2, true);
  else { g_page = 0, g_row = kEffects; return; }
  Hd2dSettings_Save();
}
void EffectValue(int row, char *to, size_t size) {
  to[0] = 0;
  if (row < kEffectsReset) snprintf(to, size, "%s", row != kAll && !Hd2d_IsOn(2) ? "-" : row == kAll ? Hd2d_IsOn(2) ? T("AN", "ON") : T("AUS", "OFF") : Hd2d_Shows(row - kPart) ? T("AN", "ON") : T("AUS", "OFF"));
}
void PictureValue(int row, char *to, size_t size) {
  const Hd2dPrefs &p = g_hd2d_prefs;
  const char *text = nullptr;
  to[0] = 0;
  if (row == kLook) text = kLookNames[p.look][p.german ? 0 : 1];
  else if (row == kRefine) text = kRefineNames[p.refine];
  else if (row == kTv) text = kTvNames[p.tv][p.german ? 0 : 1];
  else if (row == kScan) text = p.scan == 1 ? "25%" : p.scan == 2 ? "50%" : p.scan ? T("VOLL", "FULL") : p.tube ? T("WIE R\\HRE", "LIKE THE TUBE") : nullptr;
  else if (row == kTube) text = p.tube == 1 ? T("FLACH", "FLAT") : p.tube == 2 ? T("GEW\\LBT", "CURVED") : p.tube ? T("STARK GEW\\LBT", "VERY CURVED") : nullptr;
  else if (row == kTubeShape) text = !p.tube ? "-" : p.tube_old ? "4:3" : T("GANZES BILD", "WHOLE PICTURE");
  else if (row == kTubeFine) text = !p.tube ? "-" : p.tube_fine ? T("FEIN", "FINE") : T("KR[FTIG", "STRONG");
  else if (row == kGrey) text = p.grey ? T("AN", "ON") : nullptr;
  else if (row < kSharp) { snprintf(to, size, p.tv ? p.tune[row - kTune] ? "%+d" : "0" : "-", p.tune[row - kTune]); return; }
  else if (row == kSharp) { snprintf(to, size, "%d%%%s", p.sharp, p.sharp < 100 ? T(" (SCHNELLER)", " (FASTER)") : ""); return; }
  else return;
  snprintf(to, size, "%s", text ? text : T("AUS", "OFF"));
}
void ValueOf(int row, char *to, size_t size) {
  const Hd2dPrefs &p = g_hd2d_prefs;
  auto on = [&](bool v) { snprintf(to, size, "%s", v ? T("AN", "ON") : T("AUS", "OFF")); };
  to[0] = 0;
  switch (row) {
  case kView: on(Hd2d_IsOn(0)); break;
  case kFilters: on(Hd2d_IsOn(1)); break;
  case kEffects: {
    int parts = 0;
    for (int i = 0; i < kHd2dFx_Count; i++) parts += Hd2d_Shows(i);
    if (Hd2d_IsOn(2) && parts < kHd2dFx_Count) snprintf(to, size, "%d %s %d", parts, T("VON", "OF"), (int)kHd2dFx_Count);
    else on(Hd2d_IsOn(2));
    break;
  }
  case kAngle: snprintf(to, size, "%d %s", kHd2dAngle_Usual + p.angle, T("GRAD", "DEGREES")); break;
  case kFps: on(Hd2d_IsOn(3)); break;
  case kDay: on(hd2d::ClockOn()); break;
  case kHour: { const float h = hd2d::ClockHour(); snprintf(to, size, "%02d:%02d", (int)h % 24, (int)(h * 60) % 60); break; }
  case kCamera: on(p.camera); break;
  case kSoft: on(p.soft); break;
  case kFull: if (p.fullscreen == 2) snprintf(to, size, "%s", T("RANDLOS", "BORDERLESS")); else on(p.fullscreen); break;
  case kVolume: snprintf(to, size, "%d%%", (p.volume * 100 + 64) / 128); break;
  case kPlaces: on(p.place_sound); break;
  case kMusic: if (MusicFiles()) on(p.own_music); else snprintf(to, size, "%s", T("KEINE DATEIEN", "NO FILES")); break;
  case kRumble: on(p.rumble); break;
  case kItems: on(p.item_switch); break;
  case kGame: snprintf(to, size, "%s", Hd2dLanguage_Name(Hd2dLanguage_Now())); break;
  case kLanguage: snprintf(to, size, "%s", T("DEUTSCH", "ENGLISH")); break;
  }
}
void KeyText(int control, char *to, size_t size) {
  size_t n = 0;
  for (const char *c = SDL_GetKeyName(GetControlKey(control)); *c && n + 1 < size; c++) {
    unsigned char u = (unsigned char)*c;
    if (u == 0xc3) {  // the three letters with dots
      u = (unsigned char)*++c;
      if (!u) break;
      u = u == 0xa4 || u == 0x84 ? '[' : u == 0xb6 || u == 0x96 ? '\\' : u == 0xbc || u == 0x9c ? ']' : '?';
    }
    to[n++] = u >= 'a' && u <= 'z' ? u - 32 : u;
  }
  to[n] = 0;
}
}  // namespace

extern "C" void Hd2dSettings_Load(void) {
  Hd2dPrefs &p = g_hd2d_prefs;
  p.item_switch = (g_config.features0 & kFeatures0_SwitchLR) != 0;
  p.fullscreen = g_config.fullscreen != 0;
  SDL_Locale *l = SDL_GetPreferredLocales();
  p.german = l && l->language && !strcmp(l->language, "de");
  SDL_free(l);
  if (getenv("HD2D_DEV")) { p.german = 1; return; }  // checks have nothing to do with what the player chose
  if (FILE *f = fopen(kFile, "r")) {
    char name[32];
    int v;
    while (fscanf(f, "%31s %d", name, &v) == 2) {
      int *const at[] = { &p.camera, &p.soft, &p.rumble, &p.place_sound, &p.own_music, &p.item_switch, &p.fullscreen, &p.german };
      const char *const names[] = { "camera", "soft", "rumble", "places", "music", "items", "fullscreen", "german" };
      for (int i = 0; i < 8; i++) if (!strcmp(name, names[i])) *at[i] = v != 0;
      if (!strcmp(name, "fullscreen")) p.fullscreen = std::min(std::max(v, 0), kScreens - 1);
      if (!strcmp(name, "volume")) p.volume = std::min(std::max(v, 0), 128);
      if (!strcmp(name, "sharp")) p.sharp = v >= 100 ? 100 : v >= 75 ? 75 : 50;
      if (!strcmp(name, "look")) p.look = std::min(std::max(v, 0), 2);
      if (!strcmp(name, "refine")) p.refine = std::min(std::max(v, 0), 8);
      if (!strcmp(name, "tv")) p.tv = std::min(std::max(v, 0), 4);
      if (!strcmp(name, "scan")) p.scan = std::min(std::max(v, 0), 3);
      if (!strcmp(name, "tube")) p.tube = std::min(std::max(v, 0), 3);
      if (!strcmp(name, "tube_old")) p.tube_old = v != 0;
      if (!strcmp(name, "tube_fine")) p.tube_fine = v != 0;
      if (!strcmp(name, "game_language")) p.game_language = v;
      if (!strcmp(name, "grey")) p.grey = v != 0;
      if (!strcmp(name, "angle")) p.angle = std::min(std::max(v, (int)kHd2dAngle_Least), (int)kHd2dAngle_Most) - kHd2dAngle_Usual;
      int tune;
      if (sscanf(name, "tune%d", &tune) == 1 && tune >= 0 && tune < 5) p.tune[tune] = std::min(std::max(v, -10), 10);
      if (!strcmp(name, "view")) SetPicture(0, v != 0);
      if (!strcmp(name, "filters")) SetPicture(1, v != 0);
      if (!strcmp(name, "effects")) SetPicture(2, v != 0);
      for (int i = 0; i < kHd2dFx_Count; i++) if (!strcmp(name, kEffectKeys[i])) p.effects_off = (p.effects_off & ~(1 << i)) | (v == 0) << i;
      if (!strcmp(name, "fps")) SetPicture(3, v != 0);
      int k;
      if (sscanf(name, "key%d", &k) == 1 && k >= 0 && k < 12) SetControlKey(k, v);
    }
    fclose(f);
  }
  Hd2d_NoNotice();
  ApplyItems();
  if (!g_config.enable_msu && p.own_music) g_config.enable_msu = MusicFiles();
  else if (!p.own_music) g_config.enable_msu = 0;
  if (MusicFiles()) g_config.audio_freq = MusicFiles() == kMsuEnabled_Opuz ? 48000 : 44100;  // these files only sound right with it
}

extern "C" void Hd2dSettings_Save(void) {
  if (getenv("HD2D_DEV")) return;
  FILE *f = fopen(kFile, "w");
  if (!f) return;
  const Hd2dPrefs &p = g_hd2d_prefs;
  fprintf(f, "view %d\nfilters %d\neffects %d\nfps %d\n", Hd2d_IsOn(0), Hd2d_IsOn(1), Hd2d_IsOn(2), Hd2d_IsOn(3));
  fprintf(f, "camera %d\nsoft %d\nrumble %d\nplaces %d\nmusic %d\nitems %d\nfullscreen %d\ngerman %d\nvolume %d\nsharp %d\n", p.camera, p.soft, p.rumble, p.place_sound, p.own_music, p.item_switch, p.fullscreen, p.german, p.volume, p.sharp);
  fprintf(f, "look %d\nrefine %d\ntv %d\nscan %d\ngrey %d\ntube %d\ntube_old %d\ntube_fine %d\n", p.look, p.refine, p.tv, p.scan, p.grey, p.tube, p.tube_old, p.tube_fine);
  fprintf(f, "angle %d\n", kHd2dAngle_Usual + p.angle);
  for (int i = 0; i < kHd2dFx_Count; i++) if (p.effects_off >> i & 1) fprintf(f, "%s 0\n", kEffectKeys[i]);
  if (p.game_language >= 0) fprintf(f, "game_language %d\n", p.game_language);
  for (int i = 0; i < 5; i++) fprintf(f, "tune%d %d\n", i, p.tune[i]);
  for (int i = 0; i < 12; i++) if (ControlKeyChanged(i)) fprintf(f, "key%d %d\n", i, GetControlKey(i));
  fclose(f);
}

extern "C" void Hd2dSettings_Ask(void) {
  if (g_open) g_open = false; else g_ask = true;
}

extern "C" bool Hd2dSettings_Open(void) {
  if (g_ask && !g_zenv.ppu->forcedBlank && g_zenv.ppu->brightness >= 12) g_ask = false, g_open = true, g_page = g_row = 0, g_wait = -1, g_taken = 0;
  return g_open;
}

extern "C" void Hd2dSettings_Key(int key, int cmd) {
  if (g_page == 1 && g_wait >= 0) {
    if (!key) return;  // only keys, a controller has its own place in zelda3.ini
    if (key == SDLK_ESCAPE) { g_wait = -1; return; }
    g_taken = !SetControlKey(g_wait, key);
    if (!g_taken) g_wait = -1, Hd2dSettings_Save();
    return;
  }
  const int rows = g_page == 2 ? (int)kPictureRows : g_page == 3 ? (int)kEffectRows : g_page ? 13 : (int)kRows, c = cmd - kKeys_Controls;
  auto is = [&](int sym, int control) { return key == sym || (cmd && c == control); };
  g_taken = 0;
  if (is(SDLK_UP, 0)) g_row = (g_row + rows - 1) % rows;
  else if (is(SDLK_DOWN, 1)) g_row = (g_row + 1) % rows;
  else if (key == SDLK_ESCAPE || cmd == kKeys_Settings || (cmd && c == 7)) {
    if (g_page) g_row = g_page == 2 ? kPicture : g_page == 3 ? kEffects : kKeyPage, g_page = 0; else g_open = false;
  } else if (is(SDLK_LEFT, 2) || is(SDLK_RIGHT, 3)) {
    const int by = is(SDLK_LEFT, 2) ? -1 : 1;
    if (!g_page) Change(g_row, by); else if (g_page == 2) ChangePicture(g_row, by); else if (g_page == 3) ChangeEffects(g_row, by);
  } else if (is(SDLK_RETURN, 5) || (cmd && c == 6) || key == SDLK_KP_ENTER || key == SDLK_SPACE) {
    if (!g_page) Change(g_row, 0);
    else if (g_page == 2) ChangePicture(g_row, 0);
    else if (g_page == 3) ChangeEffects(g_row, 0);
    else if (g_row == 12) g_page = 0, g_row = kKeyPage;
    else if (key) g_wait = g_row;
  }
}

extern "C" void Hd2dSettings_Draw(unsigned *pixels, int width, int height, int red_shift) {
  if (!g_open || width < 256 || height < 224) return;
  auto colour = [&](unsigned r, unsigned g, unsigned b, unsigned a = 255) { return a << 24 | r << red_shift | g << 8 | b << (16 - red_shift); };
  const unsigned gold = colour(0xd8, 0xa8, 0x30), white = colour(0xf8, 0xf8, 0xf8), grey = colour(0xa8, 0xa8, 0xb8), dark = colour(0x10, 0x10, 0x18), bright = colour(0xf8, 0xe0, 0x80), bar = colour(0x40, 0x34, 0x18);
  auto frame = [&](int x0, int y0, int w, int h, int line) {
    for (int y = 0; y < h; y++)
      for (int x = 0; x < w; x++) {
        const bool corner = (x == 0 || x == w - 1) && (y == 0 || y == h - 1), rim = x == 0 || y == 0 || x == w - 1 || y == h - 1 || y == line;
        if (!corner) pixels[(y0 + y) * width + x0 + x] = rim ? gold : dark;
      }
  };
  const int tongue = g_hd2d_prefs.german ? 0 : 1;
  // The bars lie at the lower edge, or at the upper one where Link would be below them.
  const bool above = (main_module_index == 7 || main_module_index == 9) && (int16)(link_y_coord - BG2VOFS_copy2) > 136;
  if (!g_page && g_row <= kHour && g_turned && SDL_GetTicks() + 1 - g_turned < 1800) {  // only a narrow bar, or nobody sees what changes
    const bool slides = g_row == kAngle;
    const int w = 184, h = slides ? 27 : 17, x0 = (width - w) / 2, y0 = above ? 4 : height - h - 4, most = kHd2dAngle_Most - kHd2dAngle_Least, at = kHd2dAngle_Usual + g_hd2d_prefs.angle - kHd2dAngle_Least;
    frame(x0, y0, w, h, 0);
    char value[40];
    ValueOf(g_row, value, sizeof(value));
    hd2d::Text(pixels, width, x0 + 9, y0 + 5, kNames[g_row][tongue], white);
    hd2d::Text(pixels, width, x0 + w - 9 - (int)strlen(value) * 6, y0 + 5, value, bright);
    if (!slides) return;
    const int long_ = w - 20, knob = at * (long_ - 4) / most, usual = (kHd2dAngle_Usual - kHd2dAngle_Least) * (long_ - 4) / most;
    for (int x = 0; x < long_; x++) for (int y = 18; y < 20; y++) pixels[(y0 + y) * width + x0 + 10 + x] = x < knob ? gold : bar;
    for (int y = 21; y < 23; y++) for (int x = 1; x < 3; x++) pixels[(y0 + y) * width + x0 + 10 + usual + x] = grey;  // a mark below the usual one
    for (int y = 16; y < 22; y++) for (int x = 0; x < 4; x++) pixels[(y0 + y) * width + x0 + 10 + knob + x] = bright;
    return;
  }
  if (g_page >= 2) {  // a low one, what a filter or an effect does has to be seen
    const bool effects = g_page == 3;
    const int count = effects ? (int)kEffectRows : (int)kPictureRows;
    const int w = 248, h = 48, x0 = (width - w) / 2, y0 = above ? 4 : height - h - 4;
    frame(x0, y0, w, h, 34);
    for (int k = -1; k <= 1; k++) {
      const int i = (g_row + k + count) % count, y = y0 + 14 + k * 10;
      char value[40], shown[48];
      if (effects) EffectValue(i, value, sizeof(value)); else PictureValue(i, value, sizeof(value));
      if (!k) for (int v = -2; v < 9; v++) for (int x = 4; x < w - 4; x++) pixels[(y + v) * width + x0 + x] = bar;
      snprintf(shown, sizeof(shown), !k && value[0] && strcmp(value, "-") ? "< %s >" : "%s", value);
      hd2d::Text(pixels, width, x0 + 10, y, (effects ? kEffectNames : kPictureNames)[i][tongue], k ? grey : white);
      hd2d::Text(pixels, width, x0 + w - 10 - (int)strlen(shown) * 6, y, shown, k ? grey : bright);
    }
    const Hd2dPrefs &p = g_hd2d_prefs;
    const char *does = effects ? g_row > kAll && g_row < kEffectsReset && !Hd2d_IsOn(2) ? T("ERST ALLE EFFEKTE EINSCHALTEN", "TURN ON ALL EFFECTS FIRST") : kEffectHelp[g_row][tongue] : (g_row == kTubeShape || g_row == kTubeFine) && !p.tube ? T("ERST DIE R\\HRE EINSCHALTEN", "TURN ON THE TUBE FIRST") : g_row >= kTune && g_row < kSharp && !p.tv ? T("ERST DAS TV-SIGNAL EINSCHALTEN", "TURN ON THE TV SIGNAL FIRST") : kPictureHelp[g_row][tongue];
    hd2d::Text(pixels, width, x0 + (w - (int)strlen(does) * 6) / 2, y0 + 38, does, grey);
    return;
  }
  const int rows = g_page ? 13 : (int)kRows, step = g_page ? 10 : 9, w = 224, h = rows * step + 32, x0 = (width - w) / 2, y0 = (height - h) / 2;
  frame(x0, y0, w, h, 14);
  const char *title = g_page ? T("TASTEN", "KEYS") : T("EINSTELLUNGEN", "SETTINGS");
  hd2d::Text(pixels, width, x0 + (w - (int)strlen(title) * 6) / 2, y0 + 4, title, bright);
  for (int i = 0; i < rows; i++) {
    const int y = y0 + 19 + i * step;
    const bool here = i == g_row;
    char value[40] = "";
    if (!g_page) ValueOf(i, value, sizeof(value));
    else if (i < 12) KeyText(i, value, sizeof(value));
    if (here) for (int k = g_page ? -2 : -1; k < (g_page ? 9 : 8); k++) for (int x = 4; x < w - 4; x++) pixels[(y + k) * width + x0 + x] = bar;
    if (here && g_wait >= 0) snprintf(value, sizeof(value), "%s", g_taken ? T("SCHON BELEGT", "ALREADY USED") : T("TASTE DR]CKEN", "PRESS A KEY"));
    hd2d::Text(pixels, width, x0 + 10, y, (g_page ? kControls[i] : kNames[i])[tongue], here ? white : grey);
    hd2d::Text(pixels, width, x0 + w - 10 - (int)strlen(value) * 6, y, value, here ? bright : grey);
  }
  const char *told = Hd2d_TextShown(), *help = told ? told : !g_page && g_row == kGame ? Hd2dLanguage_Others() ? T("WEITERE: ROM INS FENSTER ZIEHEN", "MORE: DROP A ROM ONTO THE WINDOW") : T("ANDERE: ROM INS FENSTER ZIEHEN", "OTHERS: DROP A ROM ONTO THE WINDOW") : g_wait >= 0 ? T("ESC: DOCH NICHT", "ESC: KEEP IT") : g_page ? T("ENTER: NEUE TASTE   ESC: ZUR]CK", "ENTER: NEW KEY   ESC: BACK") : T("PFEILE: [NDERN   ESC: SCHLIESSEN", "ARROWS: CHANGE   ESC: CLOSE");
  hd2d::Text(pixels, width, x0 + (w - (int)strlen(help) * 6) / 2, y0 + h - 10, help, colour(0x80, 0x80, 0x90));
}
