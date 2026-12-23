# GRIDLOCK ’02 FPS · Apple Silicon

This playable community fork builds directly on [**Bijan Bowen’s GRIDLOCK ’02**](https://github.com/OminousIndustries/gridlock-02), the New York game from his Claude Opus 5.6 test. Bijan created the original city, driving, skating, missions and procedural world. This branch adds a first-person view, a Metal renderer and a Mac build that brings together work from several contributors. [Credits and permissions](CREDITS.md)

![First-person street view in Midtown on Metal](docs/first-person.jpg)

## Start playing

You need an Apple Silicon Mac, macOS 13 or later and Apple’s Command Line Tools. If `clang++` is missing, run `xcode-select --install` first. From this `macos-fps` directory run

```sh
make -j3 app
open "build/GRIDLOCK '02 FPS.app"
```

All runtime assets are included. Building creates a locally signed app. The game stores progress and phone photos in `~/Library/Application Support/GRIDLOCK 02 FPS`. On the first run it can import a copy of a compatible original save. For an isolated test, launch the executable with a separate absolute directory as shown below.

## A quick route through the city

1. Start on 47th Street in Hell’s Kitchen. Walk into the deli, find the service ladder outside and press **Space** to reach the roof. The record and video shops are on the same block.
2. Walk south to 46th Street near 10th Avenue. Try the white Civic Type R, then switch to an NSX or S2000. Look for the changes in seating, sight lines and suspension. **Shift+C** pauses for a car photo. **Esc** returns to the street.
3. Go back to 47th and look for **Second Deck**. Press **E** at the entrance and at the counter. Pick an item with **W/S**, buy with **E** and close with **X**. For a courier run, bring a two-wheeler to **Courier Depot**.
4. Open **IFONE** with **F2** or **fn+F2** and take a photo. The phone works inside the simulation. The street stays live while the phone is open.

![Civic, record shop, IFONE and a shop at night](docs/midtown.jpg)

| Action | Controls |
|---|---|
| Walk, look, sprint | WASD, mouse, Shift |
| Enter or exit a vehicle | F |
| Aim and fire | Right and left mouse buttons. Hold aim in the car to lean out |
| Pistol, SMG, scoped rifle | 3, 4, 6 |
| Talk, buy or use a marked door | E |
| Camera, map, pause | C, M, Esc |
| Bodycam and optional light | Options menu |
| Full control list | Tab |

### What changes in a crash

A strong direct collision or nearby explosion can open selected facades. The collision shape changes, the block rebuilds its mesh in the background, and you can walk inside. The damage survives streaming within a session. Loading a save restores the walls. Complete building collapse is disabled.

![Same storefront before and after a breach](docs/facade.jpg)

## Test and contribute

From this directory, run the checks with a disposable save location. The world and damage suites write images into the temporary directory.

```sh
make check
make -j3 build/fps build/look
export GRIDLOCK_SAVES="$(mktemp -d)"
build/fps metal rules
build/fps metal shots "$GRIDLOCK_SAVES" world
build/fps metal shots "$GRIDLOCK_SAVES" damage
build/look metal bench 1280 720
```

On an M4 Mac mini the offscreen Metal run at 1280 × 720 took 8.31 ms per frame by day and 10.38 ms at night in rain (medians). The 95th percentiles were 9.90 and 12.04 ms. Windowed performance and M1 Air results still need testing. For a manual test with isolated saves, run `"build/GRIDLOCK '02 FPS.app/Contents/MacOS/gridlock"` in the same shell after building the app.

The first run passed 98 rule checks, 13 phone and world checks, and 9 damage checks. We still need long courier runs, controller testing, and measurements of stutter when a wall breaks. Please include your chip, macOS version, resolution and route when reporting performance. Keep personal paths and saves out of shared logs.
