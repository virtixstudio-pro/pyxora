// Copyright (c) 2026 VIRTIX STUDIO. Tous droits réservés.
// Tests sans fenêtre : caméra (tremblement), minuteurs, collisions/pathfinding de tilemap,
// particules en cône, sauvegarde flottants/chaines, texte centré et nouvelles touches.
#include <cmath>
#include <cstdio>
#include <memory>
#include <string>
#include <vector>
#include <sys/stat.h>
#include <unistd.h>

#include "pyxora.hpp"
using namespace pyx;

namespace {

double g_time = 0;
std::string g_dataDir = "/tmp/opencode";
std::vector<uint32_t> g_snap;
int g_snapW = 0, g_snapH = 0;

struct FakePlatform : Platform {
  void poll(Input& in) override {
    g_time += 1.0001 / 60.0;
    (void)in;
  }
  void present(const Canvas& c) override {
    g_snapW = c.w(); g_snapH = c.h();
    g_snap.assign(c.data(), c.data() + size_t(c.w()) * c.h());
  }
  double time() const override { return g_time; }
  std::vector<uint8_t> readFile(const std::string& path) override {
#ifdef PYXORA_SOURCE_DIR
    std::vector<uint8_t> out = readBytes(std::string(PYXORA_SOURCE_DIR) + "/assets/" + path);
    if (!out.empty()) return out;
#endif
    return Platform::readFile(path);
  }
  std::string dataDir() const override { return g_dataDir; }
};

int g_fail = 0;
#define CHECK(c) do { if (!(c)) { std::fprintf(stderr, "ECHEC %s:%d : %s\n", __FILE__, __LINE__, #c); ++g_fail; } } while (0)

void testKeysLayout() {
  CHECK(int(Key::Left) == 0);
  CHECK(int(Key::VolUp) == 10 && int(Key::VolDown) == 11);
  CHECK(int(Key::Z) == 12 && int(Key::X) == 13 && int(Key::Enter) == 14);
  CHECK(int(Key::E) == 15 && int(Key::P) == 16 && int(Key::R) == 17);
  CHECK(Input::N == 18);
}

void testCameraShake() {
  Camera c;
  c.x = 10; c.y = 20;
  CHECK(c.viewX() == 10 && c.viewY() == 20);
  c.shake(12, 0.4f);
  CHECK(c.ox == 0 && c.oy == 0);
  c.update(0.05f);
  CHECK(std::fabs(c.ox) > 0 || std::fabs(c.oy) > 0);
  CHECK(std::fabs(c.ox) <= 12.001f && std::fabs(c.oy) <= 12.001f);
  CHECK(c.viewX() != 10 || c.viewY() != 20);
  c.update(1.f);
  CHECK(c.ox == 0 && c.oy == 0);
  CHECK(c.viewX() == 10 && c.viewY() == 20);
  c.follow(100, 50, 320, 240, 1.f);
  CHECK(c.x == -60 && c.y == -70);
  c.clamp(0, 0, 100, 100);
  CHECK(c.x == 0 && c.y == 0);
}

void testTimer() {
  Timer t;
  CHECK(!t.active());
  CHECK(!t.update(0.1f));
  t.start(1.f);
  CHECK(t.active() && t.progress() == 0.f);
  CHECK(!t.update(0.4f));
  CHECK(std::fabs(t.progress() - 0.4f) < 0.001f);
  CHECK(std::fabs(t.remaining() - 0.6f) < 0.001f);
  CHECK(t.update(0.7f));
  CHECK(!t.active());
  CHECK(t.progress() == 1.f);
  CHECK(t.remaining() == 0.f);
  CHECK(!t.update(0.5f));
  t.start(0.5f, true);
  CHECK(!t.update(0.3f));
  CHECK(t.update(0.3f));
  CHECK(t.active());
  CHECK(t.cycles == 1);
  CHECK(std::fabs(t.progress() - 0.2f) < 0.01f);
  t.stop();
  CHECK(!t.active() && !t.update(1.f));
}

void testTilemapPath() {
  Pyxora g("test", 320, 240);
  std::vector<std::string> rows = {
      ".....",
      ".###.",
      ".....",
      ".....",
      ".....",
  };
  Tilemap m = g.tilemap("tiles.png", 16, rows, ".#");
  CHECK(!m.collides(Rect{0, 0, 10, 10}));
  CHECK(m.collides(Rect{20, 20, 10, 10}));
  CHECK(!m.collides(Rect{200, 200, 10, 10}));
  Entity e; e.x = 24; e.y = 16; e.w = 8; e.h = 8; e.active = true;
  CHECK(m.collides(e));

  auto path = m.findPath(0, 1, 4, 1);
  CHECK(path.size() == 7);
  CHECK(path.front().first == 0 && path.front().second == 1);
  CHECK(path.back().first == 4 && path.back().second == 1);
  for (size_t i = 0; i < path.size(); ++i) {
    CHECK(!m.solidCell(path[i].first, path[i].second));
    if (i > 0) {
      int d = std::abs(path[i].first - path[i - 1].first) + std::abs(path[i].second - path[i - 1].second);
      CHECK(d == 1);
    }
  }
  CHECK(m.findPath(2, 1, 4, 0).empty());  // depart solide
  CHECK(m.findPath(0, 0, 2, 1).empty());  // arrivee solide
  CHECK(m.findPath(0, 0, 0, 0).size() == 1);
  CHECK(m.findPath(-1, 0, 0, 0).empty());

  std::vector<std::string> wall = {".....", "#####", ".....", "....."};
  Tilemap m2 = g.tilemap("tiles.png", 16, wall, ".#");
  CHECK(m2.findPath(0, 0, 0, 3).empty());
}

void testParticlesCone() {
  Particles p;
  p.cone(50, 50, 20, colors::cyan, 0.f, 0.2f, 200, 0.5f, 3, 0.f);
  CHECK(p.list.size() == 20);
  for (const auto& q : p.list) CHECK(q.vx > 0);
  p.update(0.1f);
  CHECK(p.list.size() == 20);
  for (const auto& q : p.list) CHECK(q.x > 50);
  p.update(1.f);
  CHECK(p.empty());
}

void testSaveTypes() {
  char dir[128];
  std::snprintf(dir, sizeof dir, "/tmp/opencode/pyxora_p4_%d", int(getpid()));
  ::mkdir(dir, 0700);
  g_dataDir = dir;
  Pyxora g("test", 320, 240);
  std::remove(g.dataPath("save.pyx").c_str());
  CHECK(std::fabs(g.loadFloat("ratio", 2.5f) - 2.5f) < 0.001f);
  CHECK(g.loadString("nom", "defaut") == "defaut");
  g.saveFloat("ratio", 1.25f);
  g.saveInt("best", 42);
  g.saveString("nom", "salle=2\nniveau 3");
  CHECK(std::fabs(g.loadFloat("ratio", 0.f) - 1.25f) < 0.001f);
  CHECK(g.loadInt("best", -1) == 42);
  CHECK(g.loadString("nom") == "salle=2 niveau 3");
  g.saveInt("best", 7);
  CHECK(g.loadInt("best", -1) == 7);
  CHECK(std::fabs(g.loadFloat("ratio", 0.f) - 1.25f) < 0.001f);
  g.saveString("vide", "");
  CHECK(g.loadString("vide", "x").empty());
  std::remove(g.dataPath("save.pyx").c_str());
  ::rmdir(dir);
  g_dataDir = "/tmp/opencode";
}

void testTextAndCameraDraw() {
  g_snap.clear();
  g_time = 0;
  Pyxora g("test", 320, 240);
  // Police vectorielle : largeur proche de l'ancienne police 5x7, sans lui etre identique.
  CHECK(g.textWidth("AB", 2) > 18.f && g.textWidth("AB", 2) < 26.f);
  CHECK(g.textWidth("A", 2) < g.textWidth("AB", 2));
  CHECK(g.textWidth("", 2) == 0.f);
  Canvas px = sprite({"r"});
  SpriteSheet s = makeSheet(px, 1, 1);
  bool first = true;
  g.run([&](Pyxora& g) {
    if (!first) return;
    first = false;
    g.clear(colors::black);
    g.cam.ox = 5;
    g.draw(s, 0, 10, 10, 1);
    g.textCentered(100, 50, "AB", colors::white, 2);
    g.quit();
  });
  CHECK(g_snapW == 320 && g_snapH == 240);
  if (g_snapW == 320 && g_snapH == 240) {
    auto at = [&](int x, int y) { return g_snap[size_t(y) * g_snapW + x]; };
    CHECK(at(5, 10) == rgb(235, 64, 52).pack());
    CHECK(at(10, 10) != rgb(235, 64, 52).pack());
    // "AB" centre en 100 : pixels clairs bien centres + niveaux intermediaires (anti-aliasing).
    int minX = 320, maxX = -1, minY = 240, maxY = -1, pleins = 0, lisses = 0;
    for (int y = 40; y < 70; ++y)
      for (int x = 70; x < 130; ++x) {
        uint32_t c = at(x, y);
        if (c == colors::white.pack()) { ++pleins; minX = std::min(minX, x); maxX = std::max(maxX, x); minY = std::min(minY, y); maxY = std::max(maxY, y); }
        else if (c != colors::black.pack()) ++lisses;
      }
    CHECK(pleins > 20);
    CHECK(lisses > 10);
    CHECK(minX < 100 && maxX >= 100 && minY >= 46 && maxY <= 65);
    CHECK(std::fabs((minX + maxX) * 0.5f - 99.5f) < 4.5f);
    CHECK(at(80, 52) == colors::black.pack());
  }
}

}  // namespace

namespace pyx {
std::unique_ptr<Platform> Platform::create(const char*, int, int) {
  return std::make_unique<FakePlatform>();
}
}  // namespace pyx

int main() {
  testKeysLayout();
  testCameraShake();
  testTimer();
  testTilemapPath();
  testParticlesCone();
  testSaveTypes();
  testTextAndCameraDraw();
  if (g_fail) {
    std::fprintf(stderr, "%d echec(s)\n", g_fail);
    return 1;
  }
  std::printf("Phase 4 : tests sans fenetre OK\n");
  return 0;
}
