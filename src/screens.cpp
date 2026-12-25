// Every screen: HUD, menu, settings, progress, results, pause and mouse test.
#include "app.h"
#include "tune.h"
#include "motion.h"
#include <ctime>
#include <unordered_map>
void switchDemo();
static Col T() { return TARGET_COLORS[S.tColor]; }
static Col onT() { Col c = T(); return (c >> 24) * .299f + (c >> 16 & 255) * .587f + (c >> 8 & 255) * .114f > 95 ? 0x000000ff : 0xffffffff; }
static std::string num(double v) { long long n = std::llround(v); std::string s = std::to_string(std::llabs(n)), o; for (size_t i = 0; i < s.size(); i++) { if (i && (s.size() - i) % 3 == 0) o += ','; o += s[i]; } return n < 0 ? "-" + o : o; }
static std::string fmt(const char* f, double v) { char b[300]; snprintf(b, sizeof b, f, v); return b; }
static std::string pct(double v) { return fmt("%.1f%%", v * 100); }
static std::string ms(double v) { return v > 0 ? fmt("%.0f ms", v) : "–"; }
static std::string clockText(double s) { int t = std::lround(s), h = t / 3600, m = t % 3600 / 60; char b[64]; if (h) snprintf(b, 64, "%d h %d min", h, m); else if (m) snprintf(b, 64, "%d min %d s", m, t % 60); else snprintf(b, 64, "%d s", t); return b; }

/* ---------- Widgets ---------- */
static float pressX, pressY; static bool hot = false; static struct { float x, y; } tapAt;
static bool clicked(float x, float y, float w, float h) { if (hover(x, y, w, h)) hot = true; return in.released && hover(x, y, w, h) && pressX >= x && pressX < x + w && pressY >= y && pressY < y + h; }
static uint64_t at_(std::string_view s, float x, float y) { return id_(id_(id_(s), (uint64_t)(x * 4 + 9999)), (uint64_t)(y * 4 + 9999)); }
static void ripple(uint64_t id, float x, float y, float w, float h, Col c) { double t = since(id); if (t > .5 || !S.motion) return; float e = easeOut(t / .5), r = e * std::hypot(w, h); rect(tapAt.x - r, tapAt.y - r, r * 2, r * 2, alpha(c, .35f * (1 - sat(t / .5))), 9999); }
// The primary button is a target: brackets lock on when you hover it, and a light sweeps across it while it waits.
static bool button(float x, float y, float w, float h, const std::string& label, bool primary = false, float size = 0) {
  uint64_t id = at_("btn", x, y); bool hv = hover(x, y, w, h), dn = hv && in.down; float f = spring(id_(id, 1), hv, 16, .2f), p = spring(id_(id, 2), dn, 30, .3f); if (rose(id_(id, 3), hv)) { mark(id_(id, 4)); sfx::hover(); }
  bool hit = clicked(x, y, w, h); if (hit) { mark(id); tapAt = {in.mx, in.my}; sfx::click(); springKick(id_(id, 2), 14); } float sz = size ? size : primary ? 30 : 16;
  if (primary && S.motion) { float b = .5f + .5f * std::sin(uiT * 2.4); glow(x + w / 2, y + h / 2, w * (.72f + .1f * b), alpha(T(), .16f + .10f * b + .22f * f)); float d = mix(16, 5, f), l = 11; if (f > .01f) for (int i = 0; i < 4; i++) { float sx = i & 1 ? 1 : -1, sy = i & 2 ? 1 : -1, cx = x + w / 2 + sx * (w / 2 + d), cy = y + h / 2 + sy * (h / 2 + d); Col c = alpha(INK, sat(f)); lineSeg(cx, cy, cx - sx * l, cy, 2, c, c); lineSeg(cx, cy, cx, cy - sy * l, 2, c, c); } }
  Layer lift(0, 0, 1, 1 + .02f * f - .045f * p, x + w / 2, y + h / 2); rect(x, y, w, h, primary ? T() : mixCol(0x1c1f21ff, 0x2a2e31ff, f), 6);
  clip(x, y, w, h); if (f > .01f && S.motion) glow(in.mx, in.my, std::max(w, h) * .62f, alpha(0xffffffff, (primary ? .30f : .13f) * f)); if (primary && S.motion) { float q = std::fmod(uiT + x * .003, 3.4) / .9; if (q < 1) { float sx = mix(x - 60, x + w + 60, easeInOut(q)); lineSeg(sx + 26, y - 8, sx - 26, y + h + 8, 26, 0xffffff38, 0xffffff10); } } ripple(id, x, y, w, h, primary ? 0xffffffff : T()); unclip();
  textFx(primary ? HUGE_ : BOLD, sz, x + w / 2, y + h / 2 + sz * .33f, label, primary ? onT() : mixCol(0xdfe2e3ff, INK, f), CENTER, WAVE, since(id_(id, 4)), .016f); return hit;
}
static bool link(float x, float base, const std::string& label, bool on, float size = 17) {
  uint64_t id = at_("lnk", x, base); float w = textW(BOLD, size, label); bool hv = hover(x - 6, base - 24, w + 12, 36); float f = spring(id, hv || on, 16, .2f), u = spring(id_(id, 1), hv, 18, .3f); if (rose(id_(id, 2), hv)) sfx::hover(); text(BOLD, size, x, base - 1.5f * u, label, mixCol(DIM, INK, f)); if (u > .01f) rect(x + w * (1 - u) / 2, base + 6, w * u, 1.5f, alpha(INK, .6f * u)); if (clicked(x - 6, base - 24, w + 12, 36)) { sfx::click(); return true; } return false; }
static float segW(const std::vector<std::string>& o) { float w = 6; for (auto& s : o) w += textW(BOLD, 15, s) + 28; return w; }
// One pill slides between the choices and stretches as it goes
static bool seg(float x, float y, const std::vector<std::string>& o, int& v, const char* name) {
  uint64_t id = id_(name); rect(x, y, segW(o), 44, WELL, 7); std::vector<float> px, pw; float p = x + 3; for (auto& s : o) { float w = textW(BOLD, 15, s) + 28; px.push_back(p); pw.push_back(w); p += w; } bool ch = false;
  float lo, hi; slide(id, px[v] - x, px[v] + pw[v] - x, lo, hi); int h = -1; for (int i = 0; i < (int)o.size(); i++) if (hover(px[i], y + 3, pw[i], 38)) h = i; float g = spring(id_(id, 2), h >= 0, 14, 0), gx = spring(id_(id, 3), h >= 0 ? px[h] - x : lo, 24, .1f), gw = spring(id_(id, 4), h >= 0 ? pw[h] : hi - lo, 24, .1f); if (g > .01f) rect(x + gx, y + 3, gw, 38, alpha(0xffffffff, .07f * g), 5);
  for (int i = 0; i < (int)o.size(); i++) { text(BOLD, 15, px[i] + pw[i] / 2, y + 27, o[i], h == i ? INK : DIM, CENTER); if (clicked(px[i], y + 3, pw[i], 38) && v != i) { v = i; ch = true; sfx::click(); } }
  rect(x + lo, y + 3, hi - lo, 38, INK, 5); clip(x + lo, y + 3, hi - lo, 38); for (int i = 0; i < (int)o.size(); i++) if (px[i] + pw[i] > x + lo && px[i] < x + hi) text(BOLD, 15, px[i] + pw[i] / 2, y + 27, o[i], 0x000000ff, CENTER); unclip(); return ch;
}
static void toggleKnob(uint64_t id, float x, float y, bool on) { float k = spring(id, on, 20, .55f), v = std::fabs(springVel(id)) * .9f; Col c = mixCol(0x33373aff, INK, k); rect(x, y, 50, 28, c, 14); float w = 20 + std::min(8.f, v), kx = mix(x + 4, x + 26, k); rect(kx - (w - 20) / 2, y + 4 + (w - 20) / 6, w, 20 - (w - 20) / 3, mixCol(0xb9bdbfff, 0x000000ff, k), 10); }

void drawCrosshair(float cx, float cy) {                     // whole screen pixels, so it is perfectly sharp
  float k = std::max(1.f, std::round(A.ph / 1080.f)), L = S.chSize * k, G = S.chGap * k, W = S.chThick * k, O = S.chOutline * k; float X = std::floor(cx * UIS), Y = std::floor(cy * UIS); int t = (int)W; float a = -std::floor(W / 2), near = G + (t % 2);
  Col c = alpha(CROSS_COLORS[S.chColor], S.chOpacity / 100), o = alpha(0x000000ff, S.chOpacity / 100); std::vector<std::array<float, 4>> p;
  if (S.chStyle < 2) { p.push_back({near, a, L, W}); p.push_back({-G - L, a, L, W}); p.push_back({a, near, W, L}); if (S.chStyle == 0) p.push_back({a, -G - L, W, L}); }
  if (S.chDot || S.chStyle == 3) { float d = S.chStyle == 3 ? std::max(2.f, std::round(L / 2)) : std::max(2.f, W); p.push_back({-std::floor(d / 2), -std::floor(d / 2), d, d}); }
  if (S.chStyle == 2) { float r = L + G; if (O > 0) ring((X - r - O) / UIS, (Y - r - O) / UIS, (r + O) * 2 / UIS, (r + O) * 2 / UIS, o, 999, (W + O * 2) / UIS); ring((X - r) / UIS, (Y - r) / UIS, r * 2 / UIS, r * 2 / UIS, c, 999, W / UIS); }
  if (O > 0) for (auto& q : p) pixelRect(X + q[0] - O, Y + q[1] - O, q[2] + O * 2, q[3] + O * 2, o);
  for (auto& q : p) pixelRect(X + q[0], Y + q[1], q[2], q[3], c);
}

/* ---------- HUD ---------- */
static void shadowText(Font f, float size, float x, float y, const std::string& s, Col c, Align a = LEFT) { text(f, size, x + 1, y + 1.5f, s, alpha(0x000000b0, (c & 255) / 255.f), a); text(f, size, x, y, s, c, a); }
static void hitMark(double dt) { const float cx = VW / 2, cy = VH / 2; A.marker += dt; if (S.marker && A.marker < .15) { float k = A.marker < .06 ? 1 : 1 - (A.marker - .06) / .09, a = 7 + 2 * k, b = 15 + 2 * k; Col c = alpha(0xffffffff, k); for (int i = 0; i < 4; i++) { float sx = i & 1 ? 1 : -1, sy = i & 2 ? 1 : -1; lineSeg(cx + sx * a, cy + sy * a, cx + sx * b, cy + sy * b, 2.4f, c, c); } } }
// The number lands, a ring closes on the crosshair, and it is gone before the run starts
static void countIn(const std::string& hint) {
  const float cx = VW / 2, cy = VH / 2; if (A.phase == COUNT) { int n = std::max(1, (int)std::ceil(A.count / BEAT)); float q = S.motion ? (float)(1 - (A.count - (n - 1) * BEAT) / BEAT) : .4f, in_ = easeOut(q / .32f), out = easeIn(sat((q - .68f) / .32f)); rect(0, 0, VW, VH, 0x00000040);
    { Layer l(0, 0, in_ * (1 - out), mix(2.1f, 1, in_) - .25f * out, cx, cy - 140); shadowText(HUGE_, 150, cx, cy - 90, std::to_string(n), INK, CENTER); } float r = mix(170, 24, easeInOut(q)); ring(cx - r, cy - r, r * 2, r * 2, alpha(T(), .15f + .75f * q), r, 2.5f); for (int i = 0; i < 4; i++) { float a = i * PI / 2 + PI / 4 + (1 - q) * 1.2f; Col c = alpha(INK, q); lineSeg(cx + std::cos(a) * (r + 7), cy + std::sin(a) * (r + 7), cx + std::cos(a) * (r + 19), cy + std::sin(a) * (r + 19), 2, c, c); }
    Layer l(0, 0, easeOut(ramp01(enterT, .1, .5))); shadowText(BOLD, 17, cx, cy - 206, hint, INK, CENTER); }
  if (rose(id_("run"), A.phase == RUN)) mark(id_("go")); double t = since(id_("go")); if (t < .32 && A.phase == RUN && S.motion) { float e = easeOut(t / .32), r = 24 + 150 * e; ring(cx - r, cy - r, r * 2, r * 2, alpha(T(), .7f * (1 - e)), r, 3 * (1 - e) + .5f); }
}
#include "tunescreen.inc"
void drawHud(const View& v, double dt) {
  Session& s = A.s; const float cx = VW / 2, cy = VH / 2; bool tr = MODES[s.mode].track;
  if (S.weapon || S.tracers) {                               // muzzle flash and tracer
    extern float muzzleX(), muzzleY(); float mx = S.weapon ? muzzleX() : cx + 60, my = S.weapon ? muzzleY() : VH * .68f; A.tracer += dt; A.flash += dt;
    if (S.tracers && A.flash < .05) { float k = 1 - A.flash / .05; glow(mx, my, 95, alpha(0xffb35cff, k * .9f)); glow(mx, my, 34, alpha(0xfff3d6ff, k)); }
    float nx, ny; if (S.tracers && A.tracer < .055 && project(v, A.tracerTo, nx, ny)) { float k = 1 - A.tracer / .055; lineSeg(mx, my, (nx * .5f + .5f) * VW, (.5f - ny * .5f) * VH, 2.2f, alpha(0xffe2b0ff, k * .75f), alpha(0xffe9c400, 0)); }
  }
  float show = spring(id_("hud"), 1, 9, .3f, 0); if (A.phase == RUN && since(id_("go")) > 1) show = 1; if (s.mode == TUNING) { Layer l(0, 0, sat(show)); tuneHud(dt, show); return; }
  { Layer l(0, (show - 1) * 110, sat(show * 1.4f)); double left = std::max(0.0, s.length - s.elapsed); grad(cx - 340, 0, 340, 96, 0x00000000, 0x00000088, true); grad(cx, 0, 340, 96, 0x00000088, 0x00000000, true);
    int secs = (int)std::ceil(left); static int lastSec = -1, lastKills = 0; if (secs != lastSec) { if (secs <= 10 && A.phase == RUN) springKick(id_("tick"), 5); lastSec = secs; } if (s.kills != lastKills) { if (s.kills > lastKills) springKick(id_("pop"), 3.2f); lastKills = s.kills; } float hurry = spring(id_("hurry"), left <= 10 && A.phase != COUNT, 6, 0), tk = spring(id_("tick"), 0, 16, .4f), pp = spring(id_("pop"), 0, 20, .4f);
    { Layer k(0, 0, 1, 1 + tk * .9f, cx, 40); shadowText(HUGE_, 62, cx, 58, std::to_string(secs), mixCol(INK, T(), hurry), CENTER); } rect(cx - 58, 72, 116, 3, 0xffffff30, 1.5f); float w = 116 * left / s.length * sat(show); rect(cx - w / 2, 72, w, 3, mixCol(INK, T(), hurry), 1.5f);
    { Layer k(0, 0, 1, 1 + pp * .8f, cx - 84, 36); shadowText(BIG, 44, cx - 84, 48, num(spring(id_("score"), s.score, 26, 0)), INK, RIGHT); } text(TXT, 15, cx - 84, 70, "Score", 0xc6caccff, RIGHT); shadowText(BIG, 44, cx + 84, 48, (tr ? s.fireTime > .05 : s.shots > 0) ? fmt("%.0f%%", spring(id_("acc"), s.accuracy() * 100, 20, 0)) : "–", INK); text(TXT, 15, cx + 84, 70, "Accuracy", 0xc6caccff); }
  { Layer l((show - 1) * 240, 0, sat(show)); shadowText(BIG, 30, 40, VH - 48, MODES[s.mode].name, INK); shadowText(TXT, 15, 40, VH - 26, s.climb ? "Climb, level " + fmt("%.1f", s.level + 1) : LEVELS[s.levelId], 0xc6caccff); }
  std::string st = s.mode == SPEED ? "×" + fmt("%.1f", s.mult) : !tr && s.streak >= 5 ? fmt("%.0f in a row", s.streak) : ""; static std::string stNow; float sv = spring(id_("streak"), !st.empty(), 14, .4f, 0); if (!st.empty()) { if (st != stNow) springKick(id_("stpop"), 2.6f); stNow = st; } if (sv > .01f) { float x = S.weapon ? cx - 40 : VW - 40; Layer l(0, (1 - sv) * 40, sat(sv), 1 + spring(id_("stpop"), 0, 20, .4f), x, VH - 40); shadowText(BIG, 40, x, VH - 28, stNow, INK, S.weapon ? CENTER : RIGHT); }
  drawCrosshair(cx, cy); hitMark(dt);
  for (auto& n : A.nums) { double life = n.small ? .42 : .62; if (n.age >= life) continue; n.age += dt; float k = n.age / life, z = easeBack(k * 5); Layer l(0, 0, 1, mix(1.7f, 1, z), cx + n.x, cy + n.y); shadowText(HUGE_, n.small ? 22 : 30, cx + n.x + k * 6, cy + n.y - k * 26, n.s, alpha(INK, k < .5f ? 1 : 2 - 2 * k)); }
  countIn(tr && !S.trackAuto ? "Hold fire to track" : "Esc to pause, R to restart");
}
static float listX = 44;

/* ---------- Header: stays put while the pages under it change ---------- */
static void header(float vis, bool live) {
  Layer l(0, (vis - 1) * 90, sat(vis)); if (rose(id_("logo"), live && hover(listX, 20, 100, 40))) mark(id_("logoT")); textFx(HUGE_, 36, listX, 50, "Zeroed", INK, LEFT, WAVE, since(id_("logoT")), .03f);
  float x = listX + 118, ux = 0, uw = 0; const char* n[] = {"Train", "Sensitivity", "Progress", "Settings"}; Screen sc[] = {MENU, TUNE, PROGRESS, SETTINGS};
  for (int i = 0; i < 4; i++) { float w = textW(BOLD, 17, n[i]); bool hv = live && hover(x - 8, 22, w + 16, 40), on = A.screen == sc[i]; uint64_t id = id_(id_("nav"), i); float f = spring(id, on || hv, 16, .2f), u = spring(id_(id, 1), hv && !on, 18, .4f); if (rose(id_(id, 2), hv)) sfx::hover(); text(BOLD, 17, x, 48 - 2 * u, n[i], mixCol(DIM, INK, f)); if (on) { ux = x; uw = w; } if (live && clicked(x - 8, 22, w + 16, 40) && !on) { sfx::click(); A.back = MENU; go(sc[i]); } x += w + 28; }
  if (uw > 0) { float lo, hi; slide(id_("navA"), ux, ux + uw, lo, hi); rect(lo, 56, hi - lo, 2, T()); glow((lo + hi) / 2, 57, (hi - lo) * .7f, alpha(T(), .35f)); }
  float qv = spring(id_("quitV"), A.screen == MENU, 12, .2f); if (qv > .01f) { Layer q(0, (1 - qv) * -40, sat(qv)); float w = textW(BOLD, 17, "Quit"); if (link(VW - listX - w - (S.showFps || S.perf ? 90 : 0), 48, "Quit", false) && live) askQuit(); }
}
static void menu(double dt) {
  { float e = easeOut(ramp01(enterT, 0, .55)); Layer l((e - 1) * 300, 0); grad(-300, 0, VW * .30f + 300, VH, 0x000000ff, 0x000000d8, true); grad(VW * .30f, 0, VW * .30f, VH, 0x000000d8, 0x00000000, true); } { float e = easeOut(ramp01(enterT, .05, .6)); Layer l(0, (1 - e) * 220); rect(0, VH - 150, VW, 370, 0x000000e0); grad(0, VH - 270, VW, 120, 0x00000000, 0x000000e0, false); } grad(0, 0, VW, 90, 0x000000b0, 0x00000000, false);
  // The list breathes: the chosen mode grows and pushes the others apart, and a drop of colour runs to it
  float base = std::min(54.f, (VH - 270) / 8.7f), grow = .17f, step = base * 1.06f, total = step * (8 + grow), y = 92 + (VH - 262 - total) / 2, dotY = 0; static int was = -1; if (was != S.mode) { if (was >= 0) mark(id_("modeT")); was = S.mode; }
  float ys[8], sel[8]; for (int i = 0; i < 8; i++) { sel[i] = spring(id_(id_("mode"), i), S.mode == i, 15, .45f); ys[i] = y + base * .82f * (1 + grow * sel[i]); if (S.mode == i) dotY = ys[i] - base * (1 + grow) * .33f; y += step * (1 + grow * sel[i]); }
  float a = spring(id_("dotA"), dotY, 24, .15f), b = spring(id_("dotB"), dotY, 12, .3f), r0 = base * .27f, st = std::fabs(a - b), r = r0 * clampv(1 - st / 420, .5f, 1.f); { Enter e(1, -60, 0); double pt = since(id_("modeT")); if (pt < .5 && S.motion) { float q = easeOut(pt / .5), rr = r0 * (1 + 2.2f * q); ring(listX + r0 - rr, a - rr, rr * 2, rr * 2, alpha(T(), .8f * (1 - q)), rr, 2); } glow(listX + r0, a, r0 * 3.2f, alpha(T(), .30f + .08f * std::sin(uiT * 2.4))); rect(listX + r0 - r, std::min(a, b) - r, r * 2, st + r * 2, T(), r); }
  for (int i = 0; i < 8; i++) {
    bool on = S.mode == i; float full = textW(BIG, base * (1 + grow), MODES[i].name); bool hv = hover(listX - 6, ys[i] - base * .9f, full + 60, step); uint64_t id = id_(id_("mh"), i); float h = spring(id, hv && !on, 18, .3f); if (rose(id_(id, 1), hv)) sfx::hover(); Enter e(i, -110, 0); float cur = base * (1 + grow * sel[i]), draw = on ? base * (1 + grow) : base, x = listX + sel[i] * base * .82f + h * 14; if (h > .01f) rect(listX, ys[i] - base * .33f - 1.5f, 9 * h, 3, alpha(T(), h), 1.5f);
    { Layer z(0, 0, 1, cur / draw, x, ys[i]); textFx(BIG, draw, x, ys[i], MODES[i].name, mixCol(mixCol(FAINT, INK, h), INK, sel[i]), LEFT, WAVE, on ? since(id_("modeT")) : 9, .022f); }
    if (clicked(listX - 6, ys[i] - base * .9f, full + 60, step) && !on) { S.mode = i; sfx::click(); saveSettings(); switchDemo(); }
  }
  float bot = VH - 132; { float e = easeOut(ramp01(enterT, .15, .7)); rect(listX, bot, (VW - listX * 2) * e, 1, LINE); } std::vector<std::string> lv(LEVELS, LEVELS + 5), ln = {"30 s", "60 s", "120 s"}; double mt = std::min((double)since(id_("modeT")), enterT - .25);
  float x = VW - listX - 136; { Enter e(9, 0, 60, .8f, x + 68, bot + 70); if (button(x, bot + 40, 136, 60, "Start", true)) startRun(); }
  const Run* best = bestRun(S.mode, S.level, LENGTHS[S.length]); x -= 146; { Enter e(8, 0, 50); static double shownBest = -1; double bv = best ? best->score : -1; if (bv != shownBest) { shownBest = bv; mark(id_("bestT")); } text(TXT, 14, x, bot + 48, "Best at this setup", DIM); double t = std::min(since(id_("bestT")), enterT - .3); textFx(BIG, 38, x, bot + 90, best ? countUp(best->score, std::max(0.0, t), .7, num) : "–", INK, LEFT, RISE, t, .03f); }
  float sw = segW(ln); x -= sw + 28; { Enter e(7, 0, 50); text(TXT, 14, x, bot + 48, "Length", DIM); if (seg(x, bot + 56, ln, S.length, "length")) saveSettings(); }
  sw = segW(lv); x -= sw + 22; { Enter e(6, 0, 50); text(TXT, 14, x, bot + 48, "Difficulty", DIM); if (seg(x, bot + 56, lv, S.level, "level")) { saveSettings(); switchDemo(); } }
  float w = std::min(520.f, x - listX - 24); if (w < 235) textBoxFx(TXT, 13.5f, listX, bot + 28, w, 17.5f, MODES[S.mode].about, INK, mt); else { float h = textBox(TXT, 15.5f, listX, bot + 34, w, 21, MODES[S.mode].about, INK, false); textBoxFx(TXT, 15.5f, listX, bot + 34, w, 21, MODES[S.mode].about, INK, mt); textBoxFx(TXT, 14, listX, bot + 34 + h + 3, w, 18, MODES[S.mode].trains, DIM, mt - .2); }
}

/* ---------- Settings ---------- */
static int tab = 0; static float scroll = 0, scrollMax = 0; static Item* dragging = nullptr; static Item* editing = nullptr; static std::string editText;
void settingsTab(int t) { tab = t; scroll = 0; } void scrollSettings(float y) { scroll = clampv(scroll + y, 0.f, scrollMax); }
bool typing() { return editing != nullptr; }
static std::string shown(const Item& it) { char b[32]; float v = *it.f; if (it.step >= 1) snprintf(b, 32, "%.0f", v); else { snprintf(b, 32, "%.3f", v); std::string s = b; while (s.back() == '0') s.pop_back(); if (s.back() == '.') s.pop_back(); return s; } return b; }
static void commitEdit() { if (!editing) return; char* e; float v = std::strtof(editText.c_str(), &e); if (e != editText.c_str() && std::isfinite(v)) { *editing->f = clampv(v, editing->lo, editing->hi); settingChanged(editing->key); } editing = nullptr; SDL_StopTextInput(A.win); saveSettings(); }
static float settingRow(Item& it, float x, float y, float w, const char* label = nullptr) {   // with a label of its own, the help text is left out
  uint64_t id = id_((uint64_t)(uintptr_t)&it, 77); float right = x + w, mid = y + 28, h = 54; const char* lb = label ? label : it.label; bool row = hover(x - 8, y, w + 16, 54); float rh = spring(id_(id, 1), row, 14, .1f); if (rh > .01f) { rect(x - 12, y + 3, w + 24, 48, alpha(0xffffffff, .035f * rh), 6); rect(x - 12, mid - 11 * rh, 2.5f, 22 * rh, alpha(T(), rh), 1.2f); }
  float tw = textBox(BOLD, 16, x, 0, w * .47f, 20, lb, INK, false); textBox(BOLD, 16, x + 3 * rh, mid + 5 - (tw > 21 ? 10 : 0), w * .47f, 20, lb, INK);
  if (it.type == RANGE || it.type == NUMBER_LOG) {
    float bx = right - 100, sx = x + w * .50f, sw = bx - sx - 16; bool lg = it.type == NUMBER_LOG; auto K = [&] { return clampv(lg ? std::log(*it.f / it.lo) / std::log(it.hi / it.lo) : (*it.f - it.lo) / (it.hi - it.lo), 0.f, 1.f); }; bool hv = hover(sx - 10, mid - 16, sw + 20, 32);
    if (in.pressed && hv) { commitEdit(); dragging = &it; } if (hv) hot = true;
    if (dragging == &it) { float p = clampv((in.mx - sx) / sw, 0.f, 1.f), v = lg ? it.lo * std::pow(it.hi / it.lo, p) : it.lo + p * (it.hi - it.lo); v = clampv(std::round(v / it.step) * it.step, it.lo, it.hi); if (v != *it.f) { *it.f = v; settingChanged(it.key); springKick(id_(id, 5), 1.2f); } }
    float k = spring(id_(id, 2), K(), dragging == &it ? 60 : 16, .3f, 0), g = spring(id_(id, 3), dragging == &it ? 1.f : hv ? .5f : 0.f, 22, .45f), r = 8.5f + 4 * g, kx = sx + sw * k; rect(sx, mid - 2, sw, 4, 0x33373aff, 2); rect(sx, mid - 2, sw * k, 4, mixCol(INK, T(), g), 2); if (g > .01f) glow(kx, mid, 34 * g, alpha(T(), .5f * g)); rect(kx - r, mid - r, r * 2, r * 2, INK, r);
    bool ed = editing == &it; float ef = spring(id_(id, 4), ed, 18, .3f), pop = spring(id_(id, 5), 0, 24, .3f); rect(bx, mid - 19, 72, 38, mixCol(WELL, 0x24282bff, ef), 5); ring(bx, mid - 19, 72, 38, mixCol(0x2d3134ff, T(), ef), 5, 1 + ef); { Layer l(0, 0, 1, 1 + clampv(pop, -.1f, .12f), bx + 62, mid); text(TXT, 16, bx + 62, mid + 5.5f, ed ? editText : shown(it), INK, RIGHT); }
    if (ed && std::fmod(nowMs(), 1000) < 550) rect(bx + 63, mid - 10, 1.5f, 20, INK); text(TXT, 15, bx + 78, mid + 5, it.unit, DIM);
    if (clicked(bx, mid - 19, 72, 38) && !ed) { commitEdit(); editing = &it; editText = shown(it); SDL_StartTextInput(A.win); }
  } else if (it.type == TOGGLE) { toggleKnob(id, right - 50, mid - 14, *it.i); if (clicked(x, y, w, h)) { *it.i = !*it.i; sfx::click(); settingChanged(it.key); saveSettings(); } }
  else if (it.type == PICK) {
    float bw = w * .50f, bx = right - bw; int n = it.opts.size(); static std::unordered_map<uint64_t, std::pair<int, int>> prev; rect(bx, mid - 20, bw, 40, WELL, 6); int d = 0; double t = since(id); auto& pv = prev[id];
    clip(bx + 44, mid - 20, bw - 88, 40); if (t < .3 && S.motion) { float e = easeOut(t / .3); { Layer l(-pv.second * 70 * e, 0, 1 - e); text(BOLD, 16, bx + bw / 2, mid + 5.5f, it.opts[clampv(pv.first, 0, n - 1)], INK, CENTER); } Layer l(pv.second * 70 * (1 - e), 0, e); text(BOLD, 16, bx + bw / 2, mid + 5.5f, it.opts[*it.i], INK, CENTER); } else text(BOLD, 16, bx + bw / 2, mid + 5.5f, it.opts[*it.i], INK, CENTER); unclip();
    for (int s : {-1, 1}) { float ax = s < 0 ? bx : bx + bw - 44; bool hv = hover(ax, mid - 20, 44, 40); uint64_t q = id_(id, 8 + s); float f = spring(q, hv, 18, .3f), kk = spring(id_(q, 1), 0, 18, .5f); if (f > .01f) rect(ax, mid - 20, 44, 40, alpha(0x2c3033ff, f), 6); float c = ax + 22 + s * (3 * f + kk); Col cc = mixCol(DIM, INK, f); lineSeg(c - 3 * s, mid - 6, c + 3 * s, mid, 2, cc, cc); lineSeg(c + 3 * s, mid, c - 3 * s, mid + 6, 2, cc, cc); if (clicked(ax, mid - 20, 44, 40)) { d = s; springKick(id_(q, 1), 150.f * s); } }
    if (!d && clicked(bx + 44, mid - 20, bw - 88, 40)) d = 1; if (d) { pv = {*it.i, d}; mark(id); *it.i = (*it.i + d + n) % n; sfx::click(); settingChanged(it.key); saveSettings(); }
  } else if (it.type == SWATCH) {
    const Col* cs = it.i == &S.tColor ? TARGET_COLORS : CROSS_COLORS; float rx = spring(id, right - 14 - (7 - *it.i) * 38, 18, .35f), v = std::min(10.f, std::fabs(springVel(id)) * .012f); ring(rx - 18 - v / 2, mid - 18 + v / 4, 36 + v, 36 - v / 2, INK, 18, 2);
    for (int i = 0; i < 8; i++) { float cx = right - 14 - (7 - i) * 38; bool hv = hover(cx - 18, mid - 18, 36, 36); float f = spring(id_(id, 20 + i), hv ? 1.f : 0.f, 20, .6f), e = easeBack(ramp01(enterT, .12 + i * .03, .4)), r = 14 * e * (1 + .16f * f - (*it.i == i ? .08f : 0)); rect(cx - r, mid - r, r * 2, r * 2, cs[i], r); ring(cx - r, mid - r, r * 2, r * 2, 0xffffff30, r, 1); if (clicked(cx - 18, mid - 18, 36, 36)) { *it.i = i; sfx::click(); settingChanged(it.key); saveSettings(); } }
  } else if (it.type == READOUT) text(BIG, 28, right, mid + 9, fmt("%.1f cm", spring(id, cmPer360(S.dpi), 14, 0)), INK, RIGHT);
  else if (it.type == ACTION) { float bw = textW(BOLD, 16, it.unit) + 40; if (button(right - bw, mid - 21, bw, 42, it.unit)) { A.mouseBack = SETTINGS; go(MOUSE); } }
  if (*it.help && !label) h += textBox(TXT, 14, x, y + h + 6, w - 20, 19, it.help, DIM) + 4;
  return h;
}
static void settings() {
  float pw = 600; { float e = easeOut(ramp01(enterT, 0, .5)); Layer l((e - 1) * 420, 0); rect(-420, 0, listX + pw + 430, VH, 0x000000f2); grad(listX + pw + 10, 0, 220, VH, 0x000000f2, 0x00000000, true); }
  if (A.back == PAUSE) { Enter e(0, -40, 0); text(HUGE_, 36, listX, 50, "Settings", INK); }
  static int tabDir = 1, oldTab = 0; float x = listX, ux = 0, uw = 0; { Enter e(1, -40, 0); for (int i = 0; i < (int)SCHEMA.size(); i++) { float w = textW(BIG, 31, SCHEMA[i].name); bool hv = hover(x - 4, 86, w + 8, 44); uint64_t id = id_(id_("tab"), i); float f = spring(id, tab == i || hv, 16, .2f), u = spring(id_(id, 1), hv && tab != i, 18, .4f); if (rose(id_(id, 2), hv)) sfx::hover(); textFx(BIG, 31, x, 118 - 2.5f * u, SCHEMA[i].name, mixCol(FAINT, INK, f), LEFT, WAVE, tab == i ? since(id_("tabT")) : 9, .02f); if (tab == i) { ux = x; uw = w; } if (clicked(x - 4, 86, w + 8, 44) && tab != i) { commitEdit(); tabDir = i > tab ? 1 : -1; oldTab = tab; tab = i; scroll = 0; mark(id_("tabT")); sfx::click(); } x += w + 24; }
    float lo, hi; slide(id_("tabA"), ux, ux + uw, lo, hi); rect(lo, 127, hi - lo, 2, T()); }
  float top = 142, bottom = VH - 84; if (hover(0, top, listX + pw + 40, bottom - top)) scrollSettings(-in.wheel * 54); clip(listX - 14, top, pw + 40, bottom - top); float sc = spring(id_(id_("setScroll"), tab), scroll, 20, 0), y = top - sc; double keep = enterT; enterT = std::min(enterT - .08, since(id_("tabT")) - (S.motion ? .06 : 0));
  if (double q = since(id_("tabT")); q < .13 && S.motion) { Input keepIn = in; in = Input(); in.mx = in.my = -9999; double e = enterT; enterT = 9; { Layer l(-90.f * tabDir * easeIn(q / .13), 0, 1 - q / .13); float oy = top; for (auto& it : SCHEMA[oldTab].items) { if (oy > bottom) break; oy += settingRow(it, listX, oy, pw - 24); } } enterT = e; in = keepIn; }
  bool tabbed = since(id_("tabT")) < 2; for (size_t i = 0; i < SCHEMA[tab].items.size(); i++) { Enter e(i, tabbed ? 70 * tabDir : -60, 0); if (i) rect(listX, y, (pw - 24) * easeOut(ramp01(enterT, i * .032, .7)), 1, 0x1b1e20ff); y += settingRow(SCHEMA[tab].items[i], listX, y, pw - 24); } enterT = keep;
  unclip(); scrollMax = std::max(0.f, y + sc - bottom); scroll = std::min(scroll, scrollMax);
  if (scrollMax > 0) { Enter e(5, 0, -60); float vh = bottom - top, th = vh * vh / (vh + scrollMax); rect(listX + pw - 8, top + (vh - th) * clampv(sc / scrollMax, 0.f, 1.f), 4, th, 0x3a3e41ff, 2); }
  if (in.pressed && editing && !hover(listX, top, pw, bottom - top)) commitEdit();
  if (!in.down && dragging) { if (tab == 4) { std::string l = dragging->label; if (l == "Misses") sfx::miss(); else if (l == "Shots") sfx::shot(); else if (l == "Interface") sfx::click(); else sfx::hit(0); } dragging = nullptr; saveSettings(); }
  { Enter e(6, 0, 40); if (link(listX, VH - 38, "Reset this tab", false, 16)) { resetGroup(tab); saveSettings(); } if (button(listX + pw - 24 - 104, VH - 68, 104, 46, "Done", true, 23)) { commitEdit(); saveSettings(); go(A.back == PAUSE ? PAUSE : MENU); } }
  float cv = spring(id_("crossV"), tab == 1 || tab == 2, 14, .2f, 0); if (cv > .02f) { setAlpha(sat(cv)); drawCrosshair(VW / 2 + viewShift() * VW, VH / 2); setAlpha(1); }
}

#include "tunepage.inc"
/* ---------- Results ---------- */
std::vector<std::string> adviceFor(const Result& r) {
  std::vector<std::string> o; if (MODES[r.mode].track) {
    if (r.fireTime < r.seconds * .5) o.push_back("You were firing for less than half the run. Keep the button held, or turn on automatic fire in the mouse settings."); else if (r.accuracy < .4) o.push_back("Follow the middle of the target rather than its front edge. If you keep falling behind, try an easier level first."); else if (r.accuracy > .75) o.push_back("You were on target for more than three quarters of the run. Move up a level."); return o; }
  if (r.bn >= 6) { std::string h = std::fabs(r.bx) > .3f ? (r.bx > 0 ? "to the right" : "to the left") : "", v = std::fabs(r.by) > .3f ? (r.by > 0 ? "high" : "low") : ""; if (!h.empty() || !v.empty()) o.push_back("On average your misses land " + v + (v.size() && h.size() ? " and " : "") + h + " of the nearest target, over " + std::to_string(r.bn) + " misses."); }
  if (r.shots >= 10 && r.accuracy < .75) o.push_back("Slow down until you hit about nine in ten. Speed comes back on its own."); else if (r.shots >= 20 && r.accuracy > .96) o.push_back("Almost nothing missed. You can afford to go faster, or move up a level."); return o;
}
static void tip(const std::string& s) { float w = textW(TXT, 14, s) + 20, x = spring(id_("tipX"), std::min(in.mx + 14, VW - w - 8), 30, 0), y = spring(id_("tipY"), in.my - 40, 30, 0), v = spring(id_("tipV"), 1, 20, .3f, 0); Layer l(0, (1 - v) * 8, sat(v)); rect(x, y, w, 30, 0x1c1f21ff, 5); ring(x, y, w, 30, 0x3a3e41ff, 5, 1); text(TXT, 14, x + 10, y + 20, s, INK); }
static void timeline(const Result& r, float x, float y, float w, float h) {
  bool tr = MODES[r.mode].track; float mx = tr ? 1 : 2; for (auto& p : r.timeline) mx = std::max(mx, p.first + p.second); if (tr) mx = 1; else mx = std::ceil(mx / 2) * 2; float L = 38, pw = (w - L) / r.timeline.size(), ph = h - 24, bw = clampv(pw - (pw > 5 ? 2 : .6f), 1.f, 18.f); std::string t;
  for (int i = 0; i < 3; i++) { Enter e(12 + i, -20, 0); float v = mx * i / 2, gy = y + ph - ph * v / mx; rect(x + L, gy, (w - L) * easeOut(ramp01(enterT, .4 + i * .06, .6)), 1, LINE); text(TXT, 13, x + L - 8, gy + 4, tr ? fmt("%.0f%%", v * 100) : fmt("%.0f", v), DIM, RIGHT); }
  for (size_t i = 0; i < r.timeline.size(); i++) { auto [a, b] = r.timeline[i]; float g = easeBack(ramp01(enterT, .5 + .7 * i / r.timeline.size(), .45)), bx = x + L + i * pw + (pw - bw) / 2, ha = ph * a / mx * g, hb = ph * b / mx * g; bool hv = hover(x + L + i * pw, y, pw, ph); float f = spring(id_(id_("bar"), i), hv, 24, 0); if (f > .01f) rect(x + L + i * pw, y, pw, ph, alpha(0xffffffff, .07f * f)); if (ha > 0) rect(bx, y + ph - ha, bw, ha, mixCol(T(), 0xffffffff, .3f * f), hb > 0 ? 0 : 3); if (hb > 0) rect(bx, y + ph - ha - hb, bw, std::max(1.f, hb - (ha > 0 ? 1.5f : 0)), 0x747b7fff, 3);
    if (hv) t = tr ? "Second " + std::to_string(i + 1) + ": on target " + fmt("%.0f%%", a * 100) + ", off " + fmt("%.0f%%", b * 100) : "Second " + std::to_string(i + 1) + ": " + fmt("%.0f hit, ", a) + fmt("%.0f missed", b); }
  int every = r.timeline.size() <= 40 ? 10 : r.timeline.size() <= 70 ? 15 : 30; for (size_t s = every; s <= r.timeline.size(); s += every) { Enter e(12 + 10.f * s / r.timeline.size(), 0, 14); text(TXT, 13, x + L + s * pw, y + h - 2, std::to_string(s) + " s", DIM, s + every > r.timeline.size() ? RIGHT : CENTER); } if (!t.empty()) tip(t);
}
static void placement(const Result& r, float x, float y, float w, float h) {
  float cx = x + w / 2, cy = y + h / 2, k = h / 6.4f, g = easeBack(ramp01(enterT, .45, .5)), e = easeOut(ramp01(enterT, .4, .6)); rect(cx - k * g, cy - k * g, k * 2 * g, k * 2 * g, WELL, k); ring(cx - k * g, cy - k * g, k * 2 * g, k * 2 * g, 0x5d6265ff, k, 1); rect(cx - w / 2 * e, cy, w * e, 1, LINE); rect(cx, cy - h / 2 * e, 1, h * e, LINE); int out = 0; size_t N = r.shotsXY.size();
  for (int pass = 0; pass < 2; pass++) for (size_t i = N > 900 ? N - 900 : 0; i < N; i++) { V3 p = r.shotsXY[i]; if ((int)p.z != pass) continue; float px = cx + p.x * k, py = cy - p.y * k; if (px < x || px > x + w || py < y || py > y + h) { out++; continue; } double d = .7 + .9 * i / std::max<size_t>(1, N); float z = easeBack(ramp01(enterT, d, .3)); if (z <= 0) continue; if (pass) rect(px - 3 * z, py - 3 * z, 6 * z, 6 * z, alpha(T(), .85f), 3); else ring(px - 3.5f * z, py - 3.5f * z, 7 * z, 7 * z, 0xb9bfc2ff, 3.5f, 1.4f); }
  if (out) text(TXT, 13, x + w, y + h - 4, std::to_string(out) + " further out", DIM, RIGHT);
}
static float hash1(int n) { uint32_t h = n * 374761393u; h = (h ^ (h >> 13)) * 1274126177u; return (h ^ (h >> 16)) / 4294967296.f; }
static void confetti(float x, float y, double t) { if (!S.motion || t < 0 || t > 2.6) return; for (int i = 0; i < 110; i++) { float a = hash1(i) * 6.283f, v = 160 + 560 * hash1(i + 500), vx = std::cos(a) * v, vy = std::sin(a) * v * .8f - 260, drag = (1 - std::exp(-2.2f * t)) / 2.2f, px = x + vx * drag, py = y + vy * drag + 260 * t * t, r = 3 + 6 * hash1(i + 900), an = t * (4 + 9 * hash1(i + 70)) + i, k = sat((2.6 - t) / .8); Col c = i % 3 ? T() : i % 2 ? INK : 0x8b9093ff; float w = r * std::fabs(std::cos(an * 1.3f)) + 1; lineSeg(px - std::cos(an) * r, py - std::sin(an) * r, px + std::cos(an) * r, py + std::sin(an) * r, w, alpha(c, k), alpha(c, k)); } }
static void results() {
  const Result& r = A.last; bool tr = MODES[r.mode].track; float W = std::min(1180.f, VW - 88), x = (VW - W) / 2, y = 62; bool ready = nowMs() - A.resultAt > 450;
  textFx(BIG, 34, x, y, std::string(MODES[r.mode].name) + ", " + LEVELS[r.level] + ", " + std::to_string(r.length) + " s", INK, LEFT, RISE, enterT, .012f); const double DUR = 1.15; float punch = spring(id_("scoreP"), 0, 16, .5f); if (rose(id_("scoreDone"), enterT > DUR)) { springKick(id_("scoreP"), 3); if (r.score > 0) sfx::hit(16); }
  { Layer l(0, (1 - easeOut(ramp01(enterT, 0, .5))) * 60, sat(ramp01(enterT, 0, .2)), 1 + punch, x, y + 122); text(HUGE_, 156, x - 5, y + 122, countUp(r.score, enterT, DUR, num), INK); }
  bool top = !r.custom && r.score > 0 && (!A.hasBest || r.score > A.best.score); std::string v = r.custom ? "Custom target size or speed, so this run does not set a best" : top ? (A.hasBest ? "New best, " + num(r.score - A.best.score) + " above the last one" : "First best score at this setup") : A.hasBest ? num(A.best.score - r.score) + " below your best" : "No targets broken this time";
  if (A.hasPrev && !r.custom) v += ". Last run: " + num(A.prevScore); if (!A.saved) v += ". This run could not be saved to disk"; double vt = enterT - DUR; if (top) { float d = easeBack(ramp01(vt, 0, .4)) * 6.5f; rect(x + 6.5f - d, y + 165.5f - d, d * 2, d * 2, T(), d); if (vt > 0) glow(x + 6.5f, y + 165.5f, 40, alpha(T(), .5f)); } textFx(BOLD, 16.5f, x + (top ? 23 : 0), y + 171, v + ".", INK, LEFT, RISE, S.motion ? vt : 9, .008f);
  float bx = x + W - 126; bool a, n, g; { Enter e(6, 60, 0); a = button(bx, y + 60, 126, 58, "Modes"); } bx -= 146; { Enter e(5, 60, 0); n = button(bx, y + 60, 136, 58, "Next mode"); } bx -= 178; { Enter e(4, 60, 0); g = button(bx, y + 60, 168, 58, "Play again", true); } { Enter e(7, 60, 0); text(TXT, 14, bx, y + 140, "R plays again, Esc goes back", DIM); if (A.sensTo > 0) text(BOLD, 15, bx, y + 164, A.sensTo != A.sensFrom ? "Tuned your sensitivity: " + sensText(S.game, A.sensFrom) + " to " + sensText(S.game, A.sensTo) : "Tuning: no change needed after this run", T()); }
  using F = std::function<std::string(double)>; F i0 = num, f1 = [](double q) { return fmt("%.1f", q); }; struct Fig { std::string k; double v; F f; }; std::vector<Fig> f;
  if (tr) f = {{"Time on target", r.accuracy, pct}, {"Targets broken", (double)r.kills, i0}, {"Average reaction", r.react, ms}, {"Average time to kill", r.ttk, ms}, {"Longest hold", r.bestStreak, [](double q) { return fmt("%.1f s", q); }}, {"Time off target", std::max(0.0, r.fireTime - r.onTime), [](double q) { return fmt("%.1f s", q); }}};
  else f = {{"Accuracy", r.accuracy, pct}, {"Targets hit", (double)r.kills, i0}, {"Shots missed", (double)r.missed, i0}, {"Average reaction", r.react, ms}, {"Average time to kill", r.ttk, ms}, {"Longest streak", r.bestStreak, i0}};
  if (r.mode == FLICK || r.mode == SPEED) f.insert(f.begin() + 3, Fig{"Got away", (double)r.expired, i0}); if (r.mode == PRECISION) f.push_back({"Distance from centre", r.centre * 100, [](double q) { return fmt("%.0f%%", q); }}); f.push_back({"Targets per minute", r.perMinute, f1}); f.push_back({"Highest score", std::max(A.hasBest ? A.best.score : 0.0, r.custom ? 0.0 : r.score), i0}); f.push_back({"Session length", r.seconds, clockText}); if (r.level == 4) f.push_back({"Highest level", r.peak + 1, f1});
  y += 194; rect(x, y, W * easeOut(ramp01(enterT, .15, .7)), 1, LINE); int cols = 6; float cw = W / cols; for (size_t i = 0; i < f.size(); i++) { Enter e(5 + i, 0, 34); float fx = x + (i % cols) * cw, fy = y + 28 + (i / cols) * 68; text(TXT, 14, fx, fy, f[i].k, DIM); text(BIG, 40, fx, fy + 36, countUp(f[i].v, std::max(0.0, enterT - .2 - i * .05), .9, f[i].f), INK); }
  y += 28 + ((f.size() + cols - 1) / cols) * 68 + 12; float ph = std::max(90.f, VH - y - 92), lw = tr ? W : W * .63f, ky = y + 22; { Enter e(12, 0, 30); text(BIG, 25, x, y, tr ? "On target, second by second" : "Hits and misses, second by second", INK); rect(x, ky - 9, 10, 10, T(), 2); float kx = x + 16 + text(TXT, 14, x + 16, ky, tr ? "On target" : "Hit", DIM) + 16; rect(kx, ky - 9, 10, 10, 0x747b7fff, 2); text(TXT, 14, kx + 16, ky, tr ? "Firing, off target" : "Missed", DIM); }
  if (!tr) { float px = x + W * .69f; { Enter e(14, 0, 30); text(BIG, 25, px, y, "Where your shots landed", INK); text(TXT, 14, px, ky, "The circle is the target. Hollow dots are misses.", DIM); } placement(r, px, y + 34, W * .31f, ph); }
  timeline(r, x, y + 38, lw, ph - 4); std::string s; for (auto& t : adviceFor(r)) s += (s.empty() ? "" : " ") + t; textBoxFx(TXT, 15, x, VH - 34, W, 20, s, 0xc6caccff, enterT - 1.1); if (top) confetti(x + 230, 150, enterT - DUR);
  if (ready) { if (g) startRun(); else if (a) go(MENU); else if (n) { S.mode = (S.mode + 1) % 8; saveSettings(); go(MENU); } }
}

/* ---------- Progress ---------- */
static float progScroll = 0; static double armed = -1e9;
static void progress() {
  float W = std::min(1180.f, VW - 88), x = (VW - W) / 2;
  if (runs.empty()) { textFx(HUGE_, 64, x, 210, "No runs yet", INK, LEFT, RISE, enterT, .03f); textBoxFx(TXT, 17, x, 246, 480, 25, "Finish one run and your best scores, accuracy and trend for each mode appear here.", DIM, enterT - .2); Enter e(8, 0, 40); if (button(x, 306, 200, 58, "Choose a mode", true, 26)) go(MENU); return; }
  double secs = 0; int kills = 0, sh = 0, hi = 0; for (auto& r : runs) { secs += r.seconds; kills += r.kills; if (!MODES[r.mode].track) { sh += r.shots; hi += r.hits; } } struct G { const char* k; double v; std::function<std::string(double)> f; }; const G f[] = {{"Time trained", secs, clockText}, {"Runs", (double)runs.size(), num}, {"Targets broken", (double)kills, num}, {"Accuracy, clicking modes", sh ? (double)hi / sh : 0, pct}};
  float top = 78; progScroll = std::max(0.f, progScroll - in.wheel * 60); float ps = spring(id_("progScroll"), progScroll, 18, 0); clip(0, top, VW, VH - top); float y = top + 26 - ps, y0 = y;
  for (int i = 0; i < 4; i++) { Enter e(i, 0, 40); text(TXT, 14, x + i * W / 4, y, f[i].k, DIM); text(BIG, 42, x + i * W / 4, y + 38, countUp(f[i].v, std::max(0.0, enterT - i * .05), .9, f[i].f), INK); } y += 84;
  const float c[] = {0, .24f, .35f, .50f, .62f, .75f, .82f}; const char* h[] = {"Mode", "Best score", "Set at", "Accuracy", "Time to kill", "Runs", "Accuracy, last 20 runs"}; { Enter e(4, 0, 20); for (int i = 0; i < 7; i++) text(TXT, 14, x + c[i] * W, y, h[i], DIM); } y += 12;
  auto row = [&](int n, float hgt, uint64_t id) { rect(x, y, W * easeOut(ramp01(enterT, n * .032, .7)), 1, 0x1b1e20ff); bool hv = hover(x - 12, y, W + 24, hgt); float q = spring(id, hv, 16, .1f); if (q > .01f) { rect(x - 12, y + 1, W + 24, hgt - 1, alpha(0xffffffff, .04f * q), 5); rect(x - 12, y + hgt / 2 - 10 * q, 2.5f, 20 * q, alpha(T(), q), 1.2f); } return q * 5; };
  for (int m = 0; m < 8; m++) { std::vector<const Run*> mine; for (auto& r : runs) if (r.mode == m) mine.push_back(&r); int n = mine.size(); const Run* b = bestOfMode(m); size_t s0 = n > 20 ? n - 20 : 0; double ac = 0, tk = 0; int an = 0, tn = 0; for (size_t i = s0; i < mine.size(); i++) { ac += mine[i]->accuracy; an++; if (mine[i]->ttk > 0) { tk += mine[i]->ttk; tn++; } }
    Enter en(5 + m, -50, 0); float o = row(5 + m, 42, id_(id_("prow"), m)), by = y + 29; text(BIG, 28, x + o, by, MODES[m].name, INK); text(BIG, 28, x + c[1] * W, by, b ? countUp(b->score, std::max(0.0, enterT - .2 - m * .04), .9, num) : "–", INK); if (b) text(TXT, 15, x + c[2] * W, by - 2, std::string(LEVELS[b->level]) + ", " + std::to_string(b->length) + " s", DIM); text(TXT, 16, x + c[3] * W, by - 2, an ? pct(ac / an) : "–", INK); text(TXT, 16, x + c[4] * W, by - 2, tn ? ms(tk / tn) : "–", INK); text(TXT, 16, x + c[5] * W, by - 2, std::to_string(n), INK);
    if (an >= 2) { float lo = 1, hi2 = 0; for (size_t i = s0; i < mine.size(); i++) { lo = std::min(lo, (float)mine[i]->accuracy); hi2 = std::max(hi2, (float)mine[i]->accuracy); } float sp = std::max(hi2 - lo, .05f), md = (lo + hi2) / 2, sx = x + c[6] * W, sw = W * .17f, px = 0, py = 0, upto = easeInOut(ramp01(enterT, .35 + m * .05, .8)) * (an - 1); for (int i = 0; i < an; i++) { float qx = sx + sw * i / (an - 1), qy = y + 20 - ((float)mine[s0 + i]->accuracy - md) / sp * 20; if (i) { float k = sat(upto - (i - 1)); if (k <= 0) break; qx = mix(px, qx, k); qy = mix(py, qy, k); lineSeg(px, py, qx, qy, 2, FAINT, FAINT); } px = qx; py = qy; } glow(px, py, 14, alpha(T(), .5f)); rect(px - 4, py - 4, 8, 8, T(), 4); }
    y += 42; }
  y += 40; { Enter e(13, 0, 24); text(BIG, 28, x, y, "Latest runs", INK); } y += 28; const float d[] = {0, .16f, .34f, .52f, .64f, .75f, .87f}; const char* g[] = {"When", "Mode", "Setup", "Score", "Accuracy", "Reaction", "Per minute"}; { Enter e(14, 0, 20); for (int i = 0; i < 7; i++) text(TXT, 14, x + d[i] * W, y, g[i], DIM); } y += 12;
  for (int i = (int)runs.size() - 1, k = 0; i >= 0 && k < 15; i--, k++) { const Run& r = runs[i]; Enter en(15 + k * .7f, -40, 0); float o = row(15 + k, 36, id_(id_("lrow"), k)); char t[40]; std::time_t at = r.at; std::strftime(t, 40, "%d %b, %H:%M", std::localtime(&at)); float by = y + 24; text(TXT, 15.5f, x + o, by, t, INK); text(TXT, 15.5f, x + d[1] * W, by, MODES[r.mode].name, INK); text(TXT, 15.5f, x + d[2] * W, by, std::string(LEVELS[r.level]) + ", " + std::to_string(r.length) + " s" + (r.custom ? ", custom" : ""), DIM); text(BIG, 25, x + d[3] * W, by + 1, num(r.score), INK); text(TXT, 15.5f, x + d[4] * W, by, pct(r.accuracy), INK); text(TXT, 15.5f, x + d[5] * W, by, ms(r.react), INK); text(TXT, 15.5f, x + d[6] * W, by, fmt("%.1f", r.perMinute), INK); y += 36; }
  y += 40; bool arm = nowMs() - armed < 4000; if (link(x, y, arm ? "Press again to delete them all" : "Delete all runs", false, 15)) { if (arm) { clearRuns(); progScroll = 0; armed = -1e9; } else armed = nowMs(); } y += 40;
  float content = y - y0; unclip(); progScroll = std::min(progScroll, std::max(0.f, content - (VH - top) + 26));
}

/* ---------- Pause and mouse test ---------- */
static void pauseScreen() {
  rect(0, 0, VW, VH, alpha(0x000000c8, easeOut(ramp01(enterT, 0, .25)))); float w = 320, x = (VW - w) / 2, y = VH / 2 - 180; { float e = easeOut(ramp01(enterT, 0, .5)); rect(VW / 2 - VW / 2 * e, y - 40, VW * e, 1, alpha(T(), .8f * (1 - e) + .12f)); } textFx(HUGE_, 74, x - 2, y + 46, "Paused", INK, LEFT, RISE, enterT, .03f); int act = 0; const char* l[] = {"Resume", "Restart", "Settings", "Back to modes"};
  for (int i = 0; i < 4; i++) { Enter e(2 + i * 1.5f, 0, 46); if (button(x, y + (i ? 82 + i * 60 : 72), w, i ? 50 : 60, l[i], i == 0)) act = i + 1; } if (act == 1) resumeRun(); else if (act == 2) startRun(); else if (act == 3) { A.back = PAUSE; go(SETTINGS); } else if (act == 4) { A.back = MENU; go(MENU); }
}
static std::string cmText = "10"; static bool cmEdit = false;
static void mouseScreen() {
  float w = 720, x = (VW - w) / 2, y = std::max(40.f, VH / 2 - 320); bool on = SDL_GetWindowRelativeMouseMode(A.win); textFx(HUGE_, 52, x, y + 40, "Mouse test", INK, LEFT, RISE, enterT, .03f); Enter all(2, 0, 50); text(TXT, 16, x, y + 70, on ? "Move in fast circles. Esc lets the mouse go." : "Click the pad, then move your mouse in fast circles for a few seconds.", DIM);
  float py = y + 90, ph = 210; rect(x, py, w, ph, 0x0b0d0eff, 6); ring(x, py, w, ph, mixCol(0x2d3134ff, T(), spring(id_("pad"), on, 14, .2f)), 6, 1); if (on) glow(x + w * (A.trail.empty() ? .5f : A.trail.back().x), py + ph * (A.trail.empty() ? .5f : A.trail.back().y), 60, alpha(T(), .35f)); clip(x + 1, py + 1, w - 2, ph - 2); for (size_t i = 1; i < A.trail.size(); i++) { float a = (float)i / A.trail.size(); lineSeg(x + A.trail[i - 1].x * w, py + A.trail[i - 1].y * ph, x + A.trail[i].x * w, py + A.trail[i].y * ph, 2, alpha(T(), a), alpha(T(), a)); } unclip();
  if (!on && clicked(x, py, w, ph)) { A.stamps.clear(); A.trail.clear(); A.ageSum = A.ageN = 0; capture(true); }
  std::vector<double> gaps; for (size_t i = A.stamps.size() > 800 ? A.stamps.size() - 800 : 1; i < A.stamps.size(); i++) { double d = A.stamps[i] - A.stamps[i - 1]; if (d > .02 && d < 20) gaps.push_back(d); } double hz = 0; if (gaps.size() > 20) { std::sort(gaps.begin(), gaps.end()); size_t a = gaps.size() / 10, b = gaps.size() - a; double t = 0; for (size_t i = a; i < b; i++) t += gaps[i]; hz = 1000 / (t / (b - a)); for (int n : {125, 250, 500, 1000, 2000, 4000, 8000}) if (std::fabs(hz - n) / n < .12) hz = n; }
  const std::pair<const char*, std::string> f[] = {{"Mouse capture", on ? "On" : "Off"}, {"Reads the mouse", S.raw ? "Directly" : "With desktop speed"}, {"Polling rate", hz ? fmt("%.0f Hz", hz) : "–"}, {"Mouse to picture sent", A.delay > 0 ? fmt("%.1f ms", A.delay) : "–"}}; for (int i = 0; i < 4; i++) { text(TXT, 14, x + i * w / 4, py + ph + 32, f[i].first, DIM); text(BIG, 30, x + i * w / 4, py + ph + 62, f[i].second, INK); }
  float q = py + ph + 92; rect(x, q, w, 1, LINE); text(BOLD, 17, x, q + 32, "Measure your real DPI", INK); textBox(TXT, 15, x, q + 56, w, 21, "Put the mouse against a ruler and press Record. Slide it sideways by this distance, then click.", DIM);
  float r = q + 78; text(TXT, 16, x, r + 26, "Distance", INK); rect(x + 80, r, 84, 40, WELL, 5); ring(x + 80, r, 84, 40, cmEdit ? T() : 0x2d3134ff, 5, 1); text(TXT, 16, x + 154, r + 26, cmText, INK, RIGHT); text(TXT, 16, x + 172, r + 26, "cm", DIM); if (clicked(x + 80, r, 84, 40)) { cmEdit = true; cmText.clear(); SDL_StartTextInput(A.win); } else if (in.pressed) cmEdit = false;
  if (cmEdit) { for (char c : in.text) if ((isdigit(c) || c == '.') && cmText.size() < 5) cmText += c; if (in.key(SDLK_BACKSPACE) && !cmText.empty()) cmText.pop_back(); if (in.key(SDLK_RETURN)) cmEdit = false; }
  if (button(x + 216, r, 120, 40, A.rec ? "Recording" : "Record") && !A.rec) { A.recX = 0; A.measured = 0; A.note = "Slide now, then click."; A.rec = true; capture(true); }
  if (A.rec && in.pressed && on) { A.rec = false; capture(false); double cm = std::max(1.0, std::strtod(cmText.c_str(), nullptr)), n = std::fabs(A.recX); if (n < 40) A.note = "Hardly any movement was recorded. Try a longer slide."; else { A.measured = std::lround(n / (cm / 2.54)); A.note = fmt("%.0f counts is ", n) + std::to_string(A.measured) + " DPI, so a full turn takes " + fmt("%.1f cm.", cmPer360(A.measured)); } }
  if (A.measured && button(x + 346, r, 150, 40, "Use " + std::to_string(A.measured) + " DPI")) { S.dpi = clampv(A.measured, 100, 6400); saveSettings(); A.measured = 0; A.note = "Saved."; }
  text(TXT, 15, x, r + 68, A.note, INK); if (button(x + w - 110, r + 88, 110, 46, "Done", true, 23)) { capture(false); go(A.mouseBack); }
}

void drawPerf() {
  if (A.screen == RESULTS || A.screen == PROGRESS || A.screen == MOUSE || A.screen == TUNE || (!S.showFps && !S.perf)) return; float x = VW - 44; auto line = [&](int i, const std::string& s) { shadowText(BOLD, 15, x, 46 + i * 21, s, 0xdfe2e3ff, RIGHT); };
  if (!S.perf) { line(0, fmt("%.0f fps", A.fps)); return; }
  line(0, fmt("%.0f fps, ", A.fps) + fmt("1%% low %.0f", A.low)); line(1, A.delay > 0 ? fmt("Mouse to picture sent %.2f ms", A.delay) : "Mouse to picture sent –"); line(2, fmt("Processor %.2f ms", A.cpu) + fmt(", graphics %.2f ms", A.gpuWait)); line(3, A.gpuName); line(4, std::to_string(A.pw) + "×" + std::to_string(A.ph) + ", " + A.driver + fmt(", monitor %.0f Hz", A.hz)); line(5, std::to_string(drawCalls) + " draw calls" + fmt(", sound %.0f ms", audioMs()));
}
/* ---------- Opening, closing, and the move from one screen to the next ---------- */
static double introT = 0, closeT = -1; static Screen now_ = MENU, old_ = MENU; static double oldT = 9; static bool first = true;
static int order(Screen s) { switch (s) { case MENU: return 0; case TUNE: return 1; case PROGRESS: return 2; case SETTINGS: return 3; default: return 4; } }
static bool dark(Screen s) { return s == PROGRESS || s == RESULTS || s == MOUSE || s == TUNE; }
static float cover_ = 1; float worldCover() { return cover_; }
void askQuit() { if (S.motion) { if (closeT < 0) { closeT = 0; sfx::end(); } } else A.quit = true; }
static void page(Screen s, double dt) { switch (s) { case MENU: menu(dt); break; case SETTINGS: settings(); break; case PROGRESS: progress(); break; case PAUSE: pauseScreen(); break; case RESULTS: results(); break; case MOUSE: mouseScreen(); break; case TUNE: tuneScreen(); break; case GAME: break; } }
static bool intro() {                                         // aim, fire, name: about a second and a half, any key skips it
  const double END_ = 1.55; if (introT >= END_) return false; if (!S.motion || in.pressed || !in.keys.empty()) { introT = END_; pressX = pressY = -9999; return false; } double was = introT; introT += uiDt; double t = introT; const float cx = VW / 2, cy = VH / 2, HIT = .58f; if (was < HIT && t >= HIT) { sfx::shot(); sfx::hit(10); }
  float q = easeInOut(t / .5), gone = sat((t - HIT) / .18), out = sat((t - 1.15) / .4); if (gone < 1) { float d = mix(VW * .55f, 26, q), l = mix(260, 16, q); Col c = alpha(INK, 1 - gone); for (int i = 0; i < 4; i++) { float dx = i == 0 ? 1 : i == 1 ? -1 : 0, dy = i == 2 ? 1 : i == 3 ? -1 : 0; lineSeg(cx + dx * d, cy + dy * d, cx + dx * (d + l), cy + dy * (d + l), 3, c, c); } float r = 17 * easeBack((t - .18) / .3); if (t < HIT && r > 0) { glow(cx, cy, r * 5, alpha(T(), .5f)); rect(cx - r, cy - r, r * 2, r * 2, T(), r); } }
  double b = t - HIT; if (b > 0) { float e = easeOut(b / .5); ring(cx - 220 * e, cy - 220 * e, 440 * e, 440 * e, alpha(T(), .8f * (1 - e)), 999, 3); glow(cx, cy, 420, alpha(T(), .55f * (1 - e))); for (int i = 0; i < 46; i++) { float a = hash1(i) * 6.283f, v = 120 + 560 * hash1(i + 40), k = (1 - std::exp(-3.f * b)) / 3, px = cx + std::cos(a) * v * k, py = cy + std::sin(a) * v * k + 220 * b * b, r = (3 + 7 * hash1(i + 90)) * (1 - sat(b / .9)); if (r > .2f) lineSeg(px - std::cos(a + b * 9) * r, py - std::sin(a + b * 9) * r, px + std::cos(a + b * 9) * r, py + std::sin(a + b * 9) * r, r, T(), T()); } }
  if (b > .02) { float m = easeInOut(out), sz = 36, k = mix(4.6f, 1, m), w = textW(HUGE_, sz, "Zeroed"), tx = mix(cx - w * 4.6f / 2, listX, m), ty = mix(cy + 58, 50, m); Layer l(0, 0, 1, k / 4.6f, tx, ty); textFx(HUGE_, sz * 4.6f, tx, ty, "Zeroed", INK, LEFT, RISE, b - .02, .035f); }
  return true;
}
void drawScreens(double dt) {
  if (in.pressed) { pressX = in.mx; pressY = in.my; } hot = false;
  if (editing) { for (char c : in.text) if ((isdigit((unsigned char)c) || c == '.') && editText.size() < 7) editText += c; if (in.key(SDLK_BACKSPACE) && !editText.empty()) editText.pop_back(); if (in.key(SDLK_RETURN) || in.key(SDLK_KP_ENTER) || in.key(SDLK_TAB)) commitEdit(); else if (in.key(SDLK_ESCAPE)) { editing = nullptr; SDL_StopTextInput(A.win); } }
  if (first) { if (intro()) { cover_ = 1; return; } first = false; now_ = old_ = A.screen; enterT = 0; mark(id_("logoT")); }
  if (A.screen != now_) { old_ = now_; now_ = A.screen; oldT = 0; enterT = 0; enterDir = order(now_) >= order(old_) ? 1 : -1; }
  enterT += uiDt; oldT += uiDt; cover_ = spring(id_("cover"), dark(now_), dark(now_) ? 22 : 11, 0); if (std::fabs(cover_ - dark(now_)) < .004f) cover_ = dark(now_); if (cover_ > 0) rect(0, 0, VW, VH, alpha(0x000000ff, sat(cover_)));
  if (oldT < .2 && S.motion && old_ != now_ && old_ != GAME) { Input keep = in; in = Input(); in.mx = in.my = -9999; double e = enterT; enterT = 9; float q = sat(oldT / .2); { Layer l(-enterDir * 90 * easeIn(q), 0, 1 - q, old_ == MENU && now_ == GAME ? 1 + .12f * easeIn(q) : 1, VW / 2, VH / 2); page(old_, 0); } enterT = e; in = keep; }
  page(now_, dt); bool head = now_ == MENU || now_ == TUNE || now_ == PROGRESS || (now_ == SETTINGS && A.back == MENU); float hv = spring(id_("head"), head, 13, .2f); if (hv > .01f) header(hv, head);
  // A ring trails the pointer and opens over anything you can press. The real pointer is untouched, so it stays instant.
  if (now_ != GAME && S.motion) { float px = spring(id_("ptrX"), in.mx, 26, .1f), py = spring(id_("ptrY"), in.my, 26, .1f), g = spring(id_("ptrH"), hot, 18, .5f), dn = spring(id_("ptrD"), in.down, 28, .4f), r = 9 + 9 * g - 5 * dn; bool inside = in.mx > 1 && in.my > 1 && in.mx < VW - 1 && in.my < VH - 1; float v = spring(id_("ptrV"), inside, 12, 0); if (r > 1) ring(px - r, py - r, r * 2, r * 2, alpha(mixCol(INK, T(), g), .55f * v), r, 1.5f); }
  if (closeT >= 0) { closeT += uiDt; float a = easeIn(sat(closeT / .26)), b = easeIn(sat((closeT - .24) / .2)), hh = (VH / 2 - 1.5f) * a; rect(0, 0, VW, hh, 0x000000ff); rect(0, VH - hh, VW, hh, 0x000000ff); if (closeT > .24) { rect(0, 0, VW, VH, 0x000000ff); float w = VW * (1 - b); glow(VW / 2, VH / 2, 30 + w * .16f, alpha(T(), .3f)); rect(VW / 2 - w / 2, VH / 2 - 1.5f, w, 3, T(), 1.5f); } if (closeT > .5) A.quit = true; }
}
