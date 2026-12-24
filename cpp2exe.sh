#!/usr/bin/env bash
# cpp2exe.sh: GRIDLOCK '02, from the macOS gridlock.cpp to one 64-bit Windows exe (Windows 7 SP1 and later). Runs on x86-64 Linux.
#
#   bash cpp2exe.sh [gridlock.cpp or a URL] [Gridlock02.exe]
#
# Needs: bash, curl, python3, tar, xz, bzip2, and c++ (only for the icon). Everything else is downloaded, at fixed versions with checksums.
# Settings: WORK (scratch folder), CACHE (downloads), OPT (-O2), STRICT=1 (warnings about updates stop the build)
#
# The recipe:
#   1. get the compiler (llvm-mingw, msvcrt flavour: the other one, ucrt, does not run on a bare Windows 7), typefaces and two public headers
#   2. write out the Windows side, which is all in this file: shim/ holds stand-ins for the Apple headers, src/ the window, input, sound,
#      OpenGL loading and a small painter for Core Graphics and Core Text
#   3. patch a copy of gridlock.cpp in four small places
#   4. list the OpenGL functions the game calls and write a loader for exactly those
#   5. compile with -DGAME_TEST, which drops the Cocoa part of the game; src/game_main.cpp has the main loop instead and #includes the game
#   6. link everything statically; compare the imports with what Windows 7 has
# Your gridlock.cpp is never changed.
set -euo pipefail

IN="${1:-gridlock.cpp}"
OUT="$(realpath -m "${2:-Gridlock02.exe}")"
WORK="$(realpath -m "${WORK:-.cpp2exe}")"
CACHE="$(realpath -m "${CACHE:-$HOME/.cache/cpp2exe}")"
OPT="${OPT:--O2}"
export STRICT="${STRICT:-0}"

say() { printf '\n== %s\n' "$*"; }
die() { echo "::error::$*"; exit 1; }
for t in curl python3 tar xz bzip2 sha256sum; do command -v $t >/dev/null || die "$t is missing"; done

mkdir -p "$WORK" "$CACHE"
rm -rf "$WORK"/{src,shim,tools,build,fonts,third_party}
mkdir -p "$WORK/build"
case "$IN" in
  http*://*) curl -fsSL --retry 3 "$IN" -o "$WORK/build/original.cpp" ;;
  *) [ -f "$IN" ] || die "there is no $IN"; cp "$IN" "$WORK/build/original.cpp" ;;
esac
cd "$WORK"

# ---------------------------------------------------------------- 1. downloads
say "1/6 Tools and typefaces"
get() {  # sha256 url -> path in the cache
  local f="$CACHE/$1"
  if ! echo "$1  $f" | sha256sum -c --status 2>/dev/null; then
    curl -fsSL --retry 3 "$2" -o "$f.part" || die "cannot download $2"
    echo "$1  $f.part" | sha256sum -c --status || die "wrong checksum: $2"
    mv "$f.part" "$f"
  fi
}
fetch() { get "$1" "$3"; mkdir -p "$(dirname "$2")"; cp "$CACHE/$1" "$2"; }

TOOLS=llvm-mingw-20261215-msvcrt-ubuntu-22.04-x86_64
TOOLS_SHA=3977993456c53a4347f444c103d84db2dc05a83e358c3a30816601ed1ad6a9a7
if [ ! -f "$CACHE/$TOOLS/.complete" ]; then
  get $TOOLS_SHA "https://github.com/mstorsjo/llvm-mingw/releases/download/20261215/$TOOLS.tar.xz"
  rm -rf "${CACHE:?}/$TOOLS"
  tar xJf "$CACHE/$TOOLS_SHA" -C "$CACHE"
  rm "$CACHE/$TOOLS_SHA"
  touch "$CACHE/$TOOLS/.complete"
fi
export PATH="$CACHE/$TOOLS/bin:$PATH"

fetch a4ba3a92350ebb031da0cb47630ac49eb265082ca1bc0450442f4a83ab947cab fonts/Anton-Regular.ttf https://raw.githubusercontent.com/google/fonts/ba5b6e57f9ba58c967fbe54dafb5eaa12fcc77c9/ofl/anton/Anton-Regular.ttf
fetch 6239b2edee762db0ab99343137c9ba15ae81fc843da2e76a0a395781748cc21f fonts/Arvo-Bold.ttf https://raw.githubusercontent.com/google/fonts/ba5b6e57f9ba58c967fbe54dafb5eaa12fcc77c9/ofl/arvo/Arvo-Bold.ttf
fetch e74b750df582c608f35db467b711b2b60d2217618e85e60b72b42dfd00446cab fonts/BarlowCondensed-Black.ttf https://raw.githubusercontent.com/google/fonts/ba5b6e57f9ba58c967fbe54dafb5eaa12fcc77c9/ofl/barlowcondensed/BarlowCondensed-Black.ttf
fetch e476562ec9c1e16cf16475895b511f08c804f438cc9a9f80a44ea50a0eeb5b65 fonts/BarlowCondensed-Bold.ttf https://raw.githubusercontent.com/google/fonts/ba5b6e57f9ba58c967fbe54dafb5eaa12fcc77c9/ofl/barlowcondensed/BarlowCondensed-Bold.ttf
fetch 08e4623805102d819f58601e46e345648846075e363b2ceb23313c2d1c83ec73 fonts/BebasNeue-Regular.ttf https://raw.githubusercontent.com/google/fonts/ba5b6e57f9ba58c967fbe54dafb5eaa12fcc77c9/ofl/bebasneue/BebasNeue-Regular.ttf
fetch 0961688037b97947495c2e35e6e5a93f2b234490514e33346605ffedf9c7e6be fonts/CabinSketch-Bold.ttf https://raw.githubusercontent.com/google/fonts/ba5b6e57f9ba58c967fbe54dafb5eaa12fcc77c9/ofl/cabinsketch/CabinSketch-Bold.ttf
fetch 6d8d379d9bba98178bee476d68114c8f83812c18005ecccf679e70f60e03d8f6 fonts/KaushanScript-Regular.ttf https://raw.githubusercontent.com/google/fonts/ba5b6e57f9ba58c967fbe54dafb5eaa12fcc77c9/ofl/kaushanscript/KaushanScript-Regular.ttf
fetch 03044ab65228b0554c9a5c1e63df29d4e58a71857e212801aaf768dfd106bdf0 fonts/MarcellusSC-Regular.ttf https://raw.githubusercontent.com/google/fonts/ba5b6e57f9ba58c967fbe54dafb5eaa12fcc77c9/ofl/marcellussc/MarcellusSC-Regular.ttf
fetch 28f82c8a7943cb8e9d599f8554da1d4fc75dbcf69b9885ad6c0611d20c6946c5 fonts/PermanentMarker-Regular.ttf https://raw.githubusercontent.com/google/fonts/ba5b6e57f9ba58c967fbe54dafb5eaa12fcc77c9/apache/permanentmarker/PermanentMarker-Regular.ttf
fetch 0cbb12ef1ac0b3bd1ab13f36e1de15ef37a42a3423a9718a8393d8797965888c fonts/SairaExtraCondensed-Black.ttf https://raw.githubusercontent.com/google/fonts/ba5b6e57f9ba58c967fbe54dafb5eaa12fcc77c9/ofl/sairaextracondensed/SairaExtraCondensed-Black.ttf
fetch 65fae555a8b3b5709099837001e0c14228b3e45651e2d0fa2ad22649833921e1 third_party/glcorearb.h https://raw.githubusercontent.com/KhronosGroup/OpenGL-Registry/6af574a14089ccfee87efe230ebcdd8742859813/api/GL/glcorearb.h
fetch 7b1e01aaa7ad8f6fc34b5c7bdf79ebf5189bb09e2c4d2e79fc5d350623d11e83 third_party/KHR/khrplatform.h https://raw.githubusercontent.com/KhronosGroup/EGL-Registry/aa39a34729e6d20b0b982e279c351976a5c91075/api/KHR/khrplatform.h
fetch 428cfe93520f2aed5e413a220b0db5bba5b17e2ebe5a64e4a8efa9eeeb67ec5f third_party/stb_truetype.h https://raw.githubusercontent.com/nothings/stb/21866938dc8288aec83f31bb02e655a0d3847cd7/stb_truetype.h
DEJAVU=fa9ca4d13871dd122f61258a80d01751d603b4d3ee14095d65453b4e846e17d7
LIBERATION=7191c669bf38899f73a2094ed00f7b800553364f90e2637010a69c0e268f25d0
get $DEJAVU https://github.com/dejavu-fonts/dejavu-fonts/releases/download/version_2_37/dejavu-fonts-ttf-2.37.tar.bz2
get $LIBERATION https://github.com/liberationfonts/liberation-fonts/files/7261482/liberation-fonts-ttf-2.1.5.tar.gz
tar xjf "$CACHE/$DEJAVU" -C fonts --strip-components=2 dejavu-fonts-ttf-2.37/ttf/DejaVuSansMono-Bold.ttf
tar xzf "$CACHE/$LIBERATION" -C fonts --strip-components=1 liberation-fonts-ttf-2.1.5/LiberationSans-Bold.ttf

# ---------------------------------------------------------------- 2. the Windows side
say "2/6 Windows side"
put() { mkdir -p "$(dirname "$1")"; cat > "$1"; }

put shim/AudioToolbox/AudioToolbox.h <<'END_OF_FILE'
#pragma once
#include "../appleaudio.h"
END_OF_FILE

put shim/CoreFoundation/CoreFoundation.h <<'END_OF_FILE'
#pragma once
#include "../apple2d.h"
END_OF_FILE

put shim/CoreGraphics/CoreGraphics.h <<'END_OF_FILE'
#pragma once
#include "../apple2d.h"
END_OF_FILE

put shim/CoreText/CoreText.h <<'END_OF_FILE'
#pragma once
#include "../apple2d.h"
END_OF_FILE

put shim/OpenGL/OpenGL.h <<'END_OF_FILE'
#pragma once
#include "../gl.h"
END_OF_FILE

put shim/OpenGL/gl3.h <<'END_OF_FILE'
#pragma once
#include "../gl.h"
END_OF_FILE

put shim/OpenGL/gl3ext.h <<'END_OF_FILE'
#pragma once
#include "../gl.h"
END_OF_FILE

put shim/dlfcn.h <<'END_OF_FILE'
#pragma once
// Only the Cocoa window used this; src/game_main.cpp replaces that part.
END_OF_FILE

put shim/mach/mach_time.h <<'END_OF_FILE'
#pragma once
// Only the Cocoa window used this; src/game_main.cpp replaces that part.
END_OF_FILE

put shim/objc/message.h <<'END_OF_FILE'
#pragma once
// Only the Cocoa window used this; src/game_main.cpp replaces that part.
END_OF_FILE

put shim/objc/runtime.h <<'END_OF_FILE'
#pragma once
// Only the Cocoa window used this; src/game_main.cpp replaces that part.
END_OF_FILE

put shim/pwd.h <<'END_OF_FILE'
#pragma once
// The save folder is chosen in src/platform.cpp, so there is never a password entry to look up.
struct passwd { const char *pw_dir; };
inline int getuid() { return 0; }
inline passwd *getpwuid(int) { return nullptr; }
END_OF_FILE

put shim/sys/mman.h <<'END_OF_FILE'
#pragma once
#include <cstddef>
enum { PROT_READ = 1, PROT_WRITE = 2, MAP_ANON = 1, MAP_PRIVATE = 2 };
void *platPages(size_t bytes);
void platFreePages(void *p);
inline void *mmap(void *, size_t n, int, int, int, long) { return platPages(n); }
inline int munmap(void *p, size_t) { platFreePages(p); return 0; }
END_OF_FILE

put shim/apple2d.h <<'END_OF_FILE'
#pragma once
// The part of Core Foundation, Core Graphics and Core Text that the game paints its signs and lettering with.
// Implemented in src/apple2d.cpp; it draws on the CPU and looks the same on every version of Windows.
#include <cstddef>
#include <cstdint>
typedef double CGFloat;
typedef uint16_t UniChar, CGGlyph;
struct CGPoint { CGFloat x, y; };
struct CGSize { CGFloat width, height; };
struct CGRect { CGPoint origin; CGSize size; };
inline CGRect CGRectMake(CGFloat x, CGFloat y, CGFloat w, CGFloat h) { return {{x, y}, {w, h}}; }
inline CGSize CGSizeMake(CGFloat w, CGFloat h) { return {w, h}; }
struct CGAffineTransform { CGFloat a, b, c, d, tx, ty; };
static const CGAffineTransform CGAffineTransformIdentity = {1, 0, 0, 1, 0, 0};

typedef const void *CFTypeRef;
typedef const struct A2dStr *CFStringRef;
typedef const struct A2dDict *CFDictionaryRef;
typedef const struct A2dAttr *CFAttributedStringRef;
typedef const struct A2dFace *CTFontRef;
typedef const struct A2dLine *CTLineRef;
typedef struct A2dCanvas *CGContextRef;
typedef const int *CGColorSpaceRef;
extern const int kCFTypeDictionaryKeyCallBacks, kCFTypeDictionaryValueCallBacks;
extern const void *const kCFBooleanTrue, *const kCTFontAttributeName, *const kCTForegroundColorFromContextAttributeName;
enum { kCFStringEncodingUTF8 };
enum { kCGImageAlphaNone, kCGImageAlphaPremultipliedLast };
enum { kCTFontOrientationHorizontal };
enum CGLineCap { kCGLineCapButt, kCGLineCapRound };
enum CGLineJoin { kCGLineJoinMiter, kCGLineJoinRound };
enum CGTextDrawingMode { kCGTextFill, kCGTextFillStroke };
enum CGBlendMode { kCGBlendModeNormal, kCGBlendModeClear };

void CFRelease(CFTypeRef);
CFStringRef CFStringCreateWithCString(const void *, const char *, int);
CFDictionaryRef CFDictionaryCreate(const void *, const void **k, const void **v, long n, const int *, const int *);
CFAttributedStringRef CFAttributedStringCreate(const void *, CFStringRef, CFDictionaryRef);

CTFontRef CTFontCreateWithName(CFStringRef, CGFloat size, const void *);
CGFloat CTFontGetCapHeight(CTFontRef);
bool CTFontGetGlyphsForCharacters(CTFontRef, const UniChar *, CGGlyph *, long n);
CGRect CTFontGetBoundingRectsForGlyphs(CTFontRef, int, const CGGlyph *, CGRect *, long n);
double CTFontGetAdvancesForGlyphs(CTFontRef, int, const CGGlyph *, CGSize *, long n);
void CTFontDrawGlyphs(CTFontRef, const CGGlyph *, const CGPoint *, size_t n, CGContextRef);
CTLineRef CTLineCreateWithAttributedString(CFAttributedStringRef);
double CTLineGetTypographicBounds(CTLineRef, CGFloat *, CGFloat *, CGFloat *);
void CTLineDraw(CTLineRef, CGContextRef);

CGColorSpaceRef CGColorSpaceCreateDeviceRGB();
CGColorSpaceRef CGColorSpaceCreateDeviceGray();
void CGColorSpaceRelease(CGColorSpaceRef);
CGContextRef CGBitmapContextCreate(void *px, size_t w, size_t h, size_t bits, size_t stride, CGColorSpaceRef, uint32_t info);
void CGContextRelease(CGContextRef);
void CGContextSaveGState(CGContextRef);
void CGContextRestoreGState(CGContextRef);
void CGContextTranslateCTM(CGContextRef, CGFloat, CGFloat);
void CGContextScaleCTM(CGContextRef, CGFloat, CGFloat);
void CGContextRotateCTM(CGContextRef, CGFloat);
void CGContextClipToRect(CGContextRef, CGRect);
void CGContextSetRGBFillColor(CGContextRef, CGFloat, CGFloat, CGFloat, CGFloat);
void CGContextSetRGBStrokeColor(CGContextRef, CGFloat, CGFloat, CGFloat, CGFloat);
void CGContextSetGrayFillColor(CGContextRef, CGFloat, CGFloat);
void CGContextSetLineWidth(CGContextRef, CGFloat);
void CGContextSetLineCap(CGContextRef, CGLineCap);
void CGContextSetLineJoin(CGContextRef, CGLineJoin);
void CGContextSetBlendMode(CGContextRef, CGBlendMode);
void CGContextSetTextDrawingMode(CGContextRef, CGTextDrawingMode);
void CGContextSetTextMatrix(CGContextRef, CGAffineTransform);
void CGContextSetTextPosition(CGContextRef, CGFloat, CGFloat);
void CGContextFillRect(CGContextRef, CGRect);
void CGContextStrokeRect(CGContextRef, CGRect);
void CGContextClearRect(CGContextRef, CGRect);
void CGContextFillEllipseInRect(CGContextRef, CGRect);
void CGContextStrokeEllipseInRect(CGContextRef, CGRect);
void CGContextMoveToPoint(CGContextRef, CGFloat, CGFloat);
void CGContextAddLineToPoint(CGContextRef, CGFloat, CGFloat);
void CGContextAddQuadCurveToPoint(CGContextRef, CGFloat, CGFloat, CGFloat, CGFloat);
void CGContextClosePath(CGContextRef);
void CGContextFillPath(CGContextRef);
void CGContextStrokePath(CGContextRef);
END_OF_FILE

put shim/appleaudio.h <<'END_OF_FILE'
#pragma once
// The few Core Audio calls the game makes. Implemented with waveOut in src/platform.cpp.
#include <cstdint>
typedef uint32_t UInt32;
typedef int32_t OSStatus;
enum { noErr = 0 };
struct AudioBuffer { UInt32 mNumberChannels, mDataByteSize; void *mData; };
struct AudioBufferList { UInt32 mNumberBuffers; AudioBuffer mBuffers[2]; };
typedef UInt32 AudioUnitRenderActionFlags;
struct AudioTimeStamp { double mSampleTime; };
typedef OSStatus (*AURenderCallback)(void *, AudioUnitRenderActionFlags *, const AudioTimeStamp *, UInt32, UInt32, AudioBufferList *);
struct AURenderCallbackStruct { AURenderCallback inputProc; void *inputProcRefCon; };
struct AudioStreamBasicDescription {
  double mSampleRate;
  UInt32 mFormatID, mFormatFlags, mBytesPerPacket, mFramesPerPacket, mBytesPerFrame, mChannelsPerFrame, mBitsPerChannel, mReserved;
};
struct AudioComponentDescription { UInt32 type, sub, maker, flags, mask; };
enum { kAudioFormatLinearPCM = 1, kAudioFormatFlagsNativeFloatPacked = 9, kAudioFormatFlagIsNonInterleaved = 32 };
enum { kAudioUnitProperty_SetRenderCallback = 23, kAudioUnitProperty_StreamFormat = 8, kAudioUnitScope_Input = 1 };
enum { kAudioUnitType_Output = 1, kAudioUnitSubType_DefaultOutput = 1, kAudioUnitManufacturer_Apple = 1 };
struct PlatWaveOut;
typedef PlatWaveOut *AudioUnit;
typedef const void *AudioComponent;
AudioComponent AudioComponentFindNext(AudioComponent, const AudioComponentDescription *);
OSStatus AudioComponentInstanceNew(AudioComponent, AudioUnit *);
OSStatus AudioComponentInstanceDispose(AudioUnit);
OSStatus AudioUnitSetProperty(AudioUnit, UInt32 id, UInt32 scope, UInt32 element, const void *data, UInt32 size);
OSStatus AudioUnitInitialize(AudioUnit);
OSStatus AudioUnitUninitialize(AudioUnit);
OSStatus AudioOutputUnitStart(AudioUnit);
OSStatus AudioOutputUnitStop(AudioUnit);
END_OF_FILE

put src/platform.h <<'END_OF_FILE'
#pragma once
// What the game needs from Windows. Nothing here mentions windows.h, whose macros would clash with names in the game.
#include <cstddef>
#include <string>

struct PlatEvents {  // src/game_main.cpp fills these in
  void (*key)(int macKey, bool down);
  void (*mouse)(int button, bool down, float x, float y);  // button 0 left, 1 right; x and y as a share of the window from its upper left
  void (*point)(float x, float y);
  void (*look)(float dx, float dy);
  void (*wheel)(float notches);
  void (*away)();        // the player has gone to another window
  void (*tick)();        // a picture is wanted while the window is being moved or sized
  bool (*mayClose)();
};
bool platOpen(const PlatEvents &e);
void platPump();
void platSwap();
void platClose();
void platGrab(bool on);
void platToggleFull();
bool platActive();   // has the keyboard
bool platVisible();  // not minimised
bool platInside();   // the pointer is over the picture
void platSize(int &w, int &h);
double platHz();
double platNow();
void platSleep(double seconds);
char platKeyLabel(char usLetter);  // what is printed on the key where a US keyboard has this letter
std::string platSaveFolder();
int platRename(const char *from, const char *to);  // replaces what is there
[[noreturn]] void platFail();                      // tells the player where the log is and ends the program
END_OF_FILE

put src/platform.cpp <<'END_OF_FILE'
// Windows 7 and later: window, keyboard, mouse, OpenGL, sound, files.
#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#define UNICODE
#include <windows.h>
#include <windowsx.h>
#include <mmsystem.h>
#include <shellapi.h>
#include <shlobj.h>

#include <fcntl.h>
#include <io.h>
#include <algorithm>
#include <atomic>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <string>
#include <thread>
#include <vector>

#include "platform.h"
#include "appleaudio.h"
#include "sys/mman.h"
#include "gl.h"

extern "C" {  // laptops with two graphics chips: use the strong one
__declspec(dllexport) DWORD NvOptimusEnablement = 1;
__declspec(dllexport) int AmdPowerXpressRequestHighPerformance = 1;
}

#define GL(f, T) T p_##f = nullptr;
#include "gl_list.inc"
#undef GL

static HWND win;
static HDC dc;
static HGLRC rc;
static PlatEvents ev;
static bool grabbed, full, trailing;
static WINDOWPLACEMENT placed = {sizeof placed};
static int glsl = 410;
static bool software;
static BOOL(WINAPI *swapInterval)(int);

// ---- files ----------------------------------------------------------------------------------------------------
static std::wstring folderW() {
  wchar_t p[MAX_PATH] = L"";
  if (FAILED(SHGetFolderPathW(nullptr, CSIDL_APPDATA | CSIDL_FLAG_CREATE, nullptr, 0, p))) return L"";
  std::wstring d = std::wstring(p) + L"\\GRIDLOCK 02";
  CreateDirectoryW(d.c_str(), nullptr);
  return d;
}
// The game opens its files with plain char paths. A user name that does not fit the system's code page goes by its short 8.3 name.
std::string platSaveFolder() {
  std::wstring d = folderW();
  if (d.empty()) return "";
  for (int pass = 0; pass < 2; pass++) {
    char a[MAX_PATH * 2];
    BOOL lost = FALSE;
    if (WideCharToMultiByte(CP_ACP, GetACP() == CP_UTF8 ? 0 : WC_NO_BEST_FIT_CHARS, d.c_str(), -1, a, sizeof a, nullptr, GetACP() == CP_UTF8 ? nullptr : &lost) && !lost) {
      for (char *c = a; *c; c = CharNextA(c))
        if (*c == '\\') *c = '/';
      return a;
    }
    wchar_t s[MAX_PATH];
    if (!GetShortPathNameW(d.c_str(), s, MAX_PATH)) return "";
    d = s;
  }
  return "";
}
int platRename(const char *a, const char *b) { return MoveFileExA(a, b, MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH) ? 0 : -1; }
void *platPages(size_t n) {
  void *p = VirtualAlloc(nullptr, n, MEM_RESERVE | MEM_COMMIT, PAGE_READWRITE);
  if (!p) {
    fprintf(stderr, "Out of memory.\n");
    platFail();
  }
  return p;
}
void platFreePages(void *p) { VirtualFree(p, 0, MEM_RELEASE); }

static void complain(const std::wstring &s) {
  if (full) platToggleFull();
  if (!GetEnvironmentVariableW(L"GRIDLOCK_NO_BOX", nullptr, 0)) MessageBoxW(nullptr, s.c_str(), L"Gridlock '02", MB_ICONERROR | MB_OK | MB_SETFOREGROUND);
}
void platFail() {
  fflush(stderr);
  complain(L"The game could not start.\n\nThe reason is in this file:\n" + folderW() + L"\\log.txt");
  ExitProcess(1);
}

// ---- time -----------------------------------------------------------------------------------------------------
double platNow() {
  static LARGE_INTEGER f = [] { LARGE_INTEGER q; QueryPerformanceFrequency(&q); return q; }();
  LARGE_INTEGER t;
  QueryPerformanceCounter(&t);
  return (double)t.QuadPart / (double)f.QuadPart;
}
void platSleep(double s) {
  const double end = platNow() + s;
  if (s > .002) Sleep((DWORD)((s - .0015) * 1000));
  while (platNow() < end) SwitchToThread();
}

// ---- keyboard -------------------------------------------------------------------------------------------------
// The game knows keys by their place on a Mac keyboard; Windows tells the place as a scan code.
static int macKey(int scan, bool ext) {
  if (ext) switch (scan) {
      case 0x48: return 126;
      case 0x50: return 125;
      case 0x4B: return 123;
      case 0x4D: return 124;
      case 0x1C: return 76;
      case 0x1D: return 129;
      default: return -1;
    }
  static const signed char row[] = {
      /*00*/ -1, 53, 18, 19, 20, 21, 23, 22, 26, 28, 25, 29, 27, 24, 51, 48,
      /*10*/ 12, 13, 14, 15, 17, 16, 32, 34, 31, 35, 33, 30, 36, -1, 0,  1,
      /*20*/ 2,  3,  5,  4,  38, 40, 37, 41, 39, 50, -1, 42, 6,  7,  8,  9,
      /*30*/ 11, 45, 46, 43, 47, 44, -1, -1, -1, 49};
  if (scan == 0x1D) return 129;
  if (scan == 0x2A || scan == 0x36) return 128;
  return scan >= 0 && scan < (int)sizeof row ? row[scan] : -1;
}
char platKeyLabel(char c) {
  static const unsigned char scan[] = {0x1E, 0x30, 0x2E, 0x20, 0x12, 0x21, 0x22, 0x23, 0x17, 0x24, 0x25, 0x26, 0x32,
                                       0x31, 0x18, 0x19, 0x10, 0x13, 0x1F, 0x14, 0x16, 0x2F, 0x11, 0x2D, 0x15, 0x2C};
  if (c < 'A' || c > 'Z') return c;
  const UINT vk = MapVirtualKeyW(scan[c - 'A'], MAPVK_VSC_TO_VK), ch = MapVirtualKeyW(vk, MAPVK_VK_TO_CHAR) & 0x7fffffff;
  return ch > 32 && ch < 127 ? (char)(ch >= 'a' && ch <= 'z' ? ch - 32 : ch) : c;
}

// ---- window ---------------------------------------------------------------------------------------------------
static void share(LPARAM l, float &x, float &y) {
  RECT r;
  GetClientRect(win, &r);
  x = (float)GET_X_LPARAM(l) / std::max<LONG>(1, r.right);
  y = (float)GET_Y_LPARAM(l) / std::max<LONG>(1, r.bottom);
}
static void holdPointer() {  // a pointer that stays in the middle can never leave the window
  RECT r;
  GetClientRect(win, &r);
  POINT p = {r.right / 2, r.bottom / 2};
  ClientToScreen(win, &p);
  SetCursorPos(p.x, p.y);
  RECT c = {p.x, p.y, p.x + 1, p.y + 1};
  ClipCursor(&c);
}
void platGrab(bool on) {
  if (on == grabbed) return;
  grabbed = on;
  if (on) {
    holdPointer();
    while (ShowCursor(FALSE) >= 0) {}
  } else {
    ClipCursor(nullptr);
    while (ShowCursor(TRUE) < 0) {}
  }
}
void platToggleFull() {
  const LONG_PTR s = GetWindowLongPtrW(win, GWL_STYLE);
  full = !full;
  if (full) {
    MONITORINFO m = {sizeof m};
    GetWindowPlacement(win, &placed);
    GetMonitorInfoW(MonitorFromWindow(win, MONITOR_DEFAULTTONEAREST), &m);
    SetWindowLongPtrW(win, GWL_STYLE, (s & ~(LONG_PTR)WS_OVERLAPPEDWINDOW));
    SetWindowPos(win, HWND_TOP, m.rcMonitor.left, m.rcMonitor.top, m.rcMonitor.right - m.rcMonitor.left, m.rcMonitor.bottom - m.rcMonitor.top,
                 SWP_NOOWNERZORDER | SWP_FRAMECHANGED);
  } else {
    SetWindowLongPtrW(win, GWL_STYLE, s | WS_OVERLAPPEDWINDOW);
    SetWindowPlacement(win, &placed);
    SetWindowPos(win, nullptr, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOZORDER | SWP_NOOWNERZORDER | SWP_FRAMECHANGED);
  }
  if (grabbed) holdPointer();
}
static LRESULT CALLBACK proc(HWND h, UINT m, WPARAM w, LPARAM l) {
  float x, y;
  switch (m) {
    case WM_CLOSE:
      if (ev.mayClose) ev.mayClose();
      return 0;
    case WM_KILLFOCUS:
      if (ev.away) ev.away();
      return 0;
    case WM_ERASEBKGND: return 1;
    case WM_SYSCOMMAND:
      if ((w & 0xfff0) == SC_KEYMENU) return 0;  // ALT alone would freeze the game in an invisible menu
      if (((w & 0xfff0) == SC_SCREENSAVE || (w & 0xfff0) == SC_MONITORPOWER) && platActive()) return 0;
      break;
    case WM_GETMINMAXINFO: ((MINMAXINFO *)l)->ptMinTrackSize = {660, 400}; return 0;
    case WM_ENTERSIZEMOVE: SetTimer(h, 1, 16, nullptr); return 0;
    case WM_EXITSIZEMOVE: KillTimer(h, 1); return 0;
    case WM_TIMER:
      if (ev.tick) ev.tick();
      return 0;
    case WM_SIZE:
    case WM_MOVE:
      if (grabbed) holdPointer();
      break;
    case WM_KEYDOWN:
    case WM_SYSKEYDOWN:
    case WM_KEYUP:
    case WM_SYSKEYUP: {
      const bool down = m == WM_KEYDOWN || m == WM_SYSKEYDOWN, again = down && (l & (1 << 30));
      if (w == VK_F11 || (w == VK_RETURN && (l & (1 << 29)))) {
        if (down && !again) platToggleFull();
        return 0;
      }
      if (w == VK_F4 && m == WM_SYSKEYDOWN) break;
      int scan = (l >> 16) & 0xff;
      if (!scan) scan = MapVirtualKeyW((UINT)w, MAPVK_VK_TO_VSC);  // some on-screen keyboards send none
      const int k = macKey(scan, l & (1 << 24));
      if (k >= 0 && !again && ev.key)  // with both shift keys down, letting go of one is not yet letting go
        ev.key(k, down || (k == 128 && GetKeyState(VK_SHIFT) < 0) || (k == 129 && GetKeyState(VK_CONTROL) < 0));
      return 0;
    }
    case WM_LBUTTONDOWN:
    case WM_RBUTTONDOWN:
    case WM_LBUTTONUP:
    case WM_RBUTTONUP: {
      const bool down = m == WM_LBUTTONDOWN || m == WM_RBUTTONDOWN;
      if (down)
        SetCapture(h);
      else if (!(w & (MK_LBUTTON | MK_RBUTTON)))
        ReleaseCapture();
      share(l, x, y);
      if (ev.mouse) ev.mouse(m == WM_RBUTTONDOWN || m == WM_RBUTTONUP, down, x, y);
      return 0;
    }
    case WM_MOUSEMOVE:
      share(l, x, y);
      if (!grabbed && ev.point) ev.point(x, y);
      return 0;
    case WM_MOUSEWHEEL:
      if (ev.wheel) ev.wheel((float)GET_WHEEL_DELTA_WPARAM(w) / WHEEL_DELTA);
      return 0;
    case WM_INPUT: {
      RAWINPUT r;
      UINT n = sizeof r;
      if (GetRawInputData((HRAWINPUT)l, RID_INPUT, &r, &n, sizeof r.header) != (UINT)-1 && r.header.dwType == RIM_TYPEMOUSE && grabbed && ev.look) {
        const RAWMOUSE &q = r.data.mouse;
        if (!(q.usFlags & MOUSE_MOVE_ABSOLUTE)) {
          ev.look((float)q.lLastX, (float)q.lLastY);
          trailing = false;
        } else {  // remote desktops and virtual machines tell the place, not the way
          static LONG px, py;
          const bool all = q.usFlags & MOUSE_VIRTUAL_DESKTOP;
          const LONG ax = (LONG)((double)q.lLastX * GetSystemMetrics(all ? SM_CXVIRTUALSCREEN : SM_CXSCREEN) / 65535),
                     ay = (LONG)((double)q.lLastY * GetSystemMetrics(all ? SM_CYVIRTUALSCREEN : SM_CYSCREEN) / 65535);
          if (trailing) ev.look((float)(ax - px), (float)(ay - py));
          px = ax;
          py = ay;
          trailing = true;
        }
      }
      break;
    }
    case WM_SETCURSOR:
      if (LOWORD(l) == HTCLIENT) {
        SetCursor(LoadCursorW(nullptr, (LPCWSTR)IDC_ARROW));
        return 1;
      }
      break;
  }
  return DefWindowProcW(h, m, w, l);
}

static void *load(const char *n) {
  void *p = (void *)wglGetProcAddress(n);
  if ((uintptr_t)p <= 3 || p == (void *)-1) p = (void *)GetProcAddress(GetModuleHandleW(L"opengl32.dll"), n);
  return p;
}
void APIENTRY platShaderSource(GLuint s, GLsizei n, const GLchar *const *src, const GLint *) {
  std::string all;
  for (int i = 0; i < n; i++) all += src[i];
  const std::string was = "#version 410 core";
  if (glsl < 410 && !all.compare(0, was.size(), was)) all.replace(0, was.size(), "#version " + std::to_string(glsl) + " core");
  // The scene shader swaps pixels that are no number for black, but on many chips min() has made them white by then. So look first.
  const std::string guard = "vec4 out_(vec3 c,float a){ ";
  if (const size_t at = all.find(guard); at != std::string::npos) all.insert(at + guard.size(), "if(isnan(c.r+c.g+c.b)) c=vec3(0.); ");
  const char *p = all.c_str();
  p_glShaderSource(s, 1, &p, nullptr);
}
void APIENTRY platTexParameterf(GLenum t, GLenum what, GLfloat v) {  // Mesa's software renderer trips over this filter where a surface has no texture of its own
  if (what != GL_TEXTURE_MAX_ANISOTROPY_EXT || !software) p_glTexParameterf(t, what, v);
}
static bool openGL() {
  PIXELFORMATDESCRIPTOR f = {};
  f.nSize = sizeof f;
  f.nVersion = 1;
  f.dwFlags = PFD_DRAW_TO_WINDOW | PFD_SUPPORT_OPENGL | PFD_DOUBLEBUFFER;
  f.cColorBits = 24;
  f.cAlphaBits = 0;
  const int i = ChoosePixelFormat(dc, &f);
  if (!i || !SetPixelFormat(dc, i, &f)) return fprintf(stderr, "No OpenGL pixel format.\n"), false;
  HGLRC old = wglCreateContext(dc);
  if (!old || !wglMakeCurrent(dc, old)) return fprintf(stderr, "No OpenGL at all.\n"), false;
  auto str = [](GLenum e) {
    const char *s = (const char *)p_glGetString(e);
    return s ? s : "?";
  };
  p_glGetString = (PFNGLGETSTRINGPROC)load("glGetString");
  fprintf(stderr, "Graphics: %s / %s / OpenGL %s\n", str(GL_VENDOR), str(GL_RENDERER), str(GL_VERSION));
  software = strstr(str(GL_RENDERER), "llvmpipe");
  typedef HGLRC(WINAPI * Create)(HDC, HGLRC, const int *);
  const Create create = (Create)load("wglCreateContextAttribsARB");
  int top = 99;  // GRIDLOCK_GL=33 tries the game the way an older chip would run it
  char want[8];
  if (GetEnvironmentVariableA("GRIDLOCK_GL", want, sizeof want)) top = atoi(want);
  if (create)
    for (int v : {41, 40, 33}) {
      if (v > top) continue;
      const int a[] = {0x2091, v / 10, 0x2092, v % 10, 0x9126, 1 /*core*/, 0x2094, 2 /*forward compatible*/, 0};
      if ((rc = create(dc, nullptr, a))) {
        glsl = v * 10;
        break;
      }
    }
  wglMakeCurrent(nullptr, nullptr);
  wglDeleteContext(old);
  if (!rc || !wglMakeCurrent(dc, rc)) return fprintf(stderr, "This graphics driver has no OpenGL 3.3.\n"), false;
  bool ok = true;
#define GL(f, T)                             \
  if (!(p_##f = (T)load(#f))) {              \
    fprintf(stderr, "Missing: %s\n", #f);    \
    ok = false;                              \
  }
#include "gl_list.inc"
#undef GL
  if (!ok) return false;
  fprintf(stderr, "Using: OpenGL %s, shaders %d\n", str(GL_VERSION), glsl);
  swapInterval = (BOOL(WINAPI *)(int))load("wglSwapIntervalEXT");
  if (swapInterval) swapInterval(1);
  return true;
}

bool platOpen(const PlatEvents &e) {
  _set_fmode(_O_BINARY);
  const std::wstring log = folderW() + L"\\log.txt";
  if (FILE *f = _wfreopen(log.c_str(), L"w", stderr)) setvbuf(f, nullptr, _IONBF, 0);
  timeBeginPeriod(1);
  SetThreadExecutionState(ES_CONTINUOUS | ES_DISPLAY_REQUIRED);
  const HINSTANCE in = GetModuleHandleW(nullptr);
  WNDCLASSEXW c = {sizeof c};
  c.style = CS_OWNDC;
  c.lpfnWndProc = proc;
  c.hInstance = in;
  c.hIcon = LoadIconW(in, MAKEINTRESOURCEW(1));
  c.hbrBackground = (HBRUSH)GetStockObject(BLACK_BRUSH);
  c.lpszClassName = L"Gridlock02";
  RegisterClassExW(&c);
  RECT a;
  SystemParametersInfoW(SPI_GETWORKAREA, 0, &a, 0);
  const double aw = a.right - a.left, ah = a.bottom - a.top;
  double w = std::min(std::max(1440., aw * .75), aw * .92), h = std::min(w * .5625, ah * .88);
  w = h / .5625;
  RECT r = {0, 0, (LONG)w, (LONG)h};
  AdjustWindowRect(&r, WS_OVERLAPPEDWINDOW, FALSE);
  const int W = r.right - r.left, H = r.bottom - r.top;
  win = CreateWindowExW(0, c.lpszClassName, L"Gridlock '02", WS_OVERLAPPEDWINDOW, a.left + (int)((aw - W) / 2), a.top + std::max(0, (int)((ah - H) / 2)), W, H, nullptr,
                        nullptr, in, nullptr);
  if (!win) return false;
  dc = GetDC(win);
  if (!openGL()) {
    complain(L"This game needs OpenGL 3.3 or newer (4.1 is best).\n\nInstall the newest driver from the maker of the graphics card (NVIDIA, AMD or Intel). "
             L"The one that Windows installs by itself often has no OpenGL.\n\nDetails: " + log);
    return false;
  }
  RAWINPUTDEVICE d = {1, 2, 0, win};
  RegisterRawInputDevices(&d, 1, sizeof d);
  ShowWindow(win, SW_SHOW);
  SetForegroundWindow(win);
  ev = e;
  return true;
}
void platPump() {
  MSG m;
  while (PeekMessageW(&m, nullptr, 0, 0, PM_REMOVE)) DispatchMessageW(&m);
}
void platSwap() { SwapBuffers(dc); }
void platClose() {
  platGrab(false);
  ShowWindow(win, SW_HIDE);
  timeEndPeriod(1);
}
bool platActive() { return GetForegroundWindow() == win; }
bool platVisible() { return !IsIconic(win) && IsWindowVisible(win); }
bool platInside() {
  POINT p;
  RECT r;
  GetCursorPos(&p);
  if (WindowFromPoint(p) != win) return false;
  ScreenToClient(win, &p);
  GetClientRect(win, &r);
  return PtInRect(&r, p);
}
void platSize(int &w, int &h) {
  RECT r;
  GetClientRect(win, &r);
  w = std::max<LONG>(1, r.right);
  h = std::max<LONG>(1, r.bottom);
}
double platHz() {
  MONITORINFOEXW m;
  m.cbSize = sizeof m;
  DEVMODEW d = {};
  d.dmSize = sizeof d;
  if (!GetMonitorInfoW(MonitorFromWindow(win, MONITOR_DEFAULTTONEAREST), &m) || !EnumDisplaySettingsW(m.szDevice, ENUM_CURRENT_SETTINGS, &d)) return 60;
  return d.dmDisplayFrequency == 59 ? 59.94 : d.dmDisplayFrequency;
}

// ---- sound ----------------------------------------------------------------------------------------------------
struct PlatWaveOut {
  AURenderCallbackStruct cb = {};
  double rate = 44100;
  std::thread th;
  std::atomic<bool> quit{false};
  static const int N = 512, BUFS = 6;  // about 70 ms

  void fill(std::vector<float> &l, std::vector<float> &r, short *out) {
    AudioBufferList b;
    b.mNumberBuffers = 2;
    b.mBuffers[0] = {1, N * 4, l.data()};
    b.mBuffers[1] = {1, N * 4, r.data()};
    AudioUnitRenderActionFlags f = 0;
    AudioTimeStamp t = {};
    cb.inputProc(cb.inputProcRefCon, &f, &t, 0, N, &b);
    for (int i = 0; i < N; i++)
      for (int c = 0; c < 2; c++) {
        const float v = (c ? r : l)[i];
        out[i * 2 + c] = (short)lrintf(std::max(-1.f, std::min(1.f, v)) * 32767);
      }
  }
  void run() {
    SetThreadPriority(GetCurrentThread(), THREAD_PRIORITY_TIME_CRITICAL);
    std::vector<float> l(N), r(N);
    std::vector<short> pcm(N * 2 * BUFS);
    const HANDLE e = CreateEventW(nullptr, FALSE, FALSE, nullptr);
    WAVEFORMATEX f = {WAVE_FORMAT_PCM, 2, (DWORD)rate, (DWORD)rate * 4, 4, 16, 0};
    bool told = false;
    while (!quit) {  // headphones pulled out, a new default device, or none yet: try again every second
      HWAVEOUT h;
      const MMRESULT got = waveOutOpen(&h, WAVE_MAPPER, &f, (DWORD_PTR)e, 0, CALLBACK_EVENT);
      if (got != MMSYSERR_NOERROR) {
        if (!told) fprintf(stderr, "No sound device (%u); still looking.\n", got);
        told = true;
        for (int i = 0; i < 20 && !quit; i++) Sleep(50);
        continue;
      }
      WAVEHDR w[BUFS] = {};
      for (int i = 0; i < BUFS; i++) {
        w[i].lpData = (LPSTR)&pcm[(size_t)i * N * 2];
        w[i].dwBufferLength = N * 4;
        waveOutPrepareHeader(h, &w[i], sizeof w[i]);
        w[i].dwFlags |= WHDR_DONE;
      }
      bool well = true;
      for (int i = 0; !quit && well; i = (i + 1) % BUFS) {
        int waited = 0;
        while (!quit && !(((volatile WAVEHDR &)w[i]).dwFlags & WHDR_DONE))
          if (WaitForSingleObject(e, 100) == WAIT_TIMEOUT && ++waited > 20) {
            well = false;
            break;
          }
        if (quit || !well) break;
        fill(l, r, (short *)w[i].lpData);
        w[i].dwFlags &= ~WHDR_DONE;
        well = waveOutWrite(h, &w[i], sizeof w[i]) == MMSYSERR_NOERROR;
      }
      waveOutReset(h);
      for (auto &q : w) waveOutUnprepareHeader(h, &q, sizeof q);
      waveOutClose(h);
    }
    CloseHandle(e);
  }
};
AudioComponent AudioComponentFindNext(AudioComponent, const AudioComponentDescription *d) { return d; }
OSStatus AudioComponentInstanceNew(AudioComponent, AudioUnit *u) { return *u = new PlatWaveOut, noErr; }
OSStatus AudioComponentInstanceDispose(AudioUnit u) {
  AudioOutputUnitStop(u);
  delete u;
  return noErr;
}
OSStatus AudioUnitSetProperty(AudioUnit u, UInt32 id, UInt32, UInt32, const void *data, UInt32) {
  if (id == kAudioUnitProperty_SetRenderCallback)
    u->cb = *(const AURenderCallbackStruct *)data;
  else if (id == kAudioUnitProperty_StreamFormat)
    u->rate = ((const AudioStreamBasicDescription *)data)->mSampleRate;
  return noErr;
}
OSStatus AudioUnitInitialize(AudioUnit) { return noErr; }
OSStatus AudioUnitUninitialize(AudioUnit) { return noErr; }
OSStatus AudioOutputUnitStart(AudioUnit u) {
  u->quit = false;
  u->th = std::thread([u] { u->run(); });
  return noErr;
}
OSStatus AudioOutputUnitStop(AudioUnit u) {
  u->quit = true;
  if (u->th.joinable()) u->th.join();
  return noErr;
}
END_OF_FILE

put src/apple2d.cpp <<'END_OF_FILE'
// A small software painter behind the Core Graphics and Core Text names the game uses (see shim/apple2d.h).
// Shapes are filled with the non-zero rule, 16 lines to a pixel with exact coverage along x. Each canvas belongs
// to one thread at a time; the typefaces are only read, so several threads may bake lettering at once.
#include "apple2d.h"

#include <algorithm>
#include <atomic>
#include <cmath>
#include <cstring>
#include <memory>
#include <mutex>
#include <string>
#include <vector>

#define STB_TRUETYPE_IMPLEMENTATION
#define STBTT_STATIC
#include "stb_truetype.h"

// ---- typefaces: free ones that come close to those of a Mac -------------------------------------------------
#ifdef _WIN32
#define FONT_FLAGS "dr"
#else
#define FONT_FLAGS "a"
#endif
#define FONT(sym, file)                                                                            \
  __asm__(".section .rodata." #sym ",\"" FONT_FLAGS "\"\n.balign 16\n.globl " #sym "\n" #sym ":\n.incbin \"" file "\"\n.byte 0\n.text\n"); \
  extern "C" const unsigned char sym[];
FONT(ttfCondBlack, "fonts/BarlowCondensed-Black.ttf")
FONT(ttfCondBold, "fonts/BarlowCondensed-Bold.ttf")
FONT(ttfSans, "fonts/LiberationSans-Bold.ttf")
FONT(ttfMarker, "fonts/PermanentMarker-Regular.ttf")
FONT(ttfImpact, "fonts/Anton-Regular.ttf")
FONT(ttfFutura, "fonts/SairaExtraCondensed-Black.ttf")
FONT(ttfCopper, "fonts/MarcellusSC-Regular.ttf")
FONT(ttfBrush, "fonts/KaushanScript-Regular.ttf")
FONT(ttfSlab, "fonts/Arvo-Bold.ttf")
FONT(ttfChalk, "fonts/CabinSketch-Bold.ttf")
FONT(ttfDin, "fonts/BebasNeue-Regular.ttf")
FONT(ttfMono, "fonts/DejaVuSansMono-Bold.ttf")

namespace {
struct Type {
  const char *name;
  const unsigned char *data;
  double want;  // capital height of the Mac typeface as a share of its size; the stand-in is scaled to the same, so that signs keep their proportions
  stbtt_fontinfo info;
  double em, cap;  // font units to one unit of size; capital height as a share of the em
};
Type types[] = {{"Helvetica-Bold", ttfSans, 0.72},   {"HelveticaNeue-CondensedBlack", ttfCondBlack, 0.714}, {"HelveticaNeue-CondensedBold", ttfCondBold, 0.714},
                {"MarkerFelt-Wide", ttfMarker, 0.7}, {"Impact", ttfImpact, 0.79},                          {"Futura-CondensedExtraBold", ttfFutura, 0.75},
                {"Copperplate-Bold", ttfCopper, 0.6}, {"BrushScriptMT", ttfBrush, 0.64},                   {"Rockwell-Bold", ttfSlab, 0.68},
                {"Chalkduster", ttfChalk, 0.72},      {"DINCondensed-Bold", ttfDin, 0.712},                  {"Menlo-Bold", ttfMono, 0.729}};
const Type &typeOf(const std::string &n) {  // the first one stands in for whatever is unknown
  static std::once_flag once;
  std::call_once(once, [] {
    for (auto &t : types) {
      stbtt_InitFont(&t.info, t.data, 0);
      int x0, y0, x1, y1 = 0;
      stbtt_GetCodepointBox(&t.info, 'H', &x0, &y0, &x1, &y1);
      t.em = y1 / t.want;
      t.cap = t.want;
    }
  });
  for (auto &t : types)
    if (n == t.name) return t;
  return types[0];
}
struct Obj {  // everything CFRelease can be given
  mutable std::atomic<int> refs{1};
  virtual ~Obj() {}
};
template <class T>
const T *keep(const T *p) {
  if (p) p->refs++;
  return p;
}
}  // namespace

const int kCFTypeDictionaryKeyCallBacks = 0, kCFTypeDictionaryValueCallBacks = 0;
static const char TAG[3] = {};
const void *const kCFBooleanTrue = &TAG[0], *const kCTFontAttributeName = &TAG[1], *const kCTForegroundColorFromContextAttributeName = &TAG[2];

struct A2dStr : Obj { std::string s; };
struct A2dFace : Obj { const Type *t; double size; };
struct A2dDict : Obj { CTFontRef font = nullptr; ~A2dDict() { CFRelease(font); } };
struct A2dAttr : Obj { std::string s; CTFontRef font = nullptr; ~A2dAttr() { CFRelease(font); } };
struct A2dLine : Obj {
  struct G { const Type *t; int g; double x; };
  std::vector<G> g;
  double size = 0, width = 0;
};

void CFRelease(CFTypeRef p) {
  auto *o = static_cast<const Obj *>(p);
  if (o && --o->refs == 0) delete o;
}
CFStringRef CFStringCreateWithCString(const void *, const char *s, int) {
  auto *o = new A2dStr;
  o->s = s;
  return o;
}
CFDictionaryRef CFDictionaryCreate(const void *, const void **k, const void **v, long n, const int *, const int *) {
  auto *o = new A2dDict;
  for (long i = 0; i < n; i++)
    if (k[i] == kCTFontAttributeName) o->font = keep(static_cast<CTFontRef>(static_cast<const Obj *>(v[i])));
  return o;
}
CFAttributedStringRef CFAttributedStringCreate(const void *, CFStringRef s, CFDictionaryRef d) {
  auto *o = new A2dAttr;
  o->s = s->s;
  o->font = keep(d->font);
  return o;
}

CTFontRef CTFontCreateWithName(CFStringRef n, CGFloat size, const void *) {
  auto *o = new A2dFace;
  o->t = &typeOf(n->s);
  o->size = size;
  return o;
}
CGFloat CTFontGetCapHeight(CTFontRef f) { return f->t->cap * f->size; }
bool CTFontGetGlyphsForCharacters(CTFontRef f, const UniChar *u, CGGlyph *g, long n) {
  bool all = true;
  for (long i = 0; i < n; i++) all &= (g[i] = (CGGlyph)stbtt_FindGlyphIndex(&f->t->info, u[i])) != 0;
  return all;
}
CGRect CTFontGetBoundingRectsForGlyphs(CTFontRef f, int, const CGGlyph *g, CGRect *out, long n) {
  const double k = f->size / f->t->em;
  CGRect all = {};
  for (long i = 0; i < n; i++) {
    int x0 = 0, y0 = 0, x1 = 0, y1 = 0;
    if (!stbtt_GetGlyphBox(&f->t->info, g[i], &x0, &y0, &x1, &y1)) x0 = y0 = x1 = y1 = 0;
    all = CGRectMake(x0 * k, y0 * k, (x1 - x0) * k, (y1 - y0) * k);
    if (out) out[i] = all;
  }
  return all;  // the game only asks for one glyph at a time
}
double CTFontGetAdvancesForGlyphs(CTFontRef f, int, const CGGlyph *g, CGSize *out, long n) {
  double sum = 0;
  for (long i = 0; i < n; i++) {
    int a, l;
    stbtt_GetGlyphHMetrics(&f->t->info, g[i], &a, &l);
    const double w = a * f->size / f->t->em;
    if (out) out[i] = {w, 0};
    sum += w;
  }
  return sum;
}
static int nextChar(const char *&s) {  // UTF-8
  const unsigned char c = (unsigned char)*s++;
  if (c < 0x80) return c;
  int n = c >= 0xf0 ? 3 : c >= 0xe0 ? 2 : c >= 0xc0 ? 1 : 0, u = n == 3 ? c & 7 : n == 2 ? c & 15 : c & 31;
  while (n-- && (*s & 0xc0) == 0x80) u = u << 6 | (*s++ & 0x3f);
  return u;
}
CTLineRef CTLineCreateWithAttributedString(CFAttributedStringRef a) {
  auto *o = new A2dLine;
  o->size = a->font->size;
  const Type *last = nullptr;
  int before = 0;
  double x = 0;
  for (const char *s = a->s.c_str(); *s;) {
    const int u = nextChar(s);
    const Type *t = a->font->t;
    int g = stbtt_FindGlyphIndex(&t->info, u);
    if (!g && u != ' ' && stbtt_FindGlyphIndex(&types[0].info, u)) {
      t = &types[0];
      g = stbtt_FindGlyphIndex(&t->info, u);
    }
    if (last == t) x += stbtt_GetGlyphKernAdvance(&t->info, before, g) * o->size / t->em;
    o->g.push_back({t, g, x});
    int adv, l;
    stbtt_GetGlyphHMetrics(&t->info, g, &adv, &l);
    x += adv * o->size / t->em;
    last = t;
    before = g;
  }
  o->width = x;
  return o;
}
double CTLineGetTypographicBounds(CTLineRef l, CGFloat *, CGFloat *, CGFloat *) { return l->width; }

// ---- the canvas ---------------------------------------------------------------------------------------------
namespace {
typedef CGPoint P;
typedef std::vector<P> Loop;
struct Mat {
  double a = 1, b = 0, c = 0, d = 1, x = 0, y = 0;
  P operator()(double u, double v) const { return {a * u + c * v + x, b * u + d * v + y}; }
  Mat then(const Mat &m) const {  // m first, then this
    return {a * m.a + c * m.b, b * m.a + d * m.b, a * m.c + c * m.d, b * m.c + d * m.d, a * m.x + c * m.y + x, b * m.x + d * m.y + y};
  }
  double grow() const { return sqrt(fabs(a * d - b * c)); }
};
struct Ink4 { double r = 0, g = 0, b = 0, a = 1; };
struct State {
  Mat m;
  int x0, y0, x1, y1;  // clip, in pixels with y up
  Ink4 fill, stroke;
  double lw = 1;
  bool roundCap = false, clear = false, outlined = false;
};
}  // namespace

struct A2dCanvas {
  uint8_t *px;
  int w, h, n;  // n: bytes to a pixel
  size_t stride;
  std::vector<uint8_t> own;
  State s;
  std::vector<State> stack;
  double tx = 0, ty = 0;
  std::vector<Loop> path;  // in user space
  std::vector<bool> closed;
  std::vector<float> cover;

  void blend(int x, int y, double k, const Ink4 &c) {
    uint8_t *p = px + (size_t)(h - 1 - y) * stride + (size_t)x * n;
    const double a = std::min(1.0, k) * (s.clear ? 1 : c.a), q = 1 - a;
    if (a <= 0) return;
    if (n == 1) {
      *p = (uint8_t)(*p * q + (s.clear ? 0 : (c.r * .299 + c.g * .587 + c.b * .114) * a * 255) + .5);
      return;
    }
    const double v[4] = {c.r, c.g, c.b, 1};
    for (int i = 0; i < 4; i++) p[i] = (uint8_t)(p[i] * q + (s.clear ? 0 : v[i] * a * 255) + .5);
  }
  void box(double x0, double y0, double x1, double y1, const Ink4 &c) {  // in pixels
    x0 = std::max(x0, (double)s.x0), y0 = std::max(y0, (double)s.y0), x1 = std::min(x1, (double)s.x1), y1 = std::min(y1, (double)s.y1);
    if (x0 >= x1 || y0 >= y1) return;
    for (int y = (int)floor(y0); y < y1; y++) {
      const double ky = std::min(y1, y + 1.0) - std::max(y0, (double)y);
      for (int x = (int)floor(x0); x < x1; x++) blend(x, y, ky * (std::min(x1, x + 1.0) - std::max(x0, (double)x)), c);
    }
  }
  void fill(const std::vector<Loop> &loops, const Ink4 &c) {  // loops in pixels
    struct Edge { double x0, y0, x1, y1; int dir; };
    std::vector<Edge> e;
    double lo = 1e30, hi = -1e30;
    for (auto &l : loops)
      for (size_t i = 0; i < l.size(); i++) {
        P a = l[i], b = l[(i + 1) % l.size()];
        if (a.y == b.y) continue;
        const int d = a.y < b.y ? 1 : -1;
        if (d < 0) std::swap(a, b);
        e.push_back({a.x, a.y, b.x, b.y, d});
        lo = std::min(lo, a.y);
        hi = std::max(hi, b.y);
      }
    if (e.empty()) return;
    std::sort(e.begin(), e.end(), [](const Edge &a, const Edge &b) { return a.y0 < b.y0; });
    const int SUB = 16, W = s.x1 - s.x0, top = std::min(s.y1, (int)ceil(std::min(hi, 1e6)));
    if (W <= 0) return;
    cover.assign((size_t)W + 2, 0.f);
    std::vector<int> live;
    std::vector<std::pair<double, int>> cut;
    size_t next = 0;
    for (int y = std::max(s.y0, (int)floor(std::max(lo, -1e6))); y < top; y++) {
      int from = W, to = 0;
      for (int k = 0; k < SUB; k++) {
        const double yy = y + (k + .5) / SUB;
        while (next < e.size() && e[next].y0 <= yy) live.push_back((int)next++);
        cut.clear();
        for (size_t i = 0; i < live.size();) {
          const Edge &q = e[live[i]];
          if (q.y1 <= yy) {
            live[i] = live.back();
            live.pop_back();
            continue;
          }
          cut.push_back({q.x0 + (q.x1 - q.x0) * (yy - q.y0) / (q.y1 - q.y0) - s.x0, q.dir});
          i++;
        }
        std::sort(cut.begin(), cut.end());
        int wind = 0;
        double a = 0;
        for (auto &q : cut) {
          const int was = wind;
          wind += q.second;
          if (!was) a = q.first;
          if (was && !wind) {
            const double x0 = std::max(0., a), x1 = std::min((double)W, q.first);
            if (x0 >= x1) continue;
            const int i0 = (int)x0, i1 = std::min((int)x1, W - 1);  // cover holds steps; adding them up from the left gives the share of each pixel
            auto ramp = [&](double x, int i, float sign) {
              const float f = (float)(x - i);
              cover[i] += sign * (1 - f);
              cover[i + 1] += sign * f;
            };
            ramp(x0, i0, 1);
            ramp(x1, i1, -1);
            from = std::min(from, i0);
            to = std::max(to, i1 + 1);
          }
        }
      }
      if (from >= to) continue;
      float sum = 0;
      for (int x = from; x < to; x++) {
        sum += cover[x];
        if (sum > .002f) blend(s.x0 + x, y, sum / SUB, c);
      }
      std::fill(cover.begin() + from, cover.begin() + std::min((size_t)to + 2, cover.size()), 0.f);
    }
  }
  static void turnLeft(Loop &l) {  // pieces of one stroke must all go round the same way, or they would cancel each other out
    double a = 0;
    for (size_t i = 0; i < l.size(); i++) {
      const P &p = l[i], &q = l[(i + 1) % l.size()];
      a += p.x * q.y - q.x * p.y;
    }
    if (a < 0) std::reverse(l.begin(), l.end());
  }
  static void ellipse(Loop &l, double cx, double cy, double rx, double ry, const Mat &m) {
    const int n = std::max(12, std::min(256, (int)(6 * sqrt(std::max(rx, ry) * m.grow())) + 8));
    for (int i = 0; i < n; i++) l.push_back(m(cx + rx * cos(2 * M_PI * i / n), cy + ry * sin(2 * M_PI * i / n)));
  }
  // Rounds every corner. l is in the space of m.
  void strokeOf(const Loop &l, bool shut, bool caps, double lw, const Mat &m, std::vector<Loop> &out) {
    const double r = lw / 2;
    const size_t n = l.size();
    for (size_t i = 0; i + (shut ? 0 : 1) < n; i++) {
      const P a = l[i], b = l[(i + 1) % n];
      const double dx = b.x - a.x, dy = b.y - a.y, d = sqrt(dx * dx + dy * dy);
      if (d < 1e-9) continue;
      const double u = -dy / d * r, v = dx / d * r;
      Loop q = {m(a.x + u, a.y + v), m(b.x + u, b.y + v), m(b.x - u, b.y - v), m(a.x - u, a.y - v)};
      turnLeft(q);
      out.push_back(q);
    }
    for (size_t i = 0; i < n; i++) {
      if (!shut && !caps && (i == 0 || i == n - 1)) continue;
      Loop q;
      ellipse(q, l[i].x, l[i].y, r, r, m);
      turnLeft(q);
      out.push_back(q);
    }
  }
  void glyph(const Type *t, int g, double size, double x, double y) {
    stbtt_vertex *v = nullptr;
    const int n = stbtt_GetGlyphShape(&t->info, g, &v);
    const double k = size / t->em, px1 = k * s.m.grow();
    std::vector<Loop> user;
    P at = {0, 0};
    auto put = [&](double u, double w) { user.back().push_back({x + u * k, y + w * k}); };
    for (int i = 0; i < n; i++) {
      const auto &q = v[i];
      const P to = {(double)q.x, (double)q.y};
      if (q.type == STBTT_vmove) {
        user.emplace_back();
        put(to.x, to.y);
      } else if (user.empty()) {
      } else if (q.type == STBTT_vline)
        put(to.x, to.y);
      else {
        const double len = (hypot(q.cx - at.x, q.cy - at.y) + hypot(to.x - q.cx, to.y - q.cy)) * px1;
        const int N = std::max(2, std::min(24, (int)sqrt(len) + 1));
        for (int j = 1; j <= N; j++) {
          const double f = (double)j / N, e = 1 - f;
          if (q.type == STBTT_vcurve)
            put(e * e * at.x + 2 * e * f * q.cx + f * f * to.x, e * e * at.y + 2 * e * f * q.cy + f * f * to.y);
          else
            put(e * e * e * at.x + 3 * e * e * f * q.cx + 3 * e * f * f * q.cx1 + f * f * f * to.x,
                e * e * e * at.y + 3 * e * e * f * q.cy + 3 * e * f * f * q.cy1 + f * f * f * to.y);
        }
      }
      at = to;
    }
    stbtt_FreeShape(&t->info, v);
    std::vector<Loop> dev;
    for (auto &l : user) {
      dev.emplace_back();
      for (auto &p : l) dev.back().push_back(s.m(p.x, p.y));
    }
    fill(dev, s.fill);
    if (s.outlined) {
      std::vector<Loop> edge;
      for (auto &l : user) strokeOf(l, true, true, s.lw, s.m, edge);
      fill(edge, s.stroke);
    }
  }
};

void CTFontDrawGlyphs(CTFontRef f, const CGGlyph *g, const CGPoint *p, size_t n, CGContextRef c) {
  for (size_t i = 0; i < n; i++) c->glyph(f->t, g[i], f->size, p[i].x, p[i].y);
}
void CTLineDraw(CTLineRef l, CGContextRef c) {
  for (auto &g : l->g) c->glyph(g.t, g.g, l->size, c->tx + g.x, c->ty);
}
static const int RGB_ = 4, GRAY_ = 1;
CGColorSpaceRef CGColorSpaceCreateDeviceRGB() { return &RGB_; }
CGColorSpaceRef CGColorSpaceCreateDeviceGray() { return &GRAY_; }
void CGColorSpaceRelease(CGColorSpaceRef) {}
CGContextRef CGBitmapContextCreate(void *px, size_t w, size_t h, size_t, size_t stride, CGColorSpaceRef cs, uint32_t) {
  auto *c = new A2dCanvas;
  if (!px) {
    c->own.assign(stride * h, 0);
    px = c->own.data();
  }
  c->px = (uint8_t *)px;
  c->w = (int)w, c->h = (int)h, c->n = *cs, c->stride = stride;
  c->s.x0 = c->s.y0 = 0, c->s.x1 = c->w, c->s.y1 = c->h;
  return c;
}
void CGContextRelease(CGContextRef c) { delete c; }
void CGContextSaveGState(CGContextRef c) { c->stack.push_back(c->s); }
void CGContextRestoreGState(CGContextRef c) {
  if (c->stack.empty()) return;
  c->s = c->stack.back();
  c->stack.pop_back();
}
void CGContextTranslateCTM(CGContextRef c, CGFloat x, CGFloat y) { c->s.m = c->s.m.then({1, 0, 0, 1, x, y}); }
void CGContextScaleCTM(CGContextRef c, CGFloat x, CGFloat y) { c->s.m = c->s.m.then({x, 0, 0, y, 0, 0}); }
void CGContextRotateCTM(CGContextRef c, CGFloat a) { c->s.m = c->s.m.then({cos(a), sin(a), -sin(a), cos(a), 0, 0}); }
static void corners(const Mat &m, CGRect r, P &lo, P &hi) {
  lo = {1e30, 1e30}, hi = {-1e30, -1e30};
  for (int i = 0; i < 4; i++) {
    const P p = m(r.origin.x + (i & 1 ? r.size.width : 0), r.origin.y + (i & 2 ? r.size.height : 0));
    lo = {std::min(lo.x, p.x), std::min(lo.y, p.y)}, hi = {std::max(hi.x, p.x), std::max(hi.y, p.y)};
  }
}
void CGContextClipToRect(CGContextRef c, CGRect r) {
  P lo, hi;
  corners(c->s.m, r, lo, hi);
  auto at = [](double v) { return (int)floor(std::max(-1e6, std::min(1e6, v)) + .5); };
  State &s = c->s;
  s.x0 = std::max(s.x0, at(lo.x)), s.y0 = std::max(s.y0, at(lo.y)), s.x1 = std::max(s.x0, std::min(s.x1, at(hi.x))), s.y1 = std::max(s.y0, std::min(s.y1, at(hi.y)));
}
static Ink4 ink4(double r, double g, double b, double a) {
  auto in = [](double v) { return v > 0 ? std::min(1., v) : 0.; };
  return {in(r), in(g), in(b), in(a)};
}
void CGContextSetRGBFillColor(CGContextRef c, CGFloat r, CGFloat g, CGFloat b, CGFloat a) { c->s.fill = ink4(r, g, b, a); }
void CGContextSetRGBStrokeColor(CGContextRef c, CGFloat r, CGFloat g, CGFloat b, CGFloat a) { c->s.stroke = ink4(r, g, b, a); }
void CGContextSetGrayFillColor(CGContextRef c, CGFloat v, CGFloat a) { c->s.fill = ink4(v, v, v, a); }
void CGContextSetLineWidth(CGContextRef c, CGFloat w) { c->s.lw = w; }
void CGContextSetLineCap(CGContextRef c, CGLineCap k) { c->s.roundCap = k == kCGLineCapRound; }
void CGContextSetLineJoin(CGContextRef, CGLineJoin) {}  // rectangles keep square corners, everything else is round
void CGContextSetBlendMode(CGContextRef c, CGBlendMode m) { c->s.clear = m == kCGBlendModeClear; }
void CGContextSetTextDrawingMode(CGContextRef c, CGTextDrawingMode m) { c->s.outlined = m == kCGTextFillStroke; }
void CGContextSetTextMatrix(CGContextRef, CGAffineTransform) {}  // always the identity here
void CGContextSetTextPosition(CGContextRef c, CGFloat x, CGFloat y) { c->tx = x, c->ty = y; }

static Loop quad(const Mat &m, CGRect r, double by, bool back) {
  const double x0 = r.origin.x - by, y0 = r.origin.y - by, x1 = r.origin.x + r.size.width + by, y1 = r.origin.y + r.size.height + by;
  Loop l = {m(x0, y0), m(x1, y0), m(x1, y1), m(x0, y1)};
  if (back) std::reverse(l.begin(), l.end());
  return l;
}
static CGRect upright(CGRect r) {
  if (r.size.width < 0) r.origin.x += r.size.width, r.size.width = -r.size.width;
  if (r.size.height < 0) r.origin.y += r.size.height, r.size.height = -r.size.height;
  return r;
}
void CGContextFillRect(CGContextRef c, CGRect r) {
  if (c->s.m.b == 0 && c->s.m.c == 0) {
    P lo, hi;
    corners(c->s.m, r, lo, hi);
    c->box(lo.x, lo.y, hi.x, hi.y, c->s.fill);
  } else
    c->fill({quad(c->s.m, r, 0, false)}, c->s.fill);
}
void CGContextClearRect(CGContextRef c, CGRect r) {
  const bool was = c->s.clear;
  c->s.clear = true;
  CGContextFillRect(c, r);
  c->s.clear = was;
}
void CGContextStrokeRect(CGContextRef c, CGRect r) {
  r = upright(r);
  const double k = c->s.lw / 2;
  std::vector<Loop> l = {quad(c->s.m, r, k, false)};
  if (r.size.width > 2 * k && r.size.height > 2 * k) l.push_back(quad(c->s.m, r, -k, true));
  c->fill(l, c->s.stroke);
}
void CGContextFillEllipseInRect(CGContextRef c, CGRect r) {
  r = upright(r);
  Loop l;
  A2dCanvas::ellipse(l, r.origin.x + r.size.width / 2, r.origin.y + r.size.height / 2, r.size.width / 2, r.size.height / 2, c->s.m);
  c->fill({l}, c->s.fill);
}
void CGContextStrokeEllipseInRect(CGContextRef c, CGRect r) {
  r = upright(r);
  const double k = c->s.lw / 2, rx = r.size.width / 2, ry = r.size.height / 2, x = r.origin.x + rx, y = r.origin.y + ry;
  std::vector<Loop> l(1);
  A2dCanvas::ellipse(l[0], x, y, rx + k, ry + k, c->s.m);
  if (rx > k && ry > k) {
    l.emplace_back();
    A2dCanvas::ellipse(l[1], x, y, rx - k, ry - k, c->s.m);
    std::reverse(l[1].begin(), l[1].end());
  }
  c->fill(l, c->s.stroke);
}
void CGContextMoveToPoint(CGContextRef c, CGFloat x, CGFloat y) {
  c->path.push_back({{x, y}});
  c->closed.push_back(false);
}
void CGContextAddLineToPoint(CGContextRef c, CGFloat x, CGFloat y) {
  if (!c->path.empty()) c->path.back().push_back({x, y});
}
void CGContextAddQuadCurveToPoint(CGContextRef c, CGFloat u, CGFloat v, CGFloat x, CGFloat y) {
  if (c->path.empty()) return;
  const P a = c->path.back().back();
  for (int i = 1; i <= 16; i++) {
    const double f = i / 16., e = 1 - f;
    c->path.back().push_back({e * e * a.x + 2 * e * f * u + f * f * x, e * e * a.y + 2 * e * f * v + f * f * y});
  }
}
void CGContextClosePath(CGContextRef c) {
  if (!c->closed.empty()) c->closed.back() = true;
}
void CGContextFillPath(CGContextRef c) {
  std::vector<Loop> l;
  for (auto &p : c->path) {
    l.emplace_back();
    for (auto &q : p) l.back().push_back(c->s.m(q.x, q.y));
  }
  c->fill(l, c->s.fill);
  c->path.clear();
  c->closed.clear();
}
void CGContextStrokePath(CGContextRef c) {
  std::vector<Loop> l;
  for (size_t i = 0; i < c->path.size(); i++) c->strokeOf(c->path[i], c->closed[i], c->s.roundCap, c->s.lw, c->s.m, l);
  c->fill(l, c->s.stroke);
  c->path.clear();
  c->closed.clear();
}
END_OF_FILE

put src/game_main.cpp <<'END_OF_FILE'
// The game itself, as its author wrote it, plus the main loop that its Cocoa window has on a Mac.
// Every standard header the game uses comes first, so that the names below reach only the game.
#include <errno.h>
#include <fcntl.h>
#include <io.h>
#include <direct.h>
#include <process.h>
#include <sys/stat.h>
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
#include <future>
#include <memory>
#include <mutex>
#include <string>
#include <thread>
#include <vector>

#include "platform.h"

inline int mkdir(const char *p, int) { return _mkdir(p); }
inline int fsync(int f) { return _commit(f); }

#define __APPLE__ 1
#define GAME_TEST 1  // leaves out the Cocoa part at the end of the file
#include "gridlock.cpp"
#undef __APPLE__

static double now() { return platNow(); }

struct Window {
  Held held;
  Pacer pace;
  bool quit = false, ready = false, grabbed = false, busy = false, menus = true;
  int pw = 0, ph = 0;
  float scale = 1;
  double hidden = 0, touched = 0, looked = -1e9;

  void grab(bool on) { platGrab(grabbed = on); }
  void away() {
    held.none(game.in);
    front.press = false;
    grab(false);
    if (ready && game.mode == Game::PLAY) {
      game.mode = Game::PAUSE;
      front.openPause();
    }
  }
  void place() {
    int w, h;
    platSize(w, h);
    const double t = now();
    if (t - looked > 2) {  // the window may have gone to another screen
      looked = t;
      pace.screen(platHz());
      R.budget = (float)std::min(13.5, 1000 / pace.hz * (pace.hz > 90 ? 1.62 : .82));
    }
    if (w == pw && h == ph) return;
    pw = w;
    ph = h;
    scale = std::min(1.f, 1700.f / pw);
  }
  void show() {
    double t = now();
    const double due = t + pace.wait(t);
    if (due > t) {
      glFlush();
      if (t = now(); t < due) platSleep(due - t);
      t = now();
    }
    platSwap();
    pace.shown(t, now());
  }
  void picture() {
    if (busy || !ready) return;
    busy = true;
    const double t0 = now();
    const float dt = pace.step(t0);
    place();
    game.frame(dt, 0, pw, ph, scale * R.scale);
    pace.cost(std::max((float)(now() - t0) * 1000, R.gpuMs));
    show();
    busy = false;
  }
  void leave() {
    saves.quit();
    platClose();
    snd.stop();
    W.shut();
  }
  void loading(float k) {
    platPump();
    place();
    glBindFramebuffer(GL_FRAMEBUFFER, 0);
    front.loading(k, 0, pw, ph);
    platSwap();
    if (quit) {
      leave();
      exit(0);
    }
  }
  void run();
};
static Window window;

static void onKey(int k, bool down) {
  window.touched = now();
  if (window.ready) window.held.set(k, down, game.in);
}
static void onMouse(int button, bool down, float x, float y) {
  Window &w = window;
  w.touched = now();
  if (!w.ready) return;
  Input &in = game.in;
  if (!down) w.held.set(button ? SRC_RIGHT : SRC_LEFT, false, in);
  if (game.mode == Game::TITLE || game.mode == Game::PAUSE) {
    front.point(x, y);
    if (button) return;
    const bool on = x >= 0 && y >= 0 && x < 1 && y < 1;
    if (down)
      front.press = on;
    else {
      front.click = front.press && on;
      front.press = false;
    }
    return;
  }
  if (!down) return;
  if (!w.grabbed) {  // the first click only takes hold of the mouse
    if (!button && game.mode == Game::PLAY) w.grab(true);
  } else
    w.held.set(button ? SRC_RIGHT : SRC_LEFT, true, in);
}
static void onPoint(float x, float y) {
  window.touched = now();
  if (window.ready && (game.mode == Game::TITLE || game.mode == Game::PAUSE)) front.point(x, y);
}
static void onLook(float x, float y) {
  if (!window.ready) return;
  game.in.mx += x;
  game.in.my += y;
}
static void onWheel(float n) {
  window.touched = now();
  if (window.ready && (game.mode == Game::TITLE || game.mode == Game::PAUSE)) front.wheel += n;
}
static bool onClose() {  // the cross and ALT+F4; in the middle of the game the menu asks first
  Window &w = window;
  if (w.ready && (game.mode == Game::PLAY || game.mode == Game::REPLAY)) {
    if (game.mode == Game::REPLAY) game.endReplay();
    w.away();
    front.sel = (int)front.items().size() - 1;
    front.asked = true;
    return false;
  }
  return w.quit = true;
}

void Window::run() {
  PlatEvents e = {onKey, onMouse, onPoint, onLook, onWheel, [] { window.away(); }, [] { window.picture(); }, onClose};
  if (!platOpen(e)) exit(1);
  auto labels = [] {
    for (int i = 0; i < 26; i++) ink.label[i] = platKeyLabel((char)('A' + i));
  };
  labels();
  saves.open(platSaveFolder());
  game.init([this](float k) { loading(k); });
  game.warm(0, pw, ph, scale, [this](float k) { loading(.95f + .05f * k); });
  game.in = Input();
  held.none(game.in);
  ready = true;
  fprintf(stderr, "Ready.\n");
  picture();
  snd.start();
  while (!quit && !front.quit) {
    platPump();
    const bool m0 = menus;
    menus = game.mode == Game::TITLE || game.mode == Game::PAUSE;
    if (menus)
      grab(false);
    else if (m0) {
      front.press = false;
      if (platActive() && platInside()) grab(true);
    }
    if (menus != m0) labels();
    const bool here = platActive(), see = platVisible();
    ears.away = !here || (hidden > 0 && now() - hidden > 1);
    if (!here) away();
    R.dozing = !see || !here || (game.mode == Game::PAUSE && now() - touched > 15);
    if (see) {
      hidden = 0;
      if (R.dozing) platSleep(.04);
      picture();
    } else {
      if (hidden == 0) hidden = now();
      if (now() - hidden > 1) away();
      platSleep(.05);
    }
  }
  leave();
}

int main() {
  window.run();
  return 0;
}
END_OF_FILE

put src/app.rc <<'END_OF_FILE'
#include <windows.h>
1 ICON "src/icon.ico"
1 RT_MANIFEST "src/app.manifest"
1 VERSIONINFO
FILEVERSION 1,0,0,0
PRODUCTVERSION 1,0,0,0
BEGIN
  BLOCK "StringFileInfo"
  BEGIN
    BLOCK "040904B0"
    BEGIN
      VALUE "FileDescription", "Gridlock '02 (unofficial Windows build)"
      VALUE "ProductName", "Gridlock '02"
      VALUE "OriginalFilename", "Gridlock02.exe"
    END
  END
  BLOCK "VarFileInfo"
  BEGIN
    VALUE "Translation", 0x409, 1200
  END
END
END_OF_FILE

put src/app.manifest <<'END_OF_FILE'
<?xml version="1.0" encoding="UTF-8" standalone="yes"?>
<assembly xmlns="urn:schemas-microsoft-com:asm.v1" manifestVersion="1.0">
  <trustInfo xmlns="urn:schemas-microsoft-com:asm.v3"><security><requestedPrivileges>
    <requestedExecutionLevel level="asInvoker" uiAccess="false"/>
  </requestedPrivileges></security></trustInfo>
  <compatibility xmlns="urn:schemas-microsoft-com:compatibility.v1"><application>
    <supportedOS Id="{35138b9a-5d96-4fbd-8e2d-a2440225f93a}"/><!-- 7 -->
    <supportedOS Id="{4a2f28e3-53b9-4441-ba9c-d69d4a4a6e38}"/><!-- 8 -->
    <supportedOS Id="{1f676c76-80e1-4239-95bb-83d0f6d0da78}"/><!-- 8.1 -->
    <supportedOS Id="{8e0f7a12-bfb3-4fe8-b9a5-48fd50a15a9a}"/><!-- 10, 11 -->
  </application></compatibility>
  <application xmlns="urn:schemas-microsoft-com:asm.v3"><windowsSettings>
    <dpiAware xmlns="http://schemas.microsoft.com/SMI/2005/WindowsSettings">true</dpiAware>
  </windowsSettings></application>
</assembly>
END_OF_FILE

put tools/make_gl.py <<'END_OF_FILE'
#!/usr/bin/env python3
"""Lists the OpenGL functions the game calls and writes shim/gl.h and src/gl_list.inc from them."""
import re, sys
game = open(sys.argv[1], encoding="utf-8").read()
core = open("third_party/glcorearb.h", encoding="utf-8").read()
known = dict(re.findall(r"GLAPI [^;]*?APIENTRY (gl\w+) [^;]*?;()", core))
used = sorted({f for f in re.findall(r"\b(gl[A-Z]\w+)\s*\(", game) if f in known} | {"glGetString", "glGetIntegerv"})
with open("shim/gl.h", "w", newline="\n") as o:
    o.write("#pragma once\n// Written by tools/make_gl.py. Windows only hands out OpenGL functions at run time, so each one is a pointer here.\n")
    o.write("#include <cstdint>\n#ifndef APIENTRY\n#define APIENTRY __stdcall\n#endif\n#include \"glcorearb.h\"\n")
    o.write("#ifndef GL_TEXTURE_MAX_ANISOTROPY_EXT\n#define GL_TEXTURE_MAX_ANISOTROPY_EXT 0x84FE\n#endif\n")
    for f in used:
        o.write(f"extern PFN{f.upper()}PROC p_{f};\n#define {f} p_{f}\n")
    o.write("void APIENTRY platShaderSource(GLuint, GLsizei, const GLchar *const *, const GLint *);\n#undef glShaderSource\n#define glShaderSource platShaderSource\n")
    o.write("void APIENTRY platTexParameterf(GLenum, GLenum, GLfloat);\n#undef glTexParameterf\n#define glTexParameterf platTexParameterf\n")
with open("src/gl_list.inc", "w", newline="\n") as o:
    for f in used:
        o.write(f"GL({f}, PFN{f.upper()}PROC)\n")
print(len(used), "OpenGL functions")
END_OF_FILE

put tools/check_win7.py <<'END_OF_FILE'
#!/usr/bin/env python3
"""Fails when the program asks Windows for something that Windows 7 SP1 does not have.
win7_imports.txt is the reviewed list; look a new function up (minimum version on learn.microsoft.com) before adding it."""
import os, subprocess, sys
exe, here = sys.argv[1], os.path.dirname(os.path.abspath(__file__))
found, dll = set(), ""
for line in subprocess.check_output(["llvm-readobj", "--coff-imports", exe], text=True).splitlines():
    w = line.split()
    if line.strip().startswith("Name:"): dll = w[1].lower()
    if line.strip().startswith("Symbol:"): found.add(f"{dll} {w[1]}")
if "--write" in sys.argv:
    open(f"{here}/win7_imports.txt", "w", newline="\n").write("\n".join(sorted(found)) + "\n")
known = set(open(f"{here}/win7_imports.txt").read().splitlines())
if not found or found - known:
    sys.exit("Not known to exist on Windows 7:\n  " + "\n  ".join(sorted(found - known) or ["(no imports found)"]))
print(f"Windows 7 check: all {len(found)} imported functions are fine")
END_OF_FILE

put tools/win7_imports.txt <<'END_OF_FILE'
gdi32.dll ChoosePixelFormat
gdi32.dll GetStockObject
gdi32.dll SetPixelFormat
gdi32.dll SwapBuffers
kernel32.dll AcquireSRWLockExclusive
kernel32.dll AreFileApisANSI
kernel32.dll CloseHandle
kernel32.dll CreateDirectoryW
kernel32.dll CreateEventW
kernel32.dll CreateFileA
kernel32.dll DeleteCriticalSection
kernel32.dll EnterCriticalSection
kernel32.dll ExitProcess
kernel32.dll FlsAlloc
kernel32.dll FlsGetValue
kernel32.dll FlsSetValue
kernel32.dll FormatMessageA
kernel32.dll GetACP
kernel32.dll GetActiveProcessorCount
kernel32.dll GetCurrentThread
kernel32.dll GetCurrentThreadId
kernel32.dll GetEnvironmentVariableA
kernel32.dll GetEnvironmentVariableW
kernel32.dll GetFileInformationByHandle
kernel32.dll GetFileType
kernel32.dll GetLastError
kernel32.dll GetModuleHandleA
kernel32.dll GetModuleHandleW
kernel32.dll GetProcAddress
kernel32.dll GetShortPathNameW
kernel32.dll GetSystemTimeAsFileTime
kernel32.dll GetThreadId
kernel32.dll InitOnceExecuteOnce
kernel32.dll InitializeCriticalSection
kernel32.dll IsDBCSLeadByteEx
kernel32.dll LeaveCriticalSection
kernel32.dll LocalFree
kernel32.dll MoveFileExA
kernel32.dll MultiByteToWideChar
kernel32.dll QueryPerformanceCounter
kernel32.dll QueryPerformanceFrequency
kernel32.dll RaiseException
kernel32.dll ReleaseSRWLockExclusive
kernel32.dll RtlCaptureContext
kernel32.dll RtlLookupFunctionEntry
kernel32.dll RtlRestoreContext
kernel32.dll RtlUnwindEx
kernel32.dll RtlVirtualUnwind
kernel32.dll SetThreadExecutionState
kernel32.dll SetThreadPriority
kernel32.dll SetUnhandledExceptionFilter
kernel32.dll Sleep
kernel32.dll SleepConditionVariableSRW
kernel32.dll SwitchToThread
kernel32.dll TryAcquireSRWLockExclusive
kernel32.dll TryEnterCriticalSection
kernel32.dll VirtualAlloc
kernel32.dll VirtualFree
kernel32.dll VirtualProtect
kernel32.dll VirtualQuery
kernel32.dll WaitForSingleObject
kernel32.dll WaitForSingleObjectEx
kernel32.dll WakeAllConditionVariable
kernel32.dll WakeConditionVariable
kernel32.dll WideCharToMultiByte
msvcrt.dll _XcptFilter
msvcrt.dll ___lc_codepage_func
msvcrt.dll ___mb_cur_max_func
msvcrt.dll __getmainargs
msvcrt.dll __initenv
msvcrt.dll __iob_func
msvcrt.dll __set_app_type
msvcrt.dll __setusermatherr
msvcrt.dll _aligned_free
msvcrt.dll _aligned_malloc
msvcrt.dll _amsg_exit
msvcrt.dll _assert
msvcrt.dll _beginthreadex
msvcrt.dll _close
msvcrt.dll _commit
msvcrt.dll _commode
msvcrt.dll _errno
msvcrt.dll _exit
msvcrt.dll _fmode
msvcrt.dll _fpreset
msvcrt.dll _fstat64
msvcrt.dll _get_osfhandle
msvcrt.dll _getpid
msvcrt.dll _hypot
msvcrt.dll _initterm
msvcrt.dll _lock
msvcrt.dll _mkdir
msvcrt.dll _open
msvcrt.dll _open_osfhandle
msvcrt.dll _stat64
msvcrt.dll _strtoi64
msvcrt.dll _strtoui64
msvcrt.dll _sys_nerr
msvcrt.dll _time64
msvcrt.dll _unlink
msvcrt.dll _unlock
msvcrt.dll _vscprintf
msvcrt.dll _vsnprintf
msvcrt.dll _wcstoi64
msvcrt.dll _wcstoui64
msvcrt.dll _wfreopen
msvcrt.dll _write
msvcrt.dll abort
msvcrt.dll atexit
msvcrt.dll atoi
msvcrt.dll calloc
msvcrt.dll exit
msvcrt.dll fclose
msvcrt.dll fflush
msvcrt.dll fopen
msvcrt.dll fprintf
msvcrt.dll fputc
msvcrt.dll fputwc
msvcrt.dll fread
msvcrt.dll free
msvcrt.dll fwprintf
msvcrt.dll getenv
msvcrt.dll isalpha
msvcrt.dll isspace
msvcrt.dll isupper
msvcrt.dll localeconv
msvcrt.dll malloc
msvcrt.dll memchr
msvcrt.dll memcmp
msvcrt.dll memcpy
msvcrt.dll memmove
msvcrt.dll memset
msvcrt.dll realloc
msvcrt.dll setvbuf
msvcrt.dll strchr
msvcrt.dll strcmp
msvcrt.dll strerror
msvcrt.dll strlen
msvcrt.dll strncmp
msvcrt.dll strpbrk
msvcrt.dll strrchr
msvcrt.dll strstr
msvcrt.dll strtol
msvcrt.dll strtoul
msvcrt.dll tan
msvcrt.dll tanh
msvcrt.dll tolower
msvcrt.dll toupper
msvcrt.dll vfprintf
msvcrt.dll wcslen
msvcrt.dll wcstol
msvcrt.dll wcstoul
opengl32.dll wglCreateContext
opengl32.dll wglDeleteContext
opengl32.dll wglGetProcAddress
opengl32.dll wglMakeCurrent
shell32.dll SHGetFolderPathW
user32.dll AdjustWindowRect
user32.dll CharNextA
user32.dll ClientToScreen
user32.dll ClipCursor
user32.dll CreateWindowExW
user32.dll DefWindowProcW
user32.dll DispatchMessageW
user32.dll EnumDisplaySettingsW
user32.dll GetClientRect
user32.dll GetCursorPos
user32.dll GetDC
user32.dll GetForegroundWindow
user32.dll GetKeyState
user32.dll GetMonitorInfoW
user32.dll GetRawInputData
user32.dll GetSystemMetrics
user32.dll GetWindowLongPtrW
user32.dll GetWindowPlacement
user32.dll IsIconic
user32.dll IsWindowVisible
user32.dll KillTimer
user32.dll LoadCursorW
user32.dll LoadIconW
user32.dll MapVirtualKeyW
user32.dll MessageBoxW
user32.dll MonitorFromWindow
user32.dll PeekMessageW
user32.dll PtInRect
user32.dll RegisterClassExW
user32.dll RegisterRawInputDevices
user32.dll ReleaseCapture
user32.dll ScreenToClient
user32.dll SetCapture
user32.dll SetCursor
user32.dll SetCursorPos
user32.dll SetForegroundWindow
user32.dll SetTimer
user32.dll SetWindowLongPtrW
user32.dll SetWindowPlacement
user32.dll SetWindowPos
user32.dll ShowCursor
user32.dll ShowWindow
user32.dll SystemParametersInfoW
user32.dll WindowFromPoint
winmm.dll timeBeginPeriod
winmm.dll timeEndPeriod
winmm.dll waveOutClose
winmm.dll waveOutOpen
winmm.dll waveOutPrepareHeader
winmm.dll waveOutReset
winmm.dll waveOutUnprepareHeader
winmm.dll waveOutWrite
END_OF_FILE

put tools/make_icon.cpp <<'END_OF_FILE'
// Paints src/icon.ico: the same cab-yellow plate that the game puts in the Dock of a Mac.
#include <cstdio>
#include <functional>
#include <vector>
#include "apple2d.h"
static void hex(CGContextRef g, unsigned c) { CGContextSetRGBFillColor(g, (c >> 16) / 255., (c >> 8 & 255) / 255., (c & 255) / 255., 1); 
  CGContextSetRGBStrokeColor(g, (c >> 16) / 255., (c >> 8 & 255) / 255., (c & 255) / 255., 1); }
static void text(CGContextRef g, const char *s, const char *font, double size, double x, double y, unsigned c, double maxW, unsigned oc = 0, double line = 0, double rot = 0) {
  CFStringRef n = CFStringCreateWithCString(nullptr, font, 0), t = CFStringCreateWithCString(nullptr, s, 0);
  for (int pass = 0; pass < 2; pass++) {
    CTFontRef f = CTFontCreateWithName(n, size, nullptr);
    const void *k[] = {kCTFontAttributeName}, *v[] = {f};
    CTLineRef l = CTLineCreateWithAttributedString(CFAttributedStringCreate(nullptr, t, CFDictionaryCreate(nullptr, k, v, 1, nullptr, nullptr)));
    const double w = CTLineGetTypographicBounds(l, nullptr, nullptr, nullptr);
    if (!pass && w > maxW) { size *= maxW / w; continue; }
    CGContextSaveGState(g);
    CGContextTranslateCTM(g, x, y);
    CGContextRotateCTM(g, rot);
    CGContextSetTextPosition(g, -w / 2, -CTFontGetCapHeight(f) / 2);
    if (line > 0) { hex(g, oc); CGContextSetLineWidth(g, line); CGContextSetTextDrawingMode(g, kCGTextFillStroke); CTLineDraw(l, g); CGContextSetTextDrawingMode(g, kCGTextFill); }
    hex(g, c);
    CTLineDraw(l, g);
    CGContextRestoreGState(g);
    break;
  }
}
static std::vector<uint8_t> paint(int S) {
  std::vector<uint8_t> px(S * S * 4, 0);
  CGContextRef g = CGBitmapContextCreate(px.data(), S, S, 8, S * 4, CGColorSpaceCreateDeviceRGB(), kCGImageAlphaPremultipliedLast);
  const double k = S / 424.;
  CGContextScaleCTM(g, k, k);
  CGContextTranslateCTM(g, -44, -44);
  hex(g, 0xfbb51c);
  CGContextFillRect(g, CGRectMake(50, 50, 412, 412));
  for (int i = 0; i < 18; i++)
    for (int j = 0; j < 2; j++) hex(g, (i + j) % 2 ? 0xf7f0de : 0x14131a), CGContextFillRect(g, CGRectMake(50 + i * 23., 92 + j * 23., 23.5, 23.5));
  text(g, "GRID", "Impact", 178, 256, 372, 0x14131a, 344);
  text(g, "LOCK", "Impact", 178, 256, 214, 0x14131a, 344);
  hex(g, 0xe5361f);
  CGContextFillEllipseInRect(g, CGRectMake(386 - 84, 122 - 76, 168, 152));
  text(g, "'02", "MarkerFelt-Wide", 134, 382, 124, 0xffffff, 136, 0x14131a, 13, .12);
  CGContextRelease(g);
  return px;
}
int main(int, char **a) {
  FILE *f = fopen(a[1], "wb");
  const int size[] = {16, 24, 32, 48, 64, 128, 256}, n = 7;
  auto u = [&](unsigned v, int b) { for (int i = 0; i < b; i++) fputc(v >> 8 * i & 255, f); };
  u(0, 2), u(1, 2), u(n, 2);
  unsigned at = 6 + 16 * n;
  for (int s : size) {
    const unsigned bytes = 40 + s * s * 4 + (s + 31) / 32 * 4 * s;
    u(s & 255, 1), u(s & 255, 1), u(0, 2), u(1, 2), u(32, 2), u(bytes, 4), u(at, 4);
    at += bytes;
  }
  for (int s : size) {
    auto p = paint(s);
    u(40, 4), u(s, 4), u(s * 2, 4), u(1, 2), u(32, 2), u(0, 4), u(s * s * 4, 4), u(0, 16);
    for (int y = s - 1; y >= 0; y--)
      for (int x = 0; x < s; x++) { const uint8_t *q = &p[(y * s + x) * 4]; const int A = q[3]; for (int c : {2, 1, 0}) fputc(A ? q[c] * 255 / A : 0, f); fputc(A, f); }
    u(0, (s + 31) / 32 * 4 * s);
  }
  fclose(f);
}
END_OF_FILE

# ---------------------------------------------------------------- 3. patches
say "3/6 Patching a copy of the game"
python3 - <<'END_OF_PATCH'
import hashlib, os, re, sys
strict = os.environ.get("STRICT") == "1"
bad = 0
def warn(m):
    global bad
    bad += 1
    print("::warning::" + m)
s = open("build/original.cpp", encoding="utf-8", newline="").read().replace("\r\n", "\n")

# Everything from here on is the Mac's own window; src/game_main.cpp does that work on Windows.
at = s.find("#ifndef GAME_TEST")
if at < 0:
    sys.exit("::error::There is no '#ifndef GAME_TEST' any more, which marked where the Cocoa part begins. Find that place and adapt this script.")
game, cocoa = s[:at], s[at:]
if hashlib.sha256(cocoa.encode()).hexdigest() != "2841a52e272a4a73f49ad3cf96ecadf98e782b8f3505f550bf0b27f2a563f2f3":
    warn("The Mac window and main loop at the end of gridlock.cpp changed. They are not compiled on Windows: "
         "look at the change and repeat what matters in src/game_main.cpp or src/platform.cpp inside cpp2exe.sh.")

# Apple headers there is no stand-in for
for h in re.findall(r"^\s*#\s*(?:include|import)\s*<([^>]+)>", game, re.M):
    apple = "/" in h and h.split("/")[0] not in ("sys",) or h in ("dlfcn.h", "pwd.h") or h.startswith("sys/mman")
    if apple and not os.path.exists("shim/" + h):
        sys.exit(f"::error::The game now includes <{h}>, which Windows does not have. Add a stand-in as 'put shim/{h}' to cpp2exe.sh.")

def sub(what, pattern, new):
    global game
    game, n = re.subn(pattern, new, game)
    print(f"  {what}: {n}")
    if not n: warn(f"Nothing left to patch for: {what}. Probably harmless; check how the game does it now.")
sub("name of the full screen key", r'"CMD F"', '"F11"')
sub("'on this Mac'", r"on this Mac\.", "on this PC.")
sub("rename() that replaces a file", r"(?<![\w.>:])(?:std::)?rename\(", "platRename(")   # on Windows rename() fails when the file exists
sub("exit(1) tells the player why", r"(?<![\w.>:])exit\(1\);", "platFail();")
open("build/gridlock.cpp", "w", encoding="utf-8", newline="\n").write(game + cocoa)
if bad and strict: sys.exit("::error::STRICT=1 and there were warnings")
END_OF_PATCH

# ---------------------------------------------------------------- 4. OpenGL loader and icon
say "4/6 OpenGL loader and icon"
python3 tools/make_gl.py build/gridlock.cpp
HOSTCXX="${HOSTCXX:-$(command -v c++ || command -v g++ || true)}"
if [ -n "$HOSTCXX" ] && "$HOSTCXX" -std=c++17 -O1 -w -Ishim -Ithird_party src/apple2d.cpp tools/make_icon.cpp -o build/make_icon && build/make_icon src/icon.ico; then
  echo "icon painted"
else
  echo "::warning::The icon could not be painted; the exe gets none."
  sed -i '/ICON/d' src/app.rc
fi

# ---------------------------------------------------------------- 5. compile
say "5/6 Compiling (one to a few minutes)"
CXX=x86_64-w64-mingw32-clang++
FLAGS="-std=c++17 $OPT -msse2 -mfpmath=sse -D_WIN32_WINNT=0x0601 -DWINVER=0x0601 -D_USE_MATH_DEFINES -Isrc -Ishim -Ithird_party -Ibuild -Wno-deprecated-declarations"
$CXX $FLAGS -c src/apple2d.cpp -o build/apple2d.o
$CXX $FLAGS -c src/platform.cpp -o build/platform.o
x86_64-w64-mingw32-windres src/app.rc build/app.o
$CXX $FLAGS -c src/game_main.cpp -o build/game_main.o || die "The game does not compile for Windows any more. An unknown CG..., CT... or Audio... name \
belongs in shim/ and src/apple2d.cpp; an error in game_main.cpp means that the game's own main loop changed (see its Cocoa part)."

# ---------------------------------------------------------------- 6. link and check
say "6/6 Linking"
$CXX -static -mwindows -s -Wl,--stack,16777216 build/*.o -o build/Gridlock02.exe -lopengl32 -lgdi32 -lwinmm -lshell32 -lole32
if ! python3 tools/check_win7.py build/Gridlock02.exe; then
  echo "::warning::The exe asks for a Windows function that is not on the reviewed Windows 7 list (above). It may need a newer Windows."
  [ "$STRICT" != 1 ] || exit 1
fi
mkdir -p "$(dirname "$OUT")"
cp build/Gridlock02.exe "$OUT"
say "Done"
ls -l "$OUT"
sha256sum "$OUT"
