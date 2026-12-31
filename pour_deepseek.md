## Tâches pour DeepSeek (OpenCode)

À exécuter dans l'ordre. Lire seulement les extraits utiles des fichiers, pas de gros `cat`. Après chaque tâche : mettre à jour ce README, `git add -A`, commit, et NE PAS push sans demande de l'utilisateur.

- [ ] GPXG v3 : en-tête avec titre, auteur, logo (bitmap), résolution L×H (0 = auto), RAM demandée (0 = auto) ; v1/v2 restent compatibles (`pyxora_gpx.hpp`, `tools/gpxcc`)
- [ ] RAM de la VM réglable (1, 2, 3 Go…) en mode Auto, mmap paresseux, plafond selon la RAM du téléphone et 32/64 bits
- [ ] Résolution automatique selon le jeu, mise à l'échelle sur l'écran
- [ ] Récents : affichage grille / liste, logo + titre + auteur, sections en haut, icône d'aide « ! » dans un cercle
- [ ] Bouton Jeu : recherche ciblée dans Download et autres dossiers
- [ ] Backends Vulkan et GLES (Vulkan si dispo, sinon GLES, choix au lancement)
- [ ] ABI : arm64-v8a, armeabi-v7a, x86_64
- [ ] Stores, puis rendu 3D réaliste
