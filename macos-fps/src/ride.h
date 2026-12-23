#pragma once
// GRIDLOCK_RIDE=1: the real game in its real window plays half a minute by itself (walk, run, aim, fire, reload, rain at night), reports how evenly the
// pictures came and quits. Nothing is saved. GRIDLOCK_RIDE=/some/dir also writes ride.txt there. Included by game.h, before Window.
struct TestRide {
  const char *on = getenv("GRIDLOCK_RIDE");
  double t0 = 0, last = 0;
  std::vector<float> gap[2], cpu[2], gpu[2];
  int stage = -1, w = 0, h = 0;
  size_t covered = 0;  // pictures while the window could not be seen: then the game rests and the numbers say nothing
  bool over = false;
  void step(double now, float work, bool seen, int pw, int ph, Input &in, Held &held) {
    if (!on || over) return;
    if (!t0) t0 = last = now;
    const double t = now - t0;
    w = pw, h = ph;
    const int k = t > 3 && t < 14 ? 0 : t > 16 && t < 27 ? 1 : -1;
    covered += k >= 0 && !seen;
    if (k >= 0) gap[k].push_back((float)(now - last) * 1000), cpu[k].push_back(work), gpu[k].push_back(R.gpuMs);
    last = now;
    bool d[K_COUNT] = {};
    auto once = [&](int s, double at, const std::function<void()> &f) {
      if (stage < s && t >= at) stage = s, f();
    };
    once(0, .3, [&] { front.leave(), hero.equipStarterKit(), game.mode = Game::PLAY; });  // not through the menu: the pointer may lie on "quit"
    once(1, 1, [&] {
      player.toFoot({-60, 0, -1}, 0), mcam.yaw = 0, mcam.pitch = 0;
      gEnv.hour = 15, gEnv.rate = 0, front.sky = 1, hero.ammo[WP_SMG] = 300, hero.ammo[WP_PISTOL] = 99;
    });
    once(2, 1.5, [&] { in.hit[K_4] = true; });
    once(4, 9, [&] { in.hit[K_RESET] = true; });
    once(5, 11.5, [&] { in.hit[K_3] = true; });
    once(6, 14.2, [&] { gEnv.hour = 22, front.sky = 2, gEnv.rain = gEnv.wet = 1, in.hit[K_4] = true, mcam.yaw = 0; });
    once(8, 23, [&] { in.hit[K_RESET] = true; });
    if (*on == '/') once(3, 2.7, [&] { shot("day.ppm"); }), once(7, 15.4, [&] { shot("night.ppm"); });
    if (t > 1.5 && t < 27) {
      d[K_UP] = true;
      d[K_MANUAL] = fmod(t, 6) < 2.5;
      d[K_AIM] = fmod(t, 6) > 4;
      d[K_FIRE] = fmod(t, 6) > 3.2 && fmod(t, 1.) < .6;
      in.mx += 26 * sinf((float)t * 1.3f) * .5f;
    }
    held.pad(d, in);
    if (t > 27.5) report(), over = true;
  }
  // What the window shows, as it goes to the screen.
  void shot(const char *name) {
    std::vector<unsigned char> px((size_t)w * h * 4);
    glBindFramebuffer(GL_FRAMEBUFFER, 0);
    glPixelStorei(GL_PACK_ALIGNMENT, 1);
    glReadPixels(0, 0, w, h, GL_RGBA, GL_UNSIGNED_BYTE, px.data());
    if (FILE *f = fopen((std::string(on) + "/" + name).c_str(), "wb")) {
      fprintf(f, "P6 %d %d 255\n", w, h);
      for (int y = h - 1; y >= 0; y--)
        for (int x = 0; x < w; x++) fwrite(&px[((size_t)y * w + x) * 4], 1, 3, f);
      fclose(f);
    }
  }
  void report() {
    auto q = [](std::vector<float> v, double k) { return v.empty() ? 0.f : (std::sort(v.begin(), v.end()), v[(size_t)(k * (v.size() - 1))]); };
    std::string s;
    for (int k = 0; k < 2; k++) {
      float sum = 0;
      for (float g : gap[k]) sum += g;
      s += fmt("%s %s  %d x %d  %.1f FPS  between pictures %.1f / %.1f / %.1f ms  CPU %.1f / %.1f  GPU %.1f / %.1f   (median / 95%% / 99%%)\n", gMetal ? "Metal " : "OpenGL",
               k ? "night rain" : "afternoon ", R.W, R.H, sum > 0 ? 1000 * gap[k].size() / sum : 0, q(gap[k], .5), q(gap[k], .95), q(gap[k], .99), q(cpu[k], .5), q(cpu[k], .95),
               q(gpu[k], .5), q(gpu[k], .95));
    }
    if (covered) s += fmt("NOT VALID: the window was covered during %d pictures\n", (int)covered);
    fputs(s.c_str(), stderr);
    if (*on == '/') Saves::write(on, "ride.txt", s);
  }
};
static TestRide testRide;
