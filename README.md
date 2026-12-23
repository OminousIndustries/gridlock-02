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

### IFONE

Press **F2** during play to lift and unfold the phone. On a Mac keyboard with brightness on the function row, press **Fn+F2**. The city keeps moving, so pull over first. Move the mouse to position the pointer, left-click to tap or drag, and right-click or press **Esc** to go back. Press **F2** to put the phone away. Use **Read Me** on the home screen for a tour.

**Try turning the skyline into music.** Take a photo in Camera. Tap the moving band at the top and choose **Put it on**. Open **Sublevel**, tap the band again, and select the photo. Press **Space** to hear the result. The Strip takes the brightness of sixteen columns in the picture and turns them into a bar of music. It also lets a beat grow into a garden in Snake Cubed.

| App | Try this |
| --- | --- |
| Gridlock Mini | Use the arrows or WASD to move around the island. Press Enter beside a car to take the wheel. Find all six jobs. |
| Snake Cubed | Steer with the arrow keys or WASD. Cross an edge to continue on the next face. |
| Camera | Drag the viewfinder to aim. Use the slider to zoom. Click the shutter or press Space. |
| OOrwell Maps | Pick a destination and follow the route on the city map. |
| Mail | Write to a local character, save a draft or send something from The Strip. All mail stays in the game. |
| Calculator | In DEG mode, type `sin(30)` and press **Enter** to get `0.5`. Tap **AC** to clear. Send a result to Sublevel to set the tempo. |
| Sublevel | Choose a kit, draw a pattern, chain bars and adjust the mix while it plays. Music continues with the phone folded. |
| Walls | Pick a moving wallpaper and make it react to your beat. |

The phone stores settings, mail and music in `ifone.txt` alongside the game save. Camera keeps a twelve-picture album and writes bitmap files to **IFONE Photos** in the same folder. If it cannot write there, a warning appears and the new pictures last only until you quit. IFONE also warns you if it cannot save changes to mail, settings or music. Removing a picture from the album leaves its exported file on disk.

### Controls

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
| F2 | Unfold IFONE or put it away |
| Z | Replay the last trick, stunt or crash |
| Tab | Show all controls |
| Esc | Pause |

Progress is saved in `~/Library/Application Support/GRIDLOCK 02/save.txt`.
