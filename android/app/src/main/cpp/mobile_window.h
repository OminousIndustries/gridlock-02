// Only the rendering thread calls these methods. The activity sends input
// through its render queue and gives the EGL context a new surface on resume.
#include <EGL/egl.h>
#include <android/native_window_jni.h>
#include <map>
namespace phone {
static int w, h;
static bool ready = false;
static bool benchmark = false;
static int sampleIndex = 0;
static double previousSwap = 0;
static std::vector<double> intervals;

// Fixed simulation steps keep the camera path identical at different refresh
// rates.
static void measure(double t) {
  const int frame = sampleIndex++ % 480;
  if (frame == 0)
    intervals.clear();
  if (frame >= 120)
    intervals.push_back((t - previousSwap) * 1000.);
  previousSwap = t;
  if (frame != 479)
    return;
  double total = 0;
  for (double ms : intervals)
    total += ms;
  std::sort(intervals.begin(), intervals.end());
  LOG("BENCH backend=%s scene=%s size=%dx%d frames=%zu fps=%.2f median=%.2fms "
      "p95=%.2fms GL=%x",
      driver::vulkan() ? "ANGLE-Vulkan" : "GLES",
      game.mode == Game::TITLE ? "Hudson" : "street", R.W, R.H,
      intervals.size(), intervals.size() * 1000. / total, intervals[179],
      intervals[341], glGetError());
}
static Held held{};
static double last, start, fps;
static int frames;
static float stickX = 0, stickY = 0;
static double now() {
  using namespace std::chrono;
  return duration<double>(steady_clock::now().time_since_epoch()).count();
}
static bool menu() {
  return game.mode == Game::TITLE || game.mode == Game::PAUSE;
}
enum { STICK = -2, LOOK = -3, MENU = -4, MORE = -5 };
static bool expanded = false;
struct Finger {
  int key;
  float x, y;
};
static std::map<int, Finger> fingers;
struct Button {
  float x, y, width;
  int key;
  const char *label;
};
static std::vector<Button> buttons() {
  const float right = ink.W - 38;
  if (game.mode == Game::REPLAY)
    return {{right - 52, 565, 108, 53, "EXIT"},
            {right - 52, 480, 108, 8, "CAM"}};
  const bool board = hero.mode == PM_BOARD, riding = hero.veh >= 0;
  std::vector<Button> b{
      {ink.W / 2 - 175, 675, 86, 53, "II"},
      {ink.W / 2 - 76, 675, 94, 8, "CAM"},
      {ink.W / 2 + 38, 675, 114, 6, "REPLAY"},
      {ink.W / 2 + 160, 675, 110, MORE, expanded ? "LESS" : "MORE"},
      {right - 54, 607, 110, 49,
       board    ? "OLLIE"
       : riding ? "BRAKE"
                : "JUMP"},
      {right - 176, 607, 110, riding ? 4 : SRC_SHIFT,
       riding  ? "HORN"
       : board ? "MANUAL"
               : "RUN"},
      {right - 54, 512, 110, 3, riding ? "EXIT" : "RIDE"},
      {right - 176, 512, 110, 5, "BOARD"},
      {right - 54, 417, 110, 14, "USE"},
      {right - 176, 417, 110, 36, "OK"}};
  if (hero.mode == PM_BOARD) {
    b.push_back({right - 54, 322, 110, 38, "KICK"});
    b.push_back({right - 176, 322, 110, 40, "HEEL"});
  } else if (!riding) {
    b.push_back({right - 54, 322, 110, SRC_LEFT, "FIRE"});
    b.push_back({right - 176, 322, 110, SRC_RIGHT, "AIM"});
  }
  if (expanded) {
    // Extra actions mirror the key names in the original trick and mission
    // lists.
    static const int keys[] = {38, 40, 37, 32, 34, 31, 45, 46, 18, 19,
                               20, 21, 23, 7,  9,  11, 15, 4,  17, SRC_SHIFT};
    static const char *names[] = {"J", "K", "L", "U", "I", "O",    "N",
                                  "M", "1", "2", "3", "4", "5",    "X",
                                  "V", "B", "R", "H", "T", "SHIFT"};
    for (int i = 0; i < 20; i++)
      b.push_back({right - 324 - (i % 5) * 94, 230.f + (i / 5) * 88, 86,
                   keys[i], names[i]});
  }
  return b;
}
static void reset() {
  expanded = false;
  fingers.clear();
  held.none(game.in);
  front.press = front.click = false;
  stickX = stickY = 0;
}
static void moveStick(float x, float y) {
  float r = std::max(1.f, sqrtf(x * x + y * y) / 77);
  stickX = x / r;
  stickY = y / r;
  held.set(13, stickY < -20, game.in);
  held.set(1, stickY > 20, game.in);
  held.set(0, stickX < -20, game.in);
  held.set(2, stickX > 20, game.in);
}
static void touch(int action, int id, float nx, float ny) {
  if (!ready)
    return;
  if (action == 3) {
    reset();
    return;
  }
  float x = nx * ink.W, y = ny * 720;
  if (action == 0) {
    int key = LOOK;
    if (menu())
      key = MENU;
    else {
      if (hypotf(x - 310, y - 540) < 138)
        key = STICK;
      for (auto b : buttons())
        if (fabsf(b.x - x) < b.width / 2 + 4 && fabsf(b.y - y) < 42) {
          key = b.key;
          break;
        }
    }
    if (key == MORE) {
      expanded = !expanded;
      return;
    }
    for (auto &f : fingers)
      if (f.second.key == key)
        return;
    fingers[id] = {key, x, y};
    if (key == MENU) {
      front.point(nx, ny);
      front.press = true;
    } else if (key >= 0)
      held.set(key, true, game.in);
  }
  auto it = fingers.find(id);
  if (it == fingers.end())
    return;
  auto &f = it->second;
  bool up = action == 1;
  if (f.key == STICK) {
    if (up)
      moveStick(0, 0);
    else
      moveStick(x - 310, y - 540);
  } else if (f.key == LOOK) {
    game.in.mx += (x - f.x) * 1.8f;
    game.in.my += (y - f.y) * 1.8f;
  } else if (f.key == MENU) {
    front.point(nx, ny);
    if (up) {
      front.click = front.press;
      front.press = false;
    }
  } else if (up)
    held.set(f.key, false, game.in);
  f.x = x;
  f.y = y;
  if (up)
    fingers.erase(it);
}
static void overlay() {
  ink.begin(0, w, h);
  auto gold = Ink::C(Ink::CAB), paper = Ink::C(Ink::PAPER);
  if (!menu()) {
    if (game.mode == Game::PLAY) {
      ink.box(205, 435, 210, 210, 105, Ink::C(Ink::NIGHT, .42f));
      ink.box(276 + stickX, 506 + stickY, 68, 68, 34, Ink::C(Ink::CAB, .77f));
    }
    for (auto b : buttons()) {
      bool hit = b.key == MORE ? expanded : held.on[b.key];
      ink.box(b.x - b.width / 2, b.y - 36, b.width, 72, 18,
              Ink::C(hit ? Ink::CAB : Ink::NIGHT, hit ? .95f : .66f));
      ink.text(FN_CAPS, 23, b.x, b.y, hit ? Ink::C(Ink::NIGHT) : paper, b.label,
               0);
    }
  }
  if (front.showStats) {
    ink.box(ink.W / 2 - 165, 6, 330, 33, 8, Ink::C(Ink::NIGHT, .8f));
    ink.text(FN_TAPE, 17, ink.W / 2, 23, gold,
             fmt("%s  %.0f FPS  %dx%d", driver::vulkan() ? "VK/ANGLE" : "GLES",
                 fps, R.W, R.H),
             0);
  }
  ink.flush();
}
} // namespace phone
#define JNI_FN(name) extern "C" JNIEXPORT name JNICALL
JNI_FN(jint)
Java_org_gridlock_game_MainActivity_attach(JNIEnv *env, jclass, jobject view,
                                           jboolean vulkan, jboolean bench) {
  phone::benchmark = bench;
  if (!driver::attach(env, view, vulkan, phone::w, phone::h))
    return 0;
  return driver::vulkan() ? 2 : 1;
}
JNI_FN(void) Java_org_gridlock_game_MainActivity_detach(JNIEnv *, jclass) {
  driver::detach();
}
JNI_FN(void)
Java_org_gridlock_game_MainActivity_init(JNIEnv *env, jclass, jstring folder,
                                         jbyteArray font) {
  using namespace phone;
  if (ready)
    return;
  auto path = env->GetStringUTFChars(folder, nullptr);
  if (benchmark) {
    saves.off = true;
    R.setQuality(Renderer::BALANCED);
  } else
    saves.open(path);
  env->ReleaseStringUTFChars(folder, path);
  fontBytes.resize(env->GetArrayLength(font));
  env->GetByteArrayRegion(font, 0, fontBytes.size(),
                          reinterpret_cast<jbyte *>(fontBytes.data()));
  for (int i = 0; i < 26; i++)
    ink.label[i] = 'A' + i;
  game.init([](float k) {
    LOG("Loading %.1f%% GL %x", k * 100, glGetError());
    glBindFramebuffer(GL_FRAMEBUFFER, 0);
    front.loading(k, 0, phone::w, phone::h);
    driver::present();
  });
  game.in = Input();
  reset();
  snd.start();
  ready = true;
  LOG("GridLock initialized");
}
JNI_FN(void)
Java_org_gridlock_game_MainActivity_touch(JNIEnv *, jclass, jint action,
                                          jint id, jfloat x, jfloat y) {
  phone::touch(action, id, x, y);
}
JNI_FN(void)
Java_org_gridlock_game_MainActivity_key(JNIEnv *, jclass, jint src,
                                        jboolean down) {
  if (phone::ready)
    phone::held.set(src, down, game.in);
}
JNI_FN(void)
Java_org_gridlock_game_MainActivity_suspendGame(JNIEnv *, jclass,
                                                jboolean paused) {
  using namespace phone;
  if (!ready)
    return;
  reset();
  ears.away = paused;
  if (snd.unit) {
    if (paused)
      AAudioStream_requestPause(snd.unit);
    else
      AAudioStream_requestStart(snd.unit);
  }
  if (paused) {
    if (game.mode == Game::PLAY) {
      game.mode = Game::PAUSE;
      front.openPause();
    }
    if (!benchmark) {
      saves.quit();
      saves.off = false;
    }
  }
  last = start = 0;
  frames = 0;
}
JNI_FN(jint) Java_org_gridlock_game_MainActivity_frame(JNIEnv *, jclass) {
  using namespace phone;
  const double t = phone::now();
  if (!start)
    start = t;
  float dt = last ? float(t - last) : 1.f / 60;
  last = t;
  auto before = game.mode;
  if (R.quality == Renderer::AUTO && frames > 0) {
    R.gpuMs = R.gpuMs * .92f + dt * 80.f;
    R.budget = 32;
    R.pace();
  }
  if (benchmark) {
    dt = 1.f / 60;
    if (sampleIndex == 480)
      game.in.hit[K_OK] = true;
    if (sampleIndex >= 540 && sampleIndex < 880)
      game.in.down[K_UP] = true;
    else
      game.in.down[K_UP] = false;
  }
  game.frame(dt, 0, phone::w, phone::h, R.scale);
  if (before != game.mode) {
    reset();
    LOG("Game mode %d", game.mode);
  }
  overlay();
  if (!driver::present()) {
    LOG("Swap failed");
    return -1;
  }
  if (benchmark) {
    measure(phone::now());
    if (sampleIndex >= 960)
      return 1;
  }
  ++frames;
  if (t - start >= 1) {
    fps = frames / (t - start);
    frames = 0;
    start = t;
    static int reports = 0;
    if (reports++ < 6)
      LOG("Frame %.1f fps %dx%d GL %x", fps, R.W, R.H, glGetError());
  }
  if (front.quit) {
    front.quit = false;
    return 1;
  }
  return 0;
}
