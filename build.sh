#!/data/data/com.termux/files/usr/bin/bash
# Copyright (c) 2026 VIRTIX STUDIO. Tous droits reserves.
# Usage : bash build.sh
# Compile l'APK sans git pull puis remplace l'ancien dans sdcard/Download/GPX
# uniquement si la compilation et la verification de signature reussissent.
set -eu
cd "$(dirname "$0")"

OUT=""
if [ -n "${GPX:-}" ]; then
  OUT="$GPX"
elif [ -n "${sdcard:-}" ] && [ -d "$sdcard/Download" ]; then
  OUT="$sdcard/Download/GPX"
elif [ -d "$HOME/storage/downloads" ]; then
  OUT="$HOME/storage/downloads/GPX"
elif [ -d /sdcard/Download ]; then
  OUT="/sdcard/Download/GPX"
elif [ -d /sdcard/download ]; then
  OUT="/sdcard/download/GPX"
else
  OUT="$HOME/GPX"
fi

echo "== Compilation APK =="
if ! bash android/build_gpxgame.sh > build_apk.log 2>&1; then
  tail -20 build_apk.log
  echo "ECHEC (log : build_apk.log) - ancien APK conserve"
  exit 1
fi

APK="android/out_gpxgame/gpxgame.apk"
if [ ! -s "$APK" ]; then
  echo "ECHEC : APK absent ou vide - ancien APK conserve"
  exit 1
fi
if command -v apksigner >/dev/null 2>&1; then
  if ! apksigner verify "$APK" >/dev/null 2>&1; then
    echo "ECHEC : signature APK invalide - ancien APK conserve"
    exit 1
  fi
fi

mkdir -p "$OUT"
TMP="$OUT/.gpxgame.apk.tmp.$$"
trap 'rm -f "$TMP"' EXIT
cp "$APK" "$TMP"
chmod 644 "$TMP"
mv -f "$TMP" "$OUT/gpxgame.apk"
trap - EXIT
echo "OK -> $OUT/gpxgame.apk"
