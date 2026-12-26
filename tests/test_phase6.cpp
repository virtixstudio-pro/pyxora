// Copyright (c) 2026 VIRTIX STUDIO. Tous droits réservés.
// Tests sans fenetre : VM GPX, conteneurs GPXG / XVG1 / ZIP, rendu 320x180
// et reglages persistants de l'emulateur.
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <map>
#include <string>
#include <vector>

#include "gpx_demo.hpp"
#include "pyxora_gpx.hpp"
#include "pyxora_settings.hpp"
#include "pyxora_ui.hpp"

using namespace pyx;

namespace {

int g_fail = 0;
#define CHECK(c) do { if (!(c)) { std::fprintf(stderr, "ECHEC %s:%d : %s\n", __FILE__, __LINE__, #c); ++g_fail; } } while (0)

struct FakePlatform : Platform {
  std::map<std::string, std::vector<uint8_t>> files;
  void poll(Input& in) override {
    in.touchCount = 0;
    in.mouse[0] = false;
    in.quit = false;
  }
  void present(const Canvas&) override {}
  double time() const override { return 0.016; }
  std::string dataDir() const override { return "/tmp/gpx_test"; }
  std::vector<uint8_t> readFile(const std::string& path) override {
    auto it = files.find(path);
    return it == files.end() ? std::vector<uint8_t>() : it->second;
  }
  bool writeFile(const std::string& path, const std::vector<uint8_t>& data) override {
    files[path] = data;
    return true;
  }
};

void put16(std::vector<uint8_t>& v, uint16_t x) {
  v.push_back(uint8_t(x)); v.push_back(uint8_t(x >> 8));
}
void put32(std::vector<uint8_t>& v, uint32_t x) {
  for (int i = 0; i < 4; ++i) v.push_back(uint8_t(x >> (8 * i)));
}

struct Asm {
  std::vector<uint32_t> c;
  void addiu(int rt, int rs, int imm) {
    c.push_back((9u << 26) | (uint32_t(rs) << 21) | (uint32_t(rt) << 16) | (uint32_t(imm) & 0xFFFF));
  }
  void sys() { c.push_back(0x0000000Cu); }
  void sw(int rt, int rs, int imm) {
    c.push_back((0x2Bu << 26) | (uint32_t(rs) << 21) | (uint32_t(rt) << 16) | (uint32_t(imm) & 0xFFFF));
  }
  void lw(int rt, int rs, int imm) {
    c.push_back((0x23u << 26) | (uint32_t(rs) << 21) | (uint32_t(rt) << 16) | (uint32_t(imm) & 0xFFFF));
  }
  void beq(int rs, int rt, int imm) {
    c.push_back((4u << 26) | (uint32_t(rs) << 21) | (uint32_t(rt) << 16) | (uint32_t(imm) & 0xFFFF));
  }
  void bne(int rs, int rt, int imm) {
    c.push_back((5u << 26) | (uint32_t(rs) << 21) | (uint32_t(rt) << 16) | (uint32_t(imm) & 0xFFFF));
  }
};

std::vector<uint8_t> makeGame(const std::vector<uint32_t>& code, uint32_t entry = 0x1000,
                              uint16_t ver = 1, bool badMagic = false) {
  std::vector<uint8_t> out;
  const char* m = badMagic ? "NOPE" : "GPXG";
  out.insert(out.end(), m, m + 4);
  put16(out, ver);
  put32(out, entry);
  put32(out, uint32_t(code.size() * 4));
  for (uint32_t w : code) put32(out, w);
  return out;
}

std::vector<uint8_t> makeXv(const std::vector<uint8_t>& raw) {
  std::vector<uint8_t> out;
  const char* m = "XVG1";
  out.insert(out.end(), m, m + 4);
  put32(out, uint32_t(raw.size()));
  out.insert(out.end(), raw.begin(), raw.end());
  return out;
}

struct ZipItem {
  std::string name;
  std::vector<uint8_t> data;  // contenu brutal
  std::vector<uint8_t> comp;  // flux deflate si method == 8
  uint16_t method = 0;
};

std::vector<uint8_t> makeZip(const std::vector<ZipItem>& items) {
  std::vector<uint8_t> out, cd;
  for (const ZipItem& it : items) {
    uint32_t off = uint32_t(out.size());
    const std::vector<uint8_t>& pay = it.method == 8 ? it.comp : it.data;
    put32(out, 0x04034b50u); put16(out, 20); put16(out, 0); put16(out, it.method);
    put16(out, 0); put16(out, 0); put32(out, 0);
    put32(out, uint32_t(pay.size())); put32(out, uint32_t(it.data.size()));
    put16(out, uint16_t(it.name.size())); put16(out, 0);
    out.insert(out.end(), it.name.begin(), it.name.end());
    out.insert(out.end(), pay.begin(), pay.end());

    put32(cd, 0x02014b50u); put16(cd, 20); put16(cd, 20); put16(cd, 0); put16(cd, it.method);
    put16(cd, 0); put16(cd, 0); put32(cd, 0);
    put32(cd, uint32_t(pay.size())); put32(cd, uint32_t(it.data.size()));
    put16(cd, uint16_t(it.name.size())); put16(cd, 0); put16(cd, 0);
    put16(cd, 0); put16(cd, 0); put32(cd, 0); put32(cd, off);
    cd.insert(cd.end(), it.name.begin(), it.name.end());
  }
  uint32_t cdOff = uint32_t(out.size());
  out.insert(out.end(), cd.begin(), cd.end());
  put32(out, 0x06054b50u); put16(out, 0); put16(out, 0);
  put16(out, uint16_t(items.size())); put16(out, uint16_t(items.size()));
  put32(out, uint32_t(cd.size())); put32(out, cdOff); put16(out, 0);
  return out;
}

void testLoaders() {
  Asm quit;
  quit.addiu(2, 0, 10);
  quit.sys();
  std::vector<uint8_t> raw = makeGame(quit.c);
  CHECK(raw.size() == 22 && std::memcmp(raw.data(), "GPXG", 4) == 0);
  CHECK(raw[4] == 1 && raw[5] == 0);
  CHECK(gpx::rd32le(raw.data() + 10) == 8);

  gpx::Vm vm;
  std::string why;
  CHECK(vm.loadBytes(raw, &why));
  CHECK(vm.pc == 0x1000 && vm.r[29] == gpx::MEMSZ);
  CHECK(vm.runFrame(0) && vm.exited);

  // Erreurs d'en-tete.
  CHECK(!vm.loadBytes(makeGame(quit.c, 0x1000, 1, true), &why));
  CHECK(why == "SIGNATURE GPXG ABSENTE");
  CHECK(!vm.loadBytes(makeGame(quit.c, 0x1000, 3), &why));
  CHECK(vm.loadBytes(makeGame(quit.c, 0x1000, 2), &why));
  CHECK(!vm.loadBytes(makeGame(quit.c, 0x2000), &why));
  CHECK(vm.loadBytes(raw, &why));

  // Conteneur XVG1.
  std::vector<uint8_t> xv = makeXv(raw);
  CHECK(gpx::unwrapGpx(xv, raw, &why));
  CHECK(raw.size() == 22 && std::memcmp(raw.data(), "GPXG", 4) == 0);
  std::vector<uint8_t> badXv = xv;
  badXv.resize(12);
  CHECK(!gpx::unwrapGpx(badXv, raw, &why));

  // ZIP stocke.
  ZipItem stored{"jeu.gpxg", raw, {}, 0};
  std::vector<uint8_t> zip = makeZip({stored});
  std::vector<uint8_t> out;
  CHECK(gpx::unwrapGpx(zip, out, &why));
  CHECK(out == raw);
  CHECK(vm.loadBytes(zip, &why));

  // ZIP deflate : GPXG minimal compresse par zlib (flux brut).
  static const uint8_t comp[] = {0x73, 0x0F, 0x88, 0x70, 0x67, 0x64, 0x60, 0x10, 0x60, 0x60, 0xE0,
                                 0x60, 0x60, 0x60, 0xE0, 0x62, 0x60, 0x52, 0xE1, 0x01, 0xD2, 0x00};
  std::vector<uint8_t> inflated;
  CHECK(gpx::zip::inflate(comp, sizeof comp, inflated));
  CHECK(inflated == raw);
  ZipItem defl{"jeu.pgx", raw, std::vector<uint8_t>(comp, comp + sizeof comp), 8};
  ZipItem junk{"lisezmoi.txt", std::vector<uint8_t>{'h', 'i'}, {}, 0};
  std::vector<uint8_t> zip2 = makeZip({junk, defl});
  CHECK(gpx::unwrapGpx(zip2, out, &why));
  CHECK(out == raw);
  CHECK(vm.loadBytes(zip2, &why));
  std::vector<uint8_t> zipBad = makeZip({{"lisezmoi.txt", {'n', 'o'}, {}, 0}});
  CHECK(!gpx::unwrapGpx(zipBad, out, &why));
  CHECK(why == "AUCUN JEU GPX DANS LE ZIP");
  CHECK(!gpx::unwrapGpx(std::vector<uint8_t>{'n', 'o'}, out, &why));
}

void testVmAndDraw() {
  // Jeu : rectangle rouge, entrees stockees a 0x2000, fin d'image, boucle.
  Asm a;
  a.addiu(2, 0, 1); a.addiu(4, 0, 200); a.addiu(5, 0, 30); a.addiu(6, 0, 50); a.sys();
  a.addiu(2, 0, 2); a.addiu(4, 0, 10); a.addiu(5, 0, 20); a.addiu(6, 0, 4); a.addiu(7, 0, 6); a.sys();
  a.addiu(2, 0, 4); a.sys();
  a.sw(2, 0, 0x2000);
  a.addiu(2, 0, 3); a.sys();
  size_t n = a.c.size();
  a.beq(0, 0, -int(n) - 1);
  CHECK(a.c.size() == 17);

  gpx::Vm vm;
  CHECK(vm.loadBytes(makeGame(a.c)));
  CHECK(vm.mem.size() == gpx::MEMSZ);
  CHECK(vm.runFrame(0x25u));
  CHECK(vm.frame == 1);
  CHECK(gpx::rd32le(&vm.mem[0x2000]) == 0x25u);
  uint32_t col = vm.fb[size_t(20 * gpx::GW + 10)];
  CHECK(col == 0xFFC81E32u);
  CHECK(vm.fb[size_t(25 * gpx::GW + 13)] == 0xFFC81E32u);
  CHECK(vm.fb[size_t(20 * gpx::GW + 9)] == 0xFF000000u);
  CHECK(vm.fb[size_t(26 * gpx::GW + 10)] == 0xFF000000u);
  CHECK(vm.runFrame(0));
  CHECK(vm.frame == 2);
  CHECK(gpx::rd32le(&vm.mem[0x2000]) == 0);
  CHECK(vm.fb[size_t(20 * gpx::GW + 10)] == 0xFFC81E32u);  // pas d'effacement

  // Dessin 2x sans lissage ni scanlines.
  Canvas cv(640, 360, 0xFF000000u);
  vm.draw(cv, 0, 0, 2, false, false);
  CHECK(cv.get(20, 40) == 0xFFC81E32u);
  CHECK(cv.get(27, 51) == 0xFFC81E32u);
  CHECK(cv.get(18, 40) == 0xFF000000u);

  // Effacement + scanlines.
  Asm b;
  b.addiu(2, 0, 1); b.addiu(4, 0, 100); b.addiu(5, 0, 200); b.addiu(6, 0, 50); b.sys();
  b.addiu(2, 0, 5); b.sys();
  b.addiu(2, 0, 3); b.sys();
  size_t nb = b.c.size();
  b.beq(0, 0, -int(nb) - 1);
  gpx::Vm v2;
  CHECK(v2.loadBytes(makeGame(b.c)));
  CHECK(v2.runFrame(0));
  Canvas cv2(640, 360, 0xFF000000u);
  v2.draw(cv2, 0, 0, 2, false, true);
  CHECK(cv2.get(0, 0) == 0xFF64C832u);
  CHECK(cv2.get(0, 1) == 0xFF4B9625u);  // assombri 3/4
  Canvas cv3(320, 180, 0xFF000000u);
  v2.draw(cv3, 0, 0, 1, true, false);
  CHECK(cv3.get(160, 90) == 0xFF64C832u);

  // Arret, syscall inconnu, instruction inconnue.
  Asm q;
  q.addiu(2, 0, 7); q.addiu(4, 0, 42); q.sys();
  q.addiu(2, 0, 10); q.sys();
  gpx::Vm vq;
  CHECK(vq.loadBytes(makeGame(q.c)));
  CHECK(vq.runFrame(0) && vq.exited && vq.err.empty());

  Asm u;
  u.addiu(2, 0, 99); u.sys();
  gpx::Vm vu;
  CHECK(vu.loadBytes(makeGame(u.c)));
  CHECK(!vu.runFrame(0));
  CHECK(vu.err == "appel systeme inconnu");

  gpx::Vm vi;
  CHECK(vi.loadBytes(makeGame({0xFFFFFFFFu})));
  CHECK(!vi.runFrame(0));
  CHECK(vi.err == "instruction inconnue");

  // Chargeur : code tronque, version, taille hors memoire.
  std::vector<uint8_t> trunc = makeGame(q.c);
  trunc.resize(16);
  CHECK(!gpx::Vm().loadBytes(trunc));
}

void testDemo() {
  std::vector<uint8_t> demo = gpxDemoGame();
  std::string why;
  gpx::Vm vm;
  CHECK(vm.loadBytes(demo, &why));
  for (int f = 0; f < 60 && !vm.exited && vm.err.empty(); ++f) {
    uint32_t mask = 2u | ((f % 12 == 0) ? 4u : 0u);
    CHECK(vm.runFrame(mask));
  }
  CHECK(vm.err.empty());
  int colored = 0;
  for (uint32_t p : vm.fb) if ((p & 0x00FFFFFFu) != 0) ++colored;
  CHECK(colored > 50);
  Canvas cv(960, 540, 0xFF000000u);
  vm.draw(cv, 0, 0, 3, false, false);
  int coloredBig = 0;
  for (int y = 0; y < 540; ++y)
    for (int x = 0; x < 960; ++x)
      if ((cv.get(x, y) & 0x00FFFFFFu) != 0) ++coloredBig;
  CHECK(coloredBig > colored);
}

void testSettings() {
  Settings s;
  s.master = 55.f; s.sfx = 40.f; s.mute = false; s.showFps = false;
  s.padScale = 120.f; s.padLeft = true; s.speed = 2;
  s.scanlines = true; s.smooth = true; s.showPad = false;
  std::string txt = s.serialize();
  CHECK(txt.rfind("PYXSET 1\n", 0) == 0);
  CHECK(txt.find("SPEED 2\n") != std::string::npos);
  CHECK(txt.find("SCAN 1\n") != std::string::npos);
  CHECK(txt.find("SMOOTH 1\n") != std::string::npos);
  CHECK(txt.find("SHOWPAD 0\n") != std::string::npos);
  Settings r;
  CHECK(r.deserialize(txt));
  CHECK(r.master == 55.f && r.sfx == 40.f && !r.showFps);
  CHECK(r.padScale == 120.f && r.padLeft && r.speed == 2);
  CHECK(r.scanlines && r.smooth && !r.showPad);
  CHECK(std::fabs(r.effectiveGain(1.f) - 0.22f) < 0.001f);
  r.mute = true;
  CHECK(r.effectiveGain(1.f) == 0.f);
  r.mute = false;
  CHECK(std::fabs(r.effectiveGain(0.5f) - 0.11f) < 0.001f);

  r.master = 500.f; r.padScale = 300.f; r.speed = 9;
  r.sanitize();
  CHECK(r.master == 100.f && r.padScale == 140.f && r.speed == 3);
  Settings neg;
  neg.master = -20.f; neg.padScale = 5.f; neg.speed = -3;
  neg.sanitize();
  CHECK(neg.master == 0.f && neg.padScale == 70.f && neg.speed == 1);

  // Ancien format sans les nouvelles cles.
  Settings old;
  CHECK(old.deserialize("PYXSET 1\nMASTER 50.0\nSFX 24.0\nMUTE 0\nFPS 1\nPAD 105.0\nPADLEFT 1\n"));
  CHECK(old.master == 50.f && old.padScale == 105.f && old.padLeft);
  CHECK(old.speed == 1 && !old.scanlines && old.smooth && old.showPad);
  CHECK(!old.deserialize("AUTRE 1\n"));
  CHECK(!old.deserialize(""));

  CHECK(std::fabs(Settings().effectiveGain(1.f) - 0.72f) < 0.001f);

  Pyxora g("test", 64, 64);
  CHECK(s.save(g, "settings.cfg"));
  Settings loaded;
  CHECK(loaded.load(g, "settings.cfg"));
  CHECK(loaded.master == 55.f && loaded.speed == 2 && loaded.padLeft);
  CHECK(loaded.smooth && loaded.scanlines && !loaded.showPad);
}

}  // namespace

namespace pyx {
std::unique_ptr<Platform> Platform::create(const char*, int, int) {
  return std::make_unique<FakePlatform>();
}
}  // namespace pyx

int main() {
  testLoaders();
  testVmAndDraw();
  testDemo();
  testSettings();
  if (g_fail) {
    std::fprintf(stderr, "%d echec(s)\n", g_fail);
    return 1;
  }
  std::printf("Phase 6 : tests emulateur GPX, ZIP/XVG1, VM et reglages OK\n");
  return 0;
}
