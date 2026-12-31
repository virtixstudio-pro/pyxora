// Copyright (c) 2026 VIRTIX STUDIO. Tous droits reserves.
// Test sans fenetre de ZONE ROUGE 3D : arene, deplacement ecran, visee,
// tir, esquive, rechargement, vagues, degats, pause, mort et rendu.
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <memory>
#include <string>
#include <sys/stat.h>
#include <vector>

#include "gpx/shooter3d.hpp"

namespace {
int g_fail = 0;
#define CHECK(c) do { if (!(c)) { std::fprintf(stderr, "ECHEC %s:%d : %s\n", __FILE__, __LINE__, #c); ++g_fail; } } while (0)

class HeadlessPlatform : public pyx::Platform {
 public:
  std::string dataDir() const override { return "/tmp/opencode/shooter_test"; }
  double time() const override { return 0.0; }
  void poll(pyx::Input&) override {}
  void present(const pyx::Canvas&) override {}
};
}  // namespace

std::unique_ptr<pyx::Platform> pyx::Platform::create(const char*, int, int) {
  return std::make_unique<HeadlessPlatform>();
}

int main() {
  mkdir("/tmp/opencode", 0755);
  mkdir("/tmp/opencode/shooter_test", 0755);
  std::remove("/tmp/opencode/shooter_test/zone_rouge_3d_best.txt");
  pyx::Pyxora g("shooter3d", 960, 540);
  pyx::Canvas canvas(960, 540);
  pyx::Game& game = g;
  game.start(canvas);
  pyx::Settings st;
  st.quality = 1;
  st.internalRes = 0;
  st.dynamicRes = false;
  st.shadows = true;
  st.effects = true;
  st.textures = true;
  st.engine3d = 1;
  st.showFps = false;

  pyx::Input in;
  gpx3d::Shooter3D sh;
  gpx3d::Shooter3D* active = &sh;
  g.scene("shooter", [&](pyx::Pyxora& gg) { if (active) active->update(gg, 1.f / 60.f, st); });
  auto step = [&](int frames) {
    for (int i = 0; i < frames; ++i) {
      game.update(1.f / 60.f, in);
      in.endFrame();
    }
  };
  auto clickAt = [&](float x, float y) {
    in.mx = int(x);
    in.my = int(y);
    in.mouse[0] = true;
    step(1);
    in.mouse[0] = false;
    step(1);
  };
  auto nonUniform = [&]() {
    uint32_t first = canvas.get(0, 0);
    int diff = 0;
    for (int y = 0; y < 540; y += 6)
      for (int x = 0; x < 960; x += 6)
        if (canvas.get(x, y) != first) ++diff;
    return diff;
  };
  auto clearField = [&]() {
    sh.enemies.clear();
    sh.bullets.clear();
    sh.pickups.clear();
    sh.spawnRemaining = 1;
    sh.spawnTimer = 999.f;
    sh.waveCleared = false;
    sh.invuln = 0.f;
    sh.phase = gpx3::ShooterPhase::Play;
  };

  // ---------------------------------------------------------------- titre
  sh.init();
  step(1);
  CHECK(sh.inited);
  CHECK(std::string(gpx3::secteur::kAuteur) == "Virtix Studio Coding");
  CHECK(sh.phase == gpx3::ShooterPhase::Title);
  CHECK(sh.obstacles.size() >= 25);
  CHECK(sh.enemies.size() == 3);
  sh.render(g, st, 0.5f);
  CHECK(sh.lastBackend == 0);
  CHECK(nonUniform() > 200);

  // Etanonnage logiciel du moteur (contraste/saturation/vignette/grain).
  {
    gpx3d::Renderer tr{16, 16};
    tr.resize(16, 16);
    for (auto& c : tr.color) c = 0xFFC8C8C8u;
    tr.contrast = 1.4f;
    tr.applyGrade();
    CHECK(tr.color[0] != 0xFFC8C8C8u);
    CHECK(((tr.color[0] >> 16) & 255) > 200u);
  }

  // ------------------------------------------------ deplacement ecran
  sh.startNewGame(4242u);
  CHECK(sh.phase == gpx3::ShooterPhase::Play);
  CHECK(sh.enemies.empty());
  CHECK(sh.enemiesLeft() == sh.waveCount(1));
  clearField();
  sh.playerX = 0.f; sh.playerZ = 5.0f;
  sh.prevPlayerX = 0.f; sh.prevPlayerZ = 5.0f;
  sh.hp = 100;
  float sx0 = sh.playerX, sz0 = sh.playerZ;
  in.cur[int(pyx::Key::Right)] = true;
  step(20);
  in.cur[int(pyx::Key::Right)] = false;
  step(1);
  CHECK(sh.playerX > sx0 + 0.8f);
  CHECK(std::fabs(sh.playerZ - sz0) < 0.15f);
  float sx1 = sh.playerX, sz1 = sh.playerZ;
  in.cur[int(pyx::Key::Up)] = true;
  step(20);
  in.cur[int(pyx::Key::Up)] = false;
  step(1);
  CHECK(sh.playerZ < sz1 - 0.8f);
  CHECK(std::fabs(sh.playerX - sx1) < 0.15f);

  // Visee souris : le centre vise le joueur, la droite vise a droite.
  float gx = 0.f, gz = 0.f;
  CHECK(sh.screenToGround(480.f, 270.f, 960, 540, gx, gz));
  CHECK(std::fabs(gx - sh.playerX) < 0.6f);
  CHECK(std::fabs(gz - sh.playerZ) < 0.8f);
  CHECK(sh.screenToGround(760.f, 270.f, 960, 540, gx, gz));
  CHECK(gx > sh.playerX + 1.f);

  // ---------------------------------------------- auto-verrouillage tactile
  clearField();
  sh.playerX = 0.f; sh.playerZ = 4.f;
  sh.prevPlayerX = 0.f; sh.prevPlayerZ = 4.f;
  sh.playerYaw = 3.14159265f;
  g.touchPad(true);
  {
    gpx3d::Shooter3D::Enemy e;
    e.kind = 0;
    e.pos = e.prevPos = {3.0f, 0.f, 4.0f};
    e.hp = e.maxHp = 40;
    e.speed = 0.f;
    e.radius = 0.38f;
    e.attackCd = 999.f;
    e.alive = true;
    sh.enemies.push_back(e);
  }
  step(10);
  CHECK(sh.autoAim);
  CHECK(std::fabs(sh.aimX - 3.0f) < 0.2f);
  CHECK(std::fabs(sh.aimZ - 4.0f) < 0.2f);

  // ------------------------------------------------------------ tir et kill
  sh.playerX = 0.f; sh.playerZ = 4.f;
  sh.prevPlayerX = 0.f; sh.prevPlayerZ = 4.f;
  sh.playerYaw = 0.f;
  sh.prevPlayerYaw = 0.f;
  sh.enemies[0].pos = sh.enemies[0].prevPos = {0.f, 0.f, 5.5f};
  sh.enemies[0].hp = 40;
  sh.enemies[0].speed = 0.f;
  sh.enemies[0].attackCd = 999.f;
  g.touchPad(true);
  int ammo0 = sh.ammo;
  int score0 = sh.score;
  in.cur[int(pyx::Key::Space)] = true;
  step(25);
  in.cur[int(pyx::Key::Space)] = false;
  step(1);
  CHECK(sh.ammo < ammo0);
  CHECK(sh.kills >= 1);
  CHECK(sh.score > score0);
  CHECK(sh.combo >= 2);
  CHECK(sh.enemies.empty() || !sh.enemies[0].alive);
  g.touchPad(false);

  // -------------------------------------------------------------- esquive
  clearField();
  sh.playerX = 0.f; sh.playerZ = 5.f;
  sh.prevPlayerX = 0.f; sh.prevPlayerZ = 5.f;
  sh.dashCd = 0.f;
  sh.dashT = 0.f;
  in.cur[int(pyx::Key::D)] = true;
  in.cur[int(pyx::Key::X)] = true;
  step(1);
  in.cur[int(pyx::Key::X)] = false;
  CHECK(sh.dashT > 0.f || sh.playerX > 0.2f);
  step(10);
  in.cur[int(pyx::Key::D)] = false;
  step(1);
  CHECK(sh.dashCd > 0.f);

  // --------------------------------------------------------- rechargement
  clearField();
  sh.playerX = 0.f; sh.playerZ = 5.f;
  sh.ammo = 4;
  sh.reloadT = 0.f;
  in.cur[int(pyx::Key::R)] = true;
  step(1);
  in.cur[int(pyx::Key::R)] = false;
  step(1);
  CHECK(sh.reloadT > 0.f);
  step(80);
  CHECK(sh.ammo == sh.magSize);
  CHECK(sh.reloadT <= 0.f);

  // ---------------------------------------------------- degats et mort
  clearField();
  sh.playerX = 0.f; sh.playerZ = 5.f;
  sh.prevPlayerX = 0.f; sh.prevPlayerZ = 5.f;
  sh.hp = 20;
  sh.invuln = 0.f;
  {
    gpx3d::Shooter3D::Bullet b;
    b.pos = {sh.playerX, 1.2f, sh.playerZ - 1.0f};
    b.dx = 0.f; b.dz = 1.f; b.speed = 9.5f; b.life = 2.f; b.damage = 12; b.alive = true;
    sh.bullets.push_back(b);
  }
  step(15);
  CHECK(sh.hp == 8);
  CHECK(sh.hurtFlash >= 0.f);
  sh.invuln = 0.f;
  {
    gpx3d::Shooter3D::Bullet b;
    b.pos = {sh.playerX, 1.2f, sh.playerZ - 1.0f};
    b.dx = 0.f; b.dz = 1.f; b.speed = 9.5f; b.life = 2.f; b.damage = 20; b.alive = true;
    sh.bullets.push_back(b);
  }
  step(15);
  CHECK(sh.phase == gpx3::ShooterPhase::Dead);
  CHECK(sh.hp == 0);
  CHECK(sh.best >= sh.score);
  sh.render(g, st, 0.5f);
  CHECK(nonUniform() > 150);

  // ---------------------------------------------------------- pause / reprise
  {
    int n = 0;
    const gpx3d::Shooter3D::Btn* db = gpx3d::Shooter3D::deadButtons(n);
    clickAt(db[0].r.x + db[0].r.w * 0.5f, db[0].r.y + db[0].r.h * 0.5f);
  }
  CHECK(sh.phase == gpx3::ShooterPhase::Play);
  clearField();
  in.cur[int(pyx::Key::P)] = true;
  step(1);
  in.cur[int(pyx::Key::P)] = false;
  step(1);
  CHECK(sh.phase == gpx3::ShooterPhase::Pause);
  sh.render(g, st, 0.5f);
  {
    int n = 0;
    const gpx3d::Shooter3D::Btn* pb = gpx3d::Shooter3D::pauseButtons(n);
    clickAt(pb[0].r.x + pb[0].r.w * 0.5f, pb[0].r.y + pb[0].r.h * 0.5f);
  }
  CHECK(sh.phase == gpx3::ShooterPhase::Play);

  // ------------------------------------------------------- vagues d'ennemis
  clearField();
  sh.spawnRemaining = 0;
  sh.enemies.clear();
  sh.wave = 1;
  sh.waveCleared = false;
  sh.waveGap = 0.f;
  sh.hp = 50;
  step(2);
  CHECK(sh.waveCleared);
  step(160);
  CHECK(sh.wave == 2);
  CHECK(sh.spawnRemaining > 0 || !sh.enemies.empty());

  // ----------------------------------------------------------- accueil / aide
  sh.openTitle();
  CHECK(sh.phase == gpx3::ShooterPhase::Title);
  {
    int n = 0;
    const gpx3d::Shooter3D::Btn* tb = gpx3d::Shooter3D::titleButtons(n);
    clickAt(tb[1].r.x + tb[1].r.w * 0.5f, tb[1].r.y + tb[1].r.h * 0.5f);
  }
  CHECK(sh.phase == gpx3::ShooterPhase::Help);
  sh.render(g, st, 0.5f);
  CHECK(nonUniform() > 150);
  {
    int n = 0;
    const gpx3d::Shooter3D::Btn* hb = gpx3d::Shooter3D::helpButtons(n);
    clickAt(hb[0].r.x + hb[0].r.w * 0.5f, hb[0].r.y + hb[0].r.h * 0.5f);
  }
  CHECK(sh.phase == gpx3::ShooterPhase::Title);
  {
    int n = 0;
    const gpx3d::Shooter3D::Btn* tb = gpx3d::Shooter3D::titleButtons(n);
    clickAt(tb[2].r.x + tb[2].r.w * 0.5f, tb[2].r.y + tb[2].r.h * 0.5f);
  }
  CHECK(sh.phase == gpx3::ShooterPhase::Fiche);
  sh.render(g, st, 0.5f);
  CHECK(nonUniform() > 150);
  {
    int n = 0;
    const gpx3d::Shooter3D::Btn* fb = gpx3d::Shooter3D::ficheButtons(n);
    clickAt(fb[0].r.x + fb[0].r.w * 0.5f, fb[0].r.y + fb[0].r.h * 0.5f);
  }
  CHECK(sh.phase == gpx3::ShooterPhase::Title);
  {
    int n = 0;
    const gpx3d::Shooter3D::Btn* tb = gpx3d::Shooter3D::titleButtons(n);
    clickAt(tb[3].r.x + tb[3].r.w * 0.5f, tb[3].r.y + tb[3].r.h * 0.5f);
  }
  CHECK(sh.consumeExit());
  CHECK(!sh.consumeExit());

  // ------------------------------------------------- chemin Vulkan / repli
  active = nullptr;
  gpx3d::Shooter3D v;
  v.init();
  st.engine3d = 2;
  v.render(g, st, 0.5f);
  if (std::getenv("EXPECT_VULKAN")) CHECK(v.lastBackend == 10);
  else CHECK(v.lastBackend == 0 || v.lastBackend == 10);
  CHECK(nonUniform() > 150);

  if (g_fail) {
    std::fprintf(stderr, "%d echec(s)\n", g_fail);
    return 1;
  }
  std::printf("test_shooter3d OK\n");
  return 0;
}
