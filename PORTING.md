# Running GRIDLOCK ’02 on other operating systems

**For players** — Linux and macOS have build instructions today. There is no Android APK, Windows executable, iOS app, or browser build in this project. If you want to play on a phone today and have a working desktop copy, you can stream the desktop game to the phone using a remote-play app. The desktop runs the game. Use a keyboard and mouse or configure a touch layout that sends the game's keys.

**For developers** — Start with a desktop build so you can compare the picture, controls, sound, and saved progress. The C++17 simulation is reusable. Each target also needs a window, graphics API, font renderer, input, audio, storage, and build system.

| Target | Current status | Where to start |
| --- | --- | --- |
| Linux desktop | Built and run on Fedora x86-64 with Intel UHD 620 | [Linux](#linux) |
| macOS | Original build path retained, untested after the Linux changes | [macOS](#macos) |
| Android | Native port required | [Android walkthrough](#android-walkthrough) |
| Windows | Desktop port required | [Windows](#windows) |
| iPhone and iPad | Mobile port required | [iPhone and iPad](#iphone-and-ipad) |
| Browser | WebAssembly and browser integration required | [Browser](#browser) |

## Linux

Open a terminal in the directory containing `gridlock.cpp` and `Makefile`. If you already have the trusted local build, run `./gridlock-linux`. For a fresh build, install the development packages for your distribution.

**Fedora** (the package names used on the development laptop)

```sh
sudo dnf install clang make sdl2-compat-devel cairo-devel libglvnd-devel
```

**Debian or Ubuntu** (suggested package equivalents, untested here)

```sh
sudo apt update
sudo apt install clang make libsdl2-dev libcairo2-dev libgl-dev
```

Then build and run.

```sh
make -B gridlock-linux
./gridlock-linux
```

The Makefile expects Clang, SDL2, Cairo and desktop OpenGL 4.1 core. It also searches `.linux-deps/usr/include` for locally unpacked headers. On another machine, use the matching system packages and rebuild from source. The local executable and downloaded Fedora packages are specific to their architecture and environment.

Press **F11** for windowed mode and **F3** for performance details. If the frame rate is low, select **Options → Graphics → Balanced** or **Performance**. Linux saves progress in `~/.gridlock02/save.txt`. Back up this file before testing another build.

If startup fails, run the executable from the terminal. A missing shared library points to a runtime dependency. An SDL context error calls for checking the GPU driver and desktop OpenGL support. A shader failure prints the shader name and driver log. Missing Intel sensor readings appear as dashes and do not prevent play.

## macOS

Install Apple's Command Line Tools with `xcode-select --install` if needed. In the source folder, use the original build command.

```sh
clang++ -std=c++17 -O2 gridlock.cpp -o gridlock \
  -framework Cocoa -framework OpenGL -framework CoreText \
  -framework CoreGraphics -framework AudioToolbox
./gridlock
```

This path uses Apple's window, drawing, and audio frameworks. Saves live under `~/Library/Application Support/GRIDLOCK 02/`. The Linux F3 sensors and F11 shortcut are specific to the Linux window code.

## What to reuse

The following sections describe proposed ports. The project does not yet contain their build files. Search for these symbols in the source to find each integration point.

| Area | Existing code | What to carry over |
| --- | --- | --- |
| Game loop | `Game::init`, `Game::warm`, `Game::frame` in `gridlock.cpp` | Initialize once and call the frame function with elapsed seconds and drawable dimensions. |
| Window and input | `linux_window.h`, `Held::set`, `mapKey` | Reuse SDL2 events and existing actions. Route menus through `front.point`, `front.press`, and `front.click`. |
| Graphics | Search for `#version 410 core`, `Renderer::resize`, and `Renderer::render` | Replace unsupported shaders, framebuffer formats, and graphics calls together. |
| Fonts and signs | `linux_graphics.h`, `Paint`, `Atlas`, and `Ink` | Supply text metrics, paths, and bitmap drawing. Check both menu text and street signs. |
| Audio | `Audio::callback` and `Mixer::render` | Reuse the SDL2 stereo float callback and generated audio. |
| Storage | `Saves::folder`, `Saves::write`, `Saves::quit` | Keep the save format and safe temporary-file replacement. Adapt paths and file APIs. |
| Performance | `linux_stats.h` | Keep FPS and scene dimensions. Make device sensors optional. |

Before adding a target, separate platform checks from feature checks. Right now several `#ifdef __linux__` blocks choose SDL2 and the other branch assumes macOS. Android can also define `__linux__`. Select Android first, and distinguish iOS from macOS with Apple's TargetConditionals header. A starting point for a new platform header is shown below.

```cpp
#if defined(__ANDROID__)
#  define GRID_ANDROID 1
#elif defined(__EMSCRIPTEN__)
#  define GRID_WEB 1
#elif defined(_WIN32)
#  define GRID_WINDOWS 1
#elif defined(__APPLE__)
#  include <TargetConditionals.h>
#  if TARGET_OS_IOS
#    define GRID_IOS 1
#  elif TARGET_OS_OSX
#    define GRID_MAC 1
#  else
#    error Unsupported Apple platform
#  endif
#elif defined(__linux__)
#  define GRID_LINUX 1
#else
#  error Choose a platform backend
#endif
```

These macros only identify a target. Update the includes, audio, drawing, options, and entry point to use the correct backend. Keep one definition of the entry point per build. Move shared SDL2 code out of the Linux-only header before including it elsewhere.

## Android walkthrough

The shortest route to a native Android build is to bring up a small SDL2 app first, then add the game in stages. Keep the first build in landscape and target one physical ARM64 phone.

### 1. Build a small Android app

1. In Android Studio, open **Tools → SDK Manager → SDK Tools**. Install **NDK (Side by side)** and **CMake** along with the Android SDK and platform tools. See [Android's native build setup](https://developer.android.com/studio/projects/install-ndk).
2. Get an SDL2 source release. Use its matching `android-project` template, Java activity, and native code. Follow the [SDL2 Android build instructions](https://wiki.libsdl.org/SDL2/README-android) for that release. The existing game uses the SDL2 API.
3. Build the template with a small GLES example first. Set the initial ABI to `arm64-v8a` if the test phone supports it. Use the template's native build system, either ndk-build or CMake, and enable C++17.
4. Connect the phone with USB debugging enabled, select it in Android Studio, and run the debug app. Alternatively, from a configured template directory with the Gradle wrapper, use the following commands.

```sh
adb devices
./gradlew :app:assembleDebug
./gradlew :app:installDebug
```

On a Windows development machine use `gradlew.bat`. These commands belong in the Android project directory. Running them in the current game directory cannot produce an APK.

**Checkpoint** — A test scene appears on the phone, receives a tap, and survives switching to another app and returning.

### 2. Connect the game to SDL2

Add the game source to the template's native game library. Keep the SDL activity and native library names in sync. Use an SDL-compatible `int main(int argc, char **argv)` entry point with the template's SDL main integration. Avoid exporting the existing Linux `main()` as a second entry point.

Extract the SDL audio setup and event handling from the Linux path. Remove dependencies on desktop window management, `linux_stats.h`, and the desktop GL headers. Start with a fixed internal resolution, no telemetry beyond FPS, and the game's loading screen. Poll events during generation so the app stays responsive.

**Checkpoint** — The app starts, logs the GPU renderer and version, initializes audio, and can exit or suspend without a crash.

### 3. Port the renderer

The desktop build requests OpenGL 4.1 and injects GLSL `#version 410 core`. For a first mobile path, target OpenGL ES 3.0 with single-sample rendering. Check device capabilities at runtime using [Android's OpenGL ES guidance](https://developer.android.com/develop/ui/views/graphics/opengl/about-opengl).

Before creating the SDL window, set the context attributes.

```cpp
SDL_GL_SetAttribute(SDL_GL_CONTEXT_PROFILE_MASK, SDL_GL_CONTEXT_PROFILE_ES);
SDL_GL_SetAttribute(SDL_GL_CONTEXT_MAJOR_VERSION, 3);
SDL_GL_SetAttribute(SDL_GL_CONTEXT_MINOR_VERSION, 0);
```

Use GLES headers and link the Android GLES library. The context request is just the first step.

| Desktop dependency in this game | First mobile implementation |
| --- | --- |
| GLSL 410 shader prefix | Use GLSL ES 300, declare float, integer and sampler precision as needed, and compile every shader variant. |
| Four-sample color and depth in `Renderer::resize` | Start with a single-sample color texture and a readable depth texture. Check framebuffer completeness. |
| `sampler2DMS` and multisample depth reads | Change the depth-reading passes to ordinary `sampler2D` textures and matching coordinates. Remove multisample resolve steps. |
| Half-float HDR targets | Check renderability on the actual device. Start with RGBA8 and a simplified output pass if HDR is unavailable. |
| `gl_ClipDistance` and mirrors | Disable the mirror pass and its shader variant until clipping is implemented. |
| `glDrawBuffer(GL_NONE)` | Configure depth-only targets with the ES draw-buffer API and check read-buffer state. |
| GPU timer queries | Disable the desktop query path until supported timers are available. Use fixed quality during bring-up. |

Start by clearing the screen, drawing one textured triangle, and then drawing a single city block. Add shadows, bloom, and reflections one at a time. The existing Performance option still allocates desktop multisample targets, so selecting it alone cannot make the game GLES-compatible.

**Checkpoint** — A street renders with correct depth and readable signs. Rotate the camera and check for missing buildings, flipped textures, or a black final image.

### 4. Fit text and world generation into mobile memory

Cross-compile Cairo and its font dependencies for each Android ABI, or replace the small drawing interface in `linux_graphics.h` with a mobile drawing backend. Bundle fonts licensed for redistribution and make sure the selected backend can load them. Verify glyph widths, transparency, and vertical orientation.

Each current `Atlas` page uses 2048 × 2048 × 4 bytes, or **16 MiB** before mipmaps and GPU copies. Log the number of pages and peak memory during startup. Try generating and uploading pages incrementally, reducing the number of workers, and reducing texture sizes where the artwork still fits. Recheck packing before shrinking a page. Start with a 960×540 scene and draw the UI at display resolution.

### 5. Make touch controls playable

Track each finger by its ID so movement, steering, and actions can happen together. Reuse `Held::set` for press and release events. The existing numbers below are internal game source IDs.

| Touch control | Existing input |
| --- | --- |
| Left virtual stick | W/A/S/D source IDs 13, 0, 1, 2 with a dead zone |
| Right-side drag | Accumulate scaled motion in `game.in.mx` and `game.in.my` |
| Jump or brake | Space, ID 49 |
| Board / vehicle / interact | G, F, E, IDs 5, 3, 14 |
| Pause or Android Back | Escape, ID 53 |
| Menu tap | Normalized coordinates through the menu pointer and click handlers |

Add contextual buttons for tricks, aiming, and firing as needed. Keep buttons away from the radar and screen cutouts. Release all held actions on focus loss or touch cancellation. Avoid processing both a touch and its synthesized mouse event.

### 6. Preserve progress and package the app

Use app-private storage. [SDL_GetPrefPath](https://wiki.libsdl.org/SDL2/SDL_GetPrefPath) provides a writable directory for SDL targets. Handle a null result and release the returned string with `SDL_free`. Save when backgrounding, pause audio, and rebuild GPU resources if the graphics context is lost. The current desktop shutdown code alone cannot cover mobile process termination.

Build and install the debug APK again. Test a fresh install, a saved game, screen lock, app switching, and relaunch after process termination. Play long enough to check sustained frame rate, memory, and thermal throttling. Only then prepare a signed release build for distribution.

## Windows

1. Create a C++17 desktop build with MSVC or MinGW, SDL2, Cairo, and OpenGL. Use CMake or your compiler's project system. Replace the Linux Makefile's soname and pthread flags.
2. Share the SDL window and audio path. Load modern GL functions after creating the context using a loader or [SDL_GL_GetProcAddress](https://wiki.libsdl.org/SDL2/SDL_GL_GetProcAddress). Start with desktop OpenGL 4.1 and the existing shaders.
3. Guard Unix headers and replace `mmap` and `munmap` in `Atlas` with zero-initialized owned buffers. Replace `usleep`, home-directory lookup, and POSIX save operations with portable or Windows equivalents. Test replacement of an existing save file.
4. Package the required runtime DLLs and fonts. Launch on a clean Windows machine and test audio, fullscreen, keyboard input, saving, and reopening.

## iPhone and iPad

Start with the [SDL2 iOS setup](https://wiki.libsdl.org/SDL2/README-ios) in Xcode on macOS. Reuse the mobile controls, lifecycle, and memory work from Android. Apple's existing Core Graphics and Core Text drawing code is a candidate for reuse. Replace the Cocoa desktop window and audio setup. For a new native renderer, plan a [Metal](https://developer.apple.com/metal/) backend with matching shaders, buffers, render passes, and texture formats. Test a signed build on a physical device.

## Browser

Use Emscripten and start with the simplified GLES renderer. Follow the [Emscripten graphics guide](https://emscripten.org/docs/porting/multimedia_and_graphics/OpenGL-support.html) for WebGL 2 compatibility. Return control to the browser after each frame. Break startup generation into smaller tasks, start audio on a user gesture, and request pointer lock for mouse look. Provide persistent browser storage for saves. Audit every `std::thread` and blocking wait. Choose a single-threaded fallback or configure browser threading and cross-origin isolation before enabling workers. Serve over HTTP locally and test a full page reload.

## When is a port ready?

- A clean build works from a fresh checkout with documented dependencies.
- The title, Options menu, street signs, lighting, and HUD are readable.
- The player can walk, move the camera, ride a board, drive, pause, and resume.
- Music and effects recover after switching apps.
- A save survives closing and reopening the game, including graphics settings.
- Frame rate and peak memory are measured on real target hardware. Missing performance counters leave gameplay intact.
- The release instructions name the tested OS, architecture, GPU, build tools, and known limitations.
