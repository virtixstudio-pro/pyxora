// Copyright (c) 2026 VIRTIX STUDIO. Tous droits reserves.
// Tests sans fenetre : VM GPX etendue (RAM jusqu'a 12 Go avec mmap paresseux,
// plafond selon l'appareil, sauvegardes 64 Ko, acces non alignes LWL/LWR/SWL/SWR,
// voix syscall 31 et horloge syscall 32).
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <string>
#include <vector>

#include "gpx/gpxg_header.hpp"
#include "pyxora_gpx.hpp"

namespace {

int g_fail = 0;
#define CHECK(c) do { if (!(c)) { std::fprintf(stderr, "ECHEC %s:%d : %s\n", __FILE__, __LINE__, #c); ++g_fail; } } while (0)

struct Asm {
  std::vector<uint32_t> c;
  void addiu(int rt, int rs, int imm) {
    c.push_back((9u << 26) | (uint32_t(rs) << 21) | (uint32_t(rt) << 16) | (uint32_t(imm) & 0xFFFF));
  }
  void lui(int rt, int imm) {
    c.push_back((15u << 26) | (uint32_t(rt) << 16) | (uint32_t(imm) & 0xFFFF));
  }
  void ori(int rt, int rs, int imm) {
    c.push_back((13u << 26) | (uint32_t(rs) << 21) | (uint32_t(rt) << 16) | (uint32_t(imm) & 0xFFFF));
  }
  void sw(int rt, int rs, int imm) {
    c.push_back((0x2Bu << 26) | (uint32_t(rs) << 21) | (uint32_t(rt) << 16) | (uint32_t(imm) & 0xFFFF));
  }
  void swl(int rt, int rs, int imm) {
    c.push_back((0x2Au << 26) | (uint32_t(rs) << 21) | (uint32_t(rt) << 16) | (uint32_t(imm) & 0xFFFF));
  }
  void swr(int rt, int rs, int imm) {
    c.push_back((0x2Eu << 26) | (uint32_t(rs) << 21) | (uint32_t(rt) << 16) | (uint32_t(imm) & 0xFFFF));
  }
  void lwl(int rt, int rs, int imm) {
    c.push_back((0x22u << 26) | (uint32_t(rs) << 21) | (uint32_t(rt) << 16) | (uint32_t(imm) & 0xFFFF));
  }
  void lwr(int rt, int rs, int imm) {
    c.push_back((0x26u << 26) | (uint32_t(rs) << 21) | (uint32_t(rt) << 16) | (uint32_t(imm) & 0xFFFF));
  }
  void sys() { c.push_back(0x0000000Cu); }
};

std::vector<uint8_t> packCode(const std::vector<uint32_t>& c) {
  std::vector<uint8_t> o;
  for (uint32_t w : c)
    for (int i = 0; i < 4; ++i) o.push_back(uint8_t(w >> (8 * i)));
  return o;
}

void testHeavyVm() {
  Asm a;
  // Memoire : mot 0x1D160F08 a 0x10000 puis lecture non alignee a 0x10001.
  a.lui(4, 1);
  a.lui(5, 0x1D16);
  a.ori(5, 5, 0x0F08);
  a.sw(5, 4, 0);
  a.addiu(4, 4, 1);
  a.lwl(6, 4, 3);
  a.lwr(6, 4, 0);
  // Ecriture non alignee de 0xA1B2C3D4 a 0x10101 puis relecture LWL/LWR.
  a.lui(4, 1);
  a.addiu(4, 4, 0x0101);
  a.lui(5, 0xA1B2);
  a.ori(5, 5, 0xC3D4);
  a.swl(5, 4, 3);
  a.swr(5, 4, 0);
  a.lwl(7, 4, 3);
  a.lwr(7, 4, 0);
  // Voix syscall 31 : id 42.
  a.addiu(4, 0, 42);
  a.addiu(2, 0, 31);
  a.sys();
  a.addiu(2, 0, 10);
  a.sys();

  gpx::GpxgHeader h;
  h.entry = 0x1000;
  h.width = 320;
  h.height = 180;
  h.ramMb = 4;
  h.title = "HEAVY";
  h.author = "Virtix";
  std::vector<uint8_t> bytes = gpx::buildGpxgV3(h, packCode(a.c));

  gpx::Vm vm;
  std::string why;
  CHECK(vm.loadBytes(bytes, &why));
  CHECK(vm.mem.size() == 4u * 1024u * 1024u);
  CHECK(vm.r[29] == 4u * 1024u * 1024u);
  CHECK(vm.runFrame(0));
  CHECK(vm.exited && vm.err.empty());
  CHECK(vm.r[6] == 0x001D160Fu);
  CHECK(vm.r[7] == 0xA1B2C3D4u);
  CHECK(vm.mem[0x10101] == 0xD4 && vm.mem[0x10102] == 0xC3 &&
        vm.mem[0x10103] == 0xB2 && vm.mem[0x10104] == 0xA1);
  CHECK(vm.voices.size() == 1 && vm.voices[0] == 42);

  // Sauvegarde etendue : 64 Ko relus a l'identique dans une autre zone.
  const std::string path = "/tmp/opencode/test_gpx_heavy.sav";
  vm.savePath = path;
  const uint32_t src = 0x200000, dst = 0x180000, n = 65536;
  for (uint32_t i = 0; i < n; ++i) vm.mem[src + i] = uint8_t((i * 31u + 7u) & 255u);
  CHECK(vm.gpxSaveWrite(src, n) == 1);
  CHECK(vm.gpxSaveLoad(dst, n) == n);
  bool same = true;
  for (uint32_t i = 0; i < n; ++i)
    if (vm.mem[dst + i] != vm.mem[src + i]) { same = false; break; }
  CHECK(same);
  std::remove(path.c_str());

  // Un programme de plus de 1 Mo de donnees force une RAM suffisante.
  gpx::GpxgHeader big;
  big.entry = 0x1000;
  big.width = 320;
  big.height = 180;
  big.ramMb = 8;
  big.title = "BIG";
  std::vector<uint8_t> pad(1100000, 0x5A);
  Asm q;
  q.addiu(2, 0, 10);
  q.sys();
  std::vector<uint8_t> bigCode = packCode(q.c);
  bigCode.insert(bigCode.end(), pad.begin(), pad.end());
  std::vector<uint8_t> bigBytes = gpx::buildGpxgV3(big, bigCode);
  gpx::Vm v2;
  CHECK(v2.loadBytes(bigBytes, &why));
  CHECK(v2.mem.size() == 8u * 1024u * 1024u);
  CHECK(v2.runFrame(0) && v2.exited && v2.err.empty());

  // RAM declaree 12 Go : plafonnee par l'hote selon la RAM de l'appareil,
  // la fenetre invitee restant bornee par l'adressage 32 bits.
  gpx::GpxgHeader bigH;
  bigH.entry = 0x1000;
  bigH.width = 320;
  bigH.height = 180;
  bigH.ramMb = 12288;
  bigH.title = "RAM 12 GO";
  bigH.author = "Virtix Studio Coding";
  Asm s;
  s.addiu(2, 0, 32);
  s.sys();               // gpx_time_ms via syscall 32
  s.addiu(2, 0, 10);
  s.sys();
  std::vector<uint8_t> ramBytes = gpx::buildGpxgV3(bigH, packCode(s.c));
  gpx::GpxgHeader parsed;
  std::string why2;
  CHECK(gpx::parseGpxgHeader(ramBytes, parsed, &why2) && parsed.ramMb == 12288);
  gpx::Vm v3;
  v3.headless = true;
  v3.maxAllowedRamMb = 256;  // appareil 4 Go avec cap hote
  CHECK(v3.loadBytes(ramBytes, &why2));
  CHECK(v3.header.ramMb == 12288);
  CHECK(v3.mem.size() == 256u * 1024u * 1024u);
  CHECK(v3.r[29] == 256u * 1024u * 1024u);
  CHECK(v3.runFrame(0) && v3.exited && v3.err.empty());
  CHECK(v3.clockMs >= 16);
  CHECK(v3.mem.size() <= size_t(gpx::MAX_GUEST_BYTES));
}

}  // namespace

int main() {
  testHeavyVm();
  if (g_fail) {
    std::fprintf(stderr, "%d echec(s)\n", g_fail);
    return 1;
  }
  std::printf("GPX Lourd : RAM 12 Go/plafond, LWL/LWR/SWL/SWR, sauvegarde 64 Ko, voix et horloge OK\n");
  return 0;
}
