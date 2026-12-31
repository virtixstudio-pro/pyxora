#version 450
// Copyright (c) 2026 VIRTIX STUDIO. Tous droits reserves.
layout(location = 0) in vec3 aPos;
layout(set = 0, binding = 0) uniform Frame {
  mat4 viewProj;
  mat4 lightVP;
  vec4 camPos;
  vec4 lightDir;
  vec4 lightColor;
  vec4 fogColor;
  vec4 fogParams;
  vec4 pointPos[8];
  vec4 pointColor[8];
} u;
layout(push_constant) uniform Pc {
  mat4 model;
} pc;
void main() {
  vec4 c = u.lightVP * pc.model * vec4(aPos, 1.0);
  c.y = -c.y;
  c.z = (c.z + c.w) * 0.5;
  gl_Position = c;
}
