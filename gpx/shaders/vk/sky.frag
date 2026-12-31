#version 450
// Copyright (c) 2026 VIRTIX STUDIO. Tous droits reserves.
layout(location = 0) in vec2 vUV;
layout(location = 0) out vec4 outColor;
layout(push_constant) uniform Pc {
  vec4 top;
  vec4 bottom;
} pc;
void main() {
  outColor = vec4(mix(pc.top.rgb, pc.bottom.rgb, clamp(vUV.y, 0.0, 1.0)), 1.0);
}
