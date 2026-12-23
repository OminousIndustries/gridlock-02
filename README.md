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

## What the follow-up branch adds

- **The seasons turn.** A Season option (Summer, Autumn, Winter, Spring) drives the street trees: autumn leaves as shipped; winter is the same flutter slower and white, settling into drifts that burst under the board; spring is a light green-gold fall; summer is quiet. The skate plaza follows along.
- **Wet weather plays.** Rain bites: pushes carry 12% less, braking slips, rolling drag rises - and wet rails run fast. Grip Tape softens all of it.
- **A nose manual.** Hold **W** as the manual starts: own name and pay (+100), a slightly faster balance fight, its own lost-manual message.
- **Grab polish.** A held grab beats a buffered flip, and the lean keys steer the hand while the grab is held.
- **Three new options.** Season, Leaf fall (none, sparse, full, double) and a High-contrast HUD (heavier pure-black outlines with a drop).
- **A daily challenge.** One small task rolls over with the in-game day - bank a 1,000 combo, land 3 switch tricks, or two on-time courier runs in a row. The SPONSOR announces it at midnight, it ticks under the score, and it pays $150.
- **Two walk-in interiors.** Stand at the marked door and press **E**: **SECOND DECK** by the skate plaza and the **Courier Depot Office**. Real rooms with counter, shelves, dispatch desk, wall map and radio. The keeper and dispatch are pinned pedestrians who talk; the wall board reads out your numbers; the radio toggles the music.
- **A gear shop.** Two decks, two wheel sets and grip tape - buy once, swap free, with small honest stat changes to push, braking, drag, grind speed, manual balance and spin rate. All of it persists.
- **More stats, all saved.** Tricks landed and courier streaks join the STATS page; options, gear, counters and the challenge day ride save.txt with append-only keys, so old saves keep loading.
- **Courier review fixes.** E ends the shift anywhere; the delivery clock and the package-dent check run even off the bike; route setup is a one-shot pending flag; cars are rejected mid-shift; switch naming and the +10% apply only on the board.
