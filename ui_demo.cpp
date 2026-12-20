#include "pyxora_ui.hpp"
using namespace pyx;
int main() {
  Pyxora g("Pyxora - Interface", 640, 480);
  float vie = 70, vitesse = 260;
  return g.run([&](Pyxora& g) {
    g.clear(theme().fond);
    panel(g, 150, 70, 340, 330, "Proprietes");
    slider(g, "Vie", vie, 0, 100, 180, 140);
    slider(g, "Vitesse", vitesse, 0, 500, 180, 220);
    if (button(g, "Fermer", 270, 320, 100, 48)) g.quit();
  });
}
