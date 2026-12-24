#!/usr/bin/env bash
# Copyright (c) 2026 VIRTIX STUDIO. Tous droits réservés.
# Compilation locale de l'APK Pyxora (clang++, aapt2, javac, d8, apksigner).
set -eu
cd "$(dirname "$0")"

OUT=${OUT:-out}
ASSETS=${ASSETS:-../assets}
APP_ID=${APP_ID:-com.virtix.pyxora}
ACTIVITY=${ACTIVITY:-PyxoraActivity}
JAVA_SRC=${JAVA_SRC:-PyxoraActivity.java}
JAVA_PKG=${JAVA_PKG:-com/virtix/pyxora}
MANIFEST=${MANIFEST:-AndroidManifest.xml}
JNI_CLASS=${JNI_CLASS:-com_virtix_pyxora_PyxoraActivity}
APK_NAME=${APK_NAME:-pyxora.apk}
if [ ! -f "$JAVA_SRC" ]; then
  echo "Source Java introuvable : $JAVA_SRC"; exit 1
fi
if [ ! -f "$MANIFEST" ]; then
  echo "Manifeste introuvable : $MANIFEST"; exit 1
fi
rm -rf "$OUT"
mkdir -p "$OUT/lib/arm64-v8a" "$OUT/cls"

if [ -z "${PREFIX:-}" ]; then
  CLANG_BIN=$(command -v clang++ || true)
  if [ -n "$CLANG_BIN" ]; then
    PREFIX=$(cd "$(dirname "$CLANG_BIN")/.." && pwd)
  fi
fi
[ -n "${PREFIX:-}" ] && [ -d "$PREFIX/include" ] || {
  echo "PREFIX introuvable (export PREFIX=/data/data/com.termux/files/usr)"; exit 1;
}

if [ -z "${ANDROID_JAR:-}" ]; then
  for c in \
    "${HOME:-/root}"/Android/Sdk/platforms/android-*/android.jar \
    /data/data/com.termux/files/home/Android/Sdk/platforms/android-*/android.jar \
    /opt/android-sdk/platforms/android-*/android.jar \
    "$PREFIX/share/java/android.jar" \
    "$PREFIX/share/aapt/android.jar"; do
    if [ -f "$c" ]; then ANDROID_JAR="$c"; break; fi
  done
fi
[ -n "${ANDROID_JAR:-}" ] && [ -f "$ANDROID_JAR" ] || {
  echo "android.jar introuvable (export ANDROID_JAR=...)"; exit 1;
}

JH=$PREFIX/include
clang++ -std=c++17 -O2 -fPIC -shared -I.. \
  -idirafter "$JH" -idirafter "$JH/linux" \
  -DGPX_JNI_CLASS="$JNI_CLASS" \
  -Dmain=pyxora_main platform_android.cpp "${GAME:-../editor.cpp}" \
  ../pyxora_imgui.cpp \
  ../third_party/imgui/imgui.cpp ../third_party/imgui/imgui_draw.cpp \
  ../third_party/imgui/imgui_tables.cpp ../third_party/imgui/imgui_widgets.cpp \
  -o "$OUT/lib/arm64-v8a/libpyxora.so"
cp "$PREFIX/lib/libc++_shared.so" "$OUT/lib/arm64-v8a/"

AA=""
[ -d "$ASSETS" ] && AA="-A $ASSETS"
aapt2 link -o "$OUT/base.apk" -I "$ANDROID_JAR" \
  --manifest "$MANIFEST" --min-sdk-version 24 --target-sdk-version 33 $AA
javac --release 8 -cp "$ANDROID_JAR" -d "$OUT/cls" "$JAVA_SRC"
d8 --lib "$ANDROID_JAR" --output "$OUT" "$OUT/cls/$JAVA_PKG/"*.class
(cd "$OUT" && zip -q -r base.apk classes.dex lib)

KS=${PYXORA_KS:-}
if [ -z "$KS" ]; then
  HOME_TERMUX=$(cd ../.. && pwd)
  REPO_PARENT=$(cd .. && pwd)
  for c in "$HOME_TERMUX/pyxora.jks" "$HOME/pyxora.jks" "$REPO_PARENT/pyxora.jks" "./pyxora.jks"; do
    if [ -f "$c" ]; then KS="$c"; break; fi
  done
fi
if [ -z "$KS" ]; then
  KS="$HOME/pyxora.jks"
  keytool -genkeypair -keystore "$KS" -alias pyx -keyalg RSA -keysize 2048 \
    -validity 10000 -storepass android -keypass android -dname "CN=Pyxora"
fi
apksigner sign --ks "$KS" --ks-pass pass:android --key-pass pass:android \
  --out "$OUT/$APK_NAME" "$OUT/base.apk"
echo "Application : $APP_ID ($ACTIVITY)"
ls -lh "$OUT/$APK_NAME"
