// Copyright (c) 2026 VIRTIX STUDIO. Tous droits réservés.
// Exemple 5 : casse-briques (deux niveaux, balles, vies, particules, meilleur score).
#include <algorithm>
#include <array>
#include <cmath>
#include <string>
#include <vector>

#include "pyxora.hpp"
using namespace pyx;

namespace {

constexpr int W = 480, H = 360;
constexpr int COLS = 10, ROWS = 5;
constexpr float BW = 42, BH = 18, BX = 20, BY = 48, BGAP = 2;

}  // namespace

int main() {
  Pyxora g("Pyxora - Casse-briques", W, H);
  Sound sHit = makeTone(320, 0.05f, 0.28f), sWall = makeTone(210, 0.04f, 0.2f);
  Sound sWin = g.loadSound("win.wav"), sLose = makeTone(120, 0.3f, 0.35f);

  const Color brickColors[ROWS] = {colors::red, colors::orange, colors::yellow, colors::green,
                                   colors::cyan};
  std::array<int, COLS * ROWS> bricks{};
  Particles fx;
  Entity paddle;
  Entity ball;
  int level = 0, score = 0, lives = 3, best = g.loadInt("breakout_best", 0);
  bool stuck = true, over = false;
  float speed = 230;

  auto loadLevel = [&](int lv) {
    level = lv;
    bricks.fill(-1);
    for (int r = 0; r < ROWS; ++r)
      for (int c = 0; c < COLS; ++c) {
        bool present = lv == 0 ? true : ((r + c) % 2 == 0 || (r == 2 && c % 3 != 1));
        if (present) bricks[size_t(r * COLS + c)] = r;
      }
    stuck = true;
    speed = lv == 0 ? 230 : 260;
    ball.x = paddle.x + paddle.w * 0.5f - 5;
    ball.y = paddle.y - 11;
    ball.vx = ball.vy = 0;
  };

  auto resetBall = [&]() {
    stuck = true;
    ball.x = paddle.x + paddle.w * 0.5f - 5;
    ball.y = paddle.y - 11;
    ball.vx = ball.vy = 0;
  };

  auto resetRun = [&]() {
    score = 0;
    lives = 3;
    over = false;
    fx.clear();
    paddle = Entity{};
    paddle.x = (W - 76) * 0.5f;
    paddle.y = H - 30;
    paddle.w = 76;
    paddle.h = 12;
    ball = Entity{};
    ball.w = ball.h = 10;
    loadLevel(0);
  };

  auto saveBest = [&]() {
    if (score > best) { best = score; g.saveInt("breakout_best", best); }
  };

  auto brickRect = [](int index) {
    int r = index / COLS, c = index % COLS;
    return Rect{BX + c * (BW + BGAP), BY + r * (BH + BGAP), BW, BH};
  };

  g.scene("menu", [&](Pyxora& g) {
    g.touchControls(false);
    g.clear(colors::night);
    g.textCentered(W * 0.5f, 86, "CASSE-BRIQUES", colors::white, 3);
    g.textCentered(W * 0.5f, 138, "MEILLEUR SCORE: " + std::to_string(best), colors::yellow, 2);
    g.textCentered(W * 0.5f, 188, "FLECHES / CROIX : BOUGER", colors::gray, 2);
    g.textCentered(W * 0.5f, 218, "A / ESPACE / CLIC : LANCER", colors::gray, 2);
    g.textCentered(W * 0.5f, 278, "A / CLIC : JOUER", colors::white, 2);
    if (g.actionPressed(0) || g.click()) { resetRun(); g.go("jeu"); }
  });

  g.scene("jeu", [&](Pyxora& g) {
    const float dt = g.dt();
    g.touchControls(true);
    if (!over) {
      paddle.x = std::clamp(paddle.x + g.axisX() * 390 * dt, 6.f, float(W - 6) - paddle.w);
      if (stuck) {
        ball.x = paddle.x + paddle.w * 0.5f - 5;
        ball.y = paddle.y - 11;
        if (g.actionPressed(0) || g.click()) {
          stuck = false;
          float a = g.random(-0.55f, 0.55f);
          ball.vx = std::sin(a) * speed;
          ball.vy = -std::cos(a) * speed;
          g.play(sWall, 0.6f);
        }
      } else {
        float ox = ball.x, oy = ball.y;
        ball.x += ball.vx * dt;
        ball.y += ball.vy * dt;
        if (ball.x < 4) { ball.x = 4; ball.vx = std::abs(ball.vx); g.play(sWall, 0.4f); }
        if (ball.x + 10 > W - 4) { ball.x = W - 14; ball.vx = -std::abs(ball.vx); g.play(sWall, 0.4f); }
        if (ball.y < 4) { ball.y = 4; ball.vy = std::abs(ball.vy); g.play(sWall, 0.4f); }

        Rect b{ball.x, ball.y, 10, 10};
        Rect pad{paddle.x, paddle.y, paddle.w, paddle.h};
        if (ball.vy > 0 && b.hits(pad)) {
          float hit = std::clamp((ball.x + 5 - (paddle.x + paddle.w * 0.5f)) / (paddle.w * 0.5f),
                                 -1.f, 1.f);
          float angle = hit * 1.0f;
          speed = std::min(390.f, speed + 6.f);
          ball.vx = std::sin(angle) * speed;
          ball.vy = -std::cos(angle) * speed;
          ball.y = paddle.y - 11;
          g.play(sHit, 0.55f);
        }

        if (ball.y > H + 12) {
          --lives;
          g.play(sLose, 0.7f);
          if (lives <= 0) {
            over = true;
            saveBest();
          } else {
            resetBall();
          }
        }

        for (int i = 0; i < COLS * ROWS && !over; ++i) {
          if (bricks[size_t(i)] < 0) continue;
          Rect br = brickRect(i);
          if (!b.hits(br)) continue;
          bool fromX = ox + 5 < br.x || ox + 5 > br.x + br.w;
          if (fromX) ball.vx = (ox + 5 < br.x) ? -std::abs(ball.vx) : std::abs(ball.vx);
          else ball.vy = (oy + 5 < br.y) ? -std::abs(ball.vy) : std::abs(ball.vy);
          int row = bricks[size_t(i)];
          bricks[size_t(i)] = -1;
          ++score;
          fx.burst(br.x + br.w * 0.5f, br.y + br.h * 0.5f, 12, brickColors[row], 140, 0.4f, 3, 140);
          g.play(sHit, 0.5f);
          break;
        }

        bool remaining = false;
        for (int v : bricks)
          if (v >= 0) remaining = true;
        if (!remaining && !over) {
          if (level + 1 < 2) {
            loadLevel(level + 1);
          } else {
            over = true;
            saveBest();
            g.play(sWin, 0.8f);
            g.go("gagne");
            return;
          }
        }
      }
    }

    fx.update(dt);
    g.clear(colors::night);
    for (int i = 0; i < COLS * ROWS; ++i) {
      if (bricks[size_t(i)] < 0) continue;
      Rect br = brickRect(i);
      g.rect(br.x, br.y, br.w, br.h, brickColors[bricks[size_t(i)]]);
      g.rect(br.x, br.y, br.w, 3, rgb(255, 255, 255, 60));
    }
    g.rect(paddle.x, paddle.y, paddle.w, paddle.h, rgb(236, 239, 246));
    g.rect(paddle.x + 4, paddle.y + 3, paddle.w - 8, 3, rgb(140, 147, 168));
    g.circle(ball.x + 5, ball.y + 5, 5, colors::yellow);
    g.draw(fx);
    g.text(12, 10, "SCORE " + std::to_string(score), colors::white, 2);
    g.text(190, 10, "VIES " + std::to_string(std::max(0, lives)), colors::gray, 2);
    g.text(320, 10, "NIVEAU " + std::to_string(level + 1) + "/2", colors::gray, 2);
    if (over) {
      g.rect(0, 0, W, H, rgb(10, 11, 16, 190));
      g.textCentered(W * 0.5f, 128, "PARTIE TERMINEE", colors::white, 2);
      g.textCentered(W * 0.5f, 170, "SCORE " + std::to_string(score), colors::yellow, 2);
      g.textCentered(W * 0.5f, 224, "A / CLIC : MENU", colors::white, 2);
      if (g.actionPressed(0) || g.click()) g.go("menu");
    }
  });

  g.scene("gagne", [&](Pyxora& g) {
    g.touchControls(false);
    g.clear(colors::night);
    g.textCentered(W * 0.5f, 108, "GAGNE", colors::yellow, 4);
    g.textCentered(W * 0.5f, 172, "SCORE " + std::to_string(score), colors::white, 2);
    g.textCentered(W * 0.5f, 202, "MEILLEUR " + std::to_string(best), colors::gray, 2);
    g.textCentered(W * 0.5f, 266, "A / CLIC : MENU", colors::white, 2);
    if (g.actionPressed(0) || g.click()) g.go("menu");
  });

  resetRun();
  return g.run();
}
