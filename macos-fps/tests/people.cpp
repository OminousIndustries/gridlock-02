// people gl|metal DIR [name]   portraits: citizens in daylight and at night, near and in the middle distance
#define LOOK_LIBRARY
#include "look.cpp"
int main(int argc, char **argv) {
  if (argc < 3) return 1;
  boot(!strcmp(argv[1], "metal"));
  const std::string dir = argv[2], only = argc > 3 ? argv[3] : "";
  game.in.hit[K_OK] = true, step(2);
  front.sky = 1, gEnv.rate = 0;
  fps.on = true, fps.bob = false, hero.weapon = WP_FISTS;
  player.toFoot({-33, 0, -1}, 0), step(30);
  auto shot = [&](const char *n, float dist, float fan, float hour, int from, float pitch = 0) {
    if (!only.empty() && std::string(n).find(only) == std::string::npos) return;
    gEnv.hour = hour;
    mcam.yaw = 0, mcam.pitch = pitch, step(40);
    int k = 0;
    for (int i = 0; i < NPC_N; i++) {
      auto &q = life.npc[i];
      q.on = k < 7;
      if (!q.on) continue;
      q.look = (from + k) % 7 ? citizenLook(*new Rng(from * 100 + k)) : player.look;
      q.lk = gWardrobe.put(q.look);
      k++;
    }
    for (int f = 0; f < 3; f++) {
      k = 0;
      for (int i = 0; i < NPC_N && k < 7; i++) {
        auto &q = life.npc[i];
        const float a = (k - 3) * fan;
        q.p = hero.p + vec3{cosf(a) * dist, 0, sinf(a) * dist};
        q.yaw = PI + a + (k % 3 - 1) * .35f, q.v = {}, q.sp = 0, q.mode = 0;
        k++;
      }
      step(1);
    }
    png(dir + "/" + n + ".png");
  };
  if(only=="faces"){
    gEnv.hour=15; quick=true; step(20);
    for(auto &n:life.npc) n.on=false;
    auto &n=life.npc[0]; n.on=true; n.p=hero.p+vec3{2,0,0}; n.yaw=PI; n.mode=Life::M_STAND; n.hp=1; n.rag=-1;
    Rng gen(270);
    for(int i=0;i<4;i++){
      n.look=citizenLook(gen); n.lk=gWardrobe.put(n.look); n.home=n.p;
      for(int q=0;q<2;q++){
        game.advance(1.f/60);
        auto &o=game.shown.npc[0]; o.id=6; o.pose=PK_NONE; o.p=n.p; o.look=n.lk; o.yaw=PI; o.talk=q*.6f; o.cheer=q; o.react=0; o.gaze=.06f;
        auto k=personSkel(o,n.look,game.shown);
        View v; v.at=k.j[J_HEAD]-vec3{0,.052f,0}; v.eye=v.at+vec3{-.8f,.014f,.16f}; v.fov=.51f; v.focus=.76f; v.dof=.35f;
        viewmodel.up=0; fps.inside=false; game.draw(v,1.f/60,fb,w,h,1,false); done();
        png(dir+"/face"+std::to_string(i)+std::to_string(q)+".png");
      }
    }
    return 0;
  }
  if (only == "injury") {
    shot("injury", 3.5f, .34f, 15, 8, .29f);
    for (int i=1;i<NPC_N;i++) life.npc[i].on=false;
    auto &n=life.npc[0];
    n.p=hero.p+vec3{3.5f,0,0}; n.yaw=PI; n.hp=1; n.v={};
    player.bullet(n.p+vec3{-.8f,1.2f,0},{1,0,0},2,.35f,DR_PLAYER,-1);
    if(n.rag<0) return 2;
    for(int i=0;i<12;i++){
      quick=true; step(i<4?11:53); quick=false; step(1);
      png(dir+"/recover"+std::to_string(i)+".png");
      fprintf(stderr,"recovery %d hp %.2f rag %d limp %.2f\n",i,n.hp,n.rag,n.limp);
    }
    return n.hp>0 && n.rag<0 ? 0 : 3;
  }
  if (only == "fall") {  // one after another: shot while standing, shot while running, run over. Eight pictures each
    shot("fall", 1.9f, .34f, 15, 8);
    for (int kind = 0; kind < 3; kind++) {
      for (int i = 0; i < NPC_N; i++) life.npc[i].on = i == kind;
      auto &q = life.npc[kind];
      q.p = hero.p + vec3{4.2f, 0, kind ? -1.6f : 0.f}, q.yaw = kind == 1 ? PI * .5f : PI, q.sp = kind == 1 ? 4.5f : 0, q.v = yawDir(q.yaw) * q.sp, q.hp = 1, q.mode = 0;
      const vec3 at = q.p + vec3{0, 1.25f, .06f}, d = norm(at - (hero.p + vec3{0, 1.5f, 0}));
      if (kind < 2) life.hit(kind, at - d * .15f, d * 3.6f, 1.2f, true);
      else life.hit(kind, q.p + vec3{0, .6f, 0}, {0, 2.2f, 9}, 1.2f);
      const Ragdoll &g = life.rag[q.rag];
      const vec3 p0 = q.p;
      for (int f = 0; f < 8; f++) {
        step(f < 4 ? 8 : 16);
        png(dir + "/fall" + std::to_string(kind) + std::to_string(f) + ".png");
        fprintf(stderr, "fall %d  %.2f s  pelvis %.2f  head %.2f  moved %.2f  speed %.1f  %s\n", kind, g.t, g.p[J_PELVIS].y - p0.y, g.p[J_HEAD].y - p0.y, len(flat(g.p[J_PELVIS] - p0)), len(g.vel()), g.settled() ? "still" : "");
      }
    }
    return 0;
  }
  if (only == "holes") {  // shot from the front: at once, and after the blood has spread for five seconds
    shot("holes", 1.9f, .34f, 15, 8);
    int n = 0;
    for (int i = 0; i < NPC_N && n < 7; i++, n++)
      for (float y : {1.28f, 1.08f}) {
        const vec3 at = life.npc[i].p + vec3{0, y, 0};
        gBodies.shot(life.npc[i].id, at, norm(at - (hero.p + vec3{0, 1.5f, 0})));
      }
    step(1), png(dir + "/holes0.png");
    for (auto &q : gBodies.hole) q.t -= 5;
    step(1), png(dir + "/holes1.png");
    return 0;
  }
  shot("near", 1.7f, .34f, 15, 1);
  shot("near2", 1.7f, .34f, 15, 8);
  shot("street", 5, .17f, 15, 15);
  shot("night", 2.2f, .30f, 22, 22);
  return 0;
}
