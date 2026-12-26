// Copyright (c) 2026 VIRTIX STUDIO. Tous droits reserves.
// Outil CLI : convertit un niveau .gpx25 en jeu GPXG / XV / ZIP stocke.
#include <cstdio>
#include <fstream>
#include <iostream>
#include <sstream>
#include <vector>
#include "pyxora_gpx25_export.hpp"

static bool writeAll(const std::string& path, const std::vector<uint8_t>& d) {
  std::ofstream f(path, std::ios::binary);
  if (!f) return false;
  f.write(reinterpret_cast<const char*>(d.data()), std::streamsize(d.size()));
  return bool(f);
}
static uint32_t crc32(const std::vector<uint8_t>& d) {
  uint32_t c = 0xFFFFFFFFu;
  for (uint8_t b : d) {
    c ^= b;
    for (int k = 0; k < 8; ++k) c = (c & 1) ? (0xEDB88320u ^ (c >> 1)) : (c >> 1);
  }
  return ~c;
}
static void le16(std::vector<uint8_t>& v, uint32_t x) { v.push_back(uint8_t(x)); v.push_back(uint8_t(x >> 8)); }
static void le32(std::vector<uint8_t>& v, uint32_t x) {
  for (int i = 0; i < 4; ++i) v.push_back(uint8_t(x >> (8 * i)));
}
static std::vector<uint8_t> zipStored(const std::string& name, const std::vector<uint8_t>& d) {
  std::vector<uint8_t> z;
  uint32_t crc = crc32(d), n = uint32_t(d.size());
  le32(z, 0x04034b50u); le16(z, 20); le16(z, 0); le16(z, 0); le16(z, 0); le16(z, 0);
  le32(z, crc); le32(z, n); le32(z, n); le16(z, uint32_t(name.size())); le16(z, 0);
  z.insert(z.end(), name.begin(), name.end());
  z.insert(z.end(), d.begin(), d.end());
  uint32_t cdOff = uint32_t(z.size());
  le32(z, 0x02014b50u); le16(z, 20); le16(z, 20); le16(z, 0); le16(z, 0); le16(z, 0); le16(z, 0);
  le32(z, crc); le32(z, n); le32(z, n); le16(z, uint32_t(name.size())); le16(z, 0); le16(z, 0);
  le16(z, 0); le16(z, 0); le32(z, 0); le32(z, 0);
  z.insert(z.end(), name.begin(), name.end());
  uint32_t cdSize = uint32_t(z.size()) - cdOff;
  le32(z, 0x06054b50u); le16(z, 0); le16(z, 0); le16(z, 1); le16(z, 1);
  le32(z, cdSize); le32(z, cdOff); le16(z, 0);
  return z;
}

int main(int argc, char** argv) {
  if (argc < 3) {
    std::cerr << "usage: gpx25_export <niveau.gpx25> <sortie_sans_extension> [--xv] [--zip]\n";
    return 2;
  }
  std::ifstream f(argv[1]);
  if (!f) { std::cerr << "lecture impossible\n"; return 1; }
  std::stringstream ss; ss << f.rdbuf();
  pyx::g25::Scene s;
  if (!pyx::g25::parse(ss.str(), s)) { std::cerr << "fichier gpx25 invalide\n"; return 1; }
  std::vector<uint8_t> g;
  std::string why;
  if (!pyx::g25::exportGpxGame(s, g, &why)) { std::cerr << "export: " << why << "\n"; return 1; }
  std::string base = argv[2];
  if (!writeAll(base + ".gpxg", g)) { std::cerr << "ecriture impossible\n"; return 1; }
  bool xv = false, zip = false;
  for (int i = 3; i < argc; ++i) {
    if (std::string(argv[i]) == "--xv") xv = true;
    if (std::string(argv[i]) == "--zip") zip = true;
  }
  if (xv) writeAll(base + ".xv", pyx::g25::wrapXv(g));
  if (zip) writeAll(base + ".zip", zipStored("niveau.gpxg", g));
  std::cout << "OK " << base << ".gpxg (" << g.size() << " octets)\n";
  return 0;
}
