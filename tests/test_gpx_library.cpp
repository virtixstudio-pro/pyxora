// Copyright (c) 2026 VIRTIX STUDIO. Tous droits reserves.
// Tests sans fenetre : inspection bibliotheque, metadonnees et ressources GPX3.
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <string>
#include <vector>

#include "gpx/compiler.hpp"
#include "gpx/library.hpp"

using namespace gpx3;

namespace {

int g_fail = 0;
#define CHECK(c) do { if (!(c)) { std::fprintf(stderr, "ECHEC %s:%d : %s\n", __FILE__, __LINE__, #c); ++g_fail; } } while (0)

std::vector<uint8_t> pngHeader(int w, int h) {
  std::vector<uint8_t> p = {0x89, 'P', 'N', 'G', 0x0D, 0x0A, 0x1A, 0x0A, 0, 0, 0, 13,
                            'I', 'H', 'D', 'R'};
  auto be32 = [&](uint32_t v) {
    p.push_back(uint8_t(v >> 24)); p.push_back(uint8_t(v >> 16));
    p.push_back(uint8_t(v >> 8)); p.push_back(uint8_t(v));
  };
  be32(uint32_t(w)); be32(uint32_t(h));
  p.insert(p.end(), {8, 6, 0, 0, 0, 0, 0, 0});
  return p;
}

void testInspect() {
  GameInfo info;
  std::string why;
  CHECK(!inspectGame({'N', 'O', 'P', 'E'}, "x.gpx", info, &why));
  CHECK(why.find("inconnu") != std::string::npos);

  Program p;
  std::vector<Diagnostic> d;
  CHECK(compileSource("fn main() -> int { clear(0,0,0); frame(); return 0; }\n", "x.gpx", p, d));
  p.metadata = {{"title", "Les Ombres"}, {"author", "Atelier GPX"},
                {"version", "2.1"}, {"description", "Aventure en 3 chapitres"},
                {"category", "aventure"}, {"cover", "cover"}, {"logo", "logo"}};
  Asset cover;
  cover.name = "cover";
  cover.kind = AssetKind::Png;
  cover.width = 16; cover.height = 9;
  cover.data = pngHeader(16, 9);
  Asset logo;
  logo.name = "logo";
  logo.kind = AssetKind::Png;
  logo.width = 32; logo.height = 8;
  logo.data = pngHeader(32, 8);
  p.assets = {cover, logo};
  std::vector<uint8_t> bytes;
  CHECK(serializeProgram(p, bytes, &why));

  CHECK(inspectGame(bytes, "games/ombres.gpx3", info, &why));
  CHECK(info.kind == GameKind::Gpx3);
  CHECK(info.title == "Les Ombres" && info.author == "Atelier GPX");
  CHECK(info.version == "2.1" && info.category == "aventure");
  CHECK(info.description == "Aventure en 3 chapitres");
  CHECK(info.coverName == "cover" && info.hasCover() && info.coverPng == cover.data);
  CHECK(info.logoName == "logo" && info.hasLogo() && info.logoPng == logo.data);

  // Programme GPX3 sans metadonnees : repli sur le nom de fichier.
  Program plain;
  CHECK(compileSource("fn main() -> int { frame(); return 0; }\n", "y.gpx", plain, d));
  std::vector<uint8_t> pb;
  CHECK(serializeProgram(plain, pb, &why));
  CHECK(inspectGame(pb, "dossier/mon_jeu.gpx3", info, &why));
  CHECK(info.title == "mon_jeu" && info.category == "GENERAL");
  CHECK(!info.hasCover() && !info.hasLogo());

  // Format video et GPXG classique.
  std::vector<uint8_t> vid = {'G', 'P', 'X', 'V', 1, 2, 3, 4};
  CHECK(inspectGame(vid, "intro.gpxv", info, &why));
  CHECK(info.kind == GameKind::Video && info.title == "intro");
  std::vector<uint8_t> g1 = {'G', 'P', 'X', 'G', 0, 0};
  CHECK(inspectGame(g1, "vieux.gpxg", info, &why));
  CHECK(info.kind == GameKind::Gpxg && info.title == "vieux");

  // GPX3 corrompu refuse proprement.
  std::vector<uint8_t> bad = pb;
  bad.back() ^= 0x55;
  CHECK(!inspectGame(bad, "bad.gpx3", info, &why));
  CHECK(why.find("controle") != std::string::npos);
  CHECK(detectGameKind({'G', 'P', 'X', '2'}) == GameKind::Unknown);
  CHECK(formatPlayTime(3720) == "1H02" && formatPlayTime(300) == "5MIN");
}

}  // namespace

int main() {
  testInspect();
  if (g_fail) {
    std::fprintf(stderr, "%d echec(s)\n", g_fail);
    return 1;
  }
  std::printf("GPX Bibliotheque : formats, metadonnees et pochettes OK\n");
  return 0;
}
