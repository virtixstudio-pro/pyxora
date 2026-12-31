// Copyright (c) 2026 VIRTIX STUDIO. Tous droits reserves.
// Inspection de la bibliotheque GPX Game : formats, metadonnees et pochettes.
#pragma once

#include <cstdint>
#include <cstring>
#include <string>
#include <vector>

#include "gpx/format.hpp"
#include "gpx/gpxg_header.hpp"

namespace gpx3 {

enum class GameKind { Unknown = 0, Gpxg = 1, Video = 2, Gpx3 = 3 };

struct GameInfo {
  GameKind kind = GameKind::Unknown;
  std::string title;
  std::string author;
  std::string version;
  std::string description;
  std::string category;
  std::string coverName;
  std::string logoName;
  std::vector<uint8_t> coverPng;
  std::vector<uint8_t> logoPng;
  std::vector<uint8_t> logoRgba;
  uint16_t width = 320;
  uint16_t height = 180;
  uint16_t logoW = 0;
  uint16_t logoH = 0;
  uint32_t ramMb = 1;
  bool hasCover() const { return !coverPng.empty(); }
  bool hasLogo() const { return !logoPng.empty() || !logoRgba.empty(); }
};

inline bool isPngBytes(const std::vector<uint8_t>& data) {
  static const uint8_t sig[8] = {0x89, 'P', 'N', 'G', 0x0D, 0x0A, 0x1A, 0x0A};
  return data.size() >= 24 && std::memcmp(data.data(), sig, 8) == 0;
}

inline GameKind detectGameKind(const std::vector<uint8_t>& bytes) {
  if (bytes.size() < 4) return GameKind::Unknown;
  if (std::memcmp(bytes.data(), "GPX3", 4) == 0) return GameKind::Gpx3;
  if (std::memcmp(bytes.data(), "GPXV", 4) == 0) return GameKind::Video;
  if (std::memcmp(bytes.data(), "GPXG", 4) == 0 || std::memcmp(bytes.data(), "XVG1", 4) == 0)
    return GameKind::Gpxg;
  return GameKind::Unknown;
}

inline std::string baseName(const std::string& path) {
  size_t slash = path.find_last_of("/\\");
  std::string n = slash == std::string::npos ? path : path.substr(slash + 1);
  size_t dot = n.rfind('.');
  if (dot != std::string::npos && dot > 0) n = n.substr(0, dot);
  return n;
}

inline bool inspectGame(const std::vector<uint8_t>& bytes, const std::string& fileName,
                        GameInfo& out, std::string* err = nullptr) {
  out = GameInfo();
  out.kind = detectGameKind(bytes);
  if (out.kind == GameKind::Unknown) {
    if (err) *err = "format GPX inconnu";
    return false;
  }
  out.title = baseName(fileName);
  if (out.kind == GameKind::Gpxg) {
    // Conteneur XVG1 : inspecte le GPXG encapsule pour ses metadonnees v3.
    std::vector<uint8_t> sub;
    const std::vector<uint8_t>* raw = &bytes;
    if (bytes.size() >= 8 && std::memcmp(bytes.data(), "XVG1", 4) == 0) {
      uint32_t sz = gpx::gpxgRd32(bytes.data() + 4);
      if (sz > 0 && size_t(sz) <= bytes.size() - 8 &&
          std::memcmp(bytes.data() + 8, "GPXG", 4) == 0) {
        sub.assign(bytes.begin() + 8, bytes.begin() + 8 + long(sz));
        raw = &sub;
      }
    }
    uint16_t ver = raw->size() >= 6 ? gpx::gpxgRd16(raw->data() + 4) : 0;
    if (ver == 3) {
      gpx::GpxgHeader h;
      std::string why;
      if (!gpx::parseGpxgHeader(*raw, h, &why)) {
        if (err) *err = why;
        return false;
      }
      if (!h.title.empty()) out.title = h.title;
      out.author = h.author;
      out.width = h.width;
      out.height = h.height;
      out.ramMb = h.ramMb;
      out.logoW = h.logoW;
      out.logoH = h.logoH;
      out.logoRgba = h.logoRgba;
    }
  } else if (out.kind == GameKind::Gpx3) {
    Program prog;
    std::string why;
    if (!parseProgram(bytes, prog, &why)) {
      if (err) *err = why;
      return false;
    }
    auto take = [&](const char* key, std::string& dst) {
      std::string v = prog.meta(key);
      if (!v.empty()) dst = v;
    };
    take("title", out.title);
    take("author", out.author);
    take("version", out.version);
    take("description", out.description);
    take("category", out.category);
    out.coverName = prog.meta("cover");
    out.logoName = prog.meta("logo");
    if (!out.coverName.empty()) {
      if (const Asset* a = prog.findAsset(out.coverName))
        if (a->kind == AssetKind::Png && isPngBytes(a->data)) out.coverPng = a->data;
    }
    if (!out.logoName.empty()) {
      if (const Asset* a = prog.findAsset(out.logoName))
        if (a->kind == AssetKind::Png && isPngBytes(a->data)) out.logoPng = a->data;
    }
  }
  if (out.title.empty()) out.title = "JEU";
  if (out.category.empty()) out.category = "GENERAL";
  return true;
}

inline std::string formatPlayTime(int64_t seconds) {
  if (seconds < 0) seconds = 0;
  int h = int(seconds / 3600);
  int m = int((seconds % 3600) / 60);
  char buf[32];
  if (h > 0)
    std::snprintf(buf, sizeof buf, "%dH%02d", h, m);
  else
    std::snprintf(buf, sizeof buf, "%dMIN", m);
  return buf;
}

}  // namespace gpx3
