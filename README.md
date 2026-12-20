# Pyxora

Moteur de jeu 2D en C++17, conçu pour être **simple à utiliser** et **portable**.
Un seul en-tête (`pyxora.hpp`), aucune dépendance dans le cœur, une couche plateforme par système.

> **Statut : v0.2 (prototype fonctionnel).** Moteur et editeur visuel (Pyxora Studio) sur X11. Mobile natif, son et images PNG prevus.

## Fonctionnalités actuelles
- Rendu 2D logiciel (framebuffer ARGB) : rectangles, lignes, disques, sprites avec transparence, texte bitmap
- Boucle de jeu à pas fixe (60 Hz), temps `dt` stable
- Entrées clavier et souris (touche maintenue / touche pressée / clic)
- Sprites définis en ASCII art, sans fichier image
- Collisions rectangle / rectangle
- Plateforme X11 (Linux, Termux:X11)

## Compilation
Prérequis : compilateur C++17 et `libx11-dev`.

    g++ -std=c++17 -O2 demo.cpp platform_x11.cpp -lX11 -o demo && ./demo

Ou avec CMake :

    cmake -B build && cmake --build build && ./build/demo

### Termux (Android)
    pkg install -y clang x11-repo
    pkg install -y libx11 termux-x11-nightly
    clang++ -std=c++17 -O2 demo.cpp platform_x11.cpp -lX11 -o demo
    termux-x11 :0 &
    DISPLAY=:0 ./demo

## Exemple minimal
```cpp
#include "pyxora.hpp"
using namespace pyx;

int main() {
  Pyxora g("Mon jeu", 640, 480);
  float x = 100;
  return g.run([&](Pyxora& g) {            // appelé 60 fois par seconde
    if (g.key(Key::Right)) x += 200 * g.dt();
    g.clear(colors::blue);
    g.rect(x, 200, 32, 32, colors::yellow);
  });
}
```
Un exemple complet (jeu d'attrape-pièces avec score) se trouve dans `demo.cpp`.

## API
| Domaine | Fonctions |
|---|---|
| Entrées | `key(Key)`, `pressed(Key)`, `mouseX()`, `mouseY()`, `click()` |
| Dessin | `clear`, `rect`, `circle`, `line`, `text`, `image` |
| Sprites | `sprite({"..rr..", ".rrrr."})` (r g b y o p c n m w k x, `.` = vide) |
| Collisions | `Rect a{x,y,w,h}; a.hits(b)` |
| Divers | `dt()`, `time()`, `random(a, b)`, `quit()` (Échap quitte) |

## Architecture
- `pyxora.hpp` : maths, canvas, sprites, texte, entrées, boucle, API `Pyxora`
- `platform_x11.cpp` : fenêtre, entrées et affichage X11
- Pour porter le moteur, on implémente `Platform` (`poll`, `present`, `time`, `create`) dans un nouveau fichier ; le reste ne change pas.

## Feuille de route
1. Chargement d'images (PNG) et spritesheets / animations
2. Audio
3. Couche Android (NDK) et iOS, tactile
4. Rendu GPU (OpenGL ES) pour les performances sur mobile
5. Redimensionnement de fenêtre, plein écran, mise à l'échelle
6. Tests automatisés et documentation complète

## Licence
À définir.

## Pyxora Studio (éditeur visuel)
Éditeur de sprites et de scène intégré, écrit avec Pyxora (`editor.cpp`).

    clang++ -std=c++17 -O2 editor.cpp platform_x11.cpp -lX11 -o editor && ./editor

- **SPRITES** : dessin pixel par pixel en 16x16, palette et gomme, aperçu, jusqu'à 12 sprites
- **SCENE** : pose des sprites sur une grille 20x14, gomme (clic droit ou bouton)
- **JOUER** : test immédiat, le sprite 1 est le joueur, les autres sont des murs solides
- **SAUVER / CHARGER** : projet enregistré dans `project.pyx`

## Tactile (en cours)
- Problème connu : sous Termux:X11, la souris X11 ne réagit pas bien au doigt dans l'éditeur.
- Contournement : dans les réglages de l'appli Termux:X11, passer le mode d'entrée tactile en « Direct touch » (le doigt clique là où on touche).
- À faire : gérer le tactile dans le moteur (appui, glisser, appui long pour effacer), boutons plus grands, et un mode gomme toujours visible.
- Chaque point sera testé sur téléphone avant de passer au suivant.
