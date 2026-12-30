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
#include <map>
#include <string>
#include <vector>

#include "gpx/demo3d.hpp"
#include "gpx/library.hpp"
#include "gpx/runtime.hpp"
#include "gpx/save.hpp"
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

struct LibEntry {
  std::string file;
  gpx3::GameInfo info;
};

// Copie redimensionnee (bilineaire) d'une pochette dans une carte.
void blitFit(Canvas& dst, const Canvas& src, float x, float y, float w, float h) {
  if (src.w() <= 0 || src.h() <= 0 || w <= 0 || h <= 0) return;
  int x0 = std::max(0, int(std::floor(x))), y0 = std::max(0, int(std::floor(y)));
  int x1 = std::min(dst.w(), int(std::ceil(x + w))), y1 = std::min(dst.h(), int(std::ceil(y + h)));
  for (int py = y0; py < y1; ++py) {
    float v = ((py + 0.5f) - y) / h * src.h() - 0.5f;
    int y0s = std::clamp(int(std::floor(v)), 0, src.h() - 1);
    int y1s = std::min(src.h() - 1, y0s + 1);
    float fy = std::clamp(v - std::floor(v), 0.f, 1.f);
    for (int px = x0; px < x1; ++px) {
      float u = ((px + 0.5f) - x) / w * src.w() - 0.5f;
      int x0s = std::clamp(int(std::floor(u)), 0, src.w() - 1);
      int x1s = std::min(src.w() - 1, x0s + 1);
      float fx = std::clamp(u - std::floor(u), 0.f, 1.f);
      uint32_t c00 = src.get(x0s, y0s), c10 = src.get(x1s, y0s);
      uint32_t c01 = src.get(x0s, y1s), c11 = src.get(x1s, y1s);
      auto mix = [&](int sh) {
        float a = float((c00 >> sh) & 255), b = float((c10 >> sh) & 255);
        float c = float((c01 >> sh) & 255), d = float((c11 >> sh) & 255);
        float top = a + (b - a) * fx, bot = c + (d - c) * fx;
        return uint32_t(std::clamp(top + (bot - top) * fy, 0.f, 255.f));
      };
      dst.put(px, py, 0xFF000000u | (mix(16) << 16) | (mix(8) << 8) | mix(0));
    }
  }
}

std::string saveDate(int64_t stamp) {
  if (stamp <= 0) return "--/-- --:--";
  std::time_t t = std::time_t(stamp);
  std::tm tm{};
#ifdef _WIN32
  localtime_s(&tm, &t);
#else
  localtime_r(&t, &tm);
#endif
  char buf[32];
  std::strftime(buf, sizeof buf, "%d/%m %H:%M", &tm);
  return buf;
}

void drawWrapped(Pyxora& g, float x, float y, const std::string& text, int maxChars, int scale,
                 Color c, int maxLines) {
  size_t p = 0;
  int line = 0;
  while (p < text.size() && line < maxLines) {
    while (p < text.size() && (text[p] == ' ' || text[p] == '\n')) ++p;
    if (p >= text.size()) break;
    size_t e = std::min(text.size(), p + size_t(maxChars));
    if (e < text.size()) {
      size_t sp = text.rfind(' ', e);
      if (sp != std::string::npos && sp > p) e = sp;
    }
    g.text(x, y + float(line) * float(scale * 11 + 5), text.substr(p, e - p), c, scale);
    p = e;
    ++line;
  }
}

void drawThumb(Pyxora& g, float x, float y, float w, float h, const gpx3::SaveSlot& s) {
  Canvas& cv = *g.canvas();
  if (s.thumb.empty() || s.thumbW == 0 || s.thumbH == 0) {
    cv.roundRectAA(x, y, w, h, 6, rgb(24, 28, 44));
    g.textCentered(x + w * 0.5f, y + h * 0.5f - 7, "VIDE", theme().discret, 2);
    return;
  }
  int x0 = std::max(0, int(std::floor(x))), y0 = std::max(0, int(std::floor(y)));
  int x1 = std::min(cv.w(), int(std::ceil(x + w))), y1 = std::min(cv.h(), int(std::ceil(y + h)));
  for (int py = y0; py < y1; ++py) {
    int sy = std::clamp(int((py + 0.5f - y) / h * s.thumbH), 0, int(s.thumbH) - 1);
    for (int px = x0; px < x1; ++px) {
      int sx = std::clamp(int((px + 0.5f - x) / w * s.thumbW), 0, int(s.thumbW) - 1);
      cv.put(px, py, gpx3::thumbnailColor(s.thumb[size_t(sy) * s.thumbW + sx]));
    }
  }
}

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

bool readAll(const std::string& path, std::vector<uint8_t>& out);

void refreshLibrary(Pyxora& g, std::vector<LibEntry>& out) {
  out.clear();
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
      std::string full = libPath(g, std::string(sub) + "/" + n);
      std::vector<uint8_t> b;
      if (!readAll(full, b)) continue;
      LibEntry e;
      e.file = std::string(sub) + "/" + n;
      std::string why;
      if (!gpx3::inspectGame(b, e.file, e.info, &why)) continue;
      bool inVideos = std::string(sub) == "videos";
      if (inVideos != (e.info.kind == gpx3::GameKind::Video)) continue;
      out.push_back(std::move(e));
    }
    closedir(d);
  }
  std::sort(out.begin(), out.end(), [](const LibEntry& a, const LibEntry& b) {
    return a.info.title < b.info.title;
  });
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
  std::vector<LibEntry> library;
  refreshLibrary(g, library);
  std::map<std::string, Canvas> coverCache;
  std::string openingFile;
  gpx::Vm vm;
  gpx3::Vm vm3;
  gpx::VideoGpx video;
  bool isVideo = false, isGpx3 = false;
  std::vector<uint8_t> gameBytes, lastBytes = g.readFile(g.dataPath("last_gpx.bin"));
  std::string gameName = "JEU", lastName = g.readText(g.dataPath("last_gpx.txt"));
  if (lastName.empty()) lastName = "DERNIER JEU";
  bool hasLast = !lastBytes.empty();
  bool loaded = false, importPending = false, showSettings = false, showSaves = false;
  bool detailOpen = false;
  int detailIndex = -1, libCategory = 0;
  struct SaveView {
    bool valid = false;
    gpx3::SaveSlot slot;
  };
  SaveView saveViews[7];
  float autoSaveT = 0.f;
  gpx3d::Native3DDemo demo3d;
  bool inRace = false;
  float statusT = 0;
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
    showSaves = false;
    detailOpen = false;
    detailIndex = -1;
    autoSaveT = 0.f;
    refreshLibrary(g, library);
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
  gpx3::SaveIo saveIo;
  saveIo.read = [&](const std::string& p) { return g.readFile(p); };
  saveIo.write = [&](const std::string& p, const std::vector<uint8_t>& d) { return g.writeFile(p, d); };
  auto refreshSaves = [&]() {
    for (int i = 0; i < 7; ++i) saveViews[i] = SaveView();
    const std::string& base = currentSavePath();
    if (base.empty()) return;
    for (int i = 0; i < 7; ++i) {
      gpx3::SaveKind kind = i == 0 ? gpx3::SaveKind::Auto : gpx3::SaveKind::Manual;
      std::string why;
      saveViews[i].valid = gpx3::loadSave(
          saveIo, gpx3::saveFilePath(base, uint32_t(i), kind), saveViews[i].slot, &why);
    }
  };
  auto doSave = [&](int index) -> bool {
    const std::string& base = currentSavePath();
    if (base.empty() || isVideo) return false;
    std::vector<uint8_t> payload = currentState();
    if (payload.empty()) return false;
    gpx3::SaveKind kind = index == 0 ? gpx3::SaveKind::Auto : gpx3::SaveKind::Manual;
    gpx3::SaveSlot slot = gpx3::makeSaveSlot(
        gameName, payload, currentFrame().data(), gpx::GW, gpx::GH, uint32_t(index), kind,
        int64_t(std::time(nullptr)), 1);
    if (!settings.saveThumbs) {
      slot.thumb.clear();
      slot.thumbW = 0;
      slot.thumbH = 0;
    }
    std::string why;
    if (!gpx3::storeSave(saveIo, gpx3::saveFilePath(base, uint32_t(index), kind), slot, &why)) {
      setStatus("ECHEC: " + why, 4.f);
      return false;
    }
    refreshSaves();
    return true;
  };
  auto loadSaveSlot = [&](int index) -> bool {
    if (index < 0 || index > 6 || !saveViews[index].valid) return false;
    return restoreState(saveViews[index].slot.payload);
  };
  auto coverFor = [&](const LibEntry& e) -> const Canvas* {
    auto it = coverCache.find(e.file);
    if (it == coverCache.end()) {
      Canvas c(0, 0, 0);
      if (e.info.hasCover()) c = decodePng(e.info.coverPng);
      if ((c.w() <= 0 || c.h() <= 0) && e.info.hasLogo()) c = decodePng(e.info.logoPng);
      it = coverCache.emplace(e.file, std::move(c)).first;
    }
    return it->second.w() > 0 && it->second.h() > 0 ? &it->second : nullptr;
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
  bool settingsDirty = false;
  float settingsSaveT = 0.f;
  settings.apply(g);

  int rc = g.run([&](Pyxora& g) {
    const float dt = g.dt();
    if (settingsDirty) {
      settingsSaveT -= dt;
      if (settingsSaveT <= 0.f && !showSettings) {
        settings.save(g);
        settingsDirty = false;
      }
    }
    focusFrame(g);
    if (statusT > 0) statusT -= dt;
    pollImport();
    g.clear(rgb(10, 12, 20));

    imguiBegin(g);
    const bool overlay = showSettings || showSaves || detailOpen;
    bool testSound = false, settingsChanged = false, closeSettings = false;

    if (inRace) {
      demo3d.frame(g, dt, settings);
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
      if (button(g, "3D NATIF", 56, 426, 310, 44) && !overlay) { inRace = true; }
      if (button(g, "VIDEO DEMO", 56, 374, 310, 44) && !overlay) {
        if (loadGame(gpxvDemoVideo(), "VIDEO DEMO")) setStatus("VIDEO CHARGE");
      }
      if (statusT > 0)
        g.text(56, 484, truncateText(status, 42), colors::yellow, 2);

      // Bibliotheque : cartes avec pochette, categories et metadonnees GPX3.
      std::vector<std::string> cats{"TOUS"};
      for (const LibEntry& e : library) {
        if (std::find(cats.begin(), cats.end(), e.info.category) == cats.end())
          cats.push_back(e.info.category);
      }
      if (libCategory < 0 || libCategory >= int(cats.size())) libCategory = 0;
      g.text(400, 106, "BIBLIOTHEQUE " + std::to_string(library.size()), theme().discret, 2);
      if (button(g, truncateText(cats[size_t(libCategory)], 12), 736, 98, 168, 30) && !overlay) {
        libCategory = (libCategory + 1) % int(cats.size());
      }
      int shown = 0;
      for (size_t ei = 0; ei < library.size() && shown < 6; ++ei) {
        const LibEntry& e = library[ei];
        if (libCategory > 0 && e.info.category != cats[size_t(libCategory)]) continue;
        float y = 140.f + shown * 62.f;
        Rect card{400.f, y, 504.f, 56.f};
        bool sur = card.contains(g.mouseX(), g.mouseY()) && !overlay;
        roundRect(g, 400, y + 2, 504, 56, 12, rgb(0, 0, 0, 60));
        roundRect(g, 400, y, 504, 56, 12, sur ? rgb(74, 88, 128) : rgb(44, 52, 78));
        roundRect(g, 401, y + 1, 502, 54, 11, sur ? rgb(34, 42, 68) : rgb(22, 27, 42));
        const Canvas* cover = coverFor(e);
        if (cover) {
          blitFit(*g.canvas(), *cover, 406, y + 4, 96, 48);
        } else {
          uint32_t h = 2166136261u;
          for (char c : e.info.title) h = (h ^ uint8_t(c)) * 16777619u;
          roundRect(g, 406, y + 4, 96, 48, 8,
                    rgb(40 + int(h & 63), 52 + int((h >> 6) & 63), 92 + int((h >> 12) & 63)));
          std::string ini = e.info.title.empty() ? "?" : e.info.title.substr(0, 1);
          g.textCentered(454, y + 16, ini, colors::white, 3);
        }
        g.text(510, y + 8, truncateText(e.info.title, 26), theme().texte, 2);
        std::string meta = (e.info.kind == gpx3::GameKind::Video ? "[VIDEO] " : "") +
                           e.info.category;
        if (!e.info.version.empty()) meta += "  v" + e.info.version;
        if (!e.info.author.empty()) meta += "  " + e.info.author;
        g.text(510, y + 32, truncateText(meta, 52), theme().discret, 1);
        if (sur && g.click()) {
          detailIndex = int(ei);
          detailOpen = true;
        }
        ++shown;
      }
      if (library.empty()) {
        g.text(400, 150, "AUCUN JEU INSTALLE", theme().discret, 2);
        g.text(400, 178, "CHARGER UN JEU OU IMPORTER UN .GPX3", theme().discret, 1);
      } else if (shown == 0) {
        g.text(400, 150, "AUCUN JEU DANS CETTE CATEGORIE", theme().discret, 2);
      }

    } else {
      // ------------------------------------------------------- EMULATION
      uint32_t mask = 0;
      float sens = std::clamp(settings.sensitivity / 100.f, 0.5f, 2.f);
      float ax = std::clamp(g.axisX() * sens, -1.f, 1.f);
      float ay = std::clamp(g.axisY() * sens * (settings.invertY ? -1.f : 1.f), -1.f, 1.f);
      if (ax < -0.35f) mask |= 1 | 256;
      if (ax > 0.35f) mask |= 2 | 512;
      if (ay < -0.35f) mask |= 4 | 64;
      if (ay > 0.35f) mask |= 8 | 128;
      if (g.action(0)) mask |= 4 | 1024;
      if (g.action(1)) mask |= 16 | 2048;
      if (g.action(2)) mask |= 32 | 4096;

      if (isVideo) {
        if (!overlay) video.update(dt);
      } else if (!overlay) {
        if (isGpx3) {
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
        if (settings.autoSave && !currentExited() && currentError().empty()) {
          autoSaveT += dt;
          if (autoSaveT >= 20.f) {
            autoSaveT = 0.f;
            doSave(0);
          }
        }
      }
      if (isVideo) video.draw(*g.canvas(), 0, 0, 3, settings.smooth, settings.scanlines);
      else if (isGpx3)
        gpx::drawFrameBuffer(vm3.fb.data(), *g.canvas(), 0, 0, 3, settings.smooth, settings.scanlines);
      else vm.draw(*g.canvas(), 0, 0, 3, settings.smooth, settings.scanlines);

      // Petite barre de menu toujours accessible.
      if (button(g, "MENU", 8, 6, 76, 28) && !overlay) showSettings = true;
      if (!overlay && button(g, "PAUSE", 90, 6, 80, 28)) showSettings = true;
      if (!overlay && !isVideo) {
        if (button(g, "SAUVER", 176, 6, 84, 28))
          setStatus(doSave(1) ? "SLOT 1 SAUVE" : "ECHEC SAUVEGARDE");
        if (button(g, "SAVES", 266, 6, 80, 28)) {
          refreshSaves();
          showSaves = true;
        }
        if (button(g, "PHOTO", 352, 6, 80, 28)) {
          std::string sp = libPath(g, "screens/gpx_" + std::to_string(long(time(nullptr))) + ".bmp");
          setStatus(saveBmp(g, sp, currentFrame(), gpx::GW, gpx::GH, settings.photoScale)
                        ? "PHOTO ENREGISTREE"
                        : "ECHEC PHOTO");
        }
      }
      if (statusT > 0) g.text(440, 14, truncateText(status, 30), colors::yellow, 1);

      if (settings.showFps) {
        char fb[40];
        std::snprintf(fb, sizeof fb, "%d FPS  %.1f MS", int(g.fps() + 0.5f),
                      double(g.frameMs()));
        g.text(W - int(g.textWidth(fb, 1)) - 12, H - 18, fb, rgb(210, 216, 232), 1);
      }
      if (settings.debugInfo) {
        char db[96];
        std::snprintf(db, sizeof db, "RENDU %.2f MS  PRESENT %.2f MS  %s",
                      double(g.presentMs()), double(g.frameMs()),
                      isGpx3 ? "GPX3" : (isVideo ? "GPXV" : "GPXG"));
        g.text(12, H - 36, db, rgb(160, 196, 255), 1);
      }

      if (!overlay && !isVideo && (currentExited() || !currentError().empty())) {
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
          if (currentError().empty()) doSave(0);
          loaded = false;
          setStatus("");
        }
      }
    }

    // ------------------------------------------------------- Fiche jeu
    if (detailOpen && detailIndex >= 0 && detailIndex < int(library.size())) {
      const LibEntry& e = library[size_t(detailIndex)];
      g.rect(0, 0, W, H, rgb(4, 6, 12, 195));
      roundRect(g, 92, 58, 780, 426, 20, rgb(0, 0, 0, 120));
      roundRect(g, 88, 52, 780, 426, 20, rgb(64, 76, 116));
      roundRect(g, 90, 54, 776, 422, 18, rgb(20, 24, 40));
      const Canvas* cover = coverFor(e);
      if (cover) {
        blitFit(*g.canvas(), *cover, 118, 92, 320, 180);
      } else {
        roundRect(g, 118, 92, 320, 180, 14, rgb(38, 48, 82));
        g.textCentered(278, 166, truncateText(e.info.title, 18), theme().texte, 3);
      }
      roundRect(g, 118, 286, 150, 28, 14, rgb(58, 72, 116));
      g.text(132, 294, truncateText(e.info.category, 18), rgb(214, 226, 255), 1);
      g.text(118, 332, e.info.kind == gpx3::GameKind::Video ? "VIDEO GPX" : "JEU GPX", theme().discret, 1);
      g.text(118, 352, "FORMAT " + std::string(e.info.kind == gpx3::GameKind::Gpx3 ? "GPX3" :
                                               e.info.kind == gpx3::GameKind::Video ? "GPXV" : "GPXG"),
             theme().discret, 1);
      g.text(466, 94, truncateText(e.info.title, 22), colors::white, 3);
      g.text(468, 136, e.info.author.empty() ? "AUTEUR INCONNU" : truncateText(e.info.author, 34),
             rgb(170, 200, 255), 2);
      std::string vline = "VERSION " + (e.info.version.empty() ? std::string("1.0") : e.info.version);
      g.text(468, 162, vline, theme().discret, 2);
      g.text(468, 194, "DESCRIPTION", theme().discret, 1);
      std::string desc = e.info.description.empty() ? "Aucune description fournie." : e.info.description;
      drawWrapped(g, 468, 212, desc, 38, 2, theme().texte, 5);
      if (button(g, "JOUER", 468, 414, 164, 42)) {
        std::vector<uint8_t> b = g.readFile(libPath(g, e.file));
        if (b.empty()) {
          setStatus("FICHIER INTROUVABLE", 3.f);
        } else {
          openingFile = e.file;
          loadGame(b, e.info.title);
          openingFile.clear();
        }
        detailOpen = false;
        detailIndex = -1;
      }
      if (button(g, "FERMER", 648, 414, 150, 42)) {
        detailOpen = false;
        detailIndex = -1;
      }
    }

    // ------------------------------------------------------- Gestionnaire de sauvegardes
    if (showSaves && loaded && !isVideo) {
      g.rect(0, 0, W, H, rgb(4, 6, 12, 200));
      roundRect(g, 60, 25, 840, 490, 18, rgb(0, 0, 0, 120));
      roundRect(g, 58, 22, 840, 490, 18, rgb(64, 76, 116));
      roundRect(g, 60, 24, 836, 486, 17, rgb(18, 22, 36));
      g.text(84, 40, "SAUVEGARDES", colors::white, 3);
      g.text(360, 50, truncateText(gameName, 30), rgb(170, 200, 255), 2);
      if (button(g, "FERMER", 790, 40, 92, 30)) showSaves = false;
      for (int i = 0; i < 7; ++i) {
        int col = i % 4, row = i / 4;
        float tx = 78.f + col * 200.f;
        float ty = 96.f + row * 196.f;
        bool sur = Rect{tx, ty, 184, 178}.contains(g.mouseX(), g.mouseY());
        roundRect(g, tx - 2, ty - 2, 188, 182, 14, sur ? rgb(104, 140, 228) : rgb(48, 58, 88));
        roundRect(g, tx, ty, 184, 178, 12, rgb(26, 32, 52));
        const SaveView& sv = saveViews[i];
        drawThumb(g, tx + 12, ty + 8, 160, 90, sv.valid ? sv.slot : gpx3::SaveSlot());
        std::string label = i == 0 ? "AUTO" : "SLOT " + std::to_string(i);
        g.text(tx + 12, ty + 104, label, rgb(170, 200, 255), 2);
        if (sv.valid) {
          g.text(tx + 12, ty + 124,
                 truncateText(sv.slot.name + "  " + saveDate(sv.slot.timestamp), 32), theme().discret, 1);
        } else {
          g.text(tx + 12, ty + 124, "EMPLACEMENT LIBRE", theme().discret, 1);
        }
        if (button(g, "JOUER", tx + 10, ty + 142, 76, 28) && sv.valid) {
          if (loadSaveSlot(i)) {
            showSaves = false;
            setStatus("SAUVEGARDE CHARGE");
          } else {
            setStatus("SAUVEGARDE INCOMPATIBLE", 3.f);
          }
        }
        if (button(g, "SAUVER", tx + 94, ty + 142, 82, 28)) {
          setStatus(doSave(i) ? (i == 0 ? "AUTO SAUVE" : "SLOT SAUVE") : "ECHEC SAUVEGARDE");
        }
      }
    }

    // ------------------------------------------------------- ImGui : parametres
    if (showSettings) {
      ImVec2 ds = ImGui::GetIO().DisplaySize;
      ImVec2 ws(780, loaded ? 500.f : 420.f);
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
          if (ImGui::Button("SAUVES", ImVec2(120, 34))) {
            closeSettings = true;
            refreshSaves();
            showSaves = true;
          }
          ImGui::SameLine();
          if (ImGui::Button("ACCUEIL", ImVec2(130, 34))) {
            closeSettings = true;
            if (!isVideo && currentError().empty()) doSave(0);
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
        settingsDirty = false;
      } else if (settingsChanged) {
        settings.apply(g);
        settingsChanged = false;
        settingsDirty = true;
        settingsSaveT = 0.6f;
      }
    }

    imguiRender(g);

    if (inRace) {
      g.touchPad(true);
      g.touchControls(false);
    } else if (loaded && !overlay && settings.showPad && !isVideo && !currentExited() &&
               currentError().empty()) {
      g.touchPad(true);
      g.touchControls(false);
    } else {
      g.touchPad(false);
      g.touchControls(false);
    }
  });
  if (settingsDirty) settings.save(g);
  return rc;
}
