// Interface Pyxora : panneaux, boutons, curseurs tactiles. Un seul en-tete.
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

inline void panel(Pyxora& g, float x, float y, float w, float h, const std::string& titre) {
  const Theme& t = theme();
  roundRect(g, x + 4, y + 6, w, h, 18, rgb(5, 6, 9));
  roundRect(g, x, y, w, h, 18, t.panneau);
  g.text(x + 20, y + 16, titre, t.texte, 3);
}

inline bool button(Pyxora& g, const std::string& label, float x, float y, float w = 160, float h = 48) {
  const Theme& t = theme();
  Rect r{x, y, w, h};
  bool sur = r.contains(g.mouseX(), g.mouseY());
  roundRect(g, x, y, w, h, 14, (sur && g.mouseDown()) ? t.accent : t.creux);
  float tw = 12.f * label.size();
  g.text(x + (w - tw) / 2, y + h / 2 - 7, label, t.texte, 2);
  return sur && g.click();
}

// Curseur : glisse le doigt, la valeur suit. Renvoie true si elle a change.
inline bool slider(Pyxora& g, const std::string& label, float& v, float lo, float hi, float x, float y, float w = 280) {
  static const float* actif = nullptr;
  const Theme& t = theme();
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
  float p = (hi > lo) ? (v - lo) / (hi - lo) : 0.f;
  g.text(x, y, label, t.texte, 2);
  std::string val = std::to_string(int(v + 0.5f));
  g.text(x + w - 12.f * val.size(), y, val, t.discret, 2);
  roundRect(g, x, rail - 4, w, 8, 4, t.creux);
  if (p > 0) roundRect(g, x, rail - 4, std::max(8.f, w * p), 8, 4, t.accent);
  g.circle(x + w * p, rail, actif == &v ? 15 : 12, t.texte);
  return change;
}

}  // namespace pyx
