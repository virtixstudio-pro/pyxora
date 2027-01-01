#!/usr/bin/env bash
# Copyright (c) 2026 VIRTIX STUDIO. Tous droits reserves.
# Genere la banque de voix francaises des jeux GPX (WAV mono 16 bits 22,05 kHz)
# avec espeak-ng. Les fichiers produits sont dans assets/voices/vNN.wav.
set -eu
cd "$(dirname "$0")/.."
mkdir -p assets/voices
VOICE=${VOICE:-fr+f3}
gen() {
  id=$1
  shift
  tmp=$(mktemp /tmp/gpxvoice_XXXXXX.wav)
  espeak-ng -v "$VOICE" -s 145 -w "$tmp" "$*"
  cp "$tmp" "assets/voices/v$(printf '%02d' "$id").wav"
  rm -f "$tmp"
}
# 00 a 11 : COC, fichiers deja fournis dans assets/voices (non ecrases).
# 12 a 16 : COC enrichi (ouverture, moto, telephone, cinematique, sauvegarde).
gen 12 "Virtix Studio Coding presente. COC, City of Criminal."
gen 13 "Volez la moto marquee."
gen 14 "Nouveau contrat sur votre telephone."
gen 15 "La ville ne pardonne pas."
gen 16 "Point de sauvegarde."
# 17 a 26 : BRUTAL FIGHTER.
gen 17 "Mesdames et messieurs, bienvenue a Brutal Fighter!"
gen 18 "Que le combat commence!"
gen 19 "Round un."
gen 20 "Round deux."
gen 21 "Round trois."
gen 22 "K.O.!"
gen 23 "Victoire! Bravo champion!"
gen 24 "Attaque speciale!"
gen 25 "Defaite. Revenez plus fort."
gen 26 "Nouveau record!"
# 27 a 31 : LISIERE NOIRE.
gen 27 "Lisiere Noire. Les veilleurs de Noirveine."
gen 28 "Mission accomplie."
gen 29 "La foret vous a tue."
gen 30 "Nouvelle mission."
gen 31 "Sauvegarde effectuee."
du -sh assets/voices
