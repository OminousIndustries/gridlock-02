# GRIDLOCK '02

New York City, fall 2002. Skate through Hell’s Kitchen, take a cab through Midtown, or cross the bridge into New Jersey. There are twelve jobs to play through and a whole city to explore between them.

<p align="center">
  <a href="hells-kitchen.jpg"><img src="hells-kitchen.jpg" width="49%" alt="Skating toward a block party in Hell’s Kitchen"></a>
  <a href="midtown.jpg"><img src="midtown.jpg" width="49%" alt="Driving a yellow cab through Midtown at dusk"></a>
</p>

This is the game from Bijan Bowen’s Claude Opus 5.6 test. The entire game lives in [`gridlock.cpp`](gridlock.cpp). It generates the streets, vehicles, people, sound effects and music at startup.

## Build and run

Install CMake, Ninja, a C++17 compiler, OpenGL, SDL3, SDL3_image, SDL3_ttf and OpenAL. The build uses their CMake packages when available and fetches missing dependencies with FetchContent.

```sh
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build build
./build/gridlock
```

To use only system packages, configure with `-DGRIDLOCK_FETCH_FALLBACK=OFF`. SDL_ttf uses installed TrueType fonts; set `GRIDLOCK_FONT_DIR` to a directory containing the DejaVu font files if they are not in a standard font directory.

Every street, car, person, sign, sound and song is generated at startup; no game assets are required.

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
| Gamepad left stick / D-pad | Move or steer |
| Gamepad right stick | Look around |
| A / B / X / Y | Jump / skateboard / fire / interact |
| Start / Back | Confirm / pause |

Progress is saved in SDL’s platform preference directory for `gridlock/02`.
