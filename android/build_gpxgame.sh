#!/usr/bin/env bash
# Copyright (c) 2026 VIRTIX STUDIO. Tous droits réservés.
# Construit l'APK GPX Game (com.virtix.gpxgame) avec gpxgame.cpp.
set -eu
cd "$(dirname "$0")"
OUT=${OUT:-out_gpxgame} \
ASSETS=${ASSETS:-../assets} \
GAME=${GAME:-../gpxgame.cpp} \
ACTIVITY=GpxActivity \
JAVA_SRC=GpxActivity.java \
JAVA_PKG=com/virtix/gpxgame \
MANIFEST=GpxManifest.xml \
APP_ID=com.virtix.gpxgame \
JNI_CLASS=com_virtix_gpxgame_GpxActivity \
APK_NAME=gpxgame.apk \
bash build.sh
