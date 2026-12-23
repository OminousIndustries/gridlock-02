// ============================================================================
//  24. GAME LOOP + WINDOW
// ============================================================================

// The first M1 has half the graphics power of an M4: it starts without reflections and light shafts. Everything else gets them until pace() finds them too dear.
static bool weakChip() {
  char s[64] = {};
  size_t n = sizeof s - 1;
  sysctlbyname("machdep.cpu.brand_string", s, &n, nullptr, 0);
  return !strcmp(s, "Apple M1");
}
#include "facade.h"
struct CarPhoto {
  bool on = false, guides = true, depth = false, steering = false;
  float yaw = 0, pitch = 0, zoom = 1, lift = 0;
  int shot = 0, lens = 1;
  static int mm(int i) { return i == 0 ? 28 : i == 1 ? 50 : 85; }
  void preset(const VehS &c, int n) {
    static const float angle[] = {-40, 0, 180, 138, -90};
    vec3 nose = qrot(c.q, {1, 0, 0});
    shot = n % 5;
    yaw = atan2f(nose.z, nose.x) + angle[shot] * (PI / 180);
    pitch = shot == 0 || shot == 3 ? .125f : .03f;
    lift = 0;
    zoom = 1;
  }
  View view(const VehS &c, int id, const Input &in, float dt) {
    const auto &s = VEH[c.kind];
    if (in.hit[K_HELP]) guides = !guides;
    if (in.hit[K_CAM]) preset(c, shot + 1);
    if (in.hit[K_OLLIE]) lens = (lens + 1) % 3;
    if (in.hit[K_RESET]) depth = !depth;
    const float gain = Front::gainOf(front.gain) * 50 / mm(lens);
    int h = in.down[K_RIGHT] - in.down[K_LEFT], z = in.down[K_DOWN] - in.down[K_UP];
    if (!z && !h) steering = true;  // don't zoom on entry with the gas pedal down
    yaw = wrapPi(yaw + in.mx * gain * .0032f + (steering ? dt * h * 1.55f : 0));
    pitch = clampf(pitch + in.my * gain * (front.invert ? -.0028f : .0028f), -1.42f, 1.52f);
    if (steering) zoom = clampf(zoom + dt * z * .68f, .32f, 1.8f);
    lift = clampf(lift + dt * (in.down[K_ACT] - in.down[K_Q]), -.65f, 1.6f);
    View v;
    v.at = c.p + qrot(c.q, {0, s.cy, 0}) + vec3{0, lift, 0};
    v.fov = 2 * atanf(10.125f / mm(lens));
    vec3 d = yawDir(yaw) * cosf(pitch) + vec3{0, sinf(pitch), 0};
    float radius = len(s.half);
    float span = std::min(1.78f, (float)std::max(R.W, 1) / std::max(R.H, 1));
    float range = radius * 1.17f / sinf(atanf(tanf(v.fov * .5f) * span));
    if (shot == 1 || shot == 2) range *= .78f;
    float target = clampf(zoom * range, radius + .24f, 30);
    auto room = [&](vec3 dir) { return mcam.parked(v.at, dir, ModeCam::room(v.at, dir, target), id); };
    float dist = room(d);
    // A neighbouring car or wall can be closer than the subject's own roof.
    // Climb until the lens has room again, without changing the saved angle.
    for (float a = std::max(.15f, pitch + .15f); dist < radius + .2f && a < 1.54f; a += .2f) {
      vec3 u = yawDir(yaw) * cosf(a) + vec3{0, sinf(a), 0};
      float r = room(u);
      if (r > dist) d = u, dist = r;
    }
    v.eye = v.at + d * dist;
    v.focus = std::max(.25f, carRay(cars.v[id], v.eye, -d, dist));
    v.dof = depth ? .6f : 0;
    return v;
  }
  void paint(const VehS &c, GLuint fb, int w, int h) const {
    if (!guides) return;
    ink.begin(fb, w, h);
    auto gold = Ink::C(Ink::CAB), white = Ink::C(Ink::PAPER), film = Ink::C(Ink::NIGHT, .85f);
    const float x = ink.W / 2, y = ink.H - 36;
    ink.box(22, 20, 198, 32, 4, film);
    ink.text(FN_CAPS, 16, 34, 36, gold, fmt("PHOTO   /   %d mm", mm(lens)));
    ink.text(FN_CAPS, 14, 208, 36, white, depth ? "SOFT" : "DEEP", 1);
    float tag = ink.width(FN_CAPS, 17, VEH[c.kind].name) + 24;
    ink.box(ink.W - tag - 22, 20, tag, 32, 4, film);
    ink.text(FN_CAPS, 17, ink.W - 34, 36, white, VEH[c.kind].name, 1);
    ink.box(x - 350, y - 19, 700, 38, 5, film);
    ink.text(FN_CAPS, 15, x, y, white, "MOUSE  Orbit     W S  Zoom     Q E  Lift     C  Angle     SPACE  Lens     R  Focus     TAB  Hide     ESC  Back", 0);
    ink.flush();
  }
};

struct Game {
  CarPhoto photo;
  enum Mode { TITLE, PLAY, REPLAY, PAUSE } mode = TITLE;
  Input in;
  double acc = 0;
  Snap prev, cur, shown;
  float liveTime = 0;
  int variant = 0;
  Moment clip;
  float hour0 = 0, rain0 = 0, wet0 = 0, fog0 = 0;
  bool again = false;  // the weather to come back to; again: the same moment is shown once more
  // show is called between the stages with the share of the work that is done, so that the window can say something meanwhile.
  void init(const std::function<void(float)> &show = [](float) {}) {
    ink.init();
    R.makeNoise();
    show(.1f);
    std::thread bodies([] { gBodies.load(); });
    R.init(show);
    bodies.join();
    ui.init();
    show(.55f);
    W.init(show);
    chart.init();
    Kit().puddles();
    {
      Mesh m;
      MB b(&m);
      buildBoard(b, Kit::tBoard);
      life.boardMesh.upload(m);
    }
    W.stream({-33, 0, -1}, {0, 0, 0}, true);
    show(.75f);
    cars.init();
    show(.85f);
    bikeArt.init();
    helmetArt.init();
    show(.9f);
    life.init();
    traffic.init();
    police.init();
    missions.init();
    show(.95f);
    snd.prepare();
    sk8.respawn({-33, 0, -1}, 0);
    sk8.fade = 1;
    sk8.animate();
    for (int i = 0; i < 4; i++) tick(false);
    prev = cur;
    cam.snapTo(cur);
  }
  // One small thing of every kind in daylight, at night and in the rain, drawn behind the loading picture: the graphics driver finishes a shader when something
  // is first drawn with it, and nobody should meet that pause in the street.
  void warm(GLuint fb, int pw, int ph, float scale, const std::function<void(float)> &show = [](float) {}) {
    const Env sky = gEnv;
    const Puddle at = R.pud.empty() ? Puddle{-33, 0, 1, 1} : R.pud[0];
    View v;
    v.eye = {at.x - 5, 1.6f, at.z};
    v.at = {at.x, 1.4f, at.z};
    static const Mat mat[FM_N] = {M_METAL, M_ASPHALT, M_BRICK, M_SHOPWIN, M_SIGN, M_PANE};
    GpuMesh one[FM_N];
    for (int k = 0; k < 2 * FM_N; k++) {
      const int f = k % FM_N;
      Mesh m;
      MB b(&m);
      b.st = S(0x808080, mat[f]);
      b.quad({at.x, .3f, at.z - 1}, {at.x, .3f, at.z + 1}, {at.x, 2, at.z + 1}, {at.x, 2, at.z - 1});
      if (!one[f].vb) one[f].upload(m);
      show((k + 1.f) / (2 * FM_N));
      R.resize(std::max(64, (int)(pw * scale)), std::max(64, (int)(ph * scale)));
      gEnv.hour = k < FM_N ? 16 : 21.5f;
      gEnv.rain = gEnv.wet = k < FM_N ? 0 : 1;
      R.insts.clear();
      R.lights.clear();
      R.statics.assign(1, &one[f]);
      R.glassy = R.statics;
      R.fades.assign(1, {&one[f], .25f + k % 4 * .25f, false});
      R.fades.push_back({&one[f], k % 4 * .25f, true});
      R.inst(&one[f], mat4());
      for (R.thin = 1; R.thin < 4; R.thin++) R.inst(&one[f], mat4());
      R.thin = 0;
      R.light(v.at, {1, 1, 1}, 30);
      R.parts.assign(3, PartV());
      R.dyn.upload(m, true);
      R.render(v, v.at, fb, pw, ph);
    }
    ui.begin(pw, ph);
    ui.rect(0, 0, 1, 1, {0, 0, 0, 1});
    ui.flush(fb, pw, ph);
    ink.begin(fb, pw, ph);
    ink.box(0, 0, 1, 1, 0, {0, 0, 0, 1});
    chart.render(Chart::Eye(), 9);
    for (auto &q : one) q.free();
    R.statics.clear();
    R.glassy.clear();
    R.fades.clear();
    R.insts.clear();
    R.parts.clear();
    gEnv = sky;
    for (auto &c : R.cs) c = Renderer::Casc();
    R.roofAt = {1e9f, 0, 0};
    R.lastEye = {1e9f, 0, 0};
    for (bool &q : R.tqOn) q = false;
    R.gpuMs = 0;
    R.calm = 0;
    R.scale = 1;
    R.lite = weakChip();  // as if nothing had happened
  }
  // A number that is none spreads to everything it touches. A car or a passer-by who has caught one is gone; the player is put back where he was well a moment
  // ago.
  static bool fine(vec3 p) { return fabsf(p.x) + fabsf(p.y) + fabsf(p.z) < 2e4f; }  // false for NaN as well
  void sane() {
    static vec3 well{-33, 0, -1};
    static int n = 0;
    bool lost = false;
    for (auto &c : cars.v)
      if (c.on && !(fine(c.p) && fine(c.v) && fine(c.w) && fabsf(c.q.x) + fabsf(c.q.y) + fabsf(c.q.z) + fabsf(c.q.w) < 9)) {
        lost |= hero.veh == c.id;
        cars.remove(c.id);
      }
    for (auto &q : life.npc)
      if (q.on && !(fine(q.p) && fine(q.v))) q.on = false;
    if (lost || !(fine(hero.p) && fine(hero.v) && fabsf(hero.yaw) < 1e4f) ||
        (hero.mode == PM_BOARD && !(fine(sk8.pos) && fine(sk8.vel) && fabsf(sk8.yaw) < 1e4f))) {
      player.toFoot(Player::freeNear(well, well.y + 1), 0);
      player.board = true;
    } else if (++n % 60 == 0 && hero.mode != PM_RAGDOLL)
      well = hero.p;
  }
  // Cars that were the traffic's, a job's, a lot's or a police unit's and are nobody's now. The traffic takes them away once they are out of sight; else every
  // one would stand about for ever in the place of another, and after hours of play the streets are empty.
  void nobodys() {
    static uint32_t had[VEH_MAX];
    static int n = 0;
    if (++n % 120) return;
    for (auto &c : cars.v) {
      if (!c.on) continue;
      if (traffic.slot[c.id]) had[c.id] = c.gen;
      if (traffic.slot[c.id] || c.id == hero.veh || c.id == player.target) continue;
      bool own = missions.gift.i == c.id && missions.gift.gen == c.gen;
      auto is = [&](int car, uint32_t gen) { own |= car == c.id && gen == c.gen; };
      for (auto &q : police.u)
        if (q.on) is(q.car, q.gen);
      for (auto &q : missions.car) is(q.i, q.gen);
      for (auto &q : lots.held) is(q.car, q.gen);
      if (own) {
        had[c.id] = c.gen;
        continue;
      }
      if (had[c.id] != c.gen) continue;
      c.mission = false;
      if (c.driver == DR_PLAYER) c.driver = DR_NONE;
      if (c.driver > DR_PLAYER) {
        c.driver = DR_CIVIL;
        if (traffic.adopt(c.id, true)) continue;
        c.in = VehCtl();
        c.in.brk = 1;
      }
      for (auto &q : traffic.stray) is(q.car, q.gen);
      if (!own) traffic.stray.push_back({c.id, c.gen, gTime});
    }
  }
  // One 120 Hz step of the whole world.
  void tick(bool control) {
    Input none;
    const Input &k = control && !missions.keys(in) ? in : none;
    static double clock = 0;
    if ((float)clock != gTime) clock = gTime;
    clock += DT;
    gTime = (float)clock;
    gEnv.hour = fmodf(gEnv.hour + gEnv.rate * DT / 60, 24.f);
    {  // midnight rolled over: a new day, a new challenge
      static float prevH = 17.1f;
      if (prevH > 20.f && gEnv.hour < 6.f) gDay++;
      prevH = gEnv.hour;
      chalTick();
    }
    gEvents.flip();
    if (mode == PLAY) for (const Event &e : gEvents.last) breakFront(e);
    gDash.blips.clear();
    hero.look = norm(hero.mode == PM_BOARD ? yawDir(cam.yaw) : fps.active() ? fps.dir(mcam.yaw, mcam.pitch) : yawDir(mcam.yaw) + vec3{0, -sinf(mcam.pitch), 0});
    fps.step(DT);
    viewmodel.animateCases(DT);
    stuntStep(DT);
    player.lastPose=&cur;
    player.step(k, DT);
    if (hero.mode == PM_BOARD) {
      sk8.step(k);
      hero.p = sk8.pos;
      hero.v = sk8.vel;
      hero.yaw = sk8.yaw;
      if (sk8.towCan >= 0)
        gDash.hint("[E] Grab the bumper", .25f);
      else if (sk8.tow >= 0 && sk8.towT < 4)
        gDash.hint("[A] [D] Swing, [SPACE] jump, [E] let go", .25f);
    }
    vec3 home = hero.p;
    if (mode == TITLE) hero.p = front.focus;  // on the title the city lives where the camera flies
    traffic.step(DT, hero.p);
    lots.step(hero.p);
    police.step(DT);
    cars.step(DT);
    int h = life.step(DT, hero.p, hero.v, hero.mode == PM_BOARD && sk8.st == SK_BAIL);
    if (h >= 0 && hero.mode == PM_BOARD) {
      sk8.bump(flat(life.npc[h].p - sk8.pos));
    }
    if (mode == TITLE)
      hero.p = home;
    else
      front.tally.step(DT);
    missions.step(DT);
    nobodys();
    sane();
    prev = cur;
    cur = Snap();
    cur.t = gTime;
    cur.hour = gEnv.hour;
    if (hero.mode == PM_BOARD) sk8.write(cur);
    player.write(cur);
    cars.write(cur);
    life.write(cur);
    police.write(cur);
    recd.push(cur);
    fx.step(cur, DT);
  }
  // Hands the audio thread everything that can be heard from the camera at this moment (45h_ears).
  void mix() {
    const bool rp = mode == REPLAY && replay.on, brd = shown.mode == PM_BOARD;
    const vec3 eye = rp ? replay.eye : brd ? cam.eye : mcam.oldEye;
    ears.title = mode == TITLE;
    ears.hear(shown, eye,
              rp    ? replay.at - eye
              : brd ? yawDir(cam.yaw)
                    : mcam.oldAt - eye,
              rp, mode == PAUSE || photo.on, rp && replay.cur < replay.shots.size() ? replay.shots[replay.cur].speed : 1, [](int i) { return life.npc[i].look.fem; });
  }
  float wantRep = 0;
  void startReplay() {
    if (mode != REPLAY && hero.mode == PM_BOARD && sk8.st != SK_GROUND && sk8.st != SK_BAIL) return;
    if (mode != REPLAY) {
      const Moment *b = moments.best();
      again = b && b->id == clip.id;
      clip = b ? *b : moments.ride();
    } else
      again = true;
    if (clip.beat.empty() && !clip.trick) return;
    variant = again ? variant + 1 : (int)replay.started + 1;
    W.hold = true;
    W.stream(recd.head(clip.trick ? clip.rec.t0 : clip.beat[0].t).pos, {0, 0, 0}, true);  // the place may have been left behind
    if (!replay.start(clip, variant)) {
      if (mode == REPLAY) endReplay();
      W.hold = false;
      return;
    }
    if (mode != REPLAY) {
      liveTime = gTime;
      hour0 = gEnv.hour;
      rain0 = gEnv.rain;
      wet0 = gEnv.wet;
      fog0 = gEnv.fog;
    }
    mode = REPLAY;
    snd.play(SX_TAPE, .8f);
  }
  void endReplay() {
    replay.on = false;
    mode = PLAY;
    W.hold = false;
    gTime = liveTime;
    gEnv.hour = hour0;
    gEnv.rain = rain0;
    gEnv.wet = wet0;
    gEnv.fog = fog0;
    for (auto &q : R.rip) q.w = 0;
    fx.step(cur, 1e-4f);
    snd.play(SX_TAPE, .5f, 0, 1.2f);
    acc = 0;
    hud.t = 0;
  }
  // Keys that act on the game itself. Returns false when nothing below should see this frame's presses.
  void menu(float dt) {
    auto pressed = [&](Key k) {
      bool h = in.hit[k];
      in.hit[k] = false;
      return h;
    };  // consumed here, so a frame without a sim tick cannot toggle twice
    if (mode != PLAY) photo.on = false;
    bool compose = !IFone::phone.active() && in.hit[K_CAM] && in.down[K_MANUAL];
    if (photo.on) {
      if (compose || in.hit[K_PAUSE]) {
        photo.on = false;
        memset(in.hit, 0, sizeof in.hit);
        in.mx = in.my = 0;
      }
      return;
    }
    if (mode == PLAY && !missions.talking() && !places.busy() && compose && shown.mode == PM_CAR && shown.veh >= 0 && shown.veh_[shown.veh].kind >= 0 && !hero.dead && !hero.busted) {
      photo = CarPhoto();
      photo.on = true;
      photo.preset(shown.veh_[shown.veh], 0);
      memset(in.hit, 0, sizeof in.hit);
      in.mx = in.my = 0;
      return;
    }
    IFone::phone.frame(in, dt, mode == PLAY && !missions.talking() && !places.busy() && !gShopMenu && !hero.dead && !hero.busted && hero.mode != PM_RAGDOLL);
    if(IFone::phone.active()) return;
    front.apply(dt);
    if (mode == TITLE || mode == PAUSE) {
      if (front.steer(in, dt) == Front::RESUME) {
        if (mode == TITLE) {
          front.leave();
          hero.equipStarterKit();
          acc = DT;
        }
        mode = PLAY;
      }
      memset(in.hit, 0, sizeof in.hit);
      return;
    }  // the title, the pause menu and the big map
    const bool stunt = in.down[K_OLLIE] || (hero.mode == PM_BOARD ? sk8.st != SK_GROUND || sk8.charging
                                                                  : hero.mode == PM_BIKE && hero.veh >= 0 && gBikes[hero.veh].mode != BM_ROLL);
    if (mode == PLAY && in.hit[K_METHOD] && !stunt && !hero.dead && !hero.busted) {
      in.hit[K_METHOD] = false;
      mode = PAUSE;
      front.openMap(true);
      return;
    }  // M is a grab in the air and the map everywhere else
    if (pressed(K_MUSIC)) snd.button();
    if (pressed(K_HELP)) hud.help = !hud.help;
    pressed(K_FULL);
    bool cam_ = pressed(K_CAM), pause = pressed(K_PAUSE), rep = pressed(K_REPLAY);
    if (mode == REPLAY) {
      if (pause || in.hit[K_OLLIE] || in.hit[K_OK] || in.hit[K_ENTER]) {
        endReplay();
        in.down[K_OLLIE] = false;
        memset(in.hit, 0, sizeof in.hit);
      } else if (cam_ || rep)
        startReplay();
    } else if (pause && mode == PLAY) {
      mode = PAUSE;
      front.openPause();
    } else if (mode == PLAY && rep) {
      startReplay();
      if (mode != REPLAY) wantRep = 1.8f;
    } else if (cam_ && mode == PLAY && hero.mode == PM_FOOT) {
      fps.on = !fps.on;
    } else if (cam_ && mode == PLAY) {
      cam.mode = (cam.mode + 1) % 3;
      mcam.mode = (mcam.mode + 1) % 3;
    }
    if (mode == PLAY && wantRep > 0) {
      wantRep -= dt;
      if (hero.mode != PM_BOARD || (sk8.st == SK_GROUND && sk8.landT > .35f)) {
        wantRep = 0;
        startReplay();
      }
    }  // Z in the air is kept until the landing
  }
  // Advances the replay or the world by dt and returns the camera for this frame. The test harness calls this too.
  View advance(float dt, bool fixed = false) {
    View v;
    bool was = mode == REPLAY;
    menu(dt);
    if (photo.on) {
      v = photo.view(shown.veh_[shown.veh], shown.veh, in, dt);
      memset(in.hit, 0, sizeof in.hit);
      in.any = false;
      in.mx = in.my = 0;
      return v;
    }
    if (mode == REPLAY) {
      float sdt = 0;
      if (!replay.step(dt, sdt))
        endReplay();
      else {
        shown = replay.snap;
        gTime = shown.t;
        gEnv.hour = shown.hour;
        const auto &x = recd.extra((long)replay.t);
        gEnv.rain = x.rain;
        gEnv.wet = x.wet;
        gEnv.fog = x.fog;
        W.stream(shown.pos, {0, 0, 0});
        fx.step(shown, sdt);
        v = replay.view();
      }
    }
    if (mode != REPLAY) {
      if (mode == PLAY) {
        float g = Front::gainOf(front.gain);
        mcam.look(in.mx * g, in.my * (front.invert ? -g : g));
      }
      if (mode != PAUSE && !was) acc += dt;
      int n = 0;
      while (acc >= DT * .999 && n < 8) {
        tick(mode == PLAY && !IFone::phone.active());
        acc -= DT;
        n++;
        memset(in.hit, 0, sizeof in.hit);
      }
      if (n == 8 || fixed) acc = 0;
      mixSnap(shown, prev, cur, fixed ? 1.f : (float)(acc / DT));
      if (!front.shake) shown.shake = sk8.shake = 0;
      float cd = mode == PAUSE ? 0 : dt;
      if (shown.mode == PM_BOARD) {
        v = cam.update(shown, sk8, cd, mode == TITLE);
        mcam.yaw = cam.yaw;
        mcam.init = true;
      } else {
        v = mcam.update(shown, cd);
        cam.yaw = mcam.yaw;
      }
      if (mode == TITLE) v = front.fly(dt);
      if (mode == PLAY) {
        missions.film(v);
        IFone::phone.lens(v,shown);
        saves.step(dt);
      }
    }
    if (!(fine(v.eye) && fine(v.at) && fabsf(v.fov) < 4)) {
      cam = ChaseCam();
      mcam = ModeCam();
      cam.snapTo(cur);
      mcam.yaw = cam.yaw;
      v = View();
      v.at = hero.p + vec3{0, 1.2f, 0};
      v.eye = v.at + vec3{-3, 1, 0};
    }
    if (mode == REPLAY || mode == PAUSE) memset(in.hit, 0, sizeof in.hit);
    in.any = false;
    in.mx = in.my = 0;
    if (mode != REPLAY) W.stream(mode == TITLE ? front.focus : hero.p, hero.v);
    return v;
  }
  void frame(float dt, GLuint fb, int pw, int ph, float scale) {
    dt = std::min(dt, .05f);
    View v = advance(dt);
    mix();
    draw(v, dt, fb, pw, ph, scale);
  }
  void draw(const View &v, float dt, GLuint fb, int pw, int ph, float scale, bool overlay = true) {
    R.resize(std::max(64, (int)(pw * scale)), std::max(64, (int)(ph * scale)));
    R.insts.clear();
    R.lights.clear();
    if (R.fr.sunT.x || R.fr.sunT.y) airlight.update(v.eye);
    W.draw(v.eye, norm(v.at - v.eye));
    lanternLights(v.eye);
    if (fps.bodycam==2 && fps.active() && fps.inside && mode==PLAY && shown.mode==PM_FOOT) {
      const vec3 d=norm(v.at-v.eye);
      R.light(v.eye, {4.8f,4.52f,4.04f}, 15.f, d, .944f);
    }
    static Mesh m;
    m.clear();
    MB b(&m);
    const Snap &s = shown;
    if(mode!=REPLAY) viewmodel.drawCases(b,v.eye);
    Kit::westLive(b, v.eye);
    R.ghostOn = false;
    player.draw(b, s, v);
    viewmodel.draw(s, v, mode == PLAY && !IFone::phone.active() && !missions.talking() && !places.busy(), dt);
    if ((s.flags & SNF_BOARD) && (s.mode == PM_BOARD || (len(s.boardP - v.eye) > .62f && len(v.eye - s.sk.j[J_HEAD]) > .42f)))
      R.inst(&life.boardMesh, mTrans(s.boardP) * mQuat(s.boardQ));
    life.draw(b, s, v);
    police.draw(b, s, v);
    drawRiders(b, s, v);
    cars.draw(s, v);
    traffic.drawSignals(b, v.eye);
    harbor.draw(b, v);
    missions.draw(b, s, v);
    R.dyn.upload(m, true);
    fx.emitQuads(v);
    auto &hand = IFone::phone;
    if (hand.active()) {
      R.render(v, s.pos + vec3{0, .8f, 0}, hand.stage.prepare(pw, ph), pw, ph);
      hand.present(fb, pw, ph);
      return;
    }
    R.render(v, s.pos + vec3{0, .8f, 0}, fb, pw, ph);
    if (overlay && photo.on) photo.paint(s.veh_[s.veh], fb, pw, ph);
    else if (overlay) front.paint(mode == PLAY, mode == REPLAY, s, v, dt, fb, pw, ph);
  }
};
static Game game;

// ---- what the window needs besides Cocoa, kept apart so that it can be tried without one ----
// Everything that can be held down: key codes 0-127, then shift, control and the two mouse buttons.
enum { SRC_SHIFT = 128, SRC_CTRL, SRC_LEFT, SRC_RIGHT, SRC_N };
static int mapKey(int code) {
  static const std::pair<int, int> k[] = {
      {13, K_UP},         {126, K_UP},        {1, K_DOWN},       {125, K_DOWN}, {0, K_LEFT},   {123, K_LEFT}, {2, K_RIGHT},  {124, K_RIGHT},
      {49, K_OLLIE},      {38, K_KICK},       {40, K_HEEL},      {37, K_SHOVE}, {32, K_TRE},   {34, K_HARD},  {31, K_IMP},   {45, K_INDY},
      {120, K_PHONE}, {46, K_METHOD},     {6, K_REPLAY},      {8, K_CAM},        {15, K_RESET}, {11, K_MUSIC}, {35, K_PAUSE}, {53, K_PAUSE}, {48, K_HELP},
      {3, K_ENTER},       {5, K_BOARD},       {4, K_HORN},       {14, K_ACT},   {12, K_Q},     {7, K_X},      {9, K_V},      {17, K_T},
      {18, K_1},          {19, K_2},          {20, K_3},         {21, K_4},     {23, K_5}, {22, K_6},     {36, K_OK},    {76, K_OK},    {SRC_SHIFT, K_MANUAL},
      {SRC_CTRL, K_FIRE}, {SRC_LEFT, K_FIRE}, {SRC_RIGHT, K_AIM}};
  for (auto &q : k)
    if (q.first == code) return q.second;
  return -1;
}
// ANSI positions in the native Mac codes shared by all windows. The phone owns Shift and repeat.
static int phoneKey(int src) {
  static const char keys[] =
      "asdfhgzxcv\0bqweryt"   // 0..17, including the ISO-only position
      "123465=97-80]ou[ip"    // 18..35
      "\rlj'k;\\,/nm.\t \x60\b";  // 36..51
  if (src >= 0 && src < (int)sizeof keys - 1) return keys[src];
  if (src == 53) return 27;
  if (src == 76) return '\n';  // keep keypad Enter distinct from Return until the phone tracks both releases
  static const int arrows[] = {256, 258, 259, 257};  // left, right, down, up
  if (src >= 123 && src <= 126) return arrows[src - 123];
  return mapKey(src) == K_MANUAL ? 260 : 0;
}
struct Held {
  bool on[SRC_N] = {}, typing[SRC_N] = {}, but[K_COUNT] = {};  // but: held on the controller
  // An action stays down as long as one of its sources is: letting go of the mouse does not stop the fire that CTRL holds.
  void set(int src, bool d, Input &in) {
    if (src < 0 || src >= SRC_N || on[src] == d) return;
    on[src] = d;
    // Keep ownership through key-up, even if opening or closing the phone in between.
    const bool taking = src < SRC_LEFT && src != 99 && src != 120 && IFone::takingKeys();
    if (d ? taking : typing[src]) {
      typing[src] = d;
      const int c = phoneKey(src);
      if (!taking || !c) return;
      for (int i = 0; i < SRC_LEFT; ++i)
        if (i != src && typing[i] && phoneKey(i) == c) return;  // the other Shift key is still held
      IFone::key(c, d);
      return;
    }
    if (src == 120) {
      if (d) in.hit[K_PHONE] = true;
      in.down[K_PHONE] = d;
      return;
    }
    const int k = mapKey(src);
    if (d) in.any = true;
    if (k < 0) return;
    bool any = but[k];
    for (int i = 0; i < SRC_N && !any; i++) any = on[i] && mapKey(i) == k;
    if (any && !in.down[k]) in.hit[k] = true;
    in.down[k] = any;
  }
  void pad(const bool (&want)[K_COUNT], Input &in) {
    for (int k = 0; k < K_COUNT; k++) {
      if (want[k] == but[k]) continue;
      but[k] = want[k];
      bool any = want[k];
      for (int i = 0; i < SRC_N && !any; i++) any = on[i] && mapKey(i) == k;
      if (any && !in.down[k]) in.hit[k] = true;
      in.down[k] = any;
    }
  }
  void none(Input &in) {
    IFone::release();
    memset(typing,0,sizeof typing);
    memset(on, 0, sizeof on);
    memset(but, 0, sizeof but);
    in.ax = in.ay = in.gas = in.brake = 0;
    memset(in.down, 0, sizeof in.down);
    memset(in.hit, 0, sizeof in.hit);
    in.mx = in.my = 0;
  }
};
#include "pad_play.h"
// The time between two pictures as the game should see it, and how often to show one. The clock is read at odd moments, but pictures appear on the beat of the
// screen, so a step close to a whole number of beats becomes one; what was cut off is paid back little by little, so the game never runs fast or slow. A screen
// with more than 90 beats a second gets a picture on every beat only while the work fits with room to spare: an even 60 looks better than a 120 that stumbles.
struct Pacer {
  double hz = 60, last = 0, owe = 0, flip = 0, off = 0, due = 0;
  int each = 1, good = 0, bad = 0, rest = 0, slip = 0;
  bool loose = false;
  void screen(double h) {
    if (!(h >= 24 && h <= 500)) h = 60;
    if (fabs(h - hz) < .5) return;
    hz = h;
    each = h > 90 ? 2 : 1;
    good = bad = rest = 0;
    owe = 0;
  }
  float step(double t) {
    double dt = last > 0 ? std::max(0., t - last) : 1 / hz;
    last = t;
    if (dt > .05) {
      owe = 0;
      return .05f;
    }
    const double P = 1 / hz, n = std::max(1., floor(dt / P + .5));
    off += (fabs(dt - n * P) / P - off) * .03;
    if (off > .22) return (float)dt;  // off: how far from the beat it usually is; a machine that keeps no beat gets the plain time
    owe += dt - n * P;
    if (fabs(owe) > 2 * P) {
      owe -= dt - n * P;
      return (float)dt;
    }
    const double fix = clampf((float)(owe * .05), (float)(-.05 * P), (float)(.05 * P));
    owe -= fix;
    return (float)(n * P + fix);
  }
  // ms: what the slower of processor and graphics needed for the picture.
  void cost(float ms) {
    if (hz <= 90) return;
    if (rest > 0) rest--;
    const double P = 1000 / hz;
    if (each == 1) {
      bad = ms > .95 * P ? bad + 3 : std::max(0, bad - 1);
      if (bad > 60) {
        each = 2;
        bad = good = 0;
        rest = 1800;
      }
    } else {
      good = ms < .7 * P ? good + 1 : 0;
      if (good > 120 && rest <= 0) {
        each = 1;
        good = bad = 0;
      }
    }
  }
  // Seconds to hold a finished picture back so that it goes out on the right beat. Whether handing it over waits for the screen differs from system to system:
  // if it does, flip tells where the beat is, and if not, an even distance to the last one has to do; the hair less lets a delay that crept in wear off.
  double wait(double t) {
    double e = (each > 1 || loose) && flip > 0 ? std::max(flip + (each - .45) / hz, due + (each - .002) / hz) : t;
    if (e < t || e - t > .1) e = t;
    due = e;
    return e - t;
  }
  // The picture was handed over from a to b. For a window that nobody sees, and on some systems always, the program is not held up then: it would draw hundreds
  // a second and empty the battery. Half a second of that and the clock keeps the beat, until the screen does again.
  void shown(double a, double b) {
    if (loose) {
      slip = b - a > .0015 ? slip + 1 : 0;
      if (slip > 10) {
        loose = false;
        slip = 0;
      }
    } else {
      slip = b - flip < .7 / hz ? slip + 1 : std::max(0, slip - 1);
      if (slip > 30) {
        loose = true;
        slip = 0;
      }
    }
    flip = b;
  }
};

#ifndef GAME_TEST
#include "ride.h"
// ---- Cocoa, spoken through the Objective-C runtime --------------------------
template <class Ret, class... A>
static Ret msg(id o, const char *s, A... a) {
  return ((Ret(*)(id, SEL, A...))objc_msgSend)(o, sel_registerName(s), a...);
}
static id cls(const char *n) { return (id)objc_getClass(n); }
static id nsstr(const char *s) { return msg<id>(cls("NSString"), "stringWithUTF8String:", s); }
static bool can(id o, const char *s) { return o && msg<signed char>(o, "respondsToSelector:", sel_registerName(s)); }
static CGRect msgRect(id o, const char *s) {
#if defined(__x86_64__)
  CGRect r;
  ((void (*)(CGRect *, id, SEL))objc_msgSend_stret)(&r, o, sel_registerName(s));
  return r;
#else
  return msg<CGRect>(o, s);
#endif
}
static CGRect toBacking(id v, CGRect a) {
#if defined(__x86_64__)
  CGRect r;
  ((void (*)(CGRect *, id, SEL, CGRect))objc_msgSend_stret)(&r, v, sel_registerName("convertRectToBacking:"), a);
  return r;
#else
  return msg<CGRect>(v, "convertRectToBacking:", a);
#endif
}
// What a program in a folder of its own keeps in a file: its name for the menu bar and the Dock, and that it is a game.
__attribute__((used, section("__TEXT,__info_plist"))) static const char INFO[] =
    R"(<?xml version="1.0" encoding="UTF-8"?><plist version="1.0"><dict><key>CFBundleName</key><string>Gridlock '02</string><key>CFBundleDisplayName</key><string>Gridlock '02</string><key>LSApplicationCategoryType</key><string>public.app-category.games</string><key>NSHighResolutionCapable</key><true/></dict></plist>)";
static double now() {
  static mach_timebase_info_data_t tb;
  if (!tb.denom) mach_timebase_info(&tb);
  return (double)mach_absolute_time() * tb.numer / tb.denom * 1e-9;
}

struct Window {
  id app = nullptr, win = nullptr, view = nullptr, ctx = nullptr;
  Held held;
  Pacer pace;
  bool quit = false, ready = false, fresh = true, grabbed = false, busy = false, menus = true, turning = false;
  int pw = 1, ph = 1;
  float scale = 1, cost_ = 0;
  double hidden = 0, touched = 0;  // fresh: the picture's place on the screen has changed; busy: a picture is being made; turning: on the way to or from full
                                   // screen, when the system may take the keys away for a moment
  // Looking around with the mouse holds the pointer still and hides it. Both calls count, so each is made once.
  void grab(bool on) {
    if (on == grabbed) return;
    grabbed = on;
    CGAssociateMouseAndMouseCursorPosition(!on);
    if (on)
      CGDisplayHideCursor(kCGDirectMainDisplay);
    else
      CGDisplayShowCursor(kCGDirectMainDisplay);
  }
  bool full() const { return msg<unsigned long>(win, "styleMask") & (1UL << 14); }
  bool seen() const { return msg<unsigned long>(win, "occlusionState") & 2; }
  bool inside(CGPoint q, float edge) const {
    const CGSize b = msgRect(view, "bounds").size;
    return q.x >= edge && q.y >= edge && q.x < b.width - edge && q.y < b.height;
  }
  // The player has gone elsewhere: nothing stays pressed, the pointer is free and the street waits.
  void away() {
    if (testRide.on) return;
    held.none(game.in);
    front.press = false;
    if (turning) return;
    grab(false);
    if (ready && game.mode == Game::PLAY) {
      game.mode = Game::PAUSE;
      front.openPause();
    }
  }
  // The gas is W and CMD lies next to the handbrake: a shortcut that would end the game in the middle of it is asked for twice. The mouse, the Dock and a
  // logout are taken at their word.
  bool sure() {
    const id ev = msg<id>(app, "currentEvent");
    if (!ready || (game.mode != Game::PLAY && game.mode != Game::REPLAY) || !ev || msg<unsigned long>(ev, "type") != 10 ||
        now() - msg<double>(ev, "timestamp") > 1)
      return true;
    if (game.mode == Game::REPLAY) game.endReplay();
    away();
    front.sel = (int)front.items().size() - 1;
    front.asked = true;
    return false;
  }
  bool active() const { return msg<signed char>(app, "isActive"); }
  void come() {
    if (can(app, "activateIgnoringOtherApps:")) msg<void>(app, "activateIgnoringOtherApps:", (signed char)1);
  }
  void leave() {
    static bool done = false;
    if (done) return;
    done = true;
    saves.quit();
    grab(false);
    msg<void>(win, "orderOut:", (id) nullptr);
    snd.stop();
    W.shut();
  }  // may come from the end of main or from the menu, a logout, the Dock

  void open() {
    app = msg<id>(cls("NSApplication"), "sharedApplication");
    msg<signed char>(app, "setActivationPolicy:", (long)0);
    msg<void>(cls("NSWindow"), "setAllowsAutomaticWindowTabbing:", (signed char)0);
    menuBar();
    Class dc = objc_allocateClassPair(objc_getClass("NSObject"), "GridlockDelegate", 0);
    auto add = [&](const char *s, IMP f, const char *t) { class_addMethod(dc, sel_registerName(s), f, t); };
    add("windowShouldClose:", (IMP)onClose, "c@:@");
    add("windowDidResignKey:", (IMP)onAway, "v@:@");
    add("applicationDidResignActive:", (IMP)onAway, "v@:@");
    for (const char *s : {"windowDidResize:", "windowDidMove:", "windowDidChangeScreen:", "windowDidChangeBackingProperties:", "windowDidEnterFullScreen:",
                          "windowDidExitFullScreen:", "windowDidFailToEnterFullScreen:", "windowDidFailToExitFullScreen:", "windowDidDeminiaturize:",
                          "applicationDidChangeScreenParameters:"})
      add(s, (IMP)onPlace, "v@:@");
    add("windowWillEnterFullScreen:", (IMP)onTurn, "v@:@");
    add("windowWillExitFullScreen:", (IMP)onTurn, "v@:@");
    add("applicationShouldTerminate:", (IMP)onTerminate, "Q@:@");
    add("applicationSupportsSecureRestorableState:", (IMP)onYes, "c@:@");
    objc_registerClassPair(dc);
    id del = msg<id>((id)dc, "new");
    msg<void>(app, "setDelegate:", del);
    id main = msg<id>(cls("NSScreen"), "mainScreen");
    CGRect scr = main ? msgRect(main, "visibleFrame") : CGRectMake(0, 0, 1280, 800);
    double w = std::min(1440.0, scr.size.width * .92), h = std::min(w * .5625, scr.size.height * .9);
    w = h / .5625;
    win = msg<id>(msg<id>(cls("NSWindow"), "alloc"), "initWithContentRect:styleMask:backing:defer:", CGRectMake(0, 0, w, h), (unsigned long)(1 | 2 | 4 | 8),
                  (unsigned long)2, (signed char)0);
    msg<void>(win, "setTitle:", nsstr("Gridlock '02 FPS"));
    msg<void>(win, "center");
    msg<void>(win, "setReleasedWhenClosed:", (signed char)0);
    msg<void>(win, "setCollectionBehavior:", (unsigned long)(1 << 7));
    msg<void>(win, "setAcceptsMouseMovedEvents:", (signed char)1);
    msg<void>(win, "setContentMinSize:", CGSizeMake(640, 360));
    msg<void>(win, "setColorSpace:", msg<id>(cls("NSColorSpace"), "sRGBColorSpace"));
    msg<void>(win, "setBackgroundColor:", msg<id>(cls("NSColor"), "blackColor"));
    msg<void>(win, "setDelegate:", del);
    view = msg<id>(win, "contentView");
    const char *api = getenv("GRIDLOCK_RENDERER");  // gl: the reference picture, through Apple's OpenGL
    if (!(api && !strcmp(api, "gl"))) gfxOpen(view);
    if (!gMetal) openGl();
    msg<void>(app, "finishLaunching");
    msg<void>(win, "makeKeyAndOrderFront:", (id) nullptr);
    come();
    icon();
    labels();
  }
  void openGl() {
    const uint32_t attr[] = {99 /*profile*/, 0x4100 /*4.1 core*/, 73 /*accelerated*/, 5 /*double buffer*/, 8 /*colour*/, 24, 0};
    id pf = msg<id>(msg<id>(cls("NSOpenGLPixelFormat"), "alloc"), "initWithAttributes:", attr);
    if (!pf) {
      fprintf(stderr, "OpenGL 4.1 is not available on this Mac.\n");
      exit(1);
    }
    ctx = msg<id>(msg<id>(cls("NSOpenGLContext"), "alloc"), "initWithFormat:shareContext:", pf, (id) nullptr);
    msg<void>(view, "setWantsBestResolutionOpenGLSurface:", (signed char)1);
    msg<void>(ctx, "setView:", view);
    msg<void>(ctx, "makeCurrentContext");
    int one = 1;
    msg<void>(ctx, "setValues:forParameter:", &one, (long)222 /*swap interval*/);
  }
  // Keys are taken by their place, so W A S D lie under the same fingers on every keyboard. What is printed on them differs: the system is asked, and the
  // keycaps on the screen say Z Q S D in Paris. Letters the game has no type for stay as they are.
  void flip() {
    if (gMetal)
      gfxPresent();
    else
      msg<void>(ctx, "flushBuffer");
  }
  static void labels(const void *layout = nullptr) {
    typedef CFTypeRef (*Current)();
    typedef CFTypeRef (*Property)(CFTypeRef, CFTypeRef);
    typedef OSStatus (*Translate)(const void *, uint16_t, uint16_t, uint32_t, uint32_t, uint32_t, uint32_t *, unsigned long, unsigned long *, UniChar *);
    static const Current current = (Current)dlsym(RTLD_DEFAULT, "TISCopyCurrentKeyboardLayoutInputSource");
    static const Property property = (Property)dlsym(RTLD_DEFAULT, "TISGetInputSourceProperty");
    static const Translate translate = (Translate)dlsym(RTLD_DEFAULT, "UCKeyTranslate");
    static const uint8_t CODE[] = {0, 11, 8, 2, 14, 3, 5, 4, 34, 38, 40, 37, 46, 45, 31, 35, 12, 15, 1, 17, 32, 9, 13, 7, 16, 6};
    if (!current || !property || !translate) return;
    const CFTypeRef src = layout ? nullptr : current();
    if (src)
      if (const CFTypeRef d = property(src, CFSTR("TISPropertyUnicodeKeyLayoutData"))) layout = CFDataGetBytePtr((CFDataRef)d);
    for (int i = 0; i < 26; i++) {
      uint32_t dead = 0;
      unsigned long n = 0;
      UniChar c[4] = {};
      ink.label[i] = (char)('A' + i);
      if (layout && !translate(layout, CODE[i], 3, 0, 40, 1, &dead, 4, &n, c) && n == 1 && c[0] > 32 && c[0] < 127) ink.label[i] = (char)toupper(c[0]);
    }
    if (src) CFRelease(src);
  }
  // The picture in the Dock: a cab-yellow plate with the name on it.
  void icon() {
    const int N = 512;
    CGColorSpaceRef cs = CGColorSpaceCreateDeviceRGB();
    CGContextRef g = CGBitmapContextCreate(nullptr, N, N, 8, N * 4, cs, kCGImageAlphaPremultipliedLast);
    CGColorSpaceRelease(cs);
    if (!g) return;
    Paint p{g, (float)N, (float)N};
    const CGRect r = CGRectMake(50, 50, 412, 412);
    CGPathRef edge = CGPathCreateWithRoundedRect(r, 92, 92, nullptr);
    CGContextSaveGState(g);
    CGContextSetShadow(g, CGSizeMake(0, -8), 14);
    p.col(rgb(0xfbb51c));
    CGContextAddPath(g, edge);
    CGContextFillPath(g);
    CGContextRestoreGState(g);
    CGContextAddPath(g, edge);
    CGContextClip(g);
    for (int i = 0; i < 18; i++)
      for (int j = 0; j < 2; j++) p.fill((i + j) % 2 ? 0xf7f0de : 0x14131a, 50 + i * 23.f, 92 + j * 23.f, 23.5f, 23.5f);
    p.text("GRID", F_IMPACT, 196, 256, 366, 0x14131a, 344);
    p.text("LOCK", F_IMPACT, 196, 256, 218, 0x14131a, 344);
    p.disc(0xe5361f, 386, 122, 84, 76);
    p.text("'02", F_MARK, 134, 382, 124, 0xffffff, 136, 0, 0x14131a, 13, .12f);
    CGImageRef im = CGBitmapContextCreateImage(g);
    id ns = msg<id>(msg<id>(cls("NSImage"), "alloc"), "initWithCGImage:size:", im, CGSizeMake(N, N));
    msg<void>(app, "setApplicationIconImage:", ns);
    msg<void>(ns, "release");
    CGImageRelease(im);
    CGContextRelease(g);
    CGPathRelease(edge);
  }
  void menuBar() {
    id bar = msg<id>(cls("NSMenu"), "new");
    auto entry = [&](id m, const char *t, const char *act, const char *key, unsigned long mods) {
      id i = msg<id>(msg<id>(cls("NSMenuItem"), "alloc"), "initWithTitle:action:keyEquivalent:", nsstr(t), act ? sel_registerName(act) : (SEL) nullptr,
                     nsstr(key));
      msg<void>(i, "setKeyEquivalentModifierMask:", mods);
      msg<void>(m, "addItem:", i);
      return i;
    };
    auto column = [&](const char *t) {
      id m = msg<id>(msg<id>(cls("NSMenu"), "alloc"), "initWithTitle:", nsstr(t));
      msg<void>(entry(bar, t, nullptr, "", 0), "setSubmenu:", m);
      return m;
    };
    const unsigned long CMD = 1UL << 20, OPT = 1UL << 19;
    auto line = [](id m) { msg<void>(m, "addItem:", msg<id>(cls("NSMenuItem"), "separatorItem")); };
    id m = column("Gridlock '02");
    entry(m, "Hide Gridlock '02", "hide:", "h", CMD);
    entry(m, "Hide Others", "hideOtherApplications:", "h", CMD | OPT);
    entry(m, "Show All", "unhideAllApplications:", "", 0);
    line(m);
    entry(m, "Quit Gridlock '02", "terminate:", "q", CMD);
    m = column("Window");
    entry(m, "Minimize", "performMiniaturize:", "m", CMD);
    entry(m, "Zoom", "performZoom:", "", 0);
    entry(m, "Enter Full Screen", "toggleFullScreen:", "f", CMD);
    line(m);
    entry(m, "Close", "performClose:", "w", CMD);
    msg<void>(app, "setMainMenu:", bar);
  }
  // Hands everything that has happened since the last picture to the game or to the system.
  void pump() {
    const id mode = nsstr("kCFRunLoopDefaultMode");
    while (id ev = msg<id>(app, "nextEventMatchingMask:untilDate:inMode:dequeue:", ~0UL, (id) nullptr, mode, (signed char)1))
      if (!event(ev)) msg<void>(app, "sendEvent:", ev);
  }
  // One event; true when nobody else needs to see it. Types: 1-4 buttons down and up, left and right, 5 6 7 pointer moves, 10 11 key down and up, 12 shift and
  // its friends, 22 wheel.
  bool event(id ev) {
    const unsigned long ty = msg<unsigned long>(ev, "type"), mods = msg<unsigned long>(ev, "modifierFlags");
    const bool cmd = mods & (1UL << 20);
    touched = now();
    if (!ready) return ty == 10 && !cmd;
    if (ty == 10 || ty == 1 || ty == 3 || (ty >= 5 && ty <= 7 && fabs(msg<double>(ev, "deltaX")) + fabs(msg<double>(ev, "deltaY")) > 3)) gPad = false;
    Input &in = game.in;
    if (ty == 10) {
      const int c = msg<unsigned short>(ev, "keyCode");
      const bool again = msg<signed char>(ev, "isARepeat") || (c < SRC_SHIFT && held.on[c]);
      if (cmd && !again) return false;
      if (!again && c < SRC_SHIFT) held.set(c, true, in);
      return true;
    }  // kept from the system, which would beep. A key that is held when CMD goes down is no shortcut
    if (ty == 11) {
      if (const int c = msg<unsigned short>(ev, "keyCode"); c < SRC_SHIFT) held.set(c, false, in);
      return !cmd;
    }
    if (ty == 12) {
      held.set(SRC_SHIFT, mods & (1UL << 17), in);
      held.set(SRC_CTRL, mods & (1UL << 18), in);
      return false;
    }
    const bool move = ty == 5 || ty == 6 || ty == 7 || ty == 27;
    if (!move && ty != 22 && !(ty >= 1 && ty <= 4)) return false;
    if (ty == 2) held.set(SRC_LEFT, false, in);
    if (ty == 4) held.set(SRC_RIGHT, false, in);
    if (move && grabbed) {
      in.mx += (float)msg<double>(ev, "deltaX");
      in.my += (float)msg<double>(ev, "deltaY");
      return false;
    }
    if (msg<id>(ev, "window") != win || !msg<signed char>(app, "isActive")) return false;
    const CGPoint q = msg<CGPoint>(ev, "locationInWindow");
    const CGSize b = msgRect(view, "bounds").size;  // a click that only brings the window back does nothing else
    if (game.mode == Game::TITLE || game.mode == Game::PAUSE) {
      if (ty == 22)
        front.wheel += (float)msg<double>(ev, "deltaY");
      else
        front.point((float)(q.x / b.width), (float)(1 - q.y / b.height));
      if (ty == 1) front.press = inside(q, 0);
      if (ty == 2) {
        front.click = front.press;
        front.press = false;
      }
      return false;
    }  // the menus and the map follow the pointer
    if (ty == 1 && !grabbed) {
      if (game.mode == Game::PLAY && inside(q, full() ? 0 : 6)) grab(true);
    } else if (ty == 1)
      held.set(SRC_LEFT, true, in);
    if (ty == 3 && grabbed) held.set(SRC_RIGHT, true, in);
    return ty <= 4 && grabbed;  // the first click only takes hold of the mouse; the rim is for changing the window's size
  }
  // Follows the size of the window, the sharpness of its screen and the screen's beat.
  void place() {
    const CGRect b = toBacking(view, msgRect(view, "bounds"));
    const int w = std::max(1, (int)b.size.width), h = std::max(1, (int)b.size.height);
    if (!fresh && w == pw && h == ph) return;
    fresh = false;
    pw = w;
    ph = h;
    if (gMetal)
      gfxSize(pw, ph);
    else
      msg<void>(ctx, "update");
    scale = front.sceneScale(pw);
    id s = msg<id>(win, "screen");
    double hz = 0;
    if (can(s, "maximumFramesPerSecond")) hz = (double)msg<long>(s, "maximumFramesPerSecond");
    if (s && hz < 24) {
      id n = msg<id>(msg<id>(s, "deviceDescription"), "objectForKey:", nsstr("NSScreenNumber"));
      if (CGDisplayModeRef m = n ? CGDisplayCopyDisplayMode(msg<unsigned int>(n, "unsignedIntValue")) : nullptr) {
        hz = CGDisplayModeGetRefreshRate(m);
        CGDisplayModeRelease(m);
      }
    }
    pace.screen(hz);
    R.budget = (float)std::min(13.5, 1000 / pace.hz * (pace.hz > 90 ? 1.62 : .82));
  }
  void show() {
    double t = now();
    const double due = t + pace.wait(t);
    if (due > t) {
      glFlush();
      if (t = now(); t < due) usleep((useconds_t)((due - t) * 1e6));
      t = now();
    }
    flip();
    const double end = now();
    pace.shown(t, end);
    static double start = 0;
    static int frames = 0;
    if (R.dozing || !start) {
      start = end;
      frames = 0;
    } else {
      ++frames;
      if (end - start >= 1.) {
        char label[96];
        snprintf(label, sizeof label, "Gridlock '02 FPS  |  %.0f FPS  |  %d x %d  |  %s", frames / (end - start), R.W, R.H, gMetal ? "Metal" : "OpenGL");
        msg<void>(win, "setTitle:", nsstr(label));
        start = end;
        frames = 0;
      }
    }
  }  // the graphics chip gets its work before the wait, so that the picture is finished when its turn comes
  void picture() {
    if (busy) return;
    busy = true;
    id fp = msg<id>(cls("NSAutoreleasePool"), "new");
    const double t0 = now();
    const float dt = pace.step(t0);
    place();
    if (PadState p; active()) {
      padRead(p);
      padPlay.step(p, dt, game.in, held);
      if (game.in.any && gPad) touched = t0;
    }
    testRide.step(t0, cost_, seen(), pw, ph, game.in, held);
    game.frame(dt, 0, pw, ph, front.sceneScale(pw) * R.scale);
    cost_ = (float)(now() - t0) * 1000;
    pace.cost(std::max(cost_, R.gpuMs));
    show();
    msg<void>(fp, "drain");
    busy = false;
  }
  void loading(float k) {
    id fp = msg<id>(cls("NSAutoreleasePool"), "new");
    pump();
    static bool on = false;
    if (!on && !(on = active())) come();
    place();
    glBindFramebuffer(GL_FRAMEBUFFER, 0);
    front.loading(k, 0, pw, ph);
    flip();
    msg<void>(fp, "drain");
    if (quit) {
      leave();
      exit(0);
    }
  }
  void run() {
    open();
    if (testRide.on)
      saves.open(""), saves.off = true;
    else {
      Saves::adopt(Saves::folder());
      saves.open(Saves::folder());
    }
    game.init([this](float k) { loading(k); });
    game.warm(0, pw, ph, scale, [this](float k) { loading(.95f + .05f * k); });
    game.in = Input();
    held.none(game.in);
    ready = true;
    picture();
    if (testRide.on) msg<void>(win, "toggleFullScreen:", (id) nullptr);
    snd.start();
    CFRunLoopTimerRef tick = CFRunLoopTimerCreate(nullptr, 0, 1 / 60., 0, 0, [](CFRunLoopTimerRef, void *w) { ((Window *)w)->picture(); }, &timer);
    CFRunLoopAddTimer(
        CFRunLoopGetMain(), tick,
        CFSTR("NSEventTrackingRunLoopMode"));  // while the window is being resized or a menu is open the system does not come back to the loop below
    while (!quit && !front.quit && !testRide.over) {
      id fp = msg<id>(cls("NSAutoreleasePool"), "new");
      pump();
      const bool m0 = menus;
      menus = game.mode == Game::TITLE || game.mode == Game::PAUSE;
      if (menus)
        grab(false);
      else if (m0) {
        front.press = false;
        if (active() && inside(msg<CGPoint>(win, "mouseLocationOutsideOfEventStream"), 0)) grab(true);
      }
      if (menus != m0) labels();  // back in the street the mouse looks around again
      const bool here = active(), see = seen();
      ears.away = !here || (hidden > 0 && now() - hidden > 1);
      if (!here) away();
      R.dozing = !see || (!here && !testRide.on) ||
                 (game.mode == Game::PAUSE &&
                  now() - touched >
                      15);  // in the background and behind a locked screen there is no sound, and a menu that nobody touches needs no sixty pictures a second
      if (see) {
        hidden = 0;
        if (R.dozing) usleep(40000);
        picture();
      } else {
        const double t = now();
        if (hidden == 0) hidden = t;
        if (t - hidden > 1) away();
        usleep(50000);
        static int n = 0;
        if (++n % 10 == 0) picture();
      }  // nobody can see the window: two pictures a second keep the title in step
      msg<void>(fp, "drain");
    }
    CFRunLoopTimerInvalidate(tick);
    CFRelease(tick);
    leave();
  }
  CFRunLoopTimerContext timer = {0, this, nullptr, nullptr, nullptr};
  static signed char onClose(id, SEL, id);
  static void onAway(id, SEL, id);
  static void onPlace(id, SEL, id);
  static void onTurn(id, SEL, id);
  static unsigned long onTerminate(id, SEL, id);
  static signed char onYes(id, SEL, id) { return 1; }
};
static Window window;
signed char Window::onClose(id, SEL, id) {
  window.quit |= window.sure();
  return 0;
}
void Window::onAway(id, SEL what, id) {
  if (strstr(sel_getName(what), "application")) window.turning = false;
  window.away();
}
void Window::onPlace(id, SEL what, id) {
  window.fresh = true;
  if (strstr(sel_getName(what), "FullScreen")) window.turning = false;
}
void Window::onTurn(id, SEL, id) { window.turning = true; }
unsigned long Window::onTerminate(id, SEL, id) {
  if (!window.sure()) return 0;
  window.leave();
  return 1;
}

int main() {
  id pool = msg<id>(cls("NSAutoreleasePool"), "new");
  window.run();
  msg<void>(pool, "drain");
  return 0;
}
#endif
