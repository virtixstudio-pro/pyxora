// Copyright (c) 2026 VIRTIX STUDIO. Tous droits réservés.
// Exemple 1 : jeu de plateforme (tilemap, animations, collisions, camera, particules, son).
#include "pyxora.hpp"
using namespace pyx;

int main() {
  Pyxora g("Pyxora - Plateforme", 640, 360);
  Sound sJump = g.loadSound("jump.wav"), sCoin = g.loadSound("coin.wav");

  std::vector<std::string> rows(12, std::string(40, '.'));
  for (int c = 0; c < 40; ++c) rows[8][c] = rows[9][c] = rows[10][c] = rows[11][c] = '1';
  for (int c = 10; c <= 13; ++c) rows[7][c] = '2';
  for (int c = 17; c <= 20; ++c) rows[5][c] = '2';
  for (int c = 24; c <= 27; ++c) rows[4][c] = '2';
  for (int c = 31; c <= 34; ++c) rows[5][c] = '2';
  Tilemap map = g.tilemap("tiles.png", 32, rows, ".12", 16);

  Entity hero;
  std::vector<Entity> coins;
  Particles fx;
  int score = 0;
  bool won = false;

  auto reset = [&]() {
    hero = g.entity("hero.png", 64, 224);
    hero.scale = 2;
    hero.animate(16, 16, 4, 10);
    hero.vy = 0;
    coins.clear();
    for (Vec2 p : std::initializer_list<Vec2>{{352, 192}, {592, 128}, {800, 96}, {1040, 128}}) {
      Entity c = g.entity("coin.png", p.x, p.y);
      c.scale = 2;
      c.animate(16, 16, 4, 8);
      coins.push_back(c);
    }
    fx.clear();
    score = 0;
    won = false;
    g.cam = Camera{};
  };

  g.scene("menu", [&](Pyxora& g) {
    g.touchControls(false);
    g.clear(rgb(16, 20, 34));
    g.text(230, 110, "PLATEFORME", colors::white, 3);
    g.text(212, 180, "ESPACE / A : JOUER", colors::gray, 2);
    g.text(230, 220, "FLECHES OU CROIX", colors::gray, 2);
    if (g.actionPressed(0) || g.click()) { reset(); g.go("jeu"); }
  });

  g.scene("jeu", [&](Pyxora& g) {
    g.touchControls(true);
    float dt = g.dt();
    if (!won && g.actionPressed(0) && hero.grounded) {
      hero.vy = -520;
      g.play(sJump);
    }
    hero.vx = g.axisX() * 220;
    hero.vy += 1200 * dt;
    map.move(hero, dt);
    for (auto& c : coins) {
      if (c.active && hero.hits(c)) {
        c.active = false;
        ++score;
        fx.burst(c.x + 16, c.y + 16, 14, colors::yellow);
        g.play(sCoin);
      }
    }
    won = score == int(coins.size());
    g.cam.follow(hero.x + 16, hero.y + 16, g.width(), g.height(), 0.12f);
    g.cam.clamp(0, 0, map.pixelW() - g.width(), map.pixelH() - g.height());

    g.clear(rgb(44, 74, 120));
    g.draw(map);
    for (auto& c : coins) g.draw(c);
    g.draw(hero);
    fx.update(dt);
    g.draw(fx);
    g.text(16, 12, "PIECES: " + std::to_string(score) + "/4", colors::white);
    if (won) {
      g.text(275, 150, "GAGNE", colors::yellow, 3);
      if (g.actionPressed(0) || g.click()) g.go("menu");
    }
  });

  reset();
  return g.run();
}
