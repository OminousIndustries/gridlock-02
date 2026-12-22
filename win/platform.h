// What gridlock.cpp needs from Windows, without letting <windows.h> and its macros anywhere near it.
// The first half stands in for the few parts of Core Graphics and Core Text the game paints its signs with;
// the second half is the window, the keyboard and mouse, the sound output and the clock.
#pragma once
#include <cstddef>
#include <cstdint>

// ---- OpenGL ------------------------------------------------------------------
#ifndef APIENTRY
#define APIENTRY __stdcall  // keeps glcorearb.h from including <windows.h>
#endif
#include <GL/glcorearb.h>
#ifndef GL_TEXTURE_MAX_ANISOTROPY_EXT
#define GL_TEXTURE_MAX_ANISOTROPY_EXT 0x84FE
#endif
#include "gl_funcs.h"
#define X(name, type) extern type name;
PLAT_GL(X)
#undef X

// ---- Core Graphics / Core Text, as much of them as the game uses ---------------
typedef double CGFloat;
struct CGPoint {
  CGFloat x, y;
};
struct CGSize {
  CGFloat width, height;
};
struct CGRect {
  CGPoint origin;
  CGSize size;
};
struct CGAffineTransform {
  CGFloat a, b, c, d, tx, ty;
};
static const CGAffineTransform CGAffineTransformIdentity = {1, 0, 0, 1, 0, 0};
static inline CGRect CGRectMake(CGFloat x, CGFloat y, CGFloat w, CGFloat h) { return {{x, y}, {w, h}}; }

struct CFObject {
  virtual ~CFObject() {}
};
struct CGCanvas;  // a bitmap context
struct CFText;
struct CTFace;
struct CFDict;
struct CFRun;
struct CTRun;
typedef const CFObject *CFTypeRef;
typedef const CFText *CFStringRef;
typedef const CTFace *CTFontRef;
typedef const CFDict *CFDictionaryRef;
typedef const CFRun *CFAttributedStringRef;
typedef const CTRun *CTLineRef;
typedef CGCanvas *CGContextRef;
typedef const void *CGColorSpaceRef;
typedef uint16_t UniChar, CGGlyph;

enum { kCFStringEncodingUTF8 = 1 };
enum { kCGImageAlphaNone = 0, kCGImageAlphaPremultipliedLast = 1 };
enum CGLineCap { kCGLineCapButt, kCGLineCapRound };
enum CGLineJoin { kCGLineJoinMiter, kCGLineJoinRound };
enum CGTextDrawingMode { kCGTextFill, kCGTextStroke, kCGTextFillStroke };
enum CGBlendMode { kCGBlendModeNormal, kCGBlendModeClear };
enum { kCTFontOrientationHorizontal = 1 };
extern const void *const kCTFontAttributeName, *const kCTForegroundColorFromContextAttributeName, *const kCFBooleanTrue;
extern const int kCFTypeDictionaryKeyCallBacks, kCFTypeDictionaryValueCallBacks;

void CFRelease(const void *);
CFStringRef CFStringCreateWithCString(const void *, const char *, int);
CFDictionaryRef CFDictionaryCreate(const void *, const void **keys, const void **values, long n, const int *, const int *);
CFAttributedStringRef CFAttributedStringCreate(const void *, CFStringRef, CFDictionaryRef);
CTFontRef CTFontCreateWithName(CFStringRef, CGFloat size, const void *);
CTLineRef CTLineCreateWithAttributedString(CFAttributedStringRef);
double CTLineGetTypographicBounds(CTLineRef, CGFloat *, CGFloat *, CGFloat *);
void CTLineDraw(CTLineRef, CGContextRef);
CGFloat CTFontGetCapHeight(CTFontRef);
bool CTFontGetGlyphsForCharacters(CTFontRef, const UniChar *, CGGlyph *, long n);
CGRect CTFontGetBoundingRectsForGlyphs(CTFontRef, int, const CGGlyph *, CGRect *, long n);
double CTFontGetAdvancesForGlyphs(CTFontRef, int, const CGGlyph *, CGSize *, long n);
void CTFontDrawGlyphs(CTFontRef, const CGGlyph *, const CGPoint *, size_t n, CGContextRef);

CGColorSpaceRef CGColorSpaceCreateDeviceRGB();
CGColorSpaceRef CGColorSpaceCreateDeviceGray();
void CGColorSpaceRelease(CGColorSpaceRef);
// Colour pictures come out in the byte order B G R A. Grey ones are written to the caller's memory when the context is released.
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
void CGContextFillRect(CGContextRef, CGRect);
void CGContextClearRect(CGContextRef, CGRect);
void CGContextStrokeRect(CGContextRef, CGRect);
void CGContextFillEllipseInRect(CGContextRef, CGRect);
void CGContextStrokeEllipseInRect(CGContextRef, CGRect);
void CGContextMoveToPoint(CGContextRef, CGFloat, CGFloat);
void CGContextAddLineToPoint(CGContextRef, CGFloat, CGFloat);
void CGContextAddQuadCurveToPoint(CGContextRef, CGFloat cx, CGFloat cy, CGFloat x, CGFloat y);
void CGContextClosePath(CGContextRef);
void CGContextFillPath(CGContextRef);
void CGContextStrokePath(CGContextRef);
void CGContextSetTextMatrix(CGContextRef, CGAffineTransform);
void CGContextSetTextPosition(CGContextRef, CGFloat, CGFloat);
void CGContextSetTextDrawingMode(CGContextRef, CGTextDrawingMode);

// ---- the machine ---------------------------------------------------------------
namespace plat {

enum class Do {
  KEY,     // code: a Mac key code, which is what the game's key table speaks; down, again (auto-repeat)
  MODS,    // down: shift, again: control
  BUTTON,  // code: 0 left, 1 right; down; x, y
  POINT,   // x, y: the pointer, in pixels from the top left of the picture
  TURN,    // x, y: raw mouse travel while the pointer is held
  WHEEL,   // y: notches, up is positive
  CLOSE,   // down: asked for on the keyboard; again: Windows is shutting down
  AWAY,    // another program has the keyboard now
  PLACE,   // the picture may have another size, or be on another screen
  TICK     // time for a picture, while Windows itself is busy moving or resizing the window
};
struct Event {
  Do what;
  int code = 0;
  bool down = false, again = false;
  float x = 0, y = 0;
};

void open(const char *title, void (*fn)(const Event &));  // window and OpenGL 4.1 context; ends the program with a message when it cannot
void show();
void hide();
void pump();
void swap();
void size(int &w, int &h);
float dots();  // pixels per point of the screen the window is on
double hertz();
bool active();
bool seen();
bool full();
void toggleFull();
void grab(bool on);           // hold the pointer still and hide it
bool pointer(int &x, int &y);  // where it is; false when outside the picture
void labels(char *out);  // what is printed on the keys that are A to Z on an American keyboard

double now();
void nap(double seconds);

void logTo(const char *file);  // stderr of a program without a console
const char *home();            // folder for saved games, with forward slashes, or ""
bool replaceFile(const char *from, const char *to);
void *pages(size_t bytes);  // zeroed memory straight from the system
void dropPages(void *);

typedef void (*Render)(void *self, float *L, float *R, int n);
void *soundStart(Render fn, void *self, int rate);  // null when there is no way to make sound at all
void soundStop(void *);
}  // namespace plat
