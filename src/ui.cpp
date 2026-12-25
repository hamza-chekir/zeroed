// 2D drawing for menus and HUD: rounded shapes and text in one batch, sharp at any size.
#include "core.h"
#include "gl.h"
#include "assets.h"
#include "motion.h"
#include <unordered_map>
#define STB_TRUETYPE_IMPLEMENTATION
#include "../third_party/stb/stb_truetype.h"
static float fade_ = 1;
Input in; float VW = 1280, VH = 720, UIS = 1;
namespace {
struct V { float x, y, u, v, hx, hy, rad, stroke; uint8_t c[4]; float kind; };
std::vector<V> batch; GLuint prog, vao, vbo, atlas; int W = 1, H = 1; 
constexpr int AT = 2048; int ax = 1, ay = 1, arow = 0;
struct Glyph { short x, y, w, h, ox, oy; float adv; }; std::unordered_map<uint64_t, Glyph> glyphs;
stbtt_fontinfo font[4]; float digit[4]; 
const char* VS = "layout(location=0) in vec2 p; layout(location=1) in vec4 a; layout(location=2) in vec2 b; layout(location=3) in vec4 c; layout(location=4) in float k; uniform vec2 uS; out vec4 A; out vec2 Bb; out vec4 C; flat out float K; void main(){ A=a; Bb=b; C=c; K=k; gl_Position=vec4(p.x/uS.x*2.-1., 1.-p.y/uS.y*2., 0., 1.); }";
const char* FS = R"(in vec4 A; in vec2 Bb; in vec4 C; flat in float K; uniform sampler2D uTex; out vec4 o;
void main(){ int k=int(K+.5); float a=1.;
  if(k==1) a=texture(uTex,A.xy).r;
  else if(k==0){ vec2 q=abs(A.xy)-A.zw+Bb.x; float d=length(max(q,0.))+min(max(q.x,q.y),0.)-Bb.x; a=clamp(.5-d,0.,1.); if(Bb.y>0.) a*=clamp(.5+d+Bb.y,0.,1.); }
  else if(k==2){ float d=length(A.xy); float g=smoothstep(1.,0.,d); a=g*g*g; o=vec4(C.rgb*C.a*a,0.); return; }
  a*=C.a; o=vec4(C.rgb*a,a); })";
struct Lay { float ox, oy, s, cx, cy, a; }; std::vector<Lay> lay;
void put(float x, float y, float u, float v, float hx, float hy, float r, float s, Col c, float k) { float fade = ::fade_; for (size_t i = lay.size(); i--;) { auto& l = lay[i]; x = l.cx + (x - l.cx) * l.s + l.ox; y = l.cy + (y - l.cy) * l.s + l.oy; fade *= l.a; } V q{x, y, u, v, hx, hy, r, s, {(uint8_t)(c >> 24), (uint8_t)(c >> 16), (uint8_t)(c >> 8), (uint8_t)((c & 255) * fade)}, k}; batch.push_back(q); }
void flush() {
  if (batch.empty()) return;
  glUseProgram(prog); static GLint l = glGetUniformLocation(prog, "uS"); glUniform2f(l, W, H); glBindTexture(GL_TEXTURE_2D, atlas); glBindVertexArray(vao); glBindBuffer(GL_ARRAY_BUFFER, vbo);
  glBufferData(GL_ARRAY_BUFFER, batch.size() * sizeof(V), batch.data(), GL_STREAM_DRAW); glEnable(GL_BLEND); glBlendFunc(GL_ONE, GL_ONE_MINUS_SRC_ALPHA); glDrawArrays(GL_TRIANGLES, 0, (int)batch.size()); drawCalls++; batch.clear();
}
// px coordinates in, one pixel of margin so edges can fade
void box(float x, float y, float w, float h, Col a, Col b, bool horiz, float r, float s) {
  float hw = w / 2, hh = h / 2, mx = x + hw, my = y + hh, m = 1; r = std::min(r, std::min(hw, hh)); float X[4] = {-hw - m, hw + m, hw + m, -hw - m}, Y[4] = {-hh - m, -hh - m, hh + m, hh + m}; Col c[4] = {a, horiz ? b : a, b, horiz ? a : b};
  for (int i : {0, 1, 2, 0, 2, 3}) put(mx + X[i], my + Y[i], X[i], Y[i], hw, hh, r, s, c[i], 0);
}
uint32_t next(const std::string& s, size_t& i) { unsigned char c = s[i++]; if (c < 0x80) return c; int n = c >= 0xf0 ? 3 : c >= 0xe0 ? 2 : 1; uint32_t u = c & (0x3f >> n); while (n-- && i < s.size()) u = u << 6 | (s[i++] & 0x3f); return u; }
const Glyph& glyph(int f, int px, uint32_t cp) {
  uint64_t key = (uint64_t)f << 60 | (uint64_t)px << 32 | cp; auto it = glyphs.find(key); if (it != glyphs.end()) return it->second;
  float sc = stbtt_ScaleForMappingEmToPixels(&font[f], px); int x0, y0, x1, y1, adv, lsb; stbtt_GetCodepointBitmapBox(&font[f], cp, sc, sc, &x0, &y0, &x1, &y1); stbtt_GetCodepointHMetrics(&font[f], cp, &adv, &lsb);
  int w = x1 - x0, h = y1 - y0; if (ax + w + 1 >= AT) { ax = 1; ay += arow + 1; arow = 0; }
  if (ay + h + 1 >= AT) { flush(); glyphs.clear(); ax = ay = 1; arow = 0; }
  if (w > 0 && h > 0) { std::vector<unsigned char> b(w * h); stbtt_MakeCodepointBitmap(&font[f], b.data(), w, h, w, sc, sc, cp); glPixelStorei(GL_UNPACK_ALIGNMENT, 1); glBindTexture(GL_TEXTURE_2D, atlas); glTexSubImage2D(GL_TEXTURE_2D, 0, ax, ay, w, h, GL_RED, GL_UNSIGNED_BYTE, b.data()); }
  Glyph g{(short)ax, (short)ay, (short)w, (short)h, (short)x0, (short)y0, adv * sc}; ax += w + 1; arow = std::max(arow, h); return glyphs[key] = g;
}
struct Fx { int kind; double t; float step; }; const Fx* letterFx = nullptr;
float run(int f, float size, const std::string& s, float x, float y, Col c, bool draw) {   // px in, px out. Digits all take the same width, so numbers don't jitter.
  int px = std::max(6, (int)std::lround(size)); int nth = 0; float sc = stbtt_ScaleForMappingEmToPixels(&font[f], px), pen = 0; uint32_t prev = 0; float dw = digit[f] * sc;
  for (size_t i = 0; i < s.size();) {
    uint32_t cp = next(s, i); bool num = cp >= '0' && cp <= '9'; const Glyph g = glyph(f, px, cp); if (prev && !num) pen += stbtt_GetCodepointKernAdvance(&font[f], prev, cp) * sc; float adv = num ? dw : g.adv;
    float ly = 0, la = 1; if (draw && letterFx && S.motion) { double t = letterFx->t - nth * letterFx->step; if (letterFx->kind == WAVE) { float q = sat((float)(t / .42)); ly = -std::sin(q * PI) * px * .16f; } else { float q = easeOut((float)(t / .42)); ly = (1 - q) * px * (letterFx->kind == DROP ? -.5f : .55f); la = sat((float)(t / .2)); } } nth++;
    if (draw && g.w && la > 0) { if (ly != 0 || la < 1) lay.push_back({0, ly, 1, 0, 0, la}); float gx = std::round(x + pen + (num ? (dw - g.adv) / 2 : 0)) + g.ox, gy = std::round(y) + g.oy; float u0 = g.x / (float)AT, v0 = g.y / (float)AT, u1 = (g.x + g.w) / (float)AT, v1 = (g.y + g.h) / (float)AT;
      float X[4] = {gx, gx + g.w, gx + g.w, gx}, Y[4] = {gy, gy, gy + g.h, gy + g.h}, U[4] = {u0, u1, u1, u0}, T[4] = {v0, v0, v1, v1}; for (int k : {0, 1, 2, 0, 2, 3}) put(X[k], Y[k], U[k], T[k], 0, 0, 0, 0, c, 1); if (ly != 0 || la < 1) lay.pop_back(); }
    pen += adv; prev = num ? 0 : cp;
  }
  return pen;
}
}
bool initUi() {
  const unsigned char* d[4] = {a_txt, a_bold, a_big, a_huge};
  for (int i = 0; i < 4; i++) { if (!stbtt_InitFont(&font[i], d[i], 0)) return false; digit[i] = 0; for (int c = '0'; c <= '9'; c++) { int a, l; stbtt_GetCodepointHMetrics(&font[i], c, &a, &l); digit[i] = std::max(digit[i], (float)a); } }
  prog = makeProgram("interface", VS, FS); if (!prog) return false;
  glGenTextures(1, &atlas); glBindTexture(GL_TEXTURE_2D, atlas); std::vector<unsigned char> z(AT * AT); glPixelStorei(GL_UNPACK_ALIGNMENT, 1); glTexImage2D(GL_TEXTURE_2D, 0, GL_R8, AT, AT, 0, GL_RED, GL_UNSIGNED_BYTE, z.data());
  glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST); glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
  glGenVertexArrays(1, &vao); glGenBuffers(1, &vbo); glBindVertexArray(vao); glBindBuffer(GL_ARRAY_BUFFER, vbo); const int st = sizeof(V);
  for (auto [i, n, o] : {std::tuple{0, 2, 0}, {1, 4, 8}, {2, 2, 24}}) { glEnableVertexAttribArray(i); glVertexAttribPointer(i, n, GL_FLOAT, GL_FALSE, st, (void*)(intptr_t)o); }
  glEnableVertexAttribArray(3); glVertexAttribPointer(3, 4, GL_UNSIGNED_BYTE, GL_TRUE, st, (void*)32); glEnableVertexAttribArray(4); glVertexAttribPointer(4, 1, GL_FLOAT, GL_FALSE, st, (void*)36); batch.reserve(20000); return true;
}
// Text that moves is drawn smooth. During a run nothing moves, so the cheaper, sharper lookup is used.
void smoothText(bool on) { static int was = -1; if (was == on) return; was = on; glBindTexture(GL_TEXTURE_2D, atlas); GLint f = on ? GL_LINEAR : GL_NEAREST; glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, f); glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, f); }
void beginUi(int w, int h) { W = w; H = h; UIS = std::max(0.4f, std::min(w / 1180.f, h / 720.f)); VW = w / UIS; VH = h / UIS; fade_ = 1; lay.clear(); }
void endUi() { flush(); }
void setAlpha(float a) { fade_ = a; }
void pushLayer(float ox, float oy, float sc, float cx, float cy, float a) { lay.push_back({ox * UIS, oy * UIS, sc, cx * UIS, cy * UIS, a}); }
void popLayer() { if (!lay.empty()) lay.pop_back(); }
void rect(float x, float y, float w, float h, Col c, float r) { if (w <= 0 || h <= 0) return; box(x * UIS, y * UIS, w * UIS, h * UIS, c, c, true, r * UIS, 0); }
void ring(float x, float y, float w, float h, Col c, float r, float t) { box(x * UIS, y * UIS, w * UIS, h * UIS, c, c, true, r * UIS, std::max(1.f, t * UIS)); }
void grad(float x, float y, float w, float h, Col a, Col b, bool hz) { box(x * UIS, y * UIS, w * UIS, h * UIS, a, b, hz, 0, 0); }
void pixelRect(float x, float y, float w, float h, Col c) { box(x, y, w, h, c, c, true, 0, 0); }
void lineSeg(float x0, float y0, float x1, float y1, float t, Col a, Col b) {
  x0 *= UIS; y0 *= UIS; x1 *= UIS; y1 *= UIS; t = std::max(1.f, t * UIS); float dx = x1 - x0, dy = y1 - y0, l = std::sqrt(dx * dx + dy * dy); if (l < 0.01f) return; dx /= l; dy /= l; float hl = l / 2, ht = t / 2, mx = (x0 + x1) / 2, my = (y0 + y1) / 2, X[4] = {-hl - 1, hl + 1, hl + 1, -hl - 1}, Y[4] = {-ht - 1, -ht - 1, ht + 1, ht + 1};
  for (int i : {0, 1, 2, 0, 2, 3}) put(mx + dx * X[i] - dy * Y[i], my + dy * X[i] + dx * Y[i], X[i], Y[i], hl, ht, std::min(ht, hl), 0, X[i] < 0 ? a : b, 0);
}
void glow(float x, float y, float r, Col c) { x *= UIS; y *= UIS; r *= UIS; float X[4] = {-1, 1, 1, -1}, Y[4] = {-1, -1, 1, 1}; for (int i : {0, 1, 2, 0, 2, 3}) put(x + X[i] * r, y + Y[i] * r, X[i], Y[i], 0, 0, 0, 0, c, 2); }
float textW(Font f, float size, const std::string& s) { return run(f, size * UIS, s, 0, 0, 0, false) / UIS; }
float text(Font f, float size, float x, float y, const std::string& s, Col c, Align a) { float w = a == LEFT ? 0 : run(f, size * UIS, s, 0, 0, 0, false); return run(f, size * UIS, s, x * UIS - (a == CENTER ? w / 2 : a == RIGHT ? w : 0), y * UIS, c, true) / UIS; }
float textFx(Font f, float size, float x, float y, const std::string& s, Col c, Align a, int kind, double t, float step) { Fx fx{kind, t, step}; letterFx = &fx; float w = text(f, size, x, y, s, c, a); letterFx = nullptr; return w; }
float textBox(Font f, float size, float x, float y, float w, float lh, const std::string& s, Col c, bool draw) {
  std::string line, word; int n = 0; auto out = [&] { if (draw) text(f, size, x, y + n * lh, line, c); n++; line.clear(); };
  for (size_t i = 0; i <= s.size(); i++) if (i == s.size() || s[i] == ' ') { std::string t = line.empty() ? word : line + " " + word; if (!line.empty() && textW(f, size, t) > w) { out(); line = word; } else line = t; word.clear(); } else word += s[i];
  if (!line.empty()) out(); return n * lh;
}
static std::vector<std::array<float, 4>> clips;                   // nested areas, in pixels on screen
static void applyClip() { if (clips.empty()) { glDisable(GL_SCISSOR_TEST); return; } auto& c = clips.back(); glEnable(GL_SCISSOR_TEST); glScissor((int)c[0], (int)(H - c[3]), std::max(0, (int)(c[2] - c[0])), std::max(0, (int)(c[3] - c[1]))); }
void clip(float x, float y, float w, float h) {
  flush(); float X = x * UIS, Y = y * UIS, s = 1; for (size_t i = lay.size(); i--;) { auto& l = lay[i]; X = l.cx + (X - l.cx) * l.s + l.ox; Y = l.cy + (Y - l.cy) * l.s + l.oy; s *= l.s; }
  std::array<float, 4> c{X, Y, X + w * UIS * s, Y + h * UIS * s}; if (!clips.empty()) { auto& o = clips.back(); c = {std::max(c[0], o[0]), std::max(c[1], o[1]), std::min(c[2], o[2]), std::min(c[3], o[3])}; } clips.push_back(c); applyClip();
}
void unclip() { flush(); if (!clips.empty()) clips.pop_back(); applyClip(); }
bool hover(float x, float y, float w, float h) { if (!(in.mx >= x && in.mx < x + w && in.my >= y && in.my < y + h)) return false; if (clips.empty()) return true; auto& c = clips.back(); return in.mx * UIS >= c[0] && in.mx * UIS < c[2] && in.my * UIS >= c[1] && in.my * UIS < c[3]; }
