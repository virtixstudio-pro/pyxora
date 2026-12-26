#!/data/data/com.termux/files/usr/bin/bash
# Usage : bash build.sh (pull, compile l'APK, copie dans GPX/)
set -e
cd "$(dirname "$0")"
OUT="$HOME/storage/downloads/GPX"
[ -d "$HOME/storage/downloads" ] || OUT="$HOME/GPX"
echo "== Recuperation =="; git pull --ff-only 2>&1 | tail -1
echo "== Compilation APK =="
bash android/build_gpxgame.sh > build_apk.log 2>&1 || { tail -20 build_apk.log; echo "ECHEC (log : build_apk.log)"; exit 1; }
mkdir -p "$OUT"; cp android/out_gpxgame/gpxgame.apk "$OUT/"
echo "OK -> $OUT/gpxgame.apk"
