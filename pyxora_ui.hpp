// Interface Pyxora : panneaux, boutons, curseurs, interrupteurs.
// Tactile + "curseur volume" : Vol+/Vol- parcourent les elements (appui court),
// appui long Vol+ = valider. Sur un curseur : valider = regler, puis Vol+/Vol- = +/-.
#pragma once
#include "pyxora.hpp"
namespace pyx {

struct Theme { Color fond, panneau, creux, accent, texte, discret; };
inline Theme& theme() {
  static Theme t{rgb(11, 13, 22), rgb(27, 31, 46), rgb(45, 50, 72), rgb(98, 152, 255), rgb(238, 241, 249), rgb(146, 154, 180)};
  return t;
}
inline Color mixColor(Color a, Color b, float t) {
  t = std::clamp(t, 0.f, 1.f);
  return Color{uint8_t(a.r + (b.r - a.r) * t + 0.5f), uint8_t(a.g + (b.g - a.g) * t + 0.5f),
               uint8_t(a.b + (b.b - a.b) * t + 0.5f), uint8_t(a.a + (b.a - a.a) * t + 0.5f)};
}

inline void roundRect(Pyxora& g, float x, float y, float w, float h, float r, Color c) {
  g.canvas()->roundRectAA(x, y, w, h, r, c);
}

// Degrade vertical lisse (fond d'application).
inline void vgradient(Pyxora& g, float x, float y, float w, float h, Color top, Color bottom) {
  int y0 = int(std::floor(y)), y1 = int(std::ceil(y + h));
  for (int py = y0; py < y1; ++py) {
    float t = h > 0.f ? std::clamp((float(py) + 0.5f - y) / h, 0.f, 1.f) : 0.f;
    g.rect(x, float(py), w, 1.f, mixColor(top, bottom, t));
  }
}

// ---------------------------------------------------------------- curseur volume
struct Focus {
  float t = -1;
  int index = 0, count = 0, id = 0;
  bool shown = true, reglage = false, valide = false;
  bool actif = true, revelation = false;
  int dir = 0;
  float hu = 0, hd = 0;
  bool fu = false, fd = false;
};
inline Focus& focus() { static Focus f; return f; }

// 0 rien, 1 appui court (au relachement), 2 appui long (une seule fois, a 0,6 s)
inline int pression(Pyxora& g, Key k, float& hold, bool& fait) {
  if (g.key(k)) {
    hold += g.dt();
    if (hold >= 0.6f && !fait) { fait = true; return 2; }
    return 0;
  }
  int r = (hold > 0 && !fait) ? 1 : 0;
  hold = 0;
  fait = false;
  return r;
}

inline void focusFrame(Pyxora& g) {
  Focus& f = focus();
  if (g.time() == f.t) return;
  f.t = g.time();
  f.count = f.id;
  f.id = 0;
  f.valide = false;
  f.dir = 0;
  if (!g.volumeCursor()) {
    f.shown = f.reglage = f.revelation = false;
    f.actif = false;
    f.hu = f.hd = 0;
    f.fu = f.fd = false;
    return;
  }
  if (!f.actif) { f.actif = true; f.shown = true; f.reglage = false; }
  if (g.pressed(Key::VolUp) || g.pressed(Key::VolDown)) {
    if (!f.shown) f.revelation = true;
    f.shown = true;
  }
  int u = pression(g, Key::VolUp, f.hu, f.fu), d = pression(g, Key::VolDown, f.hd, f.fd);
  if (g.click()) { f.shown = f.reglage = f.revelation = false; return; }
  if (u || d) {
    if (f.revelation) { f.revelation = false; return; }  // 1er appui : affiche seulement le curseur
    f.shown = true;
  }
  if (f.count == 0) return;
  if (f.index >= f.count) f.index = 0;
  if (f.reglage) {
    if (u == 1) f.dir = 1;
    else if (d == 1) f.dir = -1;
    else if (u == 2 || d == 2) f.reglage = false;
  } else {
    if (u == 1) f.index = (f.index + 1) % f.count;
    else if (d == 1) f.index = (f.index + f.count - 1) % f.count;
    else if (u == 2) f.valide = true;
  }
}

// Chaque element l'appelle : true si le curseur volume est sur lui.
inline bool enFocus(Pyxora& g) {
  focusFrame(g);
  Focus& f = focus();
  int mon = f.id++;
  return g.volumeCursor() && f.shown && f.index == mon;
}

// Pointeur de souris vectoriel lisse (bord sombre + coeur clair).
inline void fleche(Pyxora& g, float x, float y) {
  static const float bord[] = {
      0.f, 0.f, 0.f, 19.f, 4.5f, 14.6f, 7.6f, 21.f, 10.8f, 19.5f,
      7.6f, 13.2f, 13.6f, 12.4f,
  };
  static const float coeur[] = {
      1.9f, 3.4f, 1.9f, 15.4f, 4.9f, 12.4f, 7.2f, 17.2f, 8.5f, 16.7f,
      5.9f, 11.2f, 10.3f, 10.7f,
  };
  Canvas& cv = *g.canvas();
  float b[14], c[14];
  for (int i = 0; i < 14; i += 2) {
    b[i] = x + bord[i] + 1.f; b[i + 1] = y + bord[i + 1] + 1.5f;
    c[i] = x + coeur[i]; c[i + 1] = y + coeur[i + 1];
  }
  cv.polygonAA(b, 7, rgb(0, 0, 0, 90));
  for (int i = 0; i < 14; i += 2) { b[i] = x + bord[i]; b[i + 1] = y + bord[i + 1]; }
  cv.polygonAA(b, 7, rgb(14, 17, 28, 235));
  cv.polygonAA(c, 7, rgb(248, 250, 255));
}

inline void cadre(Pyxora& g, float x, float y, float w, float h, float r) {
  roundRect(g, x - 3, y - 3, w + 6, h + 6, r + 3, theme().accent);
  roundRect(g, x, y, w, h, r, theme().panneau);
}

// ---------------------------------------------------------------- elements
inline void panel(Pyxora& g, float x, float y, float w, float h, const std::string& titre) {
  const Theme& t = theme();
  roundRect(g, x + 4, y + 10, w, h, 18, rgb(0, 0, 0, 70));
  roundRect(g, x, y, w, h, 18, rgb(52, 60, 88));
  roundRect(g, x + 1, y + 1, w - 2, h - 2, 17, t.panneau);
  g.text(x + 20, y + 16, titre, t.texte, 3);
}

inline bool button(Pyxora& g, const std::string& label, float x, float y, float w = 160, float h = 48) {
  const Theme& t = theme();
  bool vol = enFocus(g);
  if (vol) cadre(g, x - 6, y - 6, w + 12, h + 12, 18);
  Rect r{x, y, w, h};
  bool sur = r.contains(g.mouseX(), g.mouseY());
  bool down = (sur && g.mouseDown()) || (vol && g.key(Key::VolUp));
  Canvas& cv = *g.canvas();
  float rd = std::min(14.f, h * 0.45f);
  if (!down) cv.roundRectAA(x, y + 2.5f, w, h, rd, rgb(0, 0, 0, 75));
  Color base = down ? rgb(68, 114, 228) : (sur ? rgb(66, 78, 112) : t.creux);
  Color edge = down ? rgb(150, 190, 255) : (sur ? rgb(108, 124, 164) : rgb(78, 88, 120));
  cv.roundRectAA(x, y, w, h, rd, edge);
  cv.roundRectAA(x + 1.f, y + 1.f, w - 2.f, h - 2.f, std::max(2.f, rd - 1.f), base);
  if (!down)
    cv.roundRectAA(x + 3.f, y + 1.5f, w - 6.f, std::min(9.f, h * 0.36f), std::max(2.f, rd - 2.f),
                   rgb(255, 255, 255, 16));
  const int sc = 2;
  float tw = g.textWidth(label, sc);
  g.text(x + (w - tw) * 0.5f, y + (h - 7.f * sc) * 0.5f + (down ? 1.f : 0.f), label,
         down ? rgb(255, 255, 255) : t.texte, sc);
  if (vol) fleche(g, x + w - 26, y + h - 20);
  return (sur && g.click()) || (vol && focus().valide);
}

inline bool toggle(Pyxora& g, const std::string& label, bool& v, float x, float y, float w = 280) {
  const Theme& t = theme();
  bool vol = enFocus(g);
  if (vol) cadre(g, x - 12, y - 8, w + 24, 48, 14);
  bool change = (Rect{x - 12, y - 8, w + 24, 48}.contains(g.mouseX(), g.mouseY()) && g.click()) || (vol && focus().valide);
  if (change) v = !v;
  g.text(x, y + 9, label, t.texte, 2);
  roundRect(g, x + w - 65, y - 1, 66, 34, 17, v ? rgb(140, 178, 255) : rgb(74, 82, 108));
  roundRect(g, x + w - 64, y, 64, 32, 16, v ? t.accent : t.creux);
  Canvas& cv = *g.canvas();
  float kx = v ? x + w - 16 : x + w - 48;
  cv.circleAA(kx, y + 16, 12.5f, rgb(0, 0, 0, 70));
  cv.circleAA(kx, y + 16, 12, t.texte);
  if (vol) fleche(g, x + w - 30, y + 20);
  return change;
}

// Curseur : glisse le doigt. Volume : valider = regler, puis Vol+/Vol- = +/- 5 %.
inline bool slider(Pyxora& g, const std::string& label, float& v, float lo, float hi, float x, float y, float w = 280) {
  static const float* actif = nullptr;
  const Theme& t = theme();
  bool vol = enFocus(g);
  Focus& f = focus();
  if (vol) cadre(g, x - 18, y - 10, w + 36, 76, 16);
  const float rail = y + 40;
  float mx = g.mouseX();
  if (g.click() && Rect{x - 20, y, w + 40, 64}.contains(mx, g.mouseY())) actif = &v;
  if (!g.mouseDown()) actif = nullptr;
  bool change = false;
  if (actif == &v) {
    float nv = lo + (hi - lo) * std::clamp((mx - x) / w, 0.f, 1.f);
    change = nv != v;
    v = nv;
  }
  if (vol && f.valide) f.reglage = true;
  if (vol && f.reglage && f.dir != 0) {
    v = std::clamp(v + f.dir * (hi - lo) / 20.f, lo, hi);
    change = true;
  }
  float p = (hi > lo) ? (v - lo) / (hi - lo) : 0.f;
  g.text(x, y, label, t.texte, 2);
  std::string val = std::to_string(int(v + 0.5f));
  g.text(x + w - g.textWidth(val, 2), y, val, t.discret, 2);
  roundRect(g, x, rail - 4, w, 8, 4, rgb(34, 38, 56));
  roundRect(g, x + 1, rail - 3, w - 2, 6, 3, t.creux);
  if (p > 0) roundRect(g, x, rail - 4, std::max(8.f, w * p), 8, 4, t.accent);
  float kr = (actif == &v || (vol && f.reglage)) ? 15.f : 12.f;
  g.canvas()->circleAA(x + w * p, rail + 1.5f, kr, rgb(0, 0, 0, 70));
  g.canvas()->circleAA(x + w * p, rail, kr, (vol && f.reglage) ? t.accent : t.texte);
  if (vol) fleche(g, x + w * p + 8, rail + 8);
  return change;
}

}  // namespace pyx
