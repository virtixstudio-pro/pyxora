// Copyright (c) 2026 VIRTIX STUDIO. Tous droits réservés.
// Exemple 4 : donjon top-down sur deux niveaux (caméra, pathfinding, vies, pause, sauvegarde).
#include <algorithm>
#include <cmath>
#include <string>
#include <utility>
#include <vector>

#include "pyxora.hpp"
using namespace pyx;

namespace {

constexpr int VIEW_W = 640, VIEW_H = 360, CELL = 32, HIT = 24;

const std::vector<std::string> MAP1 = {
    "3333333333333333333333333333333333333333",
    "3......................................3",
    "3..2......3........2.......3...........3",
    "3..2......3........2.......3.....2.....3",
    "3.........3................3.....2.....3",
    "3....333333....33333.......3...........3",
    "3..........................3...........3",
    "3............2.............33333.......3",
    "3............2...................3.....3",
    "3....................................2.3",
    "3..3333.......3333...........3.......2.3",
    "3...................3........3.........3",
    "3...................3........3....333..3",
    "3....2..............3........3.........3",
    "3....2..............3..................3",
    "3...................333333.............3",
    "3...........2.............3............3",
    "3...........2.............3....2.......3",
    "3.........................3....2.......3",
    "3......................................3",
    "3......................................3",
    "3333333333333333333333333333333333333333",
};

const std::vector<std::string> MAP2 = {
    "3333333333333333333333333333333333333333",
    "3......................................3",
    "3.22222...3.......2222222..............3",
    "3.........3.......2.....2..............3",
    "3.........3.......2.....2....3333333...3",
    "3....333333.......2.....2..........3...3",
    "3.................2.....2..........3...3",
    "3..................................3...3",
    "3..3333333333.....2222222..........3...3",
    "3.........3............................3",
    "3.........3....222222222...........2...3",
    "3.........3....2.......2...........2...3",
    "3..............2.......2...............3",
    "3..............2.......2....333333.....3",
    "3..............2.......2...............3",
    "3..............222...222...............3",
    "3..........................3...........3",
    "3....3333......222222......3.....22....3",
    "3..............2....2......3...........3",
    "3..............2....2..................3",
    "3......................................3",
    "3333333333333333333333333333333333333333",
};

struct LevelDef {
  int sx, sy, ex, ey;
  std::vector<std::pair<int, int>> gems, foes;
};

const LevelDef LEVELS[2] = {
    {2, 2, 37, 19, {{5, 4}, {18, 8}, {30, 6}, {15, 18}, {33, 18}}, {{12, 8}, {28, 16}, {34, 4}}},
    {2, 5, 37, 19, {{30, 1}, {18, 7}, {8, 15}, {30, 10}, {36, 12}}, {{24, 7}, {8, 20}, {30, 18}, {25, 14}}},
};

}  // namespace

int main() {
  Pyxora g("Pyxora - Donjon", VIEW_W, VIEW_H);
  Sound sGem = g.loadSound("coin.wav"), sWin = g.loadSound("win.wav");
  Sound sHurt = makeTone(140, 0.18f, 0.4f);
  Tilemap maps[2] = {
      g.tilemap("tiles.png", CELL, MAP1, ".123", 16),
      g.tilemap("tiles.png", CELL, MAP2, ".123", 16),
  };

  Entity hero;
  std::vector<Entity> gems, foes;
  std::vector<Vec2> foeTargets;
  Particles fx;
  Timer hurt, repath;
  int level = 0, lives = 3, collected = 0, totalGems = 0, best = g.loadInt("adv_best", 0);
  float elapsed = 0;
  bool paused = false;

  auto colOf = [](float pos) { return int((pos + HIT * 0.5f) / CELL); };
  auto drawSprite = [](Pyxora& g, Entity& e, float dt) {
    e.updateAnim(dt);
    g.draw(e.sheet, e.frame, e.x - 4, e.y - 4, 2);
  };

  auto loadLevel = [&](int idx) {
    level = idx;
    const LevelDef& L = LEVELS[idx];
    hero = g.entity("hero.png", 0, 0);
    hero.scale = 2;
    hero.animate(16, 16, 4, 9);
    hero.w = hero.h = float(HIT);
    hero.x = float(L.sx * CELL + 4);
    hero.y = float(L.sy * CELL + 4);
    gems.clear();
    for (auto p : L.gems) {
      Entity e = g.entity("gem.png", float(p.first * CELL + 4), float(p.second * CELL + 4));
      e.scale = 2;
      e.animate(16, 16, 4, 7);
      e.w = e.h = float(HIT);
      gems.push_back(e);
    }
    totalGems = int(gems.size());
    collected = 0;
    foes.clear();
    for (auto p : L.foes) {
      Entity e = g.entity("enemy.png", float(p.first * CELL + 4), float(p.second * CELL + 4));
      e.scale = 2;
      e.animate(16, 16, 4, 8);
      e.w = e.h = float(HIT);
      foes.push_back(e);
    }
    foeTargets.resize(foes.size());
    for (size_t i = 0; i < foes.size(); ++i) foeTargets[i] = {foes[i].x, foes[i].y};
    fx.clear();
    hurt.stop();
    repath.start(0.25f, true);
    g.cam = Camera{};
    g.cam.follow(hero.x + HIT * 0.5f, hero.y + HIT * 0.5f, g.width(), g.height(), 1.f);
  };

  auto resetRun = [&]() {
    lives = 3;
    elapsed = 0;
    paused = false;
    loadLevel(0);
  };

  g.scene("menu", [&](Pyxora& g) {
    g.touchControls(false);
    g.clear(rgb(18, 20, 30));
    g.textCentered(320, 96, "DONJON", colors::white, 4);
    g.textCentered(320, 152, "COLLECTEZ LES GEMMES ET GAGNEZ LA PORTE", colors::gray, 1);
    g.textCentered(320, 180, "ZONE ROUGE = ENNEMIS QUI VOUS POURSUIVENT", colors::gray, 1);
    g.textCentered(320, 208, "FLECHES / CROIX POUR BOUGER", colors::gray, 2);
    g.textCentered(320, 246, "MEILLEUR TEMPS: " + (best > 0 ? std::to_string(best) + " S" : std::string("--")),
                   colors::yellow, 2);
    g.textCentered(320, 300, "A / ESPACE : COMMENCER", colors::white, 2);
    if (g.actionPressed(0) || g.click()) { resetRun(); g.go("jeu"); }
  });

  g.scene("jeu", [&](Pyxora& g) {
    const float dt = g.dt();
    Rect pauseRect{float(VIEW_W - 52), 10, 40, 32};
    if (g.pressed(Key::P) || (g.click() && pauseRect.contains(g.mouseX(), g.mouseY()))) paused = !paused;
    if (paused && g.pressed(Key::R)) { resetRun(); g.go("jeu"); return; }
    if (paused) {
      g.clear(rgb(18, 20, 30));
      g.draw(maps[level]);
      g.rect(0, 0, VIEW_W, VIEW_H, rgb(10, 11, 16, 205));
      g.textCentered(320, 128, "PAUSE", colors::white, 4);
      g.textCentered(320, 190, "P / II : REPRENDRE", colors::white, 2);
      g.textCentered(320, 224, "R : RECOMMENCER", colors::gray, 2);
      g.touchControls(false);
      return;
    }
    elapsed += dt;
    if (hurt.active()) hurt.update(dt);
    g.touchControls(true);

    float ax = g.axisX(), ay = g.axisY();
    if (ax != 0 || ay != 0) {
      float n = std::sqrt(ax * ax + ay * ay);
      ax /= n; ay /= n;
    }
    hero.vx = ax * 165;
    hero.vy = ay * 165;
    maps[level].move(hero, dt);

    if (repath.update(dt)) {
      int pc = colOf(hero.x), pr = colOf(hero.y);
      for (size_t i = 0; i < foes.size(); ++i) {
        int fc = colOf(foes[i].x), fr = colOf(foes[i].y);
        auto path = maps[level].findPath(fc, fr, pc, pr);
        if (path.size() >= 2) {
          auto next = path[1];
          foeTargets[i] = {float(next.first * CELL + 4), float(next.second * CELL + 4)};
        } else if (!path.empty()) {
          foeTargets[i] = {hero.x, hero.y};
        }
      }
    }
    for (size_t i = 0; i < foes.size(); ++i) {
      Entity& f = foes[i];
      float dx = foeTargets[i].x - f.x, dy = foeTargets[i].y - f.y;
      float d = std::sqrt(dx * dx + dy * dy);
      if (d > 1.f) {
        float s = std::min(85.f * dt, d);
        f.x += dx / d * s;
        f.y += dy / d * s;
      }
    }

    Rect me{hero.x, hero.y, float(HIT), float(HIT)};
    for (auto& e : gems) {
      if (!e.active) continue;
      if (me.hits(e.rect())) {
        e.active = false;
        ++collected;
        fx.burst(e.x + HIT * 0.5f, e.y + HIT * 0.5f, 14, colors::yellow, 140, 0.45f, 3, 120);
        g.play(sGem, 0.6f);
      }
    }
    if (!hurt.active()) {
      for (auto& f : foes) {
        if (me.hits(f.rect())) {
          --lives;
          hurt.start(0.9f);
          g.cam.shake(8, 0.35f);
          fx.burst(hero.x + HIT * 0.5f, hero.y + HIT * 0.5f, 16, colors::red, 130, 0.4f, 3, 100);
          g.play(sHurt, 0.7f);
          if (lives <= 0) { g.go("perdu"); return; }
          break;
        }
      }
    }

    const LevelDef& L = LEVELS[level];
    Rect exitRect{float(L.ex * CELL + 4), float(L.ey * CELL + 4), float(HIT), float(HIT)};
    if (me.hits(exitRect) && collected >= totalGems) {
      if (level + 1 < 2) {
        loadLevel(level + 1);
        g.play(sGem, 0.8f);
        return;
      }
      int sec = int(elapsed + 0.5f);
      if (best <= 0 || sec < best) { best = sec; g.saveInt("adv_best", best); }
      g.play(sWin, 0.8f);
      g.go("gagne");
      return;
    }

    g.cam.follow(hero.x + HIT * 0.5f, hero.y + HIT * 0.5f, g.width(), g.height(), 0.12f);
    g.cam.clamp(0, 0, maps[level].pixelW() - g.width(), maps[level].pixelH() - g.height());

    g.clear(rgb(18, 20, 30));
    float vx = g.cam.viewX(), vy = g.cam.viewY();
    g.draw(maps[level]);
    float ex = L.ex * float(CELL) - vx, ey = L.ey * float(CELL) - vy;
    bool open = collected >= totalGems;
    Color portal = open ? rgb(96, 148, 255) : rgb(88, 58, 70);
    g.rect(ex + 6, ey + 2, 20, 28, portal);
    g.rect(ex + 10, ey + 6, 12, 20, open ? rgb(220, 236, 255) : rgb(44, 34, 42));
    for (auto& e : gems)
      if (e.active) drawSprite(g, e, dt);
    for (auto& f : foes) drawSprite(g, f, dt);
    if (!hurt.active() || int(elapsed * 12.f) % 2 == 0) drawSprite(g, hero, dt);
    fx.update(dt);
    g.draw(fx);

    g.rect(0, 0, VIEW_W, 40, rgb(10, 11, 16, 190));
    g.text(14, 12, "VIE " + std::to_string(std::max(0, lives)), rgb(235, 64, 52), 2);
    g.text(110, 12, "GEMMES " + std::to_string(collected) + "/" + std::to_string(totalGems),
           colors::yellow, 2);
    g.text(270, 12, "NIVEAU " + std::to_string(level + 1) + "/2", colors::white, 2);
    g.text(442, 12, "TEMPS " + std::to_string(int(elapsed)), colors::gray, 2);
    g.rect(pauseRect.x, pauseRect.y, pauseRect.w, pauseRect.h, rgb(30, 33, 46));
    g.text(pauseRect.x + 13, pauseRect.y + 9, "II", colors::white, 2);
    if (!open)
      g.textCentered(320, VIEW_H - 24, "PORTE FERMEE : TOUTES LES GEMMES", colors::gray, 1);
  });

  g.scene("perdu", [&](Pyxora& g) {
    g.touchControls(false);
    g.clear(rgb(18, 20, 30));
    g.textCentered(320, 128, "PARTIE TERMINEE", colors::white, 3);
    g.textCentered(320, 190, "NIVEAU " + std::to_string(level + 1) + " - GEMMES " +
                               std::to_string(collected) + "/" + std::to_string(totalGems),
                   colors::gray, 2);
    g.textCentered(320, 250, "A / CLIC : REESSAYER", colors::white, 2);
    if (g.actionPressed(0) || g.click()) { resetRun(); g.go("jeu"); }
  });

  g.scene("gagne", [&](Pyxora& g) {
    g.touchControls(false);
    g.clear(rgb(18, 20, 30));
    g.textCentered(320, 116, "DONJON TERMINE", colors::yellow, 3);
    g.textCentered(320, 180, "TEMPS " + std::to_string(int(elapsed + 0.5f)) + " S", colors::white, 2);
    g.textCentered(320, 214, "MEILLEUR TEMPS " + std::to_string(best) + " S", colors::gray, 2);
    g.textCentered(320, 274, "A / CLIC : MENU", colors::white, 2);
    if (g.actionPressed(0) || g.click()) g.go("menu");
  });

  resetRun();
  return g.run();
}
