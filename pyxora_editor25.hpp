// Copyright (c) 2026 VIRTIX STUDIO. Tous droits réservés.
// Panneau d'édition 2.5D réutilisable : palette de tuiles, objets, hauteur,
// historique d'annulation et viewport isométrique cliquable.
#pragma once
#include <algorithm>
#include <cmath>
#include <string>
#include <vector>

#include "pyxora25.hpp"
#include "pyxora_ui.hpp"

namespace pyx {
namespace ed25 {

constexpr float PANEL_Y = 44.f;
constexpr float VIEW_X = 186.f, VIEW_Y = 48.f, VIEW_W = 520.f, VIEW_H = 462.f;
constexpr int TILE_KINDS = 5, OBJ_TYPES = 5, ERASER = 10;

inline void panelBox(Pyxora& g, float x, float y, float w, float h, const std::string& title) {
  roundRect(g, x + 3, y + 5, w, h, 12, rgb(5, 6, 9));
  roundRect(g, x, y, w, h, 12, theme().panneau);
  g.text(x + 16, y + 10, title, theme().texte, 2);
}

inline bool focusBox(Pyxora& g, const Rect& r, bool selected) {
  bool vol = enFocus(g);
  if (selected) {
    Color c = theme().texte;
    g.rect(r.x - 2, r.y - 2, r.w + 4, 2, c);
    g.rect(r.x - 2, r.y + r.h, r.w + 4, 2, c);
    g.rect(r.x - 2, r.y - 2, 2, r.h + 4, c);
    g.rect(r.x + r.w, r.y - 2, 2, r.h + 4, c);
  }
  if (vol) {
    Color c = theme().accent;
    int b = selected ? 4 : 2;
    g.rect(r.x - b, r.y - b, r.w + 2 * b, 2, c);
    g.rect(r.x - b, r.y + r.h + b - 2, r.w + 2 * b, 2, c);
    g.rect(r.x - b, r.y - b, 2, r.h + 2 * b, c);
    g.rect(r.x + r.w + b - 2, r.y - b, 2, r.h + 2 * b, c);
    fleche(g, r.x + r.w - 14, r.y + r.h - 16);
  }
  return vol;
}

inline std::string shortName(const std::string& s, size_t maxChars) {
  if (s.size() <= maxChars) return s;
  return s.substr(0, maxChars);
}

struct Editor25 {
  g25::Scene scene;
  int tool = 0;       // 0..4 tuiles, 5..9 objets, 10 gomme objet
  int brushH = 0;
  int hoverC = -1, hoverR = -1;
  std::string status;
  float statusT = 0;
  std::vector<g25::Scene> undo;
  g25::View25 view;
  float anim = 0;
  bool strokeLeft = false, strokeRight = false;

  Editor25() { scene = g25::makeStarterScene(); }

  void setStatus(const std::string& s, float t = 2.4f) {
    status = s;
    statusT = t;
  }

  void setScene(const g25::Scene& s) {
    scene = s;
    undo.clear();
    strokeLeft = strokeRight = false;
    hoverC = hoverR = -1;
  }

  void resetStarter() {
    setScene(g25::makeStarterScene());
    tool = 0;
    brushH = 0;
    setStatus("NOUVEAU NIVEAU");
  }

  void pushUndo() {
    undo.push_back(scene);
    if (undo.size() > 24) undo.erase(undo.begin());
  }

  bool undoLast() {
    if (undo.empty()) {
      setStatus("RIEN A ANNULER");
      return false;
    }
    scene = undo.back();
    undo.pop_back();
    setStatus("ANNULE");
    return true;
  }

  bool eraseObjectsAt(int c, int r, bool withUndo) {
    if (!scene.inside(c, r)) return false;
    bool any = false;
    for (const auto& o : scene.objs)
      if (int(std::floor(o.x)) == c && int(std::floor(o.y)) == r) { any = true; break; }
    if (!any) return false;
    if (withUndo) pushUndo();
    auto& v = scene.objs;
    v.erase(std::remove_if(v.begin(), v.end(), [&](const g25::Scene::Obj& o) {
              return int(std::floor(o.x)) == c && int(std::floor(o.y)) == r;
            }), v.end());
    setStatus("OBJET EFFACE");
    return true;
  }

  bool placeObject(int type, int c, int r, bool withUndo) {
    if (!scene.inside(c, r)) return false;
    float x = c + 0.5f, y = r + 0.5f;
    if (type != g25::Spawn && type != g25::Goal) {
      for (const auto& o : scene.objs)
        if (o.type == type && std::fabs(o.x - x) < 0.25f && std::fabs(o.y - y) < 0.25f) return false;
    }
    if (withUndo) pushUndo();
    if (type == g25::Spawn || type == g25::Goal) {
      auto& v = scene.objs;
      v.erase(std::remove_if(v.begin(), v.end(), [&](const g25::Scene::Obj& o) {
                return o.type == type;
              }), v.end());
    }
    scene.addObj(type, x, y);
    setStatus(std::string(g25::objName(type)) + " PLACE");
    return true;
  }

  void update(Pyxora& g) {
    const float dt = g.dt();
    anim += dt;
    if (statusT > 0) statusT -= dt;
    if (scene.cols < 1 || scene.rows < 1 || scene.tile.size() != size_t(scene.cols) * scene.rows) {
      scene = g25::makeStarterScene();
      undo.clear();
    }
    view = g25::viewInRect(scene, VIEW_X, VIEW_Y, VIEW_W, VIEW_H, 10.f);
    const float mx = g.mouseX(), my = g.mouseY();
    bool inView = mx >= VIEW_X && mx <= VIEW_X + VIEW_W && my >= VIEW_Y && my <= VIEW_Y + VIEW_H;
    if (inView && g25::pickCell(scene, view, mx, my, hoverC, hoverR)) {
      // Case survolee.
    } else {
      hoverC = hoverR = -1;
    }
    bool leftDown = g.mouseDown(0);
    bool rightDown = g.mouseDown(2);
    if (!leftDown) strokeLeft = false;
    if (!rightDown) strokeRight = false;
    if (hoverC >= 0) {
      if (leftDown) {
        if (tool >= 0 && tool < TILE_KINDS) {
          int h = (tool == g25::Water || tool == g25::Lava) ? 0 : brushH;
          if (scene.kindAt(hoverC, hoverR) != tool || scene.heightAt(hoverC, hoverR) != h) {
            if (!strokeLeft) { strokeLeft = true; pushUndo(); }
            scene.setTile(hoverC, hoverR, tool, h);
          }
        } else if (tool >= 5 && tool < 5 + OBJ_TYPES) {
          if (g.click()) {
            strokeLeft = true;
            placeObject(tool - 5, hoverC, hoverR, true);
          }
        } else if (tool == ERASER) {
          if (g.click()) {
            strokeLeft = true;
            eraseObjectsAt(hoverC, hoverR, true);
          }
        }
      }
      if (rightDown && !strokeRight) {
        strokeRight = true;
        eraseObjectsAt(hoverC, hoverR, true);
      }
    }

    // ---------------------------------------------------------- viewport
    roundRect(g, 183, 49, 532, 490, 12, rgb(5, 6, 9));
    roundRect(g, 180, 44, 532, 488, 12, rgb(19, 23, 36));
    Color skyTop = rgb(34, 48, 76), skyBot = rgb(14, 18, 30);
    for (int i = 0; i < 20; ++i) {
      float t = float(i) / 19.f;
      Color c;
      c.r = uint8_t(skyTop.r + (skyBot.r - skyTop.r) * t);
      c.g = uint8_t(skyTop.g + (skyBot.g - skyTop.g) * t);
      c.b = uint8_t(skyTop.b + (skyBot.b - skyTop.b) * t);
      g.rect(186, 50 + i * 23, 520, 24, c);
    }
    g25::drawEditorScene(g, scene, view, anim, hoverC, hoverR);
    g.textCentered(VIEW_X + VIEW_W * 0.5f, 516, "CLIC: PEINDRE  DROIT: EFFACER", rgb(150, 158, 178), 1);
    if (statusT > 0) g.text(196, 58, status, colors::yellow, 2);

    // -------------------------------------------------------- panneau tuiles
    panelBox(g, 8, PANEL_Y, 164, 488, "TUILES");
    for (int i = 0; i < TILE_KINDS; ++i) {
      Rect r{14, 84 + i * 36.f, 152, 32};
      bool sel = tool == i;
      bool hov = r.contains(mx, my);
      roundRect(g, r.x, r.y, r.w, r.h, 6,
                sel ? theme().accent : hov ? rgb(44, 48, 68) : rgb(35, 38, 54));
      Color top = g25::tileTopColor(i);
      g.rect(r.x + 7, r.y + 6, 20, 20, g25::shade(top, 0.7f));
      g.rect(r.x + 7, r.y + 6, 20, 11, top);
      g.text(r.x + 38, r.y + 9, g25::tileName(i), theme().texte, 2);
      bool vol = focusBox(g, r, sel);
      if ((hov && g.click()) || (vol && focus().valide)) {
        tool = i;
        setStatus(std::string("TUILE ") + g25::tileName(i));
      }
    }
    g.text(18, 274, "HAUTEUR", theme().discret, 2);
    if (button(g, "BAS", 14, 298, 70, 30)) brushH = std::max(0, brushH - 1);
    if (button(g, "HAUT", 94, 298, 70, 30)) brushH = std::min(g25::MAX_H, brushH + 1);
    g.text(18, 338, "H = " + std::to_string(brushH), theme().texte, 2);
    g.text(18, 366, "EAU ET LAVE", theme().discret, 1);
    g.text(18, 380, "RESTENT H = 0", theme().discret, 1);
    g.text(18, 416, "ALT 0 A 6", theme().discret, 1);
    g.text(18, 440, "MONTER = +1", theme().discret, 1);
    if (button(g, "NOUVEAU", 14, 488, 152, 32)) resetStarter();

    // -------------------------------------------------------- panneau objets
    panelBox(g, 720, PANEL_Y, 232, 488, "OBJETS");
    for (int i = 0; i < OBJ_TYPES; ++i) {
      Rect r{728, 84 + i * 36.f, 216, 32};
      bool sel = tool == 5 + i;
      bool hov = r.contains(mx, my);
      roundRect(g, r.x, r.y, r.w, r.h, 6,
                sel ? theme().accent : hov ? rgb(44, 48, 68) : rgb(35, 38, 54));
      g.rect(r.x + 8, r.y + 6, 20, 20, g25::shade(g25::objColor(i), 0.62f));
      g.rect(r.x + 11, r.y + 9, 14, 14, g25::objColor(i));
      g.text(r.x + 42, r.y + 9, g25::objName(i), theme().texte, 2);
      bool vol = focusBox(g, r, sel);
      if ((hov && g.click()) || (vol && focus().valide)) {
        tool = 5 + i;
        setStatus(std::string("OBJET ") + g25::objName(i));
      }
    }
    if (button(g, "GOMME", 728, 272, 104, 30)) {
      tool = ERASER;
      setStatus("GOMME OBJET");
    }
    if (button(g, "ANNULER", 838, 272, 106, 30)) undoLast();
    if (tool == ERASER) g.rect(728, 304, 104, 2, theme().accent);

    std::string toolLabel = tool < TILE_KINDS ? g25::tileName(tool)
                           : tool < 5 + OBJ_TYPES ? g25::objName(tool - 5)
                                                  : "EFFACER";
    g.text(736, 320, "OUTIL " + toolLabel, theme().discret, 2);
    g.text(736, 350, shortName(scene.name, 16), theme().texte, 2);
    if (hoverC >= 0)
      g.text(736, 376, "CASE " + std::to_string(hoverC) + "," + std::to_string(hoverR) +
                           " H" + std::to_string(scene.heightAt(hoverC, hoverR)), theme().discret, 2);
    else
      g.text(736, 376, "CASE --", theme().discret, 2);
    g.text(736, 400, "PIECES " + std::to_string(scene.count(g25::Coin)), theme().texte, 2);
    g.text(736, 422, "SLIMES " + std::to_string(scene.count(g25::Slime)), theme().texte, 2);
    g.text(736, 444, "CAISSES " + std::to_string(scene.count(g25::Crate)), theme().texte, 2);
    g.text(736, 466, "DEPART " + std::string(scene.count(g25::Spawn) > 0 ? "OUI" : "NON"), theme().texte, 2);
    g.text(736, 494, "CLIC GAUCHE: POSER", theme().discret, 1);
    g.text(736, 510, "CLIC DROIT: EFFACER", theme().discret, 1);
  }
};

}  // namespace ed25
}  // namespace pyx
