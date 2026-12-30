// Copyright (c) 2026 VIRTIX STUDIO. Tous droits reserves.
// Tests sans fenetre du format de sauvegarde GPX Game (miniature, controle integrite).
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <map>
#include <string>
#include <vector>

#include "gpx/save.hpp"

using namespace gpx3;

namespace {

int g_fail = 0;
#define CHECK(c) do { if (!(c)) { std::fprintf(stderr, "ECHEC %s:%d : %s\n", __FILE__, __LINE__, #c); ++g_fail; } } while (0)

std::vector<uint32_t> sampleFb(int w, int h) {
  std::vector<uint32_t> fb(size_t(w) * h);
  for (int y = 0; y < h; ++y)
    for (int x = 0; x < w; ++x) {
      uint32_t r = uint32_t(x * 255 / std::max(1, w - 1));
      uint32_t g = uint32_t(y * 255 / std::max(1, h - 1));
      fb[size_t(y) * w + x] = 0xFF000000u | (r << 16) | (g << 8) | 0x80u;
    }
  return fb;
}

void testRoundTrip() {
  std::vector<uint32_t> fb = sampleFb(320, 180);
  std::vector<uint8_t> payload = {'G', '3', 'S', 'T', 1, 2, 3, 4, 5};
  SaveSlot s = makeSaveSlot("Aurore - chapitre 2", payload, fb.data(), 320, 180, 3,
                            SaveKind::Manual, 1767225600);
  CHECK(s.uniqueId != 0);
  CHECK(s.thumbW == 80 && s.thumbH == 45 && s.thumb.size() == 80u * 45u);
  CHECK(s.slot == 3 && s.kind == SaveKind::Manual && s.dataVersion == 1);

  std::vector<uint8_t> bytes;
  std::string why;
  CHECK(serializeSave(s, bytes, &why));
  CHECK(bytes.size() == kSaveHeaderSize + s.name.size() + s.thumb.size() * 2 + payload.size());
  CHECK(bytes.size() <= kMaxSaveFile);
  CHECK(std::memcmp(bytes.data(), "GPXS", 4) == 0);

  SaveSlot out;
  CHECK(parseSave(bytes, out, &why));
  CHECK(out.name == s.name && out.payload == s.payload && out.thumb == s.thumb);
  CHECK(out.uniqueId == s.uniqueId && out.timestamp == s.timestamp);
  CHECK(out.kind == SaveKind::Manual && out.slot == 3 && out.dataVersion == 1);
  CHECK(out.thumbW == 80 && out.thumbH == 45);

  // La miniature doit refleter les couleurs de depart (coin haut gauche / bas droit).
  uint32_t c0 = thumbnailColor(out.thumb[0]);
  uint32_t c1 = thumbnailColor(out.thumb[out.thumb.size() - 1]);
  CHECK(((c0 >> 16) & 255) < 12 && ((c0 >> 8) & 255) < 12);
  CHECK(((c1 >> 16) & 255) > 240 && ((c1 >> 8) & 255) > 240);

  // Emplacement automatique.
  SaveSlot a = makeSaveSlot("Auto", payload, fb.data(), 320, 180, 1, SaveKind::Auto, 1767225700);
  CHECK(a.slot == 0);
  std::vector<uint8_t> ab;
  CHECK(serializeSave(a, ab, &why));
  SaveSlot ao;
  CHECK(parseSave(ab, ao, &why));
  CHECK(ao.kind == SaveKind::Auto && ao.slot == 0);
  CHECK(a.uniqueId != s.uniqueId);

  // Sans miniature (par exemple jeu sans framebuffer).
  SaveSlot plain = makeSaveSlot("Vide", payload, nullptr, 0, 0, 1, SaveKind::Manual, 1767225800);
  CHECK(plain.thumb.empty() && plain.thumbW == 0 && plain.thumbH == 0);
  std::vector<uint8_t> pb;
  CHECK(serializeSave(plain, pb, &why));
  SaveSlot po;
  CHECK(parseSave(pb, po, &why));
  CHECK(po.thumb.empty() && po.payload == payload);
}

void testCorruption() {
  std::vector<uint8_t> payload = {1, 2, 3, 4};
  SaveSlot s = makeSaveSlot("Test", payload, nullptr, 0, 0, 2, SaveKind::Manual, 1767225900);
  std::vector<uint8_t> good;
  std::string why;
  CHECK(serializeSave(s, good, &why));
  SaveSlot out;

  std::vector<uint8_t> bad = good;
  bad[0] = 'X';
  CHECK(!parseSave(bad, out, &why));
  CHECK(why.find("signature") != std::string::npos);

  bad = good;
  bad.resize(20);
  CHECK(!parseSave(bad, out, &why));
  CHECK(why.find("tronquee") != std::string::npos);

  bad = good;
  bad[4] = 9;
  CHECK(!parseSave(bad, out, &why));
  CHECK(why.find("version") != std::string::npos);

  bad = good;
  bad.back() ^= 0x40;
  CHECK(!parseSave(bad, out, &why));
  CHECK(why.find("controle") != std::string::npos);

  bad = good;
  bad.push_back(0);
  CHECK(!parseSave(bad, out, &why));
  CHECK(why.find("incoherente") != std::string::npos || why.find("taille") != std::string::npos);

  bad = good;
  bad.erase(bad.begin() + 20);
  CHECK(!parseSave(bad, out, &why));

  // Validation directe des slots.
  SaveSlot inv = s;
  inv.uniqueId = 0;
  std::vector<uint8_t> tmp;
  CHECK(!serializeSave(inv, tmp, &why));
  CHECK(why.find("identifiant") != std::string::npos);

  inv = s;
  inv.slot = 0;
  CHECK(!serializeSave(inv, tmp, &why));
  CHECK(why.find("emplacement") != std::string::npos);

  inv = s;
  inv.kind = SaveKind::Auto;
  inv.slot = 2;
  CHECK(!serializeSave(inv, tmp, &why));

  inv = s;
  inv.payload.clear();
  CHECK(!serializeSave(inv, tmp, &why));
  CHECK(why.find("vide") != std::string::npos);

  inv = s;
  inv.thumbW = 8;
  inv.thumbH = 8;
  inv.thumb.assign(10, 0);
  CHECK(!serializeSave(inv, tmp, &why));
  CHECK(why.find("miniature") != std::string::npos);

  inv = s;
  inv.name.clear();
  CHECK(!serializeSave(inv, tmp, &why));
  CHECK(why.find("nom") != std::string::npos);

  inv = s;
  inv.name = "a\nb";
  CHECK(!serializeSave(inv, tmp, &why));
}

void testStorage() {
  std::map<std::string, std::vector<uint8_t>> files;
  SaveIo io;
  io.read = [&](const std::string& p) {
    auto it = files.find(p);
    return it == files.end() ? std::vector<uint8_t>() : it->second;
  };
  io.write = [&](const std::string& p, const std::vector<uint8_t>& d) {
    files[p] = d;
    return true;
  };
  std::vector<uint8_t> payload = {'G', '3', 'S', 'T', 7, 8, 9};
  SaveSlot s = makeSaveSlot("Slot 1", payload, nullptr, 0, 0, 1, SaveKind::Manual, 1767226000);
  std::string path = saveFilePath("/tmp/base", 1, SaveKind::Manual);
  CHECK(path == "/tmp/base.slot1.gpxs");
  CHECK(saveFilePath("/tmp/base", 0, SaveKind::Auto) == "/tmp/base.auto.gpxs");

  std::string why;
  CHECK(storeSave(io, path, s, &why));
  CHECK(files.count(path) == 1);
  SaveSlot out;
  CHECK(loadSave(io, path, out, &why));
  CHECK(out.uniqueId == s.uniqueId && out.payload == payload);

  CHECK(!loadSave(io, "/tmp/absent.gpxs", out, &why));
  CHECK(why.find("absente") != std::string::npos);

  // Ecriture qui echoue : storeSave doit le signaler.
  SaveIo bad = io;
  bad.write = [](const std::string&, const std::vector<uint8_t>&) { return false; };
  CHECK(!storeSave(bad, "/tmp/x.gpxs", s, &why));
  CHECK(why.find("ecriture") != std::string::npos);

  // Fichier corrompu apres stockage.
  files[path][kSaveHeaderSize + 3] ^= 0xFF;
  CHECK(!loadSave(io, path, out, &why));
  CHECK(why.find("controle") != std::string::npos);
}

}  // namespace

int main() {
  testRoundTrip();
  testCorruption();
  testStorage();
  if (g_fail) {
    std::fprintf(stderr, "%d echec(s)\n", g_fail);
    return 1;
  }
  std::printf("GPXS : sauvegardes multi-slots, miniatures et integrite OK\n");
  return 0;
}
