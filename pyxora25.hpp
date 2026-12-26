// Copyright (c) 2026 VIRTIX STUDIO. Tous droits réservés.
// Socle 2.5D isométrique partagé : scène .gpx25, rendu trié en profondeur,
// gameplay saut/attaque/dash et sérialisation texte.
#pragma once
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <iomanip>
#include <sstream>
#include <string>
#include <vector>

#include "pyxora.hpp"

namespace pyx {
namespace g25 {

constexpr int MAX_COLS = 32, MAX_ROWS = 32, MAX_H = 6;
constexpr int TILE_COUNT = 6, OBJ_COUNT = 7;

enum TileKind { Grass = 0, Stone = 1, Wood = 2, Water = 3, Lava = 4, Wall = 5 };
enum ObjType { Spawn = 0, Coin = 1, Slime = 2, Crate = 3, Goal = 4, Heart = 5, Spike = 6 };
enum GameMode { Adventure = 0, Race = 1, Arena = 2, Smash = 3 };
constexpr int MODE_COUNT = 4;

inline const char* modeName(int m) {
  switch (m) {
    case Race: return "COURSE";
    case Arena: return "ARENE";
    case Smash: return "CASSE";
    default: return "AVENTURE";
  }
}

inline const char* modeDesc(int m) {
  switch (m) {
    case Race: return "Chrono : atteins la sortie avant la fin du temps";
    case Arena: return "Bats tous les slimes pour ouvrir la sortie";
    case Smash: return "Casse toutes les caisses pour ouvrir la sortie";
    default: return "Ramasse les pieces puis atteins la sortie";
  }
}

inline const char* tileName(int k) {
  switch (k) {
    case Grass: return "HERBE";
    case Stone: return "PIERRE";
    case Wood: return "BOIS";
    case Water: return "EAU";
    case Lava: return "LAVE";
    case Wall: return "MUR";
    default: return "?";
  }
}

inline const char* objName(int t) {
  switch (t) {
    case Spawn: return "DEPART";
    case Coin: return "PIECE";
    case Slime: return "SLIME";
    case Crate: return "CAISSE";
    case Goal: return "SORTIE";
    case Heart: return "COEUR";
    case Spike: return "PIC";
    default: return "?";
  }
}

struct Scene {
  struct Obj {
    int type = Coin;
    float x = 0, y = 0;
  };
  std::string name = "NIVEAU 1";
  int cols = 12, rows = 12;
  int mode = Adventure;
  float timeLimit = 60.f;
  std::vector<uint8_t> tile, height;
  std::vector<Obj> objs;

  Scene() { resize(12, 12); }
  bool inside(int c, int r) const { return c >= 0 && r >= 0 && c < cols && r < rows; }
  void resize(int c, int r, int kind = Grass, int h = 0) {
    cols = std::clamp(c, 1, MAX_COLS);
    rows = std::clamp(r, 1, MAX_ROWS);
    tile.assign(size_t(cols) * rows, uint8_t(std::clamp(kind, 0, TILE_COUNT - 1)));
    height.assign(size_t(cols) * rows, uint8_t(std::clamp(h, 0, MAX_H)));
    objs.clear();
  }
  int idx(int c, int r) const { return r * cols + c; }
  int kindAt(int c, int r) const { return inside(c, r) ? tile[size_t(idx(c, r))] : int(Grass); }
  int heightAt(int c, int r) const { return inside(c, r) ? height[size_t(idx(c, r))] : 0; }
  void setTile(int c, int r, int kind, int h) {
    if (!inside(c, r)) return;
    tile[size_t(idx(c, r))] = uint8_t(std::clamp(kind, 0, TILE_COUNT - 1));
    height[size_t(idx(c, r))] = uint8_t(std::clamp(h, 0, MAX_H));
  }
  void addObj(int type, float x, float y) {
    objs.push_back({std::clamp(type, 0, OBJ_COUNT - 1), x, y});
  }
  int count(int type) const {
    int n = 0;
    for (const auto& o : objs) if (o.type == type) ++n;
    return n;
  }
  int maxHeight() const {
    int m = 0;
    for (uint8_t h : height) m = std::max(m, int(h));
    return m;
  }
  float floorAt(float wx, float wy) const {
    return float(heightAt(int(std::floor(wx)), int(std::floor(wy))));
  }
  bool walkable(int c, int r) const {
    if (!inside(c, r)) return false;
    int k = kindAt(c, r);
    return k != Water && k != Lava && k != Wall;
  }
  // Copie en conservant le contenu dans la zone commune.
  Scene resized(int nc, int nr) const {
    Scene out;
    out.name = name;
    out.mode = std::clamp(mode, 0, MODE_COUNT - 1);
    out.timeLimit = timeLimit;
    out.resize(nc, nr);
    int cc = std::min(cols, out.cols), rr = std::min(rows, out.rows);
    for (int r = 0; r < rr; ++r)
      for (int c = 0; c < cc; ++c) out.setTile(c, r, kindAt(c, r), heightAt(c, r));
    for (const auto& o : objs)
      if (o.x < float(out.cols) && o.y < float(out.rows)) out.addObj(o.type, o.x, o.y);
    return out;
  }
};

inline Scene makeStarterScene() {
  Scene s;
  s.name = "VALLEE ISO";
  s.resize(12, 12, Grass, 0);
  // Sentier en pierre et tour de guet en bois.
  for (int c = 3; c <= 6; ++c) s.setTile(c, 8, Stone, 0);
  s.setTile(5, 6, Stone, 0);
  s.setTile(5, 7, Stone, 0);
  // Plateau de pierre a deux niveaux.
  for (int r = 1; r <= 3; ++r)
    for (int c = 1; c <= 3; ++c) s.setTile(c, r, Stone, 1);
  s.setTile(1, 1, Stone, 2);
  s.setTile(2, 1, Stone, 2);
  s.setTile(1, 2, Stone, 2);
  // Tour en bois.
  for (int c = 7; c <= 9; ++c) s.setTile(c, 2, Wood, 1);
  s.setTile(8, 1, Wood, 2);
  // Mare et pont de bois.
  s.setTile(7, 7, Water, 0);
  s.setTile(9, 7, Water, 0);
  s.setTile(8, 7, Wood, 0);
  s.setTile(7, 8, Water, 0);
  s.setTile(8, 8, Water, 0);
  s.setTile(9, 8, Water, 0);
  // Quelques dalles claires.
  for (int c = 1; c <= 3; ++c) s.setTile(c, 6, Stone, 0);
  s.setTile(10, 5, Stone, 1);
  s.setTile(10, 6, Stone, 1);
  s.addObj(Spawn, 2.5f, 9.5f);
  s.addObj(Coin, 1.5f, 1.5f);
  s.addObj(Coin, 3.5f, 2.5f);
  s.addObj(Coin, 8.5f, 1.5f);
  s.addObj(Coin, 5.5f, 5.5f);
  s.addObj(Coin, 11.5f, 8.5f);
  s.addObj(Coin, 10.5f, 5.5f);
  s.addObj(Slime, 5.5f, 6.5f);
  s.addObj(Slime, 10.5f, 9.5f);
  s.addObj(Slime, 6.5f, 4.5f);
  s.addObj(Crate, 6.5f, 6.5f);
  s.addObj(Crate, 10.5f, 7.5f);
  s.addObj(Goal, 10.5f, 1.5f);
  // Mur, coeur et pics pour montrer les mecanismes.
  s.setTile(4, 4, Wall, 0);
  s.setTile(4, 5, Wall, 0);
  s.addObj(Heart, 2.5f, 6.5f);
  s.addObj(Spike, 6.5f, 8.5f);
  return s;
}

inline Scene makeBlankScene(int c = 12, int r = 12) {
  Scene s;
  s.name = "MON JEU";
  s.mode = Adventure;
  s.timeLimit = 60.f;
  c = std::clamp(c, 4, MAX_COLS);
  r = std::clamp(r, 4, MAX_ROWS);
  s.resize(c, r, Grass, 0);
  s.addObj(Spawn, 1.5f, float(r) - 1.5f);
  s.addObj(Goal, float(c) - 1.5f, 1.5f);
  int midR = r / 2;
  s.addObj(Coin, float(c) / 2.f, float(midR) + 0.5f);
  s.addObj(Coin, float(c) / 2.f - 1.5f, float(midR) - 0.5f);
  s.addObj(Coin, float(c) / 2.f + 1.5f, float(midR) + 1.5f);
  s.setTile(c / 2, midR, Stone, 0);
  s.addObj(Slime, float(c) - 3.5f, float(r) / 2.f);
  return s;
}

// Genere un niveau de depart jouable pour un type de jeu et une taille carree.
inline Scene makeModeScene(int mode, int size) {
  size = std::clamp(size, 8, MAX_COLS);
  mode = std::clamp(mode, 0, MODE_COUNT - 1);
  if (mode == Adventure) {
    Scene s = makeBlankScene(size, size);
    s.mode = Adventure;
    s.name = "AVENTURE";
    return s;
  }
  Scene s;
  s.resize(size, size, Grass, 0);
  s.mode = mode;
  if (mode == Race) {
    s.name = "COURSE";
    s.timeLimit = float(40 + size);  // 48 s en 8x8, 64 s en 24x24
    s.addObj(Spawn, 1.5f, float(size) - 1.5f);
    s.addObj(Goal, float(size) - 1.5f, 1.5f);
    int mid = size / 2;
    for (int r = 2; r < size - 2; ++r) {
      if (r % 3 == 0) continue;  // passage libre
      s.setTile(mid, r, Water, 0);
      if (size >= 12 && r % 3 == 1 && mid > 2) s.setTile(mid - 1, r, Wall, 0);
    }
    for (int i = 0; i < 4; ++i) {
      float t = float(i) / 3.f;
      s.addObj(Coin, 2.5f + t * float(size - 5), float(size) - 2.5f - t * float(size - 5));
    }
    s.addObj(Slime, float(mid) - 2.5f, float(size) * 0.5f);
    s.addObj(Heart, float(size) - 2.5f, float(size) - 2.5f);
    return s;
  }
  // Arene et Casse : salle fermee par un mur sur le pourtour.
  for (int i = 0; i < size; ++i) {
    s.setTile(i, 0, Wall, 0);
    s.setTile(i, size - 1, Wall, 0);
    s.setTile(0, i, Wall, 0);
    s.setTile(size - 1, i, Wall, 0);
  }
  s.addObj(Spawn, float(size) / 2.f, float(size) - 1.5f);
  s.addObj(Goal, float(size) / 2.f, 1.5f);
  if (mode == Arena) {
    s.name = "ARENE";
    s.timeLimit = 90.f;
    int n = 3 + size / 6;
    float cx = float(size) * 0.5f, cy = float(size) * 0.5f;
    float rad = float(size) * 0.27f;
    for (int i = 0; i < n; ++i) {
      float a = 6.2831853f * float(i) / float(n) + 0.4f;
      float x = std::clamp(cx + std::cos(a) * rad, 1.6f, float(size) - 1.6f);
      float y = std::clamp(cy + std::sin(a) * rad, 1.6f, float(size) - 2.6f);
      s.addObj(Slime, x, y);
    }
    s.addObj(Coin, cx - 1.5f, cy - 1.5f);
    s.addObj(Coin, cx + 1.5f, cy + 1.5f);
    s.addObj(Heart, 2.5f, 2.5f);
    if (size >= 12) { s.setTile(size / 2, size / 2, Stone, 0); }
    return s;
  }
  // Smash : caisses a casser.
  s.name = "CASSE";
  s.timeLimit = 75.f;
  int n = 4 + size / 6;
  int spanC = std::max(1, size - 4), spanR = std::max(1, size - 6);
  for (int i = 0; i < n; ++i) {
    int c = 2 + (i * 5) % spanC;
    int r = 3 + (i * 3) % spanR;
    s.addObj(Crate, float(c) + 0.5f, float(r) + 0.5f);
  }
  s.addObj(Slime, float(size) - 3.5f, 3.5f);
  s.addObj(Heart, 2.5f, float(size) - 2.5f);
  s.addObj(Coin, float(size) / 2.f, float(size) / 2.f);
  return s;
}

// ------------------------------------------------------------- format texte
inline std::string cleanName(const std::string& n) {
  std::string out;
  for (char c : n) {
    if (c == '\n' || c == '\r') c = ' ';
    if (size_t(out.size()) >= 40) break;
    out.push_back(c);
  }
  size_t a = out.find_first_not_of(" \t");
  if (a == std::string::npos) return "NIVEAU";
  size_t b = out.find_last_not_of(" \t");
  out = out.substr(a, b - a + 1);
  return out.empty() ? "NIVEAU" : out;
}

inline std::string serialize(const Scene& s) {
  std::ostringstream o;
  o << "GPX25 3\n";
  o << "NAME " << cleanName(s.name) << "\n";
  o << "MODE " << std::clamp(s.mode, 0, MODE_COUNT - 1) << "\n";
  o << "TIME " << int(std::lround(std::clamp(s.timeLimit, 10.f, 600.f))) << "\n";
  o << "SIZE " << s.cols << " " << s.rows << "\n";
  for (int r = 0; r < s.rows; ++r)
    for (int c = 0; c < s.cols; ++c) {
      int k = s.kindAt(c, r), h = s.heightAt(c, r);
      if (k != Grass || h != 0) o << "T " << c << " " << r << " " << k << " " << h << "\n";
    }
  o << std::fixed << std::setprecision(2);
  for (const auto& b : s.objs)
    o << "OBJ " << b.type << " " << b.x << " " << b.y << "\n";
  o << "END\n";
  return o.str();
}

inline bool parse(const std::string& text, Scene& out) {
  std::istringstream in(text);
  std::string line;
  if (!std::getline(in, line)) return false;
  if (!line.empty() && line.back() == '\r') line.pop_back();
  int version = 0;
  if (line == "GPX25 1") version = 1;
  else if (line == "GPX25 2") version = 2;
  else if (line == "GPX25 3") version = 3;
  else return false;
  Scene tmp;
  bool sizeSet = false, ended = false;
  int objs = 0;
  while (std::getline(in, line)) {
    if (!line.empty() && line.back() == '\r') line.pop_back();
    if (line.find_first_not_of(" \t") == std::string::npos) continue;
    std::istringstream ls(line);
    std::string tag;
    if (!(ls >> tag)) continue;
    if (tag == "NAME") {
      std::string rest;
      std::getline(ls, rest);
      tmp.name = cleanName(rest);
    } else if (tag == "MODE") {
      int m = 0;
      if (version < 3 || !(ls >> m) || m < 0 || m >= MODE_COUNT) return false;
      tmp.mode = m;
    } else if (tag == "TIME") {
      float t = 0;
      if (version < 3 || !(ls >> t) || !std::isfinite(t) || t < 10.f || t > 600.f) return false;
      tmp.timeLimit = t;
    } else if (tag == "SIZE") {
      int c = 0, r = 0;
      if (sizeSet || !(ls >> c >> r) || c < 1 || c > MAX_COLS || r < 1 || r > MAX_ROWS) return false;
      tmp.resize(c, r);
      sizeSet = true;
    } else if (tag == "T") {
      int c = 0, r = 0, k = 0, h = 0;
      if (!sizeSet || !(ls >> c >> r >> k >> h)) return false;
      int maxK = version >= 2 ? TILE_COUNT : 5;
      if (!tmp.inside(c, r) || k < 0 || k >= maxK || h < 0 || h > MAX_H) return false;
      tmp.setTile(c, r, k, h);
    } else if (tag == "OBJ") {
      int type = 0;
      float x = 0, y = 0;
      if (!sizeSet || !(ls >> type >> x >> y)) return false;
      int maxT = version >= 2 ? OBJ_COUNT : 5;
      if (type < 0 || type >= maxT || !std::isfinite(x) || !std::isfinite(y)) return false;
      if (x < 0 || x > float(tmp.cols) || y < 0 || y > float(tmp.rows)) return false;
      if (++objs > 2000) return false;
      tmp.addObj(type, x, y);
    } else if (tag == "END") {
      ended = true;
      break;
    } else {
      return false;
    }
  }
  if (!sizeSet || !ended) return false;
  out = std::move(tmp);
  return true;
}

// ---------------------------------------------------------- projection iso
struct P25 {
  float x = 0, y = 0;
};
struct View25 {
  float scale = 1, ox = 0, oy = 0;
  // Camera 3D : rotation autour du centre de la scene, zoom et centre tourne.
  float yaw = 0, cs = 1, sn = 0;
  float cx = 0, cy = 0;
  float zoom = 1;
};
constexpr float HW = 32.f, HH = 16.f, ZH = 26.f;

inline P25 project(const View25& v, float wx, float wy, float z = 0) {
  float hw = HW * v.scale, hh = HH * v.scale, zh = ZH * v.scale;
  float dx = wx - v.cx, dy = wy - v.cy;
  float rx = dx * v.cs - dy * v.sn;
  float ry = dx * v.sn + dy * v.cs;
  return {v.ox + (rx - ry) * hw, v.oy + (rx + ry) * hh - z * zh};
}

inline float depthOf(const View25& v, float wx, float wy) {
  float dx = wx - v.cx, dy = wy - v.cy;
  return (dx * v.cs - dy * v.sn) + (dx * v.sn + dy * v.cs);
}

inline bool faceVisible(const View25& v, float nx, float ny) {
  return nx * (v.cs + v.sn) + ny * (v.cs - v.sn) > 0.0001f;
}

inline View25 viewInRectEx(const Scene& s, float x, float y, float w, float h, float margin,
                           float yaw, float zoom) {
  View25 v;
  int mh = s.maxHeight();
  float cs = std::cos(yaw), sn = std::sin(yaw);
  float hx = float(s.cols) * 0.5f, hy = float(s.rows) * 0.5f;
  float A = hx * std::fabs(cs) + hy * std::fabs(sn);
  float B = hx * std::fabs(sn) + hy * std::fabs(cs);
  float spanW = 2.f * (A + B) * HW;
  float spanH = 2.f * (A + B) * HH + float(mh) * ZH;
  float availW = std::max(40.f, w - 2 * margin);
  float availH = std::max(40.f, h - 2 * margin);
  zoom = std::clamp(zoom, 0.4f, 2.4f);
  v.scale = std::clamp(std::min(availW / spanW, availH / spanH), 0.16f, 1.7f) * zoom;
  v.yaw = yaw; v.cs = cs; v.sn = sn; v.zoom = zoom;
  v.cx = hx; v.cy = hy;
  v.ox = x + w * 0.5f;
  float top = y + margin + (availH - spanH * v.scale) * 0.5f;
  v.oy = top + float(mh) * ZH * v.scale + (A + B) * HH * v.scale;
  return v;
}

inline View25 viewInRect(const Scene& s, float x, float y, float w, float h, float margin = 16) {
  return viewInRectEx(s, x, y, w, h, margin, 0.f, 1.f);
}

inline void quad(Pyxora& g, const P25& a, const P25& b, const P25& c, const P25& d, Color col) {
  g.tri(a.x, a.y, b.x, b.y, c.x, c.y, col);
  g.tri(a.x, a.y, c.x, c.y, d.x, d.y, col);
}

inline Color shade(Color c, float f, int add = 0) {
  auto ch = [&](int v) { return uint8_t(std::clamp(int(float(v) * f) + add, 0, 255)); };
  return {ch(c.r), ch(c.g), ch(c.b), c.a};
}

inline Color tileTopColor(int kind) {
  switch (kind) {
    case Stone: return rgb(150, 156, 172);
    case Wood: return rgb(176, 126, 78);
    case Water: return rgb(54, 136, 220);
    case Lava: return rgb(232, 92, 48);
    case Wall: return rgb(92, 100, 124);
    default: return rgb(104, 178, 86);
  }
}

inline Color objColor(int type) {
  switch (type) {
    case Spawn: return rgb(96, 208, 132);
    case Coin: return rgb(250, 210, 54);
    case Slime: return rgb(214, 82, 154);
    case Crate: return rgb(190, 134, 74);
    case Goal: return rgb(72, 214, 228);
    case Heart: return rgb(240, 92, 120);
    case Spike: return rgb(198, 206, 222);
    default: return colors::white;
  }
}

inline void drawTile(Pyxora& g, const Scene& s, int c, int r, const View25& v) {
  int kind = s.kindAt(c, r), h = s.heightAt(c, r);
  P25 a = project(v, float(c), float(r), float(h));
  P25 b = project(v, float(c + 1), float(r), float(h));
  P25 cc = project(v, float(c + 1), float(r + 1), float(h));
  P25 d = project(v, float(c), float(r + 1), float(h));
  Color top = tileTopColor(kind);
  if (h > 0) {
    P25 a0 = project(v, float(c), float(r), 0);
    P25 b0 = project(v, float(c + 1), float(r), 0);
    P25 c0 = project(v, float(c + 1), float(r + 1), 0);
    P25 d0 = project(v, float(c), float(r + 1), 0);
    Color sideR = shade(top, 0.58f, -8);
    Color sideL = shade(top, 0.76f, -4);
    Color sideR2 = shade(top, 0.66f, -6);
    Color sideL2 = shade(top, 0.84f, -2);
    if (kind == Water) { sideR = rgb(28, 92, 166); sideL = rgb(38, 112, 192); sideR2 = rgb(34, 102, 178); sideL2 = rgb(44, 122, 204); }
    else if (kind == Lava) { sideR = rgb(146, 42, 24); sideL = rgb(190, 62, 30); sideR2 = rgb(164, 50, 26); sideL2 = rgb(208, 74, 34); }
    else if (kind == Wall) { sideR = rgb(48, 54, 74); sideL = rgb(68, 74, 98); sideR2 = rgb(56, 62, 84); sideL2 = rgb(76, 84, 108); }
    // Faces visibles selon la rotation : +x, +y, -x, -y.
    if (faceVisible(v, 1, 0)) quad(g, b, cc, c0, b0, sideR);
    if (faceVisible(v, 0, 1)) quad(g, d, cc, c0, d0, sideL);
    if (faceVisible(v, -1, 0)) quad(g, a, d, d0, a0, sideR2);
    if (faceVisible(v, 0, -1)) quad(g, a, b, b0, a0, sideL2);
    if (faceVisible(v, 1, 0)) g.line(cc.x, cc.y, c0.x, c0.y, rgb(8, 10, 18, 70));
  }
  float checker = ((c + r) & 1) ? 0.93f : 1.0f;
  top = shade(top, checker + std::min(h, 4) * 0.025f);
  quad(g, a, b, cc, d, top);
  // Détails discrets pour distinguer les terrains.
  P25 e0 = project(v, float(c) + 0.5f, float(r) + 0.5f, float(h));
  float sc = v.scale;
  if (kind == Grass) {
    g.line(e0.x - 7 * sc, e0.y - 1 * sc, e0.x - 2 * sc, e0.y + 2 * sc, rgb(70, 144, 62, 110));
    g.line(e0.x + 3 * sc, e0.y + 2 * sc, e0.x + 8 * sc, e0.y - 2 * sc, rgb(70, 144, 62, 90));
  } else if (kind == Stone) {
    g.line(e0.x - 9 * sc, e0.y - 2 * sc, e0.x - 1 * sc, e0.y + 1 * sc, rgb(102, 108, 126, 120));
    g.line(e0.x - 1 * sc, e0.y + 1 * sc, e0.x + 5 * sc, e0.y - 2 * sc, rgb(102, 108, 126, 90));
  } else if (kind == Wood) {
    g.line(e0.x - 12 * sc, e0.y, e0.x + 12 * sc, e0.y, rgb(112, 74, 42, 150));
    g.line(e0.x - 5 * sc, e0.y - 4 * sc, e0.x - 5 * sc, e0.y + 4 * sc, rgb(112, 74, 42, 100));
    g.line(e0.x + 6 * sc, e0.y - 4 * sc, e0.x + 6 * sc, e0.y + 4 * sc, rgb(112, 74, 42, 100));
  } else if (kind == Water) {
    float ph = float(c + r) * 0.7f;
    g.line(e0.x - 14 * sc, e0.y - 2 * sc, e0.x - 4 * sc, e0.y + 2 * sc, rgb(172, 224, 255, 140));
    g.line(e0.x + 3 * sc, e0.y + 3 * sc, e0.x + 13 * sc, e0.y - 1 * sc, rgb(172, 224, 255, 110));
    (void)ph;
  } else if (kind == Lava) {
    g.line(e0.x - 10 * sc, e0.y - 1 * sc, e0.x - 2 * sc, e0.y + 2 * sc, rgb(255, 196, 72, 190));
    g.line(e0.x + 2 * sc, e0.y + 1 * sc, e0.x + 11 * sc, e0.y - 2 * sc, rgb(255, 160, 54, 150));
  } else if (kind == Wall) {
    // Briques sombres : obstacle infranchissable.
    g.line(e0.x - 14 * sc, e0.y - 3 * sc, e0.x + 14 * sc, e0.y - 3 * sc, rgb(48, 54, 74, 190));
    g.line(e0.x - 14 * sc, e0.y + 3 * sc, e0.x + 14 * sc, e0.y + 3 * sc, rgb(48, 54, 74, 160));
    g.line(e0.x - 5 * sc, e0.y - 3 * sc, e0.x - 5 * sc, e0.y + 3 * sc, rgb(48, 54, 74, 150));
    g.line(e0.x + 5 * sc, e0.y - 3 * sc, e0.x + 5 * sc, e0.y + 3 * sc, rgb(48, 54, 74, 150));
  }
  Color edge = rgb(8, 10, 18, 60);
  g.line(a.x, a.y, b.x, b.y, edge);
  g.line(b.x, b.y, cc.x, cc.y, edge);
  g.line(cc.x, cc.y, d.x, d.y, edge);
  g.line(d.x, d.y, a.x, a.y, edge);
}

inline void drawShadow(Pyxora& g, const View25& v, float wx, float wy, float floorZ, float radius, int alpha = 80) {
  P25 p = project(v, wx, wy, floorZ + 0.01f);
  g.ellipse(p.x, p.y + 2.f * v.scale, radius * v.scale, radius * 0.5f * v.scale, rgb(7, 9, 16, alpha));
}

// Cube isométrique utilisé pour les caisses et les objets d'éditeur.
inline void drawBox(Pyxora& g, const View25& v, float wx, float wy, float baseZ, float half, float height,
                    Color top, Color left, Color right) {
  P25 a = project(v, wx - half, wy - half, baseZ + height);
  P25 b = project(v, wx + half, wy - half, baseZ + height);
  P25 c = project(v, wx + half, wy + half, baseZ + height);
  P25 d = project(v, wx - half, wy + half, baseZ + height);
  P25 a0 = project(v, wx - half, wy - half, baseZ);
  P25 b0 = project(v, wx + half, wy - half, baseZ);
  P25 c0 = project(v, wx + half, wy + half, baseZ);
  P25 d0 = project(v, wx - half, wy + half, baseZ);
  if (faceVisible(v, 1, 0)) quad(g, b, c, c0, b0, right);
  if (faceVisible(v, 0, 1)) quad(g, d, c, c0, d0, left);
  if (faceVisible(v, -1, 0)) quad(g, a, d, d0, a0, shade(right, 0.78f));
  if (faceVisible(v, 0, -1)) quad(g, a, b, b0, a0, shade(left, 0.78f));
  quad(g, a, b, c, d, top);
  Color edge = rgb(20, 18, 26, 145);
  g.line(a.x, a.y, b.x, b.y, edge);
  g.line(b.x, b.y, c.x, c.y, edge);
  g.line(c.x, c.y, d.x, d.y, edge);
  g.line(d.x, d.y, a.x, a.y, edge);
  g.line(c.x, c.y, c0.x, c0.y, edge);
}

inline void drawCoin(Pyxora& g, const View25& v, float wx, float wy, float floorZ, float time, float phase) {
  float bob = 0.36f + std::sin(time * 4.3f + phase) * 0.06f;
  drawShadow(g, v, wx, wy, floorZ, 7.f, 70);
  P25 p = project(v, wx, wy, floorZ + bob);
  float s = v.scale;
  g.ellipse(p.x, p.y - 8 * s, 7.5f * s, 10.5f * s, rgb(178, 122, 26));
  g.ellipse(p.x, p.y - 8 * s, 5.6f * s, 8.5f * s, rgb(250, 210, 54));
  g.ellipse(p.x, p.y - 8 * s, 2.2f * s, 4.2f * s, rgb(255, 242, 176));
  g.line(p.x - 1 * s, p.y - 14 * s, p.x - 1 * s, p.y - 3 * s, rgb(255, 248, 208, 200));
}

inline void drawHeart(Pyxora& g, const View25& v, float wx, float wy, float floorZ, float time, float phase) {
  float bob = 0.34f + std::sin(time * 4.f + phase) * 0.06f;
  drawShadow(g, v, wx, wy, floorZ, 7.f, 70);
  P25 p = project(v, wx, wy, floorZ + bob);
  float s = v.scale;
  float cy = p.y - 8 * s;
  g.ellipse(p.x - 4 * s, cy - 2 * s, 5.5f * s, 5.5f * s, rgb(208, 52, 86));
  g.ellipse(p.x + 4 * s, cy - 2 * s, 5.5f * s, 5.5f * s, rgb(208, 52, 86));
  g.tri(p.x - 9 * s, cy + 1 * s, p.x + 9 * s, cy + 1 * s, p.x, cy + 12 * s, rgb(208, 52, 86));
  g.ellipse(p.x - 3.5f * s, cy - 2.5f * s, 3.6f * s, 3.6f * s, rgb(246, 96, 128));
  g.ellipse(p.x + 3.5f * s, cy - 2.5f * s, 3.6f * s, 3.6f * s, rgb(246, 96, 128));
  g.line(p.x - 4 * s, cy - 4 * s, p.x - 1 * s, cy - 4 * s, rgb(255, 196, 208, 210));
}

inline void drawSpike(Pyxora& g, const View25& v, float wx, float wy, float floorZ) {
  drawShadow(g, v, wx, wy, floorZ, 12.f, 70);
  float s = v.scale;
  P25 base = project(v, wx, wy, floorZ + 0.04f);
  for (int i = -1; i <= 1; ++i) {
    P25 c = project(v, wx + float(i) * 0.18f, wy, floorZ);
    P25 tip{c.x, c.y - 19 * s};
    g.tri(c.x - 7 * s, c.y + 3 * s, c.x + 7 * s, c.y + 3 * s, tip.x, tip.y, rgb(176, 184, 204));
    g.tri(c.x - 2 * s, c.y + 3 * s, c.x + 3 * s, c.y + 3 * s, tip.x, tip.y, rgb(226, 232, 246));
  }
  g.ellipse(base.x, base.y + 3 * s, 14 * s, 4 * s, rgb(76, 82, 102, 190));
}

inline void drawSlime(Pyxora& g, const View25& v, float wx, float wy, float floorZ, float time, float phase) {
  bool dead = floorZ < -0.5f;
  (void)dead;
  drawShadow(g, v, wx, wy, floorZ, 13.f, 75);
  float s = v.scale;
  float squish = 1.f + std::sin(time * 6.f + phase) * 0.07f;
  P25 p = project(v, wx, wy, floorZ);
  float cy = p.y - 9 * s;
  g.ellipse(p.x, cy, 15 * s / squish, 12 * s * squish, rgb(148, 42, 112));
  g.ellipse(p.x, cy - 2 * s, 13 * s / squish, 10 * s * squish, rgb(216, 82, 158));
  g.ellipse(p.x - 4 * s, cy - 5 * s, 4 * s, 2.4f * s, rgb(255, 184, 226, 170));
  g.circle(p.x - 5 * s, cy - 2 * s, 2.4f * s, rgb(20, 16, 28));
  g.circle(p.x + 5 * s, cy - 2 * s, 2.4f * s, rgb(20, 16, 28));
  g.circle(p.x - 5.8f * s, cy - 2.8f * s, 0.8f * s, colors::white);
  g.circle(p.x + 4.2f * s, cy - 2.8f * s, 0.8f * s, colors::white);
}

inline void drawCrate(Pyxora& g, const View25& v, float wx, float wy, float floorZ) {
  drawShadow(g, v, wx, wy, floorZ, 13.f, 76);
  drawBox(g, v, wx, wy, floorZ, 0.27f, 0.56f, rgb(204, 150, 86), rgb(132, 88, 48), rgb(158, 106, 58));
  P25 a = project(v, wx - 0.27f, wy, floorZ + 0.56f);
  P25 b = project(v, wx + 0.27f, wy, floorZ + 0.56f);
  g.line(a.x, a.y, b.x, b.y, rgb(104, 66, 34, 190));
  P25 c = project(v, wx, wy - 0.27f, floorZ + 0.56f);
  P25 d = project(v, wx, wy + 0.27f, floorZ + 0.56f);
  g.line(c.x, c.y, d.x, d.y, rgb(104, 66, 34, 160));
}

inline void drawGoal(Pyxora& g, const View25& v, float wx, float wy, float floorZ, float time) {
  drawShadow(g, v, wx, wy, floorZ, 17.f, 80);
  float s = v.scale;
  P25 p = project(v, wx, wy, floorZ);
  float pulse = 1.f + std::sin(time * 3.2f) * 0.06f;
  g.ellipse(p.x, p.y - 24 * s, 23 * s * pulse, 31 * s * pulse, rgb(36, 96, 120));
  g.ellipse(p.x, p.y - 24 * s, 19 * s * pulse, 27 * s * pulse, rgb(72, 214, 228));
  g.ellipse(p.x, p.y - 23 * s, 13 * s * pulse, 21 * s * pulse, rgb(16, 30, 52));
  g.ellipse(p.x, p.y - 22 * s, 8 * s, 15 * s, rgb(160, 244, 250, 170));
  g.ellipse(p.x, p.y - 4 * s, 17 * s, 5 * s, rgb(86, 224, 236, 100));
}

inline void drawSpawnMarker(Pyxora& g, const View25& v, float wx, float wy, float floorZ) {
  drawShadow(g, v, wx, wy, floorZ, 9.f, 65);
  float s = v.scale;
  P25 p = project(v, wx, wy, floorZ);
  g.line(p.x, p.y, p.x, p.y - 42 * s, rgb(226, 232, 244));
  P25 top{p.x, p.y - 42 * s};
  g.tri(top.x, top.y, top.x + 22 * s, top.y + 8 * s, top.x, top.y + 16 * s, rgb(86, 208, 132));
  g.circle(p.x, p.y, 5 * s, rgb(86, 208, 132));
  g.circle(p.x, p.y, 2 * s, rgb(216, 255, 228));
}

inline void drawPlayerShape(Pyxora& g, const View25& v, float wx, float wy, float floorZ, float jumpZ,
                            float faceSX, float faceSY, float attackT, float dashT, float invuln) {
  drawShadow(g, v, wx, wy, floorZ, 12.f, std::clamp(int(92 - jumpZ * 42), 35, 92));
  P25 p = project(v, wx, wy, floorZ + jumpZ);
  float s = v.scale;
  int alpha = (invuln > 0 && int(invuln * 24.f) % 2 == 0) ? 130 : 255;
  Color skin{244, 198, 150, uint8_t(alpha)};
  Color blue{72, 126, 232, uint8_t(alpha)};
  Color blueDark{42, 84, 176, uint8_t(alpha)};
  Color pants{44, 50, 72, uint8_t(alpha)};
  Color boot{28, 30, 42, uint8_t(alpha)};
  float kick = jumpZ > 0.05f ? 3.f * s : 0.f;
  // Jambes et bottes.
  g.rect(p.x - 8 * s, p.y - 13 * s - kick, 6 * s, 11 * s, pants);
  g.rect(p.x + 2 * s, p.y - 13 * s - kick, 6 * s, 11 * s, pants);
  g.rect(p.x - 9 * s, p.y - 4 * s - kick, 8 * s, 4 * s, boot);
  g.rect(p.x + 1 * s, p.y - 4 * s - kick, 8 * s, 4 * s, boot);
  // Torse.
  g.rect(p.x - 10 * s, p.y - 31 * s, 20 * s, 19 * s, blue);
  g.rect(p.x - 10 * s, p.y - 16 * s, 20 * s, 4 * s, blueDark);
  g.rect(p.x - 2 * s, p.y - 31 * s, 4 * s, 19 * s, rgb(124, 170, 250, uint8_t(alpha)));
  // Bras.
  g.rect(p.x - 15 * s, p.y - 28 * s, 5 * s, 14 * s, blueDark);
  g.rect(p.x + 10 * s, p.y - 28 * s, 5 * s, 14 * s, blueDark);
  g.circle(p.x - 12.5f * s, p.y - 14 * s, 3.f * s, skin);
  g.circle(p.x + 12.5f * s, p.y - 14 * s, 3.f * s, skin);
  // Tete et casque.
  g.circle(p.x, p.y - 40 * s, 9.5f * s, skin);
  g.rect(p.x - 10 * s, p.y - 51 * s, 20 * s, 6 * s, rgb(238, 84, 72, uint8_t(alpha)));
  g.rect(p.x - 7 * s, p.y - 47 * s, 14 * s, 4 * s, rgb(190, 54, 54, uint8_t(alpha)));
  g.circle(p.x - 3.6f * s, p.y - 39 * s, 1.4f * s, rgb(24, 22, 32, uint8_t(alpha)));
  g.circle(p.x + 3.6f * s, p.y - 39 * s, 1.4f * s, rgb(24, 22, 32, uint8_t(alpha)));
  // Epee au repos.
  if (attackT <= 0 && dashT <= 0) {
    g.line(p.x + 13 * s, p.y - 12 * s, p.x + 17 * s, p.y - 34 * s, rgb(214, 222, 236, uint8_t(alpha)));
  }
  // Attaque : arc lumineux dans la direction du regard.
  if (attackT > 0) {
    float len = std::sqrt(faceSX * faceSX + faceSY * faceSY);
    if (len < 0.01f) { faceSX = 0; faceSY = 1; len = 1; }
    float dx = faceSX / len, dy = faceSY / len;
    float px = -dy, py = dx;
    P25 c = project(v, wx, wy, floorZ + jumpZ + 0.25f);
    float r = 28.f * s;
    for (int i = -2; i <= 2; ++i) {
      float off = float(i) * 5.f * s;
      float swing = float(i) * 0.22f;
      g.line(c.x + dx * (r - 10 * s) + px * (off - 8 * s * swing),
             c.y + dy * (r - 10 * s) + py * (off - 8 * s * swing),
             c.x + dx * (r + 12 * s) + px * off,
             c.y + dy * (r + 12 * s) + py * off,
             i == 0 ? rgb(255, 246, 206) : rgb(255, 190, 82, 190));
    }
  }
  if (dashT > 0) {
    for (int i = 1; i <= 3; ++i) {
      g.line(p.x - 20 * s * i, p.y - 18 * s - i * 5 * s, p.x - 34 * s * i, p.y - 18 * s - i * 5 * s,
             rgb(120, 210, 255, 120 - i * 24));
    }
  }
}

// ---------------------------------------------------------- runtime 2.5D
enum EventBits {
  EvJump = 1, EvAttack = 2, EvDash = 4, EvCoin = 8, EvHit = 16,
  EvEnemy = 32, EvCrate = 64, EvWin = 128, EvLose = 256, EvHeal = 512
};

struct Game25 {
  struct Rt {
    Scene::Obj o;
    bool active = true;
    float ox = 0, oy = 0, phase = 0, dx = 1, dy = 0;
  };
  Scene scene;
  std::vector<Rt> rts;
  float px = 0.5f, py = 0.5f, jumpZ = 0, vz = 0, floorZ = 0;
  float safeX = 0.5f, safeY = 0.5f;
  float fgx = 0, fgy = 1;
  float dashDX = 0, dashDY = 1;
  bool grounded = true, dashActive = false;
  int hearts = 3, score = 0, coinsTotal = 0, coinsGot = 0, slimesTotal = 0, cratesTotal = 0;
  bool hasSpawn = false, hasGoal = false, won = false, lost = false;
  float invuln = 0, attackT = 0, attackCd = 0, dashT = 0, dashCd = 0, time = 0, timeLeft = 0;
  uint32_t events = 0;

  void reset(const Scene& s) {
    scene = s;
    rts.clear();
    coinsTotal = coinsGot = slimesTotal = cratesTotal = 0;
    hasSpawn = hasGoal = false;
    hearts = 3; score = 0;
    won = lost = false;
    timeLeft = scene.mode == Race ? scene.timeLimit : 0.f;
    jumpZ = vz = floorZ = invuln = attackT = attackCd = dashT = dashCd = 0;
    grounded = true; dashActive = false;
    fgx = 0; fgy = 1;
    time = 0; events = 0;
    float sx = 0.5f, sy = 0.5f;
    for (size_t i = 0; i < s.objs.size(); ++i) {
      const auto& o = s.objs[i];
      Rt r;
      r.o = o;
      r.ox = o.x; r.oy = o.y; r.phase = float(i) * 1.37f;
      float a = r.phase * 1.9f;
      r.dx = std::cos(a); r.dy = std::sin(a);
      if (o.type == Spawn && !hasSpawn) { sx = o.x; sy = o.y; hasSpawn = true; }
      if (o.type == Coin) ++coinsTotal;
      if (o.type == Slime) ++slimesTotal;
      if (o.type == Crate) ++cratesTotal;
      if (o.type == Goal) hasGoal = true;
      rts.push_back(r);
    }
    if (!hasSpawn) {
      // Repli : premiere case marchable.
      for (int r = 0; r < scene.rows && !hasSpawn; ++r)
        for (int c = 0; c < scene.cols; ++c)
          if (scene.walkable(c, r)) { sx = c + 0.5f; sy = r + 0.5f; hasSpawn = true; break; }
    }
    px = sx; py = sy; safeX = sx; safeY = sy;
    floorZ = scene.floorAt(px, py);
  }

  uint32_t takeEvents() {
    uint32_t e = events;
    events = 0;
    return e;
  }

  int cellKindAt(float x, float y) const { return scene.kindAt(int(std::floor(x)), int(std::floor(y))); }
  float cellHeightAt(float x, float y) const { return scene.floorAt(x, y); }

  int crateNear(float x, float y, float* cxOut = nullptr, float* cyOut = nullptr) const {
    for (size_t i = 0; i < rts.size(); ++i) {
      const Rt& r = rts[i];
      if (!r.active || r.o.type != Crate) continue;
      float dx = r.o.x - x, dy = r.o.y - y;
      if (dx * dx + dy * dy < 0.30f) {
        if (cxOut) *cxOut = r.o.x;
        if (cyOut) *cyOut = r.o.y;
        return int(i);
      }
    }
    return -1;
  }

  bool pointBlockedByCrate(float x, float y) const { return crateNear(x, y) >= 0; }

  bool canEnter(float nx, float ny, float jz, bool breakCrate) {
    if (nx < 0.24f || ny < 0.24f || nx > float(scene.cols) - 0.24f || ny > float(scene.rows) - 0.24f)
      return false;
    int c = int(std::floor(nx)), r = int(std::floor(ny));
    if (!scene.inside(c, r)) return false;
    int k = scene.kindAt(c, r);
    if (k == Wall) return false;
    if ((k == Water || k == Lava) && jz < 0.30f) return false;
    int curH = scene.heightAt(int(std::floor(px)), int(std::floor(py)));
    int nh = scene.heightAt(c, r);
    if (nh > curH + 1) return false;
    int ci = crateNear(nx, ny);
    if (ci >= 0) {
      if (breakCrate && dashT > 0) {
        rts[size_t(ci)].active = false;
        score += 50;
        events |= EvCrate;
        return true;
      }
      return false;
    }
    return true;
  }

  void stepMove(float dx, float dy, bool breakCrate) {
    if (dx != 0) {
      float nx = px + dx;
      if (canEnter(nx, py, jumpZ, breakCrate)) px = nx;
    }
    if (dy != 0) {
      float ny = py + dy;
      if (canEnter(px, ny, jumpZ, breakCrate)) py = ny;
    }
  }

  void hurt(float fromX, float fromY) {
    if (invuln > 0 || won || lost) return;
    --hearts;
    invuln = 1.35f;
    attackT = 0;
    events |= EvHit;
    if (hearts <= 0) {
      hearts = 0;
      lost = true;
      events |= EvLose;
      return;
    }
    float dx = px - fromX, dy = py - fromY;
    float len = std::sqrt(dx * dx + dy * dy);
    if (len < 0.001f) { dx = 0; dy = 1; len = 1; }
    dx /= len; dy /= len;
    float k = 0.75f;
    if (canEnter(px + dx * k, py, jumpZ, false)) px += dx * k;
    if (canEnter(px, py + dy * k, jumpZ, false)) py += dy * k;
  }

  void melee() {
    for (auto& r : rts) {
      if (!r.active) continue;
      float dx = r.o.x - px, dy = r.o.y - py;
      float d2 = dx * dx + dy * dy;
      if (r.o.type == Slime && d2 < 1.15f * 1.15f) {
        r.active = false;
        score += 200;
        events |= EvEnemy;
      } else if (r.o.type == Crate && d2 < 1.2f * 1.2f) {
        r.active = false;
        score += 50;
        events |= EvCrate;
      }
    }
  }

  void update(float dt, float ix, float iy, bool jumpPressed, bool attackPressed, bool dashPressed) {
    events = 0;
    if (won || lost) return;
    time += dt;
    if (scene.mode == Race) timeLeft = std::max(0.f, scene.timeLimit - time);
    invuln = std::max(0.f, invuln - dt);
    attackT = std::max(0.f, attackT - dt);
    attackCd = std::max(0.f, attackCd - dt);
    dashT = std::max(0.f, dashT - dt);
    dashCd = std::max(0.f, dashCd - dt);
    dashActive = dashT > 0;
    // Joystick a l'ecran : droite = +X, bas = +Y ; conversion vers les axes isométriques.
    ix = std::clamp(ix, -1.f, 1.f);
    iy = std::clamp(iy, -1.f, 1.f);
    float dc = (ix + iy) * 0.70710678f;
    float dr = (-ix + iy) * 0.70710678f;
    float len = std::sqrt(dc * dc + dr * dr);
    if (len > 1.f) { dc /= len; dr /= len; len = 1.f; }
    if (len > 0.12f) {
      fgx = dc / len; fgy = dr / len;
    }
    if (jumpPressed && grounded) {
      vz = 4.6f;
      grounded = false;
      events |= EvJump;
    }
    if (attackPressed && attackCd <= 0) {
      attackT = 0.22f;
      attackCd = 0.34f;
      events |= EvAttack;
      melee();
    }
    if (dashPressed && dashCd <= 0) {
      dashT = 0.18f;
      dashCd = 0.65f;
      dashActive = true;
      dashDX = fgx; dashDY = fgy;
      invuln = std::max(invuln, 0.22f);
      events |= EvDash;
    }
    float speed = 3.15f;
    if (dashT > 0) {
      stepMove(dashDX * 7.8f * dt, dashDY * 7.8f * dt, true);
    } else if (len > 0.12f) {
      stepMove(dc * speed * dt, dr * speed * dt, false);
    }
    // Saut et gravite.
    if (!grounded) {
      jumpZ += vz * dt;
      vz -= 14.f * dt;
      if (jumpZ <= 0) {
        jumpZ = 0; vz = 0; grounded = true;
        int k = cellKindAt(px, py);
        if (k == Water || k == Lava) {
          hurt(px, py + 0.01f);
          px = safeX; py = safeY;
          jumpsafe();
        }
      }
    } else {
      jumpZ = 0;
    }
    // Sol lisse et point de reprise.
    float target = cellHeightAt(px, py);
    floorZ += (target - floorZ) * std::min(1.f, dt * 14.f);
    if (std::fabs(target - floorZ) < 0.01f) floorZ = target;
    if (grounded) {
      int c = int(std::floor(px)), r = int(std::floor(py));
      if (scene.walkable(c, r)) { safeX = px; safeY = py; }
    }
    // Slimes : patrouille sinusoïdale, contact blessant, dash/attaque lethals.
    for (auto& r : rts) {
      if (!r.active || r.o.type != Slime) continue;
      float patrolSpeed = 0.9f + std::fmod(r.phase, 1.f) * 0.35f;
      float off = std::sin(time * patrolSpeed) * 1.10f;
      float nx = r.ox + r.dx * off, ny = r.oy + r.dy * off;
      bool ok = nx > 0.3f && ny > 0.3f && nx < float(scene.cols) - 0.3f && ny < float(scene.rows) - 0.3f;
      if (ok) {
        int c = int(std::floor(nx)), rr = int(std::floor(ny));
        if (!scene.walkable(c, rr)) ok = false;
        if (std::abs(scene.heightAt(c, rr) - scene.heightAt(int(std::floor(r.ox)), int(std::floor(r.oy)))) > 1)
          ok = false;
        if (crateNear(nx, ny) >= 0) ok = false;
      }
      if (ok) { r.o.x = nx; r.o.y = ny; }
      float dx = r.o.x - px, dy = r.o.y - py;
      float d2 = dx * dx + dy * dy;
      if (d2 < 0.62f * 0.62f) {
        if (dashT > 0 || attackT > 0) {
          r.active = false;
          score += 200;
          events |= EvEnemy;
        } else {
          hurt(r.o.x, r.o.y);
        }
      }
    }
    // Pieces et sortie.
    for (auto& r : rts) {
      if (!r.active) continue;
      float dx = r.o.x - px, dy = r.o.y - py;
      float d2 = dx * dx + dy * dy;
      if (r.o.type == Coin && d2 < 0.55f * 0.55f) {
        r.active = false;
        ++coinsGot;
        score += 100;
        events |= EvCoin;
      } else if (r.o.type == Heart && d2 < 0.55f * 0.55f && hearts < 3) {
        r.active = false;
        ++hearts;
        score += 100;
        events |= EvHeal;
      } else if (r.o.type == Spike && d2 < 0.42f * 0.42f && jumpZ < 0.25f) {
        if (invuln <= 0) hurt(r.o.x, r.o.y);
      } else if (r.o.type == Goal && d2 < 0.68f * 0.68f && goalOpen()) {
        won = true;
        score += 500;
        if (scene.mode == Race) score += int(timeLeft) * 10;
        events |= EvWin;
      }
    }
    if (!won && !lost && !hasGoal) {
      if (scene.mode == Arena) {
        if (slimesTotal > 0 && slimesLeft() == 0) {
          won = true; score += 500; events |= EvWin;
        }
      } else if (scene.mode == Smash) {
        if (cratesTotal > 0 && cratesLeft() == 0) {
          won = true; score += 500; events |= EvWin;
        }
      } else if (scene.mode == Adventure) {
        if (coinsTotal > 0 && coinsGot >= coinsTotal) {
          won = true;
          score += 500;
          events |= EvWin;
        } else if (coinsTotal == 0 && slimesTotal > 0) {
          int alive = 0;
          for (const auto& r : rts) if (r.active && r.o.type == Slime) ++alive;
          if (alive == 0) {
            won = true;
            score += 500;
            events |= EvWin;
          }
        }
      }
    }
    if (!won && !lost && scene.mode == Race && timeLeft <= 0.f) {
      lost = true;
      events |= EvLose;
    }
  }

  void jumpsafe() {
    jumpZ = 0; vz = 0; grounded = true;
    floorZ = scene.floorAt(safeX, safeY);
    px = safeX; py = safeY;
  }

  int slimesLeft() const {
    int n = 0;
    for (const auto& r : rts) if (r.active && r.o.type == Slime) ++n;
    return n;
  }
  int cratesLeft() const {
    int n = 0;
    for (const auto& r : rts) if (r.active && r.o.type == Crate) ++n;
    return n;
  }
  // La sortie s'ouvre selon le type de jeu.
  bool goalOpen() const {
    switch (scene.mode) {
      case Race: return true;
      case Arena: return slimesLeft() == 0;
      case Smash: return cratesLeft() == 0;
      default: return coinsGot >= coinsTotal;
    }
  }
  bool allCoins() const { return coinsGot >= coinsTotal; }
  float faceScreenX() const {
    // Vecteur grille -> ecran iso : (dx - dy, (dx + dy) * 0.5).
    return fgx - fgy;
  }
  float faceScreenY() const { return (fgx + fgy) * 0.5f + 0.01f; }

  std::string objective() const {
    if (lost) return "PERDU";
    if (won) return "NIVEAU TERMINE";
    if (scene.mode == Race) {
      int sec = int(std::ceil(timeLeft));
      return "CHRONO " + std::to_string(sec) + "S" + (hasGoal ? " ATTEINS LA SORTIE" : "");
    }
    if (scene.mode == Arena) {
      std::string t = "SLIMES " + std::to_string(slimesTotal - slimesLeft()) + "/" +
                      std::to_string(slimesTotal);
      if (slimesLeft() == 0 && hasGoal) t += " SORTIE OUVERTE";
      return t;
    }
    if (scene.mode == Smash) {
      std::string t = "CAISSES " + std::to_string(cratesTotal - cratesLeft()) + "/" +
                      std::to_string(cratesTotal);
      if (cratesLeft() == 0 && hasGoal) t += " SORTIE OUVERTE";
      return t;
    }
    if (hasGoal && coinsTotal > 0)
      return "PIECES " + std::to_string(coinsGot) + "/" + std::to_string(coinsTotal) + " PUIS SORTIE";
    if (hasGoal) return "ATTEINS LA SORTIE";
    if (coinsTotal > 0) return "COLLECTE " + std::to_string(coinsGot) + "/" + std::to_string(coinsTotal) + " PIECES";
    if (slimesTotal > 0)
      return "VAINCS " + std::to_string(slimesTotal - slimesLeft()) + "/" + std::to_string(slimesTotal) + " SLIMES";
    return "EXPLORE";
  }
};

struct SceneCheck {
  bool ok = false;
  std::string message;
};

inline SceneCheck validateScene(const Scene& s) {
  const Scene::Obj* spawn = nullptr;
  const Scene::Obj* goal = nullptr;
  for (const auto& o : s.objs) {
    if (o.type == Spawn && !spawn) spawn = &o;
    if (o.type == Goal && !goal) goal = &o;
  }
  if (!spawn) return {false, "MANQUE DEPART"};
  if (!goal) return {false, "MANQUE SORTIE"};
  if (!s.walkable(int(std::floor(spawn->x)), int(std::floor(spawn->y))))
    return {false, "DEPART BLOQUE"};
  if (!s.walkable(int(std::floor(goal->x)), int(std::floor(goal->y))))
    return {false, "SORTIE BLOQUEE"};
  if (spawn->x == goal->x && spawn->y == goal->y)
    return {false, "DEPART SUR SORTIE"};
  if (s.mode == Race && s.timeLimit < 10.f) return {false, "TEMPS TROP COURT"};
  if (s.mode == Arena && s.count(Slime) == 0) return {false, "AJOUTE UN SLIME"};
  if (s.mode == Smash && s.count(Crate) == 0) return {false, "AJOUTE UNE CAISSE"};
  return {true, "NIVEAU JOUABLE"};
}

// ------------------------------------------------------------- picking iso
inline bool pointInTri(float px, float py, const P25& a, const P25& b, const P25& c) {
  float d1 = (px - b.x) * (a.y - b.y) - (a.x - b.x) * (py - b.y);
  float d2 = (px - c.x) * (b.y - c.y) - (b.x - c.x) * (py - c.y);
  float d3 = (px - a.x) * (c.y - a.y) - (c.x - a.x) * (py - a.y);
  bool neg = d1 < 0 || d2 < 0 || d3 < 0;
  bool pos = d1 > 0 || d2 > 0 || d3 > 0;
  return !(neg && pos);
}

inline bool pointInQuad(float px, float py, const P25& a, const P25& b, const P25& c, const P25& d) {
  return pointInTri(px, py, a, b, c) || pointInTri(px, py, a, c, d);
}

// Strict : exclut les aretes, pour ne pas voler le clic d'une case voisine.
inline bool pointInTriStrict(float px, float py, const P25& a, const P25& b, const P25& c) {
  float d1 = (px - b.x) * (a.y - b.y) - (a.x - b.x) * (py - b.y);
  float d2 = (px - c.x) * (b.y - c.y) - (b.x - c.x) * (py - c.y);
  float d3 = (px - a.x) * (c.y - a.y) - (c.x - a.x) * (py - a.y);
  return (d1 > 0 && d2 > 0 && d3 > 0) || (d1 < 0 && d2 < 0 && d3 < 0);
}

inline bool pointInQuadStrict(float px, float py, const P25& a, const P25& b, const P25& c, const P25& d) {
  return pointInTriStrict(px, py, a, b, c) || pointInTriStrict(px, py, a, c, d);
}

inline bool pickCell(const Scene& s, const View25& v, float mx, float my, int& outC, int& outR) {
  bool found = false;
  float best = -1e30f;
  for (int r = 0; r < s.rows; ++r)
    for (int c = 0; c < s.cols; ++c) {
      int h = s.heightAt(c, r);
      P25 a = project(v, float(c), float(r), float(h));
      P25 b = project(v, float(c + 1), float(r), float(h));
      P25 cc = project(v, float(c + 1), float(r + 1), float(h));
      P25 d = project(v, float(c), float(r + 1), float(h));
      bool hit = pointInQuad(mx, my, a, b, cc, d);
      if (!hit && h > 0) {
        P25 a0 = project(v, float(c), float(r), 0);
        P25 b0 = project(v, float(c + 1), float(r), 0);
        P25 c0 = project(v, float(c + 1), float(r + 1), 0);
        P25 d0 = project(v, float(c), float(r + 1), 0);
        if ((faceVisible(v, 1, 0) && pointInQuadStrict(mx, my, b, cc, c0, b0)) ||
            (faceVisible(v, 0, 1) && pointInQuadStrict(mx, my, d, cc, c0, d0)) ||
            (faceVisible(v, -1, 0) && pointInQuadStrict(mx, my, a, d, d0, a0)) ||
            (faceVisible(v, 0, -1) && pointInQuadStrict(mx, my, a, b, b0, a0)))
          hit = true;
      }
      if (hit) {
        float dep = depthOf(v, float(c) + 0.5f, float(r) + 0.5f);
        if (!found || dep > best) { found = true; best = dep; outC = c; outR = r; }
      }
    }
  if (!found) outC = outR = -1;
  return found;
}

// ----------------------------------------------------------- rendu scenes
inline void drawEditorScene(Pyxora& g, const Scene& s, const View25& v, float time,
                            int hoverC = -1, int hoverR = -1) {
  struct Item { float depth; int kind, idx; };
  std::vector<Item> items;
  items.reserve(size_t(s.cols) * s.rows + s.objs.size());
  for (int r = 0; r < s.rows; ++r)
    for (int c = 0; c < s.cols; ++c)
      items.push_back({depthOf(v, float(c) + 0.5f, float(r) + 0.5f), 0, s.idx(c, r)});
  for (size_t i = 0; i < s.objs.size(); ++i)
    items.push_back({depthOf(v, s.objs[i].x, s.objs[i].y) + 0.01f, 1, int(i)});
  std::stable_sort(items.begin(), items.end(), [](const Item& a, const Item& b) {
    if (a.depth != b.depth) return a.depth < b.depth;
    return a.kind < b.kind;
  });
  for (const auto& it : items) {
    if (it.kind == 0) {
      int c = it.idx % s.cols, r = it.idx / s.cols;
      drawTile(g, s, c, r, v);
    } else {
      const auto& o = s.objs[size_t(it.idx)];
      float fh = s.floorAt(o.x, o.y);
      switch (o.type) {
        case Spawn: drawSpawnMarker(g, v, o.x, o.y, fh); break;
        case Coin: drawCoin(g, v, o.x, o.y, fh, time, float(it.idx) * 0.9f); break;
        case Slime: drawSlime(g, v, o.x, o.y, fh, time, float(it.idx) * 1.3f); break;
        case Crate: drawCrate(g, v, o.x, o.y, fh); break;
        case Goal: drawGoal(g, v, o.x, o.y, fh, time); break;
        case Heart: drawHeart(g, v, o.x, o.y, fh, time, float(it.idx) * 0.8f); break;
        case Spike: drawSpike(g, v, o.x, o.y, fh); break;
        default: break;
      }
    }
  }
  if (s.inside(hoverC, hoverR)) {
    int h = s.heightAt(hoverC, hoverR);
    P25 a = project(v, float(hoverC), float(hoverR), float(h));
    P25 b = project(v, float(hoverC + 1), float(hoverR), float(h));
    P25 c = project(v, float(hoverC + 1), float(hoverR + 1), float(h));
    P25 d = project(v, float(hoverC), float(hoverR + 1), float(h));
    Color fill = rgb(96, 148, 255, 46), line = rgb(140, 184, 255, 230);
    quad(g, a, b, c, d, fill);
    g.line(a.x, a.y, b.x, b.y, line);
    g.line(b.x, b.y, c.x, c.y, line);
    g.line(c.x, c.y, d.x, d.y, line);
    g.line(d.x, d.y, a.x, a.y, line);
  }
}

inline void drawGame25(Pyxora& g, const Game25& gm, const View25& v) {
  struct Item { float depth; int kind, idx; };
  const Scene& s = gm.scene;
  std::vector<Item> items;
  items.reserve(size_t(s.cols) * s.rows + gm.rts.size() + 1);
  for (int r = 0; r < s.rows; ++r)
    for (int c = 0; c < s.cols; ++c)
      items.push_back({depthOf(v, float(c) + 0.5f, float(r) + 0.5f), 0, s.idx(c, r)});
  for (size_t i = 0; i < gm.rts.size(); ++i) {
    const auto& rt = gm.rts[i];
    if (!rt.active) continue;
    if (rt.o.type == Spawn) continue;
    items.push_back({depthOf(v, rt.o.x, rt.o.y) + 0.01f, 1, int(i)});
  }
  items.push_back({depthOf(v, gm.px, gm.py) + 0.05f, 2, 0});
  std::stable_sort(items.begin(), items.end(), [](const Item& a, const Item& b) {
    if (a.depth != b.depth) return a.depth < b.depth;
    return a.kind < b.kind;
  });
  for (const auto& it : items) {
    if (it.kind == 0) {
      int c = it.idx % s.cols, r = it.idx / s.cols;
      drawTile(g, s, c, r, v);
    } else if (it.kind == 1) {
      const auto& rt = gm.rts[size_t(it.idx)];
      float fh = s.floorAt(rt.o.x, rt.o.y);
      switch (rt.o.type) {
        case Coin: drawCoin(g, v, rt.o.x, rt.o.y, fh, gm.time, rt.phase); break;
        case Slime: drawSlime(g, v, rt.o.x, rt.o.y, fh, gm.time, rt.phase); break;
        case Crate: drawCrate(g, v, rt.o.x, rt.o.y, fh); break;
        case Goal: drawGoal(g, v, rt.o.x, rt.o.y, fh, gm.time); break;
        case Heart: drawHeart(g, v, rt.o.x, rt.o.y, fh, gm.time, rt.phase); break;
        case Spike: drawSpike(g, v, rt.o.x, rt.o.y, fh); break;
        default: break;
      }
    } else {
      drawPlayerShape(g, v, gm.px, gm.py, gm.floorZ, gm.jumpZ, gm.faceScreenX(), gm.faceScreenY(),
                      gm.attackT, gm.dashT, gm.invuln);
    }
  }
}

}  // namespace g25
}  // namespace pyx
