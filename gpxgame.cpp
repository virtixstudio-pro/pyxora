// Copyright (c) 2026 VIRTIX STUDIO. Tous droits réservés.
// GPX Game : emulateur GPX (jeux .gpxg / .pgx / .xv / .zip / brut GPXG)
// avec pad virtuel A/B/Z + joystick et menus de parametres natifs.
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

#include "gpx/library.hpp"
#include "gpx/runtime.hpp"
#include "gpx/save.hpp"
#include "gpxv_demo.hpp"
#include "pyxora_gpx.hpp"
#include "pyxora_settings.hpp"
#include "pyxora_ui.hpp"

using namespace pyx;

namespace {

constexpr int W = 960, H = 540;

std::string truncateText(const std::string& s, size_t n);

// Palette sobre : surfaces neutres, un seul accent ambre.
namespace ui {
const Color bg = rgb(10, 12, 15);
const Color surface = rgb(18, 21, 25);
const Color surface2 = rgb(25, 29, 34);
const Color surface3 = rgb(32, 37, 43);
const Color line = rgb(46, 52, 59);
const Color text = rgb(232, 236, 240);
const Color dim = rgb(138, 148, 158);
const Color accent = rgb(226, 170, 86);
const Color accentDim = rgb(88, 68, 40);
const Color accentInk = rgb(22, 18, 12);
const Color ok = rgb(118, 190, 142);
const Color danger = rgb(220, 96, 86);
}  // namespace ui

void uiPanel(Pyxora& g, float x, float y, float w, float h, int alpha = 255) {
  Canvas& cv = *g.canvas();
  cv.roundRectAA(x, y, w, h, 4, rgb(ui::surface.r, ui::surface.g, ui::surface.b, alpha));
  cv.roundRectStrokeAA(x, y, w, h, 4, 1.f, rgb(ui::line.r, ui::line.g, ui::line.b, alpha));
}

bool flatButton(Pyxora& g, const std::string& label, float x, float y, float w, float h,
                bool primary = false, bool active = false, int sc = 2) {
  bool vol = enFocus(g);
  Rect r{x, y, w, h};
  bool sur = r.contains(g.mouseX(), g.mouseY());
  bool down = (sur && g.mouseDown()) || (vol && g.key(Key::VolUp));
  Canvas& cv = *g.canvas();
  Color fill;
  if (primary)
    fill = down ? rgb(196, 144, 66) : (sur ? rgb(242, 190, 110) : ui::accent);
  else
    fill = down ? rgb(58, 48, 34) : (sur ? ui::surface3 : ui::surface2);
  cv.roundRectAA(x, y, w, h, 4, fill);
  Color edge = primary ? (down ? rgb(196, 144, 66) : rgb(250, 206, 136))
                       : ((sur || vol || active) ? ui::accent : ui::line);
  cv.roundRectStrokeAA(x, y, w, h, 4, 1.f, edge);
  Color ink = primary ? ui::accentInk : (active ? ui::accent : ui::text);
  float tw = g.textWidth(label, sc);
  g.text(x + (w - tw) * 0.5f, y + (h - 7.f * sc) * 0.5f, label, ink, sc);
  return (sur && g.click()) || (vol && focus().valide);
}

void uiSection(Pyxora& g, float x, float y, float w, const std::string& label) {
  Canvas& cv = *g.canvas();
  g.text(x + 4, y, label, ui::dim, 2);
  cv.rect(x + 4, y + 18, w - 8, 1, ui::line);
}

bool uiToggle(Pyxora& g, float x, float y, float w, const std::string& label, bool& v) {
  Rect r{x, y, w, 34};
  bool sur = r.contains(g.mouseX(), g.mouseY());
  bool vol = enFocus(g);
  if (sur) g.canvas()->roundRectAA(x, y, w, 34, 3, ui::surface2);
  g.text(x + 10, y + 10, label, ui::text, 2);
  float sw = 44.f, sh = 22.f, sx = x + w - sw - 10.f, sy = y + 6.f;
  g.canvas()->roundRectAA(sx, sy, sw, sh, 11, v ? ui::accent : rgb(50, 56, 64));
  float kx = v ? sx + sw - sh + 2.f : sx + 2.f;
  g.canvas()->roundRectAA(kx, sy + 2.f, sh - 4.f, sh - 4.f, 9, v ? ui::accentInk : ui::text);
  if (vol) g.canvas()->roundRectStrokeAA(x, y, w, 34, 3, 1.f, ui::accent);
  bool hit = (sur && g.click()) || (vol && focus().valide);
  if (hit) v = !v;
  return hit;
}

bool uiCycle(Pyxora& g, float x, float y, float w, const std::string& label, int& value,
             const std::vector<std::string>& opts) {
  Rect r{x, y, w, 34};
  bool sur = r.contains(g.mouseX(), g.mouseY());
  bool vol = enFocus(g);
  if (sur) g.canvas()->roundRectAA(x, y, w, 34, 3, ui::surface2);
  g.text(x + 10, y + 10, label, ui::text, 2);
  int n = int(opts.size());
  if (n <= 0) return false;
  value = std::clamp(value, 0, n - 1);
  float vx = x + w - 226.f, vw = 216.f;
  g.canvas()->roundRectAA(vx, y + 4, vw, 26, 3, ui::surface3);
  g.canvas()->roundRectStrokeAA(vx, y + 4, vw, 26, 3, 1.f, (sur || vol) ? ui::accent : ui::line);
  g.text(vx + 8, y + 12, "<", (sur || vol) ? ui::accent : ui::dim, 2);
  g.text(vx + vw - 18, y + 12, ">", (sur || vol) ? ui::accent : ui::dim, 2);
  std::string cur = opts[size_t(value)];
  float tw = g.textWidth(cur, 2);
  g.text(vx + (vw - tw) * 0.5f, y + 12, truncateText(cur, 20), ui::text, 2);
  if (vol) g.canvas()->roundRectStrokeAA(x, y, w, 34, 3, 1.f, ui::accent);
  int before = value;
  if (sur && g.click()) {
    if (g.mouseX() < vx + 34.f) value = (value + n - 1) % n;
    else if (g.mouseX() > vx + vw - 34.f) value = (value + 1) % n;
    else value = (value + 1) % n;
  }
  if (vol && focus().valide) value = (value + 1) % n;
  return value != before;
}

bool uiSlider(Pyxora& g, float x, float y, float w, const std::string& label, float& v,
              float lo, float hi, const std::string& valText, int id, int& activeId) {
  Rect r{x, y, w, 36};
  bool sur = r.contains(g.mouseX(), g.mouseY());
  bool vol = enFocus(g);
  if (sur) g.canvas()->roundRectAA(x, y, w, 36, 3, ui::surface2);
  g.text(x + 10, y + 11, label, ui::text, 2);
  float bx = x + w - 292.f, bw = 196.f, by = y + 15.f, bh = 6.f;
  g.canvas()->roundRectAA(bx, by, bw, bh, 3, rgb(48, 54, 62));
  float t = std::clamp((v - lo) / std::max(1e-5f, hi - lo), 0.f, 1.f);
  if (t > 0.005f) g.canvas()->roundRectAA(bx, by, bw * t, bh, 3, ui::accent);
  g.canvas()->circleAA(bx + bw * t, by + bh * 0.5f, 7.f, ui::accent);
  g.canvas()->circleAA(bx + bw * t, by + bh * 0.5f, 3.f, ui::accentInk);
  g.text(x + w - 84.f, y + 11, valText, ui::text, 2);
  if (vol) g.canvas()->roundRectStrokeAA(x, y, w, 36, 3, 1.f, ui::accent);
  bool changed = false;
  bool overBar = g.mouseX() >= bx - 8.f && g.mouseX() <= bx + bw + 8.f &&
                 g.mouseY() >= y && g.mouseY() <= y + 36.f;
  if (g.mouseDown() && (activeId == id || (activeId < 0 && overBar))) {
    activeId = id;
    float nt = std::clamp((g.mouseX() - bx) / bw, 0.f, 1.f);
    float nv = lo + nt * (hi - lo);
    if (std::fabs(nv - v) > 1e-4f) { v = nv; changed = true; }
  }
  if (!g.mouseDown() && activeId == id) activeId = -1;
  return changed;
}

// Fond anime de l'accueil : grille en perspective, cristal filaire, poussiere.
void drawHomeBackground(Pyxora& g, float t) {
  Canvas& cv = *g.canvas();
  const int w = g.width(), h = g.height();
  g.clear(ui::bg);
  const float horizon = 332.f;
  cv.rect(0, int(horizon) - 1, w, 2, rgb(32, 38, 44));
  for (int i = -10; i <= 10; ++i) {
    float xb = 480.f + float(i) * 118.f;
    g.line(480.f, horizon, xb, float(h), rgb(26, 31, 37));
  }
  float phase = std::fmod(t * 0.32f, 1.f);
  for (int k = 0; k < 14; ++k) {
    float z = (float(k) + phase) / 14.f;
    float y = horizon + (float(h) - horizon) * z * z;
    int c = 24 + int(24.f * z);
    g.line(0.f, y, float(w), y, rgb(c, c + 5, c + 10));
  }
  for (int i = 0; i < 52; ++i) {
    float seed = float(i) * 12.9898f;
    float sx = std::fmod(seed * 73.13f + t * (5.f + float(i % 5) * 2.2f), float(w));
    float sy = std::fmod(seed * 29.7f - t * (3.f + float(i % 3) * 2.6f) + float(h) * 4.f,
                         float(h));
    int a = 36 + (i % 4) * 18;
    cv.rect(int(sx), int(sy), 2, 2, rgb(132, 140, 148, a));
  }
  // Octaedre filaire en rotation lente.
  float vx[6] = {1, -1, 0, 0, 0, 0}, vy[6] = {0, 0, 1, -1, 0, 0}, vz[6] = {0, 0, 0, 0, 1, -1};
  float ax = t * 0.31f, ay = t * 0.47f;
  float px[6], py[6];
  for (int i = 0; i < 6; ++i) {
    float y1 = vy[i] * std::cos(ax) - vz[i] * std::sin(ax);
    float z1 = vy[i] * std::sin(ax) + vz[i] * std::cos(ax);
    float x2 = vx[i] * std::cos(ay) + z1 * std::sin(ay);
    float z2 = -vx[i] * std::sin(ay) + z1 * std::cos(ay);
    float f = 4.6f / (4.6f + z2);
    px[i] = 744.f + x2 * 128.f * f;
    py[i] = 286.f + y1 * 128.f * f;
  }
  for (int i = 0; i < 6; ++i)
    for (int j = i + 1; j < 6; ++j) {
      if ((i ^ 1) == j) continue;  // sommets opposes
      g.line(px[i], py[i], px[j], py[j], rgb(82, 92, 102, 120));
    }
  for (int i = 0; i < 6; ++i) cv.circleAA(px[i], py[i], 2.6f, rgb(226, 170, 86, 110));
  // Anneau orbital.
  for (int k = 0; k < 40; ++k) {
    float a0 = float(k) * 0.15708f + t * 0.4f;
    float a1 = a0 + 0.06f;
    g.line(744.f + std::cos(a0) * 168.f, 286.f + std::sin(a0) * 44.f,
           744.f + std::cos(a1) * 168.f, 286.f + std::sin(a1) * 44.f, rgb(70, 78, 88, 90));
  }
}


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
    cv.roundRectAA(x, y, w, h, 4, ui::surface3);
    g.textCentered(x + w * 0.5f, y + h * 0.5f - 7, "VIDE", ui::dim, 2);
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
  theme() = Theme{ui::bg, ui::surface, ui::surface3, ui::accent, ui::text, ui::dim};
  Settings settings;
  settings.load(g, "settings.cfg");
  ensureTree(g);
  int importedCount = settings.autoImport ? autoImport(g) : 0;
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
  gpx::VideoGpx homeVideo;
  bool homeVideoOk = homeVideo.loadBytes(gpxvDemoVideo());
  bool isVideo = false, isGpx3 = false;
  std::vector<uint8_t> gameBytes, lastBytes = g.readFile(g.dataPath("last_gpx.bin"));
  std::string gameName = "JEU", lastName = g.readText(g.dataPath("last_gpx.txt"));
  if (lastName.empty()) lastName = "DERNIER JEU";
  bool hasLast = !lastBytes.empty();
  bool loaded = false, importPending = false, showSettings = false, showSaves = false;
  bool detailOpen = false;
  bool showPerf = false, perfDone = false;
  double perfLast = 0, perfTime = 0, perfSumFrame = 0, perfSumBusy = 0;
  double perfMinFrame = 1e9, perfMaxFrame = 0;
  int perfFrames = 0;
  float perfScore = 0.f;
  DeviceStats homeStats;
  float homeStatsT = 0.f;
  int detailIndex = -1, libCategory = 0;
  int settingsTab = 0, settingsSub = 0, sliderActive = -1;
  auto resetPerf = [&]() {
    showPerf = true;
    perfDone = false;
    perfLast = g.time();
    perfTime = perfSumFrame = perfSumBusy = 0.0;
    perfMinFrame = 1e9;
    perfMaxFrame = 0.0;
    perfFrames = 0;
    perfScore = 0.f;
  };
  struct SaveView {
    bool valid = false;
    gpx3::SaveSlot slot;
  };
  SaveView saveViews[7];
  float autoSaveT = 0.f;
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
    } else {
      DeviceStats ds = g.deviceStats();
      int capMb = ds.totalRamMb > 256.f ? std::min(12288, int(ds.totalRamMb)) : 12288;
      vm.maxAllowedRamMb = uint32_t(capMb);
      vm.ramOverrideMb = settings.vmRamMb ? uint32_t(std::min(settings.vmRamMb, capMb)) : 0;
      if (!vm.loadBytes(bytes, &why)) {
        setStatus("ERREUR: " + why, 4.f);
        return false;
      }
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
  // Banque vocale des jeux GPX (syscall 31) : voices/vNN.wav dans les assets.
  std::vector<Sound> voiceBank(32);
  std::vector<bool> voiceLoaded(32, false);
  auto playVoices = [&](const std::vector<int>& list) {
    for (int id : list) {
      if (id < 0 || id >= 32) continue;
      if (!voiceLoaded[id]) {
        char name[64];
        std::snprintf(name, sizeof name, "voices/v%02d.wav", id);
        Sound s = g.loadSound(name);
        if (!s.valid()) {
          std::snprintf(name, sizeof name, "assets/voices/v%02d.wav", id);
          s = g.loadSound(name);
        }
        voiceBank[id] = std::move(s);
        voiceLoaded[id] = true;
      }
      if (voiceBank[id].valid()) g.play(voiceBank[id], 1.0f);
    }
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
      if ((c.w() <= 0 || c.h() <= 0) && e.info.hasLogo()) {
        if (!e.info.logoPng.empty()) {
          c = decodePng(e.info.logoPng);
        } else if (e.info.logoW > 0 && e.info.logoH > 0 &&
                   e.info.logoRgba.size() == size_t(e.info.logoW) * e.info.logoH * 4) {
          Canvas lc(e.info.logoW, e.info.logoH, 0);
          for (int y = 0; y < e.info.logoH; ++y)
            for (int x = 0; x < e.info.logoW; ++x) {
              const uint8_t* q = &e.info.logoRgba[(size_t(y) * e.info.logoW + x) * 4];
              lc.put(x, y, rgb(q[0], q[1], q[2], q[3]).pack());
            }
          c = std::move(lc);
        }
      }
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
    if (homeStatsT > 0.f) homeStatsT -= dt;
    if (homeStatsT <= 0.f) { homeStats = g.deviceStats(); homeStatsT = 0.5f; }
    if (!loaded) homeVideo.update(dt);
    pollImport();
    if (showPerf && !perfDone) {
      double now = g.time();
      double rdt = std::clamp(now - perfLast, 0.0, 0.25);
      perfLast = now;
      perfTime += rdt;
      perfFrames++;
      perfSumFrame += double(g.frameMs());
      perfSumBusy += double(g.presentMs());
      perfMinFrame = std::min(perfMinFrame, double(g.frameMs()));
      perfMaxFrame = std::max(perfMaxFrame, double(g.frameMs()));
      if (perfTime >= 6.0) {
        perfDone = true;
        double avgFps = perfFrames / std::max(0.001, perfTime);
        double avgBusy = perfSumBusy / std::max(1, perfFrames);
        double target = settings.fpsLimit > 0 ? double(settings.fpsLimit) : 120.0;
        double ratio = std::clamp(avgFps / target, 0.0, 1.0);
        perfScore = float(std::clamp(ratio * 70.0 + std::clamp(30.0 - avgBusy * 1.5, 0.0, 30.0), 0.0, 100.0));
      }
    }

    g.clear(ui::bg);
    const bool overlay = showSettings || showSaves || detailOpen || showPerf;
    bool testSound = false, settingsChanged = false, closeSettings = false;

    if (!loaded) {
      // ------------------------------------------------------- ACCUEIL
      drawHomeBackground(g, g.time());
      Canvas& cv = *g.canvas();
      cv.rect(0, 0, 356, H, rgb(10, 12, 15, 150));
      cv.rect(356, 0, 1, H, rgb(42, 48, 55, 170));
      g.text(54, 34, "GPX GAME", ui::text, 5);
      cv.rect(56, 94, 76, 3, ui::accent);
      g.text(56, 108, "EMULATEUR GPX  -  VIRTIX STUDIO CODING", ui::dim, 2);

      if (flatButton(g, "CHARGER UN JEU", 56, 150, 310, 42, true) && !overlay) beginImport();
      if (flatButton(g, "CONTINUER", 56, 202, 310, 42) && !overlay) {
        if (hasLast) {
          if (loadGame(lastBytes, lastName)) setStatus("DERNIER JEU RELANCE");
        } else {
          setStatus("AUCUN DERNIER JEU", 2.f);
        }
      }
      if (flatButton(g, "PARAMETRES", 56, 254, 310, 42) && !overlay) {
        showSettings = true;
        settingsTab = 0;
        settingsSub = 0;
      }
      if (flatButton(g, "TEST DE PERFORMANCE", 56, 306, 310, 42) && !overlay) {
        resetPerf();
      }
      // Section performance en direct : cadence et capteurs de l'appareil.
      g.text(56, 360, "PERFORMANCE EN DIRECT", ui::accent, 2);
      {
        char pb[80];
        std::snprintf(pb, sizeof pb, "FPS  %.0f   IMAGE  %.1f MS", double(g.fps()), double(g.frameMs()));
        g.text(56, 384, pb, ui::text, 2);
        if (homeStats.batteryTempC > -40.f) {
          std::snprintf(pb, sizeof pb, "TEMPERATURE  %.1f C", double(homeStats.batteryTempC));
          g.text(56, 406, pb, ui::dim, 2);
        } else g.text(56, 406, "TEMPERATURE  N/D", ui::dim, 2);
        if (homeStats.batteryPct >= 0.f) {
          std::snprintf(pb, sizeof pb, "BATTERIE  %.0f %%", double(homeStats.batteryPct));
          g.text(56, 428, pb, ui::dim, 2);
        } else g.text(56, 428, "BATTERIE  N/D", ui::dim, 2);
        if (homeStats.currentMa != 0.f) {
          std::snprintf(pb, sizeof pb, "COURANT  %.0f MA", double(homeStats.currentMa));
          g.text(56, 450, pb, ui::dim, 2);
        } else g.text(56, 450, "COURANT  N/D", ui::dim, 2);
        if (homeStats.totalRamMb > 0.f) {
          std::snprintf(pb, sizeof pb, "RAM APPAREIL  %.1f GO", double(homeStats.totalRamMb / 1024.f));
          g.text(56, 472, pb, ui::dim, 2);
        }
      }
      if (statusT > 0) g.text(56, 508, truncateText(status, 42), ui::accent, 2);

      // Video demo GPXV en haut a droite de la section performance.
      if (homeVideoOk) {
        const int vx = 628, vy = 6;
        cv.roundRectAA(vx - 4, vy - 4, 328, 188, 4, rgb(14, 17, 21, 220));
        cv.roundRectStrokeAA(vx - 4, vy - 4, 328, 188, 4, 1.f, ui::line);
        homeVideo.draw(*g.canvas(), vx, vy, 1, true, false);
        g.text(vx + 6, vy + 4, "DEMO GPXV", ui::text, 2);
      }

      // Bibliotheque : panneau translucide sur l'animation de fond.
      cv.roundRectAA(384, 200, 544, 326, 4, rgb(14, 17, 21, 190));
      cv.roundRectStrokeAA(384, 200, 544, 326, 4, 1.f, rgb(46, 52, 59, 220));
      std::vector<std::string> cats{"TOUS"};
      for (const LibEntry& e : library) {
        if (std::find(cats.begin(), cats.end(), e.info.category) == cats.end())
          cats.push_back(e.info.category);
      }
      if (libCategory < 0 || libCategory >= int(cats.size())) libCategory = 0;
      g.text(404, 216, "BIBLIOTHEQUE " + std::to_string(library.size()), ui::dim, 2);
      if (flatButton(g, truncateText(cats[size_t(libCategory)], 12), 744, 208, 160, 28, false,
                     false, 2) &&
          !overlay) {
        libCategory = (libCategory + 1) % int(cats.size());
      }
      int shown = 0;
      for (size_t ei = 0; ei < library.size() && shown < 5; ++ei) {
        const LibEntry& e = library[ei];
        if (libCategory > 0 && e.info.category != cats[size_t(libCategory)]) continue;
        float y = 244.f + shown * 56.f;
        Rect card{400.f, y, 512.f, 54.f};
        bool sur = card.contains(g.mouseX(), g.mouseY()) && !overlay;
        cv.roundRectAA(400, y, 512, 54, 4, sur ? ui::surface3 : ui::surface2);
        cv.roundRectStrokeAA(400, y, 512, 54, 4, 1.f, sur ? ui::accent : ui::line);
        const Canvas* cover = coverFor(e);
        if (cover) {
          blitFit(*g.canvas(), *cover, 406, y + 4, 92, 46);
        } else {
          uint32_t h = 2166136261u;
          for (char c : e.info.title) h = (h ^ uint8_t(c)) * 16777619u;
          cv.roundRectAA(406, y + 4, 92, 46, 3,
                         rgb(38 + int(h & 31), 42 + int((h >> 6) & 31),
                             48 + int((h >> 12) & 31)));
          std::string ini = e.info.title.empty() ? "?" : e.info.title.substr(0, 1);
          g.textCentered(452, y + 15, ini, ui::accent, 3);
        }
        g.text(508, y + 8, truncateText(e.info.title, 28), ui::text, 2);
        std::string meta = (e.info.kind == gpx3::GameKind::Video ? "[VIDEO] " : "") +
                           e.info.category;
        if (!e.info.version.empty()) meta += "  v" + e.info.version;
        if (!e.info.author.empty()) meta += "  " + e.info.author;
        g.text(508, y + 32, truncateText(meta, 30), ui::dim, 2);
        if (sur && g.click()) {
          detailIndex = int(ei);
          detailOpen = true;
        }
        ++shown;
      }
      if (library.empty()) {
        g.text(404, 260, "AUCUN JEU INSTALLE", ui::dim, 2);
        g.text(404, 288, "CHARGER UN JEU OU IMPORTER UN .GPX3", ui::dim, 2);
      } else if (shown == 0) {
        g.text(404, 260, "AUCUN JEU DANS CETTE CATEGORIE", ui::dim, 2);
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
          vm.clockMs = uint32_t(g.time() * 1000.0);
          for (int i = 0; i < settings.speed; ++i) {
            if (!vm.runFrame(mask)) break;
            playSounds(vm.sounds);
            vm.sounds.clear();
            playVoices(vm.voices);
            vm.voices.clear();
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
        gpx::drawFrameBuffer(vm3.fb.data(), *g.canvas(), 0, 0, 3, settings.smooth,
                             settings.scanlines);
      else vm.draw(*g.canvas(), 0, 0, 3, settings.smooth, settings.scanlines);

      // Barre de jeu sobre, alignee sur le HUD 3D.
      if (settings.showGameBar) {
        if (flatButton(g, "MENU", 8, 6, 76, 28, false, false, 2) && !overlay) {
          showSettings = true;
          settingsTab = 0;
          settingsSub = 0;
        }
        if (!overlay && flatButton(g, "PAUSE", 90, 6, 80, 28, false, false, 2)) {
          showSettings = true;
          settingsTab = 0;
          settingsSub = 0;
        }
        if (!overlay && !isVideo) {
          if (flatButton(g, "SAUVER", 176, 6, 84, 28, false, false, 2))
            setStatus(doSave(1) ? "SLOT 1 SAUVE" : "ECHEC SAUVEGARDE");
          if (flatButton(g, "SAVES", 266, 6, 80, 28, false, false, 2)) {
            refreshSaves();
            showSaves = true;
          }
          if (flatButton(g, "PHOTO", 352, 6, 80, 28, false, false, 2)) {
            std::string sp = libPath(g, "screens/gpx_" + std::to_string(long(time(nullptr))) + ".bmp");
            setStatus(saveBmp(g, sp, currentFrame(), gpx::GW, gpx::GH, settings.photoScale)
                          ? "PHOTO ENREGISTREE"
                          : "ECHEC PHOTO");
          }
        }
      }
      if (statusT > 0) g.text(444, 13, truncateText(status, 30), ui::accent, 2);

      if (settings.showFps) {
        char fb[40];
        std::snprintf(fb, sizeof fb, "%d FPS  %.1f MS", int(g.fps() + 0.5f),
                      double(g.frameMs()));
        g.text(W - int(g.textWidth(fb, 2)) - 12, H - 28, fb, ui::dim, 2);
      }
      if (settings.debugInfo) {
        char db[96];
        std::snprintf(db, sizeof db, "RENDU %.2f MS  PRESENT %.2f MS  %s",
                      double(g.presentMs()), double(g.frameMs()),
                      isGpx3 ? "GPX3" : (isVideo ? "GPXV" : "GPXG"));
        g.text(12, H - 52, db, ui::ok, 2);
      }

      if (!overlay && !isVideo && (currentExited() || !currentError().empty())) {
        const std::string& err = currentError();
        g.rect(0, 0, W, H, rgb(6, 8, 11, 195));
        uiPanel(g, 292, 152, 376, 236);
        if (!err.empty()) {
          g.textCentered(478, 174, "ERREUR", ui::danger, 3);
          g.textCentered(478, 214, truncateText(err, 34), ui::text, 2);
          if (isGpx3) {
            g.textCentered(478, 242, "PROGRAMME GPX3", ui::dim, 2);
          } else {
            char pc[40];
            std::snprintf(pc, sizeof pc, "PC %04X", int(vm.pc));
            g.textCentered(478, 242, pc, ui::dim, 2);
          }
        } else {
          g.textCentered(478, 174, "JEU TERMINE", ui::accent, 3);
          g.textCentered(478, 216, "MERCI D'AVOIR JOUE", ui::text, 2);
        }
        if (flatButton(g, "REJOUER", 314, 310, 150, 40)) {
          reloadCurrent();
          setStatus("");
        }
        if (flatButton(g, "ACCUEIL", 492, 310, 150, 40)) {
          if (currentError().empty()) doSave(0);
          loaded = false;
          setStatus("");
        }
      }
    }

    // ------------------------------------------------------- Fiche jeu
    if (detailOpen && detailIndex >= 0 && detailIndex < int(library.size())) {
      const LibEntry& e = library[size_t(detailIndex)];
      Canvas& cv = *g.canvas();
      g.rect(0, 0, W, H, rgb(4, 6, 9, 190));
      uiPanel(g, 88, 52, 780, 426);
      const Canvas* cover = coverFor(e);
      if (cover) {
        blitFit(*g.canvas(), *cover, 116, 88, 320, 180);
      } else {
        cv.roundRectAA(116, 88, 320, 180, 4, ui::surface3);
        g.textCentered(276, 162, truncateText(e.info.title, 18), ui::text, 3);
      }
      cv.roundRectAA(116, 282, 168, 30, 3, ui::accentDim);
      cv.roundRectStrokeAA(116, 282, 168, 30, 3, 1.f, ui::accent);
      g.text(128, 290, truncateText(e.info.category, 15), ui::accent, 2);
      g.text(116, 330, e.info.kind == gpx3::GameKind::Video ? "VIDEO GPX" : "JEU GPX",
             ui::dim, 2);
      g.text(116, 354,
             "FORMAT " + std::string(e.info.kind == gpx3::GameKind::Gpx3 ? "GPX3" :
                                     e.info.kind == gpx3::GameKind::Video ? "GPXV" : "GPXG"),
             ui::dim, 2);
      g.text(464, 90, truncateText(e.info.title, 22), ui::text, 3);
      g.text(466, 132,
             std::string("AUTEUR  ") +
                 truncateText(e.info.author.empty() ? "Virtix Studio Coding" : e.info.author, 28),
             ui::accent, 2);
      std::string vline = "VERSION " + (e.info.version.empty() ? std::string("1.0") : e.info.version);
      g.text(466, 158, vline, ui::dim, 2);
      g.text(466, 190, "DESCRIPTION", ui::dim, 2);
      std::string desc = e.info.description.empty() ? "Aucune description fournie." : e.info.description;
      drawWrapped(g, 466, 208, desc, 38, 2, ui::text, 5);
      if (flatButton(g, "JOUER", 466, 414, 164, 40, true)) {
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
      if (flatButton(g, "FERMER", 646, 414, 150, 40)) {
        detailOpen = false;
        detailIndex = -1;
      }
    }

    // ------------------------------------------------------- Gestionnaire de sauvegardes
    if (showSaves && loaded && !isVideo) {
      Canvas& cv = *g.canvas();
      g.rect(0, 0, W, H, rgb(4, 6, 9, 195));
      uiPanel(g, 58, 22, 840, 490);
      g.text(82, 38, "SAUVEGARDES", ui::text, 3);
      cv.rect(82, 66, 48, 2, ui::accent);
      g.text(360, 48, truncateText(gameName, 30), ui::accent, 2);
      if (flatButton(g, "FERMER", 792, 38, 90, 30)) showSaves = false;
      for (int i = 0; i < 7; ++i) {
        int col = i % 4, row = i / 4;
        float tx = 78.f + col * 200.f;
        float ty = 96.f + row * 196.f;
        bool sur = Rect{tx, ty, 184, 178}.contains(g.mouseX(), g.mouseY());
        cv.roundRectAA(tx, ty, 184, 178, 4, ui::surface2);
        cv.roundRectStrokeAA(tx, ty, 184, 178, 4, 1.f, sur ? ui::accent : ui::line);
        const SaveView& sv = saveViews[i];
        drawThumb(g, tx + 12, ty + 8, 160, 90, sv.valid ? sv.slot : gpx3::SaveSlot());
        std::string label = i == 0 ? "AUTO" : "SLOT " + std::to_string(i);
        g.text(tx + 12, ty + 104, label, ui::accent, 2);
        if (sv.valid) {
          g.text(tx + 12, ty + 124,
                 truncateText(sv.slot.name + "  " + saveDate(sv.slot.timestamp), 16), ui::dim, 2);
        } else {
          g.text(tx + 12, ty + 124, "SLOT LIBRE", ui::dim, 2);
        }
        if (flatButton(g, "JOUER", tx + 10, ty + 142, 76, 28, false, false, 2) && sv.valid) {
          if (loadSaveSlot(i)) {
            showSaves = false;
            setStatus("SAUVEGARDE CHARGE");
          } else {
            setStatus("SAUVEGARDE INCOMPATIBLE", 3.f);
          }
        }
        if (flatButton(g, "SAUVER", tx + 94, ty + 142, 82, 28, false, false, 2)) {
          setStatus(doSave(i) ? (i == 0 ? "AUTO SAUVE" : "SLOT SAUVE") : "ECHEC SAUVEGARDE");
        }
      }
    }

    // ------------------------------------------------------- Parametres (menu natif)
    if (showSettings) {
      Canvas& cv = *g.canvas();
      g.rect(0, 0, W, H, rgb(6, 8, 11, 170));
      uiPanel(g, 80, 32, 800, 476, 240);
      g.text(102, 48, "PARAMETRES", ui::text, 3);
      cv.rect(102, 76, 48, 2, ui::accent);
      if (flatButton(g, "FERMER", 768, 44, 92, 30)) closeSettings = true;

      float bodyY = 88.f;
      if (loaded) {
        g.text(102, 84, "JEU EN PAUSE", ui::accent, 2);
        if (flatButton(g, "REPRENDRE", 102, 106, 132, 32, true)) closeSettings = true;
        if (flatButton(g, "RECOMMENCER", 244, 106, 150, 32)) {
          reloadCurrent();
          closeSettings = true;
        }
        if (flatButton(g, "SAUVEGARDES", 404, 106, 140, 32)) {
          refreshSaves();
          showSaves = true;
          showSettings = false;
        }
        if (flatButton(g, "ACCUEIL", 554, 106, 120, 32)) {
          if (!isVideo && currentError().empty()) doSave(0);
          loaded = false;
          isVideo = false;
          isGpx3 = false;
          closeSettings = true;
        }
        bodyY = 156.f;
      }

      const char* tabs[] = {"AUDIO", "AFFICHAGE", "COMMANDES", "QUALITE 3D", "SYSTEME"};
      const float sx = 96.f, sw = 176.f;
      for (int i = 0; i < 5; ++i) {
        float ty = bodyY + float(i) * 42.f;
        bool sel = settingsTab == i;
        Rect r{sx, ty, sw, 36};
        bool sur = r.contains(g.mouseX(), g.mouseY());
        cv.roundRectAA(sx, ty, sw, 36, 3, sel ? ui::surface3 : (sur ? ui::surface2 : ui::surface));
        if (sel) cv.rect(sx, ty + 6, 3, 24, ui::accent);
        cv.roundRectStrokeAA(sx, ty, sw, 36, 3, 1.f,
                             sel ? ui::accent : (sur ? ui::accentDim : ui::line));
        g.text(sx + 16, ty + 11, tabs[i], sel ? ui::accent : ui::text, 2);
        if (sur && g.click()) {
          settingsTab = i;
          settingsSub = 0;
        }
      }

      if (!g.mouseDown()) sliderActive = -1;
      const float cx = 292.f, cw = 568.f;
      float y = bodyY;
      auto fmtPct = [](float v) {
        char b[16];
        std::snprintf(b, sizeof b, "%.0f%%", double(v));
        return std::string(b);
      };

      if (settingsSub == 1) {
        // Sous-menu : options avancees du rendu 3D.
        if (flatButton(g, "RETOUR", cx + cw - 150.f, bodyY - 2.f, 150, 30)) settingsSub = 0;
        y += 32.f;
        uiSection(g, cx, y, cw, "RENDU 3D AVANCE");
        y += 24.f;
        int res = settings.internalRes;
        if (uiCycle(g, cx, y, cw, "RESOLUTION INTERNE", res, {"640 X 360", "960 X 540", "1280 X 720"})) {
          settings.internalRes = res;
          settingsChanged = true;
        }
        y += 38.f;
        int eng = settings.engine3d;
        if (uiCycle(g, cx, y, cw, "MOTEUR 3D", eng, {"AUTO", "OPENGL ES", "VULKAN"})) {
          settings.engine3d = eng;
          settingsChanged = true;
        }
        y += 38.f;
        if (uiToggle(g, cx, y, cw, "TEXTURES PBR", settings.textures)) settingsChanged = true;
        y += 38.f;
        if (uiToggle(g, cx, y, cw, "OMBRES PORTEES", settings.shadows)) settingsChanged = true;
        y += 38.f;
        if (uiToggle(g, cx, y, cw, "BLOOM ET PARTICULES", settings.effects)) settingsChanged = true;
        y += 38.f;
        if (uiToggle(g, cx, y, cw, "RESOLUTION DYNAMIQUE", settings.dynamicRes)) settingsChanged = true;
        y += 38.f;
        if (uiSlider(g, cx, y, cw, "DISTANCE LOD", settings.lod, 50.f, 150.f,
                     fmtPct(settings.lod), 20, sliderActive))
          settingsChanged = true;
      } else if (settingsTab == 0) {
        uiSection(g, cx, y, cw, "MIXAGE");
        y += 24.f;
        if (uiToggle(g, cx, y, cw, "COUPER LE SON", settings.mute)) settingsChanged = true;
        y += 38.f;
        if (uiSlider(g, cx, y, cw, "VOLUME GENERAL", settings.master, 0.f, 100.f,
                     fmtPct(settings.master), 0, sliderActive))
          settingsChanged = true;
        y += 38.f;
        if (uiSlider(g, cx, y, cw, "MUSIQUE", settings.music, 0.f, 100.f, fmtPct(settings.music),
                     1, sliderActive))
          settingsChanged = true;
        y += 38.f;
        if (uiSlider(g, cx, y, cw, "EFFETS", settings.sfx, 0.f, 100.f, fmtPct(settings.sfx), 2,
                     sliderActive))
          settingsChanged = true;
        y += 38.f;
        if (uiSlider(g, cx, y, cw, "AMBIANCES", settings.ambience, 0.f, 100.f,
                     fmtPct(settings.ambience), 3, sliderActive))
          settingsChanged = true;
        y += 40.f;
        uiSection(g, cx, y, cw, "SORTIE AUDIO");
        y += 24.f;
        if (uiCycle(g, cx, y, cw, "PERIPHERIQUE", settings.audioDevice,
                    {"AUTOMATIQUE", "HAUT-PARLEUR", "CASQUE"}))
          settingsChanged = true;
        y += 40.f;
        if (flatButton(g, "TESTER LE SON", cx, y, 200, 32)) testSound = true;
      } else if (settingsTab == 1) {
        uiSection(g, cx, y, cw, "CADENCE");
        y += 24.f;
        int fpsIdx = settings.fpsLimit == 30 ? 0 : settings.fpsLimit == 60 ? 1
                   : settings.fpsLimit == 120 ? 2 : settings.fpsLimit == 144 ? 3 : 4;
        if (uiCycle(g, cx, y, cw, "LIMITE FPS", fpsIdx,
                    {"30 FPS", "60 FPS", "120 FPS", "144 FPS", "ILLIMITE"})) {
          static const int vals[5] = {30, 60, 120, 144, 0};
          settings.fpsLimit = vals[std::clamp(fpsIdx, 0, 4)];
          settingsChanged = true;
        }
        y += 38.f;
        if (uiToggle(g, cx, y, cw, "SYNCHRONISATION VERTICALE", settings.vsync)) settingsChanged = true;
        y += 40.f;
        uiSection(g, cx, y, cw, "ECRAN");
        y += 24.f;
        if (uiToggle(g, cx, y, cw, "AFFICHER LES FPS", settings.showFps)) settingsChanged = true;
        y += 38.f;
        if (uiToggle(g, cx, y, cw, "DIAGNOSTIC DETAILLE", settings.debugInfo)) settingsChanged = true;
        y += 38.f;
        if (uiToggle(g, cx, y, cw, "LISSAGE 2D", settings.smooth)) settingsChanged = true;
        y += 38.f;
        if (uiToggle(g, cx, y, cw, "LIGNES DE BALAYAGE", settings.scanlines)) settingsChanged = true;
        y += 38.f;
        if (uiToggle(g, cx, y, cw, "BARRE DE JEU EN JEU", settings.showGameBar)) settingsChanged = true;
      } else if (settingsTab == 2) {
        uiSection(g, cx, y, cw, "CONTROLES TACTILES");
        y += 24.f;
        if (uiSlider(g, cx, y, cw, "TAILLE DU PAD", settings.padScale, 70.f, 140.f,
                     fmtPct(settings.padScale), 10, sliderActive))
          settingsChanged = true;
        y += 38.f;
        if (uiToggle(g, cx, y, cw, "MODE GAUCHER", settings.padLeft)) settingsChanged = true;
        y += 38.f;
        if (uiToggle(g, cx, y, cw, "AFFICHER LE PAD EN JEU", settings.showPad)) settingsChanged = true;
        y += 40.f;
        uiSection(g, cx, y, cw, "JEU");
        y += 24.f;
        if (uiSlider(g, cx, y, cw, "SENSIBILITE", settings.sensitivity, 50.f, 200.f,
                     fmtPct(settings.sensitivity), 11, sliderActive))
          settingsChanged = true;
        y += 38.f;
        if (uiToggle(g, cx, y, cw, "INVERSER AXE VERTICAL", settings.invertY)) settingsChanged = true;
        y += 38.f;
        int speedIdx = std::clamp(settings.speed - 1, 0, 2);
        if (uiCycle(g, cx, y, cw, "VITESSE D'EMULATION", speedIdx, {"1X", "2X", "3X"})) {
          settings.speed = speedIdx + 1;
          settingsChanged = true;
        }
      } else if (settingsTab == 3) {
        uiSection(g, cx, y, cw, "PROFIL DE QUALITE");
        y += 24.f;
        if (uiCycle(g, cx, y, cw, "PROFIL", settings.quality,
                    {"ECONOMIE", "EQUILIBRE", "ULTRA"})) {
          settings.applyQuality(settings.quality);
          settingsChanged = true;
        }
        y += 40.f;
        g.text(cx + 4, y, "ECONOMIE : 640X360, SANS OMBRES NI EFFETS", ui::dim, 2);
        y += 22.f;
        g.text(cx + 4, y, "EQUILIBRE : 960X540, OMBRES, BLOOM ET FXAA", ui::dim, 2);
        y += 22.f;
        g.text(cx + 4, y, "ULTRA : 1280X720, LOD ETENDU, BLOOM RENFORCE", ui::dim, 2);
        y += 34.f;
        if (flatButton(g, "OPTIONS AVANCEES", cx, y, 240, 34)) settingsSub = 1;
      } else {
        uiSection(g, cx, y, cw, "SAUVEGARDES");
        y += 24.f;
        if (uiToggle(g, cx, y, cw, "SAUVEGARDE AUTOMATIQUE", settings.autoSave)) settingsChanged = true;
        y += 38.f;
        if (uiToggle(g, cx, y, cw, "MINIATURES DANS LES SAUVEGARDES", settings.saveThumbs))
          settingsChanged = true;
        y += 38.f;
        int photoIdx = std::clamp(settings.photoScale - 1, 0, 2);
        if (uiCycle(g, cx, y, cw, "QUALITE DES PHOTOS", photoIdx, {"1X", "2X", "3X"})) {
          settings.photoScale = photoIdx + 1;
          settingsChanged = true;
        }
        y += 40.f;
        uiSection(g, cx, y, cw, "BIBLIOTHEQUE");
        y += 24.f;
        if (uiToggle(g, cx, y, cw, "IMPORT AUTOMATIQUE AU DEMARRAGE", settings.autoImport))
          settingsChanged = true;
        y += 38.f;
        {
          static const int ramOpt[5] = {0, 2048, 4096, 8192, 12288};
          static const char* ramLbl[5] = {"AUTO", "2 GO", "4 GO", "8 GO", "12 GO"};
          int idx = 0;
          for (int i = 0; i < 5; ++i) if (ramOpt[i] == settings.vmRamMb) idx = i;
          std::string lbl = std::string("RAM VM  ") + ramLbl[idx];
          if (flatButton(g, lbl, cx, y, cw, 32)) {
            int next = (idx + 1) % 5;
            DeviceStats hs = g.deviceStats();
            int want = ramOpt[next];
            if (want > 0 && hs.totalRamMb > 0.f && float(want) > hs.totalRamMb)
              want = int(hs.totalRamMb) >= 2048 ? (int(hs.totalRamMb) / 1024) * 1024 : 2048;
            settings.vmRamMb = want;
            settingsChanged = true;
          }
          y += 38.f;
        }
        if (flatButton(g, "PERFORMANCE", cx, y, 180, 34)) {
          closeSettings = true;
          resetPerf();
        }
        if (flatButton(g, "RESCANNER", cx + 194, y, 180, 34)) {
          int n = autoImport(g);
          scanLibrary(g, recents);
          saveRecent(g, recents);
          refreshLibrary(g, library);
          setStatus(n > 0 ? std::to_string(n) + " JEU(X) IMPORTE(S)" : "AUCUN NOUVEAU JEU", 3.f);
        }
        if (flatButton(g, "HISTORIQUE", cx + 388, y, 180, 34)) {
          recents.clear();
          saveRecent(g, recents);
          setStatus("HISTORIQUE EFFACE", 3.f);
        }
        y += 44.f;
        uiSection(g, cx, y, cw, "MAINTENANCE");
        y += 24.f;
        if (flatButton(g, "REINITIALISER LES REGLAGES", cx, y, 280, 34)) {
          settings = Settings();
          settings.applyQuality(1);
          settings.apply(g);
          settings.save(g);
          settingsDirty = false;
          settingsChanged = false;
        }
      }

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

    // ------------------------------------------------------- Test de performance
    if (showPerf) {
      Canvas& cv = *g.canvas();
      g.clear(rgb(8, 10, 14));
      const float t = g.time();
      // Charge graphique animee : rectangles arrondis, lignes et cercles.
      for (int i = 0; i < 90; ++i) {
        float fx = float((i * 137) % 960);
        float fy = float((i * 71) % 540);
        float ph = t * (0.7f + float(i % 7) * 0.13f);
        float x = std::fmod(fx + ph * (28.f + float(i % 5) * 9.f), 1020.f) - 30.f;
        float y = std::fmod(fy + std::sin(ph + float(i)) * 28.f + 570.f, 580.f) - 20.f;
        int c = 28 + (i % 5) * 12;
        cv.roundRectAA(x, y, 46.f + float(i % 4) * 12.f, 20.f + float(i % 3) * 7.f, 6.f,
                       rgb(c, c + 8, c + 16, 190));
        cv.roundRectStrokeAA(x, y, 46.f + float(i % 4) * 12.f, 20.f + float(i % 3) * 7.f, 6.f,
                             1.f, rgb(226, 170, 86, 80));
      }
      for (int i = 0; i < 48; ++i) {
        float a = float(i) * 0.1309f + t * 0.55f;
        float x0 = 740.f + std::cos(a) * (40.f + float(i % 6) * 26.f);
        float y0 = 330.f + std::sin(a * 1.3f) * (30.f + float(i % 5) * 22.f);
        g.line(480.f, 270.f, x0, y0, rgb(70, 86, 104, 95));
      }
      for (int i = 0; i < 26; ++i) {
        float a = float(i) * 0.2417f + t * 0.9f;
        cv.circleAA(740.f + std::cos(a) * 160.f, 330.f + std::sin(a * 1.7f) * 82.f,
                    4.f + float(i % 4), rgb(226, 170, 86, 140));
      }
      uiPanel(g, 34, 34, 892, 472, 236);
      g.text(58, 50, "TEST DE PERFORMANCE", ui::text, 3);
      cv.rect(58, 80, 56, 2, ui::accent);
      if (perfDone) {
        if (flatButton(g, "RELANCER", 58, 448, 160, 36, true)) resetPerf();
        if (flatButton(g, "RETOUR", 232, 448, 140, 36)) {
          showPerf = false;
          setStatus("TEST DE PERFORMANCE TERMINE", 2.5f);
        }
      } else {
        g.text(58, 448, "MESURE EN COURS ...", ui::accent, 2);
      }

      double avgFps = perfFrames / std::max(0.001, perfTime);
      double avgFrame = perfSumFrame / std::max(1, perfFrames);
      double avgBusy = perfSumBusy / std::max(1, perfFrames);
      float prog = float(std::clamp(perfTime / 6.0, 0.0, 1.0));
      g.text(58, 98, perfDone ? "RESULTATS" : "MESURE EN COURS", ui::dim, 2);
      cv.roundRectAA(58, 122, 360, 8, 4, rgb(42, 48, 56));
      if (prog > 0.005f) cv.roundRectAA(58, 122, 360.f * prog, 8, 4, ui::accent);

      char buf[96];
      std::snprintf(buf, sizeof buf, "FPS MOYEN  %.1f", avgFps);
      g.text(58, 146, buf, ui::text, 2);
      std::snprintf(buf, sizeof buf, "FPS MIN / MAX  %.1f / %.1f", 1000.0 / std::max(0.01, perfMaxFrame),
                    1000.0 / std::max(0.01, perfMinFrame));
      g.text(58, 170, buf, ui::dim, 2);
      std::snprintf(buf, sizeof buf, "TEMPS IMAGE  %.2f MS", avgFrame);
      g.text(58, 194, buf, ui::dim, 2);
      std::snprintf(buf, sizeof buf, "TEMPS RENDU  %.2f MS", avgBusy);
      g.text(58, 218, buf, ui::dim, 2);
      std::snprintf(buf, sizeof buf, "IMAGES  %d  /  %.1F S", perfFrames, perfTime);
      g.text(58, 242, buf, ui::dim, 2);

      DeviceStats ds = g.deviceStats();
      g.text(58, 276, "APPAREIL", ui::accent, 2);
      if (ds.batteryPct >= 0.f) {
        std::snprintf(buf, sizeof buf, "BATTERIE  %.0f %%", double(ds.batteryPct));
        g.text(58, 300, buf, ui::text, 2);
      } else g.text(58, 300, "BATTERIE  N/D", ui::dim, 2);
      if (ds.batteryTempC > -40.f) {
        std::snprintf(buf, sizeof buf, "TEMPERATURE  %.1f C", double(ds.batteryTempC));
        g.text(58, 324, buf, ui::text, 2);
      } else g.text(58, 324, "TEMPERATURE  N/D", ui::dim, 2);
      if (ds.currentMa != 0.f) {
        std::snprintf(buf, sizeof buf, "COURANT  %.0f MA", double(ds.currentMa));
        g.text(58, 348, buf, ui::text, 2);
      } else g.text(58, 348, "COURANT  N/D", ui::dim, 2);
      if (ds.powerW >= 0.f) {
        std::snprintf(buf, sizeof buf, "PUISSANCE  %.2f W", double(ds.powerW));
        g.text(58, 372, buf, ui::text, 2);
      } else g.text(58, 372, "PUISSANCE  N/D", ui::dim, 2);

      g.text(470, 98, "CONFIGURATION", ui::dim, 2);
      std::snprintf(buf, sizeof buf, "ECRAN  %d X %d", g.width(), g.height());
      g.text(470, 122, buf, ui::text, 2);
      std::snprintf(buf, sizeof buf, "LIMITE  %s", settings.fpsLimit > 0 ? (std::to_string(settings.fpsLimit) + " FPS").c_str() : "ILLIMITEE");
      g.text(470, 146, buf, ui::text, 2);
      g.text(470, 170, std::string("VSYNC  ") + (settings.vsync ? "OUI" : "NON"), ui::text, 2);
      static const char* qn[3] = {"ECONOMIE", "EQUILIBRE", "ULTRA"};
      g.text(470, 194, std::string("PROFIL  ") + qn[std::clamp(settings.quality, 0, 2)], ui::text, 2);
      g.text(470, 218, std::string("LISSAGE  ") + (settings.smooth ? "OUI" : "NON"), ui::text, 2);

      if (perfDone) {
        g.text(470, 262, "NOTE", ui::accent, 2);
        std::snprintf(buf, sizeof buf, "%.0f / 100", double(perfScore));
        g.text(470, 286, buf, ui::text, 4);
        const char* verdict = perfScore >= 85.f ? "EXCELLENT" : perfScore >= 70.f ? "BON" :
                              perfScore >= 50.f ? "MOYEN" : "FAIBLE";
        Color vc = perfScore >= 85.f ? ui::ok : (perfScore >= 70.f ? ui::accent :
                   (perfScore >= 50.f ? ui::text : ui::danger));
        g.text(470, 332, verdict, vc, 3);
        g.text(470, 370, "NOTE = CADENCE + COUT DE RENDU", ui::dim, 2);
        g.text(470, 394, "MESURE REELLE DE L'APPLICATION", ui::dim, 2);
      } else {
        g.text(470, 262, "LE TEST DURE 6 SECONDES", ui::dim, 2);
        g.text(470, 286, "CHARGE GRAPHIQUE + MESURES", ui::dim, 2);
        g.text(470, 310, "FPS, TEMPS, BATTERIE, TEMPERATURE", ui::dim, 2);
      }
    }

    if (loaded && !overlay && settings.showPad && !isVideo && !currentExited() &&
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
