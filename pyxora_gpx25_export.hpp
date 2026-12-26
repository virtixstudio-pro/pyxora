// Copyright (c) 2026 VIRTIX STUDIO. Tous droits reserves.
// Export d'une scene 3D (.gpx25) en jeu GPXG jouable : moteur precompile
// + donnees du niveau (grille, objets, nom) ajoutees apres le code.
#pragma once
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <string>
#include <vector>

#include "gpx25_template.hpp"
#include "pyxora25.hpp"

namespace pyx {
namespace g25 {

inline void put32(std::vector<uint8_t>& v, uint32_t x) {
  v.push_back(uint8_t(x));
  v.push_back(uint8_t(x >> 8));
  v.push_back(uint8_t(x >> 16));
  v.push_back(uint8_t(x >> 24));
}

// Construit les octets d'un GPXG version 2 jouable representant la scene.
inline bool exportGpxGame(const Scene& s, std::vector<uint8_t>& out, std::string* why = nullptr) {
  if (s.cols < 1 || s.rows < 1 || s.cols > MAX_COLS || s.rows > MAX_ROWS) {
    if (why) *why = "TAILLE DE SCENE INVALIDE";
    return false;
  }
  if (s.objs.size() > 1024) {
    if (why) *why = "TROP D'OBJETS";
    return false;
  }
  int count = int(s.objs.size());
  int tl = std::clamp(int(std::lround(s.timeLimit)), 10, 600);
  std::string name = cleanName(s.name);
  std::vector<uint8_t> data;
  put32(data, uint32_t(s.cols));
  put32(data, uint32_t(s.rows));
  put32(data, uint32_t(std::clamp(s.mode, 0, MODE_COUNT - 1)));
  put32(data, uint32_t(tl));
  put32(data, uint32_t(count));
  put32(data, uint32_t(name.size()));
  uint8_t kinds[1024] = {}, heights[1024] = {};
  for (int r = 0; r < s.rows; ++r)
    for (int c = 0; c < s.cols; ++c) {
      int i = r * s.cols + c;
      kinds[i] = uint8_t(std::clamp(s.kindAt(c, r), 0, TILE_COUNT - 1));
      heights[i] = uint8_t(std::clamp(s.heightAt(c, r), 0, MAX_H));
    }
  data.insert(data.end(), kinds, kinds + 1024);
  data.insert(data.end(), heights, heights + 1024);
  for (const auto& o : s.objs) {
    put32(data, uint32_t(std::clamp(o.type, 0, OBJ_COUNT - 1)));
    int x = int(std::lround(o.x * 256.f));
    int y = int(std::lround(o.y * 256.f));
    x = std::clamp(x, 0, s.cols * 256);
    y = std::clamp(y, 0, s.rows * 256);
    put32(data, uint32_t(x));
    put32(data, uint32_t(y));
  }
  for (char c : name) data.push_back(uint8_t(c));
  data.push_back(0);
  while (data.size() % 4) data.push_back(0);

  uint32_t codeSize = TPL_SIZE;
  uint32_t sceneAddr = 0x1000u + codeSize;
  std::vector<uint8_t> code(TPL_CODE, TPL_CODE + TPL_SIZE);
  if (TPL_SLOT + 4 > code.size()) {
    if (why) *why = "MODELE GPX CORROMPU";
    return false;
  }
  code[TPL_SLOT + 0] = uint8_t(sceneAddr);
  code[TPL_SLOT + 1] = uint8_t(sceneAddr >> 8);
  code[TPL_SLOT + 2] = uint8_t(sceneAddr >> 16);
  code[TPL_SLOT + 3] = uint8_t(sceneAddr >> 24);
  uint32_t total = codeSize + uint32_t(data.size());
  if (total > 768u * 1024u || total % 4) {
    if (why) *why = "DONNEES TROP VOLUMINEUSES";
    return false;
  }
  out.clear();
  out.reserve(14 + total);
  out.push_back('G'); out.push_back('P'); out.push_back('X'); out.push_back('G');
  out.push_back(2); out.push_back(0);
  put32(out, 0x1000u);
  put32(out, total);
  out.insert(out.end(), code.begin(), code.end());
  out.insert(out.end(), data.begin(), data.end());
  return true;
}

inline std::vector<uint8_t> wrapXv(const std::vector<uint8_t>& gpxg) {
  std::vector<uint8_t> out = {'X', 'V', 'G', '1'};
  put32(out, uint32_t(gpxg.size()));
  out.insert(out.end(), gpxg.begin(), gpxg.end());
  return out;
}

}  // namespace g25
}  // namespace pyx
