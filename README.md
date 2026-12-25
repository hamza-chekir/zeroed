# Zeroed

[![Build and test](https://github.com/hamza-chekir/zeroed/actions/workflows/build.yml/badge.svg)](https://github.com/hamza-chekir/zeroed/actions/workflows/build.yml)

A 3D aim trainer for Linux, built around one thing: the shortest possible delay between your mouse and the picture.

![Zeroed in action](docs/demo.gif)

## What it does

- **Eight modes:** Gridshot, Microshot, Sixshot, Tracking, Flick training, Reactive tracking, Speed challenge and Precision challenge. Each has four difficulties, plus Climb, which gets harder as you do better.
- **Finds your sensitivity:** a six minute blind test tries different sensitivities without telling you which, measures your flicks, small corrections and tracking, and gives you the number to type into your game. It covers Valorant, CS2, Overwatch 2, Rainbow Six Siege, Apex Legends, Fortnite, Call of Duty and Minecraft.
- **Reads your setup:** it looks up your mouse, its DPI where the mouse reports it, and your CS2 and Minecraft sensitivity. It only reads those files and never changes them.
- **Shows what to fix:** hits and misses second by second, where your shots landed, reaction time, time to kill, and your progress in each mode.
- **Keeps everything on your computer:** there is no account and nothing is sent anywhere.

| Training | Results |
|---|---|
| ![Gridshot](docs/gridshot.png) | ![Results after a run](docs/results.png) |
| **Modes** | **Sensitivity** |
| ![Mode list](docs/menu.png) | ![Sensitivity result](docs/sensitivity.png) |

The pictures come from the built-in test player, so don't compare your scores with them.

## Install

You need a 64-bit Linux PC with OpenGL 3.3. The ready-made download needs a system from about 2024 or newer, such as Arch, Ubuntu 24.04, Debian 13 or Fedora 39. On older ones, build it yourself.

**Ready-made:** get `zeroed-1.0.0-linux-x86_64.tar.gz` from [Releases](https://github.com/hamza-chekir/zeroed/releases), then:

```sh
tar xf zeroed-1.0.0-linux-x86_64.tar.gz
cd zeroed-1.0.0
./install.sh
```

Zeroed then shows up in your app menu. It goes in `~/Applications/Zeroed`; to put it somewhere else, run `./install.sh /your/folder`. To remove it, delete that folder and `~/.local/share/applications/zeroed.desktop`.

### Build it yourself

You need CMake, git and a C++20 compiler, plus the usual X11, Wayland and sound headers.

**Arch, CachyOS**

```sh
sudo pacman -S --needed base-devel cmake git libx11 libxext libxrandr libxcursor libxi libxss libxtst libxkbcommon wayland wayland-protocols mesa alsa-lib libpulse pipewire
```

**Ubuntu, Debian**

```sh
sudo apt install build-essential cmake git libx11-dev libxext-dev libxrandr-dev libxcursor-dev libxfixes-dev libxi-dev libxss-dev libxtst-dev libxkbcommon-dev libwayland-dev wayland-protocols libegl-dev libgl-dev libasound2-dev libpulse-dev libpipewire-0.3-dev libdbus-1-dev libudev-dev
```

Then:

```sh
git clone https://github.com/hamza-chekir/zeroed.git
cd zeroed
./install.sh
```

The first build downloads and compiles SDL3, so it takes a few minutes.

## Keys

| Key | What it does |
|---|---|
| Enter | Start |
| Esc | Pause, or go back |
| R | Restart the run |
| F11 | Fullscreen on or off |

## Why it feels fast

- The mouse is read directly, as late as possible before each frame is drawn.
- No finished frames wait in a queue. Each one goes out before the next one starts.
- A click is judged the moment it arrives, not on the next frame.
- The lighting is ray-traced ahead of time in Blender, so the graphics card has little left to do.

On an RTX 3050 laptop at 1024×768 it runs at about 490 frames per second, with about 2 ms from a mouse movement to the picture being sent to the screen. The screen's own delay comes on top of that.

To see your numbers, play a run and open `performance.txt` next to the program.

## If something is wrong

```sh
./zeroed --bench 5     # plays by itself for 5 seconds and prints the speed
./zeroed --detect      # prints what it can tell about your mouse, DPI and games
./zeroed --selftest    # checks aim, hits, spawning, scoring and the sensitivity finder
```

Settings and saved runs are in `~/.local/share/zeroed`. Menu movement can be turned off in Settings, Video, **Menu animations**.

## How the code is laid out

| File | What is in it |
|---|---|
| `src/main.cpp` | The window, mouse input and the frame loop |
| `src/game.cpp` | Modes, targets, hits and scoring |
| `src/gfx.cpp` | The range, targets, weapon and effects |
| `src/ui.cpp`, `src/motion.cpp` | Drawing the interface, and how it moves |
| `src/screens.cpp`, `src/*.inc` | Every screen |
| `src/tune.cpp` | The sensitivity finder and mouse detection |
| `src/audio.cpp` | All sounds, made in code |
| `src/selftest.cpp` | The checks behind `--selftest` |
| `bake/` | Blender scripts that ray-trace the range |

## Licence

Zeroed is under the [MIT licence](LICENSE). It includes [SDL3](https://libsdl.org) (zlib licence), [stb](https://github.com/nothings/stb) (MIT or public domain) and the fonts [Sofia Sans](https://github.com/lettersoup/Sofia-Sans) and Sofia Sans Extra Condensed (SIL Open Font License 1.1). Their licences are in `licenses/`.

Zeroed is not affiliated with the makers of any game named here.
