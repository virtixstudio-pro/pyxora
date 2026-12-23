// Couche plateforme X11 : fenêtre, entrées, affichage du framebuffer.
#include <X11/XKBlib.h>
#include <X11/Xlib.h>
#include <X11/Xutil.h>
#include <X11/keysym.h>

#include <cstdio>

#include "pyxora.hpp"

namespace pyx {
namespace {

struct X11Platform : Platform {
  Display* dpy = nullptr;
  ::Window win = 0;
  GC gc = nullptr;
  Atom wmDelete = 0;
  int scr = 0;
  std::chrono::steady_clock::time_point t0 = std::chrono::steady_clock::now();

  ~X11Platform() override {
    if (gc) XFreeGC(dpy, gc);
    if (win) XDestroyWindow(dpy, win);
    if (dpy) XCloseDisplay(dpy);
  }

  bool init(const char* title, int w, int h) {
    dpy = XOpenDisplay(nullptr);
    if (!dpy) {
      std::fprintf(stderr, "Impossible d'ouvrir X11 (variable DISPLAY ?)\n");
      return false;
    }
    scr = DefaultScreen(dpy);
    win = XCreateSimpleWindow(dpy, RootWindow(dpy, scr), 0, 0, w, h, 0, 0, BlackPixel(dpy, scr));
    XStoreName(dpy, win, title);

    XSizeHints hints{};  // taille fixe
    hints.flags = PMinSize | PMaxSize;
    hints.min_width = hints.max_width = w;
    hints.min_height = hints.max_height = h;
    XSetWMNormalHints(dpy, win, &hints);

    XSelectInput(dpy, win,
                 KeyPressMask | KeyReleaseMask | ButtonPressMask | ButtonReleaseMask |
                     PointerMotionMask | StructureNotifyMask);
    wmDelete = XInternAtom(dpy, "WM_DELETE_WINDOW", False);
    XSetWMProtocols(dpy, win, &wmDelete, 1);
    XkbSetDetectableAutoRepeat(dpy, True, nullptr);  // pas de faux release en répétition
    gc = XCreateGC(dpy, win, 0, nullptr);
    XMapWindow(dpy, win);
    return true;
  }

  static int mapKey(KeySym ks) {
    switch (ks) {
      case XK_Left: return int(Key::Left);
      case XK_Right: return int(Key::Right);
      case XK_Up: return int(Key::Up);
      case XK_Down: return int(Key::Down);
      case XK_space: return int(Key::Space);
      case XK_Escape: return int(Key::Escape);
      case XK_w: case XK_W: return int(Key::W);
      case XK_a: case XK_A: return int(Key::A);
      case XK_s: case XK_S: return int(Key::S);
      case XK_d: case XK_D: return int(Key::D);
      case XK_z: case XK_Z: return int(Key::Z);
      case XK_x: case XK_X: return int(Key::X);
      case XK_Return: case XK_KP_Enter: return int(Key::Enter);
      case XK_e: case XK_E: return int(Key::E);
      case XK_p: case XK_P: return int(Key::P);
      case XK_r: case XK_R: return int(Key::R);
      default: return -1;
    }
  }

  void poll(Input& in) override {
    while (XPending(dpy)) {
      XEvent ev;
      XNextEvent(dpy, &ev);
      switch (ev.type) {
        case KeyPress:
        case KeyRelease: {
          int k = mapKey(XLookupKeysym(&ev.xkey, 0));
          if (k >= 0) in.cur[k] = (ev.type == KeyPress);
          break;
        }
        case ButtonPress:
        case ButtonRelease: {
          int b = int(ev.xbutton.button) - 1;  // 1=gauche 2=milieu 3=droit
          if (b >= 0 && b < 3) in.mouse[b] = (ev.type == ButtonPress);
          break;
        }
        case MotionNotify:
          in.mx = ev.xmotion.x;
          in.my = ev.xmotion.y;
          break;
        case ClientMessage:
          if (Atom(ev.xclient.data.l[0]) == wmDelete) in.quit = true;
          break;
        default: break;
      }
    }
  }

  void present(const Canvas& c) override {
    XImage* img = XCreateImage(dpy, DefaultVisual(dpy, scr), DefaultDepth(dpy, scr), ZPixmap, 0,
                               const_cast<char*>(reinterpret_cast<const char*>(c.data())),
                               c.w(), c.h(), 32, 0);
    XPutImage(dpy, win, gc, img, 0, 0, 0, 0, c.w(), c.h());
    img->data = nullptr;  // le buffer appartient au Canvas
    XDestroyImage(img);
    XSync(dpy, False);
  }

  double time() const override {
    return std::chrono::duration<double>(std::chrono::steady_clock::now() - t0).count();
  }
};

}  // namespace

std::unique_ptr<Platform> Platform::create(const char* title, int w, int h) {
  auto p = std::make_unique<X11Platform>();
  if (!p->init(title, w, h)) return nullptr;
  return p;
}

}  // namespace pyx
