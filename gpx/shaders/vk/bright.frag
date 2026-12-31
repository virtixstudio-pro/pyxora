#version 450
// Copyright (c) 2026 VIRTIX STUDIO. Tous droits reserves.
layout(location = 0) in vec2 vUV;
layout(location = 0) out vec4 outColor;
layout(set = 0, binding = 0) uniform sampler2D uScene;
layout(push_constant) uniform Pc {
  vec4 p0;
  vec4 p1;
} pc;
void main() {
  vec2 t = pc.p0.xy;
  vec3 c = texture(uScene, vUV + vec2(-t.x, -t.y)).rgb;
  c += texture(uScene, vUV + vec2(t.x, -t.y)).rgb;
  c += texture(uScene, vUV + vec2(-t.x, t.y)).rgb;
  c += texture(uScene, vUV + vec2(t.x, t.y)).rgb;
  c *= 0.25;
  float l = dot(c, vec3(0.2126, 0.7152, 0.0722));
  float k = smoothstep(0.62, 0.9, l);
  outColor = vec4(c * k, 1.0);
}
