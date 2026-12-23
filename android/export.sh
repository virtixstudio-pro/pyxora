#!/usr/bin/env bash
# Copyright (c) 2026 VIRTIX STUDIO. Tous droits réservés.
# Construit un APK jouable a partir d'un projet .pyx (player.cpp + game.pyx).
set -eu
if [ $# -lt 1 ]; then
  echo "Usage: $0 projet.pyx [sortie.apk]"
  exit 1
fi
ORIG=$(pwd)
PROJECT=$1
case "$PROJECT" in /*) ;; *) PROJECT="$ORIG/$PROJECT" ;; esac
[ -f "$PROJECT" ] || { echo "Projet introuvable: $PROJECT"; exit 1; }
OUT_APK=${2:-$(dirname "$PROJECT")/game.apk}
case "$OUT_APK" in /*) ;; *) OUT_APK="$ORIG/$OUT_APK" ;; esac
cd "$(dirname "$0")"
SRC=$(cd .. && pwd)
WORK=$(mktemp -d "${TMPDIR:-/tmp}/pyxora_apk.XXXXXX")
trap 'rm -rf "$WORK"' EXIT
mkdir -p "$WORK/assets"
cp "$PROJECT" "$WORK/assets/game.pyx"
GAME="$SRC/player.cpp" ASSETS="$WORK/assets" OUT="$WORK/out" bash "$SRC/android/build.sh"
cp "$WORK/out/pyxora.apk" "$OUT_APK"
ls -lh "$OUT_APK"
