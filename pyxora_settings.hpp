// Copyright (c) 2026 VIRTIX STUDIO. Tous droits réservés.
// Reglages persistants (son, FPS, pad virtuel) partages par les applications.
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
  float sfx = 90.f;       // volume des effets en %
  bool mute = false;      // coupe tout le son
  bool showFps = true;
  float padScale = 100.f; // taille du pad virtuel en % (70 a 140)
  bool padLeft = false;   // gaucher : joystick a droite
  int speed = 1;          // frames executees par tick (1 a 3)
  bool scanlines = false;
  bool smooth = true;     // lissage de l'image 320x180 (rendu non pixelise)
  bool showPad = true;    // pad virtuel pendant le jeu

  void sanitize() {
    if (!std::isfinite(master)) master = 80.f;
    if (!std::isfinite(sfx)) sfx = 90.f;
    if (!std::isfinite(padScale)) padScale = 100.f;
    master = std::clamp(master, 0.f, 100.f);
    sfx = std::clamp(sfx, 0.f, 100.f);
    padScale = std::clamp(padScale, 70.f, 140.f);
    speed = std::clamp(speed, 1, 3);
  }

  float effectiveGain(float volume) const {
    if (mute) return 0.f;
    float g = std::clamp(volume, 0.f, 1.f) * (master / 100.f) * (sfx / 100.f);
    return std::clamp(g, 0.f, 1.f);
  }

  // A appeler dans le jeu (apres le demarrage de la boucle).
  void apply(Pyxora& g) const {
    Settings s = *this;
    s.sanitize();
    g.setAudioGain(s.master / 100.f, s.sfx / 100.f, s.mute);
    g.setPadScale(s.padScale / 100.f);
    g.setPadLeft(s.padLeft);
  }

  std::string serialize() const {
    Settings s = *this;
    s.sanitize();
    char buf[256];
    std::snprintf(buf, sizeof buf,
                  "PYXSET 1\nMASTER %.1f\nSFX %.1f\nMUTE %d\nFPS %d\nPAD %.1f\nPADLEFT %d\n"
                  "SPEED %d\nSCAN %d\nSMOOTH %d\nSHOWPAD %d\n",
                  double(s.master), double(s.sfx), s.mute ? 1 : 0, s.showFps ? 1 : 0,
                  double(s.padScale), s.padLeft ? 1 : 0, s.speed, s.scanlines ? 1 : 0,
                  s.smooth ? 1 : 0, s.showPad ? 1 : 0);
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
      if (key == "MASTER") { if (ls >> s.master) any = true; }
      else if (key == "SFX") { if (ls >> s.sfx) any = true; }
      else if (key == "MUTE") { int v = 0; if (ls >> v) { s.mute = v != 0; any = true; } }
      else if (key == "FPS") { int v = 0; if (ls >> v) { s.showFps = v != 0; any = true; } }
      else if (key == "PAD") { if (ls >> s.padScale) any = true; }
      else if (key == "PADLEFT") { int v = 0; if (ls >> v) { s.padLeft = v != 0; any = true; } }
      else if (key == "SPEED") { int v = 1; if (ls >> v) { s.speed = v; any = true; } }
      else if (key == "SCAN") { int v = 0; if (ls >> v) { s.scanlines = v != 0; any = true; } }
      else if (key == "SMOOTH") { int v = 0; if (ls >> v) { s.smooth = v != 0; any = true; } }
      else if (key == "SHOWPAD") { int v = 1; if (ls >> v) { s.showPad = v != 0; any = true; } }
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
