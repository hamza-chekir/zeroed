// Sound: every effect is synthesised once at start, then mixed in a small callback for low delay.
#include "core.h"
#include <atomic>
namespace {
constexpr int RATE = 48000, VOICES = 32; using Buf = std::vector<float>;
Buf bGlass, bTick, bThock, bBell, bBreak, bMiss, bShot, bTrack, bExpire, bHover, bClick, bCount, bGo, bEnd;
struct Voice { const Buf* b = nullptr; double pos = 0, rate = 1; float vol = 0; } voice[VOICES]; int nextVoice = 0;
SDL_AudioStream* stream = nullptr; int frames = 0;
template <class F> Buf render(double sec, F f) { int n = sec * RATE; Buf b(n); for (int i = 0; i < n; i++) b[i] = f((double)i / RATE) * std::min(1.0, (n - i) / (RATE * 0.004)); return b; }
double s(double f, double t) { return std::sin(6.28318530718 * f * t); }
double noise() { return rnd() * 2 - 1; }
void SDLCALL mixAudio(void*, SDL_AudioStream* st, int need, int) {
  static float out[4096];
  for (int left = need / (int)sizeof(float); left > 0;) {
    int n = std::min(left, 4096); std::fill(out, out + n, 0.f);
    for (auto& v : voice) { if (!v.b) continue; const Buf& b = *v.b; for (int i = 0; i < n; i++) { int k = (int)v.pos; if (k + 1 >= (int)b.size()) { v.b = nullptr; break; } float f = v.pos - k; out[i] += (b[k] + (b[k + 1] - b[k]) * f) * v.vol; v.pos += v.rate; } }
    for (int i = 0; i < n; i++) out[i] = std::tanh(out[i]);
    SDL_PutAudioStreamData(st, out, n * sizeof(float)); left -= n;
  }
}
void play(const Buf& b, float vol, float rate = 1) {
  if (!stream || vol <= 0 || S.vol <= 0) return;
  SDL_LockAudioStream(stream); voice[nextVoice] = {&b, 0, rate, vol * std::pow(S.vol / 100, 1.5f) * 0.9f}; nextVoice = (nextVoice + 1) % VOICES; SDL_UnlockAudioStream(stream);
}
}
void initAudio() {
  using std::exp; double lp = 0, lp2 = 0; auto low = [&](double k) { return lp += (noise() - lp) * k; }; auto low2 = [&](double k) { return lp2 += (noise() - lp2) * k; };
  bGlass = render(.24, [](double t) { return .42 * (s(1568, t) * exp(-t * 26) + .6 * s(3140, t) * exp(-t * 40) + .35 * s(5290, t) * exp(-t * 60)) + noise() * .35 * exp(-t * 420); });
  bTick = render(.07, [](double t) { return .8 * s(2300, t) * exp(-t * 90) + noise() * .5 * exp(-t * 500); });
  bThock = render(.16, [&](double t) { return .95 * s(330 * exp(-t * 9) + 120, t) * exp(-t * 34) + low(.3) * .9 * exp(-t * 160); });
  bBell = render(.5, [](double t) { return .36 * (s(1046, t) * exp(-t * 9) + .5 * s(2093, t) * exp(-t * 13) + .3 * s(2794, t) * exp(-t * 18)); });
  bBreak = render(.2, [](double t) { return noise() * .28 * exp(-t * 34) * (.5 + .5 * s(61, t)) + .3 * s(4200 - t * 6000, t) * exp(-t * 60); });
  bMiss = render(.13, [&](double t) { return .7 * s(150 * exp(-t * 6), t) * exp(-t * 30) + low2(.12) * 1.5 * exp(-t * 46); });
  bShot = render(.2, [&](double t) { return low(.42) * 1.5 * exp(-t * 58) + .7 * s(170 * exp(-t * 24) + 46, t) * exp(-t * 26); });
  bTrack = render(.035, [](double t) { return .5 * s(1250, t) * exp(-t * 120); }); bExpire = render(.16, [](double t) { return .35 * s(420 - t * 900, t) * exp(-t * 18); });
  bHover = render(.03, [](double t) { return .25 * s(1900, t) * exp(-t * 160); }); bClick = render(.06, [](double t) { return .5 * s(880, t) * exp(-t * 70) + noise() * .2 * exp(-t * 600); });
  bCount = render(.12, [](double t) { return .5 * s(660, t) * exp(-t * 24); }); bGo = render(.3, [](double t) { return .45 * (s(990, t) + .5 * s(1980, t)) * exp(-t * 11); });
  bEnd = render(.9, [](double t) { return .34 * (s(660, t) * exp(-t * 5) + (t > .12 ? s(990, t - .12) * exp(-(t - .12) * 5) : 0)); });
  SDL_AudioSpec spec{SDL_AUDIO_F32, 1, RATE}; stream = SDL_OpenAudioDeviceStream(SDL_AUDIO_DEVICE_DEFAULT_PLAYBACK, &spec, mixAudio, nullptr);
  if (!stream) { SDL_Log("No sound: %s", SDL_GetError()); return; }
  SDL_AudioSpec got; SDL_GetAudioDeviceFormat(SDL_GetAudioStreamDevice(stream), &got, &frames); SDL_ResumeAudioStreamDevice(stream);
}
void closeAudio() { if (stream) SDL_DestroyAudioStream(stream); stream = nullptr; }
float audioMs() { return frames * 1000.f / RATE; }
namespace sfx {
  static const int SCALE[8] = {0, 2, 4, 7, 9, 12, 14, 16};
  void shot() { play(bShot, S.shotVol / 100 * .6f, rnd(.96f, 1.04f)); }
  // Hits climb a scale while the streak lasts, so a miss is audible as the drop back.
  void hit(double streak) { const Buf* b[] = {&bGlass, &bTick, &bThock, &bBell}; play(*b[S.hitSound], S.hitVol / 100 * .9f, std::pow(2.f, SCALE[clampv((int)(streak / 4), 0, 7)] / 12.f)); play(bBreak, S.hitVol / 100 * .4f, rnd(.9f, 1.1f)); }
  void miss() { play(bMiss, S.missVol / 100 * .9f, rnd(.94f, 1.06f)); }
  void track(float hp) { play(bTrack, S.hitVol / 100 * .35f, .8f + (1 - hp) * .7f); }
  void expire() { play(bExpire, S.missVol / 100 * .5f); }
  void hover() { play(bHover, S.uiVol / 100 * .35f); } void click() { play(bClick, S.uiVol / 100 * .6f); } void count() { play(bCount, S.uiVol / 100); } void go() { play(bGo, S.uiVol / 100); } void end() { play(bEnd, S.uiVol / 100); }
}
