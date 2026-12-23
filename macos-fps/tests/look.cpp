// Draws the game without a window, through OpenGL or Metal. Never reads or writes the saved game.
//   look gl|metal shots DIR [w h]     the same places, hours and weather as PNG files
//   look gl|metal bench [w h]         the same camera ride along a street, times in milliseconds
#define GAME_TEST
#include "../gridlock.cpp"
#include <ImageIO/ImageIO.h>
static double ms() { return std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now().time_since_epoch()).count(); }
static GLuint fb, rb;
static int w = 1920, h = 1080;
static void png(const std::string &name) {
  std::vector<uint8_t> p((size_t)w * h * 4), q(p.size());
  glBindFramebuffer(GL_FRAMEBUFFER, fb);
  glReadPixels(0, 0, w, h, GL_RGBA, GL_UNSIGNED_BYTE, p.data());
  for (int y = 0; y < h; y++) memcpy(&q[(size_t)y * w * 4], &p[(size_t)(h - 1 - y) * w * 4], (size_t)w * 4);
  CGColorSpaceRef cs = CGColorSpaceCreateWithName(kCGColorSpaceSRGB);
  CGContextRef c = CGBitmapContextCreate(q.data(), w, h, 8, (size_t)w * 4, cs, kCGImageAlphaNoneSkipLast);
  CGImageRef im = CGBitmapContextCreateImage(c);
  CFStringRef s = CFStringCreateWithCString(nullptr, name.c_str(), kCFStringEncodingUTF8);
  CFURLRef u = CFURLCreateWithFileSystemPath(nullptr, s, kCFURLPOSIXPathStyle, false);
  CGImageDestinationRef d = CGImageDestinationCreateWithURL(u, CFSTR("public.png"), 1, nullptr);
  CGImageDestinationAddImage(d, im, nullptr);
  if (!CGImageDestinationFinalize(d)) fprintf(stderr, "cannot write %s\n", name.c_str()), exit(4);
}
static void done() {  // end of a picture
  if (gMetal) gfxPresent();
  else glFlush();
}
static bool quick = false;  // tests of rules: only every thirtieth picture is really drawn
static void step(int n) {
  for (int i = 0; i < n; i++) {
    if (static int k = 0; quick && ++k % 30) {
      const View v = game.advance(1 / 60.f);
      game.mix();
      R.lights.clear();
      viewmodel.draw(game.shown, v, true, 1 / 60.f);
      continue;
    }
    game.frame(1 / 60.f, fb, w, h, front.sceneScale(w) * R.scale);
    done();
  }
}
static void boot(bool metal) {
  if (metal) {
    if (!gfxOpen(nullptr)) _Exit(2);
  } else {
    CGLPixelFormatAttribute attr[] = {kCGLPFAOpenGLProfile, (CGLPixelFormatAttribute)0x4100, kCGLPFAAccelerated, (CGLPixelFormatAttribute)0};
    CGLPixelFormatObj f;
    GLint n;
    CGLContextObj c;
    if (CGLChoosePixelFormat(attr, &f, &n) || !f || CGLCreateContext(f, nullptr, &c) || CGLSetCurrentContext(c)) _Exit(2);
  }
  glGenFramebuffers(1, &fb);
  glBindFramebuffer(GL_FRAMEBUFFER, fb);
  glGenRenderbuffers(1, &rb);
  glBindRenderbuffer(GL_RENDERBUFFER, rb);
  glRenderbufferStorage(GL_RENDERBUFFER, GL_RGBA8, w, h);
  glFramebufferRenderbuffer(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_RENDERBUFFER, rb);
  double t = ms();
  saves.open("");
  saves.off = true;
  front.quality = getenv("QUALITY") ? atoi(getenv("QUALITY")) : 2;  // 0: 1440 wide, enlarged to the size of the picture
  R.budget = 1e9f;  // always at full size
  game.init();
  game.warm(fb, w, h, front.sceneScale(w));
  fprintf(stderr, "start %.0f ms\n", ms() - t);
  game.in = Input();
}
#ifndef LOOK_LIBRARY
int main(int argc, char **argv) {
  if (argc < 3) return 1;
  const bool metal = !strcmp(argv[1], "metal"), bench = !strcmp(argv[2], "bench");
  const std::string dir = bench ? "" : argv[3];
  if (int a = bench ? 3 : 4; argc > a + 1) w = atoi(argv[a]), h = atoi(argv[a + 1]);
  boot(metal);
  if (!bench) step(3), png(dir + "/title.png");
  game.in.hit[K_OK] = true;
  step(2);
  fps.on = false;
  R.lite = false;
  player.toFoot({-33, 0, -1}, 0);
  gEnv.rate = 0;
  if (!strcmp(argv[2], "street")) {
    // Same corner and weather for a side-by-side comparison of street materials.
    const struct { const char *name; vec3 eye, at; } views[] = {
      {"shop", {-29,1.58f,-3.6f}, {-23,1.84f,-10}},
      {"car", {-30,1.1f,-1.7f}, {-35,1.12f,-5}},
      {"block", {-39,1.65f,2}, {-18,2.4f,-7}},
    };
    for (bool rain : {false,true}) {
      gEnv.hour = rain ? 22 : 15;
      for (auto &k : views) {
        View v;
        v.eye = k.eye; v.at = k.at; v.fov = 1.05f;
        for (int i=0;i<8;i++) {
          gEnv.rain = gEnv.wet = rain ? 1.f : 0.f;
          game.advance(1 / 60.f);
          game.draw(v, 1 / 60.f, fb, w, h, 1);
          done();
        }
        png(dir + "/" + k.name + (rain ? "-rain.png" : ".png"));
      }
    }
    _Exit(0);
  }
  if (!bench) {
    static const struct { const char *n; float hour, rain, fog; } K[] = {{"day", 15, 0, 0}, {"dusk", 19.2f, 0, 0}, {"night-rain", 22, 1, 0}, {"fog", 9, 0, 1}};
    for (auto &k : K) {
      gEnv.hour = k.hour;
      for (int i = 0; i < 20; i++) gEnv.rain = gEnv.wet = k.rain, gEnv.fog = k.fog, step(1);
      png(dir + "/" + k.n + ".png");
    }
    game.in.hit[K_PAUSE] = true;
    step(30);
    png(dir + "/pause.png");
    front.openMap(true);
    step(30);
    png(dir + "/map.png");
    _Exit(0);
  }
  for (int pass = 0; pass < 2; pass++) {
    std::vector<double> cpu, all, gpu;
    gEnv.hour = pass ? 22 : 15;
    gEnv.rain = gEnv.wet = pass;
    for (int i = -60; i < 420; i++) {
      gEnv.rain = gEnv.wet = pass;
      const double a = ms();
      View v = game.advance(1 / 60.f);
      game.mix();
      const float x = -60 + std::max(0, i) * .16f;
      v = View();
      v.eye = {x, 1.7f, 6};
      v.at = v.eye + vec3{1, -.02f, .25f * sinf(i * .012f)};
      v.fov = 1.2f;
      game.draw(v, 1 / 60.f, fb, w, h, 1);
      const double b = ms();
      glFinish();
      const double c = ms();
      done();
      if (i >= 0) cpu.push_back(b - a), all.push_back(c - a), gpu.push_back(R.gpuMs);
    }
    auto q = [](std::vector<double> &v, double k) { std::sort(v.begin(), v.end()); return v[(size_t)(k * (v.size() - 1))]; };
    fprintf(stderr, "%s %s %dx%d  CPU %.2f / %.2f   GPU %.2f / %.2f   whole %.2f / %.2f   (median / 95%%, ms)\n", argv[1], pass ? "night rain" : "afternoon", R.W, R.H, q(cpu, .5), q(cpu, .95), q(gpu, .5), q(gpu, .95), q(all, .5), q(all, .95));
  }
  _Exit(0);
}
#endif
