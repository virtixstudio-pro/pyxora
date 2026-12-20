// Pyxora : moteur 2D en C++17, un seul en-tête, zéro dépendance ici.
// Rendu logiciel (framebuffer ARGB). Un fichier "platform_xxx.cpp" par OS.
//
// Un jeu complet en quelques lignes :
//
//   #include "pyxora.hpp"
//   using namespace pyx;
//   int main() {
//     Pyxora g("Mon jeu", 640, 480);
//     float x = 100;
//     return g.run([&](Pyxora& g) {          // appelé 60 fois par seconde
//       if (g.key(Key::Right)) x += 200 * g.dt();
//       g.clear(colors::blue);
//       g.rect(x, 200, 32, 32, colors::yellow);
//     });
//   }
#pragma once
#include <algorithm>
#include <cctype>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <functional>
#include <initializer_list>
#include <memory>
#include <string>
#include <thread>
#include <vector>

namespace pyx {

// ---------------------------------------------------------------- maths
struct Vec2 {
  float x = 0, y = 0;
  Vec2 operator+(Vec2 o) const { return {x + o.x, y + o.y}; }
  Vec2 operator-(Vec2 o) const { return {x - o.x, y - o.y}; }
  Vec2 operator*(float s) const { return {x * s, y * s}; }
  Vec2& operator+=(Vec2 o) { x += o.x; y += o.y; return *this; }
  float len() const { return std::sqrt(x * x + y * y); }
  Vec2 norm() const { float l = len(); return l > 0 ? Vec2{x / l, y / l} : Vec2{}; }
};

struct Rect {
  float x = 0, y = 0, w = 0, h = 0;
  bool hits(const Rect& o) const { return x < o.x + o.w && o.x < x + w && y < o.y + o.h && o.y < y + h; }
  bool contains(float px, float py) const { return px >= x && px < x + w && py >= y && py < y + h; }
};

// -------------------------------------------------------------- couleurs
struct Color {
  uint8_t r = 0, g = 0, b = 0, a = 255;
  uint32_t pack() const { return (uint32_t(a) << 24) | (uint32_t(r) << 16) | (uint32_t(g) << 8) | b; }
};
inline Color rgb(int r, int g, int b, int a = 255) { return {uint8_t(r), uint8_t(g), uint8_t(b), uint8_t(a)}; }

namespace colors {
constexpr Color black{0, 0, 0, 255}, white{255, 255, 255, 255}, gray{128, 128, 128, 255},
    red{235, 64, 52, 255}, green{60, 200, 90, 255}, blue{66, 135, 245, 255},
    yellow{250, 215, 50, 255}, orange{245, 150, 40, 255}, purple{150, 90, 220, 255},
    cyan{60, 210, 220, 255}, pink{250, 130, 190, 255}, brown{140, 90, 50, 255},
    night{18, 20, 36, 255};
}

// ---------------------------------------------------------------- canvas
class Canvas {
 public:
  Canvas(int w, int h, uint32_t fill = 0xFF000000u) : w_(w), h_(h), px_(size_t(w) * h, fill) {}
  int w() const { return w_; }
  int h() const { return h_; }
  const uint32_t* data() const { return px_.data(); }
  void put(int x, int y, uint32_t argb) { px_[size_t(y) * w_ + x] = argb; }
  uint32_t get(int x, int y) const { return px_[size_t(y) * w_ + x]; }

  void clear(Color c) { std::fill(px_.begin(), px_.end(), c.pack()); }

  void pixel(int x, int y, Color c) {
    if (unsigned(x) >= unsigned(w_) || unsigned(y) >= unsigned(h_) || c.a == 0) return;
    uint32_t& d = px_[size_t(y) * w_ + x];
    if (c.a == 255) { d = c.pack(); return; }
    uint32_t a = c.a, ia = 255 - a;
    uint32_t r = (c.r * a + ((d >> 16) & 255) * ia) / 255;
    uint32_t g = (c.g * a + ((d >> 8) & 255) * ia) / 255;
    uint32_t b = (c.b * a + (d & 255) * ia) / 255;
    d = 0xFF000000u | (r << 16) | (g << 8) | b;
  }

  void rect(int x, int y, int w, int h, Color c) {
    int x0 = std::max(x, 0), y0 = std::max(y, 0);
    int x1 = std::min(x + w, w_), y1 = std::min(y + h, h_);
    if (x0 >= x1 || y0 >= y1) return;
    if (c.a == 255) {
      uint32_t p = c.pack();
      for (int j = y0; j < y1; ++j)
        std::fill(px_.begin() + size_t(j) * w_ + x0, px_.begin() + size_t(j) * w_ + x1, p);
    } else {
      for (int j = y0; j < y1; ++j)
        for (int i = x0; i < x1; ++i) pixel(i, j, c);
    }
  }

  void line(int x0, int y0, int x1, int y1, Color c) {  // Bresenham
    int dx = std::abs(x1 - x0), sx = x0 < x1 ? 1 : -1;
    int dy = -std::abs(y1 - y0), sy = y0 < y1 ? 1 : -1;
    int err = dx + dy;
    for (;;) {
      pixel(x0, y0, c);
      if (x0 == x1 && y0 == y1) break;
      int e2 = 2 * err;
      if (e2 >= dy) { err += dy; x0 += sx; }
      if (e2 <= dx) { err += dx; y0 += sy; }
    }
  }

  void circle(int cx, int cy, int r, Color c) {  // disque plein
    for (int j = -r; j <= r; ++j) {
      int half = int(std::sqrt(float(r * r - j * j)));
      rect(cx - half, cy + j, 2 * half + 1, 1, c);
    }
  }

  void blit(const Canvas& s, int x, int y, int scale = 1) {  // sprite avec alpha
    for (int j = 0; j < s.h_; ++j)
      for (int i = 0; i < s.w_; ++i) {
        uint32_t p = s.px_[size_t(j) * s.w_ + i];
        if (!(p >> 24)) continue;
        rect(x + i * scale, y + j * scale, scale, scale,
             {uint8_t(p >> 16), uint8_t(p >> 8), uint8_t(p), uint8_t(p >> 24)});
      }
  }

 private:
  int w_, h_;
  std::vector<uint32_t> px_;
};

// ----------------------------------------------------- sprites en ASCII art
// Chaque lettre = une couleur : r g b y o p c n(marron) m(rose) w k(noir) x(gris), '.' = vide
inline bool artColor(char ch, Color& c) {
  switch (ch) {
    case 'r': c = colors::red; return true;
    case 'g': c = colors::green; return true;
    case 'b': c = colors::blue; return true;
    case 'y': c = colors::yellow; return true;
    case 'o': c = colors::orange; return true;
    case 'p': c = colors::purple; return true;
    case 'c': c = colors::cyan; return true;
    case 'n': c = colors::brown; return true;
    case 'm': c = colors::pink; return true;
    case 'w': c = colors::white; return true;
    case 'k': c = colors::black; return true;
    case 'x': c = colors::gray; return true;
    default: return false;
  }
}

inline Canvas sprite(std::initializer_list<const char*> rows) {
  int w = 0;
  for (auto r : rows) w = std::max<int>(w, int(std::strlen(r)));
  Canvas c(w, int(rows.size()), 0);
  int y = 0;
  for (auto r : rows) {
    for (int x = 0; r[x]; ++x) {
      Color col;
      if (artColor(r[x], col)) c.put(x, y, col.pack());
    }
    ++y;
  }
  return c;
}

// ---------------------------------------------------------------- entrées
enum class Key { Left, Right, Up, Down, Space, Escape, W, A, S, D, VolUp, VolDown, Count };

struct Input {
  static constexpr int N = int(Key::Count);
  bool cur[N] = {}, prev[N] = {};
  bool mouse[3] = {}, mousePrev[3] = {};
  int mx = 0, my = 0;
  bool quit = false;
  bool volCursor = true;  // curseur pilote par les boutons volume (Android)

  bool down(Key k) const { return cur[int(k)]; }
  bool pressed(Key k) const { return cur[int(k)] && !prev[int(k)]; }
  bool clicked(int b = 0) const { return mouse[b] && !mousePrev[b]; }
  void endFrame() {
    std::memcpy(prev, cur, sizeof cur);
    std::memcpy(mousePrev, mouse, sizeof mouse);
  }
};

// ------------------------------------------------ interfaces bas niveau
class Platform {  // à implémenter par OS (voir platform_x11.cpp)
 public:
  virtual ~Platform() = default;
  virtual void poll(Input& in) = 0;
  virtual void present(const Canvas& c) = 0;
  virtual double time() const = 0;
  static std::unique_ptr<Platform> create(const char* title, int w, int h);
};

struct Game {
  virtual ~Game() = default;
  virtual void start(Canvas&) {}                  // appelé une fois au début
  virtual void update(float dt, Input& in) = 0;   // pas fixe de 1/60 s
  virtual void draw(Canvas&) {}
};

inline int run(Game& g, const char* title, int w, int h) {
  auto plat = Platform::create(title, w, h);
  if (!plat) return 1;
  Canvas canvas(w, h);
  Input in;
  g.start(canvas);
  const double step = 1.0 / 60.0;
  double acc = 0, last = plat->time();
  while (!in.quit) {
    plat->poll(in);
    double now = plat->time();
    acc += std::min(now - last, 0.25);
    last = now;
    bool ran = false;
    while (acc >= step) {
      g.update(float(step), in);
      in.endFrame();
      acc -= step;
      ran = true;
    }
    if (ran) {
      g.draw(canvas);
      plat->present(canvas);
    } else {
      std::this_thread::sleep_for(std::chrono::milliseconds(2));
    }
  }
  return 0;
}

// --------------------------------------------------------- texte (5x7)
inline const uint8_t* glyph(char ch) {
  static const char order[] = "0123456789ABCDEFGHIJKLMNOPQRSTUVWXYZ:-.! ";
  static const uint8_t f[][5] = {
      {0x3E, 0x51, 0x49, 0x45, 0x3E}, {0x00, 0x42, 0x7F, 0x40, 0x00}, {0x42, 0x61, 0x51, 0x49, 0x46},
      {0x21, 0x41, 0x45, 0x4B, 0x31}, {0x18, 0x14, 0x12, 0x7F, 0x10}, {0x27, 0x45, 0x45, 0x45, 0x39},
      {0x3C, 0x4A, 0x49, 0x49, 0x30}, {0x01, 0x71, 0x09, 0x05, 0x03}, {0x36, 0x49, 0x49, 0x49, 0x36},
      {0x06, 0x49, 0x49, 0x29, 0x1E},  // 0-9
      {0x7E, 0x11, 0x11, 0x11, 0x7E}, {0x7F, 0x49, 0x49, 0x49, 0x36}, {0x3E, 0x41, 0x41, 0x41, 0x22},
      {0x7F, 0x41, 0x41, 0x22, 0x1C}, {0x7F, 0x49, 0x49, 0x49, 0x41}, {0x7F, 0x09, 0x09, 0x09, 0x01},
      {0x3E, 0x41, 0x49, 0x49, 0x7A}, {0x7F, 0x08, 0x08, 0x08, 0x7F}, {0x00, 0x41, 0x7F, 0x41, 0x00},
      {0x20, 0x40, 0x41, 0x3F, 0x01}, {0x7F, 0x08, 0x14, 0x22, 0x41}, {0x7F, 0x40, 0x40, 0x40, 0x40},
      {0x7F, 0x02, 0x0C, 0x02, 0x7F}, {0x7F, 0x04, 0x08, 0x10, 0x7F}, {0x3E, 0x41, 0x41, 0x41, 0x3E},
      {0x7F, 0x09, 0x09, 0x09, 0x06}, {0x3E, 0x41, 0x51, 0x21, 0x5E}, {0x7F, 0x09, 0x19, 0x29, 0x46},
      {0x46, 0x49, 0x49, 0x49, 0x31}, {0x01, 0x01, 0x7F, 0x01, 0x01}, {0x3F, 0x40, 0x40, 0x40, 0x3F},
      {0x1F, 0x20, 0x40, 0x20, 0x1F}, {0x3F, 0x40, 0x38, 0x40, 0x3F}, {0x63, 0x14, 0x08, 0x14, 0x63},
      {0x07, 0x08, 0x70, 0x08, 0x07}, {0x61, 0x51, 0x49, 0x45, 0x43},  // A-Z
      {0x00, 0x36, 0x36, 0x00, 0x00}, {0x08, 0x08, 0x08, 0x08, 0x08}, {0x00, 0x60, 0x60, 0x00, 0x00},
      {0x00, 0x00, 0x5F, 0x00, 0x00}, {0x00, 0x00, 0x00, 0x00, 0x00}};  // : - . ! espace
  const char* p = std::strchr(order, std::toupper(static_cast<unsigned char>(ch)));
  return (p && *p) ? f[p - order] : nullptr;
}

// ------------------------------------------------- l'API facile : Pyxora
class Pyxora : public Game {
 public:
  Pyxora(const char* title = "Pyxora", int w = 640, int h = 480) : title_(title), w_(w), h_(h) {}

  // Lance le jeu : "loop" est appelée 60 fois par seconde. Échap quitte.
  int run(std::function<void(Pyxora&)> loop) {
    loop_ = std::move(loop);
    return pyx::run(*this, title_.c_str(), w_, h_);
  }

  // infos
  int width() const { return w_; }
  int height() const { return h_; }
  float dt() const { return dt_; }
  float time() const { return t_; }
  void quit() { if (in_) in_->quit = true; }
  bool& volumeCursor() { return in_->volCursor; }  // active/desactive le curseur volume

  // clavier / souris
  bool key(Key k) const { return in_->down(k); }          // maintenue
  bool pressed(Key k) const { return in_->pressed(k); }   // vient d'être appuyée
  float mouseX() const { return float(in_->mx); }
  float mouseY() const { return float(in_->my); }
  bool click() const { return in_->clicked(0); }
  bool mouseDown(int b = 0) const { return in_->mouse[b]; }

  // dessin
  void clear(Color c = colors::black) { cv_->clear(c); }
  void rect(float x, float y, float w, float h, Color c) { cv_->rect(int(x), int(y), int(w), int(h), c); }
  void rect(const Rect& r, Color c) { rect(r.x, r.y, r.w, r.h, c); }
  void circle(float x, float y, float r, Color c) { cv_->circle(int(x), int(y), int(r), c); }
  void line(float x0, float y0, float x1, float y1, Color c) { cv_->line(int(x0), int(y0), int(x1), int(y1), c); }
  void image(const Canvas& s, float x, float y, int scale = 1) { cv_->blit(s, int(x), int(y), scale); }
  void text(float x, float y, const std::string& s, Color c = colors::white, int scale = 2) {
    int cx = int(x);
    for (char ch : s) {
      if (const uint8_t* g = glyph(ch))
        for (int col = 0; col < 5; ++col)
          for (int row = 0; row < 7; ++row)
            if ((g[col] >> row) & 1) cv_->rect(cx + col * scale, int(y) + row * scale, scale, scale, c);
      cx += 6 * scale;
    }
  }

  // outils
  float random(float a, float b) {  // nombre au hasard entre a et b
    seed_ = seed_ * 1664525u + 1013904223u;
    return a + (b - a) * ((seed_ >> 8) / 16777216.f);
  }

 private:
  void start(Canvas& c) override { cv_ = &c; }
  void update(float dt, Input& in) override {
    in_ = &in;
    dt_ = dt;
    t_ += dt;
    if (in.pressed(Key::Escape)) in.quit = true;
    if (loop_) loop_(*this);
  }

  std::string title_;
  int w_, h_;
  std::function<void(Pyxora&)> loop_;
  Canvas* cv_ = nullptr;
  Input* in_ = nullptr;
  float dt_ = 1.f / 60.f, t_ = 0;
  uint32_t seed_ = 2463534242u;
};

}  // namespace pyx
