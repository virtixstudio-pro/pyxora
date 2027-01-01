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
#include <cmath>
#include <cstdlib>
#include <fstream>
#include <new>
#include <stdexcept>
#include <string>
#include <vector>
#if defined(__unix__) || defined(__APPLE__) || defined(__ANDROID__)
#include <sys/mman.h>
#endif

#include "pyxora.hpp"
#include "gpx/gpxg_header.hpp"

namespace gpx {

constexpr uint32_t BASE = 0x1000, MEMSZ = 1u << 20;
// RAM VM declaree : jusqu'a 12 Go, reservee paresseusement (mmap) selon l'appareil.
// La VM MIPS32 reste adressable sur 32 bits : la fenetre invitee utile est plafonnee
// juste sous 4 Go ; au-dela, la reservation host ne peut pas etre adressee directement.
constexpr uint64_t MAX_MEM_BYTES = 12ull << 30;
constexpr uint32_t MAX_GUEST_BYTES = 0xFFF00000u;
constexpr int GW = 320, GH = 180;

// Memoire de la VM : vecteur classique pour les petites tailles, mmap paresseux
// (MAP_NORESERVE) pour les grosses RAM demandees en GPXG v3.
struct VmMemory {
  uint8_t* p = nullptr;
  size_t n = 0;
  bool mapped = false;
  VmMemory() {}
  VmMemory(size_t count, uint8_t v) {
    if (!assign(count, v)) throw std::bad_alloc();
  }
  VmMemory(const VmMemory&) = delete;
  VmMemory& operator=(const VmMemory&) = delete;
  ~VmMemory() { release(); }
  void release() {
    if (!p) return;
#if defined(__unix__) || defined(__APPLE__) || defined(__ANDROID__)
    if (mapped) munmap(p, n);
    else
#endif
      delete[] p;
    p = nullptr;
    n = 0;
    mapped = false;
  }
  bool assign(size_t count, uint8_t v) {
    release();
    if (count == 0) return true;
#if defined(__unix__) || defined(__APPLE__) || defined(__ANDROID__)
    if (count >= (64u << 20)) {
      int flags = MAP_PRIVATE;
#ifdef MAP_ANONYMOUS
      flags |= MAP_ANONYMOUS;
#else
      flags |= MAP_ANON;
#endif
#ifdef MAP_NORESERVE
      flags |= MAP_NORESERVE;
#endif
      void* m = mmap(nullptr, count, PROT_READ | PROT_WRITE, flags, -1, 0);
      if (m != MAP_FAILED) {
        p = static_cast<uint8_t*>(m);
        n = count;
        mapped = true;
        if (v) std::memset(p, v, n);
        return true;
      }
    }
#endif
    p = new (std::nothrow) uint8_t[count];
    if (!p) return false;
    n = count;
    mapped = false;
    std::memset(p, v, n);
    return true;
  }
  size_t size() const { return n; }
  uint8_t* data() { return p; }
  const uint8_t* data() const { return p; }
  uint8_t& operator[](size_t i) { return p[i]; }
  const uint8_t& operator[](size_t i) const { return p[i]; }
  uint8_t* begin() { return p; }
  uint8_t* end() { return p + n; }
  const uint8_t* begin() const { return p; }
  const uint8_t* end() const { return p + n; }
};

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

// Rendu d'un tampon ARGB 320x180 (jeu VM ou video GPXV) vers un Canvas.
inline void drawFrameBuffer(const uint32_t* buf, pyx::Canvas& cv, int ox, int oy, int scale,
                            bool smooth, bool scanlines) {
  const int GW = gpx::GW, GH = gpx::GH;

    if (scale < 1) scale = 1;
    if (!smooth) {
      for (int sy = 0; sy < GH; ++sy)
        for (int sx = 0; sx < GW; ++sx) {
          uint32_t p = buf[size_t(sy * GW + sx)];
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
    static int ps = 0; static int X0[4096], XW[4096];
    if (ps != scale) { ps = scale;
      for (int dx = 0; dx < GW * scale; ++dx) {
        float fx = (float(dx) + 0.5f) / float(scale) - 0.5f;
        int x0 = int(std::floor(fx)); X0[dx] = x0; XW[dx] = int((fx - x0) * 256); } }
    for (int dy = 0; dy < GH * scale; ++dy) {
      int py = oy + dy; if (py < 0 || py >= cv.h()) continue;
      float fy = (float(dy) + 0.5f) / float(scale) - 0.5f;
      int y0 = int(std::floor(fy)), ty = int((fy - y0) * 256);
      const uint32_t* ra = buf + std::clamp(y0, 0, GH - 1) * GW;
      const uint32_t* rb = buf + std::clamp(y0 + 1, 0, GH - 1) * GW;
      bool dark = scanlines && (dy % scale) == scale - 1;
      for (int dx = 0; dx < GW * scale; ++dx) {
        int px = ox + dx; if (px < 0 || px >= cv.w()) continue;
        int xa = std::clamp(X0[dx], 0, GW - 1), xb = std::clamp(X0[dx] + 1, 0, GW - 1), tx = XW[dx];
        uint32_t a = ra[xa], b = ra[xb], c = rb[xa], d = rb[xb];
        auto L = [&](int sh) { int t = int((a >> sh) & 255) * (256 - tx) + int((b >> sh) & 255) * tx;
          int u = int((c >> sh) & 255) * (256 - tx) + int((d >> sh) & 255) * tx;
          int v = (t * (256 - ty) + u * ty) >> 16; return dark ? v * 3 / 4 : v; };
        cv.put(px, py, 0xFF000000u | (uint32_t(L(16)) << 16) | (uint32_t(L(8)) << 8) | uint32_t(L(0)));
      }
    }
}
struct Vm {
  VmMemory mem;
  uint32_t guestLimit = MEMSZ;
  uint32_t clockMs = 0;      // horloge fournie par l'hote (syscall 32)
  uint32_t ramOverrideMb = 0; // 0 = RAM demandee par l'en-tete GPXG
  uint32_t maxAllowedRamMb = 0; // plafond selon la RAM de l'appareil (0 = 12 Go)
  std::vector<uint32_t> fb;
  uint32_t r[32] = {};
  uint32_t hi = 0, lo = 0;  // registres HI/LO (mul, div, mfhi/mflo)
  uint32_t pc = BASE;
  uint8_t cr = 0, cg = 0, cb = 0;
  int frame = 0;
  bool headless = false;
  bool quit = false, frameDone = false, exited = false;
  bool delayed = false;  // version 2 : delais de branchement MIPS + extensions
  bool inDelay = false;
  uint32_t delayTarget = 0;
  int version = 1;
  GpxgHeader header;
  std::string err;
  uint32_t errAddr = 0;
  uint32_t input = 0;
  std::vector<uint8_t> saveState() const {
    std::vector<uint8_t> o;
    if (mem.size() > (64u << 20)) return o;
    auto p32 = [&](uint32_t v) { for (int i = 0; i < 4; i++) o.push_back(uint8_t(v >> (8 * i))); };
    p32(0x53585047u);
    for (int i = 0; i < 32; i++) p32(r[i]);
    p32(hi); p32(lo); p32(pc); p32(cr); p32(cg); p32(cb);
    p32(uint32_t(frame)); p32(delayed ? 1 : 0); p32(inDelay ? 1 : 0); p32(delayTarget); p32(uint32_t(version));
    o.insert(o.end(), mem.begin(), mem.end());
    return o;
  }
  bool loadState(const std::vector<uint8_t>& in) {
    const size_t head = 4 * (1 + 32 + 6 + 5);
    if (mem.size() > (64u << 20) || in.size() != head + mem.size()) return false;
    size_t k = 0;
    auto g32 = [&]() { uint32_t v = 0; for (int i = 0; i < 4; i++) v |= uint32_t(in[k++]) << (8 * i); return v; };
    if (g32() != 0x53585047u) return false;
    for (int i = 0; i < 32; i++) r[i] = g32();
    hi = g32(); lo = g32(); pc = g32();
    cr = uint8_t(g32()); cg = uint8_t(g32()); cb = uint8_t(g32());
    frame = int(g32()); delayed = g32() != 0; inDelay = g32() != 0; delayTarget = g32(); version = int(g32());
    std::copy(in.begin() + head, in.end(), mem.begin());
    quit = frameDone = exited = false;
    err.clear();
    return true;
  }
  std::string savePath;  // chemin de sauvegarde (vide = aucune)
  std::vector<int> voices;  // demandes de voix (syscall 31) : id de banque vocale

  Vm() : mem(MEMSZ, 0), fb(size_t(GW * GH), 0xFF000000u) { guestLimit = MEMSZ; }
  // Reserve la RAM demandee de facon paresseuse ; si l'hote refuse une taille
  // (appareil 32 bits, limites d'adressage), retombe par paliers jusqu'a un
  // espace adressable par la VM MIPS32.
  bool tryReset(size_t bytes = 0) {
    size_t want = bytes ? bytes : mem.size();
    if (want == 0) want = MEMSZ;
    bool ok = false;
    while (want >= MEMSZ) {
      if (mem.assign(want, 0)) { ok = true; break; }
      if (want == MEMSZ) break;
      want = (want / 2) & ~size_t(4095u);
      if (want < MEMSZ) want = MEMSZ;
    }
    if (!ok) return false;
    guestLimit = uint32_t(std::min<uint64_t>(mem.size(), MAX_GUEST_BYTES));
    std::fill(fb.begin(), fb.end(), 0xFF000000u);
    std::memset(r, 0, sizeof r);
    hi = lo = 0;
    pc = BASE;
    cr = cg = cb = 0;
    frame = 0;
    quit = frameDone = exited = false;
    delayed = inDelay = false;
    delayTarget = 0;
    version = 1;
    header = GpxgHeader();
    err.clear();
    errAddr = 0;
    sounds.clear();
    voices.clear();
    return true;
  }
  void reset(size_t bytes = 0) {
    if (!tryReset(bytes)) throw std::bad_alloc();
  }
  void fail(const char* msg, uint32_t a) {
    if (err.empty()) { err = msg; errAddr = a; }
  }
  bool inRange(uint32_t a, uint32_t n) const {
    return a + n >= a && uint64_t(a) + uint64_t(n) <= uint64_t(guestLimit);
  }
  struct SndReq { int hz, ms, vol; };
  std::vector<SndReq> sounds;
  void gpxLine(int x0, int y0, int x1, int y1) {
    int dx = std::abs(x1 - x0), dy = -std::abs(y1 - y0), sx = x0 < x1 ? 1 : -1, sy = y0 < y1 ? 1 : -1, e = dx + dy;
    for (int n = 0; n < 2000; ++n) {
      fillRect(x0, y0, 1, 1);
      if (x0 == x1 && y0 == y1) break;
      int e2 = 2 * e;
      if (e2 >= dy) { e += dy; x0 += sx; }
      if (e2 <= dx) { e += dx; y0 += sy; }
    }
  }
  void gpxTri(uint32_t a) {
    if (!inRange(a, 24)) { fail("triangle invalide", a); return; }
    int32_t p[6];
    std::memcpy(p, &mem[a], 24);
    int ymin = std::max(std::min({p[1], p[3], p[5]}), 0), ymax = std::min(std::max({p[1], p[3], p[5]}), GH - 1);
    for (int y = ymin; y <= ymax; ++y) {
      int lo2 = 1 << 30, hi2 = -(1 << 30);
      for (int e = 0; e < 3; ++e) {
        int xa = p[e * 2], ya = p[e * 2 + 1], xb = p[(e * 2 + 2) % 6], yb = p[(e * 2 + 3) % 6];
        if (ya == yb) { if (y == ya) { lo2 = std::min({lo2, xa, xb}); hi2 = std::max({hi2, xa, xb}); } continue; }
        if (y < std::min(ya, yb) || y > std::max(ya, yb)) continue;
        int x = xa + int(int64_t(xb - xa) * (y - ya) / (yb - ya));
        lo2 = std::min(lo2, x); hi2 = std::max(hi2, x);
      }
      if (lo2 <= hi2) fillRect(lo2, y, hi2 - lo2 + 1, 1);
    }
  }
  void gpxCircle(int cx, int cy, int rad) {
    rad = std::clamp(rad, 0, 512);
    for (int dy = -rad; dy <= rad; ++dy) {
      int dx = int(std::sqrt(double(rad * rad - dy * dy)));
      fillRect(cx - dx, cy + dy, 2 * dx + 1, 1);
    }
  }
  void gpxSprite(uint32_t a, int x, int y, uint32_t opt) {
    if (!inRange(a, 4)) { fail("sprite invalide", a); return; }
    int w = mem[a] | (mem[a + 1] << 8), h = mem[a + 2] | (mem[a + 3] << 8);
    if (!inRange(a + 4, uint32_t(w) * uint32_t(h))) { fail("sprite invalide", a); return; }
    int s = int((opt >> 8) & 15);
    if (s < 1) s = 1;
    bool mir = opt & 1;
    uint8_t sr = cr, sg = cg, sb = cb;
    for (int j = 0; j < h; ++j)
      for (int i = 0; i < w; ++i) {
        uint8_t v = mem[a + 4 + size_t(j) * w + (mir ? w - 1 - i : i)];
        if (!v) continue;
        cr = uint8_t(((v >> 5) & 7) * 255 / 7); cg = uint8_t(((v >> 2) & 7) * 255 / 7); cb = uint8_t((v & 3) * 255 / 3);
        fillRect(x + i * s, y + j * s, s, s);
      }
    cr = sr; cg = sg; cb = sb;
  }
  uint32_t gpxSaveLoad(uint32_t a, uint32_t n) {
    n = std::min<uint32_t>(n, 65536);
    if (n == 0 || savePath.empty() || !inRange(a, n)) return 0;
    std::ifstream f(savePath, std::ios::binary);
    if (!f) return 0;
    f.read(reinterpret_cast<char*>(&mem[a]), n);
    return uint32_t(f.gcount());
  }
  uint32_t gpxSaveWrite(uint32_t a, uint32_t n) {
    n = std::min<uint32_t>(n, 65536);
    if (n == 0 || savePath.empty() || !inRange(a, n)) return 0;
    std::ofstream f(savePath, std::ios::binary | std::ios::trunc);
    if (!f) return 0;
    f.write(reinterpret_cast<const char*>(&mem[a]), n);
    return f.good() ? 1 : 0;
  }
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
  uint16_t rd16(uint32_t a) {
    if (!inRange(a, 2)) { fail("lecture demi-mot invalide", a); return 0; }
    return uint16_t(mem[a]) | (uint16_t(mem[a + 1]) << 8);
  }
  void wr16(uint32_t a, uint16_t v) {
    if (!inRange(a, 2)) { fail("ecriture demi-mot invalide", a); return; }
    mem[a] = uint8_t(v);
    mem[a + 1] = uint8_t(v >> 8);
  }
  bool loadBytes(const std::vector<uint8_t>& file, std::string* why = nullptr) {
    std::vector<uint8_t> raw;
    if (!unwrapGpx(file, raw, why)) { reset(); return false; }
    GpxgHeader h;
    std::string hdrErr;
    if (!parseGpxgHeader(raw, h, &hdrErr)) {
      reset();
      fail(hdrErr.c_str(), 0);
      if (why) *why = err;
      return false;
    }
    uint64_t need = uint64_t(BASE) + uint64_t(h.codeSize);
    if (need > MAX_MEM_BYTES) {
      reset();
      fail("EN-TETE GPXG INVALIDE", h.entry);
      if (why) *why = err;
      return false;
    }
    // RAM demandee en v3 (ramMb) ou choisie par l'hote (ramOverrideMb), jusqu'a 12 Go.
    uint64_t wantMb = ramOverrideMb ? uint64_t(ramOverrideMb) : uint64_t(h.ramMb ? h.ramMb : 1);
    if (maxAllowedRamMb && wantMb > maxAllowedRamMb) wantMb = maxAllowedRamMb;
    uint64_t needMb = (need + (1u << 20) - 1u) >> 20;
    if (wantMb < needMb) wantMb = needMb;
    uint64_t want = wantMb << 20;
    if (want < MEMSZ) want = MEMSZ;
    if (want > MAX_MEM_BYTES) want = MAX_MEM_BYTES;
    if (want < need) want = need;
    want = (want + 4095u) & ~uint64_t(4095u);
    if (want > MAX_MEM_BYTES) want = MAX_MEM_BYTES;
    if (!tryReset(size_t(want)) ||
        uint64_t(h.codeSize) + BASE > uint64_t(guestLimit)) {
      fail("MEMOIRE INSUFFISANTE OU EN-TETE GPXG INVALIDE", h.entry);
      if (why) *why = err;
      return false;
    }
    version = h.version;
    delayed = version >= 2;
    header = h;
    std::memcpy(&mem[BASE], raw.data() + h.codeOffset, h.codeSize);
    pc = h.entry;
    r[29] = guestLimit;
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
      case 11: gpxLine(int(r[4]), int(r[5]), int(r[6]), int(r[7])); break;
      case 12: gpxTri(r[4]); break;
      case 13: gpxSprite(r[4], int(r[5]), int(r[6]), r[7]); break;
      case 14: gpxCircle(int(r[4]), int(r[5]), int(r[6])); break;
      case 20: r[2] = gpxSaveLoad(r[4], r[5]); break;
      case 21: r[2] = gpxSaveWrite(r[4], r[5]); break;
      case 30: if (sounds.size() < 32) sounds.push_back({int(r[4]), int(r[5]), int(r[6])}); break;
      case 31: if (voices.size() < 16) voices.push_back(int(r[4])); break;
      case 32: r[2] = clockMs; break;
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
    uint32_t curPc = pc;
    bool wasDelay = inDelay;
    uint32_t forced = delayTarget;
    inDelay = false;
    uint32_t op = i >> 26, rs = (i >> 21) & 31, rt = (i >> 16) & 31, rd = (i >> 11) & 31;
    uint32_t sh = (i >> 6) & 31, fn = i & 63;
    int32_t imm = int16_t(i & 0xFFFF);
    uint32_t uimm = i & 0xFFFF;
    uint32_t npc = curPc + 4;
    auto S = [](uint32_t x) { return int32_t(x); };
    uint32_t brTarget = uint32_t(int64_t(curPc) + 4 + int64_t(imm) * 4);
    auto jump = [&](uint32_t target) {
      if (delayed) { inDelay = true; delayTarget = target; npc = curPc + 4; }
      else npc = target;
    };
    switch (op) {
      case 0:
        switch (fn) {
          case 0x00: r[rd] = r[rt] << sh; break;
          case 0x02: r[rd] = r[rt] >> sh; break;
          case 0x03: r[rd] = uint32_t(S(r[rt]) >> sh); break;
          case 0x21: r[rd] = r[rs] + r[rt]; break;
          case 0x23: r[rd] = r[rs] - r[rt]; break;
          case 0x24: r[rd] = r[rs] & r[rt]; break;
          case 0x25: r[rd] = r[rs] | r[rt]; break;
          case 0x26: r[rd] = r[rs] ^ r[rt]; break;
          case 0x27: r[rd] = ~(r[rs] | r[rt]); break;
          case 0x2A: r[rd] = S(r[rs]) < S(r[rt]) ? 1 : 0; break;
          case 0x2B: r[rd] = r[rs] < r[rt] ? 1 : 0; break;
          case 0x08: jump(r[rs]); break;
          case 0x09: {
            if (!delayed) { fail("instruction R inconnue", curPc); break; }
            uint32_t d = r[rs]; r[rd] = curPc + 8; jump(d); break;
          }
          case 0x0A: if (delayed) { if (r[rt] == 0) r[rd] = r[rs]; } else fail("instruction R inconnue", curPc); break;
          case 0x0B: if (delayed) { if (r[rt] != 0) r[rd] = r[rs]; } else fail("instruction R inconnue", curPc); break;
          case 0x0C: syscall(); break;
          case 0x0D: if (delayed) break; fail("instruction R inconnue", curPc); break;
          case 0x0F: if (delayed) break; fail("instruction R inconnue", curPc); break;
          case 0x04: if (delayed) r[rd] = r[rt] << (r[rs] & 31); else fail("instruction R inconnue", curPc); break;
          case 0x06: if (delayed) r[rd] = r[rt] >> (r[rs] & 31); else fail("instruction R inconnue", curPc); break;
          case 0x07: if (delayed) r[rd] = uint32_t(S(r[rt]) >> (r[rs] & 31)); else fail("instruction R inconnue", curPc); break;
          case 0x10: if (delayed) r[rd] = hi; else fail("instruction R inconnue", curPc); break;
          case 0x11: if (delayed) hi = r[rs]; else fail("instruction R inconnue", curPc); break;
          case 0x12: if (delayed) r[rd] = lo; else fail("instruction R inconnue", curPc); break;
          case 0x13: if (delayed) lo = r[rs]; else fail("instruction R inconnue", curPc); break;
          case 0x18: if (delayed) { int64_t v = int64_t(S(r[rs])) * int64_t(S(r[rt])); lo = uint32_t(v); hi = uint32_t(uint64_t(v) >> 32); } else fail("instruction R inconnue", curPc); break;
          case 0x19: if (delayed) { uint64_t v = uint64_t(r[rs]) * uint64_t(r[rt]); lo = uint32_t(v); hi = uint32_t(v >> 32); } else fail("instruction R inconnue", curPc); break;
          case 0x1A: if (delayed) { if (r[rt] != 0) { int32_t a = S(r[rs]), b = S(r[rt]); lo = uint32_t(a / b); hi = uint32_t(a % b); } } else fail("instruction R inconnue", curPc); break;
          case 0x1B: if (delayed) { if (r[rt] != 0) { lo = r[rs] / r[rt]; hi = r[rs] % r[rt]; } } else fail("instruction R inconnue", curPc); break;
          case 0x34: if (r[rs] == r[rt]) fail("trap TEQ", curPc); break;  // verification division par zero
          default: fail("instruction R inconnue", curPc); break;
        }
        break;
      case 1:
        if (rt == 0) { if (S(r[rs]) < 0) jump(brTarget); }
        else if (rt == 1) { if (S(r[rs]) >= 0) jump(brTarget); }
        else if (rt == 0x10 && delayed) { r[31] = curPc + 8; if (S(r[rs]) < 0) jump(brTarget); }
        else if (rt == 0x11 && delayed) { r[31] = curPc + 8; if (S(r[rs]) >= 0) jump(brTarget); }
        else fail("instruction REGIMM inconnue", curPc);
        break;
      case 2: jump(((curPc + 4) & 0xF0000000u) | ((i & 0x03FFFFFFu) << 2)); break;
      case 3:
        r[31] = delayed ? curPc + 8 : curPc + 4;
        jump(((curPc + 4) & 0xF0000000u) | ((i & 0x03FFFFFFu) << 2));
        break;
      case 4: if (r[rs] == r[rt]) jump(brTarget); break;
      case 5: if (r[rs] != r[rt]) jump(brTarget); break;
      case 6: if (S(r[rs]) <= 0) jump(brTarget); break;
      case 7: if (S(r[rs]) > 0) jump(brTarget); break;
      case 0x09: r[rt] = r[rs] + uint32_t(imm); break;
      case 0x0A: r[rt] = S(r[rs]) < imm ? 1 : 0; break;
      case 0x0B: r[rt] = r[rs] < uint32_t(imm) ? 1 : 0; break;
      case 0x0C: r[rt] = r[rs] & uimm; break;
      case 0x0D: r[rt] = r[rs] | uimm; break;
      case 0x0E: r[rt] = r[rs] ^ uimm; break;
      case 0x0F: r[rt] = uimm << 16; break;
      case 0x20: r[rt] = uint32_t(int32_t(int8_t(rd8(r[rs] + uint32_t(imm))))); break;
      case 0x21: r[rt] = uint32_t(int32_t(int16_t(rd16(r[rs] + uint32_t(imm))))); break;
      case 0x23: r[rt] = rd32(r[rs] + uint32_t(imm)); break;
      case 0x22: {  // LWL : partie gauche d'un mot non aligne (petit-boutiste)
        uint32_t a = r[rs] + uint32_t(imm), al = a & ~3u, k = a & 3u;
        uint32_t w = rd32(al), sh = 8u * (3u - k);
        uint32_t mask = (k == 3u ? 0xFFFFFFFFu : ((1u << (8u * (k + 1u))) - 1u) << sh);
        r[rt] = (r[rt] & ~mask) | ((w << sh) & mask);
        break;
      }
      case 0x24: r[rt] = rd8(r[rs] + uint32_t(imm)); break;
      case 0x25: r[rt] = rd16(r[rs] + uint32_t(imm)); break;
      case 0x26: {  // LWR : partie droite d'un mot non aligne (petit-boutiste)
        uint32_t a = r[rs] + uint32_t(imm), al = a & ~3u, k = a & 3u;
        uint32_t w = rd32(al), sh = 8u * k;
        uint32_t mask = sh ? (0xFFFFFFFFu >> sh) : 0xFFFFFFFFu;
        r[rt] = (r[rt] & ~mask) | ((w >> sh) & mask);
        break;
      }
      case 0x28: wr8(r[rs] + uint32_t(imm), uint8_t(r[rt])); break;
      case 0x29: wr16(r[rs] + uint32_t(imm), uint16_t(r[rt])); break;
      case 0x2A: {  // SWL : octets de poids fort vers l'adresse et le mot precedent
        uint32_t a = r[rs] + uint32_t(imm);
        uint32_t n = a & 3u;
        for (uint32_t j = 0; j <= n; ++j) wr8(a - j, uint8_t(r[rt] >> (24 - 8 * j)));
        break;
      }
      case 0x2E: {  // SWR : octets de poids faible depuis l'adresse jusqu'a la fin du mot
        uint32_t a = r[rs] + uint32_t(imm);
        uint32_t n = a & 3u;
        for (uint32_t j = 0; j < 4 - n; ++j) wr8(a + j, uint8_t(r[rt] >> (8 * j)));
        break;
      }
      case 0x2B: wr32(r[rs] + uint32_t(imm), r[rt]); break;
      case 0x1C: {
        if (!delayed) { fail("instruction inconnue", curPc); break; }
        switch (fn) {
          case 0x00: { int64_t acc = (int64_t(hi) << 32) | int64_t(lo); acc += int64_t(S(r[rs])) * int64_t(S(r[rt])); lo = uint32_t(acc); hi = uint32_t(uint64_t(acc) >> 32); break; }
          case 0x01: { uint64_t acc = (uint64_t(hi) << 32) | uint64_t(lo); acc += uint64_t(r[rs]) * uint64_t(r[rt]); lo = uint32_t(acc); hi = uint32_t(acc >> 32); break; }
          case 0x02: r[rd] = uint32_t(S(r[rs])) * uint32_t(S(r[rt])); break;
          case 0x04: { int64_t acc = (int64_t(hi) << 32) | int64_t(lo); acc -= int64_t(S(r[rs])) * int64_t(S(r[rt])); lo = uint32_t(acc); hi = uint32_t(uint64_t(acc) >> 32); break; }
          case 0x05: { uint64_t acc = (uint64_t(hi) << 32) | uint64_t(lo); acc -= uint64_t(r[rs]) * uint64_t(r[rt]); lo = uint32_t(acc); hi = uint32_t(acc >> 32); break; }
          case 0x20: { int n = 0; for (uint32_t v = r[rs]; v && !(v >> 31); v <<= 1) ++n; r[rd] = uint32_t(n); break; }
          case 0x21: { int n = 0; for (uint32_t v = r[rs]; v & 0x80000000u; v = (v << 1) | 1u) ++n; r[rd] = uint32_t(n); break; }
          default: fail("instruction SPECIAL2 inconnue", curPc); break;
        }
        break;
      }
      case 0x1F: {
        if (!delayed) { fail("instruction inconnue", curPc); break; }
        if (fn == 0x00) {
          unsigned pos = sh, sz = rd + 1;
          uint32_t v = pos ? (r[rs] >> pos) : r[rs];
          r[rt] = sz >= 32 ? v : (v & ((1u << sz) - 1u));
        } else if (fn == 0x04) {
          unsigned pos = sh, sz = rd - pos + 1;
          if (sz != 0) {
            uint32_t mask = (sz >= 32 ? 0xFFFFFFFFu : ((1u << sz) - 1u)) << pos;
            r[rt] = (r[rt] & ~mask) | ((r[rs] << pos) & mask);
          }
        } else if (fn == 0x20) {
          if (sh == 0x10) r[rd] = uint32_t(int32_t(int8_t(r[rt])));       // seb
          else if (sh == 0x18) r[rd] = uint32_t(int32_t(int16_t(r[rt]))); // seh
          else if (sh == 0x02) r[rd] = ((r[rt] >> 8) & 0x00FF00FFu) | ((r[rt] & 0x00FF00FFu) << 8);  // wsbh
          else if (sh == 0x01) { unsigned k = r[rs] & 31; r[rd] = k ? ((r[rt] >> k) | (r[rt] << (32 - k))) : r[rt]; }  // rotr
          else fail("instruction SPECIAL3 inconnue", curPc);
        } else fail("instruction SPECIAL3 inconnue", curPc);
        break;
      }
      default: fail("instruction inconnue", curPc); break;
    }
    r[0] = 0;
    if (wasDelay) npc = forced;
    if (err.empty()) pc = npc;
  }
  // Execute jusqu'au prochain syscall 3 (image) ou 10 (fin).
  bool runFrame(uint32_t mask = 0) {
    input = mask;
    frameDone = false;
    if (headless) clockMs += 16;
    long budget = 25000000;
    while (!frameDone && !exited && err.empty() && budget-- > 0) exec();
    if (budget <= 0 && err.empty()) fail("boucle infinie (syscall 3 manquant)", pc);
    if (frameDone) ++frame;
    return err.empty();
  }
  bool stepOneFrame(uint32_t mask) { return runFrame(mask); }

  void draw(pyx::Canvas& cv, int ox, int oy, int scale, bool smooth, bool scanlines) const {
    drawFrameBuffer(fb.data(), cv, ox, oy, scale, smooth, scanlines);
  }
};


// -------------------------------------------------------------- video GPXV
// En-tete 20 octets (magic GPXV, version u16=1, fps u16, largeur u16,
// hauteur u16, nb images u32, flags u32), puis chaque image : taille u32
// suivie de paires (nb pixels 1..255, couleur RGB332).
struct VideoGpx {
  std::vector<uint8_t> data;
  std::vector<uint32_t> offsets, sizes;
  std::vector<uint32_t> fb;
  int fps = 30, frameCount = 0, frame = 0;
  double time = 0;
  bool loop = true;

  void reset() {
    data.clear(); offsets.clear(); sizes.clear();
    fps = 30; frameCount = 0; frame = 0; time = 0;
    fb.assign(size_t(GW) * GH, 0xFF000000u);
  }
  bool loadBytes(const std::vector<uint8_t>& bytes, std::string* why = nullptr) {
    reset();
    auto fail = [&](const char* m) { if (why) *why = m; return false; };
    if (bytes.size() < 20 || std::memcmp(bytes.data(), "GPXV", 4) != 0) return fail("SIGNATURE GPXV ABSENTE");
    uint16_t ver = rd16le(bytes.data() + 4);
    int f = int(rd16le(bytes.data() + 6));
    int w = int(rd16le(bytes.data() + 8)), h = int(rd16le(bytes.data() + 10));
    uint32_t n = rd32le(bytes.data() + 12);
    if (ver != 1) return fail("VERSION GPXV NON GEREE");
    if (f < 1 || f > 120) return fail("FPS GPXV INVALIDE");
    if (w != GW || h != GH) return fail("DIMENSIONS GPXV 320X180 ATTENDUES");
    if (n < 1 || n > 200000) return fail("NOMBRE D'IMAGES GPXV INVALIDE");
    size_t p = 20;
    offsets.reserve(n); sizes.reserve(n);
    for (uint32_t i = 0; i < n; ++i) {
      if (p + 4 > bytes.size()) return fail("IMAGE GPXV TRONQUEE");
      uint32_t sz = rd32le(bytes.data() + p);
      p += 4;
      if (sz < 2 || p + sz > bytes.size()) return fail("DONNEES GPXV TRONQUEES");
      uint32_t px = 0, q = uint32_t(p), end = uint32_t(p + sz);
      while (q + 1 < end) {
        uint32_t cnt = bytes[q]; q += 2;
        if (cnt == 0) return fail("RLE GPXV INVALIDE");
        px += cnt;
        if (px > uint32_t(GW * GH)) return fail("RLE GPXV TROP LONG");
      }
      if (q != end || px != uint32_t(GW * GH)) return fail("IMAGE GPXV INCOMPLETE");
      offsets.push_back(uint32_t(p));
      sizes.push_back(sz);
      p += sz;
    }
    data = bytes;
    fps = f;
    frameCount = int(n);
    frame = 0; time = 0;
    if (!decodeFrame(0)) return fail("IMAGE GPXV ILLISIBLE");
    return true;
  }
  bool decodeFrame(int idx) {
    if (idx < 0 || idx >= frameCount || fb.size() != size_t(GW) * GH) return false;
    const uint8_t* p = data.data() + offsets[size_t(idx)];
    uint32_t sz = sizes[size_t(idx)], pos = 0, out = 0;
    while (pos + 1 < sz) {
      uint32_t cnt = p[pos++];
      uint32_t c = p[pos++];
      int rr = int((c >> 5) & 7), gg = int((c >> 2) & 7), bb = int(c & 3);
      uint32_t col = 0xFF000000u | (uint32_t(rr * 255 / 7) << 16) |
                     (uint32_t(gg * 255 / 7) << 8) | uint32_t(bb * 85);
      for (uint32_t k = 0; k < cnt && out < fb.size(); ++k) fb[out++] = col;
    }
    return out == fb.size();
  }
  void update(double dt) {
    if (frameCount <= 0) return;
    time += std::max(0.0, dt);
    double spf = 1.0 / double(fps);
    bool changed = false;
    while (time >= spf) {
      time -= spf;
      ++frame;
      if (frame >= frameCount) {
        if (loop) frame = 0;
        else { frame = frameCount - 1; time = 0; }
      }
      changed = true;
    }
    if (changed) decodeFrame(frame);
  }
  void draw(pyx::Canvas& cv, int ox, int oy, int scale, bool smooth, bool scanlines) const {
    drawFrameBuffer(fb.data(), cv, ox, oy, scale, smooth, scanlines);
  }
};

}  // namespace gpx
