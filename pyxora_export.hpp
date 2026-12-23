// Copyright (c) 2026 VIRTIX STUDIO. Tous droits réservés.
// Exports d'un projet .pyx vers GPX (.gpxg) et PSP/PPSSPP (EBOOT.PBP).
#pragma once
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <map>
#include <sstream>
#include <string>
#include <vector>

#include "pyxora.hpp"

namespace pyx {
namespace exp {

constexpr int GW = 16, COLS = 16, ROWS = 11;

struct Asset {
  char row[GW][GW];
  Asset() { std::memset(row, '.', sizeof row); }
};

struct Obj {
  int s = 0, cx = 0, cy = 0, solid = 1, speed = 150;
};

struct Project {
  std::vector<Asset> assets;
  std::vector<Obj> objs;
  int player = -1, total = 0, step = 320;
};

inline bool parseProject(const std::string& text, Project& p, int maxAssets = 64,
                         int maxObjs = 10000) {
  std::istringstream in(text);
  std::string tag;
  size_t n = 0, m = 0;
  if (maxAssets < 1 || maxObjs < 0) return false;
  if (!(in >> tag >> n) || tag != "S" || n == 0 || n > size_t(maxAssets)) return false;
  std::vector<Asset> a(n);
  for (auto& s : a) {
    for (int j = 0; j < GW; ++j) {
      std::string r;
      if (!(in >> r) || r.size() != size_t(GW)) return false;
      for (int i = 0; i < GW; ++i) s.row[j][i] = r[size_t(i)];
    }
  }
  if (!(in >> tag >> m) || tag != "O" || m > size_t(maxObjs)) return false;
  std::string line;
  std::getline(in, line);
  std::vector<Obj> o;
  o.reserve(m);
  while (o.size() < m && std::getline(in, line)) {
    if (line.find_first_not_of(" \t\r") == std::string::npos) continue;
    std::istringstream ls(line);
    int s = 0, cx = 0, cy = 0, sol = 1, speed = 150;
    if (!(ls >> s >> cx >> cy)) return false;
    if (s < 0 || s >= int(n) || cx < 0 || cx >= COLS || cy < 0 || cy >= ROWS) return false;
    if (ls >> sol) {
      if (!(ls >> speed)) speed = 150;
    } else {
      sol = s != 0 ? 1 : 0;
    }
    o.push_back(Obj{s, cx, cy, sol != 0 ? 1 : 0, speed});
  }
  if (o.size() != m) return false;
  p.assets = std::move(a);
  p.objs = std::move(o);
  p.player = -1;
  p.total = 0;
  for (int i = 0; i < int(p.objs.size()); ++i) {
    if (p.player < 0 && p.objs[size_t(i)].s == 0) p.player = i;
    if (p.objs[size_t(i)].s == 0) continue;
    if (!p.objs[size_t(i)].solid) ++p.total;
  }
  if (p.player < 0 && !p.objs.empty()) p.player = 0;
  if (p.player < 0) return false;
  int speed = p.objs[size_t(p.player)].speed;
  p.step = std::max(1, (speed * 256 * 2 + 120) / 240);
  return true;
}

inline bool flagsFor(const Project& p, int i, bool& player, bool& solid, bool& collect) {
  const Obj& o = p.objs[size_t(i)];
  player = i == p.player;
  solid = !player && o.solid != 0;
  collect = !player && o.solid == 0;
  return true;
}

inline uint32_t paletteColor(char ch, bool& ok) {
  Color c;
  ok = artColor(ch, c);
  return (uint32_t(c.r) << 16) | (uint32_t(c.g) << 8) | c.b;
}

// ------------------------------------------------------------ assembleur GPX
struct GpxAsm {
  std::vector<uint32_t> w;
  std::map<std::string, int> labels;
  struct Fix {
    int pos, pos2;
    std::string label;
    int kind;  // 0 = branche, 1 = saut, 2 = paire lui/ori, 3 = adresse absolue
  };
  std::vector<Fix> fixes;

  int here() const { return int(w.size()); }
  void label(const std::string& n) { labels[n] = here(); }
  void emit(uint32_t v) { w.push_back(v); }
  void r(int fn, int rd, int rs, int rt, int sh = 0) {
    emit((uint32_t(fn) & 63) | ((uint32_t(rs) & 31) << 21) | ((uint32_t(rt) & 31) << 16) |
         ((uint32_t(rd) & 31) << 11) | ((uint32_t(sh) & 31) << 6));
  }
  void i(int op, int rt, int rs, int imm) {
    emit((uint32_t(op) << 26) | ((uint32_t(rs) & 31) << 21) | ((uint32_t(rt) & 31) << 16) |
         (uint32_t(imm) & 0xFFFF));
  }
  void addi(int rt, int rs, int imm) { i(9, rt, rs, imm); }
  void andi(int rt, int rs, int imm) { i(12, rt, rs, imm); }
  void ori(int rt, int rs, int imm) { i(13, rt, rs, imm); }
  void lui(int rt, int hi) { i(15, rt, 0, hi); }
  void lw(int rt, int off, int rs) { i(0x23, rt, rs, off); }
  void sw(int rt, int off, int rs) { i(0x2B, rt, rs, off); }
  void addu(int rd, int rs, int rt) { r(0x21, rd, rs, rt); }
  void sub(int rd, int rs, int rt) { r(0x23, rd, rs, rt); }
  void slt(int rd, int rs, int rt) { r(0x2A, rd, rs, rt); }
  void sll(int rd, int rt, int sh) { r(0x00, rd, 0, rt, sh); }
  void srl(int rd, int rt, int sh) { r(0x02, rd, 0, rt, sh); }
  void jr(int rs) { r(0x08, 0, rs, 0); }
  void sys() { r(0x0C, 0, 0, 0); }
  void li(int rt, uint32_t v) {
    int32_t sv = int32_t(v);
    if (sv >= -32768 && sv <= 32767) {
      addi(rt, 0, sv);
    } else {
      lui(rt, int((v >> 16) & 0xFFFF));
      if (v & 0xFFFF) ori(rt, rt, int(v & 0xFFFF));
    }
  }
  void la(int rt, const std::string& lbl) {
    int p1 = here();
    emit((0xFu << 26) | (uint32_t(rt) << 16));
    int p2 = here();
    emit((0xDu << 26) | (uint32_t(rt) << 21) | (uint32_t(rt) << 16));
    fixes.push_back({p1, p2, lbl, 2});
  }
  void br(int op, int rs, int rt, const std::string& lbl) {
    int pos = here();
    emit((uint32_t(op) << 26) | ((uint32_t(rs) & 31) << 21) | ((uint32_t(rt) & 31) << 16));
    fixes.push_back({pos, 0, lbl, 0});
  }
  void beq(int rs, int rt, const std::string& lbl) { br(4, rs, rt, lbl); }
  void bne(int rs, int rt, const std::string& lbl) { br(5, rs, rt, lbl); }
  void j(const std::string& lbl) {
    int pos = here();
    emit(2u << 26);
    fixes.push_back({pos, 0, lbl, 1});
  }
  void jal(const std::string& lbl) {
    int pos = here();
    emit(3u << 26);
    fixes.push_back({pos, 0, lbl, 1});
  }
  void word(uint32_t v) { emit(v); }
  void wordLabel(const std::string& lbl) {
    int pos = here();
    emit(0);
    fixes.push_back({pos, 0, lbl, 3});
  }
  std::vector<uint8_t> finish() {
    for (const auto& f : fixes) {
      auto it = labels.find(f.label);
      int target = it == labels.end() ? 0 : it->second;
      if (f.kind == 0) {
        int off = target - (f.pos + 1);
        w[size_t(f.pos)] |= uint32_t(off) & 0xFFFF;
      } else if (f.kind == 1) {
        uint32_t addr = (0x1000u + uint32_t(target) * 4u) >> 2;
        w[size_t(f.pos)] = (w[size_t(f.pos)] & 0xFC000000u) | (addr & 0x03FFFFFFu);
      } else if (f.kind == 2) {
        uint32_t addr = 0x1000u + uint32_t(target) * 4u;
        w[size_t(f.pos)] = (w[size_t(f.pos)] & 0xFFFF0000u) | ((addr >> 16) & 0xFFFFu);
        w[size_t(f.pos2)] = (w[size_t(f.pos2)] & 0xFFFF0000u) | (addr & 0xFFFFu);
      } else if (f.kind == 3) {
        w[size_t(f.pos)] = 0x1000u + uint32_t(target) * 4u;
      }
    }
    auto it = labels.find("start");
    uint32_t entry = it == labels.end() ? 0x1000u : 0x1000u + uint32_t(it->second) * 4u;
    uint32_t size = uint32_t(w.size()) * 4u;
    std::vector<uint8_t> out;
    out.reserve(14 + size);
    const char magic[4] = {'G', 'P', 'X', 'G'};
    out.insert(out.end(), magic, magic + 4);
    auto u16 = [&](uint16_t v) {
      out.push_back(uint8_t(v));
      out.push_back(uint8_t(v >> 8));
    };
    auto u32 = [&](uint32_t v) {
      for (int k = 0; k < 4; ++k) out.push_back(uint8_t(v >> (8 * k)));
    };
    u16(1);
    u32(entry);
    u32(size);
    for (uint32_t x : w) u32(x);
    return out;
  }
};

inline std::vector<uint8_t> exportGpx(const std::string& projectText) {
  Project p;
  if (!parseProject(projectText, p)) return {};
  GpxAsm a;
  const int R2 = 2, R4 = 4, R5 = 5, R6 = 6, R7 = 7, R9 = 9, R10 = 10, R11 = 11;
  const int R12 = 12, R13 = 13, R14 = 14, R15 = 15, R16 = 16, R17 = 17, R18 = 18, R19 = 19;
  const int R20 = 20, R21 = 21, R22 = 22, R23 = 23, R24 = 24, R25 = 25, R26 = 26, R27 = 27, R28 = 28;
  auto setColor = [&](int r, int g, int b) {
    a.addi(R4, 0, r);
    a.addi(R5, 0, g);
    a.addi(R6, 0, b);
    a.addi(R2, 0, 1);
    a.sys();
  };
  auto call = [&](int n) { a.addi(R2, 0, n); a.sys(); };

  a.label("start");
  a.la(R20, "objects");
  a.la(R24, "sprites");
  a.li(R21, uint32_t(p.objs.size()));
  a.li(R27, uint32_t(p.total));
  const Obj& pl = p.objs[size_t(p.player)];
  a.li(R22, uint32_t(pl.cx * 16 * 256));
  a.li(R23, uint32_t(pl.cy * 16 * 256));
  a.li(R25, uint32_t(p.step));
  a.li(R26, 0);
  a.li(R28, 0);

  a.label("frame");
  a.beq(R28, 0, "bg_normal");
  setColor(16, 60, 30);
  a.j("bg_done");
  a.label("bg_normal");
  setColor(16, 18, 30);
  a.label("bg_done");
  call(5);  // efface l'ecran avec la couleur stockee
  call(4);  // entrees dans R2
  a.addu(R9, R2, 0);

  auto tryMove = [&](int bit, bool horiz, bool positive) {
    std::string skipped = "mv_skip_" + std::to_string(a.here());
    std::string done = "mv_done_" + std::to_string(a.here());
    a.andi(R10, R9, bit);
    a.beq(R10, 0, skipped);
    int dst = horiz ? R22 : R23;
    if (horiz) {
      if (positive) a.addu(R11, R22, R25);
      else a.sub(R11, R22, R25);
      a.srl(R4, R11, 8);
      a.srl(R5, R23, 8);
    } else {
      if (positive) a.addu(R11, R23, R25);
      else a.sub(R11, R23, R25);
      a.srl(R4, R22, 8);
      a.srl(R5, R11, 8);
    }
    a.jal("blocked");
    a.bne(R2, 0, skipped);
    a.addu(dst, R11, 0);
    a.label(skipped);
    (void)done;
  };
  tryMove(1, true, false);   // gauche
  tryMove(2, true, true);    // droite
  tryMove(4, false, false);  // saut = haut

  // Collecte des objets non solides.
  a.addu(R10, R20, 0);
  a.addu(R11, R21, 0);
  a.label("col_loop");
  a.beq(R11, 0, "col_done");
  a.lw(R12, 12, R10);
  a.andi(R12, R12, 2);
  a.beq(R12, 0, "col_next");
  a.lw(R12, 16, R10);
  a.bne(R12, 0, "col_next");
  a.lw(R13, 4, R10);
  a.sll(R13, R13, 4);
  a.lw(R14, 8, R10);
  a.sll(R14, R14, 4);
  a.srl(R15, R22, 8);
  a.srl(R16, R23, 8);
  a.addi(R17, R15, 3);
  a.addi(R18, R13, 16);
  a.slt(R19, R17, R18);
  a.beq(R19, 0, "col_next");
  a.addi(R17, R15, 13);
  a.slt(R19, R13, R17);
  a.beq(R19, 0, "col_next");
  a.addi(R17, R16, 3);
  a.addi(R18, R14, 16);
  a.slt(R19, R17, R18);
  a.beq(R19, 0, "col_next");
  a.addi(R17, R16, 13);
  a.slt(R19, R14, R17);
  a.beq(R19, 0, "col_next");
  a.addi(R12, 0, 1);
  a.sw(R12, 16, R10);
  a.addi(R26, R26, 1);
  a.slt(R19, R26, R27);
  a.bne(R19, 0, "col_next");
  a.addi(R28, 0, 1);
  a.label("col_next");
  a.addi(R10, R10, 20);
  a.addi(R11, R11, -1);
  a.j("col_loop");
  a.label("col_done");

  // Dessin des objets et du joueur.
  a.addu(R10, R20, 0);
  a.addu(R11, R21, 0);
  a.label("draw_loop");
  a.beq(R11, 0, "draw_done");
  a.lw(R12, 12, R10);
  a.andi(R13, R12, 2);
  a.beq(R13, 0, "draw_vis");
  a.lw(R13, 16, R10);
  a.bne(R13, 0, "draw_next");
  a.label("draw_vis");
  a.lw(R4, 0, R10);
  a.lw(R5, 4, R10);
  a.sll(R5, R5, 4);
  a.addi(R5, R5, 32);
  a.lw(R6, 8, R10);
  a.sll(R6, R6, 4);
  a.addi(R6, R6, 2);
  a.andi(R13, R12, 4);
  a.beq(R13, 0, "draw_go");
  a.srl(R5, R22, 8);
  a.addi(R5, R5, 32);
  a.srl(R6, R23, 8);
  a.addi(R6, R6, 2);
  a.label("draw_go");
  a.jal("drawSprite");
  a.label("draw_next");
  a.addi(R10, R10, 20);
  a.addi(R11, R11, -1);
  a.j("draw_loop");
  a.label("draw_done");
  call(3);
  a.andi(R10, R9, 8);
  a.beq(R10, 0, "frame");
  call(10);
  a.j("frame");

  // Sous-programme : collision du joueur avec les objets solides et les bords.
  // R4 = x px, R5 = y px -> R2 = 1 si bloque.
  a.label("blocked");
  a.slt(R2, R4, 0);
  a.bne(R2, 0, "blk_yes");
  a.slt(R2, R5, 0);
  a.bne(R2, 0, "blk_yes");
  a.addi(R16, 0, 240);
  a.slt(R2, R16, R4);
  a.bne(R2, 0, "blk_yes");
  a.addi(R16, 0, 160);
  a.slt(R2, R16, R5);
  a.bne(R2, 0, "blk_yes");
  a.addu(R12, R20, 0);
  a.addu(R13, R21, 0);
  a.label("blk_loop");
  a.beq(R13, 0, "blk_no");
  a.lw(R14, 12, R12);
  a.andi(R14, R14, 1);
  a.beq(R14, 0, "blk_next");
  a.lw(R14, 4, R12);
  a.sll(R14, R14, 4);
  a.lw(R15, 8, R12);
  a.sll(R15, R15, 4);
  a.addi(R16, R4, 3);
  a.addi(R17, R14, 16);
  a.slt(R18, R16, R17);
  a.beq(R18, 0, "blk_next");
  a.addi(R16, R4, 13);
  a.slt(R18, R14, R16);
  a.beq(R18, 0, "blk_next");
  a.addi(R16, R5, 3);
  a.addi(R17, R15, 16);
  a.slt(R18, R16, R17);
  a.beq(R18, 0, "blk_next");
  a.addi(R16, R5, 13);
  a.slt(R18, R15, R16);
  a.beq(R18, 0, "blk_next");
  a.addi(R2, 0, 1);
  a.jr(31);
  a.label("blk_next");
  a.addi(R12, R12, 20);
  a.addi(R13, R13, -1);
  a.j("blk_loop");
  a.label("blk_no");
  a.addi(R2, 0, 0);
  a.jr(31);
  a.label("blk_yes");
  a.addi(R2, 0, 1);
  a.jr(31);

  // Sous-programme : dessine un sprite (R4 = index, R5 = x, R6 = y).
  a.label("drawSprite");
  a.sll(R12, R4, 2);
  a.addu(R12, R24, R12);
  a.lw(R13, 0, R12);
  a.lw(R14, 0, R13);
  a.addi(R13, R13, 4);
  a.addu(R15, R5, 0);
  a.addu(R16, R6, 0);
  a.label("ds_loop");
  a.beq(R14, 0, "ds_done");
  a.lw(R17, 0, R13);
  a.lw(R18, 4, R13);
  a.addi(R13, R13, 8);
  a.srl(R4, R17, 16);
  a.andi(R4, R4, 255);
  a.srl(R5, R17, 8);
  a.andi(R5, R5, 255);
  a.andi(R6, R17, 255);
  a.addi(R2, 0, 1);
  a.sys();
  a.andi(R4, R18, 255);
  a.addu(R4, R4, R15);
  a.srl(R5, R18, 16);
  a.addu(R5, R5, R16);
  a.addi(R6, 0, 1);
  a.addi(R7, 0, 1);
  a.addi(R2, 0, 2);
  a.sys();
  a.addi(R14, R14, -1);
  a.j("ds_loop");
  a.label("ds_done");
  a.jr(31);

  // Donnees : table des sprites puis objets (20 octets par objet).
  a.label("sprites");
  for (size_t s = 0; s < p.assets.size(); ++s) a.wordLabel("spr" + std::to_string(s));
  for (size_t s = 0; s < p.assets.size(); ++s) {
    struct Px { uint32_t color, pos; };
    std::vector<Px> px;
    for (int j = 0; j < GW; ++j)
      for (int i = 0; i < GW; ++i) {
        bool ok = false;
        uint32_t col = paletteColor(p.assets[s].row[j][i], ok);
        if (ok) px.push_back({col, uint32_t(i) | (uint32_t(j) << 16)});
      }
    a.label("spr" + std::to_string(s));
    a.word(uint32_t(px.size()));
    for (const auto& q : px) {
      a.word(q.color);
      a.word(q.pos);
    }
  }
  a.label("objects");
  for (int i = 0; i < int(p.objs.size()); ++i) {
    bool player = false, solid = false, collect = false;
    flagsFor(p, i, player, solid, collect);
    uint32_t flags = player ? 4u : (solid ? 1u : 2u);
    a.word(uint32_t(p.objs[size_t(i)].s));
    a.word(uint32_t(p.objs[size_t(i)].cx));
    a.word(uint32_t(p.objs[size_t(i)].cy));
    a.word(flags);
    a.word(0);
  }
  return a.finish();
}

// ------------------------------------------------------- assembleur MIPS PSP
struct MipsAsm {
  static constexpr uint32_t BASE = 0x08804000u;
  std::vector<uint32_t> w;
  std::map<std::string, int> labels;
  struct Fix {
    int pos, pos2;
    std::string label;
    int kind;  // 0 = branche, 1 = j/jal, 2 = paire lui/ori
  };
  std::vector<Fix> fixes;

  int here() const { return int(w.size()); }
  void label(const std::string& n) { labels[n] = here(); }
  void emit(uint32_t v) { w.push_back(v); }
  void r(int fn, int rd, int rs, int rt, int sh = 0) {
    emit((uint32_t(fn) & 63) | ((uint32_t(rs) & 31) << 21) | ((uint32_t(rt) & 31) << 16) |
         ((uint32_t(rd) & 31) << 11) | ((uint32_t(sh) & 31) << 6));
  }
  void i(int op, int rt, int rs, int imm) {
    emit((uint32_t(op) << 26) | ((uint32_t(rs) & 31) << 21) | ((uint32_t(rt) & 31) << 16) |
         (uint32_t(imm) & 0xFFFF));
  }
  void addiu(int rt, int rs, int imm) { i(9, rt, rs, imm); }
  void andi(int rt, int rs, int imm) { i(0x0C, rt, rs, imm); }
  void ori(int rt, int rs, int imm) { i(0x0D, rt, rs, imm); }
  void lui(int rt, int hi) { i(0x0F, rt, 0, hi); }
  void lw(int rt, int off, int rs) { i(0x23, rt, rs, off); }
  void sw(int rt, int off, int rs) { i(0x2B, rt, rs, off); }
  void addu(int rd, int rs, int rt) { r(0x21, rd, rs, rt); }
  void subu(int rd, int rs, int rt) { r(0x23, rd, rs, rt); }
  void slt(int rd, int rs, int rt) { r(0x2A, rd, rs, rt); }
  void sltu(int rd, int rs, int rt) { r(0x2B, rd, rs, rt); }
  void sll(int rd, int rt, int sh) { r(0x00, rd, 0, rt, sh); }
  void srl(int rd, int rt, int sh) { r(0x02, rd, 0, rt, sh); }
  void nop() { emit(0); }
  void syscallOp(uint32_t op) { emit(op); }
  void li(int rt, uint32_t v) {
    int32_t sv = int32_t(v);
    if (sv >= -32768 && sv <= 32767) {
      addiu(rt, 0, sv);
    } else {
      lui(rt, int((v >> 16) & 0xFFFF));
      if (v & 0xFFFF) ori(rt, rt, int(v & 0xFFFF));
    }
  }
  void la(int rt, const std::string& lbl) {
    int p1 = here();
    emit((0xFu << 26) | (uint32_t(rt) << 16));
    int p2 = here();
    emit((0xDu << 26) | (uint32_t(rt) << 21) | (uint32_t(rt) << 16));
    fixes.push_back({p1, p2, lbl, 2});
  }
  void br(int op, int rs, int rt, const std::string& lbl) {
    int pos = here();
    emit((uint32_t(op) << 26) | ((uint32_t(rs) & 31) << 21) | ((uint32_t(rt) & 31) << 16));
    nop();  // delai de branche
    fixes.push_back({pos, 0, lbl, 0});
  }
  void beq(int rs, int rt, const std::string& lbl) { br(4, rs, rt, lbl); }
  void bne(int rs, int rt, const std::string& lbl) { br(5, rs, rt, lbl); }
  void jump(int op, const std::string& lbl) {
    int pos = here();
    emit(uint32_t(op) << 26);
    nop();
    fixes.push_back({pos, 0, lbl, 1});
  }
  void j(const std::string& lbl) { jump(2, lbl); }
  void jal(const std::string& lbl) { jump(3, lbl); }
  void jr(int rs) {
    r(0x08, 0, rs, 0);
    nop();
  }
  void word(uint32_t v) { emit(v); }
  std::vector<uint32_t> finish() {
    for (const auto& f : fixes) {
      auto it = labels.find(f.label);
      int target = it == labels.end() ? 0 : it->second;
      if (f.kind == 0) {
        int off = target - (f.pos + 1);
        w[size_t(f.pos)] |= uint32_t(off) & 0xFFFF;
      } else if (f.kind == 1) {
        uint32_t addr = (BASE + uint32_t(target) * 4u) >> 2;
        w[size_t(f.pos)] = (w[size_t(f.pos)] & 0xFC000000u) | (addr & 0x03FFFFFFu);
      } else if (f.kind == 2) {
        uint32_t addr = BASE + uint32_t(target) * 4u;
        w[size_t(f.pos)] = (w[size_t(f.pos)] & 0xFFFF0000u) | ((addr >> 16) & 0xFFFFu);
        w[size_t(f.pos2)] = (w[size_t(f.pos2)] & 0xFFFF0000u) | (addr & 0xFFFFu);
      }
    }
    return w;
  }
};

inline void put16(std::vector<uint8_t>& o, uint16_t v) {
  o.push_back(uint8_t(v));
  o.push_back(uint8_t(v >> 8));
}
inline void put32(std::vector<uint8_t>& o, uint32_t v) {
  for (int k = 0; k < 4; ++k) o.push_back(uint8_t(v >> (8 * k)));
}

inline std::vector<uint8_t> makeElf(const std::vector<uint32_t>& words) {
  const uint32_t size = uint32_t(words.size()) * 4u;
  const uint32_t off = 0x100;
  std::vector<uint8_t> f;
  f.reserve(off + size);
  const uint8_t ident[16] = {0x7F, 'E', 'L', 'F', 1, 1, 1, 0, 0, 0, 0, 0, 0, 0, 0, 0};
  f.insert(f.end(), ident, ident + 16);
  put16(f, 2);             // ET_EXEC
  put16(f, 8);             // EM_MIPS
  put32(f, 1);             // version
  put32(f, MipsAsm::BASE); // entree
  put32(f, 52);            // phoff
  put32(f, 0);             // shoff
  put32(f, 0);             // flags
  put16(f, 52);            // ehsize
  put16(f, 32);            // phentsize
  put16(f, 1);             // phnum
  put16(f, 0);             // shentsize
  put16(f, 0);             // shnum
  put16(f, 0);             // shstrndx
  // Segment PT_LOAD unique.
  put32(f, 1);
  put32(f, off);
  put32(f, MipsAsm::BASE);
  put32(f, MipsAsm::BASE);
  put32(f, size);
  put32(f, size);
  put32(f, 7);
  put32(f, 0x1000);
  while (f.size() < off) f.push_back(0);
  for (uint32_t x : words) put32(f, x);
  return f;
}

inline std::vector<uint8_t> exportPspElf(const std::string& projectText) {
  Project p;
  if (!parseProject(projectText, p)) return {};
  MipsAsm a;
  const int ZERO = 0, V0 = 2, A0 = 4, A1 = 5, A2 = 6, A3 = 7;
  const int T0 = 8, T1 = 9, T2 = 10, T3 = 11, T4 = 12, T5 = 13, T6 = 14, T7 = 15;
  const int S0 = 16, S1 = 17, S2 = 18, S3 = 19, S4 = 20, S5 = 21, S6 = 22, S7 = 23;
  const int T8 = 24, T9 = 25, K0 = 26, GP = 28, SP = 29, RA = 31;
  // Appels HLE PPSSPP : module 14 = sceDisplay, module 13 = sceCtrl.
  const uint32_t SC_SETMODE = 0x0000000Cu | (14u << 18) | (0u << 6);
  const uint32_t SC_SETFMB = 0x0000000Cu | (14u << 18) | (1u << 6);
  const uint32_t SC_WAIT = 0x0000000Cu | (14u << 18) | (4u << 6);
  const uint32_t SC_CTRL = 0x0000000Cu | (13u << 18) | (5u << 6);

  a.label("start");
  a.li(A0, 0);
  a.li(A1, 480);
  a.li(A2, 272);
  a.syscallOp(SC_SETMODE);
  a.li(A0, 0x04000000);
  a.li(A1, 512);
  a.li(A2, 3);
  a.li(A3, 0);
  a.syscallOp(SC_SETFMB);
  a.li(S0, 0x44000000);
  a.la(S1, "objects");
  a.la(K0, "sprites");
  a.li(T8, uint32_t(p.objs.size()));
  a.li(T9, uint32_t(p.total));
  const Obj& pl = p.objs[size_t(p.player)];
  a.li(S3, uint32_t(pl.cx * 16 * 256));
  a.li(S4, uint32_t(pl.cy * 16 * 256));
  a.li(S5, uint32_t(p.step));
  a.li(S6, 0);
  a.li(S7, 0);

  // Efface une fois tout l'ecran en noir.
  a.li(T0, 0xFF000000);
  a.addu(T1, S0, ZERO);
  a.li(T2, 272);
  a.label("init_row");
  a.addu(T3, T1, ZERO);
  a.li(T4, 480);
  a.label("init_col");
  a.sw(T0, 0, T3);
  a.addiu(T3, T3, 4);
  a.addiu(T4, T4, -1);
  a.bne(T4, ZERO, "init_col");
  a.addiu(T1, T1, 2048);
  a.addiu(T2, T2, -1);
  a.bne(T2, ZERO, "init_row");

  a.label("frame");
  a.la(A0, "padbuf");
  a.li(A1, 1);
  a.syscallOp(SC_CTRL);
  a.la(T0, "padbuf");
  a.lw(S2, 4, T0);

  auto moveAxis = [&](int mask, bool horiz, bool positive, const std::string& skip) {
    a.andi(T0, S2, mask);
    a.beq(T0, ZERO, skip);
    int dst = horiz ? S3 : S4;
    if (horiz) {
      if (positive) a.addu(T1, S3, S5);
      else a.subu(T1, S3, S5);
      a.srl(A0, T1, 8);
      a.srl(A1, S4, 8);
    } else {
      if (positive) a.addu(T1, S4, S5);
      else a.subu(T1, S4, S5);
      a.srl(A0, S3, 8);
      a.srl(A1, T1, 8);
    }
    a.jal("blocked");
    a.bne(V0, ZERO, skip);
    a.addu(dst, T1, ZERO);
    a.label(skip);
  };
  moveAxis(0x80, true, false, "no_left");
  moveAxis(0x20, true, true, "no_right");
  moveAxis(0x10, false, false, "no_up");
  moveAxis(0x40, false, true, "no_down");

  // Collecte.
  a.addu(GP, S1, ZERO);
  a.addu(SP, T8, ZERO);
  a.label("col_loop");
  a.beq(SP, ZERO, "col_done");
  a.lw(T0, 12, GP);
  a.andi(T0, T0, 2);
  a.beq(T0, ZERO, "col_next");
  a.lw(T0, 16, GP);
  a.bne(T0, ZERO, "col_next");
  a.lw(T1, 4, GP);
  a.sll(T1, T1, 4);
  a.lw(T2, 8, GP);
  a.sll(T2, T2, 4);
  a.srl(T3, S3, 8);
  a.srl(T4, S4, 8);
  a.addiu(T5, T3, 3);
  a.addiu(T6, T1, 16);
  a.sltu(T7, T5, T6);
  a.beq(T7, ZERO, "col_next");
  a.addiu(T5, T3, 13);
  a.sltu(T7, T1, T5);
  a.beq(T7, ZERO, "col_next");
  a.addiu(T5, T4, 3);
  a.addiu(T6, T2, 16);
  a.sltu(T7, T5, T6);
  a.beq(T7, ZERO, "col_next");
  a.addiu(T5, T4, 13);
  a.sltu(T7, T2, T5);
  a.beq(T7, ZERO, "col_next");
  a.li(T0, 1);
  a.sw(T0, 16, GP);
  a.addiu(S6, S6, 1);
  a.sltu(T7, S6, T9);
  a.bne(T7, ZERO, "col_next");
  a.li(S7, 1);
  a.label("col_next");
  a.addiu(GP, GP, 20);
  a.addiu(SP, SP, -1);
  a.j("col_loop");
  a.label("col_done");

  // Efface la zone de jeu (256 x 176) avec le fond courant.
  a.li(T0, 0xFF1E1210);
  a.beq(S7, ZERO, "bg_ok");
  a.li(T0, 0xFF1E3C10);
  a.label("bg_ok");
  a.li(T1, 98752);
  a.addu(T1, T1, S0);
  a.li(T2, 176);
  a.label("clr_row");
  a.addu(T3, T1, ZERO);
  a.li(T4, 256);
  a.label("clr_col");
  a.sw(T0, 0, T3);
  a.addiu(T3, T3, 4);
  a.addiu(T4, T4, -1);
  a.bne(T4, ZERO, "clr_col");
  a.addiu(T1, T1, 1024);
  a.addiu(T2, T2, -1);
  a.bne(T2, ZERO, "clr_row");

  // Dessin des objets et du joueur dans la VRAM.
  a.addu(GP, S1, ZERO);
  a.addu(SP, T8, ZERO);
  a.label("draw_loop");
  a.beq(SP, ZERO, "draw_done");
  a.lw(T0, 12, GP);
  a.andi(T1, T0, 2);
  a.beq(T1, ZERO, "draw_vis");
  a.lw(T1, 16, GP);
  a.bne(T1, ZERO, "draw_next");
  a.label("draw_vis");
  a.lw(A0, 0, GP);
  a.lw(A1, 4, GP);
  a.sll(A1, A1, 4);
  a.addiu(A1, A1, 112);
  a.lw(A2, 8, GP);
  a.sll(A2, A2, 4);
  a.addiu(A2, A2, 48);
  a.andi(T1, T0, 4);
  a.beq(T1, ZERO, "draw_go");
  a.srl(A1, S3, 8);
  a.addiu(A1, A1, 112);
  a.srl(A2, S4, 8);
  a.addiu(A2, A2, 48);
  a.label("draw_go");
  a.jal("drawSprite");
  a.label("draw_next");
  a.addiu(GP, GP, 20);
  a.addiu(SP, SP, -1);
  a.j("draw_loop");
  a.label("draw_done");
  a.syscallOp(SC_WAIT);
  a.j("frame");

  // Collision : A0 = x px, A1 = y px -> V0 = 1 si bloque. Ne touche pas T1.
  a.label("blocked");
  a.li(T0, 240);
  a.sltu(T2, T0, A0);
  a.bne(T2, ZERO, "blk_yes");
  a.li(T0, 160);
  a.sltu(T2, T0, A1);
  a.bne(T2, ZERO, "blk_yes");
  a.addu(T2, S1, ZERO);
  a.addu(T3, T8, ZERO);
  a.label("blk_loop");
  a.beq(T3, ZERO, "blk_no");
  a.lw(T4, 12, T2);
  a.andi(T4, T4, 1);
  a.beq(T4, ZERO, "blk_next");
  a.lw(T4, 4, T2);
  a.sll(T4, T4, 4);
  a.lw(T5, 8, T2);
  a.sll(T5, T5, 4);
  a.addiu(T6, A0, 3);
  a.addiu(T7, T4, 16);
  a.sltu(T0, T6, T7);
  a.beq(T0, ZERO, "blk_next");
  a.addiu(T6, A0, 13);
  a.sltu(T0, T4, T6);
  a.beq(T0, ZERO, "blk_next");
  a.addiu(T6, A1, 3);
  a.addiu(T7, T5, 16);
  a.sltu(T0, T6, T7);
  a.beq(T0, ZERO, "blk_next");
  a.addiu(T6, A1, 13);
  a.sltu(T0, T5, T6);
  a.beq(T0, ZERO, "blk_next");
  a.li(V0, 1);
  a.jr(RA);
  a.label("blk_next");
  a.addiu(T2, T2, 20);
  a.addiu(T3, T3, -1);
  a.j("blk_loop");
  a.label("blk_no");
  a.addu(V0, ZERO, ZERO);
  a.jr(RA);
  a.label("blk_yes");
  a.li(V0, 1);
  a.jr(RA);

  // Sprite 16x16 : A0 = index, A1 = x ecran, A2 = y ecran.
  a.label("drawSprite");
  a.sll(T0, A0, 10);
  a.addu(T0, T0, K0);
  a.sll(T1, A2, 11);
  a.addu(T1, T1, S0);
  a.sll(T2, A1, 2);
  a.addu(T1, T1, T2);
  a.li(T3, 16);
  a.label("ds_row");
  a.addu(T4, T0, ZERO);
  a.addu(T5, T1, ZERO);
  a.li(T6, 16);
  a.label("ds_col");
  a.lw(T7, 0, T4);
  a.beq(T7, ZERO, "ds_skip");
  a.sw(T7, 0, T5);
  a.label("ds_skip");
  a.addiu(T4, T4, 4);
  a.addiu(T5, T5, 4);
  a.addiu(T6, T6, -1);
  a.bne(T6, ZERO, "ds_col");
  a.addiu(T0, T0, 64);
  a.addiu(T1, T1, 2048);
  a.addiu(T3, T3, -1);
  a.bne(T3, ZERO, "ds_row");
  a.jr(RA);

  // Donnees.
  a.label("padbuf");
  for (int k = 0; k < 4; ++k) a.word(0);
  a.label("sprites");
  for (size_t s = 0; s < p.assets.size(); ++s) {
    for (int j = 0; j < GW; ++j)
      for (int i = 0; i < GW; ++i) {
        bool ok = false;
        uint32_t col = paletteColor(p.assets[s].row[j][i], ok);
        if (!ok) {
          a.word(0);
        } else {
          uint32_t r = (col >> 16) & 255, g = (col >> 8) & 255, b = col & 255;
          a.word(0xFF000000u | (b << 16) | (g << 8) | r);
        }
      }
  }
  a.label("objects");
  for (int i = 0; i < int(p.objs.size()); ++i) {
    bool player = false, solid = false, collect = false;
    flagsFor(p, i, player, solid, collect);
    uint32_t flags = player ? 4u : (solid ? 1u : 2u);
    a.word(uint32_t(p.objs[size_t(i)].s));
    a.word(uint32_t(p.objs[size_t(i)].cx));
    a.word(uint32_t(p.objs[size_t(i)].cy));
    a.word(flags);
    a.word(0);
  }
  std::vector<uint32_t> words = a.finish();
  if (words.size() * 4 > 0x100000) return {};
  return makeElf(words);
}

inline std::vector<uint8_t> makeSfo(const std::string& title) {
  struct Entry {
    std::string key;
    uint16_t fmt;
    std::vector<uint8_t> data;
    uint32_t maxLen;
  };
  auto utf8 = [](const std::string& s) {
    Entry e;
    e.fmt = 0x0204;
    e.data.assign(s.begin(), s.end());
    e.data.push_back(0);
    e.maxLen = (uint32_t(e.data.size()) + 3u) & ~3u;
    return e;
  };
  auto integer = [](uint32_t v) {
    Entry e;
    e.fmt = 0x0404;
    for (int k = 0; k < 4; ++k) e.data.push_back(uint8_t(v >> (8 * k)));
    e.maxLen = 4;
    return e;
  };
  std::vector<Entry> es;
  Entry e = integer(1);
  e.key = "BOOTABLE";
  es.push_back(e);
  e = utf8("MG");
  e.key = "CATEGORY";
  es.push_back(e);
  e = utf8("PYXR00001");
  e.key = "DISC_ID";
  es.push_back(e);
  e = utf8("1.00");
  e.key = "DISC_VERSION";
  es.push_back(e);
  e = integer(1);
  e.key = "PARENTAL_LEVEL";
  es.push_back(e);
  e = utf8("1.00");
  e.key = "PSP_SYSTEM_VER";
  es.push_back(e);
  e = integer(0x8000);
  e.key = "REGION";
  es.push_back(e);
  e = utf8(title);
  e.key = "TITLE";
  es.push_back(e);

  uint32_t keySize = 0, dataSize = 0;
  std::vector<uint16_t> keyOff;
  std::vector<uint32_t> dataOff;
  for (const auto& x : es) {
    keyOff.push_back(uint16_t(keySize));
    keySize += uint32_t(x.key.size()) + 1;
    dataOff.push_back(dataSize);
    dataSize += x.maxLen;
  }
  const uint32_t indexStart = 20;
  const uint32_t keyStart = indexStart + uint32_t(es.size()) * 16;
  const uint32_t dataStart = (keyStart + keySize + 3u) & ~3u;
  std::vector<uint8_t> out;
  put32(out, 0x46535000u);
  put32(out, 0x00000101u);
  put32(out, keyStart);
  put32(out, dataStart);
  put32(out, uint32_t(es.size()));
  for (size_t i = 0; i < es.size(); ++i) {
    put16(out, keyOff[i]);
    put16(out, es[i].fmt);
    put32(out, uint32_t(es[i].data.size()));
    put32(out, es[i].maxLen);
    put32(out, dataOff[i]);
  }
  for (const auto& x : es) {
    out.insert(out.end(), x.key.begin(), x.key.end());
    out.push_back(0);
  }
  while (out.size() < dataStart) out.push_back(0);
  for (const auto& x : es) {
    out.insert(out.end(), x.data.begin(), x.data.end());
    for (uint32_t k = uint32_t(x.data.size()); k < x.maxLen; ++k) out.push_back(0);
  }
  return out;
}

inline std::vector<uint8_t> wrapPbp(const std::vector<uint8_t>& elf,
                                    const std::vector<uint8_t>& sfo) {
  std::vector<uint8_t> out;
  const uint32_t start = 0x28;
  const uint32_t sfoEnd = start + uint32_t(sfo.size());
  const uint32_t elfStart = sfoEnd;
  const uint32_t end = elfStart + uint32_t(elf.size());
  const char magic[4] = {0, 'P', 'B', 'P'};
  out.insert(out.end(), magic, magic + 4);
  put32(out, 0x00010000u);
  put32(out, start);     // PARAM.SFO
  put32(out, sfoEnd);    // ICON0
  put32(out, sfoEnd);    // ICON1
  put32(out, sfoEnd);    // PIC0
  put32(out, sfoEnd);    // PIC1
  put32(out, sfoEnd);    // SND0
  put32(out, elfStart);  // DATA.PSP
  put32(out, end);       // DATA.PSAR
  out.insert(out.end(), sfo.begin(), sfo.end());
  out.insert(out.end(), elf.begin(), elf.end());
  return out;
}

inline std::vector<uint8_t> exportPbp(const std::string& projectText) {
  std::vector<uint8_t> elf = exportPspElf(projectText);
  if (elf.empty()) return {};
  return wrapPbp(elf, makeSfo("PYXORA"));
}

// Kit APK ecrit par l'editeur ; la compilation se fait hors de l'application.
inline std::string exportApkScript() {
  return R"PY(#!/usr/bin/env bash
# Copyright (c) 2026 VIRTIX STUDIO. Tous droits réservés.
set -eu
DIR="$(cd "$(dirname "$0")" && pwd)"
SRC="${PYXORA_SRC:-$HOME/pyxora}"
if [ ! -f "$SRC/android/export.sh" ]; then
  echo "Depot Pyxora introuvable. Definissez PYXORA_SRC."
  exit 1
fi
bash "$SRC/android/export.sh" "$DIR/game.pyx" "${1:-$DIR/game.apk}"
)PY";
}

inline std::string exportApkReadme() {
  return R"PY(Export APK Pyxora

Fichiers du kit : game.pyx, export_apk.sh et ce fichier.
L'application ne peut pas compiler d'APK elle-meme. Le script utilise le
depot Pyxora et l'outillage Android deja installes (Termux ou ordinateur).

Depuis Termux ou un shell :
  PYXORA_SRC=$HOME/pyxora bash export_apk.sh
  bash export_apk.sh /chemin/vers/sortie.apk

Par defaut le depot est $HOME/pyxora et la sortie est game.apk dans ce dossier.
)PY";
}

}  // namespace exp
}  // namespace pyx
