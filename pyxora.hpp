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
#include <array>
#include <cctype>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <functional>
#include <initializer_list>
#include <map>
#include <memory>
#include <string>
#include <thread>
#include <utility>
#include <vector>

#if defined(__GNUC__) || defined(__clang__)
#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Wunused-function"
#pragma GCC diagnostic ignored "-Wunused-parameter"
#pragma GCC diagnostic ignored "-Wsign-compare"
#pragma GCC diagnostic ignored "-Wmissing-field-initializers"
#endif
#define STB_IMAGE_IMPLEMENTATION
#define STB_IMAGE_STATIC
#include "third_party/stb_image.h"
#if defined(__GNUC__) || defined(__clang__)
#pragma GCC diagnostic pop
#endif
// Police vectorielle pour l'interface (texte lisse anti-aliase).
#if defined(__GNUC__) || defined(__clang__)
#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Wunused-function"
#pragma GCC diagnostic ignored "-Wsign-compare"
#pragma GCC diagnostic ignored "-Wmissing-field-initializers"
#endif
#define STBTT_STATIC
#define STB_TRUETYPE_IMPLEMENTATION
#include "third_party/imgui/imstb_truetype.h"
#if defined(__GNUC__) || defined(__clang__)
#pragma GCC diagnostic pop
#endif
#include "pyxora_font.hpp"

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
  uint32_t* data() { return px_.data(); }
  void put(int x, int y, uint32_t argb) { px_[size_t(y) * w_ + x] = argb; }
  uint32_t get(int x, int y) const { return px_[size_t(y) * w_ + x]; }

  void clear(Color c) {
    alphaOverlay_ = false;
    std::fill(px_.begin(), px_.end(), c.pack());
  }
  // Mode surcouche : le canvas devient transparent et compose en alpha
  // source-sur pour etre superpose a une image rendue par le GPU.
  void beginOverlay() {
    alphaOverlay_ = true;
    std::fill(px_.begin(), px_.end(), 0u);
  }
  void endOverlay() { alphaOverlay_ = false; }
  bool alphaOverlay() const { return alphaOverlay_; }

  void pixel(int x, int y, Color c) {
    if (unsigned(x) >= unsigned(w_) || unsigned(y) >= unsigned(h_) || c.a == 0) return;
    uint32_t& d = px_[size_t(y) * w_ + x];
    if (c.a == 255) { d = c.pack(); return; }
    if (alphaOverlay_) {
      uint32_t da = d >> 24;
      if (da == 0) {
        d = (uint32_t(c.a) << 24) | (uint32_t(c.r) << 16) | (uint32_t(c.g) << 8) | c.b;
        return;
      }
      float sa = float(c.a) / 255.f, sd = float(da) / 255.f;
      float outA = sa + sd * (1.f - sa);
      float k = sd * (1.f - sa);
      uint32_t r = uint32_t((c.r * sa + float((d >> 16) & 255) * k) / outA + 0.5f);
      uint32_t g = uint32_t((c.g * sa + float((d >> 8) & 255) * k) / outA + 0.5f);
      uint32_t b = uint32_t((c.b * sa + float(d & 255) * k) / outA + 0.5f);
      uint32_t a = uint32_t(outA * 255.f + 0.5f);
      d = (a << 24) | (std::min(r, 255u) << 16) | (std::min(g, 255u) << 8) | std::min(b, 255u);
      return;
    }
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
  void ellipse(int cx, int cy, int rx, int ry, Color c) {  // ellipse pleine
    if (rx <= 0 || ry <= 0) return;
    for (int j = -ry; j <= ry; ++j) {
      float t = 1.f - float(j * j) / float(ry * ry);
      if (t < 0) continue;
      int half = int(rx * std::sqrt(t));
      rect(cx - half, cy + j, 2 * half + 1, 1, c);
    }
  }

  // Mélange un pixel avec une couverture (0..1) pour des bords lisses.
  void blendPixel(int x, int y, Color c, float cov) {
    if (cov <= 0.f || c.a == 0) return;
    if (cov >= 0.999f) { pixel(x, y, c); return; }
    if (unsigned(x) >= unsigned(w_) || unsigned(y) >= unsigned(h_)) return;
    int a = int(float(c.a) * cov + 0.5f);
    if (a <= 0) return;
    pixel(x, y, Color{c.r, c.g, c.b, uint8_t(a)});
  }

  // Rectangle à coins arrondis lissé par distance signée.
  void roundRectAA(float x, float y, float w, float h, float r, Color c) {
    if (w <= 0.f || h <= 0.f || c.a == 0) return;
    r = std::clamp(r, 0.f, std::min(w, h) * 0.5f);
    int x0 = std::max(0, int(std::floor(x - 1.f)));
    int x1 = std::min(w_, int(std::ceil(x + w + 1.f)));
    int y0 = std::max(0, int(std::floor(y - 1.f)));
    int y1 = std::min(h_, int(std::ceil(y + h + 1.f)));
    float cx = x + w * 0.5f, cy = y + h * 0.5f;
    float hx = w * 0.5f - r, hy = h * 0.5f - r;
    for (int py = y0; py < y1; ++py) {
      float qy = std::fabs(float(py) + 0.5f - cy) - hy;
      for (int px = x0; px < x1; ++px) {
        float qx = std::fabs(float(px) + 0.5f - cx) - hx;
        float ox = std::max(qx, 0.f), oy = std::max(qy, 0.f);
        float d = std::sqrt(ox * ox + oy * oy) + std::min(std::max(qx, qy), 0.f) - r;
        if (d >= 0.5f) continue;
        float cov = 0.5f - d;
        if (cov >= 0.999f && c.a == 255) put(px, py, c.pack());
        else blendPixel(px, py, c, cov);
      }
    }
  }

  // Contour arrondi lissé (trait interieur d'epaisseur t).
  void roundRectStrokeAA(float x, float y, float w, float h, float r, float t, Color c) {
    if (w <= 0.f || h <= 0.f || t <= 0.f || c.a == 0) return;
    r = std::clamp(r, 0.f, std::min(w, h) * 0.5f);
    int x0 = std::max(0, int(std::floor(x - 1.f)));
    int x1 = std::min(w_, int(std::ceil(x + w + 1.f)));
    int y0 = std::max(0, int(std::floor(y - 1.f)));
    int y1 = std::min(h_, int(std::ceil(y + h + 1.f)));
    float cx = x + w * 0.5f, cy = y + h * 0.5f;
    float hx = w * 0.5f - r, hy = h * 0.5f - r;
    for (int py = y0; py < y1; ++py) {
      float qy = std::fabs(float(py) + 0.5f - cy) - hy;
      for (int px = x0; px < x1; ++px) {
        float qx = std::fabs(float(px) + 0.5f - cx) - hx;
        float ox = std::max(qx, 0.f), oy = std::max(qy, 0.f);
        float d = std::sqrt(ox * ox + oy * oy) + std::min(std::max(qx, qy), 0.f) - r;
        float dist = d > 0.f ? d : (d < -t ? -t - d : 0.f);
        float cov = 0.5f - dist;
        if (cov > 0.f) blendPixel(px, py, c, cov);
      }
    }
  }

  // Disque lissé.
  void circleAA(float cx, float cy, float r, Color c) {
    if (r <= 0.f || c.a == 0) return;
    int x0 = std::max(0, int(std::floor(cx - r - 1.f)));
    int x1 = std::min(w_, int(std::ceil(cx + r + 1.f)));
    int y0 = std::max(0, int(std::floor(cy - r - 1.f)));
    int y1 = std::min(h_, int(std::ceil(cy + r + 1.f)));
    for (int py = y0; py < y1; ++py) {
      float dy = float(py) + 0.5f - cy;
      for (int px = x0; px < x1; ++px) {
        float dx = float(px) + 0.5f - cx;
        float d = std::sqrt(dx * dx + dy * dy) - r;
        if (d >= 0.5f) continue;
        float cov = 0.5f - d;
        if (cov >= 0.999f && c.a == 255) put(px, py, c.pack());
        else blendPixel(px, py, c, cov);
      }
    }
  }

  // Polygone rempli avec suréchantillonnage 4x4 (pointeur, icônes).
  void polygonAA(const float* xy, int n, Color c) {
    if (n < 3 || c.a == 0) return;
    float minX = xy[0], maxX = xy[0], minY = xy[1], maxY = xy[1];
    for (int i = 1; i < n; ++i) {
      minX = std::min(minX, xy[i * 2]); maxX = std::max(maxX, xy[i * 2]);
      minY = std::min(minY, xy[i * 2 + 1]); maxY = std::max(maxY, xy[i * 2 + 1]);
    }
    int x0 = std::max(0, int(std::floor(minX)));
    int x1 = std::min(w_, int(std::ceil(maxX)));
    int y0 = std::max(0, int(std::floor(minY)));
    int y1 = std::min(h_, int(std::ceil(maxY)));
    auto inside = [&](float px, float py) {
      bool in = false;
      for (int i = 0, j = n - 1; i < n; j = i++) {
        float xi = xy[i * 2], yi = xy[i * 2 + 1];
        float xj = xy[j * 2], yj = xy[j * 2 + 1];
        if (((yi > py) != (yj > py)) && (px < (xj - xi) * (py - yi) / (yj - yi) + xi)) in = !in;
      }
      return in;
    };
    for (int py = y0; py < y1; ++py)
      for (int px = x0; px < x1; ++px) {
        int hit = 0;
        for (int sy = 0; sy < 4; ++sy)
          for (int sx = 0; sx < 4; ++sx)
            if (inside(float(px) + (float(sx) + 0.5f) / 4.f, float(py) + (float(sy) + 0.5f) / 4.f)) ++hit;
        if (hit) blendPixel(px, py, c, float(hit) / 16.f);
      }
  }
  // Triangle plein par balayage horizontal, ecriture directe si opaque.
  void tri(int x0, int y0, int x1, int y1, int x2, int y2, Color c) {
    if (y0 > y1) { std::swap(y0, y1); std::swap(x0, x1); }
    if (y1 > y2) { std::swap(y1, y2); std::swap(x1, x2); }
    if (y0 > y1) { std::swap(y0, y1); std::swap(x0, x1); }
    int total = y2 - y0;
    if (total <= 0) return;
    for (int y = y0; y <= y2; ++y) {
      if (y < 0 || y >= h_) continue;
      float a = float(x0) + float(x2 - x0) * float(y - y0) / float(total);
      float b;
      if (y < y1)
        b = (y1 == y0) ? float(x1)
                       : float(x0) + float(x1 - x0) * float(y - y0) / float(y1 - y0);
      else
        b = (y2 == y1) ? float(x1)
                       : float(x1) + float(x2 - x1) * float(y - y1) / float(y2 - y1);
      int xa = std::max(0, int(std::floor(std::min(a, b))));
      int xb = std::min(w_ - 1, int(std::ceil(std::max(a, b))) - 1);
      if (xa > xb) continue;
      if (c.a == 255) {
        uint32_t p = c.pack();
        std::fill(px_.begin() + size_t(y) * w_ + xa, px_.begin() + size_t(y) * w_ + xb + 1, p);
      } else {
        for (int x = xa; x <= xb; ++x) pixel(x, y, c);
      }
    }
  }

  void blit(const Canvas& s, int x, int y, int scale = 1) {  // sprite avec alpha
    blitRegion(s, 0, 0, s.w_, s.h_, x, y, scale);
  }

  void blitRegion(const Canvas& s, int sx, int sy, int sw, int sh, int x, int y, int scale = 1) {
    if (scale <= 0) return;
    for (int j = 0; j < sh; ++j) {
      int syy = sy + j;
      if (syy < 0 || syy >= s.h_) continue;
      for (int i = 0; i < sw; ++i) {
        int sxx = sx + i;
        if (sxx < 0 || sxx >= s.w_) continue;
        uint32_t p = s.px_[size_t(syy) * s.w_ + sxx];
        if (!(p >> 24)) continue;
        rect(x + i * scale, y + j * scale, scale, scale,
             {uint8_t(p >> 16), uint8_t(p >> 8), uint8_t(p), uint8_t(p >> 24)});
      }
    }
  }

 private:
  int w_, h_;
  std::vector<uint32_t> px_;
  bool alphaOverlay_ = false;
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

// ------------------------------------------------------- images et sprites
inline Canvas decodePng(const std::vector<uint8_t>& bytes) {
  if (bytes.empty()) return Canvas(0, 0, 0);
  int w = 0, h = 0, n = 0;
  unsigned char* p = stbi_load_from_memory(bytes.data(), int(bytes.size()), &w, &h, &n, 4);
  if (!p || w <= 0 || h <= 0) {
    if (p) stbi_image_free(p);
    return Canvas(0, 0, 0);
  }
  Canvas c(w, h, 0);
  for (int y = 0; y < h; ++y)
    for (int x = 0; x < w; ++x) {
      const unsigned char* q = p + (size_t(y) * w + x) * 4;
      c.put(x, y, Color{q[0], q[1], q[2], q[3]}.pack());
    }
  stbi_image_free(p);
  return c;
}

inline Canvas missingTexture() {
  Canvas c(16, 16, 0);
  for (int y = 0; y < 16; ++y)
    for (int x = 0; x < 16; ++x)
      c.put(x, y, (((x / 4) + (y / 4)) & 1) ? rgb(170, 45, 45).pack() : rgb(45, 45, 52).pack());
  return c;
}

struct SpriteSheet {
  std::shared_ptr<Canvas> tex;
  int fw = 0, fh = 0, cols = 0, rows = 0, count = 0;
  bool valid() const { return tex && tex->w() > 0 && fw > 0 && fh > 0 && count > 0; }
  int frameX(int i) const { return cols > 0 ? (i % cols) * fw : 0; }
  int frameY(int i) const { return cols > 0 ? (i / cols) * fh : 0; }
};

inline SpriteSheet makeSheet(const Canvas& tex, int fw, int fh) {
  SpriteSheet s;
  if (fw <= 0 || fh <= 0 || tex.w() < fw || tex.h() < fh) return s;
  s.tex = std::make_shared<Canvas>(tex);
  s.fw = fw; s.fh = fh;
  s.cols = tex.w() / fw; s.rows = tex.h() / fh;
  s.count = s.cols * s.rows;
  return s;
}

struct Animation {
  SpriteSheet sheet;
  std::vector<int> frames;
  float fps = 8, time = 0;
  bool loop = true;
  void reset() { time = 0; }
  void advance(float dt) {
    if (frames.empty() || fps <= 0) return;
    time += dt;
    if (!loop && int(time * fps) >= int(frames.size())) time = float(frames.size()) / fps;
  }
  int frame() const {
    if (frames.empty()) return 0;
    if (fps <= 0) return frames[0];
    int i = int(time * fps);
    if (loop) return frames[size_t(i) % frames.size()];
    if (i >= int(frames.size())) i = int(frames.size()) - 1;
    return frames[size_t(i)];
  }
};

// ------------------------------------------------------------ son et donnees
struct Sound {
  std::vector<int16_t> pcm;
  int rate = 22050, channels = 1;
  bool valid() const { return !pcm.empty(); }
};

inline Sound loadWav(const std::vector<uint8_t>& b) {
  Sound s;
  auto r16 = [&](size_t p) -> unsigned { return unsigned(b[p]) | (unsigned(b[p + 1]) << 8); };
  auto r32 = [&](size_t p) -> uint32_t {
    return uint32_t(b[p]) | (uint32_t(b[p + 1]) << 8) | (uint32_t(b[p + 2]) << 16) | (uint32_t(b[p + 3]) << 24);
  };
  if (b.size() < 44 || std::memcmp(b.data(), "RIFF", 4) != 0 || std::memcmp(b.data() + 8, "WAVE", 4) != 0) return s;
  size_t pos = 12;
  int format = 0, bits = 0, ch = 0, rate = 0;
  const uint8_t* data = nullptr;
  size_t dataSize = 0;
  while (pos + 8 <= b.size()) {
    const uint8_t* id = b.data() + pos;
    size_t sz = r32(pos + 4);
    pos += 8;
    if (pos + sz > b.size()) sz = b.size() - pos;
    if (std::memcmp(id, "fmt ", 4) == 0 && sz >= 16) {
      format = int(r16(pos)); ch = int(r16(pos + 2)); rate = int(r32(pos + 4)); bits = int(r16(pos + 14));
    } else if (std::memcmp(id, "data", 4) == 0) {
      data = b.data() + pos; dataSize = sz;
    }
    pos += sz + (sz & 1);
  }
  if (!data || format != 1 || ch < 1 || ch > 2 || rate <= 0 || (bits != 8 && bits != 16)) return s;
  s.rate = rate; s.channels = ch;
  if (bits == 16) {
    size_t n = dataSize / 2;
    s.pcm.resize(n);
    for (size_t i = 0; i < n; ++i) s.pcm[i] = int16_t(uint16_t(data[i * 2]) | (uint16_t(data[i * 2 + 1]) << 8));
  } else {
    s.pcm.resize(dataSize);
    for (size_t i = 0; i < dataSize; ++i) s.pcm[i] = int16_t((int(data[i]) - 128) << 8);
  }
  return s;
}

inline Sound makeTone(float hz, float seconds, float volume = 0.4f, int rate = 22050) {
  Sound s;
  s.rate = rate; s.channels = 1;
  int n = std::max(1, int(seconds * rate));
  s.pcm.resize(size_t(n));
  for (int i = 0; i < n; ++i) {
    float t = float(i) / rate;
    float env = std::min(1.f, i / (rate * 0.01f)) * std::min(1.f, (n - i) / (rate * 0.04f));
    float v = std::sin(6.2831853f * hz * t) * volume * env;
    s.pcm[size_t(i)] = int16_t(std::clamp(v, -1.f, 1.f) * 32767.f);
  }
  return s;
}

// --------------------------------------------------------- entites, tuiles
struct Prop {
  std::string name;
  float value = 0, lo = 0, hi = 100;
};

struct Entity {
  float x = 0, y = 0, w = 0, h = 0;
  float vx = 0, vy = 0;
  int scale = 1;
  bool active = true, solid = false, grounded = false;
  std::shared_ptr<Canvas> image;
  SpriteSheet sheet;
  std::vector<int> frames;
  float fps = 0, animTime = 0;
  int frame = 0;
  bool loopAnim = true;
  std::vector<Prop> props;

  Entity& prop(const std::string& name, float value, float lo, float hi) {
    for (auto& p : props)
      if (p.name == name) { p.value = value; p.lo = lo; p.hi = hi; return *this; }
    props.push_back({name, value, lo, hi});
    return *this;
  }
  Prop* findProp(const std::string& name) {
    for (auto& p : props) if (p.name == name) return &p;
    return nullptr;
  }
  const Prop* findProp(const std::string& name) const {
    for (const auto& p : props) if (p.name == name) return &p;
    return nullptr;
  }

  Rect rect() const { return {x, y, w, h}; }
  bool hits(const Entity& o) const { return active && o.active && rect().hits(o.rect()); }
  void move(float dt) { x += vx * dt; y += vy * dt; }
  void updateAnim(float dt) {
    if (frames.empty() || fps <= 0) return;
    animTime += dt;
    int i = int(animTime * fps);
    if (loopAnim) frame = frames[size_t(i) % frames.size()];
    else frame = frames[size_t(std::min(i, int(frames.size()) - 1))];
  }
  Entity& animate(int fw, int fh, int count, float fpsValue = 8, bool loop = true) {
    if (!image) return *this;
    sheet = makeSheet(*image, fw, fh);
    frames.clear();
    int n = std::min(count, sheet.count);
    for (int i = 0; i < n; ++i) frames.push_back(i);
    fps = fpsValue; loopAnim = loop; animTime = 0;
    frame = frames.empty() ? 0 : frames[0];
    w = float(sheet.fw * scale); h = float(sheet.fh * scale);
    return *this;
  }
  Entity& play(const SpriteSheet& s, const std::vector<int>& fr, float fpsValue = 8, bool loop = true) {
    sheet = s; frames = fr; fps = fpsValue; loopAnim = loop; animTime = 0;
    frame = frames.empty() ? 0 : frames[0];
    w = float(sheet.fw * scale); h = float(sheet.fh * scale);
    return *this;
  }
};

struct Tilemap {
  SpriteSheet tileset;
  int cols = 0, rows = 0, tileSize = 16;
  std::vector<int> cells;  // -1 = vide, sinon index de tuile dans tileset
  std::vector<uint8_t> solid;

  void resize(int c, int r, int t = 16) {
    cols = c; rows = r; tileSize = t;
    cells.assign(size_t(c) * r, -1);
  }
  int at(int c, int r) const {
    if (c < 0 || r < 0 || c >= cols || r >= rows) return -1;
    return cells[size_t(r) * cols + c];
  }
  void set(int c, int r, int tile) {
    if (c >= 0 && r >= 0 && c < cols && r < rows) cells[size_t(r) * cols + c] = tile;
  }
  bool solidCell(int c, int r) const {
    int t = at(c, r);
    if (t < 0) return false;
    return size_t(t) >= solid.size() ? true : solid[size_t(t)] != 0;
  }
  bool solidAt(float x, float y) const {
    return solidCell(int(std::floor(x / tileSize)), int(std::floor(y / tileSize)));
  }
  float pixelW() const { return float(cols * tileSize); }
  float pixelH() const { return float(rows * tileSize); }

  bool move(Entity& e, float dt) const {
    bool hit = false;
    const float eps = 0.001f;
    auto colsRange = [&](float x, int& c0, int& c1) {
      c0 = int(std::floor(x / tileSize));
      c1 = int(std::floor((x + std::max(0.f, e.w - eps)) / tileSize));
    };
    auto rowsRange = [&](float y, int& r0, int& r1) {
      r0 = int(std::floor(y / tileSize));
      r1 = int(std::floor((y + std::max(0.f, e.h - eps)) / tileSize));
    };
    e.x += e.vx * dt;
    int c0, c1, r0, r1;
    colsRange(e.x, c0, c1); rowsRange(e.y, r0, r1);
    bool hitX = false;
    for (int r = r0; r <= r1 && !hitX; ++r)
      for (int c = c0; c <= c1; ++c)
        if (solidCell(c, r)) {
          if (e.vx > 0) e.x = float(c * tileSize) - e.w;
          else if (e.vx < 0) e.x = float((c + 1) * tileSize);
          e.vx = 0; hitX = true; hit = true; break;
        }
    e.y += e.vy * dt;
    e.grounded = false;
    colsRange(e.x, c0, c1); rowsRange(e.y, r0, r1);
    bool hitY = false;
    for (int r = r0; r <= r1 && !hitY; ++r)
      for (int c = c0; c <= c1; ++c)
        if (solidCell(c, r)) {
          if (e.vy > 0) { e.y = float(r * tileSize) - e.h; e.grounded = true; }
          else if (e.vy < 0) { e.y = float((r + 1) * tileSize); }
          e.vy = 0; hitY = true; hit = true; break;
        }
    return hit;
  }
  bool collides(const Rect& r) const {
    if (r.w <= 0 || r.h <= 0) return false;
    int c0 = int(std::floor(r.x / tileSize));
    int c1 = int(std::floor((r.x + r.w - 0.001f) / tileSize));
    int r0 = int(std::floor(r.y / tileSize));
    int r1 = int(std::floor((r.y + r.h - 0.001f) / tileSize));
    for (int rr = r0; rr <= r1; ++rr)
      for (int cc = c0; cc <= c1; ++cc)
        if (solidCell(cc, rr)) return true;
    return false;
  }
  bool collides(const Entity& e) const { return e.active && collides(e.rect()); }
  // Chemin le plus court en 4 directions (BFS), cellules de depart et d'arrivee incluses.
  std::vector<std::pair<int, int>> findPath(int sc, int sr, int tc, int tr) const {
    std::vector<std::pair<int, int>> out;
    if (sc < 0 || sr < 0 || tc < 0 || tr < 0 || sc >= cols || tc >= cols || sr >= rows ||
        tr >= rows)
      return out;
    if (solidCell(sc, sr) || solidCell(tc, tr)) return out;
    if (sc == tc && sr == tr) { out.push_back({sc, sr}); return out; }
    auto idx = [&](int c, int r) { return r * cols + c; };
    std::vector<int> prev(size_t(cols) * rows, -1);
    std::vector<int> q;
    q.reserve(size_t(cols) * rows);
    int s = idx(sc, sr), t = idx(tc, tr);
    prev[size_t(s)] = s;
    q.push_back(s);
    static const int dc[4] = {1, -1, 0, 0}, dr[4] = {0, 0, 1, -1};
    for (size_t head = 0; head < q.size(); ++head) {
      int cur = q[head];
      if (cur == t) break;
      int c = cur % cols, r = cur / cols;
      for (int k = 0; k < 4; ++k) {
        int nc = c + dc[k], nr = r + dr[k];
        if (nc < 0 || nr < 0 || nc >= cols || nr >= rows) continue;
        int ni = idx(nc, nr);
        if (prev[size_t(ni)] >= 0 || solidCell(nc, nr)) continue;
        prev[size_t(ni)] = cur;
        q.push_back(ni);
      }
    }
    if (prev[size_t(t)] < 0) return out;
    for (int cur = t;; cur = prev[size_t(cur)]) {
      out.push_back({cur % cols, cur / cols});
      if (cur == s) break;
    }
    std::reverse(out.begin(), out.end());
    return out;
  }
};

struct Camera {
  float x = 0, y = 0;
  float ox = 0, oy = 0;  // decalage de tremblement pour le dessin
  float shakeTime = 0, shakeDuration = 0, shakePower = 0;
  uint32_t shakeSeed = 0x9E3779B9u;

  void shake(float power, float duration = 0.3f) {
    shakePower = std::max(shakePower, power);
    shakeDuration = std::max(shakeDuration, duration);
    shakeTime = std::max(shakeTime, shakeDuration);
  }
  void update(float dt) {
    if (shakeTime <= 0) { ox = oy = 0; return; }
    shakeTime -= dt;
    if (shakeTime <= 0) {
      ox = oy = 0;
      shakePower = shakeDuration = 0;
      return;
    }
    float k = shakePower * (shakeDuration > 0 ? shakeTime / shakeDuration : 0.f);
    shakeSeed = shakeSeed * 1664525u + 1013904223u;
    ox = (((shakeSeed >> 8) / 16777216.f) * 2.f - 1.f) * k;
    shakeSeed = shakeSeed * 1664525u + 1013904223u;
    oy = (((shakeSeed >> 8) / 16777216.f) * 2.f - 1.f) * k;
  }
  float viewX() const { return x + ox; }
  float viewY() const { return y + oy; }

  void follow(float tx, float ty, int viewW, int viewH, float smooth = 0.15f) {
    float gx = tx - viewW * 0.5f, gy = ty - viewH * 0.5f;
    if (smooth >= 1.f) { x = gx; y = gy; }
    else { x += (gx - x) * smooth; y += (gy - y) * smooth; }
  }
  void follow(const Entity& e, int viewW, int viewH, float smooth = 0.15f) {
    follow(e.x + e.w * 0.5f, e.y + e.h * 0.5f, viewW, viewH, smooth);
  }
  void clamp(float minX, float minY, float maxX, float maxY) {
    x = std::clamp(x, minX, std::max(minX, maxX));
    y = std::clamp(y, minY, std::max(minY, maxY));
  }
};

// ------------------------------------------------------ particules et tweens
struct Particles {
  struct Item { float x, y, vx, vy, life, maxLife, size, gravity; Color color; };
  std::vector<Item> list;
  uint32_t seed = 123456789u;
  float rnd(float a, float b) {
    seed = seed * 1664525u + 1013904223u;
    return a + (b - a) * ((seed >> 8) / 16777216.f);
  }
  void burst(float x, float y, int count, Color color, float speed = 90, float life = 0.45f,
             float size = 3, float gravity = 180) {
    for (int i = 0; i < count; ++i) {
      float a = rnd(0, 6.2831853f), s = rnd(speed * 0.35f, speed);
      list.push_back({x, y, std::cos(a) * s, std::sin(a) * s, life * rnd(0.6f, 1.1f),
                      life, size, gravity, color});
    }
  }
  // Cône directionnel : angle en radians, spread = demi-ouverture.
  void cone(float x, float y, int count, Color color, float angle, float spread = 0.5f,
            float speed = 120, float life = 0.4f, float size = 3, float gravity = 0) {
    for (int i = 0; i < count; ++i) {
      float a = angle + rnd(-spread, spread), s = rnd(speed * 0.35f, speed);
      list.push_back({x, y, std::cos(a) * s, std::sin(a) * s, life * rnd(0.6f, 1.1f),
                      life, size, gravity, color});
    }
  }
  void update(float dt) {
    for (auto& p : list) {
      p.life -= dt;
      p.x += p.vx * dt; p.y += p.vy * dt;
      p.vy += p.gravity * dt;
    }
    list.erase(std::remove_if(list.begin(), list.end(), [](const Item& p) { return p.life <= 0; }), list.end());
  }
  void clear() { list.clear(); }
  bool empty() const { return list.empty(); }
};

enum class Ease { Linear, QuadIn, QuadOut, QuadInOut, SineInOut };
inline float applyEase(Ease e, float t) {
  t = std::clamp(t, 0.f, 1.f);
  switch (e) {
    case Ease::QuadIn: return t * t;
    case Ease::QuadOut: return 1 - (1 - t) * (1 - t);
    case Ease::QuadInOut: return t < 0.5f ? 2 * t * t : 1 - std::pow(-2 * t + 2, 2.f) / 2;
    case Ease::SineInOut: return -(std::cos(3.14159265f * t) - 1) / 2;
    default: return t;
  }
}

struct Tween {
  float* target = nullptr;
  float from = 0, to = 0, duration = 1, elapsed = 0;
  Ease ease = Ease::QuadOut;
  bool loop = false, done = true;
  void start(float& var, float toValue, float dur, Ease e = Ease::QuadOut, bool looping = false) {
    target = &var; from = var; to = toValue; duration = std::max(0.0001f, dur);
    elapsed = 0; ease = e; loop = looping; done = false;
  }
  float update(float dt) {
    if (!target) return 0;
    if (done) return *target;
    elapsed += dt;
    float t = elapsed / duration;
    if (loop) t = t - std::floor(t);
    else if (t >= 1.f) { t = 1.f; done = true; }
    *target = from + (to - from) * applyEase(ease, t);
    return *target;
  }
  float value() const {
    if (!target) return 0;
    float t = duration > 0 ? std::clamp(elapsed / duration, 0.f, 1.f) : 1.f;
    return from + (to - from) * applyEase(ease, t);
  }
};

struct Timer {
  float duration = 0, elapsed = 0;
  bool running = false, looping = false;
  int cycles = 0;
  void start(float seconds, bool repeat = false) {
    duration = std::max(0.0001f, seconds);
    elapsed = 0; running = true; looping = repeat; cycles = 0;
  }
  void stop() { running = false; }
  bool active() const { return running; }
  // Renvoie true quand le delai vient de se terminer (ou reboucle).
  bool update(float dt) {
    if (!running) return false;
    elapsed += dt;
    if (elapsed < duration) return false;
    ++cycles;
    if (looping) elapsed = std::fmod(elapsed, duration);
    else { elapsed = duration; running = false; }
    return true;
  }
  float progress() const { return duration > 0 ? std::clamp(elapsed / duration, 0.f, 1.f) : 1.f; }
  float remaining() const { return running ? std::max(0.f, duration - elapsed) : 0.f; }
};

// ---------------------------------------------------------------- entrées
enum class Key { Left, Right, Up, Down, Space, Escape, W, A, S, D, VolUp, VolDown, Z, X, Enter, E, P, R, Count };

struct TouchPoint {
  int id = -1;
  float x = 0, y = 0;
};

struct Input {
  static constexpr int N = int(Key::Count);
  static constexpr int MaxTouches = 8;
  bool cur[N] = {}, prev[N] = {};
  bool mouse[3] = {}, mousePrev[3] = {};
  int mx = 0, my = 0;
  TouchPoint touches[MaxTouches];
  int touchCount = 0;
  float vaxisX = 0, vaxisY = 0;       // croix directionnelle ou joystick virtuel
  bool vbtn[3] = {}, vbtnPrev[3] = {};  // boutons virtuels A, B, Z
  float vpadX = 0, vpadY = 0;         // joystick analogique -1..1
  float padKnobX = 0, padKnobY = 0;   // position du pommeau en pixels
  bool padActive = false;
  bool quit = false;
  bool volCursor = true;  // curseur pilote par les boutons volume (Android)

  bool down(Key k) const { return cur[int(k)]; }
  bool pressed(Key k) const { return cur[int(k)] && !prev[int(k)]; }
  bool clicked(int b = 0) const { return mouse[b] && !mousePrev[b]; }
  void endFrame() {
    std::memcpy(prev, cur, sizeof cur);
    std::memcpy(mousePrev, mouse, sizeof mouse);
    for (int i = 0; i < 3; ++i) vbtnPrev[i] = vbtn[i];
  }
};

inline std::vector<uint8_t> readBytes(const std::string& path) {
  std::vector<uint8_t> out;
  FILE* f = std::fopen(path.c_str(), "rb");
  if (!f) return out;
  std::fseek(f, 0, SEEK_END);
  long n = std::ftell(f);
  std::fseek(f, 0, SEEK_SET);
  if (n > 0) {
    out.resize(size_t(n));
    if (std::fread(out.data(), 1, size_t(n), f) != size_t(n)) out.clear();
  }
  std::fclose(f);
  return out;
}

// ------------------------------------------------ interfaces bas niveau
// Mesures materielle reelles (batterie, temperature) exposees par la plateforme.
struct DeviceStats {
  float batteryTempC = -1.f;
  float cpuTempC = -1.f;
  float batteryPct = -1.f;
  float currentMa = 0.f;
  float voltageV = -1.f;
  float powerW = -1.f;
  float totalRamMb = -1.f;  // RAM physique totale de l'appareil
  bool batteryOk = false;
  bool thermalOk = false;
};

inline bool sysReadNumber(const std::string& path, double& out) {
  FILE* f = std::fopen(path.c_str(), "r");
  if (!f) return false;
  char buf[128];
  bool ok = std::fgetc(f) != EOF;
  if (ok) {
    std::rewind(f);
    ok = std::fgets(buf, sizeof buf, f) != nullptr;
  }
  std::fclose(f);
  if (!ok) return false;
  char* end = nullptr;
  double v = std::strtod(buf, &end);
  if (end == buf) return false;
  out = v;
  return true;
}

// Lecture sysfs (Linux / Android) : dossier racine configurable pour les tests.
inline DeviceStats readSysfsTelemetry(const std::string& root = "/sys") {
  DeviceStats s;
  const char* bases[] = {"/class/power_supply/battery", "/class/power_supply/Battery",
                         "/class/power_supply/bms"};
  std::string base;
  for (const char* b : bases) {
    double v = 0;
    if (sysReadNumber(root + b + "/temp", v) || sysReadNumber(root + b + "/capacity", v) ||
        sysReadNumber(root + b + "/voltage_now", v)) {
      base = root + b;
      break;
    }
  }
  if (!base.empty()) {
    double v = 0;
    if (sysReadNumber(base + "/temp", v)) {
      if (std::fabs(v) > 1000.0) v /= 1000.0;
      else if (std::fabs(v) > 200.0) v /= 10.0;
      if (v > -40.0 && v < 120.0) s.batteryTempC = float(v);
    }
    if (sysReadNumber(base + "/capacity", v) && v >= 0.0 && v <= 100.0)
      s.batteryPct = float(v);
    double cur = 0, volt = 0, pwr = 0;
    bool hasCur = sysReadNumber(base + "/current_now", cur);
    bool hasVolt = sysReadNumber(base + "/voltage_now", volt);
    bool hasPwr = sysReadNumber(base + "/power_now", pwr);
    if (hasCur) {
      if (std::fabs(cur) > 1e5) cur /= 1000.0;  // uA -> mA
      s.currentMa = float(cur);
    }
    if (hasVolt) {
      if (volt > 100.0) volt /= 1000.0;  // mV -> V (ou uV -> mV puis V)
      if (volt > 100.0) volt /= 1000.0;
      if (volt > 0.5 && volt < 30.0) s.voltageV = float(volt);
    }
    if (hasPwr) {
      if (std::fabs(pwr) > 1e5) pwr /= 1e6;  // uW -> W
      if (std::fabs(pwr) < 200.0) s.powerW = float(std::fabs(pwr));
    }
    if (s.powerW < 0.f && hasCur && s.voltageV > 0.f)
      s.powerW = std::fabs(s.currentMa) * s.voltageV * 0.001f;
    s.batteryOk = s.batteryPct >= 0.f || s.batteryTempC > -40.f || hasCur || hasVolt;
  }
  double bestCpu = -1e9, bestAny = -1e9;
  for (int i = 0; i < 24; ++i) {
    std::string zdir = root + "/class/thermal/thermal_zone" + std::to_string(i);
    double v = 0;
    if (!sysReadNumber(zdir + "/temp", v)) continue;
    if (std::fabs(v) > 1000.0) v /= 1000.0;
    else if (std::fabs(v) > 200.0) v /= 10.0;
    if (v < -40.0 || v > 150.0) continue;
    bestAny = std::max(bestAny, v);
    std::string tp;
    FILE* f = std::fopen((zdir + "/type").c_str(), "r");
    if (f) {
      char buf[64];
      if (std::fgets(buf, sizeof buf, f)) tp = buf;
      std::fclose(f);
    }
    for (char& ch : tp) ch = char(std::tolower(static_cast<unsigned char>(ch)));
    if (tp.find("cpu") != std::string::npos || tp.find("soc") != std::string::npos ||
        tp.find("tsens") != std::string::npos || tp.find("ap") != std::string::npos ||
        tp.find("cluster") != std::string::npos)
      bestCpu = std::max(bestCpu, v);
  }
  if (bestCpu > -100.0) {
    s.cpuTempC = float(bestCpu);
    s.thermalOk = true;
  } else if (bestAny > -100.0) {
    s.cpuTempC = float(bestAny);
    s.thermalOk = true;
  }
  if (root == "/sys") {
    FILE* f = std::fopen("/proc/meminfo", "r");
    if (f) {
      char line[256];
      while (std::fgets(line, sizeof line, f)) {
        unsigned long kb = 0;
        if (std::sscanf(line, "MemTotal: %lu kB", &kb) == 1 && kb > 0) {
          s.totalRamMb = float(kb / 1024.0);
          break;
        }
      }
      std::fclose(f);
    }
  }
  return s;
}

class Platform {  // à implémenter par OS (voir platform_x11.cpp)
 public:
  virtual ~Platform() = default;
  virtual void poll(Input& in) = 0;
  virtual void present(const Canvas& c) = 0;
  virtual double time() const = 0;

  // Fichiers : chemin direct puis dossier assets/.
  virtual std::vector<uint8_t> readFile(const std::string& path) {
    std::vector<uint8_t> out = readBytes(path);
    if (out.empty()) out = readBytes("assets/" + path);
    return out;
  }
  virtual bool writeFile(const std::string& path, const std::vector<uint8_t>& data) {
    std::string tmp = path + ".tmp";
    FILE* f = std::fopen(tmp.c_str(), "wb");
    if (!f) return false;
    bool ok = data.empty() || std::fwrite(data.data(), 1, data.size(), f) == data.size();
    if (std::fclose(f) != 0) ok = false;
    if (ok && std::rename(tmp.c_str(), path.c_str()) == 0) return true;
    std::remove(tmp.c_str());
    return false;
  }
  // Export utilisateur : Downloads sur Android, dossier courant ailleurs.
  virtual bool writeExport(const std::string& name, const std::vector<uint8_t>& data) {
    std::string d = dataDir();
    if (d.empty()) d = ".";
    return writeFile(d + "/" + name, data);
  }
  virtual std::string dataDir() const { return "."; }
  virtual void playAudio(const Sound&, float) {}
  // Cadence et synchronisation verticale (implementation par plateforme).
  virtual void configureDisplay(int maxFps, bool vsync) { maxFps_ = maxFps; vsync_ = vsync; }
  int maxFps() const { return maxFps_; }
  bool vsync() const { return vsync_; }
  // Sortie audio : 0 auto, 1 haut-parleur, 2 casque.
  virtual void setAudioRoute(int route) { audioRoute_ = route; }
  int audioRoute() const { return audioRoute_; }
  // Rendu 3D GPU (Android GLES) : 0 indisponible, 2 GLES2, 3 GLES3.
  virtual int gpuBegin() { return 0; }
  virtual void gpuEnd() {}
  virtual unsigned gpuEpoch() const { return 0; }
  // Import utilisateur : selecteur de fichier sur Android, fichier local ailleurs.
  virtual bool requestImport() { return false; }
  // 0 = en attente, 1 = texte pret, -1 = annule ou erreur.
  virtual int pollImport(std::string& text) { (void)text; return 0; }
  // Batterie et temperature : implementation specifique si disponible.
  virtual DeviceStats deviceStats() const { return readSysfsTelemetry(); }
  static std::unique_ptr<Platform> create(const char* title, int w, int h);
 protected:
  int maxFps_ = 60;
  bool vsync_ = true;
  int audioRoute_ = 0;
};

struct Game {
  virtual ~Game() = default;
  virtual void start(Canvas&) {}                  // appelé une fois au début
  virtual void update(float dt, Input& in) = 0;   // pas fixe de 1/60 s
  virtual void draw(Canvas&) {}
  // Mesures reelles apres presentation : periode entre images et temps de rendu.
  virtual void onFrameStats(double, double) {}
  // Vrai si la frame a deja ete presentee par le GPU (saute present 2D).
  virtual bool consumeGpuFrame() { return false; }
  // Rendu a la cadence d'affichage, independant du pas fixe de simulation.
  virtual bool wantsRenderFrame() const { return false; }
  virtual void renderFrame(Canvas&, double) {}
};

inline int runOn(Platform& plat, Game& g, int w, int h) {
  Canvas canvas(w, h);
  Input in;
  g.start(canvas);
  const double step = 1.0 / 60.0;
  double acc = 0, last = plat.time();
  double lastPresent = 0;
  while (!in.quit) {
    const double frameStart = plat.time();
    // Sonder les entrees au moment d'un pas de jeu (pas pendant l'attente) :
    // un clic bref n'est plus ecrase avant d'etre traite.
    double now = plat.time();
    bool polled = false;
    if (now <= last) {  // horloge simulee ou figee : le sondage peut faire avancer le temps
      plat.poll(in);
      polled = true;
      now = plat.time();
      if (now <= last) now = last + step;  // horloge constante : un pas par tour
    }
    acc += std::min(now - last, 0.25);
    last = now;
    bool ran = false;
    while (acc >= step && !in.quit) {
      if (!polled) { plat.poll(in); polled = true; }
      g.update(float(step), in);
      in.endFrame();
      acc -= step;
      ran = true;
      polled = false;
    }
    const bool renderEveryFrame = g.wantsRenderFrame();
    if (ran || renderEveryFrame) {
      const double t0 = plat.time();
      if (renderEveryFrame) {
        const double alpha = std::clamp(acc / step, 0.0, 1.0);
        g.renderFrame(canvas, alpha);
      } else {
        g.draw(canvas);
      }
      if (!g.consumeGpuFrame()) plat.present(canvas);
      const double t1 = plat.time();
      const double wall = t1 > frameStart ? t1 - frameStart : 0.0;
      if (lastPresent > 0 && t1 > lastPresent) {
        double period = t1 - lastPresent;
        double busy = t1 - t0;
        double measuredFps = period > 1e-6 ? 1.0 / period : 60.0;
        // Horloge figee (plateforme de test) : on expose la cadence nominale.
        if (wall <= 1e-9) { measuredFps = plat.maxFps() > 0 ? double(plat.maxFps()) : 60.0; busy = 0; }
        g.onFrameStats(measuredFps, busy * 1000.0);
      }
      lastPresent = t1;
      const int cap = plat.maxFps();
      if (cap > 0 && cap < 1000) {
        double budget = 1.0 / double(cap);
        double elapsed = plat.time() - frameStart;
        if (elapsed < budget) {
          double waitMs = (budget - elapsed) * 1000.0;
          if (waitMs > 0.05) {
            auto ns = std::chrono::nanoseconds(static_cast<long long>(waitMs * 1e6));
            std::this_thread::sleep_for(ns);
          }
        }
      }
    } else {
      std::this_thread::sleep_for(std::chrono::milliseconds(2));
    }
  }
  return 0;
}

inline int run(Game& g, const char* title, int w, int h) {
  auto plat = Platform::create(title, w, h);
  if (!plat) return 1;
  return runOn(*plat, g, w, h);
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

// ------------------------------------------- texte vectoriel lisse (TTF)
struct UiGlyph {
  int w = 0, h = 0, xoff = 0, yoff = 0, adv = 0;
  std::vector<uint8_t> bmp;
};
// Decode un point de code UTF-8 et avance l'indice (0 sur fin de chaine).
inline uint32_t uiUtf8Next(const std::string& s, size_t& i) {
  if (i >= s.size()) return 0;
  unsigned char c = static_cast<unsigned char>(s[i++]);
  if (c < 0x80) return c;
  int extra = (c >= 0xF0) ? 3 : (c >= 0xE0) ? 2 : (c >= 0xC0) ? 1 : 0;
  uint32_t cp = extra == 3 ? (c & 0x07) : extra == 2 ? (c & 0x0F) : (c & 0x1F);
  for (int k = 0; k < extra && i < s.size(); ++k) {
    unsigned char n = static_cast<unsigned char>(s[i]);
    if ((n & 0xC0) != 0x80) break;
    cp = (cp << 6) | (n & 0x3F);
    ++i;
  }
  return extra == 0 ? 0xFFFD : cp;
}

struct UiFontState {
  stbtt_fontinfo info{};
  bool ok = false;
  float capPerPx = 0.729f;
  std::map<uint64_t, UiGlyph> cache;
};
inline UiFontState& uiFont(bool bold) {
  static UiFontState states[2];
  static bool init = false;
  if (!init) {
    init = true;
    const unsigned char* data[2] = {pyxoraFontRegular, pyxoraFontBold};
    for (int i = 0; i < 2; ++i) {
      UiFontState& s = states[i];
      s.ok = stbtt_InitFont(&s.info, data[i], 0) != 0;
      if (s.ok) {
        int asc = 0, desc = 0, gap = 0;
        stbtt_GetFontVMetrics(&s.info, &asc, &desc, &gap);
        int x0 = 0, y0 = 0, x1 = 0, y1 = 0;
        if (asc - desc > 0 && stbtt_GetCodepointBox(&s.info, 'H', &x0, &y0, &x1, &y1) && y1 > 0)
          s.capPerPx = float(y1) / float(asc - desc);
      }
    }
  }
  return states[bold ? 1 : 0];
}
inline const UiGlyph& uiGlyph(UiFontState& fs, int cp, float px, int scaleKey) {
  uint64_t key = (uint64_t(uint32_t(scaleKey)) << 32) | uint32_t(cp);
  auto it = fs.cache.find(key);
  if (it != fs.cache.end()) return it->second;
  UiGlyph g;
  float sc = stbtt_ScaleForPixelHeight(&fs.info, px);
  int adv = 0, lsb = 0;
  stbtt_GetCodepointHMetrics(&fs.info, cp, &adv, &lsb);
  int x0 = 0, y0 = 0, x1 = 0, y1 = 0;
  stbtt_GetCodepointBitmapBox(&fs.info, cp, sc, sc, &x0, &y0, &x1, &y1);
  g.xoff = x0; g.yoff = y0;
  g.w = std::max(0, x1 - x0);
  g.h = std::max(0, y1 - y0);
  g.adv = int(std::lround(adv * sc));
  g.bmp.assign(size_t(g.w) * size_t(g.h), 0);
  if (g.w > 0 && g.h > 0)
    stbtt_MakeCodepointBitmap(&fs.info, g.bmp.data(), g.w, g.h, g.w, sc, sc, cp);
  auto res = fs.cache.emplace(key, std::move(g));
  return res.first->second;
}

// ------------------------------------------------- l'API facile : Pyxora
class Pyxora : public Game {
 public:
  Camera cam;  // camera courante (0,0 par defaut), appliquee par draw()

  Pyxora(const char* title = "Pyxora", int w = 640, int h = 480) : title_(title), w_(w), h_(h) {
    plat_ = Platform::create(title, w, h);
    platform_ = plat_.get();
  }

  // Lance le jeu : "loop" est appelée 60 fois par seconde, ou la scène courante. Échap quitte.
  int run(std::function<void(Pyxora&)> loop = {}) {
    if (loop) loop_ = std::move(loop);
    if (!plat_) return 1;
    return pyx::runOn(*plat_, *this, w_, h_);
  }
  float fps() const { return realFps_; }
  float frameMs() const { return realFrameMs_; }
  float presentMs() const { return realPresentMs_; }
  DeviceStats deviceStats() const {
    DeviceStats d = plat_ ? plat_->deviceStats() : DeviceStats();
    DeviceStats fs = readSysfsTelemetry();
    if (d.batteryTempC < -40.f) d.batteryTempC = fs.batteryTempC;
    if (d.cpuTempC < -40.f) d.cpuTempC = fs.cpuTempC;
    if (d.batteryPct < 0.f) d.batteryPct = fs.batteryPct;
    if (d.currentMa == 0.f) d.currentMa = fs.currentMa;
    if (d.voltageV < 0.f) d.voltageV = fs.voltageV;
    if (d.powerW < 0.f) d.powerW = fs.powerW;
    if (d.totalRamMb < 0.f) d.totalRamMb = fs.totalRamMb;
    d.batteryOk = d.batteryOk || fs.batteryOk;
    d.thermalOk = d.thermalOk || fs.thermalOk;
    return d;
  }
  void setFramePolicy(int maxFps, bool vsync) {
    if (plat_) plat_->configureDisplay(std::clamp(maxFps, 0, 240), vsync);
  }
  void setAudioDevice(int route) {
    if (plat_) plat_->setAudioRoute(std::clamp(route, 0, 2));
  }
  // Rendu 3D GPU : prepare la cible (viewport letterbox), puis presente la
  // frame avec sa surcouche HUD sans repasser par le present 2D logiciel.
  int gpuBegin() {
    gpuFrameDone_ = false;
    return plat_ ? plat_->gpuBegin() : 0;
  }
  unsigned gpuEpoch() const { return plat_ ? plat_->gpuEpoch() : 0u; }
  void gpuEnd() {
    if (plat_) plat_->gpuEnd();
    gpuFrameDone_ = true;
  }
  bool consumeGpuFrame() override {
    bool v = gpuFrameDone_;
    gpuFrameDone_ = false;
    return v;
  }
  // Rendu continu (3D GPU) : le jeu dessine lui-meme hors du pas fixe.
  void setRenderFrame(std::function<void(Pyxora&, float)> fn) { renderFrame_ = std::move(fn); }
  void clearRenderFrame() { renderFrame_ = nullptr; }
  bool wantsRenderFrame() const override { return bool(renderFrame_); }
  void renderFrame(Canvas& c, double alpha) override {
    cv_ = &c;
    renderAlpha_ = float(alpha);
    if (renderFrame_) renderFrame_(*this, renderAlpha_);
  }
  float renderAlpha() const { return renderAlpha_; }
  // Pad / controles tactiles dessines dans le canvas courant (surcouche HUD).
  void drawTouchOverlay() {
    if (!cv_ || !in_) return;
    if (padUi_) drawPadControls();
    else if (touchUi_) drawTouchControls();
  }
  void onFrameStats(double fps, double busyMs) override {
    realFps_ = float(fps);
    realPresentMs_ = float(busyMs);
    realFrameMs_ = realFps_ > 0.01f ? 1000.f / realFps_ : 0.f;
  }

  // scènes : g.scene("menu", ...), g.go("jeu"), puis g.run()
  void scene(const std::string& name, std::function<void(Pyxora&)> fn) {
    scenes_[name] = std::move(fn);
    if (scene_.empty()) scene_ = name;
  }
  void go(const std::string& name) { pendingScene_ = name; }
  const std::string& sceneName() const { return scene_; }

  // infos
  int width() const { return w_; }
  int height() const { return h_; }
  float dt() const { return dt_; }
  float time() const { return t_; }
  void quit() { if (in_) in_->quit = true; }
  bool& volumeCursor() { return in_->volCursor; }  // active/desactive le curseur volume
  bool requestImport() { return platform_ && platform_->requestImport(); }
  int pollImport(std::string& text) { return platform_ ? platform_->pollImport(text) : 0; }

  // clavier / souris
  bool key(Key k) const { return in_->down(k); }          // maintenue
  bool pressed(Key k) const { return in_->pressed(k); }   // vient d'être appuyée
  float mouseX() const { return float(in_->mx); }
  float mouseY() const { return float(in_->my); }
  bool click() const { return in_->clicked(0); }
  bool mouseDown(int b = 0) const { return in_->mouse[b]; }

  // entrées unifiées : clavier + croix / boutons virtuels
  float axisX() const {
    float x = 0;
    if (in_->down(Key::Left) || in_->down(Key::A)) x -= 1;
    if (in_->down(Key::Right) || in_->down(Key::D)) x += 1;
    return std::clamp(x + in_->vaxisX, -1.f, 1.f);
  }
  float axisY() const {
    float y = 0;
    if (in_->down(Key::Up) || in_->down(Key::W)) y -= 1;
    if (in_->down(Key::Down) || in_->down(Key::S)) y += 1;
    return std::clamp(y + in_->vaxisY, -1.f, 1.f);
  }
  bool action(int i = 0) const {
    bool k = i == 0 ? (in_->down(Key::Space) || in_->down(Key::Z))
                    : i == 1 ? (in_->down(Key::X) || in_->down(Key::Enter))
                             : i == 2 ? in_->down(Key::E) : false;
    return k || (i >= 0 && i < 3 && in_->vbtn[i]);
  }
  bool actionPressed(int i = 0) const {
    bool k = i == 0 ? (in_->pressed(Key::Space) || in_->pressed(Key::Z))
                    : i == 1 ? (in_->pressed(Key::X) || in_->pressed(Key::Enter))
                             : i == 2 ? in_->pressed(Key::E) : false;
    return k || (i >= 0 && i < 3 && in_->vbtn[i] && !in_->vbtnPrev[i]);
  }
  float stickX() const { return in_ ? in_->vpadX : 0.f; }
  float stickY() const { return in_ ? in_->vpadY : 0.f; }
  bool padDown(int i) const { return action(i); }
  bool padPressed(int i) const { return actionPressed(i); }
  void touchControls(bool on = true) { touchUi_ = on; if (on) padUi_ = false; }
  bool touchControlsEnabled() const { return touchUi_; }
  void touchPad(bool on = true) { padUi_ = on; if (on) touchUi_ = false; }
  bool touchPadEnabled() const { return padUi_; }

  // images, feuilles et entités
  Canvas loadImage(const std::string& path) {
    return decodePng(platform_ ? platform_->readFile(path) : readBytes(path));
  }
  SpriteSheet sheet(const std::string& path, int fw, int fh) { return makeSheet(loadImage(path), fw, fh); }
  Entity entity(const std::string& path, float x = 0, float y = 0) {
    Entity e;
    e.x = x; e.y = y;
    Canvas c = loadImage(path);
    if (c.w() > 0 && c.h() > 0) {
      e.image = std::make_shared<Canvas>(std::move(c));
    } else {
      e.image = std::make_shared<Canvas>(missingTexture());
    }
    e.w = float(e.image->w()); e.h = float(e.image->h());
    return e;
  }
  Tilemap tilemap(const std::string& path, int tileSize, const std::vector<std::string>& rows,
                  const std::string& legend = ".#", int srcSize = 0) {
    Tilemap m;
    int src = srcSize > 0 ? srcSize : tileSize;
    m.tileset = sheet(path, src, src);
    int cols = 0;
    for (const auto& r : rows) cols = std::max(cols, int(r.size()));
    m.resize(cols, int(rows.size()), tileSize);
    for (int r = 0; r < int(rows.size()); ++r)
      for (int c = 0; c < int(rows[size_t(r)].size()); ++c) {
        size_t p = legend.find(rows[size_t(r)][size_t(c)]);
        if (p != std::string::npos && p > 0) m.set(c, r, int(p) - 1);
      }
    return m;
  }

  // son (WAV ou makeTone), silencieux sur les plateformes sans audio
  Sound loadSound(const std::string& path) {
    return loadWav(platform_ ? platform_->readFile(path) : readBytes(path));
  }
  // bus : 0 effets, 1 musique, 2 ambiance.
  void play(const Sound& s, float volume = 1.f, int bus = 0) {
    if (!platform_ || !s.valid() || audioMute_) return;
    float busGain = bus == 1 ? audioMusic_ : (bus == 2 ? audioAmbience_ : audioSfx_);
    volume = std::clamp(volume * audioMaster_ * busGain, 0.f, 1.f);
    if (volume <= 0.001f) return;
    platform_->playAudio(s, volume);
  }
  void playSound(const std::string& path, float volume = 1.f) { play(loadSound(path), volume); }
  // Reglages audio appliques a tous les sons du jeu (0..1 chacun).
  void setAudioGain(float master, float sfx, bool mute) {
    audioMaster_ = std::clamp(master, 0.f, 1.f);
    audioSfx_ = std::clamp(sfx, 0.f, 1.f);
    audioMute_ = mute;
  }
  void setAudioMix(float master, float music, float sfx, float ambience, bool mute) {
    audioMaster_ = std::clamp(master, 0.f, 1.f);
    audioMusic_ = std::clamp(music, 0.f, 1.f);
    audioSfx_ = std::clamp(sfx, 0.f, 1.f);
    audioAmbience_ = std::clamp(ambience, 0.f, 1.f);
    audioMute_ = mute;
  }
  float audioMaster() const { return audioMaster_; }
  float audioMusic() const { return audioMusic_; }
  float audioSfx() const { return audioSfx_; }
  float audioAmbience() const { return audioAmbience_; }
  bool audioMuted() const { return audioMute_; }
  // Pad virtuel : taille et cote (gaucher).
  void setPadScale(float s) { padScale_ = std::clamp(s, 0.7f, 1.45f); }
  float padScale() const { return padScale_; }
  void setPadLeft(bool on) { padLeft_ = on; }
  bool padLeft() const { return padLeft_; }
  // Acces au framebuffer courant (utilise par la couche ImGui logicielle).
  Canvas* canvas() { return cv_; }

  // sauvegarde simple clé/valeur dans le dossier de données de l'application
  std::string dataPath(const std::string& name) const {
    std::string d = platform_ ? platform_->dataDir() : ".";
    if (d.empty()) d = ".";
    return d + "/" + name;
  }
  std::vector<uint8_t> readFile(const std::string& path) const {
    return platform_ ? platform_->readFile(path) : readBytes(path);
  }
  bool writeFile(const std::string& path, const std::vector<uint8_t>& data) {
    if (platform_) return platform_->writeFile(path, data);
    std::string tmp = path + ".tmp";
    FILE* f = std::fopen(tmp.c_str(), "wb");
    if (!f) return false;
    bool ok = data.empty() || std::fwrite(data.data(), 1, data.size(), f) == data.size();
    if (std::fclose(f) != 0) ok = false;
    if (ok && std::rename(tmp.c_str(), path.c_str()) == 0) return true;
    std::remove(tmp.c_str());
    return false;
  }
  bool writeExport(const std::string& name, const std::vector<uint8_t>& data) {
    if (platform_) return platform_->writeExport(name, data);
    return writeFile(name, data);
  }
  bool writeExportText(const std::string& name, const std::string& text) {
    return writeExport(name, std::vector<uint8_t>(text.begin(), text.end()));
  }
  std::string readText(const std::string& path) const {
    std::vector<uint8_t> b = readFile(path);
    return std::string(b.begin(), b.end());
  }
  bool writeText(const std::string& path, const std::string& text) {
    return writeFile(path, std::vector<uint8_t>(text.begin(), text.end()));
  }
  int loadInt(const std::string& key, int def = 0) const {
    std::string v;
    return loadSaveValue(key, v) ? std::atoi(v.c_str()) : def;
  }
  void saveInt(const std::string& key, int value) { saveValue(key, std::to_string(value)); }
  float loadFloat(const std::string& key, float def = 0.f) const {
    std::string v;
    if (!loadSaveValue(key, v)) return def;
    char* end = nullptr;
    float f = std::strtof(v.c_str(), &end);
    return end == v.c_str() ? def : f;
  }
  void saveFloat(const std::string& key, float value) {
    char buf[32];
    std::snprintf(buf, sizeof buf, "%.4f", double(value));
    saveValue(key, buf);
  }
  std::string loadString(const std::string& key, const std::string& def = "") const {
    std::string v;
    return loadSaveValue(key, v) ? v : def;
  }
  void saveString(const std::string& key, std::string value) {
    for (char& c : value)
      if (c == '\n' || c == '\r') c = ' ';
    saveValue(key, value);
  }

  // dessin
  void clear(Color c = colors::black) { cv_->clear(c); }
  void rect(float x, float y, float w, float h, Color c) { cv_->rect(int(x), int(y), int(w), int(h), c); }
  void rect(const Rect& r, Color c) { rect(r.x, r.y, r.w, r.h, c); }
  void circle(float x, float y, float r, Color c) { cv_->circle(int(x), int(y), int(r), c); }
  void line(float x0, float y0, float x1, float y1, Color c) { cv_->line(int(x0), int(y0), int(x1), int(y1), c); }
  void tri(float x0, float y0, float x1, float y1, float x2, float y2, Color c) {
    cv_->tri(int(x0), int(y0), int(x1), int(y1), int(x2), int(y2), c);
  }
  void ellipse(float x, float y, float rx, float ry, Color c) {
    cv_->ellipse(int(x), int(y), int(rx), int(ry), c);
  }
  void image(const Canvas& s, float x, float y, int scale = 1) { cv_->blit(s, int(x), int(y), scale); }
  void text(float x, float y, const std::string& s, Color c = colors::white, int scale = 2) {
    if (s.empty()) return;
    if (scale < 1) scale = 1;
    UiFontState& fs = uiFont(scale >= 3);
    if (!fs.ok) {  // Repli sur la police bitmap si le TTF n'a pas pu etre lu.
      int cx = int(x);
      for (char ch : s) {
        if (const uint8_t* g = glyph(ch))
          for (int col = 0; col < 5; ++col)
            for (int row = 0; row < 7; ++row)
              if ((g[col] >> row) & 1) cv_->rect(cx + col * scale, int(y) + row * scale, scale, scale, c);
        cx += 6 * scale;
      }
      return;
    }
    const float px = float(scale) * 7.f / std::max(0.1f, fs.capPerPx);
    const int baseline = int(std::lround(y + 7.f * scale));
    int cx = int(std::lround(x));
    for (size_t si = 0; si < s.size();) {
      uint32_t cp = uiUtf8Next(s, si);
      if (cp < 32 || cp > 0xFFFF) { cx += int(6.f * scale); continue; }
      const UiGlyph& g = uiGlyph(fs, int(cp), px, scale);
      if (g.w > 0 && g.h > 0) {
        int gx = cx + g.xoff, gy = baseline + g.yoff;
        for (int j = 0; j < g.h; ++j) {
          int py = gy + j;
          if (py < 0 || py >= cv_->h()) continue;
          const uint8_t* row = g.bmp.data() + size_t(j) * size_t(g.w);
          for (int i = 0; i < g.w; ++i) {
            uint8_t a = row[i];
            if (!a) continue;
            int pxp = gx + i;
            if (pxp < 0 || pxp >= cv_->w()) continue;
            int al = int(c.a) * int(a) / 255;
            if (al > 0) cv_->pixel(pxp, py, Color{c.r, c.g, c.b, uint8_t(al)});
          }
        }
      }
      cx += g.adv;
    }
  }
  float textWidth(const std::string& s, int scale = 2) const {
    if (s.empty()) return 0.f;
    if (scale < 1) scale = 1;
    UiFontState& fs = uiFont(scale >= 3);
    if (!fs.ok) return float((int(s.size()) * 6 - 1) * scale);
    const float px = float(scale) * 7.f / std::max(0.1f, fs.capPerPx);
    const float sc = stbtt_ScaleForPixelHeight(&fs.info, px);
    float w = 0.f;
    for (size_t si = 0; si < s.size();) {
      uint32_t cp = uiUtf8Next(s, si);
      int adv = 0, lsb = 0;
      if (cp >= 32 && cp <= 0xFFFF) stbtt_GetCodepointHMetrics(&fs.info, int(cp), &adv, &lsb);
      else adv = int(6.f * scale / std::max(0.01f, sc));
      w += adv * sc;
    }
    return std::max(0.f, w - px * 0.06f);
  }
  float textHeight(int scale = 2) const { return 7.f * std::max(1, scale); }
  void textCentered(float cx, float y, const std::string& s, Color c = colors::white, int scale = 2) {
    text(cx - textWidth(s, scale) * 0.5f, y, s, c, scale);
  }
  void drawRaw(const SpriteSheet& s, int frame, float x, float y, int scale = 1) {
    if (!s.valid()) return;
    int f = std::clamp(frame, 0, s.count - 1);
    cv_->blitRegion(*s.tex, s.frameX(f), s.frameY(f), s.fw, s.fh, int(x), int(y), scale);
  }
  void draw(const SpriteSheet& s, int frame, float x, float y, int scale = 1) {
    drawRaw(s, frame, x - cam.viewX(), y - cam.viewY(), scale);
  }
  void draw(Entity& e) {
    if (!e.active) return;
    if (!e.frames.empty() && e.fps > 0) e.updateAnim(dt_);
    if (e.sheet.valid() && !e.frames.empty()) {
      int f = e.frame;
      cv_->blitRegion(*e.sheet.tex, e.sheet.frameX(f), e.sheet.frameY(f), e.sheet.fw, e.sheet.fh,
                      int(e.x - cam.viewX()), int(e.y - cam.viewY()), e.scale);
    } else if (e.image) {
      cv_->blit(*e.image, int(e.x - cam.viewX()), int(e.y - cam.viewY()), e.scale);
    }
  }
  void draw(const Tilemap& m) {
    if (!m.tileset.valid()) return;
    int c0 = std::max(0, int(std::floor(cam.viewX() / m.tileSize)));
    int r0 = std::max(0, int(std::floor(cam.viewY() / m.tileSize)));
    int c1 = std::min(m.cols - 1, int(std::floor((cam.viewX() + w_) / m.tileSize)));
    int r1 = std::min(m.rows - 1, int(std::floor((cam.viewY() + h_) / m.tileSize)));
    int scale = m.tileset.fw > 0 ? std::max(1, m.tileSize / m.tileset.fw) : 1;
    for (int r = r0; r <= r1; ++r)
      for (int c = c0; c <= c1; ++c) {
        int t = m.at(c, r);
        if (t >= 0) draw(m.tileset, t, c * float(m.tileSize), r * float(m.tileSize), scale);
      }
  }
  void draw(const Particles& p) {
    for (const auto& q : p.list) {
      if (q.life <= 0) continue;
      Color c = q.color;
      c.a = uint8_t(std::clamp(q.life / q.maxLife, 0.f, 1.f) * c.a);
      int s = std::max(1, int(q.size));
      cv_->rect(int(q.x - cam.viewX() - s * 0.5f), int(q.y - cam.viewY() - s * 0.5f), s, s, c);
    }
  }

  // outils
  float random(float a, float b) {  // nombre au hasard entre a et b
    seed_ = seed_ * 1664525u + 1013904223u;
    return a + (b - a) * ((seed_ >> 8) / 16777216.f);
  }

 private:
  bool loadSaveValue(const std::string& key, std::string& out) const {
    std::string text = readText(dataPath("save.pyx"));
    size_t pos = 0;
    while (pos < text.size()) {
      size_t end = text.find('\n', pos);
      if (end == std::string::npos) end = text.size();
      std::string line = text.substr(pos, end - pos);
      size_t eq = line.find('=');
      if (eq != std::string::npos && line.substr(0, eq) == key) {
        out = line.substr(eq + 1);
        return true;
      }
      pos = end + 1;
    }
    return false;
  }
  void saveValue(const std::string& key, const std::string& value) {
    std::vector<std::pair<std::string, std::string>> entries;
    std::string text = readText(dataPath("save.pyx"));
    size_t pos = 0;
    while (pos < text.size()) {
      size_t end = text.find('\n', pos);
      if (end == std::string::npos) end = text.size();
      std::string line = text.substr(pos, end - pos);
      size_t eq = line.find('=');
      if (eq != std::string::npos) entries.push_back({line.substr(0, eq), line.substr(eq + 1)});
      pos = end + 1;
    }
    bool found = false;
    for (auto& e : entries)
      if (e.first == key) { e.second = value; found = true; }
    if (!found) entries.push_back({key, value});
    std::string out;
    for (const auto& e : entries) out += e.first + "=" + e.second + "\n";
    writeText(dataPath("save.pyx"), out);
  }

  struct TouchLayout {
    Rect left, right, up, down;
    float ax = 0, ay = 0, ar = 34, bx = 0, by = 0, br = 28;
  };
  static TouchLayout layoutFor(int w, int h) {
    TouchLayout l;
    float cx = 72, cy = h - 72.f;
    l.left = {cx - 70, cy - 22, 46, 46};
    l.right = {cx + 24, cy - 22, 46, 46};
    l.up = {cx - 23, cy - 68, 46, 46};
    l.down = {cx - 23, cy + 22, 46, 46};
    l.ax = w - 62.f; l.ay = h - 62.f; l.ar = 34;
    l.bx = w - 136.f; l.by = h - 90.f; l.br = 28;
    return l;
  }
  struct PadLayout {
    float sx = 0, sy = 0, sr = 0, kr = 0;
    float bx[3] = {}, by[3] = {}, br = 0;
  };
  PadLayout padLayoutFor(int w, int h) const {
    PadLayout l;
    float k = std::min(w / 960.f, h / 540.f) * padScale_;
    l.sr = 78 * k; l.kr = 32 * k; l.br = 34 * k;
    if (!padLeft_) {
      l.sx = 112 * k; l.sy = float(h) - 112 * k;
      l.bx[0] = float(w) - 176 * k; l.by[0] = float(h) - 100 * k;  // A
      l.bx[1] = float(w) - 76 * k;  l.by[1] = float(h) - 100 * k;  // B
      l.bx[2] = float(w) - 106 * k; l.by[2] = float(h) - 192 * k;  // Z
    } else {
      // Gaucher : joystick a droite, boutons a gauche.
      l.sx = float(w) - 112 * k; l.sy = float(h) - 112 * k;
      l.bx[0] = 176 * k; l.by[0] = float(h) - 100 * k;
      l.bx[1] = 76 * k;  l.by[1] = float(h) - 100 * k;
      l.bx[2] = 106 * k; l.by[2] = float(h) - 192 * k;
    }
    return l;
  }
  void updateTouch(Input& in) {
    in.vaxisX = in.vaxisY = 0;
    in.vbtn[0] = in.vbtn[1] = in.vbtn[2] = false;
    in.vpadX = in.vpadY = 0;
    in.padKnobX = in.padKnobY = 0;
    in.padActive = false;
    if (padUi_) {
      TouchPoint pts[Input::MaxTouches];
      int n = 0;
      if (in.touchCount > 0) {
        n = std::min(in.touchCount, Input::MaxTouches);
        for (int i = 0; i < n; ++i) pts[i] = in.touches[i];
      } else if (in.mouse[0]) {
        pts[0] = {0, float(in.mx), float(in.my)};
        n = 1;
      }
      PadLayout l = padLayoutFor(w_, h_);
      auto find = [&](int id, float& x, float& y) {
        if (id < 0) return false;
        for (int i = 0; i < n; ++i)
          if (pts[i].id == id) { x = pts[i].x; y = pts[i].y; return true; }
        return false;
      };
      float tmpX = 0, tmpY = 0;
      if (!find(stickId_, tmpX, tmpY)) stickId_ = -1;
      for (int b = 0; b < 3; ++b) {
        if (!find(btnId_[b], tmpX, tmpY)) {
          btnId_[b] = -1;
        } else {
          float dx = tmpX - l.bx[b], dy = tmpY - l.by[b];
          if (dx * dx + dy * dy > (l.br + 18) * (l.br + 18)) btnId_[b] = -1;
        }
      }
      const float grab = l.sr + 52.f;
      for (int i = 0; i < n; ++i) {
        int id = pts[i].id;
        if (id == stickId_ || id == btnId_[0] || id == btnId_[1] || id == btnId_[2]) continue;
        bool hit = false;
        for (int b = 0; b < 3; ++b) {
          if (btnId_[b] >= 0) continue;
          float dx = pts[i].x - l.bx[b], dy = pts[i].y - l.by[b];
          if (dx * dx + dy * dy <= (l.br + 12) * (l.br + 12)) { btnId_[b] = id; hit = true; break; }
        }
        if (hit) continue;
        if (stickId_ < 0) {
          float dx = pts[i].x - l.sx, dy = pts[i].y - l.sy;
          if (dx * dx + dy * dy <= grab * grab) stickId_ = id;
        }
      }
      for (int b = 0; b < 3; ++b) in.vbtn[b] = btnId_[b] >= 0;
      float tx = 0, ty = 0;
      if (stickId_ >= 0 && find(stickId_, tx, ty)) {
        float dx = tx - l.sx, dy = ty - l.sy;
        float maxR = l.sr * 0.70f;
        float len = std::sqrt(dx * dx + dy * dy);
        if (len > maxR) { dx *= maxR / len; dy *= maxR / len; len = maxR; }
        in.padActive = true;
        in.padKnobX = dx; in.padKnobY = dy;
        if (len > maxR * 0.14f) {
          in.vpadX = dx / maxR; in.vpadY = dy / maxR;
          in.vaxisX = in.vpadX; in.vaxisY = in.vpadY;
        }
      }
      return;
    }
    stickId_ = -1; btnId_[0] = btnId_[1] = btnId_[2] = -1;
    if (!touchUi_) return;
    TouchLayout l = layoutFor(w_, h_);
    auto apply = [&](float x, float y) {
      if (l.left.contains(x, y)) in.vaxisX -= 1;
      if (l.right.contains(x, y)) in.vaxisX += 1;
      if (l.up.contains(x, y)) in.vaxisY -= 1;
      if (l.down.contains(x, y)) in.vaxisY += 1;
      float da = (x - l.ax) * (x - l.ax) + (y - l.ay) * (y - l.ay);
      if (da <= l.ar * l.ar) in.vbtn[0] = true;
      float db = (x - l.bx) * (x - l.bx) + (y - l.by) * (y - l.by);
      if (db <= l.br * l.br) in.vbtn[1] = true;
    };
    if (in.touchCount > 0) {
      for (int i = 0; i < std::min(in.touchCount, Input::MaxTouches); ++i) apply(in.touches[i].x, in.touches[i].y);
    } else if (in.mouse[0]) {
      apply(float(in.mx), float(in.my));
    }
    in.vaxisX = std::clamp(in.vaxisX, -1.f, 1.f);
    in.vaxisY = std::clamp(in.vaxisY, -1.f, 1.f);
  }
  void arrow(float cx, float cy, float s, int dir, Color c) {
    int S = int(s);
    for (int d = -S; d <= S; ++d) {
      int len = std::max(1, int((1.f - std::abs(float(d)) / S) * s * 1.1f));
      if (dir == 1) cv_->rect(int(cx - S * 0.5f), int(cy + d), len, 1, c);
      else if (dir == 0) cv_->rect(int(cx + S * 0.5f) - len, int(cy + d), len, 1, c);
      else if (dir == 3) cv_->rect(int(cx + d), int(cy - S * 0.5f), 1, len, c);
      else cv_->rect(int(cx + d), int(cy + S * 0.5f) - len, 1, len, c);
    }
  }
  void drawPadControls() {
    PadLayout l = padLayoutFor(w_, h_);
    bool act = in_ && in_->padActive;
    int sx = int(l.sx), sy = int(l.sy), sr = int(l.sr), kr = int(l.kr);
    cv_->circleAA(float(sx), float(sy), float(sr + 2), rgb(80, 88, 110, 170));
    cv_->circleAA(float(sx), float(sy), float(sr), rgb(18, 22, 32, 150));
    cv_->circleAA(float(sx), float(sy), float(sr - 4), rgb(30, 35, 50, 140));
    for (int a = 0; a < 4; ++a) {
      float ang = float(a) * 1.5707963f;
      cv_->line(int(sx + std::cos(ang) * (sr - 20)), int(sy + std::sin(ang) * (sr - 20)),
                int(sx + std::cos(ang) * (sr - 9)), int(sy + std::sin(ang) * (sr - 9)),
                rgb(150, 158, 178, 140));
    }
    int kx = int(l.sx + (in_ ? in_->padKnobX : 0));
    int ky = int(l.sy + (in_ ? in_->padKnobY : 0));
    if (act) cv_->circleAA(float(kx), float(ky), float(kr + 3), rgb(96, 148, 255, 110));
    cv_->circleAA(float(kx), float(ky), float(kr), act ? rgb(96, 148, 255, 235) : rgb(52, 58, 78, 215));
    cv_->circleAA(float(kx), float(ky), float(kr) * 0.42f, rgb(236, 239, 246, 110));
    const char* labels[3] = {"A", "B", "Z"};
    const Color rim[3] = {rgb(96, 148, 255), rgb(245, 150, 40), rgb(250, 215, 50)};
    for (int b = 0; b < 3; ++b) {
      int x = int(l.bx[b]), y = int(l.by[b]), r = int(l.br);
      bool down = in_ && in_->vbtn[b];
      cv_->circleAA(float(x), float(y), float(r + 3), down ? rgb(236, 239, 246, 235) : rgb(80, 88, 110, 190));
      cv_->circleAA(float(x), float(y), float(r), down ? rim[b] : rgb(18, 22, 32, 175));
      if (down) cv_->circleAA(float(x), float(y), float(r - 5), rgb(255, 255, 255, 45));
      float tw = textWidth(labels[b], 3);
      text(l.bx[b] - tw * 0.5f, l.by[b] - 7.f * 3 * 0.5f, labels[b],
           down ? rgb(16, 18, 26) : rgb(236, 239, 246), 3);
    }
  }
  void drawTouchControls() {
    if (padUi_) { drawPadControls(); return; }
    TouchLayout l = layoutFor(w_, h_);
    Color off = rgb(20, 23, 33, 190), on = rgb(96, 148, 255, 225), ink = rgb(236, 239, 246, 230);
    auto box = [&](const Rect& r, bool active, int dir) {
      cv_->roundRectAA(r.x, r.y, r.w, r.h, 14, active ? on : off);
      cv_->roundRectAA(r.x, r.y, r.w, r.h, 14, active ? ink : rgb(110, 118, 140, 180));
      cv_->roundRectAA(r.x + 2, r.y + 2, r.w - 4, r.h - 4, 12, active ? on : off);
      arrow(r.x + r.w * 0.5f, r.y + r.h * 0.5f, 9, dir, ink);
    };
    box(l.left, in_ && in_->vaxisX < 0, 0);
    box(l.right, in_ && in_->vaxisX > 0, 1);
    box(l.up, in_ && in_->vaxisY < 0, 2);
    box(l.down, in_ && in_->vaxisY > 0, 3);
    auto btn = [&](float cx, float cy, float r, const char* label, bool active) {
      cv_->circleAA(cx, cy, r + 2, active ? ink : rgb(110, 118, 140, 180));
      cv_->circleAA(cx, cy, r, active ? on : off);
      float tw = textWidth(label, 3);
      text(cx - tw * 0.5f, cy - 7.f * 3 * 0.5f, label, ink, 3);
    };
    btn(l.ax, l.ay, l.ar, "A", in_ && in_->vbtn[0]);
    btn(l.bx, l.by, l.br, "B", in_ && in_->vbtn[1]);
  }

  void start(Canvas& c) override { cv_ = &c; }
  void update(float dt, Input& in) override {
    in_ = &in;
    dt_ = dt;
    t_ += dt;
    cam.update(dt);
    if (in.pressed(Key::Escape)) in.quit = true;
    updateTouch(in);
    if (!pendingScene_.empty()) {
      if (scenes_.count(pendingScene_)) scene_ = pendingScene_;
      pendingScene_.clear();
    }
    if (loop_) loop_(*this);
    else if (auto it = scenes_.find(scene_); it != scenes_.end()) it->second(*this);
  }
  void draw(Canvas& c) override {
    cv_ = &c;
    if ((touchUi_ || padUi_) && in_) drawTouchControls();
  }

  std::string title_;
  int w_, h_;
  std::unique_ptr<Platform> plat_;
  Platform* platform_ = nullptr;
  std::map<std::string, std::function<void(Pyxora&)>> scenes_;
  std::string scene_, pendingScene_;
  bool touchUi_ = false, padUi_ = false;
  int stickId_ = -1, btnId_[3] = {-1, -1, -1};
  std::function<void(Pyxora&)> loop_;
  Canvas* cv_ = nullptr;
  Input* in_ = nullptr;
  float dt_ = 1.f / 60.f, t_ = 0;
  uint32_t seed_ = 2463534242u;
  float realFps_ = 60.f, realFrameMs_ = 16.67f, realPresentMs_ = 0.f;
  float audioMaster_ = 1.f, audioMusic_ = 1.f, audioSfx_ = 1.f, audioAmbience_ = 1.f;
  bool audioMute_ = false;
  float padScale_ = 1.f;
  bool padLeft_ = false;
  bool gpuFrameDone_ = false;
  std::function<void(Pyxora&, float)> renderFrame_;
  float renderAlpha_ = 0.f;
};

}  // namespace pyx
