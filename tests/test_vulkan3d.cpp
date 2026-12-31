// Copyright (c) 2026 VIRTIX STUDIO. Tous droits reserves.
// Test sans fenetre du moteur Vulkan hors ecran : PBR, ombres, bloom, FXAA,
// particules, composition HUD alpha et cadence des pixels de sortie.
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <vector>

#include "gpx/render3d.hpp"
#include "gpx/vulkan3d.hpp"

using namespace gpx3d;

namespace {
int g_fail = 0;
#define CHECK(c) do { if (!(c)) { std::fprintf(stderr, "ECHEC %s:%d : %s\n", __FILE__, __LINE__, #c); ++g_fail; } } while (0)

void fillChecker(Image& img, int size) {
  img.w = img.h = size;
  img.px.resize(size_t(size) * size);
  for (int y = 0; y < size; ++y)
    for (int x = 0; x < size; ++x)
      img.px[size_t(y) * size + x] = (((x / 8 + y / 8) & 1) ? 0xFF806040u : 0xFF403020u);
  img.revision = 1;
}
}  // namespace

int main() {
  VulkanRenderer vk;
  if (!vk.init()) {
    std::printf("Vulkan absent : test ignore (%s)\n", vk.log().c_str());
    return 0;
  }
  CHECK(!vk.deviceName().empty());

  Mesh cube = makeCube(1.f);
  Mesh plane = makePlane(12.f, 12.f, 4);
  Image tex, normal;
  fillChecker(tex, 64);
  normal.w = normal.h = 64;
  normal.px.assign(64 * 64, 0xFF8080FFu);
  normal.revision = 1;

  Material mat;
  mat.color = 0xFFFFFFFFu;
  mat.texture = &tex;
  mat.normalMap = &normal;
  mat.roughness = 0.55f;
  mat.metallic = 0.1f;

  Camera cam;
  cam.position = {3.2f, 2.4f, 4.6f};
  cam.target = {0.f, 0.9f, 0.f};
  cam.fovY = 1.0f;
  cam.update(960, 540);
  DirectionalLight light;
  light.direction = normalize({-0.5f, -1.f, -0.35f});
  light.color = {1.f, 0.92f, 0.8f};
  light.intensity = 1.8f;
  light.ambient = 0.25f;
  light.shadows = true;

  Renderer ren(960, 540);
  ren.linearPipeline = true;
  ren.exposure = 1.1f;
  ren.fogDensity = 0.012f;
  ren.fogStart = 9.f;
  ren.fogColor = 0xFF1A2630u;
  ren.fxaa = true;
  ren.bloom = true;
  ren.bloomStrength = 0.4f;
  ren.pointLights.push_back({{0.f, 2.2f, 0.f}, {1.f, 0.55f, 0.2f}, 6.f, 9.f});

  std::vector<DrawItem> items;
  {
    DrawItem d;
    d.mesh = &plane;
    d.material.color = 0xFF3A4A3Eu;
    d.material.roughness = 0.9f;
    items.push_back(d);
  }
  {
    DrawItem d;
    d.mesh = &cube;
    d.model = Mat4::translation({0.f, 0.9f, 0.f}) * Mat4::scale({1.2f, 1.8f, 1.2f});
    d.material = mat;
    items.push_back(d);
  }
  {
    DrawItem d;
    d.mesh = &cube;
    d.model = Mat4::translation({-2.2f, 0.9f, -1.f}) * Mat4::rotationY(0.6f) *
              Mat4::scale({1.2f, 1.8f, 1.2f});
    d.material = mat;
    d.material.color = 0xFFD0A060u;
    d.material.emissive = 0.35f;
    items.push_back(d);
  }
  ParticleSystem ps;
  ps.burst({0.f, 2.5f, 0.f}, 40, 1.5f, 2.f, 0xFFE0A050u);

  std::vector<uint32_t> out(960 * 540), hud(960 * 540, 0u);
  for (int y = 20; y < 80; ++y)
    for (int x = 20; x < 260; ++x) hud[size_t(y) * 960 + x] = 0xAAE2AA56u;

  CHECK(vk.render(items, cam, light, ren, ps, 1, 960, 540, 0xFF0A1114u, 0xFF263238u));
  CHECK(ren.drawCalls >= 5 && ren.trianglesDrawn > 20);
  CHECK(vk.presentFinal(hud.data(), 960, 540, 960, 540, out.data()));

  int nonBlack = 0;
  for (uint32_t c : out) {
    int r = int((c >> 16) & 255), g = int((c >> 8) & 255), b = int(c & 255);
    if (r + g + b > 12) ++nonBlack;
    CHECK((c >> 24) == 0xFFu);
  }
  CHECK(nonBlack > 960 * 540 * 3 / 4);

  // La surcouche HUD translucide est bien fondue sur la scene (pas de gris plein).
  uint32_t hc = out[30 * 960 + 30];
  int hr = int((hc >> 16) & 255), hg = int((hc >> 8) & 255), hb = int(hc & 255);
  CHECK(hr > hg && hg > hb && hr < 235);

  // Repli propre sans HUD et a une resolution interne reduite (qualite economie).
  CHECK(vk.render(items, cam, light, ren, ps, 0, 640, 360, 0xFF0A1114u, 0xFF263238u));
  CHECK(vk.presentFinal(nullptr, 0, 0, 960, 540, out.data()));
  CHECK(out[270 * 960 + 480] != 0u);

  // Annulation de frame : le rendu suivant doit repartir proprement.
  CHECK(vk.render(items, cam, light, ren, ps, 1, 960, 540, 0xFF0A1114u, 0xFF263238u));
  vk.cancelFrame();
  CHECK(vk.render(items, cam, light, ren, ps, 1, 960, 540, 0xFF0A1114u, 0xFF263238u));
  CHECK(vk.presentFinal(nullptr, 0, 0, 480, 270, out.data()));

  if (g_fail) {
    std::fprintf(stderr, "%d echec(s)\n", g_fail);
    return 1;
  }
  std::printf("Vulkan 3D : %s, rendu hors ecran, HUD et repli OK\n", vk.deviceName().c_str());
  return 0;
}
