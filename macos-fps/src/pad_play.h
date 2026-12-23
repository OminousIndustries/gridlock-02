#pragma once
// A controller in the player's hands: which button is which key depends on what he is doing. Included by game.h, after Held.
// Reads no device itself, so a test can hand it any state; the window passes on what padRead() says.
struct PadPlay {
  bool was[PB_N] = {}, spent[PB_N] = {};  // spent: opened or closed a menu and does nothing more until it is let go
  int mode = -1;
  bool low = false, run = false, near_ = false;
  float again = 0, push = 0, shook = 0, snapT = 0;
  static void stick(float &x, float &y, float power) {  // dead in the middle, full before the rim
    const float l = sqrtf(x * x + y * y), k = l < .16f ? 0 : powf(sat((l - .16f) / .80f), power) / l;
    x *= k;
    y *= k;
  }
  static float trigger(float t) { return sat((t - .06f) / .90f); }
  void step(PadState p, float dt, Input &in, Held &held) {
    play(p, dt, in, held);
    ink.alt = gPad ? label : nullptr;
    ink.guide = game.mode == Game::PLAY ? Hud::guide(hero.mode, hero.veh) : game.mode == Game::REPLAY ? (int)GU_TAPE : -1;
  }
  void play(PadState p, float dt, Input &in, Held &held) {
    bool k[K_COUNT] = {}, hit[PB_N];
    if (!p.on) {
      if (gPad) held.pad(k, in), in.ax = in.ay = in.gas = in.brake = 0;
      gPad = false;
      memset(was, 0, sizeof was);
      return;
    }
    for (int i = 0; i < PB_N; i++) {
      spent[i] = p.b[i] && (spent[i] || (mode != game.mode && was[i]));
      p.b[i] &= !spent[i];
    }
    mode = game.mode;
    stick(p.lx, p.ly, 1);
    stick(p.rx, p.ry, 1.7f);
    p.lt = trigger(p.lt);
    p.rt = trigger(p.rt);
    bool used = p.lx != 0 || p.ly != 0 || p.rx != 0 || p.ry != 0 || p.lt > 0 || p.rt > 0;
    for (int i = 0; i < PB_N; i++) hit[i] = p.b[i] && !was[i], was[i] = p.b[i] || spent[i], used |= p.b[i];
    if (used) gPad = in.any = true;
    in.ax = in.ay = in.gas = in.brake = 0;
    const bool menu = game.mode == Game::TITLE || game.mode == Game::PAUSE;
    if (menu) {
      const bool map = game.mode == Game::PAUSE && front.page == Front::CHART;
      const int dx = (p.lx > .5f || p.b[PB_RIGHT]) - (p.lx < -.5f || p.b[PB_LEFT]), dy = (p.ly < -.5f || p.b[PB_DOWN]) - (p.ly > .5f || p.b[PB_UP]);
      // held down, a direction repeats
      again = dx || dy ? again + dt : 0;
      const bool beat = map || again == dt || (again > .42f && fmodf(again, .12f) < dt);
      k[K_RIGHT] = dx > 0 && beat, k[K_LEFT] = dx < 0 && beat, k[K_DOWN] = dy > 0 && beat, k[K_UP] = dy < 0 && beat;
      k[K_OK] = p.b[PB_A];
      k[K_PAUSE] = p.b[PB_B] || p.b[PB_MENU] || (map && p.b[PB_VIEW]);
      k[K_RESET] = p.b[PB_X];
      k[K_ACT] = map && p.rt > .3f;
      k[K_Q] = map && p.lt > .3f;
    } else if (game.mode == Game::REPLAY) {
      k[K_OK] = p.b[PB_A] || p.b[PB_B] || p.b[PB_Y];
      k[K_CAM] = p.b[PB_X];
      k[K_PAUSE] = p.b[PB_MENU];
    } else {
      const int m = hero.mode;
      const bool car = m == PM_CAR, bike = m == PM_BIKE, board = m == PM_BOARD, foot = !car && !bike && !board;
      const bool up = board ? sk8.st != SK_GROUND : bike && hero.veh >= 0 && gBikes[hero.veh].mode != BM_ROLL;  // in the air the buttons are tricks
      in.ax = p.lx;
      if (foot) in.ay = p.ly;
      k[K_RIGHT] = p.lx > .45f, k[K_LEFT] = p.lx < -.45f;
      k[K_UP] = p.ly > .45f, k[K_DOWN] = p.ly < -.45f;
      k[K_PAUSE] = p.b[PB_MENU];
      if (hit[PB_VIEW]) k[K_METHOD] = !up;
      k[K_OLLIE] = p.b[PB_A];
      k[K_CAM] = p.b[PB_DOWN];
      k[K_T] = k[K_5] = p.b[PB_LEFT];
      k[K_ACT] = p.b[PB_RIGHT];
      k[K_ENTER] = p.b[PB_Y];
      if (foot) {
        k[K_FIRE] = p.rt > .35f;
        k[K_AIM] = p.lt > .30f;
        k[K_RESET] = p.b[PB_X];
        k[K_HEEL] = p.b[PB_R3];
        k[K_BOARD] = p.b[PB_UP];
        if (hit[PB_B]) low = !low;
        if (hit[PB_A] || hit[PB_L3]) low = false;
        k[K_X] = low;
        if (hit[PB_L3]) run = true;
        if (p.lx * p.lx + p.ly * p.ly < .2f || p.lt > .3f) run = false;  // one click keeps him running until the stick comes back
        k[K_MANUAL] = run || (m == PM_SWIM && p.b[PB_L3]);
        for (int d : {hit[PB_RB] ? 1 : 0, hit[PB_LB] ? -1 : 0})
          if (d)
            for (int i = 1; i < WP_N; i++)
              if (const int w = (hero.weapon + d * i + WP_N * 2) % WP_N; hero.has[w]) {
                k[K_1 + w] = true;
                break;
              }
      } else {
        low = run = false;
        if (board) {
          k[K_KICK] = p.b[PB_X], k[K_HEEL] = p.b[PB_B];
          k[K_SHOVE] = up && p.b[PB_Y], k[K_ENTER] = !up && p.b[PB_Y];
          k[K_TRE] = up && p.b[PB_RB], k[K_HARD] = up && p.b[PB_LB], k[K_IMP] = up && p.b[PB_R3];
          k[K_INDY] = p.lt > .4f;
          k[K_METHOD] |= up && p.rt > .4f;
          k[K_MANUAL] = !up && p.rt > .4f;
          k[K_ACT] |= !up && p.b[PB_RB];
          k[K_BOARD] = p.b[PB_UP];
          k[K_RESET] = p.b[PB_L3];
        } else {
          if (!up) {
            in.gas = p.rt, in.brake = p.lt;
            k[K_UP] = p.rt > .05f, k[K_DOWN] = p.lt > .05f;
            k[K_V] = p.b[car ? PB_R3 : PB_LB];
            k[K_AIM] = car && p.b[PB_LB];
            k[K_FIRE] = k[K_AIM] && p.b[PB_RB];
            k[K_MUSIC] = !k[K_AIM] && p.b[PB_RB];
            if (car && hit[PB_UP]) k[hero.weapon == WP_PISTOL && hero.has[WP_SMG] ? K_4 : K_3] = true;
            k[K_RESET] = p.b[PB_X];
          } else {
            k[K_ENTER] = false;
            k[K_KICK] = p.b[PB_X], k[K_HEEL] = p.b[PB_B], k[K_SHOVE] = p.b[PB_Y];
            k[K_TRE] = p.b[PB_RB], k[K_HARD] = p.b[PB_LB], k[K_IMP] = p.b[PB_R3];
            k[K_INDY] = p.lt > .4f;
            k[K_METHOD] |= p.rt > .4f;
          }
          k[K_HORN] = p.b[PB_L3];
          if (bike && !up) k[K_MANUAL] = p.b[PB_B];
        }
      }
      look(p, dt, in);
    }
    held.pad(k, in);
    // what shakes the picture is felt in the hands
    const float s = hero.dead ? 0 : game.shown.shake;
    if (s > shook + .06f && front.shake) rumble(std::min(1.f, s * 1.6f), .3f, .16f);
    shook = s;
  }
  // The right stick. The longer it lies at the rim the faster it turns; across somebody he may shoot at it slows down, and lifting the weapon close to somebody
  // brings it onto him. A mouse needs neither.
  void look(const PadState &p, float dt, Input &in) {
    const float l = sqrtf(p.rx * p.rx + p.ry * p.ry), unit = fps.active() ? .0026f : .0032f;
    push = l > .92f ? std::min(1.f, push + dt * 2.6f) : 0;
    float vx = p.rx * (2.9f + 1.7f * push), vy = -p.ry * 1.9f;
    int npc = -1, car = -1;
    const vec3 eye = player.camEye;
    const bool gun = fps.active() && hero.weapon >= WP_PISTOL && !player.sprinting;
    near_ = gun && player.pick(eye, hero.look, 45, .9965f, npc, car) && npc >= 0;
    if (near_) vx *= .55f, vy *= .55f;
    snapT = player.aiming ? snapT + dt : 0;
    if (gun && snapT > 0 && snapT < .16f && player.pick(eye, hero.look, 35, .992f, npc, car) && npc >= 0) {
      const vec3 d = player.chestOf(npc) - eye;
      const float k = 1 - expf(-16 * dt);
      mcam.yaw = wrapPi(mcam.yaw + wrapPi(atan2f(d.z, d.x) - mcam.yaw) * k);
      mcam.pitch += (-atan2f(d.y, len(flat(d))) - mcam.pitch) * k;
    }
    in.mx += vx * dt / unit;
    in.my += vy * dt / unit;
  }

  // What stands on a keycap while the controller is in use. g: what he is doing (enum Guide), -1 in the menus. Empty: the key stays as it is.
  static std::string label(const std::string &k, int g) {
    struct L {
      const char *k, *p;
    };
    static const L ALL[] = {{"W A S D", "LS"}, {"A D", "LS"}, {"W S", "LS"}, {"MOUSE", "RS"}, {"M", "VIEW"}, {"ENTER", "A"}, {"C", "D-DOWN"}, {"E", "D-RIGHT"}, {"T", "D-LEFT"}, {"ESC", "B"}, {"P", "MENU"}},
                   FOOT[] = {{"SHIFT", "L3"}, {"SPACE", "A"}, {"F", "Y"}, {"G", "D-UP"}, {"J", "RT"}, {"CLICK", "RT"}, {"R-CLICK", "LT"}, {"R", "X"}, {"5", "D-LEFT"}, {"K", "R3"}, {"X", "B"}, {"1 2 3 4", "LB RB"}, {"6", "LB RB"}, {"1", "LB"}, {"4", "RB"}, {"Q", "LT"}},
                   BOARD[] = {{"W", "LS"}, {"S", "LS"}, {"SPACE", "A"}, {"SHIFT", "RT"}, {"G", "D-UP"}, {"F", "Y"}, {"R", "L3"}, {"E", "RB"}, {"J K L", "X B Y"}, {"N M", "LT RT"}, {"J", "X"}, {"K", "B"}, {"L", "Y"}, {"U", "RB"}, {"I", "LB"}, {"O", "R3"}, {"N", "LT"}, {"M", "RT"}},
                   BIKE[] = {{"W", "RT"}, {"S", "LT"}, {"SPACE", "A"}, {"SHIFT", "B"}, {"F", "Y"}, {"H", "L3"}, {"V", "LB"}, {"B", "RB"}, {"R", "X"}, {"J K L", "X B Y"}, {"J", "X"}, {"K", "B"}, {"L", "Y"}, {"U", "RB"}, {"I", "LB"}, {"O", "R3"}, {"N", "LT"}, {"W SPACE", "RT A"}, {"S SHIFT", "LT B"}},
                   CAR[] = {{"W", "RT"}, {"S", "LT"}, {"SPACE", "A"}, {"F", "Y"}, {"H", "L3"}, {"V", "R3"}, {"B", "RB"}, {"R", "X"}, {"R-CLICK", "LB"}, {"CLICK", "RB"}, {"3 4", "D-UP"}},
                   SWIM[] = {{"SHIFT", "L3"}, {"SPACE", "A"}}, TAPE[] = {{"Z", "X"}, {"Z C", "X"}, {"SPACE", "A"}, {"SPACE P", "A"}};
    auto in = [&](const L *a, size_t n) -> const char * {
      for (size_t i = 0; i < n; i++)
        if (k == a[i].k) return a[i].p;
      return nullptr;
    };
    const char *r = nullptr;
#define TABLE(T) in(T, sizeof T / sizeof *T)
    switch (g) {
      case GU_FOOT: r = TABLE(FOOT); break;
      case GU_BOARD: r = TABLE(BOARD); break;
      case GU_BMX:
      case GU_MOTO: r = TABLE(BIKE); break;
      case GU_CAR: r = TABLE(CAR); break;
      case GU_SWIM: r = TABLE(SWIM); break;
      case GU_TAPE: r = TABLE(TAPE); break;
    }
    if (!r) r = TABLE(ALL);
#undef TABLE
    return r ? r : "";
  }
};
static PadPlay padPlay;
