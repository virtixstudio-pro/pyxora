// Copyright (c) 2026 VIRTIX STUDIO. Tous droits réservés.
// LISIERE NOIRE : aventure 3D native GPX. Foret et missions procedurales,
// ennemis, cinematique, inventaire, menus, rendu Vulkan / GLES / logiciel.
#pragma once

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <ctime>
#include <string>
#include <vector>

#include "gpx/audio.hpp"
#include "gpx/gpu3d.hpp"
#include "gpx/render3d.hpp"
#include "gpx/vulkan3d.hpp"
#include "pyxora.hpp"
#include "pyxora_settings.hpp"

namespace gpx3 {

namespace lisiere {
constexpr const char* kTitre = "LISIERE NOIRE";
constexpr const char* kSousTitre = "LES VEILLEURS DE NOIRVEINE";
constexpr const char* kAuteur = "Virtix Studio Coding";
constexpr int kMissions = 5;
}  // namespace lisiere

enum class AventurePhase { Title, Help, Fiche, Intro, Play, Pause, Inventory, Dead, Victory };
enum class AventureMission { Purify, Hunt, Reach, Harvest };
enum class AventureItem {
  Amber = 0, MoonBerry, DarkBark, EmberShard, WatcherAxe, MossArmor, SapBlade, Count
};

struct AventureItemDef {
  AventureItem id;
  const char* name;
  const char* court;
  const char* desc;
  int type;  // 0 matiere, 1 consommable, 2 arme, 3 armure
};

struct AventureRng {
  uint32_t s = 1;
  void seed(uint32_t v) { s = v ? v : 0x9E3779B9u; }
  uint32_t next() {
    s ^= s << 13;
    s ^= s >> 17;
    s ^= s << 5;
    return s;
  }
  float unit() { return float(next() >> 8) * (1.f / 16777215.f); }
  float range(float a, float b) { return a + (b - a) * unit(); }
  int irange(int a, int b) {
    if (b <= a) return a;
    return a + int(next() % uint32_t(b - a + 1));
  }
};

namespace lisiere_ui {
const pyx::Color bg = pyx::rgb(8, 10, 12);
const pyx::Color panel = pyx::rgb(13, 16, 19, 232);
const pyx::Color surface = pyx::rgb(22, 26, 30, 240);
const pyx::Color surface2 = pyx::rgb(31, 36, 41, 246);
const pyx::Color surface3 = pyx::rgb(40, 45, 49, 250);
const pyx::Color line = pyx::rgb(56, 62, 66);
const pyx::Color text = pyx::rgb(234, 236, 232);
const pyx::Color dim = pyx::rgb(148, 154, 152);
const pyx::Color accent = pyx::rgb(226, 170, 86);
const pyx::Color accentDim = pyx::rgb(92, 70, 40);
const pyx::Color ink = pyx::rgb(20, 16, 10);
const pyx::Color danger = pyx::rgb(210, 88, 74);
const pyx::Color ok = pyx::rgb(120, 186, 144);
const pyx::Color moon = pyx::rgb(176, 214, 204);
}  // namespace lisiere_ui
}  // namespace gpx3

namespace gpx3d {
using namespace gpx3;

class Aventure3D {
 public:
  struct RectF {
    float x = 0, y = 0, w = 0, h = 0;
    bool has(float px, float py) const {
      return px >= x && px <= x + w && py >= y && py <= y + h;
    }
  };
  struct Btn {
    RectF r;
    const char* label;
    bool primary;
  };
  struct WorldObj {
    float x = 0, z = 0, scale = 1, rot = 0;
    uint32_t tint = 0xFFFFFFFFu;
    bool dead = false;
  };
  struct ObjNode {
    Vec3 pos;
    bool done = false;
    int kind = 0;  // 0 cristal corrompu, 1 baie de lune
  };
  struct EnemyNpc {
    Vec3 pos, home, prevPos;
    float yaw = 0, prevYaw = 0;
    int hp = 60, maxHp = 60, damage = 10;
    float speed = 2.4f;
    float attackCd = 0, windup = 0, hitFlash = 0;
    bool alive = true, aggro = false;
    float deathT = 0;
  };
  struct Mission {
    AventureMission type = AventureMission::Hunt;
    std::string title, brief;
    int target = 1;
    int rewardAmber = 3;
    bool rewardArmor = false, rewardBlade = false;
  };

  // ------------------------------------------------------------ etat public
  AventurePhase phase = AventurePhase::Title;
  bool inited = false;
  bool exitReq = false;
  uint32_t runSeed = 0, worldSeed = 0;
  int missionIndex = 0;
  Mission mission;
  int kills = 0, totalKills = 0, amberCollected = 0;
  float totalTime = 0.f;

  // Joueur
  float playerX = 0, playerZ = 0, playerY = 0;
  float prevPlayerX = 0, prevPlayerZ = 0, prevPlayerY = 0;
  float playerYaw = 0, prevPlayerYaw = 0;
  float camYaw = 0.6f, prevCamYaw = 0.6f;
  float hp = 100.f, maxHp = 100.f;
  float stamina = 100.f, maxStamina = 100.f;
  float attackT = 0, attackCd = 0, dodgeT = 0, dodgeCd = 0;
  float invuln = 0, hurtFlash = 0, shakeT = 0;
  float attackYaw = 0, animPhase = 0, moveAmount = 0, stepTimer = 0;
  float dodgeDirX_ = 0, dodgeDirZ_ = 0;
  bool attackHitDone = false, missionDone = false;
  AventurePhase invFrom_ = AventurePhase::Play;

  // Inventaire
  int items[size_t(AventureItem::Count)] = {};
  AventureItem equippedWeapon = AventureItem::WatcherAxe;
  int equippedArmor = -1;
  int invSelected = 0;

  // Monde
  std::vector<WorldObj> trees, rocks, bushes, monoliths;
  std::vector<ObjNode> nodes;
  std::vector<EnemyNpc> enemies;
  Vec3 shrinePos{0, 0, 0};
  Vec3 firePos{2.2f, 0, 1.5f};

  // Rendu / interface
  Renderer ren{480, 270};
#ifdef __ANDROID__
  GpuRenderer gpu;
#endif
  VulkanRenderer vk;
  bool vkInitTried = false, vkReady = false;
  int lastBackend = 0;  // 0 logiciel, 2/3 GLES, 10 Vulkan
  Camera cam;
  DirectionalLight light;
  ParticleSystem particles;
  std::vector<DrawItem> sceneItems_;
  AudioDirector audio;
  int activeRes = 1, slowFrames = 0, fastFrames = 0;
  float t = 0.f, prevT = 0.f;
  float cineTime = 0.f, prevCineTime = 0.f;
  AventurePhase cineFrom = AventurePhase::Title;
  float missionBannerT = 0.f, toastT = 0.f;
  std::string toast, lastReward;
  float viewYaw_ = 0.f;

  // -------------------------------------------------------------- cycle de vie
  Aventure3D() = default;

  bool consumeExit() {
    bool v = exitReq;
    exitReq = false;
    return v;
  }

  // -------------------------------------------------------------- geometrie
  static Vec3 v3(float x, float y, float z) { return {x, y, z}; }
  static Vec3 lerp3(Vec3 a, Vec3 b, float k) {
    return {a.x + (b.x - a.x) * k, a.y + (b.y - a.y) * k, a.z + (b.z - a.z) * k};
  }
  static float wrapAngle(float a) {
    while (a > 3.14159265f) a -= 6.2831853f;
    while (a < -3.14159265f) a += 6.2831853f;
    return a;
  }
  static float lerpAngle(float a, float b, float k) { return a + wrapAngle(b - a) * k; }
  static float smooth01(float x) {
    x = std::clamp(x, 0.f, 1.f);
    return x * x * (3.f - 2.f * x);
  }

  float terrainHeight(float x, float z) const {
    float h = 0.55f * std::sin(x * 0.155f + 0.4f) * std::cos(z * 0.135f) +
              0.32f * std::sin((x + z) * 0.105f) +
              0.16f * std::sin(x * 0.29f - z * 0.21f + 1.2f);
    float r = std::sqrt(x * x + z * z);
    float flat = smooth01((r - 2.6f) / 5.5f);
    return h * flat;
  }
  Vec3 playerPos() const { return {playerX, playerY, playerZ}; }
  int objectiveProgress() const { return missionProgress(); }

  static const AventureItemDef& itemDef(int i) {
    static const AventureItemDef defs[] = {
        {AventureItem::Amber, "CRISTAL D'AMBRE", "AMBRE",
         "Fragment lumineux arrache aux cristaux ternis. Il sert de monnaie aupres des veilleurs.", 0},
        {AventureItem::MoonBerry, "BAIE DE LUNE", "BAIE",
         "Baie pale gorgée de sève. La consommer rend 35 points de vie.", 1},
        {AventureItem::DarkBark, "ECORCE NOIRE", "ECORCE",
         "Ecorce dense tombee des arbres morts de Noirveine.", 0},
        {AventureItem::EmberShard, "ECLAT DE BRAISE", "BRAISE",
         "Eclat encore chaud recupere dans les cendres d'un brasero.", 0},
        {AventureItem::WatcherAxe, "HACHE DU VEILLEUR", "HACHE",
         "Hache de guerre du serment. Degats moderes, equilibre solide.", 2},
        {AventureItem::MossArmor, "ARMURE DE MOUSSE", "ARMURE",
         "Armure souple tisse de mousse et d'ecorce. Reduit les degats de 25 pour cent.", 3},
        {AventureItem::SapBlade, "LAME DE SEVE", "LAME",
         "Lame longue nourrie de sève d'ambre. Degats nettement superieurs.", 2},
    };
    return defs[std::clamp(i, 0, int(AventureItem::Count) - 1)];
  }

 private:
  // -------------------------------------------------------------- rendu interne
  Mesh terrainMesh_, trunkMesh_, canopyMesh_, bushMesh_, rockMesh_, crystalMesh_;
  Mesh monolithMesh_, pedestalMesh_, logsMesh_, flameMesh_, beamMesh_;
  Mesh swordBladeMesh_, swordHiltMesh_, enemyBodyMesh_, enemyArmMesh_, enemyEyesMesh_;
  Mesh berryMesh_;
  Mesh pTorso_, pHead_, pArm_, pLeg_;
  Image floorTex_, floorNormal_, floorRough_;
  Image barkTex_, barkNormal_, barkRough_;
  Image rockTex_, rockNormal_, rockRough_;
  Image leafTex_, leafNormal_, leafRough_;

  // Retour de particules
  float fireTimer_ = 0.f, flyTimer_ = 0.f, moteTimer_ = 0.f;
  AventureRng rng_, lootRng_;
  std::string hoverLabel_;

  // Copie logicielle
  std::vector<int> xmap_;
  int mapW_ = 0, mapRW_ = 0;

  // -------------------------------------------------------------- outils maillage
  static void appendMesh(Mesh& dst, const Mesh& src, const Mat4& xf) {
    uint32_t base = uint32_t(dst.vertices.size());
    for (const Vertex& v : src.vertices) {
      Vertex o = v;
      o.pos = transformPoint(xf, v.pos);
      o.normal = normalize(transformDir(xf, v.normal));
      o.tangent = normalize(transformDir(xf, v.tangent));
      dst.vertices.push_back(o);
    }
    for (uint32_t idx : src.indices) dst.indices.push_back(base + idx);
  }

  static Mesh makeCylinder(int seg, float r0, float r1, float h, bool capTop = true,
                           bool capBottom = false) {
    Mesh m;
    seg = std::max(3, seg);
    for (int i = 0; i < seg; ++i) {
      float a = 6.2831853f * float(i) / float(seg);
      float ca = std::cos(a), sa = std::sin(a);
      Vertex vb;
      vb.pos = {ca * r0, 0.f, sa * r0};
      float slope = (r0 - r1) / std::max(0.01f, h);
      vb.normal = normalize({ca, slope, sa});
      vb.tangent = {-sa, 0.f, ca};
      vb.u = float(i) / float(seg);
      vb.v = 0.f;
      m.vertices.push_back(vb);
      Vertex vt = vb;
      vt.pos = {ca * r1, h, sa * r1};
      vt.normal = normalize({ca, slope, sa});
      vt.u = float(i) / float(seg);
      vt.v = 1.f;
      m.vertices.push_back(vt);
    }
    for (int i = 0; i < seg; ++i) {
      uint32_t a = uint32_t(i * 2), b = uint32_t(((i + 1) % seg) * 2);
      m.indices.insert(m.indices.end(), {a, b, a + 1, b, b + 1, a + 1});
    }
    if (capTop) {
      uint32_t center = uint32_t(m.vertices.size());
      Vertex c;
      c.pos = {0, h, 0};
      c.normal = {0, 1, 0};
      c.tangent = {1, 0, 0};
      c.u = 0.5f;
      c.v = 1.f;
      m.vertices.push_back(c);
      for (int i = 0; i < seg; ++i) {
        uint32_t a = uint32_t(i * 2 + 1), b = uint32_t(((i + 1) % seg) * 2 + 1);
        // Winding : (anneau, centre, anneau suivant) donne une normale +Y.
        m.indices.insert(m.indices.end(), {a, center, b});
      }
    }
    if (capBottom) {
      uint32_t center = uint32_t(m.vertices.size());
      Vertex c;
      c.pos = {0, 0, 0};
      c.normal = {0, -1, 0};
      c.tangent = {1, 0, 0};
      c.u = 0.5f;
      m.vertices.push_back(c);
      for (int i = 0; i < seg; ++i) {
        uint32_t a = uint32_t(i * 2), b = uint32_t(((i + 1) % seg) * 2);
        m.indices.insert(m.indices.end(), {a, b, center});
      }
    }
    m.computeBounds();
    return m;
  }

  static Mesh makeSphere(int seg, int rings, float r) {
    Mesh m;
    seg = std::max(4, seg);
    rings = std::max(2, rings);
    for (int j = 0; j <= rings; ++j) {
      float lat = -1.5707963f + 3.14159265f * float(j) / float(rings);
      float cl = std::cos(lat), sl = std::sin(lat);
      for (int i = 0; i <= seg; ++i) {
        float lon = 6.2831853f * float(i) / float(seg);
        float cx = std::cos(lon), sz = std::sin(lon);
        Vertex v;
        v.pos = {r * cl * cx, r * sl, r * cl * sz};
        v.normal = normalize(v.pos);
        v.tangent = {-sz, 0.f, cx};
        v.u = float(i) / float(seg);
        v.v = float(j) / float(rings);
        m.vertices.push_back(v);
      }
    }
    int row = seg + 1;
    for (int j = 0; j < rings; ++j) {
      for (int i = 0; i < seg; ++i) {
        uint32_t a = uint32_t(j * row + i), b = a + 1;
        uint32_t c = a + uint32_t(row), d = c + 1;
        if (j > 0) m.indices.insert(m.indices.end(), {a, c, b});
        if (j < rings - 1) m.indices.insert(m.indices.end(), {b, c, d});
      }
    }
    m.computeBounds();
    return m;
  }

  static Mesh makeCubeAt(Vec3 size, Vec3 center) {
    Mesh base = makeCube(1.f);
    Mesh out;
    appendMesh(out, base, Mat4::translation(center) * Mat4::scale(size));
    out.computeBounds();
    return out;
  }

  static Mesh makeRockMesh() {
    Mesh s = makeSphere(7, 4, 1.f);
    for (Vertex& v : s.vertices) {
      float k = 0.80f + 0.16f * std::sin(v.pos.x * 3.1f + 1.2f) * std::cos(v.pos.z * 2.7f) +
                0.13f * std::sin(v.pos.y * 4.3f + v.pos.x * 2.1f);
      v.pos = v.pos * k;
      v.pos.y *= 0.72f;
      if (v.pos.y < -0.40f) v.pos.y = -0.40f;
      v.normal = normalize(v.pos);
    }
    s.computeBounds();
    return s;
  }

  // Cristal octaedrique allonge, facettes plates.
  static Mesh makeCrystalMesh(float radius, float height) {
    Mesh m;
    Vec3 top{0, height, 0}, bot{0, -height * 0.45f, 0};
    Vec3 ring[4] = {{radius, 0, 0}, {0, 0, radius}, {-radius, 0, 0}, {0, 0, -radius}};
    auto tri = [&](Vec3 a, Vec3 b, Vec3 c) {
      Vec3 n = normalize(cross(b - a, c - a));
      Vertex va;
      va.pos = a;
      va.normal = n;
      va.tangent = normalize(b - a);
      va.u = 0.f;
      va.v = 0.f;
      Vertex vb = va;
      vb.pos = b;
      vb.u = 1.f;
      Vertex vc = va;
      vc.pos = c;
      vc.v = 1.f;
      uint32_t base = uint32_t(m.vertices.size());
      m.vertices.push_back(va);
      m.vertices.push_back(vb);
      m.vertices.push_back(vc);
      m.indices.insert(m.indices.end(), {base, base + 1, base + 2});
    };
    for (int i = 0; i < 4; ++i) {
      Vec3 p = ring[i], q = ring[(i + 1) & 3];
      tri(top, p, q);
      tri(bot, q, p);
    }
    m.computeBounds();
    return m;
  }

 public:
  int weaponDamage() const {
    return equippedWeapon == AventureItem::SapBlade ? 40 : 28;
  }

  // -------------------------------------------------------------- layout UI
 public:
  static const Btn* titleButtons(int& n) {
    static const Btn b[] = {
        {{62, 236, 318, 40}, "NOUVELLE PARTIE", true},
        {{62, 282, 318, 34}, "CINEMATIQUE", false},
        {{62, 322, 318, 34}, "COMMANDES", false},
        {{62, 362, 318, 34}, "FICHE DU JEU", false},
        {{62, 402, 318, 34}, "QUITTER", false},
    };
    n = 5;
    return b;
  }
  static const Btn* ficheButtons(int& n) {
    static const Btn b[] = {{{398, 424, 164, 38}, "RETOUR", true}};
    n = 1;
    return b;
  }
  static const Btn* pauseButtons(int& n) {
    static const Btn b[] = {
        {{326, 150, 308, 40}, "REPRENDRE", true},
        {{326, 198, 308, 38}, "INVENTAIRE", false},
        {{326, 244, 308, 38}, "CINEMATIQUE", false},
        {{326, 290, 308, 38}, "RECOMMENCER LA MISSION", false},
        {{326, 336, 308, 38}, "ACCUEIL", false},
    };
    n = 5;
    return b;
  }
  static const Btn* deadButtons(int& n) {
    static const Btn b[] = {
        {{300, 318, 174, 40}, "REESSAYER", true},
        {{486, 318, 174, 40}, "ACCUEIL", false},
    };
    n = 2;
    return b;
  }
  static const Btn* victoryButtons(int& n) {
    static const Btn b[] = {
        {{268, 372, 240, 42}, "NOUVELLE EXPEDITION", true},
        {{522, 372, 170, 42}, "ACCUEIL", false},
    };
    n = 2;
    return b;
  }
  static const Btn* helpButtons(int& n) {
    static const Btn b[] = {{{398, 418, 164, 38}, "RETOUR", true}};
    n = 1;
    return b;
  }
  static RectF invSlotRect(int i) {
    int c = i % 4, r = i / 4;
    return {108.f + float(c) * 94.f, 114.f + float(r) * 96.f, 86.f, 88.f};
  }
  static RectF invActionRect() { return {500.f, 436.f, 156.f, 38.f}; }
  static RectF invReturnRect() { return {672.f, 436.f, 150.f, 38.f}; }
  static RectF hudMenuRect() { return {8.f, 6.f, 92.f, 34.f}; }
  static RectF hudBagRect() { return {778.f, 6.f, 174.f, 34.f}; }
  static RectF cineSkipRect() { return {790.f, 12.f, 140.f, 34.f}; }

  void buildMeshes() {
    // Sol : grille 40 x 40 sur 60 m, normales issues de la hauteur analytique.
    {
      const int seg = 40;
      const float half = 30.f;
      Mesh& m = terrainMesh_;
      m.vertices.clear();
      m.indices.clear();
      for (int z = 0; z <= seg; ++z) {
        for (int x = 0; x <= seg; ++x) {
          float wx = float(x) / float(seg) * 2.f * half - half;
          float wz = float(z) / float(seg) * 2.f * half - half;
          float e = 0.6f;
          Vec3 n = normalize({terrainHeight(wx - e, wz) - terrainHeight(wx + e, wz),
                              2.f * e,
                              terrainHeight(wx, wz - e) - terrainHeight(wx, wz + e)});
          Vertex v;
          v.pos = {wx, terrainHeight(wx, wz), wz};
          v.normal = n;
          v.tangent = {1, 0, 0};
          v.u = float(x) / float(seg);
          v.v = float(z) / float(seg);
          m.vertices.push_back(v);
        }
      }
      int row = seg + 1;
      for (int z = 0; z < seg; ++z) {
        for (int x = 0; x < seg; ++x) {
          uint32_t a = uint32_t(z * row + x), b = a + 1;
          uint32_t c = a + uint32_t(row), d = c + 1;
          m.indices.insert(m.indices.end(), {a, c, b, b, c, d});
        }
      }
      m.computeBounds();
    }
    // Tronc : empattement large puis fût fuselé.
    trunkMesh_ = Mesh();
    appendMesh(trunkMesh_, makeCylinder(9, 0.58f, 0.40f, 0.85f, false, false), Mat4::identity());
    appendMesh(trunkMesh_, makeCylinder(9, 0.42f, 0.19f, 4.7f, false, false), Mat4::identity());
    trunkMesh_.computeBounds();
    // Houppier de conifere : trois etages de cones.
    canopyMesh_ = Mesh();
    appendMesh(canopyMesh_, makeCylinder(9, 2.05f, 0.03f, 2.50f, true, true),
               Mat4::translation({0, 1.55f, 0}));
    appendMesh(canopyMesh_, makeCylinder(9, 1.65f, 0.03f, 2.35f, true, true),
               Mat4::translation({0, 2.85f, 0}));
    appendMesh(canopyMesh_, makeCylinder(9, 1.25f, 0.03f, 2.25f, true, true),
               Mat4::translation({0, 4.05f, 0}));
    canopyMesh_.computeBounds();
    // Buisson : deux masses feuilues.
    bushMesh_ = Mesh();
    appendMesh(bushMesh_, makeSphere(7, 4, 0.70f), Mat4::translation({0, 0.52f, 0}));
    appendMesh(bushMesh_, makeSphere(6, 3, 0.48f), Mat4::translation({0.42f, 0.38f, 0.14f}));
    bushMesh_.computeBounds();
    rockMesh_ = makeRockMesh();
    crystalMesh_ = makeCrystalMesh(0.42f, 1.5f);
    monolithMesh_ = Mesh();
    appendMesh(monolithMesh_, makeCubeAt({0.82f, 2.6f, 0.52f}, {0, 1.3f, 0}), Mat4::identity());
    monolithMesh_.computeBounds();
    pedestalMesh_ = makeCylinder(12, 1.18f, 0.96f, 0.30f, true, true);
    logsMesh_ = Mesh();
    for (int i = 0; i < 3; ++i) {
      float a = 2.0943951f * float(i) + 0.3f;
      Mat4 xf = Mat4::translation({0, 0.17f, 0}) * Mat4::rotationY(a) *
                Mat4::translation({0.47f, 0, 0}) * Mat4::rotationZ(1.45f);
      appendMesh(logsMesh_, makeCylinder(6, 0.09f, 0.09f, 0.95f, true, true), xf);
    }
    logsMesh_.computeBounds();
    flameMesh_ = makeCrystalMesh(0.36f, 0.95f);
    beamMesh_ = makeCylinder(5, 0.06f, 0.025f, 1.f, false, false);
    // Arme du veilleur.
    swordBladeMesh_ = makeCubeAt({0.075f, 0.92f, 0.022f}, {0, -0.55f, 0});
    swordHiltMesh_ = Mesh();
    appendMesh(swordHiltMesh_, makeCubeAt({0.28f, 0.06f, 0.07f}, {0, -0.11f, 0}), Mat4::identity());
    appendMesh(swordHiltMesh_, makeCubeAt({0.055f, 0.20f, 0.055f}, {0, 0.0f, 0}), Mat4::identity());
    swordHiltMesh_.computeBounds();
    // Gardien d'ecorce : corps massif, cornes, bras longs, yeux braise.
    enemyBodyMesh_ = Mesh();
    appendMesh(enemyBodyMesh_, makeCylinder(9, 0.42f, 0.57f, 0.96f, true, true),
               Mat4::translation({0, 0.72f, 0}));
    appendMesh(enemyBodyMesh_, makeSphere(8, 5, 0.42f),
               Mat4::translation({0, 1.62f, 0}) * Mat4::scale({1.30f, 0.62f, 0.92f}));
    appendMesh(enemyBodyMesh_, makeSphere(9, 6, 0.26f), Mat4::translation({0, 1.94f, 0.02f}));
    appendMesh(enemyBodyMesh_, makeCylinder(5, 0.095f, 0.02f, 0.46f, true, false),
               Mat4::translation({0.22f, 2.08f, 0}) * Mat4::rotationZ(-0.58f));
    appendMesh(enemyBodyMesh_, makeCylinder(5, 0.095f, 0.02f, 0.46f, true, false),
               Mat4::translation({-0.22f, 2.08f, 0}) * Mat4::rotationZ(0.58f));
    appendMesh(enemyBodyMesh_, makeCylinder(7, 0.17f, 0.20f, 0.78f, true, true),
               Mat4::translation({0.21f, 0, 0}));
    appendMesh(enemyBodyMesh_, makeCylinder(7, 0.17f, 0.20f, 0.78f, true, true),
               Mat4::translation({-0.21f, 0, 0}));
    enemyBodyMesh_.computeBounds();
    enemyArmMesh_ = makeCylinder(7, 0.21f, 0.16f, 1.05f, true, true);
    enemyEyesMesh_ = Mesh();
    appendMesh(enemyEyesMesh_, makeCubeAt({0.085f, 0.055f, 0.055f}, {0.105f, 1.94f, 0.26f}),
               Mat4::identity());
    appendMesh(enemyEyesMesh_, makeCubeAt({0.085f, 0.055f, 0.055f}, {-0.105f, 1.94f, 0.26f}),
               Mat4::identity());
    enemyEyesMesh_.computeBounds();
    berryMesh_ = Mesh();
    appendMesh(berryMesh_, makeSphere(6, 4, 0.095f), Mat4::translation({0, 0.55f, 0}));
    appendMesh(berryMesh_, makeSphere(6, 4, 0.080f), Mat4::translation({0.14f, 0.62f, 0.04f}));
    appendMesh(berryMesh_, makeSphere(6, 4, 0.075f), Mat4::translation({-0.09f, 0.60f, -0.08f}));
    berryMesh_.computeBounds();
    // Veilleur : torse, tete encapuchonnee, bras, jambes.
    pTorso_ = makeCylinder(9, 0.27f, 0.36f, 0.78f, true, true);
    pHead_ = makeSphere(9, 6, 0.215f);
    pArm_ = makeCylinder(7, 0.080f, 0.115f, 0.62f, true, true);
    pLeg_ = makeCylinder(7, 0.095f, 0.13f, 0.82f, true, true);
  }

  static float pnoise2(float u, float v, int px, int py, uint32_t seed) {
    px = std::max(1, px);
    py = std::max(1, py);
    float x = u * float(px), y = v * float(py);
    int x0 = int(std::floor(x)), y0 = int(std::floor(y));
    float fx = x - float(x0), fy = y - float(y0);
    fx = fx * fx * (3.f - 2.f * fx);
    fy = fy * fy * (3.f - 2.f * fy);
    auto hash = [&](int ix, int iy) {
      ix = ((ix % px) + px) % px;
      iy = ((iy % py) + py) % py;
      uint32_t h = uint32_t(ix) * 374761393u + uint32_t(iy) * 668265263u +
                   seed * 1442695041u;
      h = (h ^ (h >> 13)) * 1274126177u;
      return float((h ^ (h >> 16)) & 0xFFFF) / 65535.f;
    };
    float a = hash(x0, y0), b = hash(x0 + 1, y0);
    float c = hash(x0, y0 + 1), d = hash(x0 + 1, y0 + 1);
    float top = a + (b - a) * fx, bot = c + (d - c) * fx;
    return top + (bot - top) * fy;
  }
  static float fbm2(float u, float v, int px, int py, uint32_t seed, int oct) {
    float sum = 0.f, amp = 0.5f, norm = 0.f;
    int qx = px, qy = py;
    for (int o = 0; o < oct; ++o) {
      sum += amp * pnoise2(u, v, qx, qy, seed + uint32_t(o) * 977u);
      norm += amp;
      amp *= 0.5f;
      qx *= 2;
      qy *= 2;
    }
    return sum / std::max(0.0001f, norm);
  }

  static void writeNormal(Image& img, size_t k, float hx, float hy, float strength) {
    Vec3 n = normalize({-hx * strength, -hy * strength, 1.f});
    img.px[k] = rgba(int(n.x * 127.5f + 127.5f), int(n.y * 127.5f + 127.5f),
                     int(n.z * 127.5f + 127.5f));
  }

  void buildTextures() {
    // Sol forestier : terre sombre, plaques de mousse, feuilles mortes.
    {
      const int n = 192;
      floorTex_.w = floorTex_.h = floorNormal_.w = floorNormal_.h = n;
      floorRough_.w = floorRough_.h = n;
      floorTex_.px.resize(size_t(n) * n);
      floorNormal_.px.resize(size_t(n) * n);
      floorRough_.px.resize(size_t(n) * n);
      ++floorTex_.revision;
      ++floorNormal_.revision;
      ++floorRough_.revision;
      std::vector<float> H(size_t(n) * n);
      for (int y = 0; y < n; ++y) {
        for (int x = 0; x < n; ++x) {
          float u = (float(x) + 0.5f) / float(n), v = (float(y) + 0.5f) / float(n);
          float h = fbm2(u, v, 12, 12, 17u, 4);
          H[size_t(y) * n + x] = h;
          float n1 = fbm2(u, v, 4, 4, 91u, 4);
          float moss = std::clamp((fbm2(u, v, 3, 3, 211u, 3) - 0.42f) * 3.2f, 0.f, 1.f);
          float soil = 0.62f + 0.55f * n1;
          float br = (64.f + 28.f * n1) * soil, bg = (52.f + 24.f * n1) * soil,
                bb = (38.f + 15.f * n1) * soil;
          float mr = (46.f + 24.f * h) * (0.78f + 0.4f * n1),
                mg = (68.f + 32.f * h) * (0.78f + 0.4f * n1),
                mb = (38.f + 16.f * h) * (0.78f + 0.4f * n1);
          float r = br + (mr - br) * moss, g = bg + (mg - bg) * moss,
                b = bb + (mb - bb) * moss;
          float sp = pnoise2(u, v, 48, 48, 333u);
          if (sp > 0.86f) {
            float k = (sp - 0.86f) / 0.14f;
            r += 32.f * k;
            g += 17.f * k;
            b += 5.f * k;
          }
          size_t k = size_t(y) * n + x;
          floorTex_.px[k] = rgba(int(std::clamp(r, 0.f, 255.f)), int(std::clamp(g, 0.f, 255.f)),
                                 int(std::clamp(b, 0.f, 255.f)));
          float hl = H[size_t(y) * n + ((x - 1 + n) % n)];
          float hr = H[size_t(y) * n + ((x + 1) % n)];
          float hd = H[size_t(((y - 1 + n) % n)) * n + x];
          float hu = H[size_t((y + 1) % n) * n + x];
          writeNormal(floorNormal_, k, hr - hl, hu - hd, 6.0f);
          int rv = int(std::clamp(205.f + 42.f * (1.f - h) + 10.f * n1, 0.f, 255.f));
          floorRough_.px[k] = rgba(rv, rv, rv);
        }
      }
    }
    // Ecorce : stries verticales, fissures, plaques de mousse.
    {
      const int n = 128;
      barkTex_.w = barkTex_.h = barkNormal_.w = barkNormal_.h = n;
      barkRough_.w = barkRough_.h = n;
      barkTex_.px.resize(size_t(n) * n);
      barkNormal_.px.resize(size_t(n) * n);
      barkRough_.px.resize(size_t(n) * n);
      ++barkTex_.revision;
      ++barkNormal_.revision;
      ++barkRough_.revision;
      std::vector<float> H(size_t(n) * n);
      for (int y = 0; y < n; ++y) {
        for (int x = 0; x < n; ++x) {
          float u = (float(x) + 0.5f) / float(n), v = (float(y) + 0.5f) / float(n);
          float ridge = fbm2(u, v, 12, 2, 5u, 3);
          float fine = fbm2(u, v, 28, 4, 9u, 2);
          float h = ridge * 0.68f + fine * 0.32f;
          H[size_t(y) * n + x] = h;
          float crack = smooth01((fbm2(u, v, 9, 2, 7u, 2) - 0.30f) / 0.22f);
          float shade = 0.52f + 0.56f * crack;
          float r = (56.f + 54.f * ridge) * shade, g = (43.f + 42.f * ridge) * shade,
                b = (30.f + 27.f * ridge) * shade;
          float moss = smooth01((fbm2(u, v, 5, 3, 41u, 2) - 0.60f) / 0.14f);
          r = r + (38.f - r) * moss;
          g = g + (56.f - g) * moss;
          b = b + (32.f - b) * moss;
          size_t k = size_t(y) * n + x;
          barkTex_.px[k] = rgba(int(std::clamp(r, 0.f, 255.f)), int(std::clamp(g, 0.f, 255.f)),
                                int(std::clamp(b, 0.f, 255.f)));
          float hl = H[size_t(y) * n + ((x - 1 + n) % n)];
          float hr = H[size_t(y) * n + ((x + 1) % n)];
          float hd = H[size_t(((y - 1 + n) % n)) * n + x];
          float hu = H[size_t((y + 1) % n) * n + x];
          writeNormal(barkNormal_, k, hr - hl, hu - hd, 7.0f);
          int rv = int(std::clamp(212.f + 34.f * (1.f - h) + 8.f * fine, 0.f, 255.f));
          barkRough_.px[k] = rgba(rv, rv, rv);
        }
      }
    }
    // Roche : grain gris, veines, mousse.
    {
      const int n = 128;
      rockTex_.w = rockTex_.h = rockNormal_.w = rockNormal_.h = n;
      rockRough_.w = rockRough_.h = n;
      rockTex_.px.resize(size_t(n) * n);
      rockNormal_.px.resize(size_t(n) * n);
      rockRough_.px.resize(size_t(n) * n);
      ++rockTex_.revision;
      ++rockNormal_.revision;
      ++rockRough_.revision;
      std::vector<float> H(size_t(n) * n);
      for (int y = 0; y < n; ++y) {
        for (int x = 0; x < n; ++x) {
          float u = (float(x) + 0.5f) / float(n), v = (float(y) + 0.5f) / float(n);
          float h = fbm2(u, v, 8, 8, 31u, 4) * 0.72f + fbm2(u, v, 20, 20, 37u, 2) * 0.28f;
          H[size_t(y) * n + x] = h;
          float base = 64.f + 52.f * h;
          float r = base + 4.f, g = base + 2.f, b = base - 4.f;
          float moss = smooth01((fbm2(u, v, 4, 4, 73u, 3) - 0.52f) / 0.18f);
          float n1 = fbm2(u, v, 6, 6, 61u, 3);
          r = r + ((40.f + 18.f * n1) - r) * moss;
          g = g + ((58.f + 24.f * n1) - g) * moss;
          b = b + ((36.f + 12.f * n1) - b) * moss;
          size_t k = size_t(y) * n + x;
          rockTex_.px[k] = rgba(int(std::clamp(r, 0.f, 255.f)), int(std::clamp(g, 0.f, 255.f)),
                                int(std::clamp(b, 0.f, 255.f)));
          float hl = H[size_t(y) * n + ((x - 1 + n) % n)];
          float hr = H[size_t(y) * n + ((x + 1) % n)];
          float hd = H[size_t(((y - 1 + n) % n)) * n + x];
          float hu = H[size_t((y + 1) % n) * n + x];
          writeNormal(rockNormal_, k, hr - hl, hu - hd, 5.0f);
          int rv = int(std::clamp(188.f + 38.f * (1.f - h) + 14.f * moss, 0.f, 255.f));
          rockRough_.px[k] = rgba(rv, rv, rv);
        }
      }
    }
    // Feuillage : carte claire (multipliee par la teinte de chaque arbre).
    {
      const int n = 96;
      leafTex_.w = leafTex_.h = leafNormal_.w = leafNormal_.h = n;
      leafRough_.w = leafRough_.h = n;
      leafTex_.px.resize(size_t(n) * n);
      leafNormal_.px.resize(size_t(n) * n);
      leafRough_.px.resize(size_t(n) * n);
      ++leafTex_.revision;
      ++leafNormal_.revision;
      ++leafRough_.revision;
      std::vector<float> H(size_t(n) * n);
      for (int y = 0; y < n; ++y) {
        for (int x = 0; x < n; ++x) {
          float u = (float(x) + 0.5f) / float(n), v = (float(y) + 0.5f) / float(n);
          float h = fbm2(u, v, 8, 8, 101u, 3);
          H[size_t(y) * n + x] = h;
          float cell = pnoise2(u, v, 22, 22, 103u);
          float val = 205.f + 50.f * h + 18.f * (cell - 0.5f);
          int iv = int(std::clamp(val, 55.f, 255.f));
          size_t k = size_t(y) * n + x;
          leafTex_.px[k] = rgba(iv, iv, iv);
          float hl = H[size_t(y) * n + ((x - 1 + n) % n)];
          float hr = H[size_t(y) * n + ((x + 1) % n)];
          float hd = H[size_t(((y - 1 + n) % n)) * n + x];
          float hu = H[size_t((y + 1) % n) * n + x];
          writeNormal(leafNormal_, k, hr - hl, hu - hd, 3.0f);
          int rv = int(std::clamp(215.f + 34.f * (1.f - cell), 0.f, 255.f));
          leafRough_.px[k] = rgba(rv, rv, rv);
        }
      }
    }
  }

 public:
  void init() {
    if (inited) return;
    buildMeshes();
    buildTextures();
    sceneItems_.reserve(720);
    particles.gravity = -2.2f;
    runSeed = 0x51F0A3u;
    missionIndex = 0;
    mission = Mission();
    mission.type = AventureMission::Hunt;
    mission.target = 1;
    prepareWorld(0xC0FFEEu);
    resetPlayer(true);
    for (int i = 0; i < int(AventureItem::Count); ++i) items[size_t(i)] = 0;
    equippedWeapon = AventureItem::WatcherAxe;
    equippedArmor = -1;
    invSelected = 0;
    phase = AventurePhase::Title;
    audio.setMusic(3, 0.8f);
    audio.setAmbience(2, 1.0f);
    inited = true;
  }

  void openTitle() {
    if (!inited) {
      init();
      return;
    }
    phase = AventurePhase::Title;
    missionIndex = 0;
    kills = 0;
    missionDone = false;
    missionBannerT = 0;
    toastT = 0;
    mission = Mission();
    mission.type = AventureMission::Hunt;
    prepareWorld(0xC0FFEEu);
    resetPlayer(true);
    particles.particles.clear();
    audio.setMusic(3, 0.8f);
    audio.setAmbience(2, 1.0f);
  }

  void startNewGame(uint32_t seed) {
    if (!inited) init();
    runSeed = seed ? seed : (uint32_t(std::time(nullptr)) ^ 0xA53C9E1u);
    lootRng_.seed(runSeed ^ 0x7F4A7C15u);
    missionIndex = 0;
    kills = totalKills = amberCollected = 0;
    totalTime = 0.f;
    for (int i = 0; i < int(AventureItem::Count); ++i) items[size_t(i)] = 0;
    items[size_t(AventureItem::WatcherAxe)] = 1;
    items[size_t(AventureItem::MoonBerry)] = 2;
    equippedWeapon = AventureItem::WatcherAxe;
    equippedArmor = -1;
    invSelected = 0;
    hp = maxHp;
    stamina = maxStamina;
    lastReward.clear();
    toast.clear();
    toastT = 0;
    missionDone = false;
    missionBannerT = 0;
    mission = Mission();
    mission.type = AventureMission::Hunt;
    prepareMission();
    resetPlayer(true);
    phase = AventurePhase::Intro;
    cineFrom = AventurePhase::Play;
    cineTime = prevCineTime = 0.f;
    particles.particles.clear();
    audio.setMusic(1, 0.8f);
    audio.setAmbience(2, 1.0f);
    audio.play(AudioCue::Transition, 0.8f);
    toast = "NOUVELLE EXPEDITION";
    toastT = 2.2f;
  }

  void startCine(AventurePhase from) {
    if (!inited) init();
    cineFrom = from;
    phase = AventurePhase::Intro;
    cineTime = prevCineTime = 0.f;
    audio.play(AudioCue::Transition, 0.6f);
  }

  void finishCine() {
    cineTime = 0.f;
    prevCineTime = 0.f;
    if (cineFrom == AventurePhase::Play) {
      phase = AventurePhase::Play;
      audio.setMusic(1, 0.8f);
      toast = mission.title;
      toastT = 2.6f;
    } else {
      phase = cineFrom;
    }
  }

  void update(pyx::Pyxora& g, float dt, const pyx::Settings& st) {
    (void)st;
    if (!inited) init();
    dt = std::clamp(dt, 0.f, 0.05f);
    prevT = t;
    t += dt;
    prevCineTime = cineTime;
    prevPlayerX = playerX;
    prevPlayerY = playerY;
    prevPlayerZ = playerZ;
    prevPlayerYaw = playerYaw;
    prevCamYaw = camYaw;
    for (EnemyNpc& e : enemies) {
      e.prevPos = e.pos;
      e.prevYaw = e.yaw;
    }
    if (toastT > 0.f) toastT -= dt;

    switch (phase) {
      case AventurePhase::Title: {
        updateAmbient(dt, false);
        int n = 0;
        const Btn* b = titleButtons(n);
        if (g.pressed(pyx::Key::Enter)) {
          uint32_t seed = uint32_t(std::time(nullptr)) * 2654435761u ^
                          uint32_t((t + 1.f) * 100000.f) ^ 0xA53C9E1u;
          startNewGame(seed);
        } else if (g.click()) {
          for (int i = 0; i < n; ++i) {
            if (!b[i].r.has(g.mouseX(), g.mouseY())) continue;
            if (i == 0) {
              uint32_t seed = uint32_t(std::time(nullptr)) * 2654435761u ^
                              uint32_t((t + 1.f) * 100000.f) ^ 0xA53C9E1u;
              startNewGame(seed);
            } else if (i == 1) {
              startCine(AventurePhase::Title);
            } else if (i == 2) {
              phase = AventurePhase::Help;
              audio.play(AudioCue::Click, 0.6f);
            } else if (i == 3) {
              phase = AventurePhase::Fiche;
              audio.play(AudioCue::Click, 0.6f);
            } else {
              audio.play(AudioCue::Back, 0.7f);
              exitReq = true;
            }
            break;
          }
        }
        break;
      }
      case AventurePhase::Help:
      case AventurePhase::Fiche: {
        int n = 0;
        const Btn* b = (phase == AventurePhase::Fiche) ? ficheButtons(n) : helpButtons(n);
        if (g.pressed(pyx::Key::Escape) || g.pressed(pyx::Key::Enter) ||
            (b[0].r.has(g.mouseX(), g.mouseY()) && g.click())) {
          phase = AventurePhase::Title;
          audio.play(AudioCue::Back, 0.6f);
        }
        break;
      }
      case AventurePhase::Intro: {
        cineTime += dt;
        updateAmbient(dt, false);
        bool skip = cineTime > 0.8f &&
                    (g.actionPressed(0) || g.pressed(pyx::Key::Escape) ||
                     (cineSkipRect().has(g.mouseX(), g.mouseY()) && g.click()));
        if (skip || cineTime >= 10.5f) finishCine();
        break;
      }
      case AventurePhase::Play:
        updatePlay(g, dt);
        break;
      case AventurePhase::Pause: {
        if (g.pressed(pyx::Key::P) || g.pressed(pyx::Key::Escape)) {
          phase = AventurePhase::Play;
          audio.play(AudioCue::Back, 0.6f);
          break;
        }
        int n = 0;
        const Btn* b = pauseButtons(n);
        if (g.click()) {
          for (int i = 0; i < n; ++i) {
            if (!b[i].r.has(g.mouseX(), g.mouseY())) continue;
            if (i == 0) {
              phase = AventurePhase::Play;
              audio.play(AudioCue::Click, 0.6f);
            } else if (i == 1) {
              invFrom_ = AventurePhase::Pause;
              invSelected = 0;
              phase = AventurePhase::Inventory;
              audio.play(AudioCue::Click, 0.6f);
            } else if (i == 2) {
              startCine(AventurePhase::Pause);
            } else if (i == 3) {
              restartMission(true);
            } else {
              returnToTitle();
            }
            break;
          }
        }
        break;
      }
      case AventurePhase::Inventory: {
        int owned[12];
        int n = collectOwned(owned);
        if (invSelected >= n) invSelected = std::max(0, n - 1);
        if (invSelected < 0) invSelected = 0;
        if (g.pressed(pyx::Key::Escape) || g.pressed(pyx::Key::E)) {
          phase = invFrom_;
          audio.play(AudioCue::Back, 0.6f);
          break;
        }
        if (!g.click()) break;
        float mx = g.mouseX(), my = g.mouseY();
        bool handled = false;
        for (int i = 0; i < n; ++i) {
          if (invSlotRect(i).has(mx, my)) {
            invSelected = i;
            audio.play(AudioCue::Click, 0.45f);
            handled = true;
            break;
          }
        }
        if (handled) break;
        if (invReturnRect().has(mx, my)) {
          phase = invFrom_;
          audio.play(AudioCue::Back, 0.6f);
          break;
        }
        if (invActionRect().has(mx, my) && n > 0) {
          int id = owned[std::clamp(invSelected, 0, n - 1)];
          const AventureItemDef& def = itemDef(id);
          if (def.type == 1) {
            if (items[id] > 0 && hp < maxHp - 0.5f) {
              --items[id];
              hp = std::min(maxHp, hp + 35.f);
              audio.play(AudioCue::Confirm, 0.8f);
              toast = "BAIE DE LUNE : +35 VIE";
              toastT = 1.8f;
            } else {
              audio.play(AudioCue::Error, 0.6f);
              toast = hp >= maxHp - 0.5f ? "VIE DEJA PLEINE" : "AUCUNE BAIE";
              toastT = 1.6f;
            }
          } else if (def.type == 2) {
            equippedWeapon = AventureItem(id);
            audio.play(AudioCue::Confirm, 0.7f);
            toast = std::string(def.court) + " EQUIPEE";
            toastT = 1.6f;
          } else if (def.type == 3) {
            equippedArmor = (equippedArmor == id) ? -1 : id;
            audio.play(AudioCue::Confirm, 0.7f);
            toast = equippedArmor == id ? "ARMURE EQUIPEE" : "ARMURE RETIREE";
            toastT = 1.6f;
          } else {
            audio.play(AudioCue::Error, 0.5f);
            toast = "AUCUNE UTILISATION DIRECTE";
            toastT = 1.4f;
          }
        }
        break;
      }
      case AventurePhase::Dead: {
        int n = 0;
        const Btn* b = deadButtons(n);
        if (g.pressed(pyx::Key::R) || g.pressed(pyx::Key::Enter)) {
          restartMission(true);
        } else if (g.pressed(pyx::Key::Escape)) {
          returnToTitle();
        } else if (g.click()) {
          if (b[0].r.has(g.mouseX(), g.mouseY())) restartMission(true);
          else if (b[1].r.has(g.mouseX(), g.mouseY())) returnToTitle();
        }
        break;
      }
      case AventurePhase::Victory: {
        int n = 0;
        const Btn* b = victoryButtons(n);
        auto newRun = [&]() {
          uint32_t seed = uint32_t(std::time(nullptr)) * 2246822519u ^
                          uint32_t((t + 3.f) * 100000.f) ^ 0x51F15E5Du;
          startNewGame(seed);
        };
        if (g.pressed(pyx::Key::Enter)) {
          newRun();
        } else if (g.pressed(pyx::Key::Escape)) {
          returnToTitle();
        } else if (g.click()) {
          if (b[0].r.has(g.mouseX(), g.mouseY())) newRun();
          else if (b[1].r.has(g.mouseX(), g.mouseY())) returnToTitle();
        }
        break;
      }
    }
    audio.update(dt, true);
    audio.flush(g);
    g.touchPad(phase == AventurePhase::Play);
  }

 private:
  void prepareWorld(uint32_t seed) {
    worldSeed = seed;
    rng_.seed(seed ^ 0x9E3779B9u);
    trees.clear();
    rocks.clear();
    bushes.clear();
    monoliths.clear();
    nodes.clear();
    enemies.clear();
    particles.particles.clear();

    // Sanctuaire : cercle de pierres en peripherie de la clairiere.
    float sa = rng_.range(0.f, 6.2831853f);
    float sr = rng_.range(15.f, 21.f);
    shrinePos = {std::cos(sa) * sr, 0.f, std::sin(sa) * sr};
    shrinePos.y = terrainHeight(shrinePos.x, shrinePos.z);
    for (int i = 0; i < 5; ++i) {
      float a = sa + 0.7f + 6.2831853f * float(i) / 5.f + rng_.range(-0.12f, 0.12f);
      float rad = 3.35f + rng_.range(-0.25f, 0.25f);
      WorldObj m;
      m.x = shrinePos.x + std::cos(a) * rad;
      m.z = shrinePos.z + std::sin(a) * rad;
      m.scale = rng_.range(0.80f, 1.2f);
      m.rot = rng_.range(0.f, 6.2831853f);
      monoliths.push_back(m);
    }
    firePos = {2.1f, terrainHeight(2.1f, 1.5f), 1.5f};

    auto tooClose = [](float ax, float az, float bx, float bz, float d) {
      float dx = ax - bx, dz = az - bz;
      return dx * dx + dz * dz < d * d;
    };

    // Objets d'objectif : cristaux ternis ou plants de baies de lune.
    int nodeCount = 0;
    if (mission.type == AventureMission::Purify) nodeCount = 3 + rng_.irange(0, 1);
    else if (mission.type == AventureMission::Harvest) nodeCount = 4 + rng_.irange(0, 1);
    for (int i = 0; i < nodeCount; ++i) {
      bool placed = false;
      for (int attempt = 0; attempt < 90 && !placed; ++attempt) {
        float a = rng_.range(0.f, 6.2831853f);
        float rad = rng_.range(7.f, 20.5f);
        float x = std::cos(a) * rad, z = std::sin(a) * rad;
        if (tooClose(x, z, 0.f, 0.f, 6.5f)) continue;
        if (tooClose(x, z, shrinePos.x, shrinePos.z, 3.8f)) continue;
        bool clash = false;
        for (const ObjNode& nd : nodes)
          if (tooClose(x, z, nd.pos.x, nd.pos.z, 5.0f)) clash = true;
        if (clash) continue;
        ObjNode nd;
        nd.pos = {x, terrainHeight(x, z), z};
        nd.kind = mission.type == AventureMission::Harvest ? 1 : 0;
        nodes.push_back(nd);
        placed = true;
      }
    }

    // Gardiens d'ecorce : repartis autour du sanctuaire et dans le bois.
    int ecount = 0;
    if (mission.type == AventureMission::Hunt)
      ecount = missionIndex == 0 ? 4 + rng_.irange(0, 1) : 4 + rng_.irange(0, 2);
    else
      ecount = 3 + (missionIndex >= 2 ? 1 : 0);
    for (int i = 0; i < ecount; ++i) {
      bool placed = false;
      for (int attempt = 0; attempt < 100 && !placed; ++attempt) {
        float a = rng_.range(0.f, 6.2831853f);
        float rad = rng_.range(8.5f, 21.f);
        float x = std::cos(a) * rad, z = std::sin(a) * rad;
        if (tooClose(x, z, 0.f, 0.f, 8.f)) continue;
        if (tooClose(x, z, shrinePos.x, shrinePos.z, 4.2f)) continue;
        bool clash = false;
        for (const ObjNode& nd : nodes)
          if (tooClose(x, z, nd.pos.x, nd.pos.z, 2.4f)) clash = true;
        for (const EnemyNpc& e : enemies)
          if (tooClose(x, z, e.home.x, e.home.z, 2.8f)) clash = true;
        if (clash) continue;
        EnemyNpc e;
        e.pos = {x, terrainHeight(x, z), z};
        e.home = e.pos;
        e.prevPos = e.pos;
        e.maxHp = 52 + missionIndex * 11;
        if (mission.type == AventureMission::Hunt && i == 0) e.maxHp += 12;
        e.hp = e.maxHp;
        e.damage = 9 + missionIndex * 2;
        e.speed = 2.05f + rng_.range(0.f, 0.45f) + float(missionIndex) * 0.05f;
        e.attackCd = 0.4f + rng_.range(0.f, 0.9f);
        e.yaw = rng_.range(0.f, 6.2831853f);
        e.prevYaw = e.yaw;
        enemies.push_back(e);
        placed = true;
      }
    }

    // Arbres : distribution uniforme dans le disque, avec clairieres degagees.
    int targetTrees = 74 + rng_.irange(0, 8);
    for (int attempt = 0; attempt < 900 && int(trees.size()) < targetTrees; ++attempt) {
      float a = rng_.range(0.f, 6.2831853f);
      float rad = std::sqrt(rng_.unit()) * 24.6f;
      float x = std::cos(a) * rad, z = std::sin(a) * rad;
      if (tooClose(x, z, 0.f, 0.f, 8.0f)) continue;
      if (tooClose(x, z, shrinePos.x, shrinePos.z, 7.6f)) continue;
      if (tooClose(x, z, firePos.x, firePos.z, 2.3f)) continue;
      bool clash = false;
      for (const ObjNode& nd : nodes)
        if (tooClose(x, z, nd.pos.x, nd.pos.z, 2.3f)) clash = true;
      for (const EnemyNpc& e : enemies)
        if (tooClose(x, z, e.home.x, e.home.z, 2.4f)) clash = true;
      for (const WorldObj& tr : trees)
        if (tooClose(x, z, tr.x, tr.z, 2.15f)) clash = true;
      if (clash) continue;
      WorldObj tr;
      tr.x = x;
      tr.z = z;
      tr.scale = rng_.range(0.78f, 1.50f);
      tr.rot = rng_.range(0.f, 6.2831853f);
      tr.dead = rng_.unit() < 0.14f;
      float k = rng_.unit();
      int r, g, b;
      if (rng_.unit() < 0.22f) {
        r = 84 + int(k * 30.f);
        g = 86 + int(k * 28.f);
        b = 44 + int(k * 18.f);
      } else {
        r = 42 + int(k * 36.f);
        g = 84 + int(k * 60.f);
        b = 52 + int(k * 32.f);
      }
      tr.tint = 0xFF000000u | (uint32_t(r) << 16) | (uint32_t(g) << 8) | uint32_t(b);
      trees.push_back(tr);
    }

    // Rochers et buissons.
    for (int i = 0; i < 22; ++i) {
      for (int attempt = 0; attempt < 80; ++attempt) {
        float a = rng_.range(0.f, 6.2831853f);
        float rad = rng_.range(3.2f, 23.5f);
        float x = std::cos(a) * rad, z = std::sin(a) * rad;
        if (tooClose(x, z, 0.f, 0.f, 2.8f)) continue;
        if (tooClose(x, z, shrinePos.x, shrinePos.z, 3.2f)) continue;
        if (tooClose(x, z, firePos.x, firePos.z, 1.8f)) continue;
        bool clash = false;
        for (const WorldObj& tr : trees)
          if (tooClose(x, z, tr.x, tr.z, 1.25f)) clash = true;
        for (const ObjNode& nd : nodes)
          if (tooClose(x, z, nd.pos.x, nd.pos.z, 1.7f)) clash = true;
        for (const EnemyNpc& e : enemies)
          if (tooClose(x, z, e.home.x, e.home.z, 1.8f)) clash = true;
        for (const WorldObj& rk : rocks)
          if (tooClose(x, z, rk.x, rk.z, 1.5f)) clash = true;
        if (clash) continue;
        WorldObj rk;
        rk.x = x;
        rk.z = z;
        rk.scale = rng_.range(0.35f, 1.15f);
        rk.rot = rng_.range(0.f, 6.2831853f);
        int v = 214 + int(rng_.unit() * 40.f);
        rk.tint = 0xFF000000u | (uint32_t(v) << 16) | (uint32_t(v - 3) << 8) | uint32_t(v - 9);
        rocks.push_back(rk);
        break;
      }
    }
    for (int i = 0; i < 30; ++i) {
      for (int attempt = 0; attempt < 80; ++attempt) {
        float a = rng_.range(0.f, 6.2831853f);
        float rad = rng_.range(3.0f, 23.5f);
        float x = std::cos(a) * rad, z = std::sin(a) * rad;
        if (tooClose(x, z, 0.f, 0.f, 3.0f)) continue;
        if (tooClose(x, z, shrinePos.x, shrinePos.z, 3.4f)) continue;
        if (tooClose(x, z, firePos.x, firePos.z, 1.9f)) continue;
        bool clash = false;
        for (const WorldObj& tr : trees)
          if (tooClose(x, z, tr.x, tr.z, 0.85f)) clash = true;
        for (const ObjNode& nd : nodes)
          if (tooClose(x, z, nd.pos.x, nd.pos.z, 1.4f)) clash = true;
        for (const WorldObj& bu : bushes)
          if (tooClose(x, z, bu.x, bu.z, 1.3f)) clash = true;
        if (clash) continue;
        WorldObj bu;
        bu.x = x;
        bu.z = z;
        bu.scale = rng_.range(0.45f, 1.0f);
        bu.rot = rng_.range(0.f, 6.2831853f);
        bu.tint = 0xFF000000u | (uint32_t(38 + int(rng_.unit() * 18.f)) << 16) |
                  (uint32_t(62 + int(rng_.unit() * 26.f)) << 8) |
                  uint32_t(42 + int(rng_.unit() * 16.f));
        bushes.push_back(bu);
        break;
      }
    }

    if (mission.type == AventureMission::Hunt)
      mission.target = std::max(1, int(enemies.size()));
    else if (mission.type == AventureMission::Reach)
      mission.target = 1;
    else
      mission.target = std::max(1, int(nodes.size()));
  }

  void prepareMission() {
    uint32_t ms = (runSeed * 2654435761u) ^ (uint32_t(missionIndex + 1) * 0x9E3779B9u);
    AventureRng r;
    r.seed(ms ^ 0xA5A5F00Du);
    uint32_t pick = r.next() % 100u;
    AventureMission type;
    if (missionIndex == 0) {
      type = pick < 55u ? AventureMission::Hunt : AventureMission::Purify;
    } else if (missionIndex == lisiere::kMissions - 1) {
      type = pick < 55u ? AventureMission::Reach : AventureMission::Hunt;
    } else {
      type = AventureMission(pick % 4u);
      if (type == mission.type) type = AventureMission((int(type) + 1) % 4);
    }
    mission = Mission();
    mission.type = type;
    mission.rewardAmber = 3 + missionIndex * 2;
    mission.rewardArmor = missionIndex == 1;
    mission.rewardBlade = missionIndex == 3;
    static const char* titles[4][3] = {
        {"LES CRISTAUX TERNIS", "BRISER LE GIVRE D'AMBRE", "LA MEMOIRE DES PIERRES"},
        {"NETTOYER LE BOIS", "LES GARDIENS D'ECORCE", "CHASSER LA MEUTE D'OMBRE"},
        {"LE SANCTUAIRE OUBLIE", "LA CLAIRIERE DES VEILLEURS", "LE COEUR DE NOIRVEINE"},
        {"LA CUEILLETTE DES OMBRES", "BAIES DE LUNE", "LE PANIER DU VEILLEUR"},
    };
    mission.title = titles[int(type)][int(r.next() % 3u)];
    prepareWorld(ms);
    char buf[192];
    if (type == AventureMission::Purify)
      std::snprintf(buf, sizeof buf,
                    "Brisez les %d cristaux corrompus disperses dans la foret.", mission.target);
    else if (type == AventureMission::Hunt)
      std::snprintf(buf, sizeof buf, "Abattez les %d gardiens d'ecorce qui rodent.", mission.target);
    else if (type == AventureMission::Reach)
      std::snprintf(buf, sizeof buf,
                    "Rejoignez le cercle de pierres et ranimez le cristal du sanctuaire.");
    else
      std::snprintf(buf, sizeof buf, "Recoltez %d plants de baies de lune avant la nuit.",
                    mission.target);
    mission.brief = buf;
  }

  void resetPlayer(bool full) {
    playerX = 0;
    playerZ = 0;
    playerY = terrainHeight(0, 0);
    prevPlayerX = playerX;
    prevPlayerY = playerY;
    prevPlayerZ = playerZ;
    playerYaw = 0;
    prevPlayerYaw = 0;
    camYaw = 0;
    prevCamYaw = 0;
    attackT = attackCd = dodgeT = dodgeCd = invuln = hurtFlash = shakeT = 0;
    attackHitDone = false;
    animPhase = moveAmount = stepTimer = 0;
    dodgeDirX_ = dodgeDirZ_ = 0;
    if (full) {
      hp = maxHp;
      stamina = maxStamina;
    }
  }

  void resolveObstacles(float& x, float& z, float radius) const {
    auto push = [&](float ox, float oz, float orad) {
      float dx = x - ox, dz = z - oz;
      float d = std::sqrt(dx * dx + dz * dz);
      float minD = radius + orad;
      if (d < minD) {
        if (d < 1e-4f) {
          dx = 1.f;
          dz = 0.f;
          d = 1.f;
        }
        x = ox + dx / d * minD;
        z = oz + dz / d * minD;
      }
    };
    for (const WorldObj& tr : trees) push(tr.x, tr.z, 0.30f * tr.scale + 0.16f);
    for (const WorldObj& rk : rocks)
      if (rk.scale >= 0.55f) push(rk.x, rk.z, 0.50f * rk.scale);
    for (const WorldObj& m : monoliths) push(m.x, m.z, 0.62f);
    float r = std::sqrt(x * x + z * z);
    if (r > 25.4f) {
      x *= 25.4f / r;
      z *= 25.4f / r;
    }
  }

  void addItem(AventureItem id, int n, bool announce = true) {
    int idx = int(id);
    if (idx < 0 || idx >= int(AventureItem::Count)) return;
    items[size_t(idx)] = std::max(0, items[size_t(idx)] + n);
    if (id == AventureItem::Amber && n > 0) amberCollected += n;
    if (announce && n > 0) {
      toast = std::string(itemDef(idx).court) + " +" + std::to_string(n);
      toastT = 1.8f;
    }
  }

  int collectOwned(int out[12]) const {
    int n = 0;
    for (int i = 0; i < int(AventureItem::Count) && n < 12; ++i)
      if (items[size_t(i)] > 0) out[n++] = i;
    return n;
  }

  int missionProgress() const {
    if (mission.type == AventureMission::Hunt) return std::min(kills, mission.target);
    if (mission.type == AventureMission::Reach) {
      float d = std::sqrt((playerX - shrinePos.x) * (playerX - shrinePos.x) +
                          (playerZ - shrinePos.z) * (playerZ - shrinePos.z));
      return d < 2.35f ? 1 : 0;
    }
    int done = 0;
    for (const ObjNode& nd : nodes)
      if (nd.done) ++done;
    return std::min(done, mission.target);
  }

  Vec3 nearestObjective(Vec3 from, float& outDist) const {
    Vec3 best = from;
    outDist = 0.f;
    if (mission.type == AventureMission::Hunt) {
      float bd = 1e9f;
      for (const EnemyNpc& e : enemies) {
        if (!e.alive) continue;
        float dx = e.pos.x - from.x, dz = e.pos.z - from.z;
        float d = std::sqrt(dx * dx + dz * dz);
        if (d < bd) {
          bd = d;
          best = e.pos;
        }
      }
      if (bd < 1e8f) outDist = bd;
      return best;
    }
    if (mission.type == AventureMission::Reach) {
      outDist = std::sqrt((shrinePos.x - from.x) * (shrinePos.x - from.x) +
                          (shrinePos.z - from.z) * (shrinePos.z - from.z));
      return shrinePos;
    }
    float bd = 1e9f;
    for (const ObjNode& nd : nodes) {
      if (nd.done) continue;
      float dx = nd.pos.x - from.x, dz = nd.pos.z - from.z;
      float d = std::sqrt(dx * dx + dz * dz);
      if (d < bd) {
        bd = d;
        best = nd.pos;
      }
    }
    if (bd < 1e8f) outDist = bd;
    return best;
  }

  void completeMissionIfReady() {
    if (missionDone) return;
    if (missionProgress() < mission.target) return;
    missionDone = true;
    missionBannerT = 3.8f;
    addItem(AventureItem::Amber, mission.rewardAmber, false);
    addItem(AventureItem::MoonBerry, 1, false);
    std::string rew = "RECOMPENSE : " + std::to_string(mission.rewardAmber) + " AMBRE, 1 BAIE DE LUNE";
    if (mission.rewardArmor && items[size_t(AventureItem::MossArmor)] == 0) {
      addItem(AventureItem::MossArmor, 1, false);
      equippedArmor = int(AventureItem::MossArmor);
      rew += ", ARMURE DE MOUSSE";
    }
    if (mission.rewardBlade && items[size_t(AventureItem::SapBlade)] == 0) {
      addItem(AventureItem::SapBlade, 1, false);
      equippedWeapon = AventureItem::SapBlade;
      rew += ", LAME DE SEVE EQUIPEE";
    }
    lastReward = rew;
    toast = "MISSION ACCOMPLIE";
    toastT = 3.2f;
    audio.play(AudioCue::Crystal, 0.9f);
    audio.play(AudioCue::Confirm, 0.75f);
    particles.burst(Vec3{playerX, playerY + 1.2f, playerZ}, 36, 3.4f, 1.4f, 0xFFFFC46A);
  }

  void finishRun() {
    phase = AventurePhase::Victory;
    missionBannerT = 0.f;
    audio.setMusic(3, 1.0f);
    audio.play(AudioCue::Confirm, 0.8f);
    audio.play(AudioCue::Crystal, 0.7f);
    particles.burst(Vec3{playerX, playerY + 1.2f, playerZ}, 48, 3.8f, 1.8f, 0xFFFFC46A);
  }

  void restartMission(bool fullHeal) {
    prepareMission();
    resetPlayer(fullHeal);
    kills = 0;
    missionDone = false;
    missionBannerT = 0;
    hurtFlash = 0;
    invuln = 1.0f;
    phase = AventurePhase::Play;
    audio.setMusic(1, 0.8f);
    audio.play(AudioCue::Transition, 0.7f);
    toast = "MISSION RELANCEE";
    toastT = 2.0f;
  }

  void returnToTitle() { openTitle(); }

  void updateAmbient(float dt, bool activeBeacon) {
    if (dt <= 0.f) return;
    fireTimer_ -= dt;
    if (fireTimer_ <= 0.f) {
      fireTimer_ = 0.11f;
      for (int k = 0; k < 2; ++k) {
        float jx = rng_.range(-0.16f, 0.16f), jz = rng_.range(-0.16f, 0.16f);
        particles.emit({firePos.x + jx, firePos.y + 0.48f, firePos.z + jz},
                       {jx * 1.4f, 0.9f + rng_.unit() * 0.5f, jz * 1.4f},
                       0.75f + rng_.unit() * 0.55f, 1.6f, 0xFFFF9A3C);
      }
    }
    flyTimer_ -= dt;
    if (flyTimer_ <= 0.f) {
      flyTimer_ = 0.26f;
      float a = rng_.range(0.f, 6.2831853f);
      float rad = rng_.range(3.f, 11.f);
      float fx = playerX + std::cos(a) * rad, fz = playerZ + std::sin(a) * rad;
      particles.emit({fx, terrainHeight(fx, fz) + rng_.range(0.7f, 2.4f), fz},
                     {rng_.range(-0.25f, 0.25f), rng_.range(0.05f, 0.3f),
                      rng_.range(-0.25f, 0.25f)},
                     2.2f + rng_.unit() * 1.6f, 1.8f, 0xFFDCECAA);
    }
    if (activeBeacon) {
      moteTimer_ -= dt;
      if (moteTimer_ <= 0.f) {
        moteTimer_ = 0.18f;
        float a = rng_.range(0.f, 6.2831853f);
        float rr = rng_.range(0.3f, 1.1f);
        particles.emit({shrinePos.x + std::cos(a) * rr,
                        shrinePos.y + 1.0f + rng_.range(0.f, 1.5f),
                        shrinePos.z + std::sin(a) * rr},
                       {std::cos(a) * 0.15f, 0.9f, std::sin(a) * 0.15f},
                       1.6f, 1.7f, 0xFFFFC46A);
      }
    }
    particles.update(dt);
  }

  void hurtPlayer(int dmg, Vec3 from) {
    if (invuln > 0.f || phase != AventurePhase::Play || missionDone) return;
    float def = equippedArmor == int(AventureItem::MossArmor) ? 0.75f : 1.f;
    int final = std::max(1, int(float(dmg) * def + 0.5f));
    hp -= float(final);
    invuln = 0.55f;
    hurtFlash = 0.5f;
    shakeT = 0.28f;
    audio.play(AudioCue::Hit, 0.9f);
    float dx = playerX - from.x, dz = playerZ - from.z;
    float d = std::sqrt(dx * dx + dz * dz);
    if (d > 1e-4f) {
      playerX += dx / d * 0.45f;
      playerZ += dz / d * 0.45f;
    }
    particles.burst({playerX, playerY + 1.1f, playerZ}, 10, 2.2f, 0.5f, 0xFFD85A48);
    toast = "BLESSURE -" + std::to_string(final);
    toastT = 1.2f;
    if (hp <= 0.f) {
      hp = 0.f;
      phase = AventurePhase::Dead;
      audio.setMusic(0, 0.5f);
      audio.play(AudioCue::Error, 0.9f);
    }
  }

  void damageEnemy(int index, int dmg, Vec3 dir) {
    if (index < 0 || index >= int(enemies.size())) return;
    EnemyNpc& e = enemies[size_t(index)];
    if (!e.alive) return;
    e.hp -= dmg;
    e.hitFlash = 0.22f;
    e.aggro = true;
    e.pos.x += dir.x * 0.45f;
    e.pos.z += dir.z * 0.45f;
    resolveObstacles(e.pos.x, e.pos.z, 0.48f);
    e.pos.y = terrainHeight(e.pos.x, e.pos.z);
    particles.burst({e.pos.x, e.pos.y + 1.2f, e.pos.z}, 8, 2.4f, 0.45f, 0xFFFFB45A);
    audio.play(AudioCue::Hit, 0.75f);
    shakeT = std::max(shakeT, 0.12f);
    if (e.hp <= 0) {
      e.alive = false;
      e.hp = 0;
      e.deathT = 0.75f;
      ++kills;
      ++totalKills;
      particles.burst({e.pos.x, e.pos.y + 1.0f, e.pos.z}, 22, 2.8f, 0.9f, 0xFFFF9A3C);
      audio.play(AudioCue::Crystal, 0.65f);
      int am = 1 + int(lootRng_.next() % 2u);
      addItem(AventureItem::Amber, am, true);
      if ((lootRng_.next() % 100u) < 45u) addItem(AventureItem::MoonBerry, 1, true);
    }
  }

  void updatePlay(pyx::Pyxora& g, float dt) {
    totalTime += dt;
    attackCd = std::max(0.f, attackCd - dt);
    dodgeCd = std::max(0.f, dodgeCd - dt);
    invuln = std::max(0.f, invuln - dt);
    hurtFlash = std::max(0.f, hurtFlash - dt);
    shakeT = std::max(0.f, shakeT - dt);

    if (missionDone) {
      missionBannerT -= dt;
      updateAmbient(dt, false);
      if (missionBannerT <= 0.f) {
        if (missionIndex + 1 >= lisiere::kMissions) {
          finishRun();
        } else {
          ++missionIndex;
          missionDone = false;
          missionBannerT = 0.f;
          kills = 0;
          hp = std::min(maxHp, hp + 35.f);
          stamina = maxStamina;
          prepareMission();
          resetPlayer(false);
          invuln = 0.8f;
          toast = "NOUVELLE MISSION";
          toastT = 2.4f;
          audio.play(AudioCue::Transition, 0.7f);
        }
      }
      return;
    }

    if (g.pressed(pyx::Key::P) || g.pressed(pyx::Key::Escape)) {
      phase = AventurePhase::Pause;
      audio.play(AudioCue::Click, 0.6f);
      return;
    }
    if (g.pressed(pyx::Key::E)) {
      invFrom_ = AventurePhase::Play;
      invSelected = 0;
      phase = AventurePhase::Inventory;
      audio.play(AudioCue::Click, 0.6f);
      return;
    }
    if (g.click()) {
      float mxp = g.mouseX(), myp = g.mouseY();
      if (hudMenuRect().has(mxp, myp)) {
        phase = AventurePhase::Pause;
        audio.play(AudioCue::Click, 0.6f);
        return;
      }
      if (hudBagRect().has(mxp, myp)) {
        invFrom_ = AventurePhase::Play;
        invSelected = 0;
        phase = AventurePhase::Inventory;
        audio.play(AudioCue::Click, 0.6f);
        return;
      }
    }

    // Deplacement relatif a la camera, avec repli sur l'axe avant.
    float ax = g.axisX(), ay = g.axisY();
    float inLen = std::sqrt(ax * ax + ay * ay);
    if (inLen > 1.f) {
      ax /= inLen;
      ay /= inLen;
    }
    if (inLen < 0.12f) ax = ay = 0.f;
    float fwdX = std::sin(camYaw), fwdZ = std::cos(camYaw);
    // Droite ecran = cross(avant, haut) pour la camera placee derriere le joueur.
    float rgtX = -std::cos(camYaw), rgtZ = std::sin(camYaw);
    float mx = fwdX * (-ay) + rgtX * ax;
    float mz = fwdZ * (-ay) + rgtZ * ax;
    float ml = std::sqrt(mx * mx + mz * mz);
    if (ml > 1e-4f) {
      mx /= ml;
      mz /= ml;
    }

    if (g.actionPressed(0) && attackCd <= 0.f && dodgeT <= 0.f) {
      attackT = 0.38f;
      attackCd = 0.52f;
      attackYaw = playerYaw;
      attackHitDone = false;
      audio.play(AudioCue::Step, 0.45f);
    }
    if (g.actionPressed(1) && dodgeCd <= 0.f && stamina >= 22.f && dodgeT <= 0.f) {
      dodgeT = 0.26f;
      dodgeCd = 0.75f;
      stamina -= 22.f;
      invuln = std::max(invuln, 0.36f);
      if (ml > 0.1f) {
        dodgeDirX_ = mx;
        dodgeDirZ_ = mz;
      } else {
        dodgeDirX_ = std::sin(playerYaw);
        dodgeDirZ_ = std::cos(playerYaw);
      }
      audio.play(AudioCue::Jump, 0.6f);
    }

    float speed = 5.0f;
    if (dodgeT > 0.f) {
      dodgeT -= dt;
      speed = 13.5f;
      mx = dodgeDirX_;
      mz = dodgeDirZ_;
      ml = 1.f;
    }
    playerX += mx * speed * dt;
    playerZ += mz * speed * dt;
    resolveObstacles(playerX, playerZ, 0.40f);
    playerY = terrainHeight(playerX, playerZ);
    if (ml > 0.1f) {
      float targetYaw = std::atan2(mx, mz);
      playerYaw = lerpAngle(playerYaw, targetYaw, 1.f - std::exp(-dt * 12.f));
    }
    camYaw = lerpAngle(camYaw, playerYaw, 1.f - std::exp(-dt * (dodgeT > 0.f ? 5.f : 2.6f)));
    moveAmount = (dodgeT > 0.f) ? 1.f : smooth01(ml);
    animPhase += dt * (dodgeT > 0.f ? 18.f : 9.5f) * (0.25f + 0.75f * moveAmount);
    stamina = std::min(maxStamina, stamina + dt * 17.f);
    if (ml > 0.1f && dodgeT <= 0.f) {
      stepTimer -= dt;
      if (stepTimer <= 0.f) {
        stepTimer = 0.33f;
        audio.play(AudioCue::Step, 0.32f);
        particles.emit({playerX - mx * 0.25f, playerY + 0.08f, playerZ - mz * 0.25f},
                       {-mx * 0.4f, 0.35f, -mz * 0.4f}, 0.45f, 1.6f, 0xFF8C806A);
      }
    } else {
      stepTimer = 0.f;
    }

    // Coup de hache : detection a mi-animation.
    if (attackT > 0.f) {
      attackT -= dt;
      float elapsed = 0.38f - std::max(0.f, attackT);
      if (!attackHitDone && elapsed >= 0.14f) {
        attackHitDone = true;
        float fx = std::sin(playerYaw), fz = std::cos(playerYaw);
        int wd = weaponDamage();
        for (size_t i = 0; i < enemies.size(); ++i) {
          EnemyNpc& e = enemies[i];
          if (!e.alive) continue;
          float dx = e.pos.x - playerX, dz = e.pos.z - playerZ;
          float d = std::sqrt(dx * dx + dz * dz);
          if (d > 2.75f) continue;
          float align = d > 1e-4f ? (dx * fx + dz * fz) / d : 1.f;
          if (align < 0.05f) continue;
          int dmg = wd + int(lootRng_.next() % 7u) - 3;
          Vec3 dir = d > 1e-4f ? Vec3{dx / d, 0.f, dz / d} : Vec3{fx, 0.f, fz};
          damageEnemy(int(i), dmg, dir);
        }
        for (ObjNode& nd : nodes) {
          if (nd.done || nd.kind != 0) continue;
          float dx = nd.pos.x - playerX, dz = nd.pos.z - playerZ;
          if (dx * dx + dz * dz > 2.7f * 2.7f) continue;
          nd.done = true;
          particles.burst({nd.pos.x, nd.pos.y + 0.7f, nd.pos.z}, 18, 2.8f, 0.8f, 0xFFFF9A3C);
          addItem(AventureItem::Amber, 1 + int(lootRng_.next() % 2u), true);
          audio.play(AudioCue::Crystal, 0.8f);
        }
      }
    }

    // Ramassage au contact : cristaux ternis et baies de lune.
    for (ObjNode& nd : nodes) {
      if (nd.done) continue;
      float dx = nd.pos.x - playerX, dz = nd.pos.z - playerZ;
      if (dx * dx + dz * dz > 1.35f * 1.35f) continue;
      nd.done = true;
      if (nd.kind == 0) {
        particles.burst({nd.pos.x, nd.pos.y + 0.7f, nd.pos.z}, 18, 2.8f, 0.8f, 0xFFFF9A3C);
        addItem(AventureItem::Amber, 1 + int(lootRng_.next() % 2u), true);
        audio.play(AudioCue::Crystal, 0.75f);
      } else {
        particles.burst({nd.pos.x, nd.pos.y + 0.6f, nd.pos.z}, 14, 2.2f, 0.7f, 0xFFB9EFD8);
        addItem(AventureItem::MoonBerry, 1, true);
        audio.play(AudioCue::Pickup, 0.8f);
      }
    }

    // IA des gardiens : patrouille, poursuite, corps a corps.
    bool anyAggro = false;
    for (size_t i = 0; i < enemies.size(); ++i) {
      EnemyNpc& e = enemies[i];
      if (!e.alive) {
        if (e.deathT > 0.f) e.deathT -= dt;
        continue;
      }
      e.hitFlash = std::max(0.f, e.hitFlash - dt);
      e.attackCd = std::max(0.f, e.attackCd - dt);
      float dx = playerX - e.pos.x, dz = playerZ - e.pos.z;
      float d = std::sqrt(dx * dx + dz * dz);
      if (!e.aggro && d < 13.f) e.aggro = true;
      if (e.aggro) anyAggro = true;
      if (e.windup > 0.f) {
        e.windup -= dt;
        if (d > 1e-3f) e.yaw = lerpAngle(e.yaw, std::atan2(dx, dz), 1.f - std::exp(-dt * 8.f));
        if (e.windup <= 0.f) {
          if (d < 2.45f) hurtPlayer(e.damage, e.pos);
          e.attackCd = 1.45f + rng_.unit() * 0.35f;
          if (phase == AventurePhase::Dead) break;
        }
      } else if (e.aggro) {
        if (d < 2.05f) {
          if (e.attackCd <= 0.f) e.windup = 0.45f;
        } else {
          float sp = e.speed * (e.hp < e.maxHp * 0.35f ? 1.12f : 1.f);
          e.pos.x += dx / d * sp * dt;
          e.pos.z += dz / d * sp * dt;
          e.yaw = lerpAngle(e.yaw, std::atan2(dx, dz), 1.f - std::exp(-dt * 7.f));
        }
      } else {
        float ang = t * 0.25f + float(i) * 1.3f;
        float tx = e.home.x + std::cos(ang) * 1.8f, tz = e.home.z + std::sin(ang) * 1.8f;
        float pdx = tx - e.pos.x, pdz = tz - e.pos.z;
        float pd = std::sqrt(pdx * pdx + pdz * pdz);
        if (pd > 0.15f) {
          e.pos.x += pdx / pd * 0.85f * dt;
          e.pos.z += pdz / pd * 0.85f * dt;
          e.yaw = lerpAngle(e.yaw, std::atan2(pdx, pdz), 1.f - std::exp(-dt * 3.f));
        }
      }
      resolveObstacles(e.pos.x, e.pos.z, 0.48f);
      e.pos.y = terrainHeight(e.pos.x, e.pos.z);
    }
    // Separation douce entre gardiens pour eviter les superpositions.
    for (size_t i = 0; i < enemies.size(); ++i) {
      if (!enemies[i].alive) continue;
      for (size_t j = i + 1; j < enemies.size(); ++j) {
        if (!enemies[j].alive) continue;
        float dx = enemies[j].pos.x - enemies[i].pos.x;
        float dz = enemies[j].pos.z - enemies[i].pos.z;
        float d = std::sqrt(dx * dx + dz * dz);
        if (d > 1e-4f && d < 0.95f) {
          float push = (0.95f - d) * 0.5f;
          enemies[i].pos.x -= dx / d * push;
          enemies[i].pos.z -= dz / d * push;
          enemies[j].pos.x += dx / d * push;
          enemies[j].pos.z += dz / d * push;
        }
      }
    }
    audio.setMusic(anyAggro ? 2 : 1, 0.9f);
    updateAmbient(dt, mission.type == AventureMission::Reach);
    completeMissionIfReady();
  }

 public:
  // ---------------------------------------------------------- rendu et camera
  void updateDynamicRes(const pyx::Settings& st, float frameMs) {
    int wanted = st.internalRes;
    if (!st.dynamicRes) {
      activeRes = wanted;
      slowFrames = fastFrames = 0;
      return;
    }
    if (activeRes > wanted) activeRes = wanted;
    float budget = st.targetFrameMs() > 0.f ? st.targetFrameMs() : 16.67f;
    if (frameMs <= 0.f) return;
    if (frameMs > budget * 1.15f) {
      ++slowFrames;
      fastFrames = 0;
      if (slowFrames >= 20 && activeRes > 0) {
        --activeRes;
        slowFrames = 0;
      }
    } else if (frameMs < budget * 0.72f) {
      ++fastFrames;
      slowFrames = 0;
      if (fastFrames >= 90 && activeRes < wanted) {
        ++activeRes;
        fastFrames = 0;
      }
    } else {
      slowFrames = fastFrames = 0;
    }
  }

  void setupCamera(float alpha) {
    Vec3 p = lerp3({prevPlayerX, prevPlayerY, prevPlayerZ}, {playerX, playerY, playerZ}, alpha);
    float yaw = lerpAngle(prevCamYaw, camYaw, alpha);
    float dist = 6.4f, height = 3.15f;
    if (phase == AventurePhase::Dead || phase == AventurePhase::Victory) {
      dist = 7.6f;
      height = 4.6f;
    }
    float fx = std::sin(yaw), fz = std::cos(yaw);
    Vec3 pos{p.x - fx * dist, p.y + height, p.z - fz * dist};
    float minY = terrainHeight(pos.x, pos.z) + 1.15f;
    if (pos.y < minY) pos.y = minY;
    if (shakeT > 0.f) {
      float sh = shakeT * 0.16f;
      pos.x += std::sin(t * 73.f) * sh;
      pos.y += std::cos(t * 61.f) * sh * 0.6f;
    }
    cam.position = pos;
    cam.target = {p.x, p.y + 1.32f, p.z};
    cam.fovY = 0.98f;
  }

  void computeTitleCamera(float tr) {
    float a = tr * 0.085f + 0.9f;
    float rad = 4.25f + 0.25f * std::sin(tr * 0.13f);
    float h = 2.35f + 0.16f * std::cos(tr * 0.17f);
    cam.position = {std::cos(a) * rad, h, std::sin(a) * rad};
    cam.target = {0.35f, 1.22f, 0.25f};
    cam.fovY = 0.95f;
  }

  void computeCineCamera(float ct) {
    ct = std::clamp(ct, 0.f, 21.f);
    if (ct < 3.4f) {
      float k = smooth01(ct / 3.4f);
      float ang = -0.95f + k * 1.15f;
      float rad = 23.f - k * 6.5f;
      float h = 15.5f - k * 5.2f;
      Vec3 pos{std::cos(ang) * rad, h, std::sin(ang) * rad};
      cam.position = pos;
      cam.target = {0.f, 1.1f, 0.f};
    } else if (ct < 7.0f) {
      float k = smooth01((ct - 3.4f) / 3.6f);
      float ang = 0.85f + k * 1.6f;
      float rad = 4.0f - k * 0.6f;
      Vec3 pos{std::cos(ang) * rad, 2.05f - k * 0.25f + std::sin(ct * 1.7f) * 0.04f,
               std::sin(ang) * rad};
      float th = terrainHeight(pos.x, pos.z) + 1.35f;
      if (pos.y < th) pos.y = th;
      cam.position = pos;
      cam.target = {0.f, 1.28f, 0.1f};
    } else {
      float k = smooth01((ct - 7.0f) / 3.5f);
      float ang = 2.15f + k * 1.2f;
      float rad = 6.3f - k * 1.0f;
      Vec3 pos{shrinePos.x + std::cos(ang) * rad, shrinePos.y + 2.8f - k * 0.35f,
               shrinePos.z + std::sin(ang) * rad};
      float th = terrainHeight(pos.x, pos.z) + 1.35f;
      if (pos.y < th) pos.y = th;
      cam.position = pos;
      cam.target = {shrinePos.x, shrinePos.y + 1.55f, shrinePos.z};
    }
    cam.fovY = 1.0f;
  }

  static uint32_t mixColor(uint32_t a, uint32_t b, float k) {
    k = std::clamp(k, 0.f, 1.f);
    int ar = int((a >> 16) & 255u), ag = int((a >> 8) & 255u), ab = int(a & 255u);
    int br = int((b >> 16) & 255u), bg = int((b >> 8) & 255u), bb = int(b & 255u);
    int r = ar + int(float(br - ar) * k);
    int g = ag + int(float(bg - ag) * k);
    int bl = ab + int(float(bb - ab) * k);
    return 0xFF000000u | (uint32_t(std::clamp(r, 0, 255)) << 16) |
           (uint32_t(std::clamp(g, 0, 255)) << 8) | uint32_t(std::clamp(bl, 0, 255));
  }

  static pyx::Color fadeColor(pyx::Color c, float k) {
    k = std::clamp(k, 0.f, 1.f);
    return pyx::rgb(c.r, c.g, c.b, int(float(c.a) * k + 0.5f));
  }

  void buildSceneItems(const pyx::Settings& st, float alpha, int rw, int rhF) {
    (void)rw;
    (void)rhF;
    const float tr = prevT + (t - prevT) * alpha;
    sceneItems_.clear();

    ren.linearPipeline = true;
    ren.exposure = st.quality == 0 ? 1.08f : (st.quality == 1 ? 1.2f : 1.28f);
    ren.fogDensity = 0.024f;
    ren.fogStart = 7.5f;
    ren.fogColor = 0xFF0B1317u;
    ren.bloom = st.effects;
    ren.bloomStrength = st.quality == 2 ? 0.46f : 0.38f;
    ren.fxaa = st.quality >= 1;

    light.direction = normalize({-0.42f, -1.f, -0.30f});
    light.color = {0.60f, 0.74f, 0.92f};
    light.intensity = 1.05f;
    light.ambient = 0.27f;
    light.shadows = st.shadows;

    Vec3 pp = lerp3({prevPlayerX, prevPlayerY, prevPlayerZ}, {playerX, playerY, playerZ}, alpha);
    float yawP = lerpAngle(prevPlayerYaw, playerYaw, alpha);

    ren.pointLights.clear();
    float fireWave = std::sin(tr * 9.1f) * 0.5f + 0.5f;
    ren.pointLights.push_back({{firePos.x, firePos.y + 1.15f, firePos.z},
                               {1.f, 0.60f, 0.28f}, 2.4f + fireWave * 0.6f, 9.5f});
    bool reachMission = mission.type == AventureMission::Reach &&
                        phase != AventurePhase::Title && phase != AventurePhase::Intro;
    float beacon = reachMission ? 2.8f + 0.5f * std::sin(tr * 3.f) : 0.9f;
    ren.pointLights.push_back({{shrinePos.x, shrinePos.y + 1.5f, shrinePos.z},
                               {1.f, 0.72f, 0.38f}, beacon, 9.5f});
    ren.pointLights.push_back({{pp.x, pp.y + 1.6f, pp.z}, {1.f, 0.74f, 0.46f}, 1.15f, 6.5f});

    const bool useTex = st.textures;
    auto applyTex = [&](Material& m, const Image* t, const Image* n, const Image* r, float u,
                        float v) {
      if (!useTex) return;
      m.texture = t;
      m.normalMap = n;
      m.roughnessMap = r;
      m.filtered = true;
      m.uvScaleU = u;
      m.uvScaleV = v;
    };

    // Sol forestier.
    {
      DrawItem ground;
      ground.mesh = &terrainMesh_;
      applyTex(ground.material, &floorTex_, &floorNormal_, &floorRough_, 18.f, 18.f);
      ground.material.color = useTex ? 0xFFFFFFFFu : 0xFF4E4739u;
      ground.material.roughness = 0.93f;
      ground.material.metallic = 0.f;
      ground.material.normalStrength = 0.9f;
      ground.material.specular = 0.06f;
      ground.castShadow = false;
      sceneItems_.push_back(ground);
    }

    // Arbres : tronc texture + houppier teinte, leger balancement.
    for (const WorldObj& trObj : trees) {
      Vec3 base{trObj.x, terrainHeight(trObj.x, trObj.z), trObj.z};
      DrawItem trunkItem;
      trunkItem.mesh = &trunkMesh_;
      float ys = trObj.scale * (trObj.dead ? 1.08f : 1.f);
      trunkItem.model = Mat4::translation(base) * Mat4::rotationY(trObj.rot) *
                        Mat4::scale({trObj.scale, ys, trObj.scale});
      applyTex(trunkItem.material, &barkTex_, &barkNormal_, &barkRough_, 1.2f, 2.2f);
      trunkItem.material.color = trObj.dead ? 0xFF9A8E80u : 0xFFFFFFFFu;
      trunkItem.material.roughness = 0.9f;
      trunkItem.material.specular = 0.08f;
      trunkItem.material.normalStrength = 1.f;
      trunkItem.castShadow = !trObj.dead;
      sceneItems_.push_back(trunkItem);
      if (!trObj.dead) {
        DrawItem canopy;
        canopy.mesh = &canopyMesh_;
        float sway = std::sin(tr * 0.9f + trObj.x * 0.7f) * 0.014f;
        canopy.model = Mat4::translation(base) * Mat4::rotationY(trObj.rot) *
                       Mat4::rotationZ(sway) *
                       Mat4::scale({trObj.scale, trObj.scale, trObj.scale});
        applyTex(canopy.material, &leafTex_, &leafNormal_, &leafRough_, 2.f, 2.f);
        canopy.material.color = trObj.tint;
        canopy.material.roughness = 0.86f;
        canopy.material.specular = 0.1f;
        canopy.material.normalStrength = 0.7f;
        canopy.castShadow = true;
        sceneItems_.push_back(canopy);
      }
    }

    // Rochers.
    for (const WorldObj& rk : rocks) {
      DrawItem it;
      it.mesh = &rockMesh_;
      float gy = terrainHeight(rk.x, rk.z) + 0.30f * rk.scale;
      it.model = Mat4::translation({rk.x, gy, rk.z}) * Mat4::rotationY(rk.rot) *
                 Mat4::scale({rk.scale * 1.25f, rk.scale * 0.92f, rk.scale * 1.12f});
      applyTex(it.material, &rockTex_, &rockNormal_, &rockRough_, 1.f, 1.f);
      it.material.color = rk.tint;
      it.material.roughness = 0.9f;
      it.material.specular = 0.1f;
      it.material.normalStrength = 0.9f;
      it.castShadow = true;
      sceneItems_.push_back(it);
    }

    // Buissons.
    for (const WorldObj& bu : bushes) {
      DrawItem it;
      it.mesh = &bushMesh_;
      it.model = Mat4::translation({bu.x, terrainHeight(bu.x, bu.z), bu.z}) *
                 Mat4::rotationY(bu.rot) * Mat4::scale({bu.scale, bu.scale, bu.scale});
      applyTex(it.material, &leafTex_, &leafNormal_, &leafRough_, 1.f, 1.f);
      it.material.color = bu.tint;
      it.material.roughness = 0.9f;
      it.material.specular = 0.08f;
      it.material.normalStrength = 0.6f;
      it.castShadow = false;
      sceneItems_.push_back(it);
    }

    // Monolithes du sanctuaire avec rune d'ambre.
    for (const WorldObj& mo : monoliths) {
      float gy = terrainHeight(mo.x, mo.z);
      DrawItem it;
      it.mesh = &monolithMesh_;
      it.model = Mat4::translation({mo.x, gy, mo.z}) * Mat4::rotationY(mo.rot) *
                 Mat4::scale({mo.scale, mo.scale, mo.scale});
      applyTex(it.material, &rockTex_, &rockNormal_, &rockRough_, 1.f, 2.f);
      it.material.color = 0xFF979A98u;
      it.material.roughness = 0.92f;
      it.material.specular = 0.1f;
      it.material.normalStrength = 0.9f;
      it.castShadow = true;
      sceneItems_.push_back(it);

      DrawItem rune;
      rune.mesh = &crystalMesh_;
      rune.model = Mat4::translation({mo.x, gy + 2.55f * mo.scale, mo.z}) *
                   Mat4::rotationY(tr * 0.4f + mo.rot) * Mat4::scale({0.2f, 0.24f, 0.2f});
      rune.material.color = 0xFFFFB45Au;
      rune.material.roughness = 0.22f;
      rune.material.metallic = 0.15f;
      rune.material.reflectivity = 0.4f;
      rune.material.emissive = 0.72f + 0.22f * std::sin(tr * 2.4f + mo.x);
      rune.castShadow = false;
      sceneItems_.push_back(rune);
    }

    // Sanctuaire : socle, cristal flottant, faisceau en mission sanctuaire.
    {
      float sy = shrinePos.y;
      DrawItem ped;
      ped.mesh = &pedestalMesh_;
      ped.model = Mat4::translation({shrinePos.x, sy, shrinePos.z});
      applyTex(ped.material, &rockTex_, &rockNormal_, &rockRough_, 2.f, 1.f);
      ped.material.color = 0xFF9C9E9Au;
      ped.material.roughness = 0.86f;
      ped.material.specular = 0.12f;
      ped.material.normalStrength = 0.8f;
      sceneItems_.push_back(ped);

      float bob = 0.06f * std::sin(tr * 1.4f);
      DrawItem gem;
      gem.mesh = &crystalMesh_;
      gem.model = Mat4::translation({shrinePos.x, sy + 1.02f + bob, shrinePos.z}) *
                  Mat4::rotationY(tr * 0.55f) * Mat4::scale({1.0f, 1.05f, 1.0f});
      gem.material.color = reachMission ? 0xFFFFC46Au : 0xFF9FD6CCu;
      gem.material.roughness = 0.18f;
      gem.material.metallic = 0.15f;
      gem.material.reflectivity = 0.5f;
      gem.material.specular = 0.9f;
      gem.material.emissive = reachMission ? 0.85f + 0.2f * std::sin(tr * 3.f)
                                           : 0.42f + 0.12f * std::sin(tr * 1.8f);
      gem.castShadow = false;
      sceneItems_.push_back(gem);

      if (reachMission) {
        DrawItem beam;
        beam.mesh = &beamMesh_;
        beam.model = Mat4::translation({shrinePos.x, sy + 2.2f, shrinePos.z}) *
                     Mat4::scale({2.6f, 14.f, 2.6f});
        beam.material.color = 0xFFFFC46Au;
        beam.material.roughness = 0.5f;
        beam.material.emissive = 0.8f + 0.2f * std::sin(tr * 2.2f);
        beam.castShadow = false;
        sceneItems_.push_back(beam);
      }
    }

    // Brasero du campement.
    {
      float fy = firePos.y;
      DrawItem logs;
      logs.mesh = &logsMesh_;
      logs.model = Mat4::translation({firePos.x, fy, firePos.z});
      applyTex(logs.material, &barkTex_, &barkNormal_, &barkRough_, 1.f, 1.f);
      logs.material.color = 0xFFB49878u;
      logs.material.roughness = 0.9f;
      logs.material.specular = 0.08f;
      sceneItems_.push_back(logs);
      for (int i = 0; i < 3; ++i) {
        float ang = 2.0943951f * float(i) + tr * 1.4f;
        float rr = 0.12f;
        float sc = 0.78f - 0.13f * float(i);
        DrawItem flame;
        flame.mesh = &flameMesh_;
        flame.model =
            Mat4::translation({firePos.x + std::cos(ang) * rr,
                               fy + 0.42f,
                               firePos.z + std::sin(ang) * rr}) *
            Mat4::rotationY(tr * 1.2f + float(i)) *
            Mat4::scale({sc, sc * (1.05f + 0.18f * std::sin(tr * 8.5f + float(i) * 1.7f)), sc});
        flame.material.color = i == 0 ? 0xFFFFB046u : 0xFFFF7E30u;
        flame.material.roughness = 0.35f;
        flame.material.metallic = 0.05f;
        flame.material.emissive = 1.9f - float(i) * 0.25f;
        flame.castShadow = false;
        sceneItems_.push_back(flame);
      }
    }

    // Objects d'objectif : cristaux ternis et baies de lune.
    for (size_t i = 0; i < nodes.size(); ++i) {
      const ObjNode& nd = nodes[i];
      if (nd.done) continue;
      if (nd.kind == 0) {
        DrawItem c;
        c.mesh = &crystalMesh_;
        float bob = 0.42f + 0.08f * std::sin(tr * 2.1f + float(i));
        c.model = Mat4::translation({nd.pos.x, nd.pos.y + bob, nd.pos.z}) *
                  Mat4::rotationY(tr * 0.9f + float(i) * 1.3f) *
                  Mat4::scale({0.72f, 0.88f, 0.72f});
        c.material.color = 0xFFC26A3Eu;
        c.material.roughness = 0.2f;
        c.material.metallic = 0.2f;
        c.material.reflectivity = 0.42f;
        c.material.specular = 0.85f;
        c.material.emissive = 0.55f + 0.22f * std::sin(tr * 2.6f + float(i));
        c.castShadow = true;
        sceneItems_.push_back(c);
      } else {
        DrawItem b;
        b.mesh = &berryMesh_;
        b.model = Mat4::translation({nd.pos.x, nd.pos.y, nd.pos.z}) *
                  Mat4::rotationY(float(i) * 1.1f) * Mat4::scale({1.7f, 1.7f, 1.7f});
        b.material.color = 0xFFA9E6C9u;
        b.material.roughness = 0.4f;
        b.material.metallic = 0.f;
        b.material.emissive = 0.36f + 0.1f * std::sin(tr * 2.2f + float(i));
        b.castShadow = true;
        sceneItems_.push_back(b);
      }
    }

    // Veilleur : membre par membre, anime par la marche, l'esquive et le coup de hache.
    auto pushPart = [&](const Mesh* mesh, const Mat4& model, uint32_t color, float rough,
                        float metal = 0.f, float emis = 0.f) {
      DrawItem it;
      it.mesh = mesh;
      it.model = model;
      it.material.color = color;
      it.material.roughness = rough;
      it.material.metallic = metal;
      it.material.emissive = emis;
      it.material.specular = 0.22f;
      it.castShadow = true;
      sceneItems_.push_back(it);
    };
    {
      float bob = std::sin(animPhase * 2.f) * 0.035f * moveAmount;
      Mat4 base = Mat4::translation({pp.x, pp.y + bob, pp.z}) * Mat4::rotationY(yawP);
      float swing = std::sin(animPhase) * 0.62f * moveAmount;
      float legR = swing, legL = -swing;
      float armR = -swing * 0.8f, armL = swing * 0.8f;
      if (dodgeT > 0.f) {
        legR = 0.55f;
        legL = -0.50f;
        armR = 0.55f;
        armL = 0.30f;
      }
      if (attackT > 0.f) {
        float frac = 1.f - std::clamp(attackT / 0.38f, 0.f, 1.f);
        if (frac < 0.30f)
          armR = -0.45f + 2.90f * smooth01(frac / 0.30f);
        else
          armR = 2.45f - 1.40f * smooth01((frac - 0.30f) / 0.38f);
        armL = -0.35f;
      }
      pushPart(&pTorso_, base * Mat4::translation({0, 0.84f, 0}), 0xFF3C4A3Eu, 0.86f);
      pushPart(&pHead_, base * Mat4::translation({0, 1.815f, -0.015f}) *
                            Mat4::scale({1.06f, 1.04f, 1.06f}),
               0xFF2C342Cu, 0.9f);
      pushPart(&pHead_, base * Mat4::translation({0, 1.79f, 0.075f}) *
                            Mat4::scale({0.86f, 0.90f, 0.82f}),
               0xFFB8967Au, 0.7f);
      pushPart(&pLeg_, base * Mat4::translation({0.155f, 0.86f, 0}) *
                           Mat4::rotationX(3.14159265f - legR),
               0xFF3A3128u, 0.86f);
      pushPart(&pLeg_, base * Mat4::translation({-0.155f, 0.86f, 0}) *
                           Mat4::rotationX(3.14159265f - legL),
               0xFF3A3128u, 0.86f);
      Mat4 shoulderL = base * Mat4::translation({-0.355f, 1.60f, 0}) * Mat4::rotationZ(-0.10f) *
                       Mat4::rotationX(3.14159265f - armL);
      pushPart(&pArm_, shoulderL, 0xFF465546u, 0.85f);
      Mat4 shoulderR = base * Mat4::translation({0.355f, 1.60f, 0}) * Mat4::rotationZ(0.10f) *
                       Mat4::rotationX(3.14159265f - armR);
      pushPart(&pArm_, shoulderR, 0xFF465546u, 0.85f);
      Mat4 hand = shoulderR * Mat4::translation({0, 0.54f, 0}) * Mat4::rotationX(3.14159265f) *
                  Mat4::rotationZ(0.18f);
      bool sap = equippedWeapon == AventureItem::SapBlade;
      DrawItem blade;
      blade.mesh = &swordBladeMesh_;
      blade.model = hand * Mat4::scale({1.f, 1.1f, 1.f});
      blade.material.color = sap ? 0xFFDCC878u : 0xFFBFC8CCu;
      blade.material.roughness = 0.26f;
      blade.material.metallic = 0.72f;
      blade.material.reflectivity = 0.45f;
      blade.material.emissive = sap ? 0.28f : 0.f;
      blade.material.specular = 0.7f;
      sceneItems_.push_back(blade);
      DrawItem hilt;
      hilt.mesh = &swordHiltMesh_;
      hilt.model = hand;
      hilt.material.color = 0xFF6A4C2Eu;
      hilt.material.roughness = 0.5f;
      hilt.material.metallic = 0.35f;
      hilt.material.specular = 0.4f;
      sceneItems_.push_back(hilt);
    }

    // Gardiens d'ecorce : corps massif, bras mobiles, yeux braise.
    for (size_t i = 0; i < enemies.size(); ++i) {
      const EnemyNpc& e = enemies[i];
      if (!e.alive && e.deathT <= 0.f) continue;
      Vec3 ep = lerp3(e.prevPos, e.pos, alpha);
      float eyaw = lerpAngle(e.prevYaw, e.yaw, alpha);
      float deathK = e.alive ? 1.f : std::clamp(e.deathT / 0.75f, 0.f, 1.f);
      float sink = 1.f - deathK;
      float bob = e.alive ? std::sin(tr * 5.f + float(i) * 1.7f) * (e.aggro ? 0.04f : 0.02f) : 0.f;
      Mat4 base = Mat4::translation({ep.x, ep.y + bob - sink * 0.35f, ep.z}) *
                  Mat4::rotationY(eyaw + sink * 1.25f) *
                  Mat4::scale({1.f, e.alive ? 1.f : std::max(0.15f, deathK), 1.f});
      uint32_t bodyCol = 0xFFE8D8C0u;
      if (e.hitFlash > 0.f) bodyCol = mixColor(bodyCol, 0xFFFFF0D8u, std::clamp(e.hitFlash / 0.22f, 0.f, 1.f));
      if (!e.alive) bodyCol = mixColor(bodyCol, 0xFF8A8078u, sink);

      DrawItem body;
      body.mesh = &enemyBodyMesh_;
      body.model = base;
      applyTex(body.material, &barkTex_, &barkNormal_, &barkRough_, 1.2f, 1.6f);
      body.material.color = bodyCol;
      body.material.roughness = 0.86f;
      body.material.specular = 0.12f;
      body.material.normalStrength = 0.9f;
      body.castShadow = true;
      sceneItems_.push_back(body);

      float armRaise = 0.f;
      if (e.windup > 0.f) armRaise = 0.3f + (1.f - std::clamp(e.windup / 0.45f, 0.f, 1.f)) * 1.9f;
      float armSwing = e.alive ? std::sin(tr * 4.f + float(i)) * 0.24f : 0.f;
      float angA = e.windup > 0.f ? armRaise : (armSwing + 0.15f);
      for (int side = 0; side < 2; ++side) {
        float sx = side == 0 ? 0.56f : -0.56f;
        Mat4 arm = base * Mat4::translation({sx, 1.52f, 0.04f}) * Mat4::rotationZ(sx * 0.22f) *
                   Mat4::rotationX(3.14159265f - angA);
        DrawItem armItem;
        armItem.mesh = &enemyArmMesh_;
        armItem.model = arm;
        armItem.material.color = 0xFFD0BEA6u;
        applyTex(armItem.material, &barkTex_, &barkNormal_, &barkRough_, 0.8f, 1.2f);
        if (!e.alive) armItem.material.color = mixColor(armItem.material.color, 0xFF8A8078u, sink);
        armItem.material.roughness = 0.88f;
        armItem.material.specular = 0.1f;
        armItem.castShadow = true;
        sceneItems_.push_back(armItem);
      }
      if (e.alive) {
        DrawItem eyes;
        eyes.mesh = &enemyEyesMesh_;
        eyes.model = base;
        eyes.material.color = 0xFFFF7A3Cu;
        eyes.material.roughness = 0.3f;
        eyes.material.emissive = 1.6f;
        eyes.castShadow = false;
        sceneItems_.push_back(eyes);
      }
    }
  }

  void render(pyx::Pyxora& g, const pyx::Settings& st, float alpha) {
    if (!inited) init();
    updateDynamicRes(st, g.frameMs());
    const int rw = activeRes == 0 ? 640 : (activeRes == 1 ? 960 : 1280);
    const int rh = activeRes == 0 ? 360 : (activeRes == 1 ? 540 : 720);
    alpha = std::clamp(alpha, 0.f, 1.f);
    const float tr = prevT + (t - prevT) * alpha;
    if (phase == AventurePhase::Intro) {
      computeCineCamera(prevCineTime + (cineTime - prevCineTime) * alpha);
    } else if (phase == AventurePhase::Title || phase == AventurePhase::Help ||
               phase == AventurePhase::Fiche) {
      computeTitleCamera(tr);
    } else {
      setupCamera(alpha);
    }
    cam.update(rw, rh);
    buildSceneItems(st, alpha, rw, rh);

    lastBackend = 0;
    if (st.engine3d != 1) {
      if (!vkInitTried) {
        vkInitTried = true;
        vkReady = vk.init();
      }
      if (vkReady) {
        pyx::Canvas& cv = *g.canvas();
        if (vk.render(sceneItems_, cam, light, ren, particles, st.quality, rw, rh,
                      0xFF05090Bu, 0xFF162126u)) {
          if (vk.presentFinal(nullptr, 0, 0, cv.w(), cv.h(), cv.data())) {
            lastBackend = 10;
            drawUI(g, st);
            g.drawTouchOverlay();
            return;
          }
          vk.cancelFrame();
        }
      }
    }

#ifdef __ANDROID__
    if (st.engine3d != 2) {
      int backend = g.gpuBegin();
      if (backend > 0) {
        if (gpu.render(sceneItems_, cam, light, ren, particles, st, rw, rh, backend,
                       g.gpuEpoch(), 0xFF05090Bu, 0xFF162126u)) {
          pyx::Canvas& cv = *g.canvas();
          cv.beginOverlay();
          drawUI(g, st);
          g.drawTouchOverlay();
          gpu.drawOverlay(cv);
          g.gpuEnd();
          lastBackend = backend;
          return;
        }
      }
    }
#endif

    if (ren.w != rw || ren.h != rh) ren.resize(rw, rh);
    ren.clearGradient(0xFF05090Bu, 0xFF162126u);
    ren.render(sceneItems_, cam, light, false);
    if (st.effects) particles.draw(ren, cam);
    ren.postProcess();

    pyx::Canvas& cv = *g.canvas();
    const int W = cv.w(), H = cv.h();
    if (mapW_ != W || mapRW_ != rw) {
      mapW_ = W;
      mapRW_ = rw;
      xmap_.resize(size_t(W));
      for (int x = 0; x < W; ++x) xmap_[size_t(x)] = std::min(rw - 1, x * rw / W);
    }
    for (int y = 0; y < H; ++y) {
      int sy = std::min(rh - 1, y * rh / H);
      const uint32_t* row = &ren.color[size_t(sy) * rw];
      for (int x = 0; x < W; ++x) cv.put(x, y, row[xmap_[size_t(x)]]);
    }
    drawUI(g, st);
    g.drawTouchOverlay();
  }

  // ---------------------------------------------------------------- interface
  static std::vector<std::string> wrapText(const pyx::Pyxora& g, const std::string& s, float maxW,
                                           int scale) {
    std::vector<std::string> lines;
    std::string cur;
    size_t i = 0;
    while (i < s.size()) {
      while (i < s.size() && s[i] == ' ') ++i;
      size_t j = i;
      while (j < s.size() && s[j] != ' ') ++j;
      if (j > i) {
        std::string word = s.substr(i, j - i);
        std::string test = cur.empty() ? word : cur + " " + word;
        if (!cur.empty() && g.textWidth(test, scale) > maxW) {
          lines.push_back(cur);
          cur = word;
        } else {
          cur = test;
        }
      }
      i = j;
    }
    if (!cur.empty()) lines.push_back(cur);
    return lines;
  }

  void drawWrapped(pyx::Pyxora& g, float x, float y, const std::string& s, float maxW,
                   pyx::Color c, int scale = 2, int maxLines = 6, float lineH = 19.f) {
    std::vector<std::string> lines = wrapText(g, s, maxW, scale);
    for (int i = 0; i < int(lines.size()) && i < maxLines; ++i)
      g.text(x, y + float(i) * lineH, lines[size_t(i)], c, scale);
  }

  static void drawPanel(pyx::Canvas& cv, float x, float y, float w, float h, pyx::Color fill) {
    cv.roundRectAA(x, y, w, h, 6.f, fill);
    cv.roundRectStrokeAA(x, y, w, h, 6.f, 1.2f, lisiere_ui::line);
  }

  void drawButton(pyx::Pyxora& g, const Btn& b, bool hovered, bool enabled = true) {
    pyx::Canvas& cv = *g.canvas();
    pyx::Color fill, border, txt;
    if (!enabled) {
      fill = pyx::rgb(24, 27, 30, 235);
      border = pyx::rgb(42, 46, 50, 255);
      txt = pyx::rgb(96, 102, 106, 255);
    } else if (b.primary) {
      fill = hovered ? pyx::rgb(240, 188, 104, 255) : lisiere_ui::accent;
      border = hovered ? pyx::rgb(252, 216, 148, 255) : pyx::rgb(240, 188, 104, 255);
      txt = lisiere_ui::ink;
    } else {
      fill = hovered ? lisiere_ui::surface2 : lisiere_ui::surface;
      border = hovered ? lisiere_ui::accent : lisiere_ui::line;
      txt = hovered ? lisiere_ui::text : pyx::rgb(212, 216, 214, 255);
    }
    cv.roundRectAA(b.r.x, b.r.y, b.r.w, b.r.h, 4.f, fill);
    cv.roundRectStrokeAA(b.r.x, b.r.y, b.r.w, b.r.h, 4.f, 1.2f, border);
    float tw = g.textWidth(b.label, 2);
    float th = g.textHeight(2);
    g.text(b.r.x + (b.r.w - tw) * 0.5f, b.r.y + (b.r.h - th) * 0.5f - 1.f, b.label, txt, 2);
  }

  void drawLogo(pyx::Pyxora& g, float x, float y) {
    pyx::Canvas& cv = *g.canvas();
    float cx = x + 38.f, cy = y + 38.f;
    cv.circleAA(cx, cy, 38.f, pyx::rgb(90, 68, 40, 255));
    cv.circleAA(cx, cy, 36.f, pyx::rgb(11, 14, 16, 248));
    const pyx::Color pine = pyx::rgb(88, 132, 99, 255);
    float t1[6] = {cx - 22.f, cy + 13.f, cx - 14.f, cy - 7.f, cx - 6.f, cy + 13.f};
    cv.polygonAA(t1, 3, pine);
    float t2[6] = {cx + 6.f, cy + 14.f, cx + 14.f, cy - 4.f, cx + 22.f, cy + 14.f};
    cv.polygonAA(t2, 3, pine);
    float d[12] = {cx,      cy - 21.f, cx + 8.f,  cy - 10.f, cx + 9.f,  cy + 2.f,
                   cx,      cy + 19.f, cx - 9.f,  cy + 2.f,   cx - 8.f,  cy - 10.f};
    cv.polygonAA(d, 6, lisiere_ui::accent);
    float d2[12] = {cx,      cy - 13.f, cx + 4.f,  cy - 6.f, cx + 4.5f, cy + 1.f,
                    cx,      cy + 11.f, cx - 4.5f, cy + 1.f,  cx - 4.f,  cy - 6.f};
    cv.polygonAA(d2, 6, pyx::rgb(255, 226, 160, 255));
  }

  void drawItemIcon(pyx::Pyxora& g, int itemId, float cx, float cy, float s) {
    pyx::Canvas& cv = *g.canvas();
    switch (AventureItem(itemId)) {
      case AventureItem::Amber: {
        float d[12] = {cx, cy - 17.f * s, cx + 10.f * s, cy - 5.f * s, cx + 9.f * s, cy + 6.f * s,
                       cx, cy + 18.f * s, cx - 9.f * s,  cy + 6.f * s, cx - 10.f * s, cy - 5.f * s};
        cv.polygonAA(d, 6, pyx::rgb(226, 170, 86, 255));
        float d2[12] = {cx, cy - 10.f * s, cx + 4.f * s, cy - 3.f * s, cx + 4.f * s, cy + 4.f * s,
                        cx, cy + 11.f * s, cx - 4.f * s, cy + 4.f * s, cx - 4.f * s, cy - 3.f * s};
        cv.polygonAA(d2, 6, pyx::rgb(255, 222, 152, 255));
        break;
      }
      case AventureItem::MoonBerry: {
        cv.circleAA(cx - 5.f * s, cy + 3.f * s, 6.5f * s, pyx::rgb(126, 198, 172, 255));
        cv.circleAA(cx + 6.f * s, cy + 4.f * s, 5.5f * s, pyx::rgb(150, 214, 190, 255));
        cv.circleAA(cx + 1.f * s, cy - 5.f * s, 5.5f * s, pyx::rgb(176, 232, 210, 255));
        cv.line(int(cx + 2.f * s), int(cy - 10.f * s), int(cx + 10.f * s), int(cy - 17.f * s),
                pyx::rgb(96, 146, 104, 255));
        break;
      }
      case AventureItem::DarkBark: {
        cv.roundRectAA(cx - 13.f * s, cy - 13.f * s, 26.f * s, 28.f * s, 4.f * s,
                       pyx::rgb(74, 56, 38, 255));
        cv.roundRectStrokeAA(cx - 13.f * s, cy - 13.f * s, 26.f * s, 28.f * s, 4.f * s, 1.4f * s,
                             pyx::rgb(42, 31, 20, 255));
        cv.rect(int(cx - 6.f * s), int(cy - 10.f * s), std::max(1, int(2.f * s)),
                int(20.f * s), pyx::rgb(46, 34, 22, 255));
        cv.rect(int(cx + 2.f * s), int(cy - 9.f * s), std::max(1, int(2.f * s)),
                int(18.f * s), pyx::rgb(46, 34, 22, 255));
        break;
      }
      case AventureItem::EmberShard: {
        float e[10] = {cx, cy - 16.f * s, cx + 10.f * s, cy - 2.f * s, cx + 5.f * s, cy + 15.f * s,
                       cx - 6.f * s, cy + 14.f * s, cx - 10.f * s, cy - 3.f * s};
        cv.polygonAA(e, 5, pyx::rgb(230, 112, 54, 255));
        float e2[8] = {cx, cy - 6.f * s, cx + 4.f * s, cy + 2.f * s, cx, cy + 10.f * s,
                       cx - 4.f * s, cy + 1.f * s};
        cv.polygonAA(e2, 4, pyx::rgb(255, 206, 120, 255));
        break;
      }
      case AventureItem::WatcherAxe: {
        cv.roundRectAA(cx - 3.f * s, cy - 13.f * s, 6.f * s, 32.f * s, 2.f * s,
                       pyx::rgb(120, 86, 52, 255));
        float h[10] = {cx - 4.f * s,  cy - 15.f * s, cx + 11.f * s, cy - 18.f * s,
                       cx + 17.f * s, cy - 8.f * s,  cx + 11.f * s, cy - 1.f * s,
                       cx - 4.f * s,  cy - 5.f * s};
        cv.polygonAA(h, 5, pyx::rgb(188, 196, 200, 255));
        cv.line(int(cx - 2.f * s), int(cy - 13.f * s), int(cx + 11.f * s), int(cy - 15.f * s),
                pyx::rgb(236, 240, 242, 255));
        break;
      }
      case AventureItem::MossArmor: {
        float a[16] = {cx - 6.f * s,  cy - 16.f * s, cx + 6.f * s,  cy - 16.f * s,
                       cx + 15.f * s, cy - 10.f * s, cx + 13.f * s, cy + 4.f * s,
                       cx + 10.f * s, cy + 15.f * s, cx - 10.f * s, cy + 15.f * s,
                       cx - 13.f * s, cy + 4.f * s,  cx - 15.f * s, cy - 10.f * s};
        cv.polygonAA(a, 8, pyx::rgb(86, 126, 92, 255));
        cv.line(int(cx), int(cy - 14.f * s), int(cx), int(cy + 12.f * s),
                pyx::rgb(128, 164, 118, 255));
        cv.rect(int(cx - 11.f * s), int(cy + 5.f * s), int(22.f * s), int(4.f * s),
                pyx::rgb(52, 44, 32, 255));
        break;
      }
      case AventureItem::SapBlade: {
        float b[8] = {cx - 4.f * s,  cy + 6.f * s,  cx + 10.f * s, cy - 17.f * s,
                      cx + 14.f * s, cy - 15.f * s, cx + 2.f * s,  cy + 9.f * s};
        cv.polygonAA(b, 4, pyx::rgb(222, 204, 128, 255));
        cv.line(int(cx - 8.f * s), int(cy + 6.f * s), int(cx + 2.f * s), int(cy + 11.f * s),
                pyx::rgb(190, 168, 96, 255));
        cv.line(int(cx - 4.f * s), int(cy + 11.f * s), int(cx - 8.f * s), int(cy + 19.f * s),
                pyx::rgb(110, 80, 48, 255));
        break;
      }
      default:
        break;
    }
  }

  void drawEnemyBars(pyx::Pyxora& g) {
    pyx::Canvas& cv = *g.canvas();
    const int W = cv.w(), H = cv.h();
    for (const EnemyNpc& e : enemies) {
      if (!e.alive) continue;
      if (!e.aggro && e.hp >= e.maxHp) continue;
      Vec4 c = transform(cam.viewProj, {e.pos.x, e.pos.y + 2.62f, e.pos.z});
      if (c.w <= 0.05f) continue;
      float nx = c.x / c.w, ny = c.y / c.w;
      if (nx < -1.f || nx > 1.f || ny < -1.f || ny > 1.f) continue;
      float sx = (nx * 0.5f + 0.5f) * float(W);
      float sy = (0.5f - ny * 0.5f) * float(H);
      float bw = 58.f, bh = 6.f;
      cv.roundRectAA(sx - bw * 0.5f - 2.f, sy - 2.f, bw + 4.f, bh + 4.f, 3.f,
                     pyx::rgb(8, 10, 12, 205));
      cv.rect(int(sx - bw * 0.5f), int(sy), int(bw), int(bh), pyx::rgb(52, 36, 34, 255));
      float k = std::clamp(float(e.hp) / float(std::max(1, e.maxHp)), 0.f, 1.f);
      cv.rect(int(sx - bw * 0.5f), int(sy), std::max(1, int(bw * k)), int(bh),
              lisiere_ui::danger);
    }
  }

  void drawHud(pyx::Pyxora& g, const pyx::Settings& st) {
    pyx::Canvas& cv = *g.canvas();
    const int W = cv.w(), H = cv.h();
    const pyx::Color panel = pyx::rgb(11, 14, 17, 212);
    const pyx::Color edge = pyx::rgb(52, 58, 62, 255);
    float mx = g.mouseX(), my = g.mouseY();
    char mbuf[160];

    drawEnemyBars(g);

    if (!missionDone && phase == AventurePhase::Play) {
      float dist = 0.f;
      Vec3 op = nearestObjective({playerX, playerY, playerZ}, dist);
      float oy = mission.type == AventureMission::Reach ? 2.3f : 1.05f;
      Vec4 c = transform(cam.viewProj, {op.x, op.y + oy, op.z});
      if (c.w > 0.05f) {
        float nx = c.x / c.w, ny = c.y / c.w;
        if (nx > -0.96f && nx < 0.96f && ny > -0.92f && ny < 0.92f) {
          float sx = (nx * 0.5f + 0.5f) * float(W);
          float sy = (0.5f - ny * 0.5f) * float(H);
          float pulse = 0.5f + 0.5f * std::sin(t * 4.f);
          cv.circleAA(sx, sy, 11.f + pulse * 2.f, pyx::rgb(226, 170, 86, 70));
          cv.circleAA(sx, sy, 8.f, pyx::rgb(10, 12, 15, 210));
          cv.circleAA(sx, sy, 6.5f, lisiere_ui::accent);
          cv.circleAA(sx, sy, 4.f, pyx::rgb(10, 12, 15, 230));
        }
      }
    }

    RectF mr = hudMenuRect();
    bool mh = mr.has(mx, my);
    cv.roundRectAA(mr.x, mr.y, mr.w, mr.h, 4.f, mh ? lisiere_ui::surface2 : panel);
    cv.roundRectStrokeAA(mr.x, mr.y, mr.w, mr.h, 4.f, 1.2f, mh ? lisiere_ui::accent : edge);
    g.text(mr.x + (mr.w - g.textWidth("MENU", 2)) * 0.5f, mr.y + 9.f, "MENU",
           mh ? lisiere_ui::accent : lisiere_ui::text, 2);

    RectF br = hudBagRect();
    bool bh = br.has(mx, my);
    cv.roundRectAA(br.x, br.y, br.w, br.h, 4.f, bh ? lisiere_ui::surface2 : panel);
    cv.roundRectStrokeAA(br.x, br.y, br.w, br.h, 4.f, 1.2f, bh ? lisiere_ui::accent : edge);
    const char* bagTxt = "INVENTAIRE  E";
    g.text(br.x + (br.w - g.textWidth(bagTxt, 2)) * 0.5f, br.y + 9.f, bagTxt,
           bh ? lisiere_ui::accent : lisiere_ui::text, 2);

    float px = 286.f, py = 6.f, pw = 388.f, ph = 66.f;
    cv.roundRectAA(px, py, pw, ph, 4.f, panel);
    cv.roundRectStrokeAA(px, py, pw, ph, 4.f, 1.2f, edge);
    cv.rect(int(px + 12.f), int(py + 12.f), 3, 22, lisiere_ui::accent);
    std::snprintf(mbuf, sizeof mbuf, "MISSION %d / %d", missionIndex + 1, lisiere::kMissions);
    g.text(px + 22.f, py + 9.f, mbuf, lisiere_ui::accent, 2);
    float dist = 0.f;
    nearestObjective({playerX, playerY, playerZ}, dist);
    std::snprintf(mbuf, sizeof mbuf, "OBJECTIF %d M", int(dist + 0.5f));
    g.text(px + pw - g.textWidth(mbuf, 2) - 12.f, py + 9.f, mbuf, lisiere_ui::dim, 2);
    g.text(px + 22.f, py + 25.f, mission.title, lisiere_ui::text, 2);
    int prog = missionProgress(), tgt = std::max(1, mission.target);
    float barX = px + 22.f, barY = py + 49.f, barW = 240.f, barH = 8.f;
    cv.roundRectAA(barX, barY, barW, barH, 3.f, pyx::rgb(38, 43, 47, 255));
    float fill = std::clamp(float(prog) / float(tgt), 0.f, 1.f);
    if (fill > 0.f)
      cv.roundRectAA(barX, barY, std::max(6.f, barW * fill), barH, 3.f, lisiere_ui::accent);
    std::snprintf(mbuf, sizeof mbuf, "%d / %d", prog, tgt);
    g.text(px + pw - g.textWidth(mbuf, 2) - 14.f, py + 42.f, mbuf, lisiere_ui::text, 2);

    // Vitales du veilleur.
    float vx = 22.f, vy = 458.f, vw = 344.f, vh = 68.f;
    cv.roundRectAA(vx, vy, vw, vh, 4.f, panel);
    cv.roundRectStrokeAA(vx, vy, vw, vh, 4.f, 1.2f, edge);
    g.text(vx + 12.f, vy + 9.f, "VIE", lisiere_ui::dim, 2);
    float hpX = vx + 58.f, hpW = 176.f, hpY = vy + 12.f, hpH = 11.f;
    cv.roundRectAA(hpX, hpY, hpW, hpH, 3.f, pyx::rgb(44, 30, 30, 255));
    float hk = std::clamp(hp / maxHp, 0.f, 1.f);
    if (hk > 0.f) {
      pyx::Color hc = hk > 0.5f ? pyx::rgb(118, 190, 142, 255)
                                : (hk > 0.25f ? lisiere_ui::accent : lisiere_ui::danger);
      cv.roundRectAA(hpX, hpY, std::max(5.f, hpW * hk), hpH, 3.f, hc);
    }
    std::snprintf(mbuf, sizeof mbuf, "%d / %d", int(hp + 0.5f), int(maxHp + 0.5f));
    g.text(vx + vw - g.textWidth(mbuf, 2) - 12.f, vy + 8.f, mbuf, lisiere_ui::text, 2);
    g.text(vx + 12.f, vy + 36.f, "END.", lisiere_ui::dim, 2);
    float stX = hpX, stW = 140.f, stY = vy + 41.f, stH = 7.f;
    cv.roundRectAA(stX, stY, stW, stH, 3.f, pyx::rgb(32, 38, 40, 255));
    float sk = std::clamp(stamina / maxStamina, 0.f, 1.f);
    if (sk > 0.f)
      cv.roundRectAA(stX, stY, std::max(4.f, stW * sk), stH, 3.f, lisiere_ui::ok);
    g.text(stX + stW + 12.f, vy + 33.f, itemDef(int(equippedWeapon)).court, lisiere_ui::accent,
           2);

    if (st.debugInfo) {
      const char* b = lastBackend >= 10 ? "VULKAN"
                      : (lastBackend >= 3 ? "GLES3"
                                          : (lastBackend == 2 ? "GLES2" : "CPU"));
      std::snprintf(mbuf, sizeof mbuf, "%s  %d TRI  %d APPELS  %.0f FPS", b, ren.trianglesDrawn,
                    ren.drawCalls, double(g.fps()));
      g.text(12.f, 44.f, mbuf, lisiere_ui::dim, 2);
    }

    if (missionDone) {
      float bx = 222.f, by = 190.f, bw = 516.f, bh = 176.f;
      drawPanel(cv, bx, by, bw, bh, pyx::rgb(14, 17, 20, 244));
      cv.rect(int(bx + 24.f), int(by), int(bw - 48.f), 3, lisiere_ui::accent);
      g.textCentered(float(W) * 0.5f, by + 18.f, "MISSION ACCOMPLIE", lisiere_ui::accent, 4);
      g.textCentered(float(W) * 0.5f, by + 56.f, mission.title, lisiere_ui::text, 2);
      drawWrapped(g, bx + 32.f, by + 82.f, lastReward, bw - 64.f, lisiere_ui::dim, 2, 2, 19.f);
      if (missionIndex + 1 >= lisiere::kMissions)
        std::snprintf(mbuf, sizeof mbuf, "DERNIERE MISSION TERMINEE");
      else
        std::snprintf(mbuf, sizeof mbuf, "MISSION SUIVANTE DANS %.1f S",
                      std::max(0.f, missionBannerT));
      g.textCentered(float(W) * 0.5f, by + bh - 34.f, mbuf, lisiere_ui::text, 2);
      return;
    }

    if (toastT > 0.f && !toast.empty()) {
      float tw = g.textWidth(toast, 2);
      float tx = float(W) * 0.5f - tw * 0.5f;
      cv.roundRectAA(tx - 20.f, 408.f, tw + 40.f, 34.f, 4.f, pyx::rgb(9, 12, 14, 210));
      cv.roundRectStrokeAA(tx - 20.f, 408.f, tw + 40.f, 34.f, 4.f, 1.1f,
                           pyx::rgb(86, 70, 44, 230));
      g.text(tx, 417.f, toast, lisiere_ui::text, 2);
    }
  }

  void drawTitle(pyx::Pyxora& g) {
    pyx::Canvas& cv = *g.canvas();
    const int W = cv.w(), H = cv.h();
    for (int i = 0; i < 40; ++i) {
      float k = 1.f - float(i) / 40.f;
      int a = int(238.f * k * k);
      if (a > 0) cv.rect(i * 11, 0, 11, H, pyx::rgb(6, 8, 10, a));
    }
    for (int i = 0; i < 5; ++i) cv.rect(0, 470 + i * 14, W, 14, pyx::rgb(6, 8, 10, 28 + i * 12));
    drawLogo(g, 56.f, 42.f);
    g.text(58.f, 126.f, lisiere::kTitre, lisiere_ui::text, 6);
    cv.rect(60, 178, 104, 3, lisiere_ui::accent);
    g.text(60.f, 190.f, lisiere::kSousTitre, lisiere_ui::dim, 2);

    if (W > 720) {
      float pulse = 0.5f + 0.5f * std::sin(t * 1.7f);
      float bx = float(W) - 296.f, by = 40.f;
      cv.roundRectAA(bx, by, 240.f, 60.f, 4.f, pyx::rgb(12, 15, 18, 190));
      cv.roundRectStrokeAA(bx, by, 240.f, 60.f, 4.f, 1.1f, pyx::rgb(56, 62, 66, 210));
      cv.circleAA(bx + 26.f, by + 22.f, 4.f + pulse * 1.5f, pyx::rgb(226, 170, 86, 235));
      g.text(bx + 42.f, by + 13.f, "NOIRVEINE", lisiere_ui::text, 2);
      g.text(bx + 42.f, by + 34.f, "GARDIENS EVEILLES", lisiere_ui::dim, 2);
    }

    int n = 0;
    const Btn* b = titleButtons(n);
    for (int i = 0; i < n; ++i) drawButton(g, b[i], b[i].r.has(g.mouseX(), g.mouseY()));

    g.text(60.f, 502.f, std::string("AUTEUR : ") + lisiere::kAuteur, lisiere_ui::accent, 2);
    const char* ver = "GPX3D  V1.0";
    float vw = g.textWidth(ver, 2);
    g.text(float(W) - vw - 34.f, 502.f, ver, lisiere_ui::dim, 2);
  }

  void drawHelp(pyx::Pyxora& g) {
    pyx::Canvas& cv = *g.canvas();
    const int W = cv.w(), H = cv.h();
    cv.rect(0, 0, W, H, pyx::rgb(5, 7, 9, 196));
    float px = 170.f, py = 40.f, pw = 620.f, ph = 456.f;
    drawPanel(cv, px, py, pw, ph, pyx::rgb(16, 19, 22, 246));
    cv.rect(int(px + 28.f), int(py), 120, 3, lisiere_ui::accent);
    g.text(px + 28.f, py + 20.f, "COMMANDES", lisiere_ui::text, 4);
    static const char* keys[5] = {"ZQSD / FLECHES / JOYSTICK", "ESPACE / Z / A", "X / ENTREE / B",
                                  "E / SAC A DOS", "P / ECHAP / MENU"};
    static const char* acts[5] = {"SE DEPLACER", "FRAPPER", "ESQUIVER", "INVENTAIRE", "PAUSE"};
    for (int i = 0; i < 5; ++i) {
      float y = py + 70.f + float(i) * 23.f;
      g.text(px + 28.f, y, keys[i], lisiere_ui::accent, 2);
      g.text(px + 300.f, y, acts[i], lisiere_ui::text, 2);
    }
    g.text(px + 28.f, py + 190.f, "OBJECTIFS", lisiere_ui::text, 3);
    cv.rect(int(px + 28.f), int(py + 216.f), 44, 2, lisiere_ui::accent);
    static const char* objs[4] = {
        "CRISTAUX TERNIS : brisez-les a la hache.",
        "GARDIENS : abattez-les avant qu'ils frappent.",
        "SANCTUAIRE : rejoignez le cercle de pierres.",
        "BAIES DE LUNE : recoltez-les pour vous soigner."};
    for (int i = 0; i < 4; ++i)
      g.text(px + 28.f, py + 230.f + float(i) * 21.f, objs[i], lisiere_ui::dim, 2);
    drawWrapped(g, px + 28.f, py + 320.f,
                "Chaque mission accomplie renforce les gardiens et offre de l'ambre, des baies, puis "
                "l'armure de mousse et la lame de seve. La mort relance la mission en cours.",
                pw - 56.f, lisiere_ui::dim, 2, 2, 20.f);
    int n = 0;
    const Btn* b = helpButtons(n);
    for (int i = 0; i < n; ++i) drawButton(g, b[i], b[i].r.has(g.mouseX(), g.mouseY()));
  }

  void drawIntro(pyx::Pyxora& g) {
    pyx::Canvas& cv = *g.canvas();
    const int W = cv.w(), H = cv.h();
    cv.rect(0, 0, W, 56, pyx::rgb(4, 6, 7, 255));
    cv.rect(0, H - 56, W, 56, pyx::rgb(4, 6, 7, 255));
    float ta = 0.f;
    if (cineTime < 3.1f)
      ta = smooth01(cineTime / 0.7f) * (1.f - smooth01((cineTime - 2.3f) / 0.8f));
    if (ta > 0.02f) {
      g.textCentered(float(W) * 0.5f, 208.f, lisiere::kTitre, fadeColor(lisiere_ui::text, ta), 5);
      g.textCentered(float(W) * 0.5f, 256.f, lisiere::kSousTitre,
                     fadeColor(lisiere_ui::accent, ta), 2);
    }
    struct Cap {
      float a, b;
      const char* txt;
    };
    static const Cap caps[4] = {
        {3.4f, 5.5f, "NOIRVEINE. Une foret qui n'oublie aucun de ses serments."},
        {5.7f, 7.3f, "Les cristaux d'ambre se sont ternis. Les gardiens d'ecorce veillent."},
        {7.5f, 9.1f, "Toi, veilleur, tu portes la hache du serment."},
        {9.3f, 10.4f, "Traverse le bois, ranime le sanctuaire et rends la lumiere."}};
    for (const Cap& c : caps) {
      if (cineTime < c.a || cineTime > c.b) continue;
      float a = smooth01((cineTime - c.a) / 0.25f) *
                (1.f - smooth01((cineTime - (c.b - 0.3f)) / 0.3f));
      float tw = g.textWidth(c.txt, 2);
      float bx = float(W) * 0.5f - tw * 0.5f - 18.f;
      cv.roundRectAA(bx, 438.f, tw + 36.f, 34.f, 4.f, pyx::rgb(6, 8, 10, int(185.f * a)));
      g.text(float(W) * 0.5f - tw * 0.5f, 447.f, c.txt, fadeColor(lisiere_ui::text, a), 2);
    }
    RectF sr = cineSkipRect();
    bool sh = sr.has(g.mouseX(), g.mouseY());
    cv.roundRectAA(sr.x, sr.y, sr.w, sr.h, 4.f, pyx::rgb(20, 24, 28, 235));
    cv.roundRectStrokeAA(sr.x, sr.y, sr.w, sr.h, 4.f, 1.2f,
                         sh ? lisiere_ui::accent : lisiere_ui::line);
    g.text(sr.x + (sr.w - g.textWidth("PASSER  >>", 2)) * 0.5f, sr.y + 9.f, "PASSER  >>",
           sh ? lisiere_ui::accent : lisiere_ui::text, 2);
  }

  void drawFiche(pyx::Pyxora& g) {
    pyx::Canvas& cv = *g.canvas();
    const int W = cv.w(), H = cv.h();
    cv.rect(0, 0, W, H, pyx::rgb(5, 7, 9, 200));
    float px = 150.f, py = 38.f, pw = 660.f, ph = 462.f;
    drawPanel(cv, px, py, pw, ph, pyx::rgb(16, 19, 22, 246));
    cv.rect(int(px + 28.f), int(py), 130, 3, lisiere_ui::accent);
    g.text(px + 28.f, py + 18.f, "FICHE DU JEU", lisiere_ui::text, 4);
    g.text(px + pw - g.textWidth("GPX3D  V1.0", 2) - 28.f, py + 30.f, "GPX3D  V1.0",
           lisiere_ui::dim, 2);
    cv.rect(int(px + 28.f), int(py + 58.f), int(pw - 56.f), 1, lisiere_ui::line);
    g.text(px + 28.f, py + 72.f, lisiere::kTitre, lisiere_ui::accent, 3);
    g.text(px + 28.f, py + 104.f, lisiere::kSousTitre, lisiere_ui::dim, 2);
    g.text(px + 28.f, py + 138.f, "AUTEUR", lisiere_ui::dim, 2);
    g.text(px + 150.f, py + 136.f, lisiere::kAuteur, lisiere_ui::accent, 3);
    g.text(px + 28.f, py + 172.f, "GENRE", lisiere_ui::dim, 2);
    g.text(px + 150.f, py + 172.f, "AVENTURE ACTION 3D", lisiere_ui::text, 2);
    g.text(px + 28.f, py + 196.f, "MOTEUR", lisiere_ui::dim, 2);
    g.text(px + 150.f, py + 196.f, "GPX3D NATIF  VULKAN / GLES / LOGICIEL", lisiere_ui::text, 2);
    g.text(px + 28.f, py + 220.f, "RENDU", lisiere_ui::dim, 2);
    g.text(px + 150.f, py + 220.f, "PBR, OMBRES, BLOOM, FXAA, ETALONNAGE", lisiere_ui::text, 2);
    g.text(px + 28.f, py + 254.f, "DESCRIPTION", lisiere_ui::text, 3);
    cv.rect(int(px + 28.f), int(py + 280.f), 44, 2, lisiere_ui::accent);
    drawWrapped(g, px + 28.f, py + 294.f,
                "Explorez la foret de Noirveine, remplissez cinq missions, combattez les "
                "veilleurs corrompus, gerez votre inventaire et ramenez l'ambre a l'autel. "
                "Foret, ennemis et objectifs generes par procede, cinematique d'intro.",
                pw - 56.f, lisiere_ui::text, 2, 4, 20.f);
    g.text(px + 28.f, py + 392.f, "MODE DE JEU : SOLO  -  SAUVEGARDE : AUCUNE", lisiere_ui::dim, 2);
    int n = 0;
    const Btn* b = ficheButtons(n);
    for (int i = 0; i < n; ++i) drawButton(g, b[i], b[i].r.has(g.mouseX(), g.mouseY()));
  }

  void drawPause(pyx::Pyxora& g) {
    pyx::Canvas& cv = *g.canvas();
    const int W = cv.w(), H = cv.h();
    cv.rect(0, 0, W, H, pyx::rgb(4, 6, 8, 176));
    float px = 300.f, py = 58.f, pw = 360.f, ph = 348.f;
    drawPanel(cv, px, py, pw, ph, pyx::rgb(15, 18, 21, 246));
    cv.rect(int(px + 20.f), int(py), int(pw - 40.f), 3, lisiere_ui::accent);
    g.textCentered(float(W) * 0.5f, py + 16.f, "PAUSE", lisiere_ui::accent, 4);
    g.textCentered(float(W) * 0.5f, py + 52.f, mission.title, lisiere_ui::text, 2);
    char buf[128];
    std::snprintf(buf, sizeof buf, "MISSION %d / %d  -  %d / %d", missionIndex + 1,
                  lisiere::kMissions, missionProgress(), std::max(1, mission.target));
    g.textCentered(float(W) * 0.5f, py + 72.f, buf, lisiere_ui::dim, 2);
    int n = 0;
    const Btn* b = pauseButtons(n);
    for (int i = 0; i < n; ++i) drawButton(g, b[i], b[i].r.has(g.mouseX(), g.mouseY()));
    g.textCentered(float(W) * 0.5f, py + ph - 24.f, "P / ECHAP : REPRENDRE", lisiere_ui::dim, 2);
  }

  void drawInventory(pyx::Pyxora& g) {
    pyx::Canvas& cv = *g.canvas();
    const int W = cv.w(), H = cv.h();
    cv.rect(0, 0, W, H, pyx::rgb(4, 6, 8, 204));
    drawPanel(cv, 70.f, 46.f, 820.f, 448.f, pyx::rgb(15, 18, 21, 248));
    cv.rect(100, 46, 120, 3, lisiere_ui::accent);
    g.text(106.f, 62.f, "INVENTAIRE", lisiere_ui::text, 4);
    char buf[160];
    std::snprintf(buf, sizeof buf, "AMBRE : %d", items[size_t(AventureItem::Amber)]);
    g.text(858.f - g.textWidth(buf, 2), 74.f, buf, lisiere_ui::accent, 2);
    g.text(106.f, 94.f, "SAC DU VEILLEUR", lisiere_ui::dim, 2);

    int owned[12];
    int n = collectOwned(owned);
    if (n <= 0) invSelected = 0;
    else invSelected = std::clamp(invSelected, 0, n - 1);
    const int selId = n > 0 ? owned[invSelected] : -1;
    float mx = g.mouseX(), my = g.mouseY();

    for (int i = 0; i < 8; ++i) {
      RectF r = invSlotRect(i);
      bool has = i < n;
      bool sel = has && i == invSelected;
      bool hov = has && r.has(mx, my);
      pyx::Color fill = sel ? pyx::rgb(38, 42, 44, 255)
                            : (hov ? lisiere_ui::surface2 : pyx::rgb(20, 23, 26, 240));
      cv.roundRectAA(r.x, r.y, r.w, r.h, 4.f, fill);
      cv.roundRectStrokeAA(r.x, r.y, r.w, r.h, 4.f, sel ? 2.f : 1.2f,
                           sel ? lisiere_ui::accent
                               : (hov ? pyx::rgb(140, 116, 74, 255) : lisiere_ui::line));
      if (!has) {
        cv.line(int(r.x + r.w * 0.5f - 6.f), int(r.y + 34.f), int(r.x + r.w * 0.5f + 6.f),
                int(r.y + 42.f), pyx::rgb(46, 51, 55, 255));
        continue;
      }
      int id = owned[i];
      const AventureItemDef& def = itemDef(id);
      drawItemIcon(g, id, r.x + r.w * 0.5f, r.y + 32.f, 1.f);
      g.text(r.x + (r.w - g.textWidth(def.court, 2)) * 0.5f, r.y + 64.f, def.court,
             sel ? lisiere_ui::text : lisiere_ui::dim, 2);
      if (id == int(equippedWeapon) || id == equippedArmor) {
        cv.circleAA(r.x + 14.f, r.y + 14.f, 9.5f, lisiere_ui::accent);
        g.textCentered(r.x + 14.f, r.y + 7.f, "E", lisiere_ui::ink, 2);
      }
      if (items[size_t(id)] > 1) {
        std::snprintf(buf, sizeof buf, "x%d", items[size_t(id)]);
        g.text(r.x + r.w - g.textWidth(buf, 2) - 6.f, r.y + 7.f, buf, lisiere_ui::text, 2);
      }
    }

    float dx = 498.f, dy = 114.f, dw = 354.f, dh = 304.f;
    cv.roundRectAA(dx, dy, dw, dh, 4.f, pyx::rgb(21, 24, 27, 245));
    cv.roundRectStrokeAA(dx, dy, dw, dh, 4.f, 1.2f, lisiere_ui::line);
    if (selId >= 0) {
      const AventureItemDef& def = itemDef(selId);
      g.text(dx + 16.f, dy + 14.f, def.name, lisiere_ui::text, 3);
      static const char* types[4] = {"MATIERE", "CONSOMMABLE", "ARME", "ARMURE"};
      g.text(dx + 16.f, dy + 46.f, types[std::clamp(def.type, 0, 3)], lisiere_ui::accent, 2);
      cv.rect(int(dx + 16.f), int(dy + 68.f), int(dw - 32.f), 1, lisiere_ui::line);
      drawWrapped(g, dx + 16.f, dy + 78.f, def.desc, dw - 32.f, lisiere_ui::dim, 2, 4, 19.f);
      float sy = dy + 178.f;
      std::snprintf(buf, sizeof buf, "QUANTITE : %d", items[size_t(selId)]);
      g.text(dx + 16.f, sy, buf, lisiere_ui::text, 2);
      sy += 22.f;
      if (def.type == 2) {
        std::snprintf(buf, sizeof buf, "DEGATS : %d",
                      selId == int(AventureItem::SapBlade) ? 40 : 28);
        g.text(dx + 16.f, sy, buf, lisiere_ui::text, 2);
        sy += 22.f;
        bool eq = selId == int(equippedWeapon);
        g.text(dx + 16.f, sy, eq ? "ETAT : EQUIPEE" : "ETAT : DANS LE SAC",
               eq ? lisiere_ui::ok : lisiere_ui::dim, 2);
      } else if (def.type == 3) {
        g.text(dx + 16.f, sy, "DEFENSE : -25 % DEGATS", lisiere_ui::text, 2);
        sy += 22.f;
        bool eq = equippedArmor == selId;
        g.text(dx + 16.f, sy, eq ? "ETAT : EQUIPEE" : "ETAT : DANS LE SAC",
               eq ? lisiere_ui::ok : lisiere_ui::dim, 2);
      } else if (def.type == 1) {
        g.text(dx + 16.f, sy, "EFFET : +35 VIE", lisiere_ui::text, 2);
      }
    } else {
      g.text(dx + 16.f, dy + 18.f, "SAC VIDE", lisiere_ui::dim, 3);
      drawWrapped(g, dx + 16.f, dy + 58.f,
                  "Les cristaux ternis et les plants de baies de lune rempliront votre sac au fil "
                  "de l'expedition.",
                  dw - 32.f, lisiere_ui::dim, 2, 3, 19.f);
    }

    Btn act;
    act.r = invActionRect();
    act.primary = true;
    bool actEnabled = selId >= 0;
    if (selId >= 0) {
      const AventureItemDef& def = itemDef(selId);
      if (def.type == 1) act.label = "CONSOMMER";
      else if (def.type == 2) act.label = "EQUIPER";
      else if (def.type == 3) act.label = (equippedArmor == selId) ? "RETIRER" : "EQUIPER";
      else {
        act.label = "AUCUNE ACTION";
        actEnabled = false;
      }
    } else {
      act.label = "AUCUNE ACTION";
      actEnabled = false;
    }
    drawButton(g, act, actEnabled && act.r.has(mx, my), actEnabled);
    Btn back;
    back.r = invReturnRect();
    back.label = "RETOUR";
    back.primary = false;
    drawButton(g, back, back.r.has(mx, my));

    if (toastT > 0.f && !toast.empty())
      g.text(108.f, 312.f, toast, lisiere_ui::accent, 2);
  }

  void drawDead(pyx::Pyxora& g) {
    pyx::Canvas& cv = *g.canvas();
    const int W = cv.w(), H = cv.h();
    cv.rect(0, 0, W, H, pyx::rgb(12, 4, 4, 192));
    float px = 268.f, py = 146.f, pw = 424.f, ph = 246.f;
    drawPanel(cv, px, py, pw, ph, pyx::rgb(17, 15, 15, 248));
    cv.rect(int(px + 24.f), int(py), int(pw - 48.f), 3, lisiere_ui::danger);
    g.textCentered(float(W) * 0.5f, py + 22.f, "LE VEILLEUR EST TOMBE", lisiere_ui::danger, 4);
    g.textCentered(float(W) * 0.5f, py + 64.f, mission.title, lisiere_ui::text, 2);
    char buf[128];
    std::snprintf(buf, sizeof buf, "MISSION %d / %d  -  GARDIENS ABATTUS : %d", missionIndex + 1,
                  lisiere::kMissions, kills);
    g.textCentered(float(W) * 0.5f, py + 92.f, buf, lisiere_ui::dim, 2);
    std::snprintf(buf, sizeof buf, "AMBRE RECOLTE : %d", amberCollected);
    g.textCentered(float(W) * 0.5f, py + 116.f, buf, lisiere_ui::dim, 2);
    int n = 0;
    const Btn* b = deadButtons(n);
    for (int i = 0; i < n; ++i) drawButton(g, b[i], b[i].r.has(g.mouseX(), g.mouseY()));
    g.textCentered(float(W) * 0.5f, py + ph - 22.f, "R / ENTREE : REESSAYER   ECHAP : ACCUEIL",
                   lisiere_ui::dim, 2);
  }

  void drawVictory(pyx::Pyxora& g) {
    pyx::Canvas& cv = *g.canvas();
    const int W = cv.w(), H = cv.h();
    cv.rect(0, 0, W, H, pyx::rgb(5, 8, 10, 188));
    float px = 230.f, py = 72.f, pw = 500.f, ph = 398.f;
    drawPanel(cv, px, py, pw, ph, pyx::rgb(15, 18, 21, 248));
    cv.rect(int(px + 30.f), int(py), int(pw - 60.f), 3, lisiere_ui::accent);
    g.textCentered(float(W) * 0.5f, py + 22.f, "EXPEDITION ACCOMPLIE", lisiere_ui::accent, 4);
    g.textCentered(float(W) * 0.5f, py + 62.f, "NOIRVEINE RENDUE A LA LUMIERE", lisiere_ui::dim, 2);
    cv.rect(int(px + 150.f), int(py + 88.f), 200, 1, lisiere_ui::line);
    char buf[128];
    int mins = int(totalTime) / 60, secs = int(totalTime) % 60;
    float sy = py + 104.f;
    std::snprintf(buf, sizeof buf, "MISSIONS TERMINEES : %d / %d", lisiere::kMissions,
                  lisiere::kMissions);
    g.textCentered(float(W) * 0.5f, sy, buf, lisiere_ui::text, 2);
    sy += 24.f;
    std::snprintf(buf, sizeof buf, "GARDIENS ABATTUS : %d", totalKills);
    g.textCentered(float(W) * 0.5f, sy, buf, lisiere_ui::text, 2);
    sy += 24.f;
    std::snprintf(buf, sizeof buf, "AMBRE RECOLTE : %d", amberCollected);
    g.textCentered(float(W) * 0.5f, sy, buf, lisiere_ui::text, 2);
    sy += 24.f;
    std::snprintf(buf, sizeof buf, "TEMPS D'EXPEDITION : %02d:%02d", mins, secs);
    g.textCentered(float(W) * 0.5f, sy, buf, lisiere_ui::text, 2);
    sy += 34.f;
    g.textCentered(float(W) * 0.5f, sy, "AUTEUR", lisiere_ui::dim, 2);
    sy += 20.f;
    g.textCentered(float(W) * 0.5f, sy, lisiere::kAuteur, lisiere_ui::accent, 2);
    sy += 24.f;
    g.textCentered(float(W) * 0.5f, sy, "MERCI D'AVOIR PORTE LA HACHE DU SERMENT",
                   lisiere_ui::dim, 2);
    int n = 0;
    const Btn* b = victoryButtons(n);
    for (int i = 0; i < n; ++i) drawButton(g, b[i], b[i].r.has(g.mouseX(), g.mouseY()));
  }

  void drawUI(pyx::Pyxora& g, const pyx::Settings& st) {
    switch (phase) {
      case AventurePhase::Title:
        drawTitle(g);
        break;
      case AventurePhase::Help:
        drawHelp(g);
        break;
      case AventurePhase::Fiche:
        drawFiche(g);
        break;
      case AventurePhase::Intro:
        drawIntro(g);
        break;
      case AventurePhase::Play:
        drawHud(g, st);
        break;
      case AventurePhase::Pause:
        drawHud(g, st);
        drawPause(g);
        break;
      case AventurePhase::Inventory:
        drawInventory(g);
        break;
      case AventurePhase::Dead:
        drawDead(g);
        break;
      case AventurePhase::Victory:
        drawVictory(g);
        break;
    }
  }
};

}  // namespace gpx3d
