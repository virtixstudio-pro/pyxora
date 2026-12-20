// Pyxora Studio : éditeur de sprites + éditeur de scène + mode jeu, fait avec Pyxora.
// Sprite n°1 = le joueur, les autres sprites = des murs solides. Projet sauvé dans project.pyx
#include <fstream>

#include "pyxora.hpp"

using namespace pyx;

namespace {

constexpr int GW = 16;  // un sprite = 16x16 pixels
constexpr int CELL = 32;  // une case de scène = sprite x2
constexpr int COLS = 20, ROWS = 14;  // taille de la scène en cases
constexpr float SX = 160, SY = 32;  // origine de la scène à l'écran
const char PAL[] = "rgbyopcnmwkx.";  // '.' = gomme
constexpr int NPAL = 13;
constexpr size_t MAXSPR = 12;

struct Asset {
  std::string row[GW];
  Asset() { for (auto& r : row) r.assign(GW, '.'); }
};
struct Obj { int s, cx, cy; };

Asset makeHero() {
  Asset a;
  for (int j = 2; j < 14; ++j)
    for (int i = 2; i < 14; ++i) a.row[j][i] = 'r';
  a.row[5][5] = a.row[5][10] = 'w';
  a.row[6][5] = a.row[6][10] = 'k';
  for (int i = 5; i < 11; ++i) a.row[10][i] = 'k';
  return a;
}

Asset makeWall() {
  Asset a;
  for (int j = 0; j < GW; ++j)
    for (int i = 0; i < GW; ++i)
      a.row[j][i] = (j % 8 == 7 || i % 8 == ((j / 8) % 2 ? 3 : 7)) ? 'k' : 'x';
  return a;
}

bool save(const std::vector<Asset>& A, const std::vector<Obj>& O, const char* f) {
  std::ofstream o(f);
  if (!o) return false;
  o << "S " << A.size() << "\n";
  for (auto& a : A)
    for (auto& r : a.row) o << r << "\n";
  o << "O " << O.size() << "\n";
  for (auto& b : O) o << b.s << " " << b.cx << " " << b.cy << "\n";
  return bool(o);
}

bool load(std::vector<Asset>& A, std::vector<Obj>& O, const char* f) {
  std::ifstream in(f);
  if (!in) return false;
  std::string tag;
  size_t n = 0, m = 0;
  if (!(in >> tag >> n) || tag != "S" || n == 0 || n > MAXSPR) return false;
  std::vector<Asset> a(n);
  for (auto& s : a)
    for (auto& r : s.row)
      if (!(in >> r) || r.size() != size_t(GW)) return false;
  if (!(in >> tag >> m) || tag != "O" || m > 100000) return false;
  std::vector<Obj> o(m);
  for (auto& b : o) {
    if (!(in >> b.s >> b.cx >> b.cy)) return false;
    if (b.s < 0 || b.s >= int(n)) return false;
  }
  A = a;
  O = o;
  return true;
}

void drawAsset(Pyxora& g, const Asset& a, float x, float y, int sc) {
  for (int j = 0; j < GW; ++j)
    for (int i = 0; i < GW; ++i) {
      Color c;
      if (artColor(a.row[j][i], c)) g.rect(x + i * sc, y + j * sc, float(sc), float(sc), c);
    }
}

bool button(Pyxora& g, float x, float y, float w, float h, const std::string& label,
            bool active = false) {
  Rect r{x, y, w, h};
  bool hover = r.contains(g.mouseX(), g.mouseY());
  g.rect(r, active ? rgb(70, 120, 220) : hover ? rgb(70, 74, 100) : rgb(48, 52, 76));
  g.text(x + (w - float(label.size()) * 12) / 2, y + (h - 14) / 2, label);
  return hover && g.click();
}

}  // namespace

int main() {
  Pyxora g("Pyxora Studio", 800, 480);
  std::vector<Asset> assets{makeHero(), makeWall()};
  std::vector<Obj> objs;
  load(assets, objs, "project.pyx");  // recharge le projet s'il existe

  int mode = 0;  // 0 = sprites, 1 = scène, 2 = jeu
  int color = 0, sel = 0, playerIdx = -1;
  bool eraser = false;
  float px = 0, py = 0, statusT = 0;
  std::string status;

  return g.run([&](Pyxora& g) {
    const float mx = g.mouseX(), my = g.mouseY();
    g.clear(rgb(24, 26, 40));

    auto eraseAt = [&](int cx, int cy) {
      objs.erase(std::remove_if(objs.begin(), objs.end(),
                                [&](const Obj& o) { return o.cx == cx && o.cy == cy; }),
                 objs.end());
    };
    auto spriteList = [&](float y0) {
      for (size_t i = 0; i < assets.size(); ++i) {
        float y = y0 + float(i) * 20;
        Rect r{8, y, 144, 20};
        bool hov = r.contains(mx, my);
        g.rect(r, int(i) == sel ? rgb(70, 120, 220) : hov ? rgb(50, 54, 80) : rgb(36, 39, 58));
        drawAsset(g, assets[i], 10, y + 2, 1);
        std::string lab = i == 0 ? "1 JOUEUR" : std::to_string(i + 1);
        g.text(32, y + 3, lab);
        if (hov && g.click()) sel = int(i);
      }
    };

    // ---------------------------------------------------------- barre du haut
    g.rect(0, 0, 800, 32, rgb(34, 37, 56));
    if (mode < 2) {
      if (button(g, 8, 4, 110, 24, "SPRITES", mode == 0)) mode = 0;
      if (button(g, 124, 4, 90, 24, "SCENE", mode == 1)) mode = 1;
      if (button(g, 220, 4, 90, 24, "JOUER")) {
        mode = 2;
        playerIdx = -1;
        for (size_t i = 0; i < objs.size(); ++i)
          if (objs[i].s == 0) {
            playerIdx = int(i);
            px = objs[i].cx * float(CELL);
            py = objs[i].cy * float(CELL);
            break;
          }
      }
      if (button(g, 560, 4, 110, 24, "SAUVER")) {
        status = save(assets, objs, "project.pyx") ? "SAUVE!" : "ERREUR";
        statusT = 2;
      }
      if (button(g, 676, 4, 116, 24, "CHARGER")) {
        if (load(assets, objs, "project.pyx")) { status = "CHARGE!"; sel = 0; }
        else status = "AUCUN FICHIER";
        statusT = 2;
      }
    } else {
      if (button(g, 8, 4, 110, 24, "STOP")) mode = 1;
    }
    if (statusT > 0) {
      statusT -= g.dt();
      g.text(330, 9, status, colors::yellow);
    }

    // ------------------------------------------------------ éditeur de sprites
    if (mode == 0) {
      g.rect(0, 32, 160, 448, rgb(30, 33, 50));
      for (int i = 0; i < NPAL; ++i) {
        float x = 12 + float(i % 4) * 32, y = 44 + float(i / 4) * 32;
        Rect r{x, y, 28, 28};
        Color c;
        bool has = artColor(PAL[i], c);
        g.rect(r, has ? c : rgb(60, 60, 74));
        if (!has) g.text(x + 9, y + 7, "X");
        if (i == color) {
          g.rect(x - 2, y - 2, 32, 2, colors::white);
          g.rect(x - 2, y + 28, 32, 2, colors::white);
          g.rect(x - 2, y - 2, 2, 32, colors::white);
          g.rect(x + 28, y - 2, 2, 32, colors::white);
        }
        if (r.contains(mx, my) && g.click()) color = i;
      }
      if (button(g, 8, 176, 144, 24, "NOUVEAU") && assets.size() < MAXSPR) {
        assets.push_back(Asset());
        sel = int(assets.size()) - 1;
      }
      spriteList(208);

      const float gx = 200, gy = 64;
      const int Z = 20;
      Asset& a = assets[sel];
      g.rect(gx, gy, float(GW * Z), float(GW * Z), rgb(14, 15, 24));
      for (int j = 0; j < GW; ++j)
        for (int i = 0; i < GW; ++i) {
          Color c;
          if (artColor(a.row[j][i], c)) g.rect(gx + i * Z, gy + j * Z, float(Z), float(Z), c);
        }
      for (int k = 0; k <= GW; ++k) {
        g.line(gx + k * Z, gy, gx + k * Z, gy + GW * Z, rgb(40, 44, 64));
        g.line(gx, gy + k * Z, gx + GW * Z, gy + k * Z, rgb(40, 44, 64));
      }
      Rect grid{gx, gy, float(GW * Z), float(GW * Z)};
      if (grid.contains(mx, my)) {
        int cx = int((mx - gx) / Z), cy = int((my - gy) / Z);
        g.rect(gx + cx * Z, gy + cy * Z, float(Z), float(Z), rgb(255, 255, 255, 70));
        if (g.mouseDown(0)) a.row[cy][cx] = PAL[color];
        else if (g.mouseDown(2)) a.row[cy][cx] = '.';
      }
      g.text(560, 44, "APERCU", colors::gray);
      drawAsset(g, a, 560, 64, 8);
      drawAsset(g, a, 560, 210, 4);
      drawAsset(g, a, 640, 210, 2);
      g.text(200, 400, "CLIC: DESSINER  DROIT: EFFACER", colors::gray);
      g.text(200, 430, "SPRITE 1 = LE JOUEUR", colors::gray);
    }

    // -------------------------------------------------------- éditeur de scène
    if (mode == 1) {
      g.rect(0, 32, 160, 448, rgb(30, 33, 50));
      spriteList(44);
      if (button(g, 8, 290, 144, 24, "GOMME", eraser)) eraser = !eraser;
      g.text(10, 324, "CLIC: POSER", colors::gray, 1);
      g.text(10, 336, "CLIC DROIT OU GOMME: EFFACER", colors::gray, 1);
      g.text(10, 352, "SPRITE 1 = JOUEUR", colors::gray, 1);
      g.text(10, 364, "LES AUTRES = MURS", colors::gray, 1);
    }

    // ------------------------------------------------------- scène (modes 1, 2)
    if (mode >= 1) {
      g.rect(SX, SY, float(COLS * CELL), float(ROWS * CELL), rgb(16, 18, 30));
      for (int i = 0; i <= COLS; ++i)
        g.line(SX + i * CELL, SY, SX + i * CELL, SY + ROWS * CELL, rgb(28, 31, 48));
      for (int j = 0; j <= ROWS; ++j)
        g.line(SX, SY + j * CELL, SX + COLS * CELL, SY + j * CELL, rgb(28, 31, 48));
      for (size_t i = 0; i < objs.size(); ++i) {
        if (mode == 2 && int(i) == playerIdx) continue;
        drawAsset(g, assets[objs[i].s], SX + objs[i].cx * CELL, SY + objs[i].cy * CELL, 2);
      }
    }

    if (mode == 1) {
      Rect stage{SX, SY, float(COLS * CELL), float(ROWS * CELL)};
      if (stage.contains(mx, my)) {
        int cx = int((mx - SX) / CELL), cy = int((my - SY) / CELL);
        g.rect(SX + cx * CELL, SY + cy * CELL, float(CELL), float(CELL), rgb(255, 255, 255, 60));
        if (g.mouseDown(2) || (eraser && g.mouseDown(0))) {
          eraseAt(cx, cy);
        } else if (g.mouseDown(0)) {
          bool same = false;
          for (auto& o : objs)
            if (o.cx == cx && o.cy == cy && o.s == sel) same = true;
          if (!same) {
            eraseAt(cx, cy);
            objs.push_back({sel, cx, cy});
          }
        }
      }
    }

    // ------------------------------------------------------------------- jeu
    if (mode == 2) {
      if (playerIdx < 0) {
        g.text(SX + 70, SY + 200, "PLACEZ LE SPRITE 1 (JOUEUR) DANS LA SCENE", colors::yellow);
      } else {
        float sp = 150 * g.dt(), dx = 0, dy = 0;
        if (g.key(Key::Left) || g.key(Key::A)) dx -= sp;
        if (g.key(Key::Right) || g.key(Key::D)) dx += sp;
        if (g.key(Key::Up) || g.key(Key::W)) dy -= sp;
        if (g.key(Key::Down) || g.key(Key::S)) dy += sp;
        auto blocked = [&](float x, float y) {
          if (x < 0 || y < 0 || x > COLS * CELL - CELL || y > ROWS * CELL - CELL) return true;
          Rect me{x + 2, y + 2, 28, 28};
          for (auto& o : objs)
            if (o.s != 0 && me.hits({o.cx * float(CELL), o.cy * float(CELL), float(CELL), float(CELL)}))
              return true;
          return false;
        };
        if (!blocked(px + dx, py)) px += dx;
        if (!blocked(px, py + dy)) py += dy;
        drawAsset(g, assets[0], SX + px, SY + py, 2);
      }
    }
  });
}
