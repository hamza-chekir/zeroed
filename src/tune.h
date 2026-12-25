// Finds the sensitivity a player aims best with. See tune.cpp for how.
#pragma once
#include "core.h"
struct Game { const char* name; double yaw; int decimals; float fov; float w[3]; const char* why; };   // fov 0: use the player's own. w: flicks, small corrections, tracking
extern const Game GAMES[]; extern const int GAME_COUNT;
double degFor(int game, double sens); double sensFor(int game, double deg); std::string sensText(int game, double sens);
inline double cmFromDeg(double deg, double dpi) { return 360 / deg / dpi * 2.54; }
inline double degFromCm(double cm, double dpi) { return 360 / (cm / 2.54 * dpi); }

/* What the computer can tell about the mouse and the games */
struct Detected {
  bool done = false; std::string mouse, id; bool rawAccel = false; int dpi = 0; std::string dpiFrom; std::string dpiSteps;
  double cs2Sens = 0; std::string cs2Res; double mcSens = 0; std::vector<std::string> others; double panelHz = 0;
};
Detected detected(); void detectAsync(); void waitDetect();

/* One measured stretch of play at one sensitivity */
struct Obs { double at = 0; int run = 0, skill = 0; float x = 0, y = 0, se = 0.1f, t = 0, overshoot = 0, fixes = 0; int n = 0; };   // x: octaves of cm per turn around 40 cm
inline double cmOf(double x) { return 40 * std::pow(2.0, x); } inline double xOf(double cm) { return std::log2(cm / 40); }
constexpr double X_LO = -1.5, X_HI = 1.2;                                          // 14 to 92 cm
struct Fit {
  bool ok = false; double best = 0, lo = 0, hi = 0, skillBest[3] = {}, gain = 0, pBetter = 0; int blocks = 0; bool has[3] = {}; double curve[61] = {}, band[61] = {};
  double at(double x) const;                                                       // performance relative to the best, 1 = best
};
Fit fitObs(const std::vector<Obs>& o, int game, double xNow, uint64_t seed = 1); double thompson(const std::vector<Obs>& o, int game, uint64_t seed);

namespace tune {
extern std::vector<Obs> obs; extern Fit fit; extern double testDeg;               // testDeg above 0 replaces the player's own setting
void load(); void clear(); void refit(); double xNow(); int nextRun();
void begin(Session& s); void step(Session& s, double dt, double now); void killed(Session& s, const Target& t, double now); void motion(double t); void resumeBlock(Session& s); void finish(bool keep);
struct Hud { int block = 0, total = 0; std::string label, note; double lo = 0, hi = 0; bool banner = false; }; Hud hud(); double progress(); bool tracking();
// Tuning during normal runs
void coachBegin(Session& s); void coachStep(Session& s, double now); void coachKill(Session& s, const Target& t, double now); double coachEnd(Session& s); void cancel();   // returns the new sensitivity, or 0
std::vector<std::string> findings();
}
