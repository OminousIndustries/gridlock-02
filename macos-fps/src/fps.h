#pragma once
// first person on foot: what a weapon needs besides its picture (magazine, reloading, recoil, spread), and the eye. The picture is in viewmodel.h.
// ============================================================================
//  FIRST PERSON
// ============================================================================
// Numbers that are being tried out: GRIDLOCK_TUNE names a file with lines "name value"; it is read again whenever it changes, so a pose or a recoil can be set
// while the game runs. Without the variable every call returns what the code says.
static float tune(const char *name, float v) {
  static const char *file = getenv("GRIDLOCK_TUNE");
  if (!file) return v;
  static std::vector<std::pair<std::string, float>> all;
  static time_t was = 0;
  static float looked = -9;
  if (fabsf(gTime - looked) > .25f) {
    looked = gTime;
    struct stat st;
    if (!stat(file, &st) && st.st_mtime != was) {
      was = st.st_mtime;
      all.clear();
      if (FILE *f = fopen(file, "r")) {
        char n[64];
        float x;
        while (fscanf(f, "%63s %f", n, &x) == 2) all.push_back({n, x});
        fclose(f);
      }
    }
  }
  for (auto &q : all)
    if (q.first == name) return q.second;
  return v;
}

static bool gPad = false;  // the controller was used last: prompts show its buttons, and it shakes
static void rumble(float low, float high, float secs) {
  if (gPad) padRumble(low, high, secs);
}

struct Fps {
  bool on = true, bob = true, inside = false;  // inside: the camera has arrived in his head
  int bodycam = 0;  // 0 off, 1 wide lens, 2 with light. First person only.
  int wide = 4;  // options: first person at all, the head's movement, the picture's width (70 degrees and 5 more for each step)

  // ---- the magazine ----
  // hero.ammo is everything he has, as before; mag is how much of it is in the weapon. -1: he does not have it yet.
  int mag[WP_N] = {-1, -1, -1, -1, -1};
  float reloadT = 0, reloadD = 1;
  bool dry = false;  // the magazine was empty: the slide has to be worked too
  static constexpr int AMMO_MAX = 400;
  static int cap(int w) { return w == WP_RIFLE ? 5 : w == WP_SMG ? 30 : w == WP_PISTOL ? 15 : 0; }
  int reserve(int w) const { return std::max(0, hero.ammo[w] - std::max(0, mag[w])); }
  void tidy() {
    for (int w = WP_PISTOL; w < WP_N; w++) mag[w] = !hero.has[w] ? -1 : std::min({mag[w] < 0 ? cap(w) : mag[w], cap(w), hero.ammo[w]});
  }
  bool reload() {
    const int w = hero.weapon;
    if (w < WP_PISTOL || reloadT > 0 || mag[w] >= cap(w) || reserve(w) <= 0) return false;
    dry = mag[w] <= 0;
    reloadT = reloadD = (w == WP_RIFLE ? 2.55f : w == WP_SMG ? 2.0f : 1.45f) + (dry ? .35f : 0);
    return true;
  }
  bool refill() {  // every gun he has, magazine and pockets; false: he has none, or nothing is missing
    bool any = false;
    for (int w = WP_PISTOL; w < WP_N; w++)
      if (hero.has[w] && (hero.ammo[w] < AMMO_MAX || mag[w] < cap(w))) hero.ammo[w] = AMMO_MAX, mag[w] = cap(w), any = true;
    if (any) reloadT = 0, snd.play(SX_RELOAD, .7f);
    return any;
  }
  float reloadU() const { return reloadT > 0 ? 1 - reloadT / reloadD : 0; }  // 0..1 through the movement
  void reloading(float dt) {
    if (reloadT <= 0) return;
    const float a = reloadU();
    reloadT = std::max(0.f, reloadT - dt);
    const float b = reloadT > 0 ? reloadU() : 1;
    auto at = [&](float u) { return a < u && b >= u; };
    if (at(.16f)) snd.play(SX_CLICK, .45f, 0, .8f);
    if (at(.60f)) {
      mag[hero.weapon] = std::min(cap(hero.weapon), hero.ammo[hero.weapon]);
      snd.play(SX_RELOAD, .6f, 0, hero.weapon == WP_SMG ? .9f : 1.1f);
    }
    if (dry && at(.86f)) snd.play(SX_CLICK, .6f, 0, 1.25f);
  }

  // ---- where he looks and how the weapon throws the view about ----
  // Recoil is part of the direction he looks in, for the picture and for the bullet alike, so the middle of the picture is always where the next one goes.
  float wantP = 0, wantY = 0, kickP = 0, kickY = 0, climb = 0, bloom = 0, wall = 0, hot = 0;
  vec3 dir(float yaw, float pitch) const {
    const float p = clampf(pitch - kickP, -1.5f, 1.5f), y = yaw + kickY;
    return {cosf(p) * cosf(y), -sinf(p), cosf(p) * sinf(y)};
  }
  bool active() const { return on && hero.mode == PM_FOOT && !hero.dead && !hero.busted; }
  int burstIndex=0, lastGun=-1;
  float restT=1, impulseSide=0;
  unsigned discharge=0;
  static float drift(int shot) {
    // Smooth, repeatable direction changes over a magazine. Dispersion stays independent.
    float x=(float)(shot%30);
    return .66f*sinf(.42f*x+.12f)+.23f*sinf(.87f*x-.38f)+.10f;
  }
  void fired(bool smg, float ads, Rng &r) {
    if(lastGun!=hero.weapon || restT>(smg?.28f:.48f)) burstIndex=0;
    lastGun=hero.weapon; restT=0; discharge++;
    const int shot=burstIndex++;
    impulseSide=smg?drift(shot):r.r(-.75f,.75f);
    const float k = lerp(1.f, .72f, ads);
    const float up = (hero.weapon == WP_RIFLE ? .057f : smg ? tune("smg.up", .0105f) : tune("pistol.up", .034f)) * k * (smg ? 1.17f-.33f*smooth(0.f,8.f,(float)shot)+.052f*sinf(shot*2.7f) : r.r(.91f,1.08f));
    wantP += up;
    wantY += (smg ? tune("smg.side", .0062f) : tune("pistol.side", .009f)) * k * impulseSide;
    climb += up * (smg ? .22f : .08f);  // this much stays and has to be pulled down again
    bloom = std::min(smg ? .020f : .016f, bloom + (smg ? .0028f : .0075f));
    hot = std::min(1.f, hot + (smg ? .05f : .10f));
  }
  void settle(float dt, bool smg) {
    restT=std::min(restT+dt,1.f);
    wantP = damp(wantP, 0, smg ? 9.f : 7.f, dt);
    wantY = damp(wantY, 0, 8, dt);
    kickP = damp(kickP, wantP, 46, dt);
    kickY = damp(kickY, wantY, 46, dt);
    bloom = damp(bloom, 0, smg ? 6.f : 5.f, dt);
    hot = std::max(0.f, hot - dt * .35f);
  }
  // Half the angle of the cone the bullets fall into; the cross hairs show the same number.
  float spread(bool smg, float speed, bool ground, bool low, float ads) const {
    if (hero.weapon == WP_RIFLE)
      return lerp(.027f, .00018f, ads) + bloom*.3f + .001f*std::min(speed,7.f) + (ground ? 0 : .028f);
    const float hip = ((smg ? .016f : .010f) + .0022f * std::min(speed, 7.f) + (ground ? 0 : .03f)) * (low ? .65f : 1) + bloom;
    return lerp(hip, (smg ? .0032f : .0010f) + bloom * .28f + (ground ? 0 : .02f), ads);
  }

  // ---- what the last shots did ----
  float hitT = 9, killT = 9;
  bool head = false;
  struct Late {
    int id;
    vec3 p;
    float vol, pitch, t;
  };
  std::vector<Late> late;  // sounds from where a bullet arrived: they have to come back first
  void hit(bool head_, bool dead) {
    hitT = 0;
    head = head_;
    if (dead) killT = 0;
  }
  void sound(int id, vec3 p, float vol, float pitch, float away) { late.push_back({id, p, vol, pitch, away / 420 + away / 343}); }
  void step(float dt) {
    tidy();
    reloading(dt);
    settle(dt, hero.weapon == WP_SMG);
    hitT += dt;
    killT += dt;
    for (size_t i = 0; i < late.size();)
      if ((late[i].t -= dt) <= 0) {
        noiseAt(late[i].id, late[i].p, late[i].vol, late[i].pitch);
        late[i] = late.back();
        late.pop_back();
      } else
        i++;
  }

  // ---- the eye. rel: from his feet to the eye, set for every picture; muzzle: where the picture shows the end of the barrel, in the world ----
  vec3 rel{0, 1.62f, 0}, muzzle;
  float fovBase() const { return 2 * atanf(tanf((70 + 5 * wide) * PI / 360) * .5625f); }
};
static Fps fps;
