# Pyxora

Moteur de jeu 2D en C++17, conçu pour être simple à utiliser et portable.
Un seul en-tête (`pyxora.hpp`), une couche plateforme par système.

Statut : v0.7. Pyxora est le moteur 2D / 2.5D (rendu logiciel, PNG, animations, tilemap,
caméra, scènes, tactile, sons, sauvegarde, éditeur visuel et onglet 2.5D) et fournit
aussi le moteur 3D `gpx/render3d.hpp` (rendu Vulkan / OpenGL ES / logiciel). Deux
applications Android distinctes l'utilisent : `Pyxora` (éditeur, `editor.cpp`) et
`GPX Game` (`com.virtix.gpxgame`, `gpxgame.cpp`), l'émulateur de jeux GPX qui charge
les fichiers `.xv`, `.zip`, `.pgx`, `.gpxg`, `.gpxv`, `.gpx3` ou bruts `GPXG`/`GPXV`
et les exécute en 320x180 avec pad virtuel `A`/`B`/`Z` + joystick et réglages ImGui.
Les jeux sont des fichiers GPX séparés, pas des APK : `BRUTAL FIGHTER`
(`games/brutal_fighter/main.c`, auteur `Virtix Studio Coding`) est livré dans
`builds/brutal_fighter.gpxg`, `.xv` et `.zip` et se charge depuis GPX Game.
Plateformes X11 et Android.

L'interface des applications n'est pas en pixel art : police vectorielle TTF
anticrénelée (`pyxora_font.hpp`), boutons, panneaux, curseurs et icônes à coins
arrondis lisses et lissage bilinéaire actif par défaut sur l'image GPX 320x180.
Les formats GPX (`GPXG`, `XVG1`, ZIP, `GPXV`, `.gpx25`) et la chaîne C → GPXG sont
détaillés dans [`readme_format_gpx.md`](readme_format_gpx.md).

## Fonctionnalités
- Rendu logiciel dans un framebuffer ARGB : rectangles, lignes, disques, polygones et formes anticrénelées, sprites avec transparence, texte vectoriel TTF (repli bitmap 5x7)
- Boucle de jeu à pas fixe (60 Hz), temps `dt` stable
- Images PNG chargées avec `stb_image`, feuilles de sprites et animations
- Entités avec position, vitesse, taille, collision AABB et animation
- Tilemap en grille avec collisions solides, test de zone (`collides`) et chemin le plus court (`findPath`, BFS 4 directions)
- Caméra avec suivi lissé, bornes et tremblement (`cam.shake`)
- Scènes nommées (menu, jeu) et changement de scène différé
- Entrées unifiées clavier et tactile : `axisX()`, `axisY()`, `action()`, `actionPressed()`, touches `E`, `P`, `R`
- Croix directionnelle et deux boutons virtuels dessinés à l'écran (`touchControls()`)
- Pad virtuel analogique façon PPSSPP (`touchPad()` / `g.touchPad(true)`) : joystick à gauche, trois boutons `A`, `B`, `Z` à droite, multi-touch par identifiant, repli souris sur bureau
- Rendu 2.5D isométrique (`pyxora25.hpp`) : scène texte `.gpx25` autonome (grille jusqu'à 32x32, hauteurs 0 à 6, 6 tuiles dont `MUR` infranchissable, 7 objets dont `COEUR` et `PIC`), projection, picking, tri de profondeur, ombres, éditeur et gameplay (saut, attaque, dash, vies, pièces, slimes, caisses, eau/lave, validation de niveau), 4 modes `Adventure`, `Race`, `Arena`, `Smash` avec chrono
- Émulateur GPX (`pyxora_gpx.hpp`) : VM 32 bits type MIPS (versions 1 et 2, delais de branchement, instructions etendues, `SWL`/`SWR`/`TEQ`), 1 Mio de mémoire, écran 320x180, chargeur GPXG brut, conteneur `XVG1` (`.xv`), ZIP stocké ou deflate (`.zip`) et vidéo `GPXV` (`.gpxv`)
- Jeux GPX compilés en C : `tools/gpxcc` (Clang MIPS32 → GPXG v2, `--pack` pour `.xv`/`.zip`), bibliothèque `tools/gpxlib.h`, jeu complet `games/operation_aurore/main.c` livré dans `builds/operation_aurore.*`
- Jeu GPX `games/foot/main.c` : foot top-down 1v1 + gardiens, premier à 5 buts, build `builds/foot.*`
- Jeu GPX `games/brutal_fighter/main.c` : boxe arcade en perspective, 5 combattants, 3 rounds, specials, KO, sous-titres français et record sauvegardé, build `builds/brutal_fighter.*`
- Compilateur GPXC et format GPX3 : `tools/gpxc` (lexer, parser, typage, IR, optimisation, codegen, validation), en-têtes `gpx/compiler.hpp`, `gpx/format.hpp`, `gpx/runtime.hpp`, test `tests/test_gpxc.cpp` ; GPX Game charge et exécute `.gpx3` avec sauvegarde d'état ; GPXG v1/v2 reste inchangé
- Reglages persistants (`pyxora_settings.hpp`) : volumes général/effets, mute, FPS, taille et sens du pad (gaucher), vitesse 1x à 3x, lissage actif par défaut, scanlines, affichage du pad, sauvegarde `settings.cfg`
- Interface ImGui locale (`third_party/imgui/` + backend logiciel `pyxora_imgui.hpp`) pour les fenêtres de paramètres et de création
- Import de fichiers sur Android via `requestImport()` / `pollImport()` (sélecteur système)
- Particules (explosion ou cône directionnel), tweens, minuteurs (`Timer`)
- Sons WAV ou tonalités générées, sauvegarde d'entiers, de flottants et de chaînes
- Texte vectoriel TTF avec centrage (`textWidth`, `textCentered`) et accents UTF-8; interface arrondie et anticrénelée (`roundRect`, `roundRectStrokeAA`, `circleAA`, `polygonAA`)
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
rester compatible avec les mises à jour de l'application installée. À la racine,
`bash build.sh` compile l'APK GPX Game sans `git pull`, vérifie la signature avec
`apksigner` puis remplace atomiquement `gpxgame.apk` dans `Download/GPX` (ou `$GPX`).
Les jeux GPX comme BRUTAL FIGHTER ne sont pas des APK : ce sont des fichiers `.gpxg`,
`.xv` ou `.zip` chargés par l'émulateur GPX Game.

### Éditeur visuel
`editor.cpp` s'ouvre sur l'éditeur de sprites (grille 16x16, palette, contenu, aperçu).
Le bouton `SCENE` affiche la scène avec la hiérarchie, les détails (curseurs de position,
vitesse, option solide, suppression) et le placement au doigt. Un objet sélectionné peut
être déplacé en le faisant glisser sur la grille ; `ANNULER` revient sur les 32 dernières
actions de scène. `JOUER` lance le jeu dans la scène (croix tactile ou flèches), `SAUVER`
et `CHARGER` utilisent `project.pyx` dans le dossier de données de l'application. Tout se
pilote au doigt ou avec le curseur volume (Vol+/Vol- pour parcourir, appui long sur Vol+
pour valider).

### Mode 2.5D (application Pyxora)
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

Format `.gpx25` (texte, une instruction par ligne, version 3 ; les versions 1 et 2 restent lues) :

    GPX25 3
    NAME Mon niveau
    MODE 0
    TIME 120
    SIZE 12 12
    T col row kind height
    OBJ type x y
    END

`MODE` : 0 aventure, 1 course, 2 arène, 3 smash. `TIME` : chrono en secondes (10 à 600).
`kind` : 0 herbe, 1 pierre, 2 bois, 3 eau, 4 lave, 5 mur. `type` : 0 départ, 1 pièce,
2 slime, 3 caisse, 4 sortie, 5 coeur, 6 pic. Les coordonnées `OBJ` sont flottantes dans
la grille. L'eau, la lave et les murs sont bloquants à pied ; l'eau et la lave peuvent
être franchies en sautant, mais y atterrir coûte une vie et renvoie au dernier point sûr.
Un mur n'est jamais franchissable. Un coeur rend une vie (maximum 3), un pic blesse au
contact. La sortie ne s'ouvre qu'après toutes les pièces.

## GPX Game : émulateur GPX
`gpxgame.cpp` est l'émulateur (comme PPSSPP pour la PSP). Son accueil ne contient
plus de jeux intégrés : il propose uniquement `CHARGER UN JEU`, `CONTINUER` et
`PARAMETRES`, avec la bibliothèque des jeux importés sur la droite. Le bouton
`CHARGER UN JEU` ouvre le sélecteur de fichiers Android et accepte :

- un jeu GPXG brut (`.gpxg`, `.pgx`, `.xv` ou toute extension, seuls les 4 premiers
  octets comptent) ;
- un conteneur `.xv` : signature `XVG1` (`58 56 47 31`), un `u32` little-endian
  donnant la taille du jeu GPXG, puis le jeu GPXG complet ;
- un `.zip` (méthode stockée 0 ou deflate 8) contenant un `.xv`, un `.pgx`/`.gpxg`
  ou un GPXG brut ; le premier jeu exploitable est lance.

### Jeu GPX BRUTAL FIGHTER

BRUTAL FIGHTER est un jeu GPX (`games/brutal_fighter/main.c`), pas une application
Android séparée : son APK n'existe pas. Il est compilé avec `tools/gpxcc` en GPXG v3
avec le titre `BRUTAL FIGHTER` et l'auteur `Virtix Studio Coding` dans les
métadonnées, puis packé en `.xv` et `.zip` :

    tools/gpxcc games/brutal_fighter/main.c -o builds/brutal_fighter.gpxg --pack --v3 --title "BRUTAL FIGHTER" --author "Virtix Studio Coding"

Le jeu n'est pas affiché sur l'accueil de GPX Game : on le charge avec
`CHARGER UN JEU` (ou depuis la bibliothèque une fois importé).

- Écran titre, commandes, fiche du jeu et sélection parmi cinq combattants aux
  statistiques et couleurs distinctes (`KARIM VOLT`, `BRUNO ROCHE`, `DIEGO SOL`,
  `IVAN OURSON`, `LENA VIPERE`), chacun avec un style et un coup spécial nommé.
- Ring en perspective 320x180 : tapis, cordes, poteaux, projecteurs, arbitre, foule
  animée de 72 spectateurs, boxeurs procéduraux articulés (tête, torse, bras, gants,
  jambes, short, cheveux), ombres, particules d'impact et cinématiques d'intro, de
  spécial et de K.O.
- Combat en trois rounds de 45 secondes : déplacement libre dans le ring, jab (A
  maintenu enchaîne), direct lourd (B), garde (Z), jauge de spécial qui monte en
  frappant, attaque spéciale (Z avec la jauge pleine et à portée), IA adverse qui
  approche, recule, pare, frappe et utilise son spécial, K.O. ou décision aux
  points, série de victoires, record, combats et K.O. sauvegardés dans le fichier
  `.sav` du jeu.
- Commandes : joystick ou flèches pour se déplacer, `A` (ou Espace) pour le jab,
  `B` (ou Entrée) pour le direct lourd, `Z` (ou E) pour la garde, `Z` quand la jauge
  est pleine pour le spécial, `A`/`B` pour valider ou revenir dans les menus.
- Sous-titres français (accueil, annonces de round, commentaires de coups, spécial,
  K.O., victoire, défaite) et annonces sonores synthétisées avec le syscall 30
  (cloches, impacts, whooshs, jingles). La VM GPX ne joue que des tonalités : elle
  ne peut pas lire d'échantillons WAV, donc il n'y a pas de voix enregistrées.

Les anciens modules 3D natifs (`gpx/shooter3d.hpp`, `gpx/aventure.hpp`,
`gpx/demo3d.hpp`) restent dans le dépôt avec leurs tests, mais ne sont plus inclus ni
affichés par GPX Game. Aucun APK séparé n'est fourni pour ZONE ROUGE 3D, LISIERE
NOIRE 3D ou SCENE 3D GPX.

### Signature d'un jeu GPXG (petit-boutiste)

| Offset | Taille | Contenu |
|---|---|---|
| `0x00` | 4 | `GPXG` = `47 50 58 47` |
| `0x04` | 2 | version `1` = `01 00` (sans délais) ou `2` = `02 00` (délais et instructions étendues) |
| `0x06` | 4 | adresse d'entrée `u32` (base `0x1000`) |
| `0x0A` | 4 | taille du code en octets `u32`, multiple de 4 |
| `0x0E` | N | code : instructions `u32` little-endian |

Mémoire : 1 Mio, base `0x1000`, pile en `r29` (haut mémoire), `r0` toujours nul.
Écran : 320x180, affiché en 3x dans une fenêtre 960x540.

La version `3` (en-tête de 40 octets suivi du titre UTF-8, de l'auteur UTF-8, d'un
logo bitmap RVBA 8888 jusqu'à 512x512, puis du code aligné sur 4 octets) ajoute :

| Offset | Taille | Contenu |
|---|---|---|
| `0x0E` | 2 | largeur interne (`0` = auto, 320 par defaut) |
| `0x10` | 2 | hauteur interne (`0` = auto, 180 par defaut) |
| `0x12` | 4 | RAM demandée en Mio (`0` = auto, 1 par defaut) |
| `0x16` | 2 | longueur du titre (octets UTF-8) |
| `0x18` | 2 | longueur de l'auteur (octets UTF-8) |
| `0x1A` | 2 | largeur du logo (0 = aucun) |
| `0x1C` | 2 | hauteur du logo |
| `0x1E` | 4 | taille du logo en octets (`largeur x hauteur x 4`) |
| `0x22` | 2 | format du logo (`0` = RVBA 8888) |
| `0x24` | 4 | réservé (0) |

`tools/gpxcc` écrit v2 par defaut et passe en v3 avec `--v3` ou dès qu'une option
`--title`, `--author`, `--logo logo.png`, `--res LxH`, `--width`, `--height` ou
`--ram Mo` est fournie. Les jeux v1 et v2 restent lus sans changement.

Jeu minimal vérifié (quitte tout de suite), 22 octets :

    47 50 58 47 01 00 00 10 00 00 08 00 00 00 0A 00 02 24 0C 00 00 00

`0A 00 02 24` = `addiu r2, r0, 10` (numéro de syscall), `0C 00 00 00` = `syscall`.

### Appels système (`r2` = numéro, arguments `r4` à `r7`)

| `r2` | Effet |
|---|---|
| 1 | couleur courante = `r4` rouge, `r5` vert, `r6` bleu |
| 2 | rectangle plein : `r4` x, `r5` y, `r6` largeur, `r7` hauteur |
| 3 | fin d'image (le jeu tourne à 60 Hz) |
| 4 | entrées dans `r2` : bit 1 gauche, 2 droite, 4 saut/A, 8 bas (ou Échap sur la VM d'origine), 16 B, 32 Z |
| 5 | efface l'écran avec la couleur courante |
| 7 | affiche `r4` (sans effet dans l'émulateur) |
| 10 | quitter |

L'émulateur propose en jeu : menu `MENU`/`PAUSE`, `REPRENDRE`, `RECOMMENCER`,
`CHARGER`, `ACCUEIL`, vitesse d'exécution 1x à 3x, lissage, scanlines, taille du pad
et mode gaucher. Le pad affiché associe le joystick aux directions (bits 1, 2, 4, 8),
`A` au bit 4, `B` au bit 16, `Z` au bit 32.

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
- `pyxora.hpp` : maths, canvas, PNG, sprites, entités, tilemap, caméra, particules, tweens, texte vectoriel TTF/UTF-8, entrées, boucle, API `Pyxora`
- `pyxora_font.hpp` : polices TTF vectorielles embarquées (sous-ensembles DejaVu Sans Condensed), généré par `tools/gen_ui_font.py`
- `pyxora_ui.hpp` : panneaux, boutons, curseurs et focus volume lissés et anticrénelés
- `pyxora25.hpp` : scènes 2.5D `.gpx25`, rendu isométrique, picking, gameplay `Game25`
- `pyxora_editor25.hpp` : éditeur 2.5D réutilisable (palette, objets, gomme, annulation, viewport)
- `pyxora_gpx.hpp` : VM GPX 32 bits, décompression DEFLATE/ZIP, conteneurs XVG1 et vidéo `VideoGpx` (GPXV), rendu 320x180
- `pyxora_settings.hpp`, `pyxora_settings_ui.hpp` : réglages persistants et fenêtre ImGui
- `pyxora_imgui.cpp`, `pyxora_imgui.hpp` : backend ImGui logiciel (Canvas ARGB)
- `gpx_demo.hpp`, `gpxv_demo.hpp` : jeu et vidéo GPXV de démonstration embarqués
- `pyxora_export.hpp` : parseur `.pyx`, assembleur GPX, assembleur MIPS/ELF/PBP, SFO et kit APK
- `pyxora_gpx25_export.hpp`, `gpx25_template.hpp` : export d'une scène 3D vers GPXG/XVG1/ZIP
- `gpxgame.cpp` : application GPX Game, émulateur GPX sans jeux intégrés (accueil, import, exécution, pad, pause et réglages ImGui)
- `gpx/render3d.hpp`, `gpx/vulkan3d.hpp`, `gpx/gpu3d.hpp`, `gpx/audio.hpp` : rendu 3D PBR, backend Vulkan, GPU Android et audio procédural GPX3D
- `player.cpp` : lecteur autonome embarqué dans un APK exporté
- `platform_x11.cpp` : fenêtre, entrées et affichage X11
- `android/` : activités Java (`PyxoraActivity`, `GpxActivity`), backend JNI, manifestes,
  scripts de construction (`build.sh`, `build_gpxgame.sh`, `export.sh`)
- `examples/` : cinq jeux d'exemple
- `games/operation_aurore/main.c` : jeu GPX complet (titre, cinématique, shoot'em up, boss, debriefing)
- `games/brutal_fighter/main.c` : jeu GPX de boxe en perspective (5 combattants, ring, foule, arbitre, spécials, sous-titres, sauvegarde)
- `tools/` : `gpxcc` (C → GPXG), `gpxc` (GPXScript → GPX3), `gpxlib.h`, `gpx.ld`, polices bitmap et outil `gpxv_tool.py`
- `gpx/` : modules GPX3 (`core.hpp`, `format.hpp`, `compiler.hpp`, `runtime.hpp`)
- `demos/`, `builds/` : vidéo de démonstration et jeux GPX livrés (`.gpxg`, `.xv`, `.zip`)
- `assets/` : images PNG et sons WAV
- `third_party/` : `stb_image.h` et Dear ImGui 1.92.9 (licences MIT, voir `THIRD_PARTY.md`)
- `tests/` : tests sans fenêtre avec plateforme factice (dont `test_phase7.cpp`)

## Limites connues
- Le rendu texte par défaut est vectoriel TTF (ASCII + Latin-1, accents français) ; la police bitmap 5x7 ne sert plus qu'au repli si le TTF est illisible et aux jeux GPX dans la VM 320x180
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
- L'émulateur GPX a été validé sans fenêtre (VM, ZIP, XVG1, GPXV, rendu, réglages, captures, jeu OPERATION AURORE) mais pas sur un téléphone physique pour l'import Android et le tactile ; le conteneur `.xv` (`XVG1`) est une définition propre à ce dépôt, aucun format `.xv` ou `.pgx` externe n'existait localement
- Le bit 8 des entrées correspond à « bas » sur le joystick de l'émulateur et à Échap dans la VM GPX d'origine ; les jeux qui testent ce bit comme « quitter » doivent en tenir compte. Les bits étendus 64 à 4096 sont documentés dans `readme_format_gpx.md`
- GPX Game n'embarque plus aucun jeu : les raccourcis et le code natif des jeux intégrés ont été retirés de l'accueil. Les modules 3D natifs historiques (`ZONE ROUGE 3D`, `LISIERE NOIRE 3D`, `SCENE 3D GPX`) restent des en-têtes et tests du dépôt, sans accès depuis l'accueil et sans APK séparé. Les formats GPXG/XVG1 contiennent du bytecode VM MIPS/GPXC pour un écran 2D 320x180 : ils ne savent pas embarquer un jeu 3D natif ; leur conversion en `.gpxg` ou `.xv` demanderait une architecture dédiée (non réalisée).
- BRUTAL FIGHTER est un jeu GPX 320x180 en perspective (pas un APK), validé dans la VM hors téléphone : menus, sélection, combat, garde, spécial, K.O., décision aux points, sauvegarde et captures d'écran. Les cinq combattants sont des modèles procéduraux ; les annonces sont des sous-titres français et des tonalités synthétisées, pas des voix enregistrées (la VM GPX ne lit pas de WAV). L'import et le tactile sur téléphone Android, la manette et l'audio sur haut-parleur n'ont pas été validés sur un appareil physique. COC: City of Criminal n'est pas commencé ; ce sera également un jeu GPX (pas un APK), pas encore livré.
- Les mesures de batterie, température et courant dépendent des capteurs exposés par le téléphone ; elles n'ont pas été validées sur un appareil physique, seulement par test sysfs hors téléphone.
- Le rendu ImGui est logiciel (police vectorielle DejaVu Sans Condensed embarquée dans `pyxora_font.hpp`) sans backend GPU
- Les liens X11 et les tests fenêtrés n'ont pas pu être reconstruits localement (en-têtes `X11/XKblib.h` absents sous proot) ; les captures d'interface ont été vérifiées hors X11

## Licence
Tous droits réservés. Voir `LICENSE`.

## Bibliotheque GPX Game (`GPXGame/`)

Au premier lancement, GPX Game cree automatiquement (dans `Download` sur
Android, le dossier courant sur X11) :

    GPXGame/
      games/      jeux .gpxg .pgx .xv .zip (copie de chaque jeu lance)
      videos/     videos .gpxv
      saves/      sauvegardes (une par jeu, a venir)
      config/     init.cfg
      recent.txt  liste des 8 derniers jeux

L'ecran d'accueil affiche les 6 premiers sous JEUX RECENTS. Les fichiers
deposes a la main dans `games/` ou `videos/` sont detectes au demarrage.

### Import automatique

Au demarrage, GPX Game cherche (dossier Download, Documents, dossier courant
et leurs sous-dossiers directs) les fichiers `.gpxg`, `.pgx`, `.xv` et `.gpxv`
dont la signature est valide, et les copie dans `GPXGame/games/` ou
`GPXGame/videos/`. Les `.zip` sont ignores, et un fichier deja copie (meme
nom) n'est jamais recopie.

### Sauvegardes

Deux syscalls permettent aux jeux de sauvegarder (20 = lire, 21 = ecrire, 4096
octets max). Le fichier est `GPXGame/saves/<jeu>.sav`, un par jeu. Voir
`readme_format_gpx.md` et `gpx_save_load` / `gpx_save_write` dans
`tools/gpxlib.h`.

## Compiler (Termux)

    bash build.sh

Compile l'APK GPX Game sans `git pull`, vérifie sa signature avec `apksigner`
puis remplace atomiquement `gpxgame.apk` dans `~/storage/downloads/GPX/` (ou
`/sdcard/Download/GPX/`, `$GPX` ou `~/GPX/` selon le stockage disponible) ; en cas
d'échec l'ancien APK est conservé. Le dossier `build/` n'est pas utilisé.

### GPU virtuel

Syscalls 11 a 14 : ligne, triangle plein, sprite RGB332 (miroir, echelle) et
cercle plein, dessines en natif par l'emulateur. Ils rendent possibles la 3D
filaire, les polygones plats et les jeux a beaucoup de sprites. Demo :
`games/gpu_demo/main.c`.

### Jeu ZONE ROUGE

Top-down shooter (`games/zone_rouge/main.c`) : joystick pour bouger, A pour tirer
dans la direction visee, vagues d'ennemis, record sauvegarde.

    tools/gpxcc games/zone_rouge/main.c -o builds/zone_rouge.gpxg --pack
- Correctif compilation : ajout du champ `savePath` dans `gpx::Vm` (chemin des sauvegardes .sav).
- GPX Game : capture d'écran (bouton PHOTO, .bmp dans `screens/`), états SAUVER / CHARGER (`<jeu>.sav.state`), API GPX : syscalls 11 à 14 (GPU virtuel), 20/21 (sauvegarde du jeu) et 30 (son : Hz, ms, volume).

### Éclairage de ciel (rendu Vulkan)
`gpx/shaders/vk/scene.frag` calcule l'éclairage ambiant diffus et les reflets à partir d'un ciel procédural (zénith, horizon, sol, soleil) à la place d'un dégradé fixe. Aucune texture ni changement C++. Après toute modification des shaders : `bash tools/gen_vk_shaders.sh` (nécessite `pkg install glslang`).

### Éclairage de ciel (rendu Vulkan)
`gpx/shaders/vk/scene.frag` calcule l'éclairage ambiant diffus et les reflets à partir d'un ciel procédural (zénith, horizon, sol, soleil) à la place d'un dégradé fixe. Aucune texture ni changement C++. Après toute modification des shaders : `bash tools/gen_vk_shaders.sh` (nécessite `pkg install glslang`).
