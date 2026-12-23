// GRIDLOCK '02 FPS. Apple Silicon fork of Bijan Bowen's GRIDLOCK '02.
// See README.md for controls and CREDITS.md for the original authors and community PRs.
// From macos-fps run make -j3 app. The runtime data is included under assets/.
// The original single-file edition remains in the parent directory.

#ifndef __APPLE__
#error "This build targets macOS (Cocoa + OpenGL + Core Audio through the system frameworks)."
#endif

#define GL_SILENCE_DEPRECATION
#include <AudioToolbox/AudioToolbox.h>
#include <CoreFoundation/CoreFoundation.h>
#include <CoreGraphics/CoreGraphics.h>
#include <CoreText/CoreText.h>
#include <ImageIO/ImageIO.h>
#include <OpenGL/OpenGL.h>
#include <OpenGL/gl3.h>
#include <OpenGL/gl3ext.h>
#include "src/gfx.h"
#include "src/pad.h"
#include <dlfcn.h>
#include <fcntl.h>
#include <mach/mach_time.h>
#include <objc/message.h>
#include <objc/runtime.h>
#include <pwd.h>
#include <sys/mman.h>
#include <sys/stat.h>
#include <sys/sysctl.h>
#include <unistd.h>

#include <algorithm>
#include <array>
#include <atomic>
#include <chrono>
#include <cmath>
#include <condition_variable>
#include <cstdarg>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <deque>
#include <functional>
#include <memory>
#include <mutex>
#include <string>
#include <thread>
#include <vector>

// One program in one translation unit, for speed. The order matters: every part uses the ones above it.
// clang-format off
#include <ctime>
#include <cerrno>
#include <xlocale.h>
#include <future>
#include "src/core.h"         // core math, 315 lines
#include "src/renderer.h"     // renderer, 3108 lines
#include "src/text.h"         // signage + text, 321 lines
#include "src/map.h"          // the map, 1363 lines
#include "src/world_base.h"   // the world, 245 lines
#include "src/city_kit.h"     // every building, prop and landmark of the city (struct Kit), 22302 lines
#include "src/world.h"        // the world and its streaming, 707 lines
#include "src/airlight.h"     // light from the sky and from sunny walls
#include "src/people.h"       // characters, 2455 lines
#include "src/vehicles.h"     // vehicles, 7168 lines
#include "src/audio.h"        // audio, 6186 lines
#include "src/crash.h"        // driving and crashing, 4306 lines
#include "src/drivers.h"      // computer drivers, 809 lines
#include "src/streetlife.h"   // street life, 4406 lines
#include "src/police.h"       // police and armed people, 194 lines
#include "src/skate.h"        // skating, 1576 lines
#include "src/fps.h"          // first person: magazine, reloading, recoil, the eye
#include "src/player.h"       // the player, 4965 lines
#include "src/camera.h"       // replay + camera, 2402 lines
#include "src/viewmodel.h"    // first person: hands and weapons
#include "src/traffic.h"      // traffic, 2115 lines
#include "src/places.h"       // things to find, places to go, 1062 lines
#include "src/missions.h"     // missions, 2995 lines
#include "src/ink.h"          // ink, 887 lines
#include "src/hud.h"          // hud, 1493 lines
#include "src/chart.h"        // city plan, 929 lines
#include "src/saves.h"        // saved progress, 375 lines
#include "src/menus.h"        // front end, 923 lines
#include "src/phone.h"
#include "src/game.h"         // game loop + window, 1012 lines
// clang-format on
