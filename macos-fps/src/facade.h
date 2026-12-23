// Deferred until contact resolution is over. Never retain a collision index across ticks.
static bool breakFront(const Event &e) {
  const bool ram = e.type == EV_WALL;
  if ((!ram && e.type != EV_EXPLODE) || W.hold || gInside >= 0) return false;
  vec3 source = e.p;
  if (ram) source += e.wallNormal * .85f;
  source.y = std::max(source.y, 1.28f);
  float limit = ram ? 1.16f : 4.65f;
  int hit = -1;
  vec3 point{}, normal{};
  const float radius = ram ? 1.78f : 2.32f;
  const uint32_t seed = 937u + 31u * (uint32_t)W.version;
  for (int i=0; i<(ram ? 1 : 16); ++i) {
    vec3 d=ram ? -e.wallNormal : yawDir(i*PI/8);
    int id=-1;
    float t=W.ray(source,d,limit,true,&id);
    if (t>=limit || t<.025f || !W.house(id)) continue;
    vec3 p=source+d*t;
    if (p.x > -60 && p.x < 15 && p.z > -23 && p.z < -8) continue;
    bool protectedDoor=false;
    for (const auto &room:inter.rooms) if (len(flat(room.door-p))<6) protectedDoor=true;
    if (protectedDoor) continue;
    Breach b;
    b.seed=seed; b.r=radius;
    if (!W.measure(b,p,-d,id) || b.in || !b.foot || std::min(b.lf,b.rt)<.72f) continue;
    bool overlap=false;
    for (const Breach &old:W.hurt) if (len(b.c-old.c)<old.r+b.r) overlap=true;
    if (overlap) continue;
    limit=t; hit=id; point=p; normal=b.n;
  }
  Breach b;
  if (hit<0 || !W.breach(point,normal,hit,radius,HK_BLAST,{.46f,.29f,.22f},M_BRICK,seed,&b)) return false;
  for (int i=-1; i<=1; ++i) {
    vec3 q=b.c+b.n*.35f+b.U()*(i*.52f);
    fx.burst(q,b.n*1.35f,8,1.25f,{.59f,.51f,.43f},.56f,.58f,Fx::VAPOUR,.38f,1.26f);
    fx.burst(q,b.n*2.9f,9,2.4f,b.col,.95f,.092f,Fx::CRUMBS,9.81f,.66f);
  }
  return true;
}
