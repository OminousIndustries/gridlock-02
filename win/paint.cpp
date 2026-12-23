// The Core Graphics and Core Text calls of gridlock.cpp, drawn with GDI+. Every canvas may live on its own thread.
#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>
#include <objidl.h>
#include <algorithm>
#include <gdiplus.h>
#include <cmath>
#include <map>
#include <memory>
#include <mutex>
#include <string>
#include <vector>
#include "platform.h"

namespace gp = Gdiplus;

static void gdiplus() {
  static const bool up = [] {
    ULONG_PTR token;
    gp::GdiplusStartupInput in;
    return gp::GdiplusStartup(&token, &in, nullptr) == gp::Ok;
  }();
  (void)up;
}

// ---- typefaces -----------------------------------------------------------------
// The lettering was laid out for the fonts of a Mac. Each gets the nearest one Windows or Office brings, first match wins. cap: height of the capitals of the
// original in ems, which the stand-in is scaled to (0: leave it); wide: extra stretch sideways.
struct Stand {
  const wchar_t *name;
  int weight;
  float wide;
};
struct Match {
  const char *mac;
  float cap;
  std::vector<Stand> by;
};
static const std::vector<Match> &matches() {
  static const std::vector<Match> m = {
      {"HelveticaNeue-CondensedBlack", .714f, {{L"Arial Black", 900, .70f}, {L"Arial Narrow", 700, 1}, {L"Arial", 700, .80f}}},
      {"HelveticaNeue-CondensedBold", .714f, {{L"Arial Narrow", 700, 1}, {L"Arial", 700, .80f}}},
      {"Helvetica-Bold", .72f, {{L"Arial", 700, 1}}},
      {"MarkerFelt-Wide", 0, {{L"Comic Sans MS", 700, .85f}, {L"Segoe Print", 700, .8f}}},
      {"Impact", .79f, {{L"Impact", 400, 1}, {L"Arial Black", 900, .7f}}},
      {"Futura-CondensedExtraBold", .74f, {{L"Tw Cen MT Condensed Extra Bold", 400, 1}, {L"Impact", 400, 1}, {L"Arial Black", 900, .65f}}},
      {"Copperplate-Bold", 0, {{L"Copperplate Gothic Bold", 400, 1}, {L"Georgia", 700, 1}}},
      {"BrushScriptMT", 0, {{L"Brush Script MT", 400, 1}, {L"Segoe Script", 700, .8f}}},
      {"Rockwell-Bold", 0, {{L"Rockwell", 700, 1}, {L"Georgia", 700, 1}}},
      {"Chalkduster", 0, {{L"Segoe Print", 700, .95f}, {L"Comic Sans MS", 700, 1}}},
      {"Menlo-Bold", .729f, {{L"Consolas", 700, .96f}, {L"Courier New", 700, 1}}},
      {"DINCondensed-Bold", .712f, {{L"Bahnschrift Condensed", 700, 1}, {L"Arial Narrow", 700, .9f}, {L"Arial", 700, .72f}}},
  };
  return m;
}

struct Outline {  // of one letter, in ems, y up
  std::vector<gp::PointF> p;
  std::vector<BYTE> t;
  float adv = 0, x = 0, y = 0, w = 0, h = 0;
};
struct Face {
  static const int EM = 2048, FIRST = 32, LAST = 255;
  Outline g[LAST + 1];
  std::map<int, float> kern;
  float cap = .7f;
  const Outline &of(int c) const { return g[c >= FIRST && c <= LAST ? c : '?']; }

  static void trace(HDC dc, int c, Outline &o) {
    const MAT2 one = {{0, 1}, {0, 0}, {0, 0}, {0, 1}};
    GLYPHMETRICS gm = {};
    const DWORD n = GetGlyphOutlineW(dc, c, GGO_BEZIER | GGO_UNHINTED, &gm, 0, nullptr, &one);
    if (n == GDI_ERROR) return;
    const float k = 1.f / EM;
    o.adv = gm.gmCellIncX * k;
    if (!n) return;
    std::vector<BYTE> b(n);
    if (GetGlyphOutlineW(dc, c, GGO_BEZIER | GGO_UNHINTED, &gm, n, b.data(), &one) == GDI_ERROR) return;
    o.x = gm.gmptGlyphOrigin.x * k;
    o.w = gm.gmBlackBoxX * k;
    o.h = gm.gmBlackBoxY * k;
    o.y = gm.gmptGlyphOrigin.y * k - o.h;
    auto at = [&](const POINTFX &q) { return gp::PointF((q.x.value + q.x.fract / 65536.f) * k, (q.y.value + q.y.fract / 65536.f) * k); };
    for (DWORD i = 0; i + sizeof(TTPOLYGONHEADER) <= n;) {
      const TTPOLYGONHEADER *ring = (const TTPOLYGONHEADER *)&b[i];
      o.p.push_back(at(ring->pfxStart));
      o.t.push_back(gp::PathPointTypeStart);
      for (DWORD j = i + sizeof *ring; j < i + ring->cb;) {
        const TTPOLYCURVE *q = (const TTPOLYCURVE *)&b[j];
        for (int m = 0; m < q->cpfx; m++) {
          o.p.push_back(at(q->apfx[m]));
          o.t.push_back(q->wType == TT_PRIM_LINE ? gp::PathPointTypeLine : gp::PathPointTypeBezier);
        }
        j += offsetof(TTPOLYCURVE, apfx) + q->cpfx * sizeof(POINTFX);
      }
      o.t.back() |= gp::PathPointTypeCloseSubpath;
      i += ring->cb;
    }
  }
  bool load(const Stand &s, float want) {
    HDC dc = CreateCompatibleDC(nullptr);
    HFONT f = CreateFontW(-EM, 0, 0, 0, s.weight, 0, 0, 0, DEFAULT_CHARSET, OUT_TT_PRECIS, CLIP_DEFAULT_PRECIS, ANTIALIASED_QUALITY, 0, s.name);
    HGDIOBJ old = SelectObject(dc, f);
    wchar_t got[LF_FACESIZE] = {};
    GetTextFaceW(dc, LF_FACESIZE, got);
    const bool ok = !_wcsicmp(got, s.name);
    if (ok) {
      for (int c = FIRST; c <= LAST; c++) trace(dc, c, g[c]);
      cap = g['H'].y + g['H'].h;
      const float ky = want > 0 && cap > .1f ? want / cap : 1, kx = ky * s.wide;
      cap *= ky;
      for (Outline &o : g) {
        for (auto &p : o.p) p.X *= kx, p.Y *= ky;
        o.adv *= kx, o.x *= kx, o.w *= kx, o.y *= ky, o.h *= ky;
      }
      if (const DWORD n = GetKerningPairsW(dc, 0, nullptr)) {
        std::vector<KERNINGPAIR> k(n);
        GetKerningPairsW(dc, n, k.data());
        for (auto &q : k)
          if (q.wFirst <= LAST && q.wSecond <= LAST) kern[q.wFirst << 8 | q.wSecond] = q.iKernAmount * kx / EM;
      }
    }
    SelectObject(dc, old);
    DeleteObject(f);
    DeleteDC(dc);
    return ok;
  }
};
static const Face *faceOf(const std::string &mac) {
  static std::mutex m;
  static std::map<std::string, std::unique_ptr<Face>> all;
  std::lock_guard<std::mutex> l(m);
  auto &f = all[mac];
  if (f) return f.get();
  for (auto &q : matches())
    if (mac == q.mac)
      for (auto &s : q.by) {
        f.reset(new Face);
        if (f->load(s, q.cap)) return f.get();
      }
  f.reset(new Face);
  f->load({L"Arial", 700, 1}, 0);
  return f.get();
}

// ---- the small objects around text -----------------------------------------------
struct CFText : CFObject {
  std::string s;
};
struct CTFace : CFObject {
  const Face *f;
  double size;
};
struct CFDict : CFObject {
  const CTFace *font = nullptr;
};
struct CFRun : CFObject {
  std::string s;
  const Face *f;
  double size;
};
struct CTRun : CFRun {
  std::vector<double> x;  // where each letter stands
  double w = 0;
};
static const char tokens[3] = {};
const void *const kCTFontAttributeName = tokens, *const kCTForegroundColorFromContextAttributeName = tokens + 1, *const kCFBooleanTrue = tokens + 2;
const int kCFTypeDictionaryKeyCallBacks = 0, kCFTypeDictionaryValueCallBacks = 0;

void CFRelease(const void *o) { delete (const CFObject *)o; }
CFStringRef CFStringCreateWithCString(const void *, const char *s, int) {
  CFText *t = new CFText;
  t->s = s;
  return t;
}
CFDictionaryRef CFDictionaryCreate(const void *, const void **k, const void **v, long n, const int *, const int *) {
  CFDict *d = new CFDict;
  for (long i = 0; i < n; i++)
    if (k[i] == kCTFontAttributeName) d->font = (const CTFace *)v[i];
  return d;
}
CFAttributedStringRef CFAttributedStringCreate(const void *, CFStringRef s, CFDictionaryRef d) {
  CFRun *r = new CFRun;
  r->s = s->s;
  r->f = d->font->f;
  r->size = d->font->size;
  return r;
}
CTFontRef CTFontCreateWithName(CFStringRef name, CGFloat size, const void *) {
  CTFace *f = new CTFace;
  f->f = faceOf(name->s);
  f->size = size;
  return f;
}
CTLineRef CTLineCreateWithAttributedString(CFAttributedStringRef a) {
  CTRun *r = new CTRun;
  (CFRun &)*r = *a;
  for (size_t i = 0; i < r->s.size(); i++) {
    const int c = (uint8_t)r->s[i];
    if (i) {
      auto k = r->f->kern.find((uint8_t)r->s[i - 1] << 8 | c);
      if (k != r->f->kern.end()) r->w += k->second * r->size;
    }
    r->x.push_back(r->w);
    r->w += r->f->of(c).adv * r->size;
  }
  return r;
}
double CTLineGetTypographicBounds(CTLineRef l, CGFloat *, CGFloat *, CGFloat *) { return l->w; }
CGFloat CTFontGetCapHeight(CTFontRef f) { return f->f->cap * f->size; }
bool CTFontGetGlyphsForCharacters(CTFontRef, const UniChar *u, CGGlyph *g, long n) {
  std::copy(u, u + n, g);
  return true;
}
CGRect CTFontGetBoundingRectsForGlyphs(CTFontRef f, int, const CGGlyph *g, CGRect *r, long n) {
  for (long i = 0; i < n; i++) {
    const Outline &o = f->f->of(g[i]);
    r[i] = CGRectMake(o.x * f->size, o.y * f->size, o.w * f->size, o.h * f->size);
  }
  return n ? r[0] : CGRect{};
}
double CTFontGetAdvancesForGlyphs(CTFontRef f, int, const CGGlyph *g, CGSize *s, long n) {
  double w = 0;
  for (long i = 0; i < n; i++) {
    s[i] = {f->f->of(g[i]).adv * f->size, 0};
    w += s[i].width;
  }
  return w;
}

// ---- the canvas --------------------------------------------------------------------
struct CGCanvas {
  struct Look {
    gp::Color fill{255, 0, 0, 0}, stroke{255, 0, 0, 0};
    float width = 1;
    gp::LineCap cap = gp::LineCapFlat;
    gp::LineJoin join = gp::LineJoinMiter;
    bool wipe = false;
    gp::GraphicsState gs = 0;
  } now;
  std::vector<Look> stack;
  int w, h;
  uint8_t *grey;  // where a grey picture goes in the end
  size_t stride;
  std::vector<uint32_t> own;
  std::unique_ptr<gp::Bitmap> bmp;
  std::unique_ptr<gp::Graphics> g;
  gp::GraphicsPath path{gp::FillModeWinding};
  gp::PointF at;
  double tx = 0, ty = 0;
  CGTextDrawingMode mode = kCGTextFill;

  void fill(const gp::GraphicsPath &p) {
    gp::SolidBrush b(now.wipe ? gp::Color(0, 0, 0, 0) : now.fill);
    g->FillPath(&b, &p);
  }
  void stroke(const gp::GraphicsPath &p) {
    gp::Pen pen(now.wipe ? gp::Color(0, 0, 0, 0) : now.stroke, now.width);
    pen.SetStartCap(now.cap);
    pen.SetEndCap(now.cap);
    pen.SetLineJoin(now.join);
    pen.SetMiterLimit(10);
    g->DrawPath(&pen, &p);
  }
  void done() {
    path.Reset();
    path.SetFillMode(gp::FillModeWinding);
  }
  void letters(const gp::GraphicsPath &p) {
    if (mode != kCGTextStroke) fill(p);
    if (mode != kCGTextFill) stroke(p);
  }
  static void letter(gp::GraphicsPath &to, const Outline &o, double size, double x, double y) {
    if (o.p.empty()) return;
    std::vector<gp::PointF> q(o.p.size());
    for (size_t i = 0; i < q.size(); i++) q[i] = {(float)(x + o.p[i].X * size), (float)(y + o.p[i].Y * size)};
    const gp::GraphicsPath one(q.data(), o.t.data(), (INT)q.size(), gp::FillModeWinding);
    to.AddPath(&one, FALSE);
  }
};
static gp::Color colour(double r, double g, double b, double a) {
  auto k = [](double v) { return (BYTE)(std::min(1., std::max(0., v)) * 255 + .5); };
  return {k(a), k(r), k(g), k(b)};
}
static gp::RectF rect(CGRect r) {
  return {(float)std::min(r.origin.x, r.origin.x + r.size.width), (float)std::min(r.origin.y, r.origin.y + r.size.height), (float)fabs(r.size.width),
          (float)fabs(r.size.height)};
}

static const char spaces[2] = {};
CGColorSpaceRef CGColorSpaceCreateDeviceRGB() { return spaces; }
CGColorSpaceRef CGColorSpaceCreateDeviceGray() { return spaces + 1; }
void CGColorSpaceRelease(CGColorSpaceRef) {}
CGContextRef CGBitmapContextCreate(void *px, size_t w, size_t h, size_t, size_t stride, CGColorSpaceRef cs, uint32_t) {
  gdiplus();
  CGCanvas *c = new CGCanvas;
  c->w = (int)w;
  c->h = (int)h;
  c->stride = stride;
  c->grey = cs == spaces + 1 ? (uint8_t *)px : nullptr;
  if (c->grey) {
    c->own.resize(w * h);
    for (size_t y = 0; y < h; y++)
      for (size_t x = 0; x < w; x++) c->own[y * w + x] = 0xff000000u | c->grey[y * stride + x] * 0x010101u;
    px = c->own.data();
    stride = w * 4;
  }
  c->bmp.reset(new gp::Bitmap((INT)w, (INT)h, (INT)stride, PixelFormat32bppPARGB, (BYTE *)px));
  c->g.reset(new gp::Graphics(c->bmp.get()));
  c->g->SetSmoothingMode(gp::SmoothingModeAntiAlias);
  c->g->SetPixelOffsetMode(gp::PixelOffsetModeHalf);
  const gp::Matrix up(1, 0, 0, -1, 0, (float)h);
  c->g->SetTransform(&up);
  return c;
}
void CGContextRelease(CGContextRef c) {
  if (!c) return;
  c->g->Flush(gp::FlushIntentionSync);
  c->g.reset();
  c->bmp.reset();
  if (c->grey)
    for (int y = 0; y < c->h; y++)
      for (int x = 0; x < c->w; x++) c->grey[y * c->stride + x] = (uint8_t)(c->own[(size_t)y * c->w + x] >> 8);
  delete c;
}
void CGContextSaveGState(CGContextRef c) {
  c->now.gs = c->g->Save();
  c->stack.push_back(c->now);
}
void CGContextRestoreGState(CGContextRef c) {
  if (c->stack.empty()) return;
  c->now = c->stack.back();
  c->stack.pop_back();
  c->g->Restore(c->now.gs);
}
void CGContextTranslateCTM(CGContextRef c, CGFloat x, CGFloat y) { c->g->TranslateTransform((float)x, (float)y); }
void CGContextScaleCTM(CGContextRef c, CGFloat x, CGFloat y) { c->g->ScaleTransform((float)x, (float)y); }
void CGContextRotateCTM(CGContextRef c, CGFloat a) { c->g->RotateTransform((float)(a * 180 / 3.14159265358979323846)); }
void CGContextClipToRect(CGContextRef c, CGRect r) { c->g->SetClip(rect(r), gp::CombineModeIntersect); }
void CGContextSetRGBFillColor(CGContextRef c, CGFloat r, CGFloat g, CGFloat b, CGFloat a) { c->now.fill = colour(r, g, b, a); }
void CGContextSetRGBStrokeColor(CGContextRef c, CGFloat r, CGFloat g, CGFloat b, CGFloat a) { c->now.stroke = colour(r, g, b, a); }
void CGContextSetGrayFillColor(CGContextRef c, CGFloat v, CGFloat a) { c->now.fill = colour(v, v, v, a); }
void CGContextSetLineWidth(CGContextRef c, CGFloat w) { c->now.width = (float)w; }
void CGContextSetLineCap(CGContextRef c, CGLineCap k) { c->now.cap = k == kCGLineCapRound ? gp::LineCapRound : gp::LineCapFlat; }
void CGContextSetLineJoin(CGContextRef c, CGLineJoin k) { c->now.join = k == kCGLineJoinRound ? gp::LineJoinRound : gp::LineJoinMiter; }
void CGContextSetBlendMode(CGContextRef c, CGBlendMode m) {
  c->now.wipe = m == kCGBlendModeClear;
  c->g->SetCompositingMode(c->now.wipe ? gp::CompositingModeSourceCopy : gp::CompositingModeSourceOver);
}
void CGContextFillRect(CGContextRef c, CGRect r) {
  gp::GraphicsPath p;
  p.AddRectangle(rect(r));
  c->fill(p);
}
void CGContextClearRect(CGContextRef c, CGRect r) {
  const bool was = c->now.wipe;
  CGContextSetBlendMode(c, kCGBlendModeClear);
  CGContextFillRect(c, r);
  CGContextSetBlendMode(c, was ? kCGBlendModeClear : kCGBlendModeNormal);
}
void CGContextStrokeRect(CGContextRef c, CGRect r) {
  gp::GraphicsPath p;
  p.AddRectangle(rect(r));
  c->stroke(p);
}
void CGContextFillEllipseInRect(CGContextRef c, CGRect r) {
  gp::GraphicsPath p;
  p.AddEllipse(rect(r));
  c->fill(p);
}
void CGContextStrokeEllipseInRect(CGContextRef c, CGRect r) {
  gp::GraphicsPath p;
  p.AddEllipse(rect(r));
  c->stroke(p);
}
void CGContextMoveToPoint(CGContextRef c, CGFloat x, CGFloat y) {
  c->path.StartFigure();
  c->at = {(float)x, (float)y};
}
void CGContextAddLineToPoint(CGContextRef c, CGFloat x, CGFloat y) {
  const gp::PointF b((float)x, (float)y);
  c->path.AddLine(c->at, b);
  c->at = b;
}
void CGContextAddQuadCurveToPoint(CGContextRef c, CGFloat cx, CGFloat cy, CGFloat x, CGFloat y) {
  const gp::PointF a = c->at, q((float)cx, (float)cy), b((float)x, (float)y);
  c->path.AddBezier(a, gp::PointF(a.X + (q.X - a.X) * 2 / 3, a.Y + (q.Y - a.Y) * 2 / 3), gp::PointF(b.X + (q.X - b.X) * 2 / 3, b.Y + (q.Y - b.Y) * 2 / 3), b);
  c->at = b;
}
void CGContextClosePath(CGContextRef c) { c->path.CloseFigure(); }
void CGContextFillPath(CGContextRef c) {
  c->fill(c->path);
  c->done();
}
void CGContextStrokePath(CGContextRef c) {
  c->stroke(c->path);
  c->done();
}
void CGContextSetTextMatrix(CGContextRef, CGAffineTransform) {}  // only ever the identity
void CGContextSetTextPosition(CGContextRef c, CGFloat x, CGFloat y) {
  c->tx = x;
  c->ty = y;
}
void CGContextSetTextDrawingMode(CGContextRef c, CGTextDrawingMode m) { c->mode = m; }
void CTLineDraw(CTLineRef l, CGContextRef c) {
  gp::GraphicsPath p(gp::FillModeWinding);
  for (size_t i = 0; i < l->s.size(); i++) CGCanvas::letter(p, l->f->of((uint8_t)l->s[i]), l->size, c->tx + l->x[i], c->ty);
  c->letters(p);
}
void CTFontDrawGlyphs(CTFontRef f, const CGGlyph *g, const CGPoint *at, size_t n, CGContextRef c) {
  gp::GraphicsPath p(gp::FillModeWinding);
  for (size_t i = 0; i < n; i++) CGCanvas::letter(p, f->f->of(g[i]), f->size, at[i].x, at[i].y);
  c->letters(p);
}
