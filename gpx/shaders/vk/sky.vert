#version 450
// Copyright (c) 2026 VIRTIX STUDIO. Tous droits reserves.
layout(location = 0) out vec2 vUV;
void main() {
  vec2 p = vec2(float((gl_VertexIndex << 1) & 2), float(gl_VertexIndex & 2)) * 2.0 - 1.0;
  vUV = p * 0.5 + 0.5;
  gl_Position = vec4(p, 0.0, 1.0);
}
