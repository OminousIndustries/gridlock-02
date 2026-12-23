#include <map>
#include <set>
// ---- what has been knocked down ----------------------------------------------
// Every house in the city is a shell with one solid inside it. A hole in the wall is remembered as a Breach, a few numbers; everything else follows from
// those. The worker that builds a tile cuts the hole through whatever triangles are in its way, and behind it furnishes the rooms it laid open. The collision
// is worked out from the same numbers at once, so a hole can be walked through before the picture of it is ready. A block that is left and visited again is
// built with the same holes, down to the same bricks.
enum HurtKind { HK_BLAST, HK_SAWN, HK_FELL };
struct Breach {
  int tile = -1, src = -1, kind = HK_BLAST;  // src: which solid of its tile, counted as they were built
  vec3 c, n;                                 // the middle of the hole, and the way the wall there looked
  float r = 2, lf = 9, rt = 9, dn = 9, up = 9;  // radius, and how far it may reach before a corner, a floor or the roof stops it
  uint32_t seed = 1;
  float t = -1e9f;  // when it came about
  vec3 col{.5f, .3f, .24f};
  uint8_t mat = M_BRICK;
  bool in = false, foot = false;  // in: through a wall inside the house. foot: open down to the floor, so one can walk in
  vec3 V() const { return fabsf(n.y) > .7f ? vec3{1, 0, 0} : vec3{0, 1, 0}; }
  vec3 U() const { return cross(V(), n); }
  bool level() const { return fabsf(n.y) > .7f; }  // through a floor or a roof
  float half() const { return kind == HK_SAWN ? .60f : r * .74f; }
};
// What a house is made of, for the wrecker: its solids and its triangles are the runs from .. to of the lists of its tile.
static const int RAYS = 20;  // corners of a hole
// The ragged outline of a hole about its middle: one corner on each of RAYS rays. k > 1 gives the rings of bare brick and of soot around it.
static void facadeOutline(const Breach &b, vec2 *o, float k0 = 1, float k1 = 1, uint32_t salt = 0) {
  Rng g(b.seed), h(b.seed * 31u + salt);
  for (int i = 0; i < RAYS; i++) {
    const float a = TAU * (i + g.r(-.3f, .3f)) / RAYS, c = cosf(a), s = sinf(a), n = g.r(.80f, 1.14f) * (i & 1 ? .93f : 1.05f), w = g.r(.97f, 1.04f), j = h.r(k0, k1);
    float q = b.kind == HK_SAWN ? w / std::max(fabsf(c) / .62f, fabsf(s) / 1.12f) : b.r * n;
    if (b.foot && b.kind != HK_SAWN && s < -.12f) q = std::max(q, std::min(b.dn / -s * 1.02f, b.r * 1.6f));
    const float lim = std::min(std::min(c > 1e-4f ? b.rt / c : 1e9f, c < -1e-4f ? b.lf / -c : 1e9f), std::min(s > 1e-4f ? b.up / s : 1e9f, s < -1e-4f ? b.dn / -s : 1e9f));
    if (k1 <= 1)
      q = std::min(q, lim);
    else
      q = std::min(q, lim) * j + (b.kind == HK_SAWN ? .03f : .05f);
    o[i] = {c * q, s * q};
  }
}

// Cuts holes out of finished geometry.
struct Cutter {
  static const int MAXV = 20;
  struct Frag {
    int n = 0;
    Vtx v[MAXV];
    vec3 q[MAXV];
  };  // a convex piece of a triangle; q: the same corners seen from the hole: along the wall, up, out
  const Breach &b;
  vec3 U, V;
  vec2 hole[RAYS], bare[RAYS], soot[RAYS];
  float rh = 0, rs = 0, deep, out;
  explicit Cutter(const Breach &w, float in_, float out_) : b(w), U(w.U()), V(w.V()), deep(-in_), out(out_) {
    facadeOutline(b, hole);
    facadeOutline(b, bare, b.kind == HK_SAWN ? 1.02f : 1.05f, b.kind == HK_SAWN ? 1.08f : 1.34f, 5);
    facadeOutline(b, soot, b.kind == HK_SAWN ? 1.25f : 1.7f, b.kind == HK_SAWN ? 1.4f : 2.2f, 9);
    for (int i = 0; i < RAYS; i++) rh = std::max(rh, len(hole[i])), rs = std::max(rs, len(soot[i]));
  }
  vec3 to(vec3 p) const {
    p -= b.c;
    return {dot(p, U), dot(p, V), dot(p, b.n)};
  }
  // Splits f by the plane where dot(q, n) = d: what lies above it goes to a, the rest to z.
  static void split(const Frag &f, vec3 n, float d, Frag *a, Frag *z) {
    if (a) a->n = 0;
    if (z) z->n = 0;
    for (int i = 0; i < f.n; i++) {
      const int j = (i + 1) % f.n;
      const float s = dot(f.q[i], n) - d, t = dot(f.q[j], n) - d;
      auto put = [](Frag *o, const Vtx &v, vec3 q) {
        if (o && o->n < MAXV) o->v[o->n] = v, o->q[o->n++] = q;
      };
      if (s >= 0) put(a, f.v[i], f.q[i]);
      if (s <= 0) put(z, f.v[i], f.q[i]);
      if ((s > 0 && t < 0) || (s < 0 && t > 0)) {
        const float k = s / (s - t);
        const Vtx &A = f.v[i], &B = f.v[j];
        Vtx m = A;
        m.p = lerp(A.p, B.p, k);
        m.n = lerp(A.n, B.n, k);
        m.uv = A.uv + (B.uv - A.uv) * k;
        for (int e = 0; e < 4; e++) m.c[e] = (uint8_t)lrintf(lerp(A.c[e], B.c[e], k));
        const vec3 q = lerp(f.q[i], f.q[j], k);
        put(a, m, q);
        put(z, m, q);
      }
    }
  }
  static void put(Mesh &m, const Frag &f) {
    if (f.n < 3) return;
    vec3 a{0, 0, 0};
    for (int i = 2; i < f.n; i++) a += cross(f.v[i - 1].p - f.v[0].p, f.v[i].p - f.v[0].p);
    if (dot(a, a) < 4e-9f) return;  // a sliver
    const uint32_t k = (uint32_t)m.v.size();
    m.v.insert(m.v.end(), f.v, f.v + f.n);
    for (int i = 2; i < f.n; i++) {
      m.i.push_back(k);
      m.i.push_back(k + i - 1);
      m.i.push_back(k + i);
    }
  }
  static vec3 nor(vec2 a, vec2 c) {  // across the line from a to c, pointing away from the middle of the hole
    vec2 e = norm(c - a);
    return {e.y, -e.x, 0};
  }
  static bool walls(uint8_t m) { return m == M_BRICK || m == M_STONE || m == M_FACADE || m == M_CURTAIN || m == M_PLAIN; }
  void darken(Frag &f) const {
    for (int i = 0; i < f.n; i++) {
      const float d = len(vec2{f.q[i].x, f.q[i].y}) / rh, k = b.kind == HK_SAWN ? 1 : lerp(.30f, 1, smooth(.75f, 1.85f, d));
      for (int e = 0; e < 3; e++) f.v[i].c[e] = (uint8_t)(f.v[i].c[e] * k);
    }
  }
  // One triangle: whatever of it survives goes to m. Returns false when it is out of reach and may stay as it is.
  bool eat(Mesh &m, const Vtx &A, const Vtx &B, const Vtx &C, bool pane) const {
    Frag f;
    f.n = 3;
    f.v[0] = A;
    f.v[1] = B;
    f.v[2] = C;
    for (int i = 0; i < 3; i++) f.q[i] = to(f.v[i].p);
    const vec3 *q = f.q;
    const float w0 = std::min({q[0].z, q[1].z, q[2].z}), w1 = std::max({q[0].z, q[1].z, q[2].z});
    if (w1 < deep || w0 > out) return false;
    if (std::min({q[0].x, q[1].x, q[2].x}) > rs || std::max({q[0].x, q[1].x, q[2].x}) < -rs || std::min({q[0].y, q[1].y, q[2].y}) > rs ||
        std::max({q[0].y, q[1].y, q[2].y}) < -rs)
      return false;
    const uint8_t mat = A.m[0];
    if (famOf(mat) == FM_GROUND || (mat == M_GRASS && !b.level())) return false;
    const vec3 mid = (q[0] + q[1] + q[2]) / 3;
    const float at = len(vec2{std::min({q[0].x, q[1].x, q[2].x}) + std::max({q[0].x, q[1].x, q[2].x}), std::min({q[0].y, q[1].y, q[2].y}) + std::max({q[0].y, q[1].y, q[2].y})}) * .5f;  // the same for both halves of a window
    if (pane) return at < rh * 1.25f;  // glass near a blast is gone altogether
    const float area = len(cross(B.p - A.p, C.p - A.p));
    if (mat == M_WINDOW && b.kind == HK_BLAST && at < rh * 1.7f && area < 12) {  // a blown window: a black hole with the sash still in it
      const uint32_t k = (uint32_t)m.v.size();
      for (int i = 0; i < 3; i++) {
        Vtx v = f.v[i];
        v.m[0] = M_PLAIN;
        v.m[1] = 240;
        v.m[2] = v.m[3] = 0;
        v.c[0] = v.c[1] = v.c[2] = 9;
        f.v[i] = v;
      }
      if (at > rh * 1.1f) {
        m.v.insert(m.v.end(), f.v, f.v + 3);
        for (int i = 0; i < 3; i++) m.i.push_back(k + i);
        return true;
      }
    }
    const bool face = fabsf(dot(norm(A.n), b.n)) > .7f && fabsf(mid.z) < .5f && walls(f.v[0].m[0]) && area > .15f;
    Frag a, z, c, d, e;
    if (w0 < deep) {
      split(f, {0, 0, 1}, deep, &a, &z);
      put(m, z);
      f = a;
    }
    if (w1 > out) {
      split(f, {0, 0, 1}, out, &z, &a);
      put(m, z);
      f = a;
    }
    for (int i = 0; i < RAYS && f.n > 2; i++) {
      const vec2 h0 = hole[i], h1 = hole[(i + 1) % RAYS];
      const vec2 r0 = norm(h0), r1 = norm(h1);
      split(f, {-r0.y, r0.x, 0}, 0, &a, nullptr);
      if (a.n < 3) continue;
      split(a, {r1.y, -r1.x, 0}, 0, &c, nullptr);
      if (c.n < 3) continue;
      vec3 g = nor(h0, h1);
      split(c, g, g.x * h0.x + g.y * h0.y, &d, nullptr);
      if (d.n < 3) continue;
      if (face) {
        const vec2 b0 = bare[i], b1 = bare[(i + 1) % RAYS], s0 = soot[i], s1 = soot[(i + 1) % RAYS];
        g = nor(b0, b1);
        split(d, g, g.x * b0.x + g.y * b0.y, &e, &a);
        if (a.n > 2) {  // the finish is off: what the wall is built of
          const bool br = b.mat == M_BRICK || b.mat == M_FACADE;
          const vec3 col = b.in ? vec3{.62f, .57f, .50f} : br ? lerp(b.col, vec3{.44f, .23f, .17f}, .55f) : vec3{.50f, .49f, .46f};
          for (int j = 0; j < a.n; j++) {
            Vtx &v = a.v[j];
            v.m[0] = br && !b.in ? M_BRICK : M_STONE;
            v.m[1] = 235;
            v.m[2] = 0;
            v.m[3] = 128;
            v.uv = {a.q[j].x, a.q[j].y};
            v.c[0] = MB::b8(col.x);
            v.c[1] = MB::b8(col.y);
            v.c[2] = MB::b8(col.z);
          }
          darken(a);
          put(m, a);
        }
        if (e.n < 3) continue;
        g = nor(s0, s1);
        split(e, g, g.x * s0.x + g.y * s0.y, &c, &a);
        darken(a);
        put(m, a);
        put(m, c);
      } else {
        darken(d);
        put(m, d);
      }
    }
    return true;
  }
  void run(Mesh &m, bool pane = false, uint32_t from = 0, uint32_t to_ = ~0u) const {
    if (m.i.empty()) return;
    const float R = rs + std::max(out, -deep);
    const vec3 lo = b.c - vec3{R, R, R}, hi = b.c + vec3{R, R, R};
    to_ = std::min(to_, (uint32_t)m.i.size());
    size_t w = from;
    Mesh o;
    for (size_t k = from; k + 2 < to_; k += 3) {
      const Vtx &A = m.v[m.i[k]], &B = m.v[m.i[k + 1]], &C = m.v[m.i[k + 2]];
      auto off = [&](float a, float c, float e, float l, float h) { return (a < l && c < l && e < l) || (a > h && c > h && e > h); };
      const bool keep = off(A.p.x, B.p.x, C.p.x, lo.x, hi.x) || off(A.p.z, B.p.z, C.p.z, lo.z, hi.z) || off(A.p.y, B.p.y, C.p.y, lo.y, hi.y) || !eat(o, A, B, C, pane);
      if (keep) {
        m.i[w] = m.i[k];
        m.i[w + 1] = m.i[k + 1];
        m.i[w + 2] = m.i[k + 2];
        w += 3;
      }
    }
    if (to_ < m.i.size())
      m.i.erase(m.i.begin() + w, m.i.begin() + to_);
    else
      m.i.resize(w);
    const uint32_t v0 = (uint32_t)m.v.size();
    m.v.insert(m.v.end(), o.v.begin(), o.v.end());
    for (uint32_t i : o.i) m.i.push_back(v0 + i);
  }
};

// A house opened up: its solid divided into storeys and rooms, and which of the rooms can be got into.
struct Ruin {
  static constexpr float DECK = .26f, WALL = .30f;
  struct Room {
    int i, j, k;
    float y0, y1;
    Poly p;
  };
  struct Item {
    int kind;
    vec3 c, h;
    float x, z;
    int turn;
  };  // c, h: its box in the world's terms along the house; x, z: where in its room; turn: quarter turns
  Poly p;
  vec2 u{1, 0}, w{0, 1};
  float u0 = 0, w0 = 0, du = 5, dw = 5, y0 = 0, y1 = 0;
  int nu = 1, nw = 1, ns = 1, surf = SF_BRICK;
  uint32_t seed = 1;
  std::vector<float> lv;
  std::vector<uint8_t> open;

  static bool fits(const Solid &s) {  // what counts as a house: thick, tall and built of brick or boards
    if (s.thin || s.prop >= 0 || s.G < 0 || (s.t != SOL_BOX && s.t != SOL_POLY) || (s.surf != SF_BRICK && s.surf != SF_WOOD)) return false;
    return std::min(s.hx, s.hz) > 2.2f && s.yb - s.y0 > 2.9f;
  }
  static Poly plan(const Solid &s) {
    Poly o;
    if (s.t == SOL_POLY)
      for (int i = 0; i < s.np; i++) o.push_back(s.pt[i] + vec2{s.cx, s.cz});
    else
      for (vec2 q : {vec2{-1, -1}, vec2{1, -1}, vec2{1, 1}, vec2{-1, 1}})
        o.push_back({s.cx + q.x * s.hx * s.cs - q.y * s.hz * s.sn, s.cz + q.x * s.hx * s.sn + q.y * s.hz * s.cs});
    return o;
  }
  // front: the way the first wall that was hit looks.
  void lay(const Solid &s, vec3 front, uint32_t sd) {
    p = plan(s);
    surf = s.surf;
    seed = sd;
    if (fabsf(front.y) > .7f) {
      float best = 0;
      for (size_t i = 0; i < p.size(); i++) {
        vec2 e = p[(i + 1) % p.size()] - p[i];
        if (len(e) > best) best = len(e), front = norm(vec3{e.y, 0, -e.x});
      }
    }
    front = norm(flat(front));
    u = {front.z, -front.x};
    w = {-front.x, -front.z};
    float u1 = -1e9f, w1 = -1e9f;
    u0 = w0 = 1e9f;
    for (vec2 q : p) {
      u0 = std::min(u0, dot(q, u));
      u1 = std::max(u1, dot(q, u));
      w0 = std::min(w0, dot(q, w));
      w1 = std::max(w1, dot(q, w));
    }
    nu = std::max(1, (int)roundf((u1 - u0) / 5.4f));
    nw = std::max(1, (int)roundf((w1 - w0) / 5.0f));
    du = (u1 - u0) / nu;
    dw = (w1 - w0) / nw;
    y0 = s.y0;
    y1 = s.yb;
    const float land = terrainY(s.cx, s.cz), base = s.y0 < land + CURB ? land + CURB : s.y0;
    lv = {base};
    if (s.F > 0) {
      for (float y = s.G; y < y1 - 1.6f; y += s.F)
        if (y > base + 1.6f) lv.push_back(y);
    } else {
      const int n = std::max(1, (int)roundf((y1 - base) / 3.5f));
      for (int k = 1; k < n; k++) lv.push_back(base + (y1 - base) * k / n);
    }
    lv.push_back(y1);
    ns = (int)lv.size() - 1;
    open.assign((size_t)nu * nw * ns, 0);
  }
  bool has(int i, int j, int k) const { return i >= 0 && j >= 0 && k >= 0 && i < nu && j < nw && k < ns && open[((size_t)k * nw + j) * nu + i]; }
  Poly cells(int i0, int i1, int j0, int j1) const {
    Poly q = p;
    if (i0 > 0) q = clipPoly(q, u * (u0 + i0 * du), u);
    if (i1 < nu - 1) q = clipPoly(q, u * (u0 + (i1 + 1) * du), u * -1.f);
    if (j0 > 0) q = clipPoly(q, w * (w0 + j0 * dw), w);
    if (j1 < nw - 1) q = clipPoly(q, w * (w0 + (j1 + 1) * dw), w * -1.f);
    return q;
  }
  bool inside(vec2 q, float pad) const {
    for (size_t i = 0; i < p.size(); i++) {
      vec2 e = norm(p[(i + 1) % p.size()] - p[i]), d = q - p[i];
      if (e.x * d.y - e.y * d.x < pad) return false;
    }
    return true;
  }
  int storey(float y) const {
    int k = 0;
    while (k + 1 < ns && y >= lv[k + 1] - DECK * .5f) k++;
    return k;
  }
  void unlock(vec2 q, int k) {
    if (k < 0 || k >= ns || !inside(q, .12f)) return;
    const int i = std::max(0, std::min(nu - 1, (int)floorf((dot(q, u) - u0) / du))), j = std::max(0, std::min(nw - 1, (int)floorf((dot(q, w) - w0) / dw)));
    if (fabsf(polyArea(cells(i, i, j, j))) > 2.4f) open[((size_t)k * nw + j) * nu + i] = 1;
  }
  void hit(const Breach &b) {
    if (b.kind == HK_FELL) return;
    const float R = b.half();
    if (b.level()) {
      for (int k : {storey(b.c.y - 1), storey(b.c.y + .7f)})
        if (b.c.y + .7f < y1 || k == storey(b.c.y - 1))
          for (vec2 o : {vec2{0, 0}, vec2{R, 0}, vec2{-R, 0}, vec2{0, R}, vec2{0, -R}}) unlock(vec2{b.c.x, b.c.z} + o, k);
      return;
    }
    const float a = b.c.y - std::min(b.dn, b.kind == HK_SAWN ? 1.1f : b.r * 1.16f), c = b.c.y + std::min(b.up, b.kind == HK_SAWN ? 1.f : b.r * 1.16f);
    const vec3 U = b.U();
    for (int k = 0; k < ns; k++) {
      if (std::min(c, lv[k + 1] - DECK) - std::max(a, lv[k]) < .06f) continue;
      for (int s = -1; s <= (b.in ? 1 : -1); s += 2)
        for (float t : {-1.f, 0.f, 1.f}) {
          const float X = std::max(R, b.kind == HK_SAWN ? .6f : b.r * 1.16f);  // all that can be seen into
          const vec3 q = b.c + b.n * (.75f * s) + U * (t < 0 ? -std::min(b.lf, X) : t > 0 ? std::min(b.rt, X) : 0.f);
          unlock({q.x, q.z}, k);
        }
    }
  }
  std::vector<Room> rooms() const {
    std::vector<Room> o;
    for (int k = 0; k < ns; k++)
      for (int j = 0; j < nw; j++)
        for (int i = 0; i < nu; i++)
          if (has(i, j, k)) o.push_back({i, j, k, lv[k], lv[k + 1] - DECK, cells(i, i, j, j)});
    return o;
  }
  // What is on the far side of an edge of a room: -1 the street, 0 a room still shut, 1 an open one.
  int beyond(const Room &q, vec2 m, vec2 n, int *ni = nullptr) const {
    const vec2 t = m + n * .3f;
    if (!inside(t, .02f)) return -1;
    const int i = std::max(0, std::min(nu - 1, (int)floorf((dot(t, u) - u0) / du))), j = std::max(0, std::min(nw - 1, (int)floorf((dot(t, w) - w0) / dw)));
    if (ni) *ni = j * nu + i;
    return has(i, j, q.k) ? 1 : 0;
  }
  static void prism(std::vector<Solid> &o, Poly q, float a, float b, int surf) {  // any convex outline: a solid holds six corners, so a rounder one is halved
    if (q.size() < 3 || b - a < .02f || fabsf(polyArea(q)) < .04f) return;
    if (q.size() > 6) {
      const size_t m = q.size() / 2;
      prism(o, Poly(q.begin(), q.begin() + m + 1), a, b, surf);
      Poly r(q.begin() + m, q.end());
      r.push_back(q[0]);
      prism(o, r, a, b, surf);
      return;
    }
    Kit k;
    k.solidPoly(q, a, b, surf);
    o.push_back(k.sol[0]);
  }
  // A floor or a roof, less the holes in it.
  void deck(std::vector<Solid> &o, const std::vector<Breach> &br, float a, float b, bool whole) const {
    std::vector<Poly> q{p};
    if (!whole)
      for (const Breach &h : br)
        if (h.kind != HK_FELL && h.level() && fabsf(h.c.y - b) < .7f) {
          const float R = h.half();
          const vec2 c{h.c.x, h.c.z};
          std::vector<Poly> r;
          for (Poly &e : q) {
            r.push_back(clipPoly(e, c - u * R, u * -1.f));
            r.push_back(clipPoly(e, c + u * R, u));
            const Poly m = clipPoly(clipPoly(e, c - u * R, u), c + u * R, u * -1.f);
            r.push_back(clipPoly(m, c - w * R, w * -1.f));
            r.push_back(clipPoly(m, c + w * R, w));
          }
          q.clear();
          for (Poly &e : r)
            if (e.size() > 2 && fabsf(polyArea(e)) > .04f) q.push_back(e);
        }
    for (Poly &e : q) prism(o, e, a, b, whole ? surf : (int)SF_WOOD);
  }
  // What is left to walk on and bump into.
  std::vector<Solid> solids(const std::vector<Breach> &br) const {
    std::vector<Solid> o;
    float from = y0;
    bool shut = true;
    for (int k = 0; k < ns; k++) {
      bool any = false;
      for (int q = 0; q < nu * nw; q++) any |= open[(size_t)k * nw * nu + q] != 0;
      if (!any) {
        shut = true;
        continue;
      }
      deck(o, br, from, lv[k] + .012f, shut);
      const float a = lv[k], b = lv[k + 1] - DECK;
      from = b;
      shut = false;
      auto row = [&](int j) {
        for (int i = 0; i < nu; i++)
          if (has(i, j, k)) return true;
        return false;
      };
      for (int j = 0; j < nw; j++) {
        if (!row(j)) {
          int e = j;
          while (e + 1 < nw && !row(e + 1)) e++;
          prism(o, cells(0, nu - 1, j, e), a, b, surf);
          j = e;
          continue;
        }
        for (int i = 0; i < nu; i++)
          if (!has(i, j, k)) {
            int e = i;
            while (e + 1 < nu && !has(e + 1, j, k)) e++;
            prism(o, cells(i, e, j, j), a, b, surf);
            i = e;
          }
      }
    }
    if (shut)
      prism(o, p, from, y1, surf);
    else
      deck(o, br, from, y1, false);
    for (const Room &q : rooms()) {
      for (size_t e = 0; e < q.p.size(); e++) {
        const vec2 A = q.p[e], B = q.p[(e + 1) % q.p.size()], d = norm(B - A), n{d.y, -d.x}, m = (A + B) * .5f;
        const float L = len(B - A);
        if (L < .12f) continue;
        int other = 0;
        const int bey = beyond(q, m, n, &other);
        if (bey == 0 || (bey == 1 && other < q.j * nu + q.i)) continue;  // a shut room is solid; a wall between two is made once
        const float th = bey < 0 ? WALL : .16f;
        const vec2 off = n * (bey < 0 ? -th * .5f : 0.f);
        struct Gap {
          float a, b, lo, hi;
        };
        std::vector<Gap> gap;
        std::vector<float> cut{0, L};
        for (const Breach &h : br) {
          if (h.kind == HK_FELL || h.level()) continue;
          const vec2 hn{h.n.x, h.n.z}, c{h.c.x, h.c.z};
          if (fabsf(dot(hn, n)) < .7f || fabsf(dot(m - c, n)) > .75f) continue;
          const float s = dot(c - A, d), g = dot(vec2{h.U().x, h.U().z}, d), R = h.half(), l = std::min(R, g > 0 ? h.lf : h.rt), r = std::min(R, g > 0 ? h.rt : h.lf);
          Gap t{std::max(0.f, s - l), std::min(L, s + r), h.c.y - (h.kind == HK_SAWN ? 1.2f : R), h.c.y + std::min(h.up, h.kind == HK_SAWN ? 1.08f : R)};
          if (h.foot || t.lo < q.y0 + .5f) t.lo = std::min(t.lo, q.y0);
          if (t.hi > q.y1 - .45f) t.hi = q.y1;
          if (t.a >= t.b || t.hi <= q.y0 + .3f || t.lo >= q.y1) continue;
          gap.push_back(t);
          cut.push_back(t.a);
          cut.push_back(t.b);
        }
        std::sort(cut.begin(), cut.end());
        for (size_t s = 0; s + 1 < cut.size(); s++) {
          const float sa = cut[s], sb = cut[s + 1], sm = (sa + sb) * .5f;
          if (sb - sa < .02f) continue;
          std::vector<vec2> y;
          for (const Gap &t : gap)
            if (sm > t.a && sm < t.b) y.push_back({t.lo, t.hi});
          std::sort(y.begin(), y.end(), [](vec2 a, vec2 b) { return a.x < b.x; });
          float at = q.y0;
          y.push_back({q.y1, q.y1});
          for (vec2 t : y) {
            if (t.x - at > .05f) {
              const vec2 c = A + d * sm + off;
              Kit k;
              k.solid(SOL_BOX, {c.x, 0, c.y}, {(sb - sa) * .5f, 0, th * .5f}, atan2f(d.y, d.x), at, t.x, t.x, surf);
              o.push_back(k.sol[0]);
            }
            at = std::max(at, t.y);
          }
        }
      }
      for (const Item &t : goods(q, br))
        if (t.h.y > .2f) {
          Kit k;
          k.solid(SOL_BOX, {t.c.x, 0, t.c.z}, {t.h.x, 0, t.h.z}, atan2f(u.y, u.x), t.c.y - t.h.y, t.c.y + t.h.y, t.c.y + t.h.y, SF_WOOD);
          o.push_back(k.sol[0]);
        }
    }
    return o;
  }

  // ---- what people keep in their rooms ----
  enum { IT_SOFA, IT_CHAIR, IT_TABLE, IT_TV, IT_BED, IT_NIGHT, IT_WARDROBE, IT_BOOKS, IT_FRIDGE, IT_STOVE, IT_SINK, IT_TUB, IT_TOILET, IT_DESK, IT_FILES, IT_RACK, IT_CRATES, IT_COUNTER, IT_LAMP, IT_PLANT, IT_N };
  static vec3 size(int k) {  // half width, half height, half depth
    static const vec3 s[IT_N] = {{1.0f, .42f, .45f}, {.42f, .45f, .42f}, {.60f, .38f, .42f}, {.52f, .55f, .28f}, {.78f, .32f, 1.02f}, {.24f, .28f, .22f}, {.62f, 1.0f, .30f},
                                 {.55f, .98f, .17f}, {.36f, .88f, .36f}, {.38f, .47f, .34f}, {.75f, .47f, .32f}, {.40f, .30f, .80f}, {.22f, .40f, .34f}, {.78f, .38f, .40f},
                                 {.24f, .68f, .33f}, {.85f, 1.05f, .28f}, {.62f, .60f, .50f}, {1.1f, .52f, .32f}, {.20f, .80f, .20f}, {.22f, .55f, .22f}};
    return s[k];
  }
  uint32_t mark(const Room &q) const { return seed * 7919u + (uint32_t)(q.i * 131 + q.j * 1721 + q.k * 23); }
  // 0 shop, 1 living room, 2 bedroom, 3 kitchen, 4 bathroom, 5 office, 6 store room
  int use(const Room &q) const {
    Rng r(mark(q));
    if (q.k == 0 && lv[0] < terrainY(p[0].x, p[0].y) + 1) return q.j == 0 ? 0 : r.chance(.6f) ? 6 : 0;
    if (ns > 9) return r.chance(.8f) ? 5 : 6;
    static const int k[] = {1, 2, 3, 1, 2, 4, 1, 2};
    return k[r.i(8)];
  }
  // The box of a room in the terms of the house: x along the front, z negative going in.
  bool box(const Room &q, float &x0, float &x1, float &z0, float &z1) const {
    x0 = u0 + q.i * du + .34f;
    x1 = u0 + (q.i + 1) * du - .34f;
    z1 = -(w0 + q.j * dw + .40f);
    z0 = -(w0 + (q.j + 1) * dw - .34f);
    for (float x : {x0, x1})
      for (float z : {z0, z1})
        if (!inside(u * x - w * z, .1f)) return false;
    return true;
  }
  vec3 world(float x, float y, float z) const {
    const vec2 q = u * x - w * z;
    return {q.x, y, q.y};
  }
  std::vector<Item> goods(const Room &q, const std::vector<Breach> &br) const {
    std::vector<Item> o;
    float x0, x1, z0, z1;
    if (!box(q, x0, x1, z0, z1)) return o;
    Rng r(mark(q) + 77);
    const float W = x1 - x0, D = z1 - z0;
    // side 0: along the back wall, 1: the left one, 2: the right one, 3: out in the room. s: how far along
    auto put = [&](int k, int side, float s) {
      vec3 h = size(k);
      const bool turned = side == 1 || side == 2;
      vec3 e = turned ? vec3{h.z, h.y, h.x} : h;
      if (e.x * 2 > W || e.z * 2 > D) return;
      float x = side == 1 ? x0 + e.x : side == 2 ? x1 - e.x : lerp(x0 + e.x, x1 - e.x, s), z = side == 0 ? z0 + e.z : lerp(z0 + e.z, z1 - e.z, side == 3 ? .5f : s);
      if (k == IT_BED && side == 0) z = z0 + e.z;
      for (const Item &t : o)
        if (fabsf(t.x - x) < e.x + t.h.x + .05f && fabsf(t.z - z) < e.z + t.h.z + .05f) return;
      const vec3 c = world(x, q.y0 + .012f + h.y, z);
      for (const Breach &b : br)
        if (b.kind != HK_FELL && len(b.c - c) < b.r * (b.kind == HK_SAWN ? .9f : .85f) + std::max(e.x, e.z)) return;  // that one is all over the street now
      o.push_back({k, c, e, x, z, side == 1 ? 1 : side == 2 ? 3 : 0});
    };
    switch (use(q)) {
      case 0:
        for (int s = 1; s < 3; s++) put(IT_RACK, s, .1f), put(IT_RACK, s, r.r(.5f, .7f));
        put(IT_COUNTER, 0, r.r(.2f, .5f));
        put(IT_RACK, 0, 1);
        break;
      case 1:
        put(IT_SOFA, 0, r.r(.2f, .8f));
        put(IT_TABLE, 3, .5f);
        put(IT_TV, r.chance(.5f) ? 1 : 2, .4f);
        put(IT_BOOKS, 0, 0);
        put(IT_LAMP, 0, 1);
        put(IT_CHAIR, r.chance(.5f) ? 1 : 2, .75f);
        put(IT_PLANT, 2, 0);
        break;
      case 2:
        put(IT_BED, 0, r.r(.3f, .7f));
        put(IT_NIGHT, 0, 0);
        put(IT_LAMP, 0, 1);
        put(IT_WARDROBE, r.chance(.5f) ? 1 : 2, .5f);
        put(IT_BOOKS, r.chance(.5f) ? 1 : 2, .8f);
        break;
      case 3:
        put(IT_FRIDGE, 0, 0);
        put(IT_SINK, 0, .5f);
        put(IT_STOVE, 0, 1);
        put(IT_TABLE, 3, .4f);
        put(IT_CHAIR, 3, .95f);
        break;
      case 4:
        put(IT_TUB, r.chance(.5f) ? 1 : 2, .2f);
        put(IT_TOILET, 0, .5f);
        put(IT_SINK, 0, 0);
        break;
      case 5:
        put(IT_DESK, 0, .15f);
        put(IT_FILES, 0, .6f);
        put(IT_FILES, 0, .75f);
        put(IT_DESK, r.chance(.5f) ? 1 : 2, .6f);
        put(IT_PLANT, 0, 1);
        put(IT_BOOKS, 1, 0);
        break;
      default:
        put(IT_RACK, 0, .1f);
        put(IT_RACK, 0, .9f);
        put(IT_CRATES, 1, .5f);
        put(IT_CRATES, 2, r.r(.4f, .8f));
        break;
    }
    return o;
  }
  // Draws one of them standing on y = 0 around the origin, its face to +z.
  static void draw(MB &m, int k, Rng &r) {
    const vec3 h = size(k);
    static const unsigned cloth[] = {0x7a3a34, 0x3c5a56, 0x8a6a3a, 0x4a4a62, 0x6a6a52, 0x9a7a62}, woods[] = {0x6a4426, 0x4a2e1c, 0x8a6238, 0x3a2820};
    const Finish wood = S(woods[r.i(4)], M_WOOD, .6f), steel = S(0x9aa0a2, M_METAL, .4f, 0, .6f), white = S(0xd8d6cc, M_PLAIN, .3f);
    const vec3 fab = rgb(cloth[r.i(6)]);
    switch (k) {
      case IT_SOFA:
        m.st = S(fab, M_CLOTH, .95f);
        m.roundBox({0, .22f, .02f}, {h.x, .14f, h.z}, .05f);
        m.roundBox({0, .56f, -h.z + .12f}, {h.x, .28f, .12f}, .06f);
        for (float s : {-1.f, 1.f}) m.roundBox({s * (h.x - .1f), .40f, .04f}, {.1f, .2f, h.z - .06f}, .06f);
        m.st = S(fab * 1.15f, M_CLOTH, .95f);
        for (float s : {-.44f, .44f}) m.roundBox({s, .42f, .10f}, {.42f, .08f, .32f}, .05f);
        m.st = wood;
        for (float s : {-1.f, 1.f})
          for (float t : {-1.f, 1.f}) m.box({s * (h.x - .1f), .04f, t * (h.z - .08f)}, {.03f, .04f, .03f}, 8);
        break;
      case IT_CHAIR:
        m.st = wood;
        for (float s : {-1.f, 1.f}) {
          m.box({s * .19f, .22f, .19f}, {.02f, .22f, .02f});
          m.box({s * .19f, .45f, -.19f}, {.02f, .45f, .02f});
        }
        for (float y : {.62f, .74f, .86f}) m.box({0, y, -.19f}, {.19f, .03f, .012f});
        m.st = S(fab, M_CLOTH, .9f);
        m.roundBox({0, .46f, 0}, {.22f, .03f, .22f}, .02f);
        break;
      case IT_TABLE:
        m.st = wood;
        m.roundBox({0, h.y * 2 - .025f, 0}, {h.x, .025f, h.z}, .01f);
        for (float s : {-1.f, 1.f})
          for (float t : {-1.f, 1.f}) m.box({s * (h.x - .07f), h.y - .02f, t * (h.z - .07f)}, {.028f, h.y - .02f, .028f}, 8);
        m.st = S(0xe8e4d8, M_PLAIN, .2f);
        m.cyl({.2f, h.y * 2, .1f}, {.2f, h.y * 2 + .012f, .1f}, .12f, .12f, 12);
        m.st = S(0xb03a2a, M_PLAIN, .3f);
        m.cyl({-.2f, h.y * 2, -.05f}, {-.2f, h.y * 2 + .1f, -.05f}, .035f, .04f, 9);
        break;
      case IT_TV:
        m.st = wood;
        m.box({0, .25f, 0}, {h.x, .25f, h.z});
        m.st = S(0x1c1c1e, M_PLAIN, .4f);
        m.roundBox({0, .80f, -.02f}, {.40f, .29f, .22f}, .03f);
        m.st = S(0x20303a, M_PLAIN, .08f, .02f);
        m.roundBox({-.05f, .81f, .20f}, {.30f, .23f, .012f}, .01f);
        m.st = steel;
        m.cyl({.31f, .92f, .2f}, {.31f, .92f, .22f}, .025f, .025f, 8);
        m.cyl({.31f, .84f, .2f}, {.31f, .84f, .22f}, .025f, .025f, 8);
        m.cyl({0, 1.08f, -.05f}, {-.22f, 1.42f, -.05f}, .005f, .005f, 4, false);
        m.cyl({0, 1.08f, -.05f}, {.22f, 1.42f, -.05f}, .005f, .005f, 4, false);
        break;
      case IT_BED:
        m.st = wood;
        m.box({0, .5f, -h.z + .03f}, {h.x, .5f, .03f});
        m.box({0, .15f, 0}, {h.x, .1f, h.z});
        m.st = S(0xe6e2d8, M_CLOTH, .95f);
        m.roundBox({0, .36f, .03f}, {h.x - .03f, .13f, h.z - .05f}, .05f);
        m.st = S(fab, M_CLOTH, .95f);
        m.roundBox({0, .39f, .28f}, {h.x + .02f, .13f, h.z - .27f}, .05f);
        m.st = S(0xf2efe6, M_CLOTH, .95f);
        for (float s : {-.36f, .36f}) m.roundBox({s, .54f, -h.z + .30f}, {.31f, .07f, .19f}, .06f);
        break;
      case IT_NIGHT:
        m.st = wood;
        m.box({0, h.y, 0}, h);
        m.st = S(rgb(0xc8a86a), M_METAL, .3f, 0, .8f);
        for (float y : {.18f, .40f}) m.ball({0, y, h.z + .01f}, {.015f, .015f, .015f}, 6, 4);
        break;
      case IT_WARDROBE:
        m.st = wood;
        m.box({0, h.y, 0}, h);
        m.st = S(wood.col * .86f, M_WOOD, .6f);
        for (float s : {-1.f, 1.f}) m.box({s * h.x * .5f, h.y, h.z + .008f}, {h.x * .46f, h.y - .08f, .008f}, 16);
        m.st = steel;
        for (float s : {-1.f, 1.f}) m.box({s * .05f, h.y, h.z + .025f}, {.008f, .06f, .01f});
        break;
      case IT_BOOKS:
        m.st = wood;
        for (float s : {-1.f, 1.f}) m.box({s * (h.x - .012f), h.y, 0}, {.012f, h.y, h.z});
        m.box({0, h.y, -h.z + .008f}, {h.x, h.y, .008f});
        for (int f = 0; f < 6; f++) {
          const float y = .05f + f * (h.y * 2 - .06f) / 5;
          m.st = wood;
          m.box({0, y, 0}, {h.x, .012f, h.z});
          if (f == 5) break;
          for (float x = -h.x + .04f; x < h.x - .05f;) {
            const float w = r.r(.012f, .03f), t = r.r(.11f, .15f);
            if (r.chance(.12f)) {
              x += .09f;
              continue;
            }
            m.st = S(vec3{r.r(.15f, .8f), r.r(.12f, .5f), r.r(.12f, .5f)}, M_CLOTH, .8f);
            m.box({x + w, y + .012f + t, .02f}, {w, t, .09f}, 4);
            x += 2 * w + .002f;
          }
        }
        break;
      case IT_FRIDGE:
        m.st = S(0xe4e2d6, M_CARPAINT, .3f);
        m.roundBox({0, h.y, -.02f}, {h.x, h.y, h.z - .03f}, .03f);
        m.roundBox({0, h.y * .66f, h.z - .03f}, {h.x - .01f, h.y * .63f, .03f}, .02f);
        m.roundBox({0, h.y * 1.68f, h.z - .03f}, {h.x - .01f, h.y * .30f, .03f}, .02f);
        m.st = steel;
        m.box({-h.x + .06f, h.y * 1.1f, h.z + .02f}, {.012f, .16f, .014f});
        m.box({-h.x + .06f, h.y * 1.58f, h.z + .02f}, {.012f, .09f, .014f});
        for (int i = 0; i < 6; i++) {
          m.st = S(vec3{r.r(.2f, .95f), r.r(.2f, .95f), r.r(.2f, .8f)}, M_PLAIN, .6f);
          m.box({r.r(-.2f, .25f), r.r(.7f, 1.6f), h.z + .003f}, {r.r(.02f, .06f), r.r(.02f, .06f), .002f});
        }
        break;
      case IT_STOVE:
        m.st = white;
        m.roundBox({0, h.y, 0}, h, .02f);
        m.box({0, h.y * 2 + .09f, -h.z + .03f}, {h.x, .09f, .03f});
        m.st = S(0x141416, M_PLAIN, .2f);
        m.box({0, h.y * .95f, h.z + .004f}, {h.x * .7f, .15f, .004f}, 16);
        for (float s : {-.17f, .17f})
          for (float t : {-.13f, .13f}) m.cyl({s, h.y * 2, t}, {s, h.y * 2 + .015f, t}, .085f, .085f, 10);
        m.st = steel;
        m.box({0, h.y * 1.42f, h.z + .03f}, {h.x * .75f, .012f, .012f});
        for (int i = 0; i < 5; i++) m.cyl({-.26f + i * .13f, h.y * 1.7f, h.z}, {-.26f + i * .13f, h.y * 1.7f, h.z + .03f}, .02f, .016f, 8);
        break;
      case IT_SINK:
        m.st = wood;
        m.box({0, h.y - .03f, 0}, {h.x, h.y - .03f, h.z - .02f});
        for (float s : {-.5f, 0.f, .5f}) {
          m.st = S(wood.col * 1.15f, M_WOOD, .55f);
          m.box({s * h.x * 1.3f, h.y - .05f, h.z - .01f}, {h.x * .3f, h.y * .72f, .01f}, 16);
        }
        m.st = S(0xc8c4b4, M_STONE, .3f, 0, 1);
        m.box({0, h.y * 2 - .02f, 0}, {h.x + .01f, .02f, h.z});
        m.st = steel;
        m.box({.1f, h.y * 2 + .002f, .02f}, {.26f, .004f, .2f});
        m.st = S(0x505658, M_METAL, .4f, 0, .6f);
        m.box({.1f, h.y * 2 + .005f, .02f}, {.22f, .003f, .16f});
        m.st = steel;
        m.tube({{.1f, h.y * 2, -.2f}, {.1f, h.y * 2 + .2f, -.2f}, {.1f, h.y * 2 + .24f, -.12f}, {.1f, h.y * 2 + .19f, -.06f}}, .012f, 6);
        break;
      case IT_TUB:
        m.st = white;
        m.roundBox({0, h.y, 0}, h, .08f);
        m.st = S(0xb8c4c4, M_PLAIN, .2f);
        m.roundBox({0, h.y * 2 - .02f, 0}, {h.x - .07f, .03f, h.z - .08f}, .03f);
        m.st = steel;
        m.cyl({0, .62f, -h.z + .05f}, {0, .62f, -h.z + .18f}, .018f, .014f, 7);
        break;
      case IT_TOILET:
        m.st = white;
        m.roundBox({0, .56f, -h.z + .1f}, {.2f, .2f, .1f}, .03f);
        m.cyl({0, 0, .05f}, {0, .36f, .06f}, .1f, .18f, 12);
        m.cyl({0, .36f, .06f}, {0, .40f, .06f}, .2f, .2f, 14);
        m.st = S(0x8a5a34, M_WOOD, .4f);
        m.cyl({0, .40f, .06f}, {0, .42f, .06f}, .19f, .19f, 14);
        break;
      case IT_DESK:
        m.st = wood;
        m.box({0, h.y * 2 - .02f, 0}, {h.x, .02f, h.z});
        for (float s : {-1.f, 1.f}) m.box({s * (h.x - .2f), h.y - .02f, 0}, {.18f, h.y - .02f, h.z - .04f}, 8);
        m.st = steel;
        for (float s : {-1.f, 1.f})
          for (float y : {.2f, .42f, .62f}) m.box({s * (h.x - .2f), y, h.z - .03f}, {.05f, .01f, .012f});
        m.st = S(0xc9c4b0, M_PLAIN, .5f);  // a beige computer, as they all were
        m.roundBox({-.15f, h.y * 2 + .21f, -.1f}, {.19f, .17f, .19f}, .03f);
        m.box({-.15f, h.y * 2 + .02f, -.1f}, {.1f, .02f, .1f});
        m.box({-.15f, h.y * 2 + .012f, .22f}, {.2f, .012f, .07f});
        m.st = S(0x1c2a30, M_PLAIN, .08f, .03f);
        m.box({-.15f, h.y * 2 + .22f, .092f}, {.145f, .115f, .004f});
        for (int i = 0; i < 4; i++) {
          m.st = S(0xe8e6da, M_PLAIN, .9f);
          m.box({.35f + r.r(-.06f, .06f), h.y * 2 + .006f + i * .01f, r.r(-.1f, .1f)}, {.1f, .005f, .14f});
        }
        break;
      case IT_FILES:
        m.st = S(r.chance(.5f) ? 0x8a8c84 : 0x5a6458, M_METAL, .5f, 0, .1f);
        m.box({0, h.y, 0}, h);
        for (int i = 0; i < 4; i++) {
          m.st = S(r.chance(.5f) ? 0x94968e : 0x646e62, M_METAL, .5f, 0, .1f);
          m.box({0, .18f + i * .335f, h.z + .008f}, {h.x - .02f, .155f, .008f}, 16);
          m.st = steel;
          m.box({0, .22f + i * .335f, h.z + .026f}, {.05f, .01f, .01f});
        }
        break;
      case IT_RACK:
        m.st = S(0x5a6468, M_METAL, .5f, 0, .2f);
        for (float s : {-1.f, 1.f})
          for (float t : {-1.f, 1.f}) m.box({s * (h.x - .02f), h.y, t * (h.z - .02f)}, {.018f, h.y, .018f});
        for (int f = 0; f < 5; f++) {
          const float y = .1f + f * .47f;
          m.st = S(0x6a7478, M_METAL, .5f, 0, .2f);
          m.box({0, y, 0}, {h.x, .014f, h.z});
          for (float x = -h.x + .08f; x < h.x - .12f && f < 4;) {
            const float w = r.r(.05f, .16f), t = r.r(.07f, .18f);
            static const unsigned goods_[] = {0xb08a5a, 0xa87c4c, 0xc8b088, 0xb0342a, 0x2a5a8a, 0xd8b23a, 0x3a7a4a, 0xe0ddd0};
            m.st = S(goods_[r.i(8)], M_PLAIN, .8f);
            if (r.chance(.25f))
              m.cyl({x + w * .7f, y + .014f, .02f}, {x + w * .7f, y + .014f + t * 1.4f, .02f}, w * .6f, w * .6f, 9);
            else
              m.box({x + w, y + .014f + t, r.r(-.04f, .04f)}, {w, t, h.z * r.r(.55f, .85f)}, 4);
            x += 2 * w + r.r(.01f, .08f);
          }
        }
        break;
      case IT_CRATES:
        for (int i = 0; i < 4; i++) {
          const float s = r.r(.20f, .28f), x = i == 3 ? r.r(-.1f, .1f) : (i - 1) * .4f, y = i == 3 ? .54f : 0;
          m.st = S(i & 1 ? 0xb08a5a : 0x9a7648, i & 1 ? M_PLAIN : M_WOOD, .85f);
          m.box({x, y + s, r.r(-.12f, .12f)}, {.19f, s, .22f});
          m.st = S(0xd8c49a, M_PLAIN, .6f);
          m.box({x, y + 2 * s + .001f, 0}, {.19f, .002f, .025f}, 4);
        }
        break;
      case IT_COUNTER:
        m.st = wood;
        m.box({0, h.y - .02f, 0}, {h.x - .03f, h.y - .02f, h.z - .03f});
        m.st = S(0x2a2c30, M_STONE, .2f, 0, 1);
        m.box({0, h.y * 2 - .02f, 0}, {h.x, .02f, h.z});
        m.st = S(0x3a3c40, M_PLAIN, .4f);
        m.roundBox({.5f, h.y * 2 + .12f, 0}, {.2f, .12f, .18f}, .02f);
        m.st = S(0x4aa86a, M_GLOW, .4f, .12f);
        m.box({.5f, h.y * 2 + .29f, -.06f}, {.1f, .035f, .02f});
        m.st = S(0xd83a2a, M_PLAIN, .3f);
        m.cyl({-.6f, h.y * 2, 0}, {-.6f, h.y * 2 + .22f, 0}, .08f, .09f, 10);
        break;
      case IT_LAMP:
        m.st = S(0x8a6a3a, M_METAL, .3f, 0, .8f);
        m.cyl({0, 0, 0}, {0, .02f, 0}, .13f, .12f, 12);
        m.cyl({0, .02f, 0}, {0, 1.32f, 0}, .012f, .012f, 6, false);
        m.st = S(0xf0dcae, M_CLOTH, .9f, .12f);
        m.cyl({0, 1.28f, 0}, {0, 1.58f, 0}, .2f, .12f, 14, false);
        break;
      default:
        m.st = S(0xa4583a, M_STONE, .8f, 0, .5f);
        m.cyl({0, 0, 0}, {0, .3f, 0}, .12f, .17f, 10);
        for (int i = 0; i < 9; i++) {
          const float a = i * 2.4f, l = r.r(.35f, .7f);
          m.st = S(vec3{.16f, r.r(.30f, .44f), .14f}, M_PLAIN, .7f);
          const vec3 q{cosf(a) * .22f, .3f + l, sinf(a) * .22f}, e{cosf(a) * .30f, .24f + l * .8f, sinf(a) * .30f};
          m.cyl({0, .3f, 0}, q, .02f, .035f, 4, false);
          m.cyl(q, e, .035f, .004f, 4, false);
        }
        break;
    }
  }
};
// Draws what a wrecked house shows of itself.
struct Wrecker {
  Kit &k;
  std::vector<Breach> br;
  Ruin ru;
  static void clod(MB &m, vec3 h, float rag, Rng &r) {  // a block with its corners knocked off square
    vec3 p[8];
    for (int i = 0; i < 8; i++) p[i] = {(i & 1 ? h.x : -h.x) * r.r(1 - rag, 1), (i & 2 ? h.y : -h.y) * r.r(1 - rag, 1), (i & 4 ? h.z : -h.z) * r.r(1 - rag, 1)};
    static const int f[6][4] = {{4, 5, 7, 6}, {1, 0, 2, 3}, {5, 1, 3, 7}, {0, 4, 6, 2}, {6, 7, 3, 2}, {0, 1, 5, 4}};
    for (auto &q : f) m.quad(p[q[0]], p[q[1]], p[q[2]], p[q[3]]);
  }
  static void lump(MB &m, vec3 c, float s, Rng &r, const Breach &b) {  // one piece of rubble
    const mat4 keep = m.X;
    const float q = r.f(), dim = r.r(.55f, 1.f);
    m.X = m.X * mTrans(c) * mQuat(qmul(qaxis({0, 1, 0}, r.r(0, TAU)), qaxis(norm(vec3{r.r(-1, 1), .2f, r.r(-1, 1)}), r.r(0, q < .84f ? .8f : .12f))));  // long things lie flat
    const bool br_ = b.mat == M_BRICK || b.mat == M_FACADE;
    if (q < (br_ ? .56f : .16f)) {  // bricks, single or still stuck together
      m.st = S(lerp(b.col, vec3{.46f, .24f, .17f}, .5f) * dim, M_BRICK, .95f, 0, .5f);
      if (s < .13f)
        m.box({0, 0, 0}, {.105f, .034f, .05f});
      else {
        const int rows = std::max(2, (int)(s / .06f));  // courses, each a little out of line with the last
        const float w = s * r.r(.5f, .8f);
        for (int i = 0; i < rows; i++) {
          m.st.col = lerp(b.col, vec3{.46f, .24f, .17f}, r.r(.3f, .7f)) * dim;
          m.box({r.r(-.3f, .3f) * s * .5f, (i - rows * .5f) * .072f, r.r(-.05f, .05f)}, {s * r.r(.55f, 1.f), .033f, w * r.r(.7f, 1.f)});
        }
        m.st = S(vec3{.62f, .58f, .52f} * dim, M_STONE, .95f, 0, .4f);
        m.box({0, -.036f, 0}, {s * .6f, rows * .036f - .01f, w * .72f});
      }
    } else if (q < .84f) {  // concrete and plaster
      m.st = S(vec3{.60f, .58f, .54f} * dim, M_STONE, .95f, 0, .4f);
      clod(m, {s * r.r(.8f, 1.5f), s * r.r(.18f, .5f), s * r.r(.7f, 1.1f)}, .38f, r);
      if (s > .2f) {
        m.st = S(0x5a3a28, M_METAL, .8f, 0, .3f);
        for (int i = 0; i < 2; i++) m.tube({{s * .5f, 0, s * (i * .5f - .2f)}, {s * 1.5f, s * r.r(-.1f, .3f), s * (i * .5f - .2f)}, {s * 1.9f, s * r.r(.2f, .8f), s * r.r(-.4f, .4f)}}, .011f, 4);
      }
    } else if (q < .95f) {  // a joist
      m.st = S(vec3{.40f, .28f, .17f} * dim, M_WOOD, .9f);
      m.box({0, s * .2f, 0}, {s * 2.4f, .035f, .055f});
    } else {
      m.st = S(0x4a5054, M_METAL, .6f, 0, .5f);
      m.cyl({-s * 2, .03f, 0}, {s * 2, .03f, 0}, .035f, .035f, 7);
    }
    m.X = keep;
  }
  // The heap under a hole: fine stuff first, big pieces on top of it, thinning out into the street.
  static void heap(MB &m, const Breach &b, float y, float amount, bool indoors = false) {
    Rng r(b.seed * 5 + 1);
    const vec3 U = b.U(), o{b.c.x, y, b.c.z};
    const float R = b.r * 1.15f;
    // mounds of dust and mortar
    for (int i = 0; i < (int)(9 * amount); i++) {
      const float a = r.r(-1, 1) * R, d = b.in ? r.r(-1.2f, 1.2f) : indoors ? -r.r(.9f, 1.9f) : r.r(-1.7f, 1.9f), s = r.r(.35f, .85f) * (1 - .3f * fabsf(a) / R), t = r.r(0, TAU);
      m.st = S(lerp(vec3{.60f, .57f, .51f}, b.col, r.r(.0f, .25f)) * r.r(.8f, 1.f), M_PLAIN, .98f);
      const vec3 c = o + U * a + b.n * d;
      const uint32_t v = m.vert(c + vec3{0, s * r.r(.10f, .17f), 0}, {0, 1, 0}, {c.x, c.z});
      for (int e = 0; e < 2; e++)
        for (int j = 0; j <= 13; j++) {
          const float g = t + TAU * j / 13, q = s * (e ? 1 : .52f) * (.85f + .22f * sinf(g * 3 + t) + .1f * sinf(g * 5));
          const vec3 d_{cosf(g) * q, e ? -.01f : s * .085f, sinf(g) * q};
          m.vert(c + d_, vec3{d_.x * .35f, s, d_.z * .35f}, {c.x + d_.x, c.z + d_.z});
        }
      for (int j = 0; j < 13; j++) {
        m.tri(v, v + 2 + j, v + 1 + j);
        m.tri(v + 1 + j, v + 2 + j, v + 16 + j);
        m.tri(v + 1 + j, v + 16 + j, v + 15 + j);
      }
    }
    for (int i = 0; i < (int)(74 * amount); i++) {
      const float q = r.f(), a = r.r(-1, 1) * R * (.6f + .7f * q), far_ = q * q, d = b.in ? r.r(-1.8f, 1.8f) : indoors ? -.5f - far_ * 2.2f : r.chance(.45f) ? -.1f - far_ * 2.2f : .2f + far_ * 3.4f;
      const float s = r.chance(.6f) ? .06f : r.r(.10f, .32f) * (1.1f - .5f * q);
      lump(m, o + U * a + b.n * d + vec3{0, s * .3f + (1 - q) * r.r(0, .16f), 0}, s, r, b);
    }
  }
  // The broken edge of the wall itself: its thickness, bricks that stick out of it, and the steel in it.
  void rim(Mesh &out, const Breach &b) const {
    MB m(&out);
    vec2 h[RAYS];
    facadeOutline(b, h);
    const vec3 U = b.U(), V = b.V();
    const bool brick = (b.mat == M_BRICK || b.mat == M_FACADE) && !b.level() && !b.in, saw = b.kind == HK_SAWN;
    const float z0 = b.in ? .085f : b.level() ? .01f : .012f, z1 = b.in ? -.085f : b.level() ? -Ruin::DECK - .02f : -Ruin::WALL - .02f;
    Rng r(b.seed + 3);
    auto at = [&](vec2 q, float z) { return b.c + U * q.x + V * q.y + b.n * z; };
    const vec3 core = b.in ? vec3{.60f, .55f, .47f} : brick ? lerp(b.col, vec3{.46f, .24f, .17f}, .6f) : vec3{.52f, .50f, .47f};
    for (int i = 0; i < RAYS; i++) {
      const vec2 a = h[i], c = h[(i + 1) % RAYS], e = norm(c - a), in{-e.y, e.x};
      if (b.foot && a.y < -b.dn + .02f && c.y < -b.dn + .02f) {  // along the floor only the sill is left
        m.st = S(core * .7f, M_STONE, .95f, 0, .5f);
        m.quad(at({a.x, -b.dn + .004f}, z0 + .03f), at({c.x, -b.dn + .004f}, z0 + .03f), at({c.x, -b.dn + .004f}, z1 - .05f), at({a.x, -b.dn + .004f}, z1 - .05f));
        m.quad(at({a.x, -b.dn - .03f}, z0 + .03f), at({c.x, -b.dn - .03f}, z0 + .03f), at({c.x, -b.dn + .004f}, z0 + .03f), at({a.x, -b.dn + .004f}, z0 + .03f));
        continue;
      }
      const float t = saw ? 0 : r.r(-.03f, .10f), zm = lerp(z0, z1, .45f);
      const vec2 a1 = a + in * t, c1 = c + in * t;
      const float sh = saw ? .9f : r.r(.42f, .75f);
      m.st = S(core * sh, brick ? M_BRICK : M_STONE, .95f, 0, .5f);
      m.quad(at(c, z0), at(c1, zm), at(a1, zm), at(a, z0));
      m.st = S(core * (sh * .8f), brick ? M_BRICK : M_STONE, .95f, 0, .5f);
      m.quad(at(c1, zm), at(c, z1), at(a, z1), at(a1, zm));
      if (saw || b.level()) continue;
      const float L = len(c - a);
      if (brick)
        for (float s = r.r(.02f, .2f); s < L - .05f; s += r.r(.12f, .30f)) {  // toothing: courses of brick lie level whatever the edge does
          const vec2 q = a + e * s;
          const float y = roundf((b.c.y + q.y) / .075f) * .075f - b.c.y, w = r.r(.05f, .16f);
          if (y < -b.dn + .05f) continue;
          m.st = S(lerp(b.col, vec3{.48f, .25f, .17f}, r.r(.3f, .9f)) * r.r(.45f, .95f), M_BRICK, .95f, 0, .5f);
          const mat4 keep = m.X;
          m.X = mTrans(at({q.x, y}, r.r(z1 + .08f, z0 - .07f))) * mQuat(qbasis(U, V));
          m.box({in.x * w * .5f, 0, 0}, {.10f, .032f, .048f});
          m.X = keep;
        }
      if (!b.in && r.chance(brick ? .18f : .55f)) {  // bars
        const vec2 q = a + e * (L * .5f);
        const float z = r.r(z1 + .06f, z0 - .06f), g = r.r(.25f, .7f);
        m.st = S(0x5c3a26, M_METAL, .8f, 0, .35f);
        m.tube({at(q - in * .1f, z), at(q + in * (g * .5f), z + r.r(-.03f, .08f)), at(q + in * g + vec2{0, r.r(-.2f, .02f)}, z + r.r(-.05f, .25f))}, .010f, 5);
      }
    }
  }
  static vec3 tone(Rng &r, int use) {
    static const unsigned home[] = {0xc9b48a, 0x9db0a0, 0xc08a78, 0xa8b4c4, 0xd0c4a0, 0xb49ab0, 0x8aa49a, 0xd8b890};
    return rgb(use == 4 ? 0xc4d4d0 : use == 5 ? 0xc8c6ba : use == 6 ? 0x9a968c : use == 0 ? 0xd4cebc : home[r.i(8)]);
  }
  // Floor, ceiling, paper, skirting and furniture of a room that has been opened.
  void room(Kit &o, const Ruin::Room &q) const {
    Rng r(ru.mark(q) + 9);
    MB m(&o.mesh);
    const int use = ru.use(q);
    const vec3 wall = tone(r, use);
    const vec2 deepest = ru.w;
    const float f0 = ru.w0 + q.j * ru.dw;
    auto dim = [&](vec2 p) { return lerp(1.f, .60f, sat((dot(p, deepest) - f0) / (ru.dw * 1.2f))); };
    const Poly in = insetPoly(q.p, [&](vec2 n) {
      for (size_t e = 0; e < q.p.size(); e++) {
        const vec2 A = q.p[e], B = q.p[(e + 1) % q.p.size()], d = norm(B - A), g{d.y, -d.x};
        if (dot(g, n) > .99f) return ru.beyond(q, (A + B) * .5f, g) < 0 ? Ruin::WALL : .08f;
      }
      return .08f;
    });
    if (in.size() < 3) return;
    const float y0 = q.y0 + .016f, y1 = q.y1;
    // floor
    static const unsigned boards[] = {0x8a6238, 0x6e4a2a, 0x9a7444};
    const Finish fl = use == 4 || use == 3 ? S(r.chance(.5f) ? 0xc8c4b4 : 0x9aa89a, M_PAVER, .35f) : use == 5 ? S(0x5a6068, M_CLOTH, .98f) : use == 0 ? S(0xa49c8a, M_STONE, .4f, 0, 1) : use == 6 ? S(0x7c7a74, M_STONE, .9f) : S(boards[r.i(3)], M_WOOD, .5f);
    auto sheet = [&](float y, bool up, Finish s) {
      const uint32_t b = (uint32_t)o.mesh.v.size();
      for (vec2 p : in) {
        m.st = s;
        m.st.col = s.col * dim(p);
        if (famOf(m.st.mat) == FM_GROUND) m.st.mat = M_STONE;
        m.vert({p.x, y, p.y}, {0, up ? 1.f : -1.f, 0}, {dot(p, ru.w), dot(p, ru.u)});
      }
      for (uint32_t i = 2; i < in.size(); i++) m.tri(b, b + i - 1, b + i);
    };
    sheet(y0, true, fl);
    sheet(y1, false, S(use == 5 ? 0xd0cec4 : 0xc4bcaa, M_PLAIN, .95f));
    const vec3 trim = use == 5 || use == 0 ? vec3{.34f, .33f, .31f} : vec3{.80f, .77f, .70f};
    const bool stripes = use == 1 || use == 2, tiles = use == 3 || use == 4;
    for (size_t e = 0; e < in.size(); e++) {
      const vec2 A = in[e], B = in[(e + 1) % in.size()], d = norm(B - A);
      const float L = len(B - A);
      if (L < .05f) continue;
      MB g = o.facade({B.x, y0, B.y}, {-d.x, 0, -d.y}, cross(vec3{-d.x, 0, -d.y}, vec3{0, 1, 0}));  // seen from inside the room
      const float H = y1 - y0;
      auto panel = [&](float x0, float x1, float a, float b, float z, vec3 c, Mat mat, float rough) {
        const uint32_t v = (uint32_t)o.mesh.v.size();
        for (int i = 0; i < 4; i++) {
          const float x = i == 1 || i == 2 ? x1 : x0, y = i > 1 ? b : a;
          g.st = S(c * dim(B - d * x) * (y > H * .8f ? .86f : 1.f), mat, rough);
          g.vert({x, y, z}, {0, 0, 1}, {x, y});
        }
        g.tri(v, v + 1, v + 2);
        g.tri(v, v + 2, v + 3);
      };
      panel(0, L, 0, H, 0, wall, M_PLAIN, .92f);
      if (stripes)
        for (float x = .14f; x < L - .1f; x += .42f) panel(x, std::min(L, x + .15f), 0, H, .003f, wall * .86f, M_PLAIN, .92f);
      if (tiles) {
        panel(0, L, 0, 1.35f, .006f, vec3{.82f, .84f, .80f}, M_PLAIN, .25f);
        for (float y = .27f; y < 1.4f; y += .27f) panel(0, L, y - .006f, y + .006f, .009f, vec3{.50f, .52f, .50f}, M_PLAIN, .7f);
        panel(0, L, 1.35f, 1.42f, .012f, vec3{.16f, .30f, .32f}, M_PLAIN, .25f);
      }
      g.st = S(trim * dim((A + B) * .5f), M_PLAIN, .6f);
      g.bbox({0, 0, 0}, {L, .13f, .022f}, 16 | 1 | 2 | 4);
      if (use != 6) g.bbox({0, H - .09f, 0}, {L, H, .05f}, 16 | 1 | 2 | 8);
      if (use == 5 || use == 0) continue;
      const vec2 mid = (A + B) * .5f;
      if (L > 2.4f && r.chance(.62f)) {  // something on the wall
        const float x = r.r(.7f, L - .7f), w = r.r(.18f, .42f), h = r.r(.18f, .34f), y = r.r(1.5f, 1.75f);
        g.st = S(r.chance(.5f) ? vec3{.36f, .24f, .12f} : vec3{.12f, .12f, .12f}, M_WOOD, .5f);
        g.bbox({x - w - .03f, y - h - .03f, 0}, {x + w + .03f, y + h + .03f, .025f}, 16);
        g.st = S(vec3{r.r(.3f, .8f), r.r(.3f, .7f), r.r(.3f, .7f)} * dim(mid), M_PLAIN, .4f);
        g.quad({x - w, y - h, .027f}, {x + w, y - h, .027f}, {x + w, y + h * .1f, .027f}, {x - w, y + h * .1f, .027f});
        g.st = S(vec3{r.r(.5f, .9f), r.r(.6f, .9f), r.r(.6f, .95f)} * dim(mid), M_PLAIN, .4f);
        g.quad({x - w, y + h * .1f, .027f}, {x + w, y + h * .1f, .027f}, {x + w, y + h, .027f}, {x - w, y + h, .027f});
      }
    }
    // a lamp on a wire, still swinging or not
    vec2 c{0, 0};
    for (vec2 p : in) c = c + p * (1.f / in.size());
    const vec3 lamp{c.x, y1 - (use == 5 ? .02f : .55f), c.y};
    bool out = r.chance(.35f);
    for (const Breach &b : br) out |= b.kind != HK_FELL && len(b.c - lamp) < b.r * .9f;
    if (use == 5 || use == 0) {
      m.X = mTrans({c.x, y1, c.y}) * mQuat(qbasis({ru.u.x, 0, ru.u.y}, {0, 1, 0}));
      m.st = S(0xd8d8d0, M_METAL, .5f);
      m.box({0, -.03f, 0}, {.62f, .03f, .16f}, 8);
      m.st = S(0xf4f8ec, out ? M_PLAIN : M_GLOW, .5f, out ? 0 : .5f);
      m.box({0, -.064f, 0}, {.58f, .004f, .12f}, 8);
      m.X = mat4();
    } else {
      m.st = S(0x201c18, M_PLAIN, .8f);
      m.cyl({c.x, y1, c.y}, lamp, .006f, .006f, 4, false);
      m.st = S(out ? 0x8a8478 : 0xffe2b0, out ? M_PLAIN : M_GLOW, .5f, out ? 0 : .7f);
      m.ball(lamp, {.05f, .06f, .05f}, 9, 6);
      m.st = S(0x3a5a4a, M_METAL, .5f);
      m.cyl(lamp + vec3{0, .05f, 0}, lamp + vec3{0, .15f, 0}, .17f, .04f, 12, false);
    }
    if (!out) o.lights.push_back({lamp + vec3{0, -.2f, 0}, vec3{1.5f, 1.15f, .72f}, 6.5f, {}, 0});
    if (use == 1 || use == 2) {  // a rug
      const float a = std::min(1.3f, ru.du * .28f), b = std::min(.95f, ru.dw * .24f);
      const vec3 rc{r.r(.35f, .6f), r.r(.14f, .3f), r.r(.14f, .3f)};
      m.X = mTrans({c.x, y0, c.y}) * mQuat(qbasis({ru.u.x, 0, ru.u.y}, {0, 1, 0}));
      m.st = S(rc, M_CLOTH, .98f);
      m.box({0, .006f, 0}, {a, .006f, b}, 4);
      m.st = S(rc * 1.5f, M_CLOTH, .98f);
      m.box({0, .008f, 0}, {a * .86f, .006f, b * .82f}, 4);
      m.st = S(rc * .7f, M_CLOTH, .98f);
      m.box({0, .010f, 0}, {a * .76f, .006f, b * .68f}, 4);
      m.X = mat4();
    }
    for (const Ruin::Item &t : ru.goods(q, br)) {
      m.X = mTrans({t.c.x, y0, t.c.z}) * mQuat(qmul(qbasis({ru.u.x, 0, ru.u.y}, {0, 1, 0}), qaxis({0, 1, 0}, t.turn * PI / 2)));
      Rng g(ru.mark(q) + t.kind * 3 + 1);
      Ruin::draw(m, t.kind, g);
    }
    m.X = mat4();
  }
  // Where a hole goes past a floor, the floor sticks out of the house in splinters.
  void ledges(Mesh &out, const Breach &b) const {
    if (b.level() || b.kind != HK_BLAST || b.in) return;
    MB m(&out);
    Rng r(b.seed + 21);
    const vec3 U = b.U();
    for (int k = 1; k < ru.ns; k++) {
      const float y = ru.lv[k] - b.c.y, a = std::min(b.lf, b.r * .92f), c = std::min(b.rt, b.r * .92f);
      if (y < -std::min(b.dn, b.r * .8f) || y > std::min(b.up, b.r * .8f)) continue;
      for (float x = -a; x < c - .1f;) {
        const float w = r.r(.14f, .42f), z = -Ruin::WALL + r.r(-.25f, .22f), g = std::min(w, c - x);
        const mat4 keep = m.X;
        m.X = mTrans(b.c + U * (x + g * .5f) + vec3{0, y, 0}) * mQuat(qmul(qbasis(U, {0, 1, 0}), qaxis({1, 0, 0}, r.r(-.05f, .16f))));
        m.st = S(vec3{.55f, .52f, .48f} * r.r(.5f, .85f), M_STONE, .95f, 0, .4f);
        m.bbox({-g * .5f, -Ruin::DECK, -Ruin::WALL - .75f}, {g * .5f, -.045f, z});
        m.st = S(vec3{.48f, .33f, .19f} * r.r(.6f, 1.f), M_WOOD, .7f);
        m.bbox({-g * .48f, -.045f, -Ruin::WALL - .75f}, {g * .48f, .014f, z + r.r(-.12f, .16f)});
        if (r.chance(.6f)) {
          m.st = S(0x5c3a26, M_METAL, .8f, 0, .35f);
          m.tube({{0, -.15f, z - .1f}, {r.r(-.05f, .05f), -.16f, z + r.r(.1f, .3f)}, {r.r(-.1f, .1f), r.r(-.5f, -.2f), z + r.r(.25f, .5f)}}, .010f, 5);
        }
        if (r.chance(.4f)) {
          m.st = S(vec3{.38f, .26f, .16f} * r.r(.6f, 1.f), M_WOOD, .85f);
          m.bbox({-.045f, -Ruin::DECK - .17f, -Ruin::WALL - .8f}, {.045f, -Ruin::DECK, z + r.r(-.3f, .2f)});
        }
        m.X = keep;
        x += g;
      }
    }
  }
  // All the breaches of one house. sk: its solid as it was built.
  void open(const Solid &sk, float base) {
    ru.lay(sk, br[0].n, br[0].seed);
    for (const Breach &b : br) ru.hit(b);
    for (const Breach &b : br) {
      Cutter c(b, b.in ? .45f : b.level() ? .5f : 1.25f, b.in ? .45f : b.level() ? 1.2f : 2.1f);
      c.run(k.mesh);
      c.run(k.glass, true);
    }
    Kit in;
    for (const Ruin::Room &q : ru.rooms()) {
      room(in, q);
      MB m(&in.mesh);
      m.st = S(0xa89a84, M_STONE, .95f, 0, .3f);
      for (size_t e = 0; e < q.p.size(); e++) {  // the plaster and laths between two rooms, seen where the front has come off
        const vec2 A = q.p[e], B = q.p[(e + 1) % q.p.size()], d = norm(B - A), n{d.y, -d.x}, c = (A + B) * .5f;
        int o = 0;
        const int bey = ru.beyond(q, c, n, &o);
        if (bey < 0 || (bey == 1 && o < q.j * ru.nu + q.i)) continue;
        m.X = mAt({c.x, (q.y0 + q.y1) * .5f, c.y}, atan2f(d.y, d.x));
        m.box({0, 0, 0}, {std::max(.05f, len(B - A) * .5f - .2f), (q.y1 - q.y0) * .5f, .072f}, 32 | 16);
      }
    }
    for (const Breach &b : br) Cutter(b, b.level() ? .6f : .62f, b.level() ? .6f : .62f).run(in.mesh);
    for (size_t i = 0; i < br.size(); i++) {  // the edge of a hole ends where the next hole begins
      Mesh e;
      rim(e, br[i]);
      ledges(e, br[i]);
      for (size_t j = 0; j < br.size(); j++)
        if (j != i) Cutter(br[j], .7f, .7f).run(e);
      add(k.mesh, e);
      MB m(&k.mesh);
      if (br[i].kind == HK_SAWN)
        heap(m, br[i], br[i].c.y - br[i].dn + .01f, .22f);
      else if (!br[i].level()) {
        const int f = ru.storey(br[i].c.y - .3f);
        heap(m, br[i], base, br[i].in && f ? 0 : f ? .55f : .8f);
        if (f) heap(m, br[i], ru.lv[f] + .012f, .3f, true);
      } else
        heap(m, br[i], ru.lv[ru.storey(br[i].c.y - 1)] + .012f, .5f);
    }
    add(k.mesh, in.mesh);
    k.lights.insert(k.lights.end(), in.lights.begin(), in.lights.end());
  }
  // The same from afar: the hole and a dark place behind it.
  void openFar() {
    for (const Breach &b : br) {
      Cutter(b, 1.25f, 1.2f).run(k.mesh);
      if (b.in || b.level()) continue;
      MB m(&k.mesh);
      vec2 h[RAYS];
      facadeOutline(b, h);
      const vec3 U = b.U(), V = b.V();
      auto at = [&](vec2 q, float z) { return b.c + U * q.x + V * q.y + b.n * z; };
      for (int i = 0; i < RAYS; i++) {
        const vec2 a = h[i], c = h[(i + 1) % RAYS];
        m.st = S(b.col * .4f, M_STONE, .95f);
        m.quad(at(c, .01f), at(c, -1.1f), at(a, -1.1f), at(a, .01f));
        m.st = S(vec3{.09f, .08f, .075f}, M_PLAIN, .95f);
        m.quad(at({0, 0}, -1.1f), at(a, -1.1f), at(c, -1.1f), at(c, -1.1f));
      }
    }
  }
  static void add(Mesh &a, const Mesh &b) {
    const uint32_t v = (uint32_t)a.v.size();
    a.v.insert(a.v.end(), b.v.begin(), b.v.end());
    a.i.reserve(a.i.size() + b.i.size());
    for (uint32_t i : b.i) a.i.push_back(v + i);
  }
};
// A house that has come down altogether: teeth of its outer walls, a hill of rubble between them, and the pieces it falls in.
struct Wreckage {
  Poly p;  // wound the way solids are
  float base, H;
  uint32_t seed;
  vec3 col;
  vec2 mid{0, 0};
  float half = 4, top = 1.5f;
  static constexpr float COL = .85f;
  Wreckage(const Kit::Part &q, uint32_t s, vec3 c) : p(q.p), base(CURB), H(q.y1), seed(s), col(c) {
    if (polyArea(p) < 0) std::reverse(p.begin(), p.end());
    for (vec2 v : p) mid = mid + v * (1.f / p.size());
    base = terrainY(mid.x, mid.y) + CURB;
    half = 1e9f;
    for (size_t e = 0; e < p.size(); e++) half = std::min(half, -off((int)e, mid));
    half = std::max(1.f, half);
    top = clampf(.55f + .075f * (H - base), 1.f, 2.7f);
  }
  vec2 dir(int e) const { return norm(p[(e + 1) % p.size()] - p[e]); }
  float off(int e, vec2 q) const {
    const vec2 d = dir(e);
    return dot(q - p[e], vec2{d.y, -d.x});
  }  // how far q lies outside edge e
  float inset(vec2 q) const {
    float o = 1e9f;
    for (size_t e = 0; e < p.size(); e++) o = std::min(o, -off((int)e, q));
    return o;
  }
  // Heights of what is left of the wall along edge e, one every COL metres or so.
  std::vector<float> teeth(int e) const {
    Rng r(seed + e * 57 + 5), a(seed + e * 91), b(seed + (e + 1) % (int)p.size() * 91);
    const float L = len(p[(e + 1) % p.size()] - p[e]), h0 = a.r(1.1f, 3.9f), h1 = b.r(1.1f, 3.9f);  // the corners hold best, and both walls agree on how high
    const int n = std::max(1, (int)roundf(L / COL));
    std::vector<float> o;
    float lone = r.r(.25f, .75f) * L, lh = r.r(.6f, 2.6f);
    for (int i = 0; i <= n; i++) {
      const float s = L * i / n;
      float h = h0 * expf(-s / 1.5f) + h1 * expf(-(L - s) / 1.5f) + lh * expf(-(s - lone) * (s - lone) / 1.1f) + .22f;
      if (i && i < n) h *= r.r(.65f, 1.35f);
      o.push_back(std::min(h, 4.3f));
    }
    return o;
  }
  float hill(vec2 q) const {
    const float d = inset(q), n = .5f + .5f * sinf(q.x * 1.9f + seed % 7) * cosf(q.y * 1.7f + seed % 11);
    return base + .03f + top * smooth(-.2f, half * .95f, d) * (.80f + .34f * n) + .16f * n * sat(d);
  }
  std::vector<Solid> solids() const {
    std::vector<Solid> o;
    Ruin::prism(o, p, base - CURB, base + .02f, SF_CONCRETE);
    for (float y = .30f; y < top * .92f; y += .32f) {
      float d = .3f;
      while (d < half * .96f && top * smooth(-.2f, half * .95f, d) < y) d += .1f;
      Ruin::prism(o, insetPoly(p, [&](vec2) { return d; }), base, base + y, SF_DIRT);
    }
    for (int e = 0; e < (int)p.size(); e++) {
      const std::vector<float> h = teeth(e);
      const vec2 A = p[e], d = dir(e), n{d.y, -d.x};
      const float w = len(p[(e + 1) % p.size()] - A) / (h.size() - 1);
      for (size_t i = 0; i + 1 < h.size(); i++) {
        const float y = (h[i] + h[i + 1]) * .5f;
        if (y < .42f) continue;
        const vec2 c = A + d * ((i + .5f) * w) - n * .15f;
        Kit k;
        k.solid(SOL_BOX, {c.x, 0, c.y}, {w * .5f, 0, .15f}, atan2f(d.y, d.x), base, base + y, base + y, SF_BRICK);
        o.push_back(k.sol[0]);
      }
    }
    return o;
  }
  Cutter::Frag frag(const Mesh &m, uint32_t k, int e) const {
    const vec2 A = p[e], d = dir(e), n{d.y, -d.x};
    Cutter::Frag f;
    f.n = 3;
    for (int i = 0; i < 3; i++) {
      f.v[i] = m.v[m.i[k + i]];
      const vec2 q = vec2{f.v[i].p.x, f.v[i].p.z} - A;
      f.q[i] = {dot(q, d), f.v[i].p.y - base, dot(q, n)};
    }
    return f;
  }
  int wall(vec3 q) const {  // the outer wall a point belongs to
    int b = 0;
    float best = 1e9f;
    for (int e = 0; e < (int)p.size(); e++) {
      const vec2 d = dir(e), v = vec2{q.x, q.z} - p[e];
      const float s = dot(v, d), L = len(p[(e + 1) % p.size()] - p[e]), g = fabsf(off(e, {q.x, q.z})) + std::max(0.f, std::max(-s, s - L)) * 2;
      if (g < best) best = g, b = e;
    }
    return b;
  }
  // What stays standing of the triangles from .. to, moved to o.
  void stump(const Mesh &m, size_t from, size_t to, Mesh &o) const {
    std::vector<std::vector<float>> h;
    for (int e = 0; e < (int)p.size(); e++) h.push_back(teeth(e));
    for (size_t k = from; k + 2 < to; k += 3) {
      const Vtx &A = m.v[m.i[k]], &B = m.v[m.i[k + 1]], &C = m.v[m.i[k + 2]];
      if (std::min({A.p.y, B.p.y, C.p.y}) > base + 4.4f || famOf(A.m[0]) == FM_GROUND) continue;
      const vec3 c = (A.p + B.p + C.p) / 3;
      const int e = wall(c);
      const float w = off(e, {c.x, c.z});
      if (w < -.45f || w > 1.2f) continue;
      Cutter::Frag f = frag(m, (uint32_t)k, e), a, b;
      const int n = (int)h[e].size() - 1;
      const float cw = len(p[(e + 1) % p.size()] - p[e]) / n;
      for (int i = 0; i < n; i++) {
        if (i) {
          Cutter::split(f, {1, 0, 0}, i * cw, &a, nullptr);
        } else
          a = f;
        if (a.n > 2 && i < n - 1) {
          Cutter::split(a, {1, 0, 0}, (i + 1) * cw, nullptr, &b);
          a = b;
        }
        if (a.n < 3) continue;
        const float sl = (h[e][i + 1] - h[e][i]) / cw;
        Cutter::split(a, {-sl, 1, 0}, h[e][i] - sl * i * cw, nullptr, &b);
        for (int j = 0; j < b.n; j++)
          for (int q = 0; q < 3; q++) b.v[j].c[q] = (uint8_t)(b.v[j].c[q] * lerp(1, .45f, sat((b.q[j].y - h[e][i] + 1.1f) / 1.1f)));
        Cutter::put(o, b);
      }
    }
  }
  void draw(Mesh &o) const {
    MB m(&o);
    Rng r(seed + 40);
    const vec3 brick = lerp(col, vec3{.46f, .24f, .17f}, .55f);
    for (int e = 0; e < (int)p.size(); e++) {  // the inside and the broken top of the walls
      const std::vector<float> h = teeth(e);
      const vec2 A = p[e], d = dir(e), n{d.y, -d.x};
      const float w = len(p[(e + 1) % p.size()] - A) / (h.size() - 1);
      auto at = [&](float s, float y, float z) {
        const vec2 q = A + d * s + n * z;
        return vec3{q.x, base + y, q.y};
      };
      for (size_t i = 0; i + 1 < h.size(); i++) {
        const float a = i * w, b = a + w;
        m.st = S(vec3{.66f, .61f, .52f} * .8f, M_PLAIN, .95f);
        m.quad(at(b, 0, -.3f), at(a, 0, -.3f), at(a, h[i], -.3f), at(b, h[i + 1], -.3f));
        m.st = S(brick * .8f, M_BRICK, .95f, 0, .5f);
        m.quad(at(a, h[i], .01f), at(b, h[i + 1], .01f), at(b, h[i + 1], -.3f), at(a, h[i], -.3f));
        for (float s = a; s < b; s += .24f) {
          const float y = lerp(h[i], h[i + 1], (s - a) / w);
          if (r.chance(.3f)) continue;
          m.X = mTrans(at(s, floorf(y / .075f) * .075f + .035f, r.r(-.24f, -.06f))) * mYaw(atan2f(d.y, d.x) + r.r(-.12f, .12f));
          m.st = S(brick * r.r(.6f, 1.1f), M_BRICK, .95f, 0, .5f);
          m.box({0, 0, 0}, {.105f, .034f, .05f}, 4);
          m.X = mat4();
        }
      }
    }
    // the hill
    const int R = 34, N = 9;
    const uint32_t v0 = (uint32_t)o.v.size();
    for (int j = 0; j <= N; j++)
      for (int i = 0; i <= R; i++) {
        const float a = TAU * (i % R) / R;
        const vec2 g{cosf(a), sinf(a)};
        float L = 1e9f;
        for (size_t e = 0; e < p.size(); e++) {
          const vec2 d = dir((int)e), n{d.y, -d.x};
          const float v = dot(g, n);
          if (v > 1e-3f) L = std::min(L, (-off((int)e, mid) - .28f) / v);
        }
        const vec2 q = mid + g * (L * j / N);
        const float e_ = .3f, y = hill(q);
        const vec3 n = norm(vec3{hill(q - vec2{e_, 0}) - hill(q + vec2{e_, 0}), 2 * e_, hill(q - vec2{0, e_}) - hill(q + vec2{0, e_})});
        const float t = .5f + .5f * sinf(q.x * 5.1f + q.y * 3.3f) * sinf(q.y * 4.7f - q.x * 2.1f);
        m.st = S(lerp(vec3{.50f, .47f, .42f}, brick, .15f + .4f * t) * (.62f + .3f * t), M_STONE, .98f, 0, .4f);
        m.vert({q.x, y, q.y}, n, q);
      }
    for (int j = 0; j < N; j++)
      for (int i = 0; i < R; i++) {
        const uint32_t k = v0 + j * (R + 1) + i;
        m.tri(k, k + 1, k + R + 2);
        m.tri(k, k + R + 2, k + R + 1);
      }
    Breach b;
    b.col = col;
    b.seed = seed;
    vec2 lo{1e9f, 1e9f}, hi{-1e9f, -1e9f};
    for (vec2 q : p) lo = {std::min(lo.x, q.x), std::min(lo.y, q.y)}, hi = {std::max(hi.x, q.x), std::max(hi.y, q.y)};
    const int n = (int)clampf(fabsf(polyArea(p)) * 1.5f, 140, 420);
    for (int i = 0; i < n; i++) {
      const vec2 q{r.r(lo.x - 2.4f, hi.x + 2.4f), r.r(lo.y - 2.4f, hi.y + 2.4f)};
      const float d = inset(q);
      if (d < -2.4f || (d < 0 && !r.chance(.5f + .2f * d))) continue;
      const float s = d < 0 ? r.r(.05f, .22f) : r.chance(.45f) ? r.r(.07f, .14f) : r.r(.16f, .62f);
      Wrecker::lump(m, {q.x, (d > 0 ? hill(q) : base) + s * .22f, q.y}, s, r, b);
    }
    auto lie = [&](float lift, float tilt) {  // a place on the hill
      for (int t = 0; t < 20; t++) {
        const vec2 q{r.r(lo.x, hi.x), r.r(lo.y, hi.y)};
        if (inset(q) < 1.3f) continue;
        m.X = mTrans({q.x, hill(q) + lift, q.y}) * mQuat(qmul(qaxis({0, 1, 0}, r.r(0, TAU)), qaxis(norm(vec3{r.r(-1, 1), 0, r.r(-1, 1)}), r.r(.1f, tilt))));
        return true;
      }
      return false;
    };
    for (int i = 0; i < 5 + n / 60; i++)  // floors that came down in one piece
      if (lie(.1f, .5f)) {
        const vec3 h{r.r(.7f, 1.7f), .10f, r.r(.6f, 1.2f)};
        m.st = S(vec3{.60f, .58f, .54f} * r.r(.6f, .95f), M_STONE, .95f, 0, .4f);
        Wrecker::clod(m, h, .3f, r);
        m.st = S(vec3{.50f, .34f, .20f} * r.r(.6f, 1.f), M_WOOD, .7f);
        m.box({0, h.y + .012f, 0}, {h.x * .62f, .016f, h.z * .62f}, 4);
        for (int k = 0; k < 4; k++) {
          m.st = S(0x5c3a26, M_METAL, .8f, 0, .35f);
          const float z = lerp(-.6f, .6f, k / 3.f) * h.z;
          m.tube({{h.x * .7f, 0, z}, {h.x * 1.15f, r.r(0, .15f), z}, {h.x * 1.35f, r.r(.1f, .55f), z + r.r(-.2f, .2f)}}, .012f, 4);
        }
      }
    for (int i = 0; i < 4 + n / 90; i++)  // beams
      if (lie(.25f, .7f)) {
        const float L = r.r(1.4f, 2.8f);
        m.st = S(vec3{.36f, .20f, .13f} * r.r(.7f, 1.1f), M_METAL, .75f, 0, .3f);
        m.box({0, .10f, 0}, {L, .012f, .075f});
        m.box({0, -.10f, 0}, {L, .012f, .075f});
        m.box({0, 0, 0}, {L, .10f, .008f});
      }
    for (int i = 0; i < 7; i++)  // and what people had in there
      if (lie(-.18f, .9f)) {
        static const int k[] = {Ruin::IT_SOFA, Ruin::IT_FRIDGE, Ruin::IT_TUB, Ruin::IT_TV, Ruin::IT_TOILET, Ruin::IT_BED, Ruin::IT_STOVE, Ruin::IT_CHAIR, Ruin::IT_WARDROBE};
        Ruin::draw(m, k[(i + seed) % 9], r);
      }
    m.X = mat4();
  }
};
// One piece of a falling house. Where it is follows from the time alone, so that a replay finds it there too.
struct Slab {
  Cooked m;
  GpuMesh g;
  vec3 c, v, ax;
  float wait, spin, land, lie;
  bool pose(float t, mat4 &X) const {
    if (t < 0 || t > lie + 3) return false;
    const float s = std::max(0.f, t - wait);
    float y = c.y - 3.9f * s * s, k = 1;
    vec3 q = c + v * s;
    float a = spin * s;
    if (y < land) {
      const float f = sqrtf(std::max(0.f, c.y - land) / 3.9f), e = s - f;  // since it hit the ground
      y = land + std::max(0.f, sinf(std::min(PI, e * 6)) * .12f);
      q = c + v * (f + .35f * (1 - expf(-3 * e)));
      a = spin * (f + .2f * (1 - expf(-4 * e)));
      k = smooth(lie + 3, lie, t);
      y -= (1 - k) * 1.8f;
    }
    X = mTrans({q.x, y, q.z}) * mQuat(qaxis(ax, a));
    return true;
  }
};
// Breaks the triangles of a house into slabs of a few metres. m: only those, with the holes already in them.
static void shatter(const Wreckage &w, const Mesh &m, vec3 from, std::vector<Slab> &out) {
  const float round = [&] {
    float a = 0;
    for (size_t e = 0; e < w.p.size(); e++) a += len(w.p[(e + 1) % w.p.size()] - w.p[e]);
    return a;
  }();
  const float cell = std::max(2.6f, sqrtf(round * w.H / 84));
  std::map<int, Mesh> bin;
  for (size_t k = 0; k + 2 < m.i.size(); k += 3) {
    const Vtx &A = m.v[m.i[k]], &B = m.v[m.i[k + 1]], &C = m.v[m.i[k + 2]];
    const vec3 c = (A.p + B.p + C.p) / 3;
    const int e = w.wall(c);
    if (famOf(A.m[0]) == FM_GROUND || c.y < w.base + .3f) continue;
    if (c.y > w.H + 9) continue;
    if (w.off(e, {c.x, c.z}) < -.9f) {  // the roof and what stands on it
      const int a = (int)floorf(c.x / cell), b = (int)floorf(c.z / cell);
      Cutter::Frag f = w.frag(m, (uint32_t)k, e);
      const float area = len(cross(B.p - A.p, C.p - A.p));
      if (area > cell * cell) continue;  // too big to come down in one: the dust hides it
      Cutter::put(bin[1000000 + (a & 255) * 256 + (b & 255)], f);
      continue;
    }
    const Cutter::Frag f = w.frag(m, (uint32_t)k, e);
    float y0 = 1e9f, y1 = -1e9f;
    for (int i = 0; i < 3; i++) y0 = std::min(y0, f.q[i].y), y1 = std::max(y1, f.q[i].y);
    for (int j = std::max(0, (int)floorf(y0 / cell)); j <= (int)floorf(y1 / cell); j++) {
      Cutter::Frag a, b;
      Cutter::split(f, {0, 1, 0}, j * cell, &a, nullptr);
      Cutter::split(a, {0, 1, 0}, (j + 1) * cell, nullptr, &b);
      if (b.n < 3) continue;
      const float sh = j & 1 ? cell * .5f : 0;  // laid like bricks
      float s0 = 1e9f, s1 = -1e9f;
      for (int i = 0; i < b.n; i++) s0 = std::min(s0, b.q[i].x + sh), s1 = std::max(s1, b.q[i].x + sh);
      for (int i = (int)floorf(s0 / cell); i <= (int)floorf(s1 / cell); i++) {
        Cutter::Frag p, q;
        Cutter::split(b, {1, 0, 0}, i * cell - sh, &p, nullptr);
        Cutter::split(p, {1, 0, 0}, (i + 1) * cell - sh, nullptr, &q);
        if (q.n > 2) Cutter::put(bin[e * 65536 + (j & 255) * 256 + (i & 255)], q);
      }
    }
  }
  Rng r(w.seed + 71);
  for (auto &it : bin) {
    Mesh &b = it.second;
    if (b.i.empty() || out.size() >= 130) continue;
    vec3 lo{1e9f, 1e9f, 1e9f}, hi{-1e9f, -1e9f, -1e9f};
    for (const Vtx &v : b.v) {
      lo = {std::min(lo.x, v.p.x), std::min(lo.y, v.p.y), std::min(lo.z, v.p.z)};
      hi = {std::max(hi.x, v.p.x), std::max(hi.y, v.p.y), std::max(hi.z, v.p.z)};
    }
    Slab s;
    s.c = (lo + hi) * .5f;
    if (it.first < 1000000) {  // a wall has a back to it
      const int e = it.first / 65536;
      const vec2 d = w.dir(e), n{d.y, -d.x}, a{s.c.x, s.c.z};
      float x0 = 1e9f, x1 = -1e9f;
      for (const Vtx &v : b.v)
        if (fabsf(w.off(e, {v.p.x, v.p.z})) < .3f) {
          const float x = dot(vec2{v.p.x, v.p.z} - a, d);
          x0 = std::min(x0, x), x1 = std::max(x1, x);
        }
      if (x1 > x0) {
        MB q(&b);
        const vec2 o = a - n * (w.off(e, a) + .16f);
        q.X = mTrans({o.x, s.c.y, o.y}) * mYaw(atan2f(d.y, d.x));
        q.st = S(lerp(w.col, vec3{.46f, .24f, .17f}, .5f) * .7f, M_BRICK, .95f, 0, .5f);
        const float t = (hi.y - lo.y) * .5f;
        for (int k = 0; k < 5; k++) {
          const float g = r.r(.86f, 1.04f), u = lerp(x0, x1, k / 5.f), v = lerp(x0, x1, (k + 1) / 5.f);
          q.bbox({u, -t * g, -.13f}, {v, t * r.r(.86f, 1.04f), .13f});
        }
      }
    }
    for (Vtx &v : b.v) v.p -= s.c;
    const float h = s.c.y - w.base;
    const vec2 o = vec2{s.c.x, s.c.z} - w.mid;
    const vec3 out_ = norm(vec3{o.x, 0, o.y});
    const float side = len(flat(s.c - from));  // it gives way where it was hit
    s.wait = .10f + .030f * side + .045f * h + r.r(0, .22f);
    s.v = out_ * (r.r(-.3f, .55f) + .035f * h * r.r(-.4f, 1.f)) + r.dir() * .3f;
    s.ax = norm(cross(vec3{0, 1, 0}, out_) + r.dir() * .5f);
    s.spin = r.r(.15f, .95f) * (r.chance(.3f) ? -1 : 1);
    s.land = w.base + .2f + r.r(0, w.top * .8f);
    s.lie = 5.5f + r.r(0, 2.5f);
    s.m = cook(b, 0);
    out.push_back(std::move(s));
  }
}
// A house about to come down: what the worker needs to know to break it up.
struct Doom {
  Breach b;
  vec3 from;
  int by = -1;  // the blow that brought it down
  std::vector<Breach> holes;
};
// Everything that has happened to a tile. k: fresh from the builder, with nobody's triangles moved yet.
static void ravage(Kit &k, const std::vector<Breach> &all, bool far, const Doom *doom = nullptr, std::vector<Slab> *slabs = nullptr) {
  std::vector<std::pair<size_t, const Breach *>> down;
  for (const Breach &b : all)
    if (b.kind == HK_FELL)
      for (size_t i = 0; i < k.parts.size(); i++) {
        Poly q = k.parts[i].p;
        if (polyArea(q) > 0) std::reverse(q.begin(), q.end());
        if (Kit::inside(q, {b.c.x, b.c.z})) {
          down.push_back({i, &b});
          break;
        }
      }
  std::sort(down.begin(), down.end(), [](auto &a, auto &b) { return a.first > b.first; });  // from the back, so that the runs in front stay where they are
  for (auto &d : down) {
    const Kit::Part &q = k.parts[d.first];
    const Wreckage w(q, d.second->seed, d.second->col);
    Mesh left;
    w.stump(k.mesh, q.i0, q.i1, left);
    if (slabs && doom && doom->b.seed == d.second->seed && doom->b.src == d.second->src) {
      Mesh m;
      m.v = k.mesh.v;
      m.i.assign(k.mesh.i.begin() + q.i0, k.mesh.i.begin() + q.i1);
      for (const Breach &h : doom->holes)
        if (!h.level() && !h.in) Cutter(h, 1.25f, 2.1f).run(m);
      shatter(w, m, doom->from, *slabs);
    }
    k.mesh.i.erase(k.mesh.i.begin() + q.i0, k.mesh.i.begin() + q.i1);
    k.glass.i.erase(k.glass.i.begin() + q.g0, k.glass.i.begin() + q.g1);
    w.draw(left);
    if (far) {  // from afar the big pieces will do
      Mesh o;
      for (size_t i = 0; i + 2 < left.i.size(); i += 3) {
        const vec3 &a = left.v[left.i[i]].p, &b = left.v[left.i[i + 1]].p, &c = left.v[left.i[i + 2]].p;
        if (len(cross(b - a, c - a)) < .12f) continue;
        for (int j = 0; j < 3; j++) o.i.push_back((uint32_t)o.v.size()), o.v.push_back(left.v[left.i[i + j]]);
      }
      left = o;
    }
    Wrecker::add(k.mesh, left);
    auto gone = [&](vec3 p) { return p.y > CURB + 1.5f && w.inset({p.x, p.z}) > -2.2f; };
    k.lights.erase(std::remove_if(k.lights.begin(), k.lights.end(), [&](const Light &l) { return gone(l.p); }), k.lights.end());
    k.emit.erase(std::remove_if(k.emit.begin(), k.emit.end(), [&](const Emitter &e) { return e.kind != 6 && gone(e.p); }), k.emit.end());
  }
  std::vector<int> seen;
  for (const Breach &b : all) {
    if (b.kind == HK_FELL || b.src < 0 || std::find(seen.begin(), seen.end(), b.src) != seen.end()) continue;
    seen.push_back(b.src);
    Wrecker w{k, {}, {}};
    for (const Breach &o : all)
      if (o.src == b.src && o.kind != HK_FELL) w.br.push_back(o);
    if (far)
      w.openFar();
    else if (b.src < (int)k.sol.size()) {
      const Solid s = k.sol[b.src];
      const float land = terrainY(s.cx, s.cz) + CURB;
      w.open(s, s.y0 < land ? land + .012f : s.y0);
    }
  }
}
// ---- the loaded city ---------------------------------------------------------
static void paintBikes();
static void paintPlaces();
enum TileKind { TK_BLOCK, TK_SHORE, TK_EAST, TK_PARK, TK_EDGE_N, TK_EDGE_S, TK_BRIDGE, TK_JERSEY, TK_WATER };
// The surface of a loaded tile without its small parts, kept so that a bullet can ask what it has hit.
struct Rind {
  struct Tri {
    vec3 a, b, c;
    uint8_t col[3], mat;
  };
  struct Box {
    vec3 c, h;
    int from, n;
  };
  std::vector<Tri> tri;
  std::vector<Box> box;
  void take(const Cooked &m, int lod) {
    for (const Chunk &q : m.ch) {
      box.push_back({q.c, q.h, (int)tri.size(), (int)q.n[lod] / 3});
      for (uint32_t k = q.first[lod], e = k + q.n[lod]; k < e; k += 3) {
        const GVtx &a = m.v[m.i[k]];
        tri.push_back({a.p, m.v[m.i[k + 1]].p, m.v[m.i[k + 2]].p, {a.c[0], a.c[1], a.c[2]}, a.m[0]});
      }
    }
  }
  // The first triangle on the way from o along d, within best metres.
  const Tri *hit(vec3 o, vec3 d, float &best) const {
    const Tri *f = nullptr;
    const vec3 m = o + d * (best * .5f), e = vec3{fabsf(d.x), fabsf(d.y), fabsf(d.z)} * (best * .5f);
    for (const Box &q : box) {
      if (fabsf(q.c.x - m.x) > q.h.x + e.x + .01f || fabsf(q.c.y - m.y) > q.h.y + e.y + .01f || fabsf(q.c.z - m.z) > q.h.z + e.z + .01f) continue;
      for (int k = q.from; k < q.from + q.n; k++) {
        const Tri &t = tri[k];
        const vec3 u = t.b - t.a, v = t.c - t.a, h = cross(d, v);
        const float a = dot(u, h);
        if (fabsf(a) < 1e-9f) continue;
        const vec3 s = o - t.a;
        const float x = dot(s, h) / a;
        if (x < 0 || x > 1) continue;
        const vec3 w = cross(s, u);
        const float y = dot(d, w) / a, z = dot(v, w) / a;
        if (y < 0 || x + y > 1 || z < 0 || z >= best) continue;
        best = z;
        f = &t;
      }
    }
    return f;
  }
};
struct Touch {
  vec3 p, n, col{.6f, .57f, .52f};
  uint8_t mat = M_STONE;
};  // what a bullet, a blade or a rocket has run into
struct Tile {
  enum State { EMPTY, QUEUED, BUILT, LIVE };
  int id = 0;
  TileKind kind = TK_BLOCK;
  int a = 0, b = 0;
  float x0 = 0, x1 = 0, z0 = 0, z1 = 0;
  std::atomic<int> state{EMPTY};  // a, b: which block, street or cell of its kind
  GpuMesh mesh, glass, far;
  Kit *kit = nullptr;
  Cooked cm, cg;
  int sol0 = 0, nsol = 0, rail0 = 0, nrail = 0, prop0 = 0, nprop = 0;
  std::vector<int> solidCells;  // collision cells to unlink once each on drop, even if a solid has since changed shape
  std::vector<Emitter> emit;
  std::vector<Light> lights;
  vec4 fountain{0, 0, 0, 0};
  float d = 0, swap = -9;
  bool going = false;  // swap: when its near and far looks last changed places; going: on the way back to the far one
  // What has been done to it. rev counts the blows; made and farMade say which of them the two pictures show already.
  struct Run {
    int src, a, n;
  };
  struct Old {
    GpuMesh mesh, glass;
    float until;
  };
  std::vector<Run> bits;       // where the solids of its wrecked houses are
  std::map<int, Solid> whole;  // and what those were before
  std::set<int> felled;        // which of them lie flat
  struct LostRail {
    float height;
    std::set<int> houses;  // neighbouring collapses can cover the same point
  };
  std::map<std::pair<int, int>, LostRail> lostRails;  // local rail, point on it
  std::vector<Old> old;        // how it looked before a blow, for the replay
  int rev = 0, made = 0, farMade = 0, got = 0, gotFar = 0;
  std::atomic<int> redo{0};  // 1: a worker is at it, 2: done
  bool redoNear = false, obsolete = false;  // obsolete: an outstanding remake predates a load or new game
  float since = -9, due = -9;  // since: the first blow the near picture does not show; due: not to be shown before
  Cooked cf;
  Rind skin, skinN;
  std::vector<Kit::Part> parts;
  std::vector<Doom> doom;  // at most one: the house that is coming down
  std::vector<Slab> slabs;
  std::vector<Light> lightsN;
  std::vector<Emitter> emitN;
  float dist(vec3 p) const {
    float dx = std::max({x0 - p.x, 0.f, p.x - x1}), dz = std::max({z0 - p.z, 0.f, p.z - z1});
    return sqrtf(dx * dx + dz * dz);
  }
};
// Hands out runs of consecutive slots, so indices into the shared arrays stay valid while a tile is loaded.
struct Slots {
  std::vector<std::pair<int, int>> gap;
  int top = 0;
  int take(int n) {
    if (n <= 0) return 0;
    for (auto &g : gap)
      if (g.second >= n) {
        int a = g.first;
        g.first += n;
        g.second -= n;
        return a;
      }
    int a = top;
    top += n;
    return a;
  }
  void give(int a, int n) {
    if (n <= 0) return;
    gap.push_back({a, n});
    std::sort(gap.begin(), gap.end());
    std::vector<std::pair<int, int>> o;
    for (auto &g : gap) {
      if (!g.second) continue;
      if (!o.empty() && o.back().first + o.back().second == g.first)
        o.back().second += g.second;
      else
        o.push_back(g);
    }
    if (!o.empty() && o.back().first + o.back().second == top) {
      top = o.back().first;
      o.pop_back();
    }
    gap.swap(o);
  }
};

struct World {
  static constexpr float GC = 8, PAD = 1.3f, NEAR_R = 150, DROP_R = 230, SWAP = .7f;
  static const int GX = 512, GZ = 340;  // collision cells; NEAR_R: tiles closer than this are built in full, and dropped beyond DROP_R; SWAP: seconds in which
                                        // one look melts into the other
  std::vector<Solid> sol;
  std::vector<Rail> rails;
  std::vector<Prop> props;
  std::vector<Emitter> emit;
  Slots sSol, sRail, sProp;
  std::vector<std::vector<int>> cell, rcell;
  mutable std::vector<uint32_t> mark;
  mutable uint32_t stamp = 0;
  std::vector<std::unique_ptr<Tile>> tile;
  vec3 fountain{-17, 0, 18.5f};
  float fountainR = 3.7f, fountainY = .42f;
  int version = 0;
  GpuMesh propMesh[PR_COUNT], propGlass[PR_COUNT], felled[3], pit[3];  // a tree that lies down leaves its square of earth behind
  Kit proto[PR_COUNT];
  int live = 0;  // version changes whenever the loaded set does

  // ---- queries. Indices into sol, rails and props stay valid while their tile is loaded ----
  static int cx(float x) { return std::max(0, std::min(GX - 1, (int)floorf((x + 2060) / GC))); }
  static int cz(float z) { return std::max(0, std::min(GZ - 1, (int)floorf((z + 1480) / GC))); }
  // Calls fn(index, solid) for every solid whose footprint may come within r of (x, z); fn returns true to stop.
  template <class F>
  void near(float x, float z, float r, F &&fn) const {
    if (r <= PAD) {
      for (int i : cell[cz(z) * GX + cx(x)])
        if (fn(i, sol[i])) return;
      return;
    }
    stamp++;
    int a0 = cx(x - r), a1 = cx(x + r), b0 = cz(z - r), b1 = cz(z + r);
    for (int b = b0; b <= b1; b++)
      for (int a = a0; a <= a1; a++)
        for (int i : cell[b * GX + a])
          if (mark[i] != stamp) {
            mark[i] = stamp;
            if (fn(i, sol[i])) return;
          }
  }
  template <class F>
  void railsNear(float x, float z, float r, F &&fn) const {  // fn(index, rail)
    std::vector<int> seen;
    int a0 = cx(x - r), a1 = cx(x + r), b0 = cz(z - r), b1 = cz(z + r);
    for (int b = b0; b <= b1; b++)
      for (int a = a0; a <= a1; a++)
        for (int i : rcell[b * GX + a])
          if (std::find(seen.begin(), seen.end(), i) == seen.end()) {
            seen.push_back(i);
            fn(i, rails[i]);
          }
  }
  std::vector<int> list(vec3 p, float r) const {
    std::vector<int> o;
    near(p.x, p.z, r, [&](int i, const Solid &) {
      o.push_back(i);
      return false;
    });
    return o;
  }
  std::vector<int> railList(vec3 p, float r) const {
    std::vector<int> o;
    railsNear(p.x, p.z, r, [&](int i, const Rail &) { o.push_back(i); });
    return o;
  }
  // The highest surface at (x, z) that is not above yMax; the land itself when nothing stands there.
  Ground ground(float x, float z, float yMax) const {
    Ground g{terrainY(x, z), terrainN(x, z), inPark(x, z) ? Kit::parkSurf(x, z) : terrainFlat(x, z) ? SF_ASPHALT : SF_DIRT, -1};
    for (int i : cell[cz(z) * GX + cx(x)]) {
      const Solid &s = sol[i];
      float u, v;
      if (!s.local(x, z, u, v)) continue;
      float sl, y = s.top(u, &sl);
      if (y <= yMax && y > g.y && !cone(s)) {
        g.y = y;
        g.surf = s.surf;
        g.id = i;
        g.n = sl != 0 ? norm(vec3{-sl * s.cs, 1, -sl * s.sn}) : vec3{0, 1, 0};
      }
    }
    return g;
  }
  bool cone(const Solid &s) const {
    return s.prop >= 0 && props[s.prop].kind == PR_CONE;
  }  // only cars feel traffic cones; whoever walks or rolls into one kicks it over
  // Push a vertical capsule out of anything taller than a step. Returns the summed push direction. r up to 1.3 m.
  bool collide(vec3 &p, float r, float step, float height, vec3 &nOut, int ignore = -1, int *who = nullptr) const {
    bool hit = false;
    nOut = {0, 0, 0};
    for (int i : cell[cz(p.z) * GX + cx(p.x)]) {
      const Solid &s = sol[i];
      if (i == ignore || s.y0 > p.y + height || cone(s)) continue;
      float u, v;
      if (!s.local(p.x, p.z, u, v, r) || s.top(clampf(u, -s.hx, s.hx)) <= p.y + step) continue;
      vec2 w;
      if (!s.push(p.x, p.z, r, w)) continue;
      vec3 q{w.x, 0, w.y};
      p += q;
      nOut += q;
      hit = true;
      if (who) *who = i;
    }
    if (hit) nOut = norm(nOut);
    return hit;
  }
  // Thin solids count when all is set. Rockets pass through chain link, but need the first crossing for sparks.
  float ray(vec3 o, vec3 d, float maxT, bool all = false, int *who = nullptr, float *wireT = nullptr) const {
    float best = maxT;
    if (wireT) *wireT = maxT;
    stamp++;
    float hx = fabsf(d.x) > 1e-6f ? GC / fabsf(d.x) : 1e9f, hz = fabsf(d.z) > 1e-6f ? GC / fabsf(d.z) : 1e9f;
    int a = cx(o.x), b = cz(o.z);
    float gx = (o.x + 2060) / GC, gz = (o.z + 1480) / GC, tx = d.x > 0 ? (floorf(gx) + 1 - gx) * hx : (gx - floorf(gx)) * hx,
          tz = d.z > 0 ? (floorf(gz) + 1 - gz) * hz : (gz - floorf(gz)) * hz, t = 0;
    for (int guard = 0; guard < 1200; guard++) {
      for (int i : cell[b * GX + a])
        if (mark[i] != stamp) {
          mark[i] = stamp;
          const Solid &s = sol[i];
          if ((s.thin && !all) || s.yb < s.y0) continue;
          float h = s.hit(o, d, best);
          if (h < best) {
            if (wireT && s.thin && s.surf == SF_METAL && s.prop < 0 && std::min(s.hx, s.hz) < .06f && std::max(s.hx, s.hz) > 1) {
              *wireT = std::min(*wireT, h);
              continue;  // keep testing this cell, including posts touching the fence
            }
            best = h;
            if (who) *who = i;
          }
        }
      t = std::min(tx, tz);
      if (t > best) break;
      if (tx < tz) {
        a += d.x > 0 ? 1 : -1;
        tx += hx;
      } else {
        b += d.z > 0 ? 1 : -1;
        tz += hz;
      }
      if (a < 0 || b < 0 || a >= GX || b >= GZ) break;
    }
    return best;
  }
  // As ray, but the land counts too.
  float sight(vec3 o, vec3 d, float maxT, bool all = false) const {
    float t = ray(o, d, maxT, all);
    if (d.y > -.02f && terrainFlat(o.x, o.z) && terrainFlat(o.x + d.x * t, o.z + d.z * t)) return t;
    for (float s = 0; s < t; s += std::max(.5f, t / 40)) {
      vec3 p = o + d * s;
      if (p.y < terrainY(p.x, p.z)) return s;
    }
    return t;
  }
  bool clear(vec3 a, vec3 b) const {
    vec3 e = b - a;
    float L = len(e);
    return L < .01f || ray(a, e / L, L) >= L - .02f;
  }

  // ---- props ----
  // Takes a broken prop out of the world; whoever knocked it down spawns the flying piece.
  void breakProp(int i) {
    Prop &q = props[i];
    if (q.broken) return;
    q.broken = true;
    q.brokenAt = gTime;
    for (int k = 0; k < q.nsol; k++) {
      Solid &s = sol[q.sol0 + k];
      s.y0 = 1e6f;
      s.ya = s.yb = -1e6f;
    }
    for (int k = 0; k < q.nrail; k++)
      for (auto &p : rails[q.rail0 + k].p) p.y = -1e6f;
  }
  static void place(const Kit &k, const Prop &q, std::vector<Solid> &so, std::vector<Rail> &ra,
                    std::vector<Emitter> *em) {  // a prototype's solids and edges, moved into place
    float c = cosf(q.yaw), s = sinf(q.yaw);
    for (Solid o : k.sol) {
      float x = o.cx * c - o.cz * s, z = o.cx * s + o.cz * c, cs = o.cs * c - o.sn * s, sn = o.sn * c + o.cs * s;
      o.cx = x + q.p.x;
      o.cz = z + q.p.z;
      o.cs = cs;
      o.sn = sn;
      o.y0 += q.p.y;
      o.ya += q.p.y;
      o.yb += q.p.y;
      so.push_back(o);
    }
    for (Rail r : k.rails) {
      for (auto &p : r.p) p = q.p + vec3{p.x * c - p.z * s, p.y, p.x * s + p.z * c};
      ra.push_back(r);
    }
    if (em)
      for (Emitter e : k.emit) {
        e.p = q.p + vec3{e.p.x * c - e.p.z * s, e.p.y, e.p.x * s + e.p.z * c};
        em->push_back(e);
      }
  }

  // ---- tiles ----
  void addTile(TileKind k, int a, int b, float x0, float x1, float z0, float z1) {
    auto t = std::make_unique<Tile>();
    t->id = (int)tile.size();
    t->kind = k;
    t->a = a;
    t->b = b;
    t->x0 = x0;
    t->x1 = x1;
    t->z0 = z0;
    t->z1 = z1;
    tile.push_back(std::move(t));
  }
  void listTiles() {
    for (auto &b : gMap.block)
      if (b.special != BK_PARK) addTile(TK_BLOCK, b.id, 0, avX(b.i), avX(b.i + 1), stZ(b.n + 1), stZ(b.n));
    for (int n = ST_LO; n < ST_HI; n++) {
      addTile(TK_SHORE, n, 0, SHORE_W - (n == 46 || n == 51 || n == 36 ? 240 : 90), avX(A12), stZ(n + 1), stZ(n));
      addTile(TK_EAST, n, 0, avX(A1), SHORE_E, stZ(n + 1), stZ(n));
    }
    for (int j = 0; j < 4; j++)
      for (int i = 0; i < 4; i++) addTile(TK_PARK, i, j, avX(A8) + 132 * i, avX(A8) + 132 * (i + 1), -912 - 127.f * (4 - j), -912 - 127.f * (3 - j));
    for (int i = -1; i < AV_N; i++) {
      float x0 = i < 0 ? SHORE_W : avX(i), x1 = i + 1 < AV_N ? avX(i + 1) : SHORE_E;
      if (i < A8 || i >= A5) addTile(TK_EDGE_N, i, 0, x0, x1, stZ(ST_HI) - 110, stZ(ST_HI));
      addTile(TK_EDGE_S, i, 0, x0, x1, stZ(ST_LO), stZ(ST_LO) + 110);
    }
    for (int i = 0; i < 13; i++) {
      float x1 = BR_X0 - i * 100.f;
      addTile(TK_BRIDGE, i, 0, std::max(x1 - 100, BR_X2), x1, BR_Z - 40, BR_Z + 40);
    }
    for (int j = 0; j < 20; j++)
      for (int i = 0; i < 4; i++) addTile(TK_JERSEY, i, j, -1960 + 175.f * i, -1960 + 175.f * (i + 1), -1500 + 135.f * j, -1500 + 135.f * (j + 1));
    addTile(TK_WATER, 0, 0, MAP_X0 - 1500, MAP_X1 + 1500, MAP_Z0 - 1500, MAP_Z1 + 1500);
  }
  static void buildNear(const Tile &t, Kit &k) {
    switch (t.kind) {
      case TK_BLOCK:
        k.blockNear(gMap.block[t.a]);
        break;
      case TK_SHORE:
        k.shoreNear(t.a);
        break;
      case TK_EAST:
        k.eastNear(t.a);
        break;
      case TK_PARK:
        k.parkNear(t.x0, t.x1, t.z0, t.z1);
        break;
      case TK_EDGE_N:
      case TK_EDGE_S:
        k.edgeNear(t.kind == TK_EDGE_N, t.a, t.x0, t.x1, t.z0, t.z1);
        break;
      case TK_BRIDGE:
        k.bridgeNear(t.x0, t.x1);
        break;
      case TK_JERSEY:
        k.jerseyNear(t.x0, t.x1, t.z0, t.z1);
        break;
      default:
        break;
    }
    k.edges();
    k.settle();
  }
  static void buildFar(const Tile &t, Kit &k) {
    switch (t.kind) {
      case TK_BLOCK:
        k.blockFar(gMap.block[t.a]);
        break;
      case TK_SHORE:
        k.shoreFar(t.a);
        break;
      case TK_EAST:
        k.eastFar(t.a);
        break;
      case TK_PARK:
        k.parkFar(t.x0, t.x1, t.z0, t.z1);
        break;
      case TK_EDGE_N:
      case TK_EDGE_S:
        k.edgeFar(t.kind == TK_EDGE_N, t.a, t.x0, t.x1, t.z0, t.z1);
        break;
      case TK_BRIDGE:
        k.bridgeFar(t.x0, t.x1);
        break;
      case TK_JERSEY:
        k.jerseyFar(t.x0, t.x1, t.z0, t.z1);
        break;
      case TK_WATER:
        k.waterFar();
        break;
    }
  }
  // A finished tile with the solids and edges of its props.
  Kit *assemble(const Tile &t) const {
    Kit *k = new Kit;
    buildNear(t, *k);
    for (auto &q : k->props) {
      q.sol0 = (int)k->sol.size();
      q.rail0 = (int)k->rails.size();
      place(proto[q.kind], q, k->sol, k->rails, &k->emit);
      q.nsol = (int)k->sol.size() - q.sol0;
      q.nrail = (int)k->rails.size() - q.rail0;
      for (int i = 0; i < q.nrail; i++) k->rails[q.rail0 + i].finish();
      int id = (int)(&q - k->props.data());
      for (int i = 0; i < q.nsol; i++) k->sol[q.sol0 + i].prop = id;
    }
    return k;
  }
  // Everything a worker can do for a tile without touching the World.
  void prepare(Tile &t, const std::vector<Breach> &bad, const Doom *doom = nullptr) const {
    Kit *k = assemble(t);
    t.slabs.clear();
    ravage(*k, bad, false, doom, &t.slabs);
    t.cm = cook(k->mesh, 16);
    t.cg = cook(k->glass, 32);
    t.skinN = Rind();
    t.skinN.take(t.cm, 2);
    t.skinN.take(t.cg, 1);
    k->mesh = Mesh();
    k->glass = Mesh();
    t.kit = k;
  }
  // The same for a tile that has been hit since it was built: new pictures of it, near and far. Its solids were seen to at once.
  void remake(Tile &t) const {
    Doom doom;
    const std::vector<Breach> bad = hurtOf(t, t.gotFar, &doom);
    if (t.redoNear) {
      prepare(t, bad, doom.b.src < 0 ? nullptr : &doom);
      t.lightsN = t.kit->lights;
      t.emitN = t.kit->emit;
      delete t.kit;
      t.kit = nullptr;
    }
    Kit k;
    buildFar(t, k);
    ravage(k, bad, true);
    t.cf = cook(k.mesh, 128);
    t.redo = 2;
  }
  void commit(Tile &t) {
    Kit &k = *t.kit;
    t.nsol = (int)k.sol.size();
    t.sol0 = sSol.take(t.nsol);
    if (sSol.top > (int)sol.size()) sol.resize(sSol.top);
    mark.resize(sol.size(), 0);
    t.nrail = (int)k.rails.size();
    t.rail0 = sRail.take(t.nrail);
    if (sRail.top > (int)rails.size()) rails.resize(sRail.top);
    t.nprop = (int)k.props.size();
    t.prop0 = sProp.take(t.nprop);
    if (sProp.top > (int)props.size()) props.resize(sProp.top);
    for (int i = 0; i < t.nsol; i++) {
      Solid &s = sol[t.sol0 + i] = k.sol[i];
      if (s.prop >= 0) s.prop += t.prop0;
      s.tile = t.id;
      vec2 r = s.reach();
      int a0 = cx(s.cx - r.x - PAD), a1 = cx(s.cx + r.x + PAD), b0 = cz(s.cz - r.y - PAD), b1 = cz(s.cz + r.y + PAD);
      for (int b = b0; b <= b1; b++)
        for (int a = a0; a <= a1; a++) {
          const int id = b * GX + a;
          auto &c = cell[id];
          // A whole tile is inserted together. Its first entry in this cell follows another tile, or starts an empty list.
          if (c.empty() || c.back() < t.sol0 || c.back() >= t.sol0 + t.nsol) t.solidCells.push_back(id);
          c.push_back(t.sol0 + i);
        }
    }
    for (int i = 0; i < t.nrail; i++) {
      Rail &r = rails[t.rail0 + i] = k.rails[i];
      eachCell(r, [&](std::vector<int> &c) {
        if (c.empty() || c.back() != t.rail0 + i) c.push_back(t.rail0 + i);
      });
    }
    for (int i = 0; i < t.nprop; i++) {
      Prop &q = props[t.prop0 + i] = k.props[i];
      q.sol0 += t.sol0;
      q.rail0 += t.rail0;
    }
    t.emit = k.emit;
    t.lights = k.lights;
    std::vector<Kit::Part> parts = std::move(k.parts);
    if (len(vec3{k.fountain.x, 0, k.fountain.z}) > 0) {
    }
    t.mesh.commit(t.cm);
    t.glass.commit(t.cg);
    t.cm = Cooked();
    t.cg = Cooked();
    delete t.kit;
    t.kit = nullptr;
    t.skin = std::move(t.skinN);
    t.parts = std::move(parts);
    t.state = Tile::LIVE;
    t.going = false;
    t.swap = -9;
    t.made = t.got;
    std::vector<int> seen;
    for (const Breach &b : hurt)
      if (b.tile == t.id && std::find(seen.begin(), seen.end(), b.src) == seen.end()) {
        seen.push_back(b.src);
        refit(t, b.src);
      }
    live++;
    relist();
    version++;
  }
  void enlist(int i) {  // into the cells it reaches
    const Solid &s = sol[i];
    vec2 r = s.reach();
    int a0 = cx(s.cx - r.x - PAD), a1 = cx(s.cx + r.x + PAD), b0 = cz(s.cz - r.y - PAD), b1 = cz(s.cz + r.y + PAD);
    for (int b = b0; b <= b1; b++)
      for (int a = a0; a <= a1; a++) cell[b * GX + a].push_back(i);
  }
  template <class F>
  static void eachCellOf(const Rail &r, std::vector<std::vector<int>> &g, F &&f) {
    int last = -1;
    for (float s = 0;; s += GC * .45f) {
      vec3 p = r.at(std::min(s, r.total));
      int c = cz(p.z) * GX + cx(p.x);
      if (c != last) f(g[c]);
      last = c;
      if (s >= r.total) break;
    }
  }
  template <class F>
  void eachCell(const Rail &r, F &&f) {
    eachCellOf(r, rcell, f);
  }
  void drop(Tile &t) {
    for (const Tile::Run &q : t.bits) scrap(q);
    t.bits.clear();
    t.whole.clear();
    t.felled.clear();
    t.lostRails.clear();
    t.parts.clear();
    for (Tile::Old &o : t.old) {
      o.mesh.free();
      o.glass.free();
    }
    t.old.clear();
    t.skin = Rind();
    if (t.redo == 2 && t.redoNear) {
      t.redoNear = false;
      t.cm = t.cg = Cooked();
      t.skinN = Rind();
      t.slabs.clear();
    }
    for (int id : t.solidCells) {
      auto &c = cell[id];
      c.erase(std::remove_if(c.begin(), c.end(), [&](int q) { return q >= t.sol0 && q < t.sol0 + t.nsol; }), c.end());
    }
    t.solidCells.clear();
    for (int i = t.rail0; i < t.rail0 + t.nrail; i++) {
      eachCell(rails[i], [&](std::vector<int> &c) { c.erase(std::remove(c.begin(), c.end(), i), c.end()); });
      rails[i] = Rail();
    }
    sSol.give(t.sol0, t.nsol);
    sRail.give(t.rail0, t.nrail);
    sProp.give(t.prop0, t.nprop);
    t.nsol = t.nrail = t.nprop = 0;
    t.mesh.free();
    t.glass.free();
    t.emit.clear();
    t.lights.clear();
    t.state = Tile::EMPTY;
    live--;
    relist();
    version++;
  }
  void relist() {
    emit.clear();
    for (auto &t : tile)
      if (t->state == Tile::LIVE) emit.insert(emit.end(), t->emit.begin(), t->emit.end());
  }

  // ---- wrecking ----
  std::vector<Breach> hurt;  // all that has been knocked down so far, oldest first. The workers read it too, so it is only touched under hurtMx
  mutable std::mutex hurtMx;
  static const int HURT_MAX = 96, HOUSE_MAX = 12;  // so many holes are remembered, so many in one house
  std::vector<Breach> hurtOf(Tile &t, int &got, Doom *doom = nullptr) const {
    std::lock_guard<std::mutex> l(hurtMx);
    std::vector<Breach> o;
    for (const Breach &b : hurt)
      if (b.tile == t.id && (t.doom.empty() || !sameHouse(t, b.src, t.doom[0].b.src))) o.push_back(b);
    if (!t.doom.empty()) {
      o.push_back(t.doom[0].b);  // drawn as it will be when it is down
      if (doom) *doom = t.doom[0];  // the worker owns its copy after unlocking
    }
    got = t.rev;
    return o;
  }
  static const Kit::Part *partOf(const Tile &t, int src) {
    for (const Kit::Part &q : t.parts)
      if (src >= q.s0 && src < q.s1) return &q;
    return nullptr;
  }
  static bool within(const Poly &p, vec2 q) {  // whichever way the outline runs
    int s = 0;
    for (size_t i = 0; i < p.size(); i++) {
      const vec2 e = p[(i + 1) % p.size()] - p[i], v = q - p[i];
      s += e.x * v.y - e.y * v.x > 0 ? 1 : -1;
    }
    return p.size() > 2 && abs(s) == (int)p.size();
  }
  static bool sameHouse(const Tile &t, int a, int b) {
    const Kit::Part *p = partOf(t, a);
    return p && p == partOf(t, b);
  }
  void scrap(const Tile::Run &q) {  // takes a run of pieces out of the world
    for (int i = q.a; i < q.a + q.n; i++) {
      Solid &s = sol[i];
      vec2 r = s.reach();
      int a0 = cx(s.cx - r.x - PAD), a1 = cx(s.cx + r.x + PAD), b0 = cz(s.cz - r.y - PAD), b1 = cz(s.cz + r.y + PAD);
      for (int b = b0; b <= b1; b++)
        for (int a = a0; a <= a1; a++) {
          auto &c = cell[b * GX + a];
          c.erase(std::remove(c.begin(), c.end(), i), c.end());
        }
      s = Solid();
      s.t = SOL_BOX;
      s.cx = s.cz = s.hx = s.hz = s.sn = s.R = 0;
      s.cs = 1;
      s.y0 = 1e6f;
      s.ya = s.yb = -1e6f;
      s.surf = SF_CONCRETE;
      s.thin = true;
    }
    sSol.give(q.a, q.n);
  }
  // Works out anew what is left of a house to bump into.
  void refit(Tile &t, int src) {
    if (src < 0 || src >= t.nsol) return;
    bool down = false;
    for (const Breach &b : hurt) down |= b.tile == t.id && b.src == src && b.kind == HK_FELL;
    if (const Kit::Part *q = partOf(t, src); q && (down || t.felled.count(src))) {
      for (size_t i = t.bits.size(); i-- > 0;)
        if (t.bits[i].src >= q->s0 && t.bits[i].src < q->s1) {
          scrap(t.bits[i]);
          t.bits.erase(t.bits.begin() + i);
        }
      for (int k = q->s0; k < q->s1; k++) {
        Solid &o = sol[t.sol0 + k];
        if (down) {
          if (!t.whole.count(k)) t.whole[k] = o;
          o.y0 = 1e6f;
          o.ya = o.yb = -1e6f;
        } else if (t.whole.count(k)) {
          o = t.whole[k];
          t.whole.erase(k);
        }
      }
      if (!down) {
        t.felled.erase(src);
        for (auto it = t.lostRails.begin(); it != t.lostRails.end();) {
          auto &lost = it->second;
          lost.houses.erase(src);
          if (!lost.houses.empty()) {
            ++it;
            continue;
          }
          const int i = t.rail0 + it->first.first;
          bool broken = false;
          for (int j = t.prop0; j < t.prop0 + t.nprop; ++j) {
            const Prop &p = props[j];
            if (p.broken && i >= p.rail0 && i < p.rail0 + p.nrail) broken = true;
          }
          if (!broken) rails[i].p[it->first.second].y = lost.height;
          it = t.lostRails.erase(it);
        }
        return;
      }
      t.felled.insert(src);
      const Breach *b = nullptr;
      for (const Breach &o : hurt)
        if (o.tile == t.id && o.src == src && o.kind == HK_FELL) b = &o;
      const Wreckage w(*q, b->seed, b->col);
      // Lower only the affected points. Keep the original height until
      // the last building covering this rail has been restored.
      for (int i = 0; i < t.nrail; ++i) {
        auto &points = rails[t.rail0 + i].p;
        for (int k = 0; k < (int)points.size(); ++k) {
          vec3 &p = points[k];
          const auto key = std::make_pair(i, k);
          auto old = t.lostRails.find(key);
          const float y = old == t.lostRails.end() ? p.y : old->second.height;
          if (y <= w.base + 1.6f || w.inset({p.x, p.z}) <= -2.2f) continue;
          auto &lost = t.lostRails[key];
          lost.height = y;
          lost.houses.insert(src);
          p.y = -1e6f;
        }
      }
      build(t, src, w.solids());
      return;
    }
    Solid &s = sol[t.sol0 + src];
    if (!t.whole.count(src)) t.whole[src] = s;
    const Solid was = t.whole[src];
    for (size_t i = 0; i < t.bits.size(); i++)
      if (t.bits[i].src == src) {
        scrap(t.bits[i]);
        t.bits.erase(t.bits.begin() + i);
        break;
      }
    std::vector<Breach> br;
    for (const Breach &b : hurt)
      if (b.tile == t.id && b.src == src) br.push_back(b);
    if (br.empty()) {
      s = was;
      t.whole.erase(src);
      return;
    }
    s.y0 = 1e6f;
    s.ya = s.yb = -1e6f;
    Ruin u;
    u.lay(was, br[0].n, br[0].seed);
    for (const Breach &b : br) u.hit(b);
    build(t, src, u.solids(br));
  }
  void build(Tile &t, int src, const std::vector<Solid> &q) {
    Tile::Run r{src, sSol.take((int)q.size()), (int)q.size()};
    if (sSol.top > (int)sol.size()) sol.resize(sSol.top);
    mark.resize(sol.size(), 0);
    for (int i = 0; i < r.n; i++) {
      Solid &o = sol[r.a + i] = q[i];
      o.tile = t.id;
      o.src = src;
      enlist(r.a + i);
    }
    t.bits.push_back(r);
  }
  void stale(Tile &t) {  // its pictures no longer show what there is
    if (t.rev == t.made) t.since = gTime;
    std::lock_guard<std::mutex> l(hurtMx);
    t.rev++;
  }
  int srcOf(int i) const {
    if (i < 0 || i >= (int)sol.size() || sol[i].tile < 0 || sol[i].prop >= 0) return -1;
    return sol[i].src >= 0 ? sol[i].src : i - tile[sol[i].tile]->sol0;
  }
  static bool flattened(const Tile &t, int src) {
    if (t.felled.empty()) return false;
    const Kit::Part *q = partOf(t, src);
    if (!q) return false;
    auto down = t.felled.lower_bound(q->s0);
    return down != t.felled.end() && *down < q->s1;
  }
  // Within the walls of a house that has been opened up?
  bool gutted(vec3 e) const {
    for (const Breach &b : hurt)
      if (const Tile &t = *tile[b.tile]; t.state == Tile::LIVE)
        if (const Kit::Part *q = partOf(t, b.src); q && e.y < q->y1 && within(q->p, {e.x, e.z})) return true;
    return false;
  }
  // The house that solid i is, or was before it had holes in it.
  const Solid *house(int i) const {
    const int k = srcOf(i);
    if (k < 0) return nullptr;
    const Tile &t = *tile[sol[i].tile];
    if (t.state != Tile::LIVE || k >= t.nsol || flattened(t, k)) return nullptr;
    auto w = t.whole.find(k);
    const Solid *s = w != t.whole.end() ? &w->second : &sol[t.sol0 + k];
    return Ruin::fits(*s) ? s : nullptr;
  }
  // Where exactly a hole would come if one were made there now, or false when that is not possible. b says which kind and how large.
  bool measure(Breach &b, vec3 p, vec3 n, int i) const {
    const Solid *s = house(i);
    if (!s) return false;
    b.tile = sol[i].tile;
    b.src = srcOf(i);
    int had = 0;
    vec3 front{0, 0, 0};
    uint32_t sd = b.seed;
    for (const Breach &o : hurt)
      if (o.tile == b.tile && o.src == b.src && !had++) front = o.n, sd = o.seed;
    return had < HOUSE_MAX && site(b, *s, p, n, front, sd);
  }
  // Opens the wall, floor or roof that solid i shows at p, looking along n. Returns false when nothing gives way there.
  bool breach(vec3 p, vec3 n, int i, float r, int kind, vec3 col, uint8_t mat, uint32_t seed, Breach *made = nullptr) {
    Breach b;
    b.kind = kind;
    b.r = r;
    b.seed = seed ? seed : 1;
    b.col = col;
    b.mat = mat;
    b.t = gTime;
    if (!measure(b, p, n, i)) return false;
    Tile &t = *tile[b.tile];
    const int src = b.src;
    // Make room before adding the hit. Mending the wall we just struck would close the new opening too.
    while ((int)hurt.size() >= HURT_MAX) {
      auto old = std::find_if(hurt.begin(), hurt.end(), [&](const Breach &o) {
        if (o.tile == b.tile && (o.src == src || sameHouse(t, o.src, src))) return false;
        // A scheduled collapse replaces its holes with one ruin. Keep that space reserved.
        const Tile &u = *tile[o.tile];
        return u.doom.empty() || !sameHouse(u, o.src, u.doom.front().b.src);
      });
      if (old == hurt.end()) return false;
      mend(old->tile, old->src);
    }
    {
      std::lock_guard<std::mutex> l(hurtMx);
      hurt.push_back(b);
    }
    refit(t, src);
    stale(t);
    version++;
    if (made) *made = b;
    return true;
  }
  // How near a house is to coming down, 0..1: what has been blown out of it against what holds it up. The lowest storeys carry the rest.
  float strain(const Tile &t, int src) const {
    const Kit::Part *q = partOf(t, src);
    if (!q) return 0;
    const float A = fabsf(polyArea(q->p)), land = CURB;
    if (q->y1 > 34 || A < 40 || A > 760) return 0;
    float s = 0;
    for (const Breach &b : hurt)
      if (b.tile == t.id && b.src >= q->s0 && b.src < q->s1 && b.kind != HK_FELL)
        s += b.kind == HK_SAWN ? .30f : b.r * b.r / 6.2f * (b.level() ? .4f : b.c.y < land + 5 ? 1.f : b.c.y < land + 9 ? .7f : .42f);
    return s / clampf(.65f + A / 130 + q->y1 / 26, 1.9f, 6.f);  // a narrow row house takes three or four rockets down low, a loft building six or seven
  }
  // Brings the house down at the moment `when`, or as soon after it as the workers have broken it up. from: where the last blow landed.
  bool fell(int id, int src, vec3 from, float when, uint32_t seed, int by = -1) {
    Tile &t = *tile[id];
    const Kit::Part *q = partOf(t, src);
    if (!q || t.state != Tile::LIVE || !t.doom.empty()) return false;
    if (flattened(t, src)) return false;
    Doom d;
    int big = src;
    float area = 0;
    for (int k = q->s0; k < q->s1; k++) {
      auto w = t.whole.find(k);
      const Solid &s = w != t.whole.end() ? w->second : sol[t.sol0 + k];
      if (Ruin::fits(s) && s.hx * s.hz > area) area = s.hx * s.hz, big = k;
    }
    for (const Breach &b : hurt)
      if (b.tile == id && b.src >= q->s0 && b.src < q->s1) d.holes.push_back(b), d.b.col = b.col;
    d.b.tile = id;
    d.b.src = big;
    d.b.kind = HK_FELL;
    d.b.seed = seed | 1;
    d.b.t = when;
    d.b.r = 6;
    d.b.c = {0, CURB, 0};
    for (vec2 v : q->p) d.b.c += vec3{v.x, 0, v.y} * (1.f / q->p.size());
    d.b.n = {1, 0, 0};
    d.from = from;
    d.by = by;
    {
      std::lock_guard<std::mutex> l(hurtMx);
      t.doom.push_back(d);
      t.rev++;
    }
    t.due = when;
    return true;
  }
  // Gameplay consumes each collapse once, even if several tiles finish on the same tick
  // or their slabs have already left the shorter replay history.
  struct Collapse {
    float t0, r, h;
    vec3 c, col;
    Poly p;
    int by;
  };
  std::vector<Collapse> pendingCollapses;
  struct Fall {
    float t0;
    std::vector<Slab> s;
  };
  std::vector<Fall> falls;  // the houses that came down lately, in pieces. Kept for the replay
  void down(Tile &t) {      // the moment has come, and the pictures are ready
    const Doom d = t.doom[0];
    const Kit::Part *q = partOf(t, d.b.src);
    {
      std::lock_guard<std::mutex> l(hurtMx);
      hurt.erase(std::remove_if(hurt.begin(), hurt.end(), [&](const Breach &b) { return b.tile == t.id && q && b.src >= q->s0 && b.src < q->s1; }), hurt.end());
      hurt.push_back(d.b);
      hurt.back().t = gTime;
      t.doom.clear();
    }
    refit(t, d.b.src);
    const float radius = q ? sqrtf(fabsf(polyArea(q->p)) / PI) : 6;
    pendingCollapses.push_back({gTime, radius, q ? q->y1 : 12.f, d.b.c, d.b.col, q ? q->p : Poly{}, d.by});
    Fall f;
    f.t0 = gTime;
    f.s = std::move(t.slabs);
    t.slabs.clear();
    for (Slab &s : f.s) {
      s.g.commit(s.m);
      s.m = Cooked();
    }
    falls.push_back(std::move(f));
    if (falls.size() > 3) freeFall(0);
  }
  void freeFall(size_t i) {
    for (Slab &s : falls[i].s) s.g.free();
    falls.erase(falls.begin() + i);
  }
  void mend(int id, int src) {  // the oldest ruin is built up again, whole
    {
      std::lock_guard<std::mutex> l(hurtMx);
      hurt.erase(std::remove_if(hurt.begin(), hurt.end(), [&](const Breach &b) { return b.tile == id && b.src == src; }), hurt.end());
    }
    Tile &t = *tile[id];
    if (t.state == Tile::LIVE) refit(t, src);
    stale(t);
    version++;
  }
  void restore(std::vector<Breach> all) {  // a saved game, or a new one: everything that was broken before is whole, and what the save knows of is broken
    pendingCollapses.clear();
    while (!falls.empty()) freeFall(0);
    for (auto &p : tile) {
      Tile &t = *p;
      for (Tile::Old &o : t.old) {
        o.mesh.free();
        o.glass.free();
      }
      t.old.clear();
      t.due = -9;
      if (t.redo) t.obsolete = true;
      if (!t.doom.empty()) {
        std::lock_guard<std::mutex> l(hurtMx);
        t.doom.clear();
        t.rev++;
      }
    }
    std::vector<std::pair<int, int>> was;
    for (const Breach &b : hurt)
      if (std::find(was.begin(), was.end(), std::make_pair(b.tile, b.src)) == was.end()) was.push_back({b.tile, b.src});
    for (auto &q : was) mend(q.first, q.second);
    for (const Breach &b : all) {
      if (b.tile < 0 || b.tile >= (int)tile.size() || b.src < 0) continue;
      Tile &t = *tile[b.tile];
      {
        std::lock_guard<std::mutex> l(hurtMx);
        hurt.push_back(b);
      }
      if (t.state == Tile::LIVE) refit(t, b.src);
      stale(t);
    }
    version++;
  }
  // Fits a hole to the wall it is made in: straight onto it, clear of the corners, and ending at a floor or an inner wall where it nearly does so anyway.
  static bool site(Breach &b, const Solid &s, vec3 p, vec3 n, vec3 front, uint32_t seed) {
    const Poly q = Ruin::plan(s);
    const bool saw = b.kind == HK_SAWN;
    b.c = p;
    int edge = -1;
    if (fabsf(n.y) < .7f)
      for (size_t e = 0; e < q.size(); e++) {
        const vec2 d = norm(q[(e + 1) % q.size()] - q[e]), o{d.y, -d.x};
        if (dot(o, norm(vec2{n.x, n.z})) > .8f && fabsf(dot(vec2{p.x, p.z} - q[e], o)) < .6f) edge = (int)e;
      }
    if (edge >= 0) {
      const vec2 A = q[edge], d = norm(q[(edge + 1) % q.size()] - A), o{d.y, -d.x};
      const float off = dot(vec2{p.x, p.z} - A, o);
      b.n = {o.x, 0, o.y};
      b.c = p - b.n * off;
    }
    Ruin u;
    u.lay(s, dot(front, front) > 0 ? front : edge >= 0 ? b.n : n, seed);  // front: how the house was divided the first time
    const float want = saw ? .66f : b.r * 1.2f, low = u.lv[0], top = u.lv[u.ns];
    if (fabsf(n.y) > .7f) {
      if (saw) return false;
      int k = -1;
      for (int j = 1; j <= u.ns; j++)
        if (fabsf(p.y - (n.y > 0 ? u.lv[j] : u.lv[j] - (j < u.ns ? Ruin::DECK : Ruin::DECK))) < .8f) k = j;
      if (k < 1 || !u.inside({p.x, p.z}, 1.1f)) return false;
      b.n = {0, 1, 0};
      b.c.y = u.lv[k];
      b.r = std::min(b.r, 1.9f);
      const vec3 U = b.U(), V = b.V();
      auto room = [&](vec3 d) {
        float x = 0;
        while (x < b.r * 1.3f && u.inside({b.c.x + d.x * x, b.c.z + d.z * x}, .45f)) x += .1f;
        return std::max(.3f, x);
      };
      b.lf = room(-U);
      b.rt = room(U);
      b.dn = room(-V);
      b.up = room(V);
      return true;
    }
    const int k = u.storey(b.c.y);
    const float fl = u.lv[k], ce = u.lv[k + 1] - Ruin::DECK;
    if (edge < 0) {  // a wall inside: which one
      const float a = (dot(vec2{p.x, p.z}, u.u) - u.u0) / u.du, c = (dot(vec2{p.x, p.z}, u.w) - u.w0) / u.dw;
      const vec2 m = norm(vec2{n.x, n.z});
      const bool across = fabsf(dot(m, u.u)) > .7f;
      const float g = across ? a : c, w = across ? u.du : u.dw;
      if (fabsf(g - roundf(g)) * w > .4f || roundf(g) < 1 || roundf(g) > (across ? u.nu : u.nw) - 1) return false;
      const vec2 ax = across ? u.u : u.w;
      const float at = (across ? u.u0 : u.w0) + roundf(g) * w;
      b.in = true;
      b.n = vec3{ax.x, 0, ax.y} * (dot(m, ax) > 0 ? 1.f : -1.f);
      b.c = p + vec3{ax.x, 0, ax.y} * (at - dot(vec2{p.x, p.z}, ax));
      b.r = std::min(b.r, 1.7f);
    }
    if (saw) b.c.y = fl + 1.10f;
    const vec3 U = b.U();
    const vec2 U2{U.x, U.z}, c{b.c.x, b.c.z};
    // sideways: the corners of the house, then the inner walls
    float side[2];
    for (int e = 0; e < 2; e++) {
      const vec2 d = U2 * (e ? 1.f : -1.f);
      float lim = 1e9f;
      for (size_t j = 0; j < q.size(); j++) {
        const vec2 g = norm(q[(j + 1) % q.size()] - q[j]), o{g.y, -g.x};
        const float v = dot(d, o);
        if (v > .05f) lim = std::min(lim, dot(q[j] - c, o) / v);
      }
      lim -= Ruin::WALL + .06f;
      if (lim < (saw ? .3f : .5f)) return false;
      const bool across = fabsf(dot(d, u.u)) > .9f;
      if (across || fabsf(dot(d, u.w)) > .9f) {
        const vec2 ax = across ? u.u : u.w;
        const float w = across ? u.du : u.dw, o = dot(c, ax) - (across ? u.u0 : u.w0), sg = dot(d, ax);
        const int cnt = across ? u.nu : u.nw;
        for (int j = 1; j < cnt; j++) {
          const float x = (j * w - o) * sg;
          if (x > .45f && want - x > -.05f && (b.in || want - x < .85f)) lim = std::min(lim, x - .10f);
        }
      }
      side[e] = lim;
    }
    b.lf = side[0];
    b.rt = side[1];
    // down and up
    const float d = b.c.y - fl, over = b.r * 1.2f - d;
    if (saw || b.in || k == 0 || (over > -.35f && over < .9f)) {
      b.dn = std::max(.05f, d - .012f);
      b.foot = saw || over > -.35f;
    } else
      b.dn = b.c.y - low - .012f;
    const float head = ce - b.c.y, past = b.r * 1.2f - head;
    if (saw)
      b.up = std::min(1.12f, head - .05f);
    else if (b.in || k == u.ns - 1 || past < .9f)
      b.up = head - (k == u.ns - 1 && !b.in ? .25f : .02f);
    else
      b.up = top - .7f - b.c.y;
    return b.up > .2f;
  }
  // Sends hit tiles to the workers and takes their new pictures back. The old one is kept for as long as a replay may want it.
  void repaint(bool all) {
    bool any = false;
    for (size_t i = falls.size(); i-- > 0;)
      if (!hold && gTime - falls[i].t0 > 45) freeFall(i);
    for (auto &p : tile) {
      Tile &t = *p;
      while (!t.old.empty() && (t.old.size() > 4 || (!hold && gTime - t.old[0].until > 40))) {
        t.old[0].mesh.free();
        t.old[0].glass.free();
        t.old.erase(t.old.begin());
      }
      const bool ready = t.redo == 2;
      if (ready && (t.obsolete || (!t.doom.empty() && t.redoNear && t.slabs.empty()))) {
        // A far-only worker owns cf. A concurrent streamed load owns cm and cg.
        t.obsolete = false;
        t.cf = Cooked();
        if (t.redoNear) {
          t.cm = t.cg = Cooked();
          t.skinN = Rind();
          t.slabs.clear();
        }
        t.redo = 0;
      } else if (ready && gTime >= t.due && !hold) {
        t.far.commit(t.cf);
        t.cf = Cooked();
        t.farMade = t.gotFar;
        const bool crash = !t.doom.empty() && t.redoNear && t.state == Tile::LIVE;
        if (crash) down(t);
        if (t.redoNear && t.state == Tile::LIVE) {
          t.old.push_back({t.mesh, t.glass, crash ? gTime : t.since});
          t.mesh = GpuMesh();
          t.glass = GpuMesh();
          t.mesh.commit(t.cm);
          t.glass.commit(t.cg);
          t.skin = std::move(t.skinN);
          t.lights = t.lightsN;
          t.emit = t.emitN;
          relist();
          t.made = t.gotFar;
          t.since = gTime;
          version++;
        }
        if (t.redoNear) t.cm = t.cg = Cooked();
        t.redo = 0;
      }
      const int s = t.state;
      if (t.redo == 0 && (s == Tile::LIVE || s == Tile::EMPTY) && t.rev != (s == Tile::LIVE ? std::min(t.made, t.farMade) : t.farMade)) {
        t.redoNear = s == Tile::LIVE;
        t.redo = 1;
        std::lock_guard<std::mutex> l(mx);
        jobs.push_front({&t, true});
        any = true;
      }
    }
    if (any) cv.notify_all();
    (void)all;
  }
  // What a ray runs into between here and best metres on: the very surface that is drawn there.
  bool touch(vec3 o, vec3 d, float best, Touch &q) const {
    const Rind::Tri *f = nullptr;
    const vec3 e = o + d * best;
    for (auto &t : tile) {
      if (t->state != Tile::LIVE || t->skin.tri.empty()) continue;
      const float m = 4;
      if (std::max(o.x, e.x) < t->x0 - m || std::min(o.x, e.x) > t->x1 + m || std::max(o.z, e.z) < t->z0 - m || std::min(o.z, e.z) > t->z1 + m) continue;
      if (const Rind::Tri *h = t->skin.hit(o, d, best)) f = h;
    }
    if (!f) return false;
    q.p = o + d * best;
    q.n = norm(cross(f->b - f->a, f->c - f->a));
    if (dot(q.n, d) > 0) q.n = -q.n;
    q.mat = f->mat;
    q.col = {f->col[0] / 255.f, f->col[1] / 255.f, f->col[2] / 255.f};
    return true;
  }

  // ---- workers ----
  bool hold = false;
  std::vector<std::thread> pool;
  std::mutex mx;
  std::condition_variable cv;
  std::deque<std::pair<Tile *, bool>> jobs;  // true: only new pictures of it
  bool stop = false;
  int workers = 1;
  void run() {
    for (;;) {
      Tile *t;
      bool again;
      {
        std::unique_lock<std::mutex> l(mx);
        cv.wait(l, [&] { return stop || !jobs.empty(); });
        if (stop) return;
        t = jobs.front().first;
        again = jobs.front().second;
        jobs.pop_front();
      }
      if (again)
        remake(*t);
      else {
        prepare(*t, hurtOf(*t, t->got));
        t->state = Tile::BUILT;
      }
    }
  }
  void shut() {
    {
      std::lock_guard<std::mutex> l(mx);
      stop = true;
    }
    cv.notify_all();
    for (auto &t : pool) t.join();
    pool.clear();
  }
  ~World() { shut(); }  // whichever way the program ends

  void init(const std::function<void(float)> &show) {  // show: told now and then how far it has come
    gMap.build();
    gAtlas.begin();
    {
      Kit k;
      k.paintProps();
      k.paintShops();
      k.paintCity();
      k.paintWest();
      k.paintEast();
      k.paintJersey();
    }
    CarSigns::paint();
    LawSigns::paint();
    paintBikes();
    paintPlaces();
    gAtlas.finish();
    show(.56f);
    cell.resize(GX * GZ);
    rcell.resize(GX * GZ);
    for (int i = 0; i < PR_COUNT; i++) {
      proto[i].protoProp(i);
      proto[i].edges();
      if (!proto[i].mesh.i.empty()) propMesh[i].upload(proto[i].mesh);
      if (!proto[i].glass.i.empty()) propGlass[i].upload(proto[i].glass);
      if (i < PR_TREE_A || i > PR_TREE_C) continue;
      Mesh part[2];
      const Mesh &m = proto[i].mesh;
      for (size_t k = 0; k + 2 < m.i.size(); k += 3) {
        float top = -1;
        for (int e = 0; e < 3; e++) top = std::max(top, m.v[m.i[k + e]].p.y);
        Mesh &o = part[top < .06f];
        for (int e = 0; e < 3; e++) {
          Vtx v = m.v[m.i[k + e]];
          if (top > .06f && v.p.y < .06f) v.p.y = .58f;  // the cut
          o.i.push_back((uint32_t)o.v.size());
          o.v.push_back(v);
        }
      }
      MB b(&part[0]);
      b.st = S(0xc79a5c, M_WOOD, .8f);
      b.cyl({0, .575f, 0}, {0, .60f, 0}, .128f, .128f, 9);
      felled[i - PR_TREE_A].upload(part[0]);
      if (!part[1].i.empty()) pit[i - PR_TREE_A].upload(part[1]);
    }
    listTiles();
    const int n = (int)tile.size(), PART = 90;  // a part at a time, so that the next one finds the memory of the last
    for (int a = 0; a < n; a += PART) {
      std::vector<Cooked> far(std::min(PART, n - a));
      inParallel((int)far.size(), [&](int i) {
        Kit k;
        buildFar(*tile[a + i], k);
        far[i] = cook(k.mesh, 128);
      });
      for (size_t i = 0; i < far.size(); i++)
        if (!far[i].i.empty()) tile[a + i]->far.commit(far[i]);
      show(.56f + .16f * std::min(n, a + PART) / n);
    }
    workers = std::max(2, std::min(6, (int)std::thread::hardware_concurrency() - 3));
    for (int i = 0; i < workers; i++) pool.emplace_back([this] { run(); });
  }
  // Keeps the right tiles loaded around p; v lets it look ahead. Call once per frame. With block set it finishes everything in range before returning.
  void stream(vec3 p, vec3 v, bool block = false, const vec3 *afterCut = nullptr) {
    // At a title cut, skip distant tiles which would fade straight back out before the shot has settled.
    auto wanted = [&](const Tile &t) { return t.d < NEAR_R && (!afterCut || t.dist(*afterCut) <= DROP_R); };
    std::vector<Tile *> want, ready;
    const vec3 q = p + v * 1.6f;
    const bool ahead = p.x != q.x || p.z != q.z;
    for (;;) {
      want.clear();
      ready.clear();
      int busy = 0;
      for (auto &t : tile) {
        if (t->kind == TK_WATER) continue;
        t->d = t->dist(p);
        if (ahead) t->d = std::min(t->d, t->dist(q));
        int s = t->state;
        if (s == Tile::QUEUED) busy++;
        if (s == Tile::LIVE) {
          const bool out = t->d > DROP_R && !hold && t->redo != 1 && t->doom.empty();
          if (out != t->going) {
            t->going = out;
            t->swap = gTime - std::max(0.f, SWAP - (gTime - t->swap));
          }
          if (out && (block || gTime - t->swap >= SWAP)) drop(*t);
        }
        if (s == Tile::EMPTY && wanted(*t)) want.push_back(t.get());
      }
      const int count = block ? (int)want.size() : std::min((int)want.size(), workers + 1 - busy);
      if (count > 0) {
        std::sort(want.begin(), want.end(), [](Tile *a, Tile *b) { return a->d < b->d; });
        {
          std::lock_guard<std::mutex> l(mx);
          for (int i = 0; i < count; i++) {
            want[i]->state = Tile::QUEUED;
            jobs.push_back({want[i], false});
          }
        }
        if (count == 1) cv.notify_one();
        else cv.notify_all();
      }
      int done = 0;
      bool gap = false;
      for (auto &t : tile)
        if (t->state == Tile::BUILT) ready.push_back(t.get());
      std::sort(ready.begin(), ready.end(), [](Tile *a, Tile *b) { return a->d < b->d; });
      for (Tile *t : ready) {
        if (!block && done && t->d > 12) break;
        commit(*t);
        if (!block) t->swap = gTime;
        done++;
      }
      for (auto &t : tile)
        if (t->state != Tile::LIVE && t->kind != TK_WATER) gap |= block ? wanted(*t) : t->d < 1;
      if (!gap) {
        repaint(block);
        return;
      }
      std::this_thread::sleep_for(std::chrono::milliseconds(1));  // the ground under the player must exist before the next step
    }
  }
  // Hands this frame's static geometry and props to the renderer.
  void draw(vec3 eye, vec3 fwd) {
    R.statics.clear();
    R.glassy.clear();
    R.fades.clear();
    for (auto &t : tile) {
      if (t->state == Tile::LIVE) {
        const GpuMesh *mesh = &t->mesh, *glass = &t->glass;
        for (const Tile::Old &o : t->old)
          if (gTime < o.until) {  // a replay of the time before the blow
            mesh = &o.mesh;
            glass = &o.glass;
            break;
          }
        R.statics.push_back(mesh);
        if (float k = (gTime - t->swap) / SWAP; k < 1 && t->far.n) {
          k = t->going ? 1 - sat(k) : sat(k);
          R.fades.push_back({mesh, k, false});
          R.fades.push_back({&t->far, k, true});
        }
        if (glass->n) R.glassy.push_back(glass);
      } else if (t->far.n)
        R.statics.push_back(&t->far);
      if (t->state != Tile::LIVE) continue;
      if (gEnv.lamps())
        for (auto &l : t->lights)
          if (len(l.p - eye) < l.r + 160) R.light(l.p, l.c * (gEnv.night() * .5f), l.r, l.d, l.cone);
      for (int i = t->prop0; i < t->prop0 + t->nprop; i++) {
        const Prop &q = props[i];
        if (q.broken && gTime >= q.brokenAt) continue;
        vec3 d = q.p - eye;
        float L = len(d);
        if (L > 145 || (PROPS[q.kind].h < 1.6f && L > 75) || (dot(d, fwd) < -30)) continue;
        mat4 X = mAt(q.p, q.yaw);
        if (propMesh[q.kind].n) R.inst(&propMesh[q.kind], X);
        if (propGlass[q.kind].n) R.inst(&propGlass[q.kind], X);
        if (q.kind == PR_LAMP && gEnv.lamps()) R.lamp(xform(X, {2.32f, 7.7f, 0}));
      }
    }
    for (const Fall &f : falls)
      if (gTime >= f.t0 && gTime < f.t0 + 12)
        for (const Slab &s : f.s) {
          mat4 X;
          if (s.g.n && s.pose(gTime - f.t0, X)) R.inst(&s.g, X);
        }
    if (gEnv.lamps())
      for (auto &e : emit)
        if (e.kind == 6) R.lamp(e.p);
    R.statVer = version;
  }
};
static World W;
// ---- what just happened ------------------------------------------------------
// Systems tell each other things through this list. Events raised during one tick can be read by everyone until the end of the next.
enum EvType {
  EV_CRASH,
  EV_PED_HIT,
  EV_PED_SCARED,
  EV_SHOT,
  EV_PUNCH,
  EV_JACK,
  EV_ENTER,
  EV_EXIT,
  EV_HORN,
  EV_PROP,
  EV_WRECKED,
  EV_EXPLODE,
  EV_TRICK,
  EV_BAIL,
  EV_WASTED,
  EV_BUSTED,
  EV_SPLASH,
  EV_NEARMISS,
  EV_AIR,
  EV_CASH,
  EV_COP_HIT,
  EV_COLLAPSE,
  EV_WALL
};
struct Event {
  int type;
  vec3 p;
  float mag;
  int who, by;
  vec3 wallNormal{};
};  // who: vehicle, pedestrian or prop index; by: 0 the player, -1 nobody in particular, else a DriverKind. mag: closing speed, points, seconds or dollars as
    // fits the type
struct EventBus {
  std::vector<Event> now, last;
  void push(int t, vec3 p, float mag = 0, int who = -1, int by = -1) {
    if (now.size() < 256) now.push_back({t, p, mag, who, by});
  }
  void flip() {
    last.swap(now);
    now.clear();
  }
};  // read `last`
static EventBus gEvents;

// After dark: pools of warm light under the lantern posts nearest the camera. The posts are baked into the tiles; each leaves an emitter of kind 5 at its bell.
static void lanternLights(vec3 eye) {
  if (!gEnv.lamps()) return;
  std::vector<std::pair<float, vec3>> v;
  for (auto &e : W.emit)
    if (e.kind == 5) {
      float d = len(e.p - eye);
      if (d < 75) v.push_back({d, e.p});
    }
  size_t n = std::min<size_t>(v.size(), 12);
  std::partial_sort(v.begin(), v.begin() + n, v.end(), [](auto &a, auto &b) { return a.first < b.first; });
  for (size_t i = 0; i < n; i++) R.light(v[i].second, vec3{1.f, .80f, .52f} * (2.2f * smooth(75, 55, v[i].first)), 13);
}
