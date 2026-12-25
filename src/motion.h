// Movement for the interface. Everything is a spring or an eased entrance, asked for by name where it is drawn.
// None of this touches the aim: during play the camera, the targets and the crosshair are never animated.
#pragma once
#include "core.h"
#include <string_view>
constexpr uint64_t id_(std::string_view s, uint64_t h = 1469598103934665603ull) { for (char c : s) h = (h ^ (unsigned char)c) * 1099511628211ull; return h; }
inline uint64_t id_(uint64_t base, uint64_t n) { return (base ^ (n + 0x9e3779b97f4a7c15ull)) * 1099511628211ull; }
void motionFrame(double dt); extern float uiDt; extern double uiT;           // seconds since start
// A value that follows its target. Bounce: 0 none, 1 lively. A value not drawn for a moment starts again from `from` (or from the target).
float spring(uint64_t id, float target, float speed = 14, float bounce = 0.35f, float from = NAN); float springVel(uint64_t id); void springKick(uint64_t id, float v); bool settled(uint64_t id);
void slide(uint64_t id, float l, float r, float& lo, float& hi);   // a bar that runs to a new place front edge first, so it stretches on the way
bool rose(uint64_t id, bool now); double since(uint64_t id); void mark(uint64_t id);  // remembers when something last happened
inline float sat(float x) { return x < 0 ? 0 : x > 1 ? 1 : x; }
inline float easeOut(float t) { t = 1 - sat(t); return 1 - t * t * t * t; }
inline float easeIn(float t) { t = sat(t); return t * t * t; }
inline float easeInOut(float t) { t = sat(t); return t < .5f ? 4 * t * t * t : 1 - std::pow(-2 * t + 2, 3.f) / 2; }
inline float easeBack(float t) { t = sat(t) - 1; const float c = 1.9f; return 1 + (c + 1) * t * t * t + c * t * t; }
inline float ramp01(double t, double delay, double dur) { return S.motion ? sat((float)((t - delay) / dur)) : 1; }
Col mixCol(Col a, Col b, float t);
/* ---------- A layer moves, scales or fades everything drawn inside it ---------- */
void pushLayer(float ox, float oy, float scale, float cx, float cy, float a); void popLayer();
struct Layer { Layer(float ox, float oy, float a = 1, float scale = 1, float cx = 0, float cy = 0) { pushLayer(ox, oy, scale, cx, cy, a); } ~Layer() { popLayer(); } };
// Entrance of the n-th thing on a screen: slides in from (dx, dy) and fades up, each a little after the one before
extern double enterT; extern float enterDir;                                  // seconds since this screen opened; -1 or 1: which side it comes from
struct Enter : Layer { explicit Enter(float n, float dx = 0, float dy = 18, float scale = 1, float cx = 0, float cy = 0) : Layer((1 - easeOut(ramp01(enterT, n * .032, .5))) * dx, (1 - easeOut(ramp01(enterT, n * .032, .5))) * dy, sat(ramp01(enterT, n * .032, .28)), mix(scale, 1, easeOut(ramp01(enterT, n * .032, .5))), cx, cy) {} };
/* ---------- Letters ---------- */
enum { RISE, WAVE, DROP };                                                     // letters come up in turn; a ripple runs through; letters fall in
float textFx(Font f, float size, float x, float y, const std::string& s, Col c, Align a, int kind, double t, float step = .018f);
void textBoxFx(Font f, float size, float x, float y, float w, float lh, const std::string& s, Col c, double t);   // word by word
std::string countUp(double value, double t, double dur, const std::function<std::string(double)>& f);
