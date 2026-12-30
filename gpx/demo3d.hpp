// Copyright (c) 2026 VIRTIX STUDIO. Tous droits reserves.
// Scene 3D native GPX : sol texture, ombres, LOD, maillage skinne et particules.
#pragma once

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <vector>

#include "gpx/audio.hpp"
#include "gpx/physics.hpp"
#include "gpx/render3d.hpp"
#include "gpx/zones.hpp"
#include "pyxora.hpp"
#include "pyxora_settings.hpp"

namespace gpx3d {

struct Native3DDemo {
  Renderer ren{480, 270};
  Camera cam;
  DirectionalLight light;
  Mesh ground, cube, gem, columnBase;
  Image floorTex;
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
  uint32_t burstCooldown = 0;
  int activeRes = 1, slowFrames = 0, fastFrames = 0;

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

  void init() {
    ground = makePlane(14.f, 14.f, 4);
    cube = makeCube(1.2f);
    gem = makeCube(0.5f);
    makeColumnMesh();
    pillarLods = {makeCylinder(12, 4, 0.45f, 3.4f), makeCylinder(6, 2, 0.45f, 3.4f),
                  makeCylinder(4, 1, 0.45f, 3.4f)};
    pillarLod.levels = pillarLods;
    pillarLod.maxDist = {11.f, 21.f};
    floorTex.w = 4;
    floorTex.h = 4;
    floorTex.px = {0xFF667788u, 0xFF556677u, 0xFF556677u, 0xFF667788u,
                   0xFF556677u, 0xFF667788u, 0xFF667788u, 0xFF556677u,
                   0xFF556677u, 0xFF667788u, 0xFF667788u, 0xFF556677u,
                   0xFF667788u, 0xFF556677u, 0xFF556677u, 0xFF667788u};
    cam.fovY = 0.95f;
    light.direction = normalize({-0.35f, -1.f, -0.25f});
    light.intensity = 1.05f;
    light.ambient = 0.22f;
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

  void frame(pyx::Pyxora& g, float dt, const pyx::Settings& st) {
    if (!inited) init();
    updateDynamicRes(st, g.frameMs());
    const int rw = activeRes == 0 ? 480 : (activeRes == 1 ? 720 : 960);
    const int rh = activeRes == 0 ? 270 : (activeRes == 1 ? 405 : 540);
    if (ren.w != rw || ren.h != rh) ren.resize(rw, rh);
    dt = std::min(std::max(dt, 0.f), 0.05f);
    t += dt;
    float sens = std::clamp(st.sensitivity / 100.f, 0.5f, 2.f);
    float ax = std::clamp(g.axisX() * sens, -1.f, 1.f);
    float ay = std::clamp(g.axisY() * sens * (st.invertY ? -1.f : 1.f), -1.f, 1.f);
    camYaw += dt * 0.22f + ax * dt * 1.4f;
    camHeight = std::clamp(camHeight + (ay < -0.35f ? dt * 2.5f : 0.f) -
                                         (ay > 0.35f ? dt * 2.5f : 0.f),
                           2.2f, 6.5f);
    cam.position = {std::sin(camYaw) * radius, camHeight, std::cos(camYaw) * radius};
    cam.target = {0, 1.15f, 0};
    cam.update(rw, rh);

    // Entrees : A impulse le cube, B gele/degele le pilier le plus proche.
    if (g.actionPressed(1)) {
      int best = -1;
      float bestD = 1e9f;
      for (int i = 0; i < 3; ++i) {
        const gpx3::Zone* z = zones.find(zoneIds[i]);
        if (!z) continue;
        float d = gpx3::zoneDistance(z->center, {float(cam.position.x), 0.f, float(cam.position.z)});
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
    light.direction = normalize({-0.35f + std::sin(t * 0.4f) * 0.2f, -1.f,
                                 -0.25f + std::cos(t * 0.33f) * 0.2f});
    light.shadows = st.shadows;
    skeleton.bones[1].rotation = {0, 0, std::sin(t * 1.4f) * 0.32f};
    skeleton.bones[2].rotation = {0, 0, std::sin(t * 1.4f + 0.7f) * 0.42f};
    skeleton.compute();
    deformed = column.deform(skeleton);

    // Animation ralentie puis figee selon le gel de la zone du pilier actif.
    float animFactor = 1.f;
    for (int i = 0; i < 3; ++i)
      if (const gpx3::Zone* z = zones.find(zoneIds[i])) animFactor *= gpx3::ZoneSystem::factor(*z, gpx3::ZoneContent::Animation);

    items.clear();
    DrawItem floorItem;
    floorItem.mesh = &ground;
    floorItem.material.texture = st.textures ? &floorTex : nullptr;
    floorItem.material.color = st.textures ? 0xFFFFFFFFu : 0xFF5D6878u;
    floorItem.material.specular = 0.05f;
    floorItem.castShadow = false;
    items.push_back(floorItem);

    DrawItem boxItem;
    boxItem.mesh = &cube;
    boxItem.model = Mat4::translation({-2.4f, 1.05f, 0.f}) * Mat4::rotationY(t * 0.8f * animFactor) *
                    Mat4::rotationX(0.35f * animFactor);
    boxItem.material.color = 0xFF3E7BFAu;
    boxItem.material.specular = 0.5f;
    items.push_back(boxItem);

    DrawItem gemItem;
    gemItem.mesh = &gem;
    gemItem.model = Mat4::translation({2.3f, 1.25f + std::sin(t * 1.8f * animFactor) * 0.25f, 0.2f}) *
                    Mat4::rotationY(-t * 1.3f * animFactor) * Mat4::rotationZ(0.6f * animFactor);
    gemItem.material.color = 0xFFFFB43Cu;
    gemItem.material.specular = 0.9f;
    gemItem.material.emissive = 0.15f;
    items.push_back(gemItem);

    DrawItem colItem;
    colItem.mesh = &deformed;
    colItem.material.color = 0xFF55C878u;
    colItem.material.specular = 0.25f;
    items.push_back(colItem);

    // Cube dynamique pilote par la physique.
    if (const gpx3::Body* ball = physics.find(ballId)) {
      DrawItem dyn;
      dyn.mesh = &cube;
      dyn.model = Mat4::translation(toRender(ball->pos)) * Mat4::rotationY(t * 1.1f) *
                  Mat4::rotationX(0.6f) * Mat4::scale({0.66f, 0.66f, 0.66f});
      dyn.material.color = ball->onGround ? 0xFF7AE0B0u : 0xFFE0A040u;
      dyn.material.specular = 0.6f;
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
      if ((i & 1) == 0) {
        int zi = i / 2;
        if (const gpx3::Zone* z = zones.find(zoneIds[zi])) {
          zoneVisual = gpx3::ZoneSystem::factor(*z, gpx3::ZoneContent::Visual);
          zoneAnim = gpx3::ZoneSystem::factor(*z, gpx3::ZoneContent::Animation);
          // Les faces du pilier ralentissent puis s'arretent en gelant.
          pillar.model = Mat4::translation(pos) * Mat4::rotationY(t * 0.6f * zoneAnim);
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
      pillar.material.color = 0xFF000000u | mixCh(0) | mixCh(8) | mixCh(16);
      pillar.material.specular = 0.12f + 0.35f * (1.f - zoneVisual);
      pillar.material.emissive = 0.18f * (1.f - zoneVisual);
      items.push_back(pillar);
    }

    if (st.effects) {
      if (g.actionPressed(0) || (burstCooldown == 0 && std::fmod(t, 2.4f) < dt)) {
        particles.burst({2.3f, 1.5f, 0.2f}, 26, 2.2f, 1.1f, 0xFFFFD060u);
        burstCooldown = 12;
        if (!soundReady) { chime = pyx::makeTone(880.f, 0.14f, 0.35f); soundReady = true; }
        audio.play(gpx3::AudioCue::Jump, 0.7f);
      }
      if (burstCooldown > 0) --burstCooldown;
      particles.update(dt);
    } else if (!particles.particles.empty()) {
      particles.particles.clear();
    }
    audio.update(dt);
    audio.flush(g);

    ren.clear(0xFF0B1020u);
    ren.render(items, cam, light);
    if (st.effects) particles.draw(ren, cam);

    // Copie vers le framebuffer 960x540 (plus proche voisin, cadence stable).
    pyx::Canvas& cv = *g.canvas();
    const int W = cv.w(), H = cv.h();
    const int* xmap = nullptr;
    static std::vector<int> xmapCache;
    static int cacheW = 0, cacheRW = 0;
    if (cacheW != W || cacheRW != rw) {
      cacheW = W; cacheRW = rw;
      xmapCache.resize(size_t(W));
      for (int x = 0; x < W; ++x) xmapCache[size_t(x)] = std::min(rw - 1, x * rw / W);
    }
    xmap = xmapCache.data();
    for (int y = 0; y < H; ++y) {
      int sy = std::min(rh - 1, y * rh / H);
      const uint32_t* row = &ren.color[size_t(sy) * rw];
      for (int x = 0; x < W; ++x) cv.put(x, y, row[xmap ? xmap[x] : 0]);
    }
    cv.roundRectAA(20, 18, 272, 86, 12, pyx::rgb(8, 12, 24, 190));
    g.text(34, 28, "GPX3D NATIF", pyx::colors::white, 3);
    char info[128];
    std::snprintf(info, sizeof info, "%dx%d  %d TRI  %d APPELS  %d CULL", rw, rh,
                  ren.trianglesDrawn, ren.drawCalls, ren.trianglesCulled);
    g.text(34, 62, info, pyx::rgb(170, 200, 255), 1);
    char info2[64];
    std::snprintf(info2, sizeof info2, "OMBRES %s  LOD %d %%  %d PARTICULES  %d SOLIDES",
                  st.shadows ? "ON" : "OFF", int(st.lod), int(particles.particles.size()),
                  int(physics.bodies.size()));
    g.text(34, 80, info2, pyx::rgb(160, 188, 232), 1);
    char info3[96];
    std::snprintf(info3, sizeof info3, "ZONES ACTIVES %d  GELEES %d  CHARGEMENTS %d  FPS %.0f",
                  zones.activeZones(), zones.frozenZones(), zones.loads, double(g.fps()));
    g.text(34, 98, info3, pyx::rgb(150, 176, 220), 1);
    g.text(34, 516, "JOYSTICK : CAMERA   A : IMPULSION   B : GELER   MENU : RETOUR",
           pyx::rgb(225, 232, 250), 2);
  }
};

}  // namespace gpx3d
