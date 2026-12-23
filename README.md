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

## What this branch adds

- **Autumn on the streets.** The leaf particle system finally does its job: leaves let go of the street trees, ride the gusts down the avenues and settle on the pavement. Kick through a pile on the board and they burst.
- **Six grabs instead of two.** Hold **N** or **M** to grab as before; hold **W** or **S** with them to take the nose or the tail. New grabs score more: Nosegrab, Tailgrab, Crail Grab, Stalefish.
- **Switch tricks have their name on them.** Tricks ridden switch now say so — "Switch Kickflip" — and pay 10% more, matching the SWITCH badge on the score.
- **Style is worth money.** A banked skate combo of 500+ pays a cut when no job is running, and BMX style at the wheel pays like car style.
- **A bicycle-courier side job.** Ride to the **Courier Depot by Bryant Park** with anything on two wheels. A package waits at a kerb; run it across town before the clock runs out. Wipeouts dent the package and dent the fee; on-time runs in a row build a streak bonus. **E** ends the shift.
