// How it works
//   The test plays short blocks, each at a different distance per full turn (cm/360). The player isn't told which.
//   Every block measures three skills: wide flicks and small corrections (Fitts throughput: difficulty of
//   the shot in bits, divided by the time from first movement to the hit, with a time cost per miss),
//   and tracking (share of time on target). The first shots after each change are practice and don't count.
//   Five sensitivities are played in random order and then in reverse, so getting better or tired during the
//   test cancels out. A Bayesian curve is fitted to all blocks, and it picks the next sensitivities to try,
//   closest to where the best one probably is. The answer is weighted by what the chosen game asks for.
//   The starting assumption, a wide flat optimum around 20 to 80 cm, comes from Boudaoud, Spjut and Kim (NVIDIA, 2022).
#include "tune.h"
#include <fstream>
#include <sstream>
#include <filesystem>
#include <thread>
#include <mutex>
#include <random>
#include <ctime>
namespace fs = std::filesystem;

const Game GAMES[] = {
  {"Valorant", 0.07, 3, 103, {.35f, .55f, .10f}, "Valorant is mostly small corrections and first shots."},
  {"CS2", 0.022, 3, 106.26f, {.35f, .50f, .15f}, "CS2 is mostly small corrections and first shots."},
  {"Overwatch 2", 0.0066, 2, 103, {.25f, .20f, .55f}, "Overwatch 2 is mostly tracking."},
  {"Rainbow Six Siege", 0.00572958, 1, 0, {.35f, .50f, .15f}, "Siege is mostly small corrections and first shots."},
  {"Apex Legends", 0.022, 2, 0, {.20f, .20f, .60f}, "Apex is mostly tracking."},
  {"Fortnite", 0.005555, 1, 0, {.35f, .25f, .40f}, "Fortnite mixes wide flicks and tracking."},
  {"Call of Duty", 0.0066, 2, 0, {.25f, .30f, .45f}, "Call of Duty leans on tracking and quick corrections."},
  {"Minecraft", 0, 0, 0, {.25f, .20f, .55f}, "Minecraft fights are mostly tracking."},
};
const int GAME_COUNT = 8;
double degFor(int g, double s) { if (GAMES[g].yaw > 0) return GAMES[g].yaw * s; double f = clampv(s, 0.0, 200.0) / 200 * .6 + .2; return f * f * f * 8 * .15; }   // Minecraft's percentage is not linear
double sensFor(int g, double d) { if (GAMES[g].yaw > 0) return d / GAMES[g].yaw; return clampv((std::cbrt(d / 1.2) - .2) / .6 * 200, 0.0, 200.0); }
std::string sensText(int g, double s) { char b[32]; snprintf(b, 32, "%.*f%s", GAMES[g].decimals, s, GAMES[g].yaw > 0 ? "" : "%"); return b; }

/* ---------- Looking at the computer ---------- */
static Detected det; static std::mutex detLock; static std::thread detThread;
Detected detected() { std::lock_guard<std::mutex> l(detLock); return det; }
static std::string run(const std::string& c) { std::string o; FILE* p = popen((c + " 2>/dev/null").c_str(), "r"); if (!p) return o; char b[512]; while (fgets(b, 512, p)) o += b; pclose(p); return o; }
static std::string slurp(const fs::path& p) { std::ifstream f(p); std::stringstream s; s << f.rdbuf(); return s.str(); }
static double quoted(const std::string& s, const std::string& key) { size_t p = s.find("\"" + key + "\""); if (p == std::string::npos) return 0; p = s.find('"', p + key.size() + 2); return p == std::string::npos ? 0 : std::strtod(s.c_str() + p + 1, nullptr); }
struct Dev { std::string name, id, sys, ev; bool isVirtual; int score; };
std::vector<Dev> parseDevices(const std::string& text) {   // the format of /proc/bus/input/devices
  std::vector<Dev> v; std::stringstream s(text); std::string l; Dev d{}; bool rel = false, mouse = false, touch = false; auto flush = [&] { std::string n = d.name; for (char& c : n) c = tolower(c); if (n.find("touchpad") != std::string::npos || n.find("trackpoint") != std::string::npos || n.find("keyboard") != std::string::npos) touch = true; if (rel && mouse && !touch) { d.isVirtual = d.sys.find("/virtual/") != std::string::npos; v.push_back(d); } d = Dev{}; rel = mouse = touch = false; };
  while (std::getline(s, l)) {
    if (l.empty()) { flush(); continue; }
    if (l[0] == 'I') { char bus[8] = "", a[8] = "", b[8] = ""; sscanf(l.c_str(), "I: Bus=%4s Vendor=%4s Product=%4s", bus, a, b); d.id = std::string(a) + ":" + b; d.score = !strcmp(bus, "0003") ? 3 : !strcmp(bus, "0005") ? 2 : 1; }
    else if (l.rfind("N: Name=\"", 0) == 0) d.name = l.substr(9, l.size() - 10); else if (l.rfind("S: Sysfs=", 0) == 0) d.sys = l.substr(9);
    else if (l.rfind("H: Handlers=", 0) == 0) { mouse = l.find("mouse") != std::string::npos; size_t e = l.find("event"); if (e != std::string::npos) { d.ev = l.substr(e, l.find(' ', e) - e); } }
    else if (l.rfind("B: REL=", 0) == 0) rel = (std::strtoul(l.c_str() + 7, nullptr, 16) & 3) == 3;
  }
  flush(); return v;
}
static void detect() {
  Detected d; auto devs = parseDevices(slurp("/proc/bus/input/devices")); const Dev* m = nullptr;
  for (auto& q : devs) if (!q.isVirtual && (!m || q.score > m->score)) m = &q;
  for (auto& q : devs) { if (q.isVirtual && m && q.id == m->id) d.rawAccel = true; if (!q.isVirtual && m && &q != m && q.name != m->name) d.others.push_back(q.name); }
  if (m) { d.mouse = m->name; d.id = m->id; }
  std::error_code e; const char* h = getenv("HOME"); std::string home = h ? h : "";
  // The speed the mouse is really set to, from whichever driver or tool knows it
  for (auto& f : fs::directory_iterator("/sys/bus/hid/drivers/razermouse", e)) { std::string t = slurp(f.path() / "dpi"); int v = atoi(t.c_str()); if (v >= 100) { d.dpi = v; d.dpiFrom = "the Razer driver"; } }
  if (!d.dpi) { std::stringstream s(run("timeout 4 ratbagctl list")); std::string l; while (std::getline(s, l)) { size_t c = l.find(':'); if (c == std::string::npos || l.find(' ') < c) continue; std::string t = run("timeout 4 ratbagctl '" + l.substr(0, c) + "' dpi get"); size_t k = t.find_first_of("0123456789"); int v = k == std::string::npos ? 0 : atoi(t.c_str() + k); if (v >= 100 && v <= 40000) { d.dpi = v; d.dpiFrom = "your mouse"; break; } } }
  if (!d.dpi) { std::string y = slurp(home + "/.config/solaar/config.yaml"); size_t p = y.find("\n  dpi: "); if (p != std::string::npos) { int v = atoi(y.c_str() + p + 8); if (v >= 100) { d.dpi = v; d.dpiFrom = "Solaar"; } } }
  if (m && !m->ev.empty()) { std::string u = run("timeout 4 udevadm info -q property -n /dev/input/" + m->ev); size_t p = u.find("MOUSE_DPI="); if (p != std::string::npos) d.dpiSteps = u.substr(p + 10, u.find('\n', p) - p - 10); }
  // CS2 keeps the sensitivity in the newest of a few files under the Steam account
  fs::file_time_type newest{}; for (std::string r : {"/.local/share/Steam", "/.steam/steam", "/.steam/root", "/.var/app/com.valvesoftware.Steam/.local/share/Steam"}) for (auto& a : fs::directory_iterator(home + r + "/userdata", e)) { std::error_code e2;
    for (auto it = fs::recursive_directory_iterator(a.path() / "730", fs::directory_options::skip_permission_denied, e2); !e2 && it != fs::recursive_directory_iterator(); it.increment(e2)) { std::string n = it->path().filename().string(); std::error_code e3; if (it->file_size(e3) > 4000000 || e3) continue;
      if (n.find("convars") != std::string::npos && n.find(".vcfg") != std::string::npos) { double v = quoted(slurp(it->path()), "sensitivity"); auto t = it->last_write_time(e3); if (v > 0 && v < 100 && (!d.cs2Sens || t > newest)) { d.cs2Sens = v; newest = t; } }
      if (n == "cs2_video.txt") { std::string t = slurp(it->path()); int w = (int)quoted(t, "setting.defaultres"), hh = (int)quoted(t, "setting.defaultresheight"); if (w && hh) d.cs2Res = std::to_string(w) + "×" + std::to_string(hh); } } }
  std::string mc = slurp(home + "/.minecraft/options.txt"); size_t p = mc.find("mouseSensitivity:"); if (p != std::string::npos) d.mcSens = clampv(std::strtod(mc.c_str() + p + 17, nullptr) * 200, 0.0, 200.0);
  // The fastest rate the built-in or connected screen says it supports, from its own description
  for (auto& c : fs::directory_iterator("/sys/class/drm", e)) { std::string en = slurp(c.path() / "enabled"); if (en.rfind("enabled", 0)) continue; std::string b = slurp(c.path() / "edid"); if (b.size() < 128) continue; auto u = [&](int i) { return (int)(unsigned char)b[i]; };
    for (int o = 54; o < 126; o += 18) { int clk = u(o) | u(o + 1) << 8; double hz = 0; if (clk) { int ht = u(o + 2) + (u(o + 4) >> 4 << 8) + u(o + 3) + ((u(o + 4) & 15) << 8), vt = u(o + 5) + (u(o + 7) >> 4 << 8) + u(o + 6) + ((u(o + 7) & 15) << 8); if (ht && vt) hz = clk * 10000.0 / ht / vt; } else if (u(o + 3) == 0xfd) hz = u(o + 6) + (u(o + 4) & 2 ? 255 : 0); if (hz < 600) d.panelHz = std::max(d.panelHz, hz); } }
  d.done = true; std::lock_guard<std::mutex> l(detLock); det = d;
}
void detectAsync() { waitDetect(); detThread = std::thread(detect); }
void waitDetect() { if (detThread.joinable()) detThread.join(); }

/* ---------- The curve ---------- */
// For each skill, log performance = level of that run + drift during the run + a·x + b·x², with b expected to be slightly negative.
struct Post { int n = 0; std::vector<double> mean, chol; };                         // chol: lower factor of the precision matrix
static Post posterior(const std::vector<Obs>& all) {
  std::vector<int> rs; for (auto& o : all) if (std::find(rs.begin(), rs.end(), o.run) == rs.end()) rs.push_back(o.run); if (rs.size() > 14) rs.erase(rs.begin(), rs.end() - 14);
  int G = rs.size(), n = 6 + G * 6; Post p; p.n = n; std::vector<double> A(n * n), b(n), pm(n), ps(n); double nowDay = std::time(nullptr) / 86400.0;
  for (int k = 0; k < 3; k++) { pm[k * 2] = 0; ps[k * 2] = .09; pm[k * 2 + 1] = -.06; ps[k * 2 + 1] = .035; } for (int i = 6; i < n; i += 2) { ps[i] = 10; ps[i + 1] = .04; }
  for (int i = 0; i < n; i++) { A[i * n + i] = 1 / (ps[i] * ps[i]); b[i] = pm[i] / (ps[i] * ps[i]); }
  for (auto& o : all) { auto it = std::find(rs.begin(), rs.end(), o.run); if (it == rs.end()) continue; int g = 6 + ((int)(it - rs.begin()) * 3 + o.skill) * 2; double w = std::pow(.5, std::max(0.0, nowDay - o.at / 86400) / 30) / (o.se * o.se + .03 * .03); int id[4] = {o.skill * 2, o.skill * 2 + 1, g, g + 1}; double v[4] = {o.x, (double)o.x * o.x, 1, o.t}; for (int i = 0; i < 4; i++) { b[id[i]] += w * v[i] * o.y; for (int j = 0; j < 4; j++) A[id[i] * n + id[j]] += w * v[i] * v[j]; } }
  for (int i = 0; i < n; i++) for (int j = 0; j <= i; j++) { double s = A[i * n + j]; for (int k = 0; k < j; k++) s -= A[i * n + k] * A[j * n + k]; A[i * n + j] = i == j ? std::sqrt(std::max(s, 1e-12)) : s / A[j * n + j]; }
  std::vector<double> y(n); for (int i = 0; i < n; i++) { double s = b[i]; for (int k = 0; k < i; k++) s -= A[i * n + k] * y[k]; y[i] = s / A[i * n + i]; } p.mean.resize(n); for (int i = n - 1; i >= 0; i--) { double s = y[i]; for (int k = i + 1; k < n; k++) s -= A[k * n + i] * p.mean[k]; p.mean[i] = s / A[i * n + i]; }
  p.chol = A; return p;
}
static void draw6(const Post& p, std::mt19937_64& r, double* o) {
  std::normal_distribution<double> N; std::vector<double> z(p.n); for (int tries = 0; tries < 40; tries++) { for (int i = p.n - 1; i >= 0; i--) { double s = N(r); for (int k = i + 1; k < p.n; k++) s -= p.chol[k * p.n + i] * z[k]; z[i] = s / p.chol[i * p.n + i]; } bool good = true; for (int k = 0; k < 6; k++) { o[k] = p.mean[k] + z[k]; if (k & 1 && o[k] > -.004) good = false; } if (good) return; }
  for (int k = 1; k < 6; k += 2) o[k] = std::min(o[k], -.004);
}
static double peak(double a, double b) { return clampv(-a / (2 * std::min(b, -.004)), X_LO, X_HI); }
static void combine(const double* c, int g, double& a, double& b) { a = b = 0; for (int k = 0; k < 3; k++) { a += GAMES[g].w[k] * c[k * 2]; b += GAMES[g].w[k] * c[k * 2 + 1]; } }
Fit fitObs(const std::vector<Obs>& o, int game, double xn, uint64_t seed) {
  Fit f; if (o.empty()) return f; Post p = posterior(o); double a, b; combine(p.mean.data(), game, a, b); f.best = peak(a, b); for (int k = 0; k < 3; k++) f.skillBest[k] = peak(p.mean[k * 2], p.mean[k * 2 + 1]); for (auto& q : o) f.has[q.skill] = true; f.blocks = o.size();
  auto U = [](double a, double b, double x) { return a * x + b * x * x; }; std::mt19937_64 r(seed); const int M = 1500; std::vector<double> pk; double cs[61] = {}, cq[61] = {}; int better = 0;
  for (int m = 0; m < M; m++) { double c[6], sa, sb; draw6(p, r, c); combine(c, game, sa, sb); pk.push_back(peak(sa, sb)); better += U(sa, sb, f.best) > U(sa, sb, xn); for (int i = 0; i < 61; i++) { double x = X_LO + (X_HI - X_LO) * i / 60, v = std::exp(U(sa, sb, x) - U(sa, sb, f.best)); cs[i] += v; cq[i] += v * v; } }
  std::sort(pk.begin(), pk.end()); f.lo = pk[M / 10]; f.hi = pk[M * 9 / 10]; f.pBetter = (double)better / M; f.gain = std::exp(U(a, b, f.best) - U(a, b, clampv(xn, X_LO, X_HI))) - 1; for (int i = 0; i < 61; i++) { double x = X_LO + (X_HI - X_LO) * i / 60; f.curve[i] = std::exp(U(a, b, x) - U(a, b, f.best)); double mu = cs[i] / M; f.band[i] = std::sqrt(std::max(0.0, cq[i] / M - mu * mu)); } f.ok = true; return f;
}
double Fit::at(double x) const { double i = clampv((x - X_LO) / (X_HI - X_LO) * 60, 0.0, 59.999); int k = (int)i; return curve[k] + (curve[k + 1] - curve[k]) * (i - k); }
double thompson(const std::vector<Obs>& o, int game, uint64_t seed) { Post p = posterior(o); std::mt19937_64 r(seed); double c[6], a, b; draw6(p, r, c); combine(c, game, a, b); return peak(a, b); }

namespace tune {
std::vector<Obs> obs; Fit fit; double testDeg = 0;
static const char* FILE_ = "tuning.csv";
void load() { obs.clear(); std::ifstream f(dataPath(FILE_)); std::string l; while (std::getline(f, l)) { Obs o; if (sscanf(l.c_str(), "%lf,%d,%d,%f,%f,%f,%f,%f,%f,%d", &o.at, &o.run, &o.skill, &o.x, &o.y, &o.se, &o.t, &o.overshoot, &o.fixes, &o.n) == 10 && o.skill >= 0 && o.skill < 3 && std::isfinite(o.y) && std::isfinite(o.x) && o.se > 0) obs.push_back(o); } refit(); }
static void save(const std::vector<Obs>& v) { std::ofstream f(dataPath(FILE_), std::ios::app); for (auto& o : v) { char b[200]; snprintf(b, 200, "%.0f,%d,%d,%.5f,%.5f,%.5f,%.3f,%.4f,%.3f,%d\n", o.at, o.run, o.skill, o.x, o.y, o.se, o.t, o.overshoot, o.fixes, o.n); f << b; } }
void clear() { obs.clear(); fit = Fit(); std::error_code e; fs::rename(dataPath(FILE_), dataPath("tuning-deleted.csv"), e); }
double xNow() { return xOf(cmFromDeg(degFor(S.game, S.sens), S.dpi)); }
void refit() { fit = fitObs(obs, S.game, xNow()); }
int nextRun() { int m = 0; for (auto& o : obs) m = std::max(m, o.run); return m + 1; }

/* ---------- The path of the aim, for each shot ---------- */
struct P { double t, y, p; }; static std::vector<P> path;
void motion(double t) { if (path.size() < 60000) path.push_back({t, aim.yaw, aim.pitch}); }
struct Shot { double id = 0, time = 0, overshoot = 1; int fixes = 0; bool ok = false; };
static double wrap(double a) { return std::atan2(std::sin(a), std::cos(a)); }
// Start of the shot (from), where the target was, when it was hit. Finds the first movement and how far the first swing went.
static Shot analyse(double t0, double y0, double p0, double ty, double tp, double width, double t1, int misses) {
  for (auto& q : path) { if (q.t > t0) break; y0 = q.y; p0 = q.p; }                // where the aim really was when the target showed
  Shot s; double dx = wrap(ty - y0) * std::cos((tp + p0) / 2), dy = tp - p0, D = std::hypot(dx, dy); if (D < width * .55 || t1 - t0 < 60) return s;
  s.id = std::log2(D / width + 1); double on = t0; std::vector<double> bins; const double B = 8; int n = (int)((t1 - t0) / B) + 1; bins.assign(std::min(n, 500), 0); double py = y0, pp = p0, along = 0; std::vector<double> pos(bins.size(), 0);
  for (auto& q : path) { if (q.t < t0) continue; if (q.t > t1) break; double mx = wrap(q.y - py) * std::cos(q.p), my = q.p - pp; py = q.y; pp = q.p; double a = (mx * dx + my * dy) / D; along += a; int i = clampv((int)((q.t - t0) / B), 0, (int)bins.size() - 1); bins[i] += a; for (int j = i; j < (int)pos.size() && j <= i; j++) pos[j] = along; }
  for (size_t i = 1; i < pos.size(); i++) if (bins[i] == 0) pos[i] = pos[i - 1];
  for (size_t i = 0; i < pos.size(); i++) if (pos[i] > D * .04) { on = t0 + i * B; break; }
  std::vector<double> v(bins.size()); for (size_t i = 0; i < v.size(); i++) { double a = 0; int c = 0; for (int j = -2; j <= 2; j++) if (i + j < v.size()) { a += bins[i + j]; c++; } v[i] = a / c; }
  double pk = 0; size_t ip = 0; for (size_t i = 0; i < v.size(); i++) if (v[i] > pk) { pk = v[i]; ip = i; } size_t e = ip; while (e + 1 < v.size() && v[e] > pk * .12) e++; if (pk > 0) s.overshoot = clampv(pos[e] / D, 0.2, 2.0);
  bool up = false; for (size_t i = e; i < v.size(); i++) { double m = std::fabs(v[i]); if (!up && m > pk * .10) { up = true; s.fixes++; } else if (up && m < pk * .04) up = false; }
  s.time = std::max(90.0, t1 - on) + 300 * misses; s.ok = true; return s;
}
struct Bag { std::vector<double> y; double ov = 0, fx = 0; void add(const Shot& s) { y.push_back(std::log(s.id / (s.time / 1000))); ov += s.overshoot; fx += s.fixes; }
  bool out(Obs& o) const { int n = y.size(); if (n < 4) return false; std::vector<double> q = y; std::sort(q.begin(), q.end()); int c = n >= 6 ? 1 : 0; double m = 0, v = 0; for (int i = c; i < n - c; i++) m += q[i]; m /= n - 2 * c; for (double k : y) v += (k - m) * (k - m); o.y = m; o.se = std::max(.05, std::sqrt(v / (n - 1) / n)); o.overshoot = ov / n; o.fixes = fx / n; o.n = n; return true; } };

/* ---------- The guided test ---------- */
enum Drill { BANNER, PRACTICE, FLICKS, MICRO, TRACK_, DONE };
static std::vector<double> plan; static std::vector<Obs> fresh; static int block, total, runId, count, missBase; static Drill drill; static double blockX, drillT, shotT0, shotY0, shotP0, onT, trT, playT; static Bag bagF, bagM; static std::vector<std::pair<double, double>> setF, setM; static float mx, my, ma, mt; static bool warm; static uint64_t seedBase = 7;
static const int EXTRA = 6, NF = 9, NM = 9;
double progress() { double in = drill == BANNER ? 0 : drill == PRACTICE ? .08 : drill == FLICKS ? .15 + .35 * count / NF : drill == MICRO ? .5 + .2 * count / NM : .7 + .3 * drillT / 8; return clampv((block + in) / std::max(1, total), 0.0, 1.0); }
static Target* place(Session& s, double yaw, double pitch, float dist, double radiusDeg) { V3 d = aimDir(yaw, pitch); Target* q = nullptr; for (auto& t : s.t) if (!t.on) { q = &t; break; } if (!q) return nullptr; *q = Target(); q->on = true; q->x = d.x * dist; q->y = EYE + d.y * dist; q->z = d.z * dist; q->r = q->r0 = dist * std::tan(radiusDeg * RAD); return q; }
static void shuffle(std::vector<std::pair<double, double>>& v) { for (size_t i = v.size(); i > 1; i--) std::swap(v[i - 1], v[(int)(rnd() * i) % i]); }
// Next target at a set distance from where the aim is now, turning back towards the middle when it gets far out
static void nextShot(Session& s, double now, std::pair<double, double> c, double rad) {
  double y = wrap(aim.yaw), ang = c.second * RAD, D = c.first * RAD, best = 1e9, by = 0, bp = 0; for (double a : {ang, PI - ang, -ang, PI + ang}) { double ny = y + std::cos(a) * D, np = aim.pitch + std::sin(a) * D * .6, cost = std::pow(std::max(0.0, std::fabs(ny) - 30 * RAD), 2) * 40 + std::pow(std::max(0.0, np - 13 * RAD), 2) * 400 + std::pow(std::max(0.0, -4 * RAD - np), 2) * 400 + rnd() * .02; if (cost < best) { best = cost; by = ny; bp = np; } }
  bp = clampv(bp, -5.0 * RAD, 14.0 * RAD); by = clampv(by, -46.0 * RAD, 46.0 * RAD); float dist = std::min(11.5f, 7.0f / std::max(.05f, (float)std::fabs(std::sin(by)))); place(s, by, bp, dist, rad); shotT0 = 0; shotY0 = aim.yaw; shotP0 = aim.pitch; missBase = s.missed;
}
static void setSens() { testDeg = degFromCm(cmOf(blockX), S.dpi); }
static void startBlock(Session& s) {
  for (auto& t : s.t) t.on = false; blockX = plan[block]; warm = block == 0; setSens(); drill = BANNER; drillT = 0; count = 0; bagF = bagM = Bag(); onT = trT = 0; path.clear();
  setF.clear(); setM.clear(); for (int i = 0; i < NF; i++) setF.push_back({11.0 + 29.0 * i / (NF - 1), rnd(-22, 22)}); for (int i = 0; i < NM; i++) setM.push_back({2.4 + 4.8 * i / (NM - 1), rnd(-70, 70)}); shuffle(setF); shuffle(setM);
}
void begin(Session& s) {
  double c = clampv(xNow(), X_LO + .15, X_HI - .15), mid = clampv(c * .75, -.55, .45); std::vector<double> l; for (double o : {-.8, -.4, 0., .4, .8}) l.push_back(clampv(mid + o, X_LO, X_HI)); for (int i = 4; i > 0; i--) std::swap(l[i], l[(int)(rnd() * (i + 1)) % (i + 1)]);
  plan = {c}; plan.insert(plan.end(), l.begin(), l.end()); plan.insert(plan.end(), l.rbegin(), l.rend()); total = plan.size() + EXTRA; block = 0; fresh.clear(); runId = nextRun(); playT = 0; seedBase = SDL_GetTicksNS(); aim.yaw = aim.pitch = 0; startBlock(s);
}
void resumeBlock(Session& s) { if (block < (int)plan.size()) startBlock(s); }
static void endBlock(Session& s) {
  double at = std::time(nullptr); if (!warm) { Obs o; o.at = at; o.run = runId; o.x = blockX; o.t = playT / 60; std::vector<Obs> add; o.skill = 0; if (bagF.out(o)) add.push_back(o); o.skill = 1; if (bagM.out(o)) add.push_back(o); if (trT > 3) { double a = onT / trT; o.skill = 2; o.y = std::log(a + .05); o.se = .09; o.overshoot = o.fixes = 0; o.n = (int)(trT * 10); add.push_back(o); } fresh.insert(fresh.end(), add.begin(), add.end()); }
  block++; std::vector<Obs> all = obs; all.insert(all.end(), fresh.begin(), fresh.end());
  if (block >= (int)plan.size() && block < total) {                // plan used up: ask the curve where to look next
    double prev = plan.back(), x = prev; for (int i = 0; i < 12 && std::fabs(x - prev) < .12; i++) x = thompson(all, S.game, seedBase + block * 31 + i); if (std::fabs(x - prev) < .12) x = clampv(prev + (rnd() < .5f ? -.2 : .2), X_LO, X_HI); double lo = 9, hi = -9; for (double q : plan) { lo = std::min(lo, q); hi = std::max(hi, q); } plan.push_back(clampv(x, lo - .35, hi + .35));
  }
  if (all.size() > 5) fit = fitObs(all, S.game, xNow()); if (block >= total) { drill = DONE; s.over = true; return; } startBlock(s);
}
void step(Session& s, double dt, double now) {
  drillT += dt; playT += dt; Target* q = nullptr; for (auto& t : s.t) if (t.on) { q = &t; break; } if (q && !shotT0) { shotT0 = now; }
  switch (drill) {
    case BANNER: if (drillT > 1.1) { drill = PRACTICE; count = 0; nextShot(s, now, {rnd(9, 16), rnd(-20, 20)}, 1.5); } break;
    case PRACTICE: case FLICKS: case MICRO: if (q && shotT0 && now - shotT0 > 4000) { q->on = false; killed(s, *q, -1); } break;     // nobody should be stuck on one target
    case TRACK_: {
      if (!q) { q = place(s, clampv((double)wrap(aim.yaw), -20 * RAD * 1.0, 20 * RAD * 1.0), 4 * RAD, 11.5f, 1.55); if (!q) break; mx = q->x; my = q->y; ma = rnd(0, 6.28f); mt = 0; }
      if ((mt -= dt) <= 0) { mt = rnd(.7f, 1.5f); ma = std::atan2(2.3f - my, -mx) + rnd(-1.25f, 1.25f); } float v = 3.2f; q->vx += (std::cos(ma) * v - q->vx) * std::min(1.0, dt * 5); q->vy += (std::sin(ma) * v * .55f - q->vy) * std::min(1.0, dt * 5); mx = clampv(mx + q->vx * (float)dt, -6.f, 6.f); my = clampv(my + q->vy * (float)dt, .8f, 3.8f); q->x = mx; q->y = my; q->hp = 1;
      bool on = s.cast(aimDir(aim.yaw, aim.pitch)) == q; if (on) q->flash = std::max(q->flash, .16f); s.onTarget = on; if (drillT > 1.2) { trT += dt; if (on) onT += dt; } if (drillT > 8) { q->on = false; endBlock(s); } break; }
    case DONE: break;
  }
}
void killed(Session& s, const Target& t, double now) {
  bool timeout = now < 0; if (timeout) now = shotT0 + 4000; V3 c{t.x, t.y - EYE, t.z}; double ty = std::atan2(-c.x, -c.z), tp = std::atan2(c.y, std::hypot(c.x, c.z)), w = 2 * std::asin(std::min(.99f, t.r / len(c)));
  Shot sh = shotT0 ? analyse(shotT0, shotY0, shotP0, ty, tp, w, now, s.missed - missBase) : Shot(); count++;
  if (drill == PRACTICE) { if (count >= (warm ? 6 : 3)) { drill = FLICKS; count = 0; } } else if (drill == FLICKS) { if (sh.ok) bagF.add(sh); if (count >= NF) { drill = MICRO; count = 0; } } else if (drill == MICRO) { if (sh.ok) bagM.add(sh); if (count >= NM) { drill = TRACK_; drillT = 0; path.clear(); for (auto& q : s.t) q.on = false; return; } }
  if (path.size() > 20000) path.erase(path.begin(), path.begin() + 10000); for (auto& q : s.t) q.on = false;
  if (drill == PRACTICE) nextShot(s, now, {rnd(9, 16), rnd(-20, 20)}, 1.5); else if (drill == FLICKS) nextShot(s, now, setF[count], 1.15); else nextShot(s, now, setM[count], .5);
}
bool tracking() { return drill == TRACK_; }
Hud hud() { Hud h; h.block = std::min(block + 1, total); h.total = total; h.banner = drill == BANNER; const char* l[] = {"New sensitivity", "Get used to it", "Big flicks", "Small corrections", "Stay on it", ""}; h.label = warm && drill <= PRACTICE ? "Warm up" : l[drill]; h.note = drill == TRACK_ ? "No need to click" : drill == BANNER ? (warm ? "This is the one you use now" : "The number stays hidden so it can't sway you") : drill == PRACTICE ? "These don't count" : "Fast and clean"; if (fresh.size() >= 12) { h.lo = cmOf(fit.lo); h.hi = cmOf(fit.hi); } return h; }
void finish(bool keep) { testDeg = 0; path.clear(); if (keep && !fresh.empty()) { save(fresh); obs.insert(obs.end(), fresh.begin(), fresh.end()); } fresh.clear(); refit(); }

/* ---------- Tuning during normal runs ---------- */
// The run is split into stretches played as A B B A: the best guess so far, and one nearby. Only differences inside a run count.
static double cA, cB; static int cSeg; static Bag cF, cM; static double cOn, cFire, cAt, cYaw, cPitch, cSeen; static int cMiss; static std::vector<Obs> cObs; static bool coaching = false;
static double segLen(const Session& s) { return std::max(7.5, s.length / 8); }
static void coachFlush(Session& s, double end) { Obs o; o.at = std::time(nullptr); o.run = runId; o.x = xOf(cmFromDeg(testDeg, S.dpi)); o.t = end / 60; o.skill = 0; if (cF.out(o)) cObs.push_back(o); o.skill = 1; if (cM.out(o)) cObs.push_back(o); double f = s.fireTime - cFire; if (MODES[s.mode].track && f > 3) { o.skill = 2; o.y = std::log((s.onTime - cOn) / f + .05); o.se = .12; o.overshoot = o.fixes = 0; o.n = (int)(f * 10); cObs.push_back(o); } cF = cM = Bag(); cOn = s.onTime; cFire = s.fireTime; }
void coachBegin(Session& s) {
  coaching = S.coach && !s.demo && s.mode < 8; testDeg = 0; if (!coaching) return; cObs.clear(); runId = nextRun(); cA = clampv(xNow(), X_LO, X_HI); double t = obs.empty() ? cA + (rnd() < .5f ? -.25 : .25) : thompson(obs, S.game, SDL_GetTicksNS()); double d = clampv(t - cA, -.32, .32); if (std::fabs(d) < .12) d = d < 0 ? -.16 : .16; cB = clampv(cA + d, X_LO, X_HI);
  cSeg = 0; cF = cM = Bag(); cOn = cFire = 0; cAt = 0; path.clear(); testDeg = degFromCm(cmOf(cA), S.dpi);
}
void coachStep(Session& s, double now) {
  if (!coaching) return; if (!cAt) { cAt = now; cYaw = aim.yaw; cPitch = aim.pitch; cMiss = s.missed; } int g = (int)(s.elapsed / segLen(s)); if (g == cSeg || g >= 8) return; bool was = ((cSeg + 1) / 2) & 1, is = ((g + 1) / 2) & 1; cSeg = g; if (was == is) return;
  coachFlush(s, s.elapsed); testDeg = degFromCm(cmOf(is ? cB : cA), S.dpi); cAt = 0; cSeen = now + 1500;                   // the first moments after a change are practice
}
void coachKill(Session& s, const Target& t, double now) {
  if (!coaching || MODES[s.mode].track || !cAt) return; V3 c{t.x, t.y - EYE, t.z}; double ty = std::atan2(-c.x, -c.z), tp = std::atan2(c.y, std::hypot(c.x, c.z)), w = 2 * std::asin(std::min(.99f, t.r / len(c)));
  double from = std::max(cAt, t.life > 0 || s.mode == FLICK || s.mode == PRECISION ? t.seen : cAt); Shot sh = analyse(from, cYaw, cPitch, ty, tp, w, now, s.missed - cMiss); if (sh.ok && now > cSeen && now - from < 4000) (sh.id > 0 && std::hypot(wrap(ty - cYaw), tp - cPitch) < 8 * RAD ? cM : cF).add(sh); cAt = now; cYaw = aim.yaw; cPitch = aim.pitch; cMiss = s.missed; if (path.size() > 20000) path.erase(path.begin(), path.begin() + 10000);
}
double coachEnd(Session& s) {
  if (!coaching) { testDeg = 0; return 0; } coachFlush(s, s.elapsed); coaching = false; testDeg = 0; bool two = false; for (auto& o : cObs) two |= std::fabs(o.x - cObs[0].x) > .05; if (!two) return 0; save(cObs); obs.insert(obs.end(), cObs.begin(), cObs.end()); refit();
  double x = xNow(), to = x + clampv((fit.best - x) * .5, -.08, .08); if (std::fabs(to - x) < .008) return 0; double g = std::pow(10, GAMES[S.game].decimals), n = std::round(sensFor(S.game, degFromCm(cmOf(to), S.dpi)) * g) / g; if (n <= 0 || std::fabs(n - S.sens) < 1e-6) return 0; return n;   // small steps, so your hand can follow
}

void cancel() { coaching = false; testDeg = 0; path.clear(); }
std::vector<std::string> findings() {
  std::vector<std::string> o; if (!fit.ok) return o; double lowO = 0, hiO = 0, lowN = 0, hiN = 0, ov = 0, on = 0, fx = 0; for (auto& q : obs) if (q.skill == 0) { ov += q.overshoot; fx += q.fixes; on++; if (q.x < fit.best - .3) { lowO += q.overshoot; lowN++; } if (q.x > fit.best + .3) { hiO += q.overshoot; hiN++; } }
  char b[240]; if (on > 0) { double m = ov / on; if (m > 1.04) snprintf(b, 240, "Your first swing goes %.0f%% too far on big flicks. Start slowing down a little earlier.", (m - 1) * 100); else if (m < .9) snprintf(b, 240, "Your first swing covers %.0f%% of the way on big flicks, then you walk it in. Commit to the full distance.", m * 100); else snprintf(b, 240, "Your first swing lands at %.0f%% of the way, which is right where it should be.", m * 100); o.push_back(b); }
  if (lowN && hiN && std::fabs(lowO / lowN - hiO / hiN) > .05) { snprintf(b, 240, "On faster settings it reaches %.0f%%, on slower ones %.0f%%.", lowO / lowN * 100, hiO / hiN * 100); o.push_back(b); } return o;
}
}

std::vector<Obs> tuneFresh() { return tune::fresh; }
int parseDeviceTest() {
  auto v = parseDevices("I: Bus=0003 Vendor=046d Product=c08b Version=0111\nN: Name=\"Logitech G502 HERO\"\nS: Sysfs=/devices/pci0000:00/usb1/1-2/input/input7\nH: Handlers=mouse0 event5 \nB: REL=1943\n\n"
    "I: Bus=0018 Vendor=04f3 Product=30fa Version=0100\nN: Name=\"ELAN Touchpad\"\nS: Sysfs=/devices/x/input8\nH: Handlers=mouse1 event6 \nB: REL=3\n\n"
    "I: Bus=0003 Vendor=046d Product=c08b Version=0111\nN: Name=\"Logitech G502 HERO (Raw Accel)\"\nS: Sysfs=/devices/virtual/input/input30\nH: Handlers=mouse2 event20 \nB: REL=1943\n\n"
    "I: Bus=0003 Vendor=046d Product=c08b Version=0111\nN: Name=\"Logitech G502 HERO Keyboard\"\nS: Sysfs=/devices/usb/input9\nH: Handlers=sysrq kbd event7 \nB: REL=1040\n\n");
  return v.size() == 2 && !v[0].isVirtual && v[1].isVirtual && v[0].ev == "event5" && v[0].id == "046d:c08b";
}
