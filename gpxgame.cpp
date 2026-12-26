// Copyright (c) 2026 VIRTIX STUDIO. Tous droits réservés.
// GPX Game : emulateur GPX (jeux .gpxg / .pgx / .xv / .zip / brut GPXG)
// avec pad virtuel A/B/Z + joystick et parametres ImGui.
#include <dirent.h>
#include <sys/stat.h>

#include <algorithm>
#include <cctype>
#include <cstdint>
#include <cstdlib>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <string>
#include <vector>

#include "gpx_demo.hpp"
#include "gpxv_demo.hpp"
#include "pyxora_gpx.hpp"
#include "pyxora_settings_ui.hpp"
#include "pyxora_ui.hpp"

using namespace pyx;

namespace {

constexpr int W = 960, H = 540;

std::string truncateText(const std::string& s, size_t n) {
  return s.size() <= n ? s : s.substr(0, n);
}

struct Recent {
  std::string file, name;
  bool video() const { return file.compare(0, 7, "videos/") == 0; }
};

std::string libPath(Pyxora& g, const std::string& rel) {
  return g.dataPath("GPXGame/" + rel);
}

std::string slugify(const std::string& s) {
  std::string o;
  for (char c : s) {
    unsigned char u = static_cast<unsigned char>(c);
    if (std::isalnum(u)) o += static_cast<char>(std::tolower(u));
    else if (!o.empty() && o.back() != '_') o += '_';
  }
  while (!o.empty() && o.back() == '_') o.pop_back();
  if (o.empty()) o = "jeu";
  return o.substr(0, 32);
}

std::string shortHash(const std::vector<uint8_t>& b) {
  uint32_t h = 2166136261u;
  for (uint8_t c : b) h = (h ^ c) * 16777619u;
  char buf[16];
  std::snprintf(buf, sizeof buf, "%06X", static_cast<unsigned>(h & 0xFFFFFF));
  return buf;
}

void ensureTree(Pyxora& g) {
  const char* dirs[] = {"", "games", "videos", "saves", "config"};
  for (const char* d : dirs) mkdir(libPath(g, d).c_str(), 0755);
  if (g.readText(libPath(g, "config/init.cfg")).empty())
    g.writeText(libPath(g, "config/init.cfg"), "version=1\n");
}

std::vector<Recent> loadRecent(Pyxora& g) {
  std::vector<Recent> out;
  std::string t = g.readText(libPath(g, "recent.txt"));
  size_t p = 0;
  while (p < t.size()) {
    size_t e = t.find('\n', p);
    if (e == std::string::npos) e = t.size();
    std::string line = t.substr(p, e - p);
    p = e + 1;
    size_t a = line.find('|');
    if (a == std::string::npos || a == 0) continue;
    out.push_back({line.substr(0, a), line.substr(a + 1)});
  }
  return out;
}

void saveRecent(Pyxora& g, const std::vector<Recent>& r) {
  std::string t;
  for (const Recent& e : r) t += e.file + "|" + e.name + "\n";
  g.writeText(libPath(g, "recent.txt"), t);
}

void addRecent(Pyxora& g, std::vector<Recent>& r, const std::string& name,
               const std::vector<uint8_t>& bytes, bool video, const std::string& existing) {
  std::string file = existing;
  if (file.empty()) {
    file = std::string(video ? "videos/" : "games/") + slugify(name) + (video ? ".gpxv" : ".gpxg");
    g.writeFile(libPath(g, file), bytes);
  }
  r.erase(std::remove_if(r.begin(), r.end(), [&](const Recent& e) { return e.file == file; }),
          r.end());
  r.insert(r.begin(), Recent{file, name});
  if (r.size() > 8) r.erase(r.begin() + 8, r.end());
  saveRecent(g, r);
}

void scanLibrary(Pyxora& g, std::vector<Recent>& r) {
  const char* subs[] = {"games", "videos"};
  for (const char* sub : subs) {
    DIR* d = opendir(libPath(g, sub).c_str());
    if (!d) continue;
    while (dirent* ent = readdir(d)) {
      std::string n = ent->d_name;
      size_t dot = n.rfind('.');
      if (dot == std::string::npos || dot == 0) continue;
      std::string ext = n.substr(dot + 1);
      for (char& c : ext) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
      if (ext != "gpxg" && ext != "pgx" && ext != "xv" && ext != "gpxv") continue;
      std::string file = std::string(sub) + "/" + n;
      bool known = false;
      for (const Recent& e : r) known = known || e.file == file;
      if (!known && r.size() < 8) r.push_back({file, n.substr(0, dot)});
    }
    closedir(d);
  }
}

std::string extOf(const std::string& n) {
  size_t dot = n.rfind('.');
  if (dot == std::string::npos || dot == 0) return "";
  std::string e = n.substr(dot + 1);
  for (char& c : e) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
  return e;
}

bool readAll(const std::string& path, std::vector<uint8_t>& out) {
  FILE* f = std::fopen(path.c_str(), "rb");
  if (!f) return false;
  std::fseek(f, 0, SEEK_END);
  long n = std::ftell(f);
  std::fseek(f, 0, SEEK_SET);
  if (n < 4 || n > 64L * 1024 * 1024) {
    std::fclose(f);
    return false;
  }
  out.resize(static_cast<size_t>(n));
  bool ok = std::fread(out.data(), 1, out.size(), f) == out.size();
  std::fclose(f);
  return ok;
}

int kindOf(const std::string& ext, const std::vector<uint8_t>& b) {
  auto is = [&](const char* m) { return std::memcmp(b.data(), m, 4) == 0; };
  if ((ext == "gpxg" || ext == "pgx") && is("GPXG")) return 1;
  if (ext == "xv" && is("XVG1")) return 1;
  if (ext == "gpxv" && is("GPXV")) return 2;
  return 0;
}

bool exists(const std::string& path) {
  struct stat st;
  return stat(path.c_str(), &st) == 0;
}

int importFolder(Pyxora& g, const std::string& dir, int depth) {
  int copied = 0;
  DIR* d = opendir(dir.c_str());
  if (!d) return 0;
  while (dirent* ent = readdir(d)) {
    std::string n = ent->d_name;
    if (n.empty() || n[0] == '.') continue;
    std::string full = dir + "/" + n;
    struct stat st;
    if (stat(full.c_str(), &st) != 0) continue;
    if (S_ISDIR(st.st_mode)) {
      if (depth > 0 && n != "Android" && n != "GPXGame") copied += importFolder(g, full, depth - 1);
      continue;
    }
    std::string ext = extOf(n);
    if (ext != "gpxg" && ext != "pgx" && ext != "xv" && ext != "gpxv") continue;
    if (exists(libPath(g, "games/" + n)) || exists(libPath(g, "videos/" + n))) continue;
    std::vector<uint8_t> b;
    if (!readAll(full, b)) continue;
    int k = kindOf(ext, b);
    if (k == 0) continue;
    if (g.writeFile(libPath(g, std::string(k == 2 ? "videos/" : "games/") + n), b)) copied++;
  }
  closedir(d);
  return copied;
}

int autoImport(Pyxora& g) {
  std::vector<std::string> roots = {"/storage/emulated/0/Download", "/storage/emulated/0/Documents",
                                    "/sdcard/Download", ".", libPath(g, "..")};
  if (const char* h = std::getenv("HOME")) {
    roots.push_back(std::string(h) + "/storage/downloads");
    roots.push_back(std::string(h) + "/Downloads");
  }
  int total = 0;
  for (const std::string& r : roots) total += importFolder(g, r, 1);
  return total;
}

}  // namespace

int main() {
  Pyxora g("GPX Game", W, H);
  Settings settings;
  settings.load(g, "settings.cfg");
  ensureTree(g);
  int importedCount = autoImport(g);
  std::vector<Recent> recents = loadRecent(g);
  scanLibrary(g, recents);
  saveRecent(g, recents);
  std::string openingFile;
  gpx::Vm vm;
  gpx::VideoGpx video;
  bool isVideo = false;
  std::vector<uint8_t> gameBytes, lastBytes = g.readFile(g.dataPath("last_gpx.bin"));
  std::string gameName = "JEU", lastName = g.readText(g.dataPath("last_gpx.txt"));
  if (lastName.empty()) lastName = "DERNIER JEU";
  bool hasLast = !lastBytes.empty();
  bool loaded = false, importPending = false, showSettings = false;
  float fpsSmooth = 60.f, statusT = 0;
  std::string status;
  auto setStatus = [&](const std::string& s, float t = 3.f) {
    status = s;
    statusT = t;
  };

  if (importedCount > 0)
    setStatus(std::to_string(importedCount) + " FICHIER(S) IMPORTE(S)", 4.f);

  auto loadGame = [&](const std::vector<uint8_t>& bytes, const std::string& name) -> bool {
    std::string why;
    bool vid = bytes.size() >= 4 && std::memcmp(bytes.data(), "GPXV", 4) == 0;
    if (vid) {
      if (!video.loadBytes(bytes, &why)) {
        setStatus("ERREUR: " + why, 4.f);
        return false;
      }
    } else if (!vm.loadBytes(bytes, &why)) {
      setStatus("ERREUR: " + why, 4.f);
      return false;
    }
    isVideo = vid;
    gameBytes = bytes;
    gameName = name.empty() ? "JEU" : name;
    loaded = true;
    hasLast = true;
    lastBytes = bytes;
    lastName = gameName;
    g.writeFile(g.dataPath("last_gpx.bin"), bytes);
    g.writeText(g.dataPath("last_gpx.txt"), gameName);
    addRecent(g, recents, gameName, bytes, vid, openingFile);
    {
      std::string stem = openingFile.empty() ? slugify(gameName)
                                             : openingFile.substr(openingFile.find('/') + 1);
      size_t dot = stem.rfind('.');
      if (dot != std::string::npos) stem = stem.substr(0, dot);
      vm.savePath = vid ? "" : libPath(g, "saves/" + stem + ".sav");
    }
    showSettings = false;
    setStatus(vid ? "VIDEO CHARGE" : "JEU CHARGE");
    return true;
  };
  auto reloadCurrent = [&]() {
    if (isVideo) {
      std::string why;
      video.loadBytes(gameBytes, &why);
    } else {
      vm.loadBytes(gameBytes, nullptr);
    }
  };

  auto beginImport = [&]() {
    if (g.requestImport()) {
      importPending = true;
      setStatus("CHOISIR UN FICHIER", 6.f);
      return;
    }
    // Repli bureau / test : fichiers a la racine.
    const char* cands[] = {"import.xv", "import.pgx", "import.gpxg", "import.zip",
                           "game.xv", "game.pgx", "game.gpxg", "jeu.gpxg"};
    for (const char* n : cands) {
      std::vector<uint8_t> b = g.readFile(n);
      if (!b.empty() && loadGame(b, n)) return;
    }
    setStatus("AUCUN FICHIER A CHARGER", 4.f);
  };

  auto pollImport = [&]() {
    if (!importPending) return;
    std::string data;
    int r = g.pollImport(data);
    if (r == 0) return;
    importPending = false;
    if (r == 1) {
      std::vector<uint8_t> b(data.begin(), data.end());
      loadGame(b, "IMPORT " + shortHash(b));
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
    const bool overlay = showSettings;
    bool testSound = false, settingsChanged = false, closeSettings = false;

    if (!loaded) {
      // ------------------------------------------------------- ACCUEIL
      vgradient(g, 0, 0, W, H, rgb(19, 24, 46), rgb(8, 10, 18));
      g.canvas()->circleAA(90.f, 500.f, 290.f, rgb(62, 108, 232, 22));
      g.canvas()->circleAA(880.f, 60.f, 250.f, rgb(132, 92, 230, 18));
      g.text(54, 36, "GPX GAME", theme().texte, 5);
      roundRect(g, 56, 94, 76, 4, 2, theme().accent);
      g.text(56, 108, "JEUX ET VIDEOS GPX", theme().discret, 2);
      if (button(g, "CHARGER UN JEU", 56, 166, 310, 44) && !overlay) beginImport();
      if (button(g, "CONTINUER", 56, 218, 310, 44) && !overlay) {
        if (hasLast) {
          if (loadGame(lastBytes, lastName)) setStatus("DERNIER JEU RELANCE");
        } else setStatus("AUCUN DERNIER JEU", 2.f);
      }
      if (button(g, "JEU DEMO", 56, 270, 310, 44) && !overlay) {
        if (loadGame(gpxDemoGame(), "DEMO")) setStatus("DEMO CHARGE");
      }
      if (button(g, "PARAMETRES", 56, 322, 310, 44) && !overlay) showSettings = true;
      if (button(g, "VIDEO DEMO", 56, 374, 310, 44) && !overlay) {
        if (loadGame(gpxvDemoVideo(), "VIDEO DEMO")) setStatus("VIDEO CHARGE");
      }
      if (statusT > 0)
        g.text(56, 438, truncateText(status, 42), colors::yellow, 2);
      g.text(400, 130, "JEUX RECENTS", theme().discret, 2);
      for (size_t i = 0; i < recents.size() && i < 6; i++) {
        Recent r = recents[i];
        std::string lab = (r.video() ? "[V] " : "") + truncateText(r.name, 28);
        if (button(g, lab.c_str(), 400, 166 + static_cast<int>(i) * 52, 420, 44) && !overlay) {
          std::vector<uint8_t> b = g.readFile(libPath(g, r.file));
          if (b.empty()) {
            recents.erase(recents.begin() + static_cast<long>(i));
            saveRecent(g, recents);
            setStatus("FICHIER INTROUVABLE", 3.f);
          } else {
            openingFile = r.file;
            loadGame(b, r.name);
            openingFile.clear();
          }
          break;
        }
      }

      // Carte de droite : presentation lisse, sans grille ni pixel art.
      roundRect(g, 434, 148, 490, 358, 22, rgb(0, 0, 0, 70));
      roundRect(g, 430, 138, 490, 358, 22, rgb(54, 64, 98));
      roundRect(g, 431, 139, 488, 356, 21, rgb(26, 31, 49));
      g.text(456, 158, "SALON DE JEU", theme().texte, 2);
      roundRect(g, 814, 156, 78, 28, 14, rgb(48, 62, 104));
      g.textCentered(853, 163, "GPX", rgb(174, 200, 255), 2);

      // Ecran d'apercu arrondi avec bouton lecture vectoriel.
      roundRect(g, 456, 198, 438, 172, 14, rgb(10, 14, 26));
      roundRect(g, 460, 202, 430, 164, 11, rgb(18, 26, 50));
      g.canvas()->circleAA(675.f, 284.f, 82.f, rgb(82, 128, 240, 20));
      g.canvas()->circleAA(675.f, 284.f, 52.f, rgb(98, 152, 255, 42));
      g.canvas()->circleAA(675.f, 284.f, 34.f, rgb(98, 152, 255));
      g.canvas()->circleAA(675.f, 280.f, 26.f, rgb(255, 255, 255, 26));
      const float play[] = {668.f, 270.f, 668.f, 298.f, 690.f, 284.f};
      g.canvas()->polygonAA(play, 3, rgb(255, 255, 255));

      g.textCentered(675, 390, "APPUYEZ SUR CHARGER UN JEU", theme().discret, 2);
      const Color dots[3] = {theme().accent, rgb(250, 214, 72), rgb(92, 220, 232)};
      const char* acts[3] = {"A : TIRER", "B : DASH", "Z : CHOC"};
      float ax[3] = {468.f, 616.f, 764.f};
      for (int i = 0; i < 3; ++i) {
        g.canvas()->circleAA(ax[i] + 5.f, 429.f, 5.f, dots[i]);
        g.text(ax[i] + 18.f, 422, acts[i], theme().texte, 2);
      }
      g.textCentered(675, 456, "JOYSTICK POUR DEPLACER", theme().discret, 2);
      g.textCentered(675, 478, "SAUVEGARDE AUTOMATIQUE", rgb(112, 122, 150), 1);
    } else {
      // ------------------------------------------------------- EMULATION
      uint32_t mask = 0;
      float ax = g.axisX(), ay = g.axisY();
      if (ax < -0.35f) mask |= 1 | 256;
      if (ax > 0.35f) mask |= 2 | 512;
      if (ay < -0.35f) mask |= 4 | 64;
      if (ay > 0.35f) mask |= 8 | 128;
      if (g.action(0)) mask |= 4 | 1024;
      if (g.action(1)) mask |= 16 | 2048;
      if (g.action(2)) mask |= 32 | 4096;

      if (!showSettings) {
        if (isVideo) {
          video.update(dt);
        } else if (!vm.exited && vm.err.empty()) {
          for (int i = 0; i < settings.speed; ++i) {
            if (!vm.runFrame(mask)) break;
            if (vm.exited) break;
          }
        }
      }
      if (isVideo) video.draw(*g.canvas(), 0, 0, 3, settings.smooth, settings.scanlines);
      else vm.draw(*g.canvas(), 0, 0, 3, settings.smooth, settings.scanlines);

      // Petite barre de menu toujours accessible.
      if (button(g, "MENU", 8, 6, 76, 28) && !overlay) showSettings = true;
      if (!showSettings && button(g, "PAUSE", 90, 6, 80, 28)) showSettings = true;
      if (statusT > 0) g.text(180, 14, truncateText(status, 36), colors::yellow, 1);

      if (settings.showFps) {
        char fb[24];
        std::snprintf(fb, sizeof fb, "%d FPS", int(fpsSmooth + 0.5f));
        g.text(W - int(g.textWidth(fb, 1)) - 12, H - 18, fb, rgb(210, 216, 232), 1);
      }

      if (!showSettings && !isVideo && (vm.exited || !vm.err.empty())) {
        g.rect(0, 0, W, H, rgb(6, 8, 14, 170));
        roundRect(g, 292, 152, 376, 236, 18, rgb(5, 6, 9, 225));
        roundRect(g, 290, 148, 376, 236, 18, rgb(24, 28, 44, 252));
        if (!vm.err.empty()) {
          g.textCentered(478, 174, "ERREUR", colors::red, 3);
          g.textCentered(478, 214, truncateText(vm.err, 34), theme().texte, 2);
          char pc[40];
          std::snprintf(pc, sizeof pc, "PC %04X", int(vm.pc));
          g.textCentered(478, 242, pc, theme().discret, 2);
        } else {
          g.textCentered(478, 174, "JEU TERMINE", colors::yellow, 3);
          g.textCentered(478, 216, "MERCI D'AVOIR JOUE", theme().texte, 2);
        }
        if (button(g, "REJOUER", 314, 300, 150, 44)) {
          reloadCurrent();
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
            reloadCurrent();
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
            isVideo = false;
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

    if (loaded && !showSettings && settings.showPad && !isVideo && !vm.exited && vm.err.empty()) {
      g.touchPad(true);
      g.touchControls(false);
    } else {
      g.touchPad(false);
      g.touchControls(false);
    }
  });
}
