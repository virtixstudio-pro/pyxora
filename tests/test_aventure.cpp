// Copyright (c) 2026 VIRTIX STUDIO. Tous droits réservés.
// Test sans fenetre de LISIERE NOIRE : generation procedurale deterministe,
// deplacement, combat, objectifs, inventaire, cinematique, menus et rendu.
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <memory>
#include <vector>

#include "gpx/aventure.hpp"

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
  pyx::Pyxora g("aventure", 960, 540);
  pyx::Canvas canvas(960, 540);
  pyx::Game& game = g;
  game.start(canvas);
  pyx::Settings st;
  st.quality = 1;
  st.internalRes = 0;  // 640x360 pour un test rapide
  st.dynamicRes = false;
  st.shadows = true;
  st.effects = true;
  st.textures = true;
  st.engine3d = 1;  // logiciel force pour le test principal
  st.showFps = false;

  pyx::Input in;
  gpx3d::Aventure3D av;
  gpx3d::Aventure3D* active = &av;
  g.scene("aventure", [&](pyx::Pyxora& gg) {
    if (active) active->update(gg, 1.f / 60.f, st);
  });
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
  auto pressKey = [&](pyx::Key k) {
    in.cur[int(k)] = true;
    step(1);
    in.cur[int(k)] = false;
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

  // ---------------------------------------------------------------- titre
  av.init();
  step(1);  // amorce la boucle Pyxora (entree clavier/souris)
  CHECK(av.inited);
  CHECK(av.phase == gpx3::AventurePhase::Title);
  CHECK(std::string(gpx3::lisiere::kAuteur) == "Virtix Studio Coding");
  CHECK(av.trees.size() >= 55);
  CHECK(av.rocks.size() >= 8);
  CHECK(av.bushes.size() >= 8);
  CHECK(av.monoliths.size() == 5);
  CHECK(av.enemies.size() >= 3);
  av.render(g, st, 0.5f);
  CHECK(av.lastBackend == 0);
  CHECK(nonUniform() > 200);

  // ------------------------------------------------- generation deterministe
  gpx3d::Aventure3D d1, d2;
  d1.init();
  d1.startNewGame(4242u);
  d2.init();
  d2.startNewGame(4242u);
  CHECK(d1.phase == gpx3::AventurePhase::Intro);
  CHECK(d1.trees.size() == d2.trees.size());
  CHECK(d1.enemies.size() == d2.enemies.size());
  CHECK(d1.nodes.size() == d2.nodes.size());
  CHECK(d1.mission.type == d2.mission.type);
  CHECK(d1.mission.title == d2.mission.title);
  CHECK(std::fabs(d1.shrinePos.x - d2.shrinePos.x) < 1e-4f);
  CHECK(std::fabs(d1.trees[0].x - d2.trees[0].x) < 1e-4f);
  if (!d1.trees.empty() && !d1.enemies.empty()) {
    CHECK(d1.trees[0].tint == d2.trees[0].tint);
    CHECK(std::fabs(d1.enemies[0].home.z - d2.enemies[0].home.z) < 1e-4f);
  }
  d2.startNewGame(99u);
  CHECK(d2.trees.size() != d1.trees.size() ||
        std::fabs(d2.trees[0].x - d1.trees[0].x) > 1e-4f);
  d1.finishCine();
  CHECK(d1.phase == gpx3::AventurePhase::Play);

  // --------------------------------------------------- clic titre -> intro
  {
    int bn = 0;
    const gpx3d::Aventure3D::Btn* tb = gpx3d::Aventure3D::titleButtons(bn);
    clickAt(tb[0].r.x + tb[0].r.w * 0.5f, tb[0].r.y + tb[0].r.h * 0.5f);
  }
  CHECK(av.phase == gpx3::AventurePhase::Intro);
  CHECK(av.trees.size() >= 55);
  // La cinematique se saute apres 0,8 s.
  step(60);
  CHECK(av.phase == gpx3::AventurePhase::Intro);
  av.render(g, st, 0.5f);
  CHECK(nonUniform() > 200);
  in.cur[int(pyx::Key::Space)] = true;
  step(1);
  in.cur[int(pyx::Key::Space)] = false;
  step(1);
  CHECK(av.phase == gpx3::AventurePhase::Play);
  av.render(g, st, 0.5f);
  CHECK(av.lastBackend == 0);
  CHECK(nonUniform() > 200);

  // ------------------------------------------------------- partie de test
  gpx3d::Aventure3D& t = av;
  CHECK(t.items[int(gpx3::AventureItem::WatcherAxe)] == 1);
  CHECK(t.items[int(gpx3::AventureItem::MoonBerry)] == 2);

  // Deplacement avant + hauteur du terrain.
  float startX = t.playerX, startZ = t.playerZ;
  in.cur[int(pyx::Key::W)] = true;
  step(30);
  in.cur[int(pyx::Key::W)] = false;
  step(1);
  CHECK(std::fabs(t.playerX - startX) < 0.05f);
  CHECK(t.playerZ > startZ + 0.8f);
  CHECK(std::fabs(t.playerY - t.terrainHeight(t.playerX, t.playerZ)) < 0.02f);
  CHECK(t.animPhase > 0.f);

  // Coup de hache sur un cristal corrompu place devant le joueur.
  t.playerX = 0.f;
  t.playerZ = 0.f;
  t.playerY = t.terrainHeight(0.f, 0.f);
  t.playerYaw = 0.f;
  t.camYaw = 0.f;
  t.prevPlayerX = t.playerX;
  t.prevPlayerY = t.playerY;
  t.prevPlayerZ = t.playerZ;
  t.prevPlayerYaw = t.playerYaw;
  t.prevCamYaw = t.camYaw;
  for (auto& e : t.enemies) e.alive = false;
  t.mission.type = gpx3::AventureMission::Purify;
  t.mission.target = 1;
  t.missionDone = false;
  t.missionBannerT = 0.f;
  t.kills = 0;
  t.nodes.clear();
  {
    gpx3d::Aventure3D::ObjNode nd;
    nd.pos = {t.playerX, t.playerY, t.playerZ + 2.0f};
    nd.done = false;
    nd.kind = 0;
    t.nodes.push_back(nd);
  }
  int amberBefore = t.items[int(gpx3::AventureItem::Amber)];
  int berriesBefore = t.items[int(gpx3::AventureItem::MoonBerry)];
  in.cur[int(pyx::Key::Space)] = true;
  step(1);
  in.cur[int(pyx::Key::Space)] = false;
  step(18);
  CHECK(t.nodes.size() == 1 && t.nodes[0].done);
  CHECK(t.items[int(gpx3::AventureItem::Amber)] >= amberBefore + 4);
  CHECK(t.items[int(gpx3::AventureItem::MoonBerry)] == berriesBefore + 1);
  CHECK(t.missionDone);
  // Le bandeau de fin de mission enchaine sur la mission suivante.
  step(250);
  CHECK(t.missionIndex == 1);
  CHECK(t.missionDone == false);
  CHECK(t.kills == 0);
  CHECK(t.items[int(gpx3::AventureItem::Amber)] >= amberBefore + 4);

  // Elimination d'un gardien d'ecorce.
  for (auto& e : t.enemies) e.alive = false;
  CHECK(!t.enemies.empty());
  t.nodes.clear();
  {
    auto& e = t.enemies[0];
    e.alive = true;
    e.hp = 6;
    e.maxHp = 60;
    e.aggro = true;
    e.attackCd = 5.f;
    e.windup = 0.f;
    e.deathT = 0.f;
    e.pos = {t.playerX, t.playerY, t.playerZ + 1.9f};
    e.prevPos = e.pos;
    e.home = e.pos;
  }
  t.mission.type = gpx3::AventureMission::Hunt;
  t.mission.target = 1;
  t.missionDone = false;
  t.missionBannerT = 0.f;
  t.kills = 0;
  int amberBeforeEnemy = t.items[int(gpx3::AventureItem::Amber)];
  step(40);  // laisse le cooldown d'attaque se terminer
  in.cur[int(pyx::Key::Space)] = true;
  step(1);
  in.cur[int(pyx::Key::Space)] = false;
  step(20);
  CHECK(!t.enemies[0].alive);
  CHECK(t.kills >= 1);
  CHECK(t.items[int(gpx3::AventureItem::Amber)] > amberBeforeEnemy);
  CHECK(t.missionDone);
  t.missionDone = false;
  t.missionBannerT = 0.f;
  t.kills = 0;
  for (auto& e : t.enemies) e.alive = false;

  // Esquive : consomme de l'endurance et declenche l'invulnerabilite.
  t.hp = t.maxHp;
  t.stamina = t.maxStamina;
  t.dodgeCd = 0.f;
  t.dodgeT = 0.f;
  t.invuln = 0.f;
  in.cur[int(pyx::Key::X)] = true;
  step(1);
  in.cur[int(pyx::Key::X)] = false;
  step(1);
  CHECK(t.stamina < t.maxStamina);
  CHECK(t.dodgeT > 0.f || t.dodgeCd > 0.f);
  CHECK(t.invuln > 0.f);
  step(30);
  CHECK(t.dodgeT <= 0.f);

  // ------------------------------------------------------------ inventaire
  for (auto& e : t.enemies) e.alive = false;
  for (int i = 0; i < int(gpx3::AventureItem::Count); ++i) t.items[i] = 0;
  t.items[int(gpx3::AventureItem::MoonBerry)] = 2;
  t.items[int(gpx3::AventureItem::WatcherAxe)] = 1;
  t.items[int(gpx3::AventureItem::SapBlade)] = 1;
  t.equippedWeapon = gpx3::AventureItem::WatcherAxe;
  t.equippedArmor = -1;
  t.hp = 40.f;
  t.invuln = 2.f;
  t.missionDone = false;
  t.missionBannerT = 0.f;
  t.nodes.clear();
  t.phase = gpx3::AventurePhase::Play;
  pressKey(pyx::Key::E);
  CHECK(t.phase == gpx3::AventurePhase::Inventory);
  CHECK(t.invSelected == 0);
  // Consommer une baie de lune : +35 vie.
  {
    gpx3d::Aventure3D::RectF ar = gpx3d::Aventure3D::invActionRect();
    clickAt(ar.x + ar.w * 0.5f, ar.y + ar.h * 0.5f);
  }
  CHECK(t.invuln > 0.f);
  CHECK(t.hp > 74.f && t.hp < 76.f);
  CHECK(t.items[int(gpx3::AventureItem::MoonBerry)] == 1);
  // Equiper la lame de seve (slot 2).
  {
    gpx3d::Aventure3D::RectF sr = gpx3d::Aventure3D::invSlotRect(2);
    clickAt(sr.x + sr.w * 0.5f, sr.y + sr.h * 0.5f);
  }
  CHECK(t.invSelected == 2);
  {
    gpx3d::Aventure3D::RectF ar = gpx3d::Aventure3D::invActionRect();
    clickAt(ar.x + ar.w * 0.5f, ar.y + ar.h * 0.5f);
  }
  CHECK(t.equippedWeapon == gpx3::AventureItem::SapBlade);
  CHECK(t.weaponDamage() == 40);
  // Revenir a la hache (slot 1).
  {
    gpx3d::Aventure3D::RectF sr = gpx3d::Aventure3D::invSlotRect(1);
    clickAt(sr.x + sr.w * 0.5f, sr.y + sr.h * 0.5f);
  }
  {
    gpx3d::Aventure3D::RectF ar = gpx3d::Aventure3D::invActionRect();
    clickAt(ar.x + ar.w * 0.5f, ar.y + ar.h * 0.5f);
  }
  CHECK(t.equippedWeapon == gpx3::AventureItem::WatcherAxe);
  CHECK(t.weaponDamage() == 28);
  // Rendu de l'inventaire.
  t.render(g, st, 0.5f);
  CHECK(nonUniform() > 200);
  {
    gpx3d::Aventure3D::RectF rr = gpx3d::Aventure3D::invReturnRect();
    clickAt(rr.x + rr.w * 0.5f, rr.y + rr.h * 0.5f);
  }
  CHECK(t.phase == gpx3::AventurePhase::Play);

  // ----------------------------------------------------------- pause et cine
  pressKey(pyx::Key::P);
  CHECK(t.phase == gpx3::AventurePhase::Pause);
  t.render(g, st, 0.5f);
  CHECK(nonUniform() > 200);
  {
    int bn = 0;
    const gpx3d::Aventure3D::Btn* pb = gpx3d::Aventure3D::pauseButtons(bn);
    clickAt(pb[0].r.x + pb[0].r.w * 0.5f, pb[0].r.y + pb[0].r.h * 0.5f);
  }
  CHECK(t.phase == gpx3::AventurePhase::Play);
  pressKey(pyx::Key::P);
  CHECK(t.phase == gpx3::AventurePhase::Pause);
  {
    int bn = 0;
    const gpx3d::Aventure3D::Btn* pb = gpx3d::Aventure3D::pauseButtons(bn);
    clickAt(pb[2].r.x + pb[2].r.w * 0.5f, pb[2].r.y + pb[2].r.h * 0.5f);
  }
  CHECK(t.phase == gpx3::AventurePhase::Intro);
  step(60);
  in.cur[int(pyx::Key::Space)] = true;
  step(1);
  in.cur[int(pyx::Key::Space)] = false;
  step(1);
  CHECK(t.phase == gpx3::AventurePhase::Pause);
  {
    int bn = 0;
    const gpx3d::Aventure3D::Btn* pb = gpx3d::Aventure3D::pauseButtons(bn);
    clickAt(pb[4].r.x + pb[4].r.w * 0.5f, pb[4].r.y + pb[4].r.h * 0.5f);
  }
  CHECK(t.phase == gpx3::AventurePhase::Title);

  // ------------------------------------------------------- mort et reessai
  t.startNewGame(999u);
  t.finishCine();
  for (size_t i = 1; i < t.enemies.size(); ++i) t.enemies[i].alive = false;
  {
    auto& e = t.enemies[0];
    e.alive = true;
    e.hp = 999;
    e.maxHp = 999;
    e.damage = 45;
    e.speed = 0.1f;
    e.aggro = true;
    e.attackCd = 0.f;
    e.windup = 0.f;
    e.pos = {t.playerX, t.playerY, t.playerZ + 1.6f};
    e.prevPos = e.pos;
    e.home = e.pos;
  }
  t.hp = 30.f;
  t.invuln = 0.f;
  t.missionDone = false;
  step(90);
  CHECK(t.phase == gpx3::AventurePhase::Dead);
  CHECK(t.hp <= 0.f);
  t.render(g, st, 0.5f);
  CHECK(nonUniform() > 200);
  {
    int bn = 0;
    const gpx3d::Aventure3D::Btn* db = gpx3d::Aventure3D::deadButtons(bn);
    clickAt(db[0].r.x + db[0].r.w * 0.5f, db[0].r.y + db[0].r.h * 0.5f);
  }
  CHECK(t.phase == gpx3::AventurePhase::Play);
  CHECK(t.hp == t.maxHp);

  // ------------------------------------------- sanctuaire et victoire finale
  t.phase = gpx3::AventurePhase::Play;
  t.mission.type = gpx3::AventureMission::Reach;
  t.mission.target = 1;
  t.missionDone = false;
  t.missionBannerT = 0.f;
  t.missionIndex = gpx3::lisiere::kMissions - 1;
  for (auto& e : t.enemies) e.alive = false;
  t.playerX = t.shrinePos.x;
  t.playerZ = t.shrinePos.z;
  t.playerY = t.terrainHeight(t.playerX, t.playerZ);
  t.prevPlayerX = t.playerX;
  t.prevPlayerZ = t.playerZ;
  t.prevPlayerY = t.playerY;
  step(2);
  CHECK(t.objectiveProgress() == 1);
  CHECK(t.missionDone);
  t.render(g, st, 0.5f);  // bandeau de fin de mission
  CHECK(nonUniform() > 200);
  step(300);
  CHECK(t.phase == gpx3::AventurePhase::Victory);
  t.render(g, st, 0.5f);
  CHECK(nonUniform() > 200);
  {
    int bn = 0;
    const gpx3d::Aventure3D::Btn* vb = gpx3d::Aventure3D::victoryButtons(bn);
    clickAt(vb[1].r.x + vb[1].r.w * 0.5f, vb[1].r.y + vb[1].r.h * 0.5f);
  }
  CHECK(t.phase == gpx3::AventurePhase::Title);

  // ------------------------------------------------------- aide et quitter
  {
    int bn = 0;
    const gpx3d::Aventure3D::Btn* tb = gpx3d::Aventure3D::titleButtons(bn);
    clickAt(tb[2].r.x + tb[2].r.w * 0.5f, tb[2].r.y + tb[2].r.h * 0.5f);
  }
  CHECK(t.phase == gpx3::AventurePhase::Help);
  t.render(g, st, 0.5f);
  CHECK(nonUniform() > 200);
  {
    int bn = 0;
    const gpx3d::Aventure3D::Btn* hb = gpx3d::Aventure3D::helpButtons(bn);
    clickAt(hb[0].r.x + hb[0].r.w * 0.5f, hb[0].r.y + hb[0].r.h * 0.5f);
  }
  CHECK(t.phase == gpx3::AventurePhase::Title);
  {
    int bn = 0;
    const gpx3d::Aventure3D::Btn* tb = gpx3d::Aventure3D::titleButtons(bn);
    clickAt(tb[3].r.x + tb[3].r.w * 0.5f, tb[3].r.y + tb[3].r.h * 0.5f);
  }
  CHECK(t.phase == gpx3::AventurePhase::Fiche);
  t.render(g, st, 0.5f);
  CHECK(nonUniform() > 200);
  {
    int bn = 0;
    const gpx3d::Aventure3D::Btn* fb = gpx3d::Aventure3D::ficheButtons(bn);
    clickAt(fb[0].r.x + fb[0].r.w * 0.5f, fb[0].r.y + fb[0].r.h * 0.5f);
  }
  CHECK(t.phase == gpx3::AventurePhase::Title);
  {
    int bn = 0;
    const gpx3d::Aventure3D::Btn* tb = gpx3d::Aventure3D::titleButtons(bn);
    clickAt(tb[4].r.x + tb[4].r.w * 0.5f, tb[4].r.y + tb[4].r.h * 0.5f);
  }
  CHECK(t.consumeExit());
  CHECK(!t.consumeExit());

  // ------------------------------------------------- chemin Vulkan / repli
  active = nullptr;
  gpx3d::Aventure3D v;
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
  std::printf("LISIERE NOIRE : generation, combat, missions, inventaire, menus, rendu OK\n");
  return 0;
}
