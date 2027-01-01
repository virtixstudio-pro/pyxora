// Copyright (c) 2026 VIRTIX STUDIO. Tous droits réservés.
// Reglages persistants (son, affichage, qualite, commandes) partages par les applications.
#pragma once

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <sstream>
#include <string>

#include "pyxora.hpp"

namespace pyx {

struct Settings {
  float master = 80.f;    // volume general en %
  float music = 70.f;     // volume musique en %
  float sfx = 90.f;       // volume des effets en %
  float ambience = 60.f;  // volume ambiances en %
  bool mute = false;      // coupe tout le son
  int audioDevice = 0;    // 0 auto, 1 haut-parleur, 2 casque
  bool showFps = true;
  float padScale = 100.f; // taille du pad virtuel en % (70 a 140)
  bool padLeft = false;   // gaucher : joystick a droite
  float sensitivity = 100.f; // sensibilite joystick / tactile en %
  bool invertY = false;   // inversion axe vertical
  int speed = 1;          // frames executees par tick (1 a 3)
  bool scanlines = false;
  bool smooth = true;     // lissage de l'image 320x180 (rendu non pixelise)
  bool showPad = true;    // pad virtuel pendant le jeu

  // Profil 0 economie, 1 equilibre, 2 ultra. Les champs restent modifiables.
  int quality = 1;
  int fpsLimit = 60;      // 0 illimite, sinon 30/60/120/144
  bool vsync = true;
  int internalRes = 1;    // 0 = 480x270, 1 = 720x405, 2 = 960x540 (rendu 3D)
  bool textures = true;
  bool shadows = true;
  bool effects = true;
  float lod = 100.f;      // distance LOD en % (50 a 150)
  bool dynamicRes = false; // baisse de resolution 3D si le budget temps est depasse
  int engine3d = 0;        // 0 auto (Vulkan puis GLES puis logiciel), 1 OpenGL ES, 2 Vulkan

  bool autoSave = true;   // sauvegarde automatique periodique
  bool saveThumbs = true; // miniatures dans les sauvegardes
  int photoScale = 3;     // echelle des captures (1 a 3)
  bool debugInfo = false; // diagnostic a l'ecran
  bool showGameBar = true; // barre de jeu (menu, pause, sauvegarde, photo)
  bool autoImport = true;  // import automatique des jeux de Download au demarrage
  int vmRamMb = 0;        // RAM VM : 0 auto (en-tete), sinon 2048/4096/8192/12288 Mo

  // Applique un profil de qualite coherent ; l'utilisateur peut ensuite ajuster.
  void applyQuality(int q) {
    quality = std::clamp(q, 0, 2);
    if (quality == 0) {
      internalRes = 0; shadows = false; effects = false; textures = true;
      lod = 60.f; dynamicRes = true; smooth = false;
    } else if (quality == 1) {
      internalRes = 1; shadows = true; effects = true; textures = true;
      lod = 100.f; dynamicRes = false; smooth = true;
    } else {
      internalRes = 2; shadows = true; effects = true; textures = true;
      lod = 150.f; dynamicRes = false; smooth = true;
    }
  }

  void sanitize() {
    auto fix = [](float& v, float def, float lo, float hi) {
      if (!std::isfinite(v)) v = def;
      v = std::clamp(v, lo, hi);
    };
    fix(master, 80.f, 0.f, 100.f);
    fix(music, 70.f, 0.f, 100.f);
    fix(sfx, 90.f, 0.f, 100.f);
    fix(ambience, 60.f, 0.f, 100.f);
    fix(padScale, 100.f, 70.f, 140.f);
    fix(sensitivity, 100.f, 50.f, 200.f);
    fix(lod, 100.f, 50.f, 150.f);
    audioDevice = std::clamp(audioDevice, 0, 2);
    speed = std::clamp(speed, 1, 3);
    quality = std::clamp(quality, 0, 2);
    internalRes = std::clamp(internalRes, 0, 2);
    engine3d = std::clamp(engine3d, 0, 2);
    photoScale = std::clamp(photoScale, 1, 3);
    if (vmRamMb != 0 && vmRamMb != 2048 && vmRamMb != 4096 && vmRamMb != 8192 && vmRamMb != 12288)
      vmRamMb = 0;
    if (fpsLimit != 0 && fpsLimit != 30 && fpsLimit != 60 && fpsLimit != 120 && fpsLimit != 144)
      fpsLimit = 60;
  }

  float effectiveGain(float volume) const {
    if (mute) return 0.f;
    float g = std::clamp(volume, 0.f, 1.f) * (master / 100.f) * (sfx / 100.f);
    return std::clamp(g, 0.f, 1.f);
  }
  float effectiveMusicGain(float volume) const {
    if (mute) return 0.f;
    return std::clamp(std::clamp(volume, 0.f, 1.f) * (master / 100.f) * (music / 100.f), 0.f, 1.f);
  }
  float effectiveAmbienceGain(float volume) const {
    if (mute) return 0.f;
    return std::clamp(std::clamp(volume, 0.f, 1.f) * (master / 100.f) * (ambience / 100.f), 0.f, 1.f);
  }
  int internalWidth() const { return internalRes == 0 ? 480 : (internalRes == 1 ? 720 : 960); }
  int internalHeight() const { return internalRes == 0 ? 270 : (internalRes == 1 ? 405 : 540); }
  float targetFrameMs() const { return fpsLimit > 0 ? 1000.f / float(fpsLimit) : 0.f; }

  // A appeler dans le jeu (apres le demarrage de la boucle).
  void apply(Pyxora& g) const {
    Settings s = *this;
    s.sanitize();
    g.setAudioMix(s.master / 100.f, s.music / 100.f, s.sfx / 100.f, s.ambience / 100.f, s.mute);
    g.setAudioDevice(s.audioDevice);
    g.setFramePolicy(s.fpsLimit, s.vsync);
    g.setPadScale(s.padScale / 100.f);
    g.setPadLeft(s.padLeft);
  }

  std::string serialize() const {
    Settings s = *this;
    s.sanitize();
    char buf[768];
    std::snprintf(buf, sizeof buf,
                  "PYXSET 1\nMASTER %.1f\nMUSIC %.1f\nSFX %.1f\nAMBIENCE %.1f\nMUTE %d\n"
                  "AUDIODEV %d\nFPS %d\nPAD %.1f\nPADLEFT %d\nSENS %.1f\nINVERTY %d\n"
                  "SPEED %d\nSCAN %d\nSMOOTH %d\nSHOWPAD %d\n"
                  "QUALITY %d\nFPSLIMIT %d\nVSYNC %d\nRES %d\nTEXTURES %d\nSHADOWS %d\n"
                  "EFFECTS %d\nLOD %.1f\nDYNRES %d\nENGINE3D %d\nAUTOSAVE %d\nSAVETHUMBS %d\n"
                  "PHOTOSCALE %d\nDEBUG %d\nGAMEBAR %d\nAUTOIMPORT %d\nVMRAM %d\n",
                  double(s.master), double(s.music), double(s.sfx), double(s.ambience),
                  s.mute ? 1 : 0, s.audioDevice, s.showFps ? 1 : 0, double(s.padScale),
                  s.padLeft ? 1 : 0, double(s.sensitivity), s.invertY ? 1 : 0, s.speed,
                  s.scanlines ? 1 : 0, s.smooth ? 1 : 0, s.showPad ? 1 : 0,
                  s.quality, s.fpsLimit, s.vsync ? 1 : 0, s.internalRes, s.textures ? 1 : 0,
                  s.shadows ? 1 : 0, s.effects ? 1 : 0, double(s.lod), s.dynamicRes ? 1 : 0,
                  s.engine3d, s.autoSave ? 1 : 0, s.saveThumbs ? 1 : 0, s.photoScale, s.debugInfo ? 1 : 0,
                  s.showGameBar ? 1 : 0, s.autoImport ? 1 : 0, s.vmRamMb);
    return std::string(buf);
  }

  bool deserialize(const std::string& text) {
    if (text.empty()) return false;
    std::istringstream in(text);
    std::string line;
    if (!std::getline(in, line) || line.rfind("PYXSET", 0) != 0) return false;
    Settings s = *this;
    bool any = false;
    while (std::getline(in, line)) {
      if (!line.empty() && line.back() == '\r') line.pop_back();
      std::istringstream ls(line);
      std::string key;
      if (!(ls >> key)) continue;
      int iv = 0;
      float fv = 0.f;
      if (key == "MASTER") { if (ls >> s.master) any = true; }
      else if (key == "MUSIC") { if (ls >> s.music) any = true; }
      else if (key == "SFX") { if (ls >> s.sfx) any = true; }
      else if (key == "AMBIENCE") { if (ls >> s.ambience) any = true; }
      else if (key == "MUTE") { if (ls >> iv) { s.mute = iv != 0; any = true; } }
      else if (key == "AUDIODEV") { if (ls >> iv) { s.audioDevice = iv; any = true; } }
      else if (key == "FPS") { if (ls >> iv) { s.showFps = iv != 0; any = true; } }
      else if (key == "PAD") { if (ls >> s.padScale) any = true; }
      else if (key == "PADLEFT") { if (ls >> iv) { s.padLeft = iv != 0; any = true; } }
      else if (key == "SENS") { if (ls >> s.sensitivity) any = true; }
      else if (key == "INVERTY") { if (ls >> iv) { s.invertY = iv != 0; any = true; } }
      else if (key == "SPEED") { if (ls >> iv) { s.speed = iv; any = true; } }
      else if (key == "SCAN") { if (ls >> iv) { s.scanlines = iv != 0; any = true; } }
      else if (key == "SMOOTH") { if (ls >> iv) { s.smooth = iv != 0; any = true; } }
      else if (key == "SHOWPAD") { if (ls >> iv) { s.showPad = iv != 0; any = true; } }
      else if (key == "QUALITY") { if (ls >> iv) { s.quality = iv; any = true; } }
      else if (key == "FPSLIMIT") { if (ls >> iv) { s.fpsLimit = iv; any = true; } }
      else if (key == "VSYNC") { if (ls >> iv) { s.vsync = iv != 0; any = true; } }
      else if (key == "RES") { if (ls >> iv) { s.internalRes = iv; any = true; } }
      else if (key == "TEXTURES") { if (ls >> iv) { s.textures = iv != 0; any = true; } }
      else if (key == "SHADOWS") { if (ls >> iv) { s.shadows = iv != 0; any = true; } }
      else if (key == "EFFECTS") { if (ls >> iv) { s.effects = iv != 0; any = true; } }
      else if (key == "LOD") { if (ls >> s.lod) any = true; }
      else if (key == "ENGINE3D") { if (ls >> iv) { s.engine3d = iv; any = true; } }
      else if (key == "DYNRES") { if (ls >> iv) { s.dynamicRes = iv != 0; any = true; } }
      else if (key == "AUTOSAVE") { if (ls >> iv) { s.autoSave = iv != 0; any = true; } }
      else if (key == "SAVETHUMBS") { if (ls >> iv) { s.saveThumbs = iv != 0; any = true; } }
      else if (key == "PHOTOSCALE") { if (ls >> iv) { s.photoScale = iv; any = true; } }
      else if (key == "DEBUG") { if (ls >> iv) { s.debugInfo = iv != 0; any = true; } }
      else if (key == "GAMEBAR") { if (ls >> iv) { s.showGameBar = iv != 0; any = true; } }
      else if (key == "AUTOIMPORT") { if (ls >> iv) { s.autoImport = iv != 0; any = true; } }
      else if (key == "VMRAM") { if (ls >> iv) { s.vmRamMb = iv; any = true; } }
      else if (key == "SENSITIVITY") { if (ls >> fv) { s.sensitivity = fv; any = true; } }
    }
    if (!any) return false;
    s.sanitize();
    *this = s;
    return true;
  }

  bool load(Pyxora& g, const std::string& file = "settings.cfg") {
    return deserialize(g.readText(g.dataPath(file)));
  }
  bool save(Pyxora& g, const std::string& file = "settings.cfg") const {
    return g.writeText(g.dataPath(file), serialize());
  }
};

}  // namespace pyx
