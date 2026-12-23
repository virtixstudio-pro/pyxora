// Copyright (c) 2026 VIRTIX STUDIO. Tous droits réservés.
// Tests sans fenêtre de la phase 2 : images, animations, collisions, tilemap,
// caméra, entrées unifiées, scènes, particules, tweens, son et sauvegarde.
#include <cmath>
#include <cstdio>
#include <cstring>
#include <memory>
#include <string>
#include <vector>
#include <sys/stat.h>
#include <unistd.h>

#include "pyxora.hpp"

using namespace pyx;

namespace {

struct FrameScript {
  bool keys[Input::N] = {};
  int touchCount = 0;
  TouchPoint touches[Input::MaxTouches];
};
FrameScript* g_frames = nullptr;
size_t g_frameIndex = 0;
size_t g_frameCount = 0;
double g_time = 0;
int g_audioCalls = 0;
float g_lastVolume = 0;
std::string g_dataDir = "/tmp/opencode";

struct FakePlatform : Platform {
  void poll(Input& in) override {
    g_time += 1.0001 / 60.0;
    FrameScript f;
    if (g_frames && g_frameIndex < g_frameCount) f = g_frames[g_frameIndex];
    ++g_frameIndex;
    for (int i = 0; i < Input::N; ++i) in.cur[i] = f.keys[i];
    in.touchCount = std::min(f.touchCount, Input::MaxTouches);
    for (int i = 0; i < in.touchCount; ++i) in.touches[i] = f.touches[i];
  }
  void present(const Canvas&) override {}
  double time() const override { return g_time; }
  std::vector<uint8_t> readFile(const std::string& path) override {
#ifdef PYXORA_SOURCE_DIR
    std::vector<uint8_t> out = readBytes(std::string(PYXORA_SOURCE_DIR) + "/assets/" + path);
    if (!out.empty()) return out;
#endif
    return Platform::readFile(path);
  }
  std::string dataDir() const override { return g_dataDir; }
  void playAudio(const Sound& s, float volume) override {
    if (!s.pcm.empty()) {
      ++g_audioCalls;
      g_lastVolume = volume;
    }
  }
};

int g_fail = 0;
#define CHECK(c) do { if (!(c)) { std::fprintf(stderr, "ECHEC %s:%d : %s\n", __FILE__, __LINE__, #c); ++g_fail; } } while (0)

void resetScript() {
  g_frames = nullptr;
  g_frameIndex = 0;
  g_frameCount = 0;
  g_time = 0;
}

void testPngAndSheets() {
  resetScript();
  Pyxora g("test", 320, 240);
  Canvas img = g.loadImage("hero.png");
  CHECK(img.w() == 64);
  CHECK(img.h() == 16);
  CHECK((img.get(4, 1) >> 24) == 255);
  Canvas missing = g.loadImage("inexistant.png");
  CHECK(missing.w() == 0);
  SpriteSheet s = g.sheet("hero.png", 16, 16);
  CHECK(s.valid());
  CHECK(s.cols == 4);
  CHECK(s.rows == 1);
  CHECK(s.count == 4);
  CHECK(s.frameX(2) == 32);
  CHECK(s.frameY(0) == 0);
  SpriteSheet bad = g.sheet("hero.png", 0, 16);
  CHECK(!bad.valid());
}

void testAnimation() {
  resetScript();
  Pyxora g("test", 320, 240);
  Entity e = g.entity("hero.png", 10, 20);
  CHECK(e.image != nullptr);
  CHECK(e.w == 64 && e.h == 16);
  e.scale = 2;
  e.animate(16, 16, 4, 10);
  CHECK(e.sheet.count == 4);
  CHECK(e.frames.size() == 4);
  CHECK(e.w == 32 && e.h == 32);
  e.updateAnim(0.15f);
  CHECK(e.frame == 1);
  Animation a;
  a.sheet = e.sheet;
  a.frames = {0, 1, 2, 3};
  a.fps = 10;
  a.advance(0.25f);
  CHECK(a.frame() == 2);
  a.loop = false;
  a.advance(10.f);
  CHECK(a.frame() == 3);
  Entity missing = g.entity("absent.png", 0, 0);
  CHECK(missing.image != nullptr);
  CHECK(missing.w == 16 && missing.h == 16);
}

void testEntityProps() {
  Entity e;
  e.prop("vie", 100, 0, 100);
  e.prop("vitesse", 150, 60, 320);
  CHECK(e.props.size() == 2);
  Prop* p = e.findProp("vie");
  CHECK(p != nullptr);
  CHECK(p->value == 100 && p->lo == 0 && p->hi == 100);
  e.prop("vie", 42, 0, 100);
  CHECK(e.props.size() == 2);
  CHECK(e.findProp("vie")->value == 42);
  CHECK(e.findProp("absent") == nullptr);
  CHECK(std::fabs(e.findProp("vitesse")->value - 150) < 0.001f);
}

void testEntityCollisions() {
  Entity a; a.x = 0; a.y = 0; a.w = 10; a.h = 10;
  Entity b; b.x = 5; b.y = 5; b.w = 10; b.h = 10;
  Entity c; c.x = 20; c.y = 0; c.w = 10; c.h = 10;
  CHECK(a.hits(b));
  CHECK(!a.hits(c));
  b.active = false;
  CHECK(!a.hits(b));
}

void testTilemap() {
  resetScript();
  Pyxora g("test", 320, 240);
  std::vector<std::string> rows = {
      "....",
      "....",
      "..1.",
      "1111",
  };
  Tilemap m = g.tilemap("tiles.png", 16, rows, ".1");
  CHECK(m.cols == 4 && m.rows == 4 && m.tileSize == 16);
  CHECK(m.at(2, 2) == 0);
  CHECK(m.at(0, 0) == -1);
  CHECK(!m.solidCell(0, 0));
  CHECK(m.solidCell(2, 2));
  CHECK(m.solidCell(0, 3));
  CHECK(m.solidAt(35, 35));
  CHECK(!m.solidAt(4, 4));
  CHECK(m.pixelW() == 64 && m.pixelH() == 64);

  Entity fall; fall.x = 0; fall.y = 30; fall.w = 10; fall.h = 14; fall.vy = 100;
  bool hit = m.move(fall, 0.2f);
  CHECK(hit);
  CHECK(fall.grounded);
  CHECK(fall.y == 34);
  CHECK(fall.vy == 0);

  Entity walk; walk.x = 10; walk.y = 32; walk.w = 10; walk.h = 14; walk.vx = 200;
  hit = m.move(walk, 0.1f);
  CHECK(hit);
  CHECK(walk.x == 22);
  CHECK(walk.vx == 0);

  Entity air; air.x = 0; air.y = 0; air.w = 10; air.h = 10; air.vy = 10;
  CHECK(!m.move(air, 0.1f));
}

void testCamera() {
  Camera c;
  c.follow(100, 50, 320, 240, 1.f);
  CHECK(c.x == -60 && c.y == -70);
  c.clamp(0, 0, 100, 100);
  CHECK(c.x == 0 && c.y == 0);
  Entity e; e.x = 80; e.y = 40; e.w = 40; e.h = 20;
  Camera c2;
  c2.follow(e, 320, 240, 1.f);
  CHECK(c2.x == -60 && c2.y == -70);
}

void testUnifiedInputAndScenes() {
  resetScript();
  FrameScript frames[4];
  frames[0].keys[int(Key::Right)] = true;
  frames[0].keys[int(Key::Space)] = true;
  frames[1].touchCount = 2;
  frames[1].touches[0] = {0, 25, 168};   // croix gauche
  frames[1].touches[1] = {1, 258, 178};  // bouton A
  frames[2] = frames[1];
  frames[2].touches[0].y = 123;  // croix haut
  frames[2].touches[0].x = 72;
  frames[3].touchCount = 1;
  frames[3].touches[0] = {2, 184, 150};  // bouton B
  g_frames = frames;
  g_frameCount = 4;
  Pyxora g("test", 320, 240);
  g.touchControls(true);
  CHECK(g.touchControlsEnabled());
  int frame = 0;
  float ax[4] = {}, ay[4] = {};
  bool a0[4] = {}, ap0[4] = {}, a1[4] = {}, ap1[4] = {};
  std::string scene[4];

  g.scene("menu", [&](Pyxora& g) {
    ax[frame] = g.axisX();
    ay[frame] = g.axisY();
    a0[frame] = g.action(0);
    ap0[frame] = g.actionPressed(0);
    a1[frame] = g.action(1);
    ap1[frame] = g.actionPressed(1);
    scene[frame] = g.sceneName();
    if (frame == 0) g.go("jeu");
    if (++frame >= 4) g.quit();
  });
  g.scene("jeu", [&](Pyxora& g) {
    ax[frame] = g.axisX();
    ay[frame] = g.axisY();
    a0[frame] = g.action(0);
    ap0[frame] = g.actionPressed(0);
    a1[frame] = g.action(1);
    ap1[frame] = g.actionPressed(1);
    scene[frame] = g.sceneName();
    if (++frame >= 4) g.quit();
  });
  CHECK(g.sceneName() == "menu");
  g.run();

  CHECK(ax[0] == 1);
  CHECK(a0[0] && ap0[0]);
  CHECK(scene[0] == "menu");
  CHECK(scene[1] == "jeu");
  CHECK(ax[1] == -1 && ay[1] == 0);
  CHECK(a0[1] && ap0[1]);
  CHECK(ax[2] == 0 && ay[2] == -1);
  CHECK(a0[2] && !ap0[2]);
  CHECK(a1[3] && ap1[3]);
  CHECK(!a0[3]);
}

void testParticlesAndTween() {
  Particles p;
  p.burst(10, 20, 12, colors::yellow, 80, 0.5f, 3, 100);
  CHECK(p.list.size() == 12);
  CHECK(!p.empty());
  float x0 = p.list[0].x;
  p.update(0.1f);
  CHECK(p.list.size() == 12);
  CHECK(p.list[0].x != x0 || p.list[0].y != 20);
  p.update(1.f);
  CHECK(p.empty());

  float v = 0;
  Tween t;
  t.start(v, 10, 1.f, Ease::Linear);
  CHECK(!t.done);
  t.update(0.5f);
  CHECK(std::fabs(v - 5.f) < 0.001f);
  t.update(0.6f);
  CHECK(t.done);
  CHECK(std::fabs(v - 10.f) < 0.001f);
  float q = 0;
  t.start(q, 8, 1.f, Ease::QuadOut);
  t.update(0.5f);
  CHECK(std::fabs(q - 6.f) < 0.001f);
  float l = 0;
  t.start(l, 4, 0.5f, Ease::Linear, true);
  t.update(0.75f);
  CHECK(std::fabs(l - 2.f) < 0.001f);
  CHECK(!t.done);
}

void testSound() {
  resetScript();
  g_audioCalls = 0;
  g_lastVolume = 0;
  Pyxora g("test", 320, 240);
  Sound wav = g.loadSound("coin.wav");
  CHECK(wav.valid());
  CHECK(wav.rate == 22050);
  CHECK(wav.channels == 1);
  CHECK(wav.pcm.size() > 100);
  Sound tone = makeTone(440, 0.05f, 0.4f);
  CHECK(tone.valid());
  CHECK(tone.pcm.size() == 1102);
  g.play(wav, 0.5f);
  g.play(tone, 0.25f);
  CHECK(g_audioCalls == 2);
  CHECK(std::fabs(g_lastVolume - 0.25f) < 0.001f);
  Sound bad = loadWav({1, 2, 3});
  CHECK(!bad.valid());
}

void testSave() {
  resetScript();
  char dir[128];
  std::snprintf(dir, sizeof dir, "/tmp/opencode/pyxora_test_%d", int(getpid()));
  ::mkdir(dir, 0700);
  g_dataDir = dir;
  Pyxora g("test", 320, 240);
  std::string file = g.dataPath("save.pyx");
  std::remove(file.c_str());
  CHECK(g.loadInt("best", -1) == -1);
  g.saveInt("best", 42);
  g.saveInt("level", 3);
  CHECK(g.loadInt("best", -1) == 42);
  CHECK(g.loadInt("level", -1) == 3);
  g.saveInt("best", 99);
  CHECK(g.loadInt("best", -1) == 99);
  CHECK(g.loadInt("level", -1) == 3);
  CHECK(g.loadInt("absent", 7) == 7);
  std::string project = g.dataPath("project.pyx");
  CHECK(g.writeText(project, "S 1\nO 0\n"));
  CHECK(g.readText(project) == "S 1\nO 0\n");
  std::remove(project.c_str());
  std::remove(file.c_str());
  ::rmdir(dir);
  g_dataDir = "/tmp/opencode";
}

}  // namespace

namespace pyx {
std::unique_ptr<Platform> Platform::create(const char*, int, int) {
  return std::make_unique<FakePlatform>();
}
}  // namespace pyx

int main() {
  testPngAndSheets();
  testAnimation();
  testEntityProps();
  testEntityCollisions();
  testTilemap();
  testCamera();
  testUnifiedInputAndScenes();
  testParticlesAndTween();
  testSound();
  testSave();
  if (g_fail) {
    std::fprintf(stderr, "%d echec(s)\n", g_fail);
    return 1;
  }
  std::printf("Phase 2 : tests sans fenetre OK\n");
  return 0;
}
