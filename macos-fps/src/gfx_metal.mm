// The Metal side of gfx.h. Built with ARC.
// Conventions: every target is drawn upside down compared with Metal's habit (the vertex shader negates y), so row 0 is the bottom row as in OpenGL and all
// texture coordinates, viewports and gl_FragCoord mean the same thing in both. Only gfxPresent() turns the picture round.
#define GFX_IMPL
#define GL_SILENCE_DEPRECATION
#include "gfx.h"
#include <OpenGL/gl3ext.h>
#import <Cocoa/Cocoa.h>
#import <Metal/Metal.h>
#import <MetalFX/MetalFX.h>
#import <QuartzCore/CAMetalLayer.h>
#include <atomic>
#include <map>
#include <regex>
#include <set>
#include <string>
#include <unordered_map>
#include <vector>
using std::string;

bool gMetal = false;
#define TODO_GL(what) (fprintf(stderr, "gfx_metal: %s is not supported\n", what), abort())

// ============================================================================
//  GLSL -> Metal. A shader becomes a struct whose members are its globals and functions; that keeps its text almost as it is.
// ============================================================================
static const char *PRELUDE = R"MSL(#include <metal_stdlib>
using namespace metal;
typedef float2 vec2; typedef float3 vec3; typedef float4 vec4; typedef int2 ivec2; typedef int3 ivec3; typedef int4 ivec4; typedef uint2 uvec2; typedef uint4 uvec4; typedef float2x2 mat2; typedef float3x3 mat3; typedef float4x4 mat4;
struct T2{ texture2d<float> t; sampler s; }; struct T2U{ texture2d<uint> t; sampler s; }; struct T2A{ texture2d_array<float> t; sampler s; }; struct T2M{ texture2d_ms<float> t; sampler s; }; struct T2S{ depth2d_array<float> t; sampler s; };
template<class A,class B> inline A mod(A a,B b){ return a-b*floor(a/b); }
inline float atan(float y,float x){ return atan2(y,x); }
template<class A> inline A inversesqrt(A a){ return rsqrt(a); }
template<class A> inline auto lessThan(A a,A b){ return a<b; }
template<class A> inline auto greaterThan(A a,A b){ return a>b; }
#ifdef VERTEX
#define LOD0 ,level(0.)
#else
#define LOD0
template<class A> inline A dFdx(A a){ return dfdx(a); }
template<class A> inline A dFdy(A a){ return dfdy(a); }
#endif
inline float4 texture(T2 x,float2 p){ return x.t.sample(x.s,p LOD0); }
inline float4 texture(T2A x,float3 p){ return x.t.sample(x.s,p.xy,uint(max(p.z+.5,0.)) LOD0); }
inline float texture(T2S x,float4 p){ return x.t.sample_compare(x.s,p.xy,uint(max(p.z+.5,0.)),p.w,level(0.)); }
inline float4 textureLod(T2 x,float2 p,float l){ return x.t.sample(x.s,p,level(l)); }
inline float4 textureLod(T2A x,float3 p,float l){ return x.t.sample(x.s,p.xy,uint(max(p.z+.5,0.)),level(l)); }
inline float4 textureGrad(T2 x,float2 p,float2 a,float2 b){ return x.t.sample(x.s,p,gradient2d(a,b)); }
inline float4 textureGrad(T2A x,float3 p,float2 a,float2 b){ return x.t.sample(x.s,p.xy,uint(max(p.z+.5,0.)),gradient2d(a,b)); }
inline float4 texelFetch(T2 x,int2 p,int l){ return x.t.read(uint2(p),uint(l)); }
inline uint4 texelFetch(T2U x,int2 p,int l){ return x.t.read(uint2(p),uint(l)); }
inline float4 texelFetch(T2M x,int2 p,int k){ return x.t.read(uint2(p),uint(k)); }
inline int2 textureSize(T2 x,int l){ return int2(x.t.get_width(uint(l)),x.t.get_height(uint(l))); }
inline int2 textureSize(T2M x){ return int2(x.t.get_width(),x.t.get_height()); }
)MSL";

struct Var {
  string type, name;
  int count = 0, loc = -1;  // count: elements of an array, 0 for a plain one
  bool flat = false;
};
struct Uni {
  Var v;
  int off = 0;
};
struct Stage {
  id<MTLFunction> fn, masked;  // masked: the same with a sample mask
  std::vector<Var> in, smp;
  std::vector<Uni> uni;
  std::vector<uint8_t> data;  // values of the plain uniforms
  std::vector<int> unit;      // texture unit of each sampler
  bool cuts = false, colour = false;
};
struct Shader {
  bool vertex;
  string src, log;
  Stage st;
  bool ok = false;
};

static string swap(const string &s, const char *re, const char *to) { return std::regex_replace(s, std::regex(re), to); }
static string trim(const string &s) {
  size_t a = s.find_first_not_of(" \t\r\n"), b = s.find_last_not_of(" \t\r\n");
  return a == string::npos ? "" : s.substr(a, b - a + 1);
}
static string noComments(const string &s) {
  string o;
  for (size_t i = 0; i < s.size(); i++) {
    if (s[i] == '/' && i + 1 < s.size() && s[i + 1] == '/')
      while (i < s.size() && s[i] != '\n') i++;
    else if (s[i] == '/' && i + 1 < s.size() && s[i + 1] == '*') {
      i = std::min(s.size() - 1, s.find("*/", i) + 1);
      continue;
    }
    if (i < s.size()) o += s[i];
  }
  return o;
}
// Resolves #if and friends, because the declarations between them have to be known. Macros are handed on to the compiler.
static void preprocess(const string &s, string &macros, string &body) {
  std::set<string> def;
  std::vector<int> on{1};  // 1 taken, 0 not
  auto test = [&](string e) {
    std::smatch m;
    while (std::regex_search(e, m, std::regex(R"(defined\s*\(\s*(\w+)\s*\))"))) e = string(m.prefix()) + (def.count(m[1]) ? "1" : "0") + string(m.suffix());
    const bool any = e.find("||") != string::npos;
    if (any && e.find("&&") != string::npos) TODO_GL("#if with both && and ||");
    return any ? e.find('1') != string::npos : e.find('0') == string::npos;
  };
  size_t at = 0;
  while (at < s.size()) {
    size_t e = std::min(s.size(), s.find('\n', at));
    string l = s.substr(at, e - at), t = trim(l);
    at = e + 1;
    if (t.empty() || t[0] != '#') {
      if (on.back()) body += l + "\n";
      continue;
    }
    std::smatch m;
    if (std::regex_match(t, m, std::regex(R"(#\s*(ifdef|ifndef|if)\b(.*))"))) {
      const string x = trim(m[2]);
      on.push_back(on.back() && (m[1] == "ifdef" ? def.count(x) > 0 : m[1] == "ifndef" ? !def.count(x) : test(x)));
    } else if (std::regex_search(t, std::regex(R"(^#\s*else)"))) {
      const int k = on.back();
      on.pop_back();
      on.push_back(on.back() && !k);
    } else if (std::regex_search(t, std::regex(R"(^#\s*endif)")))
      on.pop_back();
    else if (on.back() && std::regex_search(t, m, std::regex(R"(^#\s*define\s+(\w+))"))) {
      def.insert(m[1]);
      macros += t + "\n";
    }
  }
}
static string msl(const string &t) {
  return t == "sampler2D" ? "T2" : t == "usampler2D" ? "T2U" : t == "sampler2DArray" ? "T2A" : t == "sampler2DMS" ? "T2M" : t == "sampler2DArrayShadow" ? "T2S" : t;
}
static void sizeOf(const string &t, int &size, int &align) {
  if (t == "float" || t == "int") size = align = 4;
  else if (t == "vec2") size = align = 8;
  else if (t == "vec3" || t == "vec4") size = align = 16;
  else if (t == "mat4") size = 64, align = 16;
  else TODO_GL(("uniform type " + t).c_str());
}
static string translate(const string &src, bool vertex, Stage &st) {
  string macros, text, glob, body, frame;
  preprocess(noComments(src), macros, text);
  std::vector<Var> out;
  // cut the text into declarations and functions
  int depth = 0;
  string cur;
  auto statement = [&](string s) {
    s = trim(s);
    if (s.empty() || s == ";") return;
    std::smatch m;
    if (std::regex_search(s, m, std::regex(R"(^(?:layout\s*\([^)]*\)\s*)?uniform\s+Frame\s*\{([\s\S]*)\}\s*;$)"))) {
      frame = m[1];
      return;
    }
    if (std::regex_search(s, m, std::regex(R"(^(?:layout\s*\(\s*location\s*=\s*(\d+)\s*\)\s*)?(flat\s+)?(uniform|in|out)\s+(\w+)\s+([^;(]*);$)"))) {
      const string list = m[5];
      const std::regex one(R"((\w+)\s*(?:\[\s*(\d+)\s*\])?)");
      std::sregex_iterator it(list.begin(), list.end(), one), end;
      for (; it != end; ++it) {
        Var v;
        v.type = m[4];
        v.name = (*it)[1];
        v.count = (*it)[2].matched ? stoi((*it)[2].str()) : 0;
        v.loc = m[1].matched ? stoi(m[1].str()) : -1;
        v.flat = m[2].matched;
        if (m[3] == "uniform") {
          if (v.type.find("sampler") != string::npos) st.smp.push_back(v);
          else st.uni.push_back({v, 0});
        } else
          (m[3] == "in" ? st.in : out).push_back(v);
      }
      return;
    }
    if (std::regex_search(s, m, std::regex(R"(^const\s+(\w+)\s+(\w+)\s*=)"))) {
      glob += "constant " + s.substr(6) + "\n";
      return;
    }
    body += s + "\n";
  };
  for (size_t i = 0; i < text.size(); i++) {
    const char c = text[i];
    cur += c;
    if (c == '{') depth++;
    if (c == '}') depth--;
    if (depth) continue;
    bool end = c == ';';
    if (c == '}') {
      size_t k = text.find_first_not_of(" \t\r\n", i + 1);
      end = k == string::npos || text[k] != ';';
    }
    if (end) statement(cur), cur.clear();
  }
  // the few things that are written differently
  body = swap(body, R"(\b(?:out|inout)\s+(\w+)\s+(\w+)\s*(?=[,)]))", "thread $1& $2");
  body = swap(body, R"(\bmain\b)", "main_");
  body = swap(body, R"(\bdiscard\b)", "discard_fragment()");
  std::smatch m;
  while (std::regex_search(body, m, std::regex(R"(\b(?:float|int|vec\d|ivec\d)\s*\[\s*\d*\s*\]\s*\()"))) {
    size_t a = m.position(0), b = a + m.length(0), e = b;
    for (int d = 1; d; e++) d += (body[e] == '(') - (body[e] == ')');
    const string head = body.substr(a, b - 1 - a), list = "{" + body.substr(b, e - 1 - b) + "}";  // a list used on the spot needs its type
    const size_t k = head.find('[');
    body = body.substr(0, a) + (body[e] == '[' ? "array<" + trim(head.substr(0, k)) + "," + head.substr(k + 1, head.find(']') - k - 1) + ">{" + list + "}" : list) + body.substr(e);
  }
  st.cuts = body.find("discard_fragment") != string::npos;
  st.colour = !vertex && !out.empty();

  string o = string(vertex ? "#define VERTEX\n" : "") + PRELUDE, u, mem, sig, set;
  int off = 0;
  for (auto &q : st.uni) {
    int size, align;
    sizeOf(q.v.type, size, align);
    if (q.v.count && align < 16 && q.v.type != "float" && q.v.type != "int") TODO_GL("uniform array type");
    off = (off + align - 1) / align * align;
    q.off = off;
    off += size * std::max(1, q.v.count);
    u += q.v.type + " " + q.v.name + (q.v.count ? "[" + std::to_string(q.v.count) + "]" : "") + ";";
    o += "#define " + q.v.name + " (_u->" + q.v.name + ")\n";
  }
  st.data.assign((off + 15) / 16 * 16, 0);
  if (!u.empty()) {
    mem += "constant U* _u;";
    sig += ",constant U& u_ [[buffer(28)]]";
    set += "s._u=&u_;";
  }
  string structs;
  if (!frame.empty()) {
    structs += "struct Frame{" + frame + "};\n";
    std::regex re(R"((\w+)\s*(?:\[\s*\d+\s*\])?\s*[,;])");
    for (std::sregex_iterator it(frame.begin(), frame.end(), re), end; it != end; ++it) o += "#define " + (*it)[1].str() + " (_f->" + (*it)[1].str() + ")\n";
    mem += "constant Frame* _f;";
    sig += ",constant Frame& f_ [[buffer(29)]]";
    set += "s._f=&f_;";
  }
  // The fields themselves must not be replaced by the macros above, so the structs come first.
  string head = o.substr(0, o.find("#define ", strlen(PRELUDE) + (vertex ? 15 : 0))), defs = o.substr(head.size());
  if (!u.empty()) structs += "struct U{" + u + "};\n";
  int n = 0;
  for (auto &q : st.smp) {
    const string t = msl(q.type), k = std::to_string(n++);
    const string mt = t == "T2" ? "texture2d<float>" : t == "T2U" ? "texture2d<uint>" : t == "T2A" ? "texture2d_array<float>" : t == "T2M" ? "texture2d_ms<float>" : "depth2d_array<float>";
    mem += t + " " + q.name + ";";
    sig += "," + mt + " t" + k + " [[texture(" + k + ")]],sampler s" + k + " [[sampler(" + k + ")]]";
    set += "s." + q.name + ".t=t" + k + ";s." + q.name + ".s=s" + k + ";";
  }
  st.unit.assign(st.smp.size(), 0);
  auto field = [](const Var &v) { return v.type + " " + v.name + ";"; };
  for (auto &v : st.in) mem += field(v);
  for (auto &v : out) mem += field(v);
  auto varying = [&](const std::vector<Var> &l) {
    string r = "float4 gl_Position [[position]];";
    for (auto &v : l) r += v.type + " " + v.name + " [[user(" + v.name + ")]]" + (v.flat ? " [[flat]];" : ";");
    return r;
  };
  string tail;
  if (vertex) {
    const bool clip = body.find("gl_ClipDistance") != string::npos;
    mem += "vec4 gl_Position; int gl_VertexID; float gl_ClipDistance[1];";
    structs += "struct VOut{" + varying(out) + (clip ? "float clip [[clip_distance]] [1];" : "") + "};\n";
    if (!st.in.empty()) {
      structs += "struct VIn{";
      for (auto &v : st.in) structs += v.type + " " + v.name + " [[attribute(" + std::to_string(v.loc) + ")]];";
      structs += "};\n";
      sig += ",VIn in [[stage_in]]";
      for (auto &v : st.in) set += "s." + v.name + "=in." + v.name + ";";
    }
    tail = "vertex VOut entry(uint vid [[vertex_id]]" + sig + "){ S s; s.gl_VertexID=int(vid);" + set + "s.main_(); VOut o; vec4 p=s.gl_Position; o.gl_Position=vec4(p.x,-p.y,(p.z+p.w)*.5,p.w);";
    for (auto &v : out) tail += "o." + v.name + "=s." + v.name + ";";
    tail += string(clip ? "o.clip[0]=s.gl_ClipDistance[0];" : "") + "return o; }\n";
  } else {
    mem += "vec4 gl_FragCoord;";
    structs += "struct FIn{" + varying(st.in) + "};\n";
    set += "s.gl_FragCoord=in.gl_Position;";
    for (auto &v : st.in) set += "s." + v.name + "=in." + v.name + ";";
    if (out.empty())
      tail = "fragment void entry(FIn in [[stage_in]]" + sig + "){ S s;" + set + "s.main_(); }\n";
    else {
      const string e = "(FIn in [[stage_in]]" + sig;
      structs += "struct FM{ float4 c [[color(0)]]; uint m [[sample_mask]]; };\n";
      tail = "fragment float4 entry" + e + "){ S s;" + set + "s.main_(); return s." + out[0].name + "; }\n" +
             "fragment FM masked" + e + ",constant uint& mask [[buffer(27)]]){ S s;" + set + "s.main_(); FM o; o.c=s." + out[0].name + "; o.m=mask; return o; }\n";
    }
  }
  return head + structs + defs + macros + glob + "struct S{" + mem + "\n" + body + "};\n" + tail;
}

// ============================================================================
//  OBJECTS
// ============================================================================
static const int FLIGHT = 2;  // pictures being worked on by the GPU at once; more would only add delay between the mouse and the screen
struct Buf {
  id<MTLBuffer> b;
  size_t off = 0, size = 0;
};
struct Tex {
  id<MTLTexture> t;
  GLenum target = GL_TEXTURE_2D;
  int w = 0, h = 0, d = 1, samples = 1, maxLevel = 1000;
  MTLPixelFormat f = MTLPixelFormatInvalid;
  bool used = false;  // the GPU may be reading it: new contents have to go through the command queue
  GLenum min = GL_NEAREST_MIPMAP_LINEAR, mag = GL_LINEAR, ws = GL_REPEAT, wt = GL_REPEAT;
  int aniso = 1;
  bool cmp = false;
  id<MTLSamplerState> smp;
};
struct Fbo {
  GLuint col = 0, dep = 0;
  bool colRb = false, depRb = false, clearC = false, clearD = false;
  int layer = 0;
  GLuint resolve = 0;  // where a multisampled target was last resolved to: asked for from the start, it costs no trip through memory
  float cc[4] = {};
};
struct Attr {
  bool on = false, norm = false;
  GLuint buf = 0, div = 0;
  GLint size = 4;
  GLenum type = GL_FLOAT;
  GLsizei stride = 0;
  size_t off = 0;
};
struct Vao {
  Attr a[16];
  GLuint ib = 0;
};
struct Pipe {
  id<MTLRenderPipelineState> p;
  uint32_t tex[2] = {};  // which samplers of each stage are really read
};
struct Loc {
  string name;
  int at[2] = {-1, -1};  // place in each stage's data, or index of the sampler
  bool smp = false;
};
struct Program {
  Stage st[2];
  GLuint sh[2] = {};
  std::vector<Loc> loc;
  std::unordered_map<uint64_t, Pipe> pipes;
  bool ok = false;
  string log;
};
template <class T> struct Pool {
  std::vector<T> v{T()};
  std::vector<GLuint> idle;
  T &operator[](GLuint i) { return v[i]; }
  GLuint make() {
    if (!idle.empty()) {
      GLuint i = idle.back();
      idle.pop_back();
      v[i] = T();
      return i;
    }
    v.emplace_back();
    return (GLuint)v.size() - 1;
  }
  void free(GLuint i) {
    if (!i) return;
    v[i] = T();
    idle.push_back(i);
  }
};
static Pool<Buf> bufs;
static Pool<Tex> texs, rbs;
static Pool<Fbo> fbos;
static Pool<Vao> vaos;
static std::vector<Shader> shaders(1);
static std::vector<Program> progs(1);
struct Query {
  id<MTLCommandBuffer> cb;
};
static std::vector<Query> queries(1);

static id<MTLDevice> dev;
static id<MTLCommandQueue> queue;
static CAMetalLayer *layer;
static id<MTLCommandBuffer> cb;
static id<MTLRenderCommandEncoder> enc;
static id<MTLBlitCommandEncoder> blit;
static GLuint encFb = 0;
static bool encResolves = false;
static std::atomic<double> gpuMs{0};
double gfxGpuMs() { return gpuMs; }

// Memory for what is written anew for every picture, one set for each picture in flight.
struct Heap {
  std::vector<id<MTLBuffer>> chunk;
  size_t at = 0, used = 0;
};
static Heap heaps[FLIGHT];
static int turn = 0;
static dispatch_semaphore_t gate;
static uint8_t *stream(size_t n, __strong id<MTLBuffer> &b, size_t &off) {
  Heap &h = heaps[turn];
  n = (n + 255) & ~(size_t)255;
  while (h.at < h.chunk.size() && h.used + n > h.chunk[h.at].length) h.at++, h.used = 0;
  if (h.at == h.chunk.size()) h.chunk.push_back([dev newBufferWithLength:std::max(n, (size_t)8 << 20) options:MTLResourceStorageModeShared]), h.used = 0;
  b = h.chunk[h.at];
  off = h.used;
  h.used += n;
  return (uint8_t *)b.contents + off;
}

static struct State {
  GLuint prog = 0, vao = 0, arr = 0, ubo = 0, draw = 0, read = 0, rb = 0;
  int unit = 0, unpack = 4;
  GLuint tex[32][4] = {};  // by kind of target
  bool blend = false, cull = false, depth = false, scissor = false, offset = false, clamp = false, a2c = false, mask = false, dmask = true;
  GLenum src = GL_ONE, dst = GL_ZERO, srcA = GL_ONE, dstA = GL_ZERO, front = GL_CCW, func = GL_LESS;
  GLbitfield bits = ~0u;
  float bias = 0, slope = 0, cc[4] = {}, gen[16][4];
  int vp[4] = {}, sc[4] = {};
  State() {
    for (auto &g : gen) g[0] = g[1] = g[2] = 0, g[3] = 1;
  }
} S;
static Vao zero;
static int kind(GLenum t) { return t == GL_TEXTURE_2D ? 0 : t == GL_TEXTURE_2D_ARRAY ? 1 : t == GL_TEXTURE_2D_MULTISAMPLE ? 2 : (TODO_GL("texture target"), 0); }
static Tex &bound(GLenum t) { return texs[S.tex[S.unit][kind(t)]]; }
static Tex &colOf(Fbo &f) { return f.colRb ? rbs[f.col] : texs[f.col]; }
static Tex &depOf(Fbo &f) { return f.depRb ? rbs[f.dep] : texs[f.dep]; }

// What the encoder has been told already, so that it is not told again.
static struct Told {
  id<MTLRenderPipelineState> pipe;
  uint64_t ds = ~0ull;
  int cull = -1, front = -1, clamp = -1;
  float bias = 1e30f, slope = 0;
  int vp[4] = {-1}, sc[4] = {-1};
  __unsafe_unretained id tex[2][16] = {}, smp[2][16] = {}, vb[18] = {}, ubo = nil;
  size_t vo[18] = {}, uo = ~(size_t)0;
  GLuint prog = 0;
  uint32_t mask = 0;
  bool gen = false, uni = false;
} told;
static bool uniDirty = true, genDirty = true;

// ============================================================================
//  COMMAND BUFFERS AND PASSES
// ============================================================================
static void need() {
  if (!cb) cb = [queue commandBuffer];
}
static void endEnc() {
  if (enc) {
    [enc endEncoding];
    enc = nil;
  }
  if (blit) {
    [blit endEncoding];
    blit = nil;
  }
}
// load: what is there matters. Clears that wait are done by the way a pass begins.
static void beginPass(GLuint fb, bool load) {
  endEnc();
  need();
  Fbo &f = fbos[fb];
  MTLRenderPassDescriptor *d = [MTLRenderPassDescriptor new];
  encResolves = false;
  if (f.col) {
    Tex &t = colOf(f);
    t.used = true;
    auto a = d.colorAttachments[0];
    a.texture = t.t;
    a.loadAction = f.clearC ? MTLLoadActionClear : load ? MTLLoadActionLoad : MTLLoadActionDontCare;
    a.clearColor = MTLClearColorMake(f.cc[0], f.cc[1], f.cc[2], f.cc[3]);
    a.storeAction = MTLStoreActionStore;
    if (t.samples > 1 && f.resolve && texs[f.resolve].t && texs[f.resolve].w == t.w && texs[f.resolve].h == t.h) {
      a.resolveTexture = texs[f.resolve].t;
      a.storeAction = MTLStoreActionUnknown;
      encResolves = true;
    }
  }
  if (f.dep) {
    Tex &t = depOf(f);
    t.used = true;
    auto a = d.depthAttachment;
    a.texture = t.t;
    a.slice = f.layer;
    a.loadAction = f.clearD ? MTLLoadActionClear : MTLLoadActionLoad;
    a.clearDepth = 1;
    a.storeAction = MTLStoreActionStore;
  }
  f.clearC = f.clearD = false;
  enc = [cb renderCommandEncoderWithDescriptor:d];
  encFb = fb;
  told = Told();
  uniDirty = genDirty = true;
}
// A pass that may resolve has to say in the end whether it does. If it does, nobody needs the samples any more.
static void closePass(bool resolve = false) {
  if (enc && encResolves) [enc setColorStoreAction:resolve ? MTLStoreActionMultisampleResolve : MTLStoreActionStore atIndex:0];
  encResolves = false;
  endEnc();
}
static std::vector<GLuint> waiting;  // framebuffers with a clear that no draw has carried out yet
static void flushClears(GLuint except = ~0u) {
  std::vector<GLuint> w;
  w.swap(waiting);
  for (GLuint i : w) {
    if (i == except) continue;
    Fbo &f = fbos[i];
    if (!f.clearC && !f.clearD) continue;
    closePass();
    beginPass(i, true);
    closePass();
  }
}
static id<MTLBlitCommandEncoder> blitter() {
  flushClears();
  if (enc) closePass();
  need();
  if (!blit) blit = [cb blitCommandEncoder];
  return blit;
}
static void commit(bool wait) {
  flushClears();
  closePass();
  if (!cb) return;
  [cb commit];
  if (wait) [cb waitUntilCompleted];
  cb = nil;
}
static void nextFrame() {  // hands the picture over and takes the memory of the oldest one
  need();
  dispatch_semaphore_t g = gate;
  [cb addCompletedHandler:^(id<MTLCommandBuffer> c) {
    if (c.status == MTLCommandBufferStatusError) fprintf(stderr, "gfx_metal: %s\n", c.error.localizedDescription.UTF8String);
    dispatch_semaphore_signal(g);
  }];
  commit(false);
  turn = (turn + 1) % FLIGHT;
  dispatch_semaphore_wait(gate, DISPATCH_TIME_FOREVER);
  heaps[turn].at = heaps[turn].used = 0;
}

// ============================================================================
//  WINDOW
// ============================================================================
static id<MTLRenderPipelineState> flip;
bool gfxOpen(void *view) {
  dev = MTLCreateSystemDefaultDevice();
  if (!dev || ![dev supportsFamily:MTLGPUFamilyApple7]) return false;
  queue = [dev newCommandQueue];
  gate = dispatch_semaphore_create(FLIGHT - 1);
  NSError *err = nil;
  id<MTLLibrary> lib = [dev newLibraryWithSource:@"#include <metal_stdlib>\nusing namespace metal; struct V{float4 p [[position]]; float2 q;};"
                                                  "vertex V v(uint i [[vertex_id]]){ V o; o.q=float2((i<<1)&2,i&2); o.p=float4(o.q*2.-1.,0.,1.); return o; }"
                                                  "fragment float4 f(V i [[stage_in]],texture2d<float> t [[texture(0)]]){ return float4(t.read(uint2(i.p.x,t.get_height()-1-uint(i.p.y))).rgb,1.); }"
                                         options:nil
                                           error:&err];
  if (!lib) return false;
  MTLRenderPipelineDescriptor *d = [MTLRenderPipelineDescriptor new];
  d.vertexFunction = [lib newFunctionWithName:@"v"];
  d.fragmentFunction = [lib newFunctionWithName:@"f"];
  d.colorAttachments[0].pixelFormat = MTLPixelFormatBGRA8Unorm;
  flip = [dev newRenderPipelineStateWithDescriptor:d error:&err];
  if (!flip) return false;
  if (view) {
    NSView *v = (__bridge NSView *)view;
    layer = [CAMetalLayer layer];
    layer.device = dev;
    layer.pixelFormat = MTLPixelFormatBGRA8Unorm;
    layer.framebufferOnly = YES;
    CGColorSpaceRef cs = CGColorSpaceCreateWithName(kCGColorSpaceSRGB);
    layer.colorspace = cs;
    CGColorSpaceRelease(cs);
    layer.opaque = YES;
    v.layer = layer;
    v.wantsLayer = YES;
  }
  gMetal = true;
  return true;
}
static id<MTLTexture> newTex(MTLPixelFormat f, int w, int h, int d, int levels, int samples, MTLTextureType type, bool target, bool write = false) {
  MTLTextureDescriptor *q = [MTLTextureDescriptor new];
  q.textureType = type;
  q.pixelFormat = f;
  q.width = w;
  q.height = h;
  q.arrayLength = d;
  q.mipmapLevelCount = levels;
  q.sampleCount = samples;
  q.usage = MTLTextureUsageShaderRead | (target ? MTLTextureUsageRenderTarget : 0) | (write ? MTLTextureUsageShaderWrite : 0);
  q.storageMode = target ? MTLStorageModePrivate : MTLStorageModeShared;
  id<MTLTexture> t = [dev newTextureWithDescriptor:q];
  if (!t) fprintf(stderr, "gfx_metal: no memory for a texture of %d x %d\n", w, h), exit(1);
  return t;
}
void gfxSize(int w, int h) {
  Fbo &f = fbos[0];
  if (!f.col) f.col = texs.make();
  Tex &t = texs[f.col];
  if (t.w == w && t.h == h) return;
  t.w = w;
  t.h = h;
  t.f = MTLPixelFormatRGBA8Unorm;
  t.t = newTex(t.f, w, h, 1, 1, 1, MTLTextureType2D, true, true);
  f.clearC = true;
  waiting.push_back(0);
  if (layer) {
    layer.contentsScale = NSScreen.mainScreen.backingScaleFactor;
    layer.drawableSize = CGSizeMake(w, h);
  }
}
void gfxPresent() {
  flushClears();
  closePass();
  need();
  if (id<CAMetalDrawable> d = layer ? [layer nextDrawable] : nil) {
    MTLRenderPassDescriptor *p = [MTLRenderPassDescriptor new];
    p.colorAttachments[0].texture = d.texture;
    p.colorAttachments[0].loadAction = MTLLoadActionDontCare;
    p.colorAttachments[0].storeAction = MTLStoreActionStore;
    id<MTLRenderCommandEncoder> e = [cb renderCommandEncoderWithDescriptor:p];
    [e setRenderPipelineState:flip];
    [e setFragmentTexture:texs[fbos[0].col].t atIndex:0];
    [e drawPrimitives:MTLPrimitiveTypeTriangle vertexStart:0 vertexCount:3];
    [e endEncoding];
    [cb presentDrawable:d];
  }
  nextFrame();
}
bool gfxUpscale(GLuint tex, GLuint outFb) {
  static id<MTLFXSpatialScaler> fx;
  static int have[4];
  static bool never = ![MTLFXSpatialScalerDescriptor supportsDevice:dev];
  if (never) return false;
  Tex &a = texs[tex], &b = colOf(fbos[outFb]);
  if (!(b.t.usage & MTLTextureUsageShaderWrite)) return false;
  const int want[4] = {a.w, a.h, b.w, b.h};
  if (!fx || memcmp(have, want, sizeof have)) {
    MTLFXSpatialScalerDescriptor *d = [MTLFXSpatialScalerDescriptor new];
    d.inputWidth = a.w;
    d.inputHeight = a.h;
    d.outputWidth = b.w;
    d.outputHeight = b.h;
    d.colorTextureFormat = a.f;
    d.outputTextureFormat = b.f;
    d.colorProcessingMode = MTLFXSpatialScalerColorProcessingModePerceptual;
    fx = [d newSpatialScalerWithDevice:dev];
    if (!fx) return false;
    memcpy(have, want, sizeof have);
  }
  flushClears();
  closePass();
  need();
  fx.colorTexture = a.t;
  fx.outputTexture = b.t;
  [fx encodeToCommandBuffer:cb];
  return true;
}

// ============================================================================
//  THE GL CALLS
// ============================================================================
// ---- buffers ----
void mglGenBuffers(GLsizei n, GLuint *o) { while (n--) *o++ = bufs.make(); }
void mglDeleteBuffers(GLsizei n, const GLuint *o) { while (n--) bufs.free(*o++); }
void mglBindBuffer(GLenum t, GLuint b) {
  if (t == GL_ARRAY_BUFFER) S.arr = b;
  else if (t == GL_ELEMENT_ARRAY_BUFFER) (S.vao ? vaos[S.vao] : zero).ib = b;
  else S.ubo = b;
}
void mglBindBufferBase(GLenum, GLuint, GLuint b) { S.ubo = b; }
void mglBufferData(GLenum t, GLsizeiptr n, const void *p, GLenum use) {
  Buf &b = bufs[t == GL_ARRAY_BUFFER ? S.arr : t == GL_ELEMENT_ARRAY_BUFFER ? (S.vao ? vaos[S.vao] : zero).ib : S.ubo];
  b.size = n;
  if (!n) return;
  if (use == GL_STREAM_DRAW) {
    uint8_t *o = stream(n, b.b, b.off);
    if (p) memcpy(o, p, n);
  } else {
    b.off = 0;
    b.b = p ? [dev newBufferWithBytes:p length:n options:MTLResourceStorageModeShared] : [dev newBufferWithLength:n options:MTLResourceStorageModeShared];
  }
}
void mglGenVertexArrays(GLsizei n, GLuint *o) { while (n--) *o++ = vaos.make(); }
void mglDeleteVertexArrays(GLsizei n, const GLuint *o) { while (n--) vaos.free(*o++); }
void mglBindVertexArray(GLuint v) { S.vao = v; }
void mglEnableVertexAttribArray(GLuint i) { vaos[S.vao].a[i].on = true; }
void mglVertexAttribDivisor(GLuint i, GLuint d) { vaos[S.vao].a[i].div = d; }
void mglVertexAttribPointer(GLuint i, GLint size, GLenum type, GLboolean norm, GLsizei stride, const void *off) {
  Attr &a = vaos[S.vao].a[i];
  a.buf = S.arr;
  a.size = size;
  a.type = type;
  a.norm = norm;
  a.stride = stride;
  a.off = (size_t)off;
}
void mglVertexAttrib4f(GLuint i, GLfloat x, GLfloat y, GLfloat z, GLfloat w) {
  const float v[4] = {x, y, z, w};
  if (memcmp(S.gen[i], v, 16)) memcpy(S.gen[i], v, 16), genDirty = true;
}
void mglVertexAttrib1f(GLuint i, GLfloat x) { mglVertexAttrib4f(i, x, 0, 0, 1); }

// ---- textures ----
void mglGenTextures(GLsizei n, GLuint *o) { while (n--) *o++ = texs.make(); }
void mglDeleteTextures(GLsizei n, const GLuint *o) { while (n--) texs.free(*o++); }
void mglActiveTexture(GLenum u) { S.unit = u - GL_TEXTURE0; }
void mglBindTexture(GLenum t, GLuint i) {
  S.tex[S.unit][kind(t)] = i;
  if (i) texs[i].target = t;
}
void mglTexParameteri(GLenum t, GLenum k, GLint v) {
  Tex &x = bound(t);
  x.smp = nil;
  switch (k) {
    case GL_TEXTURE_MIN_FILTER: x.min = v; break;
    case GL_TEXTURE_MAG_FILTER: x.mag = v; break;
    case GL_TEXTURE_WRAP_S: x.ws = v; break;
    case GL_TEXTURE_WRAP_T: x.wt = v; break;
    case GL_TEXTURE_MAX_LEVEL: x.maxLevel = v; break;
    case GL_TEXTURE_COMPARE_MODE: x.cmp = v != GL_NONE; break;
    case GL_TEXTURE_COMPARE_FUNC: if (v != GL_LEQUAL) TODO_GL("compare function"); break;
    default: TODO_GL("texture parameter");
  }
}
void mglTexParameterf(GLenum t, GLenum k, GLfloat v) {
  if (k != GL_TEXTURE_MAX_ANISOTROPY_EXT) TODO_GL("texture parameter");
  bound(t).aniso = (int)v;
  bound(t).smp = nil;
}
void mglPixelStorei(GLenum k, GLint v) { if (k == GL_UNPACK_ALIGNMENT) S.unpack = v; }
static id<MTLSamplerState> sampler(Tex &x) {
  if (x.smp) return x.smp;
  static NSMutableDictionary<NSString *, id<MTLSamplerState>> *all = [NSMutableDictionary new];
  NSString *k = [NSString stringWithFormat:@"%x %x %x %x %d %d %d", x.min, x.mag, x.ws, x.wt, x.aniso, x.cmp, x.maxLevel];
  if (!all[k]) {
    MTLSamplerDescriptor *d = [MTLSamplerDescriptor new];
    auto wrap = [](GLenum w) { return w == GL_REPEAT ? MTLSamplerAddressModeRepeat : MTLSamplerAddressModeClampToEdge; };
    d.sAddressMode = wrap(x.ws);
    d.tAddressMode = wrap(x.wt);
    d.minFilter = x.min == GL_LINEAR || x.min == GL_LINEAR_MIPMAP_LINEAR || x.min == GL_LINEAR_MIPMAP_NEAREST ? MTLSamplerMinMagFilterLinear : MTLSamplerMinMagFilterNearest;
    d.magFilter = x.mag == GL_LINEAR ? MTLSamplerMinMagFilterLinear : MTLSamplerMinMagFilterNearest;
    d.mipFilter = x.min == GL_LINEAR || x.min == GL_NEAREST ? MTLSamplerMipFilterNotMipmapped : x.min == GL_LINEAR_MIPMAP_LINEAR || x.min == GL_NEAREST_MIPMAP_LINEAR ? MTLSamplerMipFilterLinear : MTLSamplerMipFilterNearest;
    d.maxAnisotropy = std::max(1, std::min(16, x.aniso));
    d.lodMaxClamp = x.maxLevel;
    if (x.cmp) d.compareFunction = MTLCompareFunctionLessEqual;
    all[k] = [dev newSamplerStateWithDescriptor:d];
  }
  return x.smp = all[k];
}
static MTLPixelFormat format(GLint f) {
  switch (f) {
    case GL_RGBA8: return MTLPixelFormatRGBA8Unorm;
    case GL_SRGB8_ALPHA8: return MTLPixelFormatRGBA8Unorm_sRGB;
    case GL_RGB10_A2: return MTLPixelFormatRGB10A2Unorm;
    case GL_RGBA16: return MTLPixelFormatRGBA16Unorm;
    case GL_RGBA16F: return MTLPixelFormatRGBA16Float;
    case GL_RGBA32F: return MTLPixelFormatRGBA32Float;
    case GL_RGBA16UI: return MTLPixelFormatRGBA16Uint;
    case GL_R11F_G11F_B10F: return MTLPixelFormatRG11B10Float;
    case GL_R32F: return MTLPixelFormatR32Float;
    case GL_RG16F: return MTLPixelFormatRG16Float;
    case GL_RG8: return MTLPixelFormatRG8Unorm;
    case GL_R8: return MTLPixelFormatR8Unorm;
    case GL_DEPTH_COMPONENT24:
    case GL_DEPTH_COMPONENT32F: return MTLPixelFormatDepth32Float;
  }
  TODO_GL("texture format");
}
static int bytes(MTLPixelFormat f) {
  switch (f) {
    case MTLPixelFormatR8Unorm: return 1;
    case MTLPixelFormatRG8Unorm: return 2;
    case MTLPixelFormatRGBA16Unorm:
    case MTLPixelFormatRGBA16Uint:
    case MTLPixelFormatRGBA16Float: return 8;
    case MTLPixelFormatRGBA32Float: return 16;
    default: return 4;
  }
}
static int chain(int w, int h, int most) {
  int n = 1;
  while ((w >> n) + (h >> n) && n <= most) n++;
  return n;
}
static void put(Tex &x, int level, int layer_, int px, int py, int w, int h, GLenum type, const void *p) {
  const int bpp = bytes(x.f);
  size_t row = (size_t)w * bpp;
  std::vector<__fp16> half;
  if (x.f == MTLPixelFormatRGBA16Float) {
    if (type != GL_FLOAT) TODO_GL("half data");
    half.resize((size_t)w * h * 4);
    for (size_t i = 0; i < half.size(); i++) half[i] = (__fp16)((const float *)p)[i];
    p = half.data();
  } else
    row = (row + S.unpack - 1) / S.unpack * S.unpack;
  if (!x.used) {
    [x.t replaceRegion:MTLRegionMake2D(px, py, w, h) mipmapLevel:level slice:layer_ withBytes:p bytesPerRow:row bytesPerImage:0];
    return;
  }
  id<MTLBuffer> b;
  size_t off;
  memcpy(stream(row * h, b, off), p, row * h);
  [blitter() copyFromBuffer:b sourceOffset:off sourceBytesPerRow:row sourceBytesPerImage:row * h sourceSize:MTLSizeMake(w, h, 1) toTexture:x.t destinationSlice:layer_ destinationLevel:level destinationOrigin:MTLOriginMake(px, py, 0)];
}
// Textures get their pixels from the program; without pixels they are something to draw into, which only the depth and float formats are here.
static bool isTarget(GLint f, const void *p) { return !p && f != GL_RGBA8 && f != GL_SRGB8_ALPHA8 && f != GL_RGBA32F && f != GL_RGBA16UI && f != GL_R8; }
void mglTexImage2D(GLenum t, GLint l, GLint f, GLsizei w, GLsizei h, GLint, GLenum, GLenum type, const void *p) {
  if (l) TODO_GL("glTexImage2D of a smaller level");
  Tex &x = bound(t);
  x.f = format(f);
  x.w = w;
  x.h = h;
  x.used = false;
  x.t = newTex(x.f, w, h, 1, 1, 1, MTLTextureType2D, isTarget(f, p) || (!p && f == GL_RGBA8));
  if (p) put(x, 0, 0, 0, 0, w, h, type, p);
}
void mglTexImage3D(GLenum t, GLint l, GLint f, GLsizei w, GLsizei h, GLsizei d, GLint, GLenum, GLenum, const void *p) {
  if (p) TODO_GL("glTexImage3D with data");
  Tex &x = bound(t);
  if (l) return;  // all levels were made with the first
  x.f = format(f);
  x.w = w;
  x.h = h;
  x.d = d;
  const bool target = isTarget(f, p);
  x.t = newTex(x.f, w, h, d, target ? 1 : chain(w, h, x.maxLevel), 1, MTLTextureType2DArray, target);
}
void mglTexImage2DMultisample(GLenum t, GLsizei n, GLint f, GLsizei w, GLsizei h, GLboolean) {
  Tex &x = bound(t);
  x.f = format(f);
  x.w = w;
  x.h = h;
  x.samples = n;
  x.t = newTex(x.f, w, h, 1, 1, n, MTLTextureType2DMultisample, true);
}
void mglTexSubImage2D(GLenum t, GLint l, GLint px, GLint py, GLsizei w, GLsizei h, GLenum, GLenum type, const void *p) { put(bound(t), l, 0, px, py, w, h, type, p); }
void mglTexSubImage3D(GLenum t, GLint l, GLint px, GLint py, GLint k, GLsizei w, GLsizei h, GLsizei d, GLenum, GLenum type, const void *p) {
  if (d != 1) TODO_GL("several layers at once");
  put(bound(t), l, k, px, py, w, h, type, p);
}
void mglGenerateMipmap(GLenum t) {
  Tex &x = bound(t);
  const int n = chain(x.w, x.h, x.maxLevel);
  if (n < 2) return;
  const bool target = x.t.usage & MTLTextureUsageRenderTarget;
  if ((int)x.t.mipmapLevelCount < n) {
    id<MTLTexture> old = x.t;
    x.t = newTex(x.f, x.w, x.h, x.d, n, 1, x.t.textureType, target);
    for (int k = 0; k < x.d; k++) [blitter() copyFromTexture:old sourceSlice:k sourceLevel:0 toTexture:x.t destinationSlice:k destinationLevel:0 sliceCount:1 levelCount:1];
  }
  [blitter() generateMipmapsForTexture:x.t];
  if (!target) [blitter() optimizeContentsForGPUAccess:x.t];
  x.used = true;
}

// ---- framebuffers ----
void mglGenFramebuffers(GLsizei n, GLuint *o) { while (n--) *o++ = fbos.make(); }
void mglDeleteFramebuffers(GLsizei n, const GLuint *o) {
  for (; n--; o++) {
    if (enc && encFb == *o) closePass();
    fbos.free(*o);
  }
}
void mglBindFramebuffer(GLenum t, GLuint f) {
  if (t != GL_READ_FRAMEBUFFER) S.draw = f;
  if (t != GL_DRAW_FRAMEBUFFER) S.read = f;
}
void mglFramebufferTexture2D(GLenum, GLenum a, GLenum, GLuint t, GLint) {
  Fbo &f = fbos[S.draw];
  if (a == GL_DEPTH_ATTACHMENT) f.dep = t, f.depRb = false;
  else f.col = t, f.colRb = false;
}
void mglFramebufferTextureLayer(GLenum, GLenum a, GLuint t, GLint, GLint k) {
  if (a != GL_DEPTH_ATTACHMENT) TODO_GL("colour layers");
  fbos[S.draw].dep = t;
  fbos[S.draw].layer = k;
}
void mglGenRenderbuffers(GLsizei n, GLuint *o) { while (n--) *o++ = rbs.make(); }
void mglDeleteRenderbuffers(GLsizei n, const GLuint *o) { while (n--) rbs.free(*o++); }
void mglBindRenderbuffer(GLenum, GLuint r) { S.rb = r; }
void mglRenderbufferStorageMultisample(GLenum, GLsizei n, GLenum f, GLsizei w, GLsizei h) {
  Tex &x = rbs[S.rb];
  x.f = format(f);
  x.w = w;
  x.h = h;
  x.samples = std::max(1, n);
  x.t = newTex(x.f, w, h, 1, 1, x.samples, n > 1 ? MTLTextureType2DMultisample : MTLTextureType2D, true, n <= 1);
}
void mglRenderbufferStorage(GLenum t, GLenum f, GLsizei w, GLsizei h) { mglRenderbufferStorageMultisample(t, 1, f, w, h); }
void mglFramebufferRenderbuffer(GLenum, GLenum a, GLenum, GLuint r) {
  Fbo &f = fbos[S.draw];
  if (a == GL_DEPTH_ATTACHMENT) f.dep = r, f.depRb = true;
  else f.col = r, f.colRb = true;
}
void mglDrawBuffer(GLenum) {}
void mglReadBuffer(GLenum) {}
void mglClearColor(GLfloat r, GLfloat g, GLfloat b, GLfloat a) { S.cc[0] = r, S.cc[1] = g, S.cc[2] = b, S.cc[3] = a; }
void mglClear(GLbitfield m) {  // the whole target: the game never relies on a clear being cut by the scissor
  Fbo &f = fbos[S.draw];
  if (enc && encFb == S.draw) closePass();
  if ((m & GL_COLOR_BUFFER_BIT) && f.col) f.clearC = true, memcpy(f.cc, S.cc, sizeof f.cc);
  if ((m & GL_DEPTH_BUFFER_BIT) && f.dep) f.clearD = true;
  waiting.push_back(S.draw);
}
void mglBlitFramebuffer(GLint, GLint, GLint, GLint, GLint, GLint, GLint, GLint, GLbitfield m, GLenum) {  // whole targets of the same size only
  Fbo &a = fbos[S.read], &b = fbos[S.draw];
  if (m == GL_DEPTH_BUFFER_BIT) {
    Tex &s = depOf(a), &d = depOf(b);
    d.used = true;
    [blitter() copyFromTexture:s.t sourceSlice:a.layer sourceLevel:0 toTexture:d.t destinationSlice:b.layer destinationLevel:0 sliceCount:1 levelCount:1];
    return;
  }
  Tex &s = colOf(a), &d = colOf(b);
  if (s.samples < 2 || b.colRb) TODO_GL("this colour blit");
  d.used = true;
  if (enc && encFb == S.read && encResolves && a.resolve == b.col) return closePass(true);
  a.resolve = b.col;
  flushClears();
  closePass();
  beginPass(S.read, true);
  closePass(true);
}
void mglReadPixels(GLint x, GLint y, GLsizei w, GLsizei h, GLenum, GLenum, void *p) {
  Tex &t = colOf(fbos[S.read]);
  if (bytes(t.f) != 4) TODO_GL("reading this format");
  id<MTLBuffer> b = [dev newBufferWithLength:(size_t)w * h * 4 options:MTLResourceStorageModeShared];
  [blitter() copyFromTexture:t.t sourceSlice:0 sourceLevel:0 sourceOrigin:MTLOriginMake(x, y, 0) sourceSize:MTLSizeMake(w, h, 1) toBuffer:b destinationOffset:0 destinationBytesPerRow:(size_t)w * 4 destinationBytesPerImage:0];
  commit(true);
  memcpy(p, b.contents, (size_t)w * h * 4);
}

// ---- state ----
static void able(GLenum c, bool on) {
  switch (c) {
    case GL_BLEND: S.blend = on; break;
    case GL_CULL_FACE: S.cull = on; break;
    case GL_DEPTH_TEST: S.depth = on; break;
    case GL_SCISSOR_TEST: S.scissor = on; break;
    case GL_POLYGON_OFFSET_FILL: S.offset = on; break;
    case GL_DEPTH_CLAMP: S.clamp = on; break;
    case GL_SAMPLE_ALPHA_TO_COVERAGE: S.a2c = on; break;
    case GL_SAMPLE_MASK: S.mask = on; break;
    case GL_MULTISAMPLE:
    case GL_CLIP_DISTANCE0: break;  // follow from the target and the shader
    default: TODO_GL("glEnable of this");
  }
}
void mglEnable(GLenum c) { able(c, true); }
void mglDisable(GLenum c) { able(c, false); }
void mglDepthMask(GLboolean b) { S.dmask = b; }
void mglDepthFunc(GLenum f) { S.func = f; }
void mglFrontFace(GLenum f) { S.front = f; }
void mglPolygonOffset(GLfloat slope, GLfloat units) { S.slope = slope, S.bias = units; }
void mglBlendFuncSeparate(GLenum a, GLenum b, GLenum c, GLenum d) { S.src = a, S.dst = b, S.srcA = c, S.dstA = d; }
void mglBlendFunc(GLenum a, GLenum b) { mglBlendFuncSeparate(a, b, a, b); }
void mglSampleMaski(GLuint, GLbitfield b) { S.bits = b; }
void mglViewport(GLint x, GLint y, GLsizei w, GLsizei h) { S.vp[0] = x, S.vp[1] = y, S.vp[2] = w, S.vp[3] = h; }
void mglScissor(GLint x, GLint y, GLsizei w, GLsizei h) { S.sc[0] = x, S.sc[1] = y, S.sc[2] = w, S.sc[3] = h; }

// ---- shaders ----
GLuint mglCreateShader(GLenum t) {
  shaders.push_back({t == GL_VERTEX_SHADER});
  return (GLuint)shaders.size() - 1;
}
void mglDeleteShader(GLuint i) { shaders[i] = Shader(); }
void mglShaderSource(GLuint i, GLsizei n, const GLchar *const *s, const GLint *) {
  for (int k = 0; k < n; k++) shaders[i].src += s[k];
}
void mglCompileShader(GLuint i) {
  Shader &s = shaders[i];
  const string m = translate(s.src, s.vertex, s.st);
  if (const char *dir = getenv("GFX_DUMP")) {
    if (FILE *f = fopen((string(dir) + "/" + std::to_string(i) + ".metal").c_str(), "w")) fputs(m.c_str(), f), fclose(f);
  }
  NSError *err = nil;
  id<MTLLibrary> lib = [dev newLibraryWithSource:[NSString stringWithUTF8String:m.c_str()] options:nil error:&err];
  s.ok = lib != nil;
  if (!lib) {
    s.log = err.localizedDescription.UTF8String;
    return;
  }
  s.st.fn = [lib newFunctionWithName:@"entry"];
  if (s.st.colour) s.st.masked = [lib newFunctionWithName:@"masked"];
}
void mglGetShaderiv(GLuint i, GLenum, GLint *o) { *o = shaders[i].ok; }
void mglGetShaderInfoLog(GLuint i, GLsizei n, GLsizei *, GLchar *o) { strlcpy(o, shaders[i].log.c_str(), n); }
GLuint mglCreateProgram() {
  progs.emplace_back();
  return (GLuint)progs.size() - 1;
}
void mglAttachShader(GLuint p, GLuint s) { progs[p].st[shaders[s].vertex ? 0 : 1] = shaders[s].st; }
void mglLinkProgram(GLuint p) { progs[p].ok = true; }
void mglGetProgramiv(GLuint p, GLenum, GLint *o) { *o = progs[p].ok; }
void mglGetProgramInfoLog(GLuint, GLsizei, GLsizei *, GLchar *o) { *o = 0; }
GLuint mglGetUniformBlockIndex(GLuint, const GLchar *) { return GL_INVALID_INDEX; }
void mglUniformBlockBinding(GLuint, GLuint, GLuint) {}
void mglUseProgram(GLuint p) {
  if (S.prog != p) uniDirty = true;
  S.prog = p;
}
GLint mglGetUniformLocation(GLuint p, const GLchar *n) {
  Program &g = progs[p];
  for (size_t i = 0; i < g.loc.size(); i++)
    if (g.loc[i].name == n) return (GLint)i;
  Loc l;
  l.name = n;
  for (int k = 0; k < 2; k++) {
    for (auto &u : g.st[k].uni)
      if (u.v.name == n) l.at[k] = u.off;
    for (size_t i = 0; i < g.st[k].smp.size(); i++)
      if (g.st[k].smp[i].name == n) l.at[k] = (int)i, l.smp = true;
  }
  if (l.at[0] < 0 && l.at[1] < 0) return -1;
  g.loc.push_back(l);
  return (GLint)g.loc.size() - 1;
}
static void set(GLint l, const void *p, size_t n) {
  if (l < 0) return;
  Program &g = progs[S.prog];
  for (int k = 0; k < 2; k++)
    if (int at = g.loc[l].at[k]; at >= 0) memcpy(&g.st[k].data[at], p, n);
  uniDirty = true;
}
void mglUniform1f(GLint l, GLfloat a) { set(l, &a, 4); }
void mglUniform1i(GLint l, GLint a) {
  if (l < 0) return;
  Program &g = progs[S.prog];
  if (!g.loc[l].smp) return set(l, &a, 4);
  for (int k = 0; k < 2; k++)
    if (g.loc[l].at[k] >= 0) g.st[k].unit[g.loc[l].at[k]] = a;
}
void mglUniform2f(GLint l, GLfloat a, GLfloat b) { const float v[] = {a, b}; set(l, v, 8); }
void mglUniform3f(GLint l, GLfloat a, GLfloat b, GLfloat c) { const float v[] = {a, b, c}; set(l, v, 12); }
void mglUniform4fv(GLint l, GLsizei n, const GLfloat *v) { set(l, v, (size_t)n * 16); }
void mglUniformMatrix4fv(GLint l, GLsizei n, GLboolean, const GLfloat *v) { set(l, v, (size_t)n * 64); }

// ---- drawing ----
static MTLBlendFactor factor(GLenum f) {
  switch (f) {
    case GL_ZERO: return MTLBlendFactorZero;
    case GL_ONE: return MTLBlendFactorOne;
    case GL_SRC_ALPHA: return MTLBlendFactorSourceAlpha;
    case GL_ONE_MINUS_SRC_ALPHA: return MTLBlendFactorOneMinusSourceAlpha;
    case GL_DST_ALPHA: return MTLBlendFactorDestinationAlpha;
  }
  TODO_GL("blend factor");
}
static MTLVertexFormat vformat(const Attr &a) {
  if (a.type == GL_FLOAT) return (MTLVertexFormat)(MTLVertexFormatFloat + a.size - 1);
  if (a.type == GL_UNSIGNED_BYTE && a.size == 4 && a.norm) return MTLVertexFormatUChar4Normalized;
  if (a.type == GL_INT_2_10_10_10_REV && a.norm) return MTLVertexFormatInt1010102Normalized;
  TODO_GL("vertex format");
}
static const int GENERIC = 17;  // buffer with the constant attributes; 0..16 hold arrays
// Everything a draw needs. false: nothing would come of it.
static bool ready() {
  Program &g = progs[S.prog];
  Vao &va = vaos[S.vao];
  Fbo &f = fbos[S.draw];
  flushClears(S.draw);
  if (!enc || encFb != S.draw) {
    closePass();
    const Tex *t = f.col ? &colOf(f) : nullptr;
    const bool covers = t && g.st[0].in.empty() && !S.blend && !S.scissor && !S.depth && !g.st[1].cuts && !S.vp[0] && !S.vp[1] && S.vp[2] >= t->w && S.vp[3] >= t->h;
    beginPass(S.draw, !covers);
  }
  const Tex *col = f.col ? &colOf(f) : nullptr, *dep = f.dep ? &depOf(f) : nullptr;
  const Tex *any = col ? col : dep;
  // vertex arrays: attributes that share buffer, stride and step share a slot
  struct Slot {
    GLuint buf, div;
    int stride;
    size_t base;
  } slot[16];
  int slots = 0;
  struct {
    uint32_t a[16], s[16], rest[6];
  } key;
  memset(&key, 0, sizeof key);
  int at = 0;
  for (auto &v : g.st[0].in) {
    const Attr &a = va.a[v.loc];
    if (!a.on) {
      key.a[at++] = 0x80000000u | v.loc;
      continue;
    }
    int k = 0;
    const size_t base = a.stride ? a.off / a.stride * a.stride : 0;
    while (k < slots && !(slot[k].buf == a.buf && slot[k].div == a.div && slot[k].stride == a.stride && slot[k].base == base)) k++;
    if (k == slots) {
      slot[slots++] = {a.buf, a.div, a.stride, base};
      key.s[k] = a.stride << 1 | (a.div ? 1 : 0);
    }
    key.a[at++] = (uint32_t)vformat(a) << 20 | k << 14 | (uint32_t)(a.off - base) << 4 | v.loc;
  }
  key.rest[0] = col ? (uint32_t)col->f : 0;
  key.rest[1] = dep ? (uint32_t)dep->f : 0;
  key.rest[2] = any->samples | S.a2c << 8 | S.mask << 9 | S.blend << 10;
  if (S.blend) key.rest[3] = S.src << 16 | S.dst, key.rest[4] = S.srcA << 16 | S.dstA;
  uint64_t h = 1469598103934665603ull;
  for (size_t i = 0; i < sizeof key / 4; i++) h = (h ^ ((uint32_t *)&key)[i]) * 1099511628211ull;
  Pipe &p = g.pipes[h];
  if (!p.p) {
    MTLRenderPipelineDescriptor *d = [MTLRenderPipelineDescriptor new];
    d.vertexFunction = g.st[0].fn;
    if (g.st[1].colour || g.st[1].cuts) d.fragmentFunction = S.mask && g.st[1].masked ? g.st[1].masked : g.st[1].fn;
    MTLVertexDescriptor *vd = [MTLVertexDescriptor vertexDescriptor];
    at = 0;
    for (auto &v : g.st[0].in) {
      const uint32_t k = key.a[at++];
      auto a = vd.attributes[v.loc];
      if (k & 0x80000000u) {
        a.format = MTLVertexFormatFloat4;
        a.offset = v.loc * 16;
        a.bufferIndex = GENERIC;
        vd.layouts[GENERIC].stride = 256;
        vd.layouts[GENERIC].stepFunction = MTLVertexStepFunctionConstant;
        vd.layouts[GENERIC].stepRate = 0;
      } else {
        a.format = (MTLVertexFormat)(k >> 20);
        a.offset = k >> 4 & 1023;
        a.bufferIndex = k >> 14 & 63;
      }
    }
    for (int k = 0; k < slots; k++) {
      vd.layouts[k].stride = slot[k].stride;
      vd.layouts[k].stepFunction = slot[k].div ? MTLVertexStepFunctionPerInstance : MTLVertexStepFunctionPerVertex;
    }
    if (at) d.vertexDescriptor = vd;
    d.rasterSampleCount = any->samples;
    d.alphaToCoverageEnabled = S.a2c;
    if (dep) d.depthAttachmentPixelFormat = dep->f;
    if (col) {
      auto c = d.colorAttachments[0];
      c.pixelFormat = col->f;
      c.blendingEnabled = S.blend;
      if (S.blend) {
        c.sourceRGBBlendFactor = factor(S.src);
        c.destinationRGBBlendFactor = factor(S.dst);
        c.sourceAlphaBlendFactor = factor(S.srcA);
        c.destinationAlphaBlendFactor = factor(S.dstA);
      }
    }
    NSError *err = nil;
    MTLRenderPipelineReflection *r = nil;
    p.p = [dev newRenderPipelineStateWithDescriptor:d options:MTLPipelineOptionBindingInfo reflection:&r error:&err];
    if (!p.p) fprintf(stderr, "gfx_metal: %s\n", err.localizedDescription.UTF8String), exit(1);
    for (int s = 0; s < 2; s++)
      for (id<MTLBinding> b in s ? r.fragmentBindings : r.vertexBindings)
        if (b.type == MTLBindingTypeTexture && b.used) p.tex[s] |= 1u << b.index;
  }
  if (told.pipe != p.p) [enc setRenderPipelineState:told.pipe = p.p];
  for (int k = 0; k < slots; k++) {
    const Buf &b = bufs[slot[k].buf];
    if (!b.b) return false;
    const size_t off = b.off + slot[k].base;
    if (told.vb[k] != b.b) [enc setVertexBuffer:b.b offset:off atIndex:k];
    else if (told.vo[k] != off) [enc setVertexBufferOffset:off atIndex:k];
    told.vb[k] = b.b;
    told.vo[k] = off;
  }
  if (genDirty) {
    [enc setVertexBytes:S.gen length:sizeof S.gen atIndex:GENERIC];
    genDirty = false;
  }
  if (uniDirty || told.prog != S.prog) {
    if (auto &d = g.st[0].data; !d.empty()) [enc setVertexBytes:d.data() length:d.size() atIndex:28];
    if (auto &d = g.st[1].data; !d.empty()) [enc setFragmentBytes:d.data() length:d.size() atIndex:28];
    uniDirty = false;
    told.prog = S.prog;
  }
  if (const Buf &b = bufs[S.ubo]; S.ubo && b.b && (told.ubo != b.b || told.uo != b.off)) {
    [enc setVertexBuffer:b.b offset:b.off atIndex:29];
    [enc setFragmentBuffer:b.b offset:b.off atIndex:29];
    told.ubo = b.b;
    told.uo = b.off;
  }
  if (S.mask && told.mask != S.bits + 1) {
    [enc setFragmentBytes:&S.bits length:4 atIndex:27];
    told.mask = S.bits + 1;
  }
  for (int s = 0; s < 2; s++) {
    Stage &st = g.st[s];
    for (size_t i = 0; i < st.smp.size(); i++) {
      if (!(p.tex[s] >> i & 1)) continue;
      const string &ty = st.smp[i].type;
      Tex &x = texs[S.tex[st.unit[i]][ty == "sampler2DMS" ? 2 : ty.compare(0, 14, "sampler2DArray") == 0 ? 1 : 0]];
      if (!x.t) continue;
      x.used = true;
      id<MTLSamplerState> sm = sampler(x);
      if (told.tex[s][i] != x.t) {
        if (s) [enc setFragmentTexture:x.t atIndex:i];
        else [enc setVertexTexture:x.t atIndex:i];
        told.tex[s][i] = x.t;
      }
      if (told.smp[s][i] != sm) {
        if (s) [enc setFragmentSamplerState:sm atIndex:i];
        else [enc setVertexSamplerState:sm atIndex:i];
        told.smp[s][i] = sm;
      }
    }
  }
  const bool dt = S.depth && dep;
  const uint64_t ds = dt ? (uint64_t)S.func << 1 | S.dmask : 0;
  if (told.ds != ds) {
    static std::map<uint64_t, id<MTLDepthStencilState>> all;
    __strong id<MTLDepthStencilState> &q = all[ds];
    if (!q) {
      MTLDepthStencilDescriptor *d = [MTLDepthStencilDescriptor new];
      if (dt) {
        if (S.func != GL_LEQUAL && S.func != GL_LESS) TODO_GL("depth function");
        d.depthCompareFunction = S.func == GL_LEQUAL ? MTLCompareFunctionLessEqual : MTLCompareFunctionLess;
        d.depthWriteEnabled = S.dmask;
      }
      q = [dev newDepthStencilStateWithDescriptor:d];
    }
    [enc setDepthStencilState:q];
    told.ds = ds;
  }
  if (told.cull != S.cull) [enc setCullMode:(told.cull = S.cull) ? MTLCullModeBack : MTLCullModeNone];
  if (told.front != (int)S.front) told.front = S.front, [enc setFrontFacingWinding:S.front == GL_CCW ? MTLWindingClockwise : MTLWindingCounterClockwise];  // upside down, so the other way round
  if (told.clamp != S.clamp) [enc setDepthClipMode:(told.clamp = S.clamp) ? MTLDepthClipModeClamp : MTLDepthClipModeClip];
  const float bias = S.offset ? S.bias : 0, slope = S.offset ? S.slope : 0;
  if (told.bias != bias || told.slope != slope) [enc setDepthBias:told.bias = bias slopeScale:told.slope = slope clamp:0];
  if (memcmp(told.vp, S.vp, sizeof S.vp)) {
    memcpy(told.vp, S.vp, sizeof S.vp);
    [enc setViewport:(MTLViewport){(double)S.vp[0], (double)S.vp[1], (double)S.vp[2], (double)S.vp[3], 0, 1}];
  }
  int sc[4] = {0, 0, any->w, any->h};
  if (S.scissor) {
    const int x1 = std::min(any->w, S.sc[0] + S.sc[2]), y1 = std::min(any->h, S.sc[1] + S.sc[3]);
    sc[0] = std::max(0, S.sc[0]);
    sc[1] = std::max(0, S.sc[1]);
    sc[2] = x1 - sc[0];
    sc[3] = y1 - sc[1];
    if (sc[2] <= 0 || sc[3] <= 0) return false;
  }
  if (memcmp(told.sc, sc, sizeof sc)) {
    memcpy(told.sc, sc, sizeof sc);
    [enc setScissorRect:(MTLScissorRect){(NSUInteger)sc[0], (NSUInteger)sc[1], (NSUInteger)sc[2], (NSUInteger)sc[3]}];
  }
  return true;
}
void mglDrawArrays(GLenum, GLint first, GLsizei n) {
  if (n > 0 && ready()) [enc drawPrimitives:MTLPrimitiveTypeTriangle vertexStart:first vertexCount:n];
}
void mglMultiDrawArrays(GLenum, const GLint *first, const GLsizei *n, GLsizei k) {
  if (k <= 0 || !ready()) return;
  for (int i = 0; i < k; i++)
    if (n[i] > 0) [enc drawPrimitives:MTLPrimitiveTypeTriangle vertexStart:first[i] vertexCount:n[i]];
}
void mglDrawElementsInstanced(GLenum, GLsizei n, GLenum, const void *off, GLsizei k) {
  if (n <= 0 || k <= 0) return;
  const Buf &b = bufs[vaos[S.vao].ib];
  if (b.b && ready()) [enc drawIndexedPrimitives:MTLPrimitiveTypeTriangle indexCount:n indexType:MTLIndexTypeUInt32 indexBuffer:b.b indexBufferOffset:b.off + (size_t)off instanceCount:k];
}
void mglDrawElements(GLenum m, GLsizei n, GLenum t, const void *off) { mglDrawElementsInstanced(m, n, t, off, 1); }

// ---- the rest ----
void mglFlush() { commit(false); }
void mglFinish() { commit(true); }
void mglGenQueries(GLsizei n, GLuint *o) {
  while (n--) queries.push_back({}), *o++ = (GLuint)queries.size() - 1;
}
static GLuint asked = 0;
void mglBeginQuery(GLenum, GLuint q) {  // the time of the whole command buffer, which is the picture
  need();
  queries[asked = q].cb = cb;
}
void mglEndQuery(GLenum) { queries[asked].cb = cb; }
void mglGetQueryObjectiv(GLuint q, GLenum, GLint *o) { *o = queries[q].cb.status >= MTLCommandBufferStatusCompleted; }
void mglGetQueryObjectui64v(GLuint q, GLenum, GLuint64 *o) {
  id<MTLCommandBuffer> c = queries[q].cb;
  const double s = c.GPUEndTime - c.GPUStartTime;
  gpuMs = s * 1000;
  *o = (GLuint64)(std::max(0., s) * 1e9);
}
