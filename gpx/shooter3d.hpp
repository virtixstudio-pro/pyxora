// Copyright (c) 2026 VIRTIX STUDIO. Tous droits reserves.
// ZONE ROUGE 3D : top-down shooter 3D natif GPX. Arene industrielle,
// vagues d'ennemis, visee laser, esquive, HUD radar, rendu Vulkan/GLES/logiciel.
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
enum class ShooterPhase { Title, Help, Fiche, Play, Pause, Dead };
namespace secteur {
constexpr const char* kTitre = "ZONE ROUGE 3D";
constexpr const char* kSousTitre = "TOP-DOWN SHOOTER 3D";
constexpr const char* kAuteur = "Virtix Studio Coding";
constexpr const char* kRecordFichier = "zone_rouge_3d_best.txt";
constexpr float kArenaX = 12.2f;
constexpr float kArenaZ = 9.2f;
}  // namespace secteur

namespace secteur_ui {
const pyx::Color bg = pyx::rgb(8, 10, 12);
const pyx::Color panel = pyx::rgb(13, 16, 19, 232);
const pyx::Color surface = pyx::rgb(22, 26, 30, 240);
const pyx::Color surface2 = pyx::rgb(31, 36, 41, 246);
const pyx::Color line = pyx::rgb(56, 62, 66);
const pyx::Color text = pyx::rgb(234, 236, 232);
const pyx::Color dim = pyx::rgb(148, 154, 152);
const pyx::Color accent = pyx::rgb(226, 170, 86);
const pyx::Color ink = pyx::rgb(20, 16, 10);
const pyx::Color danger = pyx::rgb(210, 88, 74);
const pyx::Color ok = pyx::rgb(120, 186, 144);
const pyx::Color enemy = pyx::rgb(214, 92, 70);
}  // namespace secteur_ui
}  // namespace gpx3

namespace gpx3d {
using namespace gpx3;

namespace sgeo {
inline void appendMesh(Mesh& dst, const Mesh& src, const Mat4& xf) {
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

inline Mesh makeCylinder(int seg, float r0, float r1, float h, bool capTop = true,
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
    c.v = 0.f;
    m.vertices.push_back(c);
    for (int i = 0; i < seg; ++i) {
      uint32_t a = uint32_t(i * 2), b = uint32_t(((i + 1) % seg) * 2);
      m.indices.insert(m.indices.end(), {a, b, center});
    }
  }
  m.computeBounds();
  return m;
}

inline Mesh makeSphere(int seg, int rings, float r) {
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
      v.pos = {cx * cl * r, sl * r, sz * cl * r};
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
      m.indices.insert(m.indices.end(), {a, c, b, b, c, d});
    }
  }
  m.computeBounds();
  return m;
}
}  // namespace sgeo

class Shooter3D {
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
  struct Rng {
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
  };
  struct Obstacle {
    float x = 0, z = 0, hw = 0, hd = 0, h = 1.f;
    int kind = 0;  // 0 conteneur, 1 caisse, 2 barriere, 3 pilier, 4 fut, 5 mur
    uint32_t color = 0xFFFFFFFFu;
  };
  struct Enemy {
    Vec3 pos, prevPos;
    float yaw = 0, prevYaw = 0;
    int kind = 0;  // 0 assaillant, 1 tireur, 2 brute
    int hp = 50, maxHp = 50, damage = 10;
    float speed = 3.2f, radius = 0.38f;
    float attackCd = 0.f, windup = 0.f, hitFlash = 0.f, deathT = 0.f;
    float spawnT = 0.f, strafeDir = 1.f, strafeT = 0.f;
    bool alive = true;
  };
  struct Bullet {
    Vec3 pos;
    float dx = 0, dz = 1, speed = 9.f, life = 3.f;
    int damage = 10;
    bool alive = true;
  };
  struct Tracer {
    Vec3 a, b;
    float t = 0.f;
  };
  struct Pickup {
    float x = 0, z = 0, t = 0.f;
    int type = 0;  // 0 soin, 1 munitions
  };

  // ------------------------------------------------------------ etat public
  ShooterPhase phase = ShooterPhase::Title;
  bool inited = false, exitReq = false, bestLoaded = false;
  uint32_t runSeed = 0;
  float t = 0.f, prevT = 0.f;
  int wave = 1, score = 0, best = 0, kills = 0, combo = 1;
  float comboT = 0.f;
  bool waveCleared = false;
  float waveGap = 0.f;
  int spawnRemaining = 0;
  float spawnTimer = 0.f;
  std::string banner, toast;
  float bannerT = 0.f, toastT = 0.f;

  // Joueur.
  float playerX = 0.f, playerZ = 6.4f, prevPlayerX = 0.f, prevPlayerZ = 6.4f;
  float playerYaw = 3.14159265f, prevPlayerYaw = 3.14159265f;
  float aimX = 0.f, aimZ = 0.f;
  int hp = 100, maxHp = 100, ammo = 30, magSize = 30;
  float fireCd = 0.f, reloadT = 0.f, reloadTotal = 1.05f;
  float dashT = 0.f, dashCd = 0.f, dashDirX = 0.f, dashDirZ = -1.f;
  float invuln = 0.f, hurtFlash = 0.f, muzzleT = 0.f, recoil = 0.f, shakeT = 0.f;
  float walkPhase = 0.f, moveAmt = 0.f, stepTimer = 0.f;
  float hitMarkerT = 0.f, hitMarkerKillT = 0.f;
  bool autoAim = false;

  // Monde.
  std::vector<Obstacle> obstacles;
  std::vector<Enemy> enemies;
  std::vector<Bullet> bullets;
  std::vector<Tracer> tracers;
  std::vector<Pickup> pickups;
  std::array<Vec3, 5> lampPos{};
  Rng rng_;
  ParticleSystem particles;
  gpx3::AudioDirector audio;
  pyx::Sound shotSnd_, enemyShotSnd_, hitSnd_, hurtSnd_, reloadSnd_, pickupSnd_, dashSnd_,
      waveSnd_, deathSnd_, tmpA_, tmpB_;

  // Rendu.
  Renderer ren{480, 270};
#ifdef __ANDROID__
  GpuRenderer gpu;
#endif
  VulkanRenderer vk;
  bool vkInitTried = false, vkReady = false;
  int lastBackend = 0;
  Camera cam;
  DirectionalLight light;
  int activeRes = 0, slowFrames = 0, fastFrames = 0;
  std::vector<DrawItem> sceneItems_;
  std::vector<int> xmap_;
  int mapW_ = 0, mapRW_ = 0;

  Mesh cube_, sphere_, cyl_;
  Mesh groundMesh_, pillarMesh_, barrelMesh_, lampMesh_, lampGlowMesh_;
  Mesh tracerMesh_, muzzleMesh_, healthMesh_, ammoMesh_;
  Mesh playerBody_, playerGear_, playerRifle_, playerVisor_, playerLeg_;
  Mesh gruntMesh_, gunnerMesh_, bruteMesh_, visorMesh_;
  Image floorTex_, floorNormal_, floorRough_;
  Image metalTex_, metalNormal_, metalRough_;
  Image crateTex_, crateNormal_, crateRough_;
  Image barrierTex_, barrierNormal_, barrierRough_;

  Shooter3D() = default;
  bool consumeExit() {
    if (!exitReq) return false;
    exitReq = false;
    return true;
  }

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
  static uint32_t mixColor(uint32_t a, uint32_t b, float k) {
    k = std::clamp(k, 0.f, 1.f);
    uint32_t r = uint32_t(float((a >> 16) & 255) + (float((b >> 16) & 255) - float((a >> 16) & 255)) * k);
    uint32_t g = uint32_t(float((a >> 8) & 255) + (float((b >> 8) & 255) - float((a >> 8) & 255)) * k);
    uint32_t bl = uint32_t(float(a & 255) + (float(b & 255) - float(a & 255)) * k);
    return 0xFF000000u | (r << 16) | (g << 8) | bl;
  }

  int aliveCount() const {
    int n = 0;
    for (const Enemy& e : enemies)
      if (e.alive) ++n;
    return n;
  }
  int enemiesLeft() const { return spawnRemaining + aliveCount(); }
  int waveCount(int w) const { return std::min(26, 5 + w * 2); }

  // ---------------------------------------------------------- layout et UI
  static const Btn* titleButtons(int& n) {
    static const Btn b[] = {
        {{62, 236, 318, 40}, "NOUVELLE PARTIE", true},
        {{62, 284, 318, 36}, "COMMANDES", false},
        {{62, 328, 318, 36}, "FICHE DU JEU", false},
        {{62, 372, 318, 36}, "QUITTER", false},
    };
    n = 4;
    return b;
  }
  static const Btn* ficheButtons(int& n) {
    static const Btn b[] = {{{398, 424, 164, 38}, "RETOUR", true}};
    n = 1;
    return b;
  }
  static const Btn* pauseButtons(int& n) {
    static const Btn b[] = {
        {{326, 176, 308, 40}, "REPRENDRE", true},
        {{326, 224, 308, 38}, "RECOMMENCER", false},
        {{326, 270, 308, 38}, "ACCUEIL", false},
    };
    n = 3;
    return b;
  }
  static const Btn* deadButtons(int& n) {
    static const Btn b[] = {
        {{300, 330, 174, 40}, "REESSAYER", true},
        {{486, 330, 174, 40}, "ACCUEIL", false},
    };
    n = 2;
    return b;
  }
  static const Btn* helpButtons(int& n) {
    static const Btn b[] = {{{398, 424, 164, 38}, "RETOUR", true}};
    n = 1;
    return b;
  }
  static RectF hudMenuRect() { return {8.f, 6.f, 92.f, 34.f}; }
  static RectF hudHealthRect() { return {108.f, 6.f, 266.f, 52.f}; }
  static RectF hudWaveRect() { return {382.f, 6.f, 300.f, 52.f}; }
  static RectF hudAmmoRect() { return {790.f, 6.f, 162.f, 52.f}; }
  static RectF hudRadarRect() { return {818.f, 68.f, 134.f, 134.f}; }

  void addObstacle(float x, float z, float hw, float hd, float h, int kind, uint32_t color) {
    Obstacle o;
    o.x = x; o.z = z; o.hw = hw; o.hd = hd; o.h = h; o.kind = kind; o.color = color;
    obstacles.push_back(o);
  }

  void buildArena() {
    obstacles.clear();
    // Murs peripheriques.
    addObstacle(0.f, -9.75f, 13.f, 0.25f, 2.8f, 5, 0xFF8A8880u);
    addObstacle(0.f, 9.75f, 13.f, 0.25f, 2.8f, 5, 0xFF8A8880u);
    addObstacle(-12.75f, 0.f, 0.25f, 10.f, 2.8f, 5, 0xFF8A8880u);
    addObstacle(12.75f, 0.f, 0.25f, 10.f, 2.8f, 5, 0xFF8A8880u);
    // Conteneurs.
    addObstacle(-5.4f, -2.4f, 1.8f, 0.9f, 2.2f, 0, 0xFF9A6A54u);
    addObstacle(5.6f, 1.8f, 1.8f, 0.9f, 2.2f, 0, 0xFF6E7F80u);
    addObstacle(0.0f, -5.6f, 1.4f, 0.75f, 2.0f, 0, 0xFF8C7A52u);
    addObstacle(-8.4f, 4.8f, 1.2f, 0.7f, 1.9f, 0, 0xFF7A6258u);
    // Caisses.
    addObstacle(2.4f, -1.0f, 0.55f, 0.55f, 1.1f, 1, 0xFFFFFFFFu);
    addObstacle(-1.8f, 2.6f, 0.55f, 0.55f, 1.0f, 1, 0xFFFFFFFFu);
    addObstacle(7.4f, -4.2f, 0.6f, 0.6f, 1.15f, 1, 0xFFFFFFFFu);
    addObstacle(-3.2f, 5.8f, 0.55f, 0.55f, 1.0f, 1, 0xFFFFFFFFu);
    addObstacle(8.0f, 5.2f, 0.6f, 0.6f, 1.1f, 1, 0xFFFFFFFFu);
    addObstacle(-9.2f, -5.8f, 0.55f, 0.55f, 1.0f, 1, 0xFFFFFFFFu);
    addObstacle(3.4f, 5.2f, 0.5f, 0.5f, 0.95f, 1, 0xFFFFFFFFu);
    // Barrieres.
    addObstacle(0.0f, 2.8f, 1.5f, 0.22f, 1.0f, 2, 0xFFFFFFFFu);
    addObstacle(-3.8f, 1.2f, 0.22f, 1.4f, 1.0f, 2, 0xFFFFFFFFu);
    addObstacle(4.2f, -3.6f, 0.22f, 1.4f, 1.0f, 2, 0xFFFFFFFFu);
    addObstacle(8.2f, 0.2f, 0.22f, 1.2f, 1.0f, 2, 0xFFFFFFFFu);
    // Piliers.
    addObstacle(-10.6f, -7.4f, 0.55f, 0.55f, 3.1f, 3, 0xFFFFFFFFu);
    addObstacle(10.6f, -7.4f, 0.55f, 0.55f, 3.1f, 3, 0xFFFFFFFFu);
    addObstacle(-10.6f, 7.4f, 0.55f, 0.55f, 3.1f, 3, 0xFFFFFFFFu);
    addObstacle(10.6f, 7.4f, 0.55f, 0.55f, 3.1f, 3, 0xFFFFFFFFu);
    // Futs.
    addObstacle(-2.2f, -4.0f, 0.40f, 0.40f, 1.05f, 4, 0xFFB06838u);
    addObstacle(6.8f, -1.6f, 0.40f, 0.40f, 1.05f, 4, 0xFF8A6A4Eu);
    addObstacle(-6.6f, 1.6f, 0.40f, 0.40f, 1.05f, 4, 0xFF9A7044u);
    addObstacle(2.8f, 7.2f, 0.40f, 0.40f, 1.05f, 4, 0xFF7A6A58u);
    // Lampes d'arene.
    lampPos[0] = {-10.05f, 3.30f, -6.85f};
    lampPos[1] = {10.05f, 3.30f, -6.85f};
    lampPos[2] = {-10.05f, 3.30f, 6.85f};
    lampPos[3] = {10.05f, 3.30f, 6.85f};
    lampPos[4] = {0.f, 4.4f, 0.f};
  }

  void buildMeshes() {
    cube_ = makeCube(1.f);
    sphere_ = sgeo::makeSphere(10, 6, 1.f);
    cyl_ = sgeo::makeCylinder(10, 1.f, 1.f, 1.f, true, true);
    groundMesh_ = makePlane(26.f, 20.5f, 1);
    auto box = [&](Mesh& dst, Vec3 size, Vec3 center, float rx = 0.f, float ry = 0.f,
                   float rz = 0.f) {
      Mat4 xf = Mat4::translation(center) * Mat4::rotationY(ry) * Mat4::rotationZ(rz) *
                Mat4::rotationX(rx) * Mat4::scale(size);
      sgeo::appendMesh(dst, cube_, xf);
    };
    auto ball = [&](Mesh& dst, Vec3 size, Vec3 center) {
      sgeo::appendMesh(dst, sphere_, Mat4::translation(center) * Mat4::scale(size));
    };
    auto tube = [&](Mesh& dst, float r, float h, float x, float y, float z) {
      sgeo::appendMesh(dst, cyl_, Mat4::translation({x, y, z}) * Mat4::scale({r, h, r}));
    };
    auto limb = [&](Mesh& dst, Vec3 size, Vec3 shoulder, float rx) {
      Mat4 xf = Mat4::translation(shoulder) * Mat4::rotationX(rx) * Mat4::scale(size);
      sgeo::appendMesh(dst, cyl_, xf);
    };

    // Pilier beton.
    box(pillarMesh_, {1.15f, 0.35f, 1.15f}, {0, 0.175f, 0});
    box(pillarMesh_, {0.72f, 2.55f, 0.72f}, {0, 1.625f, 0});
    box(pillarMesh_, {1.0f, 0.22f, 1.0f}, {0, 3.01f, 0});
    // Fut metallique.
    tube(barrelMesh_, 0.42f, 0.95f, 0, 0, 0);
    tube(barrelMesh_, 0.45f, 0.07f, 0, 0.0f, 0);
    tube(barrelMesh_, 0.45f, 0.07f, 0, 0.88f, 0);
    tube(barrelMesh_, 0.36f, 0.04f, 0, 0.95f, 0);
    // Mat de lampe.
    tube(lampMesh_, 0.07f, 3.5f, 0, 0, 0);
    box(lampMesh_, {0.75f, 0.08f, 0.08f}, {0.30f, 3.42f, 0});
    box(lampMesh_, {0.42f, 0.16f, 0.30f}, {0.62f, 3.34f, 0});
    box(lampGlowMesh_, {0.30f, 0.10f, 0.24f}, {0.62f, 3.24f, 0});
    // Traceur, flash, laser.
    sgeo::appendMesh(tracerMesh_, cube_, Mat4::translation({0, 0, 0.5f}) * Mat4::scale({0.03f, 0.03f, 1.f}));
    sgeo::appendMesh(muzzleMesh_, sphere_, Mat4::scale({0.11f, 0.09f, 0.20f}));
    // Bonus sante et munitions.
    box(healthMesh_, {0.36f, 0.11f, 0.08f}, {0, 0.55f, 0});
    box(healthMesh_, {0.11f, 0.36f, 0.08f}, {0, 0.55f, 0});
    box(ammoMesh_, {0.44f, 0.28f, 0.28f}, {0, 0.46f, 0});
    box(ammoMesh_, {0.30f, 0.06f, 0.20f}, {0, 0.63f, 0});

    // Operateur : corps, equipement, fusil, visiere, jambe.
    tube(playerBody_, 0.29f, 0.62f, 0, 0, 0);
    tube(playerBody_, 0.10f, 0.12f, 0, 0.60f, 0);
    ball(playerBody_, {0.14f, 0.12f, 0.14f}, {0.33f, 0.56f, 0});
    ball(playerBody_, {0.14f, 0.12f, 0.14f}, {-0.33f, 0.56f, 0});
    limb(playerBody_, {0.07f, 0.48f, 0.07f}, {0.33f, 0.56f, 0.02f}, 1.82f);
    limb(playerBody_, {0.07f, 0.48f, 0.07f}, {-0.33f, 0.56f, 0.02f}, 1.82f);
    box(playerGear_, {0.46f, 0.36f, 0.20f}, {0, 0.40f, 0.19f});
    box(playerGear_, {0.34f, 0.42f, 0.16f}, {0, 0.32f, -0.25f});
    box(playerGear_, {0.54f, 0.08f, 0.44f}, {0, 0.04f, 0});
    ball(playerGear_, {0.20f, 0.15f, 0.20f}, {0, 0.84f, 0});
    ball(playerGear_, {0.15f, 0.11f, 0.16f}, {0.34f, 0.60f, 0});
    ball(playerGear_, {0.15f, 0.11f, 0.16f}, {-0.34f, 0.60f, 0});
    box(playerRifle_, {0.075f, 0.13f, 0.34f}, {0.18f, 0.43f, 0.18f});
    box(playerRifle_, {0.085f, 0.12f, 0.44f}, {0.18f, 0.45f, 0.50f});
    box(playerRifle_, {0.06f, 0.20f, 0.10f}, {0.18f, 0.32f, 0.44f}, -0.15f);
    {
      Mat4 xf = Mat4::translation({0.18f, 0.46f, 0.70f}) * Mat4::rotationX(1.5707963f) *
                Mat4::scale({0.028f, 0.42f, 0.028f});
      sgeo::appendMesh(playerRifle_, cyl_, xf);
    }
    box(playerVisor_, {0.16f, 0.045f, 0.04f}, {0, 0.83f, 0.185f});
    sgeo::appendMesh(playerLeg_, cyl_, Mat4::translation({0, -0.86f, 0}) * Mat4::scale({0.105f, 0.86f, 0.105f}));
    box(playerLeg_, {0.19f, 0.13f, 0.30f}, {0, -0.80f, 0.06f});

    // Assaillant.
    tube(gruntMesh_, 0.10f, 0.78f, 0.14f, 0, 0);
    tube(gruntMesh_, 0.10f, 0.78f, -0.14f, 0, 0);
    box(gruntMesh_, {0.19f, 0.10f, 0.28f}, {0.14f, 0.05f, 0.05f});
    box(gruntMesh_, {0.19f, 0.10f, 0.28f}, {-0.14f, 0.05f, 0.05f});
    tube(gruntMesh_, 0.27f, 0.66f, 0, 0.72f, 0);
    box(gruntMesh_, {0.48f, 0.08f, 0.40f}, {0, 0.78f, 0});
    ball(gruntMesh_, {0.13f, 0.12f, 0.13f}, {0.31f, 1.28f, 0});
    ball(gruntMesh_, {0.13f, 0.12f, 0.13f}, {-0.31f, 1.28f, 0});
    limb(gruntMesh_, {0.07f, 0.44f, 0.07f}, {0.31f, 1.26f, 0.02f}, 1.75f);
    limb(gruntMesh_, {0.07f, 0.44f, 0.07f}, {-0.31f, 1.26f, 0.02f}, 1.75f);
    ball(gruntMesh_, {0.16f, 0.17f, 0.16f}, {0, 1.54f, 0.03f});
    ball(gruntMesh_, {0.18f, 0.12f, 0.18f}, {0, 1.61f, 0});
    // Tireur.
    tube(gunnerMesh_, 0.10f, 0.78f, 0.14f, 0, 0);
    tube(gunnerMesh_, 0.10f, 0.78f, -0.14f, 0, 0);
    box(gunnerMesh_, {0.19f, 0.10f, 0.28f}, {0.14f, 0.05f, 0.05f});
    box(gunnerMesh_, {0.19f, 0.10f, 0.28f}, {-0.14f, 0.05f, 0.05f});
    tube(gunnerMesh_, 0.27f, 0.64f, 0, 0.72f, 0);
    box(gunnerMesh_, {0.46f, 0.08f, 0.38f}, {0, 0.78f, 0});
    ball(gunnerMesh_, {0.13f, 0.12f, 0.13f}, {0.30f, 1.25f, 0});
    ball(gunnerMesh_, {0.13f, 0.12f, 0.13f}, {-0.30f, 1.25f, 0});
    limb(gunnerMesh_, {0.07f, 0.46f, 0.07f}, {0.30f, 1.23f, 0.02f}, 1.72f);
    limb(gunnerMesh_, {0.07f, 0.46f, 0.07f}, {-0.30f, 1.23f, 0.02f}, 1.72f);
    ball(gunnerMesh_, {0.16f, 0.17f, 0.16f}, {0, 1.50f, 0.03f});
    box(gunnerMesh_, {0.34f, 0.09f, 0.34f}, {0, 1.63f, 0});
    box(gunnerMesh_, {0.07f, 0.11f, 0.36f}, {0.16f, 1.08f, 0.20f});
    box(gunnerMesh_, {0.08f, 0.10f, 0.42f}, {0.16f, 1.10f, 0.54f});
    {
      Mat4 xf = Mat4::translation({0.16f, 1.11f, 0.74f}) * Mat4::rotationX(1.5707963f) *
                Mat4::scale({0.028f, 0.38f, 0.028f});
      sgeo::appendMesh(gunnerMesh_, cyl_, xf);
    }
    // Brute.
    tube(bruteMesh_, 0.16f, 0.70f, 0.24f, 0, 0);
    tube(bruteMesh_, 0.16f, 0.70f, -0.24f, 0, 0);
    box(bruteMesh_, {0.30f, 0.14f, 0.40f}, {0.24f, 0.07f, 0.06f});
    box(bruteMesh_, {0.30f, 0.14f, 0.40f}, {-0.24f, 0.07f, 0.06f});
    tube(bruteMesh_, 0.44f, 0.86f, 0, 0.64f, 0);
    box(bruteMesh_, {0.78f, 0.12f, 0.62f}, {0, 0.74f, 0});
    box(bruteMesh_, {0.28f, 0.22f, 0.44f}, {0.52f, 1.42f, 0});
    box(bruteMesh_, {0.28f, 0.22f, 0.44f}, {-0.52f, 1.42f, 0});
    limb(bruteMesh_, {0.12f, 0.58f, 0.12f}, {0.50f, 1.36f, 0.02f}, 1.68f);
    limb(bruteMesh_, {0.12f, 0.58f, 0.12f}, {-0.50f, 1.36f, 0.02f}, 1.68f);
    ball(bruteMesh_, {0.19f, 0.19f, 0.19f}, {0, 1.72f, 0.04f});
    box(bruteMesh_, {0.42f, 0.16f, 0.36f}, {0, 1.83f, 0});
    box(visorMesh_, {1.f, 1.f, 1.f}, {0, 0, 0});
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
  static void allocTex(Image& t, Image& nr, Image& rg, int n) {
    t.w = t.h = nr.w = nr.h = rg.w = rg.h = n;
    t.px.resize(size_t(n) * n);
    nr.px.resize(size_t(n) * n);
    rg.px.resize(size_t(n) * n);
    ++t.revision;
    ++nr.revision;
    ++rg.revision;
  }

  void buildTextures() {
    // Sol beton : dalles, fissures, usure.
    {
      const int n = 96;
      allocTex(floorTex_, floorNormal_, floorRough_, n);
      std::vector<float> H(size_t(n) * n);
      for (int y = 0; y < n; ++y) {
        for (int x = 0; x < n; ++x) {
          float u = (float(x) + 0.5f) / float(n), v = (float(y) + 0.5f) / float(n);
          float big = fbm2(u, v, 4, 4, 17u, 4);
          float fine = fbm2(u, v, 24, 24, 41u, 2);
          float crack = std::fabs(fbm2(u, v, 7, 7, 93u, 3) - 0.5f);
          float crackK = smooth01((0.028f - crack) / 0.028f);
          float seam = 1.f;
          float du = std::min(std::fabs(u - 0.0f), std::fabs(u - 1.0f));
          float dv = std::min(std::fabs(v - 0.0f), std::fabs(v - 1.0f));
          if (du < 0.018f || dv < 0.018f) seam = 0.55f;
          float h = 0.55f * big + 0.35f * fine - 0.35f * crackK;
          H[size_t(y) * n + x] = h;
          float shade = (0.34f + 0.14f * big + 0.07f * fine) * seam * (1.f - 0.35f * crackK);
          int r = int(std::clamp(shade * 1.05f * 255.f, 0.f, 255.f));
          int g = int(std::clamp(shade * 1.00f * 255.f, 0.f, 255.f));
          int b = int(std::clamp(shade * 0.93f * 255.f, 0.f, 255.f));
          size_t k = size_t(y) * n + x;
          floorTex_.px[k] = rgba(r, g, b);
          float hl = H[size_t(y) * n + ((x - 1 + n) % n)];
          float hr = H[size_t(y) * n + ((x + 1) % n)];
          float hd = H[size_t(((y - 1 + n) % n)) * n + x];
          float hu = H[size_t((y + 1) % n) * n + x];
          writeNormal(floorNormal_, k, hr - hl, hu - hd, 4.5f);
          int rv = int(std::clamp(198.f + 40.f * (1.f - big) + 16.f * crackK, 0.f, 255.f));
          floorRough_.px[k] = rgba(rv, rv, rv);
        }
      }
    }
    // Metal ondule des conteneurs : nervures, coulures, rouille.
    {
      const int n = 64;
      allocTex(metalTex_, metalNormal_, metalRough_, n);
      std::vector<float> H(size_t(n) * n);
      for (int y = 0; y < n; ++y) {
        for (int x = 0; x < n; ++x) {
          float u = (float(x) + 0.5f) / float(n), v = (float(y) + 0.5f) / float(n);
          float rib = 0.5f + 0.5f * std::sin(u * 6.2831853f * 6.f);
          float streak = fbm2(u, v, 10, 2, 19u, 3);
          float rust = smooth01((fbm2(u, v, 5, 5, 67u, 3) - 0.58f) / 0.16f);
          float h = rib * 0.8f + 0.2f * streak;
          H[size_t(y) * n + x] = h;
          float base = 0.42f + 0.30f * rib + 0.12f * streak;
          float r = base * 255.f, g = base * 248.f, b = base * 232.f;
          r = r + (118.f - r) * rust * 0.55f;
          g = g + (72.f - g) * rust * 0.55f;
          b = b + (40.f - b) * rust * 0.55f;
          size_t k = size_t(y) * n + x;
          metalTex_.px[k] = rgba(int(std::clamp(r, 0.f, 255.f)), int(std::clamp(g, 0.f, 255.f)),
                                 int(std::clamp(b, 0.f, 255.f)));
          float hl = H[size_t(y) * n + ((x - 1 + n) % n)];
          float hr = H[size_t(y) * n + ((x + 1) % n)];
          float hd = H[size_t(((y - 1 + n) % n)) * n + x];
          float hu = H[size_t((y + 1) % n) * n + x];
          writeNormal(metalNormal_, k, hr - hl, hu - hd, 3.2f);
          int rv = int(std::clamp(150.f + 60.f * rust + 35.f * (1.f - rib), 0.f, 255.f));
          metalRough_.px[k] = rgba(rv, rv, rv);
        }
      }
    }
    // Caisses : planches et sangles.
    {
      const int n = 64;
      allocTex(crateTex_, crateNormal_, crateRough_, n);
      std::vector<float> H(size_t(n) * n);
      for (int y = 0; y < n; ++y) {
        for (int x = 0; x < n; ++x) {
          float u = (float(x) + 0.5f) / float(n), v = (float(y) + 0.5f) / float(n);
          float grain = fbm2(u, v, 6, 28, 23u, 3);
          float plank = std::fabs(std::fmod(v * 5.f, 1.f) - 0.5f);
          float seam = plank > 0.44f ? 0.45f : 1.f;
          float strap = (u < 0.10f || u > 0.90f) ? 0.55f : 1.f;
          float h = 0.5f + 0.3f * grain + (strap < 1.f ? 0.25f : 0.f);
          H[size_t(y) * n + x] = h;
          float base = (0.46f + 0.18f * grain) * seam * strap;
          size_t k = size_t(y) * n + x;
          crateTex_.px[k] = rgba(int(std::clamp(base * 1.12f * 255.f, 0.f, 255.f)),
                                 int(std::clamp(base * 0.88f * 255.f, 0.f, 255.f)),
                                 int(std::clamp(base * 0.60f * 255.f, 0.f, 255.f)));
          float hl = H[size_t(y) * n + ((x - 1 + n) % n)];
          float hr = H[size_t(y) * n + ((x + 1) % n)];
          float hd = H[size_t(((y - 1 + n) % n)) * n + x];
          float hu = H[size_t((y + 1) % n) * n + x];
          writeNormal(crateNormal_, k, hr - hl, hu - hd, 3.6f);
          int rv = int(std::clamp(205.f + 25.f * (1.f - grain), 0.f, 255.f));
          crateRough_.px[k] = rgba(rv, rv, rv);
        }
      }
    }
    // Barrieres : bandes de danger usees.
    {
      const int n = 64;
      allocTex(barrierTex_, barrierNormal_, barrierRough_, n);
      for (int y = 0; y < n; ++y) {
        for (int x = 0; x < n; ++x) {
          float u = (float(x) + 0.5f) / float(n), v = (float(y) + 0.5f) / float(n);
          float wear = fbm2(u, v, 12, 12, 53u, 3);
          float band = std::fmod((u + v) * 4.f, 1.f);
          bool amber = band < 0.5f;
          float shade = 0.75f + 0.35f * wear;
          int r = amber ? int(std::clamp(190.f * shade, 0.f, 255.f))
                        : int(std::clamp(38.f * shade, 0.f, 255.f));
          int g = amber ? int(std::clamp(132.f * shade, 0.f, 255.f))
                        : int(std::clamp(38.f * shade, 0.f, 255.f));
          int b = amber ? int(std::clamp(52.f * shade, 0.f, 255.f))
                        : int(std::clamp(40.f * shade, 0.f, 255.f));
          size_t k = size_t(y) * n + x;
          barrierTex_.px[k] = rgba(r, g, b);
          barrierNormal_.px[k] = rgba(128, 128, 255);
          int rv = int(std::clamp(165.f + 45.f * wear, 0.f, 255.f));
          barrierRough_.px[k] = rgba(rv, rv, rv);
        }
      }
    }
  }

  void buildSounds() {
    tmpA_ = synthNoise(0.09f, 0.45f, 8.f);
    tmpB_ = synthSweep(520.f, 110.f, 0.11f, 0.28f);
    shotSnd_ = mixSounds({&tmpA_, &tmpB_});
    tmpA_ = synthNoise(0.08f, 0.32f, 8.f);
    tmpB_ = synthSweep(330.f, 150.f, 0.10f, 0.22f);
    enemyShotSnd_ = mixSounds({&tmpA_, &tmpB_});
    hitSnd_ = synthNoise(0.07f, 0.28f, 9.f);
    hurtSnd_ = synthSweep(190.f, 90.f, 0.22f, 0.34f);
    reloadSnd_ = synthSweep(420.f, 620.f, 0.16f, 0.16f, 16000);
    pickupSnd_ = synthSweep(700.f, 1300.f, 0.16f, 0.22f);
    dashSnd_ = synthSweep(240.f, 640.f, 0.16f, 0.22f);
    waveSnd_ = mixSounds({&(tmpA_ = synthNote(440.f, 0.24f, 0.18f, 1)),
                          &(tmpB_ = synthNote(660.f, 0.28f, 0.14f, 1))});
    deathSnd_ = synthSweep(300.f, 60.f, 0.7f, 0.36f);
  }

  void addTitleEnemy(int kind, float x, float z, float yaw) {
    Enemy e;
    e.kind = kind;
    e.pos = e.prevPos = {x, 0.f, z};
    e.yaw = e.prevYaw = yaw;
    e.hp = e.maxHp = 50;
    e.alive = true;
    e.spawnT = 0.f;
    enemies.push_back(e);
  }

  void init() {
    if (inited) return;
    buildArena();
    buildMeshes();
    buildTextures();
    buildSounds();
    sceneItems_.reserve(320);
    particles.gravity = -5.5f;
    particles.seed = 0x1234ABCDu;
    inited = true;
    openTitle();
  }

  void openTitle() {
    if (!inited) {
      init();
      return;
    }
    phase = ShooterPhase::Title;
    wave = 1;
    score = 0;
    kills = 0;
    combo = 1;
    comboT = 0.f;
    bannerT = 0.f;
    toastT = 0.f;
    spawnRemaining = 0;
    waveCleared = false;
    waveGap = 0.f;
    playerX = prevPlayerX = 0.f;
    playerZ = prevPlayerZ = 6.4f;
    playerYaw = prevPlayerYaw = 3.14159265f;
    aimX = 0.f;
    aimZ = 0.f;
    hp = maxHp;
    ammo = magSize;
    reloadT = 0.f;
    fireCd = 0.f;
    dashT = dashCd = 0.f;
    invuln = hurtFlash = muzzleT = shakeT = 0.f;
    walkPhase = moveAmt = 0.f;
    hitMarkerT = hitMarkerKillT = 0.f;
    bullets.clear();
    tracers.clear();
    pickups.clear();
    particles.particles.clear();
    enemies.clear();
    addTitleEnemy(0, -3.0f, -1.2f, 0.7f);
    addTitleEnemy(1, 3.8f, -2.4f, -0.8f);
    addTitleEnemy(2, 1.2f, -4.0f, 0.1f);
    audio.setMusic(3, 0.8f);
    audio.setAmbience(2, 0.9f);
  }

  void startNewGame(uint32_t seed) {
    if (!inited) init();
    runSeed = seed ? seed : (uint32_t(std::time(nullptr)) ^ 0xA53C9E1u);
    rng_.seed(runSeed ^ 0x7F4A7C15u);
    enemies.clear();
    bullets.clear();
    tracers.clear();
    pickups.clear();
    particles.particles.clear();
    playerX = prevPlayerX = 0.f;
    playerZ = prevPlayerZ = 6.4f;
    playerYaw = prevPlayerYaw = 3.14159265f;
    aimX = 0.f;
    aimZ = 4.0f;
    hp = maxHp;
    ammo = magSize;
    reloadT = 0.f;
    fireCd = 0.f;
    dashT = dashCd = 0.f;
    invuln = 0.6f;
    hurtFlash = muzzleT = recoil = shakeT = 0.f;
    walkPhase = moveAmt = 0.f;
    stepTimer = 0.f;
    hitMarkerT = hitMarkerKillT = 0.f;
    wave = 1;
    score = 0;
    kills = 0;
    combo = 1;
    comboT = 0.f;
    waveCleared = false;
    waveGap = 0.f;
    spawnRemaining = waveCount(1);
    spawnTimer = 0.35f;
    banner = "VAGUE 1";
    bannerT = 2.2f;
    toast = "TIREZ POUR OUVRIR LE FEU";
    toastT = 2.6f;
    phase = ShooterPhase::Play;
    audio.setMusic(2, 0.7f);
    audio.setAmbience(2, 0.9f);
    audio.play(AudioCue::Transition, 0.7f);
  }

  void loadBest(pyx::Pyxora& g) {
    if (bestLoaded) return;
    bestLoaded = true;
    std::string s = g.readText(g.dataPath(secteur::kRecordFichier));
    int v = 0;
    for (char c : s) {
      if (c < '0' || c > '9') break;
      v = v * 10 + (c - '0');
      if (v > 100000000) break;
    }
    best = std::max(0, v);
  }
  void saveBest(pyx::Pyxora& g) {
    if (score > best) best = score;
    g.writeText(g.dataPath(secteur::kRecordFichier), std::to_string(best));
  }

  // ------------------------------------------------------------ collisions
  void resolveCircle(float& x, float& z, float r) const {
    for (const Obstacle& o : obstacles) {
      float cx = std::clamp(x, o.x - o.hw, o.x + o.hw);
      float cz = std::clamp(z, o.z - o.hd, o.z + o.hd);
      float dx = x - cx, dz = z - cz;
      float d2 = dx * dx + dz * dz;
      if (d2 >= r * r) continue;
      if (d2 > 1e-6f) {
        float d = std::sqrt(d2);
        x = cx + dx / d * r;
        z = cz + dz / d * r;
      } else {
        float l = x - (o.x - o.hw), rr = (o.x + o.hw) - x;
        float tt = z - (o.z - o.hd), bb = (o.z + o.hd) - z;
        float m = std::min(std::min(l, rr), std::min(tt, bb));
        if (m == l) x = o.x - o.hw - r;
        else if (m == rr) x = o.x + o.hw + r;
        else if (m == tt) z = o.z - o.hd - r;
        else z = o.z + o.hd + r;
      }
    }
    x = std::clamp(x, -secteur::kArenaX, secteur::kArenaX);
    z = std::clamp(z, -secteur::kArenaZ, secteur::kArenaZ);
  }

  bool pointBlocked(float x, float z, float margin = 0.f) const {
    for (const Obstacle& o : obstacles) {
      if (x > o.x - o.hw - margin && x < o.x + o.hw + margin &&
          z > o.z - o.hd - margin && z < o.z + o.hd + margin)
        return true;
    }
    return false;
  }

  float rayObstacles(float ox, float oz, float dx, float dz, float maxT) const {
    float best = maxT;
    for (const Obstacle& o : obstacles) {
      float tmin = 0.f, tmax = best;
      bool hit = true;
      float mn[2] = {o.x - o.hw, o.z - o.hd};
      float mx[2] = {o.x + o.hw, o.z + o.hd};
      float org[2] = {ox, oz};
      float dir[2] = {dx, dz};
      for (int a = 0; a < 2 && hit; ++a) {
        if (std::fabs(dir[a]) < 1e-6f) {
          if (org[a] < mn[a] || org[a] > mx[a]) hit = false;
        } else {
          float t1 = (mn[a] - org[a]) / dir[a];
          float t2 = (mx[a] - org[a]) / dir[a];
          if (t1 > t2) std::swap(t1, t2);
          tmin = std::max(tmin, t1);
          tmax = std::min(tmax, t2);
          if (tmin > tmax) hit = false;
        }
      }
      if (hit && tmin >= 0.f && tmin < best) best = tmin;
    }
    return best;
  }

  static float rayCircle(float ox, float oz, float dx, float dz, float cx, float cz, float r) {
    float ex = ox - cx, ez = oz - cz;
    float b = ex * dx + ez * dz;
    float c = ex * ex + ez * ez - r * r;
    float disc = b * b - c;
    if (disc < 0.f) return -1.f;
    float s = std::sqrt(disc);
    float t = -b - s;
    if (t < 0.f) t = -b + s;
    return t >= 0.f ? t : -1.f;
  }

  bool lineOfSight(float ax, float az, float bx, float bz) const {
    float dx = bx - ax, dz = bz - az;
    float d = std::sqrt(dx * dx + dz * dz);
    if (d < 1e-4f) return true;
    dx /= d;
    dz /= d;
    return rayObstacles(ax, az, dx, dz, d) >= d - 0.05f;
  }

  // ------------------------------------------------------------- mise a jour
  void update(pyx::Pyxora& g, float dt, const pyx::Settings& st) {
    (void)st;
    if (!inited) init();
    loadBest(g);
    dt = std::clamp(dt, 0.f, 0.05f);
    prevT = t;
    t += dt;
    prevPlayerX = playerX;
    prevPlayerZ = playerZ;
    prevPlayerYaw = playerYaw;
    for (Enemy& e : enemies) {
      e.prevPos = e.pos;
      e.prevYaw = e.yaw;
    }
    for (Tracer& tr : tracers) tr.t -= dt;
    tracers.erase(std::remove_if(tracers.begin(), tracers.end(),
                                 [](const Tracer& tr) { return tr.t <= 0.f; }),
                  tracers.end());
    if (bannerT > 0.f) bannerT -= dt;
    if (toastT > 0.f) toastT -= dt;
    if (phase != ShooterPhase::Pause) particles.update(dt);

    switch (phase) {
      case ShooterPhase::Title: {
        if (rng_.unit() < dt * 8.f) {
          float x = rng_.range(-11.f, 11.f), z = rng_.range(-8.f, 8.f);
          particles.emit({x, 0.1f, z}, {rng_.range(-.2f, .2f), 0.5f, rng_.range(-.2f, .2f)},
                         1.4f, 1.6f, 0xFFC88A50u);
        }
        int n = 0;
        const Btn* b = titleButtons(n);
        if (g.actionPressed(0) || g.actionPressed(1)) {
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
              phase = ShooterPhase::Help;
              audio.play(AudioCue::Click, 0.6f);
            } else if (i == 2) {
              phase = ShooterPhase::Fiche;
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
      case ShooterPhase::Help:
      case ShooterPhase::Fiche: {
        int n = 0;
        const Btn* b = (phase == ShooterPhase::Fiche) ? ficheButtons(n) : helpButtons(n);
        if (g.pressed(pyx::Key::Escape) || g.actionPressed(1) ||
            (b[0].r.has(g.mouseX(), g.mouseY()) && g.click())) {
          phase = ShooterPhase::Title;
          audio.play(AudioCue::Back, 0.6f);
        }
        break;
      }
      case ShooterPhase::Play:
        updatePlay(g, dt);
        break;
      case ShooterPhase::Pause: {
        if (g.pressed(pyx::Key::P) || g.pressed(pyx::Key::Escape)) {
          phase = ShooterPhase::Play;
          audio.play(AudioCue::Back, 0.6f);
          break;
        }
        int n = 0;
        const Btn* b = pauseButtons(n);
        if (g.click()) {
          for (int i = 0; i < n; ++i) {
            if (!b[i].r.has(g.mouseX(), g.mouseY())) continue;
            if (i == 0) {
              phase = ShooterPhase::Play;
              audio.play(AudioCue::Click, 0.6f);
            } else if (i == 1) {
              uint32_t seed = uint32_t(std::time(nullptr)) * 2654435761u ^
                              uint32_t((t + 1.f) * 100000.f) ^ 0x51A7E3u;
              startNewGame(seed);
            } else {
              saveBest(g);
              openTitle();
            }
            break;
          }
        }
        break;
      }
      case ShooterPhase::Dead: {
        int n = 0;
        const Btn* b = deadButtons(n);
        if (g.actionPressed(0) || g.actionPressed(1) || g.pressed(pyx::Key::Enter)) {
          uint32_t seed = uint32_t(std::time(nullptr)) * 2654435761u ^
                          uint32_t((t + 1.f) * 100000.f) ^ 0x7C3A91u;
          startNewGame(seed);
        } else if (g.click()) {
          for (int i = 0; i < n; ++i) {
            if (!b[i].r.has(g.mouseX(), g.mouseY())) continue;
            if (i == 0) {
              uint32_t seed = uint32_t(std::time(nullptr)) * 2654435761u ^
                              uint32_t((t + 1.f) * 100000.f) ^ 0x7C3A91u;
              startNewGame(seed);
            } else {
              saveBest(g);
              openTitle();
            }
            break;
          }
        }
        break;
      }
    }
    audio.update(dt, true);
    audio.flush(g);
  }

  int nearestEnemy(float x, float z, float maxDist) const {
    int bestI = -1;
    float bestD = maxDist * maxDist;
    for (size_t i = 0; i < enemies.size(); ++i) {
      const Enemy& e = enemies[i];
      if (!e.alive || e.spawnT > 0.f) continue;
      float dx = e.pos.x - x, dz = e.pos.z - z;
      float d = dx * dx + dz * dz;
      if (d < bestD) {
        bestD = d;
        bestI = int(i);
      }
    }
    return bestI;
  }

  bool screenToGround(float mx, float my, int W, int H, float& outX, float& outZ) const {
    if (W <= 0 || H <= 0) return false;
    Vec3 eye{playerX, 15.5f, playerZ + 8.5f};
    Vec3 target{playerX, 0.9f, playerZ};
    Vec3 f = normalize(target - eye);
    Vec3 r = normalize(cross(f, {0, 1, 0}));
    Vec3 u = cross(r, f);
    float th = std::tan(0.88f * 0.5f);
    float aspect = float(W) / float(H);
    float nx = 2.f * mx / float(W) - 1.f;
    float ny = 1.f - 2.f * my / float(H);
    Vec3 dir = normalize(f + r * (nx * th * aspect) + u * (ny * th));
    if (dir.y > -0.02f) return false;
    float tt = (1.2f - eye.y) / dir.y;
    if (tt <= 0.f) return false;
    outX = eye.x + dir.x * tt;
    outZ = eye.z + dir.z * tt;
    return true;
  }

  void startReload(pyx::Pyxora& g) {
    if (reloadT > 0.f || ammo >= magSize) return;
    reloadT = reloadTotal;
    toast = "RECHARGEMENT";
    toastT = reloadTotal;
    g.play(reloadSnd_, 0.45f, 0);
  }

  void fireShot(pyx::Pyxora& g) {
    ammo--;
    fireCd = 0.115f;
    recoil = 1.f;
    muzzleT = 0.06f;
    shakeT = std::max(shakeT, 0.055f);
    float ang = playerYaw + (rng_.unit() - 0.5f) * 0.026f;
    float dx = std::sin(ang), dz = std::cos(ang);
    float ox = playerX + dx * 0.55f, oz = playerZ + dz * 0.55f;
    float wallT = rayObstacles(ox, oz, dx, dz, 30.f);
    int hit = -1;
    float hitT = wallT;
    for (size_t i = 0; i < enemies.size(); ++i) {
      const Enemy& e = enemies[i];
      if (!e.alive || e.spawnT > 0.f) continue;
      float tHit = rayCircle(ox, oz, dx, dz, e.pos.x, e.pos.z, e.radius + 0.05f);
      if (tHit >= 0.f && tHit < hitT) {
        hitT = tHit;
        hit = int(i);
      }
    }
    Vec3 a{ox, 1.22f, oz};
    Vec3 b{ox + dx * hitT, 1.22f, oz + dz * hitT};
    Tracer tr;
    tr.a = a;
    tr.b = b;
    tr.t = 0.07f;
    tracers.push_back(tr);
    if (hit >= 0) {
      int dmg = 32 + int(rng_.next() % 9u);
      damageEnemy(g, hit, dmg, dx, dz);
    } else if (wallT < 29.5f) {
      particles.burst({b.x, 1.2f, b.z}, 5, 1.6f, 0.22f, 0xFFD8B47Au);
    }
    if (ammo <= 0) startReload(g);
    g.play(shotSnd_, 0.55f, 0);
  }

  void killEnemy(pyx::Pyxora& g, int index) {
    Enemy& e = enemies[size_t(index)];
    e.alive = false;
    e.hp = 0;
    e.deathT = 0.75f;
    int base = e.kind == 0 ? 100 : (e.kind == 1 ? 150 : 320);
    score += base * combo;
    if (score > best) best = score;
    ++kills;
    combo = std::min(8, combo + 1);
    comboT = 3.0f;
    hitMarkerKillT = 0.22f;
    hitMarkerT = 0.12f;
    particles.burst({e.pos.x, 1.1f, e.pos.z}, 14, 3.0f, 0.5f, 0xFFFF9A4Au);
    dropPickup(e.pos.x, e.pos.z);
    g.play(hitSnd_, 0.45f, 0);
  }

  void damageEnemy(pyx::Pyxora& g, int index, int dmg, float dx, float dz) {
    (void)dx;
    (void)dz;
    Enemy& e = enemies[size_t(index)];
    e.hp -= dmg;
    e.hitFlash = 0.14f;
    hitMarkerT = 0.12f;
    particles.burst({e.pos.x, 1.15f, e.pos.z}, 5, 2.2f, 0.25f, 0xFFF0C070u);
    if (e.hp <= 0)
      killEnemy(g, index);
    else
      g.play(hitSnd_, 0.35f, 0);
  }

  void dropPickup(float x, float z) {
    float r = rng_.unit();
    int type = -1;
    if (r < (hp < 55 ? 0.34f : 0.12f)) type = 0;
    else if (r < 0.48f) type = 1;
    if (type < 0) return;
    Pickup p;
    p.x = x;
    p.z = z;
    p.t = 0.f;
    p.type = type;
    if (pointBlocked(p.x, p.z, 0.25f)) {
      p.x += (playerX - x) * 0.35f;
      p.z += (playerZ - z) * 0.35f;
      resolveCircle(p.x, p.z, 0.30f);
    }
    pickups.push_back(p);
  }

  void hurtPlayer(pyx::Pyxora& g, int dmg, float fromX, float fromZ) {
    if (invuln > 0.f || phase != ShooterPhase::Play) return;
    hp -= dmg;
    hurtFlash = 0.38f;
    invuln = 0.38f;
    shakeT = std::max(shakeT, 0.22f);
    float dx = playerX - fromX, dz = playerZ - fromZ;
    float d = std::sqrt(dx * dx + dz * dz);
    if (d > 1e-4f) {
      playerX += dx / d * 0.28f;
      playerZ += dz / d * 0.28f;
      resolveCircle(playerX, playerZ, 0.42f);
    }
    particles.burst({playerX, 1.2f, playerZ}, 8, 2.0f, 0.3f, 0xFFC8463Au);
    g.play(hurtSnd_, 0.6f, 0);
    if (hp <= 0) {
      hp = 0;
      phase = ShooterPhase::Dead;
      saveBest(g);
      audio.setMusic(1, 0.6f);
      g.play(deathSnd_, 0.6f, 0);
      particles.burst({playerX, 1.0f, playerZ}, 22, 3.2f, 0.7f, 0xFFD06A3Au);
    }
  }

  void updatePlay(pyx::Pyxora& g, float dt) {
    fireCd = std::max(0.f, fireCd - dt);
    dashCd = std::max(0.f, dashCd - dt);
    invuln = std::max(0.f, invuln - dt);
    hurtFlash = std::max(0.f, hurtFlash - dt);
    muzzleT = std::max(0.f, muzzleT - dt);
    recoil = std::max(0.f, recoil - dt * 7.f);
    shakeT = std::max(0.f, shakeT - dt);
    hitMarkerT = std::max(0.f, hitMarkerT - dt);
    hitMarkerKillT = std::max(0.f, hitMarkerKillT - dt);
    if (comboT > 0.f) {
      comboT -= dt;
      if (comboT <= 0.f) combo = 1;
    }
    if (g.pressed(pyx::Key::P) || g.pressed(pyx::Key::Escape)) {
      phase = ShooterPhase::Pause;
      audio.play(AudioCue::Click, 0.6f);
      return;
    }
    if (g.click() && hudMenuRect().has(g.mouseX(), g.mouseY())) {
      phase = ShooterPhase::Pause;
      audio.play(AudioCue::Click, 0.6f);
      return;
    }
    autoAim = g.touchPadEnabled();
    float ax = g.axisX(), ay = g.axisY();
    float inLen = std::sqrt(ax * ax + ay * ay);
    if (inLen > 1.f) {
      ax /= inLen;
      ay /= inLen;
      inLen = 1.f;
    }
    if (inLen < 0.12f) {
      ax = ay = 0.f;
      inLen = 0.f;
    }
    float mx = ax, mz = ay;

    // Visee : auto-verrouillage tactile ou souris projetee au sol.
    int targetIdx = nearestEnemy(playerX, playerZ, 16.f);
    if (autoAim) {
      if (targetIdx >= 0) {
        aimX = enemies[size_t(targetIdx)].pos.x;
        aimZ = enemies[size_t(targetIdx)].pos.z;
      } else if (inLen > 0.01f) {
        aimX = playerX + mx * 4.f;
        aimZ = playerZ + mz * 4.f;
      } else {
        aimX = playerX + std::sin(playerYaw) * 4.f;
        aimZ = playerZ + std::cos(playerYaw) * 4.f;
      }
    } else {
      float gx = 0.f, gz = 0.f;
      if (screenToGround(g.mouseX(), g.mouseY(), g.width(), g.height(), gx, gz)) {
        aimX = gx;
        aimZ = gz;
      } else {
        aimX = playerX + std::sin(playerYaw) * 4.f;
        aimZ = playerZ + std::cos(playerYaw) * 4.f;
      }
    }
    float aimDx = aimX - playerX, aimDz = aimZ - playerZ;
    float aimYaw = (aimDx * aimDx + aimDz * aimDz > 1e-4f)
                       ? std::atan2(aimDx, aimDz)
                       : playerYaw;
    playerYaw = lerpAngle(playerYaw, aimYaw, 1.f - std::exp(-dt * 16.f));

    if (g.actionPressed(1) && dashCd <= 0.f && dashT <= 0.f) {
      dashT = 0.18f;
      dashCd = 0.95f;
      invuln = std::max(invuln, 0.26f);
      if (inLen > 0.01f) {
        dashDirX = mx;
        dashDirZ = mz;
      } else {
        dashDirX = std::sin(playerYaw);
        dashDirZ = std::cos(playerYaw);
      }
      g.play(dashSnd_, 0.5f, 0);
    }

    float speed = 5.6f;
    if (dashT > 0.f) {
      dashT -= dt;
      speed = 16.f;
      mx = dashDirX;
      mz = dashDirZ;
      inLen = 1.f;
    }
    playerX += mx * speed * dt;
    playerZ += mz * speed * dt;
    resolveCircle(playerX, playerZ, 0.42f);
    moveAmt = smooth01(std::min(1.f, std::sqrt(mx * mx + mz * mz)));
    walkPhase += dt * (dashT > 0.f ? 20.f : 10.f) * (0.25f + 0.75f * moveAmt);
    if (moveAmt > 0.1f && dashT <= 0.f) {
      stepTimer -= dt;
      if (stepTimer <= 0.f) {
        stepTimer = 0.30f;
        particles.emit({playerX - mx * 0.25f, 0.08f, playerZ - mz * 0.25f},
                       {-mx * 0.4f, 0.35f, -mz * 0.4f}, 0.35f, 1.6f, 0xFF8C806Au);
      }
    } else {
      stepTimer = 0.f;
    }

    if (reloadT > 0.f) {
      reloadT -= dt;
      if (reloadT <= 0.f) {
        reloadT = 0.f;
        ammo = magSize;
        toast = "CHARGEUR PLEIN";
        toastT = 1.2f;
      }
    }
    if ((g.pressed(pyx::Key::R) || g.actionPressed(2)) && reloadT <= 0.f &&
        ammo < magSize)
      startReload(g);

    bool wantFire = g.mouseDown(0) || g.action(0);
    if (wantFire && reloadT <= 0.f && fireCd <= 0.f) {
      if (ammo <= 0)
        startReload(g);
      else
        fireShot(g);
    }

    updateBullets(g, dt);
    if (phase != ShooterPhase::Play) return;
    updateEnemies(g, dt);
    if (phase != ShooterPhase::Play) return;
    updatePickups(g, dt);
    updateWaves(g, dt);
    enemies.erase(std::remove_if(enemies.begin(), enemies.end(),
                                 [](const Enemy& e) { return !e.alive && e.deathT <= 0.f; }),
                  enemies.end());
  }

  void fireEnemyBullet(pyx::Pyxora& g, const Enemy& e) {
    float dx = playerX - e.pos.x, dz = playerZ - e.pos.z;
    float d = std::sqrt(dx * dx + dz * dz);
    if (d < 1e-4f) return;
    dx /= d;
    dz /= d;
    Bullet b;
    b.pos = {e.pos.x + dx * 0.55f, 1.2f, e.pos.z + dz * 0.55f};
    b.dx = dx;
    b.dz = dz;
    b.speed = 9.5f;
    b.life = 3.f;
    b.damage = e.damage;
    b.alive = true;
    bullets.push_back(b);
    particles.emit({b.pos.x, 1.2f, b.pos.z}, {dx * 2.f, 0.f, dz * 2.f}, 0.12f, 2.2f,
                   0xFFFFB060u);
    g.play(enemyShotSnd_, 0.38f, 0);
  }

  void updateEnemies(pyx::Pyxora& g, float dt) {
    for (size_t i = 0; i < enemies.size(); ++i) {
      Enemy& e = enemies[i];
      if (!e.alive) {
        if (e.deathT > 0.f) e.deathT -= dt;
        continue;
      }
      if (e.spawnT > 0.f) {
        e.spawnT -= dt;
        continue;
      }
      e.hitFlash = std::max(0.f, e.hitFlash - dt);
      e.attackCd = std::max(0.f, e.attackCd - dt);
      float dx = playerX - e.pos.x, dz = playerZ - e.pos.z;
      float d = std::sqrt(dx * dx + dz * dz);
      float ux = d > 1e-4f ? dx / d : 0.f;
      float uz = d > 1e-4f ? dz / d : 1.f;
      e.yaw = lerpAngle(e.yaw, std::atan2(dx, dz), 1.f - std::exp(-dt * 8.f));

      if (e.windup > 0.f) {
        e.windup -= dt;
        if (e.windup <= 0.f) {
          if (e.kind == 0) {
            if (d < 1.9f) hurtPlayer(g, e.damage, e.pos.x, e.pos.z);
            e.attackCd = 1.0f + rng_.unit() * 0.3f;
          } else if (e.kind == 1) {
            fireEnemyBullet(g, e);
            e.attackCd = std::max(0.85f, 1.55f + rng_.unit() * 0.5f - float(wave) * 0.02f);
          } else {
            if (d < 2.9f) {
              hurtPlayer(g, e.damage, e.pos.x, e.pos.z);
              shakeT = std::max(shakeT, 0.35f);
            }
            particles.burst({e.pos.x + ux, 0.2f, e.pos.z + uz}, 12, 2.8f, 0.45f,
                            0xFFC89060u);
            e.attackCd = 1.8f;
          }
          if (phase != ShooterPhase::Play) return;
        }
        continue;
      }

      float vx = 0.f, vz = 0.f;
      if (e.kind == 0) {
        if (d > 1.15f) {
          vx = ux * e.speed;
          vz = uz * e.speed;
        }
        if (d < 1.45f && e.attackCd <= 0.f) e.windup = 0.34f;
      } else if (e.kind == 1) {
        e.strafeT -= dt;
        if (e.strafeT <= 0.f) {
          e.strafeT = 1.4f + rng_.unit() * 1.6f;
          e.strafeDir = rng_.unit() < 0.5f ? -1.f : 1.f;
        }
        float px = -uz * e.strafeDir, pz = ux * e.strafeDir;
        if (d > 8.2f) {
          vx = ux * e.speed;
          vz = uz * e.speed;
        } else if (d < 4.4f) {
          vx = -ux * e.speed;
          vz = -uz * e.speed;
        } else {
          vx = px * e.speed * 0.8f;
          vz = pz * e.speed * 0.8f;
        }
        if (e.attackCd <= 0.f && d < 13.5f && lineOfSight(e.pos.x, e.pos.z, playerX, playerZ))
          e.windup = 0.36f;
      } else {
        if (d > 1.7f) {
          vx = ux * e.speed;
          vz = uz * e.speed;
        }
        if (d < 2.25f && e.attackCd <= 0.f) e.windup = 0.55f;
      }
      e.pos.x += vx * dt;
      e.pos.z += vz * dt;
      resolveCircle(e.pos.x, e.pos.z, e.radius);
    }

    // Separation douce pour eviter les superpositions.
    for (size_t i = 0; i < enemies.size(); ++i) {
      Enemy& a = enemies[i];
      if (!a.alive) continue;
      for (size_t j = i + 1; j < enemies.size(); ++j) {
        Enemy& b = enemies[j];
        if (!b.alive) continue;
        float dx = b.pos.x - a.pos.x, dz = b.pos.z - a.pos.z;
        float d = std::sqrt(dx * dx + dz * dz);
        float minD = a.radius + b.radius + 0.08f;
        if (d > 1e-4f && d < minD) {
          float push = (minD - d) * 0.5f;
          a.pos.x -= dx / d * push;
          a.pos.z -= dz / d * push;
          b.pos.x += dx / d * push;
          b.pos.z += dz / d * push;
        }
      }
    }
    for (Enemy& e : enemies) {
      if (e.alive && e.spawnT <= 0.f) resolveCircle(e.pos.x, e.pos.z, e.radius);
    }
  }

  void updateBullets(pyx::Pyxora& g, float dt) {
    for (Bullet& b : bullets) {
      if (!b.alive) continue;
      b.life -= dt;
      if (b.life <= 0.f) {
        b.alive = false;
        continue;
      }
      float nx = b.pos.x + b.dx * b.speed * dt;
      float nz = b.pos.z + b.dz * b.speed * dt;
      if (pointBlocked(nx, nz, 0.05f) || std::fabs(nx) > 12.4f || std::fabs(nz) > 9.4f) {
        b.alive = false;
        particles.burst({nx, 1.2f, nz}, 4, 1.4f, 0.2f, 0xFFD8B47Au);
        continue;
      }
      float sx = nx - b.pos.x, sz = nz - b.pos.z;
      float len2 = sx * sx + sz * sz;
      float tt = 0.f;
      if (len2 > 1e-8f)
        tt = std::clamp(((playerX - b.pos.x) * sx + (playerZ - b.pos.z) * sz) / len2, 0.f, 1.f);
      float cx = b.pos.x + sx * tt, cz = b.pos.z + sz * tt;
      float ddx = cx - playerX, ddz = cz - playerZ;
      if (ddx * ddx + ddz * ddz < 0.42f * 0.42f) {
        b.alive = false;
        hurtPlayer(g, b.damage, b.pos.x, b.pos.z);
        continue;
      }
      b.pos.x = nx;
      b.pos.z = nz;
    }
    bullets.erase(std::remove_if(bullets.begin(), bullets.end(),
                                 [](const Bullet& b) { return !b.alive; }),
                  bullets.end());
  }

  void updatePickups(pyx::Pyxora& g, float dt) {
    for (Pickup& p : pickups) {
      p.t += dt;
      float dx = playerX - p.x, dz = playerZ - p.z;
      if (dx * dx + dz * dz > 1.1f * 1.1f) continue;
      bool taken = false;
      if (p.type == 0 && hp < maxHp) {
        hp = std::min(maxHp, hp + 30);
        toast = "SOIN +30";
        toastT = 1.4f;
        taken = true;
      } else if (p.type == 1) {
        ammo = magSize;
        reloadT = 0.f;
        toast = "MUNITIONS RECHARGEES";
        toastT = 1.4f;
        taken = true;
      }
      if (taken) {
        p.t = -1.f;
        g.play(pickupSnd_, 0.5f, 0);
        particles.burst({p.x, 0.7f, p.z}, 8, 1.8f, 0.35f,
                        p.type == 0 ? 0xFF7AD6A0u : 0xFFFFB45Au);
      }
    }
    pickups.erase(std::remove_if(pickups.begin(), pickups.end(),
                                 [](const Pickup& p) { return p.t < 0.f || p.t > 22.f; }),
                  pickups.end());
  }

  int pickKind() {
    float r = rng_.unit();
    if (wave >= 3 && r < 0.14f) return 2;
    if (wave >= 2 && r < 0.42f) return 1;
    return 0;
  }

  void spawnEnemy() {
    static const float pts[9][2] = {
        {-11.8f, -8.6f}, {11.8f, -8.6f}, {-11.8f, 8.6f}, {11.8f, 8.6f}, {-11.8f, 0.f},
        {11.8f, 0.f},   {0.f, -8.6f},   {-6.f, -8.6f},   {6.f, -8.6f}};
    float x = pts[0][0], z = pts[0][1];
    bool found = false;
    for (int tries = 0; tries < 16 && !found; ++tries) {
      int idx = int(rng_.next() % 9u);
      float cx = pts[idx][0] + rng_.range(-0.35f, 0.35f);
      float cz = pts[idx][1] + rng_.range(-0.35f, 0.35f);
      float dx = cx - playerX, dz = cz - playerZ;
      if (dx * dx + dz * dz < 5.0f * 5.0f) continue;
      if (pointBlocked(cx, cz, 0.5f)) continue;
      bool near = false;
      for (const Enemy& e : enemies) {
        if (!e.alive) continue;
        float ex = e.pos.x - cx, ez = e.pos.z - cz;
        if (ex * ex + ez * ez < 1.3f * 1.3f) {
          near = true;
          break;
        }
      }
      if (near) continue;
      x = cx;
      z = cz;
      found = true;
    }
    Enemy e;
    e.kind = pickKind();
    if (e.kind == 0) {
      e.maxHp = e.hp = 52 + (wave - 1) * 6;
      e.speed = 3.2f + std::min(0.9f, float(wave) * 0.05f);
      e.damage = 12;
      e.radius = 0.38f;
      e.attackCd = 0.4f + rng_.unit() * 0.5f;
    } else if (e.kind == 1) {
      e.maxHp = e.hp = 44 + (wave - 1) * 5;
      e.speed = 2.5f;
      e.damage = 10;
      e.radius = 0.40f;
      e.attackCd = 1.0f + rng_.unit() * 0.6f;
    } else {
      e.maxHp = e.hp = 185 + (wave - 1) * 22;
      e.speed = 1.75f;
      e.damage = 26;
      e.radius = 0.60f;
      e.attackCd = 0.8f;
    }
    e.pos = e.prevPos = {x, 0.f, z};
    e.yaw = e.prevYaw = std::atan2(playerX - x, playerZ - z);
    e.alive = true;
    e.spawnT = 0.65f;
    enemies.push_back(e);
    particles.burst({x, 1.0f, z}, 10, 2.2f, 0.5f, 0xFFFF7A3Cu);
  }

  void updateWaves(pyx::Pyxora& g, float dt) {
    if (waveCleared) {
      waveGap -= dt;
      if (waveGap <= 0.f) {
        ++wave;
        waveCleared = false;
        spawnRemaining = waveCount(wave);
        spawnTimer = 0.6f;
        banner = "VAGUE " + std::to_string(wave);
        bannerT = 2.0f;
        toast = "NOUVEAU CONVOI D'ENNEMIS";
        toastT = 2.0f;
        audio.play(AudioCue::Transition, 0.7f);
        g.play(waveSnd_, 0.5f, 0);
      }
      return;
    }
    if (spawnRemaining > 0) {
      spawnTimer -= dt;
      if (spawnTimer <= 0.f && aliveCount() < 13) {
        spawnEnemy();
        --spawnRemaining;
        spawnTimer = std::max(0.26f, 0.62f - float(wave) * 0.02f);
      }
    } else if (aliveCount() == 0) {
      waveCleared = true;
      waveGap = 2.3f;
      int bonus = 200 + wave * 100;
      score += bonus * combo;
      if (score > best) best = score;
      hp = std::min(maxHp, hp + 12);
      ammo = magSize;
      reloadT = 0.f;
      banner = "VAGUE " + std::to_string(wave) + " TERMINEE";
      bannerT = 2.2f;
      toast = "BONUS +" + std::to_string(bonus * combo);
      toastT = 2.2f;
      audio.play(AudioCue::Confirm, 0.7f);
      g.play(waveSnd_, 0.5f, 0);
    }
  }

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
    float px = prevPlayerX + (playerX - prevPlayerX) * alpha;
    float pz = prevPlayerZ + (playerZ - prevPlayerZ) * alpha;
    Vec3 pos{px, 15.5f, pz + 8.5f};
    Vec3 target{px, 0.9f, pz};
    if (shakeT > 0.f) {
      float sh = shakeT * 0.28f;
      pos.x += std::sin(t * 91.f) * sh;
      pos.z += std::cos(t * 73.f) * sh;
      target.x += std::sin(t * 67.f) * sh * 0.4f;
    }
    cam.position = pos;
    cam.target = target;
    cam.fovY = 0.88f;
  }

  void computeTitleCamera(float tr) {
    float a = tr * 0.07f + 0.6f;
    float rad = 15.2f + 0.7f * std::sin(tr * 0.11f);
    float h = 8.6f + 0.5f * std::cos(tr * 0.13f);
    cam.position = {std::cos(a) * rad, h, std::sin(a) * rad * 0.72f};
    cam.target = {0.f, 1.0f, 0.f};
    cam.fovY = 0.92f;
  }

  void buildSceneItems(const pyx::Settings& st, float alpha, int rw, int rh) {
    (void)rw;
    (void)rh;
    const float tr = prevT + (t - prevT) * alpha;
    sceneItems_.clear();

    ren.linearPipeline = true;
    ren.exposure = st.quality == 0 ? 1.06f : (st.quality == 1 ? 1.16f : 1.24f);
    ren.fogDensity = 0.016f;
    ren.fogStart = 11.f;
    ren.fogColor = 0xFF0A1014u;
    ren.bloom = st.effects;
    ren.bloomStrength = st.quality == 2 ? 0.52f : 0.42f;
    ren.fxaa = st.quality >= 1;
    ren.contrast = 1.10f;
    ren.saturation = 1.05f;
    ren.vignette = 0.34f;
    ren.grain = st.effects ? 0.032f : 0.f;
    ren.gradeSeed = uint32_t(tr * 24.f);

    light.direction = normalize({-0.36f, -1.f, 0.28f});
    light.color = {0.50f, 0.64f, 0.86f};
    light.intensity = 0.90f;
    light.ambient = 0.20f;
    light.shadows = st.shadows;

    Vec3 pp = lerp3({prevPlayerX, 0.f, prevPlayerZ}, {playerX, 0.f, playerZ}, alpha);
    float yawP = lerpAngle(prevPlayerYaw, playerYaw, alpha);

    ren.pointLights.clear();
    for (int i = 0; i < 4; ++i) {
      float flick = 1.f + 0.045f * std::sin(tr * 7.f + float(i) * 1.7f);
      ren.pointLights.push_back({lampPos[size_t(i)], {1.f, 0.62f, 0.32f}, 2.2f * flick,
                                 11.5f});
    }
    ren.pointLights.push_back({{pp.x, 2.4f, pp.z}, {0.72f, 0.82f, 0.95f}, 0.55f, 5.5f});
    float mdx = std::sin(yawP), mdz = std::cos(yawP);
    if (muzzleT > 0.f) {
      float mk = std::clamp(muzzleT / 0.06f, 0.f, 1.f);
      ren.pointLights.push_back(
          {{pp.x + mdx * 1.15f, 1.35f, pp.z + mdz * 1.15f}, {1.f, 0.78f, 0.45f}, 5.0f * mk, 8.f});
    }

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

    // Sol de l'arene.
    {
      DrawItem ground;
      ground.mesh = &groundMesh_;
      applyTex(ground.material, &floorTex_, &floorNormal_, &floorRough_, 13.f, 10.f);
      ground.material.color = useTex ? 0xFFD6D2CAu : 0xFF4A4A48u;
      ground.material.roughness = 0.86f;
      ground.material.metallic = 0.f;
      ground.material.normalStrength = 1.15f;
      ground.material.specular = 0.18f;
      ground.material.reflectivity = 0.10f;
      ground.castShadow = false;
      sceneItems_.push_back(ground);
    }

    // Murs, conteneurs, caisses, barrieres, piliers, futs.
    for (const Obstacle& o : obstacles) {
      DrawItem it;
      float sx = o.hw * 2.f, sz = o.hd * 2.f;
      if (o.kind == 5) {
        it.mesh = &cube_;
        it.model = Mat4::translation({o.x, o.h * 0.5f, o.z}) * Mat4::scale({sx, o.h, sz});
        applyTex(it.material, &floorTex_, &floorNormal_, &floorRough_, sx * 0.55f, o.h * 0.55f);
        it.material.color = 0xFF98968Eu;
        it.material.roughness = 0.90f;
        it.material.metallic = 0.f;
        it.material.specular = 0.12f;
        it.material.normalStrength = 1.0f;
      } else if (o.kind == 0) {
        it.mesh = &cube_;
        it.model = Mat4::translation({o.x, o.h * 0.5f, o.z}) * Mat4::scale({sx, o.h, sz});
        applyTex(it.material, &metalTex_, &metalNormal_, &metalRough_, 3.f, 1.3f);
        it.material.color = o.color;
        it.material.roughness = 0.52f;
        it.material.metallic = 0.55f;
        it.material.reflectivity = 0.25f;
        it.material.specular = 0.55f;
        it.material.normalStrength = 1.1f;
      } else if (o.kind == 1) {
        it.mesh = &cube_;
        it.model = Mat4::translation({o.x, o.h * 0.5f, o.z}) * Mat4::scale({sx, o.h, sz});
        applyTex(it.material, &crateTex_, &crateNormal_, &crateRough_, 1.6f, 1.6f);
        it.material.color = 0xFFE8E0D0u;
        it.material.roughness = 0.80f;
        it.material.metallic = 0.05f;
        it.material.specular = 0.20f;
        it.material.normalStrength = 1.0f;
      } else if (o.kind == 2) {
        it.mesh = &cube_;
        it.model = Mat4::translation({o.x, o.h * 0.5f, o.z}) * Mat4::scale({sx, o.h, sz});
        applyTex(it.material, &barrierTex_, &barrierNormal_, &barrierRough_, 2.f, 1.f);
        it.material.color = 0xFFFFFFFFu;
        it.material.roughness = 0.62f;
        it.material.metallic = 0.15f;
        it.material.specular = 0.35f;
        it.material.normalStrength = 0.6f;
      } else if (o.kind == 3) {
        it.mesh = &pillarMesh_;
        it.model = Mat4::translation({o.x, 0.f, o.z});
        applyTex(it.material, &floorTex_, &floorNormal_, &floorRough_, 1.f, 2.f);
        it.material.color = 0xFFA8A6A0u;
        it.material.roughness = 0.90f;
        it.material.metallic = 0.f;
        it.material.specular = 0.12f;
        it.material.normalStrength = 0.9f;
      } else {
        it.mesh = &barrelMesh_;
        it.model = Mat4::translation({o.x, 0.f, o.z});
        applyTex(it.material, &metalTex_, &metalNormal_, &metalRough_, 1.f, 1.f);
        it.material.color = o.color;
        it.material.roughness = 0.48f;
        it.material.metallic = 0.55f;
        it.material.reflectivity = 0.22f;
        it.material.specular = 0.50f;
        it.material.normalStrength = 0.8f;
      }
      it.castShadow = o.kind != 5 || o.h < 3.f;
      sceneItems_.push_back(it);
    }

    // Lampes fixees au sommet des piliers.
    for (int i = 0; i < 4; ++i) {
      DrawItem glow;
      glow.mesh = &lampGlowMesh_;
      glow.model = Mat4::translation({lampPos[size_t(i)].x, lampPos[size_t(i)].y + 0.16f,
                                      lampPos[size_t(i)].z}) *
                   Mat4::rotationY(i == 0 ? 0.785f : (i == 1 ? -0.785f : (i == 2 ? 2.356f : -2.356f))) *
                   Mat4::scale({1.5f, 1.2f, 1.5f});
      glow.material.color = 0xFFFFB25Au;
      glow.material.roughness = 0.35f;
      glow.material.emissive = 2.2f + 0.18f * std::sin(tr * 7.f + float(i) * 1.7f);
      glow.castShadow = false;
      sceneItems_.push_back(glow);
    }

    // Bonus au sol.
    for (size_t i = 0; i < pickups.size(); ++i) {
      const Pickup& p = pickups[size_t(i)];
      float bob = 0.14f + 0.10f * std::sin(tr * 3.f + float(i) * 1.4f);
      DrawItem it;
      it.mesh = p.type == 0 ? &healthMesh_ : &ammoMesh_;
      it.model = Mat4::translation({p.x, bob, p.z}) * Mat4::rotationY(tr * 2.2f + float(i));
      it.material.color = p.type == 0 ? 0xFF8AE0B0u : 0xFFFFB45Au;
      it.material.roughness = 0.35f;
      it.material.metallic = 0.10f;
      it.material.emissive = 0.95f + 0.2f * std::sin(tr * 4.f + float(i));
      it.castShadow = false;
      sceneItems_.push_back(it);
    }

    // Operateur.
    auto pushPart = [&](const Mesh* mesh, const Mat4& model, uint32_t color, float rough,
                        float metal = 0.f, float emis = 0.f, bool shadow = true) {
      DrawItem it;
      it.mesh = mesh;
      it.model = model;
      it.material.color = color;
      it.material.roughness = rough;
      it.material.metallic = metal;
      it.material.emissive = emis;
      it.material.specular = 0.30f;
      it.castShadow = shadow;
      sceneItems_.push_back(it);
    };
    {
      float bob = std::sin(walkPhase * 2.f) * 0.03f * moveAmt;
      Mat4 base = Mat4::translation({pp.x, 0.86f + bob, pp.z}) * Mat4::rotationY(yawP);
      float swing = std::sin(walkPhase) * 0.62f * moveAmt;
      if (dashT > 0.f) swing = 0.55f;
      uint32_t uniform = 0xFF3A4340u;
      if (hurtFlash > 0.f) uniform = mixColor(uniform, 0xFFC86858u, hurtFlash * 1.5f);
      pushPart(&playerLeg_, base * Mat4::translation({0.14f, 0, 0}) * Mat4::rotationX(swing),
               0xFF2E3438u, 0.85f);
      pushPart(&playerLeg_, base * Mat4::translation({-0.14f, 0, 0}) * Mat4::rotationX(-swing),
               0xFF2E3438u, 0.85f);
      pushPart(&playerBody_, base, uniform, 0.84f);
      pushPart(&playerGear_, base, 0xFF252B2Eu, 0.70f, 0.15f);
      pushPart(&playerRifle_, base * Mat4::translation({0, -recoil * 0.06f, -recoil * 0.04f}),
               0xFF23282Bu, 0.35f, 0.65f);
      pushPart(&playerVisor_, base, 0xFFFFB45Au, 0.3f, 0.f, 1.3f, false);
      if (muzzleT > 0.f && (phase == ShooterPhase::Play || phase == ShooterPhase::Pause)) {
        Vec3 mp = transformPoint(base, {0.18f, 0.43f, 1.14f});
        DrawItem fl;
        fl.mesh = &muzzleMesh_;
        fl.model = Mat4::translation(mp) * Mat4::rotationY(yawP) *
                   Mat4::scale({1.2f, 1.2f, 1.6f});
        fl.material.color = 0xFFFFD08Au;
        fl.material.roughness = 0.4f;
        fl.material.emissive = 3.0f;
        fl.castShadow = false;
        sceneItems_.push_back(fl);
      }
      if (phase == ShooterPhase::Play || phase == ShooterPhase::Pause) {
        Vec3 muzzle = transformPoint(base, {0.18f, 0.43f, 1.10f});
        float maxT = rayObstacles(muzzle.x, muzzle.z, mdx, mdz, 26.f);
        Vec3 la{muzzle.x, 1.25f, muzzle.z};
        float len = maxT;
        DrawItem laser;
        laser.mesh = &tracerMesh_;
        laser.model = Mat4::translation(la) * Mat4::rotationY(yawP) *
                      Mat4::scale({0.40f, 0.40f, len});
        laser.material.color = 0xFFFF9A4Au;
        laser.material.roughness = 0.5f;
        laser.material.emissive = 0.55f;
        laser.castShadow = false;
        sceneItems_.push_back(laser);
      }
    }

    // Ennemis.
    for (size_t i = 0; i < enemies.size(); ++i) {
      const Enemy& e = enemies[size_t(i)];
      if (!e.alive && e.deathT <= 0.f) continue;
      Vec3 ep = lerp3(e.prevPos, e.pos, alpha);
      float eyaw = lerpAngle(e.prevYaw, e.yaw, alpha);
      float deathK = e.alive ? 1.f : std::clamp(e.deathT / 0.75f, 0.f, 1.f);
      float sink = 1.f - deathK;
      float sc = e.kind == 2 ? 1.2f : 1.f;
      if (e.alive && e.spawnT > 0.f)
        sc *= 0.25f + 0.75f * (1.f - std::clamp(e.spawnT / 0.65f, 0.f, 1.f));
      float bob = e.alive && e.spawnT <= 0.f
                      ? std::sin(tr * 7.f + float(i) * 1.9f) * 0.03f
                      : 0.f;
      Mat4 base = Mat4::translation({ep.x, bob - sink * 0.25f, ep.z}) *
                  Mat4::rotationY(eyaw + sink * 0.8f) *
                  Mat4::scale({sc, sc * std::max(0.12f, deathK), sc});
      uint32_t bodyCol = e.kind == 0 ? 0xFF555B4Au : (e.kind == 1 ? 0xFF49525Au : 0xFF4E4540u);
      if (e.hitFlash > 0.f)
        bodyCol = mixColor(bodyCol, 0xFFFFE0B8u, std::clamp(e.hitFlash / 0.14f, 0.f, 1.f) * 0.85f);
      if (!e.alive) bodyCol = mixColor(bodyCol, 0xFF1A1C1Eu, sink);
      const Mesh* em = e.kind == 0 ? &gruntMesh_ : (e.kind == 1 ? &gunnerMesh_ : &bruteMesh_);
      pushPart(em, base, bodyCol, 0.78f, 0.15f);
      if (e.alive) {
        Vec3 vc = e.kind == 0 ? Vec3{0.f, 1.54f, 0.18f}
                              : (e.kind == 1 ? Vec3{0.f, 1.50f, 0.18f}
                                             : Vec3{0.f, 1.72f, 0.22f});
        Vec3 vs = e.kind == 2 ? Vec3{0.24f, 0.06f, 0.06f} : Vec3{0.17f, 0.045f, 0.05f};
        uint32_t vcol = e.kind == 0 ? 0xFFFF5A3Au : (e.kind == 1 ? 0xFFFFB04Au : 0xFFFF7A3Au);
        pushPart(&visorMesh_, base * Mat4::translation(vc) * Mat4::scale(vs), vcol, 0.3f, 0.f,
                 2.2f, false);
      }
    }

    // Balles ennemies.
    for (const Bullet& b : bullets) {
      DrawItem it;
      it.mesh = &sphere_;
      it.model = Mat4::translation({b.pos.x, 1.2f, b.pos.z}) * Mat4::scale({0.10f, 0.10f, 0.10f});
      it.material.color = 0xFFFF7A3Cu;
      it.material.roughness = 0.4f;
      it.material.emissive = 3.0f;
      it.castShadow = false;
      sceneItems_.push_back(it);
    }

    // Traceurs de tir.
    for (const Tracer& trc : tracers) {
      float dx = trc.b.x - trc.a.x, dz = trc.b.z - trc.a.z;
      float len = std::sqrt(dx * dx + dz * dz);
      if (len < 0.05f) continue;
      DrawItem it;
      it.mesh = &tracerMesh_;
      it.model = Mat4::translation(trc.a) * Mat4::rotationY(std::atan2(dx, dz)) *
                 Mat4::scale({1.1f, 1.1f, len});
      it.material.color = 0xFFFFD8A0u;
      it.material.roughness = 0.5f;
      it.material.emissive = 3.2f;
      it.castShadow = false;
      it.receiveShadow = false;
      sceneItems_.push_back(it);
    }
  }

  void render(pyx::Pyxora& g, const pyx::Settings& st, float alpha) {
    if (!inited) init();
    loadBest(g);
    updateDynamicRes(st, g.frameMs());
    const int rw = activeRes == 0 ? 640 : (activeRes == 1 ? 960 : 1280);
    const int rh = activeRes == 0 ? 360 : (activeRes == 1 ? 540 : 720);
    alpha = std::clamp(alpha, 0.f, 1.f);
    const float tr = prevT + (t - prevT) * alpha;
    if (phase == ShooterPhase::Title || phase == ShooterPhase::Help ||
        phase == ShooterPhase::Fiche)
      computeTitleCamera(tr);
    else
      setupCamera(alpha);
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
  static std::vector<std::string> wrapText(const pyx::Pyxora& g, const std::string& s,
                                           float maxW, int scale) {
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
                   pyx::Color c, int scale = 2, int maxLines = 5, float lineH = 19.f) {
    std::vector<std::string> lines = wrapText(g, s, maxW, scale);
    for (int i = 0; i < int(lines.size()) && i < maxLines; ++i)
      g.text(x, y + float(i) * lineH, lines[size_t(i)], c, scale);
  }
  static void drawPanel(pyx::Canvas& cv, float x, float y, float w, float h, pyx::Color fill) {
    cv.roundRectAA(x, y, w, h, 6.f, fill);
    cv.roundRectStrokeAA(x, y, w, h, 6.f, 1.2f, secteur_ui::line);
  }
  void drawButton(pyx::Pyxora& g, const Btn& b, bool hovered) {
    pyx::Canvas& cv = *g.canvas();
    pyx::Color fill, border, txt;
    if (b.primary) {
      fill = hovered ? pyx::rgb(240, 188, 104, 255) : secteur_ui::accent;
      border = hovered ? pyx::rgb(252, 216, 148, 255) : pyx::rgb(240, 188, 104, 255);
      txt = secteur_ui::ink;
    } else {
      fill = hovered ? secteur_ui::surface2 : secteur_ui::surface;
      border = hovered ? secteur_ui::accent : secteur_ui::line;
      txt = hovered ? secteur_ui::text : pyx::rgb(212, 216, 214, 255);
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
    cv.circleAA(cx, cy, 25.f, pyx::rgb(34, 30, 24, 255));
    cv.circleAA(cx, cy, 23.f, pyx::rgb(11, 14, 16, 255));
    cv.circleAA(cx, cy, 15.f, pyx::rgb(226, 170, 86, 255));
    cv.circleAA(cx, cy, 11.f, pyx::rgb(11, 14, 16, 255));
    cv.circleAA(cx, cy, 4.f, pyx::rgb(255, 222, 152, 255));
    cv.rect(int(cx - 1.f), int(cy - 34.f), 2, 14, pyx::rgb(226, 170, 86, 255));
    cv.rect(int(cx - 1.f), int(cy + 20.f), 2, 14, pyx::rgb(226, 170, 86, 255));
    cv.rect(int(cx - 34.f), int(cy - 1.f), 14, 2, pyx::rgb(226, 170, 86, 255));
    cv.rect(int(cx + 20.f), int(cy - 1.f), 14, 2, pyx::rgb(226, 170, 86, 255));
  }

  bool aimOverEnemy() const {
    for (const Enemy& e : enemies) {
      if (!e.alive) continue;
      float dx = e.pos.x - aimX, dz = e.pos.z - aimZ;
      if (dx * dx + dz * dz < 0.8f * 0.8f) return true;
    }
    return false;
  }

  void drawCrosshair(pyx::Pyxora& g) {
    pyx::Canvas& cv = *g.canvas();
    const int W = cv.w(), H = cv.h();
    Vec4 c = transform(cam.viewProj, {aimX, 1.2f, aimZ});
    if (c.w <= 0.05f) return;
    float sx = (c.x / c.w * 0.5f + 0.5f) * float(W);
    float sy = (0.5f - c.y / c.w * 0.5f) * float(H);
    bool clamped = false;
    if (sx < 18.f) { sx = 18.f; clamped = true; }
    if (sx > float(W) - 18.f) { sx = float(W) - 18.f; clamped = true; }
    if (sy < 18.f) { sy = 18.f; clamped = true; }
    if (sy > float(H) - 18.f) { sy = float(H) - 18.f; clamped = true; }
    pyx::Color col = aimOverEnemy() ? secteur_ui::danger : secteur_ui::accent;
    if (clamped) {
      cv.circleAA(sx, sy, 7.f, col);
      cv.circleAA(sx, sy, 4.5f, pyx::rgb(10, 12, 15, 220));
    } else {
      float gap = 5.f + recoil * 5.f, len = 8.f;
      cv.rect(int(sx - gap - len), int(sy - 1.f), int(len), 2, col);
      cv.rect(int(sx + gap), int(sy - 1.f), int(len), 2, col);
      cv.rect(int(sx - 1.f), int(sy - gap - len), 2, int(len), col);
      cv.rect(int(sx - 1.f), int(sy + gap), 2, int(len), col);
      cv.rect(int(sx - 1.f), int(sy - 1.f), 2, 2, col);
    }
    if (hitMarkerT > 0.f) {
      float k = hitMarkerKillT > 0.f ? 1.5f : 1.f;
      pyx::Color hc = hitMarkerKillT > 0.f ? pyx::rgb(255, 232, 190, 255) : pyx::rgb(244, 246, 240, 255);
      float r1 = 6.f * k, r2 = 13.f * k;
      for (int s = -1; s <= 1; s += 2) {
        cv.line(int(sx + s * r1), int(sy + r1), int(sx + s * r2), int(sy + r2), hc);
        cv.line(int(sx + s * r1), int(sy - r1), int(sx + s * r2), int(sy - r2), hc);
      }
    }
  }

  void drawRadar(pyx::Pyxora& g) {
    pyx::Canvas& cv = *g.canvas();
    RectF r = hudRadarRect();
    drawPanel(cv, r.x, r.y, r.w, r.h, pyx::rgb(11, 14, 17, 214));
    float ix = r.x + 8.f, iy = r.y + 8.f, iw = r.w - 16.f, ih = r.h - 16.f;
    cv.rect(int(ix), int(iy), int(iw), int(ih), pyx::rgb(17, 21, 24, 235));
    cv.rect(int(ix + iw * 0.5f), int(iy), 1, int(ih), pyx::rgb(38, 44, 48, 255));
    cv.rect(int(ix), int(iy + ih * 0.5f), int(iw), 1, pyx::rgb(38, 44, 48, 255));
    auto mx = [&](float wx) { return ix + (wx + 12.5f) / 25.f * iw; };
    auto mz = [&](float wz) { return iy + (wz + 9.5f) / 19.f * ih; };
    for (const Obstacle& o : obstacles) {
      if (o.kind == 5) continue;
      float x0 = mx(o.x - o.hw), x1 = mx(o.x + o.hw);
      float z0 = mz(o.z - o.hd), z1 = mz(o.z + o.hd);
      cv.rect(int(x0), int(z0), std::max(1, int(x1 - x0)), std::max(1, int(z1 - z0)),
              pyx::rgb(58, 62, 64, 255));
    }
    for (const Pickup& p : pickups)
      cv.circleAA(mx(p.x), mz(p.z), 2.5f,
                  p.type == 0 ? pyx::rgb(122, 214, 160, 255) : pyx::rgb(255, 180, 90, 255));
    for (const Enemy& e : enemies) {
      if (!e.alive) continue;
      float ex = mx(e.pos.x), ez = mz(e.pos.z);
      float rad = e.kind == 2 ? 3.6f : 2.4f;
      cv.circleAA(ex, ez, rad + 1.5f, pyx::rgb(20, 12, 10, 220));
      cv.circleAA(ex, ez, rad, e.kind == 1 ? pyx::rgb(255, 176, 74, 255) : secteur_ui::danger);
    }
    float px = mx(playerX), pz = mz(playerZ);
    float ax = std::sin(playerYaw), az = std::cos(playerYaw);
    cv.line(int(px), int(pz), int(px + ax * 8.f), int(pz + az * 8.f), secteur_ui::accent);
    cv.circleAA(px, pz, 3.2f, pyx::rgb(244, 246, 240, 255));
    g.text(r.x + 8.f, r.y + r.h + 6.f,
           "RECORD " + std::to_string(best), secteur_ui::dim, 2);
  }

  void drawHud(pyx::Pyxora& g, const pyx::Settings& st) {
    pyx::Canvas& cv = *g.canvas();
    const int W = cv.w(), H = cv.h();
    const pyx::Color panel = pyx::rgb(11, 14, 17, 214);
    const pyx::Color edge = pyx::rgb(52, 58, 62, 255);
    float mx = g.mouseX(), my = g.mouseY();
    char buf[160];

    // Menu.
    RectF mr = hudMenuRect();
    bool mh = mr.has(mx, my);
    cv.roundRectAA(mr.x, mr.y, mr.w, mr.h, 4.f, mh ? secteur_ui::surface2 : panel);
    cv.roundRectStrokeAA(mr.x, mr.y, mr.w, mr.h, 4.f, 1.2f, mh ? secteur_ui::accent : edge);
    g.text(mr.x + (mr.w - g.textWidth("MENU", 2)) * 0.5f, mr.y + 9.f, "MENU",
           mh ? secteur_ui::accent : secteur_ui::text, 2);

    // Sante et esquive.
    RectF hr = hudHealthRect();
    drawPanel(cv, hr.x, hr.y, hr.w, hr.h, panel);
    g.text(hr.x + 10.f, hr.y + 8.f, "VIE", secteur_ui::dim, 2);
    float barX = hr.x + 54.f, barW = 132.f;
    cv.roundRectAA(barX, hr.y + 10.f, barW, 11.f, 3.f, pyx::rgb(44, 30, 30, 255));
    float hk = std::clamp(float(hp) / float(maxHp), 0.f, 1.f);
    if (hk > 0.f) {
      pyx::Color hc = hk > 0.5f ? pyx::rgb(118, 190, 142, 255)
                                : (hk > 0.25f ? secteur_ui::accent : secteur_ui::danger);
      cv.roundRectAA(barX, hr.y + 10.f, std::max(5.f, barW * hk), 11.f, 3.f, hc);
    }
    std::snprintf(buf, sizeof buf, "%d", hp);
    g.text(hr.x + hr.w - g.textWidth(buf, 2) - 10.f, hr.y + 8.f, buf, secteur_ui::text, 2);
    g.text(hr.x + 10.f, hr.y + 30.f, "ESQ.", secteur_ui::dim, 2);
    float dashW = 132.f;
    cv.roundRectAA(barX, hr.y + 32.f, dashW, 7.f, 3.f, pyx::rgb(32, 38, 40, 255));
    float dk = 1.f - std::clamp(dashCd / 0.95f, 0.f, 1.f);
    if (dk > 0.f)
      cv.roundRectAA(barX, hr.y + 32.f, std::max(4.f, dashW * dk), 7.f, 3.f,
                     dk >= 1.f ? secteur_ui::ok : secteur_ui::accent);
    std::snprintf(buf, sizeof buf, "X%d", combo);
    g.text(hr.x + 200.f, hr.y + 27.f, buf, combo > 1 ? secteur_ui::accent : secteur_ui::dim, 2);

    // Vague et score.
    RectF wr = hudWaveRect();
    drawPanel(cv, wr.x, wr.y, wr.w, wr.h, panel);
    cv.rect(int(wr.x + 12.f), int(wr.y + 12.f), 3, 22, secteur_ui::accent);
    std::snprintf(buf, sizeof buf, "VAGUE %d", wave);
    g.text(wr.x + 22.f, wr.y + 8.f, buf, secteur_ui::accent, 2);
    std::snprintf(buf, sizeof buf, "SCORE %06d", score);
    g.text(wr.x + wr.w - g.textWidth(buf, 2) - 12.f, wr.y + 8.f, buf, secteur_ui::text, 2);
    std::snprintf(buf, sizeof buf, "ENNEMIS %d", enemiesLeft());
    g.text(wr.x + 22.f, wr.y + 27.f, buf, secteur_ui::dim, 2);
    std::snprintf(buf, sizeof buf, "REC %06d", best);
    g.text(wr.x + wr.w - g.textWidth(buf, 2) - 12.f, wr.y + 27.f, buf, secteur_ui::dim, 2);

    // Munitions.
    RectF ar = hudAmmoRect();
    drawPanel(cv, ar.x, ar.y, ar.w, ar.h, panel);
    g.text(ar.x + 12.f, ar.y + 8.f, "CHARGEUR", secteur_ui::dim, 2);
    if (reloadT > 0.f) {
      float rk = 1.f - std::clamp(reloadT / reloadTotal, 0.f, 1.f);
      cv.roundRectAA(ar.x + 12.f, ar.y + 28.f, ar.w - 24.f, 10.f, 3.f, pyx::rgb(44, 36, 24, 255));
      cv.roundRectAA(ar.x + 12.f, ar.y + 28.f, std::max(5.f, (ar.w - 24.f) * rk), 10.f, 3.f,
                     secteur_ui::accent);
    } else {
      std::snprintf(buf, sizeof buf, "%02d / %02d", ammo, magSize);
      pyx::Color ac = ammo <= 6 ? secteur_ui::danger : secteur_ui::text;
      g.text(ar.x + 12.f, ar.y + 24.f, buf, ac, 3);
    }

    drawRadar(g);
    drawCrosshair(g);

    // Flash de degats et sante basse.
    int redA = int(std::clamp(hurtFlash / 0.38f, 0.f, 1.f) * 120.f);
    if (hp < 30 && phase == ShooterPhase::Play)
      redA += int((0.5f + 0.5f * std::sin(t * 6.f)) * 46.f);
    if (redA > 0) {
      pyx::Color rc = pyx::rgb(170, 34, 28, std::min(180, redA));
      cv.rect(0, 0, W, 12, rc);
      cv.rect(0, H - 12, W, 12, rc);
      cv.rect(0, 0, 12, H, rc);
      cv.rect(W - 12, 0, 12, H, rc);
    }

    if (bannerT > 0.f && !banner.empty()) {
      float tw = g.textWidth(banner, 3);
      float bx = float(W) * 0.5f - tw * 0.5f - 26.f;
      cv.roundRectAA(bx, 104.f, tw + 52.f, 44.f, 4.f, pyx::rgb(9, 12, 14, 214));
      cv.roundRectStrokeAA(bx, 104.f, tw + 52.f, 44.f, 4.f, 1.2f, pyx::rgb(96, 74, 44, 235));
      g.text(bx + 26.f, 116.f, banner, secteur_ui::accent, 3);
    }
    if (toastT > 0.f && !toast.empty()) {
      float tw = g.textWidth(toast, 2);
      float tx = float(W) * 0.5f - tw * 0.5f;
      cv.roundRectAA(tx - 20.f, 414.f, tw + 40.f, 32.f, 4.f, pyx::rgb(9, 12, 14, 208));
      cv.roundRectStrokeAA(tx - 20.f, 414.f, tw + 40.f, 32.f, 4.f, 1.1f,
                           pyx::rgb(86, 70, 44, 230));
      g.text(tx, 422.f, toast, secteur_ui::text, 2);
    }
    if (st.debugInfo) {
      const char* b = lastBackend >= 10 ? "VULKAN"
                      : (lastBackend >= 3 ? "GLES3"
                                          : (lastBackend == 2 ? "GLES2" : "CPU"));
      std::snprintf(buf, sizeof buf, "%s  %d TRI  %d APPELS  %.0f FPS", b,
                    ren.trianglesDrawn, ren.drawCalls, double(g.fps()));
      g.text(12.f, 64.f, buf, secteur_ui::dim, 2);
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
    g.text(58.f, 126.f, secteur::kTitre, secteur_ui::text, 6);
    cv.rect(60, 178, 104, 3, secteur_ui::accent);
    g.text(60.f, 190.f, secteur::kSousTitre, secteur_ui::dim, 2);

    if (W > 720) {
      float bx = float(W) - 296.f, by = 40.f;
      cv.roundRectAA(bx, by, 240.f, 60.f, 4.f, pyx::rgb(12, 15, 18, 190));
      cv.roundRectStrokeAA(bx, by, 240.f, 60.f, 4.f, 1.1f, pyx::rgb(56, 62, 66, 210));
      cv.circleAA(bx + 26.f, by + 22.f, 4.f, pyx::rgb(226, 170, 86, 235));
      g.text(bx + 42.f, by + 13.f, "ARENE 13", secteur_ui::text, 2);
      char buf[64];
      std::snprintf(buf, sizeof buf, "RECORD %06d", best);
      g.text(bx + 42.f, by + 34.f, buf, secteur_ui::dim, 2);
    }

    int n = 0;
    const Btn* b = titleButtons(n);
    for (int i = 0; i < n; ++i) drawButton(g, b[i], b[i].r.has(g.mouseX(), g.mouseY()));
    g.text(60.f, 502.f, std::string("AUTEUR : ") + secteur::kAuteur, secteur_ui::accent, 2);
    const char* ver = "GPX3D  V1.0";
    float vw = g.textWidth(ver, 2);
    g.text(float(W) - vw - 34.f, 502.f, ver, secteur_ui::dim, 2);
  }

  void drawHelp(pyx::Pyxora& g) {
    pyx::Canvas& cv = *g.canvas();
    const int W = cv.w(), H = cv.h();
    cv.rect(0, 0, W, H, pyx::rgb(5, 7, 9, 196));
    float px = 170.f, py = 40.f, pw = 620.f, ph = 456.f;
    drawPanel(cv, px, py, pw, ph, pyx::rgb(16, 19, 22, 246));
    cv.rect(int(px + 28.f), int(py), 120, 3, secteur_ui::accent);
    g.text(px + 28.f, py + 20.f, "COMMANDES", secteur_ui::text, 4);
    static const char* keys[6] = {"ZQSD / FLECHES / JOYSTICK", "SOURIS / AUTO-VERROUILLAGE",
                                  "CLIC / ESPACE / A", "MAJ / X / B", "R / E / Z",
                                  "P / ECHAP / MENU"};
    static const char* acts[6] = {"SE DEPLACER", "VISER", "TIRER", "ESQUIVER", "RECHARGER",
                                  "PAUSE"};
    for (int i = 0; i < 6; ++i) {
      float y = py + 68.f + float(i) * 23.f;
      g.text(px + 28.f, y, keys[i], secteur_ui::accent, 2);
      g.text(px + 344.f, y, acts[i], secteur_ui::text, 2);
    }
    g.text(px + 28.f, py + 218.f, "OBJECTIFS", secteur_ui::text, 3);
    cv.rect(int(px + 28.f), int(py + 244.f), 44, 2, secteur_ui::accent);
    static const char* objs[4] = {
        "Tenez l'arene face aux vagues successives.",
        "Ramassez soin et munitions laches par les ennemis.",
        "Esquivez pour traverser les tirs et gagner du temps.",
        "Le combo augmente le score tant que vous enchainez."};
    for (int i = 0; i < 4; ++i)
      g.text(px + 28.f, py + 258.f + float(i) * 21.f, objs[i], secteur_ui::dim, 2);
    drawWrapped(g, px + 28.f, py + 348.f,
                "Sur mobile, le joystick gauche deplace l'operateur et le verrouillage vise "
                "l'ennemi le plus proche. A tire, B esquive, Z recharge.",
                pw - 56.f, secteur_ui::dim, 2, 2, 20.f);
    int n = 0;
    const Btn* b = helpButtons(n);
    for (int i = 0; i < n; ++i) drawButton(g, b[i], b[i].r.has(g.mouseX(), g.mouseY()));
  }

  void drawFiche(pyx::Pyxora& g) {
    pyx::Canvas& cv = *g.canvas();
    const int W = cv.w(), H = cv.h();
    cv.rect(0, 0, W, H, pyx::rgb(5, 7, 9, 200));
    float px = 150.f, py = 38.f, pw = 660.f, ph = 462.f;
    drawPanel(cv, px, py, pw, ph, pyx::rgb(16, 19, 22, 246));
    cv.rect(int(px + 28.f), int(py), 130, 3, secteur_ui::accent);
    g.text(px + 28.f, py + 18.f, "FICHE DU JEU", secteur_ui::text, 4);
    g.text(px + pw - g.textWidth("GPX3D  V1.0", 2) - 28.f, py + 30.f, "GPX3D  V1.0",
           secteur_ui::dim, 2);
    cv.rect(int(px + 28.f), int(py + 58.f), int(pw - 56.f), 1, secteur_ui::line);
    g.text(px + 28.f, py + 72.f, secteur::kTitre, secteur_ui::accent, 3);
    g.text(px + 28.f, py + 104.f, secteur::kSousTitre, secteur_ui::dim, 2);
    g.text(px + 28.f, py + 138.f, "AUTEUR", secteur_ui::dim, 2);
    g.text(px + 150.f, py + 136.f, secteur::kAuteur, secteur_ui::accent, 3);
    g.text(px + 28.f, py + 172.f, "GENRE", secteur_ui::dim, 2);
    g.text(px + 150.f, py + 172.f, "ACTION TOP-DOWN 3D", secteur_ui::text, 2);
    g.text(px + 28.f, py + 196.f, "MOTEUR", secteur_ui::dim, 2);
    g.text(px + 150.f, py + 196.f, "GPX3D NATIF  VULKAN / GLES / LOGICIEL", secteur_ui::text, 2);
    g.text(px + 28.f, py + 220.f, "RENDU", secteur_ui::dim, 2);
    g.text(px + 150.f, py + 220.f, "PBR, OMBRES, BLOOM, FXAA, ETALONNAGE", secteur_ui::text, 2);
    g.text(px + 28.f, py + 254.f, "DESCRIPTION", secteur_ui::text, 3);
    cv.rect(int(px + 28.f), int(py + 280.f), 44, 2, secteur_ui::accent);
    drawWrapped(g, px + 28.f, py + 294.f,
                "Tenez l'arene industrielle face a des vagues ennemies successives. Trois "
                "profils adverses, esquive, rechargement, bonus de soin et de munitions, "
                "combo et record sauvegarde. Le rendu s'adapte au telephone.",
                pw - 56.f, secteur_ui::text, 2, 4, 20.f);
    char buf[96];
    std::snprintf(buf, sizeof buf, "RECORD ACTUEL : %06d", best);
    g.text(px + 28.f, py + 392.f, buf, secteur_ui::ok, 2);
    int n = 0;
    const Btn* b = ficheButtons(n);
    for (int i = 0; i < n; ++i) drawButton(g, b[i], b[i].r.has(g.mouseX(), g.mouseY()));
  }

  void drawPause(pyx::Pyxora& g) {
    pyx::Canvas& cv = *g.canvas();
    const int W = cv.w(), H = cv.h();
    cv.rect(0, 0, W, H, pyx::rgb(5, 7, 9, 176));
    float px = 290.f, py = 110.f, pw = 380.f, ph = 250.f;
    drawPanel(cv, px, py, pw, ph, pyx::rgb(16, 19, 22, 246));
    cv.rect(int(px + 28.f), int(py), 110, 3, secteur_ui::accent);
    g.text(px + 28.f, py + 18.f, "PAUSE", secteur_ui::text, 4);
    char buf[64];
    std::snprintf(buf, sizeof buf, "VAGUE %d  SCORE %06d", wave, score);
    g.text(px + pw - g.textWidth(buf, 2) - 24.f, py + 32.f, buf, secteur_ui::dim, 2);
    int n = 0;
    const Btn* b = pauseButtons(n);
    for (int i = 0; i < n; ++i) drawButton(g, b[i], b[i].r.has(g.mouseX(), g.mouseY()));
  }

  void drawDead(pyx::Pyxora& g) {
    pyx::Canvas& cv = *g.canvas();
    const int W = cv.w(), H = cv.h();
    cv.rect(0, 0, W, H, pyx::rgb(8, 6, 6, 190));
    float px = 240.f, py = 140.f, pw = 480.f, ph = 250.f;
    drawPanel(cv, px, py, pw, ph, pyx::rgb(17, 17, 18, 246));
    cv.rect(int(px + 28.f), int(py), 120, 3, secteur_ui::danger);
    g.textCentered(float(W) * 0.5f, py + 20.f, "OPERATEUR A TERRE", secteur_ui::danger, 4);
    char buf[96];
    std::snprintf(buf, sizeof buf, "VAGUE ATTEINTE : %d", wave);
    g.text(px + 46.f, py + 70.f, buf, secteur_ui::text, 2);
    std::snprintf(buf, sizeof buf, "ELIMINATIONS : %d", kills);
    g.text(px + 46.f, py + 94.f, buf, secteur_ui::text, 2);
    std::snprintf(buf, sizeof buf, "SCORE : %06d", score);
    g.text(px + 46.f, py + 118.f, buf, secteur_ui::accent, 2);
    std::snprintf(buf, sizeof buf, "RECORD : %06d", best);
    g.text(px + 46.f, py + 142.f, buf, secteur_ui::dim, 2);
    int n = 0;
    const Btn* b = deadButtons(n);
    for (int i = 0; i < n; ++i) drawButton(g, b[i], b[i].r.has(g.mouseX(), g.mouseY()));
  }

  void drawUI(pyx::Pyxora& g, const pyx::Settings& st) {
    switch (phase) {
      case ShooterPhase::Title:
        drawTitle(g);
        break;
      case ShooterPhase::Help:
        drawHelp(g);
        break;
      case ShooterPhase::Fiche:
        drawFiche(g);
        break;
      case ShooterPhase::Play:
        drawHud(g, st);
        break;
      case ShooterPhase::Pause:
        drawHud(g, st);
        drawPause(g);
        break;
      case ShooterPhase::Dead:
        drawDead(g);
        break;
    }
  }
};
}  // namespace gpx3d
