// Copyright (c) 2026 VIRTIX STUDIO. Tous droits reserves.
// Tests sans fenetre du rendu physique GPX3D : PBR, cartes, lumieres,
// brouillard, bloom et antialiasing.
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <vector>

#include "gpx/render3d.hpp"

using namespace gpx3d;

namespace {

int g_fail = 0;
#define CHECK(c) do { if (!(c)) { std::fprintf(stderr, "ECHEC %s:%d : %s\n", __FILE__, __LINE__, #c); ++g_fail; } } while (0)

uint32_t center(const Renderer& r) { return r.color[size_t(r.h / 2) * r.w + r.w / 2]; }
float luma(uint32_t c) {
  return 0.2126f * float((c >> 16) & 255) + 0.7152f * float((c >> 8) & 255) +
         0.0722f * float(c & 255);
}

void testTextureFiltering() {
  Image img;
  img.w = 2; img.h = 2;
  img.px = {0xFFFF0000u, 0xFF00FF00u, 0xFF0000FFu, 0xFFFFFFFFu};
  uint32_t blend = img.sampleBilinear(0.5f, 0.25f);
  CHECK(((blend >> 16) & 255) > 100 && ((blend >> 16) & 255) < 160);
  CHECK((blend & 255) < 10);

  Mesh quad = makeQuad(2.f, 2.f);
  Camera cam;
  cam.position = {0, 0, 5};
  cam.target = {0, 0, 0};
  cam.update(64, 64);
  DirectionalLight light;
  light.shadows = false;
  DrawItem item;
  item.mesh = &quad;
  item.material.texture = &img;
  item.material.unlit = true;

  Renderer sharp(64, 64);
  sharp.clear(0xFF000000u);
  sharp.render({item}, cam, light);
  CHECK(sharp.color[size_t(20) * sharp.w + 20] == 0xFFFF0000u);
  CHECK(sharp.color[size_t(20) * sharp.w + 43] == 0xFF00FF00u);

  item.material.filtered = true;
  Renderer soft(64, 64);
  soft.clear(0xFF000000u);
  soft.render({item}, cam, light);
  // Le filtrage bilineaire adoucit la transition entre les deux coins.
  bool differs = false;
  for (size_t i = 0; i < sharp.color.size(); ++i)
    if (sharp.color[i] != soft.color[i]) differs = true;
  CHECK(differs);
}

struct LitCase {
  Renderer r{64, 64};
  Mesh quad = makeQuad(2.f, 2.f);
  Camera cam;
  DirectionalLight light;
};

void setupLit(LitCase& t) {
  t.cam.position = {0, 0, 5};
  t.cam.target = {0, 0, 0};
  t.cam.fovY = 1.f;
  t.cam.update(64, 64);
  t.light.direction = normalize({-0.55f, -0.35f, -0.75f});
  t.light.intensity = 1.2f;
  t.light.ambient = 0.15f;
  t.light.shadows = false;
  t.r.clear(0xFF000000u);
}

void testRoughnessMetalAndLinear() {
  LitCase low, high;
  setupLit(low);
  setupLit(high);
  low.light.direction = {0, 0, -1};
  high.light.direction = {0, 0, -1};
  low.light.intensity = 0.35f;
  high.light.intensity = 0.35f;
  DrawItem a;
  a.mesh = &low.quad;
  a.material.color = 0xFF9FB0C0u;
  a.material.roughness = 0.12f;
  a.material.metallic = 0.9f;
  a.material.reflectivity = 0.4f;
  a.castShadow = false;
  a.receiveShadow = false;
  DrawItem b = a;
  b.mesh = &high.quad;
  b.material.roughness = 0.9f;
  b.material.metallic = 0.f;
  low.r.render({a}, low.cam, low.light);
  high.r.render({b}, high.cam, high.light);
  CHECK(luma(center(low.r)) > luma(center(high.r)));
  CHECK(center(low.r) != center(high.r));

  // Pipeline lineaire + ACES : la reponse differe du chemin direct.
  LitCase lin;
  setupLit(lin);
  lin.r.linearPipeline = true;
  lin.r.exposure = 1.1f;
  DrawItem c = a;
  c.material.roughness = 0.5f;
  c.material.metallic = 0.2f;
  lin.r.render({c}, lin.cam, lin.light);
  LitCase legacy;
  setupLit(legacy);
  DrawItem d = c;
  d.mesh = &legacy.quad;
  legacy.r.render({d}, legacy.cam, legacy.light);
  CHECK(center(lin.r) != center(legacy.r));
}

void testNormalMapAndPointLight() {
  Image flat, tilted;
  flat.w = flat.h = tilted.w = tilted.h = 2;
  flat.px.assign(4, rgba(128, 128, 255));
  tilted.px.assign(4, rgba(255, 140, 255));

  LitCase base;
  setupLit(base);
  base.light.intensity = 0.35f;
  base.light.ambient = 0.08f;
  DrawItem a;
  a.mesh = &base.quad;
  a.material.color = 0xFFB0A090u;
  a.material.roughness = 0.55f;
  a.material.normalMap = &flat;
  a.castShadow = a.receiveShadow = false;
  base.r.render({a}, base.cam, base.light);
  uint32_t flatPx = center(base.r);

  LitCase tilt;
  setupLit(tilt);
  tilt.light.intensity = 0.35f;
  tilt.light.ambient = 0.08f;
  DrawItem b = a;
  b.mesh = &tilt.quad;
  b.material.normalMap = &tilted;
  b.material.normalStrength = 1.2f;
  tilt.r.render({b}, tilt.cam, tilt.light);
  CHECK(center(tilt.r) != flatPx);

  // Lumiere ponctuelle coloree : eclaire sans soleil directionnel.
  LitCase pt;
  setupLit(pt);
  pt.light.color = {0, 0, 0};
  pt.light.ambient = 0.f;
  pt.r.pointLights.push_back({{0.4f, 0.2f, 2.2f}, {1.f, 0.72f, 0.35f}, 4.f, 7.f});
  DrawItem c;
  c.mesh = &pt.quad;
  c.material.color = 0xFFC0B0A0u;
  c.material.roughness = 0.5f;
  c.castShadow = c.receiveShadow = false;
  pt.r.render({c}, pt.cam, pt.light);
  uint32_t pix = center(pt.r);
  CHECK(((pix >> 16) & 255) > ((pix & 255) + 10));
  CHECK(luma(pix) > 20.f);

  // Brouillard : un objet eloigne se rapproche de la couleur de brume.
  Camera farCam;
  farCam.position = {0, 0, 22};
  farCam.target = {0, 0, 0};
  farCam.fovY = 0.6f;
  farCam.update(64, 64);
  Mesh q = makeQuad(4.f, 4.f);
  Renderer fog;
  fog.resize(64, 64);
  fog.linearPipeline = true;
  fog.fogDensity = 0.12f;
  fog.fogStart = 2.f;
  fog.fogColor = 0xFF102030u;
  fog.clear(0xFF000000u);
  DrawItem f;
  f.mesh = &q;
  f.material.color = 0xFFFFFFFFu;
  f.material.roughness = 0.8f;
  f.receiveShadow = false;
  fog.render({f}, farCam, pt.light);
  uint32_t fp = center(fog);
  CHECK(fp != 0xFFFFFFFFu);
  CHECK(((fp >> 16) & 255) < 120 && (fp & 255) > 20);
}

void testBloomAndFxaa() {
  Renderer r(32, 32);
  r.clear(0xFF000000u);
  for (int y = 13; y < 19; ++y)
    for (int x = 13; x < 19; ++x) r.color[size_t(y) * r.w + x] = 0xFFFFFFFFu;
  r.bloom = true;
  r.bloomStrength = 1.f;
  r.postProcess();
  uint32_t near = r.color[size_t(15) * r.w + 9];
  uint32_t farPixel = r.color[2];
  CHECK(((near >> 16) & 255) > 3);
  CHECK(farPixel == 0xFF000000u);
  // Le centre reste sature.
  CHECK(r.color[size_t(15) * r.w + 15] == 0xFFFFFFFFu);

  Renderer f(32, 32);
  f.clear(0xFF000000u);
  for (int y = 0; y < 32; ++y)
    for (int x = 16; x < 32; ++x) f.color[size_t(y) * f.w + x] = 0xFFFFFFFFu;
  f.fxaa = true;
  f.postProcess();
  uint32_t edge = f.color[size_t(10) * f.w + 16];
  uint32_t rightEdge = f.color[size_t(10) * f.w + 15];
  uint32_t interior = f.color[size_t(10) * f.w + 4];
  CHECK(luma(edge) > 10.f && luma(edge) < 245.f);
  CHECK(luma(rightEdge) > 10.f && luma(rightEdge) < 245.f);
  CHECK(interior == 0xFF000000u);
}

}  // namespace

int main() {
  testTextureFiltering();
  testRoughnessMetalAndLinear();
  testNormalMapAndPointLight();
  testBloomAndFxaa();
  if (g_fail) {
    std::fprintf(stderr, "%d echec(s)\n", g_fail);
    return 1;
  }
  std::printf("GPX3D PBR : cartes, lumieres, brouillard, bloom et FXAA OK\n");
  return 0;
}
