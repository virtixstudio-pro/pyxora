# Formats GPX, GPXV et GPX25

Ce document decrit les formats lu et produits par Pyxora et GPX Game.
Tous les entiers sont en petit-boutiste (little-endian) sauf mention contraire.

## 1. Jeu GPXG (`.gpxg`, `.pgx`)

Un jeu GPXG est un programme MIPS32 little-endian execute par la VM de
`pyxora_gpx.hpp` (ecran 320x180, 60 images par seconde, budget de
25 000 000 d'instructions par image).

### En-tete (14 octets)

| Offset | Taille | Contenu |
|---|---|---|
| 0x00 | 4 | signature ASCII `GPXG` (`47 50 58 47`) |
| 0x04 | 2 | version : `1`, `2` ou `3` |
| 0x06 | 4 | adresse d'entree (`u32`, en general `0x1000`) |
| 0x0A | 4 | taille du code en octets (`u32`, multiple de 4) |
| 0x0E | N | code machine MIPS32 |

- Version 1 : pas de delais de branchement (comportement de la premiere VM).
- Version 2 : delais de branchement MIPS, instructions etendues (`MUL`, `MADD`,
  `CLZ`, `EXT`, `INS`, `SEB`, `SEH`, `WSBH`, `ROTR`), `SWL`/`SWR` pour les
  ecritures non alignees generees par Clang, et `TEQ` utilise comme verification
  de division par zero.
- Memoire : 1 Mio (`0x000000` a `0x0FFFFF`). Le code est charge a `0x1000`.
  La pile initiale est en `r29 = 0x100000` (pleine, decroissante). `r0` vaut
  toujours 0. Les registres `HI`/`LO` servent a `MULT`/`DIV`/`MADD`.

### Version 3 : metadonnees, logo, resolution et RAM

L'en-tete v3 mesure 40 octets, suivi du titre UTF-8, de l'auteur UTF-8, du logo
bitmap RVBA 8888 et d'un remplissage jusqu'a un multiple de 4, puis du code.
Un logo absent a une largeur et une hauteur nulles. Les dimensions sont limitees
a 512x512 ; titre et auteur a 4096 octets.

| Offset | Taille | Contenu |
|---|---|---|
| 0x0E | 2 | largeur interne (`0` = auto, 320 par defaut) |
| 0x10 | 2 | hauteur interne (`0` = auto, 180 par defaut) |
| 0x12 | 4 | RAM demandee en Mio (`0` = auto, 1 par defaut) |
| 0x16 | 2 | longueur du titre |
| 0x18 | 2 | longueur de l'auteur |
| 0x1A | 2 | largeur du logo |
| 0x1C | 2 | hauteur du logo |
| 0x1E | 4 | taille du logo en octets (`largeur x hauteur x 4`) |
| 0x22 | 2 | format du logo (`0` = RVBA 8888) |
| 0x24 | 4 | reserve (0) |

`tools/gpxcc` garde v2 pour les petits programmes ; `--v3` ou une option
`--title`, `--author`, `--logo`, `--res LxH`, `--width`, `--height`, `--ram`
produit un GPXG v3. Si le code, les donnees et la BSS depassent 1 Mio (ou si
`--ram` est demande), `gpxcc` passe automatiquement en v3 avec la RAM calculee
(1 a 12288 Mio, marge de pile comprise ; code limite a 32 Mo). La VM reserve la
RAM demandee par mmap paresseux (`MAP_NORESERVE`) jusqu'a 12 Go, mais l'adressage
invite MIPS32 reste plafonne a `0xFFF00000` (~4 Go) et l'hote peut plafonner la
valeur selon la RAM de l'appareil (reglage `VMRAM`, `maxAllowedRamMb`).
`gpx/library.hpp` expose titre, auteur, dimensions, RAM et logo pour le
selecteur de jeux ; `pyxora_gpx.hpp` charge et execute les trois versions.

### Appels systeme

`r2` contient le numero, les arguments sont dans `r4`, `r5`, `r6`, `r7` ;
le resultat eventuel revient dans `r2`.

| `r2` | Effet |
|---|---|
| 1 | couleur courante : `r4` rouge, `r5` vert, `r6` bleu (0 a 255) |
| 2 | rectangle plein : `r4` x, `r5` y, `r6` largeur, `r7` hauteur |
| 3 | fin d'image (l'image est presentee, compteur a 60 Hz) |
| 4 | entrees -> `r2` |
| 5 | efface l'ecran avec la couleur courante |
| 7 | affiche `r4` (sans effet dans l'emulateur) |
| 10 | quitte le jeu |
| 11 | ligne : `r4` x0, `r5` y0, `r6` x1, `r7` y1 (couleur courante) |
| 12 | triangle plein : `r4` = adresse de 6 `int32` (x0 y0 x1 y1 x2 y2) |
| 13 | sprite : `r4` adresse, `r5` x, `r6` y, `r7` options |
| 14 | cercle plein : `r4` centre x, `r5` centre y, `r6` rayon (512 max) |
| 20 | charge la sauvegarde : `r4` adresse, `r5` taille (65536 max) -> `r2` octets lus (0 si aucune) |
| 21 | ecrit la sauvegarde : `r4` adresse, `r5` taille (65536 max) -> `r2` = 1 si ecrite |
| 30 | son : `r4` frequence en Hz (40 a 4000), `r5` duree en ms (10 a 2000), `r6` volume (0 a 100) ; suit les reglages de volume et le mode muet, jusqu'a 32 sons par image |
| 31 | voix : `r4` identifiant de banque (0 a 31) ; GPX Game joue `voices/vNN.wav` de ses assets (32 banques, jusqu'a 16 voix par image) |
| 32 | horloge : renvoie en `r2` le temps de l'hote en millisecondes (`gpx_time_ms`) |

GPU virtuel : les syscalls 11 a 14 sont executes en natif par l'emulateur et ne
consomment pas le budget d'instructions. Format d'un sprite : `u16` largeur,
`u16` hauteur, puis largeur x hauteur octets RGB332 (l'octet 0 est transparent).
Options du syscall 13 : bit 0 = miroir horizontal, bits 8 a 11 = echelle (0 ou 1
= x1, jusqu'a 15). En C : `gpx_line`, `gpx_tri`, `gpx_sprite`, `gpx_circle`.

Les sauvegardes sont dans `GPXGame/saves/<jeu>.sav` (un fichier par jeu).
En C : `gpx_save_load(&donnees, sizeof donnees)` et `gpx_save_write(&donnees, sizeof donnees)`.

### Entrees (syscall 4)

Bits d'origine, toujours acceptes :

| Bit | Entree |
|---|---|
| 1 | gauche |
| 2 | droite |
| 4 | haut / A |
| 8 | bas / Escape |
| 16 | B |
| 32 | Z |

L'emulateur GPX Game ajoute des bits etendus et positionne aussi le bit
d'origine correspondant :

| Bit | Entree |
|---|---|
| 64 | haut |
| 128 | bas |
| 256 | gauche |
| 512 | droite |
| 1024 | A |
| 2048 | B |
| 4096 | Z |

Les jeux recents lisent les bits etendus s'ils sont presents et se replient sur
les bits d'origine sinon (voir `GpxPad` dans `tools/gpxlib.h`).

### Jeu minimal

Programme qui quitte immediatement (22 octets) :

```
47 50 58 47 01 00 00 10 00 00 08 00 00 00
0A 00 02 24 0C 00 00 00
```

`addiu r2, r0, 10` (syscall 10) puis `syscall`.

## 2. Conteneurs `.xv` et `.zip`

### `.xv` (XVG1)

| Offset | Taille | Contenu |
|---|---|---|
| 0x00 | 4 | signature ASCII `XVG1` (`58 56 47 31`) |
| 0x04 | 4 | taille du GPXG en octets (`u32`) |
| 0x08 | N | GPXG brut complet |

### `.zip`

Archive ZIP dont les entrees peuvent etre stockees (methode 0) ou compressees
en deflate (methode 8, flux zlib/DEFLATE brut). GPX Game cherche dans l'ordre
un `.xv`, un `.pgx` ou `.gpxg`, un `.bin`, puis un GPXG brut. Le premier jeu
exploitable est charge.

GPX Game accepte aussi un GPXG brut sans conteneur (quelle que soit
l'extension) : seuls les 4 premiers octets `GPXG` comptent.

## 3. Video GPXV (`.gpxv`)

Un fichier GPXV contient des images 320x180 encodees en RGB332 avec
compression RLE par plages.

### En-tete (20 octets)

| Offset | Taille | Contenu |
|---|---|---|
| 0x00 | 4 | signature ASCII `GPXV` |
| 0x04 | 2 | version = 1 (`u16`) |
| 0x06 | 2 | images par seconde (`u16`, 1 a 120) |
| 0x08 | 2 | largeur = 320 (`u16`) |
| 0x0A | 2 | hauteur = 180 (`u16`) |
| 0x0C | 4 | nombre d'images (`u32`) |
| 0x10 | 4 | drapeaux (`u32`, 0) |
| 0x14 | ... | images |

Chaque image commence par sa taille en octets (`u32`), suivie de paires :

- `count` : nombre de pixels identiques consecutifs, de 1 a 255 ;
- `couleur` : code RGB332, `rrrgggbb` (3 bits rouge, 3 bits vert, 2 bits bleu).

La somme des `count` doit valoir exactement 57 600 (320 x 180). Le dernier code
RGB332 est etendu ainsi : `r = (c >> 5) * 255 / 7`, `g = ((c >> 2) & 7) * 255 / 7`,
`b = (c & 3) * 255 / 3`.

Outils :

- `python3 tools/gpxv_tool.py demo demos/video_demo.gpxv --frames 30 --fps 15`
- `python3 tools/gpxv_tool.py from-ppm sortie.gpxv --fps 24 img1.ppm img2.ppm ...`
- `python3 tools/gpxv_tool.py info fichier.gpxv`
- `tools/gpxv_capture.cpp` capture un jeu `.gpxg` vers `.gpxv`

`gpxv_demo.hpp` embarque la mini-video de demonstration affichee en haut a droite
de l'accueil de GPX Game : c'est une capture de `builds/ruine_perf.gpxg` (jeu
VILLE EN RUINE, test de performance) produite par `tools/gpxv_capture`. GPX Game detecte `GPXV` a la place de `GPXG` dans le
chargeur et affiche la video en boucle ; le pad est masque et les reglages de
lissage s'appliquent. La video est lue depuis la memoire (aucun fichier externe
requis).

## 4. Niveau 3D `.gpx25`

Format texte, une instruction par ligne. Version courante : 3 (les versions 1
et 2 restent reconnues).

```
GPX25 3
NAME Mon niveau
MODE 0
TIME 120
SIZE 12 12
T col row kind height
OBJ type x y
END
```

- `MODE` : 0 aventure, 1 course, 2 arene, 3 smash.
- `TIME` : duree en secondes (10 a 600).
- `SIZE` : largeur et hauteur de la grille (1 a 32).
- `T` : `kind` 0 herbe, 1 pierre, 2 bois, 3 eau, 4 lave, 5 mur ; `height`
  de 0 a 6. Eau, lave et murs bloquent la marche ; l'eau et la lave se
  sautent mais y atterrir coute une vie.
- `OBJ` : type 0 depart, 1 piece, 2 slime, 3 caisse, 4 sortie, 5 coeur, 6 pic.
  Les coordonnees `x` et `y` sont flottantes dans la grille.
- La sortie ne s'ouvre qu'apres toutes les pieces.

### Export GPX depuis un niveau 3D

`tools/gpx25_engine.c` est compile une fois en modele GPXG (`gpx25_template.hpp`,
genere par `tools/gen_gpx25_template.py`). A l'export, `pyxora_gpx25_export.hpp`
ajoute apres le code les donnees de la scene : dimensions, mode, temps, nombre
d'objets, longueur du nom, tableaux de types (1024 octets), hauteurs
(1024 octets), objets (type, x*256, y*256 en `u32`) et nom UTF-8 nul.

Bouton `EXPORT GPX` dans l'onglet `3D` de Pyxora Studio : ecrit `export.gpxg`
et `export.xv` (dans `Download` sur Android, dossier courant sur X11).

En ligne de commande :

    g++ -std=c++17 -O2 -I. tools/gpx25_export.cpp -o /tmp/opencode/gpx25_export
    /tmp/opencode/gpx25_export niveau.gpx25 sortie --xv --zip

Produit `sortie.gpxg`, et avec options `sortie.xv` et/ou `sortie.zip`
(archive stockee contenant `niveau.gpxg`).

## 5. Chaine de compilation C -> GPXG (`tools/gpxcc`)

Prerequis : `clang` capable de cibler MIPS32, `ld.lld`, `llvm-objcopy`.

    tools/gpxcc jeu.c -o jeu.gpxg --pack

- Cible `mipsel-unknown-none`, `-march=mips32 -mabi=32 -mno-abicalls -fno-pic -G0`,
  sans libc (`-ffreestanding -nostdlib`), optimisation `-O2`.
- Linker script `tools/gpx.ld` : `.text`/`.rodata`/`.data` a `0x1000`,
  `.bss` non charge a `0x70000`.
- `tools/gpxcc` verifie chaque instruction produite par rapport a la liste
  supportee par la VM (y compris `SWL`/`SWR`/`LWL`/`LWR` et `TEQ`) puis ecrit
  l'en-tete GPXG version 2, ou version 3 avec les options de metadonnees.
- `--ram N` demande N Mio (1 a 12288) ; sans option, la RAM est calculee
  automatiquement (code + donnees + BSS + marge de pile).
- `--pack` produit aussi `<sortie>.xv` et `<sortie>.zip` (deflate).
- `-I dossier` ajoute un dossier d'inclusion ; `--keep` conserve les fichiers
  temporaires (ELF, binaire).

`tools/gpxlib.h` fournit les appels systeme (`gpx_color`, `gpx_rect`,
`gpx_frame`, `gpx_input`, `gpx_cls`, `gpx_quit`, `gpx_print`), un rectangle
colore `gpx_box`, l'ecran `gpx_clear`, le texte bitmap `gpx_text`/`gpx_num`/
`gpx_text_center`, une barre `gpx_bar` sans division, un generateur `gpx_rand`
la lecture unifiee du pad `GpxPad` (`gpx_read_pad`) et l'horloge `gpx_time_ms()`. La police bitmap 5x7
est dans `tools/gpx_font.h` (genere par `tools/gen_font.py`) et couvre les
majuscules, chiffres et ponctuation.

## 6. Jeu OPERATION AURORE

`games/operation_aurore/main.c` est un shoot'em up complet ecrit pour la VM :
titre, cinematique en trois pages, briefing, deux vagues de drones, boss en
deux phases, bombes, dash, particules, HUD, ecrans de victoire/defaite et
debriefing avec rang.

    tools/gpxcc games/operation_aurore/main.c -o builds/operation_aurore.gpxg --pack

Produit `builds/operation_aurore.gpxg`, `.xv` et `.zip` (environ 39 Ko de code).
Commandes : joystick ou fleches pour deplacer, `A` (ou tir maintenu) pour tirer
et valider, `B` pour le dash / passer, `Z` pour la bombe.

## 7. Rendu et interface

- La VM et GPXV sont dessines dans un framebuffer 320x180 et affiches en 3x
  (960x540). Le lissage bilineaire est actif par defaut (`Settings::smooth = true`)
  et les scanlines sont desactivees par defaut.
- L'interface de GPX Game et de Pyxora Studio n'est plus en pixel art : police
  vectorielle TTF anticranteed integree sous forme de sous-ensemble DejaVu Sans
  Condensed (`pyxora_font.hpp`, rasterisation `imstb_truetype.h`), boutons et
  panneaux a coins arrondis lisses, curseur vectoriel, curseurs et
  interrupteurs anticrantees. Les textes UTF-8 (accents francais) sont geres.
- La police bitmap 5x7 de `Pyxora::text` reste utilisee uniquement en repli si
  le TTF ne peut pas etre charge ; `gpx_text` dans les jeux GPX conserve la
  police bitmap 5x7 propre a la VM 320x180.
- Regenerer la police : `python3 tools/gen_ui_font.py` (necessite fontTools).

## 8. GPXC et executables GPX3

`tools/gpxc` compile un langage type en executables `GPX3`, sans remplacer
GPXG v1/v2 : les deux formats coexistent.

    tools/gpxc jeu.gpx -o jeu.gpx3
    tools/gpxc --check jeu.gpx3

Le source accepte `fn`, `let` (immuable), `var`, `int`, `bool`, `void`, `if`,
`else`, `while`, `return`, les fonctions avec recursion, les operateurs
arithmetiques et logiques, et les primitives `clear`, `color`, `rect`,
`frame`, `input`, `sound`, `quit`. `main` doit etre declare
`fn main() -> int`. Les erreurs indiquent `fichier:ligne:colonne`.

`GPX3` version 1 : en-tete de 64 octets (signature `GPX3`, version u16,
drapeaux u16, taille d'en-tete u32, somme FNV-1a u32 des octets apres
l'en-tete, taille totale u32, index de `main` u32, nombre de sections u32),
suivi d'une table de sections `(type u32, offset u32, taille u32)` alignees
sur 4 octets : fonctions (1), code (2) et debogage (3). Chaque instruction
fait 8 octets (opcode u8, trois octets reserves nuls, operande i32). Le
chargeur valide la somme de controle, les bornes, les opcodes, les sauts et
les variables locales avant execution. Le compilateur effectue le pliage des
constantes, simplifie les operations neutres et supprime le code inatteignable.

La machine GPX3 (`gpx/runtime.hpp`) est une pile 32 bits, framebuffer
320x180, budget de 5 000 000 instructions par image, sans partage de code
avec la VM MIPS GPXG. `clear` et `rect` dessinent dans le framebuffer,
`input` renvoie le masque de boutons, `sound` emet un evenement
(frequence, duree, volume), `frame` rend la main et `quit` termine.

GPX Game importe, scanne et execute les `.gpx3` a cote des formats
historiques. `saveState`/`loadState` serialisent un instantane verifie
(pile, cadres, compteur, framebuffer) avec la signature du programme.
La sauvegarde d'etat GPX3 est stockee dans le meme dossier que celle
de la VM GPXG.
