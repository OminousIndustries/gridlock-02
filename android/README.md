# GridLock '02 for Android

This is a playable native Android port of GRIDLOCK '02. The APK runs locally and requires no network permission. It builds its own streets, sound, signs, and characters on launch. Allow time for the loading screen to finish.

## Install

Download the appropriate signed APK from the [Android v0.4 release](https://github.com/nomanshabbir-NoOneDev/gridlock-02/releases/tag/android-v0.4) to your phone, open it in Files and choose Install. If Android asks, allow that file manager to install apps from this source. You can turn that permission off again afterward.

The minimum is Android 9 (API 28) on a 64-bit ARM or x86-64 Android system. The game uses OpenGL ES 3 with half-float color attachments. Hardware support, available memory, and driver behavior vary. These are locally signed test builds. Keep the same signing key for upgrades. Removing the app also removes its local saves.

## Renderer selection

- **GridLock-0.4.apk** is for the tested OnePlus CPH2649 and other compatible 4 KiB devices. Choose **Play · OpenGL ES** for the recommended system driver or **Vulkan · ANGLE** to translate GLES through Vulkan. The latter requires Vulkan 1.1 or newer. Exit using the game’s Quit menu and relaunch to choose again. The FPS overlay identifies the active backend. If ANGLE fails to initialize, startup retries with system EGL.
- **GridLock-0.4-GLES.apk** excludes the 4 KiB ANGLE libraries and starts directly with the system driver. Use this on 16 KiB Android devices. The game libraries have 16 KiB ELF alignment. This variant has not been run on a 16 KiB device.

The renderer now matches the display buffer to the view, recreates the EGL surface when resuming, and checks for changed dimensions after swapping buffers. The old 1920-pixel window cap could leave a portion of a larger display unpainted after returning from Home.

## Controls

Hold the phone in landscape. Tap a title menu item to select it. In the street, use the gold stick beside the radar to move and drag an open area horizontally or vertically to look around. On a skateboard the camera holds your angle when stationary and gradually follows your heading again when moving. Adjust Look speed and Invert look in Options. Use multiple fingers for simultaneous actions.

| Control | Action |
| --- | --- |
| II or Android Back | Pause, back out of a menu, or leave replay |
| CAM / REPLAY | Change camera or open replay |
| BOARD / RIDE | Toggle skateboard or enter a nearby vehicle |
| JUMP / OLLIE / BRAKE | Jump, perform an ollie, or brake |
| RUN / MANUAL / HORN | Sprint, balance on the board, or sound the horn |
| USE / OK | Interact or confirm |
| AIM / FIRE | Hold to aim or fire on foot |
| KICK / HEEL | Skateboard tricks |
| MORE / LESS | Toggle extra trick, weapon and action keys |

The original in-game help still describes the computer keyboard. A connected keyboard can access additional actions. Tap MORE to access letter and number keys from the in-game controls list.

Open **Options → Graphics** to change the scene scale. Performance starts at half the display buffer's dimensions, with reduced effects. The display buffer follows the window size. **Show FPS** displays the measured frame rate and scene resolution. Progress is saved in the app's private files directory as `save.txt`.

## Build from source

Open this folder in Android Studio. Install SDK Platform 35, Build Tools 36.0.0, NDK 30.0.16248370 and CMake 4.1.2. Use JDK 17 with the Gradle wrapper.

```sh
export ANDROID_HOME="$HOME/Android/Sdk"
sh gradlew :app:assembleLocal :app:assemblePortable
```

The outputs are in `app/build/outputs/apk/local/` and `app/build/outputs/apk/portable/`. Run `adb -s SERIAL install -r app/build/outputs/apk/local/app-local.apk` with the intended device selected. To see loading milestones and graphics errors, run `adb -s SERIAL logcat -s GridLock AndroidRuntime`.

## OpenGL ES changes in v0.4

The scene renders directly into the HDR texture. The post-processing framebuffer shares that texture and omits depth so the renderer can sample depth separately. This removes one full-resolution RGBA16F buffer and a color copy each frame. The mobile renderer also skips allocation and shader compilation for the already disabled planar mirror pass. Screen-space reflections remain enabled under the same conditions as before.

Linear depth uses R16F, occlusion uses RG16F and its blur uses RG8. Each falls back to four channels if the driver rejects the framebuffer. The occlusion shader rotates a precomputed 12-point spiral once per pixel. Resolution presets and shadow filtering are unchanged.

Build the optional GLES-only test app with `./gradlew :app:assembleProfile`. Its package is `org.gridlock.game.bench`. Run `adb shell am start -n org.gridlock.game.bench/org.gridlock.game.MainActivity --es gridlock_benchmark gles` after installation. The benchmark exits automatically.

[Six measured runs on the OnePlus](benchmark-0.4.txt) used the same Balanced preset and profile APK configuration with each version’s native library. Average app submissions rose from 130.8 to 145.5 FPS over the Hudson and from 87.4 to 114.9 FPS on the street. Results varied substantially. The final street pair was 103.65 vs 102.41 FPS, so a reliable street speedup is unconfirmed. These rates can exceed display refresh. The full-resolution color buffer alone accounts for 19.6 MiB of nominal storage saved at 2376×1080.

## Earlier v0.3 renderer comparison on OnePlus CPH2649

The Adreno 830 ran the same Balanced 1782×810 scene at a fixed simulation step. Two runs per backend used 120 warm-up frames and 360 timed frames per scene. Values are means of the two runs, including their individual 95th-percentile intervals. FPS measures app frame submissions, which can exceed the screen refresh rate.

| Scene | System GLES FPS | Vulkan via ANGLE FPS | GLES p95 | ANGLE p95 |
| --- | ---: | ---: | ---: | ---: |
| Hudson flyover | 150.8 | 100.5 | 7.76 ms | 10.62 ms |
| Street ride | 144.0 | 56.9 | 8.61 ms | 21.21 ms |

The benchmark runs in the **debug** variant with isolated game state. From a cold launch use `adb -s SERIAL shell am start -n org.gridlock.game/.MainActivity --es gridlock_benchmark gles`. Repeat with `vulkan` after the benchmark exits. Look for `BENCH` in GridLock logcat output. If a debug build reports the 4 KiB ANGLE alignment warning, only test it on a 4 KiB device. The two non-debug builds omit benchmark launch control.

See [benchmark measurements](benchmark.txt) for each trial. These figures compare the two available paths on this device. They do not predict how a hand-written Vulkan renderer would perform.

## Implementation

- `app/src/main/java/org/gridlock/game/MainActivity.java` manages the Android view, render thread, lifecycle and touch dispatch.
- `app/src/main/cpp/gridlock.cpp` contains the simulator and adapted GLES shaders. The renderer uses single-sample depth, smaller shadows and a reduced set of reflection effects.
- `gl_backend.cpp` selects the system GLES driver or ANGLE at startup. The [AOSP ANGLE module](https://android.googlesource.com/platform/packages/modules/ANGLE/+/9a0834cc8a5f3427dae2f6e87de4dfae50cb781c/lib/) supplies the ARM64 and x86-64 GLESv2 binaries (ANGLE 2.1.0.3f647b1bf9a4). The license is included in app assets. Gradle strips unneeded symbols when packaging. No device-wide graphics settings are changed.
- `mobile_graphics.h` implements the generated artwork using PlutoVG. `mobile_window.h` bridges the game to EGL, touch, and Android lifecycle events. Sound uses AAudio.
- PlutoVG is vendored from commit `557a81886f082cd57532cab0a9880e8393ecf52c`. Its license, FreeType notices, and the Liberation Sans Bold license are included. The original game's rights remain with its respective owners.

## Test coverage

The combined debug APK was installed on an Android 13 x86-64 emulator. The title screen, touch movement, pause/resume, extra action keys, backgrounding and creation of the save file were checked. [Gameplay screenshot](Gameplay.png). Version 0.2 was also installed on a OnePlus CPH2649. Horizontal and vertical skateboard camera controls and two daylight shadow checks were tested there. Nearby shadows render directly into the final depth layers, while distant shadows refresh less frequently. Audio quality, every mission, and long-session performance remain unverified.
