// zeroed --selftest: checks aim, hits, spawning and scoring without opening a window.
#include "core.h"
#include "tune.h"
#include <random>
#include <ctime>
static int ok = 0, bad = 0; static void check(const char* n, bool c) { c ? ok++ : bad++; printf("%s %s\n", c ? "ok  " : "FAIL", n); }
// A pretend player with a known best sensitivity plays the whole test through the real code.
std::vector<Obs> lastObs;
struct Bot { double peak[3], bend, noise; };
static double playTest(const Bot& b, int game, double startCm, uint64_t seed, Fit* out = nullptr) {
  static Session s; std::mt19937_64 r(seed); std::normal_distribution<double> N; std::uniform_real_distribution<double> U; S = Settings(); S.game = game; S.sens = sensFor(game, degFromCm(startCm, 800)); tune::obs.clear(); tune::fit = Fit(); s.demo = false; s.reset(TUNING, 1, 1e9); tune::begin(s); double clock = 1000; Target* cur = nullptr; double due = 0, y0 = 0, p0 = 0, from = 0, gx = 0, move = 0, over = 1; double tr = 0; bool on = false; int guard = 0;
  while (!s.over && guard++ < 400000) {
    clock += 4; Target* q = nullptr; for (auto& t : s.t) if (t.on) q = &t; double x = xOf(cmFromDeg(degPerCount(), 800)), fatigue = 1 + .02 * std::sin(clock / 60000);
    if (q && tune::tracking()) { double p = clampv(.62 * std::exp(-b.bend * std::pow(x - b.peak[2], 2) + b.noise * .5 * N(r)), .02, .98); if (clock > tr) { on = U(r) < p; tr = clock + 120; } aim.yaw = std::atan2(-q->x, -q->z) + (on ? 0 : .12); aim.pitch = std::atan2(q->y - EYE, std::hypot(q->x, q->z)); }
    else if (q) {
      double ty = std::atan2(-q->x, -q->z), tp = std::atan2(q->y - EYE, std::hypot(q->x, q->z)); if (q != cur || gx != q->x) { cur = q; gx = q->x; y0 = aim.yaw; p0 = aim.pitch; from = clock; double D = std::hypot(ty - y0, tp - p0), w = 2 * q->r / std::hypot(q->x, q->z); int k = D < 8 * RAD ? 1 : 0; double tpv = 6.5 * std::exp(-b.bend * std::pow(x - b.peak[k], 2) + b.noise * N(r)) * fatigue; move = 1000 * std::log2(D / w + 1) / tpv; due = from + 170 + move; over = 1 - .12 * x; }
      double a = clampv((clock - from - 170) / move, 0.0, 1.0), e = a < .6 ? over * (.5 - .5 * std::cos(a / .6 * PI)) : over + (1 - over) * (.5 - .5 * std::cos((a - .6) / .4 * PI)); aim.yaw = y0 + (ty - y0) * e; aim.pitch = p0 + (tp - p0) * e; tune::motion(clock); if (clock >= due) { aim.yaw = ty; aim.pitch = tp; tune::motion(clock); s.shoot(clock); cur = nullptr; }
    }
    s.step(.004, clock);
  }
  tune::obs.clear(); extern std::vector<Obs> tuneFresh(); auto f = tuneFresh(); lastObs = f; Fit ft = fitObs(f, game, xOf(startCm)); if (out) *out = ft; tune::finish(false); return ft.best;
}
// The same pretend player in ordinary runs, with tuning switched on
static double playNormal(const Bot& b, int game, double startCm, int runsN, uint64_t seed) {
  static Session s; std::mt19937_64 r(seed); std::normal_distribution<double> N; S = Settings(); S.game = game; S.coach = 1; S.sens = sensFor(game, degFromCm(startCm, 800)); tune::obs.clear(); tune::refit(); double clock = 1000;
  for (int k = 0; k < runsN; k++) {
    s.demo = false; s.reset(k % 3 == 2 ? FLICK : k % 3 ? MICROSHOT : GRIDSHOT, 1, 60); aim.yaw = aim.pitch = 0; tune::coachBegin(s); Target* cur = nullptr; double y0 = 0, p0 = 0, from = 0, move = 1, due = 0;
    while (!s.over) {
      clock += 4; if (!cur) { double bd = 1e9; for (auto& t : s.t) if (t.on && t.age > .02) { double d = std::hypot(std::atan2(-t.x, -t.z) - aim.yaw, std::atan2(t.y - EYE, std::hypot(t.x, t.z)) - aim.pitch); if (d < bd) { bd = d; cur = &t; } }
        if (cur) { double w = 2 * cur->r / std::hypot(cur->x, cur->z), x = xOf(cmFromDeg(degPerCount(), 800)); int q = bd < 8 * RAD ? 1 : 0; y0 = aim.yaw; p0 = aim.pitch; from = clock; move = 1000 * std::log2(bd / w + 1) / (6.5 * std::exp(-b.bend * std::pow(x - b.peak[q], 2) + b.noise * N(r))); due = from + 150 + std::max(60.0, move); } }
      if (cur) { double ty = std::atan2(-cur->x, -cur->z), tp = std::atan2(cur->y - EYE, std::hypot(cur->x, cur->z)), a = clampv((clock - from - 150) / move, 0.0, 1.0), e = .5 - .5 * std::cos(a * PI); aim.yaw = y0 + (ty - y0) * e; aim.pitch = p0 + (tp - p0) * e; tune::motion(clock); if (!cur->on) cur = nullptr; else if (clock >= due) { aim.yaw = ty; aim.pitch = tp; tune::motion(clock); s.shoot(clock); cur = nullptr; } }
      s.step(.004, clock);
    }
    double n = tune::coachEnd(s); if (n > 0) S.sens = n;
  }
  double x = xOf(cmPer360(800)); tune::obs.clear(); return x;
}
int selfTest() {
  static Session s; double clock = 1; auto live = [&]() -> Target* { for (auto& t : s.t) if (t.on) return &t; return nullptr; }; auto at = [&](const Target& t, double off) { double d = std::hypot(t.x, t.z), D = std::hypot(d, t.y - EYE); aim.pitch = std::atan2(t.y - EYE, d); aim.yaw = std::atan2(-t.x, -t.z) - std::asin(off * t.r / D) / std::cos(aim.pitch); }; auto step = [&](double dt, int n = 1) { while (n--) { clock += dt * 1000; s.step(dt, clock); } };
  Settings keep = S; S = Settings();
  for (int m : {0, 1, 2, 4, 6, 7}) { s.reset(m, 1, 1e9); int hit = 0, edge = 0, miss = 0; for (int i = 0; i < 300; i++) { for (int g = 0; !live() && g < 300; g++) step(.01); Target* t = live(); at(*t, 1.02); miss += s.cast(aimDir(aim.yaw, aim.pitch)) != t; at(*t, .98); edge += s.cast(aimDir(aim.yaw, aim.pitch)) != nullptr; at(*t, 0); int k = s.kills; s.shoot(clock); hit += s.kills == k + 1; step(.03); } char b[120]; snprintf(b, 120, "%s: 300 centre shots hit, 0.98 of the radius hits, 1.02 misses", MODES[m].name); check(b, hit == 300 && edge == 300 && miss == 300); }
  int want[8] = {3, 3, 6, 2, 0, 1, 4, 1}; for (int m = 0; m < 8; m++) for (int lv = 0; lv < 4; lv++) { s.reset(m, lv, 1e9); bool in = true, cnt = true, sep = true; for (int i = 0; i < 3000; i++) { step(.01); if (m != FLICK && s.count() != want[m]) cnt = false; for (auto& t : s.t) if (t.on) { float h = t.cap ? t.r * (1 + CAP) : t.r; if (std::fabs(t.x) + t.r > 7.95f || t.y - h < -.01f || t.y + h > 5.2f || !std::isfinite(t.x + t.y + t.z)) in = false; if (m < 3) for (auto& q : s.t) if (q.on && &q != &t && std::hypot(q.x - t.x, q.y - t.y) < (q.r + t.r) * .97f) sep = false; } if (!MODES[m].track && i % 9 == 0 && live()) { at(*live(), 0); s.shoot(clock); } } char b[120]; snprintf(b, 120, "%s, %s: right number up, inside the range, none overlapping", MODES[m].name, LEVELS[lv]); check(b, in && cnt && sep); }
  for (int m : {3, 5}) { s.reset(m, 1, 1e9); aim.firing = true; int flips = 0, jumps = 0; float pv = 0; for (int i = 0; i < 12000; i++) { Target* t = live(); at(*t, 0); step(1 / 480.); if (t->vx * pv < 0) flips++; if (t->vx) pv = t->vx; jumps += t->vy > 4; } double a = s.accuracy(), f = s.fireTime; aim.firing = false; step(.01, 50); bool held = s.fireTime == f; aim.firing = true; aim.pitch = 1.3; step(.01, 400); aim.firing = false; char b[120]; snprintf(b, 120, "%s: perfect aim is %.1f%%, looking away costs, letting go stops firing, %d kills", MODES[m].name, a * 100, s.kills); check(b, a > .97 && s.accuracy() < a - .02 && held && s.kills > 8); if (m == 5) check("reactive target reverses and jumps", flips > 15 && jumps > 3); }
  s.reset(6, 1, 1e9); for (int i = 0; i < 10; i++) { at(*live(), 0); s.shoot(clock); } bool m2 = s.mult == 2; aim.pitch = 1.4; s.shoot(clock); check("speed: ten hits give x2, a miss resets it", m2 && s.mult == 1 && s.missed == 1);
  s.reset(0, 4, 1e9); for (int i = 0; i < 30; i++) { at(*live(), 0); s.shoot(clock); } float up = s.level; aim.pitch = 1.4; for (int i = 0; i < 8; i++) s.shoot(clock); check("climb: rises with hits, falls with misses", up > 1.9f && s.level < up - 1);
  s.reset(0, 1, 30); for (int i = 0; i < 100 && !s.over; i++) { step(.125, 2); at(*live(), 0); s.shoot(clock); } while (!s.over) step(.05); Result r = s.result(); check("result adds up", r.kills == 100 && r.accuracy == 1 && std::fabs(r.perMinute - 200) < .1 && r.react <= r.ttk && r.ttk > 100 && r.timeline.size() == 30);
  check("Valorant 0.4 at 800 DPI is 40.8 cm", std::fabs(cmPer360(800) - 40.82) < .02); S = Settings();
  for (int g = 0; g < GAME_COUNT; g++) { double d = degFor(g, g == 7 ? 100 : 1.5); if (std::fabs(sensFor(g, d) - (g == 7 ? 100 : 1.5)) > 1e-6) check("sensitivity converts there and back", false); } check("Minecraft 100% turns 0.614 degrees per count at 200%", std::fabs(degFor(7, 200) - .6144) < 1e-6);
  extern int parseDeviceTest(); check("finds the real mouse and spots Raw Accel's copy of it", parseDeviceTest() == 1);
  { double err = 0, worst = 0, slack = 0; int inside = 0, n = 0; for (double p : {-.9, -.4, 0., .45, .9}) for (int g : {1, 2}) for (int k = 0; k < 8; k++) { Bot b{{p + .1, p, p - .1}, .11, .22}; Fit f; double start = cmOf(clampv(p + (k % 4 - 1.5) * .6, -1.3, 1.)), x = playTest(b, g, start, 100 + n * 7, &f), w[3], tr = 0; for (int i = 0; i < 3; i++) { w[i] = GAMES[g].w[i]; tr += w[i] * b.peak[i]; } double e = std::fabs(x - tr); err += e; worst = std::max(worst, e); slack += 1 - std::exp(-b.bend * e * e); inside += tr >= f.lo - .02 && tr <= f.hi + .02; n++; }
    printf("     %d pretend players: average miss %.2f octaves (x%.2f), worst %.2f, true best inside the stated range %d%%, aim lost by the miss %.1f%%\n", n, err / n, std::pow(2, err / n), worst, inside * 100 / n, slack / n * 100); check("the test finds a pretend player's best sensitivity", err / n < .35 && inside * 100 / n >= 65 && slack / n < .03); }
  { double e0 = 0, e1 = 0; int n = 0; for (double p : {-.6, 0., .6}) for (double off : {-.8, .8}) for (int k = 0; k < 3; k++) { Bot b{{p, p, p}, .11, .22}; double st = clampv(p + off, -1.3, 1.1); e0 += std::fabs(st - p); e1 += std::fabs(playNormal(b, 1, cmOf(st), 30, 50 + n) - p); n++; } printf("     tuning during 30 normal runs: %.2f octaves off at the start, %.2f at the end\n", e0 / n, e1 / n); check("tuning during normal runs moves towards the best sensitivity", e1 < e0 * .6); }
  S = keep; printf("%d passed, %d failed\n", ok, bad); return bad ? 1 : 0;
}
// Fills the sensitivity page with a pretend player's test, for the picture dump
#include "app.h"
void picturesTune(const std::function<void(const char*)>& shot) {
  Settings keep = S; tune::obs.clear(); tune::refit(); S.game = 1; S.sens = 2.4; go(TUNE); shot("tune0"); Bot b{{.1, .25, -.1}, .12, .2}; playTest(b, 1, 21, 5); S.game = 1; S.sens = 2.4; S.dpi = 800;
  extern std::vector<Obs> lastObs; tune::obs = lastObs; tune::refit(); go(TUNE); shot("tune1"); S = keep; startTune(); A.phase = RUN; for (int i = 0; i < 500; i++) A.s.step(.01, i * 10 + 1); for (auto& t : A.s.t) if (t.on) { aim.yaw = std::atan2(-t.x, -t.z) + .1; aim.pitch = 0; } shot("tune2"); tune::obs.clear(); go(MENU);
}
