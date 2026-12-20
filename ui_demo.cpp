#include "pyxora_ui.hpp"
using namespace pyx;
int main() {
  Pyxora g("Pyxora - Interface", 640, 480);
  float vie = 70, vitesse = 260;
  return g.run([&](Pyxora& g) {
    g.clear(theme().fond);
    panel(g, 140, 30, 360, 420, "Proprietes");
    slider(g, "Vie", vie, 0, 100, 170, 100);
    slider(g, "Vitesse", vitesse, 0, 500, 170, 180);
    toggle(g, "Curseur volume", g.volumeCursor(), 170, 270);
    if (button(g, "Fermer", 270, 360, 100, 48)) g.quit();
  });
}
