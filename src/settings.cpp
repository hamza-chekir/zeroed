#include "core.h"
#include "tune.h"
#include <fstream>
#include <sstream>
#include <filesystem>
Settings S;
const int LENGTHS[3] = {30, 60, 120};
double cmPer360(double dpi) { return cmFromDeg(degFor(S.game, S.sens), dpi); }
double degPerCount() { return tune::testDeg > 0 ? tune::testDeg : degFor(S.game, S.sens); }
const Col CROSS_COLORS[8] = {0xffffffff, 0x00ff9cff, 0x22e6ffff, 0xfff04aff, 0xff3d77ff, 0xff8a2bff, 0xb58cffff, 0x111111ff};
const Col TARGET_COLORS[8] = {0xff3d77ff, 0x22d3eeff, 0xffd23fff, 0x7cf29aff, 0xb58cffff, 0xff7a3dff, 0xf4f4f2ff, 0xff3b30ff};

static Item R(const char* k, const char* l, float* v, float lo, float hi, float st, const char* u = "", const char* h = "") { return {k, l, RANGE, v, nullptr, lo, hi, st, u, {}, h}; }
static Item T(const char* k, const char* l, int* v, const char* h = "") { return {k, l, TOGGLE, nullptr, v, 0, 1, 1, "", {}, h}; }
static Item P(const char* k, const char* l, int* v, std::vector<const char*> o, const char* h = "") { return {k, l, PICK, nullptr, v, 0, (float)o.size() - 1, 1, "", o, h}; }
static Item W(const char* k, const char* l, int* v) { return {k, l, SWATCH, nullptr, v, 0, 7, 1, "", {}, ""}; }
std::vector<Group> SCHEMA = {
  {"Mouse", {
    P("game", "Sensitivity from", &S.game, {"Valorant", "CS2", "Overwatch 2", "Rainbow Six Siege", "Apex Legends", "Fortnite", "Call of Duty", "Minecraft"}, "Type the same number you use in that game."),
    {"sens", "Sensitivity", NUMBER_LOG, &S.sens, nullptr, 0.01f, 200, 0.001f, "", {}, ""},
    R("dpi", "Mouse DPI", &S.dpi, 100, 6400, 50, "", "Only used for the distance below. It never changes your aim."),
    {"cm", "Distance for a full turn", READOUT, nullptr, nullptr, 0, 0, 0, "", {}, ""},
    R("vRatio", "Vertical ratio", &S.vRatio, 0.5f, 1.5f, 0.01f, "×"),
    T("invertY", "Invert vertical", &S.invertY),
    T("raw", "Ignore desktop acceleration", &S.raw, "On reads the mouse directly, as competitive games do."),
    T("coach", "Keep tuning while I play", &S.coach, "Tries small changes inside normal runs and moves you step by step to what scores best."),
    T("trackAuto", "Fire automatically in tracking modes", &S.trackAuto, "Off means you hold the button to fire."),
    {"mousetest", "Mouse test", ACTION, nullptr, nullptr, 0, 0, 0, "Test my mouse", {}, "Polling rate, input delay and your real DPI."}}},
  {"Crosshair", {
    P("ch", "Shape", &S.chStyle, {"Cross", "T", "Circle", "Dot only"}), R("ch", "Length", &S.chSize, 1, 30, 1, "px"), R("ch", "Gap", &S.chGap, 0, 20, 1, "px"), R("ch", "Thickness", &S.chThick, 1, 8, 1, "px"),
    T("ch", "Centre dot", &S.chDot), R("ch", "Outline", &S.chOutline, 0, 3, 1, "px"), R("ch", "Opacity", &S.chOpacity, 10, 100, 5, "%"), W("ch", "Colour", &S.chColor)}},
  {"Targets", {
    W("tColor", "Colour", &S.tColor), R("tSize", "Size", &S.tSize, 50, 200, 5, "%", "Runs at any size other than 100% are saved but never set a best score."),
    R("tSpeed", "Speed", &S.tSpeed, 50, 200, 5, "%", "Runs at any speed other than 100% are saved but never set a best score."),
    T("fx", "Hit marker", &S.marker), T("fx", "Damage numbers", &S.damage), T("fx", "Target break effect", &S.shards), T("fx", "Bullet marks on a miss", &S.impacts)}},
  {"Video", {
    R("fov", "Field of view", &S.fov, 70, 120, 1, "°", "Horizontal at 16:9, as in Valorant."),
    P("display", "Display", &S.display, {"Fullscreen", "Window"}, "Fullscreen has the least delay. F11 switches at any time."),
    P("limit", "Frame limit", &S.limit, {"Match monitor", "360", "500", "1000", "Unlimited"}, "More frames means a fresher picture. Lower it if the laptop gets hot."),
    T("vsync", "Vertical sync", &S.vsync, "Removes tearing but adds delay. Leave it off to train."),
    R("scale", "Resolution scale", &S.scale, 40, 150, 5, "%"), P("detail", "Range detail", &S.detail, {"Low", "Medium", "High"}),
    P("gpu", "Graphics card", &S.gpu, {"Automatic", "NVIDIA"}, "The game restarts when you change this."),
    T("fx", "Menu animations", &S.motion), T("fx", "Show weapon", &S.weapon), T("fx", "Tracers and muzzle flash", &S.tracers), T("fx", "Dust in the air", &S.dust),
    T("fx", "FPS counter", &S.showFps), T("fx", "Detailed performance readout", &S.perf)}},
  {"Audio", {
    R("vol", "Master volume", &S.vol, 0, 100, 1, "%"), P("hitSound", "Hit sound", &S.hitSound, {"Glass", "Tick", "Thock", "Bell"}), R("hitVol", "Hits", &S.hitVol, 0, 100, 1, "%"),
    R("missVol", "Misses", &S.missVol, 0, 100, 1, "%"), R("shotVol", "Shots", &S.shotVol, 0, 100, 1, "%"), R("uiVol", "Interface", &S.uiVol, 0, 100, 1, "%")}},
};

std::string dataPath(const char* name) {
  static std::string dir;
  if (dir.empty()) {
    const char* over = SDL_getenv("ZEROED_DATA");
    if (over) dir = std::string(over) + "/"; else { char* p = SDL_GetPrefPath("", "zeroed"); dir = p ? p : "./"; SDL_free(p); }
    std::error_code e; std::filesystem::create_directories(dir, e);
  }
  return dir + name;
}
// One line per setting, "group.label=value", so the file survives settings being added or moved.
static void each(const std::function<void(const std::string&, float*, int*, float, float)>& fn) {
  for (auto& g : SCHEMA) for (auto& it : g.items) if (it.f || it.i) fn(std::string(g.name) + "." + it.label, it.f, it.i, it.lo, it.hi);
  fn("menu.mode", nullptr, &S.mode, 0, 7); fn("menu.level", nullptr, &S.level, 0, 4); fn("menu.length", nullptr, &S.length, 0, 2);
}
void loadSettings() {
  std::ifstream f(dataPath("settings.txt")); std::string l; std::vector<std::pair<std::string, double>> kv;
  while (std::getline(f, l)) { size_t e = l.find('='); if (e == std::string::npos) continue; char* end; double v = std::strtod(l.c_str() + e + 1, &end); if (end != l.c_str() + e + 1 && std::isfinite(v)) kv.push_back({l.substr(0, e), v}); }
  each([&](const std::string& k, float* fv, int* iv, float lo, float hi) { for (auto& p : kv) if (p.first == k) { double v = clampv(p.second, (double)lo, (double)hi); if (fv) *fv = (float)v; else *iv = (int)std::lround(v); } });
}
void saveSettings() {
  std::string tmp = dataPath("settings.tmp"); { std::ofstream f(tmp); each([&](const std::string& k, float* fv, int* iv, float, float) { f << k << '=' << (fv ? *fv : (float)*iv) << '\n'; }); if (!f) return; }
  std::error_code e; std::filesystem::rename(tmp, dataPath("settings.txt"), e);
}
void resetGroup(int g) {
  static const Settings D; Settings& s = S; const char *base = (const char*)&s, *def = (const char*)&D;
  for (auto& it : SCHEMA[g].items) {
    if (it.f) *it.f = *(const float*)(def + ((const char*)it.f - base)); else if (it.i) *it.i = *(const int*)(def + ((const char*)it.i - base)); else continue;
    if (strcmp(it.key, "gpu")) settingChanged(it.key);
  }
}

/* ---------- Saved runs: one comma-separated line each ---------- */
std::vector<Run> runs;
template <class F> static void fields(Run& r, F f) { f(r.at); f(r.mode); f(r.level); f(r.length); f(r.custom); f(r.score); f(r.accuracy); f(r.shots); f(r.hits); f(r.missed); f(r.kills); f(r.expired); f(r.react); f(r.ttk); f(r.perMinute); f(r.seconds); f(r.bestStreak); f(r.peak); f(r.centre); f(r.onTime); f(r.fireTime); }
void loadRuns() {
  runs.clear(); std::ifstream f(dataPath("runs.csv")); std::string l;
  while (std::getline(f, l)) { std::stringstream s(l); std::string c; Run r; bool ok = true; fields(r, [&](auto& v) { if (!std::getline(s, c, ',')) { ok = false; return; } v = (std::decay_t<decltype(v)>)std::strtod(c.c_str(), nullptr); }); if (ok && r.mode >= 0 && r.mode < 8 && r.level >= 0 && r.level < 5) runs.push_back(r); }
}
bool addRun(const Run& r) {
  runs.push_back(r); std::ofstream f(dataPath("runs.csv"), std::ios::app); f.precision(12); Run c = r; bool first = true;
  fields(c, [&](auto& v) { if (!first) f << ','; first = false; f << v; }); f << '\n'; f.flush(); return (bool)f;
}
void clearRuns() { runs.clear(); std::error_code e; std::filesystem::rename(dataPath("runs.csv"), dataPath("runs-deleted.csv"), e); }
const Run* bestRun(int m, int l, int n) { const Run* b = nullptr; for (auto& r : runs) if (r.mode == m && r.level == l && r.length == n && !r.custom && (!b || r.score > b->score)) b = &r; return b; }
const Run* bestOfMode(int m) { const Run* b = nullptr; for (auto& r : runs) if (r.mode == m && !r.custom && (!b || r.score > b->score)) b = &r; return b; }
