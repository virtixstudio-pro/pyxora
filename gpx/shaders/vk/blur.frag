#version 450
// Copyright (c) 2026 VIRTIX STUDIO. Tous droits reserves.
layout(location = 0) in vec2 vUV;
layout(location = 0) out vec4 outColor;
layout(set = 0, binding = 0) uniform sampler2D uTex;
layout(push_constant) uniform Pc {
  vec4 p0;
  vec4 p1;
} pc;
void main() {
  vec2 d = pc.p0.xy;
  vec3 c = texture(uTex, vUV).rgb * 0.227027;
  c += (texture(uTex, vUV + d * 1.384615).rgb +
        texture(uTex, vUV - d * 1.384615).rgb) * 0.3162162;
  c += (texture(uTex, vUV + d * 3.230769).rgb +
        texture(uTex, vUV - d * 3.230769).rgb) * 0.0702703;
  outColor = vec4(c, 1.0);
}
