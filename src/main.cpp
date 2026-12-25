// The loop. Order matters more than anything else here:
//   1. wait until the graphics card has finished the previous frame, so none can queue up
//   2. wait for the frame limiter, if one is set
//   3. read the mouse, as late as possible
//   4. move the targets, draw, send
// A click is judged inside step 3, with the exact aim of that moment.
#include "app.h"
#include "gl.h"
#include "assets.h"
#include "gun.h"
#include "tune.h"
#include "motion.h"
#include <unistd.h>
#include <cstdlib>
#include <ctime>
App A; Aim aim;
static double settleUntil = 0, limitNext = 0; static bool relWanted = false; static float muzX = 0, muzY = 0; static char** ARGV;
float muzzleX() { return muzX; } float muzzleY() { return muzY; }
// The camera glides between screens. The moment a run starts all of this is exactly zero, so it can never affect aim.
float viewShift() { static float v = 0; static double at = -1; if (at == uiT) return v; at = uiT; float to = A.screen == MENU ? 0.17f : A.screen == SETTINGS ? 0.21f : 0; v = spring(id_("shift"), to, 7, .1f); if ((A.phase == RUN && A.screen == GAME) || std::fabs(v - to) < .0004f) v = to; return v; }
static double camYaw = 0, camPitch = 0;            // where the menu camera was when the run was started

/* ---------- Window, mouse ---------- */
void capture(bool on) {
  if (relWanted == on) return; relWanted = on; SDL_SetWindowRelativeMouseMode(A.win, on); if (on) settleUntil = nowMs() + 40; else aim.firing = false;
}
void setFullscreen(bool on) { S.display = on ? 0 : 1; SDL_SetWindowFullscreen(A.win, on); if (!on) SDL_SetWindowSize(A.win, 1280, 720); saveSettings(); }
static void applyVsync() { SDL_GL_SetSwapInterval(S.vsync ? 1 : 0); }
static void readDisplay() { const SDL_DisplayMode* m = SDL_GetCurrentDisplayMode(SDL_GetDisplayForWindow(A.win)); A.hz = m && m->refresh_rate > 1 ? m->refresh_rate : 60; }
static void sizeChanged() { SDL_GetWindowSizeInPixels(A.win, &A.pw, &A.ph); A.pw = std::max(A.pw, 1); A.ph = std::max(A.ph, 1); resizeGfx(A.pw, A.ph, S.scale); }
[[noreturn]] static void relaunch() { saveSettings(); waitDetect(); closeAudio(); SDL_Quit(); execv("/proc/self/exe", ARGV); _exit(1); }
bool tuneDirty = false;
void settingChanged(const char* k) {
  auto is = [&](const char* s) { return !strcmp(k, s); };
  if (is("raw")) SDL_SetHint(SDL_HINT_MOUSE_RELATIVE_SYSTEM_SCALE, S.raw ? "0" : "1");
  else if (is("display")) setFullscreen(S.display == 0); else if (is("vsync")) applyVsync(); else if (is("scale")) resizeGfx(A.pw, A.ph, S.scale); else if (is("detail")) loadRange(S.detail);
  else if (is("gpu")) relaunch(); else if (is("game") || is("sens") || is("dpi")) tuneDirty = true; else if ((is("tSize") || is("tSpeed")) && A.phase == DEMO) startDemo();
}

/* ---------- Screens and runs ---------- */
static void report(const char* what);
// Leaving a run for good: give the player's own sensitivity back and keep what the test has measured so far.
static void leaveRun() { if (A.s.mode == TUNING && !A.s.demo) { tune::finish(true); A.s.mode = GRIDSHOT; } tune::cancel(); fovOverride = 0; }
void go(Screen s) { if (s == MENU || s == TUNE || s == PROGRESS || (s == SETTINGS && A.back != PAUSE)) leaveRun(); if (s == MENU || (s == SETTINGS && A.back != PAUSE)) { if (A.phase != DEMO || s != A.screen) { A.screen = s; startDemo(); } } A.screen = s; A.screenAt = nowMs(); in.pressed = in.released = false; }
void switchDemo() { if (S.shards && S.motion) for (auto& t : A.s.t) if (t.on) fx::burst(t, {}); double y = aim.yaw, p = aim.pitch; startDemo(); aim.yaw = y; aim.pitch = p; }
void startDemo() { aim.live = false; aim.yaw = aim.pitch = 0; A.s.demo = true; A.s.reset(S.mode, S.level == 4 ? 1 : S.level, 1e9); fx::clearMarks(); A.phase = DEMO; A.demoWait = 0.8; }
static void countIn() { A.phase = COUNT; A.count = BEAT * 3; A.shown = 0; A.back = MENU; aim.firing = false; aim.live = true; A.screen = GAME; A.screenAt = nowMs(); in.pressed = in.released = false; capture(true); }
void startTune() { camYaw = aim.yaw; camPitch = aim.pitch; leaveRun(); A.s.demo = false; A.s.reset(TUNING, 1, 1e9); fovOverride = GAMES[S.game].fov; fx::clearMarks(); tune::begin(A.s); countIn(); }
void startRun() { if (A.s.mode == TUNING && !A.s.demo && (A.screen == GAME || A.screen == PAUSE)) { startTune(); return; } camYaw = A.screen == MENU ? aim.yaw : 0; camPitch = A.screen == MENU ? aim.pitch : 0; leaveRun(); A.s.demo = false; A.s.reset(S.mode, S.level, LENGTHS[S.length]); aim.yaw = aim.pitch = 0; fx::clearMarks(); tune::coachBegin(A.s); countIn(); }
void resumeRun() { if (A.s.mode == TUNING) { aim.yaw = aim.pitch = 0; tune::resumeBlock(A.s); } countIn(); }
void pauseRun() { if (A.screen != GAME) return; report("paused"); aim.live = false; A.phase = HELD; capture(false); go(PAUSE); }
// A plain text file beside the program, so slow or uneven frames can be looked into later.
static void report(const char* what) {
  char exe[1024]; ssize_t n = readlink("/proc/self/exe", exe, sizeof exe - 1); if (n <= 0) return; exe[n] = 0; std::string f = std::string(exe).substr(0, std::string(exe).rfind('/')) + "/performance.txt";
  FILE* o = fopen(f.c_str(), "a"); if (!o) return; char t[40]; std::time_t at = std::time(nullptr); std::strftime(t, 40, "%Y-%m-%d %H:%M:%S", std::localtime(&at)); const char* l[] = {"monitor", "360", "500", "1000", "none"};
  fprintf(o, "%s  %s  %s, %s, %dx%d, monitor %.0f Hz, limit %s, vsync %d, fps %.0f, 1%% low %.0f, processor %.2f ms, graphics %.2f ms, mouse to picture sent %.2f ms\n", t, what, A.gpuName.c_str(), A.driver.c_str(), A.pw, A.ph, A.hz, l[S.limit], S.vsync, A.fps, A.low, A.cpu, A.gpuWait, A.delay); fclose(o);
}
static void finishRun() {
  report(MODES[A.s.mode].name); if (A.s.mode == TUNING) { aim.live = false; capture(false); sfx::end(); A.phase = IDLE; go(TUNE); return; }
  A.sensFrom = A.sensTo = 0; if (S.coach) { A.sensFrom = S.sens; double n = tune::coachEnd(A.s); if (n > 0) S.sens = n; A.sensTo = S.sens; saveSettings(); } tune::cancel();
  aim.live = false; capture(false); sfx::end(); A.phase = IDLE; Result r = A.s.result(); const Run* b = bestRun(r.mode, r.level, r.length); A.hasBest = b; if (b) A.best = *b; A.hasPrev = false;
  for (auto& q : runs) if (q.mode == r.mode && q.level == r.level && q.length == r.length && !q.custom) { A.hasPrev = true; A.prevScore = q.score; }
  A.saved = r.shots > 0 || r.fireTime > 0 ? addRun(r) : true; A.last = r; A.resultAt = nowMs(); for (auto& t : A.s.t) t.on = false; go(RESULTS);
}
static void popNumber(int v, bool small) { if (!S.damage || !v) return; static int side = 1; side = -side; auto& n = A.nums[A.numN]; A.numN = (A.numN + 1) % 12; n = {std::to_string(v), 0, rnd(26, 48), rnd(-42, -28), small}; }
static void hooks() {
  A.s.onHit = [](const Target& t, int v) { fx::burst(t, A.s.demo ? V3{} : aimDir(aim.yaw, aim.pitch)); if (A.s.demo) return; sfx::hit(MODES[A.s.mode].track ? 12 : A.s.streak); A.marker = 0; popNumber(v, false); };
  A.s.onMiss = [](V3 d) { sfx::miss(); V3 at, n; if (S.impacts && hitRoom(d, at, n)) fx::mark(at, n); };
  A.s.onExpire = [] { if (!A.s.demo) sfx::expire(); };
  A.s.onDamage = [](const Target& t, int v) { sfx::track(t.hp); A.marker = 0; popNumber(v, true); };
}
static void fire(double now) {
  if (A.phase != RUN || A.screen != GAME) return;
  float d = A.s.shoot(now); sfx::shot(); V3 dir = aimDir(aim.yaw, aim.pitch); fx::shot({}); A.tracerTo = V3{0, EYE, 0} + dir * (d > 0 ? d : 30); A.tracer = A.flash = 0;
}
void onKey(SDL_Keycode k) {
  if (k == SDLK_F11 || (k == SDLK_F && !typing() && A.screen != MOUSE)) { setFullscreen(S.display != 0); return; }
  if (typing()) return;
  switch (A.screen) {
    case GAME: if (k == SDLK_ESCAPE) pauseRun(); else if (k == SDLK_R) startRun(); break;
    case PAUSE: if (k == SDLK_ESCAPE || k == SDLK_RETURN) resumeRun(); else if (k == SDLK_R) startRun(); break;
    case RESULTS: if (nowMs() - A.resultAt < 450) break; if (k == SDLK_R || k == SDLK_RETURN) startRun(); else if (k == SDLK_ESCAPE) go(MENU); break;
    case MENU: if (k == SDLK_RETURN) startRun(); else if (k == SDLK_DOWN || k == SDLK_UP) { S.mode = (S.mode + (k == SDLK_DOWN ? 1 : 7)) % 8; sfx::hover(); saveSettings(); switchDemo(); } else if (k == SDLK_LEFT || k == SDLK_RIGHT) { S.level = (S.level + (k == SDLK_RIGHT ? 1 : 4)) % 5; sfx::hover(); saveSettings(); switchDemo(); } break;
    case SETTINGS: if (k == SDLK_ESCAPE) { saveSettings(); go(A.back == PAUSE ? PAUSE : MENU); } break;
    case MOUSE: if (k == SDLK_ESCAPE) { if (relWanted) { capture(false); A.rec = false; } else go(A.mouseBack); } break;
    case PROGRESS: case TUNE: if (k == SDLK_ESCAPE) go(MENU); break;
  }
}

/* ---------- Events ---------- */
// Some drivers stamp events with a clock of their own. A stamp that cannot be right is replaced by now.
static double stamp(Uint64 ns) { double at = ns / 1e6, n = nowMs(); return at > n || at < n - 50 ? n : at; }
static void events() {
  in.pressed = in.released = false; in.wheel = 0; in.text.clear(); in.keys.clear(); SDL_Event e;
  while (SDL_PollEvent(&e)) switch (e.type) {
    case SDL_EVENT_MOUSE_MOTION: {
      double at = stamp(e.motion.timestamp);
      if (aim.live) { if (at < settleUntil) break; double k = degPerCount() * RAD; aim.yaw -= e.motion.xrel * k; aim.pitch = clampv(aim.pitch - e.motion.yrel * k * S.vRatio * (S.invertY ? -1 : 1), -89.0 * RAD, 89.0 * RAD); aim.lastEvent = at; if (tune::testDeg > 0) tune::motion(at); }
      else if (relWanted && A.screen == MOUSE) { A.stamps.push_back(at); if (A.stamps.size() > 6000) A.stamps.erase(A.stamps.begin(), A.stamps.begin() + 3000); if (A.rec) A.recX += e.motion.xrel; V3 p = A.trail.empty() ? V3{.5f, .5f, 0} : A.trail.back(); p.x = clampv(p.x + e.motion.xrel * .0008f, 0.f, 1.f); p.y = clampv(p.y + e.motion.yrel * .0025f, 0.f, 1.f); A.trail.push_back(p); if (A.trail.size() > 400) A.trail.erase(A.trail.begin(), A.trail.begin() + 100); aim.lastEvent = at; }
      else { float d = SDL_GetWindowPixelDensity(A.win); in.mx = e.motion.x * d / UIS; in.my = e.motion.y * d / UIS; }
      break; }
    case SDL_EVENT_MOUSE_BUTTON_DOWN: if (e.button.button != SDL_BUTTON_LEFT) break; if (aim.live) { aim.firing = true; fire(stamp(e.button.timestamp)); } else { if (!relWanted) { float d = SDL_GetWindowPixelDensity(A.win); in.mx = e.button.x * d / UIS; in.my = e.button.y * d / UIS; } in.pressed = in.down = true; } break;
    case SDL_EVENT_MOUSE_BUTTON_UP: if (e.button.button != SDL_BUTTON_LEFT) break; aim.firing = false; if (in.down) in.released = true; in.down = false; break;
    case SDL_EVENT_MOUSE_WHEEL: in.wheel += e.wheel.y; break;
    case SDL_EVENT_TEXT_INPUT: in.text += e.text.text; break;
    case SDL_EVENT_KEY_DOWN: in.keys.push_back(e.key.key); if (!e.key.repeat) onKey(e.key.key); break;
    case SDL_EVENT_WINDOW_FOCUS_LOST: A.focused = false; aim.firing = false; if (A.screen == GAME) pauseRun(); break;
    case SDL_EVENT_WINDOW_FOCUS_GAINED: A.focused = true; break;
    case SDL_EVENT_WINDOW_PIXEL_SIZE_CHANGED: sizeChanged(); break;
    case SDL_EVENT_WINDOW_DISPLAY_CHANGED: case SDL_EVENT_DISPLAY_CURRENT_MODE_CHANGED: readDisplay(); break;
    case SDL_EVENT_WINDOW_ENTER_FULLSCREEN: S.display = 0; break; case SDL_EVENT_WINDOW_LEAVE_FULLSCREEN: S.display = 1; break;
    case SDL_EVENT_QUIT: A.quit = true; break;
  }
}

/* ---------- One frame ---------- */
static double cpuSum = 0, gpuSum = 0, delaySum = 0, perfAt = 0, lastFrame = 0, seenEvent = 0; static int perfN = 0, delayN = 0, ringAt = 0; static float ringMs[1000]; static GLsync fence = nullptr;
static void update(double dt, double now) {
  Session& s = A.s;
  if (A.phase == RUN && A.screen == GAME) { s.step(dt, now); if (s.over) finishRun(); }
  else if (A.phase == COUNT && A.screen == GAME) { A.count -= dt; int n = (int)std::ceil(A.count / BEAT); if (n != A.shown) { A.shown = n; if (n > 0) sfx::count(); else { A.phase = RUN; s.lastKill = 0; sfx::go(); } } }
  else if (A.phase == DEMO && (A.screen == MENU || A.screen == SETTINGS)) {
    s.step(dt, now); if ((A.demoWait -= dt) <= 0) { A.demoWait = MODES[s.mode].track ? 3.4 : rnd(.42f, .67f); Target* o = nullptr; for (auto& t : s.t) if (t.on && t.age > .25f && (!o || t.age > o->age)) o = &t; if (o) s.kill(*o, now, .3f); }
    float mx = in.mx / VW - .5f, my = in.my / VH - .5f; if (!S.motion) mx = my = 0; aim.yaw = std::sin(now * .00013) * .045 - spring(id_("parX"), clampv(mx, -.5f, .5f), 5, 0) * .10; aim.pitch = .02 + std::sin(now * .00017) * .012 - spring(id_("parY"), clampv(my, -.5f, .5f), 5, 0) * .055;
  }
}
static void draw(double dt) {
  drawCalls = 0; motionFrame(dt); double oy = 0, op = 0; float zoom = 1; if (A.phase == COUNT && S.motion && A.s.elapsed == 0) { double k = 1 - easeInOut((BEAT * 3 - A.count) / (BEAT * 1.6)); oy = camYaw * k; op = camPitch * k; zoom = 1 + .14f * k; }
  if (A.screen == GAME || A.screen == PAUSE) { float d = 1 - spring(id_("weapon"), 1, 9, .35f, 0); fx::weaponDrop = A.phase == RUN ? 0 : d; }
  View v = makeView(aim.yaw + oy, aim.pitch + op, (float)A.pw / A.ph, viewShift()); v.tx *= zoom; v.ty *= zoom;
  bool world = worldCover() < 1 || A.screen == GAME || A.screen == PAUSE; if (world) drawWorld(v, A.s, A.phase == HELD ? 0 : dt, S.weapon && (A.screen == GAME || A.screen == PAUSE)); else { glViewport(0, 0, A.pw, A.ph); glClearColor(0, 0, 0, 1); glClear(GL_COLOR_BUFFER_BIT); }
  smoothText(A.phase != RUN || A.screen != GAME); beginUi(A.pw, A.ph); muzX = VW / 2 + (GUN_MX - .5f) * VH * 16 / 9; muzY = VH * (1 - GUN_MY); if (A.screen == GAME || A.screen == PAUSE) drawHud(v, A.phase == HELD ? 0 : dt); drawScreens(dt); drawPerf(); endUi();
}
static double limitHz() { if (A.screen != GAME) return std::max(A.hz, 60.f); if (!A.focused) return 30; const double l[] = {A.hz, 360, 500, 1000, 0}; return l[S.limit]; }
static void frame() {
  double t0 = nowMs();
  if (fence) { glClientWaitSync(fence, GL_SYNC_FLUSH_COMMANDS_BIT, 100000000); glDeleteSync(fence); fence = nullptr; } double t1 = nowMs();
  if (double hz = S.vsync && A.screen != GAME ? 0 : limitHz(); hz > 0) { double gap = 1000 / hz; if (limitNext < t1 - gap) limitNext = t1; if (limitNext > t1) SDL_DelayPrecise((Uint64)((limitNext - t1) * 1e6)); limitNext += gap; }
  double t2 = nowMs(); events(); double now = nowMs(), dt = std::min((now - lastFrame) / 1000, 0.1); ringMs[ringAt] = now - lastFrame; ringAt = (ringAt + 1) % 1000; lastFrame = now;
  update(dt, now); draw(dt); double t3 = nowMs(); SDL_GL_SwapWindow(A.win); fence = glFenceSync(GL_SYNC_GPU_COMMANDS_COMPLETE, 0); double t4 = nowMs();
  cpuSum += t3 - t2; gpuSum += (t1 - t0) + (t4 - t3); perfN++; if (aim.lastEvent != seenEvent) { seenEvent = aim.lastEvent; double d = t4 - seenEvent; if (d < 100) { delaySum += d; delayN++; } }
  if (t4 - perfAt > 400) { A.fps = perfN * 1000 / (t4 - perfAt); A.cpu = cpuSum / perfN; A.gpuWait = gpuSum / perfN; A.delay = delayN ? delaySum / delayN : 0; std::vector<float> q(ringMs, ringMs + 1000); std::nth_element(q.begin(), q.begin() + 989, q.end()); A.low = 1000 / std::max(q[989], .01f); if (getenv("ZEROED_PROBE")) { printf("screen %d phase %d yaw %.5f pitch %.5f kills %d shots %d fps %.0f delay %.3f cpu %.3f gpu %.3f captured %d mode %d\n", A.screen, A.phase, aim.yaw, aim.pitch, A.s.kills, A.s.shots, A.fps, A.delay, A.cpu, A.gpuWait, relWanted, S.mode); fflush(stdout); } perfAt = t4; perfN = delayN = 0; cpuSum = gpuSum = delaySum = 0; }
}

/* ---------- Picture dump for tests ---------- */
static void savePpm(const std::string& f) { std::vector<unsigned char> p(A.pw * A.ph * 3); glPixelStorei(GL_PACK_ALIGNMENT, 1); glReadPixels(0, 0, A.pw, A.ph, GL_RGB, GL_UNSIGNED_BYTE, p.data()); FILE* o = fopen(f.c_str(), "wb"); if (!o) return; fprintf(o, "P6 %d %d 255\n", A.pw, A.ph); for (int y = A.ph - 1; y >= 0; y--) fwrite(&p[y * A.pw * 3], 1, A.pw * 3, o); fclose(o); }
int selfTest(); void picturesTune(const std::function<void(const char*)>&);
static int pictures(const std::string& dir) {
  auto shot = [&](const char* n) { bool st = A.phase == RUN || A.phase == HELD; for (int i = 0; i < (st ? 1 : 160); i++) draw(st ? .004 : .03); savePpm(dir + "/" + n + ".ppm"); }; auto play = [&](int m, double secs) { S.mode = m; startRun(); A.phase = RUN; for (int i = 0; i < 50; i++) draw(.03); for (double t = 0; t < secs; t += .02) A.s.step(.02, t * 1000 + 1); };
  auto aimAt = [&](const Target& t) { aim.yaw = std::atan2(-t.x, -t.z); aim.pitch = std::atan2(t.y - EYE, std::hypot(t.x, t.z)); }; go(MENU); for (int i = 0; i < 30; i++) A.s.step(.02, i * 20 + 1); for (int i = 0; i < 40; i++) { A.screenAt = 0; draw(.016); } shot("menu");
  for (int m : {0, 3, 5, 6, 7}) { play(m, .4); for (auto& t : A.s.t) if (t.on) { aimAt(t); break; } if (m == 0) { aim.yaw += .2; fire(500); aim.yaw -= .2; fire(520); for (int i = 0; i < 6; i++) draw(.003); } shot(("mode" + std::to_string(m)).c_str()); }
  play(0, 0); double t = 0; for (int i = 0; i < 260 && !A.s.over; i++) { t += 230; A.s.step(.23, t); for (auto& q : A.s.t) if (q.on) { aimAt(q); break; } if (i % 7 == 6) { aim.yaw -= .055 + .01 * (i % 3); aim.pitch += .02; } A.s.shoot(t); } while (!A.s.over) A.s.step(.05, t += 50); A.phase = RUN; finishRun(); shot("results"); go(PROGRESS); shot("progress"); A.back = MENU; for (int i = 0; i < 5; i++) { settingsTab(i); go(SETTINGS); shot(("set" + std::to_string(i)).c_str()); } go(MOUSE); shot("mouse"); picturesTune(shot); play(4, .6); A.phase = HELD; A.screen = PAUSE; for (int i = 0; i < 60; i++) draw(.03); shot("pause"); return 0;
}
// Plays through the interface with a pretend mouse and saves pictures of the movement itself. With ZEROED_FILM_ALL it saves
// every third frame in one numbered series, for making a video.
static int film(const std::string& dir) {
  int shot = 0; double clock = 1000; std::string cur; const bool whole = getenv("ZEROED_FILM_ALL"); auto roll = [&](const char* name, double secs, int every) { if (whole) { name = "all"; every = 3; } static int k = 0; if (cur != name) { cur = name; shot = 0; } int n = std::lround(secs * 60); for (int i = 0; i < n; i++) { clock += 1000 / 60.; update(1 / 60., clock); draw(1 / 60.); in.pressed = in.released = false; in.wheel = 0; in.text.clear(); in.keys.clear(); if (every && (whole ? k++ : i) % every == 0) { char b[80]; snprintf(b, 80, "/%s_%03d.ppm", name, shot++); savePpm(dir + b); } } };
  auto to = [&](float x, float y) { float a = in.mx, b = in.my; for (int i = 1; i <= 8; i++) { in.mx = mix(a, x, i / 8.f); in.my = mix(b, y, i / 8.f); roll("skip", 1 / 60., 0); } }; auto click = [&](float x, float y) { to(x, y); in.pressed = in.down = true; roll("skip", 2 / 60., 0); in.down = false; in.released = true; };
  in.mx = 600; in.my = 300; draw(0); roll("a_open", 2.4, 8); roll("skip", .6, 0); to(120, 300); roll("b_hover", .3, 3); click(120, 330); roll("c_mode", .7, 4); S.mode = 0; switchDemo(); roll("skip", 1, 0); float right = VW - 44; click(right - 700, VH - 54); roll("d_seg", .4, 3); to(right - 68, VH - 62); roll("e_start", .4, 4);
  click(196 + 60, 40); roll("f_tune", 1.7, 9); click(382, 40); roll("g_progress", 1.4, 8); click(466, 40); roll("h_settings", .9, 6); click(355, 105); roll("i_tab", .4, 2); click(520, 200); roll("j_control", .4, 4); to(right - 68, VH - 62); go(MENU); roll("k_menu", .6, 4); roll("skip", .5, 0);
  S.mode = 0; startRun(); roll("l_start", 2.5, 13); roll("skip", 1, 0); pauseRun(); roll("m_pause", .6, 4); resumeRun(); roll("skip", 2.6, 0); double t = clock; for (int i = 0; i < 280 && !A.s.over; i++) { t += 230; A.s.step(.23, t); for (auto& q : A.s.t) if (q.on) { aim.yaw = std::atan2(-q.x, -q.z); aim.pitch = std::atan2(q.y - EYE, std::hypot(q.x, q.z)); break; } if (i % 7 == 6) aim.yaw -= .055; A.s.shoot(t); } while (!A.s.over) A.s.step(.05, t += 50); finishRun(); roll("n_results", 3.0, 15); go(MENU); roll("skip", 1, 0); askQuit(); roll("o_quit", .5, 3); return 0;
}
int main(int argc, char** argv) {
  ARGV = argv; std::string mode = argc > 1 ? argv[1] : ""; if (mode == "--selftest") return selfTest();
  loadSettings(); loadRuns(); tune::load(); if (mode.empty() || mode == "--detect") detectAsync();
  if (mode == "--detect") { waitDetect(); Detected d = detected(); printf("mouse: %s (%s)\nRaw Accel running: %s\nDPI: %d from %s, steps: %s\nCS2 sensitivity: %g, resolution: %s\nMinecraft: %g%%\nscreen supports: %.0f Hz\n", d.mouse.c_str(), d.id.c_str(), d.rawAccel ? "yes" : "no", d.dpi, d.dpiFrom.c_str(), d.dpiSteps.c_str(), d.cs2Sens, d.cs2Res.c_str(), d.mcSens, d.panelHz); return 0; }
  // The graphics card is chosen by the driver libraries when they load, so this comes before anything else.
  const char* egl = "/usr/share/glvnd/egl_vendor.d/10_nvidia.json"; if (S.gpu == 1) { setenv("__NV_PRIME_RENDER_OFFLOAD", "1", 1); setenv("__GLX_VENDOR_LIBRARY_NAME", "nvidia", 1); if (!access(egl, R_OK)) setenv("__EGL_VENDOR_LIBRARY_FILENAMES", egl, 1); setenv("ZEROED_OFFLOAD", "1", 1); } else if (getenv("ZEROED_OFFLOAD")) for (auto k : {"__NV_PRIME_RENDER_OFFLOAD", "__GLX_VENDOR_LIBRARY_NAME", "__EGL_VENDOR_LIBRARY_FILENAMES", "ZEROED_OFFLOAD"}) unsetenv(k);
  SDL_SetAppMetadata("Zeroed", "2.0", "zeroed"); if (!getenv("SDL_VIDEO_DRIVER")) SDL_SetHint(SDL_HINT_VIDEO_DRIVER, "wayland,x11"); SDL_SetHint(SDL_HINT_MOUSE_RELATIVE_SYSTEM_SCALE, S.raw ? "0" : "1"); SDL_SetHint(SDL_HINT_AUDIO_DEVICE_SAMPLE_FRAMES, "128"); SDL_SetHint(SDL_HINT_VIDEO_DOUBLE_BUFFER, "1"); SDL_SetHint(SDL_HINT_MOUSE_FOCUS_CLICKTHROUGH, "1"); SDL_SetHint(SDL_HINT_VIDEO_MINIMIZE_ON_FOCUS_LOSS, "0");
  if (!SDL_Init(SDL_INIT_VIDEO)) { fprintf(stderr, "Zeroed could not open the display: %s\n", SDL_GetError()); return 1; } if (mode.empty() || mode == "--bench") SDL_InitSubSystem(SDL_INIT_AUDIO);
  SDL_GL_SetAttribute(SDL_GL_CONTEXT_MAJOR_VERSION, 3); SDL_GL_SetAttribute(SDL_GL_CONTEXT_MINOR_VERSION, 3); SDL_GL_SetAttribute(SDL_GL_CONTEXT_PROFILE_MASK, SDL_GL_CONTEXT_PROFILE_CORE); SDL_GL_SetAttribute(SDL_GL_DEPTH_SIZE, 0); SDL_GL_SetAttribute(SDL_GL_DOUBLEBUFFER, 1);
  Uint64 fl = SDL_WINDOW_OPENGL | SDL_WINDOW_RESIZABLE | SDL_WINDOW_HIGH_PIXEL_DENSITY; if (S.display == 0 && mode.empty()) fl |= SDL_WINDOW_FULLSCREEN; A.win = SDL_CreateWindow("Zeroed", argc > 4 ? atoi(argv[3]) : 1280, argc > 4 ? atoi(argv[4]) : 720, fl); SDL_GLContext gl = A.win ? SDL_GL_CreateContext(A.win) : nullptr;
  if (!gl || !loadGl()) { if (S.gpu == 1) { S.gpu = 0; relaunch(); } fprintf(stderr, "Zeroed needs OpenGL 3.3: %s\n", SDL_GetError()); SDL_ShowSimpleMessageBox(SDL_MESSAGEBOX_ERROR, "Zeroed", "This computer could not start OpenGL 3.3, which the game needs.", A.win); return 1; }
  A.gpuName = (const char*)glGetString(GL_RENDERER); if (A.gpuName.size() > 46) A.gpuName = A.gpuName.substr(0, 46); A.driver = SDL_GetCurrentVideoDriver(); applyVsync(); readDisplay(); if (!initGfx() || !initUi()) { fprintf(stderr, "Zeroed could not prepare its graphics\n"); return 1; } sizeChanged(); hooks(); if (mode.empty() || mode == "--bench") initAudio();
  SDL_SetWindowMinimumSize(A.win, 960, 540); lastFrame = perfAt = nowMs(); startDemo(); A.screenAt = nowMs();
  if (mode == "--pictures") return pictures(argc > 2 ? argv[2] : ".");
  if (mode == "--film") return film(argc > 2 ? argv[2] : ".");
  if (mode == "--bench") { S.limit = 4; S.vsync = 0; applyVsync(); startRun(); A.count = 0; double end = nowMs() + (argc > 2 ? atof(argv[2]) : 5) * 1000, best = 0; int n = 0; double from = nowMs(); while (nowMs() < end && !A.quit) { frame(); aim.yaw += .002; n++; best = std::max(best, A.fps); } printf("%s, %s, %dx%d, monitor %.0f Hz\naverage %.0f fps, 1%% low %.0f, processor %.3f ms, graphics %.3f ms, sound %.1f ms\n", A.gpuName.c_str(), A.driver.c_str(), A.pw, A.ph, A.hz, n * 1000.0 / (nowMs() - from), A.low, A.cpu, A.gpuWait, audioMs()); }
  else { bool told = false; while (!A.quit) { frame(); if (!told && detected().done) { told = true; Detected d = detected(); char t[400]; snprintf(t, 400, "found: mouse %s, Raw Accel %s, DPI %d (%s) steps [%s], CS2 sensitivity %g, screen supports %.0f Hz | ", d.mouse.c_str(), d.rawAccel ? "on" : "off", d.dpi, d.dpiFrom.empty() ? "unknown" : d.dpiFrom.c_str(), d.dpiSteps.c_str(), d.cs2Sens, d.panelHz); report(t); } } }
  if (mode.empty()) saveSettings(); waitDetect(); closeAudio(); SDL_GL_DestroyContext(gl); SDL_DestroyWindow(A.win); SDL_Quit(); return 0;
}
