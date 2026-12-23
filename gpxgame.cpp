// Copyright (c) 2026 VIRTIX STUDIO. Tous droits réservés.
// GPX Game : creer, editer, importer, exporter et jouer des niveaux 2.5D .gpx25
// avec joystick analogique et trois boutons A, B, Z.
#include <algorithm>
#include <cmath>
#include <string>
#include <vector>

#include "pyxora_editor25.hpp"
#include "pyxora_ui.hpp"

using namespace pyx;

namespace {

constexpr int W = 960, H = 540;
constexpr float TOP = 38.f;

std::string truncateText(const std::string& s, size_t n) {
  return s.size() <= n ? s : s.substr(0, n);
}

void playEvents(Pyxora& g, uint32_t ev, const Sound& jump, const Sound& attack, const Sound& dash,
                const Sound& coin, const Sound& hit, const Sound& enemy, const Sound& crate,
                const Sound& win, const Sound& lose, const Sound& heal) {
  if (ev & g25::EvJump) g.play(jump, 0.5f);
  if (ev & g25::EvAttack) g.play(attack, 0.55f);
  if (ev & g25::EvDash) g.play(dash, 0.5f);
  if (ev & g25::EvCoin) g.play(coin, 0.55f);
  if (ev & g25::EvHeal) g.play(heal, 0.55f);
  if (ev & g25::EvHit) g.play(hit, 0.6f);
  if (ev & g25::EvEnemy) g.play(enemy, 0.55f);
  if (ev & g25::EvCrate) g.play(crate, 0.55f);
  if (ev & g25::EvWin) g.play(win, 0.65f);
  if (ev & g25::EvLose) g.play(lose, 0.65f);
}

}  // namespace

int main() {
  Pyxora g("GPX Game", W, H);
  ed25::Editor25 ed;
  g25::Scene current, starter = g25::makeStarterScene();
  bool hasScene = false;
  std::string saved = g.readText(g.dataPath("gpx25_save"));
  if (!saved.empty() && g25::parse(saved, current)) {
    hasScene = true;
    ed.setScene(current);
  }

  enum Mode { Home, Edit, Play };
  int mode = Home;
  bool importPending = false;
  std::string status;
  float statusT = 0;
  auto setStatus = [&](const std::string& s, float t = 2.6f) {
    status = s;
    statusT = t;
  };
  auto saveCurrent = [&]() -> bool {
    current = ed.scene;
    hasScene = true;
    return g.writeText(g.dataPath("gpx25_save"), g25::serialize(current));
  };

  g25::Game25 game;
  Sound sJump = makeTone(520, 0.12f, 0.22f);
  Sound sAttack = makeTone(260, 0.09f, 0.24f);
  Sound sDash = makeTone(180, 0.10f, 0.22f);
  Sound sCoin = makeTone(880, 0.08f, 0.24f);
  Sound sHit = makeTone(110, 0.16f, 0.26f);
  Sound sEnemy = makeTone(330, 0.12f, 0.24f);
  Sound sCrate = makeTone(150, 0.10f, 0.24f);
  Sound sWin = makeTone(990, 0.30f, 0.30f);
  Sound sLose = makeTone(130, 0.35f, 0.30f);
  Sound sHeal = makeTone(700, 0.14f, 0.26f);

  auto startPlay = [&]() {
    if (!hasScene) return;
    game.reset(current);
    mode = Play;
    setStatus("");
  };

  auto applyImported = [&](const g25::Scene& s) {
    ed.setScene(s);
    current = s;
    hasScene = true;
    g.writeText(g.dataPath("gpx25_save"), g25::serialize(current));
    mode = Edit;
    ed.setStatus("NIVEAU IMPORTE!", 3.f);
    setStatus("NIVEAU IMPORTE!", 3.f);
  };

  auto beginImport = [&]() {
    if (g.requestImport()) {
      importPending = true;
      setStatus("CHOISIR UN FICHIER .GPX25", 5.f);
      if (mode == Edit) ed.setStatus("CHOISIR UN FICHIER", 5.f);
      return;
    }
    // Repli bureau : fichier import.gpx25 dans le dossier courant.
    std::string text = g.readText("import.gpx25");
    g25::Scene s;
    if (!text.empty() && g25::parse(text, s)) {
      applyImported(s);
    } else {
      setStatus("IMPORT INDISPONIBLE", 3.f);
      if (mode == Edit) ed.setStatus("IMPORT INDISPONIBLE", 3.f);
    }
  };

  auto pollImport = [&]() {
    if (!importPending) return;
    std::string text;
    int r = g.pollImport(text);
    if (r == 0) return;
    importPending = false;
    if (r == 1) {
      g25::Scene s;
      if (g25::parse(text, s)) {
        applyImported(s);
      } else {
        setStatus("FICHIER .GPX25 INVALIDE", 3.f);
        if (mode == Edit) ed.setStatus("FICHIER INVALIDE", 3.f);
      }
    } else {
      setStatus("IMPORT ANNULE", 2.5f);
      if (mode == Edit) ed.setStatus("IMPORT ANNULE", 2.5f);
    }
  };

  return g.run([&](Pyxora& g) {
    const float dt = g.dt();
    const float mx = g.mouseX(), my = g.mouseY();
    focusFrame(g);
    if (statusT > 0) statusT -= dt;
    pollImport();
    g.clear(rgb(10, 12, 20));

    if (mode == Home) {
      // Fond degrade discret.
      for (int i = 0; i < 18; ++i) {
        float t = float(i) / 17.f;
        Color c{uint8_t(22 - 13 * t), uint8_t(28 - 16 * t), uint8_t(48 - 28 * t), 255};
        g.rect(0, i * 30, W, 31, c);
      }
      g.text(54, 46, "GPX GAME", theme().texte, 5);
      g.rect(54, 104, 260, 4, theme().accent);
      g.text(56, 122, "MAKER 2.5D", theme().accent, 2);
      g.text(56, 150, "CREER  EDITER  JOUER", theme().discret, 2);

      if (button(g, "CREER UN JEU", 56, 174, 300, 48)) {
        ed.resetBlank(12);
        current = ed.scene;
        hasScene = true;
        mode = Edit;
        setStatus("");
      }
      if (button(g, "MODELE", 56, 228, 300, 48)) {
        ed.resetStarter();
        current = ed.scene;
        hasScene = true;
        mode = Edit;
        setStatus("");
      }
      if (button(g, "CONTINUER", 56, 282, 300, 48)) {
        if (hasScene) {
          ed.setScene(current);
          mode = Edit;
          setStatus("");
        }
      }
      if (button(g, "JOUER", 56, 336, 300, 48)) {
        if (hasScene) startPlay();
      }
      if (button(g, "IMPORTER", 56, 390, 300, 48)) beginImport();

      g25::SceneCheck homeCk = hasScene ? g25::validateScene(current) : g25::SceneCheck{false, ""};
      g.text(56, 454, hasScene ? "PROJET: " + truncateText(current.name, 22) +
                                     (homeCk.ok ? "" : "  !")
             : "AUCUN PROJET OUVERT",
             hasScene ? (homeCk.ok ? theme().texte : colors::yellow) : theme().discret, 2);
      if (statusT > 0) g.text(56, 480, truncateText(status, 40), colors::yellow, 2);
      g.text(56, 506, "A SAUT   B ATTAQUE   Z DASH", theme().discret, 2);

      // Carte d'apercu isometrique.
      roundRect(g, 422, 160, 500, 332, 16, rgb(5, 6, 9));
      roundRect(g, 418, 154, 500, 332, 16, rgb(24, 28, 44));
      g.text(438, 168, hasScene ? "PROJET: " + truncateText(current.name, 24) : "EXEMPLE 2.5D",
             theme().texte, 2);
      const g25::Scene& pvScene = hasScene ? current : starter;
      g25::View25 pv = g25::viewInRect(pvScene, 430, 196, 476, 270, 10.f);
      g25::drawEditorScene(g, pvScene, pv, g.time());
      g.text(438, 500, "EXPORT .GPX25  -  IMPORT  -  JOYSTICK + A B Z", theme().discret, 1);
    } else if (mode == Edit) {
      ed.update(g);
      // Barre du haut.
      g.rect(0, 0, W, TOP, rgb(16, 18, 26));
      g.rect(0, TOP - 1, W, 1, rgb(40, 44, 60));
      g.text(12, 11, "GPX GAME", theme().texte, 2);
      if (button(g, "ACCUEIL", 128, 4, 88, 30)) {
        saveCurrent();
        mode = Home;
        setStatus("PROJET SAUVE", 2.f);
      }
      if (button(g, "JOUER", 222, 4, 68, 30)) {
        saveCurrent();
        startPlay();
      }
      if (button(g, "EXPORTER", 296, 4, 108, 30)) {
        std::string text = g25::serialize(ed.scene);
        if (g.writeExportText("niveau.gpx25", text)) ed.setStatus("EXPORTE DANS DOWNLOAD", 3.f);
        else ed.setStatus("ERREUR EXPORT", 3.f);
      }
      if (button(g, "IMPORTER", 410, 4, 108, 30)) beginImport();
      if (button(g, "SAUVER", 524, 4, 80, 30)) {
        if (saveCurrent()) ed.setStatus("SAUVE!", 2.f);
        else ed.setStatus("ERREUR SAUVE", 3.f);
      }
      g.text(618, 12, "EDITEUR", theme().discret, 2);
      if (statusT > 0) g.text(716, 14, truncateText(status, 36), colors::yellow, 1);
    } else if (mode == Play) {
      // Fond ciel.
      for (int i = 0; i < 18; ++i) {
        float t = float(i) / 17.f;
        Color c{uint8_t(34 - 20 * t), uint8_t(46 - 28 * t), uint8_t(74 - 44 * t), 255};
        g.rect(0, 38 + i * 28, W, 29, c);
      }
      if (!game.won && !game.lost) {
        game.update(dt, g.axisX(), g.axisY(), g.actionPressed(0), g.actionPressed(1), g.actionPressed(2));
      }
      playEvents(g, game.takeEvents(), sJump, sAttack, sDash, sCoin, sHit, sEnemy, sCrate, sWin, sLose, sHeal);
      g25::View25 view = g25::viewInRect(game.scene, 0, 38, W, H - 38, 14.f);
      g25::drawGame25(g, game, view);

      // HUD.
      g.rect(0, 0, W, 38, rgb(10, 12, 20));
      g.rect(0, 37, W, 1, rgb(44, 50, 72));
      if (button(g, "STOP", 12, 4, 66, 30)) {
        mode = Home;
        setStatus("PARTIE ARRETEE", 2.f);
      }
      g.text(92, 12, truncateText(game.scene.name, 16), theme().texte, 2);
      g.text(318, 12, "PIECES " + std::to_string(game.coinsGot) + "/" + std::to_string(game.coinsTotal),
             colors::yellow, 2);
      g.text(548, 12, "VIES " + std::to_string(game.hearts) + "/3", rgb(244, 108, 98), 2);
      g.text(690, 12, "SCORE " + std::to_string(game.score), theme().texte, 2);
      g.text(12, 46, game.objective(), rgb(190, 206, 234), 2);
      g.text(W - 292, 516, "A SAUT  B ATTAQUE  Z DASH", rgb(190, 206, 234), 1);

      if (game.won || game.lost) {
        g.rect(0, 0, W, H, rgb(6, 8, 14, 150));
        roundRect(g, 302, 152, 356, 228, 18, rgb(5, 6, 9, 220));
        roundRect(g, 300, 148, 356, 228, 18, rgb(24, 28, 44, 250));
        g.textCentered(478, 174, game.won ? "NIVEAU TERMINE" : "PERDU", game.won ? colors::yellow : colors::red, 3);
        g.textCentered(478, 218, "SCORE " + std::to_string(game.score), theme().texte, 2);
        g.textCentered(478, 244, "PIECES " + std::to_string(game.coinsGot) + "/" + std::to_string(game.coinsTotal),
                       theme().discret, 2);
        if (button(g, "REJOUER", 326, 292, 144, 44)) game.reset(current);
        if (button(g, "ACCUEIL", 486, 292, 144, 44)) {
          mode = Home;
          setStatus("RETOUR ACCUEIL", 2.f);
        }
      }
    }

    // Contrôles tactiles : pad uniquement en jeu, jamais dans l'editeur.
    if (mode == Play) {
      g.touchPad(true);
      g.touchControls(false);
    } else {
      g.touchPad(false);
      g.touchControls(false);
    }
    (void)mx; (void)my;
  });
}
