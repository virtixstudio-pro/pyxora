// Exemple complet : attrape les pièces ! Flèches / WASD pour bouger, Échap pour quitter.
#include "pyxora.hpp"

using namespace pyx;

int main() {
  Pyxora g("Pyxora - Attrape les pieces", 640, 480);

  // Les sprites se dessinent en ASCII art (une lettre = une couleur)
  Canvas hero = sprite({
      ".rrrr.",
      "rwkkwr",
      "rrrrrr",
      ".rrrr.",
      "..rr..",
      ".r..r.",
  });
  Canvas coin = sprite({
      ".yy.",
      "yoyy",
      "yyoy",
      ".yy.",
  });

  const int S = 5;  // agrandissement des sprites
  float x = 300, y = 420;
  int score = 0, missed = 0;
  float timer = 0;
  std::vector<Vec2> coins;

  return g.run([&](Pyxora& g) {
    // --- déplacement
    float speed = 260 * g.dt();
    if (g.key(Key::Left) || g.key(Key::A)) x -= speed;
    if (g.key(Key::Right) || g.key(Key::D)) x += speed;
    x = std::clamp(x, 0.f, g.width() - 6.f * S);

    // --- une pièce toutes les 0,7 s
    timer += g.dt();
    if (timer > 0.7f) {
      timer = 0;
      coins.push_back({g.random(0, g.width() - 4.f * S), -20});
    }

    // --- pièces qui tombent + collisions
    Rect me{x, y, 6.f * S, 6.f * S};
    for (auto& c : coins) c.y += 170 * g.dt();
    coins.erase(std::remove_if(coins.begin(), coins.end(),
                               [&](const Vec2& c) {
                                 if (me.hits({c.x, c.y, 4.f * S, 4.f * S})) { ++score; return true; }
                                 if (c.y > g.height()) { ++missed; return true; }
                                 return false;
                               }),
                coins.end());

    // --- dessin
    g.clear(colors::night);
    for (auto& c : coins) g.image(coin, c.x, c.y, S);
    g.image(hero, x, y, S);
    g.text(10, 10, "SCORE: " + std::to_string(score));
    g.text(10, 34, "RATEES: " + std::to_string(missed), colors::gray);
  });
}
