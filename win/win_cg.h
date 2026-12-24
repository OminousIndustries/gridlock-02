#pragma once
// Thread-safe Direct2D + DirectWrite + WIC shim for CoreGraphics / CoreText / CoreFoundation

#include <d2d1.h>
#include <dwrite.h>
#include <wincodec.h>
#include <objbase.h>

// Re-undef any colliding macros pulled in by COM headers
#undef near
#undef far
#undef NEAR
#undef FAR
#undef min
#undef max
#undef ERROR
#undef DELETE
#undef TRANSPARENT
#undef IN
#undef OUT
#undef small
#undef RGB
#undef Yield
#undef CreateWindow
#undef PlaySound
#undef DrawText
#undef LoadImage
#undef GetObject
#undef Polygon
#undef Rectangle
#undef Ellipse
#undef KP_X
#undef KP_Y
#undef KP_RP
#undef KP_G
#undef KP_P
#undef KP_Q
#undef KP_IV
#undef KP_KEYLEN
#undef KP_MODE
#undef KP_PADDING

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <mutex>
#include <string>
#include <vector>

// ---- CoreFoundation / CoreGraphics / CoreText basic types ------------------
typedef double CGFloat;
typedef uint16_t UniChar;
typedef uint16_t CGGlyph;
typedef int32_t CFIndex;
typedef uint32_t CFStringEncoding;

struct CGPoint {
  CGFloat x = 0, y = 0;
};
struct CGSize {
  CGFloat width = 0, height = 0;
};
struct CGRect {
  CGPoint origin;
  CGSize size;
};
struct CGAffineTransform {
  CGFloat a = 1, b = 0, c = 0, d = 1, tx = 0, ty = 0;
};

static inline CGRect CGRectMake(double x, double y, double w, double h) { return {{x, y}, {w, h}}; }
static inline CGSize CGSizeMake(double w, double h) { return {w, h}; }
static const CGAffineTransform CGAffineTransformIdentity = {1, 0, 0, 1, 0, 0};

enum {
  kCFStringEncodingUTF8 = 0x08000100,
  kCGImageAlphaNone = 0,
  kCGImageAlphaPremultipliedLast = 1,
  kCGLineCapButt = 0,
  kCGLineCapRound = 1,
  kCGLineCapSquare = 2,
  kCGLineJoinMiter = 0,
  kCGLineJoinRound = 1,
  kCGLineJoinBevel = 2,
  kCGTextFill = 0,
  kCGTextStroke = 1,
  kCGTextFillStroke = 2,
  kCGBlendModeNormal = 0,
  kCGBlendModeClear = 16,
  kCTFontOrientationHorizontal = 1,
};

struct WinCFObj {
  virtual ~WinCFObj() = default;
};

static inline void CFRelease(const void *p) { delete static_cast<const WinCFObj *>(p); }

// Dummy attribute keys and dictionary callbacks matching gridlock.cpp usage
static const char *const kCTFontAttributeName = "CTFont";
static const char *const kCTForegroundColorFromContextAttributeName = "CTFgFromCtx";
static const int kWinCFBooleanTrueVal = 1;
static const void *const kCFBooleanTrue = &kWinCFBooleanTrueVal;
struct CFDictionaryKeyCallBacks {};
struct CFDictionaryValueCallBacks {};
static const CFDictionaryKeyCallBacks kCFTypeDictionaryKeyCallBacks = {};
static const CFDictionaryValueCallBacks kCFTypeDictionaryValueCallBacks = {};

// ---- Thread-safe global D2D / DWrite / WIC factories -----------------------
struct WinCGGlobal {
  std::mutex mtx;
  ID2D1Factory *d2d = nullptr;
  IDWriteFactory *dw = nullptr;
  IWICImagingFactory *wic = nullptr;
  IDWriteFontCollection *sysFonts = nullptr;
  ID2D1StrokeStyle *strokeRoundCap = nullptr;
  ID2D1StrokeStyle *strokeRoundJoin = nullptr;
  ID2D1StrokeStyle *strokeRoundBoth = nullptr;
  bool ready = false;

  static WinCGGlobal &get() {
    static WinCGGlobal g;
    g.ensure();
    return g;
  }

  void ensure() {
    std::lock_guard<std::mutex> lk(mtx);
    if (ready) return;
    CoInitializeEx(nullptr, COINIT_MULTITHREADED);
    D2D1_FACTORY_OPTIONS opts = {};
    D2D1CreateFactory(D2D1_FACTORY_TYPE_MULTI_THREADED, __uuidof(ID2D1Factory), &opts, (void **)&d2d);
    DWriteCreateFactory(DWRITE_FACTORY_TYPE_SHARED, __uuidof(IDWriteFactory), (IUnknown **)&dw);
    CoCreateInstance(CLSID_WICImagingFactory, nullptr, CLSCTX_INPROC_SERVER, IID_PPV_ARGS(&wic));
    if (dw) dw->GetSystemFontCollection(&sysFonts, FALSE);
    if (d2d) {
      D2D1_STROKE_STYLE_PROPERTIES sp = D2D1::StrokeStyleProperties();
      sp.startCap = D2D1_CAP_STYLE_ROUND;
      sp.endCap = D2D1_CAP_STYLE_ROUND;
      sp.dashCap = D2D1_CAP_STYLE_ROUND;
      d2d->CreateStrokeStyle(sp, nullptr, 0, &strokeRoundCap);

      sp = D2D1::StrokeStyleProperties();
      sp.lineJoin = D2D1_LINE_JOIN_ROUND;
      d2d->CreateStrokeStyle(sp, nullptr, 0, &strokeRoundJoin);

      sp = D2D1::StrokeStyleProperties();
      sp.startCap = D2D1_CAP_STYLE_ROUND;
      sp.endCap = D2D1_CAP_STYLE_ROUND;
      sp.dashCap = D2D1_CAP_STYLE_ROUND;
      sp.lineJoin = D2D1_LINE_JOIN_ROUND;
      d2d->CreateStrokeStyle(sp, nullptr, 0, &strokeRoundBoth);
    }
    ready = true;
  }
};

// ---- CFString / CFDictionary / CFAttributedString --------------------------
struct WinCFString : WinCFObj {
  std::string utf8;
  std::wstring utf16;
};
typedef const WinCFString *CFStringRef;

static inline CFStringRef CFStringCreateWithCString(const void *, const char *cStr, CFStringEncoding) {
  auto *s = new WinCFString();
  if (cStr) {
    s->utf8 = cStr;
    int len = MultiByteToWideChar(CP_UTF8, 0, cStr, -1, nullptr, 0);
    if (len > 1) {
      s->utf16.resize(len - 1);
      MultiByteToWideChar(CP_UTF8, 0, cStr, -1, &s->utf16[0], len);
    }
  }
  return s;
}

struct WinCTFont;
typedef const WinCTFont *CTFontRef;

struct WinCFDictionary : WinCFObj {
  CTFontRef font = nullptr;
};
typedef const WinCFDictionary *CFDictionaryRef;

static inline CFDictionaryRef CFDictionaryCreate(const void *, const void **keys, const void **values, CFIndex numValues,
                                                 const CFDictionaryKeyCallBacks *, const CFDictionaryValueCallBacks *) {
  auto *d = new WinCFDictionary();
  for (CFIndex i = 0; i < numValues; i++) {
    if (keys[i] == kCTFontAttributeName) d->font = static_cast<CTFontRef>(values[i]);
  }
  return d;
}

struct WinCFAttributedString : WinCFObj {
  std::wstring text;
  CTFontRef font = nullptr;
};
typedef const WinCFAttributedString *CFAttributedStringRef;

static inline CFAttributedStringRef CFAttributedStringCreate(const void *, CFStringRef str, CFDictionaryRef attrs) {
  auto *a = new WinCFAttributedString();
  if (str) a->text = str->utf16;
  if (attrs) a->font = attrs->font;
  return a;
}

// ---- CGColorSpace ----------------------------------------------------------
struct WinCGColorSpace : WinCFObj {
  bool gray = false;
  explicit WinCGColorSpace(bool g) : gray(g) {}
};
typedef WinCGColorSpace *CGColorSpaceRef;

static inline CGColorSpaceRef CGColorSpaceCreateDeviceRGB() { return new WinCGColorSpace(false); }
static inline CGColorSpaceRef CGColorSpaceCreateDeviceGray() { return new WinCGColorSpace(true); }
static inline void CGColorSpaceRelease(CGColorSpaceRef cs) { delete cs; }

// ---- CTFont ----------------------------------------------------------------
struct WinCTFont : WinCFObj {
  IDWriteFontFace *face = nullptr;
  IDWriteTextFormat *format = nullptr;
  DWRITE_FONT_METRICS metrics = {};
  std::wstring family;
  DWRITE_FONT_WEIGHT weight = DWRITE_FONT_WEIGHT_NORMAL;
  DWRITE_FONT_STYLE style = DWRITE_FONT_STYLE_NORMAL;
  DWRITE_FONT_STRETCH stretch = DWRITE_FONT_STRETCH_NORMAL;
  float size = 12.f;
  float capHeight = 9.f;

  ~WinCTFont() override {
    if (format) format->Release();
    if (face) face->Release();
  }
};

struct WinFontSpec {
  const wchar_t *family;
  DWRITE_FONT_WEIGHT weight;
  DWRITE_FONT_STRETCH stretch;
  DWRITE_FONT_STYLE style;
};

static inline bool win_font_find(IDWriteFontCollection *col, const WinFontSpec &spec, IDWriteFontFamily **outFam, UINT32 *outIdx) {
  if (!col) return false;
  BOOL exists = FALSE;
  UINT32 idx = 0;
  if (FAILED(col->FindFamilyName(spec.family, &idx, &exists)) || !exists) return false;
  if (FAILED(col->GetFontFamily(idx, outFam))) return false;
  if (outIdx) *outIdx = idx;
  return true;
}

static inline CTFontRef CTFontCreateWithName(CFStringRef name, CGFloat size, const CGAffineTransform *) {
  auto &G = WinCGGlobal::get();
  std::lock_guard<std::mutex> lk(G.mtx);

  auto *f = new WinCTFont();
  f->size = (float)size;
  if (!G.dw || !G.sysFonts) return f;

  std::string n = name ? name->utf8 : "";
  std::vector<WinFontSpec> cands;
  if (n == "HelveticaNeue-CondensedBlack") {
    cands = {{L"Tw Cen MT Condensed Extra Bold", DWRITE_FONT_WEIGHT_NORMAL, DWRITE_FONT_STRETCH_NORMAL, DWRITE_FONT_STYLE_NORMAL},
             {L"Arial Narrow", DWRITE_FONT_WEIGHT_BOLD, DWRITE_FONT_STRETCH_CONDENSED, DWRITE_FONT_STYLE_NORMAL},
             {L"Bahnschrift", DWRITE_FONT_WEIGHT_BOLD, DWRITE_FONT_STRETCH_CONDENSED, DWRITE_FONT_STYLE_NORMAL}};
  } else if (n == "HelveticaNeue-CondensedBold") {
    cands = {{L"Bahnschrift", DWRITE_FONT_WEIGHT_BOLD, DWRITE_FONT_STRETCH_CONDENSED, DWRITE_FONT_STYLE_NORMAL},
             {L"Arial Narrow", DWRITE_FONT_WEIGHT_BOLD, DWRITE_FONT_STRETCH_CONDENSED, DWRITE_FONT_STYLE_NORMAL},
             {L"Tw Cen MT Condensed", DWRITE_FONT_WEIGHT_BOLD, DWRITE_FONT_STRETCH_NORMAL, DWRITE_FONT_STYLE_NORMAL}};
  } else if (n == "Helvetica-Bold") {
    cands = {{L"Arial", DWRITE_FONT_WEIGHT_BOLD, DWRITE_FONT_STRETCH_NORMAL, DWRITE_FONT_STYLE_NORMAL}};
  } else if (n == "MarkerFelt-Wide") {
    cands = {{L"Comic Sans MS", DWRITE_FONT_WEIGHT_BOLD, DWRITE_FONT_STRETCH_NORMAL, DWRITE_FONT_STYLE_NORMAL}};
  } else if (n == "Impact") {
    cands = {{L"Impact", DWRITE_FONT_WEIGHT_REGULAR, DWRITE_FONT_STRETCH_NORMAL, DWRITE_FONT_STYLE_NORMAL}};
  } else if (n == "Futura-CondensedExtraBold") {
    cands = {{L"Tw Cen MT Condensed Extra Bold", DWRITE_FONT_WEIGHT_NORMAL, DWRITE_FONT_STRETCH_NORMAL, DWRITE_FONT_STYLE_NORMAL},
             {L"Bahnschrift", DWRITE_FONT_WEIGHT_BOLD, DWRITE_FONT_STRETCH_CONDENSED, DWRITE_FONT_STYLE_NORMAL}};
  } else if (n == "Copperplate-Bold") {
    cands = {{L"Copperplate Gothic Bold", DWRITE_FONT_WEIGHT_BOLD, DWRITE_FONT_STRETCH_NORMAL, DWRITE_FONT_STYLE_NORMAL},
             {L"Copperplate Gothic", DWRITE_FONT_WEIGHT_BOLD, DWRITE_FONT_STRETCH_NORMAL, DWRITE_FONT_STYLE_NORMAL},
             {L"Georgia", DWRITE_FONT_WEIGHT_BOLD, DWRITE_FONT_STRETCH_NORMAL, DWRITE_FONT_STYLE_NORMAL}};
  } else if (n == "BrushScriptMT") {
    cands = {{L"Brush Script MT", DWRITE_FONT_WEIGHT_NORMAL, DWRITE_FONT_STRETCH_NORMAL, DWRITE_FONT_STYLE_ITALIC}};
  } else if (n == "Rockwell-Bold") {
    cands = {{L"Rockwell", DWRITE_FONT_WEIGHT_BOLD, DWRITE_FONT_STRETCH_NORMAL, DWRITE_FONT_STYLE_NORMAL}};
  } else if (n == "Chalkduster") {
    cands = {{L"Segoe Print", DWRITE_FONT_WEIGHT_BOLD, DWRITE_FONT_STRETCH_NORMAL, DWRITE_FONT_STYLE_NORMAL},
             {L"Comic Sans MS", DWRITE_FONT_WEIGHT_BOLD, DWRITE_FONT_STRETCH_NORMAL, DWRITE_FONT_STYLE_NORMAL}};
  } else if (n == "Menlo-Bold") {
    cands = {{L"Consolas", DWRITE_FONT_WEIGHT_BOLD, DWRITE_FONT_STRETCH_NORMAL, DWRITE_FONT_STYLE_NORMAL}};
  } else if (n == "DINCondensed-Bold") {
    cands = {{L"Bahnschrift", DWRITE_FONT_WEIGHT_BOLD, DWRITE_FONT_STRETCH_CONDENSED, DWRITE_FONT_STYLE_NORMAL},
             {L"Arial Narrow", DWRITE_FONT_WEIGHT_BOLD, DWRITE_FONT_STRETCH_CONDENSED, DWRITE_FONT_STYLE_NORMAL}};
  }
  cands.push_back({L"Arial", DWRITE_FONT_WEIGHT_BOLD, DWRITE_FONT_STRETCH_NORMAL, DWRITE_FONT_STYLE_NORMAL});

  IDWriteFontFamily *fam = nullptr;
  WinFontSpec chosen = cands.back();
  for (const auto &sp : cands) {
    if (win_font_find(G.sysFonts, sp, &fam, nullptr)) {
      chosen = sp;
      break;
    }
  }
  f->family = chosen.family;
  f->weight = chosen.weight;
  f->stretch = chosen.stretch;
  f->style = chosen.style;

  if (fam) {
    IDWriteFont *df = nullptr;
    if (SUCCEEDED(fam->GetFirstMatchingFont(chosen.weight, chosen.stretch, chosen.style, &df)) && df) {
      if (SUCCEEDED(df->CreateFontFace(&f->face)) && f->face) {
        f->face->GetMetrics(&f->metrics);
        if (f->metrics.designUnitsPerEm > 0) {
          f->capHeight = (float)f->metrics.capHeight / (float)f->metrics.designUnitsPerEm * f->size;
        }
      }
      df->Release();
    }
    fam->Release();
  }
  if (SUCCEEDED(G.dw->CreateTextFormat(chosen.family, G.sysFonts, chosen.weight, chosen.style, chosen.stretch, f->size, L"en-us", &f->format)) && f->format) {
    f->format->SetWordWrapping(DWRITE_WORD_WRAPPING_NO_WRAP);
  }
  return f;
}

static inline CGFloat CTFontGetCapHeight(CTFontRef f) { return f ? f->capHeight : 0; }

static inline bool CTFontGetGlyphsForCharacters(CTFontRef f, const UniChar *chars, CGGlyph *glyphs, CFIndex count) {
  if (!f || !f->face || count <= 0) return false;
  std::vector<UINT32> cps(count);
  for (CFIndex i = 0; i < count; i++) cps[i] = chars[i];
  return SUCCEEDED(f->face->GetGlyphIndices(cps.data(), (UINT32)count, glyphs));
}

static inline CGRect CTFontGetBoundingRectsForGlyphs(CTFontRef f, int, const CGGlyph *glyphs, CGRect *rects, CFIndex count) {
  CGRect total = CGRectMake(0, 0, 0, 0);
  if (!f || !f->face || count <= 0 || f->metrics.designUnitsPerEm == 0) return total;
  std::vector<DWRITE_GLYPH_METRICS> gm(count);
  if (FAILED(f->face->GetDesignGlyphMetrics(glyphs, (UINT32)count, gm.data(), FALSE))) return total;
  const float s = f->size / (float)f->metrics.designUnitsPerEm;
  for (CFIndex i = 0; i < count; i++) {
    const auto &m = gm[i];
    int iw = std::max(0, (int)m.advanceWidth - m.leftSideBearing - m.rightSideBearing);
    int ih = std::max(0, (int)m.advanceHeight - m.topSideBearing - m.bottomSideBearing);
    float ox = m.leftSideBearing * s;
    float botY = (m.verticalOriginY - ((int)m.advanceHeight - m.bottomSideBearing)) * s;
    if (rects) rects[i] = CGRectMake(ox, botY, iw * s, ih * s);
    if (i == 0 && rects) total = rects[0];
  }
  return total;
}

static inline double CTFontGetAdvancesForGlyphs(CTFontRef f, int, const CGGlyph *glyphs, CGSize *advances, CFIndex count) {
  double total = 0;
  if (!f || !f->face || count <= 0 || f->metrics.designUnitsPerEm == 0) return 0;
  std::vector<DWRITE_GLYPH_METRICS> gm(count);
  if (FAILED(f->face->GetDesignGlyphMetrics(glyphs, (UINT32)count, gm.data(), FALSE))) return 0;
  const float s = f->size / (float)f->metrics.designUnitsPerEm;
  for (CFIndex i = 0; i < count; i++) {
    double adv = gm[i].advanceWidth * s;
    if (advances) advances[i] = CGSizeMake(adv, 0);
    total += adv;
  }
  return total;
}

// ---- CTLine ----------------------------------------------------------------
struct WinCTLine : WinCFObj {
  IDWriteTextLayout *layout = nullptr;
  float width = 0;
  float baseline = 0;

  ~WinCTLine() override {
    if (layout) layout->Release();
  }
};
typedef const WinCTLine *CTLineRef;

static inline CTLineRef CTLineCreateWithAttributedString(CFAttributedStringRef attr) {
  auto *ln = new WinCTLine();
  if (!attr || !attr->font || !attr->font->format || attr->text.empty()) return ln;
  auto &G = WinCGGlobal::get();
  std::lock_guard<std::mutex> lk(G.mtx);
  if (G.dw && SUCCEEDED(G.dw->CreateTextLayout(attr->text.c_str(), (UINT32)attr->text.size(), attr->font->format, 1e6f, 1e6f, &ln->layout)) && ln->layout) {
    ln->layout->SetWordWrapping(DWRITE_WORD_WRAPPING_NO_WRAP);
    DWRITE_TEXT_METRICS tm = {};
    if (SUCCEEDED(ln->layout->GetMetrics(&tm))) ln->width = tm.widthIncludingTrailingWhitespace;
    DWRITE_LINE_METRICS lm = {};
    UINT32 nLines = 0;
    if (SUCCEEDED(ln->layout->GetLineMetrics(&lm, 1, &nLines)) && nLines > 0) ln->baseline = lm.baseline;
  }
  return ln;
}

static inline double CTLineGetTypographicBounds(CTLineRef ln, CGFloat *ascent, CGFloat *descent, CGFloat *leading) {
  if (ascent) *ascent = ln ? ln->baseline : 0;
  if (descent) *descent = 0;
  if (leading) *leading = 0;
  return ln ? ln->width : 0;
}

// ---- CGContext (Direct2D over IWICBitmap) ----------------------------------
struct WinCGContext {
  struct PathCmd {
    enum Kind { Move, Line, Quad, Close } kind;
    float x1 = 0, y1 = 0, x2 = 0, y2 = 0;
  };
  struct GState {
    D2D1::Matrix3x2F ctm = D2D1::Matrix3x2F::Identity();
    D2D1_COLOR_F fillCol = D2D1::ColorF(1, 1, 1, 1);
    D2D1_COLOR_F strokeCol = D2D1::ColorF(1, 1, 1, 1);
    float lineWidth = 1.f;
    int lineCap = kCGLineCapButt;
    int lineJoin = kCGLineJoinMiter;
    int textMode = kCGTextFill;
    int blendMode = kCGBlendModeNormal;
    float textX = 0, textY = 0;
    int clipCount = 0;
  };

  uint8_t *userData = nullptr;
  int w = 0, h = 0;
  size_t bytesPerRow = 0;
  bool isGray = false;
  bool flushed = false;

  IWICBitmap *wicBmp = nullptr;
  ID2D1RenderTarget *rt = nullptr;
  ID2D1SolidColorBrush *fillBrush = nullptr;
  ID2D1SolidColorBrush *strokeBrush = nullptr;

  GState st;
  std::vector<GState> stack;
  std::vector<PathCmd> path;

  D2D1::Matrix3x2F baseM() const { return D2D1::Matrix3x2F(1, 0, 0, -1, 0, (float)h); }
  D2D1::Matrix3x2F effM() const { return st.ctm * baseM(); }

  ID2D1SolidColorBrush *getFill() {
    if (fillBrush) fillBrush->SetColor(st.fillCol);
    return fillBrush;
  }
  ID2D1SolidColorBrush *getStroke() {
    if (strokeBrush) strokeBrush->SetColor(st.strokeCol);
    return strokeBrush;
  }
  ID2D1StrokeStyle *getStrokeStyle() const {
    auto &G = WinCGGlobal::get();
    bool rc = st.lineCap == kCGLineCapRound;
    bool rj = st.lineJoin == kCGLineJoinRound;
    if (rc && rj) return G.strokeRoundBoth;
    if (rc) return G.strokeRoundCap;
    if (rj) return G.strokeRoundJoin;
    return nullptr;
  }

  void flushToMemory() {
    if (flushed) return;
    flushed = true;
    while (!stack.empty()) {
      for (int i = 0; i < st.clipCount; i++) rt->PopAxisAlignedClip();
      st = stack.back();
      stack.pop_back();
    }
    for (int i = 0; i < st.clipCount; i++) rt->PopAxisAlignedClip();
    st.clipCount = 0;

    if (rt) rt->EndDraw();
    if (wicBmp && userData) {
      WICRect rc = {0, 0, w, h};
      IWICBitmapLock *lk = nullptr;
      if (SUCCEEDED(wicBmp->Lock(&rc, WICBitmapLockRead, &lk)) && lk) {
        UINT stride = 0, sz = 0;
        BYTE *src = nullptr;
        if (SUCCEEDED(lk->GetStride(&stride)) && SUCCEEDED(lk->GetDataPointer(&sz, &src)) && src) {
          if (isGray) {
            for (int y = 0; y < h; y++) {
              const uint8_t *srow = src + (size_t)y * stride;
              uint8_t *drow = userData + (size_t)y * bytesPerRow;
              // Extract Red channel (byte 2 of BGRA) so black(0,0,0,1) cuts cleanly to 0
              for (int x = 0; x < w; x++) drow[x] = srow[x * 4 + 2];
            }
          } else {
            for (int y = 0; y < h; y++) {
              const uint8_t *srow = src + (size_t)y * stride;
              uint8_t *drow = userData + (size_t)y * bytesPerRow;
              // Swizzle PBGRA -> PRGBA
              for (int x = 0; x < w; x++) {
                drow[x * 4 + 0] = srow[x * 4 + 2];
                drow[x * 4 + 1] = srow[x * 4 + 1];
                drow[x * 4 + 2] = srow[x * 4 + 0];
                drow[x * 4 + 3] = srow[x * 4 + 3];
              }
            }
          }
        }
        lk->Release();
      }
    }
  }

  ~WinCGContext() {
    flushToMemory();
    if (fillBrush) fillBrush->Release();
    if (strokeBrush) strokeBrush->Release();
    if (rt) rt->Release();
    if (wicBmp) wicBmp->Release();
  }
};
typedef WinCGContext *CGContextRef;

static inline void win_cg_fatal(const char *what, HRESULT hr) {
  char msg[256];
  std::snprintf(msg, sizeof(msg), "Direct2D/WIC initialization failed: %s (HRESULT 0x%08lx)", what, (unsigned long)hr);
  std::fprintf(stderr, "%s\n", msg);
  std::fflush(stderr);
  MessageBoxA(nullptr, msg, "GRIDLOCK '02 - Graphics Error", MB_OK | MB_ICONERROR);
  std::exit(1);
}

static inline CGContextRef CGBitmapContextCreate(void *data, size_t width, size_t height, size_t, size_t bytesPerRow, CGColorSpaceRef cs, uint32_t) {
  auto &G = WinCGGlobal::get();
  auto *c = new WinCGContext();
  c->userData = static_cast<uint8_t *>(data);
  c->w = (int)width;
  c->h = (int)height;
  c->bytesPerRow = bytesPerRow;
  c->isGray = cs && cs->gray;

  std::lock_guard<std::mutex> lk(G.mtx);
  if (!G.wic || !G.d2d) win_cg_fatal(!G.wic ? "IWICImagingFactory unavailable" : "ID2D1Factory unavailable", E_FAIL);
  HRESULT hr = G.wic->CreateBitmap((UINT)width, (UINT)height, GUID_WICPixelFormat32bppPBGRA, WICBitmapCacheOnDemand, &c->wicBmp);
  if (FAILED(hr) || !c->wicBmp) win_cg_fatal("IWICImagingFactory::CreateBitmap", FAILED(hr) ? hr : E_FAIL);
  D2D1_RENDER_TARGET_PROPERTIES props = D2D1::RenderTargetProperties(
      D2D1_RENDER_TARGET_TYPE_SOFTWARE, D2D1::PixelFormat(DXGI_FORMAT_B8G8R8A8_UNORM, D2D1_ALPHA_MODE_PREMULTIPLIED), 96.f, 96.f);
  hr = G.d2d->CreateWicBitmapRenderTarget(c->wicBmp, props, &c->rt);
  if (FAILED(hr) || !c->rt) win_cg_fatal("ID2D1Factory::CreateWicBitmapRenderTarget", FAILED(hr) ? hr : E_FAIL);
  c->rt->SetTextAntialiasMode(D2D1_TEXT_ANTIALIAS_MODE_GRAYSCALE);
  hr = c->rt->CreateSolidColorBrush(D2D1::ColorF(1, 1, 1, 1), &c->fillBrush);
  if (FAILED(hr) || !c->fillBrush) win_cg_fatal("CreateSolidColorBrush (fill)", FAILED(hr) ? hr : E_FAIL);
  hr = c->rt->CreateSolidColorBrush(D2D1::ColorF(1, 1, 1, 1), &c->strokeBrush);
  if (FAILED(hr) || !c->strokeBrush) win_cg_fatal("CreateSolidColorBrush (stroke)", FAILED(hr) ? hr : E_FAIL);
  c->rt->BeginDraw();
  c->rt->Clear(c->isGray ? D2D1::ColorF(0, 0, 0, 1) : D2D1::ColorF(0, 0, 0, 0));
  return c;
}

static inline void CGContextRelease(CGContextRef g) { delete g; }

static inline void CGContextSaveGState(CGContextRef g) {
  if (!g) return;
  g->stack.push_back(g->st);
  g->st.clipCount = 0;
}

static inline void CGContextRestoreGState(CGContextRef g) {
  if (!g || g->stack.empty()) return;
  if (g->rt) {
    for (int i = 0; i < g->st.clipCount; i++) g->rt->PopAxisAlignedClip();
  }
  g->st = g->stack.back();
  g->stack.pop_back();
}

static inline void CGContextTranslateCTM(CGContextRef g, CGFloat tx, CGFloat ty) {
  if (!g) return;
  g->st.ctm = D2D1::Matrix3x2F::Translation((float)tx, (float)ty) * g->st.ctm;
}

static inline void CGContextScaleCTM(CGContextRef g, CGFloat sx, CGFloat sy) {
  if (!g) return;
  g->st.ctm = D2D1::Matrix3x2F::Scale((float)sx, (float)sy) * g->st.ctm;
}

static inline void CGContextRotateCTM(CGContextRef g, CGFloat angleRad) {
  if (!g) return;
  const float c = cosf((float)angleRad), s = sinf((float)angleRad);
  // Row-vector equivalent of CCW rotation (x*c - y*s, x*s + y*c)
  D2D1::Matrix3x2F rot(c, s, -s, c, 0, 0);
  g->st.ctm = rot * g->st.ctm;
}

static inline void CGContextClipToRect(CGContextRef g, CGRect r) {
  if (!g || !g->rt) return;
  g->rt->SetTransform(g->effM());
  D2D1_RECT_F dr = D2D1::RectF((float)r.origin.x, (float)r.origin.y, (float)(r.origin.x + r.size.width), (float)(r.origin.y + r.size.height));
  g->rt->PushAxisAlignedClip(dr, D2D1_ANTIALIAS_MODE_ALIASED);
  g->st.clipCount++;
}

static inline void CGContextSetRGBFillColor(CGContextRef g, CGFloat r, CGFloat gr, CGFloat b, CGFloat a) {
  if (g) g->st.fillCol = D2D1::ColorF((float)r, (float)gr, (float)b, (float)a);
}

static inline void CGContextSetRGBStrokeColor(CGContextRef g, CGFloat r, CGFloat gr, CGFloat b, CGFloat a) {
  if (g) g->st.strokeCol = D2D1::ColorF((float)r, (float)gr, (float)b, (float)a);
}

static inline void CGContextSetGrayFillColor(CGContextRef g, CGFloat gray, CGFloat a) {
  if (g) g->st.fillCol = D2D1::ColorF((float)gray, (float)gray, (float)gray, (float)a);
}

static inline void CGContextSetLineWidth(CGContextRef g, CGFloat lw) {
  if (g) g->st.lineWidth = (float)lw;
}

static inline void CGContextSetLineCap(CGContextRef g, int cap) {
  if (g) g->st.lineCap = cap;
}

static inline void CGContextSetLineJoin(CGContextRef g, int join) {
  if (g) g->st.lineJoin = join;
}

static inline void CGContextSetBlendMode(CGContextRef g, int mode) {
  if (g) g->st.blendMode = mode;
}

static inline void CGContextSetTextDrawingMode(CGContextRef g, int mode) {
  if (g) g->st.textMode = mode;
}

static inline void CGContextSetTextMatrix(CGContextRef, CGAffineTransform) {}

static inline void CGContextSetTextPosition(CGContextRef g, CGFloat x, CGFloat y) {
  if (!g) return;
  g->st.textX = (float)x;
  g->st.textY = (float)y;
}

static inline void CGContextClearRect(CGContextRef g, CGRect r) {
  if (!g || !g->rt) return;
  g->rt->SetTransform(g->effM());
  D2D1_RECT_F dr = D2D1::RectF((float)r.origin.x, (float)r.origin.y, (float)(r.origin.x + r.size.width), (float)(r.origin.y + r.size.height));
  g->rt->PushAxisAlignedClip(dr, D2D1_ANTIALIAS_MODE_ALIASED);
  g->rt->Clear(g->isGray ? D2D1::ColorF(0, 0, 0, 1) : D2D1::ColorF(0, 0, 0, 0));
  g->rt->PopAxisAlignedClip();
}

static inline void CGContextFillRect(CGContextRef g, CGRect r) {
  if (!g || !g->rt) return;
  if (g->st.blendMode == kCGBlendModeClear) {
    CGContextClearRect(g, r);
    return;
  }
  g->rt->SetTransform(g->effM());
  D2D1_RECT_F dr = D2D1::RectF((float)r.origin.x, (float)r.origin.y, (float)(r.origin.x + r.size.width), (float)(r.origin.y + r.size.height));
  g->rt->FillRectangle(dr, g->getFill());
}

static inline void CGContextStrokeRect(CGContextRef g, CGRect r) {
  if (!g || !g->rt) return;
  g->rt->SetTransform(g->effM());
  D2D1_RECT_F dr = D2D1::RectF((float)r.origin.x, (float)r.origin.y, (float)(r.origin.x + r.size.width), (float)(r.origin.y + r.size.height));
  g->rt->DrawRectangle(dr, g->getStroke(), g->st.lineWidth, g->getStrokeStyle());
}

static inline void CGContextFillEllipseInRect(CGContextRef g, CGRect r) {
  if (!g || !g->rt) return;
  g->rt->SetTransform(g->effM());
  D2D1_ELLIPSE el = D2D1::Ellipse(D2D1::Point2F((float)(r.origin.x + r.size.width * .5), (float)(r.origin.y + r.size.height * .5)),
                                  (float)(r.size.width * .5), (float)(r.size.height * .5));
  g->rt->FillEllipse(el, g->getFill());
}

static inline void CGContextStrokeEllipseInRect(CGContextRef g, CGRect r) {
  if (!g || !g->rt) return;
  g->rt->SetTransform(g->effM());
  D2D1_ELLIPSE el = D2D1::Ellipse(D2D1::Point2F((float)(r.origin.x + r.size.width * .5), (float)(r.origin.y + r.size.height * .5)),
                                  (float)(r.size.width * .5), (float)(r.size.height * .5));
  g->rt->DrawEllipse(el, g->getStroke(), g->st.lineWidth, g->getStrokeStyle());
}

static inline void CGContextMoveToPoint(CGContextRef g, CGFloat x, CGFloat y) {
  if (g) g->path.push_back({WinCGContext::PathCmd::Move, (float)x, (float)y, 0, 0});
}
static inline void CGContextAddLineToPoint(CGContextRef g, CGFloat x, CGFloat y) {
  if (g) g->path.push_back({WinCGContext::PathCmd::Line, (float)x, (float)y, 0, 0});
}
static inline void CGContextAddQuadCurveToPoint(CGContextRef g, CGFloat cpx, CGFloat cpy, CGFloat x, CGFloat y) {
  if (g) g->path.push_back({WinCGContext::PathCmd::Quad, (float)cpx, (float)cpy, (float)x, (float)y});
}
static inline void CGContextClosePath(CGContextRef g) {
  if (g) g->path.push_back({WinCGContext::PathCmd::Close, 0, 0, 0, 0});
}

static inline ID2D1PathGeometry *win_cg_build_path(CGContextRef g, bool defaultClosed) {
  auto &G = WinCGGlobal::get();
  if (!g || !G.d2d || g->path.empty()) return nullptr;
  ID2D1PathGeometry *pg = nullptr;
  if (FAILED(G.d2d->CreatePathGeometry(&pg)) || !pg) return nullptr;
  ID2D1GeometrySink *sink = nullptr;
  if (FAILED(pg->Open(&sink)) || !sink) {
    pg->Release();
    return nullptr;
  }
  bool open = false;
  for (const auto &cmd : g->path) {
    if (cmd.kind == WinCGContext::PathCmd::Move) {
      if (open) sink->EndFigure(defaultClosed ? D2D1_FIGURE_END_CLOSED : D2D1_FIGURE_END_OPEN);
      sink->BeginFigure(D2D1::Point2F(cmd.x1, cmd.y1), defaultClosed ? D2D1_FIGURE_BEGIN_FILLED : D2D1_FIGURE_BEGIN_HOLLOW);
      open = true;
    } else if (cmd.kind == WinCGContext::PathCmd::Line) {
      if (open) sink->AddLine(D2D1::Point2F(cmd.x1, cmd.y1));
    } else if (cmd.kind == WinCGContext::PathCmd::Quad) {
      if (open) sink->AddQuadraticBezier(D2D1::QuadraticBezierSegment(D2D1::Point2F(cmd.x1, cmd.y1), D2D1::Point2F(cmd.x2, cmd.y2)));
    } else if (cmd.kind == WinCGContext::PathCmd::Close) {
      if (open) {
        sink->EndFigure(D2D1_FIGURE_END_CLOSED);
        open = false;
      }
    }
  }
  if (open) sink->EndFigure(defaultClosed ? D2D1_FIGURE_END_CLOSED : D2D1_FIGURE_END_OPEN);
  sink->Close();
  sink->Release();
  return pg;
}

static inline void CGContextFillPath(CGContextRef g) {
  if (!g || !g->rt) return;
  if (ID2D1PathGeometry *pg = win_cg_build_path(g, true)) {
    g->rt->SetTransform(g->effM());
    g->rt->FillGeometry(pg, g->getFill());
    pg->Release();
  }
  g->path.clear();
}

static inline void CGContextStrokePath(CGContextRef g) {
  if (!g || !g->rt) return;
  if (ID2D1PathGeometry *pg = win_cg_build_path(g, false)) {
    g->rt->SetTransform(g->effM());
    g->rt->DrawGeometry(pg, g->getStroke(), g->st.lineWidth, g->getStrokeStyle());
    pg->Release();
  }
  g->path.clear();
}

// ---- Text rendering (CTFontDrawGlyphs & CTLineDraw) ------------------------
static inline void CTFontDrawGlyphs(CTFontRef f, const CGGlyph *glyphs, const CGPoint *positions, size_t count, CGContextRef g) {
  if (!f || !f->face || !g || !g->rt || count == 0) return;
  DWRITE_GLYPH_RUN run = {};
  run.fontFace = f->face;
  run.fontEmSize = f->size;
  run.glyphCount = 1;
  ID2D1SolidColorBrush *br = g->getFill();
  for (size_t i = 0; i < count; i++) {
    UINT16 gid = glyphs[i];
    float adv = 0;
    DWRITE_GLYPH_OFFSET off = {0, 0};
    run.glyphIndices = &gid;
    run.glyphAdvances = &adv;
    run.glyphOffsets = &off;
    D2D1::Matrix3x2F m = D2D1::Matrix3x2F::Scale(1.f, -1.f) * D2D1::Matrix3x2F::Translation((float)positions[i].x, (float)positions[i].y) * g->effM();
    g->rt->SetTransform(m);
    g->rt->DrawGlyphRun(D2D1::Point2F(0, 0), &run, br, DWRITE_MEASURING_MODE_NATURAL);
  }
}

struct WinTextRenderer final : IDWriteTextRenderer {
  CGContextRef g;
  LONG refs = 1;

  explicit WinTextRenderer(CGContextRef ctx) : g(ctx) {}

  HRESULT STDMETHODCALLTYPE QueryInterface(REFIID riid, void **ppv) override {
    if (!ppv) return E_POINTER;
    if (riid == __uuidof(IUnknown) || riid == __uuidof(IDWritePixelSnapping) || riid == __uuidof(IDWriteTextRenderer)) {
      *ppv = this;
      AddRef();
      return S_OK;
    }
    *ppv = nullptr;
    return E_NOINTERFACE;
  }
  ULONG STDMETHODCALLTYPE AddRef() override { return InterlockedIncrement(&refs); }
  ULONG STDMETHODCALLTYPE Release() override {
    ULONG r = InterlockedDecrement(&refs);
    if (!r) delete this;
    return r;
  }

  HRESULT STDMETHODCALLTYPE IsPixelSnappingDisabled(void *, BOOL *isDisabled) override {
    *isDisabled = TRUE;
    return S_OK;
  }
  HRESULT STDMETHODCALLTYPE GetCurrentTransform(void *, DWRITE_MATRIX *m) override {
    D2D1_MATRIX_3X2_F dm;
    g->rt->GetTransform(&dm);
    *m = {dm._11, dm._12, dm._21, dm._22, dm._31, dm._32};
    return S_OK;
  }
  HRESULT STDMETHODCALLTYPE GetPixelsPerDip(void *, FLOAT *ppd) override {
    *ppd = 1.f;
    return S_OK;
  }

  HRESULT STDMETHODCALLTYPE DrawGlyphRun(void *, FLOAT baselineOriginX, FLOAT baselineOriginY, DWRITE_MEASURING_MODE mode,
                                         DWRITE_GLYPH_RUN const *glyphRun, DWRITE_GLYPH_RUN_DESCRIPTION const *, IUnknown *) override {
    if (!g || !g->rt || !glyphRun || !glyphRun->fontFace) return S_OK;
    D2D1::Matrix3x2F base = D2D1::Matrix3x2F::Scale(1.f, -1.f) * D2D1::Matrix3x2F::Translation(g->st.textX, g->st.textY) * g->effM();
    if (g->st.textMode == kCGTextFillStroke || g->st.textMode == kCGTextStroke) {
      auto &G = WinCGGlobal::get();
      ID2D1PathGeometry *pg = nullptr;
      if (G.d2d && SUCCEEDED(G.d2d->CreatePathGeometry(&pg)) && pg) {
        ID2D1GeometrySink *sink = nullptr;
        if (SUCCEEDED(pg->Open(&sink)) && sink) {
          glyphRun->fontFace->GetGlyphRunOutline(glyphRun->fontEmSize, glyphRun->glyphIndices, glyphRun->glyphAdvances, glyphRun->glyphOffsets,
                                                 glyphRun->glyphCount, glyphRun->isSideways, (glyphRun->bidiLevel & 1) != 0, sink);
          sink->Close();
          sink->Release();
          D2D1::Matrix3x2F om = D2D1::Matrix3x2F::Translation(baselineOriginX, baselineOriginY) * base;
          g->rt->SetTransform(om);
          g->rt->DrawGeometry(pg, g->getStroke(), g->st.lineWidth, g->getStrokeStyle());
          if (g->st.textMode == kCGTextFillStroke) g->rt->FillGeometry(pg, g->getFill());
        }
        pg->Release();
      }
    } else {
      g->rt->SetTransform(base);
      g->rt->DrawGlyphRun(D2D1::Point2F(baselineOriginX, baselineOriginY), glyphRun, g->getFill(), mode);
    }
    return S_OK;
  }
  HRESULT STDMETHODCALLTYPE DrawUnderline(void *, FLOAT, FLOAT, DWRITE_UNDERLINE const *, IUnknown *) override { return S_OK; }
  HRESULT STDMETHODCALLTYPE DrawStrikethrough(void *, FLOAT, FLOAT, DWRITE_STRIKETHROUGH const *, IUnknown *) override { return S_OK; }
  HRESULT STDMETHODCALLTYPE DrawInlineObject(void *, FLOAT, FLOAT, IDWriteInlineObject *, BOOL, BOOL, IUnknown *) override { return S_OK; }
};

static inline void CTLineDraw(CTLineRef ln, CGContextRef g) {
  if (!ln || !ln->layout || !g || !g->rt) return;
  WinTextRenderer renderer(g);
  ln->layout->Draw(nullptr, &renderer, 0.f, -ln->baseline);
}
