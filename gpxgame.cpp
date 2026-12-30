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
#include <ctime>
#include <string>
#include <vector>

#include "gpx/runtime.hpp"
#include "gpx_demo.hpp"
#include "gpxv_demo.hpp"
#include "pyxora_gpx.hpp"
#include "pyxora_settings_ui.hpp"
#include "pyxora_ui.hpp"
#include "race3d.hpp"

using namespace pyx;

namespace {

constexpr int W = 960, H = 540;

std::string truncateText(const std::string& s, size_t n) {
  return s.size() <= n ? s : s.substr(0, n);
}

bool saveBmp(Pyxora& g, const std::string& path, const std::vector<uint32_t>& fb, int w, int h, int s) {
  int w2 = w * s, h2 = h * s, row = (w2 * 3 + 3) & ~3;
  uint32_t size = 54 + row * h2;
  std::vector<uint8_t> o(size, 0);
  auto p32 = [&](int at, uint32_t v) { for (int i = 0; i < 4; i++) o[at + i] = uint8_t(v >> (8 * i)); };
  o[0] = 'B'; o[1] = 'M'; p32(2, size); p32(10, 54); p32(14, 40);
  p32(18, w2); p32(22, h2); o[26] = 1; o[28] = 24; p32(34, row * h2);
  for (int y = 0; y < h2; y++)
    for (int x = 0; x < w2; x++) {
      uint32_t c = fb[size_t(y / s) * w + x / s];
      uint8_t* p = &o[54 + size_t(h2 - 1 - y) * row + x * 3];
      p[0] = c & 255; p[1] = (c >> 8) & 255; p[2] = (c >> 16) & 255;
    }
  return g.writeFile(path, o);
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
  const char* dirs[] = {"", "games", "videos", "saves", "screens", "config"};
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
    bool g3 = bytes.size() >= 4 && std::memcmp(bytes.data(), "GPX3", 4) == 0;
    std::string ext = video ? ".gpxv" : (g3 ? ".gpx3" : ".gpxg");
    file = std::string(video ? "videos/" : "games/") + slugify(name) + ext;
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
      if (ext != "gpxg" && ext != "pgx" && ext != "xv" && ext != "gpx3" && ext != "gpxv") continue;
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
  if (ext == "gpx3" && is("GPX3")) return 3;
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
    if (ext != "gpxg" && ext != "pgx" && ext != "xv" && ext != "gpx3" && ext != "gpxv") continue;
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
  gpx3::Vm vm3;
  gpx::VideoGpx video;
  bool isVideo = false, isGpx3 = false;
  std::vector<uint8_t> gameBytes, lastBytes = g.readFile(g.dataPath("last_gpx.bin"));
  std::string gameName = "JEU", lastName = g.readText(g.dataPath("last_gpx.txt"));
  if (lastName.empty()) lastName = "DERNIER JEU";
  bool hasLast = !lastBytes.empty();
  bool loaded = false, importPending = false, showSettings = false;
  r3d::Race3D race;
  bool inRace = false;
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
    bool g3 = bytes.size() >= 4 && std::memcmp(bytes.data(), "GPX3", 4) == 0;
    if (vid) {
      if (!video.loadBytes(bytes, &why)) {
        setStatus("ERREUR: " + why, 4.f);
        return false;
      }
    } else if (g3) {
      if (!vm3.loadBytes(bytes, &why)) {
        setStatus("ERREUR: " + why, 4.f);
        return false;
      }
    } else if (!vm.loadBytes(bytes, &why)) {
      setStatus("ERREUR: " + why, 4.f);
      return false;
    }
    isVideo = vid;
    isGpx3 = g3;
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
      std::string base = vid ? "" : libPath(g, "saves/" + stem + ".sav");
      vm.savePath = g3 ? "" : base;
      vm3.savePath = g3 ? base : "";
    }
    showSettings = false;
    setStatus(vid ? "VIDEO CHARGE" : (g3 ? "JEU GPX3 CHARGE" : "JEU CHARGE"));
    return true;
  };
  auto reloadCurrent = [&]() {
    if (isVideo) {
      std::string why;
      video.loadBytes(gameBytes, &why);
    } else if (isGpx3) {
      std::string why;
      vm3.loadBytes(gameBytes, &why);
    } else {
      vm.loadBytes(gameBytes, nullptr);
    }
  };
  auto currentSavePath = [&]() -> const std::string& {
    return isGpx3 ? vm3.savePath : vm.savePath;
  };
  auto currentExited = [&]() -> bool {
    return isGpx3 ? vm3.exited : vm.exited;
  };
  auto currentError = [&]() -> const std::string& {
    return isGpx3 ? vm3.error : vm.err;
  };
  auto currentState = [&]() -> std::vector<uint8_t> {
    if (isVideo) return {};
    return isGpx3 ? vm3.saveState() : vm.saveState();
  };
  auto restoreState = [&](const std::vector<uint8_t>& state) -> bool {
    if (isVideo) return false;
    return isGpx3 ? vm3.loadState(state) : vm.loadState(state);
  };
  auto currentFrame = [&]() -> const std::vector<uint32_t>& {
    return isGpx3 ? vm3.fb : vm.fb;
  };
  auto playSounds = [&](const auto& list) {
    for (const auto& sq : list)
      g.play(makeTone(float(std::clamp(sq.hz, 40, 4000)),
                      std::clamp(sq.ms, 10, 2000) / 1000.f, 0.4f),
             settings.effectiveGain(std::clamp(sq.vol, 0, 100) / 100.f));
  };

  auto beginImport = [&]() {
    if (g.requestImport()) {
      importPending = true;
      setStatus("CHOISIR UN FICHIER", 6.f);
      return;
    }
    // Repli bureau / test : fichiers a la racine.
    const char* cands[] = {"import.xv", "import.pgx", "import.gpxg", "import.gpx3",
                           "import.zip", "game.xv", "game.pgx", "game.gpxg",
                           "game.gpx3", "jeu.gpxg", "jeu.gpx3"};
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

    if (inRace) {
      race.frame(g, dt);
      if (button(g, "MENU", 8, 6, 76, 28)) inRace = false;
    } else if (!loaded) {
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
      if (button(g, "COURSE 3D", 56, 426, 310, 44) && !overlay) { race.reset(); inRace = true; }
      if (button(g, "VIDEO DEMO", 56, 374, 310, 44) && !overlay) {
        if (loadGame(gpxvDemoVideo(), "VIDEO DEMO")) setStatus("VIDEO CHARGE");
      }
      if (statusT > 0)
        g.text(56, 484, truncateText(status, 42), colors::yellow, 2);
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
        } else if (isGpx3) {
          if (!vm3.exited && vm3.error.empty()) {
            for (int i = 0; i < settings.speed; ++i) {
              if (!vm3.runFrame(mask)) break;
              playSounds(vm3.sounds);
              vm3.sounds.clear();
              if (vm3.exited) break;
            }
          }
        } else if (!vm.exited && vm.err.empty()) {
          for (int i = 0; i < settings.speed; ++i) {
            if (!vm.runFrame(mask)) break;
            playSounds(vm.sounds);
            vm.sounds.clear();
            if (vm.exited) break;
          }
        }
      }
      if (isVideo) video.draw(*g.canvas(), 0, 0, 3, settings.smooth, settings.scanlines);
      else if (isGpx3)
        gpx::drawFrameBuffer(vm3.fb.data(), *g.canvas(), 0, 0, 3, settings.smooth, settings.scanlines);
      else vm.draw(*g.canvas(), 0, 0, 3, settings.smooth, settings.scanlines);

      // Petite barre de menu toujours accessible.
      if (button(g, "MENU", 8, 6, 76, 28) && !overlay) showSettings = true;
      if (!showSettings && button(g, "PAUSE", 90, 6, 80, 28)) showSettings = true;
      if (!showSettings && !isVideo && !overlay) {
        if (button(g, "SAUVER", 176, 6, 84, 28)) {
          const std::string& sp = currentSavePath();
          std::vector<uint8_t> state = currentState();
          setStatus(!sp.empty() && !state.empty() && g.writeFile(sp + ".state", state)
                        ? "ETAT SAUVE"
                        : "ECHEC SAUVEGARDE");
        }
        if (button(g, "CHARGER", 266, 6, 92, 28)) {
          const std::string& sp = currentSavePath();
          setStatus(!sp.empty() && restoreState(g.readFile(sp + ".state")) ? "ETAT CHARGE"
                                                                           : "AUCUN ETAT");
        }
        if (button(g, "PHOTO", 364, 6, 80, 28)) {
          std::string sp = libPath(g, "screens/gpx_" + std::to_string(long(time(nullptr))) + ".bmp");
          setStatus(saveBmp(g, sp, currentFrame(), gpx::GW, gpx::GH, 3) ? "PHOTO ENREGISTREE"
                                                                        : "ECHEC PHOTO");
        }
      }
      if (statusT > 0) g.text(452, 14, truncateText(status, 28), colors::yellow, 1);

      if (settings.showFps) {
        char fb[24];
        std::snprintf(fb, sizeof fb, "%d FPS", int(fpsSmooth + 0.5f));
        g.text(W - int(g.textWidth(fb, 1)) - 12, H - 18, fb, rgb(210, 216, 232), 1);
      }

      if (!showSettings && !isVideo && (currentExited() || !currentError().empty())) {
        const std::string& err = currentError();
        g.rect(0, 0, W, H, rgb(6, 8, 14, 170));
        roundRect(g, 292, 152, 376, 236, 18, rgb(5, 6, 9, 225));
        roundRect(g, 290, 148, 376, 236, 18, rgb(24, 28, 44, 252));
        if (!err.empty()) {
          g.textCentered(478, 174, "ERREUR", colors::red, 3);
          g.textCentered(478, 214, truncateText(err, 54), theme().texte, 1);
          if (isGpx3) {
            g.textCentered(478, 242, "PROGRAMME GPX3", theme().discret, 2);
          } else {
            char pc[40];
            std::snprintf(pc, sizeof pc, "PC %04X", int(vm.pc));
            g.textCentered(478, 242, pc, theme().discret, 2);
          }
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

    if (inRace) {
      g.touchPad(true);
      g.touchControls(false);
    } else if (loaded && !showSettings && settings.showPad && !isVideo && !currentExited() &&
               currentError().empty()) {
      g.touchPad(true);
      g.touchControls(false);
    } else {
      g.touchPad(false);
      g.touchControls(false);
    }
  });
}
