// ---- the window on Windows, the counterpart of the Cocoa one below. Part of gridlock.cpp ----
struct Window {
  Held held;
  Pacer pace;
  bool quit = false, ready = false, fresh = true, grabbed = false, busy = false, menus = true;  // as in the Cocoa window
  int pw = 1, ph = 1;
  float scale = 1;
  double hidden = 0, touched = 0;
  void grab(bool on) {
    grabbed = on;
    plat::grab(on);
  }
  bool inside(float x, float y, float edge) const { return x >= edge && y >= 0 && x < pw - edge && y < ph - edge; }
  // The player has gone elsewhere: nothing stays pressed, the pointer is free and the street waits.
  void away() {
    held.none(game.in);
    front.press = false;
    grab(false);
    if (ready && game.mode == Game::PLAY) {
      game.mode = Game::PAUSE;
      front.openPause();
    }
  }
  // ALT F4 in the middle of the game is asked for twice; the mouse and the taskbar are taken at their word.
  bool sure(bool keys) {
    if (!keys || !ready || (game.mode != Game::PLAY && game.mode != Game::REPLAY)) return true;
    if (game.mode == Game::REPLAY) game.endReplay();
    away();
    front.sel = (int)front.items().size() - 1;
    front.asked = true;
    return false;
  }
  void leave() {
    static bool done = false;
    if (done) return;
    done = true;
    saves.quit();
    grab(false);
    plat::hide();
    snd.stop();
    W.shut();
  }
  void event(const plat::Event &e) {
    using plat::Do;
    Input &in = game.in;
    if (e.what == Do::PLACE) {
      fresh = true;
      return;
    }
    if (e.what == Do::TICK) {
      if (ready) picture();
      return;
    }
    if (e.what == Do::AWAY) return away();
    if (e.what == Do::CLOSE) {
      if (e.again)
        leave();  // Windows is shutting down and will not wait for the loop
      else
        quit |= sure(e.down);
      return;
    }
    touched = plat::now();
    if (!ready) return;
    const float s = plat::dots();
    switch (e.what) {
      case Do::KEY:
        if (!e.down)
          held.set(e.code, false, in);
        else if (!e.again)
          held.set(e.code, true, in);
        return;
      case Do::MODS:
        held.set(SRC_SHIFT, e.down, in);
        held.set(SRC_CTRL, e.again, in);
        return;
      case Do::TURN:
        in.mx += e.x;
        in.my += e.y;
        return;
      default:
        break;
    }
    const bool button = e.what == Do::BUTTON, left = button && e.code == 0;
    if (button && !e.down) held.set(left ? SRC_LEFT : SRC_RIGHT, false, in);
    if (game.mode == Game::TITLE || game.mode == Game::PAUSE) {
      if (e.what == Do::WHEEL)
        front.wheel += e.y;
      else
        front.point(e.x / pw, e.y / ph);
      if (left && e.down) front.press = inside(e.x, e.y, 0);
      if (left && !e.down) {
        front.click = front.press;
        front.press = false;
      }
      return;
    }  // the menus and the map follow the pointer
    if (!button || !e.down) return;
    if (left && !grabbed) {
      if (game.mode == Game::PLAY && inside(e.x, e.y, plat::full() ? 0 : 6 * s)) grab(true);  // the first click only takes hold of the mouse
    } else if (grabbed)
      held.set(left ? SRC_LEFT : SRC_RIGHT, true, in);
  }
  // Follows the size of the window and the beat of its screen.
  void place() {
    int w, h;
    plat::size(w, h);
    if (w < 1 || h < 1) return;  // minimized
    if (!fresh && w == pw && h == ph) return;
    fresh = false;
    pw = w;
    ph = h;
    scale = std::min(1.f, 1700.f / pw);
    pace.screen(plat::hertz());
    R.budget = (float)std::min(13.5, 1000 / pace.hz * (pace.hz > 90 ? 1.62 : .82));
  }
  void show() {
    double t = plat::now();
    const double due = t + pace.wait(t);
    if (due > t) {
      glFlush();
      if (t = plat::now(); t < due) plat::nap(due - t);
      t = plat::now();
    }
    plat::swap();
    pace.shown(t, plat::now());
  }
  void picture() {
    if (busy) return;
    busy = true;
    const double t0 = plat::now();
    const float dt = pace.step(t0);
    place();
    game.frame(dt, 0, pw, ph, scale * R.scale);
    pace.cost(std::max((float)(plat::now() - t0) * 1000, R.gpuMs));
    show();
    busy = false;
  }
  void loading(float k) {
    plat::pump();
    place();
    glBindFramebuffer(GL_FRAMEBUFFER, 0);
    front.loading(k, 0, pw, ph);
    plat::swap();
    if (quit) {
      leave();
      exit(0);
    }
  }
  static void onEvent(const plat::Event &e);
  void run() {
    const std::string dir = Saves::folder();
    if (!dir.empty()) {
      mkdir(dir.c_str(), 0755);
      plat::logTo((dir + "/log.txt").c_str());
    }
    plat::open("Gridlock '02", onEvent);
    plat::show();
    plat::labels(ink.label);
    saves.open(dir);
    game.init([this](float k) { loading(k); });
    game.warm(0, pw, ph, scale, [this](float k) { loading(.95f + .05f * k); });
    game.in = Input();
    held.none(game.in);
    ready = true;
    picture();
    snd.start();
    while (!quit && !front.quit) {
      plat::pump();
      const bool m0 = menus;
      menus = game.mode == Game::TITLE || game.mode == Game::PAUSE;
      if (menus)
        grab(false);
      else if (m0) {
        front.press = false;
        int x, y;
        if (plat::active() && plat::pointer(x, y)) grab(true);
      }
      if (menus != m0) plat::labels(ink.label);  // back in the street the mouse looks around again
      const bool here = plat::active(), see = plat::seen();
      ears.away = !here || (hidden > 0 && plat::now() - hidden > 1);
      if (!here) away();
      R.dozing = !see || !here || (game.mode == Game::PAUSE && plat::now() - touched > 15);
      if (see) {
        hidden = 0;
        if (R.dozing) plat::nap(.04);
        picture();
      } else {
        const double t = plat::now();
        if (hidden == 0) hidden = t;
        if (t - hidden > 1) away();
        plat::nap(.05);
        static int n = 0;
        if (++n % 10 == 0) picture();
      }  // nobody can see the window: two pictures a second keep the title in step
    }
    leave();
  }
};
static Window window;
void Window::onEvent(const plat::Event &e) { window.event(e); }

int main() {
  window.run();
  return 0;
}
