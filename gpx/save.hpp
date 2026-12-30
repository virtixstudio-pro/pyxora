// Copyright (c) 2026 VIRTIX STUDIO. Tous droits reserves.
// Sauvegardes GPX Game : en-tete verifie, miniature, date, identifiant et donnees.
#pragma once

#include <algorithm>
#include <cstdint>
#include <cstring>
#include <functional>
#include <string>
#include <vector>

#include "gpx/core.hpp"

namespace gpx3 {

constexpr uint32_t kSaveFormatVersion = 1;
constexpr size_t kSaveHeaderSize = 48;
constexpr uint32_t kMaxSavePayload = 8u * 1024u * 1024u;
constexpr size_t kMaxSaveFile = size_t(kMaxSavePayload) + 128u + 320u * 180u * 2u;

enum class SaveKind : uint16_t { Manual = 0, Auto = 1 };

struct SaveSlot {
  uint32_t dataVersion = 1;
  SaveKind kind = SaveKind::Manual;
  uint32_t slot = 1;
  int64_t timestamp = 0;
  uint64_t uniqueId = 0;
  std::string name;
  uint16_t thumbW = 0;
  uint16_t thumbH = 0;
  std::vector<uint16_t> thumb;  // RGB565, largeur x hauteur
  std::vector<uint8_t> payload;
};

inline uint32_t saveChecksum(const std::vector<uint8_t>& bytes) {
  uint32_t h = 2166136261u;
  auto feed = [&](const uint8_t* p, size_t n) {
    for (size_t i = 0; i < n; ++i) h = (h ^ p[i]) * 16777619u;
  };
  feed(bytes.data(), 44);
  feed(bytes.data() + kSaveHeaderSize, bytes.size() - kSaveHeaderSize);
  return h;
}

inline bool validateSaveSlot(const SaveSlot& s, std::string* err) {
  auto fail = [&](const std::string& m) {
    if (err) *err = m;
    return false;
  };
  if (s.dataVersion == 0) return fail("version de donnees invalide");
  if (s.uniqueId == 0) return fail("identifiant de sauvegarde invalide");
  if (s.name.empty() || s.name.size() > 128) return fail("nom de sauvegarde invalide");
  for (char c : s.name)
    if (c == '\0' || c == '\n' || c == '\r') return fail("nom de sauvegarde invalide");
  if (s.kind == SaveKind::Auto) {
    if (s.slot != 0) return fail("emplacement auto invalide");
  } else if (s.kind == SaveKind::Manual) {
    if (s.slot == 0 || s.slot > 99) return fail("emplacement manuel invalide");
  } else {
    return fail("type de sauvegarde inconnu");
  }
  if (s.payload.empty()) return fail("sauvegarde vide");
  if (s.payload.size() > kMaxSavePayload) return fail("donnees de sauvegarde trop volumineuses");
  if (s.thumb.empty()) {
    if (s.thumbW != 0 || s.thumbH != 0) return fail("miniature incoherente");
  } else {
    if (s.thumbW == 0 || s.thumbH == 0 || s.thumbW > 320 || s.thumbH > 180)
      return fail("dimensions de miniature invalides");
    if (s.thumb.size() != size_t(s.thumbW) * s.thumbH)
      return fail("taille de miniature incoherente");
  }
  size_t total = kSaveHeaderSize + s.name.size() + s.thumb.size() * 2 + s.payload.size();
  if (total > kMaxSaveFile) return fail("fichier de sauvegarde trop volumineux");
  return true;
}

inline bool serializeSave(const SaveSlot& s, std::vector<uint8_t>& out, std::string* err) {
  if (!validateSaveSlot(s, err)) return false;
  size_t total = kSaveHeaderSize + s.name.size() + s.thumb.size() * 2 + s.payload.size();
  out.assign(total, 0);
  std::memcpy(out.data(), "GPXS", 4);
  auto w16 = [&](size_t at, uint16_t v) {
    out[at] = uint8_t(v);
    out[at + 1] = uint8_t(v >> 8);
  };
  auto w32 = [&](size_t at, uint32_t v) {
    out[at] = uint8_t(v);
    out[at + 1] = uint8_t(v >> 8);
    out[at + 2] = uint8_t(v >> 16);
    out[at + 3] = uint8_t(v >> 24);
  };
  auto w64 = [&](size_t at, uint64_t v) {
    for (int i = 0; i < 8; ++i) out[at + size_t(i)] = uint8_t(v >> (8 * i));
  };
  w16(4, uint16_t(kSaveFormatVersion));
  w16(6, uint16_t(s.kind));
  w32(8, s.dataVersion);
  w32(12, s.slot);
  w64(16, uint64_t(s.timestamp));
  w64(24, s.uniqueId);
  w32(32, uint32_t(s.payload.size()));
  w16(36, s.thumbW);
  w16(38, s.thumbH);
  w16(40, uint16_t(s.name.size()));
  w16(42, 0);
  size_t p = kSaveHeaderSize;
  std::memcpy(out.data() + p, s.name.data(), s.name.size());
  p += s.name.size();
  for (uint16_t px : s.thumb) {
    w16(p, px);
    p += 2;
  }
  if (!s.payload.empty()) std::memcpy(out.data() + p, s.payload.data(), s.payload.size());
  w32(44, saveChecksum(out));
  return true;
}

inline bool parseSave(const std::vector<uint8_t>& bytes, SaveSlot& out, std::string* err) {
  auto fail = [&](const std::string& m) {
    if (err) *err = m;
    return false;
  };
  out = SaveSlot();
  if (bytes.size() < kSaveHeaderSize) return fail("sauvegarde tronquee");
  if (bytes.size() > kMaxSaveFile) return fail("sauvegarde trop volumineuse");
  if (std::memcmp(bytes.data(), "GPXS", 4) != 0) return fail("signature de sauvegarde absente");
  auto r16 = [&](size_t at) { return uint16_t(bytes[at]) | uint16_t(uint16_t(bytes[at + 1]) << 8); };
  auto r32 = [&](size_t at) {
    return uint32_t(bytes[at]) | (uint32_t(bytes[at + 1]) << 8) |
           (uint32_t(bytes[at + 2]) << 16) | (uint32_t(bytes[at + 3]) << 24);
  };
  auto r64 = [&](size_t at) {
    uint64_t v = 0;
    for (int i = 0; i < 8; ++i) v |= uint64_t(bytes[at + size_t(i)]) << (8 * i);
    return v;
  };
  uint32_t version = r16(4);
  if (version != kSaveFormatVersion) return fail("version de sauvegarde non geree");
  out.kind = SaveKind(r16(6));
  if (out.kind != SaveKind::Manual && out.kind != SaveKind::Auto)
    return fail("type de sauvegarde inconnu");
  if (r16(42) != 0) return fail("drapeaux de sauvegarde non geres");
  out.dataVersion = r32(8);
  out.slot = r32(12);
  out.timestamp = int64_t(r64(16));
  out.uniqueId = r64(24);
  uint32_t payloadSize = r32(32);
  out.thumbW = r16(36);
  out.thumbH = r16(38);
  uint32_t nameLen = r16(40);
  if (nameLen == 0 || nameLen > 128) return fail("nom de sauvegarde invalide");
  if (out.thumbW > 320 || out.thumbH > 180) return fail("dimensions de miniature invalides");
  if ((out.thumbW == 0) != (out.thumbH == 0)) return fail("miniature incoherente");
  if (payloadSize == 0 || payloadSize > kMaxSavePayload)
    return fail("taille de donnees de sauvegarde invalide");
  uint64_t thumbBytes = uint64_t(out.thumbW) * out.thumbH * 2u;
  uint64_t expected = uint64_t(kSaveHeaderSize) + nameLen + thumbBytes + payloadSize;
  if (expected != bytes.size()) return fail("taille de sauvegarde incoherente");
  if (saveChecksum(bytes) != r32(44)) return fail("somme de controle de sauvegarde invalide");

  size_t p = kSaveHeaderSize;
  out.name.assign(reinterpret_cast<const char*>(bytes.data() + p), nameLen);
  p += nameLen;
  out.thumb.reserve(size_t(out.thumbW) * out.thumbH);
  for (uint32_t i = 0; i < uint32_t(out.thumbW) * out.thumbH; ++i) {
    out.thumb.push_back(r16(p));
    p += 2;
  }
  out.payload.assign(bytes.data() + p, bytes.data() + p + payloadSize);
  return validateSaveSlot(out, err);
}

inline std::vector<uint16_t> makeThumbnail(const uint32_t* fb, int fw, int fh, int tw = 80,
                                           int th = 45) {
  std::vector<uint16_t> out;
  if (!fb || fw <= 0 || fh <= 0 || tw <= 0 || th <= 0) return out;
  out.resize(size_t(tw) * th);
  for (int y = 0; y < th; ++y) {
    int y0 = y * fh / th, y1 = std::max(y0 + 1, (y + 1) * fh / th);
    for (int x = 0; x < tw; ++x) {
      int x0 = x * fw / tw, x1 = std::max(x0 + 1, (x + 1) * fw / tw);
      uint64_t sr = 0, sg = 0, sb = 0;
      uint32_t n = 0;
      for (int sy = y0; sy < y1 && sy < fh; ++sy) {
        for (int sx = x0; sx < x1 && sx < fw; ++sx) {
          uint32_t c = fb[size_t(sy * fw + sx)];
          sr += (c >> 16) & 255;
          sg += (c >> 8) & 255;
          sb += c & 255;
          ++n;
        }
      }
      if (!n) continue;
      uint32_t r = uint32_t(sr / n), g = uint32_t(sg / n), b = uint32_t(sb / n);
      uint32_t r5 = (r * 31 + 127) / 255;
      uint32_t g6 = (g * 63 + 127) / 255;
      uint32_t b5 = (b * 31 + 127) / 255;
      out[size_t(y * tw + x)] = uint16_t((r5 << 11) | (g6 << 5) | b5);
    }
  }
  return out;
}

inline uint32_t thumbnailColor(uint16_t p) {
  uint32_t r = (p >> 11) & 31;
  uint32_t g = (p >> 5) & 63;
  uint32_t b = p & 31;
  r = (r << 3) | (r >> 2);
  g = (g << 2) | (g >> 4);
  b = (b << 3) | (b >> 2);
  return 0xFF000000u | (r << 16) | (g << 8) | b;
}

inline SaveSlot makeSaveSlot(const std::string& name, const std::vector<uint8_t>& payload,
                             const uint32_t* fb, int fw, int fh, uint32_t slot, SaveKind kind,
                             int64_t timestamp, uint32_t dataVersion = 1) {
  SaveSlot s;
  s.dataVersion = dataVersion;
  s.kind = kind;
  s.slot = kind == SaveKind::Auto ? 0 : slot;
  s.timestamp = timestamp;
  s.name = name;
  s.payload = payload;
  s.thumb = makeThumbnail(fb, fw, fh, 80, 45);
  if (!s.thumb.empty()) {
    s.thumbW = 80;
    s.thumbH = 45;
  }
  uint32_t h = fnv1a(payload.data(), payload.size());
  uint64_t uid = uint64_t(timestamp) * 0x9E3779B97F4A7C15ull ^ (uint64_t(h) << 32) ^
                 (uint64_t(slot) << 16) ^ uint64_t(kind);
  s.uniqueId = uid ? uid : 1;
  return s;
}

struct SaveIo {
  std::function<std::vector<uint8_t>(const std::string&)> read;
  std::function<bool(const std::string&, const std::vector<uint8_t>&)> write;
};

inline std::string saveFilePath(const std::string& base, uint32_t slot, SaveKind kind) {
  if (kind == SaveKind::Auto) return base + ".auto.gpxs";
  return base + ".slot" + std::to_string(slot) + ".gpxs";
}

inline bool storeSave(const SaveIo& io, const std::string& path, const SaveSlot& slot,
                      std::string* err) {
  auto fail = [&](const std::string& m) {
    if (err) *err = m;
    return false;
  };
  if (!io.write || !io.read) return fail("stockage indisponible");
  std::vector<uint8_t> bytes;
  if (!serializeSave(slot, bytes, err)) return false;
  if (!io.write(path, bytes)) return fail("ecriture de sauvegarde impossible");
  std::vector<uint8_t> check = io.read(path);
  SaveSlot parsed;
  std::string why;
  if (check.empty() || !parseSave(check, parsed, &why)) return fail("verification impossible : " + why);
  if (parsed.uniqueId != slot.uniqueId || parsed.payload != slot.payload)
    return fail("verification de sauvegarde incoherente");
  return true;
}

inline bool loadSave(const SaveIo& io, const std::string& path, SaveSlot& out, std::string* err) {
  if (!io.read) {
    if (err) *err = "stockage indisponible";
    return false;
  }
  std::vector<uint8_t> bytes = io.read(path);
  if (bytes.empty()) {
    if (err) *err = "sauvegarde absente";
    return false;
  }
  return parseSave(bytes, out, err);
}

}  // namespace gpx3
