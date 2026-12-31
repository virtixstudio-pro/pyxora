#version 450
// Copyright (c) 2026 VIRTIX STUDIO. Tous droits reserves.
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
layout(set = 1, binding = 0) uniform sampler2D uAlbedo;
layout(set = 1, binding = 1) uniform sampler2D uNormalTex;
layout(set = 1, binding = 2) uniform sampler2D uRoughTex;
layout(set = 1, binding = 3) uniform sampler2D uShadowMap;
layout(location = 0) in vec3 vWorld;
layout(location = 1) in vec3 vNormal;
layout(location = 2) in vec3 vTangent;
layout(location = 3) in vec2 vUV;
layout(location = 0) out vec4 outColor;

vec3 srgbToLinear(vec3 c) {
  return mix(c / 12.92, pow((c + 0.055) / 1.055, vec3(2.4)), step(vec3(0.04045), c));
}
vec3 linearToSrgb(vec3 c) {
  c = max(c, vec3(0.0));
  return mix(c * 12.92, 1.055 * pow(c, vec3(1.0 / 2.4)) - 0.055, step(vec3(0.0031308), c));
}
float acesTone(float x) {
  return clamp((x * (2.51 * x + 0.03)) / (x * (2.43 * x + 0.59) + 0.14), 0.0, 1.0);
}
float shadowFactor(vec3 world, float NdotL) {
  if (u.lightColor.w < 0.5) return 1.0;
  vec4 lc = u.lightVP * vec4(world, 1.0);
  vec3 p = lc.xyz / lc.w;
  // Carte de profondeur Vulkan : Y retourne par la rasterisation.
  vec2 uv = vec2(p.x * 0.5 + 0.5, 0.5 - p.y * 0.5);
  if (uv.x < 0.0 || uv.x > 1.0 || uv.y < 0.0 || uv.y > 1.0) return 1.0;
  float z = p.z * 0.5 + 0.5;
  float bias = max(0.0028 * (1.0 - NdotL), 0.0011);
  float sum = 0.0;
  for (int y = -1; y <= 1; y++) {
    for (int x = -1; x <= 1; x++) {
      vec2 o = vec2(float(x), float(y)) * u.fogParams.y;
      float d = texture(uShadowMap, uv + o).r;
      sum += (z - bias <= d) ? 1.0 : 0.0;
    }
  }
  return sum / 9.0;
}
vec3 shadeLight(vec3 N, vec3 V, vec3 L, vec3 radiance, vec3 base, vec3 F0,
                float a2, float k, float oneMinusK, float gvDen, float NdotV,
                float invMetal, float NdotL) {
  vec3 vl = V + L;
  float invVL = inversesqrt(max(dot(vl, vl), 1e-8));
  float NdotH = max(0.0, dot(N, vl) * invVL);
  float VdotH = max(0.0, dot(V, L) * invVL + NdotV * invVL);
  float nh2 = NdotH * NdotH;
  float den = nh2 * (a2 - 1.0) + 1.0;
  float specDen = 12.5663706 * den * den * (NdotL * oneMinusK + k) * gvDen + 1e-10;
  float specScale = a2 / specDen;
  float f5 = pow(1.0 - clamp(VdotH, 0.0, 1.0), 5.0);
  vec3 F = F0 + (vec3(1.0) - F0) * f5;
  return ((vec3(1.0) - F) * invMetal * base * 0.318309886 + specScale * F) * radiance * NdotL;
}
vec3 skyColor(vec3 d, vec3 sun, float sunAmt) {
  float h = d.y;
  vec3 c = mix(vec3(0.62, 0.74, 0.92), vec3(0.16, 0.34, 0.80), sqrt(clamp(h, 0.0, 1.0)));
  c = mix(c, vec3(0.16, 0.14, 0.12), smoothstep(0.0, 0.2, -h));
  float s = max(dot(d, sun), 0.0);
  c += vec3(1.0, 0.85, 0.6) * (pow(s, 8.0) * 0.2 + pow(s, 256.0) * 3.0) * sunAmt;
  return c;
}
vec3 skyIrr(vec3 n, vec3 sun) {
  vec3 t = abs(n.y) < 0.99 ? vec3(0.0, 1.0, 0.0) : vec3(1.0, 0.0, 0.0);
  vec3 b1 = normalize(cross(t, n));
  vec3 b2 = cross(n, b1);
  vec3 a = skyColor(n, sun, 0.0) * 2.0;
  a += skyColor(normalize(n + b1), sun, 0.0);
  a += skyColor(normalize(n - b1), sun, 0.0);
  a += skyColor(normalize(n + b2), sun, 0.0);
  a += skyColor(normalize(n - b2), sun, 0.0);
  return a * (1.0 / 6.0);
}
vec3 skySpec(vec3 r, float rough, vec3 sun) {
  float sharp = (1.0 - rough) * (1.0 - rough);
  return mix(skyColor(r, sun, sharp), skyIrr(r, sun), smoothstep(0.1, 0.9, rough));
}

void main() {
  vec2 uv = vUV * pc.extra.yz;
  vec3 albedoTex = texture(uAlbedo, uv).bgr;
  if (pc.flags.w > 0.5) {
    outColor = vec4(pc.flags.x > 0.5 ? albedoTex : pc.baseColor.rgb, 1.0);
    return;
  }
  vec3 base = pc.baseColor.rgb;
  if (pc.flags.x > 0.5) base *= srgbToLinear(albedoTex);
  vec3 N = normalize(vNormal);
  vec3 nmSample = texture(uNormalTex, uv).bgr;
  if (pc.flags.y > 0.5) {
    vec3 nm = nmSample * 2.0 - 1.0;
    vec3 T = vTangent - N * dot(N, vTangent);
    if (dot(T, T) < 1e-8) T = vec3(1.0, 0.0, 0.0);
    T = normalize(T);
    vec3 B = cross(N, T);
    N = normalize(T * (nm.x * pc.params.z) + B * (nm.y * pc.params.z) + N * nm.z);
  }
  float rough = pc.params.x;
  if (pc.flags.z > 0.5) {
    float rm = texture(uRoughTex, uv).bgr.r;
    rough = clamp(rough * rm, 0.04, 1.0);
  }
  float metal = pc.params.y;
  vec3 toCam = u.camPos.xyz - vWorld;
  float dist = length(toCam);
  vec3 V = toCam / max(dist, 1e-5);
  float NdotV = max(0.001, dot(N, V));
  float invMetal = 1.0 - metal;
  vec3 F0 = vec3(0.04) + (base - vec3(0.04)) * metal;
  float alpha = rough * rough;
  float a2 = alpha * alpha;
  float k = (rough + 1.0) * (rough + 1.0) * 0.125;
  float oneMinusK = 1.0 - k;
  float gvDen = NdotV * oneMinusK + k;
  vec3 Lo = vec3(0.0);

  if (dot(u.lightColor.rgb, vec3(1.0)) > 1e-5) {
    vec3 L = normalize(-u.lightDir.xyz);
    float NdotL = dot(N, L);
    if (NdotL > 0.0) {
      float shadow = shadowFactor(vWorld, NdotL);
      Lo += shadeLight(N, V, L, u.lightColor.rgb, base, F0, a2, k, oneMinusK, gvDen,
                       NdotV, invMetal, NdotL) * shadow;
    }
  }
  for (int i = 0; i < 8; i++) {
    if (i >= int(u.camPos.w + 0.5)) break;
    vec3 toL = u.pointPos[i].xyz - vWorld;
    float d2 = dot(toL, toL);
    float r = u.pointPos[i].w;
    if (d2 >= r * r || d2 < 1e-8) continue;
    float invD = inversesqrt(d2);
    float dd = d2 * invD;
    float att = 1.0 - dd / r;
    att = att * att / (1.0 + d2 * 0.12);
    vec3 L = toL * invD;
    float NdotL = dot(N, L);
    if (NdotL <= 0.0) continue;
    Lo += shadeLight(N, V, L, u.pointColor[i].rgb * att, base, F0, a2, k, oneMinusK, gvDen,
                     NdotV, invMetal, NdotL);
  }
  vec3 sunDir = normalize(-u.lightDir.xyz);
  float ambI = u.lightDir.w * 1.4;
  float fr = pow(1.0 - NdotV, 5.0);
  vec3 Fr = F0 + (max(vec3(1.0 - rough), F0) - F0) * fr;
  Lo += (vec3(1.0) - Fr) * invMetal * base * skyIrr(N, sunDir) * ambI;
  if (pc.extra.x > 0.0) {
    vec3 R = N * (2.0 * NdotV) - V;
    Lo += skySpec(R, rough, sunDir) * Fr * mix(pc.extra.x, 1.0, fr) * ambI;
  }
  Lo += base * pc.params.w * 2.2;
  if (u.fogColor.w > 0.0) {
    float fd = max(0.0, dist - u.fogParams.x) * u.fogColor.w;
    float fog = 1.0 - exp(-fd * fd);
    Lo = mix(Lo, u.fogColor.rgb, fog);
  }
  vec3 c = Lo * u.fogParams.z;
  c = vec3(acesTone(c.r), acesTone(c.g), acesTone(c.b));
  outColor = vec4(linearToSrgb(c), 1.0);
}
