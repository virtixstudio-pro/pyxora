// Copyright (c) 2026 VIRTIX STUDIO. Tous droits réservés.
// Machine virtuelle GPX 32 bits + chargeur de jeux GPXG / XVG1 / ZIP.
// Format brut : "GPXG", version 1, entree u32, taille u32, code.
// Entrees syscall 4 : 1 gauche, 2 droite, 4 saut/A, 8 bas, 16 B, 32 Z.
#pragma once

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <string>
#include <vector>

#include "pyxora.hpp"

namespace gpx {

constexpr uint32_t BASE = 0x1000, MEMSZ = 1u << 20;
constexpr int GW = 320, GH = 180;

inline uint32_t rd32le(const uint8_t* p) {
  return uint32_t(p[0]) | (uint32_t(p[1]) << 8) | (uint32_t(p[2]) << 16) | (uint32_t(p[3]) << 24);
}
inline uint16_t rd16le(const uint8_t* p) { return uint16_t(p[0]) | (uint16_t(p[1]) << 8); }

// ------------------------------------------------------------ DEFLATE (ZIP)
namespace zip {
struct Bits {
  const uint8_t* d = nullptr;
  size_t n = 0, pos = 0;
  uint32_t buf = 0;
  int cnt = 0;
  bool ok = true;
  int get(int k) {
    int v = 0;
    for (int i = 0; i < k; ++i) {
      if (cnt == 0) {
        if (pos >= n) { ok = false; return 0; }
        buf = d[pos++];
        cnt = 8;
      }
      v |= int(buf & 1u) << i;
      buf >>= 1;
      --cnt;
    }
    return v;
  }
  void align() { buf = 0; cnt = 0; }
};

struct Huff {
  int count[16] = {};
  std::vector<int> sym;
  bool build(const int* lengths, int n) {
    std::memset(count, 0, sizeof count);
    for (int i = 0; i < n; ++i) {
      if (lengths[i] < 0 || lengths[i] > 15) return false;
      ++count[lengths[i]];
    }
    int offs[16] = {};
    for (int l = 1; l < 15; ++l) offs[l + 1] = offs[l] + count[l];
    sym.assign(size_t(offs[15] + count[15]), 0);
    for (int i = 0; i < n; ++i)
      if (lengths[i]) sym[size_t(offs[lengths[i]]++)] = i;
    return true;
  }
  int decode(Bits& b) const {
    int code = 0, first = 0, index = 0;
    for (int len = 1; len <= 15; ++len) {
      code |= b.get(1);
      if (!b.ok) return -1;
      int c = count[len];
      if (code - c < first) return sym[size_t(index + (code - first))];
      index += c;
      first += c;
      first <<= 1;
      code <<= 1;
    }
    b.ok = false;
    return -1;
  }
};

inline bool inflate(const uint8_t* src, size_t n, std::vector<uint8_t>& out, size_t maxOut = 4u << 20) {
  out.clear();
  Bits b;
  b.d = src;
  b.n = n;
  static const int lbase[29] = {3, 4, 5, 6, 7, 8, 9, 10, 11, 13, 15, 17, 19, 23, 27, 31,
                                35, 43, 51, 59, 67, 83, 99, 115, 131, 163, 195, 227, 258};
  static const int lext[29] = {0, 0, 0, 0, 0, 0, 0, 0, 1, 1, 1, 1, 2, 2, 2, 2,
                               3, 3, 3, 3, 4, 4, 4, 4, 5, 5, 5, 5, 0};
  static const int dbase[30] = {1, 2, 3, 4, 5, 7, 9, 13, 17, 25, 33, 49, 65, 97, 129, 193,
                                257, 385, 513, 769, 1025, 1537, 2049, 3073, 4097, 6145, 8193,
                                12289, 16385, 24577};
  static const int dext[30] = {0, 0, 0, 0, 1, 1, 2, 2, 3, 3, 4, 4, 5, 5, 6, 6,
                               7, 7, 8, 8, 9, 9, 10, 10, 11, 11, 12, 12, 13, 13};
  bool final = false;
  while (!final && b.ok) {
    final = b.get(1) != 0;
    int type = b.get(2);
    if (!b.ok) break;
    if (type == 0) {
      b.align();
      if (b.pos + 4 > b.n) return false;
      int len = int(rd16le(b.d + b.pos));
      int nlen = int(rd16le(b.d + b.pos + 2));
      b.pos += 4;
      if ((len ^ 0xFFFF) != nlen || b.pos + size_t(len) > b.n) return false;
      if (out.size() + size_t(len) > maxOut) return false;
      out.insert(out.end(), b.d + b.pos, b.d + b.pos + len);
      b.pos += size_t(len);
      continue;
    }
    Huff lit, dist;
    if (type == 1) {
      int ll[288], dl[32];
      for (int i = 0; i < 144; ++i) ll[i] = 8;
      for (int i = 144; i < 256; ++i) ll[i] = 9;
      for (int i = 256; i < 280; ++i) ll[i] = 7;
      for (int i = 280; i < 288; ++i) ll[i] = 8;
      for (int i = 0; i < 32; ++i) dl[i] = 5;
      if (!lit.build(ll, 288) || !dist.build(dl, 32)) return false;
    } else if (type == 2) {
      int hlit = b.get(5) + 257, hdist = b.get(5) + 1, hclen = b.get(4) + 4;
      if (!b.ok || hlit > 286 || hdist > 30) return false;
      static const int order[19] = {16, 17, 18, 0, 8, 7, 9, 6, 10, 5, 11, 4, 12, 3, 13, 2, 14, 1, 15};
      int cl[19] = {};
      for (int i = 0; i < hclen; ++i) cl[order[i]] = b.get(3);
      Huff ch;
      if (!ch.build(cl, 19)) return false;
      std::vector<int> lens(size_t(hlit + hdist));
      int i = 0;
      while (i < hlit + hdist && b.ok) {
        int s = ch.decode(b);
        if (s < 0) return false;
        if (s < 16) {
          lens[size_t(i++)] = s;
        } else if (s == 16) {
          if (i == 0) return false;
          int rep = 3 + b.get(2);
          int prev = lens[size_t(i - 1)];
          while (rep-- > 0 && i < hlit + hdist) lens[size_t(i++)] = prev;
        } else if (s == 17) {
          int rep = 3 + b.get(3);
          while (rep-- > 0 && i < hlit + hdist) lens[size_t(i++)] = 0;
        } else {
          int rep = 11 + b.get(7);
          while (rep-- > 0 && i < hlit + hdist) lens[size_t(i++)] = 0;
        }
      }
      if (!b.ok || !lit.build(lens.data(), hlit) || !dist.build(lens.data() + hlit, hdist)) return false;
    } else {
      return false;
    }
    while (b.ok) {
      int s = lit.decode(b);
      if (s < 0) return false;
      if (s < 256) {
        if (out.size() >= maxOut) return false;
        out.push_back(uint8_t(s));
      } else if (s == 256) {
        break;
      } else {
        int li = s - 257;
        if (li < 0 || li >= 29) return false;
        int len = lbase[li] + b.get(lext[li]);
        int di = dist.decode(b);
        if (di < 0 || di >= 30) return false;
        int d = dbase[di] + b.get(dext[di]);
        if (!b.ok || d <= 0 || size_t(d) > out.size()) return false;
        if (out.size() + size_t(len) > maxOut) return false;
        for (int k = 0; k < len; ++k) out.push_back(out[out.size() - size_t(d)]);
      }
    }
  }
  return b.ok;
}
}  // namespace zip

inline bool unwrapGpx(const std::vector<uint8_t>& data, std::vector<uint8_t>& raw, std::string* why = nullptr);

inline bool unzipGpx(const std::vector<uint8_t>& data, std::vector<uint8_t>& raw, std::string* why = nullptr) {
  size_t eocd = SIZE_MAX;
  size_t lim = data.size() > 65557 ? data.size() - 65557 : 0;
  for (size_t i = data.size(); i >= lim + 4; --i) {
    if (rd32le(data.data() + i - 4) == 0x06054b50u) { eocd = i - 4; break; }
    if (i == lim + 4) break;
  }
  if (eocd == SIZE_MAX || eocd + 22 > data.size()) {
    if (why) *why = "ZIP illisible";
    return false;
  }
  uint16_t nent = rd16le(data.data() + eocd + 10);
  uint32_t cd = rd32le(data.data() + eocd + 16);
  struct Ent { std::string name; uint16_t method; uint32_t csize, usize, off; };
  std::vector<Ent> ents;
  size_t p = cd;
  for (int k = 0; k < nent && p + 46 <= data.size(); ++k) {
    if (rd32le(data.data() + p) != 0x02014b50u) break;
    Ent e;
    e.method = rd16le(data.data() + p + 10);
    e.csize = rd32le(data.data() + p + 20);
    e.usize = rd32le(data.data() + p + 24);
    uint16_t nl = rd16le(data.data() + p + 28), xl = rd16le(data.data() + p + 30),
             cl = rd16le(data.data() + p + 32);
    e.off = rd32le(data.data() + p + 42);
    if (p + 46 + nl > data.size()) break;
    e.name.assign(reinterpret_cast<const char*>(data.data() + p + 46), nl);
    ents.push_back(e);
    p += 46 + nl + xl + cl;
  }
  auto score = [](const std::string& n) {
    auto ends = [&](const char* e) { size_t l = std::strlen(e); return n.size() >= l && n.compare(n.size() - l, l, e) == 0; };
    if (ends(".xv")) return 0;
    if (ends(".pgx") || ends(".gpxg")) return 1;
    if (ends(".bin")) return 2;
    return 3;
  };
  std::stable_sort(ents.begin(), ents.end(), [&](const Ent& a, const Ent& b) { return score(a.name) < score(b.name); });
  for (const Ent& e : ents) {
    if (!e.name.empty() && e.name.back() == '/') continue;
    if (e.off + 30 > data.size() || rd32le(data.data() + e.off) != 0x04034b50u) continue;
    uint16_t nl = rd16le(data.data() + e.off + 26), xl = rd16le(data.data() + e.off + 28);
    size_t ds = size_t(e.off) + 30 + nl + xl;
    if (ds + e.csize > data.size()) continue;
    std::vector<uint8_t> payload;
    if (e.method == 0) payload.assign(data.begin() + long(ds), data.begin() + long(ds + e.csize));
    else if (e.method == 8) {
      if (!zip::inflate(data.data() + ds, e.csize, payload)) continue;
    } else continue;
    if (unwrapGpx(payload, raw, nullptr)) return true;
  }
  if (why) *why = "AUCUN JEU GPX DANS LE ZIP";
  return false;
}

// Extrait le GPXG brut : GPXG direct, conteneur XVG1 ou ZIP.
inline bool unwrapGpx(const std::vector<uint8_t>& data, std::vector<uint8_t>& raw, std::string* why) {
  if (data.size() >= 4 && std::memcmp(data.data(), "GPXG", 4) == 0) {
    if (data.size() < 14) { if (why) *why = "EN-TETE GPXG TRONQUE"; return false; }
    raw = data;
    return true;
  }
  if (data.size() >= 8 && std::memcmp(data.data(), "XVG1", 4) == 0) {
    uint32_t sz = rd32le(data.data() + 4);
    if (sz == 0 || size_t(sz) > data.size() - 8) { if (why) *why = "CONTENEUR XVG1 INVALIDE"; return false; }
    std::vector<uint8_t> sub(data.begin() + 8, data.begin() + 8 + long(sz));
    if (sub.size() >= 4 && std::memcmp(sub.data(), "GPXG", 4) == 0) { raw = std::move(sub); return true; }
    if (why) *why = "XVG1 SANS GPXG";
    return false;
  }
  if (data.size() >= 4 && data[0] == 'P' && data[1] == 'K' && data[2] == 3 && data[3] == 4)
    return unzipGpx(data, raw, why);
  if (why) *why = "SIGNATURE GPXG ABSENTE";
  return false;
}

// ------------------------------------------------------------------- VM GPX
struct Vm {
  std::vector<uint8_t> mem;
  std::vector<uint32_t> fb;
  uint32_t r[32] = {};
  uint32_t pc = BASE;
  uint8_t cr = 0, cg = 0, cb = 0;
  int frame = 0;
  bool headless = false;
  bool quit = false, frameDone = false, exited = false;
  std::string err;
  uint32_t errAddr = 0;
  uint32_t input = 0;

  Vm() : mem(MEMSZ, 0), fb(size_t(GW * GH), 0xFF000000u) {}
  void reset() {
    std::fill(mem.begin(), mem.end(), 0);
    std::fill(fb.begin(), fb.end(), 0xFF000000u);
    std::memset(r, 0, sizeof r);
    pc = BASE;
    cr = cg = cb = 0;
    frame = 0;
    quit = frameDone = exited = false;
    err.clear();
    errAddr = 0;
  }
  void fail(const char* msg, uint32_t a) {
    if (err.empty()) { err = msg; errAddr = a; }
  }
  bool inRange(uint32_t a, uint32_t n) const { return a + n >= a && a + n <= MEMSZ; }
  uint32_t rd32(uint32_t a) {
    if (a % 4 || !inRange(a, 4)) { fail("lecture mot invalide", a); return 0; }
    uint32_t v;
    std::memcpy(&v, &mem[a], 4);
    return v;
  }
  void wr32(uint32_t a, uint32_t v) {
    if (a % 4 || !inRange(a, 4)) { fail("ecriture mot invalide", a); return; }
    std::memcpy(&mem[a], &v, 4);
  }
  uint8_t rd8(uint32_t a) {
    if (!inRange(a, 1)) { fail("lecture octet invalide", a); return 0; }
    return mem[a];
  }
  void wr8(uint32_t a, uint8_t v) {
    if (!inRange(a, 1)) { fail("ecriture octet invalide", a); return; }
    mem[a] = v;
  }
  bool loadBytes(const std::vector<uint8_t>& file, std::string* why = nullptr) {
    reset();
    std::vector<uint8_t> raw;
    if (!unwrapGpx(file, raw, why)) return false;
    uint16_t ver = rd16le(raw.data() + 4);
    uint32_t entry = rd32le(raw.data() + 6), size = rd32le(raw.data() + 10);
    if (ver != 1) { fail("version GPX non geree", ver); if (why) *why = err; return false; }
    if (size > MEMSZ - BASE || raw.size() < 14 + size_t(size) || entry < BASE || entry >= BASE + size) {
      fail("en-tete GPXG invalide", entry);
      if (why) *why = err;
      return false;
    }
    std::memcpy(&mem[BASE], raw.data() + 14, size);
    pc = entry;
    r[29] = MEMSZ;
    return true;
  }
  void setPx(int x, int y, uint32_t col) {
    if (x < 0 || x >= GW || y < 0 || y >= GH) return;
    fb[size_t(y * GW + x)] = 0xFF000000u | col;
  }
  void fillRect(int x, int y, int w, int h) {
    uint32_t col = (uint32_t(cr) << 16) | (uint32_t(cg) << 8) | cb;
    int x0 = std::max(0, x), y0 = std::max(0, y), x1 = std::min(GW, x + w), y1 = std::min(GH, y + h);
    for (int j = y0; j < y1; ++j)
      for (int i = x0; i < x1; ++i) fb[size_t(j * GW + i)] = 0xFF000000u | col;
  }
  void syscall() {
    switch (r[2]) {
      case 1: cr = uint8_t(r[4]); cg = uint8_t(r[5]); cb = uint8_t(r[6]); break;
      case 2: fillRect(int(r[4]), int(r[5]), int(r[6]), int(r[7])); break;
      case 3: frameDone = true; break;
      case 4: r[2] = headless ? (2u | ((frame % 45 == 0) ? 4u : 0u)) : (input | 0u); break;
      case 5: {
        uint32_t col = 0xFF000000u | (uint32_t(cr) << 16) | (uint32_t(cg) << 8) | cb;
        std::fill(fb.begin(), fb.end(), col);
        break;
      }
      case 7: break;
      case 10: exited = true; break;
      default: fail("appel systeme inconnu", r[2]); break;
    }
  }
  void exec() {
    if (pc % 4 || !inRange(pc, 4)) { fail("pc invalide", pc); return; }
    uint32_t i;
    std::memcpy(&i, &mem[pc], 4);
    uint32_t op = i >> 26, rs = (i >> 21) & 31, rt = (i >> 16) & 31, rd = (i >> 11) & 31;
    uint32_t sh = (i >> 6) & 31, fn = i & 63;
    int32_t imm = int16_t(i & 0xFFFF);
    uint32_t uimm = i & 0xFFFF;
    uint32_t npc = pc + 4;
    auto S = [](uint32_t x) { return int32_t(x); };
    uint32_t brTarget = uint32_t(int64_t(pc) + 4 + int64_t(imm) * 4);
    switch (op) {
      case 0:
        switch (fn) {
          case 0x00: r[rd] = r[rt] << sh; break;
          case 0x02: r[rd] = r[rt] >> sh; break;
          case 0x03: r[rd] = uint32_t(S(r[rt]) >> sh); break;
          case 0x08: npc = r[rs]; break;
          case 0x0C: syscall(); break;
          case 0x21: r[rd] = r[rs] + r[rt]; break;
          case 0x23: r[rd] = r[rs] - r[rt]; break;
          case 0x24: r[rd] = r[rs] & r[rt]; break;
          case 0x25: r[rd] = r[rs] | r[rt]; break;
          case 0x26: r[rd] = r[rs] ^ r[rt]; break;
          case 0x27: r[rd] = ~(r[rs] | r[rt]); break;
          case 0x2A: r[rd] = S(r[rs]) < S(r[rt]) ? 1 : 0; break;
          case 0x2B: r[rd] = r[rs] < r[rt] ? 1 : 0; break;
          default: fail("instruction R inconnue", pc); break;
        }
        break;
      case 1:
        if (rt == 0) { if (S(r[rs]) < 0) npc = brTarget; }
        else if (rt == 1) { if (S(r[rs]) >= 0) npc = brTarget; }
        else fail("instruction REGIMM inconnue", pc);
        break;
      case 2: npc = ((pc + 4) & 0xF0000000u) | ((i & 0x03FFFFFFu) << 2); break;
      case 3:
        r[31] = pc + 4;
        npc = ((pc + 4) & 0xF0000000u) | ((i & 0x03FFFFFFu) << 2);
        break;
      case 4: if (r[rs] == r[rt]) npc = brTarget; break;
      case 5: if (r[rs] != r[rt]) npc = brTarget; break;
      case 6: if (S(r[rs]) <= 0) npc = brTarget; break;
      case 7: if (S(r[rs]) > 0) npc = brTarget; break;
      case 0x09: r[rt] = r[rs] + uint32_t(imm); break;
      case 0x0A: r[rt] = S(r[rs]) < imm ? 1 : 0; break;
      case 0x0B: r[rt] = r[rs] < uint32_t(imm) ? 1 : 0; break;
      case 0x0C: r[rt] = r[rs] & uimm; break;
      case 0x0D: r[rt] = r[rs] | uimm; break;
      case 0x0E: r[rt] = r[rs] ^ uimm; break;
      case 0x0F: r[rt] = uimm << 16; break;
      case 0x20: r[rt] = uint32_t(int32_t(int8_t(rd8(r[rs] + uint32_t(imm))))); break;
      case 0x23: r[rt] = rd32(r[rs] + uint32_t(imm)); break;
      case 0x24: r[rt] = rd8(r[rs] + uint32_t(imm)); break;
      case 0x28: wr8(r[rs] + uint32_t(imm), uint8_t(r[rt])); break;
      case 0x2B: wr32(r[rs] + uint32_t(imm), r[rt]); break;
      default: fail("instruction inconnue", pc); break;
    }
    r[0] = 0;
    if (err.empty()) pc = npc;
  }
  // Execute jusqu'au prochain syscall 3 (image) ou 10 (fin).
  bool runFrame(uint32_t mask = 0) {
    input = mask;
    frameDone = false;
    long budget = 5000000;
    while (!frameDone && !exited && err.empty() && budget-- > 0) exec();
    if (budget <= 0 && err.empty()) fail("boucle infinie (syscall 3 manquant)", pc);
    if (frameDone) ++frame;
    return err.empty();
  }
  bool stepOneFrame(uint32_t mask) { return runFrame(mask); }

  void draw(pyx::Canvas& cv, int ox, int oy, int scale, bool smooth, bool scanlines) const {
    if (scale < 1) scale = 1;
    if (!smooth) {
      for (int sy = 0; sy < GH; ++sy)
        for (int sx = 0; sx < GW; ++sx) {
          uint32_t p = fb[size_t(sy * GW + sx)];
          int r8 = int((p >> 16) & 255), g8 = int((p >> 8) & 255), b8 = int(p & 255);
          for (int j = 0; j < scale; ++j) {
            int dy = oy + sy * scale + j;
            if (dy < 0 || dy >= cv.h()) continue;
            bool dark = scanlines && (j == scale - 1);
            uint32_t q = 0xFF000000u | (uint32_t(dark ? r8 * 3 / 4 : r8) << 16) |
                         (uint32_t(dark ? g8 * 3 / 4 : g8) << 8) | uint32_t(dark ? b8 * 3 / 4 : b8);
            for (int i = 0; i < scale; ++i) {
              int dx = ox + sx * scale + i;
              if (dx >= 0 && dx < cv.w()) cv.put(dx, dy, q);
            }
          }
        }
      return;
    }
    auto sample = [&](int x, int y) -> uint32_t {
      x = std::clamp(x, 0, GW - 1); y = std::clamp(y, 0, GH - 1);
      return fb[size_t(y * GW + x)];
    };
    for (int dy = 0; dy < GH * scale; ++dy) {
      float fy = (float(dy) + 0.5f) / float(scale) - 0.5f;
      int y0 = int(std::floor(fy)); float ty = fy - y0;
      for (int dx = 0; dx < GW * scale; ++dx) {
        float fx = (float(dx) + 0.5f) / float(scale) - 0.5f;
        int x0 = int(std::floor(fx)); float tx = fx - x0;
        uint32_t p00 = sample(x0, y0), p10 = sample(x0 + 1, y0), p01 = sample(x0, y0 + 1), p11 = sample(x0 + 1, y0 + 1);
        auto ch = [&](int sh) {
          float a = float((p00 >> sh) & 255), b = float((p10 >> sh) & 255);
          float c = float((p01 >> sh) & 255), d = float((p11 >> sh) & 255);
          return int((a * (1 - tx) + b * tx) * (1 - ty) + (c * (1 - tx) + d * tx) * ty + 0.5f);
        };
        int rr = ch(16), gg = ch(8), bb = ch(0);
        if (scanlines && (dy % scale) == scale - 1) { rr = rr * 3 / 4; gg = gg * 3 / 4; bb = bb * 3 / 4; }
        int px = ox + dx, py = oy + dy;
        if (px >= 0 && px < cv.w() && py >= 0 && py < cv.h())
          cv.put(px, py, 0xFF000000u | (uint32_t(rr) << 16) | (uint32_t(gg) << 8) | uint32_t(bb));
      }
    }
  }
};

}  // namespace gpx
