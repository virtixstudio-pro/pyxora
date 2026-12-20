# Pyxora : règles pour l'agent

Copyright (c) 2026 VIRTIX STUDIO. Tous droits réservés.

## Le projet
Moteur de jeu 2D en C++17, portable, mobile d'abord. Tout se code et se compile dans Termux (Android), sans Gradle ni NDK.
- pyxora.hpp : le moteur (un seul en-tête, rendu logiciel dans un Canvas ARGB)
- pyxora_ui.hpp : interface (panel, button, slider, toggle) et curseur volume
- platform_x11.cpp : fenêtre X11
- android/ : backend Android (platform_android.cpp, PyxoraActivity.java, build.sh)
- demo.cpp, ui_demo.cpp : démos ; editor.cpp : éditeur de sprites et de scène
Dépôt : github.com/virtixstudio-pro/pyxora

## Commandes
- Bureau : cmake -B build && cmake --build build
- Android : cd android && GAME=../ui_demo.cpp bash build.sh  (sort out/pyxora.apk)

## Règles de travail
1. Une phase à la fois (voir PROMPT.md). À la fin d'une phase : tout compile, résumé de 5 lignes, `git add -A && git commit -m "..."`, puis STOP et attendre l'accord.
2. Ne jamais casser l'API existante : demo.cpp et ui_demo.cpp doivent toujours compiler.
3. Modifications ciblées. Ne pas réécrire un fichier entier sans raison. Ne pas afficher de gros fichiers : lire des extraits (sed -n, grep). Le quota de l'utilisateur part vite.
4. Pas de dépendance lourde. Seules bibliothèques admises : en-têtes uniques (stb_*, ufbx) copiés dans third_party/ avec leur licence, et listés dans THIRD_PARTY.md.
5. Tester ce qui peut l'être : compiler, et écrire de petits tests sans fenêtre (plateforme factice) pour la logique. Dire clairement ce qui n'a pas pu être testé (ex. l'APK sur le téléphone). Ne jamais annoncer « ça marche » sans l'avoir compilé ou exécuté.
6. Poser une question seulement si on est bloqué, une seule à la fois.

## Style : éviter l'allure « générée par IA »
- Aucun emoji dans l'interface, le code, les messages de commit ou le README.
- Pas de dégradés violet/bleu, pas d'effet verre, pas de cartes arrondies avec ombres partout. Palette sobre et sombre, espacements réguliers sur une grille, un seul accent de couleur.
- Vraie police (stb_truetype avec une police libre OFL ou Apache, licence incluse), pas de police pixel pour l'interface. Icônes géométriques dessinées dans le code.
- Commentaires courts, en français, seulement quand ce n'est pas évident. Jamais de commentaire qui répète le code.
- README factuel : ce que ça fait, comment compiler, limites connues. Aucun slogan.
- Noms précis. Pas de classes « Manager » inutiles.

## Légal
- Chaque nouveau fichier source commence par : // Copyright (c) 2026 VIRTIX STUDIO. Tous droits réservés.
- Ajouter un fichier LICENSE « Tous droits réservés » en attendant le choix du propriétaire.
- Unreal Engine n'est pas open source (code consultable, sous licence Epic). Ne jamais en reprendre de code, d'assets, d'icônes, de noms ni de logos. S'inspirer uniquement de principes publics (voir PROMPT.md).
