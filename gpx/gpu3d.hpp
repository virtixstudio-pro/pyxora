// Copyright (c) 2026 VIRTIX STUDIO. Tous droits reserves.
// Rendu 3D GPX accelere par le GPU (OpenGL ES 2.0/3.0 sur Android) :
// PBR Cook-Torrance, cartes de normales/rugosite, ombres PCF, lumiere
// ponctuelle, brouillard, bloom, FXAA, particules et surcouche HUD.
#pragma once

#ifdef __ANDROID__

#include <dlfcn.h>

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <cstddef>
#include <string>
#include <unordered_map>
#include <vector>

#include <GLES3/gl3.h>

#include "gpx/render3d.hpp"
#include "pyxora.hpp"
#include "pyxora_settings.hpp"

namespace gpx3d {
namespace gles {

struct Api {
  decltype(&::glGetString) glGetString = nullptr;
  decltype(&::glGetIntegerv) glGetIntegerv = nullptr;
  decltype(&::glGetError) glGetError = nullptr;
  decltype(&::glEnable) glEnable = nullptr;
  decltype(&::glDisable) glDisable = nullptr;
  decltype(&::glDepthFunc) glDepthFunc = nullptr;
  decltype(&::glDepthMask) glDepthMask = nullptr;
  decltype(&::glColorMask) glColorMask = nullptr;
  decltype(&::glBlendFunc) glBlendFunc = nullptr;
  decltype(&::glCullFace) glCullFace = nullptr;
  decltype(&::glFrontFace) glFrontFace = nullptr;
  decltype(&::glViewport) glViewport = nullptr;
  decltype(&::glClearColor) glClearColor = nullptr;
  decltype(&::glClear) glClear = nullptr;
  decltype(&::glCreateShader) glCreateShader = nullptr;
  decltype(&::glShaderSource) glShaderSource = nullptr;
  decltype(&::glCompileShader) glCompileShader = nullptr;
  decltype(&::glGetShaderiv) glGetShaderiv = nullptr;
  decltype(&::glGetShaderInfoLog) glGetShaderInfoLog = nullptr;
  decltype(&::glDeleteShader) glDeleteShader = nullptr;
  decltype(&::glAttachShader) glAttachShader = nullptr;
  decltype(&::glCreateProgram) glCreateProgram = nullptr;
  decltype(&::glLinkProgram) glLinkProgram = nullptr;
  decltype(&::glGetProgramiv) glGetProgramiv = nullptr;
  decltype(&::glGetProgramInfoLog) glGetProgramInfoLog = nullptr;
  decltype(&::glDeleteProgram) glDeleteProgram = nullptr;
  decltype(&::glUseProgram) glUseProgram = nullptr;
  decltype(&::glGetUniformLocation) glGetUniformLocation = nullptr;
  decltype(&::glBindAttribLocation) glBindAttribLocation = nullptr;
  decltype(&::glUniform1i) glUniform1i = nullptr;
  decltype(&::glUniform1f) glUniform1f = nullptr;
  decltype(&::glUniform2f) glUniform2f = nullptr;
  decltype(&::glUniform3f) glUniform3f = nullptr;
  decltype(&::glUniform4f) glUniform4f = nullptr;
  decltype(&::glUniformMatrix4fv) glUniformMatrix4fv = nullptr;
  decltype(&::glUniform3fv) glUniform3fv = nullptr;
  decltype(&::glUniform1fv) glUniform1fv = nullptr;
  decltype(&::glGenBuffers) glGenBuffers = nullptr;
  decltype(&::glDeleteBuffers) glDeleteBuffers = nullptr;
  decltype(&::glBindBuffer) glBindBuffer = nullptr;
  decltype(&::glBufferData) glBufferData = nullptr;
  decltype(&::glEnableVertexAttribArray) glEnableVertexAttribArray = nullptr;
  decltype(&::glDisableVertexAttribArray) glDisableVertexAttribArray = nullptr;
  decltype(&::glVertexAttribPointer) glVertexAttribPointer = nullptr;
  decltype(&::glGenTextures) glGenTextures = nullptr;
  decltype(&::glDeleteTextures) glDeleteTextures = nullptr;
  decltype(&::glActiveTexture) glActiveTexture = nullptr;
  decltype(&::glBindTexture) glBindTexture = nullptr;
  decltype(&::glTexImage2D) glTexImage2D = nullptr;
  decltype(&::glTexSubImage2D) glTexSubImage2D = nullptr;
  decltype(&::glTexParameteri) glTexParameteri = nullptr;
  decltype(&::glGenerateMipmap) glGenerateMipmap = nullptr;
  decltype(&::glGenFramebuffers) glGenFramebuffers = nullptr;
  decltype(&::glDeleteFramebuffers) glDeleteFramebuffers = nullptr;
  decltype(&::glBindFramebuffer) glBindFramebuffer = nullptr;
  decltype(&::glFramebufferTexture2D) glFramebufferTexture2D = nullptr;
  decltype(&::glFramebufferRenderbuffer) glFramebufferRenderbuffer = nullptr;
  decltype(&::glCheckFramebufferStatus) glCheckFramebufferStatus = nullptr;
  decltype(&::glGenRenderbuffers) glGenRenderbuffers = nullptr;
  decltype(&::glDeleteRenderbuffers) glDeleteRenderbuffers = nullptr;
  decltype(&::glBindRenderbuffer) glBindRenderbuffer = nullptr;
  decltype(&::glRenderbufferStorage) glRenderbufferStorage = nullptr;
  decltype(&::glDrawArrays) glDrawArrays = nullptr;
  decltype(&::glDrawElements) glDrawElements = nullptr;
  bool ok = false;
};

template <typename T>
inline bool loadFn(void* lib, const char* name, T& out) {
  out = reinterpret_cast<T>(dlsym(lib, name));
  return out != nullptr;
}

inline Api& api() {
  static Api a;
  static bool tried = false;
  if (tried) return a;
  tried = true;
  void* lib = dlopen("libGLESv2.so", RTLD_NOW | RTLD_LOCAL);
  if (!lib) lib = dlopen("libGLESv3.so", RTLD_NOW | RTLD_LOCAL);
  if (!lib) return a;
  bool ok = true;
#define GPX_GL_LOAD(name) ok = loadFn(lib, #name, a.name) && ok
  GPX_GL_LOAD(glGetString);
  GPX_GL_LOAD(glGetIntegerv);
  GPX_GL_LOAD(glGetError);
  GPX_GL_LOAD(glEnable);
  GPX_GL_LOAD(glDisable);
  GPX_GL_LOAD(glDepthFunc);
  GPX_GL_LOAD(glDepthMask);
  GPX_GL_LOAD(glColorMask);
  GPX_GL_LOAD(glBlendFunc);
  GPX_GL_LOAD(glCullFace);
  GPX_GL_LOAD(glFrontFace);
  GPX_GL_LOAD(glViewport);
  GPX_GL_LOAD(glClearColor);
  GPX_GL_LOAD(glClear);
  GPX_GL_LOAD(glCreateShader);
  GPX_GL_LOAD(glShaderSource);
  GPX_GL_LOAD(glCompileShader);
  GPX_GL_LOAD(glGetShaderiv);
  GPX_GL_LOAD(glGetShaderInfoLog);
  GPX_GL_LOAD(glDeleteShader);
  GPX_GL_LOAD(glAttachShader);
  GPX_GL_LOAD(glCreateProgram);
  GPX_GL_LOAD(glLinkProgram);
  GPX_GL_LOAD(glGetProgramiv);
  GPX_GL_LOAD(glGetProgramInfoLog);
  GPX_GL_LOAD(glDeleteProgram);
  GPX_GL_LOAD(glUseProgram);
  GPX_GL_LOAD(glGetUniformLocation);
  GPX_GL_LOAD(glBindAttribLocation);
  GPX_GL_LOAD(glUniform1i);
  GPX_GL_LOAD(glUniform1f);
  GPX_GL_LOAD(glUniform2f);
  GPX_GL_LOAD(glUniform3f);
  GPX_GL_LOAD(glUniform4f);
  GPX_GL_LOAD(glUniformMatrix4fv);
  GPX_GL_LOAD(glUniform3fv);
  GPX_GL_LOAD(glUniform1fv);
  GPX_GL_LOAD(glGenBuffers);
  GPX_GL_LOAD(glDeleteBuffers);
  GPX_GL_LOAD(glBindBuffer);
  GPX_GL_LOAD(glBufferData);
  GPX_GL_LOAD(glEnableVertexAttribArray);
  GPX_GL_LOAD(glDisableVertexAttribArray);
  GPX_GL_LOAD(glVertexAttribPointer);
  GPX_GL_LOAD(glGenTextures);
  GPX_GL_LOAD(glDeleteTextures);
  GPX_GL_LOAD(glActiveTexture);
  GPX_GL_LOAD(glBindTexture);
  GPX_GL_LOAD(glTexImage2D);
  GPX_GL_LOAD(glTexSubImage2D);
  GPX_GL_LOAD(glTexParameteri);
  GPX_GL_LOAD(glGenerateMipmap);
  GPX_GL_LOAD(glGenFramebuffers);
  GPX_GL_LOAD(glDeleteFramebuffers);
  GPX_GL_LOAD(glBindFramebuffer);
  GPX_GL_LOAD(glFramebufferTexture2D);
  GPX_GL_LOAD(glFramebufferRenderbuffer);
  GPX_GL_LOAD(glCheckFramebufferStatus);
  GPX_GL_LOAD(glGenRenderbuffers);
  GPX_GL_LOAD(glDeleteRenderbuffers);
  GPX_GL_LOAD(glBindRenderbuffer);
  GPX_GL_LOAD(glRenderbufferStorage);
  GPX_GL_LOAD(glDrawArrays);
  GPX_GL_LOAD(glDrawElements);
#undef GPX_GL_LOAD
  a.ok = ok;
  return a;
}

}  // namespace gles

// ---------------------------------------------------------------- shaders
namespace gpushaders {

static const char* kMainVS = R"GLSL(
attribute vec3 aPos;
attribute vec3 aNormal;
attribute vec3 aTangent;
attribute vec2 aUV;
uniform mat4 uModel;
uniform mat4 uViewProj;
varying vec3 vWorld;
varying vec3 vNormal;
varying vec3 vTangent;
varying vec2 vUV;
void main() {
  vec4 w = uModel * vec4(aPos, 1.0);
  vWorld = w.xyz;
  mat3 nm = mat3(uModel);
  vNormal = nm * aNormal;
  vTangent = nm * aTangent;
  vUV = aUV;
  gl_Position = uViewProj * w;
}
)GLSL";

static const char* kMainFS = R"GLSL(
#ifdef GL_FRAGMENT_PRECISION_HIGH
precision highp float;
#else
precision mediump float;
#endif
uniform sampler2D uAlbedo;
uniform sampler2D uNormalTex;
uniform sampler2D uRoughTex;
uniform sampler2D uShadowMap;
uniform float uHasTex;
uniform float uHasNormal;
uniform float uHasRough;
uniform float uUnlit;
uniform vec3 uBaseColor;
uniform float uRough;
uniform float uMetal;
uniform float uNormalStrength;
uniform float uEmissive;
uniform float uReflect;
uniform vec2 uUVScale;
uniform vec3 uCamPos;
uniform vec3 uLightDir;
uniform vec3 uLightColor;
uniform float uAmbient;
uniform int uPointCount;
uniform vec3 uPointPos[8];
uniform vec3 uPointColor[8];
uniform float uPointRadius[8];
uniform mat4 uLightVP;
uniform float uShadowOn;
uniform float uShadowTexel;
uniform vec3 uFogColor;
uniform float uFogStart;
uniform float uFogDensity;
uniform float uExposure;
varying vec3 vWorld;
varying vec3 vNormal;
varying vec3 vTangent;
varying vec2 vUV;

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
  if (uShadowOn < 0.5) return 1.0;
  vec4 lc = uLightVP * vec4(world, 1.0);
  vec3 p = lc.xyz / lc.w;
  vec2 uv = p.xy * 0.5 + 0.5;
  if (uv.x < 0.0 || uv.x > 1.0 || uv.y < 0.0 || uv.y > 1.0) return 1.0;
  float z = p.z * 0.5 + 0.5;
  float bias = max(0.0028 * (1.0 - NdotL), 0.0011);
  float sum = 0.0;
  for (int y = -1; y <= 1; y++) {
    for (int x = -1; x <= 1; x++) {
      vec2 o = vec2(float(x), float(y)) * uShadowTexel;
      float d = texture2D(uShadowMap, uv + o).r;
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
void main() {
  vec2 uv = vUV * uUVScale;
  vec3 albedoTex = texture2D(uAlbedo, uv).bgr;
  if (uUnlit > 0.5) {
    gl_FragColor = vec4(uHasTex > 0.5 ? albedoTex : uBaseColor, 1.0);
    return;
  }
  vec3 base = uBaseColor;
  if (uHasTex > 0.5) base *= srgbToLinear(albedoTex);
  vec3 N = normalize(vNormal);
  vec3 nmSample = texture2D(uNormalTex, uv).bgr;
  if (uHasNormal > 0.5) {
    vec3 nm = nmSample * 2.0 - 1.0;
    vec3 T = vTangent - N * dot(N, vTangent);
    if (dot(T, T) < 1e-8) T = vec3(1.0, 0.0, 0.0);
    T = normalize(T);
    vec3 B = cross(N, T);
    N = normalize(T * (nm.x * uNormalStrength) + B * (nm.y * uNormalStrength) + N * nm.z);
  }
  float rough = uRough;
  if (uHasRough > 0.5) {
    float rm = texture2D(uRoughTex, uv).bgr.r;
    rough = clamp(rough * rm, 0.04, 1.0);
  }
  float metal = uMetal;
  vec3 toCam = uCamPos - vWorld;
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

  if (dot(uLightColor, vec3(1.0)) > 1e-5) {
    vec3 L = normalize(-uLightDir);
    float NdotL = dot(N, L);
    if (NdotL > 0.0) {
      float shadow = shadowFactor(vWorld, NdotL);
      Lo += shadeLight(N, V, L, uLightColor, base, F0, a2, k, oneMinusK, gvDen,
                       NdotV, invMetal, NdotL) * shadow;
    }
  }
  for (int i = 0; i < 8; i++) {
    if (i >= uPointCount) break;
    vec3 toL = uPointPos[i] - vWorld;
    float d2 = dot(toL, toL);
    float r = uPointRadius[i];
    if (d2 >= r * r || d2 < 1e-8) continue;
    float invD = inversesqrt(d2);
    float dd = d2 * invD;
    float att = 1.0 - dd / r;
    att = att * att / (1.0 + d2 * 0.12);
    vec3 L = toL * invD;
    float NdotL = dot(N, L);
    if (NdotL <= 0.0) continue;
    Lo += shadeLight(N, V, L, uPointColor[i] * att, base, F0, a2, k, oneMinusK, gvDen,
                     NdotV, invMetal, NdotL);
  }
  float hemi = N.y * 0.5 + 0.5;
  float ambI = uAmbient * 1.4 * (1.0 - metal * 0.7);
  Lo += base * vec3(0.10 + 0.26 * hemi, 0.09 + 0.37 * hemi, 0.08 + 0.60 * hemi) * ambI;
  if (uReflect > 0.0) {
    vec3 R = N * (2.0 * NdotV) - V;
    float up = clamp(R.y * 0.5 + 0.5, 0.0, 1.0);
    float fres = pow(1.0 - NdotV, 5.0);
    float env = (uReflect + (1.0 - uReflect) * fres) * (1.0 - rough * 0.75);
    Lo += vec3(0.35 + 0.35 * up, 0.45 + 0.35 * up, 0.72 + 0.20 * up) * env *
          (F0 * 0.75 + 0.25 * base * invMetal);
  }
  Lo += base * uEmissive * 2.2;
  if (uFogDensity > 0.0) {
    float fd = max(0.0, dist - uFogStart) * uFogDensity;
    float fog = 1.0 - exp(-fd * fd);
    Lo = mix(Lo, uFogColor, fog);
  }
  vec3 c = Lo * uExposure;
  c = vec3(acesTone(c.r), acesTone(c.g), acesTone(c.b));
  gl_FragColor = vec4(linearToSrgb(c), 1.0);
}
)GLSL";

static const char* kDepthVS = R"GLSL(
attribute vec3 aPos;
uniform mat4 uModel;
uniform mat4 uViewProj;
void main() { gl_Position = uViewProj * uModel * vec4(aPos, 1.0); }
)GLSL";

static const char* kDepthFS = R"GLSL(
precision mediump float;
void main() { gl_FragColor = vec4(1.0); }
)GLSL";

static const char* kQuadVS = R"GLSL(
attribute vec2 aPos;
varying vec2 vT;
void main() {
  vT = aPos * 0.5 + 0.5;
  gl_Position = vec4(aPos, 0.0, 1.0);
}
)GLSL";

static const char* kSkyFS = R"GLSL(
precision mediump float;
varying vec2 vT;
uniform vec3 uTop;
uniform vec3 uBottom;
void main() { gl_FragColor = vec4(mix(uBottom, uTop, clamp(vT.y, 0.0, 1.0)), 1.0); }
)GLSL";

static const char* kBrightFS = R"GLSL(
precision mediump float;
varying vec2 vT;
uniform sampler2D uScene;
uniform vec2 uTexel;
void main() {
  vec3 c = texture2D(uScene, vT + vec2(-uTexel.x, -uTexel.y)).rgb;
  c += texture2D(uScene, vT + vec2(uTexel.x, -uTexel.y)).rgb;
  c += texture2D(uScene, vT + vec2(-uTexel.x, uTexel.y)).rgb;
  c += texture2D(uScene, vT + vec2(uTexel.x, uTexel.y)).rgb;
  c *= 0.25;
  float l = dot(c, vec3(0.2126, 0.7152, 0.0722));
  float k = smoothstep(0.62, 0.9, l);
  gl_FragColor = vec4(c * k, 1.0);
}
)GLSL";

static const char* kBlurFS = R"GLSL(
precision mediump float;
varying vec2 vT;
uniform sampler2D uTex;
uniform vec2 uDir;
void main() {
  vec3 c = texture2D(uTex, vT).rgb * 0.227027;
  c += (texture2D(uTex, vT + uDir * 1.384615).rgb +
        texture2D(uTex, vT - uDir * 1.384615).rgb) * 0.3162162;
  c += (texture2D(uTex, vT + uDir * 3.230769).rgb +
        texture2D(uTex, vT - uDir * 3.230769).rgb) * 0.0702703;
  gl_FragColor = vec4(c, 1.0);
}
)GLSL";

static const char* kCompositeFS = R"GLSL(
precision mediump float;
varying vec2 vT;
uniform sampler2D uScene;
uniform sampler2D uBloom;
uniform float uBloomOn;
uniform float uBloomStrength;
uniform float uContrast;
uniform float uSaturation;
uniform float uVignette;
uniform float uGrain;
uniform float uSeed;
float gradeHash(vec2 p) {
  return fract(sin(dot(p, vec2(127.1, 311.7)) + uSeed) * 43758.5453);
}
void main() {
  vec3 c = texture2D(uScene, vT).rgb;
  if (uBloomOn > 0.5) c += texture2D(uBloom, vT).rgb * uBloomStrength;
  c = (c - 0.5) * uContrast + 0.5;
  float l = dot(c, vec3(0.2126, 0.7152, 0.0722));
  c = vec3(l) + (c - vec3(l)) * uSaturation;
  vec2 q = vT - 0.5;
  float v = 1.0 - uVignette * clamp(dot(q, q) * 2.2, 0.0, 1.0);
  c *= v;
  c += (gradeHash(gl_FragCoord.xy) - 0.5) * uGrain;
  gl_FragColor = vec4(clamp(c, 0.0, 1.0), 1.0);
}
)GLSL";

static const char* kFxaaFS = R"GLSL(
precision mediump float;
varying vec2 vT;
uniform sampler2D uTex;
uniform vec2 uTexel;
float luma(vec3 c) { return dot(c, vec3(0.299, 0.587, 0.114)); }
void main() {
  vec3 rgbM = texture2D(uTex, vT).rgb;
  vec3 rgbNW = texture2D(uTex, vT + vec2(-1.0, -1.0) * uTexel).rgb;
  vec3 rgbNE = texture2D(uTex, vT + vec2(1.0, -1.0) * uTexel).rgb;
  vec3 rgbSW = texture2D(uTex, vT + vec2(-1.0, 1.0) * uTexel).rgb;
  vec3 rgbSE = texture2D(uTex, vT + vec2(1.0, 1.0) * uTexel).rgb;
  float lM = luma(rgbM), lNW = luma(rgbNW), lNE = luma(rgbNE);
  float lSW = luma(rgbSW), lSE = luma(rgbSE);
  float lMin = min(lM, min(min(lNW, lNE), min(lSW, lSE)));
  float lMax = max(lM, max(max(lNW, lNE), max(lSW, lSE)));
  vec2 dir = vec2(-((lNW + lNE) - (lSW + lSE)), ((lNW + lSW) - (lNE + lSE)));
  float dirReduce = max((lNW + lNE + lSW + lSE) * 0.03125, 0.0078125);
  float rcpDirMin = 1.0 / (min(abs(dir.x), abs(dir.y)) + dirReduce);
  dir = clamp(dir * rcpDirMin, vec2(-8.0), vec2(8.0)) * uTexel;
  vec3 rgbA = 0.5 * (texture2D(uTex, vT + dir * (1.0 / 3.0 - 0.5)).rgb +
                     texture2D(uTex, vT + dir * (2.0 / 3.0 - 0.5)).rgb);
  vec3 rgbB = rgbA * 0.5 + 0.25 * (texture2D(uTex, vT + dir * -0.5).rgb +
                                   texture2D(uTex, vT + dir * 0.5).rgb);
  float lB = luma(rgbB);
  if (lB < lMin || lB > lMax) gl_FragColor = vec4(rgbA, 1.0);
  else gl_FragColor = vec4(rgbB, 1.0);
}
)GLSL";

// Quad HUD : la texture contient des pixels premultiplies en alpha, et le
// canvas est stocke avec la premiere ligne en haut (v = 0 en haut).
static const char* kHudVS = R"GLSL(
attribute vec2 aPos;
varying vec2 vT;
void main() {
  vT = vec2(aPos.x * 0.5 + 0.5, 0.5 - aPos.y * 0.5);
  gl_Position = vec4(aPos, 0.0, 1.0);
}
)GLSL";

static const char* kHudFS = R"GLSL(
precision mediump float;
varying vec2 vT;
uniform sampler2D uHud;
void main() {
  // Le canvas est stocke en 0xAARRGGBB (octets B,G,R,A) avec alpha droit.
  vec4 c = texture2D(uHud, vT);
  gl_FragColor = vec4(c.bgr * c.a, c.a);
}
)GLSL";

static const char* kParticleVS = R"GLSL(
attribute vec3 aPos;
attribute float aSize;
attribute vec4 aColor;
uniform mat4 uViewProj;
uniform float uScale;
varying vec4 vColor;
void main() {
  vec4 c = uViewProj * vec4(aPos, 1.0);
  gl_Position = c;
  gl_PointSize = clamp(aSize * uScale, 1.0, 64.0);
  vColor = aColor;
}
)GLSL";

static const char* kParticleFS = R"GLSL(
precision mediump float;
varying vec4 vColor;
void main() {
  vec2 d = gl_PointCoord - vec2(0.5);
  float r = length(d);
  float a = smoothstep(0.5, 0.12, r);
  gl_FragColor = vec4(vColor.rgb, vColor.a * a);
}
)GLSL";

}  // namespace gpushaders

struct GpuRenderer {
  struct MeshGpu {
    GLuint vbo = 0, ibo = 0;
    int vcount = 0, icount = 0;
    const void* vptr = nullptr;
    const void* iptr = nullptr;
    size_t vsize = 0, isize = 0;
    bool dynamic = false;
    unsigned lastFrame = 0;
  };
  struct TexGpu {
    GLuint id = 0;
    int w = 0, h = 0;
    uint32_t rev = 0;
    const void* ptr = nullptr;
  };
  struct Program {
    GLuint id = 0;
    GLint loc(const char* name) const {
      if (!id) return -1;
      GLint l = gles::api().glGetUniformLocation(id, name);
      if (l < 0) {
        std::string arr = std::string(name) + "[0]";
        l = gles::api().glGetUniformLocation(id, arr.c_str());
      }
      return l;
    }
  };

  bool ready_ = false;
  int backend_ = 0;
  unsigned epoch_ = 0;
  int rw_ = 0, rh_ = 0, bw_ = 0, bh_ = 0;
  int vpX_ = 0, vpY_ = 0, vpW_ = 0, vpH_ = 0;
  int shadowSize_ = 1024;
  bool hasDepthTex_ = false, es3_ = false, shadowsActive_ = false;
  GLuint presentFbo_ = 0;  // cible de presentation (0 = framebuffer par defaut)
  unsigned frame_ = 0;
  bool hasFboScene_ = false, hasFboLdr_ = false, hasFboBloom_ = false, hasFboShadow_ = false;
  float shadowTexel_ = 1.f / 1024.f;
  std::string log_;
  std::string version_;

  // Programmes et uniforms.
  Program main_, depth_, sky_, bright_, blur_, composite_, fxaa_, hud_, particle_;
  GLint mModel_ = -1, mViewProj_ = -1, mCamPos_ = -1, mLightDir_ = -1, mLightColor_ = -1,
        mAmbient_ = -1, mPointCount_ = -1, mPointPos_ = -1, mPointColor_ = -1,
        mPointRadius_ = -1, mLightVP_ = -1, mShadowMap_ = -1, mShadowOn_ = -1,
        mShadowTexel_ = -1, mBaseColor_ = -1, mRough_ = -1, mMetal_ = -1,
        mNormalStrength_ = -1, mEmissive_ = -1, mReflect_ = -1, mUVScale_ = -1,
        mHasTex_ = -1, mHasNormal_ = -1, mHasRough_ = -1, mUnlit_ = -1,
        mAlbedo_ = -1, mNormalTex_ = -1, mRoughTex_ = -1, mFogColor_ = -1,
        mFogStart_ = -1, mFogDensity_ = -1, mExposure_ = -1;
  GLint dModel_ = -1, dViewProj_ = -1;
  GLint skyTop_ = -1, skyBottom_ = -1;
  GLint brightScene_ = -1, brightTexel_ = -1;
  GLint blurTex_ = -1, blurDir_ = -1;
  GLint compScene_ = -1, compBloom_ = -1, compOn_ = -1, compStrength_ = -1;
  GLint compContrast_ = -1, compSaturation_ = -1, compVignette_ = -1, compGrain_ = -1,
        compSeed_ = -1;
  GLint fxaaTex_ = -1, fxaaTexel_ = -1;
  GLint hudTexLoc_ = -1;
  GLint partViewProj_ = -1, partScale_ = -1;

  // Cibles de rendu.
  GLuint sceneFbo_ = 0, sceneTex_ = 0, sceneDepth_ = 0;
  GLuint ldrFbo_ = 0, ldrTex_ = 0;
  GLuint bloomFbo_[2] = {0, 0}, bloomTex_[2] = {0, 0};
  GLuint shadowFbo_ = 0, shadowTex_ = 0, shadowColor_ = 0;
  GLuint whiteTex_ = 0, flatNormalTex_ = 0, hudTex_ = 0;
  int hudW_ = 0, hudH_ = 0;
  GLuint quadVbo_ = 0, particleVbo_ = 0;

  std::unordered_map<const Mesh*, MeshGpu> meshes_;
  std::unordered_map<const Image*, TexGpu> textures_;
  std::vector<uint16_t> indexScratch_;
  std::vector<const DrawItem*> orderScratch_;
  struct ParticleV {
    float x, y, z, size, r, g, b, a;
  };
  std::vector<ParticleV> particleScratch_;

  Mat4 lightViewProj_ = Mat4::identity();
  Vec3 lightDir_{0, -1, 0};

  GLuint compile(GLenum type, const char* src) {
    auto& gl = gles::api();
    GLuint sh = gl.glCreateShader(type);
    if (!sh) return 0;
    gl.glShaderSource(sh, 1, &src, nullptr);
    gl.glCompileShader(sh);
    GLint ok = 0;
    gl.glGetShaderiv(sh, GL_COMPILE_STATUS, &ok);
    if (!ok) {
      char buf[512];
      GLsizei n = 0;
      gl.glGetShaderInfoLog(sh, sizeof buf - 1, &n, buf);
      buf[sizeof buf - 1] = 0;
      std::fprintf(stderr, "GPX3D GPU shader: %s\n", buf);
      log_ += buf;
      gl.glDeleteShader(sh);
      return 0;
    }
    return sh;
  }

  GLuint link(const char* vs, const char* fs, const char* const* attribs, int nattribs) {
    auto& gl = gles::api();
    GLuint v = compile(GL_VERTEX_SHADER, vs);
    GLuint f = compile(GL_FRAGMENT_SHADER, fs);
    if (!v || !f) {
      if (v) gl.glDeleteShader(v);
      if (f) gl.glDeleteShader(f);
      return 0;
    }
    GLuint p = gl.glCreateProgram();
    gl.glAttachShader(p, v);
    gl.glAttachShader(p, f);
    for (int i = 0; i < nattribs; ++i) gl.glBindAttribLocation(p, GLuint(i), attribs[i]);
    gl.glLinkProgram(p);
    gl.glDeleteShader(v);
    gl.glDeleteShader(f);
    GLint ok = 0;
    gl.glGetProgramiv(p, GL_LINK_STATUS, &ok);
    if (!ok) {
      char buf[512];
      GLsizei n = 0;
      gl.glGetProgramInfoLog(p, sizeof buf - 1, &n, buf);
      buf[sizeof buf - 1] = 0;
      std::fprintf(stderr, "GPX3D GPU link: %s\n", buf);
      log_ += buf;
      gl.glDeleteProgram(p);
      return 0;
    }
    return p;
  }

  void destroyTargets() {
    auto& gl = gles::api();
    if (!gl.ok) return;
    if (sceneTex_) gl.glDeleteTextures(1, &sceneTex_);
    if (sceneDepth_) gl.glDeleteRenderbuffers(1, &sceneDepth_);
    if (sceneFbo_) gl.glDeleteFramebuffers(1, &sceneFbo_);
    if (ldrTex_) gl.glDeleteTextures(1, &ldrTex_);
    if (ldrFbo_) gl.glDeleteFramebuffers(1, &ldrFbo_);
    if (bloomTex_[0]) gl.glDeleteTextures(1, &bloomTex_[0]);
    if (bloomTex_[1]) gl.glDeleteTextures(1, &bloomTex_[1]);
    if (bloomFbo_[0]) gl.glDeleteFramebuffers(1, &bloomFbo_[0]);
    if (bloomFbo_[1]) gl.glDeleteFramebuffers(1, &bloomFbo_[1]);
    sceneTex_ = sceneDepth_ = sceneFbo_ = ldrTex_ = ldrFbo_ = 0;
    bloomTex_[0] = bloomTex_[1] = bloomFbo_[0] = bloomFbo_[1] = 0;
    hasFboScene_ = hasFboLdr_ = hasFboBloom_ = false;
  }

  void resetAll(bool deleteObjects) {
    auto& gl = gles::api();
    if (deleteObjects && gl.ok) {
      destroyTargets();
      if (shadowFbo_) gl.glDeleteFramebuffers(1, &shadowFbo_);
      if (shadowTex_) gl.glDeleteTextures(1, &shadowTex_);
      if (shadowColor_) gl.glDeleteRenderbuffers(1, &shadowColor_);
      if (whiteTex_) gl.glDeleteTextures(1, &whiteTex_);
      if (flatNormalTex_) gl.glDeleteTextures(1, &flatNormalTex_);
      if (hudTex_) gl.glDeleteTextures(1, &hudTex_);
      if (quadVbo_) gl.glDeleteBuffers(1, &quadVbo_);
      if (particleVbo_) gl.glDeleteBuffers(1, &particleVbo_);
      for (auto& kv : meshes_) {
        if (kv.second.vbo) gl.glDeleteBuffers(1, &kv.second.vbo);
        if (kv.second.ibo) gl.glDeleteBuffers(1, &kv.second.ibo);
      }
      for (auto& kv : textures_)
        if (kv.second.id) gl.glDeleteTextures(1, &kv.second.id);
      GLuint progs[9] = {main_.id, depth_.id, sky_.id, bright_.id, blur_.id,
                         composite_.id, fxaa_.id, hud_.id, particle_.id};
      for (GLuint p : progs)
        if (p) gl.glDeleteProgram(p);
    }
    main_.id = depth_.id = sky_.id = bright_.id = blur_.id = composite_.id = fxaa_.id =
        hud_.id = particle_.id = 0;
    sceneFbo_ = sceneTex_ = sceneDepth_ = ldrFbo_ = ldrTex_ = shadowFbo_ = shadowTex_ =
        shadowColor_ = whiteTex_ = flatNormalTex_ = hudTex_ = quadVbo_ = particleVbo_ = 0;
    bloomFbo_[0] = bloomFbo_[1] = bloomTex_[0] = bloomTex_[1] = 0;
    meshes_.clear();
    textures_.clear();
    hudW_ = hudH_ = 0;
    hasFboScene_ = hasFboLdr_ = hasFboBloom_ = hasFboShadow_ = false;
    shadowsActive_ = false;
    ready_ = false;
  }

  bool makeColorTarget(int w, int h, bool depth, GLuint& fbo, GLuint& tex, GLuint& rb) {
    auto& gl = gles::api();
    w = std::max(1, w);
    h = std::max(1, h);
    gl.glGenTextures(1, &tex);
    gl.glBindTexture(GL_TEXTURE_2D, tex);
    gl.glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
    gl.glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    gl.glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
    gl.glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
    gl.glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, w, h, 0, GL_RGBA, GL_UNSIGNED_BYTE, nullptr);
    gl.glGenFramebuffers(1, &fbo);
    gl.glBindFramebuffer(GL_FRAMEBUFFER, fbo);
    gl.glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, tex, 0);
    if (depth) {
      gl.glGenRenderbuffers(1, &rb);
      gl.glBindRenderbuffer(GL_RENDERBUFFER, rb);
      gl.glRenderbufferStorage(GL_RENDERBUFFER, GL_DEPTH_COMPONENT16, w, h);
      gl.glFramebufferRenderbuffer(GL_FRAMEBUFFER, GL_DEPTH_ATTACHMENT, GL_RENDERBUFFER, rb);
    } else {
      rb = 0;
    }
    bool ok = gl.glCheckFramebufferStatus(GL_FRAMEBUFFER) == GL_FRAMEBUFFER_COMPLETE;
    gl.glBindFramebuffer(GL_FRAMEBUFFER, 0);
    gl.glBindTexture(GL_TEXTURE_2D, 0);
    if (!ok) {
      if (tex) gl.glDeleteTextures(1, &tex);
      if (rb) gl.glDeleteRenderbuffers(1, &rb);
      if (fbo) gl.glDeleteFramebuffers(1, &fbo);
      tex = rb = fbo = 0;
    }
    return ok;
  }

  bool ensureTargets(int rw, int rh) {
    rw = std::max(1, rw);
    rh = std::max(1, rh);
    int bw = std::max(1, rw / 4), bh = std::max(1, rh / 4);
    if (hasFboScene_ && hasFboLdr_ && hasFboBloom_ && rw_ == rw && rh_ == rh) return true;
    destroyTargets();
    rw_ = rw;
    rh_ = rh;
    bw_ = bw;
    bh_ = bh;
    GLuint rb = 0;
    hasFboScene_ = makeColorTarget(rw, rh, true, sceneFbo_, sceneTex_, sceneDepth_);
    hasFboLdr_ = makeColorTarget(rw, rh, false, ldrFbo_, ldrTex_, rb);
    bool b0 = makeColorTarget(bw, bh, false, bloomFbo_[0], bloomTex_[0], rb);
    bool b1 = makeColorTarget(bw, bh, false, bloomFbo_[1], bloomTex_[1], rb);
    hasFboBloom_ = b0 && b1;
    if (!hasFboScene_) {
      std::fprintf(stderr, "GPX3D GPU: FBO scene incomplet\n");
      return false;
    }
    return true;
  }

  bool ensureShadow(int size) {
    auto& gl = gles::api();
    if (hasFboShadow_ && shadowSize_ == size) return true;
    if (shadowFbo_) gl.glDeleteFramebuffers(1, &shadowFbo_);
    if (shadowTex_) gl.glDeleteTextures(1, &shadowTex_);
    if (shadowColor_) gl.glDeleteRenderbuffers(1, &shadowColor_);
    shadowFbo_ = shadowTex_ = shadowColor_ = 0;
    hasFboShadow_ = false;
    shadowSize_ = size;
    shadowTexel_ = 1.f / float(size);
    gl.glGenTextures(1, &shadowTex_);
    gl.glBindTexture(GL_TEXTURE_2D, shadowTex_);
    gl.glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
    gl.glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
    gl.glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
    gl.glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
    gl.glTexImage2D(GL_TEXTURE_2D, 0, es3_ ? GL_DEPTH_COMPONENT24 : GL_DEPTH_COMPONENT, size,
                    size, 0, GL_DEPTH_COMPONENT, es3_ ? GL_UNSIGNED_INT : GL_UNSIGNED_SHORT,
                    nullptr);
    gl.glGenRenderbuffers(1, &shadowColor_);
    gl.glBindRenderbuffer(GL_RENDERBUFFER, shadowColor_);
    gl.glRenderbufferStorage(GL_RENDERBUFFER, GL_RGBA4, size, size);
    gl.glGenFramebuffers(1, &shadowFbo_);
    gl.glBindFramebuffer(GL_FRAMEBUFFER, shadowFbo_);
    gl.glFramebufferTexture2D(GL_FRAMEBUFFER, GL_DEPTH_ATTACHMENT, GL_TEXTURE_2D, shadowTex_, 0);
    gl.glFramebufferRenderbuffer(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_RENDERBUFFER,
                                 shadowColor_);
    bool ok = gl.glCheckFramebufferStatus(GL_FRAMEBUFFER) == GL_FRAMEBUFFER_COMPLETE;
    gl.glBindFramebuffer(GL_FRAMEBUFFER, 0);
    gl.glBindTexture(GL_TEXTURE_2D, 0);
    if (!ok) {
      gl.glDeleteFramebuffers(1, &shadowFbo_);
      gl.glDeleteTextures(1, &shadowTex_);
      gl.glDeleteRenderbuffers(1, &shadowColor_);
      shadowFbo_ = shadowTex_ = shadowColor_ = 0;
      return false;
    }
    hasFboShadow_ = true;
    return true;
  }

  bool ensureInit(int backend, unsigned epoch, int quality) {
    auto& gl = gles::api();
    if (!gl.ok) return false;
    if (epoch != epoch_) {
      // Contexte EGL recree : les anciens objets GL ne sont plus valides.
      resetAll(false);
      epoch_ = epoch;
    }
    if (ready_) return true;
    backend_ = backend;
    version_ = "";
    const char* ver = reinterpret_cast<const char*>(gl.glGetString(GL_VERSION));
    if (ver) version_ = ver;
    const char* rend = reinterpret_cast<const char*>(gl.glGetString(GL_RENDERER));
    if (rend) log_ = std::string("GPU: ") + rend + " / " + version_;
    const char* ext = reinterpret_cast<const char*>(gl.glGetString(GL_EXTENSIONS));
    es3_ = ver && std::strstr(ver, "OpenGL ES 3") != nullptr;
    hasDepthTex_ = es3_ || (ext && std::strstr(ext, "GL_OES_depth_texture") != nullptr);

    GLint maxTex = 2048;
    gl.glGetIntegerv(GL_MAX_TEXTURE_SIZE, &maxTex);
    int shadowSize = quality == 0 ? 512 : 1024;
    if (maxTex > 0 && maxTex < shadowSize) shadowSize = std::max(256, int(maxTex));
    shadowSize_ = shadowSize;
    shadowTexel_ = 1.f / float(shadowSize);

    static const char* mainAttribs[] = {"aPos", "aNormal", "aTangent", "aUV"};
    static const char* depthAttribs[] = {"aPos"};
    static const char* quadAttribs[] = {"aPos"};
    static const char* partAttribs[] = {"aPos", "aSize", "aColor"};
    main_.id = link(gpushaders::kMainVS, gpushaders::kMainFS, mainAttribs, 4);
    depth_.id = link(gpushaders::kDepthVS, gpushaders::kDepthFS, depthAttribs, 1);
    sky_.id = link(gpushaders::kQuadVS, gpushaders::kSkyFS, quadAttribs, 1);
    bright_.id = link(gpushaders::kQuadVS, gpushaders::kBrightFS, quadAttribs, 1);
    blur_.id = link(gpushaders::kQuadVS, gpushaders::kBlurFS, quadAttribs, 1);
    composite_.id = link(gpushaders::kQuadVS, gpushaders::kCompositeFS, quadAttribs, 1);
    fxaa_.id = link(gpushaders::kQuadVS, gpushaders::kFxaaFS, quadAttribs, 1);
    hud_.id = link(gpushaders::kHudVS, gpushaders::kHudFS, quadAttribs, 1);
    particle_.id = link(gpushaders::kParticleVS, gpushaders::kParticleFS, partAttribs, 3);
    if (!main_.id || !depth_.id || !sky_.id || !bright_.id || !blur_.id || !composite_.id ||
        !fxaa_.id || !hud_.id || !particle_.id) {
      resetAll(true);
      return false;
    }
    mModel_ = main_.loc("uModel");
    mViewProj_ = main_.loc("uViewProj");
    mCamPos_ = main_.loc("uCamPos");
    mLightDir_ = main_.loc("uLightDir");
    mLightColor_ = main_.loc("uLightColor");
    mAmbient_ = main_.loc("uAmbient");
    mPointCount_ = main_.loc("uPointCount");
    mPointPos_ = main_.loc("uPointPos");
    mPointColor_ = main_.loc("uPointColor");
    mPointRadius_ = main_.loc("uPointRadius");
    mLightVP_ = main_.loc("uLightVP");
    mShadowMap_ = main_.loc("uShadowMap");
    mShadowOn_ = main_.loc("uShadowOn");
    mShadowTexel_ = main_.loc("uShadowTexel");
    mBaseColor_ = main_.loc("uBaseColor");
    mRough_ = main_.loc("uRough");
    mMetal_ = main_.loc("uMetal");
    mNormalStrength_ = main_.loc("uNormalStrength");
    mEmissive_ = main_.loc("uEmissive");
    mReflect_ = main_.loc("uReflect");
    mUVScale_ = main_.loc("uUVScale");
    mHasTex_ = main_.loc("uHasTex");
    mHasNormal_ = main_.loc("uHasNormal");
    mHasRough_ = main_.loc("uHasRough");
    mUnlit_ = main_.loc("uUnlit");
    mAlbedo_ = main_.loc("uAlbedo");
    mNormalTex_ = main_.loc("uNormalTex");
    mRoughTex_ = main_.loc("uRoughTex");
    mFogColor_ = main_.loc("uFogColor");
    mFogStart_ = main_.loc("uFogStart");
    mFogDensity_ = main_.loc("uFogDensity");
    mExposure_ = main_.loc("uExposure");
    dModel_ = depth_.loc("uModel");
    dViewProj_ = depth_.loc("uViewProj");
    skyTop_ = sky_.loc("uTop");
    skyBottom_ = sky_.loc("uBottom");
    brightScene_ = bright_.loc("uScene");
    brightTexel_ = bright_.loc("uTexel");
    blurTex_ = blur_.loc("uTex");
    blurDir_ = blur_.loc("uDir");
    compScene_ = composite_.loc("uScene");
    compBloom_ = composite_.loc("uBloom");
    compOn_ = composite_.loc("uBloomOn");
    compStrength_ = composite_.loc("uBloomStrength");
    compContrast_ = composite_.loc("uContrast");
    compSaturation_ = composite_.loc("uSaturation");
    compVignette_ = composite_.loc("uVignette");
    compGrain_ = composite_.loc("uGrain");
    compSeed_ = composite_.loc("uSeed");
    fxaaTex_ = fxaa_.loc("uTex");
    fxaaTexel_ = fxaa_.loc("uTexel");
    hudTexLoc_ = hud_.loc("uHud");
    partViewProj_ = particle_.loc("uViewProj");
    partScale_ = particle_.loc("uScale");

    // Quad plein ecran.
    static const float quad[8] = {-1, -1, 1, -1, -1, 1, 1, 1};
    gl.glGenBuffers(1, &quadVbo_);
    gl.glBindBuffer(GL_ARRAY_BUFFER, quadVbo_);
    gl.glBufferData(GL_ARRAY_BUFFER, sizeof quad, quad, GL_STATIC_DRAW);
    gl.glBindBuffer(GL_ARRAY_BUFFER, 0);
    gl.glGenBuffers(1, &particleVbo_);

    // Textures 1x1 de repli (blanche et normale plate).
    auto make1x1 = [&](uint8_t r, uint8_t g, uint8_t b, GLuint& tex) {
      uint8_t px[4] = {r, g, b, 255};
      gl.glGenTextures(1, &tex);
      gl.glBindTexture(GL_TEXTURE_2D, tex);
      gl.glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
      gl.glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
      gl.glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
      gl.glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
      gl.glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, 1, 1, 0, GL_RGBA, GL_UNSIGNED_BYTE, px);
    };
    make1x1(255, 255, 255, whiteTex_);
    make1x1(128, 128, 255, flatNormalTex_);
    gl.glBindTexture(GL_TEXTURE_2D, 0);

    ready_ = true;
    return true;
  }

  GLuint uploadMesh(const Mesh& mesh, bool dynamic) {
    auto& gl = gles::api();
    if (!mesh.valid() || mesh.vertices.size() > 65535) return 0;
    MeshGpu& g = meshes_[&mesh];
    bool geomChanged = g.vbo == 0 || g.vptr != mesh.vertices.data() ||
                       g.vsize != mesh.vertices.size() || g.iptr != mesh.indices.data() ||
                       g.isize != mesh.indices.size();
    bool changed = geomChanged || (dynamic && (!g.dynamic || g.lastFrame != frame_));
    if (changed) {
      if (!g.vbo) gl.glGenBuffers(1, &g.vbo);
      if (!g.ibo) gl.glGenBuffers(1, &g.ibo);
      gl.glBindBuffer(GL_ARRAY_BUFFER, g.vbo);
      gl.glBufferData(GL_ARRAY_BUFFER,
                      GLsizeiptr(mesh.vertices.size() * sizeof(Vertex)),
                      mesh.vertices.data(),
                      dynamic ? GL_DYNAMIC_DRAW : GL_STATIC_DRAW);
      // Les indices ne changent pas entre deux deformations successives.
      if (geomChanged || g.icount == 0) {
        indexScratch_.resize(mesh.indices.size());
        for (size_t i = 0; i < mesh.indices.size(); ++i)
          indexScratch_[i] = uint16_t(std::min<uint32_t>(mesh.indices[i], 65535u));
        gl.glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, g.ibo);
        gl.glBufferData(GL_ELEMENT_ARRAY_BUFFER,
                        GLsizeiptr(indexScratch_.size() * sizeof(uint16_t)),
                        indexScratch_.data(), GL_STATIC_DRAW);
      }
      g.vcount = int(mesh.vertices.size());
      g.icount = int(mesh.indices.size());
      g.vptr = mesh.vertices.data();
      g.iptr = mesh.indices.data();
      g.vsize = mesh.vertices.size();
      g.isize = mesh.indices.size();
      g.dynamic = dynamic;
      g.lastFrame = frame_;
    }
    return g.ibo;
  }

  GLuint uploadTexture(const Image& img) {
    auto& gl = gles::api();
    if (!img.valid()) return whiteTex_;
    TexGpu& t = textures_[&img];
    if (t.id == 0 || t.w != img.w || t.h != img.h || t.rev != img.revision ||
        t.ptr != img.px.data()) {
      gl.glActiveTexture(GL_TEXTURE0);
      if (!t.id) gl.glGenTextures(1, &t.id);
      gl.glBindTexture(GL_TEXTURE_2D, t.id);
      bool pot = (img.w & (img.w - 1)) == 0 && (img.h & (img.h - 1)) == 0;
      gl.glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_REPEAT);
      gl.glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_REPEAT);
      gl.glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, img.w, img.h, 0, GL_RGBA, GL_UNSIGNED_BYTE,
                      img.px.data());
      if (pot) gl.glGenerateMipmap(GL_TEXTURE_2D);
      t.w = img.w;
      t.h = img.h;
      t.rev = img.revision;
      t.ptr = img.px.data();
    }
    return t.id;
  }

  void bindTexture(GLenum unit, GLuint tex, GLint loc, bool filtered, bool potMips) {
    auto& gl = gles::api();
    gl.glActiveTexture(unit);
    gl.glBindTexture(GL_TEXTURE_2D, tex);
    gl.glUniform1i(loc, int(unit - GL_TEXTURE0));
    if (filtered) {
      gl.glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER,
                         potMips ? GL_LINEAR_MIPMAP_LINEAR : GL_LINEAR);
      gl.glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    } else {
      gl.glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
      gl.glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
    }
  }

  void drawQuad() {
    auto& gl = gles::api();
    gl.glBindBuffer(GL_ARRAY_BUFFER, quadVbo_);
    gl.glEnableVertexAttribArray(0);
    gl.glVertexAttribPointer(0, 2, GL_FLOAT, GL_FALSE, 0, nullptr);
    gl.glDisableVertexAttribArray(1);
    gl.glDisableVertexAttribArray(2);
    gl.glDisableVertexAttribArray(3);
    gl.glDrawArrays(GL_TRIANGLE_STRIP, 0, 4);
  }

  void bindMeshAttribs() {
    auto& gl = gles::api();
    gl.glEnableVertexAttribArray(0);
    gl.glEnableVertexAttribArray(1);
    gl.glEnableVertexAttribArray(2);
    gl.glEnableVertexAttribArray(3);
    const GLsizei stride = GLsizei(sizeof(Vertex));
    gl.glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, stride,
                             reinterpret_cast<const void*>(0));
    gl.glVertexAttribPointer(1, 3, GL_FLOAT, GL_FALSE, stride,
                             reinterpret_cast<const void*>(offsetof(Vertex, normal)));
    gl.glVertexAttribPointer(2, 3, GL_FLOAT, GL_FALSE, stride,
                             reinterpret_cast<const void*>(offsetof(Vertex, tangent)));
    gl.glVertexAttribPointer(3, 2, GL_FLOAT, GL_FALSE, stride,
                             reinterpret_cast<const void*>(offsetof(Vertex, u)));
  }

  bool render(const std::vector<DrawItem>& items, const Camera& cam,
              const DirectionalLight& light, Renderer& ren, const ParticleSystem& particles,
              const pyx::Settings& st, int rw, int rh, int backend, unsigned epoch,
              uint32_t skyTop, uint32_t skyBottom) {
    auto& gl = gles::api();
    if (!ensureInit(backend, epoch, st.quality)) return false;
    if (!ensureTargets(rw, rh)) return false;
    backend_ = backend;
    GLint vp[4] = {0, 0, 0, 0};
    gl.glGetIntegerv(GL_VIEWPORT, vp);
    vpX_ = vp[0];
    vpY_ = vp[1];
    vpW_ = std::max(1, vp[2]);
    vpH_ = std::max(1, vp[3]);
    if (vpW_ < 2 || vpH_ < 2) return false;

    lightDir_ = normalize(light.direction);
    ++frame_;
    if (frame_ == 0) frame_ = 1;
    ren.drawCalls = 0;
    ren.trianglesDrawn = 0;
    ren.trianglesCulled = 0;

    // Tri stable par couche, culling frustum pour la passe principale.
    std::vector<const DrawItem*>& order = orderScratch_;
    order.clear();
    if (order.capacity() < items.size()) order.reserve(items.size());
    for (const DrawItem& it : items)
      if (it.mesh && it.mesh->valid()) order.push_back(&it);
    std::stable_sort(order.begin(), order.end(),
                     [](const DrawItem* a, const DrawItem* b) { return a->layer < b->layer; });
    Frustum frustum = Frustum::fromViewProj(cam.viewProj);

    // Passe d'ombres : carte de profondeur orthographique autour de la scene.
    shadowsActive_ = false;
    if (light.shadows && hasDepthTex_) {
      Aabb scene;
      for (const DrawItem* it : order) {
        if (!it->castShadow) continue;
        const Vec3& lo = it->mesh->bounds.lo;
        const Vec3& hi = it->mesh->bounds.hi;
        for (int i = 0; i < 8; ++i)
          scene.add(transformPoint(it->model, {i & 1 ? hi.x : lo.x, i & 2 ? hi.y : lo.y,
                                               i & 4 ? hi.z : lo.z}));
      }
      if (scene.valid && ensureShadow(shadowSize_)) {
        Vec3 center = scene.center();
        float radius = std::max(1.f, length(scene.hi - scene.lo) * 0.6f);
        Vec3 up = std::fabs(lightDir_.y) > 0.95f ? Vec3{0, 0, 1} : Vec3{0, 1, 0};
        Mat4 lv = Mat4::lookAt(center - lightDir_ * (radius * 2.f), center, up);
        Mat4 lp = Mat4::ortho(-radius, radius, -radius, radius, 0.05f, radius * 4.f + 10.f);
        lightViewProj_ = lp * lv;
        gl.glBindFramebuffer(GL_FRAMEBUFFER, shadowFbo_);
        gl.glViewport(0, 0, shadowSize_, shadowSize_);
        gl.glDisable(GL_BLEND);
        gl.glDisable(GL_CULL_FACE);
        gl.glEnable(GL_DEPTH_TEST);
        gl.glDepthFunc(GL_LEQUAL);
        gl.glDepthMask(GL_TRUE);
        gl.glColorMask(GL_FALSE, GL_FALSE, GL_FALSE, GL_FALSE);
        gl.glClear(GL_DEPTH_BUFFER_BIT);
        gl.glUseProgram(depth_.id);
        gl.glUniformMatrix4fv(dViewProj_, 1, GL_FALSE, lightViewProj_.m);
        for (const DrawItem* it : order) {
          if (!it->castShadow) continue;
          GLuint ibo = uploadMesh(*it->mesh, it->dynamic);
          if (!ibo) continue;
          gl.glUniformMatrix4fv(dModel_, 1, GL_FALSE, it->model.m);
          gl.glBindBuffer(GL_ARRAY_BUFFER, meshes_[it->mesh].vbo);
          gl.glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, ibo);
          drawMeshAttribsOnly();
          gl.glDrawElements(GL_TRIANGLES, meshes_[it->mesh].icount, GL_UNSIGNED_SHORT, nullptr);
          ++ren.drawCalls;
          ren.trianglesDrawn += int(it->mesh->triangleCount());
        }
        gl.glColorMask(GL_TRUE, GL_TRUE, GL_TRUE, GL_TRUE);
        shadowsActive_ = true;
      }
    }

    // Passe principale dans la cible interne (resolution dynamique).
    gl.glBindFramebuffer(GL_FRAMEBUFFER, sceneFbo_);
    gl.glViewport(0, 0, rw_, rh_);
    gl.glDisable(GL_BLEND);
    gl.glDisable(GL_CULL_FACE);
    gl.glEnable(GL_DEPTH_TEST);
    gl.glDepthFunc(GL_LEQUAL);
    gl.glDepthMask(GL_TRUE);
    gl.glClearColor(0, 0, 0, 1);
    gl.glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);

    // Ciel degrade (sRGB direct, comme le chemin logiciel).
    gl.glDisable(GL_DEPTH_TEST);
    gl.glDepthMask(GL_FALSE);
    gl.glUseProgram(sky_.id);
    gl.glUniform3f(skyTop_, float((skyTop >> 16) & 255) / 255.f,
                   float((skyTop >> 8) & 255) / 255.f, float(skyTop & 255) / 255.f);
    gl.glUniform3f(skyBottom_, float((skyBottom >> 16) & 255) / 255.f,
                   float((skyBottom >> 8) & 255) / 255.f, float(skyBottom & 255) / 255.f);
    drawQuad();
    gl.glEnable(GL_DEPTH_TEST);
    gl.glDepthMask(GL_TRUE);

    // Geometrie opaque : PBR, cartes, ombres, lumiere ponctuelle, brouillard.
    gl.glUseProgram(main_.id);
    gl.glUniformMatrix4fv(mViewProj_, 1, GL_FALSE, cam.viewProj.m);
    gl.glUniform3f(mCamPos_, cam.position.x, cam.position.y, cam.position.z);
    gl.glUniform3f(mLightDir_, lightDir_.x, lightDir_.y, lightDir_.z);
    float li = light.intensity * 3.14159265f;
    gl.glUniform3f(mLightColor_, light.color.x * li, light.color.y * li, light.color.z * li);
    gl.glUniform1f(mAmbient_, light.ambient);
    gl.glUniformMatrix4fv(mLightVP_, 1, GL_FALSE, lightViewProj_.m);
    gl.glUniform1f(mShadowOn_, shadowsActive_ ? 1.f : 0.f);
    gl.glUniform1f(mShadowTexel_, shadowTexel_);
    int pointCount = std::min<int>(int(ren.pointLights.size()), 8);
    float ppos[24] = {0}, pcol[24] = {0}, prad[8] = {0};
    for (int i = 0; i < pointCount; ++i) {
      const PointLight& pl = ren.pointLights[size_t(i)];
      ppos[i * 3] = pl.position.x;
      ppos[i * 3 + 1] = pl.position.y;
      ppos[i * 3 + 2] = pl.position.z;
      float k = pl.intensity * 3.14159265f;
      pcol[i * 3] = pl.color.x * k;
      pcol[i * 3 + 1] = pl.color.y * k;
      pcol[i * 3 + 2] = pl.color.z * k;
      prad[i] = pl.radius;
    }
    gl.glUniform1i(mPointCount_, pointCount);
    gl.glUniform3fv(mPointPos_, pointCount, ppos);
    gl.glUniform3fv(mPointColor_, pointCount, pcol);
    gl.glUniform1fv(mPointRadius_, pointCount, prad);
    gl.glUniform1f(mFogStart_, ren.fogStart);
    gl.glUniform1f(mFogDensity_, ren.fogDensity);
    float fogR = float((ren.fogColor >> 16) & 255) / 255.f;
    float fogG = float((ren.fogColor >> 8) & 255) / 255.f;
    float fogB = float(ren.fogColor & 255) / 255.f;
    gl.glUniform3f(mFogColor_, srgbToLinear(fogR), srgbToLinear(fogG), srgbToLinear(fogB));
    gl.glUniform1f(mExposure_, ren.exposure);
    gl.glUniform1i(mAlbedo_, 0);
    gl.glUniform1i(mNormalTex_, 1);
    gl.glUniform1i(mRoughTex_, 2);
    gl.glUniform1i(mShadowMap_, 3);
    gl.glActiveTexture(GL_TEXTURE3);
    gl.glBindTexture(GL_TEXTURE_2D, shadowsActive_ ? shadowTex_ : whiteTex_);

    for (const DrawItem* it : order) {
      // Culling par frustum sur la boite englobante transformee.
      Aabb wb;
      const Vec3& lo = it->mesh->bounds.lo;
      const Vec3& hi = it->mesh->bounds.hi;
      for (int i = 0; i < 8; ++i)
        wb.add(transformPoint(it->model,
                              {i & 1 ? hi.x : lo.x, i & 2 ? hi.y : lo.y, i & 4 ? hi.z : lo.z}));
      if (!frustum.intersects(wb)) {
        ++ren.trianglesCulled;
        continue;
      }
      GLuint ibo = uploadMesh(*it->mesh, it->dynamic);
      if (!ibo) continue;
      const Material& mat = it->material;
      bool hasTex = mat.texture && mat.texture->valid();
      bool hasNormal = mat.normalMap && mat.normalMap->valid();
      bool hasRough = mat.roughnessMap && mat.roughnessMap->valid();
      GLuint albedo = hasTex ? uploadTexture(*mat.texture) : whiteTex_;
      GLuint normal = hasNormal ? uploadTexture(*mat.normalMap) : flatNormalTex_;
      GLuint rough = hasRough ? uploadTexture(*mat.roughnessMap) : whiteTex_;
      bool potMips = hasTex && (mat.texture->w & (mat.texture->w - 1)) == 0 &&
                     (mat.texture->h & (mat.texture->h - 1)) == 0;
      bindTexture(GL_TEXTURE0, albedo, mAlbedo_, mat.filtered, potMips);
      bindTexture(GL_TEXTURE1, normal, mNormalTex_, mat.filtered, false);
      bindTexture(GL_TEXTURE2, rough, mRoughTex_, mat.filtered, false);
      gl.glActiveTexture(GL_TEXTURE0);
      gl.glUniformMatrix4fv(mModel_, 1, GL_FALSE, it->model.m);
      uint32_t c = mat.color;
      float cr = float((c >> 16) & 255) / 255.f;
      float cg = float((c >> 8) & 255) / 255.f;
      float cb = float(c & 255) / 255.f;
      if (!mat.unlit) {
        cr = kSrgbDecode[size_t((c >> 16) & 255)];
        cg = kSrgbDecode[size_t((c >> 8) & 255)];
        cb = kSrgbDecode[size_t(c & 255)];
      }
      gl.glUniform3f(mBaseColor_, cr, cg, cb);
      gl.glUniform1f(mHasTex_, hasTex ? 1.f : 0.f);
      gl.glUniform1f(mHasNormal_, hasNormal ? 1.f : 0.f);
      gl.glUniform1f(mHasRough_, hasRough ? 1.f : 0.f);
      gl.glUniform1f(mUnlit_, mat.unlit ? 1.f : 0.f);
      gl.glUniform1f(mRough_, std::clamp(mat.roughness, 0.04f, 1.f));
      gl.glUniform1f(mMetal_, std::clamp(mat.metallic, 0.f, 1.f));
      gl.glUniform1f(mNormalStrength_, mat.normalStrength);
      gl.glUniform1f(mEmissive_, std::max(0.f, mat.emissive));
      gl.glUniform1f(mReflect_, std::clamp(mat.reflectivity, 0.f, 1.f));
      gl.glUniform2f(mUVScale_, mat.uvScaleU, mat.uvScaleV);
      gl.glBindBuffer(GL_ARRAY_BUFFER, meshes_[it->mesh].vbo);
      gl.glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, ibo);
      bindMeshAttribs();
      gl.glDrawElements(GL_TRIANGLES, meshes_[it->mesh].icount, GL_UNSIGNED_SHORT, nullptr);
      ++ren.drawCalls;
      ren.trianglesDrawn += int(it->mesh->triangleCount());
    }

    // Particules : points additifs avec profondeur testee, sans ecriture.
    if (!particles.particles.empty()) {
      particleScratch_.clear();
      particleScratch_.reserve(particles.particles.size());
      for (const Particle& p : particles.particles) {
        float fade = std::clamp(p.life / p.maxLife, 0.f, 1.f);
        ParticleV v;
        v.x = p.pos.x; v.y = p.pos.y; v.z = p.pos.z;
        v.size = p.size * 2.f * float(rh_) / 270.f;
        v.r = float((p.color >> 16) & 255) / 255.f;
        v.g = float((p.color >> 8) & 255) / 255.f;
        v.b = float(p.color & 255) / 255.f;
        v.a = float((p.color >> 24) & 255) / 255.f * fade;
        particleScratch_.push_back(v);
      }
      if (!particleScratch_.empty()) {
        gl.glUseProgram(particle_.id);
        gl.glUniformMatrix4fv(partViewProj_, 1, GL_FALSE, cam.viewProj.m);
        gl.glUniform1f(partScale_, 1.f);
        gl.glBindBuffer(GL_ARRAY_BUFFER, particleVbo_);
        gl.glBufferData(GL_ARRAY_BUFFER,
                        GLsizeiptr(particleScratch_.size() * sizeof(ParticleV)),
                        particleScratch_.data(), GL_DYNAMIC_DRAW);
        gl.glEnableVertexAttribArray(0);
        gl.glEnableVertexAttribArray(1);
        gl.glEnableVertexAttribArray(2);
        gl.glDisableVertexAttribArray(3);
        GLsizei stride = GLsizei(sizeof(ParticleV));
        gl.glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, stride,
                                 reinterpret_cast<const void*>(0));
        gl.glVertexAttribPointer(1, 1, GL_FLOAT, GL_FALSE, stride,
                                 reinterpret_cast<const void*>(sizeof(float) * 3));
        gl.glVertexAttribPointer(2, 4, GL_FLOAT, GL_FALSE, stride,
                                 reinterpret_cast<const void*>(sizeof(float) * 4));
        gl.glEnable(GL_BLEND);
        gl.glBlendFunc(GL_SRC_ALPHA, GL_ONE);
        gl.glDepthMask(GL_FALSE);
        gl.glDrawArrays(GL_POINTS, 0, GLsizei(particleScratch_.size()));
        gl.glDepthMask(GL_TRUE);
        gl.glDisable(GL_BLEND);
        ++ren.drawCalls;
      }
    }

    // Post-traitement : bloom quart de resolution puis composition / FXAA.
    gl.glDisable(GL_DEPTH_TEST);
    gl.glDisable(GL_BLEND);
    gl.glDepthMask(GL_FALSE);
    bool doBloom = ren.bloom && hasFboBloom_ && ren.bloomStrength > 0.f;
    GLuint bloomResult = bloomTex_[0];
    if (doBloom) {
      gl.glUseProgram(bright_.id);
      gl.glViewport(0, 0, bw_, bh_);
      gl.glUniform1i(brightScene_, 0);
      gl.glUniform2f(brightTexel_, 1.f / float(rw_), 1.f / float(rh_));
      gl.glActiveTexture(GL_TEXTURE0);
      gl.glBindTexture(GL_TEXTURE_2D, sceneTex_);
      gl.glBindFramebuffer(GL_FRAMEBUFFER, bloomFbo_[0]);
      drawQuad();
      gl.glUseProgram(blur_.id);
      gl.glUniform1i(blurTex_, 0);
      for (int pass = 0; pass < 2; ++pass) {
        GLuint srcTex = pass == 0 ? bloomTex_[0] : bloomTex_[1];
        GLuint dstFbo = pass == 0 ? bloomFbo_[1] : bloomFbo_[0];
        gl.glBindFramebuffer(GL_FRAMEBUFFER, dstFbo);
        gl.glBindTexture(GL_TEXTURE_2D, srcTex);
        if (pass == 0) gl.glUniform2f(blurDir_, 1.f / float(bw_), 0.f);
        else gl.glUniform2f(blurDir_, 0.f, 1.f / float(bh_));
        drawQuad();
      }
      bloomResult = bloomTex_[0];
    }
    bool doFxaa = ren.fxaa && hasFboLdr_;
    gl.glUseProgram(composite_.id);
    gl.glUniform1i(compScene_, 0);
    gl.glUniform1i(compBloom_, 1);
    gl.glUniform1f(compOn_, doBloom ? 1.f : 0.f);
    gl.glUniform1f(compStrength_, ren.bloomStrength);
    gl.glUniform1f(compContrast_, ren.contrast);
    gl.glUniform1f(compSaturation_, ren.saturation);
    gl.glUniform1f(compVignette_, ren.vignette);
    gl.glUniform1f(compGrain_, ren.grain);
    gl.glUniform1f(compSeed_, float(ren.gradeSeed % 1000u) * 0.137f);
    gl.glActiveTexture(GL_TEXTURE0);
    gl.glBindTexture(GL_TEXTURE_2D, sceneTex_);
    gl.glActiveTexture(GL_TEXTURE1);
    gl.glBindTexture(GL_TEXTURE_2D, doBloom ? bloomResult : sceneTex_);
    if (doFxaa) {
      gl.glBindFramebuffer(GL_FRAMEBUFFER, ldrFbo_);
      gl.glViewport(0, 0, rw_, rh_);
      drawQuad();
      gl.glUseProgram(fxaa_.id);
      gl.glUniform1i(fxaaTex_, 0);
      gl.glUniform2f(fxaaTexel_, 1.f / float(rw_), 1.f / float(rh_));
      gl.glActiveTexture(GL_TEXTURE0);
      gl.glBindTexture(GL_TEXTURE_2D, ldrTex_);
      gl.glBindFramebuffer(GL_FRAMEBUFFER, presentFbo_);
      gl.glViewport(vpX_, vpY_, vpW_, vpH_);
      drawQuad();
    } else {
      gl.glBindFramebuffer(GL_FRAMEBUFFER, presentFbo_);
      gl.glViewport(vpX_, vpY_, vpW_, vpH_);
      drawQuad();
    }

    // Nettoyage minimal : le present 2D Java remet aussi son etat.
    gl.glActiveTexture(GL_TEXTURE0);
    gl.glBindTexture(GL_TEXTURE_2D, 0);
    gl.glBindBuffer(GL_ARRAY_BUFFER, 0);
    gl.glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, 0);
    gl.glDisableVertexAttribArray(0);
    gl.glDisableVertexAttribArray(1);
    gl.glDisableVertexAttribArray(2);
    gl.glDisableVertexAttribArray(3);
    gl.glUseProgram(0);
    gl.glDepthMask(GL_TRUE);
    gl.glDisable(GL_DEPTH_TEST);
    gl.glDisable(GL_BLEND);
    return true;
  }

  void drawMeshAttribsOnly() {
    auto& gl = gles::api();
    gl.glEnableVertexAttribArray(0);
    gl.glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, GLsizei(sizeof(Vertex)),
                             reinterpret_cast<const void*>(0));
    gl.glDisableVertexAttribArray(1);
    gl.glDisableVertexAttribArray(2);
    gl.glDisableVertexAttribArray(3);
  }

  // Superpose le canvas HUD (alpha premultiplie) sur l'image 3D puis
  // l'appelant echange les buffers via Platform::gpuEnd().
  bool drawOverlay(const pyx::Canvas& hud) {
    auto& gl = gles::api();
    if (!ready_ || !hud.data() || hud.w() <= 0 || hud.h() <= 0) return false;
    if (hudTex_ == 0 || hudW_ != hud.w() || hudH_ != hud.h()) {
      if (hudTex_) gl.glDeleteTextures(1, &hudTex_);
      gl.glGenTextures(1, &hudTex_);
      gl.glBindTexture(GL_TEXTURE_2D, hudTex_);
      gl.glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
      gl.glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
      gl.glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
      gl.glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
      gl.glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, hud.w(), hud.h(), 0, GL_RGBA,
                      GL_UNSIGNED_BYTE, nullptr);
      hudW_ = hud.w();
      hudH_ = hud.h();
    }
    // Envoi direct du canvas (octets B,G,R,A) : le shader premultiplie.
    gl.glActiveTexture(GL_TEXTURE0);
    gl.glBindTexture(GL_TEXTURE_2D, hudTex_);
    gl.glTexSubImage2D(GL_TEXTURE_2D, 0, 0, 0, hud.w(), hud.h(), GL_RGBA, GL_UNSIGNED_BYTE,
                       hud.data());
    gl.glBindFramebuffer(GL_FRAMEBUFFER, presentFbo_);
    gl.glViewport(vpX_, vpY_, vpW_, vpH_);
    gl.glDisable(GL_DEPTH_TEST);
    gl.glEnable(GL_BLEND);
    gl.glBlendFunc(GL_ONE, GL_ONE_MINUS_SRC_ALPHA);
    gl.glUseProgram(hud_.id);
    gl.glUniform1i(hudTexLoc_, 0);
    gl.glActiveTexture(GL_TEXTURE0);
    gl.glBindTexture(GL_TEXTURE_2D, hudTex_);
    gl.glBindBuffer(GL_ARRAY_BUFFER, quadVbo_);
    gl.glEnableVertexAttribArray(0);
    gl.glVertexAttribPointer(0, 2, GL_FLOAT, GL_FALSE, 0, nullptr);
    gl.glDisableVertexAttribArray(1);
    gl.glDisableVertexAttribArray(2);
    gl.glDisableVertexAttribArray(3);
    gl.glDrawArrays(GL_TRIANGLE_STRIP, 0, 4);
    gl.glDisable(GL_BLEND);
    gl.glUseProgram(0);
    gl.glBindTexture(GL_TEXTURE_2D, 0);
    gl.glDisableVertexAttribArray(0);
    gl.glBindBuffer(GL_ARRAY_BUFFER, 0);
    return true;
  }

  const char* backendLabel() const { return backend_ >= 3 ? "GLES3" : "GLES2"; }
  bool shadowsEnabled() const { return shadowsActive_; }
  int internalW() const { return rw_; }
  int internalH() const { return rh_; }
};

}  // namespace gpx3d

#endif  // __ANDROID__
