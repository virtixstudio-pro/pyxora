// Copyright (c) 2026 VIRTIX STUDIO. Tous droits reserves.
// Tests sans fenetre : interface lisse (texte TTF, formes anticrantees),
// instructions MIPS etendues, video GPXV, export GPX 3D et jeu OPERATION AURORE.
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <memory>
#include <string>
#include <vector>

#include "gpxv_demo.hpp"
#include "pyxora_gpx.hpp"
#include "pyxora_gpx25_export.hpp"
#include "pyxora_ui.hpp"

using namespace pyx;

namespace {

int g_fail = 0;
#define CHECK(c) do { if (!(c)) { std::fprintf(stderr, "ECHEC %s:%d : %s\n", __FILE__, __LINE__, #c); ++g_fail; } } while (0)

double g_time = 0;
std::vector<uint32_t> g_snap;
int g_snapW = 0, g_snapH = 0;

struct FakePlatform : Platform {
  void poll(Input&) override { g_time += 1.0001 / 60.0; }
  void present(const Canvas& c) override {
    g_snapW = c.w(); g_snapH = c.h();
    g_snap.assign(c.data(), c.data() + size_t(c.w()) * c.h());
  }
  double time() const override { return g_time; }
  std::string dataDir() const override { return "/tmp/opencode"; }
  std::vector<uint8_t> readFile(const std::string& path) override {
#ifdef PYXORA_SOURCE_DIR
    std::vector<uint8_t> out = readBytes(std::string(PYXORA_SOURCE_DIR) + "/" + path);
    if (!out.empty()) return out;
#endif
    return Platform::readFile(path);
  }
};

void put16(std::vector<uint8_t>& v, uint16_t x) { v.push_back(uint8_t(x)); v.push_back(uint8_t(x >> 8)); }
void put32(std::vector<uint8_t>& v, uint32_t x) {
  for (int i = 0; i < 4; ++i) v.push_back(uint8_t(x >> (8 * i)));
}
std::vector<uint8_t> makeGame(const std::vector<uint32_t>& code, uint16_t ver = 2) {
  std::vector<uint8_t> out = {'G', 'P', 'X', 'G'};
  put16(out, ver);
  put32(out, 0x1000);
  put32(out, uint32_t(code.size() * 4));
  for (uint32_t w : code) put32(out, w);
  return out;
}

void testVectorText() {
  Pyxora g("test", 320, 240);
  CHECK(g.textWidth("AB", 2) > 15.f);
  CHECK(g.textWidth("ÉÀÇ", 2) > 10.f);
  CHECK(g.textWidth("", 2) == 0.f);
  g_snap.clear();
  bool first = true;
  g.run([&](Pyxora& g) {
    if (!first) return;
    first = false;
    g.clear(colors::black);
    g.textCentered(160, 60, "OPÉRATION AURORE", colors::white, 2);
    g.textCentered(160, 100, "Texte lisse ÉÀÇ 0123", colors::white, 1);
    g.quit();
  });
  CHECK(g_snapW == 320 && g_snapH == 240);
  int clairs = 0, gris = 0, minX = 320, maxX = -1;
  for (int y = 50; y < 78; ++y)
    for (int x = 0; x < 320; ++x) {
      uint32_t c = g_snap[size_t(y) * 320 + x];
      if (c == colors::white.pack()) { ++clairs; minX = std::min(minX, x); maxX = std::max(maxX, x); }
      else if ((c & 0xFFFFFFu) != 0) ++gris;
    }
  CHECK(clairs > 100);
  CHECK(gris > 20);
  CHECK(minX < 160 && maxX > 160);
  CHECK(std::abs((minX + maxX) / 2 - 160) < 6);
}

void testSmoothShapes() {
  Canvas c(120, 120, 0xFF000000u);
  c.roundRectAA(10.f, 10.f, 50.f, 40.f, 12.f, rgb(255, 255, 255));
  CHECK(c.get(35, 30) == 0xFFFFFFFFu);
  CHECK(c.get(10, 10) != 0xFFFFFFFFu);  // coin arrondi
  int inter = 0;
  for (int y = 8; y < 15; ++y)
    for (int x = 45; x < 62; ++x) {
      uint32_t p = c.get(x, y) & 0xFFFFFFu;
      if (p != 0 && p != 0xFFFFFFu) ++inter;
    }
  CHECK(inter > 5);

  Canvas d(80, 80, 0xFF000000u);
  d.circleAA(40.f, 40.f, 20.f, rgb(255, 255, 255));
  CHECK(d.get(40, 40) == 0xFFFFFFFFu);
  CHECK(d.get(20, 20) != 0xFFFFFFFFu);
  int interC = 0;
  for (int y = 18; y < 30; ++y)
    for (int x = 44; x < 59; ++x) {
      uint32_t p = d.get(x, y) & 0xFFFFFFu;
      if (p != 0 && p != 0xFFFFFFu) ++interC;
    }
  CHECK(interC > 0);

  const float tri[] = {10.f, 70.f, 35.f, 20.f, 60.f, 70.f};
  Canvas t(80, 80, 0xFF000000u);
  t.polygonAA(tri, 3, rgb(255, 255, 255));
  CHECK(t.get(35, 60) == 0xFFFFFFFFu);
  int interT = 0;
  for (int y = 15; y < 75; ++y)
    for (int x = 5; x < 70; ++x) {
      uint32_t p = t.get(x, y) & 0xFFFFFFu;
      if (p != 0 && p != 0xFFFFFFu) ++interT;
    }
  CHECK(interT > 5);

  Canvas o(80, 80, 0xFF000000u);
  o.roundRectStrokeAA(15.f, 15.f, 50.f, 50.f, 10.f, 2.f, rgb(255, 255, 255));
  CHECK(o.get(40, 40) == 0xFF000000u);
  CHECK((o.get(40, 16) & 0xFFFFFFu) != 0);
  CHECK(o.get(40, 14) == 0xFF000000u);
}

void testExtendedInstructions() {
  auto lui = [](int rt, uint32_t imm) { return (0x0Fu << 26) | (uint32_t(rt) << 16) | (imm & 0xFFFFu); };
  auto ori = [](int rt, int rs, uint32_t imm) { return (0x0Du << 26) | (uint32_t(rs) << 21) | (uint32_t(rt) << 16) | (imm & 0xFFFFu); };
  auto addiu = [](int rt, int rs, int imm) { return (9u << 26) | (uint32_t(rs) << 21) | (uint32_t(rt) << 16) | (uint32_t(imm) & 0xFFFFu); };
  auto swl = [](int rt, int rs, int imm) { return (0x2Au << 26) | (uint32_t(rs) << 21) | (uint32_t(rt) << 16) | (uint32_t(imm) & 0xFFFFu); };
  auto swr = [](int rt, int rs, int imm) { return (0x2Eu << 26) | (uint32_t(rs) << 21) | (uint32_t(rt) << 16) | (uint32_t(imm) & 0xFFFFu); };
  auto teq = [](int rs, int rt) { return (uint32_t(rs) << 21) | (uint32_t(rt) << 16) | 0x34u; };
  auto sys = []() { return 0x0000000Cu; };

  std::vector<uint32_t> code;
  code.push_back(lui(1, 0x1234));
  code.push_back(ori(1, 1, 0x5678));
  code.push_back(addiu(2, 0, 0x2001));
  code.push_back(swl(1, 2, 3));
  code.push_back(swr(1, 2, 0));
  code.push_back(teq(0, 1));   // different : pas de piege
  code.push_back(addiu(2, 0, 10));
  code.push_back(sys());
  gpx::Vm vm;
  std::string why;
  CHECK(vm.loadBytes(makeGame(code), &why));
  CHECK(vm.runFrame(0) && vm.exited && vm.err.empty());
  CHECK(vm.mem[0x2001] == 0x78 && vm.mem[0x2002] == 0x56 &&
        vm.mem[0x2003] == 0x34 && vm.mem[0x2004] == 0x12);

  std::vector<uint32_t> trap;
  trap.push_back(addiu(1, 0, 5));
  trap.push_back(teq(1, 1));
  trap.push_back(addiu(2, 0, 10));
  trap.push_back(sys());
  gpx::Vm vt;
  CHECK(vt.loadBytes(makeGame(trap), &why));
  CHECK(!vt.runFrame(0));
  CHECK(vt.err == "trap TEQ");

  // Version 1 : les memes ecritures non alignees restent acceptees.
  gpx::Vm v1;
  CHECK(v1.loadBytes(makeGame(code, 1), &why));
  CHECK(v1.runFrame(0) && v1.exited && v1.err.empty());
  CHECK(v1.mem[0x2001] == 0x78 && v1.mem[0x2004] == 0x12);

  // Un petit programme avec SWL/SWR ne doit pas etre refuse par gpxcc
  // (verifie indirectement par le test du jeu OPERATION AURORE plus bas).
}

void testVideoGpx() {
  gpx::VideoGpx v;
  std::string why;
  std::vector<uint8_t> bytes;
#ifdef PYXORA_SOURCE_DIR
  bytes = readBytes(std::string(PYXORA_SOURCE_DIR) + "/demos/video_demo.gpxv");
#endif
  CHECK(!bytes.empty());
  CHECK(v.loadBytes(bytes, &why));
  CHECK(v.frameCount == 30 && v.fps == 15);
  CHECK(v.decodeFrame(0));
  std::vector<uint32_t> f0 = v.fb;
  CHECK(v.decodeFrame(15));
  int diff = 0;
  for (size_t i = 0; i < v.fb.size(); ++i) if (v.fb[i] != f0[i]) ++diff;
  CHECK(diff > 1000);
  v.update(1.0);
  Canvas cv(960, 540, 0xFF000000u);
  v.draw(cv, 0, 0, 3, true, false);
  int colors = 0;
  std::vector<uint8_t> seen(256, 0);
  for (int y = 0; y < 540; y += 3)
    for (int x = 0; x < 960; x += 3) {
      uint32_t p = cv.get(x, y);
      uint8_t c = uint8_t(((p >> 16) & 0xE0) | ((p >> 11) & 0x1C) | ((p >> 6) & 0x03));
      seen[c] = 1;
    }
  for (uint8_t b : seen) colors += b;
  CHECK(colors > 8);
  CHECK(!v.loadBytes(std::vector<uint8_t>{'N', 'O', 'P', 'E'}, &why));

  gpx::VideoGpx demo;
  CHECK(demo.loadBytes(gpxvDemoVideo(), &why));
  CHECK(demo.frameCount >= 1 && demo.fps >= 1);
}

void testSceneExport() {
  g25::Scene s = g25::makeStarterScene();
  std::vector<uint8_t> gpx;
  std::string why;
  CHECK(g25::exportGpxGame(s, gpx, &why));
  CHECK(gpx.size() > 1000 && std::memcmp(gpx.data(), "GPXG", 4) == 0);
  CHECK(gpx[4] == 2 && gpx[5] == 0);
  gpx::Vm vm;
  CHECK(vm.loadBytes(gpx, &why));
  for (int f = 0; f < 120 && !vm.exited && vm.err.empty(); ++f) {
    uint32_t mask = 1024u | ((f / 30) % 2 ? 512u : 256u);
    CHECK(vm.runFrame(mask));
  }
  CHECK(vm.err.empty());
  int nonblack = 0;
  for (uint32_t p : vm.fb) if ((p & 0xFFFFFFu) != 0) ++nonblack;
  CHECK(nonblack > 5000);

  std::vector<uint8_t> xv = g25::wrapXv(gpx);
  CHECK(xv.size() == gpx.size() + 8 && std::memcmp(xv.data(), "XVG1", 4) == 0);
  std::vector<uint8_t> raw;
  CHECK(gpx::unwrapGpx(xv, raw, &why) && raw == gpx);

  g25::Scene bad;
  bad.cols = 0;
  CHECK(!g25::exportGpxGame(bad, gpx, &why));
}

void testOperationAurore() {
  std::vector<uint8_t> bytes;
#ifdef PYXORA_SOURCE_DIR
  bytes = readBytes(std::string(PYXORA_SOURCE_DIR) + "/builds/operation_aurore.gpxg");
#endif
  CHECK(bytes.size() > 1000);
  gpx::Vm vm;
  std::string why;
  CHECK(vm.loadBytes(bytes, &why));
  CHECK(vm.version == 2);
  std::vector<uint32_t> frameTitle, frameBrief, framePlay;
  for (int f = 1; f <= 760 && !vm.exited && vm.err.empty(); ++f) {
    uint32_t m = 0;
    if (f < 5) m = 0;
    else if (f < 150) m = ((f - 5) % 12 == 0) ? 1024u : 0u;
    else if (f < 160) m = 0;
    else if (f < 161) m = 1024u;
    else {
      m = 1024u;
      int seg = (f / 50) % 4;
      if (seg == 0) m |= 512u;
      else if (seg == 1) m |= 256u;
      else if (seg == 2) m |= 64u;
      else m |= 128u;
      if (f % 300 == 0) m |= 2048u;
      if (f % 700 == 0) m |= 4096u;
    }
    CHECK(vm.runFrame(m));
    if (f == 10) frameTitle = vm.fb;
    if (f == 120) frameBrief = vm.fb;
    if (f == 180) framePlay = vm.fb;
  }
  CHECK(vm.err.empty());
  CHECK(!vm.exited);
  CHECK(!frameTitle.empty() && frameTitle != frameBrief);
  CHECK(!frameBrief.empty() && frameBrief != framePlay);
  int colors = 0;
  std::vector<uint8_t> seen(256, 0);
  for (uint32_t p : framePlay) {
    seen[uint8_t(((p >> 16) & 0xE0) | ((p >> 8) & 0x1C) | (p & 3) << 6)] = 1;
  }
  for (uint8_t b : seen) colors += b;
  CHECK(colors > 12);

  // Conteneurs .xv et .zip du jeu.
  std::vector<uint8_t> raw;
  auto xv = readBytes(std::string(PYXORA_SOURCE_DIR) + "/builds/operation_aurore.xv");
  CHECK(!xv.empty() && gpx::unwrapGpx(xv, raw, &why) && raw == bytes);
  auto zip = readBytes(std::string(PYXORA_SOURCE_DIR) + "/builds/operation_aurore.zip");
  CHECK(!zip.empty() && gpx::unwrapGpx(zip, raw, &why) && raw == bytes);
  CHECK(gpx::Vm().loadBytes(zip, &why));
}

}  // namespace

namespace pyx {
std::unique_ptr<Platform> Platform::create(const char*, int, int) {
  return std::make_unique<FakePlatform>();
}
}  // namespace pyx

int main() {
  testVectorText();
  testSmoothShapes();
  testExtendedInstructions();
  testVideoGpx();
  testSceneExport();
  testOperationAurore();
  if (g_fail) {
    std::fprintf(stderr, "%d echec(s)\n", g_fail);
    return 1;
  }
  std::printf("Phase 7 : interface lisse, GPXV, export 3D et OPERATION AURORE OK\n");
  return 0;
}
