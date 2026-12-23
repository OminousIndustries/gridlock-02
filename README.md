# GRIDLOCK '02

New York City, fall 2002. Skate through Hell’s Kitchen, take a cab through Midtown, or cross the bridge into New Jersey. There are twelve jobs to play through and a whole city to explore between them.

<p align="center">
  <a href="hells-kitchen.jpg"><img src="hells-kitchen.jpg" width="49%" alt="Skating toward a block party in Hell’s Kitchen"></a>
  <a href="midtown.jpg"><img src="midtown.jpg" width="49%" alt="Driving a yellow cab through Midtown at dusk"></a>
</p>

This is the game from Bijan Bowen’s Claude Opus 5.6 test. The game core lives in [`gridlock.cpp`](gridlock.cpp), with separate Linux platform headers. It generates the streets, vehicles, people, sound effects and music at startup.

See the [cross-platform build and porting guide](PORTING.md) for desktop setup, an [Android walkthrough](PORTING.md#android-walkthrough), and porting notes for Windows, iOS, and browsers.

## Ready to play on Linux and Android

- **[Linux x86-64](https://github.com/nomanshabbir-NoOneDev/gridlock-02/releases/tag/linux-v0.4)** — extract the archive and run `./gridlock-linux`. Requires SDL2, Cairo and OpenGL 4.1. For a source checkout, run `make` first.
- **[Android 9+](https://github.com/nomanshabbir-NoOneDev/gridlock-02/releases/tag/android-v0.4)** — install `GridLock-0.4-GLES.apk` for OpenGL ES. See the [Android project](android/README.md) for touch controls, device requirements and the optional Vulkan build.

## Run it on Linux

From the project directory, run `./gridlock-linux` to launch the compiled game.
The game starts fullscreen. Press **F11** to switch to a window.
Progress and graphics settings are saved in `~/.gridlock02/save.txt`.

Press **F3** or use **Options → Performance (F3)** to toggle the overlay.
It starts on and remembers your choice. The overlay displays FPS and the
actual 3D resolution before upscaling. Measurements refresh twice a second.

- **CPU** shows the average clock across logical CPUs, the game's share of
  total CPU capacity, total system CPU load (ALL), and package temperature.
- **GPU** shows the Intel graphics clock, the share of elapsed time the
  render engine spent on this game, resident shared graphics memory in MiB,
  and smoothed 3D render time in milliseconds. Other applications' GPU
  work is excluded from the game load.
- A dash means a reading is unavailable or still warming up. The Intel
  readings use Linux i915 driver counters.

From the title screen or pause menu (**P**), choose **Options → Graphics**.
Use **A** and **D** or click the arrows to change modes during play.

| Mode | Scene resolution on a 1080p display | Effects |
| --- | --- | --- |
| Native (default) | 1920×1080 | Full |
| Balanced | 1440×810 | Full |
| Performance | 960×540 | Reduced reflections, lighting and distant detail |
| Auto | 55–100% of each display dimension | Adjusts under load |

To rebuild, run `make`. The build uses Clang, C++17, SDL2, Cairo and OpenGL
4.1 core. On Fedora, the development packages are `clang make sdl2-compat-devel
cairo-devel libglvnd-devel`. The Makefile also looks for locally extracted
headers under `.linux-deps/usr/include`. Linux uses system fonts in place of
the original macOS fonts.

## Run it on macOS

You’ll need Apple’s Command Line Tools. If you don’t have them, run `xcode-select --install` in Terminal first.

Choose **Code → Download ZIP**, unzip the folder, then open Terminal in the folder containing `gridlock.cpp` and run

```sh
clang++ -std=c++17 -O2 gridlock.cpp -o gridlock \
  -framework Cocoa -framework OpenGL -framework CoreText \
  -framework CoreGraphics -framework AudioToolbox
./gridlock
```

The game uses macOS frameworks and needs no extra assets or libraries.

## First ride

Press **G** to grab your skateboard, **W** to push and **Space** to ollie. Land a trick or wreck a car, then hit **Z** to watch the replay.

| Key | Action |
| --- | --- |
| WASD or arrow keys | Move or steer |
| Mouse | Look around |
| F | Get in or out of a vehicle |
| G | Get on or off the skateboard |
| Space | Jump, ollie, hop or use the handbrake |
| Shift | Sprint, manual or wheelie |
| E | Talk, buy something or answer the phone |
| M | Open the city map |
| Z | Replay the last trick, stunt or crash |
| Tab | Show all controls |
| Esc | Pause |

Progress is saved in `~/Library/Application Support/GRIDLOCK 02/save.txt`.
