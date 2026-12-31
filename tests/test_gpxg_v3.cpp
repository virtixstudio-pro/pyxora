// Copyright (c) 2026 VIRTIX STUDIO. Tous droits réservés.
// Tests sans fenetre : en-tete GPXG v3, logo bitmap, metadonnees et VM.
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <string>
#include <vector>

#include "gpx/library.hpp"
#include "pyxora_gpx.hpp"

namespace {

int g_fail = 0;
#define CHECK(c) do { if (!(c)) { std::fprintf(stderr, "ECHEC %s:%d : %s\n", __FILE__, __LINE__, #c); ++g_fail; } } while (0)

std::vector<uint8_t> minimalCode() {
  return {0x0A, 0x00, 0x02, 0x24, 0x0C, 0x00, 0x00, 0x00};  // addiu r2,r0,10 ; syscall
}

void testRoundTrip() {
  gpx::GpxgHeader h;
  h.entry = 0x1000;
  h.width = 640;
  h.height = 360;
  h.ramMb = 2048;
  h.title = "LISIERE NOIRE";
  h.author = "Atelier Virtix";
  h.logoW = 2;
  h.logoH = 2;
  h.logoRgba = {255, 0, 0, 255, 0, 255, 0, 128, 0, 0, 255, 255, 255, 255, 255, 0};
  std::vector<uint8_t> code = minimalCode();
  std::vector<uint8_t> bytes = gpx::buildGpxgV3(h, code);
  CHECK(bytes.size() > 40 + code.size());

  gpx::GpxgHeader out;
  std::string why;
  CHECK(gpx::parseGpxgHeader(bytes, out, &why));
  CHECK(out.version == 3 && out.entry == 0x1000 && out.codeSize == code.size());
  CHECK(out.width == 640 && out.height == 360 && out.ramMb == 2048);
  CHECK(out.title == "LISIERE NOIRE" && out.author == "Atelier Virtix");
  CHECK(out.logoW == 2 && out.logoH == 2 && out.hasLogo() && out.logoRgba == h.logoRgba);
  CHECK(out.codeOffset % 4 == 0);
  CHECK(std::memcmp(bytes.data() + out.codeOffset, code.data(), code.size()) == 0);

  // Resolution et RAM a 0 : valeurs automatiques par defaut.
  gpx::GpxgHeader autoH;
  autoH.width = 0;
  autoH.height = 0;
  autoH.ramMb = 0;
  std::vector<uint8_t> autoBytes = gpx::buildGpxgV3(autoH, code);
  CHECK(gpx::parseGpxgHeader(autoBytes, out, &why));
  CHECK(out.width == 320 && out.height == 180 && out.ramMb == 1);
  CHECK(out.title.empty() && out.author.empty() && !out.hasLogo());

  // Execution par la VM.
  gpx::Vm vm;
  CHECK(vm.loadBytes(bytes, &why));
  CHECK(vm.version == 3 && vm.header.width == 640 && vm.header.ramMb == 2048);
  CHECK(vm.header.title == "LISIERE NOIRE" && vm.header.hasLogo());
  CHECK(vm.runFrame(0) && vm.exited && vm.err.empty());

  // Inspection bibliotheque.
  gpx3::GameInfo info;
  CHECK(gpx3::inspectGame(bytes, "games/sans_nom.gpxg", info, &why));
  CHECK(info.kind == gpx3::GameKind::Gpxg);
  CHECK(info.title == "LISIERE NOIRE" && info.author == "Atelier Virtix");
  CHECK(info.width == 640 && info.height == 360 && info.ramMb == 2048);
  CHECK(info.hasLogo() && info.logoW == 2 && info.logoH == 2 && info.logoRgba == h.logoRgba);
}

void testLegacyCompatibility() {
  std::vector<uint8_t> code = minimalCode();
  for (uint16_t ver : {uint16_t(1), uint16_t(2)}) {
    std::vector<uint8_t> raw = {'G', 'P', 'X', 'G'};
    gpx::gpxgPut16(raw, ver);
    gpx::gpxgPut32(raw, 0x1000);
    gpx::gpxgPut32(raw, uint32_t(code.size()));
    raw.insert(raw.end(), code.begin(), code.end());
    gpx::GpxgHeader h;
    std::string why;
    CHECK(gpx::parseGpxgHeader(raw, h, &why));
    CHECK(h.version == ver && h.codeOffset == 14 && h.codeSize == code.size());
    CHECK(h.width == 320 && h.height == 180 && h.ramMb == 1 && !h.hasLogo());
    gpx::Vm vm;
    CHECK(vm.loadBytes(raw, &why));
    CHECK(vm.version == ver && vm.runFrame(0) && vm.exited && vm.err.empty());

    // Conteneur XVG1 avec un GPXG v3.
    gpx::GpxgHeader h3;
    h3.title = "XV3";
    std::vector<uint8_t> v3 = gpx::buildGpxgV3(h3, code);
    std::vector<uint8_t> xv = {'X', 'V', 'G', '1'};
    gpx::gpxgPut32(xv, uint32_t(v3.size()));
    xv.insert(xv.end(), v3.begin(), v3.end());
    gpx::Vm vx;
    CHECK(vx.loadBytes(xv, &why));
    CHECK(vx.version == 3 && vx.header.title == "XV3");
    gpx3::GameInfo xi;
    CHECK(gpx3::inspectGame(xv, "jeu.xv", xi, &why));
    CHECK(xi.title == "XV3" && xi.kind == gpx3::GameKind::Gpxg);
  }
}

void testRejects() {
  gpx::GpxgHeader h;
  h.title = "Test";
  std::vector<uint8_t> base = gpx::buildGpxgV3(h, minimalCode());
  gpx::GpxgHeader out;
  std::string why;

  std::vector<uint8_t> trunc(base.begin(), base.begin() + 39);
  CHECK(!gpx::parseGpxgHeader(trunc, out, &why));
  CHECK(!gpx::parseGpxgHeader(std::vector<uint8_t>{'G', 'P', 'X', 'G'}, out, &why));

  std::vector<uint8_t> badVer = base;
  badVer[4] = 9;
  CHECK(!gpx::parseGpxgHeader(badVer, out, &why));

  // Modifie logoH sans logoW : cas invalide.
  std::vector<uint8_t> mismatch = base;
  mismatch[26] = 2;
  CHECK(!gpx::parseGpxgHeader(mismatch, out, &why));

  std::vector<uint8_t> badRes = base;
  badRes[14] = 4;  // largeur non nulle, hauteur nulle
  badRes[16] = 0;
  badRes[17] = 0;
  CHECK(!gpx::parseGpxgHeader(badRes, out, &why));

  std::vector<uint8_t> badReserved = base;
  badReserved[36] = 1;
  CHECK(!gpx::parseGpxgHeader(badReserved, out, &why));

  std::vector<uint8_t> badSize = base;
  uint32_t huge = 0x100000;
  for (int i = 0; i < 4; ++i) badSize[10 + i] = uint8_t(huge >> (8 * i));
  CHECK(!gpx::parseGpxgHeader(badSize, out, &why));

  gpx::Vm vm;
  CHECK(!vm.loadBytes(trunc, &why));
  CHECK(!vm.loadBytes(mismatch, &why));
}

}  // namespace

int main() {
  testRoundTrip();
  testLegacyCompatibility();
  testRejects();
  if (g_fail) {
    std::fprintf(stderr, "%d echec(s)\n", g_fail);
    return 1;
  }
  std::printf("GPXG v3 : en-tete, logo bitmap, resolution, RAM et VM OK\n");
  return 0;
}
