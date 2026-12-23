// ============================================================================
//  5. THE WORLD
//     The city is cut into tiles. Worker threads build a tile's mesh, solids,
//     grindable edges and props with a Kit; the World keeps the tiles around
//     the player loaded and answers every question about the ground and walls.
// ============================================================================

enum Surf { SF_ASPHALT, SF_CONCRETE, SF_WOOD, SF_METAL, SF_BRICK, SF_GRASS, SF_DIRT, SF_WATER };
enum SolidType { SOL_BOX, SOL_WEDGE, SOL_QUARTER, SOL_CYL, SOL_POLY };
struct Solid {
  SolidType t;
  float cx, cz, hx, hz, cs, sn, y0, ya, yb, R;
  int surf;
  bool thin;
  int prop = -1, np = 0;
  vec2 pt[6];  // wedge/quarter rise along local +x from ya to yb. poly: convex outline pt[0..np) around (cx, cz), wound so the inside is on the left of each
               // edge in (x, z). prop: index into World::prop, or -1
  int tile = -1, src = -1;
  float G = 0, F = 0;  // tile: whose it is. src: a piece of a wrecked house, counted as Breach::src. G: top of the lowest storey, F: height of the others, both 0
                       // when nobody said; G below 0: this one does not give way
  float edge(float u, float v,
             vec2 *n = nullptr) const {  // poly only: signed distance to the outline, negative inside, and the outward normal of the nearest side
    float d = -1e9f;
    for (int i = 0; i < np; i++) {
      vec2 a = pt[i], e = norm(pt[(i + 1) % np] - a), o{e.y, -e.x};
      float q = (u - a.x) * o.x + (v - a.y) * o.y;
      if (q > d) {
        d = q;
        if (n) *n = o;
      }
    }
    return d;
  }
  bool local(float x, float z, float &u, float &v, float pad = 0) const {
    float dx = x - cx, dz = z - cz;
    if (t == SOL_POLY) {
      u = dx;
      v = dz;
      return fabsf(dx) <= hx + pad && fabsf(dz) <= hz + pad && edge(u, v) <= pad;
    }
    u = dx * cs + dz * sn;
    v = -dx * sn + dz * cs;
    if (t == SOL_CYL) return u * u + v * v <= (hx + pad) * (hx + pad);
    return fabsf(u) <= hx + pad && fabsf(v) <= hz + pad;
  }
  float top(float u, float *slope = nullptr) const {
    if (t == SOL_BOX || t == SOL_CYL || t == SOL_POLY) {
      if (slope) *slope = 0;
      return yb;
    }
    float s = clampf(u + hx, 0, 2 * hx), H = yb - ya;
    if (t == SOL_WEDGE) {
      if (slope) *slope = H / (2 * hx);
      return ya + H * s / (2 * hx);
    }
    float q = sqrtf(std::max(R * R - s * s, 1e-4f));
    if (slope) *slope = s / q;
    return ya + R - q;
  }
  vec2 reach() const {
    return t == SOL_CYL ? vec2{hx, hx} : t == SOL_POLY ? vec2{hx, hz} : vec2{fabsf(cs) * hx + fabsf(sn) * hz, fabsf(sn) * hx + fabsf(cs) * hz};
  }  // half extents on the map
  // Pushes a circle at (x, z) out of the footprint. Returns false when it does not touch.
  bool push(float x, float z, float r, vec2 &w) const {
    float u, v;
    if (!local(x, z, u, v, r)) return false;
    vec2 p{0, 0};
    if (t == SOL_POLY) {
      vec2 n;
      float d = edge(u, v, &n);
      w = n * (r - d);
      return true;
    }
    if (t == SOL_CYL) {
      float l = sqrtf(u * u + v * v);
      if (l < 1e-4f)
        p = {r + hx, 0};
      else {
        float k = (hx + r - l) / l;
        p = {u * k, v * k};
      }
    } else {
      float cu = clampf(u, -hx, hx), cv = clampf(v, -hz, hz), du = u - cu, dv = v - cv, l = sqrtf(du * du + dv * dv);
      if (l > 1e-5f) {
        if (l >= r) return false;
        float k = (r - l) / l;
        p = {du * k, dv * k};
      } else {
        float px = hx - fabsf(u), pz = hz - fabsf(v);
        if (t != SOL_BOX) px = u > 0 ? px : 1e9f;
        if (px < pz)
          p = {sgn(u) * (px + r), 0};
        else
          p = {0, sgn(v) * (pz + r)};
      }  // centre is inside: leave through the nearest face
    }
    w = {p.x * cs - p.y * sn, p.x * sn + p.y * cs};
    return true;
  }
  // Entry distance of a ray, or best when it misses.
  float hit(vec3 o, vec3 d, float best) const {
    float ox = o.x - cx, oz = o.z - cz, t0 = 0, t1 = best;
    auto slab = [&](float p, float q, float a, float b) {
      if (fabsf(q) < 1e-6f) {
        if (p < a || p > b) t1 = -1;
        return;
      }
      float x = (a - p) / q, y = (b - p) / q;
      if (x > y) std::swap(x, y);
      t0 = std::max(t0, x);
      t1 = std::min(t1, y);
    };
    slab(o.y, d.y, y0, std::max(ya, yb));
    if (t == SOL_POLY) {
      for (int i = 0; i < np && t0 <= t1; i++) {
        vec2 a = pt[i], e = norm(pt[(i + 1) % np] - a), n{e.y, -e.x};
        float p = (ox - a.x) * n.x + (oz - a.y) * n.y, q = d.x * n.x + d.z * n.y;
        if (fabsf(q) < 1e-7f) {
          if (p > 0) return best;
        } else if (q < 0)
          t0 = std::max(t0, -p / q);
        else
          t1 = std::min(t1, -p / q);
      }
      return t0 <= t1 && t0 < best ? t0 : best;
    }
    float u = ox * cs + oz * sn, v = -ox * sn + oz * cs, du = d.x * cs + d.z * sn, dv = -d.x * sn + d.z * cs, h = t == SOL_CYL ? hx : hz;
    slab(u, du, -hx, hx);
    slab(v, dv, -h, h);
    if (t0 > t1 || t0 >= best) return best;
    if (t == SOL_WEDGE || t == SOL_QUARTER) {
      for (int i = 0; i <= 12; i++) {
        float q = lerp(t0, t1, i / 12.f);
        if (o.y + d.y * q < top(u + du * q) - .02f) return std::min(best, q);
      }
      return best;
    }
    return t0;
  }
};
struct Rail {
  std::vector<vec3> p;
  std::vector<float> d;
  bool closed = false;
  int surf = SF_METAL;
  const char *name = nullptr;
  float total = 0;
  int side = 0;
  float in = .3f;  // side: which side (+1 right of p0->p1) has a top surface; in: how far onto it the edge still catches a board
  void finish() {
    if (closed) p.push_back(p[0]);
    d.assign(p.size(), 0);
    for (size_t i = 1; i < p.size(); i++) d[i] = d[i - 1] + len(p[i] - p[i - 1]);
    total = d.back();
  }
  vec3 at(float s, vec3 *dir = nullptr) const {
    if (closed) {
      s = fmodf(s, total);
      if (s < 0) s += total;
    } else
      s = clampf(s, 0, total);
    size_t i = 1;
    while (i + 1 < p.size() && d[i] < s) i++;
    vec3 v = p[i] - p[i - 1];
    float L = d[i] - d[i - 1];
    if (dir) *dir = norm(v);
    return p[i - 1] + v * (L > 0 ? (s - d[i - 1]) / L : 0);
  }
};
struct Ground {
  float y;
  vec3 n;
  int surf;
  int id;
};  // id: solid index, or -1 for the land itself
struct Emitter {
  int kind;
  vec3 p;
};  // 0 hydrant, 1 fountain, 2 steam, 3 food cart smoke, 4 plain fountain plume, 5 lantern, 6 street lamp bulb
struct Shop {
  const char *name, *sub;
  unsigned bg, fg, trim;
  const char *font;
  int awning;
  const char *neon;
  unsigned neonCol;
};

// Street furniture that repeats is drawn as instances and can be knocked flying. The prototypes are built at the origin, facing +x, once at start-up.
enum PropKind {
  PR_LAMP,
  PR_SIGNAL,
  PR_HYDRANT,
  PR_MAILBOX,
  PR_NEWSBOX,
  PR_TRASH,
  PR_PHONE,
  PR_METER,
  PR_CONE,
  PR_SAWHORSE,
  PR_BENCH,
  PR_TREE_A,
  PR_TREE_B,
  PR_TREE_C,
  PR_SHELTER,
  PR_DUMPSTER,
  PR_JERSEY,
  PR_BIKERACK,
  PR_HOTDOG,
  PR_AFRAME,
  PR_GARBAGE,
  PR_SIGNPOST,
  PR_SIGNAL_B,
  PR_SIGPOLE,
  PR_NEWS2,
  PR_NEWS3,
  PR_NEWS4,
  PR_SHED,
  PR_NEWSSTAND,
  PR_CART,
  PR_PLANTER,
  PR_TOLLARM,
  PR_COUNT
};
struct Prop {
  int kind;
  vec3 p;
  float yaw;
  bool broken = false;
  float brokenAt = 0;
  int sol0 = 0, nsol = 0, rail0 = 0, nrail = 0;
};
struct PropDef {
  const char *name;
  float mass, r, h;
  bool solid;
};  // mass in kg; 0 = will not move. r, h: rough radius and height
static const PropDef PROPS[PR_COUNT] = {{"LAMP POST", 90, .12f, 7.2f, true}, {"SIGNAL", 120, .14f, 5, true},     {"HYDRANT", 80, .2f, .8f, true},
                                        {"MAILBOX", 70, .3f, 1.3f, true},    {"NEWS BOX", 28, .28f, 1.1f, true}, {"TRASH CAN", 18, .33f, .95f, true},
                                        {"PAY PHONE", 60, .4f, 2.1f, true},  {"METER", 14, .08f, 1.4f, true},    {"CONE", 3, .18f, .7f, true},
                                        {"BARRICADE", 12, .6f, 1.1f, true},  {"BENCH", 55, .9f, .9f, true},      {"TREE", 0, .2f, 7, true},
                                        {"TREE", 0, .2f, 7, true},           {"TREE", 0, .2f, 7, true},          {"BUS SHELTER", 0, 1.8f, 2.6f, true},
                                        {"DUMPSTER", 400, 1.2f, 1.4f, true}, {"BARRIER", 0, 2, .85f, true},      {"BIKE RACK", 40, 1, .9f, true},
                                        {"FOOD CART", 180, 1, 2.2f, true},   {"SIGN BOARD", 9, .4f, 1, true},    {"GARBAGE", 20, .6f, .6f, false},
                                        {"SIGN POST", 16, .06f, 2.6f, true}, {"SIGNAL", 120, .14f, 5, true},     {"SIGNAL", 70, .1f, 3.6f, true},
                                        {"NEWS BOX", 28, .28f, 1.1f, true},  {"NEWS BOX", 28, .28f, 1.1f, true}, {"NEWS BOX", 28, .28f, 1.1f, true},
                                        {"SCAFFOLD", 160, 1.6f, 3.5f, true}, {"NEWSSTAND", 0, 2, 2.6f, true},    {"FOOD CART", 260, 1.2f, 2.3f, true},
                                        {"PLANTER", 90, .5f, 1.1f, true},    {"TOLL ARM", 9, 1.6f, 1.2f, true}};
