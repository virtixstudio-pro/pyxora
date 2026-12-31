#version 450
// Copyright (c) 2026 VIRTIX STUDIO. Tous droits reserves.
layout(location = 0) in vec2 vUV;
layout(location = 0) out vec4 outColor;
layout(set = 0, binding = 0) uniform sampler2D uScene;
layout(set = 0, binding = 1) uniform sampler2D uBloom;
layout(set = 0, binding = 2) uniform sampler2D uHud;
layout(push_constant) uniform Pc {
  vec4 p0;
  vec4 p1;
  vec4 p2;
  vec4 p3;
} pc;
float luma(vec3 c) { return dot(c, vec3(0.299, 0.587, 0.114)); }
vec3 sampleScene() {
  if (pc.p0.z < 0.5) return texture(uScene, vUV).rgb;
  vec2 t = pc.p1.xy;
  vec3 rgbM = texture(uScene, vUV).rgb;
  vec3 rgbNW = texture(uScene, vUV + vec2(-1.0, -1.0) * t).rgb;
  vec3 rgbNE = texture(uScene, vUV + vec2(1.0, -1.0) * t).rgb;
  vec3 rgbSW = texture(uScene, vUV + vec2(-1.0, 1.0) * t).rgb;
  vec3 rgbSE = texture(uScene, vUV + vec2(1.0, 1.0) * t).rgb;
  float lM = luma(rgbM), lNW = luma(rgbNW), lNE = luma(rgbNE);
  float lSW = luma(rgbSW), lSE = luma(rgbSE);
  float lMin = min(lM, min(min(lNW, lNE), min(lSW, lSE)));
  float lMax = max(lM, max(max(lNW, lNE), max(lSW, lSE)));
  vec2 dir = vec2(-((lNW + lNE) - (lSW + lSE)), ((lNW + lSW) - (lNE + lSE)));
  float dirReduce = max((lNW + lNE + lSW + lSE) * 0.03125, 0.0078125);
  float rcpDirMin = 1.0 / (min(abs(dir.x), abs(dir.y)) + dirReduce);
  dir = clamp(dir * rcpDirMin, vec2(-8.0), vec2(8.0)) * t;
  vec3 rgbA = 0.5 * (texture(uScene, vUV + dir * (1.0 / 3.0 - 0.5)).rgb +
                     texture(uScene, vUV + dir * (2.0 / 3.0 - 0.5)).rgb);
  vec3 rgbB = rgbA * 0.5 + 0.25 * (texture(uScene, vUV + dir * -0.5).rgb +
                                   texture(uScene, vUV + dir * 0.5).rgb);
  float lB = luma(rgbB);
  return (lB < lMin || lB > lMax) ? rgbA : rgbB;
}
float gradeHash(vec2 p) {
  return fract(sin(dot(p, vec2(127.1, 311.7)) + pc.p3.x) * 43758.5453);
}
void main() {
  vec3 c = sampleScene();
  if (pc.p0.x > 0.5) c += texture(uBloom, vUV).rgb * pc.p0.y;
  c = (c - 0.5) * pc.p2.x + 0.5;
  float l = dot(c, vec3(0.2126, 0.7152, 0.0722));
  c = vec3(l) + (c - vec3(l)) * pc.p2.y;
  vec2 q = vUV - 0.5;
  c *= 1.0 - pc.p2.z * clamp(dot(q, q) * 2.2, 0.0, 1.0);
  c += (gradeHash(gl_FragCoord.xy) - 0.5) * pc.p2.w;
  c = clamp(c, 0.0, 1.0);
  if (pc.p0.w > 0.5) {
    // Canvas HUD brut : octets B,G,R,A avec alpha droit.
    vec4 h = texture(uHud, vUV);
    vec3 hud = h.bgr;
    c = hud * h.a + c * (1.0 - h.a);
  }
  // Le Canvas attend 0xAARRGGBB : octets B,G,R,A en memoire.
  outColor = vec4(c.bgr, 1.0);
}
