#pragma once
// hands and weapons as he sees them himself. Part of the single translation unit gridlock.cpp: order matters, see there.
// ============================================================================
//  HANDS AND WEAPONS IN FIRST PERSON
// ============================================================================
// Two frames are used. The camera's: x forward, y up, z right, the eye in the origin, metres. A weapon's: x along the barrel, y up, z right, the middle of the
// grip in the origin. Everything is put together afresh for every picture from pieces that are modelled once.
struct Viewmodel {
  // ---- hands ----
  // Left hand, wrist in the origin: x along the fingers, y off the back of the hand, z on the thumb side. The right one is its mirror image.
  enum Pose { P_TRIGGER, P_SUPPORT, P_UNDER, P_FIST, P_CLUB, P_N };
  static constexpr float BEND[P_N][4][3] = {// index, middle, ring, little finger: the three joints, radians
                                          {{.42f, .62f, .30f}, {.96f, 1.32f, .58f}, {1.00f, 1.34f, .58f}, {1.04f, 1.36f, .58f}},
                                          {{.62f, 1.05f, .45f}, {.70f, 1.10f, .50f}, {.74f, 1.12f, .52f}, {.80f, 1.12f, .55f}},
                                          {{.92f, 1.02f, .45f}, {.95f, 1.06f, .48f}, {.98f, 1.08f, .48f}, {1.02f, 1.10f, .50f}},
                                          {{1.42f, 1.62f, .85f}, {1.45f, 1.62f, .85f}, {1.48f, 1.62f, .85f}, {1.50f, 1.62f, .85f}},
                                          {{1.05f, 1.35f, .65f}, {1.08f, 1.38f, .65f}, {1.10f, 1.40f, .65f}, {1.14f, 1.40f, .65f}}};
  // the thumb: out of its ball, two joints
  static constexpr vec3 THUMB[P_N][5] = {{{.012f, -.004f, .020f}, {.028f, -.027f, .036f}, {.044f, -.050f, .042f}, {.066f, -.066f, .040f}, {.088f, -.076f, .035f}},
                                   {{.012f, -.004f, .020f}, {.036f, -.010f, .040f}, {.058f, -.019f, .049f}, {.083f, -.024f, .050f}, {.105f, -.024f, .047f}},
                                   {{.012f, -.004f, .020f}, {.024f, -.016f, .038f}, {.035f, -.035f, .045f}, {.047f, -.056f, .042f}, {.060f, -.072f, .031f}},
                                   {{.012f, -.004f, .020f}, {.034f, -.018f, .034f}, {.056f, -.034f, .034f}, {.074f, -.043f, .018f}, {.084f, -.045f, .001f}},
                                   {{.012f, -.004f, .020f}, {.034f, -.020f, .036f}, {.055f, -.037f, .036f}, {.074f, -.048f, .024f}, {.086f, -.052f, .008f}}};
  static const Mesh &hand(int pose) {
    static Mesh M[P_N];
    Mesh &o = M[pose];
    if (!o.v.empty()) return o;
    static const float LEN[4][3] = {{.045f, .027f, .022f}, {.049f, .031f, .023f}, {.045f, .029f, .023f}, {.036f, .021f, .020f}}, THICK[4] = {.0092f, .0096f, .0091f, .0080f},
                       BASE[4][3] = {{.086f, .000f, .0290f}, {.090f, .0025f, .0095f}, {.086f, .0015f, -.0100f}, {.077f, -.0025f, -.0275f}};
    MB b(&o);
    auto ring = [](vec3 c, vec3 d, float w, float t, float s = 1) {
      vec3 n = norm(vec3{-d.y, d.x, 0});
      return Ring{c, {0, 0, w}, n * t, slot(C_SKIN, s)};
    };
    const vec3 X{1, 0, 0};
    Ring palm[] = {ring({-.010f, 0, 0}, X, .0262f, .0188f), ring({-.004f, 0, 0}, X, .0268f, .0185f), ring({.004f, .000f, .000f}, X, .0285f, .0180f),
                   ring({.026f, -.001f, .001f}, X, .0350f, .0185f), ring({.050f, .000f, .001f}, X, .0395f, .0175f), ring({.072f, .000f, .000f}, X, .0410f, .0150f),
                   ring({.088f, -.002f, -.001f}, X, .0385f, .0110f, .97f), ring({.096f, -.004f, -.001f}, X, .0330f, .0060f, .92f)};
    b.loft(palm, 8, 20, true, .82f);
    b.st = S(slot(C_SKIN));
    b.ball({.030f, -.010f, .019f}, {.032f, .0135f, .0165f}, 14, 9);    // ball of the thumb
    b.ball({.030f, -.010f, -.020f}, {.034f, .0105f, .0150f}, 12, 8);  // and of the little finger
    if (pose == P_FIST || pose == P_CLUB) {  // what the curled fingers hold
      b.st = S(slot(C_SKIN, .80f));
      b.ball({.078f, -.026f, 0}, {.024f, .019f, .034f}, 14, 9);
    }
    for (int i = 0; i < 4; i++) {
      vec3 c{BASE[i][0], BASE[i][1], BASE[i][2]};
      const float r = THICK[i], side = (1.5f - i) * (pose == P_FIST || pose == P_CLUB ? -.015f : .035f);
      b.st = S(slot(C_SKIN, 1.02f));
      b.ball(c + vec3{-.003f, .0045f, 0}, {.0125f, .0075f, .0088f}, 12, 8);  // knuckle
      std::vector<Ring> g;
      float A = 0;
      auto put = [&](float k, float s = 1) { g.push_back(ring(c, {cosf(A), -sinf(A), side}, r * k, r * k * 1.03f, s)); };
      auto walk = [&](float l) { c += norm(vec3{cosf(A), -sinf(A), side}) * l; };
      c += vec3{-.012f, -.002f, 0};
      put(1.0f);
      walk(.012f);
      for (int j = 0; j < 3; j++) {
        const float w = 1 - .085f * j, bend = BEND[pose][i][j];
        for (int h = 0; h < 3; h++) {
          A += bend / 3;
          put(w * (h == 1 ? 1.07f : 1.04f), h == 1 ? .95f : .985f);
          walk(.0024f);
        }
        const float l = LEN[i][j] - .0072f;
        walk(l * .35f);
        put(w * .98f);
        walk(l * .45f);
        put(w * .95f);
        walk(l * .20f);
        if (j == 2) {
          put(w * .84f);
          const vec3 d = norm(vec3{cosf(A), -sinf(A), side}), up = norm(vec3{sinf(A), cosf(A), 0});
          const vec3 at = c + up * (r * .56f) - d * .003f;
          walk(.0030f);
          put(w * .60f);
          walk(.0018f);
          put(w * .22f);
          b.loft(g.data(), (int)g.size(), 14);
          mat4 was = b.X;
          b.X = frame(d, up, cross(d, up), at);  // nail
          b.st = S(slot(C_TIP));
          b.ball({0, 0, 0}, {.0066f, .0022f, r * .62f}, 10, 6);
          b.X = was;
        }
      }
    }
    const vec3 *t = THUMB[pose];
    std::vector<Ring> g;
    const int N = 14;
    vec3 nail, nd, nu;
    for (int k = 0; k <= N; k++) {
      const float u = 4.f * k / N;
      const int s = std::min(3, (int)u);
      const float f = u - s;
      const vec3 a = t[std::max(0, s - 1)], p = t[s], q = t[s + 1], e = t[std::min(4, s + 2)];
      const vec3 c = (p * 2.f + (q - a) * f + (a * 2.f - p * 5.f + q * 4.f - e) * (f * f) + (p * 3.f - a - q * 3.f + e) * (f * f * f)) * .5f;
      const vec3 d = norm((q - a) + (a * 2.f - p * 5.f + q * 4.f - e) * (2 * f) + (p * 3.f - a - q * 3.f + e) * (3 * f * f));
      const float r = lerp(.0140f, .0098f, sat(u / 2.2f)) * (k == N ? .30f : k == N - 1 ? .78f : 1) * (fabsf(u - 2.1f) < .25f ? 1.06f : 1);
      const vec3 n = norm(cross(d, vec3{0, 1, 0})), m = cross(n, d);
      g.push_back({c, n * r, m * r * .92f, slot(C_SKIN, fabsf(u - 2.1f) < .2f ? .96f : 1)});
      if (k == N - 2) nail = c + m * (r * .60f), nd = d, nu = m;
    }
    b.loft(g.data(), (int)g.size(), 14);
    b.X = frame(nd, nu, cross(nd, nu), nail);
    b.st = S(slot(C_TIP));
    b.ball({0, 0, 0}, {.0080f, .0026f, .0066f}, 10, 6);
    return o;
  }

  // ---- weapons, in pieces ----
  enum Part { PISTOL, SLIDE, PMAG, SMG, SMAG, BOLT, RIFLE, RMAG, BAT, PARTS };
  Mesh part[PARTS];
  void model() {
    const Finish steel = S(0x3a3d44, M_METAL, .36f, 0, .55f), worn = S(0x5c6068, M_METAL, .28f, 0, .7f), poly = S(0x222327, M_PLAIN, .55f), dark = S(0x050506, M_PLAIN, .8f),
                 paint = S(0xe9ead8, M_PLAIN, .5f, .10f), brass = S(0xb98a3e, M_METAL, .3f, 0, .8f);
    // a bar with the outline p (x, y), counterclockwise, z from -w to w, its rim bevelled by e
    auto plate = [](MB &b, std::vector<vec2> p, float w, float e) {
      const int n = (int)p.size();
      vec2 m{0, 0};
      for (vec2 q : p) m = m + q * (1.f / n);
      std::vector<vec2> in(n);
      for (int i = 0; i < n; i++) {
        const vec2 d = norm(p[(i + 1) % n] - p[i]), c = norm(p[i] - p[(i + n - 1) % n]), a{-d.y, d.x}, k{-c.y, c.x};
        const vec2 h = norm(a + k);
        in[i] = p[i] + h * (e / std::max(.5f, h.x * a.x + h.y * a.y));
      }
      for (int i = 0; i < n; i++) {
        const int j = (i + 1) % n;
        b.quad({p[i].x, p[i].y, w - e}, {p[j].x, p[j].y, w - e}, {p[j].x, p[j].y, -w + e}, {p[i].x, p[i].y, -w + e});
        const Finish was = b.st;
        if (was.mat == M_METAL) b.st.col = lerp(was.col, vec3{.62f, .62f, .60f}, .42f), b.st.rough = .26f;  // edges are rubbed bright
        b.quad({in[i].x, in[i].y, w}, {in[j].x, in[j].y, w}, {p[j].x, p[j].y, w - e}, {p[i].x, p[i].y, w - e});
        b.quad({p[i].x, p[i].y, -w + e}, {p[j].x, p[j].y, -w + e}, {in[j].x, in[j].y, -w}, {in[i].x, in[i].y, -w});
        b.st = was;
        b.quad({m.x, m.y, w}, {in[i].x, in[i].y, w}, {in[j].x, in[j].y, w}, {m.x, m.y, w});
        b.quad({m.x, m.y, -w}, {in[j].x, in[j].y, -w}, {in[i].x, in[i].y, -w}, {m.x, m.y, -w});
      }
    };
    auto grip = [&](MB &b, vec3 top, vec3 end, float fore, float half) {
      Ring g[7];
      const vec3 d = norm(end - top), f = norm(cross(vec3{0, 0, 1}, d) * -1.f);
      for (int i = 0; i < 7; i++) {
        const float u = i / 6.f, swell = 1 + .07f * sinf(u * PI * 1.2f) - .04f * u;
        g[i] = {lerp(top, end, u), f * (fore * swell), {0, 0, half * swell}, poly.col, poly.mat, poly.rough};
      }
      b.loft(g, 7, 22, true, .62f);
    };
    {  // a service pistol of the nineties: steel slide, aluminium frame, plastic grips
      MB b(&part[PISTOL]);
      grip(b, {-.004f, .030f, 0}, {-.026f, -.056f, 0}, .0245f, .0150f);
      b.st = steel;
      plate(b, {{-.046f, .030f}, {-.026f, .022f}, {.028f, .022f}, {.040f, .027f}, {.116f, .030f}, {.120f, .034f}, {.120f, .044f}, {-.050f, .044f}, {-.056f, .038f}}, .0125f, .0022f);
      plate(b, {{-.040f, .024f}, {-.030f, .012f}, {-.020f, .012f}, {-.020f, .026f}}, .0105f, .003f);  // beaver tail
      b.st = worn;
      b.tube({{.026f, .024f, 0}, {.030f, .004f, 0}, {.040f, -.006f, 0}, {.056f, -.008f, 0}, {.068f, -.002f, 0}, {.073f, .012f, 0}, {.074f, .029f, 0}}, .0032f, 8);
      b.st = S(0x2b2d32, M_METAL, .3f, 0, .6f);
      b.tube({{.040f, .024f, 0}, {.044f, .012f, 0}, {.043f, .003f, 0}, {.047f, -.002f, 0}}, .0030f, 8);  // trigger
      b.st = steel;
      b.roundBox({.006f, .038f, .0134f}, {.012f, .0025f, .0014f}, .0008f);  // slide stop, safety, magazine catch
      b.roundBox({-.036f, .039f, -.0136f}, {.008f, .0028f, .0014f}, .0008f);
      b.cyl({.020f, .016f, -.0135f}, {.020f, .016f, -.0165f}, .0036f, .0034f, 12);
      b.cyl({.052f, .037f, -.0120f}, {.052f, .037f, -.0134f}, .0034f, .0034f, 12);
      b.st = worn;
      b.roundBox({-.053f, .053f, 0}, {.004f, .008f, .0034f}, .0014f);  // hammer
      b.st = S(0x0c0d0e, M_PLAIN, .75f);
      for (int i = 0; i < 9; i++)
        for (float s : {-1.f, 1.f}) b.box({-.0065f - .0205f * .115f * i, .017f - .0078f * i, s * .0152f}, {.0150f, .0011f, .0006f});  // ribs of the grips
    }
    {
      MB b(&part[SLIDE]);
      b.st = steel;
      plate(b, {{-.054f, .0445f}, {.146f, .0445f}, {.150f, .049f}, {.150f, .066f}, {.143f, .0725f}, {-.046f, .0725f}, {-.054f, .066f}}, .0132f, .0034f);
      b.st = S(0x0d0e10, M_METAL, .5f, 0, .3f);
      for (int i = 0; i < 8; i++)
        for (float s : {-1.f, 1.f}) b.box({-.047f + .0042f * i, .0575f, s * .0130f}, {.0009f, .0098f, .0006f});  // serrations
      b.st = worn;
      b.roundBox({.036f, .0690f, .0060f}, {.018f, .0042f, .0066f}, .0016f);  // barrel in the ejection port
      b.st = dark;
      b.box({.036f, .0605f, .0133f}, {.0185f, .0045f, .0003f});
      b.st = worn;
      b.cyl({.146f, .0590f, 0}, {.1545f, .0590f, 0}, .0074f, .0074f, 20);  // muzzle
      b.st = dark;
      b.cyl({.1540f, .0590f, 0}, {.1548f, .0590f, 0}, .0048f, .0048f, 16);
      b.cyl({.1480f, .0492f, 0}, {.1506f, .0492f, 0}, .0026f, .0026f, 10);
      b.st = steel;
      for (float s : {-1.f, 1.f}) b.roundBox({-.043f, .0758f, s * .0062f}, {.0042f, .0040f, .0036f}, .0007f);  // sights: 3.2 mm of front sight between 5.2 mm of notch
      b.box({-.043f, .0728f, 0}, {.0042f, .0008f, .0080f});
      b.roundBox({.138f, .0757f, 0}, {.0042f, .0041f, .0017f}, .0006f);
      b.st = paint;
      for (float s : {-1.f, 1.f}) b.cyl({-.0472f, .0762f, s * .0062f}, {-.0476f, .0762f, s * .0062f}, .0013f, .0013f, 12);
      b.cyl({.1338f, .0772f, 0}, {.1334f, .0772f, 0}, .0012f, .0012f, 12);
    }
    {
      MB b(&part[PMAG]);  // in the grip; its axis is the grip's
      b.X = mTrans({-.015f, -.012f, 0}) * mQuat(qaxis({0, 0, 1}, -.250f));
      b.st = steel;
      b.roundBox({0, 0, 0}, {.0165f, .050f, .0100f}, .003f);
      b.st = poly;
      b.roundBox({.001f, -.052f, 0}, {.0225f, .0050f, .0142f}, .0024f);
      b.st = brass;
      b.cyl({-.012f, .0535f, 0}, {.013f, .0555f, 0}, .0045f, .0040f, 10);
    }
    {  // a compact submachine gun in 9 mm
      MB b(&part[SMG]);
      grip(b, {.000f, .032f, 0}, {-.020f, -.062f, 0}, .0250f, .0160f);
      b.st = steel;
      plate(b, {{-.105f, .046f}, {-.030f, .040f}, {.030f, .026f}, {.150f, .030f}, {.158f, .046f}, {.158f, .078f}, {.150f, .094f}, {-.100f, .094f}, {-.108f, .084f}}, .0180f, .0050f);
      b.st = worn;
      b.cyl({-.104f, .086f, 0}, {.300f, .086f, 0}, .0155f, .0155f, 22);  // receiver tube
      b.st = poly;
      {
        Ring g[9];
        for (int i = 0; i < 9; i++) {
          const float u = i / 8.f, k = i == 0 || i == 8 ? .84f : i % 2 ? 1.f : .955f;
          g[i] = {{lerp(.160f, .292f, u), .070f, 0}, {0, .0245f * k, 0}, {0, 0, .0210f * k}, poly.col, poly.mat, poly.rough};
        }
        b.loft(g, 9, 22, true, .72f);  // hand guard, ribbed
      }
      b.st = steel;
      b.cyl({.290f, .074f, 0}, {.372f, .074f, 0}, .0082f, .0078f, 18);
      b.cyl({.340f, .074f, 0}, {.385f, .074f, 0}, .0112f, .0112f, 18);
      for (int i = 0; i < 3; i++) b.cyl({.348f + .011f * i, .074f, 0}, {.352f + .011f * i, .074f, 0}, .0121f, .0121f, 18);
      b.st = dark;
      b.cyl({.3846f, .074f, 0}, {.3856f, .074f, 0}, .0056f, .0056f, 14);
      b.st = steel;
      b.roundBox({.306f, .103f, 0}, {.0060f, .014f, .0040f}, .0014f);  // front sight in its hoop
      b.box({.306f, .1185f, 0}, {.0022f, .0085f, .0012f});
      {
        std::vector<vec3> h;
        for (int i = 0; i <= 18; i++) h.push_back({.306f, .1270f + .0112f * sinf(-1.2f + i * (PI + 2.4f) / 18), .0112f * cosf(-1.2f + i * (PI + 2.4f) / 18)});
        b.tube(h, .0015f, 7);
      }
      b.roundBox({-.062f, .104f, 0}, {.014f, .006f, .0105f}, .002f);  // rear sight: an aperture
      {
        std::vector<vec3> h;
        for (int i = 0; i <= 20; i++) h.push_back({-.062f, .1270f + .0088f * cosf(i * TAU / 20), .0088f * sinf(i * TAU / 20)});
        b.tube(h, .0019f, 7);
        b.box({-.062f, .1140f, 0}, {.0030f, .0045f, .0032f});
      }
      b.st = paint;
      b.cyl({.3034f, .1262f, 0}, {.3030f, .1262f, 0}, .0009f, .0009f, 10);
      b.st = dark;
      b.box({.075f, .072f, .0182f}, {.028f, .0070f, .0004f});  // ejection port
      b.st = worn;
      b.tube({{.026f, .030f, 0}, {.030f, .006f, 0}, {.042f, -.005f, 0}, {.060f, -.006f, 0}, {.073f, .003f, 0}, {.077f, .028f, 0}}, .0032f, 8);
      b.tube({{.040f, .028f, 0}, {.045f, .014f, 0}, {.044f, .005f, 0}, {.048f, .000f, 0}}, .0031f, 8);
      b.st = steel;
      plate(b, {{.092f, .032f}, {.094f, .008f}, {.134f, .004f}, {.142f, .032f}}, .0150f, .003f);  // magazine well
      b.cyl({.004f, .048f, -.0178f}, {.004f, .048f, -.0215f}, .0058f, .0054f, 16);
      b.roundBox({.012f, .046f, -.0215f}, {.010f, .0024f, .0014f}, .0008f);  // selector
      for (float s : {-1.f, 1.f}) b.cyl({-.105f, .060f, s * .013f}, {-.215f, .060f, s * .013f}, .0042f, .0042f, 10);  // stock, pushed in
      b.roundBox({-.220f, .046f, 0}, {.0070f, .036f, .0190f}, .004f);
      for (float s : {-1.f, 1.f}) {  // pressed ribs, pins and screws of the receiver
        b.st = steel;
        b.roundBox({-.045f, .070f, s * .0180f}, {.046f, .0030f, .0016f}, .0014f);
        b.roundBox({-.045f, .058f, s * .0180f}, {.046f, .0030f, .0016f}, .0014f);
        b.roundBox({.122f, .050f, s * .0180f}, {.026f, .0026f, .0014f}, .0012f);
        b.st = worn;
        for (vec2 q : {vec2{-.092f, .052f}, vec2{.024f, .040f}, vec2{.066f, .040f}, vec2{.148f, .066f}, vec2{-.092f, .084f}}) b.cyl({q.x, q.y, s * .0176f}, {q.x, q.y, s * .0192f}, .0032f, .0028f, 14);
        b.st = dark;
        for (vec2 q : {vec2{-.092f, .052f}, vec2{.148f, .066f}}) b.box({q.x, q.y, s * .0192f}, {.0024f, .0004f, .0002f});
        for (int i = 0; i < 5; i++) b.cyl({.186f + .021f * i, .070f, s * .0200f}, {.186f + .021f * i, .070f, s * .0214f}, .0036f, .0036f, 12);  // air holes of the hand guard
      }
      b.st = worn;
      b.tube({{-.108f, .062f, -.019f}, {-.116f, .060f, -.029f}, {-.108f, .052f, -.033f}}, .0016f, 6);
    }
    {
      MB b(&part[RIFLE]);
      grip(b,{0,.032f,0},{-.020f,-.062f,0},.025f,.016f);
      b.st=S(0x475043,M_PLAIN,.74f);
      b.roundBox({.143f,.047f,0},{.215f,.025f,.025f},.009f);
      b.roundBox({-.144f,.046f,0},{.102f,.031f,.024f},.01f);
      b.st=steel;
      b.cyl({-.09f,.079f,0},{.745f,.079f,0},.018f,.010f,24);
      b.cyl({.68f,.079f,0},{.756f,.079f,0},.016f,.016f,20);
      b.roundBox({.04f,.082f,0},{.125f,.022f,.021f},.005f);
      for (int i=0;i<11;i++) b.box({.173f+.015f*i,.052f,0},{.003f,.014f,.0254f});
      b.st=worn;
      for(float x:{-.012f,.108f}) {
        b.box({x,.123f,0},{.012f,.017f,.020f});
        b.cyl({x-.01f,.153f,0},{x+.01f,.153f,0},.025f,.025f,30);
      }
      b.st=dark;
      b.cyl({-.104f,.153f,0},{.174f,.153f,0},.021f,.021f,32);
      b.cyl({.14f,.153f,0},{.219f,.153f,0},.021f,.039f,32);
      b.cyl({-.135f,.153f,0},{-.044f,.153f,0},.036f,.029f,32);
      b.cyl({.058f,.158f,0},{.058f,.19f,0},.017f,.017f,24);
      b.cyl({.058f,.153f,0},{.058f,.153f,.04f},.016f,.016f,24);
      for(int i=0;i<6;i++) {
        float x=-.13f+i*.006f;
        b.cyl({x,.153f,0},{x+.003f,.153f,0},.0368f,.0368f,32);
      }
      b.st=S(0x153648,M_METAL,.075f,0,.84f);
      b.cyl({-.136f,.153f,0},{-.135f,.153f,0},.029f,.029f,36);
      MB mag(&part[RMAG]); mag.st=steel;
      mag.roundBox({.092f,.002f,0},{.035f,.038f,.014f},.005f);
    }
    {
      MB b(&part[SMAG]);  // thirty rounds, curved forward
      std::vector<Ring> g;
      for (int i = 0; i <= 12; i++) {
        const float u = i / 12.f, a = u * .34f;
        const vec3 c{.115f + .030f * u * u, .030f - .170f * u, 0};
        g.push_back({c, vec3{cosf(a), sinf(a), 0} * (.0160f * (i % 3 == 1 ? 1.035f : 1)), {0, 0, .0104f * (i % 3 == 1 ? 1.06f : 1)}, steel.col, steel.mat, steel.rough});
      }
      b.loft(g.data(), 13, 18, true, .5f);
      b.X = mTrans({.146f, -.143f, 0}) * mQuat(qaxis({0, 0, 1}, .34f));
      b.st = poly;
      b.roundBox({0, 0, 0}, {.0195f, .0045f, .0130f}, .002f);
    }
    {
      MB b(&part[BOLT]);  // cocking handle on the left of the tube
      b.st = worn;
      b.cyl({.235f, .086f, -.010f}, {.235f, .090f, -.040f}, .0046f, .0052f, 14);
      b.ball({.235f, .0902f, -.041f}, {.0056f, .0056f, .0040f}, 12, 8);
    }
    {
      MB b(&part[BAT]);  // along x, the hand in the origin
      Ring w[] = {{{-.135f, 0, 0}, {0, .0185f, 0}, {0, 0, .0185f}, rgb(0x3a2a1c)}, {{-.118f, 0, 0}, {0, .0145f, 0}, {0, 0, .0145f}, rgb(0x2a2422)},
                  {{.12f, 0, 0}, {0, .0145f, 0}, {0, 0, .0145f}, rgb(0x2a2422)},   {{.125f, 0, 0}, {0, .0148f, 0}, {0, 0, .0148f}, rgb(0xc09a5e)},
                  {{.26f, 0, 0}, {0, .0185f, 0}, {0, 0, .0185f}, rgb(0xc8a468)},   {{.40f, 0, 0}, {0, .0250f, 0}, {0, 0, .0250f}, rgb(0xcaa668)},
                  {{.62f, 0, 0}, {0, .0325f, 0}, {0, 0, .0325f}, rgb(0xcfae72)},   {{.70f, 0, 0}, {0, .0310f, 0}, {0, 0, .0310f}, rgb(0xcfae72)},
                  {{.715f, 0, 0}, {0, .0130f, 0}, {0, 0, .0130f}, rgb(0xcfae72)}};
      for (auto &q : w) q.mat = M_PLAIN, q.rough = .42f;
      b.loft(w, 9, 20);
      b.st = S(0x17130f, M_CLOTH, .9f);
      for (int i = 0; i < 13; i++) b.cyl({-.110f + i * .0175f, 0, 0}, {-.0985f + i * .0175f, 0, 0}, .0154f, .0154f, 14, false);  // tape
    }
  }
  // The weapon that has no pictures: scratched steel and grained plastic, laid on from the nearest side.
  void wear() {
    for (int p : {SMG, SMAG, BOLT, RIFLE, RMAG})
      for (Vtx &v : part[p].v) {
        if (v.m[2]) continue;  // glows
        const vec3 a{fabsf(v.n.x), fabsf(v.n.y), fabsf(v.n.z)};
        v.uv = (a.z >= a.x && a.z >= a.y ? vec2{v.p.x, v.p.y} : a.y >= a.x ? vec2{v.p.x, v.p.z} : vec2{v.p.z, v.p.y}) * 14.f;
        v.m[2] = v.m[0] == M_METAL ? 11 : 12;
        v.m[0] = M_PERSON;
        v.m[3] = 0;
      }
  }
  static void add(Mesh &o, const Mesh &t, const mat4 &X) {
    const uint32_t b = (uint32_t)o.v.size();
    o.v.reserve(b + t.v.size());
    for (Vtx q : t.v) {
      q.p = xform(X, q.p);
      q.n = xdir(X, q.n);
      o.v.push_back(q);
    }
    o.i.reserve(o.i.size() + t.i.size());
    for (uint32_t i : t.i) o.i.push_back(b + i);
  }

  // ---- arms ----
  // From the wrist back to an elbow that hangs down and out. Too far away for the arm, the shoulder comes along: nobody sees it.
  void arm(MB &b, vec3 wrist, vec3 hx, vec3 hz, float side) {
    const Look &L = player.look;
    const float U = .30f, F = .265f;
    vec3 sh{-.10f, -.25f, .19f * side}, d = wrist - sh;
    float l = len(d);
    if (l > U + F - .01f) sh += d * ((l - U - F + .01f) / l), d = wrist - sh, l = len(d);
    const float a = (U * U - F * F + l * l) / (2 * l), h = sqrtf(std::max(0.f, U * U - a * a));
    const vec3 n = d / l, pole = norm(projPlane(vec3{-.25f, -.85f, .55f * side}, n)), el = sh + n * a + pole * h;
    const vec3 f = norm(wrist - el), u = norm(projPlane({0, 1, 0}, f)), s = cross(f, u);
    std::vector<Ring> g;
    const Finish skin = S(L.skin * .86f, M_SKIN, .5f);
    // the bare wrist: starts in line with the hand and ends in line with the arm
    const vec3 w0 = wrist + hx * .004f, w1 = wrist - f * .10f, c0 = w0 - hx * .040f, c1 = w1 + f * .035f;
    if (dot(hz, s) < 0) hz = hz * -1.f;
    for (int i = 0; i <= 9; i++) {
      const float t = i / 9.f, q = 1 - t;
      const vec3 c = w0 * (q * q * q) + c0 * (3 * q * q * t) + c1 * (3 * q * t * t) + w1 * (t * t * t), d = norm(lerp(hx, f, smooth(0, .8f, t)));
      const vec3 wide = norm(projPlane(lerp(hz, s, smooth(0, .9f, t)), d));
      const float r = lerp(.0268f, .0310f, t);
      g.push_back({c, wide * r, cross(wide, d) * (r * lerp(.69f, .92f, t)), skin.col, M_SKIN, skin.rough});
    }
    b.loft(g.data(), (int)g.size(), 18);
    g.clear();
    const float s0 = .052f;
    for (int i = 0; i <= 16; i++) {  // sleeve: a cuff, folds that bunch towards it
      const float t = i / 16.f, x = s0 + (F + .02f - s0) * t;
      const float fold = i < 3 ? 0 : .0022f * sinf(i * 2.4f + side) * (1.2f - t);
      const float r = lerp(.0385f, .0560f, powf(t, .8f)) + fold - (i == 0 ? .0030f : 0);
      const vec3 c = wrist - f * x - vec3{0, .004f + .004f * t, 0} + s * (fold * .8f);
      g.push_back({c, s * r * 1.04f, u * r, L.top * (i < 3 ? .86f : i % 5 == 4 ? .90f : 1), M_CLOTH, .88f});
    }
    b.loft(g.data(), (int)g.size(), 22, false);
    g = {{wrist - f * s0, s * .0360f, u * .0345f, L.top * .5f, M_CLOTH, .9f}, {wrist - f * (s0 + .012f), s * .0300f, u * .0285f, L.top * .22f, M_CLOTH, .9f}};
    b.loft(g.data(), 2, 22, false);
    b.st = S(L.top, M_CLOTH, .88f);
    b.cyl(el, sh, .058f, .066f, 14);
    b.ball(el, {.059f, .059f, .059f}, 14, 9);
  }
  struct Grip {
    vec3 w, x, y;  // wrist, along the fingers, off the back of the hand
  };
  static Grip grip(vec3 w, vec3 x, vec3 y) {
    x = norm(x);
    return {w, x, norm(projPlane(y, x))};
  }
  static Grip mix(const Grip &a, const Grip &b, float k) { return grip(lerp(a.w, b.w, k), lerp(a.x, b.x, k), lerp(a.y, b.y, k)); }
  static Grip put(const mat4 &X, const Grip &g) { return {xform(X, g.w), xdir(X, g.x), xdir(X, g.y)}; }
  void hold(MB &b, const Grip &g, int pose, float side) {
    if (!gBodies.body.empty()) {
      const float U = .29f, F = .265f;  // the elbow hangs down and out; too far away for the arm, the shoulder comes along: nobody sees it
      const vec3 w = g.w - g.x * .024f;  // the joint lies deeper than the crease of the skin
      vec3 sh{-.10f, -.25f, .19f * side}, d = w - sh;
      float l = len(d);
      if (l > U + F - .01f) sh += d * ((l - U - F + .01f) / l), d = w - sh, l = len(d);
      const float a = (U * U - F * F + l * l) / (2 * l);
      const vec3 n = d / l, el = sh + n * a + norm(projPlane(vec3{-.25f, -.85f, .55f * side}, n)) * sqrtf(std::max(0.f, U * U - a * a));
      return gBodies.arm(*b.out, player.look, player.look.top, side > 0, sh, el, w, {g.x, g.y, cross(g.x, g.y) * (side > 0 ? -1.f : 1.f)}, BEND[pose], THUMB[pose]);
    }
    static Finish pal[C_N];
    const Look &L = player.look;
    pal[C_SKIN] = S(L.skin * .86f, M_SKIN, .5f);
    pal[C_TIP] = S(lerp(L.skin, vec3{.80f, .56f, .50f}, .45f), M_SKIN, .32f);
    const float k = 1.0f;
    stamp(b, hand(pose), frame(g.x, g.y, cross(g.x, g.y) * (side > 0 ? -1.f : 1.f), g.w, k), pal);
    arm(b, g.w, g.x, cross(g.x, g.y), side);
  }

  // ---- movement ----
  int shown = WP_FISTS;
  float up = 0, sprint = 0, guard = 0, air = 0, t = 0, slideT = 0, side_ = 0, fore = 0;
  vec3 sway, swayV, push, pushV, turn, turnV;  // springs: behind the view, and thrown by the shots
  unsigned seenDischarge=0;
  struct Brass {
    vec3 p,v;
    float age=10, spin=0, length=0;
    int bounces=0;
  } brass[28];
  unsigned nextBrass=0;
  void animateCases(float dt) {
    for(auto &c:brass) if(c.age<3.6f){
      c.age+=dt;
      if(c.bounces>=3) continue;
      c.v.y-=9.81f*dt;
      c.p+=c.v*dt;
      c.spin+=dt*(c.bounces?10:29);
      if(c.v.y>=0) continue;
      float y=W.ground(c.p.x,c.p.z,c.p.y+.19f).y+.005f;
      if(c.p.y<y){
        c.p.y=y;
        c.v=vec3{c.v.x*.57f,-c.v.y*.39f,c.v.z*.65f};
        if(++c.bounces==3 || c.v.y<.34f) c.bounces=3;
      }
    }
  }
  void drawCases(MB &b,vec3 eye) const {
    for(const auto &c:brass) if(c.age<3.6f && dot(c.p-eye,c.p-eye)<100){
      float a=c.spin,s=c.bounces==3?0.f:.9f*sinf(a);
      vec3 axis=norm(vec3{cosf(a*.31f),s,sinf(a*.31f)});
      vec3 h=axis*(c.length*.5f);
      b.st=S(0xc29a51,M_METAL,.24f);
      b.cyl(c.p-h,c.p+h,.0049f,.0047f,8);
      b.st=S(0xe4c680,M_METAL,.23f);
      b.cyl(c.p-h,c.p-h+axis*.002f,.0054f,.0054f,8);
      b.st=S(0x302515,M_PLAIN,.7f);
      b.cyl(c.p+h,c.p+h+axis*.0003f,.0038f,.0038f,8);
    }
  }
  float yaw0 = 0, pitch0 = 0, shotSeen = 9, flashA = 0;
  static void spring(vec3 &x, vec3 &v, float k, float c, float dt) {
    for (; dt > 0; dt -= .006f) {
      const float h = std::min(dt, .006f);
      v += (x * -k - v * c) * h;
      x += v * h;
    }
  }
  static mat4 rot(float pitch, float yaw, float roll) {  // muzzle up, muzzle to the right, top to the right
    return mQuat(qaxis({0, 1, 0}, -yaw)) * mQuat(qaxis({0, 0, 1}, pitch)) * mQuat(qaxis({1, 0, 0}, roll));
  }
  void draw(const Snap &s, const View &v, bool play, float dt) {
    R.heldOn = false;
    if (!fps.active() || s.mode != PM_FOOT) {
      up = 0;
      shown = hero.weapon;
      return;
    }
    if (part[PISTOL].v.empty()) model(), wear();
    const bool pistol = shown == WP_PISTOL, smg = shown == WP_SMG, rifle = shown == WP_RIFLE, gun = pistol || smg || rifle;
    t += dt;
    // the weapon in hand goes down, the next one comes up
    const bool away = shown != hero.weapon || player.act == Player::A_CLIMB || player.act == Player::A_VAULT || player.act == Player::A_FENCE || !play || !fps.inside;
    up = away ? std::max(0.f, up - dt * 8.5f) : std::min(1.f, up + dt * 3.6f);
    if (shown != hero.weapon && up <= 0) shown = hero.weapon;
    guard = player.act == Player::A_HIT ? 1 : std::max(0.f, guard - dt * .45f);
    sprint = damp(sprint, player.sprinting && fps.reloadT <= 0 ? 1 : 0, 9, dt);
    air = damp(air, s.flags & SNF_GROUND ? 0 : clampf(-s.vel.y * .16f, -1, 1), 9, dt);
    const float ads = smooth(0, 1, player.aimW) * (gun ? 1 : 0), bob = fps.bob ? mcam.walk_ : mcam.walk_ * .5f, st = mcam.stride;
    const vec3 rt{-sinf(mcam.yaw), 0, cosf(mcam.yaw)}, fw = yawDir(mcam.yaw);
    side_ = damp(side_, clampf(dot(s.vel, rt) / 5, -1, 1), 7, dt);
    fore = damp(fore, clampf(dot(s.vel, fw) / 5, -1, 1), 7, dt);
    // turning the head: the weapon follows a little late
    if (dt > 0) {
      const float dy = clampf(wrapPi(mcam.yaw - yaw0) / dt, -9, 9), dp = clampf((mcam.pitch - pitch0) / dt, -9, 9);
      yaw0 = mcam.yaw;
      pitch0 = mcam.pitch;
      swayV += vec3{0, dp * .10f, -dy * .10f} * std::min(1.f, dt * 60);
      sway.y = clampf(sway.y, -.035f, .035f);
      sway.z = clampf(sway.z, -.045f, .045f);
      spring(sway, swayV, 120, 19, dt);
    }
    // a shot
    const float sinceShot = seenDischarge!=fps.discharge && fps.restT<.06f && gun && hero.weapon==fps.lastGun ? 0 : shotSeen + dt;
    seenDischarge=fps.discharge;
    if (sinceShot == 0) {
      static Rng q(77);
      const float k = lerp(1.f, .62f, ads);
      pushV.x -= (smg ? 1.15f : 1.75f) * k;
      pushV.y += (smg ? .10f : .35f) * k;
      turnV.x += (smg ? 1.9f : 7.5f) * k;
      turnV.y += fps.impulseSide * (smg ? 1.65f : 1.8f) * k;
      turnV.z += (.33f*q.r(-1,1)-.84f*fps.impulseSide) * (smg ? 2.0f : 2.5f) * k;
      flashA = q.r(0, TAU);
    }
    shotSeen = sinceShot;
    spring(push, pushV, smg ? 420 : 300, smg ? 27 : 22, dt);
    spring(turn, turnV, smg ? 380 : 260, smg ? 25 : 21, dt);

    static Mesh m;
    m.clear();
    MB b(&m);
    const float raise = 1 - smooth(0, 1, up), low = std::max(raise, fps.wall * .85f * (1 - .3f * ads));
    // bob: a lying eight, the lowest points where the feet land
    const float bk = bob * (1 - .90f * ads);
    const vec3 step{0, -.0075f * bk * (1 + .8f * sprint) * cosf(st * 2), .0085f * bk * (1 + 1.4f * sprint) * sinf(st)};
    const vec3 breath{0, .0011f * (1 - .85f * ads) * sinf(t * 1.7f), .0007f * (1 - .85f * ads) * sinf(t * .9f)};
    const vec3 all = step + breath + sway * (1 - .72f * ads) + vec3{-.012f * fore, .020f * air, -.008f * side_} * (1 - .8f * ads);
    if (gun) {
      const bool real = pistol && !gBodies.gun.empty();
      const float sight = rifle ? .153f : real ? tune("sight", .0800f) : pistol ? .0798f : .1270f;
      const vec3 hip = pistol ? vec3{tune("p.x", .400f), tune("p.y", -.150f), tune("p.z", .105f)} : vec3{tune("s.x", .300f), tune("s.y", -.183f), tune("s.z", .105f)},
                 aim = pistol ? vec3{tune("pa.x", .430f), -sight, 0} : vec3{tune("sa.x", .235f), -sight, 0};
      vec3 p = lerp(rifle ? vec3{.375f,-.216f,.133f} : hip, aim, ads) + all + push;
      const float rl = fps.reloadU(), in = smooth(.0f, .16f, rl) * (1 - smooth(.80f, 1.f, rl));
      p += (pistol ? vec3{tune("pr.x", .02f), tune("pr.y", .085f), tune("pr.z", -.035f)} : vec3{tune("sr.x", .13f), tune("sr.y", .062f), tune("sr.z", -.01f)}) * in;
      p += vec3{-.02f, -.018f, -.035f} * sprint;
      p += vec3{-.10f, -.13f, .01f} * low;
      float pitch = turn.x * .10f + tune("hip.pitch", .018f) * (1 - ads) - .34f * sprint * (pistol ? 1.2f : .8f) - (pistol ? .85f : .75f) * low + (pistol ? tune("pr.pitch", .42f) : tune("sr.pitch", .22f)) * in + .05f * air * (1 - ads),
            yaw = turn.y * .05f - tune("hip.yaw", .035f) * (1 - ads) - (pistol ? .35f : .55f) * sprint + (pistol ? tune("pr.yaw", .15f) : tune("sr.yaw", .12f)) * in,
            roll = turn.z * .05f + sway.z * 2.2f * (1 - ads) - .06f * side_ * (1 - ads) - .10f * sprint + (pistol ? tune("pr.roll", .55f) : tune("sr.roll", .46f)) * in + .020f * bk * sinf(st);
      if (fps.bodycam) {
        // Keep the whole grip in one frame. Return to the regular sight line on ADS.
        const float h = (1-ads)*(1-low)*(1-in)*(1-sprint);
        p += vec3{.026f,.018f,-.020f}*h;
        roll -= (.135f + .035f*side_)*h;
        yaw += sway.z*.48f*h;
      }
      const mat4 G = mTrans(p) * rot(pitch, yaw, roll);
      // what moves on it
      const bool open = pistol && fps.mag[WP_PISTOL] == 0 && (rl == 0 || rl < .84f);
      float back = open ? 1 : smooth(.075f, .025f, fabsf(sinceShot - .03f)) * (sinceShot < .1f ? 1 : 0);
      float cock = 0;
      if (smg && fps.reloadT > 0 && fps.dry) cock = smooth(.74f, .81f, rl) * (1 - smooth(.85f, .88f, rl));
      vec3 mo;       // the magazine: falls out, a new one comes up along the same line
      bool mag = true;
      const vec3 axis = pistol ? norm(vec3{-.247f, -.969f, 0}) : norm(vec3{.16f, -.98f, 0});
      if (fps.reloadT > 0) {
        const float fall = std::max(0.f, rl - .15f) * fps.reloadD;
        if (rl < .36f)
          mo = axis * std::min(.6f, .12f * sat(fall / .10f) + 3.2f * fall * fall), mag = fall < .32f;
        else
          mo = axis * (.24f * (1 - smooth(.36f, .54f, rl)) + .030f * (1 - smooth(.55f, .60f, rl)));
      }
      const float pull = player.fireT > 0 && sinceShot < .09f ? 1.f : 0.f;
      if (real) {
        const auto &q = gBodies.gun;
        Bodies::place(m, q[0], G);
        Bodies::place(m, q[1], G * mTrans({-.034f * back, 0, 0}));
        if (mag) Bodies::place(m, q[2], G * mTrans(mo));
        const vec3 ax{-.029f, .0494f, 0}, tr{.0512f, .0400f, 0};
        Bodies::place(m, q[3], G * mTrans(ax) * mQuat(qaxis({0, 0, 1}, .9f * std::max(back, sinceShot < 9 ? 1.f : 0.f))) * mTrans(-ax));
        Bodies::place(m, q[4], G * mTrans(tr) * mQuat(qaxis({0, 0, 1}, -.22f * pull)) * mTrans(-tr));
      } else if (pistol) {
        add(m, part[PISTOL], G);
        add(m, part[SLIDE], G * mTrans({-.034f * back, 0, 0}));
        if (mag) add(m, part[PMAG], G * mTrans(mo));
      } else if (rifle) {
        add(m,part[RIFLE],G);
        add(m,part[BOLT],G*mTrans({-.07f*smooth(.28f,.04f,fabsf(sinceShot-.38f)),0,0}));
        if (mag) add(m,part[RMAG],G*mTrans(mo));
      } else {
        add(m, part[SMG], G);
        add(m, part[BOLT], G * mTrans({-.075f * cock, 0, 0}));
        if (mag) add(m, part[SMAG], G * mTrans(mo));
      }
      // hands, in the weapon's frame
      const Grip right = grip({tune("r.x", pistol ? -.080f : -.084f), tune("r.y", pistol ? .004f : .000f), tune("r.z", pistol ? .021f : .027f)}, {.95f, tune("r.dy", -.24f), tune("r.dz", .19f)}, {-.19f, 0, .98f});
      hold(b, put(G * mTrans({-.0015f * pull, 0, 0}), right), P_TRIGGER, 1);
      const Grip left = pistol ? grip({-.060f, -.022f, -.048f}, {.93f, -.26f, -.02f}, {-.04f, 0, -1}) : grip({.195f, .008f, -.043f}, {.50f, .30f, .81f}, {0, -.94f, .35f}),
                 off = grip({-.10f, -.42f, -.16f}, {.7f, .6f, .3f}, {.1f, -.6f, -.8f}),
                 low_ = pistol ? grip({-.058f, -.112f, -.030f}, {.72f, .62f, .30f}, {.30f, -.55f, -.78f}) : grip({.065f, -.165f, -.040f}, {.70f, .55f, .45f}, {.25f, -.50f, -.83f}),
                 work = pistol ? grip({-.095f, .098f, -.062f}, {.62f, -.22f, .75f}, {.25f, .95f, -.10f}) : grip({.160f, .100f, -.085f}, {.90f, -.10f, .42f}, {.30f, .55f, -.78f});
      Grip l = left;
      int lp = pistol ? P_SUPPORT : P_UNDER;
      if (fps.reloadT > 0) {
        Grip feed = low_;
        feed.w += mo;
        if (rl < .36f)
          l = mix(left, off, smooth(.04f, .26f, rl));
        else if (rl < .64f)
          l = mix(off, feed, smooth(.34f, .44f, rl)), lp = P_UNDER;
        else if (fps.dry) {
          Grip w = work;
          w.w += vec3{pistol ? -.045f * smooth(.78f, .84f, rl) : -.075f * cock, 0, 0};
          l = mix(mix(low_, w, smooth(.64f, .75f, rl)), left, smooth(.87f, .99f, rl));
          lp = rl < .92f ? P_UNDER : lp;
        } else
          l = mix(low_, left, smooth(.68f, .95f, rl)), lp = rl < .8f ? P_UNDER : lp;
      }
      hold(b, put(G, l), lp, -1);
      // where the barrel ends, moved to where the picture of the town shows that spot
      const vec3 mz = xform(G, rifle ? vec3{.756f,.079f,0} : real ? vec3{.178f, .064f, 0} : pistol ? vec3{.160f, .059f, 0} : vec3{.390f, .074f, 0});
      const float vf = lens(ads), k = tanf(v.fov * .5f) / tanf(vf * .5f);
      const vec3 F = norm(v.at - v.eye), Rt = norm(cross(F, {0, 1, 0})), Up = cross(Rt, F);
      fps.muzzle = v.eye + F * mz.x + Up * (mz.y * k) + Rt * (mz.z * k);
      if (sinceShot < .034f) {
        const mat4 Z = mTrans(mz) * rot(pitch, yaw, roll) * mQuat(qaxis({1, 0, 0}, flashA));
        const float z = (pistol ? 1.f : .85f) * lerp(1.f, .55f, ads);
        b.X = Z;
        b.st = S(vec3{1, .82f, .45f}, M_PLAIN, 1, tune("flash", .10f));
        b.ball({.018f * z, 0, 0}, {.034f * z, .017f * z, .017f * z}, 10, 7);
        for (int i = 0; i < 5; i++) {
          const float a = i * TAU / 5;
          spike(b, norm(vec3{.75f, cosf(a), sinf(a)}), .044f * z, .0070f * z);
        }
        spike(b, {1, 0, 0}, .115f * z, .014f * z);
        b.X = mat4();
        R.light(fps.muzzle, vec3{1, .72f, .38f} * tune("flash.light", pistol ? 7.f : 5.f), 7);
      }
      if (sinceShot == 0) {
        fx.burst(fps.muzzle + F*.06f, F*1.6f, 2, .28f, {.72f,.71f,.69f},.10f,.033f,Fx::VAPOUR,-.3f,.7f);
        fx.add(fps.muzzle+F*.037f,F*.55f+Up*.30f+Rt*.08f,.42f+.18f*fps.hot,.018f,.13f,
               {.79f,.79f,.78f},.11f+.09f*fps.hot,Fx::VAPOUR,-.38f,1.75f);
      }
      if (sinceShot == 0) shell(G, F, Up, Rt, v.eye, k, pistol, s.vel);
    } else {  // bare fists, or the bat
      const bool bat = shown == WP_BAT, hitting = player.act == Player::A_HIT;
      const float u = hitting ? sat(player.actT / std::max(.05f, player.actD)) : 0, w = bat ? 1.f : smooth(0, .25f, guard), dn = (1 - w) + raise;
      const vec3 drop = vec3{-.10f, -.24f, 0} * std::min(1.f, dn) + vec3{-.04f, -.05f, 0} * sprint;
      auto jab = [&](float a, float z) { return smooth(0, a, u) * (1 - smooth(a + .04f, z, u)); };
      if (bat) {
        const float wind = smooth(0, .22f, u) * (1 - smooth(.22f, .34f, u)), hit = smooth(.24f, .48f, u) * (1 - smooth(.70f, 1.f, u));
        const vec3 p = vec3{.44f, -.165f, .13f} + all + drop + vec3{-.10f, .10f, .08f} * wind + vec3{.08f, .06f, -.16f} * hit;
        const mat4 B = mTrans(p) * rot(1.02f + .35f * wind - 1.05f * hit - .3f * sprint, -.42f + .75f * wind - 1.15f * hit, .1f);
        if (gBodies.gun.empty())
          add(m, part[BAT], B);
        else
          Bodies::place(m, gBodies.gun[5], B);
        hold(b, put(B, grip({-.012f, -.078f, .034f}, {.10f, 1, -.12f}, {-.25f, .1f, 1})), P_CLUB, 1);
        const vec3 lw = vec3{.33f, -.23f, -.15f} + all + drop - vec3{.03f, .02f, 0} * hit;
        hold(b, grip(lw, {.80f, .42f, .30f}, {-.35f, .55f, -.75f}), P_FIST, -1);
      } else {
        const bool leg = hitting && player.clip == &CL_KICK;
        const float l_ = hitting && player.clip == &CL_JAB ? jab(.30f, .85f) : 0, r_ = hitting && !leg && player.clip != &CL_JAB ? jab(.36f, .9f) : 0,
                    hook = player.clip == &CL_HOOK ? 1.f : 0.f;
        const vec3 R0 = vec3{.27f, -.135f, .125f} + all + drop, L0 = vec3{.33f, -.120f, -.115f} + all * .9f + drop;
        const vec3 R1{.50f, -.045f, .035f - .05f * hook}, L1{.54f, -.040f, -.030f};
        vec3 pr = lerp(R0, R1, r_), pl = lerp(L0, L1, l_);
        pr.z += .10f * hook * sinf(PI * sat(r_)) * .8f;
        hold(b, grip(pr, lerp(vec3{.80f, .52f, -.22f}, vec3{1, .04f, -.10f - .75f * hook}, r_), lerp(vec3{-.42f, .86f, .36f}, vec3{0, 1, .15f}, r_)), P_FIST, 1);
        hold(b, grip(pl, lerp(vec3{.82f, .50f, .20f}, vec3{1, .04f, .08f}, l_), lerp(vec3{-.40f, .86f, -.36f}, vec3{0, 1, -.15f}, l_)), P_FIST, -1);
        if (w <= .01f || up <= .01f) return;
      }
      fps.muzzle = v.eye;
    }
    if (up <= .01f || (rifle && hero.weapon==WP_RIFLE && player.aimW>.72f)) return;
    if (const float o = tune("orbit", 0)) {  // for the pictures of tests/fps.cpp: seen from somewhere else
      const vec3 at{tune("orbit.x", .40f), -.15f, .08f};
      const mat4 X = mTrans({.36f, 0, 0}) * mQuat(qaxis({0, 0, 1}, tune("orbit.up", 0))) * mQuat(qaxis({0, 1, 0}, o)) * mTrans(-at);
      for (Vtx &q : m.v) q.p = xform(X, q.p), q.n = xdir(X, q.n);
    }
    // out into the world: the frame of the camera with its real roll
    const vec3 F = norm(v.at - v.eye);
    vec3 U = v.up;
    if (v.roll != 0) U = qrot(qaxis(F, v.roll), U);
    const vec3 Rt = norm(cross(F, U));
    const mat4 C = frame(F, cross(Rt, F), Rt, v.eye);
    for (Vtx &q : m.v) q.p = xform(C, q.p), q.n = xdir(C, q.n);
    R.held.upload(m, true);
    mat4 P = mPersp(lens(ads), (float)R.W / R.H, .02f, 4);
    for (int c = 0; c < 4; c++) P.m[c * 4 + 2] = P.m[c * 4 + 2] * .04f - .955f * P.m[c * 4 + 3];  // all of it lies in the first few hundredths of the depth: in front of the town
    R.heldP = P;
    R.heldOn = true;
  }
  static float lens(float ads) { return lerp(tune("lens", .92f), tune("lens.ads", .74f), ads); }  // the weapon has a view angle of its own, whatever the player chose
  static void spike(MB &b, vec3 d, float l, float r) {
    const vec3 a = norm(cross(d, fabsf(d.y) < .9f ? vec3{0, 1, 0} : vec3{0, 0, 1})), c = cross(d, a);
    b.st = S(vec3{1, .66f, .25f}, M_PLAIN, 1, tune("flash", .10f));
    for (int i = 0; i < 5; i++) {
      const float p = i * TAU / 5, q = (i + 1) * TAU / 5;
      const vec3 m = d * (l * .3f), u = m + (a * cosf(p) + c * sinf(p)) * r, v = m + (a * cosf(q) + c * sinf(q)) * r;
      b.quad(u, v, d * l, d * l);
      b.quad(v, u, vec3{0, 0, 0}, vec3{0, 0, 0});
    }
  }
  // An empty case, thrown to the right.
  void shell(const mat4 &G, vec3 F, vec3 U, vec3 Rt, vec3 eye, float k, bool pistol, vec3 vel) {
    const vec3 q = xform(G, pistol ? vec3{.030f, .068f, .012f} : vec3{.075f, .074f, .020f}), p = eye + F * q.x + U * (q.y * k) + Rt * (q.z * k);
    static Rng r(5);
    brass[nextBrass++%28]={p,vel+Rt*r.r(1.45f,2.1f)+U*r.r(1.25f,1.85f)-F*r.r(.16f,.48f),0,r.r(0,TAU),hero.weapon==WP_RIFLE?.049f:.019f,0};
  }

  // ---- the cross hairs, drawn over the finished picture ----
  void hairs(const View &v) const {
    const float X = ui.W * .5f, Y = ui.H * .5f, k = ui.H * .5f / tanf(v.fov * .5f), ads = player.aimW;
    const bool gun = hero.weapon >= WP_PISTOL;
    const bool car = hero.mode == PM_CAR;
    const float hidden = car ? (fps.reloadT > 0 ? .7f : 0.f) : std::max({smooth(.25f, .7f, ads), fps.reloadT > 0 ? .75f : 0.f, sat(fps.wall * 1.4f), sprint * .85f, 1 - sat(up * 2)}) * (gun ? 1 : 0), a = 1 - hidden;
    auto bar = [&](float x, float y, float w, float h, float al) {
      ui.rect(x - 1, y - 1, w + 2, h + 2, {0, 0, 0, .38f * al});
      ui.rect(x, y, w, h, {1, 1, 1, .88f * al});
    };
    if (!car && hero.weapon==WP_RIFLE && ads>.72f) {
      // Mask the existing zoomed view. No second camera or render target.
      const float r=Y*.90f;
      const vec4 black{.006f,.009f,.012f,1}, clear{0,0,0,0}, solid{-1,-1,-1,-1};
      const vec2 ctr{X,Y};
      for(int i=0;i<112;i++) {
        const float u=i*TAU/112, v=(i+1)*TAU/112;
        vec2 l{cosf(u),sinf(u)}, h{cosf(v),sinf(v)};
        ui.quad(ctr+l*r,ctr+h*r,ctr+h*(X+Y),ctr+l*(X+Y),solid,black,black);
        ui.quad(ctr+l*r,ctr+h*r,ctr+h*(r*.87f),ctr+l*(r*.87f),solid,black,clear);
      }
      for(float s:{-1.f,1.f}) {
        ui.line({X+s*4,Y},{X+s*r,Y},1.6f,black);
        ui.line({X,Y+s*4},{X,Y+s*r},1.6f,black);
        for(int i=1;i<=5;i++) {
          float d=i*r*.092f*s, l=i%2 ? 4 : 7;
          ui.line({X+d,Y-l},{X+d,Y+l},1.5f,black);
          ui.line({X-l,Y+d},{X+l,Y+d},1.5f,black);
        }
        ui.line({X+s*r*.53f,Y},{X+s*r,Y},6,black);
      }
      ui.rect(X-1.6f,Y-1.6f,3.2f,3.2f,{1,.14f,.06f,1});
    } else if (a > .02f) {
      if (gun) {
        const float g = car ? 7 + player.kick*8 : 3 + k * fps.spread(hero.weapon == WP_SMG, len(flat(hero.v)), player.ground, player.sneaking, ads), L = 8;
        bar(X - g - L, Y - 1, L, 2, a);
        bar(X + g, Y - 1, L, 2, a);
        bar(X - 1, Y - g - L, 2, L, a);
        bar(X - 1, Y + g, 2, L, a);
      }
      bar(X - 1, Y - 1, 2, 2, a * (gun ? .8f : .6f));
    }
    const float h = std::max(1 - fps.hitT / .20f, 1 - fps.killT / .38f);
    if (h > 0) {
      const bool kill = fps.killT < .38f;
      const vec4 c = kill ? vec4{1, .22f, .14f, h} : fps.head ? vec4{1, .78f, .25f, h} : vec4{1, 1, 1, h};
      const float r0 = 6 + 4 * (1 - h), r1 = r0 + (kill ? 10.f : 7.f);
      for (float sx : {-1.f, 1.f})
        for (float sy : {-1.f, 1.f}) {
          const vec2 p{X + sx * r0, Y + sy * r0}, q{X + sx * r1, Y + sy * r1};
          ui.line(p, q, 3.6f, {0, 0, 0, .4f * h});
          ui.line(p, q, 2, c);
        }
    }
  }
};
static Viewmodel viewmodel;
