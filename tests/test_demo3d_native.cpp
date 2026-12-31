// Copyright (c) 2026 VIRTIX STUDIO. Tous droits reserves.
// Test sans fenetre de la scene 3D native : simulation, rendu logiciel,
// HUD, interpolation et sortie par le bouton MENU.
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <vector>

#include "gpx/demo3d.hpp"

namespace {
int g_fail = 0;
#define CHECK(c) do { if (!(c)) { std::fprintf(stderr, "ECHEC %s:%d : %s\n", __FILE__, __LINE__, #c); ++g_fail; } } while (0)

class HeadlessPlatform : public pyx::Platform {
 public:
  double time() const override { return 0.0; }
  void poll(pyx::Input&) override {}
  void present(const pyx::Canvas&) override {}
};
}  // namespace

std::unique_ptr<pyx::Platform> pyx::Platform::create(const char*, int, int) {
  return std::make_unique<HeadlessPlatform>();
}

int main() {
  pyx::Pyxora g("demo3d", 960, 540);
  pyx::Canvas canvas(960, 540);
  pyx::Game& game = g;
  game.start(canvas);
  pyx::Settings st;
  st.quality = 1;
  st.internalRes = 0;   // 640x360 pour un test rapide
  st.dynamicRes = false;
  st.shadows = true;
  st.effects = true;
  st.textures = true;

  gpx3d::Native3DDemo demo;
  demo.init();
  CHECK(demo.inited);
  pyx::Input in;
  g.scene("demo3d", [&](pyx::Pyxora& gg) { demo.update(gg, 1.f / 60.f, st); });

  for (int i = 0; i < 3; ++i) {
    game.update(1.f / 60.f, in);
    in.endFrame();
  }
  demo.render(g, st, 0.5f);

  // L'image de jeu n'est plus uniforme et le HUD a ete dessine par-dessus.
  uint32_t first = canvas.get(0, 0), diff = 0;
  for (int y = 0; y < 540; y += 6)
    for (int x = 0; x < 960; x += 6)
      if (canvas.get(x, y) != first) ++diff;
  CHECK(diff > 200);
  CHECK(canvas.get(20, 20) != 0u);
  CHECK(demo.zones.zones.size() == 3);
  // Scene de test : ville en ruine, arbres, vehicules, pietons et feux.
  CHECK(demo.items.size() >= 100);

  // Le bouton B gele la zone la plus proche ; le gel progresse avec le temps.
  in.cur[int(pyx::Key::X)] = true;
  game.update(1.f / 60.f, in);
  in.endFrame();
  in.cur[int(pyx::Key::X)] = false;
  game.update(1.f / 60.f, in);
  in.endFrame();
  CHECK(demo.activeZone >= 0 && demo.activeZone < 3);
  const gpx3::Zone* az = demo.zones.find(demo.zoneIds[demo.activeZone]);
  CHECK(az != nullptr && az->freezeTarget);
  for (int i = 0; i < 130; ++i) {
    game.update(1.f / 60.f, in);
    in.endFrame();
  }
  CHECK(demo.zones.activeZones() == 3);
  CHECK(demo.zones.frozenZones() >= 1);
  demo.render(g, st, 0.25f);

  // Clic sur MENU (8,6..84,34) : la scene demande la sortie.
  CHECK(!demo.consumeExit());
  in.mx = 40;
  in.my = 20;
  in.mouse[0] = true;
  game.update(1.f / 60.f, in);
  in.endFrame();
  CHECK(demo.consumeExit());
  CHECK(!demo.consumeExit());

  if (g_fail) {
    std::fprintf(stderr, "%d echec(s)\n", g_fail);
    return 1;
  }
  std::printf("GPX3D natif : simulation, rendu, HUD et sortie MENU OK\n");
  return 0;
}
