// Copyright (c) 2026 VIRTIX STUDIO. Tous droits reserves.
// Tests sans fenetre du compilateur GPXC, du format GPX3 et de la VM GPX3.
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <string>
#include <vector>

#include "gpx/compiler.hpp"
#include "gpx/format.hpp"
#include "gpx/runtime.hpp"

using namespace gpx3;

namespace {

int g_fail = 0;
#define CHECK(c) do { if (!(c)) { std::fprintf(stderr, "ECHEC %s:%d : %s\n", __FILE__, __LINE__, #c); ++g_fail; } } while (0)

const char* kSample =
    "fn paint(x: int, y: int, w: int, h: int) {\n"
    "  color(200, 40, 50);\n"
    "  rect(x, y, w, h);\n"
    "}\n"
    "fn choose(a: int, b: int) -> int {\n"
    "  if (a < b) { return a; } else { return b; }\n"
    "}\n"
    "fn main() -> int {\n"
    "  var i: int = 0;\n"
    "  while (i < 3) {\n"
    "    clear(10, 20, 30);\n"
    "    paint(5 + i * 10, 10, 8, 8);\n"
    "    if (i == 1 && input() != 0) {\n"
    "      sound(440, 100, 80);\n"
    "    }\n"
    "    if (!(i != 2) || false) {\n"
    "      frame();\n"
    "    } else {\n"
    "      frame();\n"
    "    }\n"
    "    i = i + 1;\n"
    "  }\n"
    "  let m: int = choose(9, 4) + 2 * 0;\n"
    "  clear(1, 2, 3);\n"
    "  frame();\n"
    "  return m;\n"
    "}\n";

bool expectError(const std::string& src, const char* needle) {
  Program p;
  std::vector<Diagnostic> d;
  if (compileSource(src, "test.gpx", p, d)) return false;
  for (const auto& x : d)
    if (x.format().find(needle) != std::string::npos) return true;
  return false;
}

void testCompileAndRun(bool optimize) {
  Program p;
  std::vector<Diagnostic> d;
  CHECK(compileSource(kSample, "sample.gpx", p, d, optimize));
  CHECK(d.empty());
  CHECK(p.functions.size() == 3);
  CHECK(p.functions[p.entry].name == "main");
  CHECK(p.functions[p.entry].retType == Type::Int);
  CHECK(!p.lines.empty() && p.files.size() == 1 && p.files[0] == "sample.gpx");

  std::vector<uint8_t> bytes;
  std::string why;
  CHECK(serializeProgram(p, bytes, &why));
  CHECK(bytes.size() > 64 && std::memcmp(bytes.data(), "GPX3", 4) == 0);
  Program parsed;
  CHECK(parseProgram(bytes, parsed, &why));
  CHECK(parsed.code.size() == p.code.size());
  CHECK(parsed.functions.size() == p.functions.size());

  Vm vm;
  CHECK(vm.loadBytes(bytes, &why));
  CHECK(vm.runFrame(0));
  CHECK(!vm.exited && vm.frameDone && vm.framesRun == 1);
  CHECK(vm.fb[10 * Vm::GW + 5] == 0xFFC82832u);
  CHECK(vm.fb[0] == 0xFF0A141Eu);
  CHECK(vm.sounds.empty());

  CHECK(vm.runFrame(1));
  CHECK(vm.sounds.size() == 1);
  CHECK(vm.sounds[0].hz == 440 && vm.sounds[0].ms == 100 && vm.sounds[0].vol == 80);
  CHECK(vm.fb[10 * Vm::GW + 15] == 0xFFC82832u);

  CHECK(vm.runFrame(0));
  CHECK(vm.fb[10 * Vm::GW + 25] == 0xFFC82832u);
  CHECK(!vm.exited);

  CHECK(vm.runFrame(0));
  CHECK(vm.fb[0] == 0xFF010203u);
  CHECK(!vm.exited);

  CHECK(vm.runFrame(0));
  CHECK(vm.exited && vm.exitCode == 4);
  CHECK(vm.error.empty());
}

void testOptimizer() {
  const char* src =
      "fn main() -> int {\n"
      "  let a: int = 2 + 3 * 4;\n"
      "  let b: int = (a - 14) * 1;\n"
      "  return a + b + 0;\n"
      "}\n";
  Program fast, plain;
  std::vector<Diagnostic> d;
  CHECK(compileSource(src, "opt.gpx", fast, d, true));
  CHECK(compileSource(src, "opt.gpx", plain, d, false));
  CHECK(fast.code.size() < plain.code.size());
  Vm vf, vp;
  std::string why;
  std::vector<uint8_t> bf, bp;
  CHECK(serializeProgram(fast, bf, &why));
  CHECK(serializeProgram(plain, bp, &why));
  CHECK(vf.loadBytes(bf, &why) && vp.loadBytes(bp, &why));
  CHECK(vf.runFrame(0) && vp.runFrame(0));
  CHECK(vf.exited && vp.exited);
  CHECK(vf.exitCode == 14 && vp.exitCode == 14);
  CHECK(vf.error.empty() && vp.error.empty());

  const char* dead =
      "fn main() -> int {\n"
      "  return 7;\n"
      "  let x: int = 99;\n"
      "  return x;\n"
      "}\n";
  Program p;
  CHECK(compileSource(dead, "dead.gpx", p, d, true));
  Vm v;
  std::vector<uint8_t> b;
  CHECK(serializeProgram(p, b, &why));
  CHECK(v.loadBytes(b, &why) && v.runFrame(0));
  CHECK(v.exited && v.exitCode == 7 && v.error.empty());
}

void testRuntimeErrors() {
  const char* src =
      "fn main() -> int {\n"
      "  let a: int = 1;\n"
      "  let b: int = 0;\n"
      "  return a / b;\n"
      "}\n";
  Program p;
  std::vector<Diagnostic> d;
  CHECK(compileSource(src, "err.gpx", p, d));
  CHECK(d.empty());
  std::vector<uint8_t> b;
  std::string why;
  CHECK(serializeProgram(p, b, &why));
  Vm v;
  CHECK(v.loadBytes(b, &why));
  CHECK(!v.runFrame(0));
  CHECK(v.error.find("err.gpx:4:") != std::string::npos);
  CHECK(v.error.find("division par zero") != std::string::npos);

  Program loop;
  CHECK(compileSource("fn main() -> int { while (true) {} return 0; }\n", "loop.gpx", loop, d));
  CHECK(serializeProgram(loop, b, &why));
  CHECK(v.loadBytes(b, &why));
  CHECK(!v.runFrame(0));
  CHECK(v.error.find("budget d'instructions") != std::string::npos);

  Program deep;
  CHECK(compileSource("fn f() -> int { return f(); }\nfn main() -> int { return f(); }\n",
                      "deep.gpx", deep, d));
  CHECK(serializeProgram(deep, b, &why));
  CHECK(v.loadBytes(b, &why));
  CHECK(!v.runFrame(0));
  CHECK(v.error.find("pile d'appels") != std::string::npos);
}

void testDiagnostics() {
  CHECK(expectError("fn main() -> int { let x: int = true; return 0; }\n", "type incompatible"));
  CHECK(expectError("fn main() -> int { return x; }\n", "variable non declaree"));
  CHECK(expectError("fn main() -> int { let x: int = 4 / 0; return x; }\n",
                    "division ou modulo par zero"));
  CHECK(expectError("fn main() -> int { let x: int = 1; x = 2; return x; }\n",
                    "non modifiable"));
  CHECK(expectError("fn main() -> int { let x: int = 1; }\n", "retourner une valeur"));
  CHECK(expectError("fn main() -> int { return 1 }\n", "';' attendu"));
  CHECK(expectError("fn foo(a: int, a: int) -> int { return a; }\n"
                    "fn main() -> int { return 0; }\n",
                    "parametre en double"));
  CHECK(expectError("fn main() -> int { clear(1, 2); return 0; }\n", "argument(s) attendu"));
  CHECK(expectError("fn main() -> int { return foo(); }\n", "fonction inconnue"));
  CHECK(expectError("fn main() -> bool { return true; }\n", "main doit retourner int"));
  CHECK(expectError("fn main() -> int { if (1) { return 1; } return 0; }\n",
                    "condition if de type bool"));
  CHECK(expectError("fn main() -> int { return true + 1; }\n",
                    "operateur arithmetique sur int"));
  Program p;
  std::vector<Diagnostic> d;
  CHECK(!compileSource("fn main() -> int { clear(1, 2); return 0; }\n", "loc.gpx", p, d));
  bool hasPos = false;
  for (const auto& x : d)
    if (x.format().find("loc.gpx:1:") != std::string::npos) hasPos = true;
  CHECK(hasPos);
}

void testMetadataAndAssets() {
  Program p;
  std::vector<Diagnostic> d;
  CHECK(compileSource(kSample, "meta.gpx", p, d));
  p.metadata = {{"title", "Aurore"}, {"version", "1.2"}, {"category", "action"}};
  Asset cover;
  cover.name = "cover";
  cover.kind = AssetKind::Png;
  cover.width = 16;
  cover.height = 9;
  cover.data = {'P', 'N', 'G', 0, 1, 2, 3};
  Asset data;
  data.name = "music";
  data.kind = AssetKind::Blob;
  data.data = {9, 8, 7};
  p.assets = {cover, data};
  p.metadata.push_back({"cover", "cover"});
  p.metadata.push_back({"logo", "music"});

  std::vector<uint8_t> bytes;
  std::string why;
  CHECK(serializeProgram(p, bytes, &why));
  CHECK(get16(bytes.data() + 4) == kFormatVersion);
  Program parsed;
  CHECK(parseProgram(bytes, parsed, &why));
  CHECK(parsed.meta("title") == "Aurore");
  CHECK(parsed.meta("cover") == "cover");
  const Asset* a = parsed.findAsset("cover");
  CHECK(a && a->kind == AssetKind::Png && a->width == 16 && a->height == 9);
  CHECK(a && a->data.size() == 7 && a->data[0] == 'P');
  const Asset* b = parsed.findAsset("music");
  CHECK(b && b->kind == AssetKind::Blob && b->data.size() == 3 && b->data[2] == 7);

  // Version 1 toujours lisible et sans metadonnees.
  Program plain = p;
  plain.metadata.clear();
  plain.assets.clear();
  std::vector<uint8_t> v1;
  CHECK(serializeProgram(plain, v1, &why, 1));
  CHECK(get16(v1.data() + 4) == 1 && v1.size() < bytes.size());
  Program parsedV1;
  CHECK(parseProgram(v1, parsedV1, &why));
  CHECK(parsedV1.metadata.empty() && parsedV1.assets.empty());
  CHECK(parsedV1.code.size() == plain.code.size());

  // Ressources et metadonnees invalides.
  Program bad = p;
  for (MetaEntry& e : bad.metadata)
    if (e.key == "cover") e.value = "absent";
  std::vector<uint8_t> tmp;
  CHECK(!serializeProgram(bad, tmp, &why));
  CHECK(why.find("introuvable") != std::string::npos);

  bad = p;
  bad.assets.push_back(cover);  // doublon
  CHECK(!serializeProgram(bad, tmp, &why));
  CHECK(why.find("double") != std::string::npos);

  bad = p;
  bad.assets[0].width = 0;
  CHECK(!serializeProgram(bad, tmp, &why));
  CHECK(why.find("dimensions") != std::string::npos);

  bad = p;
  bad.metadata.push_back({"title", "bis"});
  CHECK(!serializeProgram(bad, tmp, &why));
  CHECK(why.find("double") != std::string::npos);

  bad = p;
  bad.assets[1].data.clear();
  CHECK(!serializeProgram(bad, tmp, &why));
  CHECK(why.find("vide") != std::string::npos);

  // V1 refuse les metadonnees.
  CHECK(!serializeProgram(p, tmp, &why, 1));
  CHECK(why.find("v2") != std::string::npos);

  // Corruption de la section ressources detectee par la somme de controle.
  std::vector<uint8_t> corrupt = bytes;
  corrupt.back() ^= 0xAA;
  CHECK(!parseProgram(corrupt, parsed, &why));
  CHECK(why.find("somme de controle") != std::string::npos);
}

void testSaveState() {
  Program p;
  std::vector<Diagnostic> d;
  CHECK(compileSource(kSample, "sample.gpx", p, d));
  std::vector<uint8_t> bytes;
  std::string why;
  CHECK(serializeProgram(p, bytes, &why));

  Vm a;
  CHECK(a.loadBytes(bytes, &why));
  CHECK(a.runFrame(0));
  std::vector<uint8_t> state = a.saveState();
  CHECK(state.size() > 64 && std::memcmp(state.data(), "G3ST", 4) == 0);

  Vm b;
  CHECK(b.loadBytes(bytes, &why));
  CHECK(b.loadState(state, &why));
  CHECK(b.fb == a.fb && !b.exited && b.frameDone);
  CHECK(b.runFrame(1));
  CHECK(b.sounds.size() == 1 && b.sounds[0].hz == 440);
  CHECK(b.runFrame(0));
  CHECK(b.fb[10 * Vm::GW + 25] == 0xFFC82832u);
  CHECK(b.runFrame(0));
  CHECK(b.fb[0] == 0xFF010203u && !b.exited);
  CHECK(b.runFrame(0));
  CHECK(b.exited && b.exitCode == 4 && b.error.empty());

  Vm c;
  CHECK(c.loadBytes(bytes, &why));
  std::vector<uint8_t> bad = state;
  bad[0] = 'X';
  CHECK(!c.loadState(bad, &why));
  bad = state;
  bad.resize(20);
  CHECK(!c.loadState(bad, &why));
  bad = state;
  bad[4] = 9;
  CHECK(!c.loadState(bad, &why));
  bad = state;
  bad[8] ^= 0xFF;  // signature programme
  CHECK(!c.loadState(bad, &why));
  bad = state;
  bad.resize(bad.size() - 1);
  CHECK(!c.loadState(bad, &why));

  Program other;
  const char* src = "fn main() -> int { clear(0, 0, 0); frame(); return 0; }\n";
  CHECK(compileSource(src, "other.gpx", other, d));
  std::vector<uint8_t> otherBytes;
  CHECK(serializeProgram(other, otherBytes, &why));
  Vm wrong;
  CHECK(wrong.loadBytes(otherBytes, &why));
  CHECK(!wrong.loadState(state, &why));
  CHECK(why.find("incompatible") != std::string::npos);
}

void testValidation() {
  Program p;
  std::vector<Diagnostic> d;
  CHECK(compileSource(kSample, "sample.gpx", p, d));
  std::vector<uint8_t> good;
  std::string why;
  CHECK(serializeProgram(p, good, &why));

  Program parsed;
  std::vector<uint8_t> bad = good;
  bad[0] = 'X';
  CHECK(!parseProgram(bad, parsed, &why));
  CHECK(why.find("signature") != std::string::npos);

  bad = good;
  bad.resize(20);
  CHECK(!parseProgram(bad, parsed, &why));
  CHECK(why.find("tronque") != std::string::npos || why.find("taille") != std::string::npos);

  bad = good;
  bad[4] = 99;
  CHECK(!parseProgram(bad, parsed, &why));
  CHECK(why.find("version") != std::string::npos);

  bad = good;
  bad[bad.size() - 1] ^= 0x55;
  CHECK(!parseProgram(bad, parsed, &why));
  CHECK(why.find("somme de controle") != std::string::npos);

  // Code altere avec somme de controle recalculee : le validateur doit refuser l'opcode.
  uint32_t sectionCount = get32(good.data() + 24);
  uint32_t codeOff = 0;
  for (uint32_t i = 0; i < sectionCount; ++i) {
    uint32_t at = kHeaderSize + i * 12;
    if (get32(good.data() + at) == kSectionCode) codeOff = get32(good.data() + at + 4);
  }
  CHECK(codeOff != 0);
  bad = good;
  bad[codeOff] = 0xFF;
  uint32_t sum = fnv1a(bad.data() + kHeaderSize, bad.size() - kHeaderSize);
  for (int i = 0; i < 4; ++i) bad[12 + i] = uint8_t(sum >> (8 * i));
  CHECK(!parseProgram(bad, parsed, &why));
  CHECK(why.find("opcode") != std::string::npos);

  Program invalid = p;
  for (Instr& in : invalid.code)
    if (in.op == Op::Jmp || in.op == Op::Jz || in.op == Op::Jnz) {
      in.arg = int32_t(invalid.code.size() + 3);
      break;
    }
  std::vector<uint8_t> tmp;
  CHECK(!serializeProgram(invalid, tmp, &why));
  CHECK(why.find("saut hors") != std::string::npos);
}

}  // namespace

int main() {
  testCompileAndRun(false);
  testCompileAndRun(true);
  testOptimizer();
  testRuntimeErrors();
  testDiagnostics();
  testMetadataAndAssets();
  testSaveState();
  testValidation();
  if (g_fail) {
    std::fprintf(stderr, "%d echec(s)\n", g_fail);
    return 1;
  }
  std::printf("GPXC : compilateur, format GPX3, optimiseur et VM OK\n");
  return 0;
}
