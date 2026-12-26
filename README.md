# GRIDLOCK '02 (Linux)

New York City, fall 2002. Skate through Hell’s Kitchen, take a cab through Midtown, or cross the bridge into New Jersey. There are twelve jobs to play through and a whole city to explore between them.

<p align="center">
  <a href="hells-kitchen.jpg"><img src="hells-kitchen.jpg" width="49%" alt="Skating toward a block party in Hell’s Kitchen"></a>
  <a href="midtown.jpg"><img src="midtown.jpg" width="49%" alt="Driving a yellow cab through Midtown at dusk"></a>
</p>

This is a Linux-ported fork of the game from Bijan Bowen’s Claude Opus 5.6 test. The entire game lives in a single C++ file: [`gridlock_linux.cpp`](gridlock_linux.cpp) for Linux, or [`gridlock_macos(original).cpp`](gridlock_macos(original).cpp) for macOS. It generates the streets, vehicles, people, sound effects and music at startup.

## Run it on Linux

Install the dependencies for your distro:

- **Arch / CachyOS:** `sudo pacman -S --needed base-devel pkgconf sdl2 cairo freetype2 fontconfig libglvnd`
- **Debian / Ubuntu:** `sudo apt install g++ pkg-config libsdl2-dev libcairo2-dev libfreetype-dev libfontconfig1-dev libgl-dev`
- **Fedora:** `sudo dnf install gcc-c++ pkgconf-pkg-config SDL2-devel cairo-devel freetype-devel fontconfig-devel mesa-libGL-devel`

Choose **Code → Download ZIP**, unzip the folder, then open a terminal in the folder containing `gridlock_linux.cpp` and run

```sh
g++ -std=c++17 -O2 -pthread gridlock_linux.cpp \
  $(pkg-config --cflags --libs sdl2 cairo freetype2 fontconfig) \
  -lGL -ldl -o gridlock
./gridlock
```

## Run it on macOS

You’ll need Apple’s Command Line Tools. If you don’t have them, run `xcode-select --install` in Terminal first.

Choose **Code → Download ZIP**, unzip the folder, then open Terminal in the folder containing `gridlock_macos (original).cpp` and run

```sh
clang++ -std=c++17 -O2 "gridlock_macos(original).cpp" -o gridlock \
  -framework Cocoa -framework OpenGL -framework CoreText \
  -framework CoreGraphics -framework AudioToolbox
./gridlock
```

The game uses macOS frameworks and needs no extra assets or libraries.

## Run it on Linux

You’ll need Clang along with the X11, OpenGL and ALSA development headers (`clang`, `libx11-dev`, `libgl-dev`, `libasound2-dev` on Debian/Ubuntu) and `libcairo2` installed at runtime (loaded via `dlopen`). With `libxrandr2` present, the game follows your monitor's refresh rate; without it, it assumes 60 Hz.

```sh
make build
./build/gridlock
```

Press **F11** to toggle full screen.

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
| Q, E | At the wheel: blinkers left and right |
| X | At the wheel: hazard lights |
| M | Open the city map (T: transport map) |
| Z | Replay the last trick, stunt or crash |
| Tab | Show all controls |
| Esc | Pause |
| F11 / Alt+Enter | Fullscreen (Linux) |

Progress is saved in `~/.local/share/GRIDLOCK 02/save.txt` on Linux and `~/Library/Application Support/GRIDLOCK 02/save.txt` on macOS.
=======
## The metro

A metro modelled on Paris runs under the city: seven lines that bend, climb and dive between their stations. Walk down the stairs, wait for the doors to open and step in; there is no key to press. While the doors are shut nobody gets on or off. At the end of a line the train goes into the tunnel, turns round and comes back, and you can stay on board.

| Line | Modelled on | Stops |
| --- | --- | --- |
| **1** | Driverless MP 05, platform doors | Javits Center, Times Square, Bryant Park, Grand Central, 2 Av-45 |
| **6** | MP 73 on tyres, over the Hudson on a bridge | Rampart St, Union Hill, Bergenline, Boulevard East (all New Jersey), 10 Av-47 (at the skate block), 8 Av-47, Rockefeller, Lexington-47 |
| **8** | MF 77: five white cars with bulging sides and a blue front | Pershing Road (in the open, beside the C1), Bergenline, Liberty Pl, Bridge Plaza, Pleasant Av (all New Jersey) |
| **10** | MF 19, the newest trains | 59 Street, 3 Av-53, Lexington-47, Grand Central, 2 Av-34 |
| **12** | MF 67, the old classic | Columbus Circle, 7 Av-53, 8 Av-47, Times Square, 5 Av-34 |
| **14** | Driverless MP 05, platform doors | Airport, Rampart St, Valley Market, Temple Park, Hilltop, Pleasant Av (all New Jersey) |
| **RER A** | Double-deck MI 09, under the river from one side of the map to the other | Airport, Bergenline (both New Jersey), Times Square, Grand Central, 2 Av-41 |

Change lines on foot, underground, at Times Square (1, 12, RER A), Grand Central (1, 10, RER A), 8 Av-47 (6, 12), Lexington-47 (6, 10), Bergenline (6, 8, RER A), Pleasant Av (8, 14), Rampart St (6, 14) and Airport (14, RER A). Pershing Road on Line 8 is a short walk along the square from the cable line's station of the same name. Yellow signs and coloured lines on the floor show the way. The ticket halls have small shops, murals and, in some of them, somebody playing the keyboard.

## Trams and the cable line

| Line | Route | Stops |
| --- | --- | --- |
| **T3a** | 12th Avenue | 57 St, 50 St, 46 St, 42 St, 38 St, Javits-34 St |
| **T9** | 34th Street, from river to river | 12 Av, 10 Av, 8 Av, Herald Square, 5 Av, Lexington Av, 2 Av, 1 Av |
| **C1** | Cabins for ten on a rope over the Hudson | Javits-34 St, Pershing Road, Bergenline Av, Boulevard East |

The cabins of the C1 never stop. In a station each one lets go of the rope, rolls on a rail and creeps along the platform under a row of driven tyres: step in while its doors are open. One comes about every half minute, and the whole way across takes about seven minutes. Between the stations the rope lies in the grooves of the wheels on the poles, and where it would pull upwards the wheels hold it down from above. The stop on Bergenline Avenue stands in a small park with a cafe, and next to it is a car park for those who ride on.

The city map (**M**) marks the stations. Press **T** there for the transport map, which shows only the lines, stops and changes.

## Union Hill

West of Bergenline Avenue in New Jersey stand two hills with narrow, winding streets in the manner of Montmartre: tall houses wall to wall, lanes and long stairs. The south one has a square with a white domed church at the top. In the valley between them is a covered market. The north one has a vineyard, a wide square with a fountain on the summit, and a park with a lake: a footbridge hangs across the water to a rock with a small round temple on it. Metro line 14 climbs from one hill to the other.

## Palisade Airport

South-west of Union Hill, at the end of Airport Rd, lies an airport with one runway. Six jets of four invented airlines land, park, take passengers and leave again on a timetable that repeats every twelve minutes.

The terminal has three floors, joined by escalators and two glass lifts:

- **Level 0**: arrivals. Baggage claim with four belts, customs, car hire, currency exchange, post office, first aid and a meeting point.
- **Level 1**: 14 rows of check-in desks, eight security lanes, a tax-free shop you walk through, a street of shops with moving walkways, and gates A1 to A6.
- **Level 2**: a brasserie, a food court, a lounge, a play area with a ball pit, and telescopes over the runway.

The boards show which flight is boarding. Press E at any cafe counter to buy food, or at first aid to be patched up.

Walk through the jet bridge on level 1 while the doors are open and you are on the flight: it taxis, takes off, and after a short fade comes back in to land at the same gate. You cannot fly a jet yourself. On the apron stand baggage tugs, fuel trucks and boarding stairs that you can drive. Go onto the runway and the police come. There is also a control tower, hangars, cargo sheds, a fire station, and a taxi rank outside arrivals.

Line 14 and the RER A both start under the forecourt; the RER A is the quick way to Times Square.

## Cars

Besides the game's own makes, a few real ones drive around, without badges: the DeLorean, Tesla Model 3, Model Y and Model X, Honda Civic, Toyota Prius, Aston Martin DB5, 1967 Ford Mustang Fastback, Lamborghini Countach, Citroën 2CV, BYD Seal and Dolphin, Rivian R1T and Rivian's electric delivery van, here for a parcel firm that does not exist. The Countach's doors swing up, and the 2CV is most at home in the narrow streets of Union Hill. Very rarely a DeLorean turns up with extra hardware on the back. Take it to 88 mph.

Every parked car is a real one: at the kerb, in car parks, in front of houses, on the docks. Walk up and take it. Some are locked, then a window has to go.

## Underground car parks

Three car parks lie under Manhattan. Drive in and out by the ramps, or walk in through the glass lift pavilions on the street; the lifts stop at every level. All cars down there can be taken. On the map they are marked with a blue P.

- **Bryant Park Garage**: four levels under the park, in from W 42 St, out to W 40 St. Electric cars charge on level 2.
- **The Well**: a spiral of five turns round an open shaft, under the fountain on the hotel square, ramp on W 58 St. A small collection of rare cars stands at the very bottom.
- **Convention Center Parking**: five levels, both ramps on 11 Av, with a corner for motorcycles.

A bar over each ramp keeps out trucks and buses.

## Graphics

The Graphics page is in the title and pause menus. **Auto** chooses a level for the computer; Low, Medium, High and Ultra set everything at once, and changing a single row turns the level to Custom.

| | Low | Medium | High | Ultra |
| --- | --- | --- | --- | --- |
| Picture width | up to 1280 | up to 1700 | full window | up to 1.35 times the window, scaled down |
| Shadow maps | 1024 | 2048 | 4096 | 4096, softer edges |
| Edge smoothing | 2x | 4x | 4x | 8x |
| Reflections | wet streets only | puddles, rivers, streets at night | sharper puddles | everything at full size |
| Buildings in full detail | 110 m | 150 m | 250 m | 400 m |

With Auto, Low and Medium the picture gets smaller when the computer cannot keep up. High and Ultra give way much less, so on a slow computer they run slowly.

- **Traffic** takes cars off the streets: 100, 75, 50 or 25 percent.
- **Benchmark** (from the title page) flies through five places at every level, shows the frame rates and writes them to `benchmark.txt` beside the saved game. Auto then uses the result.

Progress is saved in `~/Library/Application Support/GRIDLOCK 02/save.txt` on macOS, or `$XDG_DATA_HOME/GRIDLOCK 02/save.txt` on Linux when `XDG_DATA_HOME` is an absolute path (otherwise `~/.local/share/GRIDLOCK 02/save.txt`).

## Credits

github.com/OminousIndustries for getting these great results from Claude
github.com/Baptiste-Sys32 for Linux compability and bugfixes
github.com/sometimesanotion for the file split
