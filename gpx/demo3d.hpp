// Copyright (c) 2026 VIRTIX STUDIO. Tous droits reserves.
// Scene 3D native GPX : sol texture, ombres, LOD, maillage skinne et particules.
#pragma once

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <vector>

#include "gpx/audio.hpp"
#include "gpx/physics.hpp"
#include "gpx/gpu3d.hpp"
#include "gpx/render3d.hpp"
#include "gpx/vulkan3d.hpp"
#include "gpx/zones.hpp"
#include "pyxora.hpp"
#include "pyxora_settings.hpp"

namespace gpx3d {

struct Native3DDemo {
  Renderer ren{480, 270};
#ifdef __ANDROID__
  GpuRenderer gpu;
#endif
  VulkanRenderer vk;
  bool vkInitTried = false, vkReady = false;
  int lastBackend = 0;  // 0 logiciel, 2/3 GLES, 10 Vulkan (rendu reellement utilise)
  Camera cam;
  DirectionalLight light;
  Mesh ground, cube, gem, columnBase, brazierStand, crystal;
  // Elements de la zone de test de performance (ville en ruine).
  Mesh trunkMesh, leafMesh, bodyMesh, headMesh, limbMesh, wheelMesh, slabMesh;
  std::vector<Mesh> ruinMeshes;
  Image floorTex, floorNormal, floorRough;
  Image stoneTex, stoneNormal, stoneRough;
  SkinnedMesh column;
  Skeleton skeleton;
  ParticleSystem particles;
  std::vector<DrawItem> items;
  Mesh deformed;
  std::vector<Mesh> pillarLods;
  LodMesh pillarLod;
  pyx::Sound chime;
  gpx3::ZoneSystem zones;
  gpx3::AudioDirector audio;
  gpx3::PhysicsWorld physics;
  int zoneIds[3] = {0, 0, 0};
  int ballId = 0;
  int activeZone = 0;
  bool inited = false, soundReady = false;
  float t = 0.f, camYaw = 0.6f, camHeight = 3.6f, radius = 8.2f;
  float fightBeat = 0.f;
  float prevT = 0.f, prevCamYaw = 0.6f, prevCamHeight = 3.6f;
  float emberT = 0.f;
  uint32_t burstCooldown = 0;
  int activeRes = 1, slowFrames = 0, fastFrames = 0;
  bool exitReq = false;

  static Mesh makeCylinder(int seg, int rings, float radius, float height) {
    Mesh m;
    seg = std::max(3, seg);
    rings = std::max(1, rings);
    for (int r = 0; r <= rings; ++r) {
      float y = height * float(r) / float(rings);
      for (int i = 0; i < seg; ++i) {
        float a = 6.2831853f * float(i) / float(seg);
        Vertex v;
        v.pos = {std::cos(a) * radius, y, std::sin(a) * radius};
        v.normal = {std::cos(a), 0.12f, std::sin(a)};
        v.tangent = {-std::sin(a), 0.f, std::cos(a)};
        v.u = float(i) / float(seg);
        v.v = float(r) / float(rings);
        m.vertices.push_back(v);
      }
    }
    int row = seg;
    for (int r = 0; r < rings; ++r)
      for (int i = 0; i < seg; ++i) {
        int a = r * row + i, b = r * row + (i + 1) % seg;
        int c = a + row, d = b + row;
        m.indices.insert(m.indices.end(), {uint32_t(a), uint32_t(c), uint32_t(b),
                                           uint32_t(b), uint32_t(c), uint32_t(d)});
      }
    uint32_t top = uint32_t(m.vertices.size());
    m.vertices.push_back({{0, height + radius * 0.25f, 0}, {0, 1, 0}, 0.5f, 1.f});
    for (int i = 0; i < seg; ++i)
      m.indices.insert(m.indices.end(), {uint32_t(rings * row + i), top,
                                         uint32_t(rings * row + (i + 1) % seg)});
    m.computeBounds();
    return m;
  }

  // Cristal de glace facette (octaedre allonge, normales plates).
  static Mesh makeCrystal(float radius, float height) {
    Mesh m;
    Vec3 top{0, height, 0}, bot{0, -height * 0.45f, 0};
    Vec3 ring[4] = {{radius, 0, 0}, {0, 0, radius}, {-radius, 0, 0}, {0, 0, -radius}};
    auto tri = [&](Vec3 a, Vec3 b, Vec3 c) {
      Vec3 n = normalize(cross(b - a, c - a));
      Vertex va;
      va.pos = a; va.normal = n; va.tangent = normalize({b.x - a.x, b.y - a.y, b.z - a.z});
      va.u = 0.f; va.v = 0.f;
      Vertex vb = va; vb.pos = b; vb.u = 1.f;
      Vertex vc = va; vc.pos = c; vc.v = 1.f;
      uint32_t base = uint32_t(m.vertices.size());
      m.vertices.push_back(va); m.vertices.push_back(vb); m.vertices.push_back(vc);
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

  // Ajoute une piece simple (boite ou cylindre) a la liste de rendu.
  void addPart(std::vector<DrawItem>& out, const Mesh* m, Vec3 pos, Vec3 scl, uint32_t col,
               float rough = 0.72f, float metal = 0.04f, float emis = 0.f, float rotY = 0.f,
               float rotX = 0.f, float rotZ = 0.f, bool shadow = true) {
    DrawItem it;
    it.mesh = m;
    it.model = Mat4::translation(pos) * Mat4::rotationY(rotY) * Mat4::rotationX(rotX) *
               Mat4::rotationZ(rotZ) * Mat4::scale(scl);
    it.material.color = col;
    it.material.roughness = rough;
    it.material.metallic = metal;
    it.material.emissive = emis;
    it.material.specular = 0.25f + 0.35f * metal;
    it.material.reflectivity = 0.05f + 0.3f * metal;
    it.castShadow = shadow;
    out.push_back(it);
  }

  // Personnage stylise : corps, tete, jambes et bras animes.
  void addPerson(std::vector<DrawItem>& out, Vec3 base, float yaw, uint32_t col, float arm,
                 float stagger = 0.f) {
    Vec3 c{base.x, base.y + stagger, base.z};
    addPart(out, &bodyMesh, {c.x, c.y + 0.82f, c.z}, {1.f, 1.f, 1.f}, col, 0.68f, 0.05f, 0.f,
            yaw, stagger * 0.4f);
    addPart(out, &headMesh, {c.x, c.y + 1.48f, c.z}, {0.9f, 0.78f, 0.9f}, 0xFFD8A886u, 0.7f, 0.f,
            0.f, yaw);
    float lx = std::cos(yaw) * 0.12f, lz = std::sin(yaw) * 0.12f;
    addPart(out, &limbMesh, {c.x - lx, c.y + 0.26f, c.z - lz}, {1.f, 3.2f, 1.f}, 0xFF243040u, 0.8f,
            0.f, 0.f, yaw);
    addPart(out, &limbMesh, {c.x + lx, c.y + 0.26f, c.z + lz}, {1.f, 3.2f, 1.f}, 0xFF243040u, 0.8f,
            0.f, 0.f, yaw);
    float ax = std::cos(yaw) * 0.3f, az = std::sin(yaw) * 0.3f;
    addPart(out, &limbMesh, {c.x - ax, c.y + 1.06f, c.z - az}, {1.f, 3.f, 1.f}, col, 0.68f, 0.05f,
            0.f, yaw, arm, 0.f);
    addPart(out, &limbMesh, {c.x + ax, c.y + 1.06f, c.z + az}, {1.f, 3.f, 1.f}, col, 0.68f, 0.05f,
            0.f, yaw, -arm, 0.f);
  }

  // Voiture en boites : carrosserie, habitacle et quatre roues.
  void addCar(std::vector<DrawItem>& out, Vec3 pos, float yaw, uint32_t col, bool burning,
              float tr) {
    addPart(out, &slabMesh, {pos.x, 0.62f, pos.z}, {1.85f, 0.56f, 3.9f}, col, 0.34f, 0.55f, 0.f,
            yaw);
    addPart(out, &slabMesh, {pos.x, 1.12f, pos.z}, {1.55f, 0.5f, 1.95f},
            burning ? 0xFF2A2623u : 0xFF1B2630u, 0.22f, 0.35f, 0.f, yaw);
    float cs = std::cos(yaw), sn = std::sin(yaw);
    const float wx[2] = {-0.92f, 0.92f}, wz[2] = {-1.22f, 1.22f};
    for (int i = 0; i < 2; ++i)
      for (int j = 0; j < 2; ++j) {
        float lx = wx[i], lz = wz[j];
        float px = pos.x + cs * lx + sn * lz;
        float pz = pos.z - sn * lx + cs * lz;
        addPart(out, &wheelMesh, {px, 0.34f, pz}, {0.85f, 0.85f, 0.85f}, 0xFF14161Au, 0.9f, 0.05f,
                0.f, yaw, 0.f, 1.5708f);
      }
    if (burning && std::fmod(tr, 0.23f) < 0.04f)
      addPart(out, &cube, {pos.x, 1.55f, pos.z}, {0.5f, 0.5f, 0.5f}, 0xFFFF9436u, 0.4f, 0.f, 1.1f,
              tr * 2.f, 0.3f, 0.f, false);
  }

  void makeColumnMesh() {
    columnBase = makeCylinder(6, 3, 0.36f, 2.7f);
    column.bind(columnBase);
    for (size_t v = 0; v < columnBase.vertices.size(); ++v) {
      float y = columnBase.vertices[v].pos.y;
      int bone = y > 1.8f ? 2 : (y > 0.85f ? 1 : 0);
      column.boneWeight[v] = {1.f, 0.f, 0.f, 0.f};
      column.boneIndex[v] = {bone, 0, 0, 0};
    }
    skeleton.bones.clear();
    skeleton.bones.resize(3);
    skeleton.bones[0].parent = -1;
    for (int i = 1; i < 3; ++i) {
      skeleton.bones[size_t(i)].parent = i - 1;
      skeleton.bones[size_t(i)].offset = {0, 0.9f, 0};
    }
  }

  // Bruit de valeur periodique pour des textures sans couture visible.
  static float periodicNoise(float u, float v, int period, uint32_t seed) {
    float x = u * float(period), y = v * float(period);
    int x0 = int(std::floor(x)), y0 = int(std::floor(y));
    float fx = x - float(x0), fy = y - float(y0);
    fx = fx * fx * (3.f - 2.f * fx);
    fy = fy * fy * (3.f - 2.f * fy);
    auto hash = [&](int ix, int iy) {
      ix = ((ix % period) + period) % period;
      iy = ((iy % period) + period) % period;
      uint32_t h = uint32_t(ix) * 374761393u + uint32_t(iy) * 668265263u + seed * 1442695041u;
      h = (h ^ (h >> 13)) * 1274126177u;
      return float((h ^ (h >> 16)) & 0xFFFF) / 65535.f;
    };
    float a = hash(x0, y0), b = hash(x0 + 1, y0);
    float c = hash(x0, y0 + 1), d = hash(x0 + 1, y0 + 1);
    return (a + (b - a) * fx) + ((c + (d - c) * fx) - (a + (b - a) * fx)) * fy;
  }

  static float stoneHeight(int x, int y, int size, int tiles, uint32_t seed) {
    x = ((x % size) + size) % size;
    y = ((y % size) + size) % size;
    float u = (float(x) + 0.5f) / float(size), v = (float(y) + 0.5f) / float(size);
    int cell = std::max(1, size / std::max(1, tiles));
    int row = y / cell;
    int xb = (x + ((row & 1) ? cell / 2 : 0)) % size;
    bool joint = (xb % cell) < 2 || (y % cell) < 2;
    float n = periodicNoise(u, v, 8, seed) * 0.55f +
              periodicNoise(u, v, 16, seed + 11u) * 0.30f +
              periodicNoise(u, v, 32, seed + 23u) * 0.15f;
    if (joint) return 0.12f + 0.05f * n;
    return 0.40f + 0.60f * n;
  }

  // Jeu de trois cartes (albédo, normales tangentes, rugosite) genere localement.
  static void buildStoneSet(int size, int tiles, uint32_t seed, uint32_t baseColor,
                            uint32_t jointColor, Image& albedo, Image& normal, Image& rough) {
    albedo.w = albedo.h = normal.w = normal.h = rough.w = rough.h = size;
    albedo.px.resize(size_t(size) * size);
    normal.px.resize(size_t(size) * size);
    rough.px.resize(size_t(size) * size);
    ++albedo.revision;
    ++normal.revision;
    ++rough.revision;
    float br = float((baseColor >> 16) & 255), bg = float((baseColor >> 8) & 255),
          bb = float(baseColor & 255);
    float jr = float((jointColor >> 16) & 255), jg = float((jointColor >> 8) & 255),
          jb = float(jointColor & 255);
    for (int y = 0; y < size; ++y) {
      for (int x = 0; x < size; ++x) {
        float u = (float(x) + 0.5f) / float(size), v = (float(y) + 0.5f) / float(size);
        int cell = std::max(1, size / std::max(1, tiles));
        int row = y / cell;
        int xb = (x + ((row & 1) ? cell / 2 : 0)) % size;
        bool joint = (xb % cell) < 2 || (y % cell) < 2;
        float n = periodicNoise(u, v, 12, seed + 5u);
        float h = stoneHeight(x, y, size, tiles, seed);
        // Teinte legerement differente par dalle pour casser la repetition.
        uint32_t bh = uint32_t(xb / cell) * 2654435761u + uint32_t(row) * 2246822519u + seed;
        bh = (bh ^ (bh >> 15)) * 1274126177u;
        float blockTint = 0.90f + 0.20f * float((bh >> 8) & 255) / 255.f;
        float edge = std::min(std::min(xb % cell, cell - 1 - (xb % cell)),
                              std::min(y % cell, cell - 1 - (y % cell)));
        float bevel = joint ? 0.72f : (0.88f + 0.12f * std::clamp(float(edge) / 3.f, 0.f, 1.f));
        float shade = bevel * blockTint * (0.84f + 0.22f * n + 0.08f * h);
        float r = (joint ? jr : br) * shade;
        float g = (joint ? jg : bg) * shade;
        float b = (joint ? jb : bb) * shade;
        size_t k = size_t(y) * size + x;
        albedo.px[k] = rgba(int(std::clamp(r, 0.f, 255.f)), int(std::clamp(g, 0.f, 255.f)),
                            int(std::clamp(b, 0.f, 255.f)));
        float hl = stoneHeight(x - 1, y, size, tiles, seed);
        float hr = stoneHeight(x + 1, y, size, tiles, seed);
        float hd = stoneHeight(x, y - 1, size, tiles, seed);
        float hu = stoneHeight(x, y + 1, size, tiles, seed);
        Vec3 nm = normalize({-(hr - hl) * 5.5f, -(hu - hd) * 5.5f, 1.f});
        normal.px[k] = rgba(int(nm.x * 127.5f + 127.5f), int(nm.y * 127.5f + 127.5f),
                            int(nm.z * 127.5f + 127.5f));
        int rv = int(std::clamp((joint ? 235.f : 190.f + 45.f * (1.f - h) + 12.f * n), 0.f, 255.f));
        rough.px[k] = rgba(rv, rv, rv);
      }
    }
  }

  void init() {
    ground = makePlane(30.f, 30.f, 4);
    cube = makeCube(1.2f);
    gem = makeCube(0.5f);
    brazierStand = makeCylinder(10, 2, 0.24f, 1.15f);
    crystal = makeCrystal(0.17f, 0.62f);
    ruinMeshes = {makeCylinder(10, 3, 0.62f, 5.6f), makeCylinder(8, 2, 0.58f, 3.1f),
                  makeCylinder(6, 1, 0.65f, 1.0f)};
    makeColumnMesh();
    pillarLods = {makeCylinder(12, 4, 0.45f, 3.4f), makeCylinder(6, 2, 0.45f, 3.4f),
                  makeCylinder(4, 1, 0.45f, 3.4f)};
    pillarLod.levels = pillarLods;
    pillarLod.maxDist = {11.f, 21.f};
    buildStoneSet(256, 4, 17u, 0xFF717A78u, 0xFF343C3Cu, floorTex, floorNormal, floorRough);
    buildStoneSet(128, 2, 41u, 0xFFA38E73u, 0xFF51463Cu, stoneTex, stoneNormal, stoneRough);
    trunkMesh = makeCylinder(7, 3, 0.17f, 1.5f);
    leafMesh = makeCylinder(7, 2, 1.1f, 1.35f);
    bodyMesh = makeCylinder(8, 2, 0.23f, 0.95f);
    headMesh = makeCube(0.34f);
    limbMesh = makeCube(0.13f);
    wheelMesh = makeCylinder(8, 1, 0.34f, 0.24f);
    slabMesh = makeCube(1.f);
    cam.fovY = 0.95f;
    light.direction = normalize({-0.35f, -1.f, -0.25f});
    light.intensity = 1.22f;
    light.ambient = 0.22f;
    light.color = {1.f, 0.96f, 0.88f};
    light.shadows = true;
    particles.gravity = -3.2f;

    // Physique : sol, enceinte, piliers solides et cube dynamique.
    physics.bodies.clear();
    physics.addBox(gpx3::BodyType::Static, {0, -0.5f, 0}, {7.f, 0.5f, 7.f});
    physics.addBox(gpx3::BodyType::Static, {7.2f, 2.f, 0}, {0.2f, 2.f, 7.2f});
    physics.addBox(gpx3::BodyType::Static, {-7.2f, 2.f, 0}, {0.2f, 2.f, 7.2f});
    physics.addBox(gpx3::BodyType::Static, {0, 2.f, 7.2f}, {7.2f, 2.f, 0.2f});
    physics.addBox(gpx3::BodyType::Static, {0, 2.f, -7.2f}, {7.2f, 2.f, 0.2f});
    for (int i = 0; i < 6; ++i) {
      float a = 0.5235988f + 6.2831853f * float(i) / 6.f;
      physics.addBox(gpx3::BodyType::Static, {std::cos(a) * 4.6f, 1.7f, std::sin(a) * 4.6f},
                     {0.5f, 1.7f, 0.5f});
    }
    gpx3::Body& ball = physics.addBox(gpx3::BodyType::Dynamic, {0.f, 4.f, 0.f}, {0.4f, 0.4f, 0.4f});
    ball.restitution = 0.42f;
    ball.friction = 0.9f;
    ballId = ball.id;

    // Zones gelables sur trois piliers, hors de portee du joueur au centre.
    zones.zones.clear();
    for (int i = 0; i < 3; ++i) {
      float a = 0.5235988f + 6.2831853f * float(i * 2) / 6.f;
      gpx3::Zone& z = zones.add("pilier", {std::cos(a) * 4.6f, 0.f, std::sin(a) * 4.6f}, 1.45f, i + 1);
      z.freezeDuration = 1.3f + 0.2f * float(i);
      z.thawDuration = 0.8f;
      zoneIds[i] = z.id;
    }
    audio.setMusic(3, 0.8f);
    audio.setAmbience(2, 1.0f);
    activeRes = 1;
    inited = true;
  }

  void updateDynamicRes(const pyx::Settings& st, float frameMs) {
    int wanted = st.internalRes;
    if (!st.dynamicRes) {
      activeRes = wanted;
      slowFrames = fastFrames = 0;
      return;
    }
    if (activeRes > wanted) activeRes = wanted;
    float budget = st.targetFrameMs() > 0.f ? st.targetFrameMs() : 16.67f;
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

  static Vec3 toRender(const gpx3::Vec3f& p) { return {p.x, p.y, p.z}; }

  // Simulation a pas fixe (60 Hz) : entrees, zones, physique, audio.
  void update(pyx::Pyxora& g, float dt, const pyx::Settings& st) {
    if (!inited) init();
    dt = std::min(std::max(dt, 0.f), 0.05f);
    prevT = t;
    prevCamYaw = camYaw;
    prevCamHeight = camHeight;
    t += dt;
    float sens = std::clamp(st.sensitivity / 100.f, 0.5f, 2.f);
    float ax = std::clamp(g.axisX() * sens, -1.f, 1.f);
    float ay = std::clamp(g.axisY() * sens * (st.invertY ? -1.f : 1.f), -1.f, 1.f);
    camYaw += dt * 0.22f + ax * dt * 1.4f;
    camHeight = std::clamp(camHeight + (ay < -0.35f ? dt * 2.5f : 0.f) -
                                         (ay > 0.35f ? dt * 2.5f : 0.f),
                           2.2f, 6.5f);

    // Entrees : A impulse le cube, B gele/degele le pilier le plus proche.
    if (g.actionPressed(1)) {
      int best = -1;
      float bestD = 1e9f;
      for (int i = 0; i < 3; ++i) {
        const gpx3::Zone* z = zones.find(zoneIds[i]);
        if (!z) continue;
        float d = gpx3::zoneDistance(z->center, {float(std::sin(camYaw) * radius), 0.f,
                                                 float(std::cos(camYaw) * radius)});
        if (d < bestD) { bestD = d; best = i; }
      }
      if (best >= 0) {
        activeZone = best;
        zones.toggleFreeze(zoneIds[best]);
      }
    }
    // Le joueur (centre de la scene) reste toujours fluide.
    zones.update(dt, {0.f, 0.f, 0.f}, 0.5f);
    for (const gpx3::ZoneEvent& e : zones.events) audio.onZoneEvent(e);
    if (st.effects && g.actionPressed(0)) {
      if (gpx3::Body* ball = physics.find(ballId)) {
        float kick = 2.4f + float((burstCooldown * 37u) % 23u) * 0.1f;
        ball->vel.x += std::sin(camYaw) * kick * 0.7f;
        ball->vel.z += std::cos(camYaw) * kick * 0.7f;
        ball->vel.y += 4.6f;
      }
    }
    physics.advance(dt);
    light.shadows = st.shadows;

    if (st.effects) {
      if (g.actionPressed(0) || (burstCooldown == 0 && std::fmod(t, 2.4f) < dt)) {
        particles.burst({2.3f, 1.5f, 0.2f}, 26, 2.2f, 1.1f, 0xFFFFD060u);
        burstCooldown = 12;
        if (!soundReady) { chime = pyx::makeTone(880.f, 0.14f, 0.35f); soundReady = true; }
        audio.play(gpx3::AudioCue::Jump, 0.7f);
      }
      if (burstCooldown > 0) --burstCooldown;
      emberT -= dt;
      if (emberT <= 0.f) {
        emberT = 0.16f;
        for (int i = 0; i < 3; ++i) {
          float a = 6.2831853f * float(i) / 3.f;
          Vec3 base{std::cos(a) * 5.9f, 1.45f, std::sin(a) * 5.9f};
          float jit = std::sin(t * 5.1f + float(i) * 2.3f);
          particles.emit({base.x + jit * 0.12f, base.y, base.z + std::cos(t * 4.3f + float(i)) * 0.1f},
                         {jit * 0.25f, 0.75f + 0.2f * float(i % 2), 0.15f * jit}, 1.7f, 1.6f,
                         0xFFFF9A3Cu);
        }
        // Fumee sombre du brasier et de la voiture en feu.
        particles.emit({8.4f + std::sin(t * 2.1f) * 0.2f, 1.1f, -7.6f}, {0.35f, 0.9f, 0.1f}, 2.8f,
                       1.4f, 0xFF3A3A3Cu);
        particles.emit({-6.8f + std::cos(t * 1.7f) * 0.15f, 1.6f, 6.4f}, {-0.2f, 0.8f, 0.1f}, 2.5f,
                       1.1f, 0xFF2E2E30u);
      }
      particles.update(dt);
    } else if (!particles.particles.empty()) {
      particles.particles.clear();
    }
    // Rythme de bagarre : coups secs et cris de foule synthetises.
    fightBeat -= dt;
    if (fightBeat <= 0.f) {
      fightBeat = 0.52f;
      audio.play(gpx3::AudioCue::Hit, 0.55f);
    }
    audio.update(dt);
    audio.flush(g);

    // Bouton MENU de la surcouche (meme rectangle que le HUD).
    if (g.click() && g.mouseX() >= 8.f && g.mouseX() <= 100.f && g.mouseY() >= 6.f &&
        g.mouseY() <= 40.f)
      exitReq = true;
  }

  bool consumeExit() {
    bool v = exitReq;
    exitReq = false;
    return v;
  }

  // Rendu a la cadence d'affichage : interpolation entre deux pas fixes.
  void render(pyx::Pyxora& g, const pyx::Settings& st, float alpha) {
    if (!inited) return;
    updateDynamicRes(st, g.frameMs());
    const int rw = activeRes == 0 ? 640 : (activeRes == 1 ? 960 : 1280);
    const int rh = activeRes == 0 ? 360 : (activeRes == 1 ? 540 : 720);
    alpha = std::clamp(alpha, 0.f, 1.f);
    const float tr = prevT + (t - prevT) * alpha;
    const float yaw = prevCamYaw + (camYaw - prevCamYaw) * alpha;
    const float hgt = prevCamHeight + (camHeight - prevCamHeight) * alpha;
    cam.position = {std::sin(yaw) * radius, hgt, std::cos(yaw) * radius};
    cam.target = {0, 1.15f, 0};
    cam.update(rw, rh);

    light.direction = normalize({-0.35f + std::sin(tr * 0.4f) * 0.2f, -1.f,
                                 -0.25f + std::cos(tr * 0.33f) * 0.2f});
    light.shadows = st.shadows;
    skeleton.bones[1].rotation = {0, 0, std::sin(tr * 1.4f) * 0.32f};
    skeleton.bones[2].rotation = {0, 0, std::sin(tr * 1.4f + 0.7f) * 0.42f};
    skeleton.compute();
    column.deformInto(skeleton, deformed);

    // Animation ralentie puis figee selon le gel de la zone du pilier actif.
    float animFactor = 1.f;
    for (int i = 0; i < 3; ++i)
      if (const gpx3::Zone* z = zones.find(zoneIds[i]))
        animFactor *= gpx3::ZoneSystem::factor(*z, gpx3::ZoneContent::Animation);

    // Pipeline physique : lumiere lineaire, ACES, brouillard, bloom et FXAA.
    ren.linearPipeline = true;
    ren.exposure = st.quality == 0 ? 0.98f : (st.quality == 1 ? 1.12f : 1.18f);
    ren.fogDensity = 0.022f;
    ren.fogStart = 9.f;
    ren.fogColor = 0xFF1D282Cu;
    ren.bloom = st.effects;
    ren.bloomStrength = st.quality == 2 ? 0.50f : 0.42f;
    ren.fxaa = st.quality >= 1;
    ren.pointLights.clear();
    ren.pointLights.push_back({{2.3f, 1.4f + std::sin(tr * 1.8f * animFactor) * 0.25f, 0.2f},
                               {1.f, 0.68f, 0.30f}, 2.4f, 6.f});
    // Feu de la voiture et brasier de la batisse.
    ren.pointLights.push_back({{-6.8f, 1.8f, 6.4f}, {1.f, 0.45f, 0.16f},
                               2.6f + 0.5f * std::sin(tr * 9.f), 8.f});
    ren.pointLights.push_back({{12.2f * std::cos(0.62f + 3.1416f), 1.6f,
                                12.2f * std::sin(0.62f + 3.1416f)},
                               {1.f, 0.52f, 0.2f}, 2.2f, 7.f});
    // Lueur vacillante des braseros.
    for (int i = 0; i < 3; ++i) {
      float a = 6.2831853f * float(i) / 3.f;
      float flick = 0.88f + 0.12f * std::sin(tr * 7.3f + float(i) * 1.9f) * animFactor;
      ren.pointLights.push_back({{std::cos(a) * 5.9f, 1.5f, std::sin(a) * 5.9f},
                                 {1.f, 0.52f, 0.20f}, 2.1f * flick, 6.4f});
    }
    if (const gpx3::Zone* az = zones.find(zoneIds[std::clamp(activeZone, 0, 2)])) {
      if (az->phase() != gpx3::ZonePhase::Thawed) {
        ren.pointLights.push_back({{az->center.x, 2.2f, az->center.z}, {0.55f, 0.82f, 0.9f},
                                   2.0f, 5.5f});
      }
    }

    items.clear();
    DrawItem floorItem;
    floorItem.mesh = &ground;
    floorItem.material.texture = st.textures ? &floorTex : nullptr;
    floorItem.material.normalMap = st.textures ? &floorNormal : nullptr;
    floorItem.material.roughnessMap = st.textures ? &floorRough : nullptr;
    floorItem.material.color = st.textures ? 0xFFFFFFFFu : 0xFF5D6878u;
    floorItem.material.filtered = true;
    floorItem.material.uvScaleU = 8.5f;
    floorItem.material.uvScaleV = 8.5f;
    floorItem.material.roughness = 0.88f;
    floorItem.material.metallic = 0.f;
    floorItem.material.normalStrength = 0.9f;
    floorItem.material.reflectivity = 0.05f;
    floorItem.material.specular = 0.05f;
    floorItem.castShadow = false;
    items.push_back(floorItem);

    DrawItem boxItem;
    boxItem.mesh = &cube;
    boxItem.model = Mat4::translation({-2.4f, 1.05f, 0.f}) * Mat4::rotationY(tr * 0.8f * animFactor) *
                    Mat4::rotationX(0.35f * animFactor);
    boxItem.material.color = 0xFF3B6E82u;
    boxItem.material.specular = 0.5f;
    boxItem.material.roughness = 0.34f;
    boxItem.material.metallic = 0.55f;
    boxItem.material.reflectivity = 0.38f;
    items.push_back(boxItem);

    DrawItem gemItem;
    gemItem.mesh = &gem;
    gemItem.model = Mat4::translation({2.3f, 1.25f + std::sin(tr * 1.8f * animFactor) * 0.25f, 0.2f}) *
                    Mat4::rotationY(-tr * 1.3f * animFactor) * Mat4::rotationZ(0.6f * animFactor);
    gemItem.material.color = 0xFFFFB43Cu;
    gemItem.material.specular = 0.9f;
    gemItem.material.roughness = 0.16f;
    gemItem.material.metallic = 0.72f;
    gemItem.material.reflectivity = 0.72f;
    gemItem.material.emissive = 0.28f;
    items.push_back(gemItem);

    DrawItem colItem;
    colItem.mesh = &deformed;
    colItem.material.texture = st.textures ? &stoneTex : nullptr;
    colItem.material.normalMap = st.textures ? &stoneNormal : nullptr;
    colItem.material.roughnessMap = st.textures ? &stoneRough : nullptr;
    colItem.material.filtered = true;
    colItem.material.color = 0xFF9BC9A3u;
    colItem.material.specular = 0.25f;
    colItem.material.roughness = 0.64f;
    colItem.dynamic = true;
    colItem.material.metallic = 0.08f;
    colItem.material.reflectivity = 0.16f;
    colItem.material.normalStrength = 0.8f;
    items.push_back(colItem);

    // Cube dynamique pilote par la physique.
    if (const gpx3::Body* ball = physics.find(ballId)) {
      DrawItem dyn;
      dyn.mesh = &cube;
      dyn.model = Mat4::translation(toRender(ball->pos)) * Mat4::rotationY(tr * 1.1f) *
                  Mat4::rotationX(0.6f) * Mat4::scale({0.66f, 0.66f, 0.66f});
      dyn.material.color = ball->onGround ? 0xFF74BFA2u : 0xFFD39D4Cu;
      dyn.material.specular = 0.6f;
      dyn.material.roughness = ball->onGround ? 0.42f : 0.28f;
      dyn.material.metallic = 0.35f;
      dyn.material.reflectivity = 0.28f;
      items.push_back(dyn);
    }

    // Rangee de piliers avec LOD : le maillage change avec la distance.
    const float lodBoost = std::clamp(st.lod / 100.f, 0.5f, 1.5f);
    pillarLod.maxDist = {11.f * lodBoost, 21.f * lodBoost};
    for (int i = 0; i < 6; ++i) {
      float a = 0.5235988f + 6.2831853f * float(i) / 6.f;
      Vec3 pos{std::cos(a) * 4.6f, 0.f, std::sin(a) * 4.6f};
      const Mesh* pm = pillarLod.select(pos, cam.position);
      if (!pm) continue;
      DrawItem pillar;
      pillar.mesh = pm;
      float zoneVisual = 1.f, zoneAnim = 1.f;
      int zi = (i & 1) ? 0 : i / 2;
      if ((i & 1) == 0) {
        if (const gpx3::Zone* z = zones.find(zoneIds[zi])) {
          zoneVisual = gpx3::ZoneSystem::factor(*z, gpx3::ZoneContent::Visual);
          zoneAnim = gpx3::ZoneSystem::factor(*z, gpx3::ZoneContent::Animation);
          pillar.model = Mat4::translation(pos) * Mat4::rotationY(tr * 0.6f * zoneAnim);
        } else {
          pillar.model = Mat4::translation(pos);
        }
      } else {
        pillar.model = Mat4::translation(pos);
      }
      uint32_t stone = (i & 1) ? 0xFF9A8468u : 0xFFB09A7Cu;
      auto mixCh = [&](int shift) {
        int a = int((stone >> shift) & 255u), b = 160;
        return uint32_t(a + (b - a) * (1.f - zoneVisual)) << shift;
      };
      pillar.material.texture = st.textures ? &stoneTex : nullptr;
      pillar.material.normalMap = st.textures ? &stoneNormal : nullptr;
      pillar.material.roughnessMap = st.textures ? &stoneRough : nullptr;
      pillar.material.filtered = true;
      pillar.material.uvScaleU = 2.f;
      pillar.material.uvScaleV = 2.f;
      pillar.material.color = 0xFF000000u | mixCh(0) | mixCh(8) | mixCh(16);
      pillar.material.specular = 0.12f + 0.35f * (1.f - zoneVisual);
      pillar.material.roughness = 0.72f - 0.42f * (1.f - zoneVisual);
      pillar.material.metallic = 0.04f + 0.25f * (1.f - zoneVisual);
      pillar.material.reflectivity = 0.08f + 0.40f * (1.f - zoneVisual);
      pillar.material.normalStrength = 0.85f;
      pillar.material.emissive = 0.18f * (1.f - zoneVisual);
      items.push_back(pillar);

      // Cristaux de glace qui poussent autour du pilier gele.
      float ice = 1.f - zoneVisual;
      if (ice > 0.03f) {
        for (int k = 0; k < 3; ++k) {
          float ca = 6.2831853f * float(k) / 3.f + float(zi) * 1.1f + tr * 0.25f * zoneAnim;
          float cr = 0.72f + 0.12f * float(k);
          float sc = ice * (0.75f + 0.35f * float(k));
          DrawItem iceItem;
          iceItem.mesh = &crystal;
          iceItem.model = Mat4::translation({pos.x + std::cos(ca) * cr, 0.18f * ice,
                                             pos.z + std::sin(ca) * cr}) *
                          Mat4::rotationY(ca) * Mat4::rotationZ(0.22f * float(k - 1)) *
                          Mat4::scale({sc, sc * (1.1f + 0.2f * float(k)), sc});
          iceItem.material.color = 0xFFC4ECFFu;
          iceItem.material.roughness = 0.12f;
          iceItem.material.metallic = 0.22f;
          iceItem.material.reflectivity = 0.62f;
          iceItem.material.emissive = 0.24f * ice;
          iceItem.material.specular = 0.9f;
          iceItem.castShadow = false;
          items.push_back(iceItem);
        }
      }
    }

    // Braseros : socle de bronze et flamme emissive animee.
    for (int i = 0; i < 3; ++i) {
      float a = 6.2831853f * float(i) / 3.f;
      float bx = std::cos(a) * 5.9f, bz = std::sin(a) * 5.9f;
      DrawItem standItem;
      standItem.mesh = &brazierStand;
      standItem.model = Mat4::translation({bx, 0.f, bz});
      standItem.material.color = 0xFF6B5843u;
      standItem.material.roughness = 0.38f;
      standItem.material.metallic = 0.68f;
      standItem.material.reflectivity = 0.35f;
      standItem.material.texture = st.textures ? &stoneTex : nullptr;
      standItem.material.filtered = true;
      standItem.material.uvScaleU = 1.f;
      standItem.material.uvScaleV = 2.f;
      standItem.material.normalStrength = 0.5f;
      items.push_back(standItem);
      DrawItem flameItem;
      flameItem.mesh = &gem;
      float fp = 1.f + 0.14f * std::sin(tr * 6.7f + float(i) * 2.1f) * animFactor;
      flameItem.model = Mat4::translation({bx, 1.28f + 0.04f * std::sin(tr * 8.1f + float(i)),
                                           bz}) *
                        Mat4::rotationY(tr * 0.9f * animFactor + float(i)) *
                        Mat4::scale({0.42f, 0.56f * fp, 0.42f});
      flameItem.material.color = 0xFFFFA83Cu;
      flameItem.material.roughness = 0.35f;
      flameItem.material.metallic = 0.05f;
      flameItem.material.emissive = 1.15f;
      flameItem.castShadow = false;
      items.push_back(flameItem);
    }

    // Ville en ruine : maisons, arbres proceduraux, voitures, motos, fumee.
    for (int i = 0; i < 8; ++i) {
      float a = 0.4f + 6.2831853f * float(i) / 8.f;
      Vec3 tp{std::cos(a) * 7.4f, 0.f, std::sin(a) * 7.4f};
      addPart(items, &trunkMesh, tp, {1.f, 1.15f, 1.f}, 0xFF4A3828u, 0.9f, 0.f, 0.f, a);
      float sway = std::sin(tr * 1.1f + float(i)) * 0.06f;
      uint32_t leafCol = (i & 1) ? 0xFF2E5A38u : 0xFF3B6B41u;
      addPart(items, &leafMesh, {tp.x, 1.75f, tp.z}, {1.f, 1.f + 0.15f * float(i & 1), 1.f}, leafCol,
              0.86f, 0.f, 0.f, a, sway);
      addPart(items, &leafMesh, {tp.x + 0.25f, 2.5f, tp.z - 0.15f}, {0.68f, 0.75f, 0.68f},
              0xFF35633Du, 0.86f, 0.f, 0.f, a + 1.1f, -sway);
    }
    // Quatre batisses en ruine avec toits effondres.
    for (int i = 0; i < 4; ++i) {
      float a = 0.62f + 1.5708f * float(i);
      Vec3 hp{std::cos(a) * 12.2f, 0.f, std::sin(a) * 12.2f};
      float ry = a + 0.35f;
      uint32_t wallCol = (i & 1) ? 0xFF6A6259u : 0xFF7A6A58u;
      addPart(items, &slabMesh, {hp.x, 1.5f, hp.z}, {4.2f, 3.0f, 3.4f}, wallCol, 0.88f, 0.02f, 0.f,
              ry);
      addPart(items, &slabMesh, {hp.x, 3.08f, hp.z}, {4.6f, 0.22f, 3.8f}, 0xFF3E382Fu, 0.9f,
              0.02f, 0.f, ry, 0.08f * float(i & 1 ? 1 : -1), 0.06f);
      // Fenetres noires et breche lumineuse.
      addPart(items, &cube, {hp.x, 1.9f, hp.z}, {0.85f, 1.1f, 0.12f}, 0xFF161A20u, 0.4f, 0.1f, 0.f,
              ry);
      if (i == 2)
        addPart(items, &cube, {hp.x, 1.4f, hp.z}, {0.6f, 0.7f, 0.55f}, 0xFFFF7A2Cu, 0.5f, 0.f, 0.9f,
                ry, 0.f, 0.f, false);
    }
    // Voitures garees dont une en feu, et une voiture qui circule.
    addCar(items, {-6.8f, 0.f, 6.4f}, 0.5f, 0xFF8C1A16u, true, tr);
    addCar(items, {6.9f, 0.f, -5.2f}, -0.8f, 0xFF394D5Eu, false, tr);
    addCar(items, {-6.2f, 0.f, -6.0f}, 2.1f, 0xFF6C6F72u, false, tr);
    {
      float ca = tr * 0.42f;
      addCar(items, {std::cos(ca) * 6.1f, 0.f, std::sin(ca) * 6.1f}, -ca + 1.5708f, 0xFFB8821Eu,
             false, tr);
    }
    // Deux motos qui tournent en sens inverse avec leur pilote.
    for (int i = 0; i < 2; ++i) {
      float ma = tr * (i == 0 ? -0.55f : 0.48f) + float(i) * 3.1f;
      Vec3 mp{std::cos(ma) * 5.15f, 0.f, std::sin(ma) * 5.15f};
      float yaw = -ma + (i == 0 ? 1.5708f : -1.5708f);
      addPart(items, &slabMesh, {mp.x, 0.58f, mp.z}, {0.34f, 0.32f, 1.5f}, 0xFF20242Au, 0.4f, 0.5f,
              0.f, yaw);
      addPart(items, &wheelMesh, {mp.x, 0.32f, mp.z}, {0.7f, 0.7f, 0.7f}, 0xFF111317u, 0.9f, 0.05f,
              0.f, yaw, 0.f, 1.5708f);
      addPart(items, &slabMesh, {mp.x, 0.92f, mp.z}, {0.3f, 0.42f, 0.3f}, 0xFF9A7B5Cu, 0.7f, 0.02f,
              0.f, yaw);
      addPart(items, &headMesh, {mp.x, 1.32f, mp.z}, {0.8f, 0.8f, 0.8f}, 0xFFD8A886u, 0.7f, 0.f,
              0.f, yaw);
    }
    // Personnages qui se battent, policiers qui frappent des ivrognes.
    for (int i = 0; i < 2; ++i) {
      float bx = -2.3f + float(i) * 1.35f;
      float arm = std::sin(tr * 8.5f + float(i) * 3.1416f) * 0.9f;
      addPerson(items, {bx, 0.f, 2.9f}, i == 0 ? 1.5708f : -1.5708f,
                i == 0 ? 0xFF2E5F8Au : 0xFF8A2E2Eu, arm, 0.f);
    }
    for (int i = 0; i < 2; ++i) {
      float bx = 2.4f + float(i) * 1.35f;
      bool cop = i == 0;
      float swing = cop ? std::sin(tr * 7.2f) * 1.15f : std::sin(tr * 3.7f + 1.f) * 0.35f;
      float stagger = cop ? 0.f : 0.06f + 0.04f * std::sin(tr * 4.1f);
      addPerson(items, {bx, 0.f, 2.6f}, cop ? 1.5708f : -1.5708f,
                cop ? 0xFF1F3552u : 0xFF6B5A3Cu, swing, stagger);
      if (cop) {
        float bx2 = bx + 0.32f + std::cos(swing) * 0.28f;
        addPart(items, &limbMesh, {bx2, 1.05f + std::sin(swing) * 0.18f, 2.6f}, {0.7f, 2.6f, 0.7f},
                0xFF14161Au, 0.6f, 0.2f, 0.f, 0.f, swing);
      }
    }

    // Colonnade ruinee en arriere-plan, fondue dans le brouillard.
    for (int i = 0; i < 10; ++i) {
      float a = 0.3141593f + 6.2831853f * float(i) / 10.f;
      int variant = i % 3;
      DrawItem ruin;
      ruin.mesh = &ruinMeshes[size_t(variant)];
      ruin.model = Mat4::translation({std::cos(a) * 10.8f, 0.f, std::sin(a) * 10.8f}) *
                   Mat4::rotationY(a * 1.7f);
      ruin.material.texture = st.textures ? &stoneTex : nullptr;
      ruin.material.normalMap = st.textures ? &stoneNormal : nullptr;
      ruin.material.roughnessMap = st.textures ? &stoneRough : nullptr;
      ruin.material.filtered = true;
      ruin.material.uvScaleU = 1.3f;
      ruin.material.uvScaleV = 2.4f;
      ruin.material.color = 0xFF8D8577u;
      ruin.material.roughness = 0.86f;
      ruin.material.metallic = 0.02f;
      ruin.material.normalStrength = 0.8f;
      ruin.castShadow = false;
      items.push_back(ruin);
    }

    // Chemin Vulkan hors ecran : PBR, ombres, bloom, FXAA, puis copie Canvas.
    lastBackend = 0;
    if (st.engine3d != 1) {
      if (!vkInitTried) {
        vkInitTried = true;
        vkReady = vk.init();
      }
      if (vkReady) {
        pyx::Canvas& cv = *g.canvas();
        if (vk.render(items, cam, light, ren, particles, st.quality, rw, rh, 0xFF0A1114u,
                      0xFF263238u)) {
          if (vk.presentFinal(nullptr, 0, 0, cv.w(), cv.h(), cv.data())) {
            lastBackend = 10;
            drawHud(g, st, rw, rh, 10, vk.shadowsEnabled());
            g.drawTouchOverlay();
            return;
          }
          vk.cancelFrame();
        }
      }
    }

    // Chemin GPU (Android) : shaders PBR, ombres, bloom, FXAA directs.
#ifdef __ANDROID__
    int backend = g.gpuBegin();
    if (backend > 0) {
      if (gpu.render(items, cam, light, ren, particles, st, rw, rh, backend, g.gpuEpoch(),
                     0xFF0A1114u, 0xFF263238u)) {
        pyx::Canvas& cv = *g.canvas();
        cv.beginOverlay();
        drawHud(g, st, rw, rh, backend, gpu.shadowsEnabled());
        g.drawTouchOverlay();
        gpu.drawOverlay(cv);
        g.gpuEnd();
        lastBackend = backend;
        return;
      }
    }
#endif
    // Repli logiciel (bureau, tests, appareil sans GPU) : memes donnees de scene.
    if (ren.w != rw || ren.h != rh) ren.resize(rw, rh);
    ren.clearGradient(0xFF0A1114u, 0xFF263238u);
    ren.render(items, cam, light, false);
    if (st.effects) particles.draw(ren, cam);
    ren.postProcess();

    // Copie vers le framebuffer 960x540 (plus proche voisin, cadence stable).
    pyx::Canvas& cv = *g.canvas();
    const int W = cv.w(), H = cv.h();
    static std::vector<int> xmapCache;
    static int cacheW = 0, cacheRW = 0;
    if (cacheW != W || cacheRW != rw) {
      cacheW = W; cacheRW = rw;
      xmapCache.resize(size_t(W));
      for (int x = 0; x < W; ++x) xmapCache[size_t(x)] = std::min(rw - 1, x * rw / W);
    }
    const int* xmap = xmapCache.data();
    for (int y = 0; y < H; ++y) {
      int sy = std::min(rh - 1, y * rh / H);
      const uint32_t* row = &ren.color[size_t(sy) * rw];
      for (int x = 0; x < W; ++x) cv.put(x, y, row[xmap[x]]);
    }
    drawHud(g, st, rw, rh, 0, st.shadows && ren.shadowsEnabled);
    g.drawTouchOverlay();
  }

  void drawHud(pyx::Pyxora& g, const pyx::Settings& st, int rw, int rh, int backend,
               bool shadowsOn) {
    pyx::Canvas& cv = *g.canvas();
    const pyx::Color panel = pyx::rgb(10, 14, 18, 205);
    const pyx::Color edge = pyx::rgb(58, 68, 78, 255);
    const pyx::Color accent = pyx::rgb(226, 170, 86, 255);
    cv.roundRectAA(8, 6, 92, 34, 4, panel);
    bool hoverMenu = g.mouseX() >= 8.f && g.mouseX() <= 100.f && g.mouseY() >= 6.f &&
                     g.mouseY() <= 40.f;
    cv.roundRectStrokeAA(8, 6, 92, 34, 4, 1.5f, hoverMenu ? accent : edge);
    g.text(24, 14, "MENU", hoverMenu ? accent : pyx::rgb(232, 236, 240), 2);

    cv.roundRectAA(8, 44, 600, 136, 4, panel);
    cv.roundRectStrokeAA(8, 44, 600, 136, 4, 1.5f, edge);
    g.text(20, 52, "GPX3D NATIF", pyx::rgb(236, 239, 242), 3);
    cv.rect(20, 82, 44, 2, accent);
    char info[160];
    std::snprintf(info, sizeof info, "%dx%d  %d TRI  %d APPELS  %d CULL", rw, rh,
                  ren.trianglesDrawn, ren.drawCalls, ren.trianglesCulled);
    g.text(20, 90, info, pyx::rgb(186, 196, 206), 2);
    const char* rendu = backend >= 10 ? "VULKAN GPU" : (backend >= 3 ? "GLES3 GPU"
                                                       : (backend == 2 ? "GLES2 GPU" : "CPU"));
    char info2[160];
    std::snprintf(info2, sizeof info2, "%s  OMBRES %s  LOD %d%%  %d PARTICULES", rendu,
                  shadowsOn ? "ON" : "OFF", int(st.lod), int(particles.particles.size()));
    g.text(20, 112, info2, pyx::rgb(186, 196, 206), 2);
    char info3[128];
    std::snprintf(info3, sizeof info3, "ZONES %d  GELEES %d  CHARGEMENTS %d  FPS %.0f",
                  zones.activeZones(), zones.frozenZones(), zones.loads, double(g.fps()));
    g.text(20, 134, info3, pyx::rgb(186, 196, 206), 2);
    g.text(20, 504, "ZONE DE TEST : VILLE EN RUINE, TRAFIC, FEU, BAGARRES",
           pyx::rgb(226, 232, 238), 2);
  }
};

}  // namespace gpx3d
