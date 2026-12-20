// Copyright (c) 2026 VIRTIX STUDIO. Tous droits réservés.
// Exemple 2 : jeu de tir (entiers, particules, son, sauvegarde du meilleur score).
#include "pyxora.hpp"
using namespace pyx;

int main() {
  Pyxora g("Pyxora - Tir", 480, 360);
  Sound sShoot = g.loadSound("shoot.wav"), sHit = makeTone(190, 0.14f, 0.35f);
  Sound sBonus = g.loadSound("coin.wav");

  Entity player;
  std::vector<Entity> bullets, enemies;
  Particles fx;
  float spawn = 0, cooldown = 0;
  int score = 0, lives = 3, best = g.loadInt("best", 0);
  bool over = false;

  auto reset = [&]() {
    player = g.entity("ship.png", 224, 304);
    player.scale = 2;
    player.animate(16, 16, 4, 10);
    bullets.clear(); enemies.clear(); fx.clear();
    spawn = 0.6f; cooldown = 0; score = 0; lives = 3; over = false;
  };

  g.scene("menu", [&](Pyxora& g) {
    g.touchControls(false);
    g.clear(colors::night);
    g.text(170, 110, "TIR SPATIAL", colors::white, 3);
    g.text(150, 180, "MEILLEUR SCORE: " + std::to_string(best), colors::gray);
    g.text(140, 230, "ESPACE / A : JOUER", colors::gray);
    if (g.actionPressed(0) || g.click()) { reset(); g.go("jeu"); }
  });

  g.scene("jeu", [&](Pyxora& g) {
    g.touchControls(true);
    float dt = g.dt();
    if (!over) {
      player.x = std::clamp(player.x + g.axisX() * 240 * dt, 0.f, g.width() - player.w);
      cooldown -= dt;
      if (g.action(0) && cooldown <= 0) {
        Entity b = g.entity("bullet.png", player.x + 8, player.y - 10);
        b.scale = 2; b.w = 16; b.h = 16; b.vy = -360;
        bullets.push_back(b);
        cooldown = 0.18f;
        g.play(sShoot, 0.7f);
      }
      spawn -= dt;
      if (spawn <= 0) {
        Entity e = g.entity("enemy.png", g.random(8, g.width() - 40), -32);
        e.scale = 2;
        e.animate(16, 16, 4, 8);
        e.vy = 55 + score * 3;
        enemies.push_back(e);
        spawn = std::max(0.32f, 0.9f - score * 0.02f);
      }
      for (auto& b : bullets) b.y += b.vy * dt;
      bullets.erase(std::remove_if(bullets.begin(), bullets.end(),
                                   [&](const Entity& b) { return b.y < -16; }), bullets.end());
      for (auto& e : enemies) e.y += e.vy * dt;
      for (auto& b : bullets) {
        for (auto& e : enemies) {
          if (b.active && e.active && b.hits(e)) {
            b.active = false; e.active = false; ++score;
            fx.burst(e.x + 16, e.y + 16, 16, colors::orange);
            g.play(sHit, 0.6f);
            if (score % 5 == 0) g.play(sBonus);
          }
        }
      }
      for (auto& e : enemies) {
        if (e.active && (e.hits(player) || e.y > g.height())) {
          e.active = false; --lives;
          fx.burst(e.x + 16, e.y + 16, 10, colors::red);
          if (lives <= 0) {
            over = true;
            if (score > best) { best = score; g.saveInt("best", best); }
          }
        }
      }
      enemies.erase(std::remove_if(enemies.begin(), enemies.end(),
                                   [](const Entity& e) { return !e.active; }), enemies.end());
    }
    bullets.erase(std::remove_if(bullets.begin(), bullets.end(), [](const Entity& b) { return !b.active; }),
                  bullets.end());

    g.clear(colors::night);
    for (int i = 0; i < 24; ++i)
      g.rect(float((i * 97) % 480), float((i * 53 + int(g.time() * 40)) % 360), 2, 2, rgb(70, 78, 112));
    for (auto& b : bullets) g.draw(b);
    for (auto& e : enemies) g.draw(e);
    if (!over || lives > 0) g.draw(player);
    fx.update(dt);
    g.draw(fx);
    g.text(12, 10, "SCORE: " + std::to_string(score), colors::white);
    g.text(12, 32, "VIES: " + std::to_string(std::max(0, lives)), colors::gray);
    if (over) {
      g.text(160, 130, "PARTIE TERMINEE", colors::white, 2);
      g.text(175, 175, "SCORE: " + std::to_string(score), colors::yellow);
      if (g.actionPressed(0) || g.click()) g.go("menu");
    }
  });

  reset();
  return g.run();
}
