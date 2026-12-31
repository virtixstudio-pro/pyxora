#version 450
// Copyright (c) 2026 VIRTIX STUDIO. Tous droits reserves.
layout(location = 0) in vec4 vColor;
layout(location = 1) in vec2 vUV;
layout(location = 0) out vec4 outColor;
void main() {
  vec2 d = vUV * 2.0 - 1.0;
  float a = smoothstep(0.5, 0.12, length(d));
  outColor = vec4(vColor.rgb, vColor.a * a);
}
