// Copyright (c) 2026 VIRTIX STUDIO. Tous droits reserves.
// Tests sans fenetre du moteur 3D natif GPX : camera, rasterisation, ombres,
// frustum, LOD, peau de squelette et particules.
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <vector>

#include "gpx/render3d.hpp"

using namespace gpx3d;

namespace {

int g_fail = 0;
#define CHECK(c) do { if (!(c)) { std::fprintf(stderr, "ECHEC %s:%d : %s\n", __FILE__, __LINE__, #c); ++g_fail; } } while (0)

bool near(float a, float b, float e = 1e-3f) { return std::fabs(a - b) <= e; }

uint32_t centerPixel(const Renderer& r) {
  return r.color[size_t(r.h / 2) * r.w + r.w / 2];
}

void testBasicRenderAndDepth() {
  Camera cam;
  cam.position = {0, 0, 5};
  cam.target = {0, 0, 0};
  cam.fovY = 1.0f;
  cam.update(64, 64);
  DirectionalLight light;
  light.shadows = false;

  Mesh quad = makeQuad(2.f, 2.f);
  Renderer r(64, 64);
  r.clear(0xFF0000FFu);
  DrawItem item;
  item.mesh = &quad;
  item.material.color = 0xFF00FF00u;
  item.material.unlit = true;
  r.render({item}, cam, light);
  CHECK(centerPixel(r) == 0xFF00FF00u);
  CHECK(r.drawCalls == 1 && r.trianglesDrawn == 2);

  // Deux quadrillages a profondeur differente : le plus proche gagne.
  Mesh nearQ = makeQuad(3.f, 3.f);
  Mesh farQ = makeQuad(4.f, 4.f);
  DrawItem farItem = item;
  farItem.mesh = &farQ;
  farItem.model = Mat4::translation({0, 0, 0});
  farItem.material.color = 0xFFFF0000u;
  farItem.layer = 0;
  DrawItem nearItem = item;
  nearItem.mesh = &nearQ;
  nearItem.model = Mat4::translation({0, 0, 1});
  nearItem.material.color = 0xFF0000FFu;
  nearItem.layer = 1;
  r.clear(0xFF000000u);
  r.render({farItem, nearItem}, cam, light);
  CHECK(centerPixel(r) == 0xFF0000FFu);
  // Ordre inverse : le z-buffer garde le plus proche.
  r.clear(0xFF000000u);
  nearItem.layer = 0;
  farItem.layer = 1;
  r.render({nearItem, farItem}, cam, light);
  CHECK(centerPixel(r) == 0xFF0000FFu);
}

void testNearClipping() {
  Mesh tri;
  tri.vertices = {{{-2, -2, -2}, {0, 0, 1}, 0, 0},
                  {{2, -2, -2}, {0, 0, 1}, 1, 0},
                  {{0, 2, -0.5f}, {0, 0, 1}, 0.5f, 1}};
  tri.indices = {0, 1, 2};
  tri.computeBounds();
  Camera cam;
  cam.position = {0, 0, 0};
  cam.target = {0, 0, -1};
  cam.nearZ = 1.f;
  cam.farZ = 50.f;
  cam.update(64, 64);
  DirectionalLight light;
  light.shadows = false;
  Renderer r(64, 64);
  r.clear(0xFF000000u);
  DrawItem item;
  item.mesh = &tri;
  item.material.color = 0xFFFFFFFFu;
  item.material.unlit = true;
  r.render({item}, cam, light);
  int lit = 0;
  for (uint32_t p : r.color)
    if (p != 0xFF000000u) ++lit;
  CHECK(lit > 50);
  CHECK(r.trianglesDrawn > 0);
}

void testTexture() {
  Image img;
  img.w = 2; img.h = 2;
  img.px = {0xFFFF0000u, 0xFF00FF00u, 0xFF0000FFu, 0xFFFFFFFFu};
  CHECK(img.valid());
  CHECK(img.sample(0.1f, 0.1f) == 0xFFFF0000u);
  CHECK(img.sample(0.9f, 0.1f) == 0xFF00FF00u);
  CHECK(img.sample(0.1f, 0.9f) == 0xFF0000FFu);

  Mesh quad = makeQuad(2.f, 2.f);
  Camera cam;
  cam.position = {0, 0, 5};
  cam.target = {0, 0, 0};
  cam.update(64, 64);
  DirectionalLight light;
  light.shadows = false;
  Renderer r(64, 64);
  r.clear(0xFF000000u);
  DrawItem item;
  item.mesh = &quad;
  item.material.texture = &img;
  item.material.unlit = true;
  r.render({item}, cam, light);
  // La quad occupe le centre : verifier les quatre coins de la zone projetee.
  CHECK(r.color[size_t(20) * r.w + 20] == 0xFFFF0000u);
  CHECK(r.color[size_t(20) * r.w + 43] == 0xFF00FF00u);
  CHECK(r.color[size_t(43) * r.w + 20] == 0xFF0000FFu);
  CHECK(r.color[size_t(43) * r.w + 43] == 0xFFFFFFFFu);
}

void testFrustumAndLod() {
  Mesh cube = makeCube(1.f);
  Camera cam;
  cam.position = {0, 0, 0};
  cam.target = {0, 0, -1};
  cam.fovY = 1.0f;
  cam.update(64, 64);
  Frustum f = Frustum::fromViewProj(cam.viewProj);
  Aabb front, behind;
  front.add({-0.5f, -0.5f, -3});
  front.add({0.5f, 0.5f, -2});
  behind.add({-0.5f, -0.5f, 1});
  behind.add({0.5f, 0.5f, 3});
  CHECK(f.intersects(front));
  CHECK(!f.intersects(behind));

  DirectionalLight light;
  light.shadows = false;
  Renderer r(64, 64);
  r.clear(0xFF000000u);
  DrawItem item;
  item.mesh = &cube;
  item.model = Mat4::translation({0, 0, 5});
  r.render({item}, cam, light);
  CHECK(r.trianglesDrawn == 0);
  CHECK(r.trianglesCulled > 0);
  CHECK(r.drawCalls == 0);

  LodMesh lod;
  lod.levels = {cube, makeQuad(1, 1)};
  lod.maxDist = {10.f};
  CHECK(lod.select({0, 0, 0}, {0, 0, 5}) == &lod.levels[0]);
  CHECK(lod.select({0, 0, 0}, {0, 0, 30}) == &lod.levels[1]);
  LodMesh empty;
  CHECK(empty.select({0, 0, 0}, {0, 0, 0}) == nullptr);
}

void testSkinning() {
  Mesh m;
  m.vertices = {{{1, 0, 0}, {1, 0, 0}, 0, 0}, {{0, 1, 0}, {0, 1, 0}, 0, 0}};
  m.indices = {0, 1, 0};
  m.computeBounds();
  SkinnedMesh sm;
  sm.bind(m);
  sm.setWeight(0, 1, 1.f);
  Skeleton sk;
  sk.bones.resize(2);
  sk.bones[0].parent = -1;
  sk.bones[1].parent = 0;
  sk.bones[1].offset = {2, 0, 0};
  sk.bones[1].rotation = {0, 1.5707963f, 0};
  sk.compute();
  CHECK(sk.world.size() == 2);
  Mesh out = sm.deform(sk);
  CHECK(near(out.vertices[0].pos.x, 2.f, 1e-3f));
  CHECK(near(out.vertices[0].pos.z, -1.f, 1e-3f));
  CHECK(near(out.vertices[1].pos.x, 0.f, 1e-3f));
  CHECK(near(out.vertices[1].pos.y, 1.f, 1e-3f));
}

void testShadows() {
  Mesh floor = makePlane(10.f, 10.f);
  Mesh cube = makeCube(1.5f);
  Camera cam;
  cam.position = {0, 5, 8};
  cam.target = {0, 0.5f, 0};
  cam.fovY = 1.0f;
  cam.update(96, 96);
  DirectionalLight light;
  light.direction = normalize({-0.3f, -1.f, -0.2f});
  light.shadows = false;
  Renderer r(96, 96);
  DrawItem ground;
  ground.mesh = &floor;
  ground.material.color = 0xFFCCCCCCu;
  ground.material.specular = 0.f;
  ground.castShadow = false;
  DrawItem box;
  box.mesh = &cube;
  box.model = Mat4::translation({0, 0.9f, 0});
  box.material.color = 0xFF888888u;
  box.material.specular = 0.f;
  r.clear(0xFF000000u);
  r.render({ground, box}, cam, light);
  std::vector<uint32_t> noShadow = r.color;

  light.shadows = true;
  r.clear(0xFF000000u);
  r.render({ground, box}, cam, light);
  CHECK(r.shadowMap.size() == size_t(r.shadowSize) * r.shadowSize);
  int darker = 0;
  for (size_t i = 0; i < noShadow.size(); ++i) {
    int a = int((noShadow[i] >> 16) & 255) + int((noShadow[i] >> 8) & 255) + int(noShadow[i] & 255);
    int b = int((r.color[i] >> 16) & 255) + int((r.color[i] >> 8) & 255) + int(r.color[i] & 255);
    if (b + 30 < a) ++darker;
  }
  CHECK(darker > 40);
}

void testParticles() {
  ParticleSystem ps;
  ps.gravity = 0.f;
  ps.emit({0, 0, 0}, {0, 0, 0}, 1.f, 2.f, 0xFFFFFF00u);
  Camera cam;
  cam.position = {0, 0, 5};
  cam.target = {0, 0, 0};
  cam.update(64, 64);
  Renderer r(64, 64);
  r.clear(0xFF000000u);
  int drawn = ps.draw(r, cam);
  CHECK(drawn > 0);
  bool found = false;
  for (uint32_t p : r.color)
    if (p == 0xFFFFFF00u) found = true;
  CHECK(found);
  ps.update(0.4f);
  CHECK(ps.particles.size() == 1);
  ps.update(0.7f);
  CHECK(ps.particles.empty());

  ParticleSystem burst;
  burst.gravity = -10.f;
  burst.burst({0, 2, 0}, 200, 4.f, 1.f, 0xFFAAEEFFu);
  CHECK(burst.particles.size() == 200);
  float y0 = burst.particles[0].pos.y;
  burst.update(0.1f);
  CHECK(burst.particles[0].pos.y < y0 + 0.4f);
  burst.burst({0, 2, 0}, 2000, 4.f, 1.f, 0xFFAAEEFFu);
  CHECK(burst.particles.size() == 1024);
}

}  // namespace

int main() {
  testBasicRenderAndDepth();
  testNearClipping();
  testTexture();
  testFrustumAndLod();
  testSkinning();
  testShadows();
  testParticles();
  if (g_fail) {
    std::fprintf(stderr, "%d echec(s)\n", g_fail);
    return 1;
  }
  std::printf("GPX3D : rendu natif, ombres, LOD, squelette et particules OK\n");
  return 0;
}
