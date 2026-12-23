// First person: pictures of hands and weapons, and a run through everything that has rules. Never reads or writes the saved game.
//   fps gl|metal shots DIR [name]     GRIDLOCK_TUNE=file sets the numbers of tune() without a new build
//   fps gl|metal rules
#define LOOK_LIBRARY
#include "look.cpp"
#include <sys/time.h>
static int bad = 0;
static void check(bool ok, const char *what) {
  fprintf(stderr, "%s  %s\n", ok ? "ok  " : "FAIL", what);
  bad += !ok;
}
static void press(int k) { game.in.hit[k] = true, step(1); }
static void hold_(int k, bool d) { game.in.hit[k] = d && !game.in.down[k], game.in.down[k] = d; }
static void start() {
  game.in = Input();
  game.in.hit[K_OK] = true;
  step(2);
  R.lite = false;
  hud.help = false;
  gEnv.rate = 0;
  player.toFoot({-33, 0, -1}, 0);
  mcam.yaw = 0, mcam.pitch = 0;
  hero.has[WP_BAT] = true;
  step(50);
}
static void calm() {  // an empty street
  for (auto &n : life.npc) n.on = false;
}
int main(int argc, char **argv) {
  if (argc < 3) return 1;
  const bool shots = !strcmp(argv[2], "shots");
  if (!shots) w = 320, h = 180, quick = true;
  boot(!strcmp(argv[1], "metal"));
  struct StopWorkers { ~StopWorkers() { W.shut(); } } stopWorkers;
  start();
  if (shots) {
    const std::string dir = argv[3], only = argc > 4 ? argv[4] : "";
    auto shot = [&](const char *n) {
      if (only.empty() || std::string(n).find(only) != std::string::npos) png(dir + "/" + n + ".png");
    };
    gEnv.hour = 15;
    if (only=="damage") {
      quick=true; calm();
      vec3 d{0,0,1}, p{};
      bool found=false;
      for(int x=-105;x<130 && !found;++x) {
        vec3 o{float(x),1.28f,6};
        int id=-1;
        float t=W.ray(o,d,13,true,&id);
        Breach b; b.r=2.32f; b.seed=937u+31u*(uint32_t)W.version;
        if((x<-60 || x>18) && t>2 && t<13 && carsRay(o,d,t)>=t && W.measure(b,o+d*t,-d,id) && !b.in && b.foot && std::min(b.lf,b.rt)>1.25f) {
          p=o+d*t; found=true;
        }
      }
      check(found,"found intact street facade"); if (!found) return 2;
      player.toFoot({p.x,.18f,p.z-2.55f},PI/2); mcam.yaw=PI/2; step(20);
      auto snap=[&](std::string name) {
        View v; v.eye=p-d*7+vec3{1.7f,.64f,0}; v.at=p+vec3{0,.62f,0}; v.fov=.84f; v.focus=7;
        game.draw(v,1.f/60,fb,w,h,1,false); done(); png(dir+"/"+name+".png");
      };
      snap("wall");
      gEvents.push(EV_EXPLODE,p-d*1.1f,1,-1,DR_PLAYER); step(4);
      check(W.hurt.size()==1,"blast opens one wall"); if(W.hurt.empty()) return 2;
      Breach b=W.hurt.back();
      auto &tile=*W.tile[b.tile];
      for(int wait=0; wait<2500 && tile.made!=tile.rev; ++wait){
        W.stream(p,{},true); std::this_thread::sleep_for(std::chrono::milliseconds(2));
      }
      check(tile.made==tile.rev,"updated mesh committed");
      step(72); snap("breach");
      auto open=[&](){return W.ray(b.c+b.n*.85f,-b.n,1.85f,true)>1.7f;};
      check(open(),"line of sight through new opening");
      check(!breakFront({EV_WALL,p,25,-1,0,-d}) && W.hurt.size()==1,"duplicate impact ignored");
      player.toFoot({b.c.x,.18f,b.c.z-1.42f},PI/2); mcam.yaw=PI/2; step(3);
      hold_(K_UP,true); step(70); hold_(K_UP,false);
      fprintf(stderr,"wall %.2f %.2f player %.2f %.2f %.2f\n",p.x,p.z,hero.p.x,hero.p.y,hero.p.z);
      check(dot(hero.p-b.c,b.n)<-.4f,"walk inside");
      quick=false; step(2); png(dir+"/inside.png"); quick=true;
      W.stream({1200,0,800},{},true); W.stream(p,{},true);
      check(open(),"breach reloads after streaming");
      W.restore({}); W.stream(p,{},true);
      check(!open() && W.hurt.empty(),"new run restores solid");
      check(breakFront({EV_WALL,p,25,-1,0,-d}) && open(),"direct hard impact opens wall");
      return bad?2:0;
    }
    if (only=="world") {
      auto capture=[&](std::string name) {
        quick=false; step(2); png(dir+"/"+name+".png"); quick=true;
      };
      quick=true; calm();
      char folder[]="/private/tmp/gridlock-phone-XXXXXX";
      if(!mkdtemp(folder)) return 3;
      saves.dir=folder; saves.off=false;
      press(K_PHONE); step(210);
      capture("phone");
      auto &phone=IFone::phone;
      check(phone.active() && phone.os.ready(),"phone boots");
      phone.camOpen(true);
      phone.camShoot(0);
      capture("album");
      check(phone.gallery.photo[0]!=0,"shutter captured the street");
      phone.gallery.finishShot(true);
      check(phone.gallery.result.saved,"shutter writes photo and index");
      phone.camOpen(false);
      press(K_PHONE); step(70);
      phone.quit();
      unlink((std::string(folder)+"/IFONE Photos/"+phone.gallery.names[0]).c_str());
      rmdir((std::string(folder)+"/IFONE Photos").c_str());
      unlink((std::string(folder)+"/ifone.txt").c_str());
      unlink((std::string(folder)+"/save.txt").c_str());
      saves.off=true; saves.dir.clear();
      if(rmdir(folder)) fprintf(stderr,"inspect test folder %s\n",folder);
      check(!phone.active(),"phone closes");
      press(K_PAUSE); front.page=Front::OPTIONS; front.opt=12; step(18);
      capture("options"); press(K_PAUSE); step(12); press(K_PAUSE); step(14);
      check(game.mode==Game::PLAY,"resume after options");
      for(int i=0;i<2;i++) {
        auto &room=inter.rooms[i];
        player.toFoot(room.door,0); step(40); press(K_ACT); step(105);
        fprintf(stderr,"room %d at %.1f %.1f %.1f\n",gInside,hero.p.x,hero.p.y,hero.p.z);
        check(gInside==i && len(hero.p-inter.rooms[i].p)<5,"keeper room has solid floor");
        check(inter.keeperSlot[i]>=0 && life.npc[inter.keeperSlot[i]].vendor, "staff survives district change");
        mcam.yaw=PI+.36f; step(16); capture(i?"depot":"second");
        if(!i){
          player.toFoot(room.p+vec3{.2f,.08f,-1.84f},-PI/2);
          mcam.yaw=-PI/2; step(20); press(K_ACT);
          check(gShopMenu,"open store at counter");
          capture("gear"); hero.cash=900;
          press(K_ACT); step(3);
          check(gGearOwned&1 && gGear[0]==0 && hero.cash==900-GEAR[0].price,"gear bought once");
          press(K_X);
          player.toFoot(room.p+vec3{3.4f,.08f,0},PI); step(25);
        }
        press(K_ACT); step(100);
        check(gInside==-1 && len(hero.p-inter.rooms[i].door)<4,"street return");
      }
      return bad?2:0;
    }
    if (only=="bodycam") {
      calm();
      quick=true;
      auto still=[&](const char *name,int setting) {
        fps.bodycam=setting;
        step(35);
        quick=false;
        step(3);
        png(dir+"/"+name+".png");
        quick=true;
      };
      press(K_3);
      still("standard",0);
      still("wide",1);
      hold_(K_AIM,true); still("sight",1);
      hold_(K_AIM,false); press(K_4); still("wide-smg",1);
      gEnv.hour=23;
      player.toFoot({.5f,.2f,-12.7f},-2.84f);
      mcam.yaw=-2.84f; mcam.pitch=.12f;
      still("shop",1); still("light",2);
      press(K_PAUSE);
      front.page=Front::OPTIONS;
      front.opt=10;
      quick=false; step(20);
      png(dir+"/body-options.png");
      return 0;
    }
    if (only=="block") {
      calm();
      auto go = [&](vec3 p,float yaw,float pitch,const char *label) {
        player.toFoot(p,yaw); mcam.yaw=yaw; mcam.pitch=pitch; quick=true; step(28); quick=false; step(2);
        png(dir+"/"+label+".png");
      };
      go({1,0,-1},-PI/2,-.15f,"shops");
      go({.5f,.2f,-12.7f},-2.84f,.12f,"deli");
      go({6,.2f,-12.38f},-2.10f,.12f,"pizza");
      go({Deli::ladderX,.2f,-9.27f},-PI/2,-.55f,"ladder");
      go({-14.75f,.2f,-12.1f},-1.89f,.52f,"records");
      go({-52,.2f,-12.1f},-1.89f,.52f,"video");
      go({1,Deli::roof,-12.17f},PI/2,.67f,"roof");
      press(K_6); quick=true; step(45); hold_(K_AIM,true); step(38); quick=false; step(2);
      png(dir+"/rooftop-scope.png");
      return 0;
    }
    if (only=="rifle") {
      press(K_6); step(60); shot("rifle");
      hold_(K_AIM,true); step(42); shot("rifle-aim"); return 0;
    }
    if (only=="meet") {
      calm();
      quick=true;
      player.toFoot({-44,.14f,stZ(46)+7},-PI/2);
      mcam.yaw=-PI/2;
      step(45);
      auto snap = [&](std::string name,vec3 e,vec3 a,float angle) {
        View v=game.advance(1.f/60);
        if(angle>0) {
          v=View(); v.eye=e; v.at=a; v.fov=angle; v.focus=len(e-a); v.dof=.30f;
        }
        game.draw(v,1.f/60,fb,w,h,1,angle==0);
        done();
        png(dir+"/"+name+".png");
      };
      int civic=-1, types=0;
      for(auto &c : cars.v) if(c.on && honda(c.kind) && fabsf(c.p.z-stZ(46)-4.85f)<.5f && c.p.x>-61 && c.p.x<-30) {
        fprintf(stderr,"%s  %.2f %.2f %.2f locked=%d\n",c.s().name,c.p.x,c.p.y,c.p.z,c.locked);
        types|=1<<(c.kind-VK_CIVIC);
        if(c.kind==VK_CIVIC) civic=c.id;
        const std::string id=std::to_string(c.kind-VK_CIVIC);
        snap("meet"+id,c.at({4.12f,1.43f,-3.85f}),c.at({.18f,.71f,0}),.60f);
        snap("tail"+id,c.at({-4.f,1.27f,-3.67f}),c.at({-.12f,.69f,0}),.62f);
      }
      snap("row",{-24,2.1f,stZ(46)-3.4f},{-43,.57f,stZ(46)+5.42f},.52f);
      if(civic<0 || types!=31) return 2;
      auto &c=cars.v[civic];
      player.enter(c.id);
      hero.weapon=WP_PISTOL;
      step(35);
      hold_(K_AIM,true); mcam.yaw=hero.yaw+1.23f; mcam.pitch=.04f;
      step(36);
      snap("civic-right",c.at({1.3f,1.38f,2.42f}),c.at({-.11f,1.06f,.66f}),.55f);
      mcam.yaw=hero.yaw; step(46);
      snap("civic-play",{}, {},0);
      hold_(K_AIM,false); step(32);
      hold_(K_MANUAL,true); press(K_CAM); hold_(K_MANUAL,false);
      snap("photo",{}, {},0);
      press(K_HELP); press(K_RESET);
      snap("photo-clear",{}, {},0);
      return 0;
    }
    if (only=="driver") {
      calm();
      for (auto &c : cars.v) if(c.on && c.driver<=0 && c.s().cls==VC_CAR && !c.wrecked && len(c.p-hero.p)<35) {
        quick=true;
        player.enter(c.id);
        hero.weapon=WP_PISTOL;
        hero.ammo[WP_PISTOL]=40;
        fps.mag[WP_PISTOL]=8;
        step(35);
        auto aim = [&](float angle) {
          mcam.yaw=hero.yaw+angle;
          mcam.pitch=.035f;
          hold_(K_AIM,true);
          step(44);
        };
        auto capture = [&](std::string name, vec3 eye, vec3 at, float fov) {
          View v=game.advance(1/60.f);
          if(fov>0) {
            v=View();
            v.eye=c.at(eye);
            v.at=c.at(at);
            v.fov=fov;
            v.focus=len(v.eye-v.at);
            v.dof=.35f;
          }
          game.draw(v,1/60.f,fb,w,h,1,fov==0);
          done();
          png(dir+"/"+name+".png");
        };
        const vec3 center{.12f,1.14f,-.70f}, front{1.4f,1.36f,-2.05f};
        aim(0);
        capture("forward",front,center,.56f);
        capture("play",{}, {},0);
        aim(-1.26f);
        capture("side",{.15f,1.22f,-2.9f},center,.53f);
        capture("front",front,center,.55f);
        capture("back",{-1.4f,1.56f,-2.16f},center,.47f);
        hold_(K_FIRE,true);
        for(int i=0;i<10;i++) {
          capture("fire"+std::to_string(i),front,center,.55f);
          hold_(K_FIRE,false);
        }
        aim(-2.87f);
        capture("rear",{-1.3f,1.35f,-2.00f},center,.55f);
        capture("reverse",{}, {},0);
        aim(1.38f);
        capture("right",{.76f,1.3f,2.1f},{.16f,1.12f,-.08f},.48f);
        hero.weapon=WP_SMG;
        aim(-.63f);
        hold_(K_LEFT,true);
        step(8);
        capture("smg",front,center,.58f);
        hold_(K_LEFT,false);
        // Same driver, different window and roof heights. No changes to the playable fleet.
        hero.weapon=WP_PISTOL;
        gEnv.hour=17.8f;
        for (int kind : {VK_SEDAN,VK_SPORT,VK_SUV}) {
          c.kind=kind;
          c.dent=-1;
          c.col=rgb(kind==VK_SPORT ? 0x243b51 : kind==VK_SUV ? 0x344339 : 0x68232b);
          aim(-1.92f);
          const vec3 pivot=c.s().seat + vec3{.015f,.49f,-.41f};
          capture(kind==VK_SPORT ? "sport" : kind==VK_SUV ? "suv" : "sedan",
                  pivot+vec3{.76f,.09f,-1.62f},pivot,.53f);
        }
        return 0;
      }
      return 2;
    }
    if (only=="drive") {
      for (auto &c : cars.v) if(c.on && c.driver<=0 && c.s().cls==VC_CAR && !c.wrecked && len(c.p-hero.p)<35) {
        player.enter(c.id); hero.weapon=WP_PISTOL; step(20);
        hold_(K_AIM,true); step(45); shot("drive"); return 0;
      }
      return 2;
    }
    if (only == "grip") {  // the hands on the weapons from all around; needs GRIDLOCK_TUNE, whose file is written here (its lines are kept in DIR/tune)
      for (int w : {K_3, K_4, K_2, K_1}) {
        press(w), step(45);
        static const float O[][2] = {{.01f, 0}, {1.4f, 0}, {-1.4f, 0}, {.5f, -1.0f}, {3.1f, 0}, {-.6f, 1.f}};
        for (int i = 0; i < 6; i++) {
          system(("cp " + dir + "/tune " + getenv("GRIDLOCK_TUNE")).c_str());
          if (FILE *f = fopen(getenv("GRIDLOCK_TUNE"), "a")) fprintf(f, "orbit %f\norbit.up %f\norbit.x %f\n", O[i][0], O[i][1], w == K_4 ? .38f : .38f), fclose(f);
          struct timeval tv[2] = {{1000 + w * 10 + i, 0}, {1000 + w * 10 + i, 0}};
          utimes(getenv("GRIDLOCK_TUNE"), tv), step(20), png(dir + "/g" + std::to_string(w == K_3 ? 0 : w == K_4 ? 1 : w == K_2 ? 2 : 3) + std::to_string(i) + ".png");
        }
      }
      _Exit(0);
    }
    press(K_3), step(45), shot("pistol-hip");
    hold_(K_AIM, true), step(40), shot("pistol-aim");
    hold_(K_AIM, false), step(30);
    game.in.hit[K_FIRE] = true, step(1), shot("pistol-fire"), step(2), shot("pistol-fire2"), step(40);
    press(K_RESET);
    for (int i = 0; i < 6; i++) step(13), shot(("pistol-reload" + std::to_string(i)).c_str());
    step(40);
    hold_(K_UP, true), hold_(K_MANUAL, true), step(40), shot("pistol-sprint"), hold_(K_UP, false), hold_(K_MANUAL, false), step(40);
    press(K_4), step(45), shot("smg-hip");
    hold_(K_AIM, true), step(40), shot("smg-aim");
    hold_(K_FIRE, true), step(14), shot("smg-aimfire"), hold_(K_AIM, false), step(20), shot("smg-fire"), hold_(K_FIRE, false), step(40);
    hero.ammo[WP_SMG] -= fps.mag[WP_SMG], fps.mag[WP_SMG] = 0, press(K_RESET);
    for (int i = 0; i < 8; i++) step(15), shot(("smg-reload" + std::to_string(i)).c_str());
    step(30);
    press(K_1), step(40), press(K_KICK), step(4), shot("jab"), step(30), press(K_KICK), step(7), shot("cross"), step(40), shot("fists");
    press(K_2), step(40), shot("bat"), press(K_KICK), step(12), shot("bat-swing"), step(50);
    gEnv.hour = 22, press(K_4), step(45), shot("night");
    game.in.hit[K_PAUSE] = true, step(3), front.go(Front::OPTIONS), step(20), shot("options");
    {  // the same with a controller in the hands: its buttons on the keycaps
      PadState p;
      Held held;
      p.on = p.b[PB_LB] = true;
      padPlay.step(p, 1 / 60.f, game.in, held), p.b[PB_LB] = false;
      auto pad = [&](int n) {
        while (n--) padPlay.step(p, 1 / 60.f, game.in, held), step(1);
      };
      front.go(Front::KEYS), pad(20), shot("pad-foot");
      front.tab = GU_CAR, pad(5), shot("pad-car");
      p.b[PB_MENU] = true, pad(2), p.b[PB_MENU] = false, pad(30), shot("pad-street");
      p.on = false, pad(1);
    }
    _Exit(0);
  }
  calm();
  press(K_6); step(38);
  check(hero.weapon==WP_RIFLE && fps.mag[WP_RIFLE]==5 && R.heldOn,"6 selects scoped rifle");
  hold_(K_AIM,true); step(35);
  check(mcam.fov<.32f && !R.heldOn,"scope magnifies and hides the weapon");
  press(K_FIRE); step(12); press(K_FIRE);
  check(fps.mag[WP_RIFLE]==4,"rifle needs time to cycle");
  hold_(K_AIM,false); press(K_RESET); step(180);
  check(fps.mag[WP_RIFLE]==5 && hero.ammo[WP_RIFLE]==19,"rifle magazine and reserve");
  // ---- magazine and reserve ----
  press(K_3), step(40);
  const int a0 = hero.ammo[WP_PISTOL], m0 = fps.mag[WP_PISTOL];
  check(m0 == 15 && fps.reserve(WP_PISTOL) == a0 - 15, "a full magazine to begin with, the rest in reserve");
  press(K_FIRE), step(20);
  check(fps.mag[WP_PISTOL] == m0 - 1 && hero.ammo[WP_PISTOL] == a0 - 1, "one click, one round");
  hold_(K_FIRE, true), step(40), hold_(K_FIRE, false);
  check(fps.mag[WP_PISTOL] == m0 - 2, "the pistol does not fire on by itself");
  press(K_RESET), step(20);
  check(fps.reloadT > 0, "R reloads");
  press(K_FIRE);
  check(fps.mag[WP_PISTOL] == m0 - 2, "no shot while reloading");
  step(100);
  check(fps.mag[WP_PISTOL] == 15 && hero.ammo[WP_PISTOL] == a0 - 2 && fps.reloadT <= 0, "after it the magazine is full and nothing was lost");
  press(K_RESET), step(2);
  check(fps.reloadT <= 0, "a full magazine is left alone");
  for (int i = 0; i < 60 && fps.mag[WP_PISTOL] > 0; i++) press(K_FIRE), step(12);
  press(K_FIRE), step(2);
  check(fps.reloadT > 0, "an empty magazine: the trigger reloads");
  press(K_4), step(3);
  check(fps.reloadT <= 0 && fps.mag[WP_PISTOL] == 0, "changing the weapon breaks it off");
  step(40);
  const int s0 = hero.ammo[WP_SMG];
  hold_(K_FIRE, true), step(60), hold_(K_FIRE, false);
  check(s0 - hero.ammo[WP_SMG] >= 11 && s0 - hero.ammo[WP_SMG] <= 15, "the submachine gun fires about 13 rounds a second");
  hero.ammo[WP_SMG] = fps.mag[WP_SMG] = 0, step(30);
  press(K_FIRE), step(5);
  check(hero.ammo[WP_SMG] == 0 && fps.reloadT <= 0, "nothing left: a click and no more");
  press(K_5), step(2);
  check(hero.ammo[WP_SMG] == Fps::AMMO_MAX && fps.mag[WP_SMG] == 30 && hero.ammo[WP_PISTOL] == Fps::AMMO_MAX && fps.mag[WP_PISTOL] == 15, "5 fills up every gun, the empty one too");
  // ---- where the bullet goes ----
  hero.ammo[WP_PISTOL] = 200, fps.mag[WP_PISTOL] = 15, press(K_3), step(60);
  auto place = [&](float d, float side) {  // somebody d metres ahead
    calm();
    auto &n = life.npc[0];
    n = std::decay_t<decltype(n)>();
    n.on = true;
    n.p = hero.p + yawDir(mcam.yaw) * d + vec3{-sinf(mcam.yaw), 0, cosf(mcam.yaw)} * side;
    n.hp = 1;
  };
  auto aimAt = [&](vec3 p) {
    const vec3 d = p - (hero.p + fps.rel);
    mcam.yaw = atan2f(d.z, d.x);
    mcam.pitch = -atan2f(d.y, len(flat(d)));
  };
  for (float d : {1.6f, 6.f, 30.f}) {
    int hits = 0;
    const int holes = gBodies.holes;
    mcam.yaw = 0;
    for (int i = 0; i < 6; i++) {
      place(d, 0);
      hold_(K_AIM, true), step(24);
      place(d, 0);
      aimAt(life.npc[0].p + vec3{0, 1.2f, 0});
      fps.hitT = 9;
      game.in.hit[K_FIRE] = true, step(1);
      hits += fps.hitT < 1;
      fps.mag[WP_PISTOL] = 15;
      hold_(K_AIM, false), step(20);
    }
    fprintf(stderr, "      %.1f m: %d of 6\n", d, hits);
    check(hits >= (d > 20 ? 5 : 6), "aimed at the chest it hits");
    check(gBodies.holes - holes >= hits, "and leaves a hole in him");
  }
  {  // police and gangs are drawn elsewhere
    calm(), mcam.yaw = 0;
    const int k = police.person(AR_THUG, hero.p + vec3{5, 0, 0}, PI, WP_BAT, -1), holes = gBodies.holes;
    hold_(K_AIM, true), step(24);
    aimAt(police.a[k].p + vec3{0, 1.2f, 0});
    game.in.hit[K_FIRE] = true, step(1);
    hold_(K_AIM, false), step(20);
    check(gBodies.holes > holes, "a gangster gets his hole too");
    police.drop(k);
    step(20);
  }
  // ---- cover: a wall between him and somebody ----
  {
    mcam.pitch = 0;
    float best = 1e9f, yaw = 0;
    for (float y = 0; y < TAU; y += .1f)
      if (const float t = W.ray(hero.p + vec3{0, 1.5f, 0}, yawDir(y), 60); t < best) best = t, yaw = y;
    fprintf(stderr, "      wall at %.1f m\n", best);
    mcam.yaw = yaw;
    player.toFoot(hero.p + yawDir(yaw) * (best - .55f), yaw);
    mcam.yaw = yaw;
    step(40);
    check(fps.wall > .5f, "the weapon is lowered in front of a wall");
    place(2.2f, 0);
    fps.hitT = 9;
    const float hp = life.npc[0].hp;
    for (int i = 0; i < 5; i++) press(K_FIRE), step(12);
    check(fps.hitT > .3f && life.npc[0].hp == hp, "nothing goes through the wall");
  }
  // ---- camera optics and backward-compatible option flags ----
  {
    auto old=saves.held;
    fps.bodycam=0;
    front.option(10,1);
    front.option(10,1);
    saves.keep(saves.held);
    fps.bodycam=0;
    saves.options();
    check(fps.bodycam==2 && fps.bob, "bodycam: option and head movement round-trip independently");
    saves.held.eye[2]=1;
    saves.options();
    check(fps.bodycam==0 && fps.bob,"bodycam: older options stay on the original camera");
    saves.held=old;
    ModeCam a,b;
    for(int i=0;i<15;i++) a.bankTowards(.04f,1.f/30);
    for(int i=0;i<60;i++) b.bankTowards(.04f,1.f/120);
    check(fabsf(a.bank-b.bank)<.00001f && a.bank>.039f,"bodycam: equal bank at 30 and 120 Hz");
    fps.bodycam=1;
    step(50);
    const float wide=mcam.fov;
    hold_(K_AIM,true); step(50);
    check(wide>fps.fovBase()+.2f && mcam.fov<fps.fovBase() &&
          dot(norm(mcam.oldAt-mcam.oldEye),fps.dir(mcam.yaw,mcam.pitch))>.999f,
          "bodycam: wider at rest, sight returns to the centre ray");
    hold_(K_AIM,false);
    fps.bodycam=0;
  }
  // ---- movement and views ----
  calm();
  player.toFoot({-33, 0, -1}, 0), mcam.yaw = 0, mcam.pitch = 0, step(40);
  {
    vec3 p = hero.p;
    hold_(K_RIGHT, true), step(60), hold_(K_RIGHT, false);
    const vec3 d = hero.p - p;
    check(d.z > 2 && fabsf(d.x) < .6f && fabsf(wrapPi(hero.yaw)) < .1f && mcam.yaw == 0, "D goes sideways and does not turn him");
    game.in.mx = 100, step(1);
    const float y = mcam.yaw;
    step(90);
    check(fabsf(y - 100 * .0026f * Front::gainOf(front.gain)) < .01f && mcam.yaw == y, "the view goes with the mouse and stays");
    game.in.hit[K_CAM] = true, step(40);
    check(!fps.active() && !R.heldOn && len(mcam.eye - hero.p) > 1.8f, "C: from outside");
    game.in.hit[K_CAM] = true, step(40);
    check(fps.active() && fps.inside && fabsf(wrapPi(mcam.yaw - y)) < .35f, "C: back in his head, looking the same way");
  }
  {
    game.in.hit[K_BOARD] = true, step(40);
    check(hero.mode == PM_BOARD && !R.heldOn, "G: on the board, with its own camera");
    game.in.hit[K_3] = true, step(60);
    check(hero.mode == PM_FOOT && fps.inside && hero.weapon == WP_PISTOL && R.heldOn, "3: off it, pistol in hand");
    int v = -1;
    for (auto &c : cars.v)
      if (c.on && c.driver <= 0 && c.s().cls == VC_CAR && (v < 0 || len(c.p - hero.p) < len(cars.v[v].p - hero.p))) v = c.id;
    if (v < 0) check(false, "a parked car is needed for this");
    else {
      player.toFoot(player.doorSpot(cars.v[v], 1), 0), step(20);
      game.in.hit[K_ENTER] = true;
      for (int i = 0; i < 400 && hero.mode != PM_CAR; i++) step(1);
      step(60);
      check(hero.mode == PM_CAR && !fps.active() && !R.heldOn, "F: in the car, with its own camera");
      hero.ammo[WP_PISTOL]=40; fps.mag[WP_PISTOL]=8;
      press(K_FIRE);
      check(fps.mag[WP_PISTOL]==8,"car: no accidental shot without aiming");
      hold_(K_AIM,true); step(28);
      float health=cars.v[v].health;
      press(K_FIRE);
      check(player.aiming && fps.mag[WP_PISTOL]==7 && hero.ammo[WP_PISTOL]==39 && cars.v[v].health==health,"car: fire from window, no self hit");
      press(K_RESET); step(135);
      check(fps.mag[WP_PISTOL]==Fps::cap(WP_PISTOL),"car: reload when aiming");
      hold_(K_AIM,false); step(10);
      game.in.hit[K_ENTER] = true;
      for (int i = 0; i < 400 && hero.mode != PM_FOOT; i++) step(1);
      step(60);
      check(hero.mode == PM_FOOT && fps.inside && R.heldOn, "F: out again, first person and weapon are back");
    }
  }
  {
    const int m = fps.mag[WP_PISTOL];
    game.in.hit[K_PAUSE] = true, step(10);
    const bool paused = game.mode == Game::PAUSE;
    game.in.hit[K_PAUSE] = true, step(10);
    check(paused && game.mode == Game::PLAY && fps.mag[WP_PISTOL] == m && fps.active(), "pause and on");
  }
  {  // ---- the controller ----
    Held held;
    PadState p;
    p.on = true;
    auto run = [&](int n) {
      for (int i = 0; i < n; i++) padPlay.step(p, 1 / 60.f, game.in, held), step(1);
    };
    auto tap = [&](int b) { p.b[b] = true, run(2), p.b[b] = false, run(2); };
    calm();
    player.toFoot({-33, 0, -1}, 0), mcam.yaw = 0, mcam.pitch = 0, run(30);
    vec3 q = hero.p;
    p.ly = .55f, run(60);
    const float half = len(hero.p - q);
    q = hero.p, p.ly = 1, run(60);
    const float whole = len(hero.p - q);
    check(gPad && half > .8f && half < whole * .75f, "left stick: half way is a slow walk");
    q = hero.p, tap(PB_L3), run(56);
    check(len(hero.p - q) > whole * 1.3f, "a click on it: he runs");
    p.ly = 0, run(20);
    p.rx = 1, run(30), p.rx = 0, run(2);
    check(mcam.yaw > .8f && mcam.yaw < 2.6f, "right stick: he looks round");
    hero.weapon = WP_PISTOL, tap(PB_RB), run(40);
    check(hero.weapon == WP_SMG, "RB: next weapon");
    tap(PB_LB), run(40);
    check(hero.weapon == WP_PISTOL, "LB: the one before");
    hero.ammo[WP_PISTOL] = 50, fps.mag[WP_PISTOL] = 9;
    p.lt = 1, run(25);
    check(player.aiming && player.aimW > .8f, "LT: aims");
    p.rt = 1, run(40);
    check(fps.mag[WP_PISTOL] == 8, "RT: one shot for one pull");
    p.lt = p.rt = 0, run(20), tap(PB_X);
    check(fps.reloadT > 0, "X: reloads");
    run(110), tap(PB_B), run(20);
    check(player.sneaking, "B: ducks and stays down");
    tap(PB_B), run(20), tap(PB_MENU);
    check(!player.sneaking && game.mode == Game::PAUSE && front.page == Front::HOME, "menu button: pause");
    const int s0 = front.sel;
    tap(PB_DOWN);
    check(front.sel == s0 + 1, "the cross moves through the menu");
    tap(PB_B), run(5);
    check(game.mode == Game::PLAY, "B: back to the street");
    tap(PB_VIEW);
    check(game.mode == Game::PAUSE && front.page == Front::CHART, "view button: map");
    tap(PB_B), run(5);
    int v = -1;
    for (auto &c : cars.v)
      if (c.on && c.driver <= 0 && !c.wrecked && c.s().cls == VC_CAR && (v < 0 || len(c.p - hero.p) < len(cars.v[v].p - hero.p))) v = c.id;
    if (v >= 0) {
      player.toFoot(player.doorSpot(cars.v[v], 1), 0), run(20), tap(PB_Y);
      for (int i = 0; i < 400 && hero.mode != PM_CAR; i++) run(1);
      run(60);
      p.rt = .4f, run(50);
      const float slow = cars.v[hero.veh].in.thr;
      p.rt = 1, run(2);
      check(hero.mode == PM_CAR && slow > .2f && slow < .6f && cars.v[hero.veh].in.thr > .9f, "Y gets in, RT gives as much gas as it is pulled");
      p.b[PB_LB]=true; run(24);
      int rounds=hero.ammo[hero.weapon];
      tap(PB_RB);
      check(player.aiming && cars.v[v].in.thr>.9f && hero.ammo[hero.weapon]<rounds,"LB and RB fire while RT stays on gas");
      p.b[PB_LB]=false;
      p.rt = 0, run(5);
    }
    check(ink.mark("F") == "Y" && ink.row("A D") == "LS", "prompts show the buttons");
    p.on = false, run(1);
    check(!gPad && ink.mark("F") == "F" && !game.in.down[K_UP], "pulled out: nothing stays pressed, the keys are back");
  }
  {
    fps.mag[WP_PISTOL] = 7;
    const SaveData d = saves.take();
    SaveData q, old;
    check(Saves::parse(Saves::text(d), q) && q.mag[WP_PISTOL] == 7 && Saves::text(q) == Saves::text(d), "the magazine is saved and read back");
    std::string s = Saves::text(d), l;
    for (const char *k : {"magazine", "first_person"}) {
      const size_t a = s.find(std::string("\n") + k);
      if (a != std::string::npos) s.erase(a, s.find('\n', a + 1) - a);
    }
    check(Saves::parse(s, old) && old.mag[WP_PISTOL] == -1 && old.ammo[WP_PISTOL] == d.ammo[WP_PISTOL] && old.eye[0] == 1, "a file from before first person still loads");
  }
  if (hero.mode==PM_CAR) {
    auto &c=cars.v[hero.veh];
    c.p={-30,0,0}; c.q=qbasis({1,0,0},{0,1,0});
    for(auto &car:cars.v) if(car.id!=c.id) car.on=false;
    calm();
    auto &n=life.npc[0]; n.on=true; n.p={-24,0,0}; n.yaw=PI; n.rag=-1; n.hp=1; n.mode=Life::M_WALK;
    hero.weapon=WP_PISTOL; hero.ammo[WP_PISTOL]=12; fps.mag[WP_PISTOL]=8;
    player.fireT=fps.reloadT=0;
    player.camEye={-35,3,0}; player.carView=norm(n.p+vec3{0,1.25f,0}-player.camEye);
    Input in{}; in.down[K_AIM]=in.hit[K_FIRE]=true;
    const long startFx=fx.asked;
    player.carGun(in,c,1.f/60);
    static Snap shot;
    player.write(shot);
    const vec3 muzzle=xform(Player::aimedGrip(shot.sk,true,shot.aim),Player::barrel(WP_PISTOL));
    bool matches=false;
    for (long i=startFx;i<fx.asked;i++) {
      const auto &ev=fx.log[i%Fx::LOG];
      if(ev.what==Fx::A_FLASH && len(ev.a-muzzle)<.005f) matches=true;
    }
    check(shot.item==(WP_PISTOL|ITEM_FLASH|ITEM_LEFT) && matches,"car: rendered left pistol and logged flash agree within 5 mm");
    check(n.hp<1 && n.hp>0 && n.rag>=0,"vehicle reticle resolves to a pedestrian from the window");
    in.hit[K_FIRE]=false;
    player.carView=c.right();
    for(int i=0;i<24;i++) player.carGun(in,c,1.f/60);
    player.write(shot);
    check((shot.item & 15)==WP_PISTOL && !(shot.item & ITEM_LEFT) && dot(shot.aim,c.right())>.95f,
          "car: across cabin uses the right hand");
    bool clearance=true, joints=true;
    for(int kind=0;kind<VK_N;kind++) if(VEH[kind].cls==VC_CAR) {
      auto &f=carArt.info[kind];
      const auto &spec=VEH[kind];
      for(float steer : {-.65f,0.f,.65f}) for(float yaw : {-2.9f,-1.57f,0.f,1.57f}) {
        auto k=CarArt::sit(f,spec.seat,steer,false,yawDir(yaw),1,spec.half.z,yaw<=0,0);
        clearance &= k.j[J_HEAD].y <= f.roofY-.17f && driverSide(kind)*(k.j[J_HEAD].z-spec.seat.z) <= .101f;
        if(!clearance && (k.j[J_HEAD].y > f.roofY-.17f || driverSide(kind)*(k.j[J_HEAD].z-spec.seat.z) > .101f))
          fprintf(stderr,"headroom %s %f %f\n",spec.name,f.roofY-k.j[J_HEAD].y,k.j[J_HEAD].z-spec.seat.z);
        for(int sh : {J_SHL,J_SHR})
          joints &= fabsf(len(k.j[sh]-k.j[sh+1])-UARM)<.001f && fabsf(len(k.j[sh+1]-k.j[sh+2])-FARM)<.001f;
      }
    }
    check(clearance && joints,"car: headroom and both arm lengths across the fleet at three steering angles");
    in.down[K_AIM]=false;
    for(int i=0;i<24;i++) player.carGun(in,c,1.f/60);
    player.write(shot);
    auto steering=player.seated(c,player.look);
    check(!shot.item && len(shot.sk.j[J_HAR]-steering.j[J_HAR])<.001f && len(shot.sk.j[J_HAL]-steering.j[J_HAL])<.001f,
          "car: release restores both hands to steering wheel");
  }
  game.in=Input();
  calm();
  for (float x : {.515f,7.515f,-12.985f,-50.485f}) {
    player.toFoot({x,.14f,-10.65f},-PI/2); mcam.yaw=-PI/2; mcam.pitch=0; step(8);
    hold_(K_UP,true); step(49); hold_(K_UP,false);
    fprintf(stderr,"shop %.2f %.2f %.2f\n",hero.p.x,hero.p.y,hero.p.z);
    check(hero.p.z<-12.47f && hero.p.z>-15 && hero.p.y<.3f,"walk through open shop door, stop at interior");
    hold_(K_DOWN,true); step(90); hold_(K_DOWN,false);
    check(hero.p.z>-11.5f,"walk out of shop");
  }
  player.toFoot({Deli::ladderX,CURB,Deli::ladderZ+.55f},-PI/2); mcam.yaw=-PI/2;
  step(15); press(K_OLLIE); step(586);
  fprintf(stderr,"roof %.2f %.2f %.2f\n",hero.p.x,hero.p.y,hero.p.z);
  check(player.ladderEnd()==-1 && player.ground,"climb from sidewalk to roof");
  press(K_OLLIE); step(586);
  check(player.ladderEnd()==1 && player.ground,"climb down to sidewalk");
  player.toFoot({1,Deli::roof,-12.17f},PI/2); mcam.yaw=PI/2;
  press(K_6); step(45); hold_(K_AIM,true); step(36);
  place(32,0); auto &ped=life.npc[0]; ped.p.y=0; ped.yaw=-PI/2;
  const vec3 at=ped.p+vec3{0,1.17f,0};
  aimAt(at); fps.killT=9; press(K_FIRE);
  check(ped.hp>0 && ped.hp<1 && fps.killT>.38f,"scope on the roof hits a person below without a false kill marker");
  vec3 back={1,Deli::roof+1.6f,-14};
  check(W.ray(back,norm(at-back),30,true)<3,"parapet stops the shot from farther back");
  {
    SaveData raw, back;
    bool codes=true;
    for (int k=0;k<VK_N;k++) {
      int id=codeOf(k);
      codes &= id>=0 && id<VK_N && kindOf(id)==k;
      raw.rides.push_back({k,0xc8160c});
      raw.list |= 1ull<<k;
    }
    check(codes && kindOf(11)==VK_SPORTBIKE && kindOf(12)==VK_CHOPPER && kindOf(13)==VK_SCOOTER &&
          kindOf(14)==VK_BMX && codeOf(VK_CIVIC)==15,"old bike IDs and new car IDs");
    check(Saves::parse(Saves::text(raw),back) && raw.rides==back.rides && raw.list==back.list,
          "garage and wanted list round trip, including red paint");
  }
  game.in=Input();
  calm();
  player.toFoot({-44,.14f,stZ(46)+7},-PI/2); mcam.yaw=-PI/2; mcam.pitch=0;
  step(55);
  int civic=-1, types=0;
  for(auto &c:cars.v) if(c.on && honda(c.kind) && !c.locked && fabsf(c.p.z-stZ(46)-4.85f)<.5f && c.p.x>-61 && c.p.x<-30) {
    types |= 1<<(c.kind-VK_CIVIC);
    if(c.kind==VK_CIVIC) civic=c.id;
  }
  check(civic>=0 && types==31,"five unlocked Hondas on 46th");
  if(civic>=0) {
    auto &c=cars.v[civic];
    player.toFoot(player.doorSpot(c,1),-PI/2); mcam.yaw=-PI/2;
    step(30); press(K_ENTER);
    bool right=player.side>0;
    for(int i=0;i<240 && hero.mode!=PM_CAR;i++) step(1);
    check(right && hero.mode==PM_CAR && hero.veh==civic && !player.carLeft,"Civic: enter at the right door with F");
    if(hero.mode==PM_CAR && hero.veh==civic) {
      step(35);
      hold_(K_UP,true); hold_(K_MANUAL,true); press(K_CAM); hold_(K_MANUAL,false);
      float t0=gTime;
      step(8);
      check(game.photo.on && game.photo.zoom==1 && t0==gTime,"car photo: pause and ignore held accelerator");
      hold_(K_UP,false); step(1); press(K_CAM); press(K_OLLIE); press(K_RESET); press(K_HELP);
      check(game.photo.shot==1 && game.photo.lens==2 && game.photo.depth && !game.photo.guides && gTime==t0,
            "car photo: change angle, lens, depth and HUD while frozen");
      press(K_PAUSE); step(2);
      check(!game.photo.on && game.mode==Game::PLAY && gTime>t0 && hero.veh==civic,"car photo: Esc resumes driving");
      hero.weapon=WP_PISTOL;
      hold_(K_AIM,true); mcam.yaw=hero.yaw+1.23f; step(35);
      check((game.shown.item&15)==WP_PISTOL && !(game.shown.item&ITEM_LEFT) && dot(game.shown.aim,c.right())>.5f,
            "Civic: aim out the right window");
      hold_(K_AIM,false); step(30); press(K_ENTER); step(150);
      check(hero.mode==PM_FOOT && c.local(hero.p).z>0,"Civic: leave on the right with F");
    }
  }
  {
    check(Traffic::queued(2,4,0) && !Traffic::queued(1,4,0) && !Traffic::queued(0,0,0),"traffic: active queue limits new spawns locally");
    Actor a;
    auto &car=cars.v[0];
    const auto old=car;
    car.on=true; car.v={}; car.wrecked=false;
    a.role=AR_THUG; a.parked=car.p; a.cover=0; a.coverGen=car.gen;
    a.p=a.post={5,0,0}; a.on=a.hostile=true; a.aim=1;
    a.nearMiss({0,1.44f,.56f},{1,0,0},2);
    check(a.sheltered() && a.aim==1,"wall stops near miss response");
    a.nearMiss({0,1.44f,.56f},{1,0,0},8);
    check(a.duck>0 && a.aim<.5f,"near miss interrupts aim in cover");
    car.v={2,0,0};
    check(!a.sheltered(),"moving car no longer protects shooter");
    car.v={}; ++car.gen;
    check(!a.sheltered(),"reused car slot is not the same cover");
    car=old;
  }
  {
    auto expression=expressionOf(NpcS{},0.f);
    NpcS x; x.talk=.5f; x.react=1;
    auto talking=expressionOf(x,.3f);
    x.pose=PK_FALLEN;
    check(talking.voice>0 && talking.brow>expression.brow && expressionOf(x,.46f).close==1,"faces follow speech, alertness and unconsciousness");
    auto k=solveBody(moveBody({0,0,0},0,Move(),player.look,0));
    bool ok=true;
    for(int q=0;q<4;q++){
      int j=q<2?(q?J_SHR:J_SHL):(q==2?J_HIPL:J_HIPR);
      vec3 p=q<2?k.j[j+1]:lerp(k.j[j+1],k.j[j+2],.5f);
      Player::Zone z=Player::MISS;
      Player::traceBody(k,p+vec3{0,0,(q%2?1.f:-1.f)},vec3{0,0,(q%2?-1.f:1.f)},2,z);
      ok &= z==Player::LEFT_ARM+q;
    }
    check(ok,"animated arms and legs use their own hit zones on both sides");
    Player::Zone z=Player::MISS;
    Player::traceBody(k,k.j[J_HEAD]+vec3{0,1,0},{0,-1,0},2,z);
    check(z==Player::HEAD,"vertical ray hits head from above");
    float travel=.2f,rest=3100.f,height=SUSP_REST*travel;
    float base=wheelLoad(rest,travel,height,height,0,0,1);
    check(fabsf(base-rest)<.1f && wheelLoad(rest,travel,height,height,-.5f,12,1)<base &&
          wheelLoad(rest,travel,height,height,.5f,12,1)>base &&
          wheelLoad(rest,travel,.275f,height,5,20,1)<=6*rest,"wheel load: static ride height, compression, rebound, stop");
    Fps f;
    Rng r(166);
    f.fired(true,0,r); float first=f.impulseSide;
    f.fired(true,0,r); float second=f.impulseSide;
    f.settle(.42f,true); f.fired(true,0,r);
    check(second!=first && first==f.impulseSide && f.burstIndex==1, "SMG pattern resets after the trigger rests");
    auto &c=viewmodel.brass[0];
    c={{-33,.5f,0},{.4f,0,.1f},0,0,.019f,0};
    for(int i=0;i<195;i++) viewmodel.animateCases(DT);
    check(c.bounces==3 && fabsf(c.p.y-.005f)<.03f,"spent case settles on pavement");
    for(int i=0;i<270;i++) viewmodel.animateCases(DT);
    check(c.age>3.6f,"spent cases expire");
  }
  fprintf(stderr, bad ? "%d wrong\n" : "all good\n", bad);
  _Exit(bad ? 1 : 0);
}
