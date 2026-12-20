// Interface Pyxora : panneaux, boutons, curseurs, interrupteurs.
// Tactile + "curseur volume" : Vol+/Vol- parcourent les elements (appui court),
// appui long Vol+ = valider. Sur un curseur : valider = regler, puis Vol+/Vol- = +/-.
#pragma once
#include "pyxora.hpp"
namespace pyx {

struct Theme { Color fond, panneau, creux, accent, texte, discret; };
inline Theme& theme() {
  static Theme t{rgb(10, 11, 16), rgb(30, 33, 46), rgb(52, 57, 78), rgb(96, 148, 255), rgb(236, 239, 246), rgb(140, 147, 168)};
  return t;
}

inline void roundRect(Pyxora& g, float x, float y, float w, float h, float r, Color c) {
  r = std::min(r, std::min(w, h) / 2);
  g.rect(x + r, y, w - 2 * r, h, c);
  g.rect(x, y + r, w, h - 2 * r, c);
  g.circle(x + r, y + r, r, c);
  g.circle(x + w - r - 1, y + r, r, c);
  g.circle(x + r, y + h - r - 1, r, c);
  g.circle(x + w - r - 1, y + h - r - 1, r, c);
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

inline void fleche(Pyxora& g, float x, float y) {  // pointeur de souris
  static const char* art[] = {
      "k.........", "kk........", "kwk.......", "kwwk......",
      "kwwwk.....", "kwwwwk....", "kwwwwwk...", "kwwwwwwk..",
      "kwwwwwwwk.", "kwwwwwwwwk", "kwwwwwkkkk", "kwwkwwk...",
      "kwk.kwwk..", "kk..kwwk..", "k....kwwk.", ".....kwwk.",
      "......kk..",
  };
  for (int j = 0; j < 17; ++j)
    for (int i = 0; art[j][i]; ++i) {
      if (art[j][i] == 'k') g.rect(x + i, y + j, 1, 1, colors::black);
      else if (art[j][i] == 'w') g.rect(x + i, y + j, 1, 1, colors::white);
    }
}

inline void cadre(Pyxora& g, float x, float y, float w, float h, float r) {
  roundRect(g, x - 3, y - 3, w + 6, h + 6, r + 3, theme().accent);
  roundRect(g, x, y, w, h, r, theme().panneau);
}

// ---------------------------------------------------------------- elements
inline void panel(Pyxora& g, float x, float y, float w, float h, const std::string& titre) {
  const Theme& t = theme();
  roundRect(g, x + 4, y + 6, w, h, 18, rgb(5, 6, 9));
  roundRect(g, x, y, w, h, 18, t.panneau);
  g.text(x + 20, y + 16, titre, t.texte, 3);
}

inline bool button(Pyxora& g, const std::string& label, float x, float y, float w = 160, float h = 48) {
  const Theme& t = theme();
  bool vol = enFocus(g);
  if (vol) cadre(g, x - 6, y - 6, w + 12, h + 12, 18);
  Rect r{x, y, w, h};
  bool sur = r.contains(g.mouseX(), g.mouseY());
  roundRect(g, x, y, w, h, 14, ((sur && g.mouseDown()) || (vol && g.key(Key::VolUp))) ? t.accent : t.creux);
  g.text(x + (w - 12.f * label.size()) / 2, y + h / 2 - 7, label, t.texte, 2);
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
  roundRect(g, x + w - 64, y, 64, 32, 16, v ? t.accent : t.creux);
  g.circle(v ? x + w - 16 : x + w - 48, y + 16, 12, t.texte);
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
  g.text(x + w - 12.f * val.size(), y, val, t.discret, 2);
  roundRect(g, x, rail - 4, w, 8, 4, t.creux);
  if (p > 0) roundRect(g, x, rail - 4, std::max(8.f, w * p), 8, 4, t.accent);
  g.circle(x + w * p, rail, (actif == &v || (vol && f.reglage)) ? 15 : 12, (vol && f.reglage) ? t.accent : t.texte);
  if (vol) fleche(g, x + w * p + 8, rail + 8);
  return change;
}

}  // namespace pyx
