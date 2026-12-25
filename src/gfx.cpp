// The 3D picture. The range was ray-traced in advance from the player's eye, so drawing it is one
// texture lookup per pixel. Targets are exact spheres and capsules solved per pixel, with clean edges
// and no multisampling. A frame costs the GPU a small fraction of a millisecond.
#include "core.h"
#include "gl.h"
#include "assets.h"
#include "gun.h"
#include <thread>
#define STB_IMAGE_IMPLEMENTATION
#define STBI_ONLY_JPEG
#define STBI_ONLY_PNG
#include "../third_party/stb/stb_image.h"
#define X(T, n) T z_##n = nullptr;
GL_LIST(X)
#undef X
#define Y(n) decltype(z_##n) z_##n = nullptr;
GL_OLD(Y)
#undef Y
int drawCalls = 0; float fovOverride = 0;
bool loadGl() {
  bool ok = true;
#define X(T, n) z_##n = (T)SDL_GL_GetProcAddress(#n); if (!z_##n) { SDL_Log("Missing OpenGL function %s", #n); ok = false; }
  GL_LIST(X)
#undef X
#define Y(n) z_##n = (decltype(z_##n))SDL_GL_GetProcAddress(#n); if (!z_##n) { SDL_Log("Missing OpenGL function %s", #n); ok = false; }
  GL_OLD(Y)
#undef Y
  return ok;
}
GLuint makeProgram(const char* name, const char* vs, const char* fs) {
  GLuint p = glCreateProgram();
  for (auto [type, src] : {std::pair{GL_VERTEX_SHADER, vs}, std::pair{GL_FRAGMENT_SHADER, fs}}) {
    GLuint s = glCreateShader(type); const char* parts[] = {"#version 330 core\n", src}; glShaderSource(s, 2, parts, nullptr); glCompileShader(s);
    GLint ok; glGetShaderiv(s, GL_COMPILE_STATUS, &ok); if (!ok) { char log[2000]; glGetShaderInfoLog(s, 2000, nullptr, log); SDL_Log("Shader %s: %s", name, log); return 0; }
    glAttachShader(p, s);
  }
  glLinkProgram(p); GLint ok; glGetProgramiv(p, GL_LINK_STATUS, &ok); if (!ok) { char log[2000]; glGetProgramInfoLog(p, 2000, nullptr, log); SDL_Log("Program %s: %s", name, log); return 0; }
  return p;
}

View makeView(double yaw, double pitch, float aspect, float shift) {
  double sy = std::sin(yaw), cy = std::cos(yaw), sp = std::sin(pitch), cp = std::cos(pitch); View v;
  float r[9] = {(float)cy, 0, (float)-sy, (float)(sy * sp), (float)cp, (float)(cy * sp), (float)(sy * cp), (float)-sp, (float)(cy * cp)};   // right, up, back
  memcpy(v.r, r, sizeof r); v.ty = std::tan((fovOverride > 0 ? fovOverride : S.fov) * RAD / 2) * 9 / 16; v.tx = v.ty * aspect; v.shift = shift; return v;
}
bool project(const View& v, V3 p, float& nx, float& ny) {
  V3 d{p.x, p.y - EYE, p.z}; float x = d.x * v.r[0] + d.y * v.r[1] + d.z * v.r[2], y = d.x * v.r[3] + d.y * v.r[4] + d.z * v.r[5], w = -(d.x * v.r[6] + d.y * v.r[7] + d.z * v.r[8]);
  if (w < 0.01f) return false; nx = x / v.tx / w + 2 * v.shift; ny = y / v.ty / w; return true;
}

#define CLIP "uniform mat3 uR; uniform vec3 uT; vec4 toClip(vec3 d){ vec3 v=d*uR; return vec4(v.x/uT.x-2.*uT.z*v.z, v.y/uT.y, 0., -v.z); }\n"
static const char* ENV_VS = CLIP "uniform mat3 uF; uniform float uPad; out vec2 uv; void main(){ vec2 a=vec2((gl_VertexID&1)*2-1,(gl_VertexID>>1)*2-1); uv=.5+.5*vec2(a.x,-a.y)/uPad; gl_Position=toClip(uF*vec3(a,1.)); }";
static const char* ENV_FS = "uniform sampler2D uTex; in vec2 uv; out vec4 o; void main(){ o=vec4(texture(uTex,uv).rgb,1.); }";
// Targets: a quad that always covers the shape, and the shape solved inside it
static const char* TGT_VS = CLIP R"(
layout(location=0) in vec4 iC; layout(location=1) in vec4 iA; layout(location=2) in vec2 iB;   // centre from the eye and radius; half length, flash, health, rings; opacity, mirrored
flat out vec4 C; flat out vec4 A; flat out vec2 K; out vec3 P;
void main(){ vec2 a=vec2((gl_VertexID&1)*2-1,(gl_VertexID>>1)*2-1); C=iC; A=iA; K=iB; float d=length(iC.xyz); vec3 f=iC.xyz/d, s=normalize(cross(f,vec3(0,1,0))), u=cross(s,f);
  float k=iC.w*d/sqrt(max(d*d-iC.w*iC.w,.01))*1.06+.01; P=iC.xyz+s*a.x*k+u*a.y*(k+iA.x*1.05); gl_Position=toClip(P); })";
static const char* TGT_FS = R"(
flat in vec4 C; flat in vec4 A; flat in vec2 K; in vec3 P; uniform vec3 uCol; out vec4 o;
void main(){
  vec3 D=normalize(P), c0=C.xyz; float r=C.w, b=dot(c0,D);
  if(A.x>0.){ float w=max(1.-D.y*D.y,1e-4); c0.y+=clamp((D.y*b-c0.y)/w,-A.x,A.x); b=dot(c0,D); }
  float dist=sqrt(max(dot(c0,c0)-b*b,0.)), aa=fwidth(dist)*(K.y>.5?5.:1.), cov=clamp((r-dist)/aa+.5,0.,1.);
  if(cov<=0.) discard;
  float t=b-sqrt(max(r*r-dist*dist,0.)); vec3 H=D*t, N=normalize(H-c0); float f=clamp(-dot(N,D),0.,1.);
  vec3 L=normalize(vec3(-.25,.85,.4)); float key=clamp(dot(N,L),0.,1.), up=N.y*.5+.5;
  vec3 c=uCol*(.30+.34*f+.30*up+.42*key*key); c+=uCol*pow(1.-f,3.)*.55;
  vec3 W=H+vec3(0,1.65,0), R=reflect(D,N);                          // the light bars overhead, mirrored in the surface
  if(R.y>.02){ vec3 q=W+R*((4.83-W.y)/R.y); float mz=abs(mod(q.z+4.5,5.)-2.5), in_=step(-29.,q.z)*step(q.z,1.);
    c+=vec3(.95,1.,1.05)*in_*smoothstep(.42,.05,mz)*smoothstep(1.9,1.35,abs(abs(q.x)-4.4))*(.35+.65*pow(1.-f,2.)); }
  if(A.w>.5){ float d=dist/r, w=fwidth(d)*1.2; float ring=smoothstep(.64-w,.64,d)-smoothstep(.71,.71+w,d)+smoothstep(.32-w,.32,d)-smoothstep(.39,.39+w,d);
    c=mix(c,vec3(.02),clamp(ring,0.,1.)*.8); c=mix(c,vec3(1.),1.-smoothstep(.1,.1+w,d)); }
  float h=(H.y-(C.y-A.x-r))/(2.*(A.x+r)); c*=mix(.32,1.,1.-smoothstep(A.z-.01,A.z+.01,h));   // drains from the top as its health falls
  c=mix(c,vec3(1.),A.y*.7); c=pow(clamp(c,0.,1.),vec3(1./2.2)); float al=cov*K.x; o=vec4(c*al,al); })";
// Everything else in the world: soft shadows, bullet marks, shards, rings
static const char* FX_VS = CLIP "layout(location=0) in vec3 p; layout(location=1) in vec2 u; layout(location=2) in vec4 c; layout(location=3) in float k; out vec2 q; out vec4 col; flat out float kind; void main(){ q=u; col=c; kind=k; gl_Position=toClip(p); }";
static const char* FX_FS = R"(in vec2 q; in vec4 col; flat in float kind; out vec4 o;
void main(){ float d=length(q); int k=int(kind+.5);
  if(k==0) o=vec4(col.rgb*col.a,col.a);
  else if(k==1){ float s=smoothstep(1.,.12,d); o=vec4(col.rgb*s*s*.10,.62*s*col.a); }
  else if(k==2){ float w=fwidth(d)*1.5, a=smoothstep(.86-w,.86,d)*(1.-smoothstep(1.-w,1.,d))*col.a; o=vec4(col.rgb*a,a*.2); }
  else { float hole=1.-smoothstep(.16,.28,d), dust=(1.-smoothstep(.2,1.,d)); o=vec4(vec3(.42,.43,.45)*dust*dust*.55*(1.-hole),max(hole*.95,dust*dust*.5))*col.a; } })";
static const char* DUST_VS = CLIP "layout(location=0) in vec3 p; uniform float uTime,uH; out float a; void main(){ float s=fract(sin(dot(p.xz,vec2(12.9,78.2)))*43758.5); vec3 q=p; q.y=mod(q.y+uTime*(.02+.05*s),4.8); q.x+=sin(uTime*.18+s*40.)*.35; float h=q.y; q.y-=1.65; gl_Position=toClip(q); gl_PointSize=max(1.,uH/900.*(1.2+2.2*s)*9./max(-q.z,1.)); a=(.12+.26*s)*smoothstep(0.,1.2,h); }";
static const char* DUST_FS = "in float a; out vec4 o; void main(){ float d=length(gl_PointCoord-.5); o=vec4(vec3(.72,.84,.95)*a*smoothstep(.5,0.,d),0.); }";
static const char* GUN_VS = "uniform vec4 uBox; uniform vec4 uUv; out vec2 uv; void main(){ vec2 a=vec2(gl_VertexID&1,gl_VertexID>>1); uv=uUv.xy+a*uUv.zw; gl_Position=vec4(mix(uBox.xy,uBox.zw,a),0.,1.); }";
static const char* GUN_FS = "uniform sampler2D uTex; in vec2 uv; out vec4 o; void main(){ o=texture(uTex,uv); }";

struct Fx { float p[3], u[2]; uint8_t c[4]; float k; };
static GLuint pEnv, pTgt, pFx, pDust, pGun, vaoNone, vaoTgt, vboTgt, vaoFx, vboFx, vaoDust, texFace[6], texGun, fbo, fboTex;
static int pw, ph, fw, fh; static bool scaled; static std::vector<Fx> under, over; static double clockT = 0;
struct Shard { V3 p, v; float s, life, spin; }; static Shard shards[240]; static int shardN = 0;
struct RingFx { V3 p; float r, t = 1; }; static RingFx rings[8]; static int ringN = 0;
struct Mark { V3 p, n; float s, age; }; static std::vector<Mark> marks; static int markN = 0;
static float kick = 0;

static void uniforms(GLuint p, const View& v) { glUseProgram(p); glUniformMatrix3fv(glGetUniformLocation(p, "uR"), 1, GL_FALSE, v.r); glUniform3f(glGetUniformLocation(p, "uT"), v.tx, v.ty, v.shift); }

void loadRange(int detail) {
  struct Src { const unsigned char *a, *b; } src[6] = {{a_front, a_front_end}, {a_left, a_left_end}, {a_right, a_right_end}, {a_up, a_up_end}, {a_down, a_down_end}, {a_back, a_back_end}};
  std::vector<unsigned char> px[6]; int size[6]; std::vector<std::thread> th;
  for (int i = 0; i < 6; i++) th.emplace_back([&, i] {
    int w, h, n; unsigned char* d = stbi_load_from_memory(src[i].a, src[i].b - src[i].a, &w, &h, &n, 3); if (!d) { size[i] = 0; return; }
    for (int cut = 2 - detail; cut > 0 && w > 256; cut--) { int m = w / 2; for (int y = 0; y < m; y++) for (int x = 0; x < m; x++) for (int c = 0; c < 3; c++) d[(y * m + x) * 3 + c] = (d[(y * 2 * w + x * 2) * 3 + c] + d[(y * 2 * w + x * 2 + 1) * 3 + c] + d[((y * 2 + 1) * w + x * 2) * 3 + c] + d[((y * 2 + 1) * w + x * 2 + 1) * 3 + c] + 2) / 4; w = m; }
    px[i].assign(d, d + w * w * 3); size[i] = w; stbi_image_free(d); });
  for (auto& t : th) t.join();
  glPixelStorei(GL_UNPACK_ALIGNMENT, 1); if (!texFace[0]) glGenTextures(6, texFace);
  for (int i = 0; i < 6; i++) {
    if (!size[i]) { SDL_Log("A range picture could not be read"); continue; }
    glBindTexture(GL_TEXTURE_2D, texFace[i]); glTexImage2D(GL_TEXTURE_2D, 0, GL_RGB8, size[i], size[i], 0, GL_RGB, GL_UNSIGNED_BYTE, px[i].data()); glGenerateMipmap(GL_TEXTURE_2D);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR_MIPMAP_LINEAR); glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR); glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE); glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE); glTexParameterf(GL_TEXTURE_2D, 0x8501, -0.35f);
  }
}
bool initGfx() {
  pEnv = makeProgram("range", ENV_VS, ENV_FS); pTgt = makeProgram("target", TGT_VS, TGT_FS); pFx = makeProgram("effects", FX_VS, FX_FS); pDust = makeProgram("dust", DUST_VS, DUST_FS); pGun = makeProgram("weapon", GUN_VS, GUN_FS);
  if (!pEnv || !pTgt || !pFx || !pDust || !pGun) return false;
  glGenVertexArrays(1, &vaoNone); glGenVertexArrays(1, &vaoTgt); glGenVertexArrays(1, &vaoFx); glGenVertexArrays(1, &vaoDust); glGenBuffers(1, &vboTgt); glGenBuffers(1, &vboFx);
  glBindVertexArray(vaoTgt); glBindBuffer(GL_ARRAY_BUFFER, vboTgt);
  for (auto [i, n, o] : {std::tuple{0, 4, 0}, {1, 4, 16}, {2, 2, 32}}) { glEnableVertexAttribArray(i); glVertexAttribPointer(i, n, GL_FLOAT, GL_FALSE, 40, (void*)(intptr_t)o); glVertexAttribDivisor(i, 1); }
  glBindVertexArray(vaoFx); glBindBuffer(GL_ARRAY_BUFFER, vboFx);
  glEnableVertexAttribArray(0); glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, sizeof(Fx), (void*)0); glEnableVertexAttribArray(1); glVertexAttribPointer(1, 2, GL_FLOAT, GL_FALSE, sizeof(Fx), (void*)12);
  glEnableVertexAttribArray(2); glVertexAttribPointer(2, 4, GL_UNSIGNED_BYTE, GL_TRUE, sizeof(Fx), (void*)20); glEnableVertexAttribArray(3); glVertexAttribPointer(3, 1, GL_FLOAT, GL_FALSE, sizeof(Fx), (void*)24);
  std::vector<float> d; for (int i = 0; i < 420; i++) { d.push_back(rnd(-7.5f, 7.5f)); d.push_back(rnd(0, 4.8f)); d.push_back(rnd(-27, -3)); }
  GLuint b; glGenBuffers(1, &b); glBindVertexArray(vaoDust); glBindBuffer(GL_ARRAY_BUFFER, b); glBufferData(GL_ARRAY_BUFFER, d.size() * 4, d.data(), GL_STATIC_DRAW); glEnableVertexAttribArray(0); glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, 12, nullptr);
  int w, h, n; unsigned char* g = stbi_load_from_memory(a_gun, a_gun_end - a_gun, &w, &h, &n, 4); if (!g) return false;
  for (int i = 0; i < w * h; i++) for (int c = 0; c < 3; c++) g[i * 4 + c] = g[i * 4 + c] * g[i * 4 + 3] / 255;
  glGenTextures(1, &texGun); glBindTexture(GL_TEXTURE_2D, texGun); glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, w, h, 0, GL_RGBA, GL_UNSIGNED_BYTE, g); glGenerateMipmap(GL_TEXTURE_2D); stbi_image_free(g);
  glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR_MIPMAP_LINEAR); glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAX_LEVEL, 3);
  marks.reserve(64); under.reserve(4096); over.reserve(4096); loadRange(S.detail); return true;
}
void resizeGfx(int w, int h, float scale) {
  pw = w; ph = h; scaled = std::fabs(scale - 100) > 0.5f; if (!scaled) return;
  fw = std::max(64, (int)(w * scale / 100)); fh = std::max(64, (int)(h * scale / 100)); if (!fbo) { glGenFramebuffers(1, &fbo); glGenTextures(1, &fboTex); }
  glBindTexture(GL_TEXTURE_2D, fboTex); glTexImage2D(GL_TEXTURE_2D, 0, GL_RGB8, fw, fh, 0, GL_RGB, GL_UNSIGNED_BYTE, nullptr); glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
  glBindFramebuffer(GL_FRAMEBUFFER, fbo); glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, fboTex, 0); glBindFramebuffer(GL_FRAMEBUFFER, 0);
}

static void quad(std::vector<Fx>& to, V3 c, V3 s, V3 u, Col col, float a, float kind) {
  uint8_t rgb[4] = {(uint8_t)(col >> 24), (uint8_t)(col >> 16), (uint8_t)(col >> 8), (uint8_t)(clampv(a, 0.f, 1.f) * 255)};
  auto vtx = [&](float x, float y) { V3 p = c + s * x + u * y; Fx f{{p.x, p.y - EYE, p.z}, {x, y}, {rgb[0], rgb[1], rgb[2], rgb[3]}, kind}; to.push_back(f); };
  vtx(-1, -1); vtx(1, -1); vtx(1, 1); vtx(-1, -1); vtx(1, 1); vtx(-1, 1);
}
static void drawFx(const std::vector<Fx>& v) { if (v.empty()) return; glBindVertexArray(vaoFx); glBindBuffer(GL_ARRAY_BUFFER, vboFx); glBufferData(GL_ARRAY_BUFFER, v.size() * sizeof(Fx), v.data(), GL_STREAM_DRAW); glDrawArrays(GL_TRIANGLES, 0, (int)v.size()); drawCalls++; }

namespace fx {
void burst(const Target& t, V3 d) {
  if (!S.shards) return;
  for (int k = 0, n = t.cap ? 26 : 16; k < n; k++) {
    float u = rnd(-1, 1), th = rnd(0, 6.283f), q = std::sqrt(1 - u * u); V3 e{q * std::cos(th), u, q * std::sin(th)}; Shard& s = shards[shardN]; shardN = (shardN + 1) % 240;
    s.p = V3{t.x, t.y, t.z} + V3{e.x * t.r * .7f, e.y * t.r * (t.cap ? 2.2f : .7f), e.z * t.r * .7f}; s.v = e * rnd(1.6f, 4.8f) + d * 2.4f; s.v.y += 1.2f; s.s = t.r * rnd(.12f, .3f); s.life = 1; s.spin = rnd(-9, 9);
  }
  rings[ringN] = {{t.x, t.y, t.z}, t.r, 0}; ringN = (ringN + 1) % 8;
}
void mark(V3 at, V3 n) { Mark m{at + n * .01f, n, rnd(.06f, .085f), 0}; if (marks.size() < 48) marks.push_back(m); else { marks[markN] = m; markN = (markN + 1) % 48; } }
void clearMarks() { marks.clear(); markN = 0; }
void shot(V3) { kick = 1; }
}

void drawWorld(const View& v, Session& s, float dt, bool weapon) {
  clockT += dt; const V3 right{v.r[0], v.r[1], v.r[2]}, up{v.r[3], v.r[4], v.r[5]}; const Col tc = TARGET_COLORS[S.tColor];
  if (scaled) { glBindFramebuffer(GL_FRAMEBUFFER, fbo); glViewport(0, 0, fw, fh); } else glViewport(0, 0, pw, ph);
  glDisable(GL_BLEND);
  // Range: front, left, right, up, down, back, as columns right, up, forward
  static const float F[6][9] = {{1, 0, 0, 0, 1, 0, 0, 0, -1}, {0, 0, -1, 0, 1, 0, -1, 0, 0}, {0, 0, 1, 0, 1, 0, 1, 0, 0}, {1, 0, 0, 0, 0, 1, 0, 1, 0}, {1, 0, 0, 0, 0, -1, 0, -1, 0}, {-1, 0, 0, 0, 1, 0, 0, 0, 1}};
  static GLint lF = glGetUniformLocation(pEnv, "uF"), lPad = glGetUniformLocation(pEnv, "uPad"); uniforms(pEnv, v); glUniform1f(lPad, RANGE_PAD); glBindVertexArray(vaoNone);
  const V3 look = right * (v.shift * -2 * v.tx) + V3{-v.r[6], -v.r[7], -v.r[8]};
  for (int i = 0; i < 6; i++) { V3 f{F[i][6], F[i][7], F[i][8]}; if (dot(f, look) / len(look) < -0.62f) continue; glUniformMatrix3fv(lF, 1, GL_FALSE, F[i]); glBindTexture(GL_TEXTURE_2D, texFace[i]); glDrawArrays(GL_TRIANGLE_STRIP, 0, 4); drawCalls++; }

  glEnable(GL_BLEND); glBlendFunc(GL_ONE, GL_ONE_MINUS_SRC_ALPHA);
  under.clear(); over.clear();
  for (auto& t : s.t) if (t.on) { float bottom = t.y - t.r * (t.cap ? 1 + CAP : 1), w = t.r * (1.5f + std::max(0.f, bottom) * .5f); quad(under, {t.x, .01f, t.z}, {w, 0, 0}, {0, 0, w}, tc, std::max(.25f, 1 - bottom * .22f), 1); }
  for (auto& m : marks) { V3 a = std::fabs(m.n.y) > .5f ? V3{1, 0, 0} : V3{0, 1, 0}, b = std::fabs(m.n.x) > .5f || std::fabs(m.n.y) > .5f ? V3{0, 0, 1} : V3{1, 0, 0}; quad(under, m.p, a * m.s, b * m.s, 0, 1, 3); }
  uniforms(pFx, v); drawFx(under);

  // Targets, far to near, each with a faint reflection in the floor
  const Target* order[POOL]; int n = 0; for (auto& t : s.t) if (t.on) order[n++] = &t;
  if (n) {
    auto dist = [](const Target* t) { return t->x * t->x + t->z * t->z + (t->y - EYE) * (t->y - EYE); }; std::sort(order, order + n, [&](auto a, auto b) { return dist(a) > dist(b); });
    float buf[POOL * 2 * 10]; int k = 0;
    for (int pass = 0; pass < 2; pass++) for (int i = 0; i < n; i++) {
      const Target& t = *order[i]; float g = std::min(1.f, t.age / .07f), r = t.r * (.4f + .6f * g * (2 - g)), row[10] = {t.x, pass ? t.y - EYE : -t.y - EYE, t.z, r, t.cap ? r * CAP : 0, t.flash, MODES[s.mode].track ? t.hp : 2, t.rings ? 1.f : 0.f, pass ? 1.f : .13f, pass ? 0.f : 1.f};
      memcpy(buf + k, row, sizeof row); k += 10;
    }
    uniforms(pTgt, v); float c[3] = {(tc >> 24 & 255) / 255.f, (tc >> 16 & 255) / 255.f, (tc >> 8 & 255) / 255.f}; for (float& x : c) x = std::pow(x, 2.2f);
    glUniform3fv(glGetUniformLocation(pTgt, "uCol"), 1, c); glBindVertexArray(vaoTgt); glBindBuffer(GL_ARRAY_BUFFER, vboTgt); glBufferData(GL_ARRAY_BUFFER, k * 4, buf, GL_STREAM_DRAW); glDrawArraysInstanced(GL_TRIANGLE_STRIP, 0, 4, n * 2); drawCalls++;
  }

  for (auto& q : shards) if (q.life > 0) {
    q.life -= dt * 1.9f; q.v.y -= 9.8f * dt; q.p = q.p + q.v * dt; float z = q.s * std::max(0.f, q.life), a = q.spin * q.life * 3; V3 s1 = right * std::cos(a) + up * std::sin(a), s2 = up * std::cos(a) - right * std::sin(a);
    float lum = .75f + .25f * std::sin(a * 2 + q.s * 90); auto ch = [&](int sh) { return (uint8_t)std::min(255.f, (tc >> sh & 255) * lum * 1.1f); }; V3 p3[3] = {s2 * z, s1 * (z * .85f) - s2 * (z * .5f), s1 * (z * -.6f) - s2 * (z * .7f)};
    for (auto& o : p3) { V3 w = q.p + o; over.push_back({{w.x, w.y - EYE, w.z}, {0, 0}, {ch(24), ch(16), ch(8), 255}, 0}); }
  }
  for (auto& r : rings) if (r.t < 1) { r.t += dt * 4.2f; float e = 1 - (1 - r.t) * (1 - r.t), w = r.r * (.95f + e * 1.1f); quad(over, r.p, right * w, up * w, tc, (1 - r.t) * .9f, 2); }
  if (!over.empty()) { uniforms(pFx, v); drawFx(over); }

  if (S.dust) { uniforms(pDust, v); glUniform1f(glGetUniformLocation(pDust, "uTime"), (float)std::fmod(clockT, 4000)); glUniform1f(glGetUniformLocation(pDust, "uH"), scaled ? fh : ph); glEnable(GL_PROGRAM_POINT_SIZE); glBindVertexArray(vaoDust); glDrawArrays(GL_POINTS, 0, 420); drawCalls++; }

  if (weapon) {
    // Recoil is a short strip of pre-rendered frames. It never sways: sway reads as input delay.
    int f = 0; if (kick > 0) { float best = 9; for (int i = 1; i < GUN_FRAMES; i++) if (std::fabs(GUN_KICK[i] - kick * kick) < best) { best = std::fabs(GUN_KICK[i] - kick * kick); f = i; } if (kick * kick < .06f) f = 0; }
    float k = 16.f / 9 * ph / pw, x0 = (GUN_X0 - .5f) * 2 * k, x1 = (GUN_X1 - .5f) * 2 * k; glUseProgram(pGun); static GLint lB = glGetUniformLocation(pGun, "uBox"), lU = glGetUniformLocation(pGun, "uUv");
    glUniform4f(lB, x0 + fx::weaponDrop * .25f, -1 - fx::weaponDrop, x1 + fx::weaponDrop * .25f, GUN_Y1 * 2 - 1 - fx::weaponDrop); glUniform4f(lU, (f % 3) / 3.f, (f / 3 + 1) / 2.f, 1 / 3.f, -.5f); glBindTexture(GL_TEXTURE_2D, texGun); glBindVertexArray(vaoNone); glDrawArrays(GL_TRIANGLE_STRIP, 0, 4); drawCalls++;
  }
  kick = std::max(0.f, kick - dt * 10);
  if (scaled) { glBindFramebuffer(0x8CA8, fbo); glBindFramebuffer(0x8CA9, 0); glBlitFramebuffer(0, 0, fw, fh, 0, 0, pw, ph, GL_COLOR_BUFFER_BIT, GL_LINEAR); glBindFramebuffer(GL_FRAMEBUFFER, 0); glViewport(0, 0, pw, ph); }
}
