#version 450
// Copyright (c) 2026 VIRTIX STUDIO. Tous droits reserves.
layout(location = 0) in vec3 aPos;
layout(location = 1) in vec3 aNormal;
layout(location = 2) in vec3 aTangent;
layout(location = 3) in vec2 aUV;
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
layout(push_constant) uniform Draw {
  mat4 model;
  vec4 baseColor;
  vec4 params;
  vec4 flags;
  vec4 extra;
} pc;
layout(location = 0) out vec3 vWorld;
layout(location = 1) out vec3 vNormal;
layout(location = 2) out vec3 vTangent;
layout(location = 3) out vec2 vUV;
void main() {
  vec4 w = pc.model * vec4(aPos, 1.0);
  vWorld = w.xyz;
  mat3 nm = mat3(pc.model);
  vNormal = nm * aNormal;
  vTangent = nm * aTangent;
  vUV = aUV;
  vec4 c = u.viewProj * w;
  c.y = -c.y;
  c.z = (c.z + c.w) * 0.5;
  gl_Position = c;
}
