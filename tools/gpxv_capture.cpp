// Copyright (c) 2026 VIRTIX STUDIO. Tous droits reserves.
// Capture une sequence de frames d'un jeu GPXG vers une video GPXV.
// usage : gpxv_capture jeu.gpxg sortie.gpxv [--frames N] [--fps F] [--mask M] [--script fichier]
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <iostream>
#include <sstream>
#include <string>
#include <vector>
#include "pyxora_gpx.hpp"

static void put16(std::vector<uint8_t>& v, uint32_t x) { v.push_back(uint8_t(x)); v.push_back(uint8_t(x >> 8)); }
static void put32(std::vector<uint8_t>& v, uint32_t x) {
  for (int i = 0; i < 4; ++i) v.push_back(uint8_t(x >> (8 * i)));
}
static uint8_t rgb332(uint32_t p) {
  int r = int((p >> 16) & 255), g = int((p >> 8) & 255), b = int(p & 255);
  return uint8_t((((r * 7 + 127) / 255) << 5) | (((g * 7 + 127) / 255) << 2) | ((b * 3 + 127) / 255));
}
static std::vector<uint8_t> rleFrame(const std::vector<uint32_t>& fb) {
  std::vector<uint8_t> out;
  size_t n = fb.size(), i = 0;
  while (i < n) {
    uint8_t c = rgb332(fb[i]);
    size_t j = i + 1;
    while (j < n && rgb332(fb[j]) == c && j - i < 255) ++j;
    out.push_back(uint8_t(j - i));
    out.push_back(c);
    i = j;
  }
  return out;
}

int main(int argc, char** argv) {
  if (argc < 3) {
    std::cerr << "usage: gpxv_capture <jeu.gpxg> <sortie.gpxv> [--frames N] [--fps F] [--mask M] [--script fichier]\n";
    return 2;
  }
  int frames = 120, fps = 30;
  uint32_t baseMask = 0;
  std::string scriptPath;
  for (int i = 3; i < argc; ++i) {
    std::string a = argv[i];
    if (a == "--frames" && i + 1 < argc) frames = std::atoi(argv[++i]);
    else if (a == "--fps" && i + 1 < argc) fps = std::atoi(argv[++i]);
    else if (a == "--mask" && i + 1 < argc) baseMask = uint32_t(std::strtoul(argv[++i], nullptr, 0));
    else if (a == "--script" && i + 1 < argc) scriptPath = argv[++i];
  }
  std::vector<uint8_t> bytes = pyx::readBytes(argv[1]);
  gpx::Vm vm;
  std::string why;
  if (!vm.loadBytes(bytes, &why)) { std::cerr << "chargement: " << why << "\n"; return 1; }
  vm.headless = false;
  std::vector<uint32_t> script;
  if (!scriptPath.empty()) {
    std::ifstream sf(scriptPath);
    std::string line;
    while (std::getline(sf, line)) {
      if (line.empty() || line[0] == '#') continue;
      script.push_back(uint32_t(std::strtoul(line.c_str(), nullptr, 0)));
    }
  }
  std::vector<uint8_t> out = {'G', 'P', 'X', 'V'};
  put16(out, 1); put16(out, fps); put16(out, 320); put16(out, 180);
  put32(out, uint32_t(frames)); put32(out, 0);
  for (int f = 0; f < frames; ++f) {
    uint32_t mask = script.empty() ? baseMask : script[std::min<size_t>(f, script.size() - 1)];
    if (!script.empty() && f < int(script.size())) mask = script[size_t(f)];
    if (!vm.runFrame(mask) && vm.err.empty()) break;
    if (!vm.err.empty()) { std::cerr << "VM: " << vm.err << " pc=" << std::hex << vm.pc << "\n"; return 1; }
    std::vector<uint8_t> rf = rleFrame(vm.fb);
    put32(out, uint32_t(rf.size()));
    out.insert(out.end(), rf.begin(), rf.end());
    if (vm.exited) break;
  }
  std::ofstream of(argv[2], std::ios::binary);
  if (!of) { std::cerr << "ecriture impossible\n"; return 1; }
  of.write(reinterpret_cast<const char*>(out.data()), std::streamsize(out.size()));
  std::cout << "OK " << argv[2] << " : " << out.size() << " octets\n";
  return 0;
}
