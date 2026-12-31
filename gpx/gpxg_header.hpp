// Copyright (c) 2026 VIRTIX STUDIO. Tous droits réservés.
// En-tete GPXG v1 a v3 : code, metadonnees, logo bitmap, resolution et RAM.
#pragma once

#include <algorithm>
#include <cstdint>
#include <cstring>
#include <string>
#include <vector>

namespace gpx {

constexpr uint32_t kGpxgBase = 0x1000;
constexpr uint32_t kGpxgV3Header = 40;
constexpr uint32_t kGpxgMaxSide = 4096;
constexpr uint32_t kGpxgMaxLogo = 512;
constexpr uint32_t kGpxgMaxText = 4096;

struct GpxgHeader {
  uint16_t version = 1;
  uint32_t entry = kGpxgBase;
  uint32_t codeSize = 0;
  uint32_t codeOffset = 14;
  uint16_t width = 320;
  uint16_t height = 180;
  uint32_t ramMb = 1;
  std::string title;
  std::string author;
  uint16_t logoW = 0;
  uint16_t logoH = 0;
  std::vector<uint8_t> logoRgba;
  bool hasLogo() const { return logoW > 0 && logoH > 0 && logoRgba.size() == size_t(logoW) * logoH * 4; }
};

inline uint16_t gpxgRd16(const uint8_t* p) {
  return uint16_t(p[0]) | (uint16_t(p[1]) << 8);
}
inline uint32_t gpxgRd32(const uint8_t* p) {
  return uint32_t(p[0]) | (uint32_t(p[1]) << 8) | (uint32_t(p[2]) << 16) | (uint32_t(p[3]) << 24);
}

inline void gpxgPut16(std::vector<uint8_t>& o, uint16_t v) {
  o.push_back(uint8_t(v));
  o.push_back(uint8_t(v >> 8));
}
inline void gpxgPut32(std::vector<uint8_t>& o, uint32_t v) {
  for (int i = 0; i < 4; ++i) o.push_back(uint8_t(v >> (8 * i)));
}

// Serialise un GPXG v3 complet (en-tete, textes, logo RGBA, code aligne).
inline std::vector<uint8_t> buildGpxgV3(const GpxgHeader& h, const std::vector<uint8_t>& code) {
  std::vector<uint8_t> o = {'G', 'P', 'X', 'G'};
  gpxgPut16(o, 3);
  gpxgPut32(o, h.entry);
  gpxgPut32(o, uint32_t(code.size()));
  gpxgPut16(o, h.width);
  gpxgPut16(o, h.height);
  gpxgPut32(o, h.ramMb);
  gpxgPut16(o, uint16_t(h.title.size()));
  gpxgPut16(o, uint16_t(h.author.size()));
  gpxgPut16(o, h.logoW);
  gpxgPut16(o, h.logoH);
  gpxgPut32(o, uint32_t(h.logoRgba.size()));
  gpxgPut16(o, 0);  // format 0 : RVBA 8888
  gpxgPut32(o, 0);
  o.insert(o.end(), h.title.begin(), h.title.end());
  o.insert(o.end(), h.author.begin(), h.author.end());
  o.insert(o.end(), h.logoRgba.begin(), h.logoRgba.end());
  while (o.size() % 4) o.push_back(0);
  o.insert(o.end(), code.begin(), code.end());
  return o;
}

// Lit l'en-tete brut (v1/v2 : 14 octets, v3 : 40 octets + sections alignees).
inline bool parseGpxgHeader(const std::vector<uint8_t>& raw, GpxgHeader& out, std::string* why = nullptr) {
  auto fail = [&](const char* m) {
    if (why) *why = m;
    return false;
  };
  out = GpxgHeader();
  if (raw.size() < 14 || std::memcmp(raw.data(), "GPXG", 4) != 0) return fail("EN-TETE GPXG TRONQUE");
  uint16_t ver = gpxgRd16(raw.data() + 4);
  if (ver != 1 && ver != 2 && ver != 3) return fail("VERSION GPXG NON GEREE");
  out.version = ver;
  out.entry = gpxgRd32(raw.data() + 6);
  out.codeSize = gpxgRd32(raw.data() + 10);
  out.codeOffset = 14;
  if (out.entry < kGpxgBase || out.codeSize == 0) return fail("EN-TETE GPXG INVALIDE");
  if (ver == 3) {
    if (out.codeSize % 4) return fail("EN-TETE GPXG INVALIDE");
    if (raw.size() < kGpxgV3Header) return fail("EN-TETE GPXG V3 TRONQUE");
    uint16_t w = gpxgRd16(raw.data() + 14);
    uint16_t h = gpxgRd16(raw.data() + 16);
    uint32_t ram = gpxgRd32(raw.data() + 18);
    uint16_t titleLen = gpxgRd16(raw.data() + 22);
    uint16_t authorLen = gpxgRd16(raw.data() + 24);
    uint16_t lw = gpxgRd16(raw.data() + 26);
    uint16_t lh = gpxgRd16(raw.data() + 28);
    uint32_t logoLen = gpxgRd32(raw.data() + 30);
    uint16_t logoFmt = gpxgRd16(raw.data() + 34);
    uint32_t reserved = gpxgRd32(raw.data() + 36);
    if ((w == 0) != (h == 0)) return fail("RESOLUTION GPXG V3 INVALIDE");
    if (w > kGpxgMaxSide || h > kGpxgMaxSide) return fail("RESOLUTION GPXG V3 HORS LIMITES");
    if (reserved != 0 || ram > 65536) return fail("EN-TETE GPXG V3 INVALIDE");
    if (titleLen > kGpxgMaxText || authorLen > kGpxgMaxText) return fail("TEXTES GPXG V3 TROP LONGS");
    if ((lw == 0) != (lh == 0)) return fail("LOGO GPXG V3 INVALIDE");
    if (lw > kGpxgMaxLogo || lh > kGpxgMaxLogo) return fail("LOGO GPXG V3 TROP GRAND");
    if (logoFmt != 0) return fail("FORMAT LOGO GPXG INCONNU");
    if (lw > 0 && logoLen != uint32_t(lw) * uint32_t(lh) * 4u) return fail("LOGO GPXG V3 INVALIDE");
    if (lw == 0 && logoLen != 0) return fail("LOGO GPXG V3 INVALIDE");
    uint64_t head = uint64_t(kGpxgV3Header) + titleLen + authorLen + logoLen;
    uint64_t codeOff = (head + 3u) & ~uint64_t(3u);
    if (codeOff + out.codeSize > raw.size()) return fail("EN-TETE GPXG V3 TRONQUE");
    if (out.entry < kGpxgBase || out.entry >= kGpxgBase + out.codeSize) return fail("ADRESSE ENTREE GPXG INVALIDE");
    out.width = w ? w : 320;
    out.height = h ? h : 180;
    out.ramMb = ram ? ram : 1;
    size_t p = kGpxgV3Header;
    out.title.assign(reinterpret_cast<const char*>(raw.data() + p), titleLen);
    p += titleLen;
    out.author.assign(reinterpret_cast<const char*>(raw.data() + p), authorLen);
    p += authorLen;
    if (logoLen) out.logoRgba.assign(raw.begin() + long(p), raw.begin() + long(p + logoLen));
    out.logoW = lw;
    out.logoH = lh;
    out.codeOffset = uint32_t(codeOff);
    return true;
  }
  if (uint64_t(14) + out.codeSize > raw.size()) return fail("EN-TETE GPXG TRONQUE");
  if (out.entry < kGpxgBase || out.entry >= kGpxgBase + out.codeSize) return fail("ADRESSE ENTREE GPXG INVALIDE");
  return true;
}

}  // namespace gpx
