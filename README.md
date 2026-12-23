# Pyxora

Moteur de jeu 2D en C++17, conçu pour être simple à utiliser et portable.
Un seul en-tête (`pyxora.hpp`), une couche plateforme par système.

Statut : v0.5. Rendu logiciel 2D et 2.5D isométrique, images PNG, animations, tilemap,
caméra, scènes, tactile, sons, sauvegarde, éditeur visuel et application Android
`GPX Game` (créer, éditer, importer, exporter et jouer des niveaux `.gpx25` avec
joystick virtuel et boutons `A`, `B`, `Z`). Plateformes X11 et Android.

## Fonctionnalités
- Rendu logiciel dans un framebuffer ARGB : rectangles, lignes, disques, sprites avec transparence, texte bitmap 5x7
- Boucle de jeu à pas fixe (60 Hz), temps `dt` stable
- Images PNG chargées avec `stb_image`, feuilles de sprites et animations
- Entités avec position, vitesse, taille, collision AABB et animation
- Tilemap en grille avec collisions solides, test de zone (`collides`) et chemin le plus court (`findPath`, BFS 4 directions)
- Caméra avec suivi lissé, bornes et tremblement (`cam.shake`)
- Scènes nommées (menu, jeu) et changement de scène différé
- Entrées unifiées clavier et tactile : `axisX()`, `axisY()`, `action()`, `actionPressed()`, touches `E`, `P`, `R`
- Croix directionnelle et deux boutons virtuels dessinés à l'écran (`touchControls()`)
- Pad virtuel analogique façon PPSSPP (`touchPad()` / `g.touchPad(true)`) : joystick à gauche, trois boutons `A`, `B`, `Z` à droite, multi-touch par identifiant, repli souris sur bureau
- Rendu 2.5D isométrique (`pyxora25.hpp`) : scène texte `.gpx25` autonome (grille jusqu'à 32x32, hauteurs 0 à 6, 6 tuiles dont `MUR` infranchissable, 7 objets dont `COEUR` et `PIC`), projection, picking, tri de profondeur, ombres, éditeur et gameplay (saut, attaque, dash, vies, pièces, slimes, caisses, eau/lave, validation de niveau)
- Import de fichiers sur Android via `requestImport()` / `pollImport()` (sélecteur système)
- Particules (explosion ou cône directionnel), tweens, minuteurs (`Timer`)
- Sons WAV ou tonalités générées, sauvegarde d'entiers, de flottants et de chaînes
- Texte bitmap avec centrage (`textWidth`, `textCentered`)
- Plateformes X11 (Linux, Termux:X11) et Android (JNI, SurfaceView, AudioTrack, plein écran immersif, clavier physique et manette)

## Compilation bureau
Prérequis : compilateur C++17 et `libx11-dev`.

    cmake -B build && cmake --build build
    ctest --test-dir build --output-on-failure

Exécutables produits : `demo`, `ui_demo`, `editor`, `gpxgame`, `platformer`, `shooter`, `puzzle`, `adventure`, `breakout`, `player`.
Les assets sont copiés à côté des exemples par CMake.

Compilation directe d'un exemple :

    g++ -std=c++17 -O2 examples/platformer.cpp platform_x11.cpp -lX11 -o platformer
    ./platformer

### Termux (Android, affichage X11)
    pkg install -y clang x11-repo
    pkg install -y libx11 termux-x11-nightly
    clang++ -std=c++17 -O2 demo.cpp platform_x11.cpp -lX11 -o demo
    termux-x11 :0 &
    DISPLAY=:0 ./demo

### APK Android
Le script `android/build.sh` compile la bibliothèque native, l'activité Java, les assets et signe l'APK. Il faut `ANDROID_JAR` et `PREFIX` (Termux) :

    cd android
    bash build.sh
    GAME=../examples/platformer.cpp bash build.sh

Sortie : `android/out/pyxora.apk`. Sans `GAME`, l'APK contient l'éditeur `editor.cpp`.

Pour construire l'application `GPX Game` (package `com.virtix.gpxgame`, activité
`GpxActivity`, source `gpxgame.cpp`) :

    cd android
    bash build_gpxgame.sh

Sortie : `android/out_gpxgame/gpxgame.apk`. Les variables `APP_ID`, `ACTIVITY`,
`JAVA_SRC`, `JAVA_PKG`, `MANIFEST`, `JNI_CLASS`, `OUT` et `APK_NAME` permettent de
paramétrer `build.sh` pour une autre application.
La signature utilise `pyxora.jks` du dossier personnel Termux (ou `PYXORA_KS`) pour
rester compatible avec les mises à jour de l'application installée.

### Éditeur visuel
`editor.cpp` s'ouvre sur l'éditeur de sprites (grille 16x16, palette, contenu, aperçu).
Le bouton `SCENE` affiche la scène avec la hiérarchie, les détails (curseurs de position,
vitesse, option solide, suppression) et le placement au doigt. Un objet sélectionné peut
être déplacé en le faisant glisser sur la grille ; `ANNULER` revient sur les 32 dernières
actions de scène. `JOUER` lance le jeu dans la scène (croix tactile ou flèches), `SAUVER`
et `CHARGER` utilisent `project.pyx` dans le dossier de données de l'application. Tout se
pilote au doigt ou avec le curseur volume (Vol+/Vol- pour parcourir, appui long sur Vol+
pour valider).

### Mode 2.5D et GPX Game
Dans `editor.cpp`, l'onglet `2.5D` ouvre un éditeur isométrique : palette de 6 tuiles
(`HERBE`, `PIERRE`, `BOIS`, `EAU`, `LAVE`, `MUR`), hauteur de 0 à 6, 7 objets (`DEPART`,
`PIECE`, `SLIME`, `CAISSE`, `SORTIE`, `COEUR`, `PIC`), gomme, clic droit pour effacer,
`ANNULER`, tailles 8x8, 12x12, 16x16 et 24x24, `VIDE` (nouveau niveau jouable avec
départ, sortie, pièces et slime), `MODELE` (exemple), et vue isométrique cliquable. Le
panneau affiche en permanence la validation (`NIVEAU JOUABLE`, `MANQUE DEPART`,
`MANQUE SORTIE`, `DEPART BLOQUE`, `SORTIE BLOQUEE`). `SAUVER`/`CHARGER` utilisent
`project25.gpx25` ; `EXPORT` écrit `niveau.gpx25` (dans `Download` sur Android) et
`IMPORT` relit un `.gpx25` via le sélecteur de fichiers Android (ou `import.gpx25` sur
bureau). `JOUER` lance le niveau avec joystick et `A` saut, `B` attaque, `Z` dash.

L'application autonome `gpxgame.cpp` propose un accueil (`CREER UN JEU` pour un niveau
vide jouable, `MODELE`, `CONTINUER`, `JOUER`, `IMPORTER`), le même éditeur 2.5D avec
sauvegarde automatique et export, puis la partie avec HUD (pièces, vies, score),
objectif, écran de victoire/défaite et pad virtuel `A/B/Z` + joystick.

Format `.gpx25` (texte, une instruction par ligne, version 2 ; la version 1 reste lue) :

    GPX25 2
    NAME Mon niveau
    SIZE 12 12
    T col row kind height
    OBJ type x y
    END

`kind` : 0 herbe, 1 pierre, 2 bois, 3 eau, 4 lave, 5 mur. `type` : 0 départ, 1 pièce,
2 slime, 3 caisse, 4 sortie, 5 coeur, 6 pic. Les coordonnées `OBJ` sont flottantes dans
la grille. L'eau, la lave et les murs sont bloquants à pied ; l'eau et la lave peuvent
être franchies en sautant, mais y atterrir coûte une vie et renvoie au dernier point sûr.
Un mur n'est jamais franchissable. Un coeur rend une vie (maximum 3), un pic blesse au
contact. La sortie ne s'ouvre qu'après toutes les pièces.

### Exports
Dans les modes `SPRITES` et `SCENE`, trois boutons exportent le projet courant :
- `GPX` : `export.gpxg` pour la VM GPX (scène 256x176 centrée dans 320x180, déplacement,
  collisions, collecte et écran de victoire).
- `PSP` : `EBOOT.PBP` (ELF MIPS32, PARAM.SFO, framebuffer 480x272 en VRAM, manette)
  pour PPSSPP.
- `APK` : kit `game.pyx`, `export_apk.sh` et `LISEZMOI_APK.txt`. L'application ne
  compile pas d'APK elle-même ; le script appelle le dépôt Pyxora pour construire un
  APK jouable avec `player.cpp`.

Sur Android, les exports sont écrits dans `Download` (MediaStore sur Android 10 et
plus), avec repli dans le dossier de données de l'application. Sur X11 ils sont écrits
dans le dossier courant.

Export APK en ligne de commande, depuis le dépôt :

    bash android/export.sh project.pyx game.apk

Le projet doit contenir un joueur (sprite 0) ; les objets non solides sont à collecter.
L'APK de jeu s'affiche en plein écran sans barre de titre ; le score est en bas et le
curseur volume (flèche) s'affiche en haut à gauche, masquable par un toucher.

## Exemple minimal
```cpp
#include "pyxora.hpp"
using namespace pyx;

int main() {
  Pyxora g("Mon jeu", 640, 480);
  auto hero = g.entity("hero.png", 100, 300);
  hero.animate(16, 16, 4, 10);
  g.touchControls();
  return g.run([&](Pyxora& g) {
    hero.x += g.axisX() * 200 * g.dt();
    g.clear(colors::night);
    g.draw(hero);
  });
}
```

Exemples complets :
- `examples/platformer.cpp` : plateforme, tilemap, caméra, pièces, particules, son
- `examples/shooter.cpp` : tir, ennemis, score, sauvegarde du meilleur score
- `examples/puzzle.cpp` : taquin 3x3, feuille de sprites, tween, tactile
- `examples/adventure.cpp` : donjon top-down sur deux niveaux (caméra, pathfinding des
  ennemis, vies, gemmes, porte verrouillée, pause, meilleur temps sauvegardé)
- `examples/breakout.cpp` : casse-briques deux niveaux (balles, rebonds, vies, particules,
  meilleur score sauvegardé)

## API principale
| Domaine | Fonctions |
|---|---|
| Entrées | `key(Key)`, `pressed(Key)`, `axisX()`, `axisY()`, `action(i)`, `actionPressed(i)`, `mouseX()`, `mouseY()`, `click()` |
| Contrôles tactiles | `touchControls(bool on = true)`, `touchPad(bool on = true)`, `stickX()`, `stickY()`, `axisX()`, `axisY()`, `action(i)` (`A`, `B`, `Z`), `actionPressed(i)` |
| 2.5D | `pyxora25.hpp` : `g25::Scene`, `makeStarterScene()`, `serialize/parse`, `Game25`, `drawEditorScene`, `drawGame25`, `viewInRect`, `pickCell` |
| Import | `requestImport()`, `pollImport(std::string& texte)` |
| Images et animation | `loadImage(path)`, `sheet(path, fw, fh)`, `entity(path, x, y)`, `entity.animate(...)`, `Entity::play(...)`, `entity.prop(nom, valeur, min, max)` |
| Monde | `tilemap(path, tileSize, rows, legend, srcSize)`, `Tilemap::move(entity, dt)`, `Tilemap::collides(rect)`, `Tilemap::findPath(sc, sr, tc, tr)`, `g.cam.follow(...)`, `g.cam.clamp(...)`, `g.cam.shake(power, duree)` |
| Scènes | `scene(nom, fonction)`, `go(nom)`, `sceneName()`, `run()` |
| Dessin | `clear`, `rect`, `circle`, `line`, `text`, `textCentered`, `textWidth`, `image`, `draw(Entity&)`, `draw(Tilemap&)`, `draw(SpriteSheet, frame, x, y, scale)`, `draw(Particles&)` |
| Audio | `loadSound(path)`, `makeTone(hz, duree, volume)`, `play(sound, volume)` |
| Temps et effets | `Timer` (`start`, `update`, `progress`, `remaining`), `Particles::burst`, `Particles::cone`, `Tween` |
| Sauvegarde | `saveInt/loadInt`, `saveFloat/loadFloat`, `saveString/loadString`, `dataPath(nom)`, `readText/writeText`, `readFile/writeFile` |
| Divers | `dt()`, `time()`, `random(a, b)`, `quit()` (Échap quitte) |

## Architecture
- `pyxora.hpp` : maths, canvas, PNG, sprites, entités, tilemap, caméra, particules, tweens, texte, entrées, boucle, API `Pyxora`
- `pyxora_ui.hpp` : panneaux, boutons, curseurs et focus volume
- `pyxora25.hpp` : scènes 2.5D `.gpx25`, rendu isométrique, picking, gameplay `Game25`
- `pyxora_editor25.hpp` : éditeur 2.5D réutilisable (palette, objets, gomme, annulation, viewport)
- `pyxora_export.hpp` : parseur `.pyx`, assembleur GPX, assembleur MIPS/ELF/PBP, SFO et kit APK
- `gpxgame.cpp` : application GPX Game (accueil, éditeur 2.5D, import/export, jeu à pad virtuel)
- `player.cpp` : lecteur autonome embarqué dans un APK exporté
- `platform_x11.cpp` : fenêtre, entrées et affichage X11
- `android/` : activités Java (`PyxoraActivity`, `GpxActivity`), backend JNI, manifestes,
  scripts de construction (`build.sh`, `build_gpxgame.sh`, `export.sh`)
- `examples/` : cinq jeux d'exemple
- `assets/` : images PNG et sons WAV
- `third_party/` : `stb_image.h` (licence MIT, voir `THIRD_PARTY.md`)
- `tests/` : tests sans fenêtre avec plateforme factice

## Limites connues
- Police bitmap 5x7 intégrée, sans accents ni texte redimensionnable
- Chargement audio limité au WAV PCM 8 ou 16 bits, mono ou stéréo
- Tilemap à un seul calque, sans parallaxe ni tuiles animées
- Pathfinding BFS en 4 directions, sans diagonales ni poids de terrain
- La caméra s'applique aux entités, tilemaps, feuilles de sprites et particules, pas aux primitives de dessin directes
- Une sauvegarde `save.pyx` par application (entiers, flottants, chaînes sans saut de ligne), et `project.pyx` pour l'éditeur
- L'éditeur 2D reste limité à une scène 16x11 et 12 sprites ; les gros jeux se codent avec l'API C++
- Le mode 2.5D est une grille à un seul niveau de hauteur par case (0 à 6), sans pentes ni diagonales de déplacement ; les niveaux carrés de l'éditeur sont limités aux tailles proposées (le format accepte jusqu'à 32x32), le nom du niveau n'est pas modifiable dans l'interface ; le pad virtuel et l'import Android n'ont pas été validés sur un téléphone physique
- Le clavier physique et la manette Android ne sont pas encore testés sur un appareil réel
- Export GPX limité à un joueur, des objets solides et des objets à collecter, sans animation ni son
- Export PSP/PPSSPP validé par structure ELF/PBP/SFO et exécution dans un interpréteur MIPS de test avec appels HLE simulés, pas dans PPSSPP réel
- L'APK Android et l'APK de jeu exporté n'ont pas encore été validés sur un téléphone physique

## Licence
Tous droits réservés. Voir `LICENSE`.
