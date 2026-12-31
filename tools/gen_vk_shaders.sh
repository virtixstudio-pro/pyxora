#!/usr/bin/env bash
# Copyright (c) 2026 VIRTIX STUDIO. Tous droits reserves.
# Compile les shaders GLSL Vulkan en SPIR-V et regenere gpx/vk_shaders.hpp.
set -euo pipefail
cd "$(dirname "$0")/.."
out=gpx/vk_shaders.hpp
tmp=$(mktemp -d)
trap 'rm -rf "$tmp"' EXIT
{
  echo "// Copyright (c) 2026 VIRTIX STUDIO. Tous droits reserves."
  echo "// Genere par tools/gen_vk_shaders.sh depuis gpx/shaders/vk/*.glsl."
  echo "#pragma once"
  echo "#include <cstdint>"
  echo "namespace gpxvk {"
  gen() {
    local sym="$1" file="$2"
    glslangValidator -V --vn "$sym" "gpx/shaders/vk/$file" -o "$tmp/$sym.h" >/dev/null
    grep -v -E '^[[:space:]]*(#pragma|//|$)' "$tmp/$sym.h"
    echo
  }
  gen kSceneVS scene.vert
  gen kSceneFS scene.frag
  gen kDepthVS depth.vert
  gen kDepthFS depth.frag
  gen kSkyVS sky.vert
  gen kSkyFS sky.frag
  gen kPostVS post.vert
  gen kBrightFS bright.frag
  gen kBlurFS blur.frag
  gen kCompositeFS composite.frag
  gen kParticleVS particle.vert
  gen kParticleFS particle.frag
  echo "}  // namespace gpxvk"
} > "$out"
echo "OK $out"
