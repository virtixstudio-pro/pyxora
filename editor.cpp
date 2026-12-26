// Copyright (c) 2026 VIRTIX STUDIO. Tous droits réservés.
// Pyxora Studio : éditeur de sprites, éditeur de scène et mode jeu.
// Sprite 1 = joueur, sprites suivants = murs solides ou objets à collecter.
// Projet sauvegardé dans project.pyx (dossier de données de l'application).
#include <algorithm>
#include <cmath>
#include <sstream>
#include <string>
#include <vector>

#include "pyxora_editor25.hpp"
#include "pyxora_export.hpp"
#include "pyxora_gpx25_export.hpp"
#include "pyxora_ui.hpp"

using namespace pyx;

namespace {

constexpr int W = 960, H = 540;
constexpr int TOP = 38;
constexpr int GW = 16;                    // sprite 16x16
constexpr int COLS = 16, ROWS = 11;       // scène en cases
constexpr int CELL = 32;                  // une case = sprite x2
constexpr float SX = 190, SY = 88;        // scène dans l'éditeur
constexpr float SPX = 254, SPY = 88;      // grille de sprite
constexpr int SPRZ = 24;
constexpr float PLAYX = 224, PLAYY = 58;  // scène en mode jeu
const char PAL[] = "rgbyopcnmwkx.";        // '.' = gomme
constexpr int NPAL = 13;
constexpr size_t MAXSPR = 12;

struct Asset {
  std::string row[GW];
  Asset() { for (auto& r : row) r.assign(GW, '.'); }
};

struct Obj {
  int s = 0;
  float cx = 0, cy = 0;
  bool solid = false;
  Entity entity;
};

int cxOf(const Obj& o) { return int(std::lround(o.cx)); }
int cyOf(const Obj& o) { return int(std::lround(o.cy)); }

Obj makeObj(int s, int cx, int cy, bool solid, int speed = 150) {
  Obj o;
  o.s = s;
  o.cx = float(cx);
  o.cy = float(cy);
  o.solid = solid;
  if (s == 0) o.entity.prop("VITESSE", float(speed), 60, 320);
  return o;
}

Asset makeHero() {
  Asset a;
  for (int j = 2; j < 14; ++j)
    for (int i = 2; i < 14; ++i) a.row[j][i] = 'r';
  a.row[5][5] = a.row[5][10] = 'w';
  a.row[6][5] = a.row[6][10] = 'k';
  for (int i = 5; i < 11; ++i) a.row[10][i] = 'k';
  return a;
}

Asset makeWall() {
  Asset a;
  for (int j = 0; j < GW; ++j)
    for (int i = 0; i < GW; ++i)
      a.row[j][i] = (j % 8 == 7 || i % 8 == ((j / 8) % 2 ? 3 : 7)) ? 'k' : 'x';
  return a;
}

Asset makeCoin() {
  Asset a;
  for (int j = 0; j < GW; ++j)
    for (int i = 0; i < GW; ++i) {
      float dx = i - 7.5f, dy = j - 7.5f, d = dx * dx + dy * dy;
      if (d <= 34.f) a.row[j][i] = d <= 13.f ? 'w' : 'y';
    }
  return a;
}

std::string spriteName(const std::vector<Asset>& A, int i) {
  if (i == 0) return "JOUEUR";
  if (i == 1) return "MUR";
  if (i == 2 && A.size() > 2) return "PIECE";
  return "SPRITE " + std::to_string(i + 1);
}

void drawAsset(Pyxora& g, const Asset& a, float x, float y, int sc) {
  for (int j = 0; j < GW; ++j)
    for (int i = 0; i < GW; ++i) {
      Color c;
      if (artColor(a.row[j][i], c)) g.rect(x + i * sc, y + j * sc, float(sc), float(sc), c);
    }
}

void section(Pyxora& g, float x, float y, float w, float h, const std::string& title) {
  roundRect(g, x + 3, y + 6, w, h, 14, rgb(0, 0, 0, 65));
  roundRect(g, x, y, w, h, 14, rgb(50, 58, 86));
  roundRect(g, x + 1, y + 1, w - 2, h - 2, 13, theme().panneau);
  g.text(x + 16, y + 10, title, theme().texte, 2);
}

// Indicateur de focus volume ; renvoie true si l'élément est sélectionné par le curseur.
bool focusable(Pyxora& g, const Rect& r, bool selected, bool small = false) {
  bool vol = enFocus(g);
  if (selected)
    g.canvas()->roundRectStrokeAA(r.x - 2, r.y - 2, r.w + 4, r.h + 4, 9, 2.f, theme().texte);
  if (vol) {
    float b = selected ? 4.f : 2.f;
    g.canvas()->roundRectStrokeAA(r.x - b, r.y - b, r.w + 2 * b, r.h + 2 * b, 10, 2.f, theme().accent);
    fleche(g, r.x + r.w - (small ? 10.f : 14.f), r.y + r.h - 16);
  }
  return vol;
}

std::string serialize(const std::vector<Asset>& A, const std::vector<Obj>& O) {
  std::ostringstream o;
  o << "S " << A.size() << "\n";
  for (const auto& a : A)
    for (const auto& r : a.row) o << r << "\n";
  o << "O " << O.size() << "\n";
  for (const auto& b : O) {
    int speed = 150;
    if (const Prop* p = b.entity.findProp("VITESSE")) speed = int(std::lround(p->value));
    o << b.s << " " << cxOf(b) << " " << cyOf(b) << " " << (b.solid ? 1 : 0) << " " << speed << "\n";
  }
  return o.str();
}

bool parseProject(const std::string& text, std::vector<Asset>& A, std::vector<Obj>& O) {
  std::istringstream in(text);
  std::string tag;
  size_t n = 0, m = 0;
  if (!(in >> tag >> n) || tag != "S" || n == 0 || n > MAXSPR) return false;
  std::vector<Asset> a(n);
  for (auto& s : a)
    for (auto& r : s.row)
      if (!(in >> r) || r.size() != size_t(GW)) return false;
  if (!(in >> tag >> m) || tag != "O" || m > 100000) return false;
  std::string line;
  std::getline(in, line);
  std::vector<Obj> o;
  o.reserve(m);
  while (o.size() < m && std::getline(in, line)) {
    if (line.find_first_not_of(" \t\r") == std::string::npos) continue;
    std::istringstream ls(line);
    int s = 0, cx = 0, cy = 0, sol = 1, speed = 150;
    if (!(ls >> s >> cx >> cy)) return false;
    if (s < 0 || s >= int(n) || cx < 0 || cx >= COLS || cy < 0 || cy >= ROWS) return false;
    if (ls >> sol) {
      if (!(ls >> speed)) speed = 150;
    } else {
      sol = s != 0 ? 1 : 0;
    }
    Obj b = makeObj(s, cx, cy, sol != 0, speed);
    o.push_back(b);
  }
  if (o.size() != m) return false;
  A = a;
  O = o;
  return true;
}

bool saveProject(Pyxora& g, const std::vector<Asset>& A, const std::vector<Obj>& O) {
  return g.writeText(g.dataPath("project.pyx"), serialize(A, O));
}

bool loadProject(Pyxora& g, std::vector<Asset>& A, std::vector<Obj>& O) {
  std::string text = g.readText(g.dataPath("project.pyx"));
  if (text.empty()) return false;
  return parseProject(text, A, O);
}

void makeStarter(std::vector<Obj>& O) {
  O.clear();
  O.push_back(makeObj(0, 2, 2, false));
  for (int c = 0; c < COLS; ++c) {
    O.push_back(makeObj(1, c, 0, true));
    O.push_back(makeObj(1, c, ROWS - 1, true));
  }
  for (int r = 1; r < ROWS - 1; ++r) {
    O.push_back(makeObj(1, 0, r, true));
    O.push_back(makeObj(1, COLS - 1, r, true));
  }
  O.push_back(makeObj(1, 6, 3, true));
  O.push_back(makeObj(1, 6, 4, true));
  O.push_back(makeObj(1, 6, 5, true));
  O.push_back(makeObj(1, 9, 6, true));
  O.push_back(makeObj(1, 10, 6, true));
  O.push_back(makeObj(2, 4, 2, false));
  O.push_back(makeObj(2, 11, 2, false));
  O.push_back(makeObj(2, 12, 8, false));
  O.push_back(makeObj(2, 3, 8, false));
}

}  // namespace

int main() {
  Pyxora g("Pyxora Studio", W, H);
  std::vector<Asset> assets{makeHero(), makeWall(), makeCoin()};
  std::vector<Obj> objs;
  if (!loadProject(g, assets, objs)) {
    assets = {makeHero(), makeWall(), makeCoin()};
    makeStarter(objs);
  }

  int mode = 0;  // 0 = sprites, 1 = scène, 2 = jeu
  int color = 0, sel = 0, objSel = 0, assetScroll = 0, objScroll = 0;
  bool eraser = false;
  int playerIdx = -1, score = 0, totalCollect = 0;
  bool won = false;
  float px = 0, py = 0, statusT = 0;
  std::string status;
  std::vector<char> picked;
  Particles fx;
  Sound sPick = makeTone(660, 0.07f, 0.26f);
  Sound sWin = makeTone(880, 0.22f, 0.3f);
  std::vector<std::vector<Obj>> undo;
  int dragObj = -1;
  bool dragPushed = false, strokeDown = false;

  // Mode 2.5D : editeur isometrique partage et partie en cours.
  ed25::Editor25 ed;
  {
    std::string text = g.readText(g.dataPath("project25.gpx25"));
    g25::Scene loaded;
    if (!text.empty() && g25::parse(text, loaded)) ed.setScene(loaded);
  }
  g25::Game25 game25;
  bool importPending = false;
  Sound s25Jump = makeTone(520, 0.12f, 0.22f);
  Sound s25Slash = makeTone(260, 0.09f, 0.24f);
  Sound s25Dash = makeTone(180, 0.10f, 0.22f);
  Sound s25Hit = makeTone(110, 0.16f, 0.26f);
  Sound s25Enemy = makeTone(330, 0.12f, 0.24f);
  Sound s25Crate = makeTone(150, 0.10f, 0.24f);
  Sound s25Lose = makeTone(130, 0.35f, 0.30f);

  auto setStatus = [&](const std::string& s, float t = 2.2f) {
    status = s;
    statusT = t;
  };
  auto selectPlayer = [&]() {
    objSel = objs.empty() ? -1 : 0;
    for (size_t i = 0; i < objs.size(); ++i)
      if (objs[i].s == 0) { objSel = int(i); break; }
  };
  auto pushUndo = [&]() {
    undo.push_back(objs);
    if (undo.size() > 32) undo.erase(undo.begin());
  };
  selectPlayer();

  return g.run([&](Pyxora& g) {
    const float mx = g.mouseX(), my = g.mouseY();
    const float dt = g.dt();
    vgradient(g, 0, 0, W, H, rgb(16, 19, 33), rgb(9, 11, 20));

    if (sel < 0 || sel >= int(assets.size())) sel = 0;
    if (objSel >= int(objs.size())) objSel = int(objs.size()) - 1;
    if (statusT > 0) statusT -= dt;
    if (importPending) {
      std::string text;
      int r = g.pollImport(text);
      if (r == 1) {
        g25::Scene loaded;
        if (g25::parse(text, loaded)) { ed.setScene(loaded); ed.setStatus("IMPORTE!", 3.f); }
        else ed.setStatus("FICHIER INVALIDE", 3.f);
        importPending = false;
      } else if (r < 0) {
        ed.setStatus("IMPORT ANNULE", 2.5f);
        importPending = false;
      }
    }
    if (!g.mouseDown(0) && !g.mouseDown(2)) { dragObj = -1; dragPushed = false; strokeDown = false; }

    auto eraseAt = [&](int cx, int cy) {
      std::vector<Obj> kept;
      kept.reserve(objs.size());
      int newSel = objSel;
      bool removed = false;
      for (int i = 0; i < int(objs.size()); ++i) {
        if (cxOf(objs[size_t(i)]) == cx && cyOf(objs[size_t(i)]) == cy) {
          removed = true;
          if (i == objSel) newSel = -1;
          else if (i < objSel) --newSel;
        } else {
          kept.push_back(std::move(objs[size_t(i)]));
        }
      }
      if (removed) {
        objs.swap(kept);
        objSel = newSel;
      }
    };

    // ---------------------------------------------------------- barre du haut
    vgradient(g, 0, 0, W, TOP, rgb(24, 28, 46), rgb(16, 19, 32));
    g.rect(0, TOP - 1, W, 1, rgb(58, 68, 100));
    g.canvas()->circleAA(8.f, 19.f, 5.f, theme().accent);
    g.text(22, 12, "PYXORA STUDIO", theme().texte, 2);

    if (mode != 2 && mode != 4) {
      if (button(g, "SPRITES", 200, 4, 82, 30)) { mode = 0; ed.strokeLeft = ed.strokeRight = false; }
      if (button(g, "SCENE", 288, 4, 66, 30)) mode = 1;
      if (button(g, "3D", 360, 4, 54, 30)) mode = 3;
      if (mode == 3) {
        if (button(g, "JOUER", 420, 4, 64, 30)) {
          game25.reset(ed.scene);
          mode = 4;
        }
        if (button(g, "SAUVER", 490, 4, 74, 30)) {
          if (g.writeText(g.dataPath("project25.gpx25"), g25::serialize(ed.scene))) ed.setStatus("SAUVE!");
          else ed.setStatus("ERREUR SAUVE", 3.f);
        }
        if (button(g, "CHARGER", 570, 4, 88, 30)) {
          std::string text = g.readText(g.dataPath("project25.gpx25"));
          g25::Scene loaded;
          if (!text.empty() && g25::parse(text, loaded)) { ed.setScene(loaded); ed.setStatus("CHARGE!"); }
          else ed.setStatus("AUCUN PROJET 25", 3.f);
        }
        if (button(g, "EXPORT", 664, 4, 76, 30)) {
          if (g.writeExportText("niveau.gpx25", g25::serialize(ed.scene))) ed.setStatus("GPX25 EXPORTE", 3.f);
          else ed.setStatus("ERREUR EXPORT", 3.f);
        }
        if (button(g, "IMPORT", 746, 4, 80, 30)) {
          if (g.requestImport()) {
            importPending = true;
            ed.setStatus("CHOISIR UN FICHIER", 5.f);
          } else {
            std::string text = g.readText("import.gpx25");
            g25::Scene loaded;
            if (!text.empty() && g25::parse(text, loaded)) { ed.setScene(loaded); ed.setStatus("IMPORTE!"); }
            else ed.setStatus("IMPORT INDISPONIBLE", 3.f);
          }
        }
        if (button(g, "EXPORT GPX", 832, 4, 120, 30)) {
          std::vector<uint8_t> gpxBytes;
          std::string why;
          if (g25::exportGpxGame(ed.scene, gpxBytes, &why)) {
            bool ok1 = g.writeExport("export.gpxg", gpxBytes);
            bool ok2 = g.writeExport("export.xv", g25::wrapXv(gpxBytes));
            if (ok1 && ok2) ed.setStatus("JEU GPX EXPORTE", 3.f);
            else ed.setStatus("ERREUR EXPORT", 3.f);
          } else {
            ed.setStatus("EXPORT: " + why, 3.f);
          }
        }
      } else {
        if (button(g, "JOUER", 420, 4, 64, 30)) {
          int p = -1;
          for (size_t i = 0; i < objs.size(); ++i)
            if (objs[i].s == 0) { p = int(i); break; }
          if (p < 0) {
            setStatus("PLACEZ LE JOUEUR");
          } else {
            playerIdx = p;
            px = float(cxOf(objs[size_t(p)]) * CELL);
            py = float(cyOf(objs[size_t(p)]) * CELL);
            picked.assign(objs.size(), 0);
            score = 0;
            totalCollect = 0;
            for (size_t i = 0; i < objs.size(); ++i)
              if (int(i) != p && !objs[i].solid) ++totalCollect;
            won = false;
            fx.clear();
            mode = 2;
          }
        }
        if (button(g, "SAUVER", 490, 4, 74, 30)) {
          if (saveProject(g, assets, objs)) setStatus("SAUVE!");
          else setStatus("ERREUR SAUVE");
        }
        if (button(g, "CHARGER", 570, 4, 88, 30)) {
          std::vector<Asset> na;
          std::vector<Obj> no;
          if (loadProject(g, na, no)) {
            assets = std::move(na);
            objs = std::move(no);
            sel = 0;
            eraser = false;
            assetScroll = objScroll = 0;
            undo.clear();
            dragObj = -1;
            selectPlayer();
            setStatus("CHARGE!");
          } else {
            setStatus("AUCUN PROJET");
          }
        }
        if (button(g, "GPX", 664, 4, 52, 30)) {
          std::vector<uint8_t> data = pyx::exp::exportGpx(serialize(assets, objs));
          if (data.empty()) setStatus("PROJET SANS JOUEUR", 3);
          else if (g.writeExport("export.gpxg", data)) setStatus("GPX EXPORTE");
          else setStatus("ERREUR EXPORT", 3);
        }
        if (button(g, "PSP", 722, 4, 52, 30)) {
          std::vector<uint8_t> data = pyx::exp::exportPbp(serialize(assets, objs));
          if (data.empty()) setStatus("PROJET SANS JOUEUR", 3);
          else if (g.writeExport("EBOOT.PBP", data)) setStatus("PSP EXPORTE");
          else setStatus("ERREUR EXPORT", 3);
        }
        if (button(g, "APK", 780, 4, 52, 30)) {
          std::string text = serialize(assets, objs);
          pyx::exp::Project check;
          if (!pyx::exp::parseProject(text, check)) {
            setStatus("PROJET SANS JOUEUR", 3);
          } else {
            bool ok1 = g.writeExportText("game.pyx", text);
            bool ok2 = g.writeExportText("export_apk.sh", pyx::exp::exportApkScript());
            bool ok3 = g.writeExportText("LISEZMOI_APK.txt", pyx::exp::exportApkReadme());
            if (ok1 && ok2 && ok3) setStatus("KIT APK EXPORTE", 3);
            else setStatus("ERREUR EXPORT", 3);
          }
        }
        if (statusT > 0) g.text(840, 13, status, colors::yellow, 1);
      }
    } else if (mode == 2) {
      if (button(g, "STOP", 400, 4, 64, 30)) {
        mode = 1;
        g.touchControls(false);
      }
      g.text(474, 14, "FLECHES / CROIX", theme().discret, 1);
      if (totalCollect > 0)
        g.text(744, 12, "OBJETS " + std::to_string(score) + "/" + std::to_string(totalCollect),
               theme().texte, 2);
    } else if (mode == 4) {
      if (button(g, "STOP", 400, 4, 64, 30)) {
        mode = 3;
        g.touchPad(false);
      }
      g.text(474, 14, "A/B/Z + JOYSTICK", theme().discret, 1);
      g.text(580, 12, "PIECES " + std::to_string(game25.coinsGot) + "/" + std::to_string(game25.coinsTotal),
             colors::yellow, 2);
      g.text(724, 12, "VIES " + std::to_string(game25.hearts) + "/3", rgb(244, 108, 98), 2);
      g.text(808, 12, "SCORE " + std::to_string(game25.score), theme().texte, 2);
    }

    // ------------------------------------------------------ navigateur contenu
    if (mode < 2) {
      section(g, 8, 44, 164, 488, "CONTENU");
      const int visibleAssets = 11;
      if (sel < assetScroll) assetScroll = sel;
      if (sel >= assetScroll + visibleAssets) assetScroll = sel - visibleAssets + 1;
      assetScroll = std::clamp(assetScroll, 0, std::max(0, int(assets.size()) - visibleAssets));
      for (int r = 0; r < visibleAssets; ++r) {
        int idx = assetScroll + r;
        if (idx >= int(assets.size())) break;
        Rect rr{12, float(76 + r * 34), 152, 32};
        bool hov = rr.contains(mx, my);
        roundRect(g, rr.x, rr.y, rr.w, rr.h, 6,
                  idx == sel ? theme().accent : hov ? rgb(44, 48, 68) : rgb(35, 38, 54));
        drawAsset(g, assets[size_t(idx)], rr.x + 2, rr.y, 2);
        g.text(rr.x + 38, rr.y + 9, spriteName(assets, idx), theme().texte, 2);
        bool vol = focusable(g, rr, idx == sel);
        if ((hov && g.click()) || (vol && focus().valide)) sel = idx;
      }
      if (mode == 0) {
        if (button(g, "NOUVEAU", 14, 474, 152, 32)) {
          if (assets.size() < MAXSPR) {
            assets.push_back(Asset());
            sel = int(assets.size()) - 1;
            setStatus("SPRITE CREE");
          } else {
            setStatus("MAX 12 SPRITES");
          }
        }
      } else {
        toggle(g, "GOMME", eraser, 16, 476, 148);
      }
    }

    if (mode == 3) ed.update(g);

    // ---------------------------------------------------- éditeur de sprites
    if (mode == 0) {
      section(g, 720, 44, 232, 488, "COULEURS");
      for (int i = 0; i < NPAL; ++i) {
        int c = i % 4, r = i / 4;
        Rect sw{740.f + c * 48.f, 78.f + r * 44.f, 34, 34};
        Color col;
        bool has = artColor(PAL[i], col);
        bool hov = sw.contains(mx, my);
        roundRect(g, sw.x, sw.y, sw.w, sw.h, 8, has ? col : rgb(60, 60, 74));
        if (has) g.canvas()->roundRectStrokeAA(sw.x, sw.y, sw.w, sw.h, 8, 1.5f, rgb(255, 255, 255, 45));
        if (!has) g.text(sw.x + 10, sw.y + 10, "X", theme().texte, 2);
        if (hov && !has) roundRect(g, sw.x, sw.y, sw.w, sw.h, 8, rgb(255, 255, 255, 35));
        bool vol = focusable(g, sw, i == color, true);
        if ((hov && g.click()) || (vol && focus().valide)) color = i;
      }
      g.text(740, 258, "APERCU", theme().discret, 1);
      drawAsset(g, assets[size_t(sel)], 740, 276, 5);
      drawAsset(g, assets[size_t(sel)], 856, 286, 4);
      g.text(740, 372, spriteName(assets, sel), theme().texte, 2);
      g.text(740, 404, "X = GOMME", theme().discret, 1);
      g.text(740, 424, "1 JOUEUR / 2 MUR / 3 PIECE", theme().discret, 1);
      g.text(740, 452, "GLISSEZ POUR DESSINER", theme().discret, 1);

      section(g, 180, 44, 532, 488, "VIEWPORT");
      const float gx = SPX, gy = SPY;
      Asset& a = assets[size_t(sel)];
      g.rect(gx, gy, float(GW * SPRZ), float(GW * SPRZ), rgb(14, 15, 24));
      for (int j = 0; j < GW; ++j)
        for (int i = 0; i < GW; ++i) {
          Color c;
          if (artColor(a.row[j][i], c)) g.rect(gx + i * SPRZ, gy + j * SPRZ, float(SPRZ), float(SPRZ), c);
        }
      for (int k = 0; k <= GW; ++k) {
        g.line(gx + k * SPRZ, gy, gx + k * SPRZ, gy + GW * SPRZ, rgb(40, 44, 64));
        g.line(gx, gy + k * SPRZ, gx + GW * SPRZ, gy + k * SPRZ, rgb(40, 44, 64));
      }
      Rect grid{gx, gy, float(GW * SPRZ), float(GW * SPRZ)};
      if (grid.contains(mx, my)) {
        int cx = int((mx - gx) / SPRZ), cy = int((my - gy) / SPRZ);
        cx = std::clamp(cx, 0, GW - 1);
        cy = std::clamp(cy, 0, GW - 1);
        g.rect(gx + cx * SPRZ, gy + cy * SPRZ, float(SPRZ), float(SPRZ), rgb(255, 255, 255, 70));
        if (g.mouseDown(0)) a.row[cy][cx] = PAL[color];
        else if (g.mouseDown(2)) a.row[cy][cx] = '.';
      }
      g.text(194, 486, "GLISSEZ POUR DESSINER", theme().discret, 2);
      g.text(194, 508, "CHOISISSEZ X POUR EFFACER", theme().discret, 2);
    }

    // ------------------------------------------------------ éditeur de scène
    if (mode == 1) {
      section(g, 180, 44, 532, 488, "VIEWPORT");
      g.rect(SX, SY, float(COLS * CELL), float(ROWS * CELL), rgb(16, 18, 30));
      for (int i = 0; i <= COLS; ++i)
        g.line(SX + i * CELL, SY, SX + i * CELL, SY + ROWS * CELL, rgb(28, 31, 48));
      for (int j = 0; j <= ROWS; ++j)
        g.line(SX, SY + j * CELL, SX + COLS * CELL, SY + j * CELL, rgb(28, 31, 48));

      Rect stage{SX, SY, float(COLS * CELL), float(ROWS * CELL)};
      if (stage.contains(mx, my)) {
        int cx = int((mx - SX) / CELL), cy = int((my - SY) / CELL);
        cx = std::clamp(cx, 0, COLS - 1);
        cy = std::clamp(cy, 0, ROWS - 1);
        if (g.mouseDown(2) || (eraser && g.mouseDown(0))) {
          if (!strokeDown) { pushUndo(); strokeDown = true; }
          dragObj = -1;
          eraseAt(cx, cy);
        } else if (g.click()) {
          int found = -1;
          for (int i = int(objs.size()) - 1; i >= 0; --i)
            if (cxOf(objs[size_t(i)]) == cx && cyOf(objs[size_t(i)]) == cy) { found = i; break; }
          if (found >= 0) {
            objSel = found;
            dragObj = found;
            dragPushed = false;
          } else {
            pushUndo();
            if (sel == 0) {
              objs.erase(std::remove_if(objs.begin(), objs.end(),
                                        [](const Obj& o) { return o.s == 0; }), objs.end());
              if (objSel >= int(objs.size())) objSel = int(objs.size()) - 1;
            }
            objs.push_back(makeObj(sel, cx, cy, sel != 0));
            objSel = int(objs.size()) - 1;
            dragObj = objSel;
            dragPushed = true;
          }
        } else if (dragObj >= 0 && dragObj < int(objs.size()) && g.mouseDown(0)) {
          Obj& d = objs[size_t(dragObj)];
          if (cxOf(d) != cx || cyOf(d) != cy) {
            if (!dragPushed) { pushUndo(); dragPushed = true; }
            d.cx = float(cx);
            d.cy = float(cy);
          }
        }
      }

      for (const auto& o : objs) {
        float x = SX + cxOf(o) * float(CELL), y = SY + cyOf(o) * float(CELL);
        drawAsset(g, assets[size_t(std::min(o.s, int(assets.size()) - 1))], x, y, 2);
        if (o.s != 0 && !o.solid) g.rect(x + CELL - 7, y + CELL - 7, 5, 5, colors::yellow);
      }
      if (stage.contains(mx, my)) {
        int cx = std::clamp(int((mx - SX) / CELL), 0, COLS - 1);
        int cy = std::clamp(int((my - SY) / CELL), 0, ROWS - 1);
        g.rect(SX + cx * CELL, SY + cy * CELL, float(CELL), float(CELL), rgb(255, 255, 255, 45));
      }
      if (objSel >= 0 && objSel < int(objs.size())) {
        const Obj& o = objs[size_t(objSel)];
        float x = SX + cxOf(o) * float(CELL), y = SY + cyOf(o) * float(CELL);
        Color c = theme().accent;
        g.rect(x, y, float(CELL), 2, c);
        g.rect(x, y + CELL - 2, float(CELL), 2, c);
        g.rect(x, y, 2, float(CELL), c);
        g.rect(x + CELL - 2, y, 2, float(CELL), c);
      }
      g.text(192, 448, "TAP: POSER / GLISSER: DEPLACER", theme().discret, 2);
      g.text(192, 472, "GOMME: EFFACER", theme().discret, 2);
      g.text(192, 496, "POINT JAUNE = A COLLECTIONNER", theme().discret, 2);

      // Hiérarchie
      section(g, 720, 44, 232, 196, "HIERARCHIE");
      const int visibleObjs = 7;
      if (objSel >= 0) {
        if (objSel < objScroll) objScroll = objSel;
        if (objSel >= objScroll + visibleObjs) objScroll = objSel - visibleObjs + 1;
      }
      objScroll = std::clamp(objScroll, 0, std::max(0, int(objs.size()) - visibleObjs));
      for (int r = 0; r < visibleObjs; ++r) {
        int idx = objScroll + r;
        if (idx >= int(objs.size())) break;
        Rect rr{728, float(76 + r * 18), 216, 16};
        bool hov = rr.contains(mx, my);
        roundRect(g, rr.x, rr.y, rr.w, rr.h, 8,
                  idx == objSel ? rgb(76, 120, 232) : hov ? rgb(50, 57, 84) : rgb(37, 42, 62));
        std::string lab = std::to_string(idx + 1) + " " + spriteName(assets, objs[size_t(idx)].s);
        g.text(rr.x + 6, rr.y + 1, lab, theme().texte, 2);
        bool vol = focusable(g, rr, idx == objSel);
        if ((hov && g.click()) || (vol && focus().valide)) objSel = idx;
      }
      if (button(g, "ANNULER", 728, 208, 216, 24)) {
        if (undo.empty()) {
          setStatus("RIEN A ANNULER");
        } else {
          objs = undo.back();
          undo.pop_back();
          if (objSel >= int(objs.size())) objSel = int(objs.size()) - 1;
          dragObj = -1;
          setStatus("ANNULE");
        }
      }

      // Détails
      section(g, 720, 250, 232, 282, "DETAILS");
      if (objSel >= 0 && objSel < int(objs.size())) {
        Obj& o = objs[size_t(objSel)];
        g.text(736, 288, std::to_string(objSel + 1) + " " + spriteName(assets, o.s), theme().texte, 2);
        slider(g, "POSITION X", o.cx, 0, COLS - 1, 738, 308, 196);
        o.cx = std::clamp(std::round(o.cx), 0.f, float(COLS - 1));
        slider(g, "POSITION Y", o.cy, 0, ROWS - 1, 738, 372, 196);
        o.cy = std::clamp(std::round(o.cy), 0.f, float(ROWS - 1));
        if (o.s == 0) {
          if (Prop* sp = o.entity.findProp("VITESSE")) {
            slider(g, "VITESSE", sp->value, sp->lo, sp->hi, 738, 436, 196);
            sp->value = std::round(sp->value);
          }
        } else {
          toggle(g, "SOLIDE", o.solid, 738, 446, 196);
        }
        if (button(g, "SUPPRIMER", 738, 502, 196, 26)) {
          pushUndo();
          objs.erase(objs.begin() + objSel);
          objSel = -1;
          dragObj = -1;
          setStatus("OBJET SUPPRIME");
        }
      } else {
        g.text(738, 296, "TOUCHEZ UN OBJET", theme().discret, 2);
        g.text(738, 320, "DANS LA SCENE", theme().discret, 2);
        g.text(738, 360, "OU PLACEZ-EN UN", theme().discret, 2);
        g.text(738, 384, "AVEC LE CONTENU", theme().discret, 2);
      }
    }

    // ------------------------------------------------------------- mode jeu
    if (mode == 2 && playerIdx >= 0 && playerIdx < int(objs.size())) {
      Obj& pl = objs[size_t(playerIdx)];
      float speed = 150;
      if (const Prop* p = pl.entity.findProp("VITESSE")) speed = p->value;
      float dx = g.axisX() * speed * dt, dy = g.axisY() * speed * dt;
      auto blocked = [&](float x, float y) {
        if (x < 0 || y < 0 || x > COLS * CELL - CELL || y > ROWS * CELL - CELL) return true;
        Rect me{x + 4, y + 4, float(CELL - 8), float(CELL - 8)};
        for (int i = 0; i < int(objs.size()); ++i) {
          if (i == playerIdx || !objs[size_t(i)].solid) continue;
          Rect r{float(cxOf(objs[size_t(i)]) * CELL), float(cyOf(objs[size_t(i)]) * CELL),
                 float(CELL), float(CELL)};
          if (me.hits(r)) return true;
        }
        return false;
      };
      if (!blocked(px + dx, py)) px += dx;
      if (!blocked(px, py + dy)) py += dy;

      if (!won) {
        Rect me{px + 4, py + 4, float(CELL - 8), float(CELL - 8)};
        for (int i = 0; i < int(objs.size()); ++i) {
          if (i == playerIdx || picked[size_t(i)] || objs[size_t(i)].solid) continue;
          Rect r{float(cxOf(objs[size_t(i)]) * CELL), float(cyOf(objs[size_t(i)]) * CELL),
                 float(CELL), float(CELL)};
          if (me.hits(r)) {
            picked[size_t(i)] = 1;
            ++score;
            fx.burst(r.x + 16, r.y + 16, 14, colors::yellow, 170, 0.6f, 4);
            g.play(sPick, 0.5f);
            if (totalCollect > 0 && score >= totalCollect) {
              won = true;
              g.play(sWin, 0.6f);
            }
          }
        }
      }

      g.rect(PLAYX - 4, PLAYY - 4, float(COLS * CELL) + 8, float(ROWS * CELL) + 8, rgb(28, 31, 44));
      g.rect(PLAYX, PLAYY, float(COLS * CELL), float(ROWS * CELL), rgb(16, 18, 30));
      for (int i = 0; i <= COLS; ++i)
        g.line(PLAYX + i * CELL, PLAYY, PLAYX + i * CELL, PLAYY + ROWS * CELL, rgb(28, 31, 48));
      for (int j = 0; j <= ROWS; ++j)
        g.line(PLAYX, PLAYY + j * CELL, PLAYX + COLS * CELL, PLAYY + j * CELL, rgb(28, 31, 48));
      for (int i = 0; i < int(objs.size()); ++i) {
        if (i == playerIdx) continue;
        if (!objs[size_t(i)].solid && picked[size_t(i)]) continue;
        drawAsset(g, assets[size_t(std::min(objs[size_t(i)].s, int(assets.size()) - 1))],
                  PLAYX + cxOf(objs[size_t(i)]) * CELL, PLAYY + cyOf(objs[size_t(i)]) * CELL, 2);
      }
      drawAsset(g, assets[0], PLAYX + px, PLAYY + py, 2);
      fx.update(dt);
      g.draw(fx);
      if (won) {
        roundRect(g, PLAYX + 160, PLAYY + 118, 168, 92, 14, rgb(10, 12, 22, 232));
        g.textCentered(PLAYX + 256, PLAYY + 132, "GAGNE", colors::yellow, 3);
        g.textCentered(PLAYX + 256, PLAYY + 174, "STOP POUR MODIFIER", theme().texte, 1);
      }
    }

    // -------------------------------------------------------- jeu 2.5D
    if (mode == 4) {
      vgradient(g, 0, 38, W, H - 38, rgb(34, 46, 74), rgb(14, 18, 30));
      if (!game25.won && !game25.lost) {
        game25.update(dt, g.axisX(), g.axisY(), g.actionPressed(0), g.actionPressed(1), g.actionPressed(2));
      }
      uint32_t ev = game25.takeEvents();
      if (ev & g25::EvJump) g.play(s25Jump, 0.5f);
      if (ev & g25::EvAttack) g.play(s25Slash, 0.55f);
      if (ev & g25::EvDash) g.play(s25Dash, 0.5f);
      if (ev & g25::EvCoin) g.play(sPick, 0.55f);
      if (ev & g25::EvHeal) g.play(sPick, 0.55f);
      if (ev & g25::EvHit) g.play(s25Hit, 0.6f);
      if (ev & g25::EvEnemy) g.play(s25Enemy, 0.55f);
      if (ev & g25::EvCrate) g.play(s25Crate, 0.55f);
      if (ev & g25::EvWin) g.play(sWin, 0.65f);
      if (ev & g25::EvLose) g.play(s25Lose, 0.65f);
      g25::View25 view = g25::viewInRect(game25.scene, 0, 38, W, H - 38, 14.f);
      g25::drawGame25(g, game25, view);
      g.text(12, 46, game25.objective(), rgb(190, 206, 234), 2);
      if (game25.won || game25.lost) {
        g.rect(0, 0, W, H, rgb(6, 8, 14, 150));
        roundRect(g, 302, 152, 356, 228, 18, rgb(5, 6, 9, 220));
        roundRect(g, 300, 148, 356, 228, 18, rgb(24, 28, 44, 250));
        g.textCentered(478, 174, game25.won ? "NIVEAU TERMINE" : "PERDU",
                       game25.won ? colors::yellow : colors::red, 3);
        g.textCentered(478, 218, "SCORE " + std::to_string(game25.score), theme().texte, 2);
        g.textCentered(478, 244, "PIECES " + std::to_string(game25.coinsGot) + "/" + std::to_string(game25.coinsTotal),
                       theme().discret, 2);
        if (button(g, "REJOUER", 326, 292, 144, 44)) game25.reset(ed.scene);
        if (button(g, "EDITER", 486, 292, 144, 44)) { mode = 3; g.touchPad(false); }
      }
    }

    if (mode == 4) {
      g.touchPad(true);
      g.touchControls(false);
    } else {
      g.touchPad(false);
      g.touchControls(mode == 2);
    }
  });
}
