#include "linux_stats.h"
// Translate physical SDL keys to the source IDs shared by Held and mapKey.
static int source(SDL_Scancode c) {
  static constexpr int letters[] = {0,11,8,2,14,3,5,4,34,38,40,37,46,45,31,35,12,15,1,17,32,9,13,7,16,6};
  if (c >= SDL_SCANCODE_A && c <= SDL_SCANCODE_Z) return letters[c-SDL_SCANCODE_A];
  switch (c) {
    case SDL_SCANCODE_UP: return 126;
    case SDL_SCANCODE_DOWN: return 125;
    case SDL_SCANCODE_LEFT: return 123;
    case SDL_SCANCODE_RIGHT: return 124;
    case SDL_SCANCODE_1: return 18;
    case SDL_SCANCODE_2: return 19;
    case SDL_SCANCODE_3: return 20;
    case SDL_SCANCODE_4: return 21;
    case SDL_SCANCODE_5: return 23;
    case SDL_SCANCODE_LSHIFT: case SDL_SCANCODE_RSHIFT: return SRC_SHIFT;
    case SDL_SCANCODE_LCTRL: case SDL_SCANCODE_RCTRL: return SRC_CTRL;
    case SDL_SCANCODE_RETURN: return 36;
    case SDL_SCANCODE_KP_ENTER: return 76;
    case SDL_SCANCODE_TAB: return 48;
    case SDL_SCANCODE_ESCAPE: return 53;
    case SDL_SCANCODE_SPACE: return 49;
    default: return -1;
  }
}

int main() {
  auto fail=[](){fprintf(stderr,"SDL: %s\n",SDL_GetError());return 1;};
  if(SDL_Init(SDL_INIT_VIDEO)) return fail();
  SDL_InitSubSystem(SDL_INIT_AUDIO);
  SDL_GL_SetAttribute(SDL_GL_CONTEXT_MAJOR_VERSION,4);
  SDL_GL_SetAttribute(SDL_GL_CONTEXT_MINOR_VERSION,1);
  SDL_GL_SetAttribute(SDL_GL_CONTEXT_PROFILE_MASK,SDL_GL_CONTEXT_PROFILE_CORE);
  SDL_GL_SetAttribute(SDL_GL_DEPTH_SIZE,24);
  SDL_Window* win=SDL_CreateWindow("GRIDLOCK '02",SDL_WINDOWPOS_CENTERED,SDL_WINDOWPOS_CENTERED,
      1280,720,SDL_WINDOW_OPENGL|SDL_WINDOW_RESIZABLE|SDL_WINDOW_FULLSCREEN_DESKTOP);
  if(!win)return fail();
  auto ctx=SDL_GL_CreateContext(win);
  if(!ctx)return fail();
  SDL_GL_SetSwapInterval(1);
  fprintf(stderr,"OpenGL: %s\n",glGetString(GL_RENDERER));
  PerformanceOverlay stats;
  Pacer pace;
  SDL_DisplayMode display{};
  SDL_GetCurrentDisplayMode(SDL_GetWindowDisplayIndex(win),&display);
  pace.screen(display.refresh_rate);
  int w=0,h=0;
  auto resize=[&](){
    SDL_GL_GetDrawableSize(win,&w,&h);
    w=std::max(1,w); h=std::max(1,h);
  };
  auto loading=[&](float k){
    SDL_Event e;
    while(SDL_PollEvent(&e)) if(e.type==SDL_QUIT) std::_Exit(0);
    resize();
    glBindFramebuffer(GL_FRAMEBUFFER,0);
    front.loading(k,0,w,h);
    SDL_GL_SwapWindow(win);
  };
  saves.open(Saves::folder());
  game.init(loading);
  resize();
  game.warm(0,w,h,1,[&](float k){loading(.95f+.05f*k);});
  for(int i=0;i<26;i++) ink.label[i]='A'+i;
  game.in=Input();
  Held held{};
  snd.start();
  bool quit=false;
  auto menu=[](){return game.mode==Game::TITLE||game.mode==Game::PAUSE;};
  auto now=[](){return double(SDL_GetPerformanceCounter())/SDL_GetPerformanceFrequency();};
  int frames=0;
  while(!quit&&!front.quit){
    SDL_Event e;
    while(SDL_PollEvent(&e)){
      if(e.type==SDL_QUIT)quit=true;
      if(e.type==SDL_WINDOWEVENT && e.window.event==SDL_WINDOWEVENT_FOCUS_LOST){
        held.none(game.in);
        front.press=false;
        if(game.mode==Game::PLAY){
          game.mode=Game::PAUSE;
          front.openPause();
        }
      }
      if(e.type==SDL_KEYDOWN||e.type==SDL_KEYUP){
        if(e.key.repeat)continue;
        if(e.key.keysym.scancode==SDL_SCANCODE_F3 && e.type==SDL_KEYDOWN)
          front.showStats=!front.showStats;
        if(e.key.keysym.scancode==SDL_SCANCODE_F11 && e.type==SDL_KEYDOWN)
          SDL_SetWindowFullscreen(win,SDL_GetWindowFlags(win)&SDL_WINDOW_FULLSCREEN?0:SDL_WINDOW_FULLSCREEN_DESKTOP);
        held.set(source(e.key.keysym.scancode),e.type==SDL_KEYDOWN,game.in);
      }
      if(e.type==SDL_MOUSEMOTION){
        if(menu())front.point(float(e.motion.x)/w,float(e.motion.y)/h);
        else if(SDL_GetRelativeMouseMode()){
          game.in.mx+=e.motion.xrel;
          game.in.my+=e.motion.yrel;
        }
      }
      if(e.type==SDL_MOUSEWHEEL&&menu())front.wheel+=e.wheel.y;
      if(e.type==SDL_MOUSEBUTTONDOWN||e.type==SDL_MOUSEBUTTONUP){
        bool down=e.type==SDL_MOUSEBUTTONDOWN;
        bool left=e.button.button==SDL_BUTTON_LEFT;
        if(!left&&e.button.button!=SDL_BUTTON_RIGHT)continue;
        if(menu()&&left){
          front.point(float(e.button.x)/w,float(e.button.y)/h);
          if(!down)front.click=front.press;
          front.press=down;
        }
        if(!down||!menu())held.set(left?SRC_LEFT:SRC_RIGHT,down,game.in);
      }
    }
    ears.away=!(SDL_GetWindowFlags(win)&SDL_WINDOW_INPUT_FOCUS);
    R.dozing=ears.away;
    bool grab=!menu()&&!ears.away;
    if(grab!=bool(SDL_GetRelativeMouseMode()))SDL_SetRelativeMouseMode(grab?SDL_TRUE:SDL_FALSE);
    if(ears.away)SDL_Delay(40);
    resize();
    double t=now();
    game.frame(pace.step(t),0,w,h,R.scale);
    stats.update(t);
    stats.draw(w,h);
    pace.cost(std::max(float(now()-t)*1000,R.gpuMs));
    double wait=pace.wait(now());
    if(wait>0){glFlush();usleep(wait*1e6);}
    t=now();
    SDL_GL_SwapWindow(win);
    pace.shown(t,now());
    if(++frames==60 && front.showStats) {
      fprintf(stderr, "CPU %.0f MHz total %.1f%% %.0f C, GPU %.0f MHz game %.1f%% %.0f MiB\n",
              stats.cpuMHz, stats.cpuLoad, stats.temp, stats.gpuMHz, stats.gpuLoad, stats.memory);
      fprintf(stderr, "Overlay: %.1f FPS, %s %.1f%%, %s %.1f ms, GL error %x\n",
              stats.fps, stats.cpu.c_str(), stats.usage, stats.gpu.c_str(), R.gpuMs, glGetError());
    }
    if(frames==3)fprintf(stderr,"Running at %dx%d, scene %dx%d, GL error %x\n",w,h,R.W,R.H,glGetError());
  }
  saves.quit();
  snd.stop();
  W.shut();
  SDL_GL_DeleteContext(ctx);
  SDL_DestroyWindow(win);
  SDL_Quit();
}
