#pragma once
#include "plutovg.h"
#include <GLES3/gl3.h>
#include <aaudio/AAudio.h>
#include <android/log.h>
#include <cstring>
#include <jni.h>
#include <vector>
#define LOG(...) __android_log_print(ANDROID_LOG_INFO, "GridLock", __VA_ARGS__)

// PlutoVG uses premultiplied ARGB. Swap red and blue at paint time for GL_RGBA.
struct Canvas {
  plutovg_surface_t *surface;
  plutovg_canvas_t *ctx;
  unsigned char *mask;
  int w, h;
  operator plutovg_canvas_t *() const { return ctx; }
};
using CGContextRef = Canvas *;
using CGColorSpaceRef = bool;
static bool CGColorSpaceCreateDeviceGray() { return true; }
static bool CGColorSpaceCreateDeviceRGB() { return false; }
static void CGColorSpaceRelease(bool) {}
enum { kCGImageAlphaNone, kCGImageAlphaPremultipliedLast };
static Canvas *CGBitmapContextCreate(unsigned char *p, int w, int h, int,
                                     int stride, bool gray, int) {
  auto s = gray ? plutovg_surface_create(w, h)
                : plutovg_surface_create_for_data(p, w, h, stride);
  auto c = plutovg_canvas_create(s);
  plutovg_canvas_translate(c, 0, h);
  plutovg_canvas_scale(c, 1, -1);
  return new Canvas{s, c, gray ? p : nullptr, w, h};
}
static void CGContextRelease(Canvas *g) {
  if (g->mask) {
    auto p = plutovg_surface_get_data(g->surface);
    for (int i = 0; i < g->w * g->h; i++)
      g->mask[i] = p[4 * i + 3];
  }
  plutovg_canvas_destroy(g->ctx);
  plutovg_surface_destroy(g->surface);
  delete g;
}
#define CGContextSaveGState(g) plutovg_canvas_save((g)->ctx)
#define CGContextRestoreGState(g) plutovg_canvas_restore((g)->ctx)
#define CGContextTranslateCTM(g, x, y) plutovg_canvas_translate((g)->ctx, x, y)
#define CGContextScaleCTM(g, x, y) plutovg_canvas_scale((g)->ctx, x, y)
#define CGContextRotateCTM(g, a) plutovg_canvas_rotate((g)->ctx, a)
#define CGContextSetLineWidth(g, a) plutovg_canvas_set_line_width((g)->ctx, a)
#define CGContextSetLineCap(g, a) plutovg_canvas_set_line_cap((g)->ctx, a)
#define kCGLineCapRound PLUTOVG_LINE_CAP_ROUND
#define CGContextSetBlendMode(g, a) plutovg_canvas_set_operator((g)->ctx, a)
#define kCGBlendModeClear PLUTOVG_OPERATOR_CLEAR
#define CGContextMoveToPoint(g, x, y) plutovg_canvas_move_to((g)->ctx, x, y)
#define CGContextAddLineToPoint(g, x, y) plutovg_canvas_line_to((g)->ctx, x, y)
#define CGContextAddQuadCurveToPoint(g, x, y, u, v)                            \
  plutovg_canvas_quad_to((g)->ctx, x, y, u, v)
#define CGContextClosePath(g) plutovg_canvas_close_path((g)->ctx)
#define CGContextStrokePath(g) plutovg_canvas_stroke((g)->ctx)
#define CGContextFillPath(g) plutovg_canvas_fill((g)->ctx)
static void CGContextSetRGBFillColor(Canvas *g, float r, float green, float b,
                                     float a) {
  plutovg_canvas_set_rgba(g->ctx, b, green, r, a);
}
#define CGContextSetRGBStrokeColor CGContextSetRGBFillColor
static void CGContextSetGrayFillColor(Canvas *g, float v, float a) {
  plutovg_canvas_set_operator(g->ctx, v ? PLUTOVG_OPERATOR_SRC_OVER
                                        : PLUTOVG_OPERATOR_CLEAR);
  plutovg_canvas_set_rgba(g->ctx, 1, 1, 1, a);
}
struct CGPoint {
  double x, y;
};
struct CGSize {
  double width, height;
};
struct CGRect {
  CGPoint origin;
  CGSize size;
};
static CGRect CGRectMake(double x, double y, double w, double h) {
  return {{x, y}, {w, h}};
}
static void CGContextFillRect(Canvas *g, CGRect r) {
  plutovg_canvas_fill_rect(g->ctx, r.origin.x, r.origin.y, r.size.width,
                           r.size.height);
}
static void CGContextStrokeRect(Canvas *g, CGRect r) {
  plutovg_canvas_stroke_rect(g->ctx, r.origin.x, r.origin.y, r.size.width,
                             r.size.height);
}
static void CGContextClipToRect(Canvas *g, CGRect r) {
  plutovg_canvas_clip_rect(g->ctx, r.origin.x, r.origin.y, r.size.width,
                           r.size.height);
}
static void CGContextClearRect(Canvas *g, CGRect r) {
  CGContextSaveGState(g);
  CGContextSetBlendMode(g, kCGBlendModeClear);
  CGContextFillRect(g, r);
  CGContextRestoreGState(g);
}
static void ellipsePath(Canvas *g, CGRect r) {
  double x = r.size.width / 2, y = r.size.height / 2;
  plutovg_canvas_ellipse(g->ctx, r.origin.x + x, r.origin.y + y, x, y);
}
static void CGContextFillEllipseInRect(Canvas *g, CGRect r) {
  ellipsePath(g, r);
  CGContextFillPath(g);
}
static void CGContextStrokeEllipseInRect(Canvas *g, CGRect r) {
  ellipsePath(g, r);
  CGContextStrokePath(g);
}

// Each worker needs its own mutable glyph cache.
static std::vector<unsigned char> fontBytes;
struct FontCache {
  plutovg_font_face_t *face = plutovg_font_face_load_from_data(
      fontBytes.data(), fontBytes.size(), 0, nullptr, nullptr);
  ~FontCache() { plutovg_font_face_destroy(face); }
};
static plutovg_font_face_t *mobileFace() {
  thread_local FontCache cache;
  return cache.face;
}
using CFStringRef = const char *;
#define CFStringCreateWithCString(a, b, c) (b)
static void CFRelease(const char *) {}
struct MobileFont {
  float size;
};
using CTFontRef = MobileFont *;
static CTFontRef CTFontCreateWithName(const char *, double size, void *) {
  return new MobileFont{float(size)};
}
static void CFRelease(CTFontRef f) { delete f; }
static float capAt(float size) {
  plutovg_rect_t r;
  plutovg_font_face_get_glyph_metrics(mobileFace(), size, 'H', nullptr, nullptr,
                                      &r);
  return r.h;
}
static double CTFontGetCapHeight(CTFontRef f) { return capAt(f->size); }
using UniChar = unsigned short;
struct CGGlyph {
  char s[2];
  plutovg_rect_t b;
  float adv;
};
constexpr int kCTFontOrientationHorizontal = 0;
static void CTFontGetGlyphsForCharacters(CTFontRef f, UniChar *u, CGGlyph *q,
                                         int) {
  q->s[0] = char(*u);
  q->s[1] = 0;
  plutovg_font_face_get_glyph_metrics(mobileFace(), f->size, *u, &q->adv,
                                      nullptr, &q->b);
}
static void CTFontGetBoundingRectsForGlyphs(CTFontRef, int, CGGlyph *q,
                                            CGRect *b, int) {
  auto t = q->b;
  *b = CGRectMake(t.x, -t.y - t.h, t.w, t.h);
}
static void CTFontGetAdvancesForGlyphs(CTFontRef, int, CGGlyph *q, CGSize *a,
                                       int) {
  a->width = q->adv;
}
static void CTFontDrawGlyphs(CTFontRef f, const CGGlyph *q, const CGPoint *p,
                             int, Canvas *g) {
  CGContextSaveGState(g);
  CGContextScaleCTM(g, 1, -1);
  plutovg_canvas_set_font(g->ctx, mobileFace(), f->size);
  plutovg_canvas_fill_text(g->ctx, q->s, 1, PLUTOVG_TEXT_ENCODING_UTF8, p->x,
                           -p->y);
  CGContextRestoreGState(g);
}
