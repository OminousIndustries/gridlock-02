# GRIDLOCK '02

New York City, fall 2002. Skate through Hell’s Kitchen, take a cab through Midtown, or cross the bridge into New Jersey. There are twelve jobs to play through and a whole city to explore between them.

<p align="center">
  <a href="hells-kitchen.jpg"><img src="hells-kitchen.jpg" width="49%" alt="Skating toward a block party in Hell’s Kitchen"></a>
  <a href="midtown.jpg"><img src="midtown.jpg" width="49%" alt="Driving a yellow cab through Midtown at dusk"></a>
</p>

This is the game from Bijan Bowen’s Claude Opus 5.6 test. The entire game lives in [`gridlock.cpp`](gridlock.cpp). It generates the streets, vehicles, people, sound effects and music at startup.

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

## Run it on Linux

Use Clang or GCC with OpenGL 4.1 core, X11 (or XWayland), ALSA and Cairo. On Debian or Ubuntu you can install the dependencies and build with

```sh
sudo apt install clang libx11-dev libgl-dev libasound2-dev libcairo2-dev fonts-dejavu-core fonts-liberation
clang++ -std=c++17 -O2 gridlock.cpp -o gridlock -pthread -lX11 -lGL -lasound -lcairo
./gridlock
```

Press **F11** to toggle full screen. Movement uses physical key positions, so WASD works as ZQSD on a French keyboard.

For optional HDR10 output, install `libvulkan-dev` and add `-DGRIDLOCK_VULKAN_HDR -ldl` at the end of the build command. The game loads Vulkan when it checks for HDR support. Without the Vulkan loader it starts in SDR. Enable HDR in your compositor first. The game checks for an HDR10 surface and a single GPU that supports sharing memory and semaphores between OpenGL and Vulkan. A regular X11 desktop usually reports SDR.

## Run it on Windows

Use the 64-bit POSIX-thread build of MinGW-w64 and an OpenGL 4.1 graphics driver on Windows 10 or 11. For example, install GCC in an MSYS2 UCRT64 terminal and run

```sh
pacman -S --needed mingw-w64-ucrt-x86_64-gcc
g++ -std=c++17 -O2 -Wa,-mbig-obj gridlock.cpp -o gridlock.exe -static -mwindows -Wl,--stack,16777216 -lopengl32 -lgdi32 -lgdiplus -lole32 -lavrt -lwinmm -ld3d11 -ldxgi
./gridlock.exe
```

Press **F11** or **Alt+Enter** for full screen. The first launch can take a while as the driver compiles the shaders. The game uses Win32, GDI+ and WASAPI directly.

For HDR, turn on **Use HDR** in Windows display settings. The game checks the active monitor and uses a floating-point scRGB surface on drivers that support `WGL_NV_DX_interop2`.

## Picture settings

Open **Options → Graphics** to choose how the city is rendered. The menus and instruments stay at the window resolution.

| Mode | What changes |
| --- | --- |
| Adaptive | Adjusts scene resolution as GPU load changes, targeting 60 frames per second. On a GPU, starts with at most as many pixels as 2560 × 1440. |
| Native | Uses the full window resolution and all effects. Try this for screenshots. |
| Performance | Simplifies distant detail and reduces reflections. On a GPU, starts with at most as many pixels as 1280 × 720. |

Adaptive and Performance preserve the window’s aspect ratio. On a 3440 × 1440 ultrawide display, Adaptive starts at about 2967 × 1242 and Performance at 1483 × 621. With software rendering, both modes use a smaller pixel budget.

On Windows and HDR-enabled Linux builds, **HDR output** shows which format Auto selected. If the driver, compositor or monitor cannot use HDR, the game keeps running in SDR. You can also switch HDR off. To calibrate highlights, set `GRIDLOCK_HDR_PEAK` in nits before launch. The default is the display's reported peak when available, otherwise 1000. `GRIDLOCK_PAPER_WHITE` sets the brightness of white lettering and other diffuse whites, initially 203 nits.

Press **F3** during play or a replay to check the current resolution, output format and frame times. The graph covers the last 120 frames, with a white line at 16.67 ms (60 FPS). P99 shows the time that 99% of frames fit within. GPU time appears when supported.

## Lott Demolition

Go east along West 47th Street from the starting park. Look for the **Lott Demolition** sign on the north side. Walk up to the bench to pick up a rocket launcher and a chain saw for free.

| Key | Action |
| --- | --- |
| 5 | Equip the rocket launcher |
| 6 | Equip the chain saw |
| Q or right mouse | Aim |
| J or left mouse | Fire, or hold to cut |

Try cutting a doorway in a brick wall, then walk through. Wood, metal and masonry respond differently. Repeated hits can bring down smaller buildings. The launcher reloads between shots. The saw's counter shows seconds of fuel.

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
| F3 | Toggle the frame time graph |
| Esc | Pause |

| System | Saved game |
| --- | --- |
| macOS | `~/Library/Application Support/GRIDLOCK 02/save.txt` |
| Linux | `$XDG_DATA_HOME/GRIDLOCK 02/save.txt` if set to an absolute path, otherwise `~/.local/share/GRIDLOCK 02/save.txt` |
| Windows | `%APPDATA%\GRIDLOCK 02\save.txt` |
