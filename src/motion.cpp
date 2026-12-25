#include "motion.h"
#include <unordered_map>
float uiDt = 0; double uiT = 0, enterT = 9; float enterDir = 1;
namespace { struct Sp { float x = 0, v = 0; double used = -9; }; std::unordered_map<uint64_t, Sp> sp; std::unordered_map<uint64_t, double> marks; }
void motionFrame(double dt) { uiDt = std::min(dt, .05); uiT += uiDt; if (sp.size() > 4000) for (auto it = sp.begin(); it != sp.end();) it = uiT - it->second.used > 5 ? sp.erase(it) : std::next(it); }
float spring(uint64_t id, float to, float speed, float bounce, float from) {
  Sp& s = sp[id]; if (uiT - s.used > .25) { s.x = std::isnan(from) ? to : from; s.v = 0; } if (!S.motion) { s.x = to; s.v = 0; s.used = uiT; return to; }
  if (s.used != uiT) { float z = 1 - .55f * bounce, k = speed * speed; int n = std::max(1, (int)std::ceil(uiDt / .004f)); float h = uiDt / n; for (int i = 0; i < n; i++) { s.v += (k * (to - s.x) - 2 * z * speed * s.v) * h; s.x += s.v * h; } if (std::fabs(to - s.x) < 1e-4f * (1 + std::fabs(to)) && std::fabs(s.v) < 1e-3f) { s.x = to; s.v = 0; } s.used = uiT; }
  return s.x;
}
float springVel(uint64_t id) { return sp[id].v; } void springKick(uint64_t id, float v) { if (S.motion) sp[id].v += v; } bool settled(uint64_t id) { auto& s = sp[id]; return s.v == 0; }
double since(uint64_t id) { auto it = marks.find(id); return it == marks.end() ? 1e9 : uiT - it->second; } void mark(uint64_t id) { marks[id] = uiT; }
Col mixCol(Col a, Col b, float t) { t = sat(t); Col o = 0; for (int i = 0; i < 32; i += 8) o |= (Col)(mix((float)(a >> i & 255), (float)(b >> i & 255), t) + .5f) << i; return o; }
void textBoxFx(Font f, float size, float x, float y, float w, float lh, const std::string& s, Col c, double t) {
  float px = x, sp_ = textW(f, size, " "); int n = 0; std::string word; for (size_t i = 0; i <= s.size(); i++) if (i == s.size() || s[i] == ' ') { float ww = textW(f, size, word); if (px > x && px + ww > x + w) { px = x; y += lh; } float e = easeOut(ramp01(t, n * .014, .38)); { Layer l(0, (1 - e) * 10, sat(e * 1.3f)); text(f, size, px, y, word, c); } px += ww + sp_; word.clear(); n++; } else word += s[i];
}
std::string countUp(double v, double t, double d, const std::function<std::string(double)>& f) { float e = S.motion ? sat((float)(t / d)) : 1; e = 1 - std::pow(1 - e, 4.f); return f(e >= 1 ? v : v * e); }
bool rose(uint64_t id, bool now) { static std::unordered_map<uint64_t, bool> was; bool r = now && !was[id]; was[id] = now; return r; }   // true on the frame something starts
void slide(uint64_t id, float l, float r, float& lo, float& hi) { uint64_t a = id, b = id_(id, 1); bool right = l > sp[a].x; lo = spring(a, l, right ? 13 : 24, right ? .3f : .12f); hi = spring(b, r, right ? 24 : 13, right ? .12f : .3f); if (hi < lo + 6) hi = lo + 6; }
