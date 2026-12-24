// Copyright (c) 2026 VIRTIX STUDIO. Tous droits réservés.
// GPX Game : emulateur GPX (jeux .gpxg / .pgx / .xv / .zip / brut GPXG)
// avec pad virtuel A/B/Z + joystick et parametres ImGui.
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <string>
#include <vector>

#include "gpx_demo.hpp"
#include "pyxora_gpx.hpp"
#include "pyxora_settings_ui.hpp"
#include "pyxora_ui.hpp"

using namespace pyx;

namespace {

constexpr int W = 960, H = 540;

std::string truncateText(const std::string& s, size_t n) {
  return s.size() <= n ? s : s.substr(0, n);
}

}  // namespace

int main() {
  Pyxora g("GPX Game", W, H);
  Settings settings;
  settings.load(g, "settings.cfg");
  gpx::Vm vm;
  std::vector<uint8_t> gameBytes, lastBytes = g.readFile(g.dataPath("last_gpx.bin"));
  std::string gameName = "JEU", lastName = g.readText(g.dataPath("last_gpx.txt"));
  if (lastName.empty()) lastName = "DERNIER JEU";
  bool hasLast = !lastBytes.empty();
  bool loaded = false, importPending = false, showSettings = false, showHelp = false;
  float fpsSmooth = 60.f, statusT = 0;
  std::string status;
  auto setStatus = [&](const std::string& s, float t = 3.f) {
    status = s;
    statusT = t;
  };

  auto loadGame = [&](const std::vector<uint8_t>& bytes, const std::string& name) -> bool {
    std::string why;
    if (!vm.loadBytes(bytes, &why)) {
      setStatus("ERREUR: " + why, 4.f);
      return false;
    }
    gameBytes = bytes;
    gameName = name.empty() ? "JEU" : name;
    loaded = true;
    hasLast = true;
    lastBytes = bytes;
    lastName = gameName;
    g.writeFile(g.dataPath("last_gpx.bin"), bytes);
    g.writeText(g.dataPath("last_gpx.txt"), gameName);
    showSettings = false;
    showHelp = false;
    setStatus("JEU CHARGE");
    return true;
  };

  auto beginImport = [&]() {
    if (g.requestImport()) {
      importPending = true;
      setStatus("CHOISIR UN JEU GPX", 6.f);
      return;
    }
    // Repli bureau / test : fichiers a la racine.
    const char* cands[] = {"import.xv", "import.pgx", "import.gpxg", "import.zip",
                           "game.xv", "game.pgx", "game.gpxg", "jeu.gpxg"};
    for (const char* n : cands) {
      std::vector<uint8_t> b = g.readFile(n);
      if (!b.empty() && loadGame(b, n)) return;
    }
    setStatus("AUCUN FICHIER (import.xv/.pgx/.gpxg/.zip)", 4.f);
  };

  auto pollImport = [&]() {
    if (!importPending) return;
    std::string data;
    int r = g.pollImport(data);
    if (r == 0) return;
    importPending = false;
    if (r == 1) {
      std::vector<uint8_t> b(data.begin(), data.end());
      loadGame(b, "FICHIER IMPORTE");
    } else {
      setStatus("IMPORT ANNULE", 2.5f);
    }
  };

  Sound sTest = makeTone(660, 0.18f, 0.30f);

  return g.run([&](Pyxora& g) {
    const float dt = g.dt();
    settings.apply(g);
    focusFrame(g);
    if (statusT > 0) statusT -= dt;
    if (dt > 0.0001f) fpsSmooth += (1.f / dt - fpsSmooth) * 0.08f;
    pollImport();
    g.clear(rgb(10, 12, 20));

    imguiBegin(g);
    const bool overlay = showSettings || showHelp;
    bool testSound = false, settingsChanged = false, closeSettings = false;

    if (showHelp) {
      // ------------------------------------------------------- AIDE
      g.rect(0, 0, W, 44, rgb(16, 18, 26));
      g.text(16, 12, "AIDE / FORMAT GPX", theme().texte, 2);
      if (button(g, "RETOUR", 820, 6, 124, 32) && !showSettings) showHelp = false;
      g.text(40, 64, "EN-TETE GPXG (petit-boutiste)", theme().accent, 2);
      g.text(40, 92, "0x00  4 octets  GPXG", theme().texte, 2);
      g.text(40, 116, "0x04  u16  version = 1", theme().texte, 2);
      g.text(40, 140, "0x06  u32  adresse d'entree", theme().texte, 2);
      g.text(40, 164, "0x0A  u32  taille du code en octets", theme().texte, 2);
      g.text(40, 188, "0x0E  code (instructions u32)", theme().texte, 2);
      g.text(40, 224, "SYSCALLS (r2 = numero)", theme().accent, 2);
      g.text(40, 252, "1  couleur(r4 r5 r6)", theme().texte, 2);
      g.text(40, 276, "2  rectangle(r4 x r5 y r6 w r7 h)", theme().texte, 2);
      g.text(40, 300, "3  fin d'image (60 Hz)", theme().texte, 2);
      g.text(40, 324, "4  entrees -> r2", theme().texte, 2);
      g.text(40, 348, "5  effacer l'ecran", theme().texte, 2);
      g.text(40, 372, "7  afficher r4", theme().texte, 2);
      g.text(40, 396, "10 quitter", theme().texte, 2);
      g.rect(520, 60, 2, 400, rgb(44, 50, 72));
      g.text(548, 64, "ENTREES (syscall 4)", theme().accent, 2);
      g.text(548, 96, "1  GAUCHE", theme().texte, 2);
      g.text(548, 120, "2  DROITE", theme().texte, 2);
      g.text(548, 144, "4  HAUT / SAUT / A", theme().texte, 2);
      g.text(548, 168, "8  BAS", theme().texte, 2);
      g.text(548, 192, "16 B", theme().texte, 2);
      g.text(548, 216, "32 Z", theme().texte, 2);
      g.text(548, 256, "MANETTE", theme().accent, 2);
      g.text(548, 284, "Joystick = directions", theme().texte, 2);
      g.text(548, 308, "A = saut (bit 4)", theme().texte, 2);
      g.text(548, 332, "B = bit 16", theme().texte, 2);
      g.text(548, 356, "Z = bit 32", theme().texte, 2);
      g.text(548, 396, "FICHIERS", theme().accent, 2);
      g.text(548, 424, "GPXG brut : .gpxg .pgx .xv .bin", theme().discret, 1);
      g.text(548, 444, "XVG1 : 'XVG1' + u32 taille + GPXG", theme().discret, 1);
      g.text(548, 464, "ZIP : .xv ou .pgx ou GPXG dedans", theme().discret, 1);
    } else if (!loaded) {
      // ------------------------------------------------------- ACCUEIL
      for (int i = 0; i < 18; ++i) {
        float t = float(i) / 17.f;
        g.rect(0, i * 30, W, 31, Color{uint8_t(20 - 11 * t), uint8_t(26 - 14 * t), uint8_t(44 - 24 * t), 255});
      }
      g.text(54, 40, "GPX GAME", theme().texte, 5);
      g.rect(54, 96, 250, 4, theme().accent);
      g.text(56, 112, "EMULATEUR GPX", theme().accent, 2);
      g.text(56, 136, "XV  -  ZIP  -  PGX  -  BRUT GPXG", theme().discret, 2);
      if (button(g, "CHARGER UN JEU", 56, 166, 300, 44) && !overlay) beginImport();
      if (button(g, "CONTINUER", 56, 216, 300, 44) && !overlay) {
        if (hasLast) {
          if (loadGame(lastBytes, lastName)) setStatus("DERNIER JEU RELANCE");
        } else setStatus("AUCUN DERNIER JEU", 2.f);
      }
      if (button(g, "JEU DEMO", 56, 266, 300, 44) && !overlay) {
        if (loadGame(gpxDemoGame(), "DEMO GPX")) setStatus("DEMO CHARGE");
      }
      if (button(g, "PARAMETRES", 56, 316, 300, 44) && !overlay) showSettings = true;
      if (button(g, "AIDE FORMAT", 56, 366, 300, 44) && !overlay) showHelp = true;
      if (statusT > 0)
        g.text(56, 424, truncateText(status, 42), colors::yellow, 2);
      g.text(56, 460, "A SAUT  B ACTION  Z ACTION 2", theme().discret, 1);
      g.text(56, 478, "SIGNATURE GPXG  -  320x180  -  1 MIO", theme().discret, 1);
      g.text(56, 496, "CHARGE .XV  .ZIP  .PGX  OU BRUT", theme().discret, 1);

      roundRect(g, 422, 160, 500, 332, 16, rgb(5, 6, 9));
      roundRect(g, 418, 154, 500, 332, 16, rgb(24, 28, 44));
      g.text(438, 168, "SIGNATURE D'UN JEU GPX", theme().texte, 2);
      g.text(438, 200, "0x00  GPXG  (47 50 58 47)", theme().accent, 2);
      g.text(438, 226, "0x04  version 1  (u16)", theme().texte, 2);
      g.text(438, 252, "0x06  entree  (u32)", theme().texte, 2);
      g.text(438, 278, "0x0A  taille code  (u32)", theme().texte, 2);
      g.text(438, 304, "0x0E  instructions  (u32)", theme().texte, 2);
      g.rect(438, 336, 456, 2, rgb(44, 50, 72));
      g.text(438, 350, "MEMOIRE 1 MIO  -  BASE 0x1000", theme().discret, 2);
      g.text(438, 374, "ECRAN 320x180  -  IMAGE 3x", theme().discret, 2);
      g.text(438, 398, "SYSCALLS 1..5, 7, 10", theme().discret, 2);
      g.text(438, 422, "ENTREES 1 G  2 D  4 SAUT  8 BAS", theme().discret, 2);
      g.text(438, 446, "16 B  32 Z  (B/Z optionnels)", theme().discret, 2);
      g.text(438, 470, "CONTENEUR XVG1 = XVG1 + u32 + GPXG", theme().discret, 1);
    } else {
      // ------------------------------------------------------- EMULATION
      uint32_t mask = 0;
      float ax = g.axisX(), ay = g.axisY();
      if (ax < -0.35f) mask |= 1;
      if (ax > 0.35f) mask |= 2;
      if (ay < -0.35f) mask |= 4;
      if (ay > 0.35f) mask |= 8;
      if (g.action(0)) mask |= 4;
      if (g.action(1)) mask |= 16;
      if (g.action(2)) mask |= 32;

      if (!showSettings && !vm.exited && vm.err.empty()) {
        for (int i = 0; i < settings.speed; ++i) {
          if (!vm.runFrame(mask)) break;
          if (vm.exited) break;
        }
      }
      vm.draw(*g.canvas(), 0, 0, 3, settings.smooth, settings.scanlines);

      // Petite barre de menu toujours accessible.
      if (button(g, "MENU", 8, 6, 76, 28) && !overlay) showSettings = true;
      if (!showSettings && button(g, "PAUSE", 90, 6, 80, 28)) showSettings = true;
      if (statusT > 0) g.text(180, 14, truncateText(status, 36), colors::yellow, 1);

      if (settings.showFps) {
        char fb[24];
        std::snprintf(fb, sizeof fb, "%d FPS", int(fpsSmooth + 0.5f));
        g.text(W - int(g.textWidth(fb, 1)) - 12, H - 18, fb, rgb(210, 216, 232), 1);
      }

      if (!showSettings && (vm.exited || !vm.err.empty())) {
        g.rect(0, 0, W, H, rgb(6, 8, 14, 170));
        roundRect(g, 292, 152, 376, 236, 18, rgb(5, 6, 9, 225));
        roundRect(g, 290, 148, 376, 236, 18, rgb(24, 28, 44, 252));
        if (!vm.err.empty()) {
          g.textCentered(478, 174, "ERREUR GPX", colors::red, 3);
          g.textCentered(478, 214, truncateText(vm.err, 34), theme().texte, 2);
          char pc[40];
          std::snprintf(pc, sizeof pc, "PC %04X", int(vm.pc));
          g.textCentered(478, 242, pc, theme().discret, 2);
        } else {
          g.textCentered(478, 174, "JEU TERMINE", colors::yellow, 3);
          g.textCentered(478, 216, "MERCI D'AVOIR JOUE", theme().texte, 2);
        }
        if (button(g, "REJOUER", 314, 300, 150, 44)) {
          vm.loadBytes(gameBytes, nullptr);
          setStatus("");
        }
        if (button(g, "ACCUEIL", 492, 300, 150, 44)) {
          loaded = false;
          setStatus("");
        }
      }
    }

    // ------------------------------------------------------- ImGui : parametres
    if (showSettings) {
      ImVec2 ds = ImGui::GetIO().DisplaySize;
      ImVec2 ws(780, loaded ? 464.f : 372.f);
      ImGui::SetNextWindowPos(ImVec2((ds.x - ws.x) * 0.5f, (ds.y - ws.y) * 0.5f), ImGuiCond_Always);
      ImGui::SetNextWindowSize(ws, ImGuiCond_Always);
      bool open = true;
      if (ImGui::Begin("PARAMETRES", &open,
                       ImGuiWindowFlags_NoResize | ImGuiWindowFlags_NoCollapse | ImGuiWindowFlags_NoMove)) {
        if (loaded) {
          ImGui::TextColored(ImVec4(1.f, 0.85f, 0.35f, 1.f), "JEU EN PAUSE");
          if (ImGui::Button("REPRENDRE", ImVec2(150, 34))) closeSettings = true;
          ImGui::SameLine();
          if (ImGui::Button("RECOMMENCER", ImVec2(170, 34))) {
            vm.loadBytes(gameBytes, nullptr);
            closeSettings = true;
          }
          ImGui::SameLine();
          if (ImGui::Button("CHARGER", ImVec2(130, 34))) {
            closeSettings = true;
            beginImport();
          }
          ImGui::SameLine();
          if (ImGui::Button("ACCUEIL", ImVec2(130, 34))) {
            closeSettings = true;
            loaded = false;
          }
          ImGui::Separator();
        }
        if (settingsBody(settings, testSound)) settingsChanged = true;
        if (!loaded) {
          ImGui::Spacing();
          if (ImGui::Button("FERMER", ImVec2(160, 36))) closeSettings = true;
        }
      }
      ImGui::End();
      if (!open) closeSettings = true;
      if (testSound) g.play(sTest, 0.7f);
      if (closeSettings) {
        showSettings = false;
        settings.apply(g);
        settings.save(g);
        settingsChanged = false;
      } else if (settingsChanged) {
        settings.apply(g);
        settings.save(g);
        settingsChanged = false;
      }
    }

    imguiRender(g);

    if (loaded && !showHelp && !showSettings && settings.showPad && !vm.exited && vm.err.empty()) {
      g.touchPad(true);
      g.touchControls(false);
    } else {
      g.touchPad(false);
      g.touchControls(false);
    }
  });
}
