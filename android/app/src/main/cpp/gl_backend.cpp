#define GRID_DRIVER_IMPLEMENTATION
#include "gl_backend.h"
#include <android/log.h>
#include <android/native_window_jni.h>
#include <cstring>
#include <dlfcn.h>
#include <unistd.h>

#define LOG(...) __android_log_print(ANDROID_LOG_INFO, "GridLock", __VA_ARGS__)
namespace driver {
#define GL_ENTRY(name) decltype(&::name) name = &::name;
#include "gl_calls.inc"
#undef GL_ENTRY

// libGLESv2_angle exports its own EGL implementation with an EGL_ prefix.
// Keep system EGL handles and ANGLE handles strictly separate.
#define EGL_CALLS(X)                                                           \
  X(Initialize)                                                                \
  X(ChooseConfig) X(CreateContext) X(CreateWindowSurface) X(MakeCurrent)       \
      X(QuerySurface) X(SwapBuffers) X(DestroySurface) X(DestroyContext)       \
          X(Terminate) X(GetError)
struct EglApi {
#define FIELD(n) decltype(&::egl##n) n = &::egl##n;
  EGL_CALLS(FIELD)
#undef FIELD
};
static EglApi api;
static EGLDisplay display = EGL_NO_DISPLAY;
static EGLConfig config;
static EGLContext context = EGL_NO_CONTEXT;
static EGLSurface surface = EGL_NO_SURFACE;
static bool usingVK;
// attach receives the renderer's process-lifetime drawable dimensions.
static int *drawableWidth, *drawableHeight;
static void *angle;
using PlatformDisplay = EGLDisplay (*)(EGLenum, void *, const EGLint *);
static PlatformDisplay angleDisplay;

static void useSystem() {
  api = EglApi{};
#define GL_ENTRY(name) name = &::name;
#include "gl_calls.inc"
#undef GL_ENTRY
  usingVK = false;
}
template <typename T> static bool load(T &target, const char *symbol) {
  target = reinterpret_cast<T>(dlsym(angle, symbol));
  if (!target)
    LOG("ANGLE missing %s", symbol);
  return target != nullptr;
}
static bool loadAngle() {
  // The AOSP binary has 4 KiB ELF segment alignment.
  if (sysconf(_SC_PAGESIZE) != 4096)
    return false;
  if (!angle)
    angle = dlopen("libGLESv2_angle.so", RTLD_NOW | RTLD_LOCAL);
  if (!angle) {
    LOG("ANGLE unavailable: %s", dlerror());
    return false;
  }
  if (!load(angleDisplay, "EGL_GetPlatformDisplayEXT"))
    return false;
#define LOAD_EGL(n)                                                            \
  if (!load(api.n, "EGL_" #n))                                                 \
    return false;
  EGL_CALLS(LOAD_EGL)
#undef LOAD_EGL
#define GL_ENTRY(name)                                                         \
  if (!load(name, #name))                                                      \
    return false;
#include "gl_calls.inc"
#undef GL_ENTRY
  usingVK = true;
  return true;
}
bool vulkan() { return usingVK; }
void detach() {
  if (surface == EGL_NO_SURFACE)
    return;
  api.MakeCurrent(display, EGL_NO_SURFACE, EGL_NO_SURFACE, EGL_NO_CONTEXT);
  api.DestroySurface(display, surface);
  surface = EGL_NO_SURFACE;
}
static void release() {
  detach();
  if (context != EGL_NO_CONTEXT)
    api.DestroyContext(display, context);
  if (display != EGL_NO_DISPLAY)
    api.Terminate(display);
  context = EGL_NO_CONTEXT;
  display = EGL_NO_DISPLAY;
}
static bool initialize() {
  if (usingVK) {
    constexpr EGLenum platformAngle = 0x3202;
    constexpr EGLint typeAngle = 0x3203, vulkanAngle = 0x3450;
    const EGLint attrs[] = {typeAngle, vulkanAngle, EGL_NONE};
    display = angleDisplay(platformAngle, EGL_DEFAULT_DISPLAY, attrs);
  } else
    display = eglGetDisplay(EGL_DEFAULT_DISPLAY);
  if (display == EGL_NO_DISPLAY || !api.Initialize(display, nullptr, nullptr))
    return false;
  const EGLint attrs[] = {EGL_RENDERABLE_TYPE,
                          EGL_OPENGL_ES3_BIT,
                          EGL_SURFACE_TYPE,
                          EGL_WINDOW_BIT,
                          EGL_RED_SIZE,
                          8,
                          EGL_GREEN_SIZE,
                          8,
                          EGL_BLUE_SIZE,
                          8,
                          EGL_ALPHA_SIZE,
                          8,
                          EGL_NONE};
  EGLint n = 0;
  if (!api.ChooseConfig(display, attrs, &config, 1, &n) || !n)
    return false;
  const EGLint ver[] = {EGL_CONTEXT_CLIENT_VERSION, 3, EGL_NONE};
  context = api.CreateContext(display, config, EGL_NO_CONTEXT, ver);
  return context != EGL_NO_CONTEXT;
}
static bool connectWindow(ANativeWindow *win, int &w, int &h) {
  surface = api.CreateWindowSurface(display, config, win, nullptr);
  if (surface == EGL_NO_SURFACE ||
      !api.MakeCurrent(display, surface, surface, context))
    return false;
  if (!api.QuerySurface(display, surface, EGL_WIDTH, &w) ||
      !api.QuerySurface(display, surface, EGL_HEIGHT, &h))
    return false;
  drawableWidth = &w;
  drawableHeight = &h;
  auto renderer = reinterpret_cast<const char *>(glGetString(GL_RENDERER));
  LOG("EGL %dx%d %s %s", w, h, renderer ? renderer : "unknown",
      glGetString(GL_VERSION));
  if (usingVK) {
    if (!renderer || !strstr(renderer, "Vulkan"))
      return false;
    auto ext = reinterpret_cast<const char *>(glGetString(GL_EXTENSIONS));
    if (!ext || (!strstr(ext, "GL_EXT_color_buffer_half_float") &&
                 !strstr(ext, "GL_EXT_color_buffer_float")))
      return false;
  }
  return true;
}
bool attach(JNIEnv *env, jobject view, bool requestVK, int &w, int &h) {
  detach();
  auto win = ANativeWindow_fromSurface(env, view);
  if (!win)
    return false;
  bool ok = false;
  if (context != EGL_NO_CONTEXT) {
    ok = connectWindow(win, w, h);
  } else {
    if (requestVK) {
      ok = loadAngle() && initialize() && connectWindow(win, w, h);
      if (!ok) {
        LOG("Vulkan startup unsuccessful. Falling back to GLES.");
        release();
      }
    }
    if (!ok) {
      useSystem();
      ok = initialize() && connectWindow(win, w, h);
    }
  }
  ANativeWindow_release(win);
  if (!ok)
    LOG("EGL attach failed: %x", api.GetError());
  return ok;
}
bool present() {
  if (!api.SwapBuffers(display, surface)) return false;
  // Buffer geometry changes take effect on swap, including after a resume.
  EGLint w, h;
  if (api.QuerySurface(display, surface, EGL_WIDTH, &w) &&
      api.QuerySurface(display, surface, EGL_HEIGHT, &h) && w > 0 && h > 0 &&
      (w != *drawableWidth || h != *drawableHeight)) {
    LOG("Drawable resized to %dx%d", w, h);
    *drawableWidth = w;
    *drawableHeight = h;
  }
  return true;
}
} // namespace driver
