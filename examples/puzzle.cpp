// Copyright (c) 2026 VIRTIX STUDIO. Tous droits réservés.
// Exemple 3 : puzzle glissant 3x3 (feuille de sprites, tween, toucher, son).
#include "pyxora.hpp"
using namespace pyx;

int main() {
  Pyxora g("Pyxora - Puzzle", 480, 360);
  SpriteSheet tiles = g.sheet("puzzle.png", 16, 16);
  Sound sMove = g.loadSound("coin.wav"), sWin = g.loadSound("win.wav");
  Particles fx;
  std::array<int, 9> board{};
  int blank = 8, moves = 0;
  bool won = false;

  // Animation de la tuile qui glisse (tween sur la progression 0..1).
  int animTile = -1, animFrom = 0, animTo = 0;
  float slide = 1;
  Tween slideTween;

  auto reset = [&]() {
    for (int i = 0; i < 9; ++i) board[size_t(i)] = i;
    blank = 8; moves = 0; won = false; animTile = -1; slide = 1; fx.clear();
    for (int k = 0; k < 80; ++k) {
      int dx = int(g.random(0, 3)) - 1, dy = int(g.random(0, 3)) - 1;
      if (dx == 0 && dy == 0) dx = 1;
      int bc = blank % 3, br = blank / 3;
      int nc = bc + dx, nr = br + dy;
      if (nc < 0 || nc > 2 || nr < 0 || nr > 2) continue;
      int n = nr * 3 + nc;
      std::swap(board[size_t(blank)], board[size_t(n)]);
      blank = n;
    }
    if (blank == 8) { std::swap(board[8], board[7]); blank = 7; }
  };

  auto moveTile = [&](int n) {
    if (won || animTile >= 0 || n < 0 || n > 8) return;
    int bc = blank % 3, br = blank / 3;
    int nc = n % 3, nr = n / 3;
    if (std::abs(nc - bc) + std::abs(nr - br) != 1) return;
    int tile = board[size_t(n)];
    int oldBlank = blank;
    std::swap(board[size_t(blank)], board[size_t(n)]);
    animTile = tile; animFrom = n; animTo = oldBlank; blank = n;
    slide = 0;
    slideTween.start(slide, 1, 0.10f, Ease::QuadOut);
    ++moves;
    g.play(sMove, 0.55f);
    bool ok = true;
    for (int i = 0; i < 8; ++i) if (board[size_t(i)] != i) ok = false;
    if (ok) {
      won = true;
      g.play(sWin);
      fx.burst(240, 176, 36, colors::yellow, 170, 0.8f, 4);
    }
  };

  g.scene("jeu", [&](Pyxora& g) {
    float dt = g.dt();
    if (animTile >= 0) {
      slideTween.update(dt);
      if (slideTween.done) animTile = -1;
    }
    if (g.pressed(Key::Left)) moveTile(blank - 1);
    if (g.pressed(Key::Right)) moveTile(blank + 1);
    if (g.pressed(Key::Up)) moveTile(blank - 3);
    if (g.pressed(Key::Down)) moveTile(blank + 3);
    if (g.click() && animTile < 0) {
      int c = int((g.mouseX() - 144) / 64), r = int((g.mouseY() - 80) / 64);
      if (c >= 0 && c < 3 && r >= 0 && r < 3) moveTile(r * 3 + c);
    }

    g.clear(rgb(16, 20, 34));
    g.text(180, 20, "PUZZLE 3X3", colors::white, 3);
    g.rect(140, 76, 200, 200, rgb(40, 44, 62));
    g.rect(144, 80, 192, 192, rgb(24, 27, 38));
    for (int i = 0; i < 9; ++i) {
      if (i == blank || board[size_t(i)] == 8) continue;
      float x = 144 + (i % 3) * 64.f, y = 80 + (i / 3) * 64.f;
      if (i == animTo && animTile >= 0) {
        float ax = 144 + (animFrom % 3) * 64.f, ay = 80 + (animFrom / 3) * 64.f;
        x = ax + (x - ax) * slide;
        y = ay + (y - ay) * slide;
      } else if (animTile >= 0 && board[size_t(i)] == animTile) {
        continue;
      }
      g.draw(tiles, board[size_t(i)], x, y, 4);
    }
    fx.update(dt);
    g.draw(fx);
    g.text(20, 300, "COUPS: " + std::to_string(moves), colors::white);
    g.text(20, 324, "FLECHES OU TOUCHER", colors::gray);
    if (won) {
      g.text(186, 300, "GAGNE", colors::yellow);
      // Attendre la fin du glissement pour eviter de reinitialiser sur le clic gagnant.
      if (animTile < 0 && (g.actionPressed(0) || g.click())) reset();
    }
  });

  reset();
  return g.run();
}
