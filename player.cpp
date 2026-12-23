// Copyright (c) 2026 VIRTIX STUDIO. Tous droits réservés.
// Lecteur autonome utilise par l'export APK : lit game.pyx dans les assets.
#include <algorithm>
#include <cmath>
#include <string>
#include <vector>

#include "pyxora_export.hpp"
#include "pyxora_ui.hpp"

using namespace pyx;

namespace {

constexpr int W = 960, H = 540;
constexpr int CELL = 32;
constexpr int COLS = 16, ROWS = 11;
constexpr float PLAYX = 224, PLAYY = 94;

void drawAsset(Pyxora& g, const pyx::exp::Asset& a, float x, float y, int sc) {
  for (int j = 0; j < pyx::exp::GW; ++j)
    for (int i = 0; i < pyx::exp::GW; ++i) {
      Color c;
      if (artColor(a.row[j][i], c)) g.rect(x + i * sc, y + j * sc, float(sc), float(sc), c);
    }
}

}  // namespace

int main() {
  Pyxora g("Pyxora", W, H);
  std::string text = g.readText("game.pyx");
  pyx::exp::Project proj;
  bool valid = !text.empty() && pyx::exp::parseProject(text, proj);
  int player = valid ? proj.player : -1;
  float speed = 150;
  if (valid) speed = float(std::clamp(proj.objs[size_t(player)].speed, 60, 320));
  float px = valid ? float(proj.objs[size_t(player)].cx * CELL) : 0;
  float py = valid ? float(proj.objs[size_t(player)].cy * CELL) : 0;
  int score = 0, total = valid ? proj.total : 0;
  bool won = false;
  std::vector<char> picked(proj.objs.size(), 0);

  return g.run([&](Pyxora& g) {
    g.clear(rgb(10, 11, 16));
    focusFrame(g);
    const float dt = g.dt();
    if (!valid) {
      g.rect(260, 220, 440, 100, rgb(30, 33, 46));
      g.text(300, 240, "PROJET INVALIDE", colors::white, 3);
      g.text(300, 282, "GAME.PYX ABSENT OU SANS JOUEUR", rgb(140, 147, 168), 2);
      g.touchControls(false);
      return;
    }
    if (player >= 0 && player < int(proj.objs.size())) {
      if (!won) {
        float dx = g.axisX() * speed * dt;
        float dy = g.axisY() * speed * dt;
        auto blocked = [&](float x, float y) {
          if (x < 0 || y < 0 || x > COLS * CELL - CELL || y > ROWS * CELL - CELL) return true;
          Rect me{x + 4, y + 4, float(CELL - 8), float(CELL - 8)};
          for (int i = 0; i < int(proj.objs.size()); ++i) {
            if (i == player || !proj.objs[size_t(i)].solid) continue;
            Rect r{float(proj.objs[size_t(i)].cx * CELL), float(proj.objs[size_t(i)].cy * CELL),
                   float(CELL), float(CELL)};
            if (me.hits(r)) return true;
          }
          return false;
        };
        if (!blocked(px + dx, py)) px += dx;
        if (!blocked(px, py + dy)) py += dy;

        Rect me{px + 4, py + 4, float(CELL - 8), float(CELL - 8)};
        for (int i = 0; i < int(proj.objs.size()); ++i) {
          if (i == player || picked[size_t(i)] || proj.objs[size_t(i)].solid) continue;
          Rect r{float(proj.objs[size_t(i)].cx * CELL), float(proj.objs[size_t(i)].cy * CELL),
                 float(CELL), float(CELL)};
          if (me.hits(r)) {
            picked[size_t(i)] = 1;
            ++score;
            if (total > 0 && score >= total) won = true;
          }
        }
      }
    }

    if (total > 0) {
      std::string scoreText = "OBJETS " + std::to_string(score) + "/" + std::to_string(total);
      float tw = float(scoreText.size()) * 12.f;
      g.text((W - tw) / 2, 486, scoreText, rgb(236, 239, 246), 2);
    }

    g.rect(PLAYX - 4, PLAYY - 4, float(COLS * CELL) + 8, float(ROWS * CELL) + 8, rgb(28, 31, 44));
    g.rect(PLAYX, PLAYY, float(COLS * CELL), float(ROWS * CELL), rgb(16, 18, 30));
    for (int i = 0; i <= COLS; ++i)
      g.line(PLAYX + i * CELL, PLAYY, PLAYX + i * CELL, PLAYY + ROWS * CELL, rgb(28, 31, 48));
    for (int j = 0; j <= ROWS; ++j)
      g.line(PLAYX, PLAYY + j * CELL, PLAYX + COLS * CELL, PLAYY + j * CELL, rgb(28, 31, 48));
    if (valid) {
      for (int i = 0; i < int(proj.objs.size()); ++i) {
        if (i == player) continue;
        if (!proj.objs[size_t(i)].solid && picked[size_t(i)]) continue;
        drawAsset(g, proj.assets[size_t(proj.objs[size_t(i)].s)],
                  PLAYX + proj.objs[size_t(i)].cx * CELL, PLAYY + proj.objs[size_t(i)].cy * CELL, 2);
      }
      if (player >= 0 && player < int(proj.objs.size()))
        drawAsset(g, proj.assets[size_t(proj.objs[size_t(player)].s)], PLAYX + px, PLAYY + py, 2);
      if (won) {
        g.rect(PLAYX + 176, PLAYY + 126, 160, 84, rgb(10, 11, 16, 225));
        g.text(PLAYX + 211, PLAYY + 140, "GAGNE", colors::yellow, 3);
        g.text(PLAYX + 204, PLAYY + 180, "TOUTES LES PIECES", rgb(236, 239, 246), 1);
      }
    }
    g.touchControls(true);
    if (g.volumeCursor() && focus().shown) fleche(g, 16, 18);
  });
}
