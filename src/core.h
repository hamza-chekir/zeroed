// Shared types, small maths, settings, and what each module offers to the others.
#pragma once
#include <SDL3/SDL.h>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <string>
#include <vector>
#include <functional>
#include <array>
#include <algorithm>

struct V3 { float x = 0, y = 0, z = 0; };
inline V3 operator+(V3 a, V3 b) { return {a.x + b.x, a.y + b.y, a.z + b.z}; }
inline V3 operator-(V3 a, V3 b) { return {a.x - b.x, a.y - b.y, a.z - b.z}; }
inline V3 operator*(V3 a, float k) { return {a.x * k, a.y * k, a.z * k}; }
inline float dot(V3 a, V3 b) { return a.x * b.x + a.y * b.y + a.z * b.z; }
inline float len(V3 a) { return std::sqrt(dot(a, a)); }
template <class T> inline T clampv(T v, T a, T b) { return v < a ? a : v > b ? b : v; }
inline float mix(float a, float b, float t) { return a + (b - a) * t; }
constexpr float PI = 3.14159265f, RAD = PI / 180, EYE = 1.65f;
uint32_t rnd32();
inline float rnd() { return (rnd32() >> 8) * (1.0f / 16777216.0f); }
inline float rnd(float a, float b) { return a + rnd() * (b - a); }
double nowMs();                                   // same clock as SDL event timestamps

using Col = uint32_t;                             // 0xRRGGBBAA
constexpr Col INK = 0xf3f4f2ff, DIM = 0xa2a7a9ff, FAINT = 0x8b9093ff, LINE = 0x26292bff, WELL = 0x17191bff;
inline Col alpha(Col c, float a) { return (c & 0xffffff00u) | (Col)(clampv((c & 255) * a, 0.f, 255.f)); }

/* ---------- Settings ---------- */
struct Settings {
  int game = 0; float sens = 0.4f, dpi = 800, vRatio = 1; int invertY = 0, raw = 1, trackAuto = 0;
  float fov = 103; int display = 0, limit = 2, vsync = 0; float scale = 100; int detail = 2, gpu = 0, weapon = 1, tracers = 1, dust = 1, showFps = 1, perf = 0;
  int chStyle = 0; float chSize = 7, chGap = 3, chThick = 2; int chDot = 0; float chOutline = 1, chOpacity = 100; int chColor = 0;
  int tColor = 0; float tSize = 100, tSpeed = 100; int marker = 1, damage = 1, shards = 1, impacts = 1;
  float vol = 70; int hitSound = 0; float hitVol = 80, missVol = 50, shotVol = 35, uiVol = 40;
  int mode = 0, level = 1, length = 1, coach = 0, motion = 1;
};
extern Settings S;
enum ItemType { RANGE, TOGGLE, PICK, SWATCH, READOUT, ACTION, NUMBER_LOG };
struct Item { const char* key; const char* label; ItemType type; float* f; int* i; float lo, hi, step; const char* unit; std::vector<const char*> opts; const char* help; };
struct Group { const char* name; std::vector<Item> items; };
extern std::vector<Group> SCHEMA;
extern const Col CROSS_COLORS[8], TARGET_COLORS[8];
extern const int LENGTHS[3];
void loadSettings(); void saveSettings(); void resetGroup(int g); std::string dataPath(const char* name);
void settingChanged(const char* key);             // main.cpp applies it
double degPerCount();                             // the player's setting, or the one being tested
double cmPer360(double dpi);                      // always the player's setting
extern float fovOverride;                         // above 0 during the sensitivity test

/* ---------- Aim: written by the mouse event, read by the shot and the frame ---------- */
struct Aim { double yaw = 0, pitch = 0; bool live = false, firing = false; double lastEvent = 0; };
extern Aim aim;
struct View { float r[9]; float tx, ty, shift; }; // camera to world rotation, tangents, sideways shift
View makeView(double yaw, double pitch, float aspect, float shift);
bool project(const View& v, V3 p, float& nx, float& ny);
inline V3 aimDir(double yaw, double pitch) { double c = std::cos(pitch); return {(float)(-std::sin(yaw) * c), (float)std::sin(pitch), (float)(-std::cos(yaw) * c)}; }

/* ---------- Game ---------- */
constexpr int POOL = 16; constexpr float CAP = 1.45f;
struct Target { bool on = false, cap = false, rings = false; float x = 0, y = 0, z = 0, r = 0, r0 = 0, vx = 0, vy = 0, hp = 1, flash = 0, age = 0, life = 0, a = 0, b = 0, c = 0, d = 0; int cell = -1; double seen = 0, touched = 0; };
struct Mode { const char *id, *name, *about, *trains; bool track; float miss, expirePenalty; };
extern const Mode MODES[9];
extern const char* LEVELS[5];
enum { GRIDSHOT, MICROSHOT, SIXSHOT, TRACKING, FLICK, REACTIVE, SPEED, PRECISION, TUNING };
struct Run {                                      // one saved run
  int64_t at = 0; int mode = 0, level = 0, length = 60, custom = 0; double score = 0, accuracy = 0; int shots = 0, hits = 0, missed = 0, kills = 0, expired = 0;
  double react = 0, ttk = 0, perMinute = 0, seconds = 0, bestStreak = 0, peak = 0, centre = 0, onTime = 0, fireTime = 0;
};
struct Result : Run { std::vector<std::pair<float, float>> timeline; std::vector<V3> shotsXY; float bx = 0, by = 0; int bn = 0; };
struct Session {
  Target t[POOL]; int mode = 0, levelId = 1; bool climb = false, demo = false, over = false; float level = 1, peak = 1, sizeMul = 1, speedMul = 1; double length = 60, elapsed = 0;
  double score = 0; int shots = 0, hits = 0, missed = 0, kills = 0, expired = 0; double streak = 0, bestStreak = 0; float mult = 1;
  double lastKill = 0; int lastCell = -1; float wait = 0; double reactSum = 0, ttkSum = 0, offSum = 0, onTime = 0, fireTime = 0; float tick = 0, tickDmg = 0; bool onTarget = false;
  float hitsAt[125], missAt[125], onAt[125], fireAt[125]; std::vector<V3> log;
  std::function<void(const Target&, int value)> onHit; std::function<void(V3 dir)> onMiss; std::function<void(const Target&, int)> onDamage; std::function<void()> onExpire;
  void reset(int mode, int level, double length); void step(double dt, double now); float shoot(double now);   // returns distance to the hit, 0 for a miss
  Target* cast(V3 d, float* dist = nullptr, float* off = nullptr); Target* nearest(V3 d); int count() const; double accuracy() const; Result result() const;
  void kill(Target& t, double now, float off); 
private:
  Target* spawn(float x, float y, float z, float r); Target* grid(int cols, int rows, float gap, float y0, float z, float r, float jitter); void make(); void fill(int n); void add(double p); void shift(float d); void move(Target& t, float dt); void track(Target* t, double dt, double now); void logShot(const Target& t, V3 d, int hit);
  float size() const, speed() const, life() const;
};
bool hitRoom(V3 d, V3& at, V3& n);

/* ---------- Saved runs ---------- */
extern std::vector<Run> runs;
void loadRuns(); bool addRun(const Run& r); void clearRuns(); const Run* bestRun(int mode, int level, int length); const Run* bestOfMode(int mode);

/* ---------- Sound ---------- */
void initAudio(); void closeAudio(); float audioMs();
namespace sfx { void shot(); void hit(double streak); void miss(); void track(float hp); void expire(); void hover(); void click(); void count(); void go(); void end(); }

/* ---------- 3D ---------- */
bool initGfx(); void loadRange(int detail); void resizeGfx(int w, int h, float scale);
void drawWorld(const View& v, Session& s, float dt, bool weapon);
namespace fx { void burst(const Target& t, V3 dir); void mark(V3 at, V3 n); void clearMarks(); void shot(V3 at); inline float weaponDrop = 0; }
extern int drawCalls;

/* ---------- 2D ---------- */
enum Font { TXT, BOLD, BIG, HUGE_ };
enum Align { LEFT, CENTER, RIGHT };
struct Input { float mx = 0, my = 0, wheel = 0; bool down = false, pressed = false, released = false; std::string text; std::vector<SDL_Keycode> keys; bool key(SDL_Keycode k) const { return std::find(keys.begin(), keys.end(), k) != keys.end(); } };
extern Input in; extern float VW, VH, UIS;        // virtual size (720 high at 16:9) and pixels per unit
bool initUi(); void smoothText(bool on); void beginUi(int pw, int ph); void endUi();
void setAlpha(float a);
void rect(float x, float y, float w, float h, Col c, float r = 0); void ring(float x, float y, float w, float h, Col c, float r, float t);
void grad(float x, float y, float w, float h, Col a, Col b, bool horizontal); void lineSeg(float x0, float y0, float x1, float y1, float t, Col a, Col b); void glow(float x, float y, float r, Col c);
float textW(Font f, float size, const std::string& s); float text(Font f, float size, float x, float y, const std::string& s, Col c, Align a = LEFT);
float textBox(Font f, float size, float x, float y, float w, float lh, const std::string& s, Col c, bool draw = true);   // returns height
void clip(float x, float y, float w, float h); void unclip();
bool hover(float x, float y, float w, float h);
void pixelRect(float x, float y, float w, float h, Col c); // whole screen pixels, for the crosshair
