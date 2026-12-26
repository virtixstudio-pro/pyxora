#!/data/data/com.termux/files/usr/bin/bash
# Usage : bash build.sh  (recupere, compile, copie dans GPX/)
set -e
cd "$(dirname "$0")"

OUT="$HOME/storage/downloads/GPX"
[ -d "$HOME/storage/downloads" ] || OUT="$HOME/GPX"
BUILD=build_termux

echo "== Recuperation =="
git pull --ff-only 2>&1 | tail -1

echo "== Compilation =="
cmake -S . -B "$BUILD" -DCMAKE_BUILD_TYPE=Release > /dev/null
if ! cmake --build "$BUILD" --target gpxgame -j"$(nproc)" > "$BUILD/build.log" 2>&1; then
  grep -E "error" "$BUILD/build.log" | head -20
  echo "ECHEC de la compilation (log : $BUILD/build.log)"
  exit 1
fi

echo "== Copie =="
BIN=$(find "$BUILD" -maxdepth 2 -type f -name gpxgame | head -1)
mkdir -p "$OUT"
rm -f "$OUT/gpxgame"
cp "$BIN" "$OUT/gpxgame"
echo "OK -> $OUT/gpxgame"
