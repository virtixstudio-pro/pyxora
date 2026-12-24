// Copyright (c) 2026 VIRTIX STUDIO. Tous droits réservés.
// Tests sans fenetre : scenes 2.5D .gpx25, projection/picking, gameplay
// saut/attaque/dash, editeur 2.5D et pad analogique A/B/Z.
#include <cmath>
#include <cstdio>
#include <cstring>
#include <string>
#include <vector>

#include "pyxora_editor25.hpp"
using namespace pyx;

namespace {

struct FrameScript {
  int touchCount = 0;
  TouchPoint touches[Input::MaxTouches];
};
FrameScript g_frames[16];
int g_frameCount = 0, g_frameIdx = 0;
double g_time = 0;
int g_present = 0;
int g_snapW = 0, g_snapH = 0;
std::vector<uint32_t> g_snap;

struct FakePlatform : Platform {
  void poll(Input& in) override {
    g_time += 1.0001 / 60.0;
    if (g_frameIdx < g_frameCount) {
      const FrameScript& f = g_frames[g_frameIdx];
      in.touchCount = f.touchCount;
      for (int i = 0; i < std::min(f.touchCount, Input::MaxTouches); ++i) in.touches[i] = f.touches[i];
    }
    ++g_frameIdx;
  }
  void present(const Canvas& c) override {
    ++g_present;
    g_snapW = c.w(); g_snapH = c.h();
    g_snap.assign(c.data(), c.data() + size_t(c.w()) * c.h());
  }
  double time() const override { return g_time; }
  std::string dataDir() const override { return "/tmp/opencode"; }
};

int g_fail = 0;
#define CHECK(c) do { if (!(c)) { std::fprintf(stderr, "ECHEC %s:%d : %s\n", __FILE__, __LINE__, #c); ++g_fail; } } while (0)

bool near(float a, float b, float eps = 0.02f) { return std::fabs(a - b) <= eps; }

void resetScript(int frames = 0) {
  g_frames[0] = FrameScript{};
  g_frames[1] = FrameScript{};
  g_frames[2] = FrameScript{};
  g_frames[3] = FrameScript{};
  g_frameCount = frames;
  g_frameIdx = 0;
  g_present = 0;
}

void testSerialization() {
  g25::Scene s = g25::makeStarterScene();
  CHECK(s.cols == 12 && s.rows == 12);
  CHECK(s.count(g25::Spawn) == 1);
  CHECK(s.count(g25::Coin) == 6);
  CHECK(s.count(g25::Slime) == 3);
  CHECK(s.count(g25::Crate) == 2);
  CHECK(s.count(g25::Goal) == 1);
  CHECK(s.heightAt(1, 1) == 2);
  CHECK(s.kindAt(8, 7) == g25::Wood);
  CHECK(!s.walkable(8, 8));
  CHECK(s.kindAt(4, 4) == g25::Wall && !s.walkable(4, 4));
  CHECK(s.count(g25::Heart) == 1 && s.count(g25::Spike) == 1);
  CHECK(g25::validateScene(s).ok);

  g25::Scene blank = g25::makeBlankScene(12, 12);
  CHECK(blank.count(g25::Spawn) == 1 && blank.count(g25::Goal) == 1);
  CHECK(blank.count(g25::Coin) == 3 && blank.count(g25::Slime) == 1);
  CHECK(blank.name == "MON JEU" && g25::validateScene(blank).ok);
  g25::Scene empty;
  empty.objs.clear();
  CHECK(!g25::validateScene(empty).ok);
  CHECK(g25::validateScene(empty).message == "MANQUE DEPART");
  g25::Scene noGoal = blank;
  noGoal.objs.erase(std::remove_if(noGoal.objs.begin(), noGoal.objs.end(),
                                   [](const g25::Scene::Obj& o) { return o.type == g25::Goal; }),
                    noGoal.objs.end());
  CHECK(g25::validateScene(noGoal).message == "MANQUE SORTIE");
  g25::Scene blocked = blank;
  blocked.setTile(1, 10, g25::Wall, 0);
  CHECK(g25::validateScene(blocked).message == "DEPART BLOQUE");
  g25::Scene resized = s.resized(8, 8);
  CHECK(resized.cols == 8 && resized.rows == 8);
  CHECK(resized.kindAt(4, 4) == g25::Wall && resized.heightAt(1, 1) == 2);
  for (const auto& o : resized.objs) CHECK(o.x < 8.f && o.y < 8.f);

  std::string text = g25::serialize(s);
  CHECK(text.rfind("GPX25 3\n", 0) == 0);
  CHECK(text.find("END\n") != std::string::npos);
  g25::Scene r;
  CHECK(g25::parse(text, r));
  CHECK(r.name == s.name && r.cols == s.cols && r.rows == s.rows);
  CHECK(r.tile == s.tile && r.height == s.height);
  CHECK(r.objs.size() == s.objs.size());
  for (size_t i = 0; i < r.objs.size() && i < s.objs.size(); ++i) {
    CHECK(r.objs[i].type == s.objs[i].type);
    CHECK(near(r.objs[i].x, s.objs[i].x) && near(r.objs[i].y, s.objs[i].y));
  }

  g25::Scene tiny;
  tiny.name = "LIGNE\nTEST";
  tiny.resize(3, 2);
  tiny.setTile(1, 0, g25::Lava, 0);
  tiny.setTile(2, 1, g25::Stone, 4);
  tiny.addObj(g25::Coin, 1.25f, 0.75f);
  std::string tt = g25::serialize(tiny);
  g25::Scene tr;
  CHECK(g25::parse(tt, tr));
  CHECK(tr.name == "LIGNE TEST");
  CHECK(tr.kindAt(1, 0) == g25::Lava && tr.heightAt(2, 1) == 4);
  CHECK(tr.objs.size() == 1 && tr.objs[0].type == g25::Coin);
  CHECK(near(tr.objs[0].x, 1.25f) && near(tr.objs[0].y, 0.75f));

  g25::Scene legacy, bad;
  CHECK(g25::parse("GPX25 1\nSIZE 2 2\nT 0 0 4 0\nOBJ 4 1 1\nEND\n", legacy));
  CHECK(legacy.kindAt(0, 0) == g25::Lava && legacy.count(g25::Goal) == 1);
  CHECK(!g25::parse("GPX25 1\nSIZE 2 2\nT 0 0 5 0\nEND\n", bad));
  CHECK(!g25::parse("GPX25 1\nSIZE 2 2\nOBJ 5 1 1\nEND\n", bad));
  CHECK(g25::parse("GPX25 2\nSIZE 2 2\nT 0 0 5 0\nOBJ 6 1 1\nEND\n", legacy));
  CHECK(legacy.kindAt(0, 0) == g25::Wall && legacy.count(g25::Spike) == 1);

  g25::Scene v3;
  CHECK(g25::parse("GPX25 3\nMODE 2\nTIME 90\nSIZE 2 2\nEND\n", v3));
  CHECK(v3.mode == g25::Arena && near(v3.timeLimit, 90.f));
  CHECK(!g25::parse("GPX25 3\nMODE 9\nSIZE 2 2\nEND\n", bad));
  CHECK(!g25::parse("GPX25 3\nMODE 1\nTIME 5\nSIZE 2 2\nEND\n", bad));
  CHECK(!g25::parse("GPX25 2\nMODE 1\nSIZE 2 2\nEND\n", bad));
  CHECK(!g25::parse("GPX25 2\nSIZE 2 2\nT 0 0 9 0\nEND\n", bad));
  CHECK(!g25::parse("GPX25 1\nSIZE 2 2\nT 0 0 0 9\nEND\n", bad));
  CHECK(!g25::parse("GPX25 1\nSIZE 2 2\nT 2 2 1 0\nEND\n", bad));
  CHECK(!g25::parse("GPX25 2\nSIZE 2 2\nOBJ 9 1 1\nEND\n", bad));
  CHECK(!g25::parse("GPX25 1\nSIZE 2 2\nOBJ 1 9 1\nEND\n", bad));
  CHECK(!g25::parse("GPX25 1\nSIZE 2 2\nOBJ 1 1\nEND\n", bad));
  CHECK(!g25::parse("GPX25 1\nSIZE 2 2\nT 0 0 0 0\n", bad));
  CHECK(!g25::parse("GPX25 1\nSIZE 2 2\nSIZE 3 3\nEND\n", bad));
  CHECK(!g25::parse("GPX25 1\nSIZE 2 2\nXYZ 1\nEND\n", bad));
  CHECK(!g25::parse("GPX25 1\nT 0 0 1 0\nSIZE 2 2\nEND\n", bad));
  CHECK(!g25::parse("", bad));
}

void testProjectionAndRender() {
  g25::Scene s;
  s.resize(4, 4);
  s.setTile(2, 1, g25::Stone, 2);
  g25::View25 v = g25::viewInRect(s, 0, 0, 640, 360, 16);
  CHECK(v.scale > 0.2f && v.scale < 1.8f);
  g25::P25 c = g25::project(v, 0.5f, 0.5f, 0.f);
  int cc = -1, rr = -1;
  CHECK(g25::pickCell(s, v, c.x, c.y, cc, rr));
  CHECK(cc == 0 && rr == 0);
  g25::P25 top = g25::project(v, 2.5f, 1.5f, 2.f);
  CHECK(g25::pickCell(s, v, top.x, top.y, cc, rr));
  CHECK(cc == 2 && rr == 1);
  CHECK(!g25::pickCell(s, v, -100, -100, cc, rr));
  CHECK(cc == -1 && rr == -1);

  // Rendu complet hors fenetre dans un framebuffer.
  g25::Scene st = g25::makeStarterScene();
  resetScript(0);
  g_time = 0;
  Pyxora g("test", 480, 270);
  bool ran = false;
  g.run([&](Pyxora& g) {
    g.clear(rgb(12, 16, 28));
    g25::View25 vv = g25::viewInRect(st, 0, 0, 480, 270, 10);
    g25::drawEditorScene(g, st, vv, 0.4f, 2, 2);
    g.rect(1, 1, 4, 4, colors::red);
    g.ellipse(20, 20, 4, 2, colors::cyan);
    g.tri(30, 10, 40, 10, 35, 20, colors::yellow);
    ran = true;
    g.quit();
  });
  CHECK(ran && g_present >= 1 && g_snapW == 480 && g_snapH == 270);
  uint32_t first = g_snap.empty() ? 0 : g_snap[0];
  bool varied = false;
  for (size_t i = 0; i < g_snap.size(); i += 97) if (g_snap[i] != first) { varied = true; break; }
  CHECK(varied);
}

void testPad() {
  resetScript(4);
  g_time = 0;
  float k = 1.f / 3.f;
  float sx = 112 * k, sy = 240 - 112 * k;
  float ax = 320 - 176 * k, ay = 240 - 100 * k;
  float bx = 320 - 76 * k, by = 240 - 100 * k;
  float zx = 320 - 106 * k, zy = 240 - 192 * k;
  // Frame 0 : stick a droite + A.
  g_frames[0].touchCount = 2;
  g_frames[0].touches[0] = {0, sx + 14 * k / (1.f / 3.f), sy};
  g_frames[0].touches[1] = {1, ax, ay};
  // Frame 1 : stick en haut + B.
  g_frames[1].touchCount = 2;
  g_frames[1].touches[0] = {0, sx, sy - 14};
  g_frames[1].touches[1] = {2, bx, by};
  // Frame 2 : stick a gauche + Z.
  g_frames[2].touchCount = 2;
  g_frames[2].touches[0] = {0, sx - 14, sy};
  g_frames[2].touches[1] = {3, zx, zy};
  // Frame 3 : aucun doigt.

  Pyxora g("test", 320, 240);
  g.touchPad(true);
  CHECK(g.touchPadEnabled());
  CHECK(!g.touchControlsEnabled());
  int frame = 0;
  float stx[4] = {}, sty[4] = {}, axx[4] = {}, ayy[4] = {};
  bool act[4][3] = {}, prs[4][3] = {};
  g.scene("jeu", [&](Pyxora& g) {
    stx[frame] = g.stickX();
    sty[frame] = g.stickY();
    axx[frame] = g.axisX();
    ayy[frame] = g.axisY();
    for (int b = 0; b < 3; ++b) {
      act[frame][b] = g.action(b);
      prs[frame][b] = g.actionPressed(b);
    }
    if (++frame >= 4) g.quit();
  });
  g.run();
  CHECK(g_present >= 4);
  CHECK(stx[0] > 0.7f && near(sty[0], 0.f));
  CHECK(act[0][0] && prs[0][0]);
  CHECK(!act[0][1] && !prs[0][1] && !act[0][2] && !prs[0][2]);
  CHECK(axx[0] > 0.7f && near(ayy[0], 0.f));
  CHECK(near(stx[1], 0.f) && sty[1] < -0.7f);
  CHECK(!act[1][0] && !prs[1][0]);
  CHECK(act[1][1] && prs[1][1]);
  CHECK(!act[1][2] && !prs[1][2]);
  CHECK(ayy[1] < -0.7f);
  CHECK(stx[2] < -0.7f && near(sty[2], 0.f));
  CHECK(act[2][2] && prs[2][2]);
  CHECK(!act[2][0] && !act[2][1]);
  CHECK(near(stx[3], 0.f) && near(sty[3], 0.f));
  CHECK(!act[3][0] && !act[3][1] && !act[3][2]);
  CHECK(!prs[3][0] && !prs[3][1] && !prs[3][2]);
  CHECK(near(axx[3], 0.f) && near(ayy[3], 0.f));

  // Le mode croix classique reste disponible.
  g.touchControls(true);
  CHECK(g.touchControlsEnabled() && !g.touchPadEnabled());
}

void testGameplayFlow() {
  const float dt = 1.f / 60.f;
  // Collecte d'une piece puis sortie.
  g25::Scene s;
  s.resize(6, 3);
  s.addObj(g25::Spawn, 1.5f, 1.5f);
  s.addObj(g25::Coin, 2.5f, 1.5f);
  s.addObj(g25::Goal, 4.5f, 1.5f);
  g25::Game25 gm;
  gm.reset(s);
  CHECK(gm.hasSpawn && gm.hasGoal && gm.coinsTotal == 1 && gm.coinsGot == 0);
  CHECK(near(gm.px, 1.5f) && near(gm.py, 1.5f));
  uint32_t ev = 0;
  for (int i = 0; i < 180 && !gm.won; ++i) {
    gm.update(dt, 0.70710678f, 0.70710678f, false, false, false);
    ev |= gm.takeEvents();
  }
  CHECK(gm.coinsGot == 1 && gm.won);
  CHECK((ev & g25::EvCoin) != 0);
  CHECK((ev & g25::EvWin) != 0);
  CHECK(gm.score >= 600);
  CHECK(gm.objective() == "NIVEAU TERMINE");
  CHECK(gm.takeEvents() == 0);

  // Saut : decollage, retombee.
  g25::Scene flat;
  flat.resize(4, 4);
  flat.addObj(g25::Spawn, 1.5f, 1.5f);
  gm.reset(flat);
  gm.update(dt, 0, 0, true, false, false);
  CHECK(!gm.grounded && gm.jumpZ > 0.05f);
  CHECK((gm.takeEvents() & g25::EvJump) != 0);
  for (int i = 0; i < 90; ++i) gm.update(dt, 0, 0, false, false, false);
  CHECK(gm.grounded && gm.jumpZ == 0.f);

  // L'eau bloque a pied.
  g25::Scene water;
  water.resize(4, 4);
  water.setTile(2, 1, g25::Water, 0);
  water.addObj(g25::Spawn, 1.5f, 1.5f);
  gm.reset(water);
  for (int i = 0; i < 90; ++i) gm.update(dt, 0.70710678f, 0.70710678f, false, false, false);
  CHECK(gm.px < 2.0f);
  CHECK(gm.cellKindAt(2, 1) == g25::Water);

  // Saut au-dessus d'un bassin : retombee dans l'eau = degat + retour au sol sur.
  g25::Scene pool;
  pool.resize(5, 1);
  for (int c = 1; c <= 3; ++c) pool.setTile(c, 0, g25::Water, 0);
  pool.addObj(g25::Spawn, 0.5f, 0.5f);
  gm.reset(pool);
  gm.update(dt, 0, 0, true, false, false);
  CHECK((gm.takeEvents() & g25::EvJump) != 0);
  for (int i = 0; i < 90; ++i) {
    gm.update(dt, 0.70710678f, 0.70710678f, false, false, false);
    if (gm.hearts < 3) break;
  }
  CHECK(gm.hearts == 2);
  CHECK(gm.grounded && near(gm.px, 0.5f, 0.05f) && near(gm.py, 0.5f, 0.05f));

  // Attaque : slime et caisse a portee.
  g25::Scene fight;
  fight.resize(5, 5);
  fight.addObj(g25::Spawn, 1.5f, 1.5f);
  fight.addObj(g25::Slime, 2.5f, 1.5f);
  fight.addObj(g25::Crate, 1.5f, 2.5f);
  gm.reset(fight);
  gm.update(dt, 0, 0, false, true, false);
  ev = gm.takeEvents();
  CHECK((ev & g25::EvAttack) != 0);
  CHECK((ev & g25::EvEnemy) != 0);
  CHECK((ev & g25::EvCrate) != 0);
  CHECK(gm.slimesLeft() == 0 && gm.score == 750);
  CHECK(gm.attackT > 0 && gm.attackCd > 0);

  // Dash : deplacement rapide dans la direction du regard + cooldown.
  gm.reset(flat);
  gm.update(dt, 0, 0, false, false, true);
  ev = gm.takeEvents();
  CHECK((ev & g25::EvDash) != 0);
  CHECK(gm.dashT > 0 && gm.dashCd > 0);
  CHECK(gm.py > 1.5f);

  // Contact avec un slime : perte de vie, invulnerabilite, puis defaite.
  g25::Scene hurtScene;
  hurtScene.resize(5, 5);
  hurtScene.addObj(g25::Spawn, 1.5f, 1.5f);
  hurtScene.addObj(g25::Slime, 1.6f, 1.5f);
  gm.reset(hurtScene);
  gm.update(dt, 0, 0, false, false, false);
  CHECK(gm.hearts == 2 && gm.invuln > 0.f);
  CHECK((gm.takeEvents() & g25::EvHit) != 0);
  // Deux autres touches avec invulnerabilite ecoulee : defaite.
  gm.invuln = 0; gm.hurt(2.5f, 1.5f);
  gm.invuln = 0; gm.hurt(2.5f, 1.5f);
  CHECK(gm.lost && gm.hearts == 0);
  CHECK((gm.takeEvents() & g25::EvLose) != 0);
  CHECK(gm.objective() == "PERDU");

  // Mur infranchissable, meme en sautant.
  g25::Scene walled;
  walled.resize(4, 4);
  walled.setTile(2, 1, g25::Wall, 0);
  walled.addObj(g25::Spawn, 1.5f, 1.5f);
  gm.reset(walled);
  gm.update(dt, 0, 0, true, false, false);
  gm.takeEvents();
  for (int i = 0; i < 90; ++i) gm.update(dt, 0.70710678f, 0.70710678f, false, false, false);
  CHECK(gm.px < 2.0f && gm.hearts == 3);

  // Coeur : soigne un point de vie.
  g25::Scene heal;
  heal.resize(4, 4);
  heal.addObj(g25::Spawn, 1.5f, 1.5f);
  heal.addObj(g25::Heart, 1.6f, 1.5f);
  gm.reset(heal);
  gm.hearts = 2;
  gm.update(dt, 0, 0, false, false, false);
  CHECK(gm.hearts == 3 && gm.score == 100);
  CHECK((gm.takeEvents() & g25::EvHeal) != 0);
  CHECK(gm.slimesLeft() == 0);

  // Pic : blesse au contact, sans tuer d'un coup.
  g25::Scene spikes;
  spikes.resize(4, 4);
  spikes.addObj(g25::Spawn, 1.5f, 1.5f);
  spikes.addObj(g25::Spike, 1.6f, 1.5f);
  gm.reset(spikes);
  gm.update(dt, 0, 0, false, false, false);
  CHECK(gm.hearts == 2 && gm.invuln > 0.f);
  CHECK((gm.takeEvents() & g25::EvHit) != 0);

  // Niveau vide genere : jouable et objectif coherent.
  gm.reset(g25::makeBlankScene(12, 12));
  CHECK(gm.hasSpawn && gm.hasGoal && gm.coinsTotal == 3 && gm.slimesLeft() == 1);
  CHECK(gm.objective().find("PIECES 0/3") != std::string::npos);
}

void testEditorOps() {
  ed25::Editor25 ed;
  g25::Scene s;
  s.resize(4, 4);
  ed.setScene(s);
  ed.tool = 6 + g25::Coin;  // outil piece
  CHECK(ed.placeObject(g25::Coin, 2, 2, true));
  CHECK(ed.scene.count(g25::Coin) == 1);
  CHECK(!ed.placeObject(g25::Coin, 2, 2, true));
  CHECK(ed.scene.count(g25::Coin) == 1);
  CHECK(ed.undoLast());
  CHECK(ed.scene.count(g25::Coin) == 0);
  CHECK(ed.placeObject(g25::Spawn, 1, 1, true));
  CHECK(ed.placeObject(g25::Spawn, 2, 2, true));
  CHECK(ed.scene.count(g25::Spawn) == 1);
  CHECK(ed.scene.count(g25::Coin) == 0);
  ed.setScene(s);
  ed.scene.addObj(g25::Crate, 1.5f, 1.5f);
  ed.scene.addObj(g25::Slime, 1.7f, 1.2f);
  CHECK(ed.eraseObjectsAt(1, 1, true));
  CHECK(ed.scene.objs.empty());
  CHECK(ed.undoLast());
  CHECK(ed.scene.objs.size() == 2);
  CHECK(!ed.eraseObjectsAt(3, 3, true));

  ed.setScene(s);
  ed.scene.setTile(2, 2, g25::Wall, 1);
  ed.scene.addObj(g25::Coin, 2.5f, 2.5f);
  CHECK(ed.resizeScene(8));
  CHECK(ed.scene.cols == 8 && ed.scene.rows == 8);
  CHECK(ed.scene.kindAt(2, 2) == g25::Wall && ed.scene.heightAt(2, 2) == 1);
  CHECK(ed.scene.count(g25::Coin) == 1);
  CHECK(ed.undoLast());
  CHECK(ed.scene.cols == 4 && ed.scene.rows == 4);
  ed.setScene(s);
  ed.resetBlank();
  CHECK(ed.scene.cols == 4 && ed.scene.rows == 4);
  CHECK(ed.scene.count(g25::Spawn) == 1 && ed.scene.count(g25::Goal) == 1);
  CHECK(g25::validateScene(ed.scene).ok);
}

}  // namespace

namespace pyx {
std::unique_ptr<Platform> Platform::create(const char*, int, int) {
  return std::make_unique<FakePlatform>();
}
}  // namespace pyx

int main() {
  testSerialization();
  testProjectionAndRender();
  testPad();
  testGameplayFlow();
  testEditorOps();
  if (g_fail) {
    std::fprintf(stderr, "%d echec(s)\n", g_fail);
    return 1;
  }
  std::printf("Phase 5 : tests 2.5D et pad sans fenetre OK\n");
  return 0;
}
