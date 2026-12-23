// ============================================================================
//  Light from the sky and from sunny walls, for everything near the camera.
//     A grid of points, 2 m apart in 6 heights, knows how much sky it sees, from
//     which side, and how much sunlight the walls and the ground around it throw
//     back. Worked out in the background from the solids of the city; the shader
//     blends between the points (ambient() in renderer.h). It holds for people
//     and cars as well, and for any hour, since only the visibility is stored.
// ============================================================================
struct AirLight {
  static const int N = Renderer::AIR, K = 6, M = 32, H = N * 2 + M * 2, RAYS = 40;  // points a side, heights, margin of the height map in metres, its size
  struct Job {
    std::vector<Solid> so;
    std::vector<float> h;
    std::vector<uint8_t> px;
    vec3 c, sun;  // c.y: height of the street
    std::atomic<bool> done{false};
    static float level(int k) { return 2.6f * (1 << k) - 1.9f; }  // .7, 3.3, 8.5, 19, 40, 81 m, as in ambient()
    void map() {
      h.assign(H * H, 0);
      for (const Solid &s : so) {
        const vec2 r = s.reach();
        const float ox = c.x - H / 2, oz = c.z - H / 2;
        const int a0 = std::max(0, (int)(s.cx - r.x - ox)), a1 = std::min(H - 1, (int)(s.cx + r.x - ox)), b0 = std::max(0, (int)(s.cz - r.y - oz)),
                  b1 = std::min(H - 1, (int)(s.cz + r.y - oz));
        float u, v;
        for (int b = b0; b <= b1; b++)
          for (int a = a0; a <= a1; a++)
            if (s.local(ox + a + .5f, oz + b + .5f, u, v)) h[b * H + a] = std::max(h[b * H + a], s.top(u) - c.y);
      }
    }
    // Walks through the height map from o (x and z in cells, y above the street). True when something is in the way, with the place and its normal.
    bool hit(vec3 o, vec3 d, float far, vec3 &at, vec3 &n) const {
      int a = (int)o.x, b = (int)o.z;
      const int sa = d.x > 0 ? 1 : -1, sb = d.z > 0 ? 1 : -1;
      const float ia = fabsf(d.x) > 1e-5f ? 1 / fabsf(d.x) : 1e9f, ib = fabsf(d.z) > 1e-5f ? 1 / fabsf(d.z) : 1e9f;
      float ta = (sa > 0 ? a + 1 - o.x : o.x - a) * ia, tb = (sb > 0 ? b + 1 - o.z : o.z - b) * ib, t = 0;
      n = {0, 1, 0};
      while (a >= 0 && b >= 0 && a < H && b < H) {
        const float top = h[b * H + a], y = o.y + d.y * t, leave = std::min(ta, tb);
        if (y < top) return at = o + d * t, true;
        if (d.y < 0)
          if (const float s = (top - o.y) / d.y; s <= leave) return at = o + d * s, n = {0, 1, 0}, true;
        if ((t = leave) > far) return false;
        if (ta < tb)
          a += sa, ta += ia, n = {(float)-sa, 0, 0};
        else
          b += sb, tb += ib, n = {0, 0, (float)-sb};
      }
      return false;
    }
    void row(int k, int j) {
      static const std::vector<vec3> dir = [] {
        std::vector<vec3> d;
        for (int i = 0; i < RAYS; i++) {
          const float y = 1 - (i + .5f) * 2 / RAYS, r = sqrtf(1 - y * y), a = i * 2.399963f;
          d.push_back({r * cosf(a), y, r * sinf(a)});
        }
        return d;
      }();
      for (int i = 0; i < N; i++) {
        const vec3 o{M + i * 2 + 1.01f, level(k), M + j * 2 + 1.01f};
        uint8_t *q = &px[((k * N + j) * N + i) * 4];
        if (h[(int)o.z * H + (int)o.x] > o.y) {  // inside a house: filled in from outside later
          q[0] = 255, q[3] = 255, q[1] = 0;
          continue;
        }
        float open = 0, back = 0, vx = 0, vz = 0;
        for (const vec3 &d : dir) {
          vec3 at, n, x;
          if (!hit(o, d, 90, at, n)) {
            if (d.y > 0) open++, vx += d.x, vz += d.z;
          } else if (sun.y > .02f) {
            const float l = dot(n, sun);
            if (l > 0 && !hit(at + n * .02f, sun, 120, x, n)) back += l;
          }
        }
        auto b8 = [](float v) { return (uint8_t)(sat(v) * 254); };
        q[0] = b8(open * 2 / RAYS), q[1] = std::max<uint8_t>(1, b8(vx * 2 / RAYS + .5f)), q[2] = b8(vz * 2 / RAYS + .5f), q[3] = b8(back * 2 / RAYS);
      }
    }
    void fill(int k) {  // points inside houses take over what their neighbours outside have, or it would be dark along every wall
      uint8_t *p = &px[k * N * N * 4];
      for (int pass = 0; pass < 3; pass++) {
        const std::vector<uint8_t> was(p, p + N * N * 4);
        for (int j = 0; j < N; j++)
          for (int i = 0; i < N; i++) {
            if (was[(j * N + i) * 4 + 1]) continue;
            int sum[4] = {}, m = 0;
            for (int b = std::max(0, j - 1); b <= std::min(N - 1, j + 1); b++)
              for (int a = std::max(0, i - 1); a <= std::min(N - 1, i + 1); a++)
                if (const uint8_t *w = &was[(b * N + a) * 4]; w[1]) {
                  m++;
                  for (int c = 0; c < 4; c++) sum[c] += w[c];
                }
            if (m)
              for (int c = 0; c < 4; c++) p[(j * N + i) * 4 + c] = (uint8_t)(sum[c] / m);
          }
      }
      for (int i = 0; i < N * N; i++)
        if (!p[i * 4 + 1]) p[i * 4] = 60, p[i * 4 + 1] = p[i * 4 + 2] = 127, p[i * 4 + 3] = 20;
    }
    void run(bool all) {
      map();
      px.resize(K * N * N * 4);
      auto line = [&](int r) { row(r / N, r % N); };
      if (all)
        inParallel(K * N, line);
      else
        for (int r = 0; r < K * N; r++) line(r);
      for (int k = 0; k < K; k++) fill(k);
      done = true;
    }
  };
  std::shared_ptr<Job> job;
  vec3 at{1e9f, 0, 0}, sun;
  int version = -1;
  double last = -9;
  void update(vec3 eye) {
    if (job && job->done) {
      R.airLight(job->px.data(), K, job->c);
      job.reset();
    }
    const double now = std::chrono::duration<double>(std::chrono::steady_clock::now().time_since_epoch()).count();
    const vec3 s{R.fr.sunT.x, R.fr.sunT.y, R.fr.sunT.z};
    const bool first = !R.fr.air.w;
    if (job || (!first && now - last < .7) || (len(flat(eye - at)) < 14 && dot(s, sun) > .9995f && version == W.version)) return;
    last = now, at = eye, sun = s, version = W.version;
    job = std::make_shared<Job>();
    job->c = {floorf(eye.x / 2) * 2, terrainY(eye.x, eye.z), floorf(eye.z / 2) * 2};
    job->sun = R.fr.sunC.y > .01f ? s : vec3{0, -1, 0};
    W.near(eye.x, eye.z, H * .5f, [&](int, const Solid &q) {  // what stands on the ground and is taller than a person. shortcut: the land counts as flat
      if (!q.thin && q.y0 < job->c.y + 2 && q.yb > job->c.y + 2.2f) job->so.push_back(q);
      return false;
    });
    if (first) {
      job->run(true);
      R.airLight(job->px.data(), K, job->c);
      job.reset();
    } else
      std::thread([j = job] {
        pthread_set_qos_class_self_np(QOS_CLASS_UTILITY, 0);
        j->run(false);
      }).detach();
  }
};
static AirLight airlight;
