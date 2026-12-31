// Copyright (c) 2026 VIRTIX STUDIO. Tous droits reserves.
// Tests sans fenetre des reglages etendus et de la compatibilite PYXSET 1.
#include <cmath>
#include <cstdio>

#include "pyxora_settings.hpp"

namespace {
int g_fail = 0;
#define CHECK(c) do { if (!(c)) { std::fprintf(stderr, "ECHEC %s:%d : %s\n", __FILE__, __LINE__, #c); ++g_fail; } } while (0)

void testDefaultsAndGains() {
  pyx::Settings s;
  CHECK(s.fpsLimit == 60 && s.vsync && s.quality == 1);
  CHECK(s.internalRes == 1 && s.textures && s.shadows && s.effects);
  CHECK(s.engine3d == 0);
  CHECK(s.autoSave && s.saveThumbs && s.photoScale == 3);
  CHECK(std::fabs(s.effectiveGain(1.f) - 0.72f) < 1e-4f);
  CHECK(std::fabs(s.effectiveMusicGain(1.f) - 0.56f) < 1e-4f);
  CHECK(std::fabs(s.effectiveAmbienceGain(1.f) - 0.48f) < 1e-4f);
  s.mute = true;
  CHECK(s.effectiveGain(1.f) == 0.f);
  CHECK(s.effectiveMusicGain(1.f) == 0.f);
  CHECK(s.effectiveAmbienceGain(1.f) == 0.f);
  s.mute = false;
  CHECK(s.internalWidth() == 720 && s.internalHeight() == 405);
  CHECK(std::fabs(s.targetFrameMs() - 1000.f / 60.f) < 1e-3f);
}

void testQualityProfiles() {
  pyx::Settings s;
  s.applyQuality(0);
  CHECK(s.quality == 0 && s.internalRes == 0 && !s.shadows && !s.effects && s.dynamicRes);
  CHECK(s.lod == 60.f && !s.smooth);
  s.applyQuality(2);
  CHECK(s.quality == 2 && s.internalRes == 2 && s.shadows && s.effects);
  CHECK(s.lod == 150.f && !s.dynamicRes);
  CHECK(s.internalWidth() == 960 && s.internalHeight() == 540);
  // Un reglage manuel reste possible apres un profil.
  s.internalRes = 1;
  s.shadows = false;
  pyx::Settings copy = s;
  copy.sanitize();
  CHECK(copy.internalRes == 1 && !copy.shadows);
}

void testSanitize() {
  pyx::Settings s;
  s.master = NAN;
  s.music = -50.f;
  s.sfx = 500.f;
  s.ambience = 120.f;
  s.padScale = 5.f;
  s.sensitivity = 999.f;
  s.lod = 900.f;
  s.audioDevice = 9;
  s.fpsLimit = 77;
  s.quality = -3;
  s.internalRes = 12;
  s.engine3d = -4;
  s.photoScale = 0;
  s.speed = 99;
  s.sanitize();
  CHECK(std::fabs(s.master - 80.f) < 1e-4f);
  CHECK(s.music == 0.f && s.sfx == 100.f && s.ambience == 100.f);
  CHECK(s.padScale == 70.f && s.sensitivity == 200.f && s.lod == 150.f);
  CHECK(s.audioDevice == 2 && s.fpsLimit == 60 && s.quality == 0);
  CHECK(s.internalRes == 2 && s.engine3d == 0 && s.photoScale == 1 && s.speed == 3);
}

void testRoundTripAndLegacy() {
  pyx::Settings a;
  a.master = 55.f;
  a.music = 22.f;
  a.sfx = 77.f;
  a.ambience = 33.f;
  a.audioDevice = 2;
  a.quality = 2;
  a.fpsLimit = 120;
  a.vsync = false;
  a.internalRes = 0;
  a.engine3d = 2;
  a.textures = false;
  a.shadows = false;
  a.effects = false;
  a.lod = 125.f;
  a.dynamicRes = true;
  a.autoSave = false;
  a.saveThumbs = false;
  a.photoScale = 2;
  a.debugInfo = true;
  a.sensitivity = 145.f;
  a.invertY = true;
  const std::string text = a.serialize();
  CHECK(text.rfind("PYXSET 1", 0) == 0);
  pyx::Settings b;
  CHECK(b.deserialize(text));
  CHECK(std::fabs(b.master - 55.f) < 1e-3f);
  CHECK(std::fabs(b.music - 22.f) < 1e-3f);
  CHECK(std::fabs(b.ambience - 33.f) < 1e-3f);
  CHECK(b.audioDevice == 2 && b.quality == 2 && b.fpsLimit == 120 && !b.vsync);
  CHECK(b.internalRes == 0 && b.engine3d == 2 && !b.textures && !b.shadows && !b.effects);
  CHECK(std::fabs(b.lod - 125.f) < 1e-3f && b.dynamicRes);
  CHECK(!b.autoSave && !b.saveThumbs && b.photoScale == 2 && b.debugInfo);
  CHECK(std::fabs(b.sensitivity - 145.f) < 1e-3f && b.invertY);

  // Ancien fichier PYXSET 1 sans les nouvelles cles : les valeurs par defaut
  // des nouveaux champs sont conservees et les anciennes sont lues.
  pyx::Settings c;
  CHECK(c.deserialize("PYXSET 1\nMASTER 50\nSFX 80\nMUTE 0\nPAD 110\nSPEED 2\nSCAN 1\n"));
  CHECK(std::fabs(c.master - 50.f) < 1e-3f && std::fabs(c.sfx - 80.f) < 1e-3f);
  CHECK(c.speed == 2 && c.scanlines);
  CHECK(c.quality == 1 && c.fpsLimit == 60 && c.vsync && c.internalRes == 1);
  CHECK(c.engine3d == 0);
  CHECK(c.autoSave && c.photoScale == 3);
  // Ligne inconnue ignoree, en-tete invalide refuse, aucune modification.
  CHECK(!c.deserialize("AUTRE 1\nMASTER 10\n"));
  CHECK(std::fabs(c.master - 50.f) < 1e-3f);
  CHECK(c.deserialize("PYXSET 1\nFUTUR 42\nMASTER 60\n"));
  CHECK(std::fabs(c.master - 60.f) < 1e-3f);
  CHECK(!c.deserialize(""));
}

}  // namespace

int main() {
  testDefaultsAndGains();
  testQualityProfiles();
  testSanitize();
  testRoundTripAndLegacy();
  if (g_fail) {
    std::fprintf(stderr, "%d echec(s)\n", g_fail);
    return 1;
  }
  std::printf("GPX Reglages : profils, bornes, persistance et compatibilite PYXSET 1 OK\n");
  return 0;
}
