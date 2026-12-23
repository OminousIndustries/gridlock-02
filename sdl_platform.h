#pragma once

#include <SDL3/SDL.h>
#include <SDL3_image/SDL_image.h>
#include <SDL3_ttf/SDL_ttf.h>
#include <AL/al.h>
#include <AL/alc.h>
#include <SDL3/SDL_opengl.h>
#include <SDL3/SDL_opengl_glext.h>

#include <algorithm>
#include <cerrno>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <string>
#include <unordered_map>
#include <vector>

// Small y-up software canvas for the procedural signage. Quartz supplied these
// operations on macOS; keeping them here makes the atlas code platform-neutral.
struct Point { float x = 0, y = 0; };
struct Size { float width = 0, height = 0; };
struct Rect { Point origin; Size size; };
static inline Rect rectMake(float x, float y, float w, float h) { return {{x, y}, {w, h}}; }
static inline Size sizeMake(float w, float h) { return {w, h}; }

struct Canvas {
  uint8_t *px = nullptr;
  int w = 0, h = 0, ch = 1, stride = 0;
  struct State {
    float a = 1, b = 0, c = 0, d = 1, e = 0, f = 0;
    Rect clip{};
    bool clipped = false, clear = false;
    float lw = 1;
  } s;
  std::vector<State> stack;
  float fr = 1, fg = 1, fb = 1, fa = 1;
  std::vector<Point> path;
  bool closed = false;

  Canvas(uint8_t *p, int w_, int h_, int ch_, int stride_) : px(p), w(w_), h(h_), ch(ch_), stride(stride_ ? stride_ : w_ * ch_) {}
  Point map(float x, float y) const { return {s.a * x + s.c * y + s.e, s.b * x + s.d * y + s.f}; }
  Point unmap(float x, float y) const {
    float det = s.a * s.d - s.b * s.c;
    if (fabsf(det) < 1e-8f) return {-1e9f, -1e9f};
    x -= s.e; y -= s.f;
    return {(s.d * x - s.c * y) / det, (-s.b * x + s.a * y) / det};
  }
  void save() { stack.push_back(s); }
  void restore() { if (!stack.empty()) { s = stack.back(); stack.pop_back(); } }
  void translate(float x, float y) { s.e += s.a * x + s.c * y; s.f += s.b * x + s.d * y; }
  void scale(float x, float y) { s.a *= x; s.b *= x; s.c *= y; s.d *= y; }
  void rotate(float a) {
    float c = cosf(a), n = sinf(a), A = s.a, B = s.b, C = s.c, D = s.d;
    s.a = A * c + C * n; s.c = -A * n + C * c;
    s.b = B * c + D * n; s.d = -B * n + D * c;
  }
  void color(vec3 c, float a = 1) { fr = c.x; fg = c.y; fb = c.z; fa = a; }
  void gray(float v, float a = 1) { fr = fg = fb = v; fa = a; }
  void lineWidth(float v) { s.lw = std::max(.01f, v); }
  void blendClear(bool on) { s.clear = on; }
  void clipRect(Rect r) {
    Point p[4] = {map(r.origin.x, r.origin.y), map(r.origin.x + r.size.width, r.origin.y),
                  map(r.origin.x + r.size.width, r.origin.y + r.size.height), map(r.origin.x, r.origin.y + r.size.height)};
    float x0 = p[0].x, x1 = p[0].x, y0 = p[0].y, y1 = p[0].y;
    for (auto q : p) { x0 = std::min(x0, q.x); x1 = std::max(x1, q.x); y0 = std::min(y0, q.y); y1 = std::max(y1, q.y); }
    Rect q{{x0, y0}, {x1 - x0, y1 - y0}};
    if (s.clipped) {
      float a = std::max(q.origin.x, s.clip.origin.x), b = std::max(q.origin.y, s.clip.origin.y);
      float c = std::min(q.origin.x + q.size.width, s.clip.origin.x + s.clip.size.width);
      float d = std::min(q.origin.y + q.size.height, s.clip.origin.y + s.clip.size.height);
      q = {{a, b}, {std::max(0.f, c - a), std::max(0.f, d - b)}};
    }
    s.clip = q; s.clipped = true;
  }
  bool visible(int x, int y) const {
    if (x < 0 || y < 0 || x >= w || y >= h) return false;
    if (!s.clipped) return true;
    float X = x + .5f, Y = h - 1 - y + .5f;  // device y is up; pixel rows are top-down
    return X >= s.clip.origin.x && Y >= s.clip.origin.y && X < s.clip.origin.x + s.clip.size.width && Y < s.clip.origin.y + s.clip.size.height;
  }
  void pixel(int x, int y, float a, bool clear = false) {
    if (a <= 0 || !visible(x, y)) return;
    a = std::min(1.f, a);
    uint8_t *p = px + (size_t)y * stride + x * ch;
    if (clear || s.clear) { p[0] = 0; if (ch == 4) p[1] = p[2] = p[3] = 0; return; }
    if (ch == 1) {
      float v = fr * a * 255.f + p[0] * (1.f - a);
      p[0] = (uint8_t)std::max(0.f, std::min(255.f, v + .5f));
    } else {
      float A = a * 255.f, D = 255.f - A;
      p[0] = (uint8_t)std::min(255.f, fr * A + p[0] * D / 255.f + .5f);
      p[1] = (uint8_t)std::min(255.f, fg * A + p[1] * D / 255.f + .5f);
      p[2] = (uint8_t)std::min(255.f, fb * A + p[2] * D / 255.f + .5f);
      p[3] = (uint8_t)std::min(255.f, A + p[3] * D / 255.f + .5f);
    }
  }
  void polygon(const std::vector<Point> &q, bool clear = false) {
    if (q.size() < 3) return;
    std::vector<Point> p; p.reserve(q.size());
    for (auto v : q) p.push_back(map(v.x, v.y));
    float y0 = p[0].y, y1 = p[0].y;
    for (auto v : p) { y0 = std::min(y0, v.y); y1 = std::max(y1, v.y); }
    int first = std::max(0, (int)floorf(h - 1 - y1)), last = std::min(h - 1, (int)ceilf(h - 1 - y0));
    std::vector<float> xs;
    for (int row = first; row <= last; row++) {
      float Y = h - 1 - row + .5f;
      xs.clear();
      for (size_t i = 0, j = p.size() - 1; i < p.size(); j = i++) {
        if ((p[i].y > Y) != (p[j].y > Y)) xs.push_back(p[j].x + (Y - p[j].y) * (p[i].x - p[j].x) / (p[i].y - p[j].y));
      }
      std::sort(xs.begin(), xs.end());
      for (size_t i = 0; i + 1 < xs.size(); i += 2) {
        int a = std::max(0, (int)ceilf(xs[i] - .5f)), b = std::min(w - 1, (int)floorf(xs[i + 1] - .5f));
        for (int x = a; x <= b; x++) pixel(x, row, fa, clear);
      }
    }
  }
  void rect(Rect r, bool clear = false) {
    if (fabsf(s.b) + fabsf(s.c) < .00001f) {
      Point p[4] = {map(r.origin.x, r.origin.y), map(r.origin.x + r.size.width, r.origin.y),
                    map(r.origin.x + r.size.width, r.origin.y + r.size.height), map(r.origin.x, r.origin.y + r.size.height)};
      float x0 = p[0].x, x1 = p[0].x, y0 = p[0].y, y1 = p[0].y;
      for (auto q : p) { x0 = std::min(x0, q.x); x1 = std::max(x1, q.x); y0 = std::min(y0, q.y); y1 = std::max(y1, q.y); }
      int left = std::max(0, (int)ceilf(x0 - .5f)), right = std::min(w - 1, (int)floorf(x1 - .5f));
      int bottom = std::max(0, (int)ceilf(h - 1 - y1 - .5f)), top = std::min(h - 1, (int)floorf(h - 1 - y0 - .5f));
      for (int row = bottom; row <= top; row++) for (int col = left; col <= right; col++) pixel(col, row, fa, clear);
      return;
    }
    polygon({{r.origin.x, r.origin.y}, {r.origin.x + r.size.width, r.origin.y}, {r.origin.x + r.size.width, r.origin.y + r.size.height}, {r.origin.x, r.origin.y + r.size.height}}, clear);
  }
  void ellipse(float x, float y, float rx, float ry, bool stroke = false, float lw = 1) {
    if (rx <= 0 || ry <= 0) return;
    // Axis-aligned transforms take the direct raster path; rotated ellipses are
    // approximated by a polygon, which also covers skewed canvas transforms.
    if (fabsf(s.b) + fabsf(s.c) < .0001f) {
      Point c = map(x, y); float ax = fabsf(s.a) * rx, ay = fabsf(s.d) * ry;
      int x0 = std::max(0, (int)floorf(c.x - ax)), x1 = std::min(w - 1, (int)ceilf(c.x + ax));
      int y0 = std::max(0, (int)floorf(h - 1 - (c.y + ay))), y1 = std::min(h - 1, (int)ceilf(h - 1 - (c.y - ay)));
      float old = s.lw; s.lw = lw;
      for (int row = y0; row <= y1; row++) for (int col = x0; col <= x1; col++) {
        float X = col + .5f, Y = h - 1 - row + .5f, dx = (X - c.x) / std::max(.001f, ax), dy = (Y - c.y) / std::max(.001f, ay), d = dx * dx + dy * dy;
        if ((!stroke && d <= 1) || (stroke && d <= 1 && d >= std::max(0.f, 1 - lw / std::max(.001f, std::min(ax, ay))))) pixel(col, row, fa);
      }
      s.lw = old; return;
    }
    std::vector<Point> q; int n = 96;
    for (int i = 0; i < n; i++) { float a = TAU * i / n; q.push_back({x + cosf(a) * rx, y + sinf(a) * ry}); }
    if (!stroke) polygon(q);
    else for (int i = 0; i < n; i++) line(q[i], q[(i + 1) % n], lw);
  }
  void line(Point a, Point b, float lw) {
    float dx = b.x - a.x, dy = b.y - a.y, L = sqrtf(dx * dx + dy * dy);
    if (L < .0001f) { ellipse(a.x, a.y, lw * .5f, lw * .5f); return; }
    float nx = -dy / L * lw * .5f, ny = dx / L * lw * .5f;
    polygon({{a.x + nx, a.y + ny}, {b.x + nx, b.y + ny}, {b.x - nx, b.y - ny}, {a.x - nx, a.y - ny}});
    ellipse(a.x, a.y, lw * .5f, lw * .5f); ellipse(b.x, b.y, lw * .5f, lw * .5f);
  }
  void stroke(const std::vector<Point> &q, float lw, bool close = false) {
    for (size_t i = 1; i < q.size(); i++) line(q[i - 1], q[i], lw);
    if (close && q.size() > 2) line(q.back(), q.front(), lw);
  }
  // mask is top-down, while the canvas and its destination rectangle are y-up.
  void mask(const uint8_t *m, int mw, int mh, float x, float y, unsigned color, float alpha = 1) {
    if (!m || mw <= 0 || mh <= 0) return;
    bool identity = fabsf(s.a - 1) + fabsf(s.b) + fabsf(s.c) + fabsf(s.d - 1) + fabsf(s.e) + fabsf(s.f) < .00001f;
    if (identity) {
      int left = std::max(0, (int)floorf(x)), right = std::min(w - 1, (int)ceilf(x + mw));
      int bottom = std::max(0, (int)floorf(h - 1 - y - mh)), top = std::min(h - 1, (int)ceilf(h - 1 - y));
      vec3 c = rgb(color); float oldr = fr, oldg = fg, oldb = fb, olda = fa; fr = c.x; fg = c.y; fb = c.z; fa *= alpha;
      for (int row = bottom; row <= top; row++) for (int col = left; col <= right; col++) {
        int sx = (int)floorf(col + .5f - x), sy = mh - 1 - (int)floorf(h - 1 - row + .5f - y);
        if (sx >= 0 && sy >= 0 && sx < mw && sy < mh) pixel(col, row, m[(size_t)sy * mw + sx] / 255.f);
      }
      fr = oldr; fg = oldg; fb = oldb; fa = olda; return;
    }
    Point p[4] = {map(x, y), map(x + mw, y), map(x + mw, y + mh), map(x, y + mh)};
    float x0 = p[0].x, x1 = p[0].x, y0 = p[0].y, y1 = p[0].y;
    for (auto q : p) { x0 = std::min(x0, q.x); x1 = std::max(x1, q.x); y0 = std::min(y0, q.y); y1 = std::max(y1, q.y); }
    int left = std::max(0, (int)floorf(x0)), right = std::min(w - 1, (int)ceilf(x1));
    int bottom = std::max(0, (int)floorf(h - 1 - y1)), top = std::min(h - 1, (int)ceilf(h - 1 - y0));
    vec3 c = rgb(color); float oldr = fr, oldg = fg, oldb = fb, olda = fa; fr = c.x; fg = c.y; fb = c.z; fa *= alpha;
    for (int row = bottom; row <= top; row++) for (int col = left; col <= right; col++) {
      Point q = unmap(col + .5f, h - 1 - row + .5f);
      int sx = (int)floorf(q.x - x), sy = mh - 1 - (int)floorf(q.y - y);
      if (sx >= 0 && sy >= 0 && sx < mw && sy < mh) pixel(col, row, m[(size_t)sy * mw + sx] / 255.f);
    }
    fr = oldr; fg = oldg; fb = oldb; fa = olda;
  }
};

// Font names are logical names used by the original artwork. Resolve them to
// installed TrueType fonts, with an optional GRIDLOCK_FONT_DIR override.
struct FontFace { TTF_Font *font = nullptr; std::string name; float size = 0; };
static inline const char *fontFile(const char *name) {
  static const std::pair<const char *, const char *> aliases[] = {
      {"HelveticaNeue-CondensedBlack", "DejaVuSansCondensed-Bold.ttf"}, {"HelveticaNeue-CondensedBold", "DejaVuSansCondensed-Bold.ttf"},
      {"Helvetica-Bold", "DejaVuSans-Bold.ttf"}, {"MarkerFelt-Wide", "DejaVuSans-BoldOblique.ttf"}, {"Impact", "DejaVuSansCondensed-Bold.ttf"},
      {"Futura-CondensedExtraBold", "DejaVuSans-Bold.ttf"}, {"Copperplate-Bold", "DejaVuSerif-Bold.ttf"}, {"BrushScriptMT", "DejaVuSerif-Italic.ttf"},
      {"Rockwell-Bold", "DejaVuSerifCondensed-Bold.ttf"}, {"Chalkduster", "DejaVuSansCondensed-Oblique.ttf"}, {"Menlo-Bold", "DejaVuSansMono-Bold.ttf"},
      {"DINCondensed-Bold", "DejaVuSansCondensed-Bold.ttf"}};
  for (auto &a : aliases) if (!strcmp(name, a.first)) return a.second;
  return name;
}
static inline std::string fontPath(const char *name) {
  name = fontFile(name);
  static std::unordered_map<std::string, std::string> cache;
  auto it = cache.find(name); if (it != cache.end()) return it->second;
  std::vector<std::string> roots;
  if (const char *d = getenv("GRIDLOCK_FONT_DIR")) roots.push_back(d);
  roots.insert(roots.end(), {"/usr/share/fonts/TTF", "/usr/share/fonts/truetype/dejavu", "/usr/share/fonts/dejavu", "/usr/share/fonts/liberation",
                             "/Library/Fonts", "/System/Library/Fonts", "/System/Library/Fonts/Supplemental"});
  if (const char *h = getenv("HOME")) roots.push_back(std::string(h) + "/Library/Fonts");
  for (auto &r : roots) {
    std::filesystem::path p = std::filesystem::path(r) / name;
    std::error_code ec; if (std::filesystem::is_regular_file(p, ec)) return cache[name] = p.string();
  }
  // A final bounded scan covers distributions that keep fonts in other folders.
  for (auto &r : roots) {
    std::error_code ec; std::filesystem::recursive_directory_iterator i(r, std::filesystem::directory_options::skip_permission_denied, ec), end;
    for (; !ec && i != end; i.increment(ec)) if (i->is_regular_file(ec) && i->path().filename() == name) return cache[name] = i->path().string();
  }
  return cache[name] = "";
}
static inline FontFace *fontOpen(const char *name, float size) {
  std::string path = fontPath(name); if (path.empty()) return nullptr;
  TTF_Font *f = TTF_OpenFont(path.c_str(), size); if (!f) return nullptr;
  return new FontFace{f, name, size};
}
static inline void fontClose(FontFace *f) { if (f) { TTF_CloseFont(f->font); delete f; } }
static inline float fontCapHeight(FontFace *f) {
  int a, b, c, d, e; if (f && TTF_GetGlyphMetrics(f->font, 'H', &a, &b, &c, &d, &e)) return (float)d;
  return f ? (float)TTF_GetFontAscent(f->font) * .7f : 0;
}
static inline bool fontMetrics(FontFace *f, uint32_t ch, int *minx, int *maxx, int *miny, int *maxy, int *advance) {
  return f && TTF_GetGlyphMetrics(f->font, ch, minx, maxx, miny, maxy, advance);
}
static inline uint8_t surfaceAlpha(const SDL_PixelFormatDetails *fmt, Uint32 v) {
  if (!fmt->Amask) return 255;
  unsigned a = (v & fmt->Amask) >> fmt->Ashift, max = (1u << fmt->Abits) - 1;
  return (uint8_t)(fmt->Abits == 8 ? a : (a * 255u + max / 2) / max);
}
static inline std::vector<uint8_t> fontGlyph(FontFace *f, uint32_t ch, int &w, int &h, int &minx, int &miny, int &advance) {
  w = h = minx = miny = advance = 0; std::vector<uint8_t> out;
  int maxx = 0, maxy = 0;
  if (!f || !fontMetrics(f, ch, &minx, &maxx, &miny, &maxy, &advance)) return out;
  w = std::max(0, maxx - minx); h = std::max(0, maxy - miny); if (!w || !h) return out;
  SDL_Surface *s = TTF_RenderGlyph_Blended(f->font, ch, {255, 255, 255, 255}); if (!s) return out;
  SDL_Surface *rgba = SDL_ConvertSurface(s, SDL_PIXELFORMAT_RGBA32); SDL_DestroySurface(s); if (!rgba) return out;
  const SDL_PixelFormatDetails *fmt = SDL_GetPixelFormatDetails(rgba->format); int asc = TTF_GetFontAscent(f->font), sy0 = asc - maxy;
  out.resize((size_t)w * h);
  for (int y = 0; y < h; y++) for (int x = 0; x < w; x++) {
    int sx = minx + x, sy = sy0 + y; uint8_t a = 0;
    if (sx >= 0 && sy >= 0 && sx < rgba->w && sy < rgba->h) {
      Uint32 v; memcpy(&v, (uint8_t *)rgba->pixels + (size_t)sy * rgba->pitch + sx * 4, 4);
      a = surfaceAlpha(fmt, v);
    }
    out[(size_t)y * w + x] = a;
  }
  SDL_DestroySurface(rgba); return out;
}
static inline std::vector<uint8_t> fontTextMask(FontFace *f, const char *text, int &w, int &h, int &ascent, int &descent) {
  w = h = ascent = descent = 0; if (!f) return {};
  SDL_Surface *s = TTF_RenderText_Blended(f->font, text, strlen(text), {255, 255, 255, 255}); if (!s) return {};
  SDL_Surface *rgba = SDL_ConvertSurface(s, SDL_PIXELFORMAT_RGBA32); SDL_DestroySurface(s); if (!rgba) return {};
  w = rgba->w; h = rgba->h; ascent = TTF_GetFontAscent(f->font); descent = TTF_GetFontDescent(f->font);
  const SDL_PixelFormatDetails *fmt = SDL_GetPixelFormatDetails(rgba->format); std::vector<uint8_t> out((size_t)w * h);
  for (int y = 0; y < h; y++) for (int x = 0; x < w; x++) {
    Uint32 v; memcpy(&v, (uint8_t *)rgba->pixels + (size_t)y * rgba->pitch + x * 4, 4);
    out[(size_t)y * w + x] = surfaceAlpha(fmt, v);
  }
  SDL_DestroySurface(rgba); return out;
}

// Drawing entry points used by the existing signage code.
static inline void cvSetRGBFillColor(Canvas *g, vec3 c, float a) { g->color(c, a); }
static inline void cvSetRGBStrokeColor(Canvas *g, vec3 c, float a) { g->color(c, a); }
static inline void cvSetRGBFillColor(Canvas *g, float r, float green, float b, float a) { g->color({r, green, b}, a); }
static inline void cvSetRGBStrokeColor(Canvas *g, float r, float green, float b, float a) { g->color({r, green, b}, a); }
static inline void cvSetGrayFillColor(Canvas *g, float v, float a) { g->gray(v, a); }
static inline void cvFillRect(Canvas *g, Rect r) { g->rect(r); }
static inline void cvClearRect(Canvas *g, Rect r) { g->rect(r, true); }
static inline void cvStrokeRect(Canvas *g, Rect r) { float x = r.origin.x, y = r.origin.y, w = r.size.width, h = r.size.height, l = g->s.lw; g->line({x, y}, {x + w, y}, l); g->line({x + w, y}, {x + w, y + h}, l); g->line({x + w, y + h}, {x, y + h}, l); g->line({x, y + h}, {x, y}, l); }
static inline void cvFillEllipse(Canvas *g, Rect r) { g->ellipse(r.origin.x + r.size.width * .5f, r.origin.y + r.size.height * .5f, r.size.width * .5f, r.size.height * .5f); }
static inline void cvStrokeEllipse(Canvas *g, Rect r) { g->ellipse(r.origin.x + r.size.width * .5f, r.origin.y + r.size.height * .5f, r.size.width * .5f, r.size.height * .5f, true, g->s.lw); }
static inline void cvSave(Canvas *g) { g->save(); }
static inline void cvRestore(Canvas *g) { g->restore(); }
static inline void cvTranslate(Canvas *g, float x, float y) { g->translate(x, y); }
static inline void cvScale(Canvas *g, float x, float y) { g->scale(x, y); }
static inline void cvRotate(Canvas *g, float a) { g->rotate(a); }
static inline void cvClipRect(Canvas *g, Rect r) { g->clipRect(r); }
static inline void cvSetLineWidth(Canvas *g, float w) { g->lineWidth(w); }
static inline void cvSetBlendMode(Canvas *g, int mode) { g->blendClear(mode == 3); }  // kCGBlendModeClear is 3 in the old call sites
static inline void cvMoveTo(Canvas *g, float x, float y) { g->path.clear(); g->path.push_back({x, y}); g->closed = false; }
static inline void cvAddLine(Canvas *g, float x, float y) { g->path.push_back({x, y}); }
static inline void cvAddQuad(Canvas *g, float x1, float y1, float x2, float y2) {
  if (g->path.empty()) return;
  Point a = g->path.back(); int n = 16;
  for (int i = 1; i <= n; i++) { float t = (float)i / n, u = 1 - t; g->path.push_back({u * u * a.x + 2 * u * t * x1 + t * t * x2, u * u * a.y + 2 * u * t * y1 + t * t * y2}); }
}
static inline void cvClosePath(Canvas *g) { g->closed = true; }
static inline void cvFillPath(Canvas *g) { g->polygon(g->path); g->path.clear(); }
static inline void cvStrokePath(Canvas *g) { g->stroke(g->path, g->s.lw, g->closed); g->path.clear(); }
