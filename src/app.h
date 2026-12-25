// State shared by the loop and the screens.
#pragma once
#include "core.h"
enum Screen { MENU, SETTINGS, PROGRESS, GAME, PAUSE, RESULTS, MOUSE, TUNE };
enum Phase { DEMO, COUNT, RUN, HELD, IDLE };
struct App {
  SDL_Window* win = nullptr; int pw = 1280, ph = 720; Screen screen = MENU, back = MENU; Phase phase = DEMO; bool quit = false, focused = true;
  double count = 0, demoWait = 0.8, screenAt = 0, resultAt = 0; int shown = 0; Session s; Result last; Run best; bool hasBest = false, hasPrev = false, saved = true; double prevScore = 0;
  double fps = 0, low = 0, cpu = 0, delay = 0, gpuWait = 0; std::string gpuName, driver; float hz = 60;
  double marker = 9; struct Num { std::string s; double age = 9; float x, y; bool small; } nums[12]; int numN = 0; double tracer = 9; V3 tracerTo; double flash = 9;
  double sensFrom = 0, sensTo = 0; Screen mouseBack = SETTINGS;
  // mouse test
  std::vector<double> stamps; bool rec = false; double recX = 0; int measured = 0; std::string note; std::vector<V3> trail; double ageSum = 0; int ageN = 0;
};
extern App A;
float worldCover();   // 1 when a black page hides the range
void askQuit();
constexpr double BEAT = 0.7;
void go(Screen s); void startRun(); void startTune(); void resumeRun(); void pauseRun(); void capture(bool on); void setFullscreen(bool on); void startDemo();
float viewShift();
void drawHud(const View& v, double dt); void drawScreens(double dt); void drawCrosshair(float cx, float cy); void drawPerf(); void onKey(SDL_Keycode k); bool typing(); std::vector<std::string> adviceFor(const Result& r);
void settingsTab(int t); void scrollSettings(float y);
