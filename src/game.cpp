// The eight modes, the shots and the score. Knows nothing about the screen, so it can be tested without one.
#include "core.h"
#include "tune.h"
#include <ctime>

uint32_t rnd32() { static uint64_t s = SDL_GetPerformanceCounter() | 1; s ^= s << 13; s ^= s >> 7; s ^= s << 17; return (uint32_t)(s >> 32); }
double nowMs() { return SDL_GetTicksNS() / 1e6; }
const char* LEVELS[5] = {"Easy", "Normal", "Hard", "Extreme", "Climb"};
const Mode MODES[9] = {
  {"gridshot", "Gridshot", "Three targets on a grid. Break one and another appears straight away. The faster you chain them, the more each is worth.", "Trains speed and target switching", false, 40, 0},
  {"microshot", "Microshot", "Tiny targets packed close together. Every flick is a few degrees at most, so it is all wrist and fingertips.", "Trains small corrections", false, 60, 0},
  {"sixshot", "Sixshot", "Six small targets up at once. Pick the next one before you have finished the last.", "Trains acquisition and planning ahead", false, 50, 0},
  {"tracking", "Tracking", "Two spheres glide through the range on curving paths. Hold fire and stay on one until it breaks.", "Trains smooth tracking", true, 0, 0},
  {"flick", "Flick training", "One target at a time, anywhere in front of you, after a random pause. It leaves if you are slow.", "Trains wide flicks and reaction", false, 40, 50},
  {"reactive", "Reactive tracking", "One strafing body that stops, reverses, sprints and jumps without warning. Hold fire and react.", "Trains reading direction changes", true, 0, 0},
  {"speed", "Speed challenge", "Four targets of mixed sizes, all shrinking away. Each hit in a row raises the multiplier, up to ×3. A miss resets it.", "Trains pace under pressure", false, 0, 0},
  {"precision", "Precision challenge", "Take your time. A shot through the centre is worth ten times one on the rim, and a miss costs more than a perfect hit.", "Trains accuracy and first-shot discipline", false, 250, 0},
  {"tuning", "Sensitivity test", "", "", false, 0, 0},
};
static float ramp(const float* a, float l) { int i = clampv((int)l, 0, 2); return mix(a[i], a[i + 1], clampv(l - i, 0.f, 1.f)); }
static const float SIZE[4] = {1.3f, 1, 0.76f, 0.56f}, SPD[4] = {0.68f, 1, 1.38f, 1.85f}, LIFE[4] = {1.45f, 1, 0.76f, 0.58f};
float Session::size() const { return ramp(SIZE, level) * sizeMul; }
float Session::speed() const { return ramp(SPD, level) * speedMul; }
float Session::life() const { return ramp(LIFE, level) / std::sqrt(speedMul); }
int Session::count() const { int n = 0; for (auto& q : t) n += q.on; return n; }

Target* Session::spawn(float x, float y, float z, float r) { for (auto& q : t) if (!q.on) { q = Target(); q.on = true; q.x = x; q.y = y; q.z = z; q.r = q.r0 = r; return &q; } return nullptr; }
// A new target never takes a used cell or the one just cleared.
Target* Session::grid(int cols, int rows, float gap, float y0, float z, float r, float j) {
  int cell = 0; for (int g = 0; g < 80; g++) { cell = (int)(rnd() * cols * rows); bool used = cell == lastCell; for (auto& q : t) used |= q.on && q.cell == cell; if (!used) break; }
  Target* q = spawn((cell % cols - (cols - 1) / 2.f) * gap + rnd(-j, j), y0 + (cell / cols - (rows - 1) / 2.f) * gap + rnd(-j, j), z, r); if (q) q->cell = cell; return q;
}
static double wrap(double a) { return std::atan2(std::sin(a), std::cos(a)); }

void Session::make() {
  const float s = size(); Target* q;
  auto polar = [&](double yaw, double pitch, float dist, float r) { V3 d = aimDir(yaw, pitch); return spawn(clampv(d.x * dist, -7.1f + r, 7.1f - r), clampv(EYE + d.y * dist, r + 0.25f, 4.5f - r), d.z * dist, r); };
  switch (mode) {
    case GRIDSHOT: grid(3, 3, 1.5f, 2.25f, -11.5f, 0.46f * s, 0); break;
    case MICROSHOT: grid(5, 4, 0.52f, 1.75f, -11.5f, 0.115f * s, 0.1f); break;
    case SIXSHOT: grid(7, 4, 0.98f, 2.05f, -11.5f, 0.2f * s, 0.2f); break;
    case TRACKING: if ((q = spawn(rnd(-3.6f, 3.6f), rnd(1.2f, 3.1f), rnd(-13, -10), 0.42f * s))) { q->a = rnd(0, 6.283f); q->c = rnd(-1, 1); } break;
    case FLICK: { double y = 0, p = 0; for (int g = 0; g < 40; g++) { y = rnd(-46, 46) * RAD; p = rnd(-5, 17) * RAD; if (std::hypot(y - wrap(aim.yaw), p - aim.pitch) > 13 * RAD) break; }
      if ((q = polar(y, p, rnd(8.5f, 14), rnd(0.3f, 0.44f) * s))) q->life = 1.5f * life(); break; }
    case REACTIVE: { float r = 0.36f * s; if ((q = spawn(rnd(-3, 3), r * (1 + CAP), rnd(-10.5f, -8.5f), r))) { q->cap = true; q->a = rnd() < 0.5f ? -1 : 1; q->b = rnd(0.8f, 1.3f); q->c = rnd(0.3f, 0.8f); q->d = rnd(1.2f, 3); } break; }
    case SPEED: if ((q = grid(6, 3, 1.3f, 2.35f, rnd(-13, -10.5f), rnd(0.24f, 0.48f) * s, 0.12f))) q->life = rnd(1.7f, 2.6f) * life(); break;
    case PRECISION: { double y = 0; for (int g = 0; g < 40; g++) { y = rnd(-24, 24) * RAD; if (std::fabs(y - wrap(aim.yaw)) > 6 * RAD) break; } if ((q = polar(y, rnd(-3, 9) * RAD, rnd(11, 19), rnd(0.24f, 0.34f) * s))) q->rings = true; break; }
  }
}
void Session::fill(int n) { for (int g = 0; count() < n && g < 32; g++) make(); }

void Session::reset(int m, int lv, double len_) {
  mode = m; levelId = lv; climb = lv == 4; level = peak = climb ? 0 : lv; length = len_; elapsed = 0; over = false; sizeMul = S.tSize / 100; speedMul = S.tSpeed / 100;
  score = 0; shots = hits = missed = kills = expired = 0; streak = bestStreak = 0; mult = 1; lastKill = 0; lastCell = -1; wait = 0; reactSum = ttkSum = offSum = onTime = fireTime = 0; tick = tickDmg = 0; onTarget = false;
  for (int i = 0; i < 125; i++) hitsAt[i] = missAt[i] = onAt[i] = fireAt[i] = 0;
  log.clear(); log.reserve(8000); for (auto& q : t) q.on = false;
  if (mode == TUNING) return;
  if (mode == FLICK) wait = 0.4f; else fill(mode == GRIDSHOT || mode == MICROSHOT ? 3 : mode == SIXSHOT ? 6 : mode == SPEED ? 4 : mode == TRACKING ? 2 : 1);
}

void Session::add(double p) { score = std::max(0.0, score + p * (1 + level * 0.15)); }
void Session::shift(float d) { if (climb) { level = clampv(level + d, 0.f, 3.f); peak = std::max(peak, level); } }

// Exact ray test from the eye. off is the distance from the aim line to the target's core in radii: 0 dead centre, 1 the edge.
Target* Session::cast(V3 d, float* dist, float* off) {
  Target* best = nullptr; float bd = 1e9f;
  for (auto& q : t) {
    if (!q.on) continue;
    V3 c{q.x, q.y - EYE, q.z};
    if (q.cap) { float h = q.r * CAP, w = 1 - d.y * d.y, s = w > 1e-6f ? (d.y * dot(c, d) - c.y) / w : 0; c.y += clampv(s, -h, h); }
    float p = dot(c, d); if (p <= 0) continue;
    float d2 = dot(c, c) - p * p; if (d2 > q.r * q.r) continue;
    float at = p - std::sqrt(q.r * q.r - d2);
    if (at < bd) { bd = at; best = &q; if (dist) *dist = at; if (off) *off = std::sqrt(std::max(0.f, d2)) / q.r; }
  }
  return best;
}
Target* Session::nearest(V3 d) { Target* b = nullptr; float bd = -2; for (auto& q : t) if (q.on) { V3 c{q.x, q.y - EYE, q.z}; float k = dot(c, d) / len(c); if (k > bd) { bd = k; b = &q; } } return b; }

void Session::logShot(const Target& q, V3 d, int hit) {
  if (log.size() >= 8000) return;
  V3 c{q.x, q.y - EYE, q.z}; float k = dot(c, d); if (k <= 0) return;
  V3 p = d * k - c; float sy = std::sin(aim.yaw), cy = std::cos(aim.yaw);
  log.push_back({(p.x * cy - p.z * sy) / q.r, (float)(p.y * std::cos(aim.pitch) + (p.x * sy + p.z * cy) * std::sin(aim.pitch)) / q.r, (float)hit});
}

float Session::shoot(double now) {
  if (mode == TUNING && tune::tracking()) return 0;
  V3 d = aimDir(aim.yaw, aim.pitch); float dist = 0, off = 0; Target* q = cast(d, &dist, &off); int sec = std::min(124, (int)elapsed);
  if (MODES[mode].track) return q ? dist : 0;
  shots++;
  if (q) {
    hits++; hitsAt[sec]++; streak++; offSum += off; bestStreak = std::max(bestStreak, streak); if (mode == SPEED) mult = std::min(3.0, 1 + streak * 0.1);
    logShot(*q, d, 1); kill(*q, now, off); return dist;
  }
  missed++; missAt[sec]++; streak = 0; mult = 1; add(-MODES[mode].miss); shift(-0.14f);
  if (Target* n = nearest(d)) logShot(*n, d, 0);
  if (onMiss) onMiss(d);
  return 0;
}
void Session::kill(Target& q, double now, float off) {
  double seen = q.seen ? q.seen : now, ms = std::max(0.0, now - seen), touched = q.touched ? std::min(q.touched, now) : now;
  reactSum += std::max(0.0, touched - seen); ttkSum += ms;
  double gap = lastKill ? now - lastKill : ms, v = 0; auto paced = [&](double base, double bonus, double win) { return base + std::round(bonus * clampv(1 - gap / win, 0.0, 1.0)); };
  switch (mode) {
    case GRIDSHOT: v = paced(100, 100, 900); break; case MICROSHOT: v = paced(150, 150, 1300); break; case SIXSHOT: v = paced(120, 120, 800); break;
    case TRACKING: case REACTIVE: v = 250; break; case FLICK: v = 100 + std::round(200 * clampv(1 - ms / (1500 * life()), 0.0, 1.0)); break;
    case SPEED: v = std::round(100 * mult); break; case TUNING: break; case PRECISION: v = std::round(20 + 180 * std::pow(1 - clampv(off, 0.f, 1.f), 1.4)); break;
  }
  double before = score; add(v); kills++; lastKill = now; q.on = false; lastCell = q.cell; shift(MODES[mode].track ? 0.22f : 0.07f);
  Target gone = q; if (!demo) tune::coachKill(*this, gone, now); if (onHit) onHit(gone, (int)std::lround(score - before));
  if (mode == TUNING) tune::killed(*this, gone, now); else if (mode == FLICK) wait = rnd(0.2f, 0.75f); else make();
}

void Session::move(Target& q, float dt) {
  if (mode == TRACKING) {
    if ((q.d -= dt) <= 0) { q.d = rnd(0.6f, 1.5f); q.c = rnd(-1.7f, 1.7f); }
    float home = std::max(std::fabs(q.x) / 5, std::fabs(q.y - 2.2f) / 1.25f);
    q.b += (q.c - q.b) * std::min(1.f, dt * 3);
    if (home > 0.75f) { float d = (float)wrap(std::atan2(2.2f - q.y, -q.x) - q.a); q.b += ((d > 0 ? 3.4f : -3.4f) - q.b) * std::min(1.f, dt * 7 * home); }
    q.a += q.b * dt; float v = 3.1f * speed(); q.vx = std::cos(q.a) * v; q.vy = std::sin(q.a) * v * 0.6f;
    q.x = clampv(q.x + q.vx * dt, -6.2f, 6.2f); q.y = clampv(q.y + q.vy * dt, 0.75f, 3.9f);
  } else if (mode == REACTIVE) {
    float sp = speed(), floor = q.r * (1 + CAP);
    if ((q.c -= dt) <= 0) { float roll = rnd(); q.a = roll < 0.12f ? 0 : q.a == 0 ? (rnd() < 0.5f ? -1 : 1) : roll < 0.82f ? -q.a : q.a; q.b = rnd(0.65f, 1.55f); q.c = (q.a == 0 ? rnd(0.12f, 0.3f) : rnd(0.22f, 0.95f)) / std::sqrt(sp); }
    if (q.x > 5.2f) q.a = -1; else if (q.x < -5.2f) q.a = 1;
    float want = q.a * q.b * 3.3f * sp, st = 38 * sp * dt; q.vx += clampv(want - q.vx, -st, st);
    if ((q.d -= dt) <= 0 && q.y <= floor + 0.01f) { q.vy = 4.3f; q.d = rnd(1.4f, 3.6f) / sp; }
    q.vy -= 12.5f * dt; q.x += q.vx * dt; q.y += q.vy * dt; if (q.y < floor) { q.y = floor; q.vy = 0; }
  } else if (mode == SPEED) q.r = q.r0 * (1 - 0.6f * clampv(q.age / q.life, 0.f, 1.f));
}

void Session::step(double dt, double now) {
  if (over) return;
  elapsed += dt; if (mode == TUNING) { for (auto& q : t) if (q.on) { q.age += dt; q.flash = std::max(0.f, q.flash - (float)dt * 9); if (!q.seen) q.seen = now; } tune::step(*this, dt, now); return; }
  if (!demo) tune::coachStep(*this, now);
  if (mode == FLICK && !count() && (wait -= dt) <= 0) make();
  for (auto& q : t) {
    if (!q.on) continue;
    if (!q.seen) q.seen = now;                       // timing starts on the first frame that shows it
    q.age += dt; q.flash = std::max(0.f, q.flash - (float)dt * 9); move(q, (float)dt);
    if (q.life > 0 && q.age >= q.life) {
      q.on = false; expired++; streak = 0; mult = 1; lastCell = q.cell; if (MODES[mode].expirePenalty) add(-MODES[mode].expirePenalty); shift(-0.12f); if (onExpire) onExpire();
      if (mode == FLICK) wait = rnd(0.2f, 0.6f); else make();
    }
  }
  if (demo) return;
  Target* q = cast(aimDir(aim.yaw, aim.pitch)); if (q && !q->touched) q->touched = now;
  if (MODES[mode].track) track(q, dt, now);
  if (elapsed >= length) { elapsed = length; over = true; }
}
void Session::track(Target* q, double dt, double now) {
  bool firing = S.trackAuto || aim.firing; int sec = std::min(124, (int)elapsed); onTarget = firing && q;
  if (!firing) { tick = 0; return; }
  fireTime += dt; fireAt[sec] += dt;
  if (!q) { shift(-0.05f * dt); tick = 0; streak = 0; return; }
  onTime += dt; onAt[sec] += dt; streak += dt; bestStreak = std::max(bestStreak, streak);
  float dmg = (mode == TRACKING ? 0.62f : 0.5f) * dt; q->hp -= dmg; add(500 * dt); tickDmg += dmg * 100; tick += dt; q->flash = std::max(q->flash, 0.16f);
  if (tick >= 0.1f) { tick -= 0.1f; if (onDamage) onDamage(*q, (int)std::lround(tickDmg)); tickDmg = 0; }
  if (q->hp <= 0) { hits++; kill(*q, now, 0); }
}
double Session::accuracy() const { return MODES[mode].track ? (fireTime > 0.05 ? onTime / fireTime : 0) : shots ? (double)hits / shots : 0; }

Result Session::result() const {
  Result r; bool tr = MODES[mode].track; r.at = std::time(nullptr); r.mode = mode; r.level = levelId; r.length = (int)length; r.custom = sizeMul != 1 || speedMul != 1; r.score = std::round(score); r.accuracy = accuracy();
  r.shots = shots; r.hits = hits; r.missed = missed; r.kills = kills; r.expired = expired; r.react = kills ? reactSum / kills : 0; r.ttk = kills ? ttkSum / kills : 0; r.perMinute = kills / (std::max(elapsed, 1.0) / 60); r.seconds = elapsed;
  r.bestStreak = bestStreak; r.peak = peak; r.centre = hits && !tr ? offSum / hits : 0; r.onTime = onTime; r.fireTime = fireTime;
  for (int i = 0; i < std::max(1, (int)std::ceil(elapsed)) && i < 125; i++) r.timeline.push_back(tr ? std::pair{onAt[i], std::max(0.f, fireAt[i] - onAt[i])} : std::pair{hitsAt[i], missAt[i]});
  if (!tr) r.shotsXY = log;
  for (auto& p : log) if (p.z == 0 && std::hypot(p.x, p.y) < 6) { r.bx += p.x; r.by += p.y; r.bn++; }
  if (r.bn) { r.bx /= r.bn; r.by /= r.bn; }
  return r;
}

// Where a missed shot lands, against the flat sides of the range. False for open sky.
bool hitRoom(V3 d, V3& at, V3& n) {
  const float W = 7.87f; float t = 1e9f, c; n = {};
  if (d.y < 0 && (c = -EYE / d.y) < t) { t = c; n = {0, 1, 0}; }
  if (d.x > 0 && (c = W / d.x) < t) { t = c; n = {-1, 0, 0}; }
  if (d.x < 0 && (c = -W / d.x) < t) { t = c; n = {1, 0, 0}; }
  if (d.z < 0 && (c = -29.7f / d.z) < t) { t = c; n = {0, 0, 1}; }
  if (d.z > 0 && (c = 4.1f / d.z) < t) { t = c; n = {0, 0, -1}; }
  if (d.y < 0 && d.z < 0) { c = (0.84f - EYE) / d.y; float z = d.z * c; if (c < t && z < -0.84f && z > -1.46f) { t = c; n = {0, 1, 0}; } }
  if (t > 1e8f) return false;
  at = {d.x * t, EYE + d.y * t, d.z * t}; return !((n.x != 0 && at.y > 4.6f) || (n.z != 0 && at.y > 5.1f));
}
