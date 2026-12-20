# Mission : faire de Pyxora un vrai moteur de jeux 2D, monstrueusement facile

Lis AGENTS.md d'abord. Travaille phase par phase.

## Phase 1 : curseur volume, présent par défaut
L'état est peut-être partiel : commence par `git status`, `git diff --stat` et `grep -n "volCursor\|VolUp" pyxora.hpp pyxora_ui.hpp android/*`, puis termine le travail.
- Le curseur est un vrai pointeur de souris (flèche), visible dès le lancement. Il se cache au toucher de l'écran et réapparaît à l'appui sur Volume.
- Vol+ / Vol- (appui court) : élément suivant / précédent, en boucle. Appui long sur Vol+ : valider. Sur un curseur (slider) : valider entre en mode réglage, Vol+ / Vol- font +/- 5 %, un appui long sort du réglage.
- Android : l'activité intercepte VOLUME_UP et VOLUME_DOWN tant que le curseur est actif. Un interrupteur dans les paramètres le désactive, et ce choix est mémorisé entre deux lancements.
- Fini quand : tests sans fenêtre OK, APK construit, et liste des vérifications à faire à la main sur téléphone.

## Phase 2 : API 2D ultra simple
Objectif : un jeu complet en moins de 20 lignes. À fournir :
- images PNG (stb_image), feuilles de sprites, animations
- entités (position, vitesse, collisions), tilemap, caméra, scènes (menu, jeu)
- entrées unifiées, par exemple g.axisX(), qui marchent au clavier ET au toucher
- boutons virtuels à l'écran (croix directionnelle, boutons d'action), activables en une ligne
- son (Android : AudioTrack via JNI), sauvegarde simple, particules, tweens
Exemple de cible (à adapter, mais garder cet esprit) :
    Pyxora g("Mon jeu", 640, 480);
    auto hero = g.entity("hero.png", 100, 300);
    return g.run([&](Pyxora& g) { hero.x += g.axisX() * 200 * g.dt(); g.draw(hero); });
- Écrire 3 petits jeux d'exemple (plateforme, tir, puzzle) pour valider que l'API est vraiment facile.

## Phase 3 : éditeur visuel (refaire editor.cpp avec pyxora_ui.hpp)
- Panneaux : Viewport (la scène), Hiérarchie, Détails, Navigateur de contenu. C'est un principe d'organisation courant, pas une copie d'un éditeur précis.
- Toucher un objet ouvre ses propriétés avec des CURSEURS, pas de champs de texte carrés. Un objet déclare ses propriétés : entity.prop("vie", 100, 0, 100).
- Bouton Jouer qui lance le jeu dans l'éditeur, sauvegarde et chargement (project.pyx), tout utilisable au doigt et avec le curseur volume.

## Phase 4 : backend GPU (OpenGL ES 3 via EGL)
- Les en-têtes sont dans $PREFIX/include (EGL, GLES3). Vérifier si on peut lier avec les bibliothèques système (/system/lib64/libEGL.so, libGLESv3.so). Garder le rendu logiciel en secours.
- Même API de jeu. Rendu des sprites par lots. La démo doit donner le même résultat sur les deux backends.

## Phase 5 : 3D (NE PAS COMMENCER sans accord explicite)
Vec3/Mat4, caméra, chargement glTF et FBX (ufbx), matériaux PBR, ombres, tone mapping, bloom.
