// Copyright (c) 2026 VIRTIX STUDIO. Tous droits réservés.
// Tests sans fenêtre des exports : .gpxg (VM GPX) et EBOOT.PBP (MIPS/PSP).
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <string>
#include <vector>

#include "pyxora_export.hpp"

using namespace pyx;

namespace {

int g_fail = 0;

#define CHECK(c)                                                        \
  do {                                                                  \
    if (!(c)) {                                                         \
      std::fprintf(stderr, "echec %s:%d : %s\n", __FILE__, __LINE__, #c); \
      ++g_fail;                                                         \
    }                                                                   \
  } while (0)

uint16_t rd16(const std::vector<uint8_t>& d, size_t o) {
  return uint16_t(d[o]) | (uint16_t(d[o + 1]) << 8);
}
uint32_t rd32(const std::vector<uint8_t>& d, size_t o) {
  return uint32_t(d[o]) | (uint32_t(d[o + 1]) << 8) | (uint32_t(d[o + 2]) << 16) |
         (uint32_t(d[o + 3]) << 24);
}

std::string testProject() {
  std::string s = "S 2\n";
  for (int i = 0; i < 16; ++i) s += "rrrrrrrrrrrrrrrr\n";
  for (int i = 0; i < 16; ++i) s += "yyyyyyyyyyyyyyyy\n";
  s += "O 3\n0 2 2 0 150\n1 4 2 0 150\n1 5 2 1 150\n";
  return s;
}

// ----------------------------------------------------------- interpreteur GPX
struct GpxVm {
  static constexpr uint32_t MEMSZ = 1u << 20;
  static constexpr uint32_t BASE = 0x1000;
  static constexpr int W = 320, H = 180;
  std::vector<uint8_t> mem;
  std::vector<uint32_t> fb;
  uint32_t r[32] = {};
  uint32_t pc = 0;
  uint8_t cr = 0, cg = 0, cb = 0;
  int frame = 0;
  bool exited = false;
  bool frameDone = false;
  std::string err;

  uint32_t fetch(uint32_t a) const {
    uint32_t v = 0;
    std::memcpy(&v, &mem[a], 4);
    return v;
  }
  void fail(const char* m) {
    if (err.empty()) err = m;
  }
  void fill(int x, int y, int w, int h) {
    uint32_t col = (uint32_t(cr) << 16) | (uint32_t(cg) << 8) | cb;
    for (int j = y; j < y + h; ++j) {
      if (j < 0 || j >= H) continue;
      for (int i = x; i < x + w; ++i) {
        if (i < 0 || i >= W) continue;
        fb[size_t(j * W + i)] = col;
      }
    }
  }
  void syscall() {
    switch (r[2]) {
      case 1: cr = uint8_t(r[4]); cg = uint8_t(r[5]); cb = uint8_t(r[6]); break;
      case 2: fill(int(r[4]), int(r[5]), int(r[6]), int(r[7])); break;
      case 3: frameDone = true; break;
      case 4: r[2] = 2u | ((frame % 45 == 0) ? 4u : 0u); break;
      case 5: fill(0, 0, W, H); break;
      case 7: break;
      case 10: exited = true; break;
      default: fail("syscall GPX inconnu");
    }
  }
  void exec() {
    if (pc < BASE || pc + 4 > MEMSZ || (pc & 3)) {
      fail("pc GPX invalide");
      return;
    }
    uint32_t i = fetch(pc);
    uint32_t op = i >> 26, rs = (i >> 21) & 31, rt = (i >> 16) & 31, rd = (i >> 11) & 31;
    uint32_t sh = (i >> 6) & 31, fn = i & 63;
    int32_t imm = int16_t(i & 0xFFFF);
    uint32_t npc = pc + 4;
    auto S = [](uint32_t x) { return int32_t(x); };
    switch (op) {
      case 0:
        switch (fn) {
          case 0: r[rd] = r[rt] << sh; break;
          case 2: r[rd] = r[rt] >> sh; break;
          case 3: r[rd] = uint32_t(S(r[rt]) >> sh); break;
          case 8: npc = r[rs]; if (npc & 3) { fail("jr GPX invalide"); npc = pc; } break;
          case 0x0C: syscall(); break;
          case 0x21: r[rd] = r[rs] + r[rt]; break;
          case 0x23: r[rd] = r[rs] - r[rt]; break;
          case 0x24: r[rd] = r[rs] & r[rt]; break;
          case 0x25: r[rd] = r[rs] | r[rt]; break;
          case 0x26: r[rd] = r[rs] ^ r[rt]; break;
          case 0x27: r[rd] = ~(r[rs] | r[rt]); break;
          case 0x2A: r[rd] = S(r[rs]) < S(r[rt]) ? 1 : 0; break;
          case 0x2B: r[rd] = r[rs] < r[rt] ? 1 : 0; break;
          default: fail("fonction R GPX inconnue");
        }
        break;
      case 1:
        if (rt == 0) { if (S(r[rs]) < 0) npc = pc + 4 + uint32_t(imm * 4); }
        else if (rt == 1) { if (S(r[rs]) >= 0) npc = pc + 4 + uint32_t(imm * 4); }
        else fail("REGIMM GPX inconnu");
        break;
      case 2:
        npc = ((pc + 4) & 0xF0000000u) | ((i & 0x03FFFFFFu) << 2);
        break;
      case 3:
        r[31] = pc + 4;
        npc = ((pc + 4) & 0xF0000000u) | ((i & 0x03FFFFFFu) << 2);
        break;
      case 4: if (r[rs] == r[rt]) npc = pc + 4 + uint32_t(imm * 4); break;
      case 5: if (r[rs] != r[rt]) npc = pc + 4 + uint32_t(imm * 4); break;
      case 6: if (S(r[rs]) <= 0) npc = pc + 4 + uint32_t(imm * 4); break;
      case 7: if (S(r[rs]) > 0) npc = pc + 4 + uint32_t(imm * 4); break;
      case 9: r[rt] = r[rs] + uint32_t(imm); break;
      case 10: r[rt] = S(r[rs]) < imm ? 1 : 0; break;
      case 11: r[rt] = r[rs] < uint32_t(imm) ? 1 : 0; break;
      case 12: r[rt] = r[rs] & uint32_t(i & 0xFFFF); break;
      case 13: r[rt] = r[rs] | uint32_t(i & 0xFFFF); break;
      case 14: r[rt] = r[rs] ^ uint32_t(i & 0xFFFF); break;
      case 15: r[rt] = uint32_t(i & 0xFFFF) << 16; break;
      case 0x20: r[rt] = uint32_t(int32_t(int8_t(mem[uint32_t(S(r[rs]) + imm)]))); break;
      case 0x23: {
        uint32_t a = r[rs] + uint32_t(imm);
        if (a + 4 > MEMSZ) { fail("lw GPX hors memoire"); break; }
        r[rt] = fetch(a);
        break;
      }
      case 0x24: r[rt] = mem[uint32_t(S(r[rs]) + imm)]; break;
      case 0x28: mem[uint32_t(S(r[rs]) + imm)] = uint8_t(r[rt]); break;
      case 0x2B: {
        uint32_t a = r[rs] + uint32_t(imm);
        if (a + 4 > MEMSZ) { fail("sw GPX hors memoire"); break; }
        std::memcpy(&mem[a], &r[rt], 4);
        break;
      }
      default: fail("opcode GPX inconnu");
    }
    r[0] = 0;
    pc = npc;
  }
  bool run(int maxFrames) {
    while (frame < maxFrames && !exited && err.empty()) {
      frameDone = false;
      long budget = 5000000;
      while (!frameDone && !exited && err.empty() && budget-- > 0) exec();
      if (err.empty() && !frameDone && !exited) fail("budget GPX epuise");
      if (!err.empty() || exited) break;
      ++frame;
    }
    return err.empty();
  }
};

bool runGpx(const std::vector<uint8_t>& bin, GpxVm& vm, int frames) {
  if (bin.size() < 14 || std::memcmp(bin.data(), "GPXG", 4) != 0) return false;
  if (rd16(bin, 4) != 1) return false;
  uint32_t entry = rd32(bin, 6), size = rd32(bin, 10);
  if (entry < GpxVm::BASE || size % 4 || entry >= GpxVm::BASE + size) return false;
  if (bin.size() < 14 + size) return false;
  vm.mem.assign(GpxVm::MEMSZ, 0);
  vm.fb.assign(size_t(GpxVm::W * GpxVm::H), 0);
  std::memset(vm.r, 0, sizeof vm.r);
  vm.r[29] = GpxVm::MEMSZ;
  std::memcpy(&vm.mem[GpxVm::BASE], bin.data() + 14, size);
  vm.pc = entry;
  return vm.run(frames);
}

// ------------------------------------------------------ interpreteur MIPS/PSP
struct MipsVm {
  static constexpr uint32_t BASE = 0x08804000u;
  static constexpr int W = 480, H = 272, STRIDE = 512;
  std::vector<uint8_t> mem;
  std::vector<uint32_t> vram;
  uint32_t r[32] = {};
  uint32_t pc = BASE;
  int frames = 0, maxFrames = 0;
  bool branchPending = false;
  uint32_t branchTarget = 0;
  uint32_t buttons = 0x20;  // droite
  uint32_t modeW = 0, modeH = 0, fbTop = 0, fbStride = 0, fbFmt = 0, fbSync = 0;
  int frameBufCalls = 0, ctrlCalls = 0;
  bool done = false;
  std::string err;

  bool inVram(uint32_t a) const {
    return (a >= 0x04000000u && a < 0x04000000u + uint32_t(STRIDE * H * 4)) ||
           (a >= 0x44000000u && a < 0x44000000u + uint32_t(STRIDE * H * 4));
  }
  uint32_t rd32(uint32_t a) {
    if (inVram(a)) {
      uint32_t off = (a >= 0x40000000u ? a - 0x44000000u : a - 0x04000000u) & ~3u;
      return vram[off / 4];
    }
    if (a >= BASE && a + 4 <= BASE + mem.size()) {
      uint32_t v = 0;
      std::memcpy(&v, &mem[a - BASE], 4);
      return v;
    }
    err = "lecture MIPS hors memoire";
    return 0;
  }
  void wr32(uint32_t a, uint32_t v) {
    if (inVram(a)) {
      uint32_t off = (a >= 0x40000000u ? a - 0x44000000u : a - 0x04000000u) & ~3u;
      vram[off / 4] = v;
      return;
    }
    if (a >= BASE && a + 4 <= BASE + mem.size()) {
      std::memcpy(&mem[a - BASE], &v, 4);
      return;
    }
    err = "ecriture MIPS hors memoire";
  }
  void hle(uint32_t ins) {
    uint32_t callno = (ins >> 6) & 0xFFFFF;
    int fn = int(callno & 0xFFF);
    int mod = int((callno >> 12) & 0xFF);
    if (mod == 14 && fn == 0) {
      modeW = r[5];
      modeH = r[6];
    } else if (mod == 14 && fn == 1) {
      fbTop = r[4];
      fbStride = r[5];
      fbFmt = r[6];
      fbSync = r[7];
      ++frameBufCalls;
    } else if (mod == 14 && fn == 4) {
      ++frames;
      if (frames >= maxFrames) done = true;
    } else if (mod == 13 && fn == 5) {
      wr32(r[4], uint32_t(frames));
      wr32(r[4] + 4, buttons);
      ++ctrlCalls;
    } else {
      err = "syscall HLE inconnu";
    }
  }
  void exec(uint32_t cur) {
    uint32_t ins = rd32(cur);
    if ((ins & 0xFC00003Fu) == 0x0000000Cu) {
      hle(ins);
      return;
    }
    uint32_t op = ins >> 26, rs = (ins >> 21) & 31, rt = (ins >> 16) & 31, rd = (ins >> 11) & 31;
    uint32_t sh = (ins >> 6) & 31, fn = ins & 63;
    int32_t imm = int16_t(ins & 0xFFFF);
    auto set = [&](int d, uint32_t v) { if (d) r[d] = v; };
    switch (op) {
      case 0:
        switch (fn) {
          case 0: set(int(rd), r[rt] << sh); break;
          case 2: set(int(rd), r[rt] >> sh); break;
          case 3: set(int(rd), uint32_t(int32_t(r[rt]) >> sh)); break;
          case 8: {
            uint32_t t = r[rs];
            if (t & 3) err = "jr MIPS non aligne";
            branchTarget = t;
            branchPending = true;
            break;
          }
          case 0x21: set(int(rd), r[rs] + r[rt]); break;
          case 0x23: set(int(rd), r[rs] - r[rt]); break;
          case 0x24: set(int(rd), r[rs] & r[rt]); break;
          case 0x25: set(int(rd), r[rs] | r[rt]); break;
          case 0x26: set(int(rd), r[rs] ^ r[rt]); break;
          case 0x2A: set(int(rd), int32_t(r[rs]) < int32_t(r[rt]) ? 1 : 0); break;
          case 0x2B: set(int(rd), r[rs] < r[rt] ? 1 : 0); break;
          default: err = "fonction R MIPS inconnue";
        }
        break;
      case 2:
      case 3: {
        if (op == 3) r[31] = cur + 8;
        branchTarget = ((cur + 4) & 0xF0000000u) | ((ins & 0x03FFFFFFu) << 2);
        branchPending = true;
        break;
      }
      case 4:
        if (r[rs] == r[rt]) {
          branchTarget = cur + 4 + uint32_t(imm * 4);
          branchPending = true;
        }
        break;
      case 5:
        if (r[rs] != r[rt]) {
          branchTarget = cur + 4 + uint32_t(imm * 4);
          branchPending = true;
        }
        break;
      case 9: set(int(rt), r[rs] + uint32_t(imm)); break;
      case 12: set(int(rt), r[rs] & uint32_t(ins & 0xFFFF)); break;
      case 13: set(int(rt), r[rs] | uint32_t(ins & 0xFFFF)); break;
      case 15: set(int(rt), uint32_t(ins & 0xFFFF) << 16); break;
      case 35: set(int(rt), rd32(r[rs] + uint32_t(imm))); break;
      case 43: wr32(r[rs] + uint32_t(imm), r[rt]); break;
      default: err = "opcode MIPS inconnu";
    }
  }
  bool run(int nFrames, long maxSteps = 60000000) {
    maxFrames = nFrames;
    r[0] = 0;
    branchPending = false;
    long steps = 0;
    while (!done && err.empty() && steps < maxSteps) {
      uint32_t cur = pc;
      pc = cur + 4;
      if (branchPending) {
        pc = branchTarget;
        branchPending = false;
      }
      exec(cur);
      ++steps;
    }
    if (err.empty() && !done) err = "budget MIPS epuise";
    return err.empty();
  }
};

bool loadAndRunElf(const std::vector<uint8_t>& elf, MipsVm& vm, int frames) {
  if (elf.size() < 52 || elf[0] != 0x7F || elf[1] != 'E' || elf[2] != 'L' || elf[3] != 'F')
    return false;
  if (rd16(elf, 16) != 2 || rd16(elf, 18) != 8) return false;
  uint32_t entry = rd32(elf, 24), phoff = rd32(elf, 28);
  uint16_t phentsize = rd16(elf, 42), phnum = rd16(elf, 44);
  if (phentsize != 32 || phnum < 1) return false;
  bool loaded = false;
  for (uint16_t k = 0; k < phnum; ++k) {
    size_t p = phoff + size_t(k) * 32;
    if (p + 32 > elf.size()) return false;
    if (rd32(elf, p) != 1) continue;
    uint32_t off = rd32(elf, p + 4), vaddr = rd32(elf, p + 8), filesz = rd32(elf, p + 16);
    uint32_t memsz = rd32(elf, p + 20);
    if (vaddr != MipsVm::BASE || off + filesz > elf.size() || filesz > memsz) return false;
    vm.mem.assign(memsz, 0);
    std::memcpy(vm.mem.data(), elf.data() + off, filesz);
    loaded = true;
  }
  if (!loaded) return false;
  vm.pc = entry;
  vm.vram.assign(size_t(MipsVm::STRIDE * MipsVm::H), 0);
  return vm.run(frames);
}

void testGpxExport() {
  auto bin = pyx::exp::exportGpx(testProject());
  CHECK(bin.size() > 14);
  GpxVm vm;
  CHECK(runGpx(bin, vm, 100));
  CHECK(vm.frame == 100);
  uint32_t green = (16u << 16) | (60u << 8) | 30u;
  uint32_t red = 0;
  Color rc;
  CHECK(artColor('r', rc));
  red = (uint32_t(rc.r) << 16) | (uint32_t(rc.g) << 8) | rc.b;
  int greens = 0, reds = 0;
  for (uint32_t p : vm.fb) {
    if (p == green) ++greens;
    if (p == red) ++reds;
  }
  CHECK(greens > GpxVm::W * GpxVm::H / 2);
  CHECK(reds > 0);
  CHECK(pyx::exp::exportGpx("S 0\nO 0\n").empty());
}

void testPspExport() {
  auto pbp = pyx::exp::exportPbp(testProject());
  CHECK(pbp.size() > 40);
  CHECK(pbp[0] == 0 && pbp[1] == 'P' && pbp[2] == 'B' && pbp[3] == 'P');
  uint32_t offs[8];
  for (int i = 0; i < 8; ++i) offs[i] = rd32(pbp, 8 + size_t(i) * 4);
  CHECK(offs[0] == 40);
  for (int i = 1; i < 8; ++i) CHECK(offs[i] >= offs[i - 1]);
  CHECK(offs[7] <= pbp.size());
  const std::vector<uint8_t> sfo(pbp.begin() + offs[0], pbp.begin() + offs[1]);
  CHECK(sfo.size() >= 20);
  CHECK(rd32(sfo, 0) == 0x46535000u);
  CHECK(rd32(sfo, 4) == 0x00000101u);
  CHECK(rd32(sfo, 16) == 8);

  std::vector<uint8_t> elf(pbp.begin() + offs[6], pbp.begin() + offs[7]);
  CHECK(elf.size() > 52);
  CHECK(rd16(elf, 16) == 2 && rd16(elf, 18) == 8);
  CHECK(rd32(elf, 24) == MipsVm::BASE);
  MipsVm vm;
  CHECK(loadAndRunElf(elf, vm, 80));
  CHECK(vm.frames == 80);
  CHECK(vm.modeW == 480 && vm.modeH == 272);
  CHECK(vm.fbTop == 0x04000000u && vm.fbStride == 512 && vm.fbFmt == 3 && vm.fbSync == 0);
  CHECK(vm.frameBufCalls == 1);
  CHECK(vm.ctrlCalls >= 79);
  auto px = [&](int x, int y) { return vm.vram[size_t(y * MipsVm::STRIDE + x)]; };
  CHECK(px(0, 0) == 0xFF000000u);
  CHECK(px(112, 48) == 0xFF1E3C10u);
  uint32_t red = 0xFF000000u;
  Color rc;
  CHECK(artColor('r', rc));
  red |= (uint32_t(rc.b) << 16) | (uint32_t(rc.g) << 8) | rc.r;
  int reds = 0;
  for (int y = 0; y < MipsVm::H; ++y)
    for (int x = 0; x < MipsVm::W; ++x)
      if (px(x, y) == red) ++reds;
  CHECK(reds > 0);
  CHECK(pyx::exp::exportPbp("S 0\nO 0\n").empty());
}

void testApkKit() {
  std::string script = pyx::exp::exportApkScript();
  std::string readme = pyx::exp::exportApkReadme();
  CHECK(script.find("android/export.sh") != std::string::npos);
  CHECK(script.find("game.pyx") != std::string::npos);
  CHECK(readme.find("game.pyx") != std::string::npos);
}

}  // namespace

int main() {
  testGpxExport();
  testPspExport();
  testApkKit();
  if (g_fail) {
    std::fprintf(stderr, "%d echec(s)\n", g_fail);
    return 1;
  }
  std::printf("Exports GPX, PSP et kit APK : tests sans fenetre OK\n");
  return 0;
}
