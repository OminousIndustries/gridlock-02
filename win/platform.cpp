// The window, OpenGL, the keyboard and mouse, sound output, the clock and files, for Windows 10 and later.
#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#define UNICODE
#define _WIN32_WINNT 0x0A00
#include <initguid.h>
#include <windows.h>
#include <windowsx.h>
#include <audioclient.h>
#include <avrt.h>
#include <ksmedia.h>
#include <mmdeviceapi.h>
#include <timeapi.h>
#include <algorithm>
#include <atomic>
#include <cstdio>
#include <cstdlib>
#include <string>
#include <thread>
#include <vector>
#include "platform.h"

#define X(name, type) type name;
PLAT_GL(X)
#undef X

namespace plat {
static HWND win;
static HDC dc;
static HGLRC rc;
static void (*tell)(const Event &);
static bool grabbed = false, wide = false;
static POINT held;  // where the pointer was when it was taken
static WINDOWPLACEMENT before = {sizeof before};
static STICKYKEYS sticky = {sizeof sticky, 0};
static bool stickyOff = false;

static std::wstring utf16(const char *s) {
  std::wstring w((size_t)std::max(1, MultiByteToWideChar(CP_UTF8, 0, s, -1, nullptr, 0)), 0);
  MultiByteToWideChar(CP_UTF8, 0, s, -1, &w[0], (int)w.size());
  w.resize(wcslen(w.c_str()));
  return w;
}
[[noreturn]] static void fail(const char *why) {
  fprintf(stderr, "%s\n", why);
  MessageBoxW(nullptr, utf16(why).c_str(), L"Gridlock '02", MB_ICONERROR);
  exit(1);
}

// ---- keys ------------------------------------------------------------------------
// By their place on the keyboard: a PC scan code becomes the key code a Mac has for the same place.
static int macKey(int scan, bool ext) {
  static const signed char K[0x3a] = {-1, 53, 18, 19, 20, 21, 23, 22, 26, 28, 25, 29, 27, 24, 51, 48, 12, 13, 14, 15, 17, 16, 32, 34, 31, 35, 33, 30, 36,
                                      -1, 0,  1,  2,  3,  5,  4,  38, 40, 37, 41, 39, 50, -1, 42, 6,  7,  8,  9,  11, 45, 46, 43, 47, 44, -1, 67, -1, 49};
  if (ext) return scan == 0x48 ? 126 : scan == 0x50 ? 125 : scan == 0x4b ? 123 : scan == 0x4d ? 124 : scan == 0x1c ? 76 : -1;
  return scan < 0x3a ? K[scan] : -1;
}
void labels(char *out) {
  static const unsigned char SCAN[26] = {0x1e, 0x30, 0x2e, 0x20, 0x12, 0x21, 0x22, 0x23, 0x17, 0x24, 0x25, 0x26, 0x32,
                                         0x31, 0x18, 0x19, 0x10, 0x13, 0x1f, 0x14, 0x16, 0x2f, 0x11, 0x2d, 0x15, 0x2c};
  const HKL kb = GetKeyboardLayout(0);
  for (int i = 0; i < 26; i++) {
    const UINT c = MapVirtualKeyExW(MapVirtualKeyExW(SCAN[i], MAPVK_VSC_TO_VK, kb), MAPVK_VK_TO_CHAR, kb);
    out[i] = c > 32 && c < 127 ? (char)toupper((int)c) : (char)('A' + i);  // a dead key has its top bit set and stays as it is
  }
}
// Five taps on shift, which is the manual here, would bring up the question about sticky keys. The shortcut rests while the game has the keyboard.
static void stickyKeys(bool rest) {
  if (rest == stickyOff) return;
  if (rest) {
    if (!SystemParametersInfoW(SPI_GETSTICKYKEYS, sizeof sticky, &sticky, 0) || (sticky.dwFlags & SKF_STICKYKEYSON)) return;
    STICKYKEYS q = sticky;
    q.dwFlags &= ~(DWORD)(SKF_HOTKEYACTIVE | SKF_CONFIRMHOTKEY);
    SystemParametersInfoW(SPI_SETSTICKYKEYS, sizeof q, &q, 0);
  } else
    SystemParametersInfoW(SPI_SETSTICKYKEYS, sizeof sticky, &sticky, 0);
  stickyOff = rest;
}

// ---- the window --------------------------------------------------------------------
static void hold() {
  RECT r;
  GetClientRect(win, &r);
  POINT c = {(r.left + r.right) / 2, (r.top + r.bottom) / 2};
  ClientToScreen(win, &c);
  const RECT one = {c.x, c.y, c.x + 1, c.y + 1};
  ClipCursor(&one);
}
void grab(bool on) {
  if (on == grabbed) return;
  grabbed = on;
  if (on) {
    GetCursorPos(&held);
    hold();
    SetCursor(nullptr);
  } else {
    ClipCursor(nullptr);
    if (active()) SetCursorPos(held.x, held.y);
    SetCursor(LoadCursor(nullptr, IDC_ARROW));
  }
}
static void send(Do what, int code = 0, bool down = false, bool again = false, float x = 0, float y = 0) {
  if (!tell) return;
  Event e;
  e.what = what;
  e.code = code;
  e.down = down;
  e.again = again;
  e.x = x;
  e.y = y;
  tell(e);
}
static void raw(HRAWINPUT h) {
  RAWINPUT in;
  UINT n = sizeof in;
  if (GetRawInputData(h, RID_INPUT, &in, &n, sizeof(RAWINPUTHEADER)) == (UINT)-1 || in.header.dwType != RIM_TYPEMOUSE || !grabbed) return;
  const RAWMOUSE &m = in.data.mouse;
  float x = (float)m.lLastX, y = (float)m.lLastY;
  if (m.usFlags & MOUSE_MOVE_ABSOLUTE) {  // a remote desktop or a virtual machine tells places, not steps
    static float px = -1, py = -1;
    const bool desk = m.usFlags & MOUSE_VIRTUAL_DESKTOP;
    const float qx = x / 65535 * GetSystemMetrics(desk ? SM_CXVIRTUALSCREEN : SM_CXSCREEN), qy = y / 65535 * GetSystemMetrics(desk ? SM_CYVIRTUALSCREEN : SM_CYSCREEN);
    x = px < 0 ? 0 : qx - px;
    y = py < 0 ? 0 : qy - py;
    px = qx;
    py = qy;
  }
  if (x || y) send(Do::TURN, 0, false, false, x, y);
}
static LRESULT CALLBACK proc(HWND w, UINT m, WPARAM a, LPARAM b) {
  switch (m) {
    case WM_KEYDOWN:
    case WM_SYSKEYDOWN:
    case WM_KEYUP:
    case WM_SYSKEYUP: {
      const bool down = m == WM_KEYDOWN || m == WM_SYSKEYDOWN, again = down && (b & (1 << 30)), alt = b & (1 << 29);
      if (a == VK_F4 && alt) {
        if (down && !again) send(Do::CLOSE, 0, true);
        return 0;
      }
      if (a == VK_F11 || (a == VK_RETURN && alt)) {
        if (down && !again) toggleFull();
        return 0;
      }
      if (a == VK_SHIFT || a == VK_CONTROL) {
        send(Do::MODS, 0, GetKeyState(VK_SHIFT) < 0, GetKeyState(VK_CONTROL) < 0);
        return 0;
      }
      const int k = macKey((b >> 16) & 0xff, b & (1 << 24));
      if (k >= 0) send(Do::KEY, k, down, again);
      return m == WM_SYSKEYUP || m == WM_SYSKEYDOWN ? DefWindowProcW(w, m, a, b) : 0;
    }
    case WM_CHAR:
    case WM_SYSCHAR:
      return 0;  // else Windows beeps
    case WM_SYSCOMMAND:
      if ((a & 0xfff0) == SC_KEYMENU) return 0;  // ALT is no way into a menu that does not exist
      break;
    case WM_LBUTTONDOWN:
    case WM_LBUTTONUP:
    case WM_RBUTTONDOWN:
    case WM_RBUTTONUP: {
      const bool down = m == WM_LBUTTONDOWN || m == WM_RBUTTONDOWN;
      if (down)
        SetCapture(w);
      else if (!(a & (MK_LBUTTON | MK_RBUTTON)))
        ReleaseCapture();
      send(Do::BUTTON, m == WM_RBUTTONDOWN || m == WM_RBUTTONUP, down, false, (float)GET_X_LPARAM(b), (float)GET_Y_LPARAM(b));
      return 0;
    }
    case WM_MOUSEMOVE:
      if (!grabbed) send(Do::POINT, 0, false, false, (float)GET_X_LPARAM(b), (float)GET_Y_LPARAM(b));
      return 0;
    case WM_MOUSEWHEEL:
      send(Do::WHEEL, 0, false, false, 0, (float)GET_WHEEL_DELTA_WPARAM(a) / WHEEL_DELTA);
      return 0;
    case WM_INPUT:
      raw((HRAWINPUT)b);
      break;
    case WM_SETCURSOR:
      if (LOWORD(b) == HTCLIENT) {
        SetCursor(grabbed ? nullptr : LoadCursor(nullptr, IDC_ARROW));
        return TRUE;
      }
      break;
    case WM_MOUSEACTIVATE:
      if (LOWORD(b) == HTCLIENT) return MA_ACTIVATEANDEAT;  // a click that only brings the window back does nothing else
      break;
    case WM_ACTIVATE:
      stickyKeys(LOWORD(a) != WA_INACTIVE);
      if (LOWORD(a) == WA_INACTIVE) send(Do::AWAY);
      return 0;
    case WM_ENTERSIZEMOVE:
      SetTimer(w, 1, USER_TIMER_MINIMUM, nullptr);
      return 0;
    case WM_EXITSIZEMOVE:
      KillTimer(w, 1);
      send(Do::PLACE);
      return 0;
    case WM_TIMER:
      send(Do::TICK);
      return 0;
    case WM_SIZE:
      if (grabbed) hold();
      send(Do::PLACE);
      return 0;
    case WM_MOVE:
    case WM_DISPLAYCHANGE:
      if (grabbed) hold();
      send(Do::PLACE);
      return 0;
    case WM_DPICHANGED: {
      const RECT *r = (const RECT *)b;
      if (!wide) SetWindowPos(w, nullptr, r->left, r->top, r->right - r->left, r->bottom - r->top, SWP_NOZORDER | SWP_NOACTIVATE);
      return 0;
    }
    case WM_GETMINMAXINFO: {
      RECT r = {0, 0, 640, 360};
      AdjustWindowRect(&r, WS_OVERLAPPEDWINDOW, FALSE);
      ((MINMAXINFO *)b)->ptMinTrackSize = {r.right - r.left, r.bottom - r.top};
      return 0;
    }
    case WM_ERASEBKGND:
      return 1;
    case WM_PAINT:
      ValidateRect(w, nullptr);
      return 0;
    case WM_CLOSE:
      send(Do::CLOSE);
      return 0;
    case WM_QUERYENDSESSION:
      return TRUE;
    case WM_ENDSESSION:
      if (a) send(Do::CLOSE, 0, false, true);
      return 0;
  }
  return DefWindowProcW(w, m, a, b);
}

static void APIENTRY glSays(GLenum, GLenum type, GLuint id, GLenum severity, GLsizei, const GLchar *text, const void *) {
  if (severity != GL_DEBUG_SEVERITY_NOTIFICATION) fprintf(stderr, "OpenGL %x %u: %s\n", type, id, text);
}
static void openGL() {
  PIXELFORMATDESCRIPTOR p = {};
  p.nSize = sizeof p;
  p.nVersion = 1;
  p.dwFlags = PFD_DRAW_TO_WINDOW | PFD_SUPPORT_OPENGL | PFD_DOUBLEBUFFER;
  p.iPixelType = PFD_TYPE_RGBA;
  p.cColorBits = 24;
  dc = GetDC(win);
  SetPixelFormat(dc, ChoosePixelFormat(dc, &p), &p);
  const HGLRC old = wglCreateContext(dc);
  if (!old || !wglMakeCurrent(dc, old)) fail("OpenGL could not be started. A newer graphics driver may help.");
  typedef HGLRC(WINAPI * Create)(HDC, HGLRC, const int *);
  const Create create = (Create)(void *)wglGetProcAddress("wglCreateContextAttribsARB");
  const bool debug = _wgetenv(L"GRIDLOCK_GL_DEBUG") != nullptr;
  const int want[] = {0x2091, 4, 0x2092, 1, 0x9126 /*profile*/, 1 /*core*/, 0x2094 /*flags*/, debug ? 1 : 0, 0};
  rc = create ? create(dc, nullptr, want) : nullptr;
  if (!rc) fail("This game needs OpenGL 4.1, which the graphics driver of this PC does not offer.");
  wglMakeCurrent(dc, rc);
  wglDeleteContext(old);
  const HMODULE lib = GetModuleHandleW(L"opengl32.dll");
  auto find = [&](const char *n) {
    void *f = (void *)wglGetProcAddress(n);
    if ((INT_PTR)f >= -1 && (INT_PTR)f <= 3) f = (void *)GetProcAddress(lib, n);
    if (!f) fail((std::string("The graphics driver lacks ") + n + ".").c_str());
    return f;
  };
#define X(name, type) name = (type)find(#name);
  PLAT_GL(X)
#undef X
  if (const auto every = (BOOL(WINAPI *)(int))(void *)wglGetProcAddress("wglSwapIntervalEXT")) every(1);
  if (debug)
    if (const auto on = (PFNGLDEBUGMESSAGECALLBACKPROC)(void *)wglGetProcAddress("glDebugMessageCallback")) {
      const auto name = (PFNGLGETSTRINGPROC)find("glGetString");
      fprintf(stderr, "%s, OpenGL %s\n", (const char *)name(GL_RENDERER), (const char *)name(GL_VERSION));
      ((PFNGLENABLEPROC)find("glEnable"))(GL_DEBUG_OUTPUT_SYNCHRONOUS);
      on(glSays, nullptr);
    }
}
void open(const char *title, void (*fn)(const Event &)) {
  timeBeginPeriod(1);
  DisableProcessWindowsGhosting();  // the first start, when the driver compiles the shaders, is long but not stuck
  const HINSTANCE me = GetModuleHandleW(nullptr);
  WNDCLASSEXW c = {};
  c.cbSize = sizeof c;
  c.style = CS_OWNDC;
  c.lpfnWndProc = proc;
  c.hInstance = me;
  c.hIcon = (HICON)LoadImageW(me, MAKEINTRESOURCEW(1), IMAGE_ICON, GetSystemMetrics(SM_CXICON), GetSystemMetrics(SM_CYICON), 0);
  c.hIconSm = (HICON)LoadImageW(me, MAKEINTRESOURCEW(1), IMAGE_ICON, GetSystemMetrics(SM_CXSMICON), GetSystemMetrics(SM_CYSMICON), 0);
  c.hbrBackground = (HBRUSH)GetStockObject(BLACK_BRUSH);
  c.lpszClassName = L"Gridlock02";
  RegisterClassExW(&c);
  RECT s;
  SystemParametersInfoW(SPI_GETWORKAREA, 0, &s, 0);
  const double sw = s.right - s.left, sh = s.bottom - s.top, k = GetDpiForSystem() / 96., h = std::min(std::min(1440 * k, sw * .92) * .5625, sh * .9);
  RECT r = {0, 0, (LONG)(h / .5625), (LONG)h};
  AdjustWindowRectExForDpi(&r, WS_OVERLAPPEDWINDOW, FALSE, 0, GetDpiForSystem());
  const int w = r.right - r.left, t = r.bottom - r.top;
  win = CreateWindowExW(0, c.lpszClassName, utf16(title).c_str(), WS_OVERLAPPEDWINDOW, s.left + ((int)sw - w) / 2, s.top + ((int)sh - t) / 2, w, t, nullptr,
                        nullptr, me, nullptr);
  if (!win) fail("The window could not be opened.");
  openGL();
  const RAWINPUTDEVICE mouse = {1, 2, 0, win};
  RegisterRawInputDevices(&mouse, 1, sizeof mouse);
  tell = fn;
}
void show() {
  ShowWindow(win, SW_SHOWNORMAL);
  SetForegroundWindow(win);
}
void hide() {
  tell = nullptr;
  grab(false);
  stickyKeys(false);
  ShowWindow(win, SW_HIDE);
}
void pump() {
  MSG m;
  while (PeekMessageW(&m, nullptr, 0, 0, PM_REMOVE)) {
    TranslateMessage(&m);
    DispatchMessageW(&m);
  }
}
void swap() { SwapBuffers(dc); }
void size(int &w, int &h) {
  RECT r;
  GetClientRect(win, &r);
  w = r.right;
  h = r.bottom;
}
float dots() { return GetDpiForWindow(win) / 96.f; }
double hertz() {
  MONITORINFOEXW i;
  i.cbSize = sizeof i;
  DEVMODEW d = {};
  d.dmSize = sizeof d;
  if (!GetMonitorInfoW(MonitorFromWindow(win, MONITOR_DEFAULTTONEAREST), &i) || !EnumDisplaySettingsW(i.szDevice, ENUM_CURRENT_SETTINGS, &d)) return 0;
  return d.dmDisplayFrequency;
}
bool active() { return GetForegroundWindow() == win; }
bool seen() { return !IsIconic(win); }
bool full() { return wide; }
void toggleFull() {
  const LONG_PTR style = GetWindowLongPtrW(win, GWL_STYLE);
  wide = !wide;
  if (wide) {
    MONITORINFO i;
    i.cbSize = sizeof i;
    GetWindowPlacement(win, &before);
    GetMonitorInfoW(MonitorFromWindow(win, MONITOR_DEFAULTTONEAREST), &i);
    SetWindowLongPtrW(win, GWL_STYLE, (style & ~(LONG_PTR)WS_OVERLAPPEDWINDOW) | WS_POPUP);
    SetWindowPos(win, HWND_TOP, i.rcMonitor.left, i.rcMonitor.top, i.rcMonitor.right - i.rcMonitor.left, i.rcMonitor.bottom - i.rcMonitor.top,
                 SWP_FRAMECHANGED | SWP_NOOWNERZORDER);
  } else {
    SetWindowLongPtrW(win, GWL_STYLE, (style & ~(LONG_PTR)WS_POPUP) | WS_OVERLAPPEDWINDOW);
    SetWindowPlacement(win, &before);
    SetWindowPos(win, nullptr, 0, 0, 0, 0, SWP_FRAMECHANGED | SWP_NOMOVE | SWP_NOSIZE | SWP_NOZORDER | SWP_NOOWNERZORDER);
  }
}
bool pointer(int &x, int &y) {
  POINT p;
  RECT r;
  GetCursorPos(&p);
  ScreenToClient(win, &p);
  GetClientRect(win, &r);
  x = p.x;
  y = p.y;
  return PtInRect(&r, p);
}

// ---- the clock -----------------------------------------------------------------------
double now() {
  static const double k = [] {
    LARGE_INTEGER f;
    QueryPerformanceFrequency(&f);
    return 1. / (double)f.QuadPart;
  }();
  LARGE_INTEGER t;
  QueryPerformanceCounter(&t);
  return (double)t.QuadPart * k;
}
void nap(double s) {
  static const HANDLE t = CreateWaitableTimerExW(nullptr, nullptr, 2 /*high resolution*/, TIMER_ALL_ACCESS);
  LARGE_INTEGER due;
  due.QuadPart = -(LONGLONG)(s * 1e7);
  if (due.QuadPart >= 0) return;
  if (t && SetWaitableTimer(t, &due, 0, nullptr, nullptr, FALSE))
    WaitForSingleObject(t, INFINITE);
  else
    Sleep((DWORD)(s * 1000));
}

// ---- files -----------------------------------------------------------------------------
const char *home() {
  static const std::string s = [] {
    const wchar_t *w = _wgetenv(L"APPDATA");
    if (!w || !*w) return std::string();
    std::string o((size_t)WideCharToMultiByte(CP_UTF8, 0, w, -1, nullptr, 0, nullptr, nullptr), 0);
    WideCharToMultiByte(CP_UTF8, 0, w, -1, &o[0], (int)o.size(), nullptr, nullptr);
    o.resize(o.size() - 1);
    std::replace(o.begin(), o.end(), '\\', '/');
    return o;
  }();
  return s.c_str();
}
void logTo(const char *file) {
  const HANDLE h = GetStdHandle(STD_ERROR_HANDLE);
  if ((!h || h == INVALID_HANDLE_VALUE || GetFileType(h) == FILE_TYPE_UNKNOWN) && _wfreopen(utf16(file).c_str(), L"w", stderr)) setvbuf(stderr, nullptr, _IONBF, 0);
}
bool replaceFile(const char *from, const char *to) {
  return MoveFileExW(utf16(from).c_str(), utf16(to).c_str(), MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH);
}
void *pages(size_t n) {
  void *p = VirtualAlloc(nullptr, n, MEM_RESERVE | MEM_COMMIT, PAGE_READWRITE);
  if (!p) fail("There is not enough memory.");
  return p;
}
void dropPages(void *p) { VirtualFree(p, 0, MEM_RELEASE); }

// ---- sound -------------------------------------------------------------------------------
// WASAPI in shared mode. Windows converts to whatever the device runs at. When the device goes away or another becomes the default, it starts over there.
template <class T>
struct Com {
  T *p = nullptr;
  ~Com() {
    if (p) p->Release();
  }
  T *operator->() const { return p; }
};
struct Sound {
  Render fn;
  void *self;
  int rate;
  std::atomic<bool> stop{false};
  HANDLE wake = CreateEventW(nullptr, FALSE, FALSE, nullptr);
  std::thread th;

  static std::wstring name(IMMDevice *d) {
    LPWSTR s = nullptr;
    if (!d || FAILED(d->GetId(&s))) return L"";
    const std::wstring o = s;
    CoTaskMemFree(s);
    return o;
  }
  void session(IMMDeviceEnumerator *all) {
    Com<IMMDevice> dev;
    Com<IAudioClient> client;
    Com<IAudioRenderClient> out;
    if (FAILED(all->GetDefaultAudioEndpoint(eRender, eConsole, &dev.p))) return;
    const std::wstring id = name(dev.p);
    if (FAILED(dev->Activate(__uuidof(IAudioClient), CLSCTX_ALL, nullptr, (void **)&client.p))) return;
    WAVEFORMATEX f = {};
    f.wFormatTag = WAVE_FORMAT_IEEE_FLOAT;
    f.nChannels = 2;
    f.nSamplesPerSec = (DWORD)rate;
    f.wBitsPerSample = 32;
    f.nBlockAlign = 8;
    f.nAvgBytesPerSec = (DWORD)rate * 8;
    UINT32 size = 0;
    if (FAILED(client->Initialize(AUDCLNT_SHAREMODE_SHARED,
                                  AUDCLNT_STREAMFLAGS_EVENTCALLBACK | AUDCLNT_STREAMFLAGS_AUTOCONVERTPCM | AUDCLNT_STREAMFLAGS_SRC_DEFAULT_QUALITY, 400000, 0, &f,
                                  nullptr)) ||
        FAILED(client->SetEventHandle(wake)) || FAILED(client->GetBufferSize(&size)) ||
        FAILED(client->GetService(__uuidof(IAudioRenderClient), (void **)&out.p)) || FAILED(client->Start()))
      return;
    std::vector<float> l(512), r(512);
    double check = now();
    while (!stop) {
      WaitForSingleObject(wake, 200);
      UINT32 used = 0;
      if (FAILED(client->GetCurrentPadding(&used))) return;
      for (UINT32 left = size - used; left && !stop;) {
        const UINT32 n = std::min<UINT32>(left, 512);
        BYTE *b;
        if (FAILED(out->GetBuffer(n, &b))) return;
        fn(self, l.data(), r.data(), (int)n);
        for (UINT32 i = 0; i < n; i++) {
          ((float *)b)[i * 2] = l[i];
          ((float *)b)[i * 2 + 1] = r[i];
        }
        out->ReleaseBuffer(n, 0);
        left -= n;
      }
      if (now() - check > 1) {
        check = now();
        Com<IMMDevice> d;
        if (SUCCEEDED(all->GetDefaultAudioEndpoint(eRender, eConsole, &d.p)) && name(d.p) != id) break;
      }
    }
    client->Stop();
  }
  void run() {
    CoInitializeEx(nullptr, COINIT_MULTITHREADED);
    DWORD task = 0;
    AvSetMmThreadCharacteristicsW(L"Pro Audio", &task);
    __builtin_ia32_ldmxcsr(__builtin_ia32_stmxcsr() | 0x8040);  // the tails of the echoes must not end in numbers too small to be quick
    {
      Com<IMMDeviceEnumerator> all;
      if (SUCCEEDED(CoCreateInstance(__uuidof(MMDeviceEnumerator), nullptr, CLSCTX_ALL, __uuidof(IMMDeviceEnumerator), (void **)&all.p)))
        while (!stop) {
          session(all.p);
          for (int i = 0; i < 5 && !stop; i++) Sleep(100);
        }
    }
    CoUninitialize();
  }
};
void *soundStart(Render fn, void *self, int rate) {
  Sound *s = new Sound;
  s->fn = fn;
  s->self = self;
  s->rate = rate;
  s->th = std::thread([s] { s->run(); });
  return s;
}
void soundStop(void *p) {
  Sound *s = (Sound *)p;
  s->stop = true;
  SetEvent(s->wake);
  s->th.join();
  CloseHandle(s->wake);
  delete s;
}
}  // namespace plat
