// Copyright (c) 2026 VIRTIX STUDIO. Tous droits reserves.
// Rendu 3D natif GPX : matrices, camera, maillages, materiaux, lumiere,
// ombres, LOD, culling, peau de squelette et particules (sans VM).
#pragma once

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <limits>
#include <string>
#include <vector>

namespace gpx3d {

struct Vec3 {
  float x = 0, y = 0, z = 0;
};

inline Vec3 operator+(Vec3 a, Vec3 b) { return {a.x + b.x, a.y + b.y, a.z + b.z}; }
inline Vec3 operator-(Vec3 a, Vec3 b) { return {a.x - b.x, a.y - b.y, a.z - b.z}; }
inline Vec3 operator*(Vec3 a, float s) { return {a.x * s, a.y * s, a.z * s}; }
inline Vec3 operator*(float s, Vec3 a) { return a * s; }
inline Vec3 operator-(Vec3 a) { return {-a.x, -a.y, -a.z}; }
inline Vec3& operator+=(Vec3& a, Vec3 b) { a = a + b; return a; }
inline float dot(Vec3 a, Vec3 b) { return a.x * b.x + a.y * b.y + a.z * b.z; }
inline Vec3 cross(Vec3 a, Vec3 b) {
  return {a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x};
}
inline float length(Vec3 a) { return std::sqrt(dot(a, a)); }
inline Vec3 normalize(Vec3 a) {
  float l = length(a);
  return l > 1e-7f ? a * (1.f / l) : Vec3{0, 1, 0};
}
inline uint32_t rgba(int r, int g, int b, int a = 255) {
  auto cl = [](int v) { return uint32_t(std::clamp(v, 0, 255)); };
  return (cl(a) << 24) | (cl(r) << 16) | (cl(g) << 8) | cl(b);
}
inline float srgbToLinear(float c) {
  return c <= 0.04045f ? c / 12.92f : std::pow((c + 0.055f) / 1.055f, 2.4f);
}
inline float linearToSrgb(float c) {
  c = std::max(0.f, c);
  return c <= 0.0031308f ? c * 12.92f : 1.055f * std::pow(c, 1.f / 2.4f) - 0.055f;
}
// Tone mapping ACES (approximation de Narkowicz) : hautes lumieres douces.
inline float acesTone(float x) {
  const float a = 2.51f, b = 0.03f, c = 2.43f, d = 0.59f, e = 0.14f;
  return std::clamp((x * (a * x + b)) / (x * (c * x + d) + e), 0.f, 1.f);
}
// Racine inverse rapide (iteration de Newton) pour eviter les sqrt par pixel.
inline float fastInvSqrt(float x) {
  if (x <= 1e-12f) return 0.f;
  uint32_t i;
  std::memcpy(&i, &x, sizeof i);
  i = 0x5f3759dfu - (i >> 1);
  float y;
  std::memcpy(&y, &i, sizeof y);
  y = y * (1.5f - 0.5f * x * y * y);
  y = y * (1.5f - 0.5f * x * y * y);
  return y;
}
inline Vec3 fastNormalize(Vec3 a) {
  float inv = fastInvSqrt(dot(a, a));
  return inv > 0.f ? a * inv : Vec3{0, 1, 0};
}
inline float fastReciprocal(float x) {
  if (x <= 1e-12f) return 0.f;
  uint32_t i;
  std::memcpy(&i, &x, sizeof i);
  i = 0x7EF311C3u - i;
  float y;
  std::memcpy(&y, &i, sizeof y);
  y = y * (2.f - x * y);
  return y;
}
// Tables globales construites une fois : aucun cout par pixel.
inline const std::array<float, 1024> kExpNeg = [] {
  std::array<float, 1024> t{};
  for (int i = 0; i < 1024; ++i) t[size_t(i)] = std::exp(-(float(i) * (12.f / 1023.f)));
  return t;
}();
inline float fastExpNeg(float x) {
  if (x <= 0.f) return 1.f;
  if (x >= 12.f) return 0.f;
  return kExpNeg[size_t(x * (1023.f / 12.f) + 0.5f)];
}
inline float pow5(float x) {
  float x2 = x * x;
  return x2 * x2 * x;
}
// Tables sRGB : evite les pow couteux dans la boucle de rasteurisation.
inline const std::array<float, 256> kSrgbDecode = [] {
  std::array<float, 256> t{};
  for (int i = 0; i < 256; ++i) t[size_t(i)] = srgbToLinear(float(i) / 255.f);
  return t;
}();
inline const std::array<uint8_t, 4096> kSrgbEncode = [] {
  std::array<uint8_t, 4096> t{};
  for (int i = 0; i < 4096; ++i) {
    float c = linearToSrgb(float(i) / 4095.f);
    t[size_t(i)] = uint8_t(std::clamp(c * 255.f + 0.5f, 0.f, 255.f));
  }
  return t;
}();
inline uint32_t linearToSrgb8(float c) {
  if (c <= 0.f) return 0;
  if (c >= 1.f) return 255;
  return kSrgbEncode[size_t(c * 4095.f + 0.5f)];
}

// Matrice 4x4 en colonnes (comme OpenGL) ; transformation clip = M * vec.
struct Mat4 {
  float m[16] = {1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1};

  static Mat4 identity() { return Mat4(); }
  static Mat4 zero() {
    Mat4 r;
    std::memset(r.m, 0, sizeof r.m);
    return r;
  }
  static Mat4 translation(Vec3 t) {
    Mat4 r;
    r.m[12] = t.x; r.m[13] = t.y; r.m[14] = t.z;
    return r;
  }
  static Mat4 scale(Vec3 s) {
    Mat4 r;
    r.m[0] = s.x; r.m[5] = s.y; r.m[10] = s.z;
    return r;
  }
  static Mat4 rotationX(float a) {
    Mat4 r;
    float c = std::cos(a), s = std::sin(a);
    r.m[5] = c; r.m[6] = s; r.m[9] = -s; r.m[10] = c;
    return r;
  }
  static Mat4 rotationY(float a) {
    Mat4 r;
    float c = std::cos(a), s = std::sin(a);
    r.m[0] = c; r.m[2] = -s; r.m[8] = s; r.m[10] = c;
    return r;
  }
  static Mat4 rotationZ(float a) {
    Mat4 r;
    float c = std::cos(a), s = std::sin(a);
    r.m[0] = c; r.m[1] = s; r.m[4] = -s; r.m[5] = c;
    return r;
  }
  static Mat4 perspective(float fovY, float aspect, float nearZ, float farZ) {
    Mat4 r = zero();
    float f = 1.f / std::tan(fovY * 0.5f);
    r.m[0] = f / std::max(aspect, 1e-4f);
    r.m[5] = f;
    r.m[10] = (farZ + nearZ) / (nearZ - farZ);
    r.m[11] = -1.f;
    r.m[14] = (2.f * farZ * nearZ) / (nearZ - farZ);
    return r;
  }
  static Mat4 ortho(float l, float r, float b, float t, float n, float f) {
    Mat4 o = zero();
    o.m[0] = 2.f / (r - l);
    o.m[5] = 2.f / (t - b);
    o.m[10] = -2.f / (f - n);
    o.m[12] = -(r + l) / (r - l);
    o.m[13] = -(t + b) / (t - b);
    o.m[14] = -(f + n) / (f - n);
    o.m[15] = 1.f;
    return o;
  }
  static Mat4 lookAt(Vec3 eye, Vec3 target, Vec3 up) {
    Vec3 f = normalize(target - eye);
    Vec3 s = normalize(cross(f, up));
    if (length(s) < 1e-5f) s = normalize(cross(f, Vec3{0, 0, 1}));
    Vec3 u = cross(s, f);
    Mat4 r;
    r.m[0] = s.x; r.m[4] = s.y; r.m[8] = s.z;
    r.m[1] = u.x; r.m[5] = u.y; r.m[9] = u.z;
    r.m[2] = -f.x; r.m[6] = -f.y; r.m[10] = -f.z;
    r.m[12] = -dot(s, eye);
    r.m[13] = -dot(u, eye);
    r.m[14] = dot(f, eye);
    return r;
  }
  Mat4 operator*(const Mat4& b) const {
    Mat4 r = zero();
    for (int col = 0; col < 4; ++col)
      for (int row = 0; row < 4; ++row) {
        float v = 0.f;
        for (int k = 0; k < 4; ++k) v += m[k * 4 + row] * b.m[col * 4 + k];
        r.m[col * 4 + row] = v;
      }
    return r;
  }
};

struct Vec4 {
  float x = 0, y = 0, z = 0, w = 0;
};

inline Vec4 transform(const Mat4& m, Vec3 v, float w = 1.f) {
  return {m.m[0] * v.x + m.m[4] * v.y + m.m[8] * v.z + m.m[12] * w,
          m.m[1] * v.x + m.m[5] * v.y + m.m[9] * v.z + m.m[13] * w,
          m.m[2] * v.x + m.m[6] * v.y + m.m[10] * v.z + m.m[14] * w,
          m.m[3] * v.x + m.m[7] * v.y + m.m[11] * v.z + m.m[15] * w};
}

inline Vec3 transformPoint(const Mat4& m, Vec3 v) {
  Vec4 r = transform(m, v);
  if (std::fabs(r.w) < 1e-7f) return {r.x, r.y, r.z};
  return {r.x / r.w, r.y / r.w, r.z / r.w};
}

inline Vec3 transformDir(const Mat4& m, Vec3 v) {
  Vec4 r = transform(m, v, 0.f);
  return {r.x, r.y, r.z};
}

struct Image {
  int w = 0, h = 0;
  uint32_t revision = 0;  // incremente quand le contenu change (cache GPU)
  std::vector<uint32_t> px;

  bool valid() const { return w > 0 && h > 0 && px.size() == size_t(w) * h; }
  uint32_t at(int x, int y) const {
    if (!valid()) return 0xFFFFFFFFu;
    x = std::clamp(x, 0, w - 1);
    y = std::clamp(y, 0, h - 1);
    return px[size_t(y) * w + x];
  }
  uint32_t sample(float u, float v) const {
    if (!valid()) return 0xFFFFFFFFu;
    float fu = u - std::floor(u);
    float fv = v - std::floor(v);
    int x = int(fu * w) % w;
    int y = int(fv * h) % h;
    return px[size_t(y) * w + x];
  }
  // Filtrage bilineaire avec repetition : transitions douces pour les textures.
  uint32_t sampleBilinear(float u, float v) const {
    if (!valid()) return 0xFFFFFFFFu;
    float fu = u - std::floor(u);
    float fv = v - std::floor(v);
    float fx = fu * w - 0.5f, fy = fv * h - 0.5f;
    int x0 = int(std::floor(fx)), y0 = int(std::floor(fy));
    float tx = fx - float(x0), ty = fy - float(y0);
    auto wrap = [&](int x, int y) { return px[size_t(((y % h) + h) % h) * w + size_t(((x % w) + w) % w)]; };
    auto chan = [](uint32_t c, int sh) { return float((c >> sh) & 255); };
    uint32_t c00 = wrap(x0, y0), c10 = wrap(x0 + 1, y0);
    uint32_t c01 = wrap(x0, y0 + 1), c11 = wrap(x0 + 1, y0 + 1);
    auto mixCh = [&](int sh) {
      float a = chan(c00, sh) + (chan(c10, sh) - chan(c00, sh)) * tx;
      float b = chan(c01, sh) + (chan(c11, sh) - chan(c01, sh)) * tx;
      return uint32_t(std::clamp(a + (b - a) * ty, 0.f, 255.f) + 0.5f);
    };
    return 0xFF000000u | (mixCh(16) << 16) | (mixCh(8) << 8) | mixCh(0);
  }
};

struct Vertex {
  Vec3 pos;
  Vec3 normal{0, 1, 0};
  float u = 0, v = 0;
  Vec3 tangent{1, 0, 0};
};

struct Aabb {
  Vec3 lo{0, 0, 0}, hi{0, 0, 0};
  bool valid = false;
  void add(Vec3 p) {
    if (!valid) { lo = hi = p; valid = true; return; }
    lo.x = std::min(lo.x, p.x); lo.y = std::min(lo.y, p.y); lo.z = std::min(lo.z, p.z);
    hi.x = std::max(hi.x, p.x); hi.y = std::max(hi.y, p.y); hi.z = std::max(hi.z, p.z);
  }
  Vec3 center() const { return (lo + hi) * 0.5f; }
};

struct Mesh {
  std::vector<Vertex> vertices;
  std::vector<uint32_t> indices;
  Aabb bounds;

  void computeBounds() {
    bounds = Aabb();
    for (const Vertex& v : vertices) bounds.add(v.pos);
  }
  size_t triangleCount() const { return indices.size() / 3; }
  bool valid() const { return !vertices.empty() && indices.size() >= 3 && indices.size() % 3 == 0; }
};

inline Mesh makeQuad(float w, float h) {
  Mesh m;
  float x = w * 0.5f, y = h * 0.5f;
  m.vertices = {{{-x, -y, 0}, {0, 0, 1}, 0, 1}, {{x, -y, 0}, {0, 0, 1}, 1, 1},
                {{x, y, 0}, {0, 0, 1}, 1, 0}, {{-x, y, 0}, {0, 0, 1}, 0, 0}};
  m.indices = {0, 1, 2, 0, 2, 3};
  m.computeBounds();
  return m;
}

inline Mesh makeCube(float size = 1.f) {
  Mesh m;
  float h = size * 0.5f;
  struct Face { Vec3 n; Vec3 p[4]; };
  const Face faces[6] = {
      {{0, 0, 1}, {{-h, -h, h}, {h, -h, h}, {h, h, h}, {-h, h, h}}},
      {{0, 0, -1}, {{h, -h, -h}, {-h, -h, -h}, {-h, h, -h}, {h, h, -h}}},
      {{1, 0, 0}, {{h, -h, h}, {h, -h, -h}, {h, h, -h}, {h, h, h}}},
      {{-1, 0, 0}, {{-h, -h, -h}, {-h, -h, h}, {-h, h, h}, {-h, h, -h}}},
      {{0, 1, 0}, {{-h, h, h}, {h, h, h}, {h, h, -h}, {-h, h, -h}}},
      {{0, -1, 0}, {{-h, -h, -h}, {h, -h, -h}, {h, -h, h}, {-h, -h, h}}},
  };
  for (const Face& f : faces) {
    uint32_t base = uint32_t(m.vertices.size());
    Vec3 tangent = normalize(f.p[1] - f.p[0]);
    for (int i = 0; i < 4; ++i) {
      Vertex v;
      v.pos = f.p[i];
      v.normal = f.n;
      v.u = (i == 1 || i == 2) ? 1.f : 0.f;
      v.v = (i >= 2) ? 1.f : 0.f;
      v.tangent = tangent;
      m.vertices.push_back(v);
    }
    m.indices.push_back(base);
    m.indices.push_back(base + 1);
    m.indices.push_back(base + 2);
    m.indices.push_back(base);
    m.indices.push_back(base + 2);
    m.indices.push_back(base + 3);
  }
  m.computeBounds();
  return m;
}

inline Mesh makePlane(float w, float d, int seg = 1) {
  Mesh m;
  seg = std::max(1, seg);
  for (int z = 0; z <= seg; ++z)
    for (int x = 0; x <= seg; ++x) {
      Vertex v;
      v.pos = {(float(x) / seg - 0.5f) * w, 0, (float(z) / seg - 0.5f) * d};
      v.normal = {0, 1, 0};
      v.u = float(x) / seg;
      v.v = float(z) / seg;
      v.tangent = {1, 0, 0};
      m.vertices.push_back(v);
    }
  int row = seg + 1;
  for (int z = 0; z < seg; ++z)
    for (int x = 0; x < seg; ++x) {
      uint32_t a = uint32_t(z * row + x), b = a + 1, c = a + uint32_t(row), d = c + 1;
      m.indices.insert(m.indices.end(), {a, c, b, b, c, d});
    }
  m.computeBounds();
  return m;
}

struct Material {
  uint32_t color = 0xFFFFFFFFu;
  const Image* texture = nullptr;
  const Image* normalMap = nullptr;     // tangentes : R = +X, G = +Y, B = +Z
  const Image* roughnessMap = nullptr;  // canal rouge : multiplicateur de rugosite
  float specular = 0.15f;               // compatibilite anciens materiaux
  float shininess = 24.f;
  float roughness = 0.62f;              // 0 miroir, 1 tres mat
  float metallic = 0.f;                 // 0 dielectrique, 1 metal
  float normalStrength = 1.f;
  float emissive = 0.f;
  float uvScaleU = 1.f, uvScaleV = 1.f;
  float reflectivity = 0.f;             // intensite du reflet d'environnement
  bool filtered = false;                // filtrage bilineaire des textures
  bool unlit = false;
};

struct PointLight {
  Vec3 position{0, 2, 0};
  Vec3 color{1, 1, 1};
  float intensity = 4.f;
  float radius = 8.f;
};

struct DrawItem {
  const Mesh* mesh = nullptr;
  Mat4 model = Mat4::identity();
  Material material;
  bool castShadow = true;
  bool receiveShadow = true;
  bool dynamic = false;  // maillage mis a jour chaque frame (cache GPU)
  int layer = 0;
};

// LOD : choisit un maillage selon la distance a la camera.
struct LodMesh {
  std::vector<Mesh> levels;
  std::vector<float> maxDist;
  const Mesh* select(Vec3 objectPos, Vec3 cameraPos) const {
    if (levels.empty()) return nullptr;
    float d = length(objectPos - cameraPos);
    size_t i = 0;
    while (i < maxDist.size() && i + 1 < levels.size() && d > maxDist[i]) ++i;
    return &levels[i];
  }
};

struct DirectionalLight {
  Vec3 direction = normalize(Vec3{-0.4f, -1.f, -0.3f});  // sens de propagation
  Vec3 color{1, 0.96f, 0.9f};
  float intensity = 1.f;
  float ambient = 0.22f;
  bool shadows = true;
};

struct Camera {
  Vec3 position{0, 2, 6};
  Vec3 target{0, 0, 0};
  Vec3 up{0, 1, 0};
  float fovY = 1.0f;
  float nearZ = 0.1f;
  float farZ = 200.f;
  Mat4 view, proj, viewProj;

  void update(int width, int height) {
    float aspect = height > 0 ? float(width) / float(height) : 1.f;
    view = Mat4::lookAt(position, target, up);
    proj = Mat4::perspective(fovY, aspect, nearZ, farZ);
    viewProj = proj * view;
  }
};

// Plan de frustum : normale et distance, positif = cote interieur.
struct Frustum {
  struct Plane { float a, b, c, d; };
  Plane planes[6];

  static Frustum fromViewProj(const Mat4& m) {
    Frustum f;
    auto row = [&](int r) { return Plane{m.m[r], m.m[4 + r], m.m[8 + r], m.m[12 + r]}; };
    auto add = [](Plane p, Plane q, float sign) {
      return Plane{p.a + q.a * sign, p.b + q.b * sign, p.c + q.c * sign, p.d + q.d * sign};
    };
    Plane r0 = row(0), r1 = row(1), r2 = row(2), r3 = row(3);
    f.planes[0] = add(r3, r0, 1.f);
    f.planes[1] = add(r3, r0, -1.f);
    f.planes[2] = add(r3, r1, 1.f);
    f.planes[3] = add(r3, r1, -1.f);
    f.planes[4] = add(r3, r2, 1.f);
    f.planes[5] = add(r3, r2, -1.f);
    return f;
  }

  bool intersects(const Aabb& box) const {
    if (!box.valid) return false;
    for (const Plane& p : planes) {
      // Coin le plus positif dans la direction de la normale.
      float x = p.a >= 0 ? box.hi.x : box.lo.x;
      float y = p.b >= 0 ? box.hi.y : box.lo.y;
      float z = p.c >= 0 ? box.hi.z : box.lo.z;
      if (p.a * x + p.b * y + p.c * z + p.d < 0.f) return false;
    }
    return true;
  }
};

struct ClipVertex {
  Vec4 clip;
  Vec3 world;
  Vec3 normal;
  Vec3 tangent{1, 0, 0};
  float u = 0, v = 0;
};

inline ClipVertex lerpClip(const ClipVertex& a, const ClipVertex& b, float t) {
  ClipVertex r;
  r.clip = {a.clip.x + (b.clip.x - a.clip.x) * t, a.clip.y + (b.clip.y - a.clip.y) * t,
            a.clip.z + (b.clip.z - a.clip.z) * t, a.clip.w + (b.clip.w - a.clip.w) * t};
  r.world = a.world + (b.world - a.world) * t;
  r.normal = a.normal + (b.normal - a.normal) * t;
  r.tangent = a.tangent + (b.tangent - a.tangent) * t;
  r.u = a.u + (b.u - a.u) * t;
  r.v = a.v + (b.v - a.v) * t;
  return r;
}

// Decoupe un triangle contre le plan proche (z + w >= 0) en espace clip.
inline int clipNear(const ClipVertex in[3], ClipVertex out[4]) {
  int n = 0;
  for (int i = 0; i < 3; ++i) {
    const ClipVertex& a = in[i];
    const ClipVertex& b = in[(i + 1) % 3];
    float da = a.clip.z + a.clip.w;
    float db = b.clip.z + b.clip.w;
    bool ina = da >= 0.f, inb = db >= 0.f;
    if (ina) out[n++] = a;
    if (ina != inb) {
      float t = da / (da - db);
      out[n++] = lerpClip(a, b, std::clamp(t, 0.f, 1.f));
    }
  }
  return n;
}

struct Renderer {
  static constexpr int kShadowSize = 128;
  int w = 0, h = 0;
  std::vector<uint32_t> color;  // ARGB
  std::vector<float> depth;     // 0..1 (0 proche)
  std::vector<float> shadowMap;
  int shadowSize = kShadowSize;
  Mat4 lightViewProj = Mat4::identity();
  Vec3 lightDir{0, -1, 0};
  Vec3 lightColor{1, 1, 1};
  float lightIntensity = 1, ambient = 0.22f;
  bool shadowsEnabled = false;
  int drawCalls = 0, trianglesDrawn = 0, trianglesCulled = 0;
  bool statsEnabled = true;
  // Rendu physique : lumiere en espace lineaire, tone mapping, brouillard, post.
  bool linearPipeline = false;
  float exposure = 1.f;
  float fogDensity = 0.f;
  float fogStart = 8.f;
  uint32_t fogColor = 0xFF0B1020u;
  bool fxaa = false;
  bool bloom = false;
  float bloomStrength = 0.35f;
  // Etalonnage final (neutre par defaut) : contraste, saturation, vignette, grain.
  float contrast = 1.f;
  float saturation = 1.f;
  float vignette = 0.f;
  float grain = 0.f;
  uint32_t gradeSeed = 0;
  std::vector<PointLight> pointLights;
  Vec3 cameraPos{0, 0, 0};
  // Tampons reutilises pour le post-traitement (aucune allocation par frame).
  std::vector<uint32_t> postColor_;
  std::vector<uint32_t> bloomA_;
  std::vector<uint32_t> bloomB_;

  Renderer() = default;
  Renderer(int width, int height) { resize(width, height); }

  void resize(int width, int height) {
    w = std::max(1, width);
    h = std::max(1, height);
    color.assign(size_t(w) * h, 0xFF000000u);
    depth.assign(size_t(w) * h, 1.f);
  }

  void clear(uint32_t col = 0xFF000000u) {
    std::fill(color.begin(), color.end(), col);
    std::fill(depth.begin(), depth.end(), 1.f);
    drawCalls = trianglesDrawn = trianglesCulled = 0;
  }

  // Fond degrade vertical (ciel / horizon) sans cout par pixel de geometrie.
  void clearGradient(uint32_t top, uint32_t bottom) {
    depth.assign(size_t(w) * h, 1.f);
    drawCalls = trianglesDrawn = trianglesCulled = 0;
    auto ch = [](uint32_t c, int sh) { return float((c >> sh) & 255); };
    for (int y = 0; y < h; ++y) {
      float t = h > 1 ? float(y) / float(h - 1) : 0.f;
      uint32_t r = uint32_t(ch(top, 16) + (ch(bottom, 16) - ch(top, 16)) * t);
      uint32_t g = uint32_t(ch(top, 8) + (ch(bottom, 8) - ch(top, 8)) * t);
      uint32_t b = uint32_t(ch(top, 0) + (ch(bottom, 0) - ch(top, 0)) * t);
      uint32_t c = 0xFF000000u | (r << 16) | (g << 8) | b;
      std::fill(color.begin() + size_t(y) * w, color.begin() + size_t(y + 1) * w, c);
    }
  }

  static float depth01(float ndcZ) { return std::clamp(ndcZ * 0.5f + 0.5f, 0.f, 1.f); }

  struct Frag {
    float sx, sy, iz;  // ecran et 1/w
    float zNdc, izZ;
    float u, v;
    Vec3 world, normal, tangent;
  };

  // Rasterise un triangle en espace clip : barycentriques et attributs
  // incrementaux, une seule reciproque par pixel. Lit=false evite toute
  // interpolation geometrique pour les surfaces non eclairees et les ombres.
  template <bool Lit, typename PixelFn>
  void raster(const ClipVertex& a, const ClipVertex& b, const ClipVertex& c, bool depthOnly,
              PixelFn&& shade) {
    if (a.clip.w <= 1e-6f || b.clip.w <= 1e-6f || c.clip.w <= 1e-6f) return;
    const ClipVertex* p[3] = {&a, &b, &c};
    float x[3], y[3], iz[3];
    for (int i = 0; i < 3; ++i) {
      float iw = 1.f / p[i]->clip.w;
      iz[i] = iw;
      x[i] = (p[i]->clip.x * iw * 0.5f + 0.5f) * w;
      y[i] = (0.5f - p[i]->clip.y * iw * 0.5f) * h;
    }
    float area = (x[1] - x[0]) * (y[2] - y[0]) - (x[2] - x[0]) * (y[1] - y[0]);
    if (std::fabs(area) < 1e-6f) return;
    if (area < 0.f) {
      std::swap(p[1], p[2]);
      std::swap(x[1], x[2]);
      std::swap(y[1], y[2]);
      std::swap(iz[1], iz[2]);
      area = -area;
    }
    const float ia = 1.f / area;
    const float dw0dx = (y[1] - y[2]) * ia, dw0dy = (x[2] - x[1]) * ia;
    const float dw1dx = (y[2] - y[0]) * ia, dw1dy = (x[0] - x[2]) * ia;
    int x0 = std::max(0, int(std::floor(std::min({x[0], x[1], x[2]}))));
    int x1 = std::min(w - 1, int(std::ceil(std::max({x[0], x[1], x[2]}))));
    int y0 = std::max(0, int(std::floor(std::min({y[0], y[1], y[2]}))));
    int y1 = std::min(h - 1, int(std::ceil(std::max({y[0], y[1], y[2]}))));
    if (x0 > x1 || y0 > y1) return;
    float rowW0 = ((x[1] - (x0 + 0.5f)) * (y[2] - (y0 + 0.5f)) -
                   (x[2] - (x0 + 0.5f)) * (y[1] - (y0 + 0.5f))) * ia;
    float rowW1 = ((x[2] - (x0 + 0.5f)) * (y[0] - (y0 + 0.5f)) -
                   (x[0] - (x0 + 0.5f)) * (y[2] - (y0 + 0.5f))) * ia;
    const float z0 = p[0]->clip.z * iz[0], z1 = p[1]->clip.z * iz[1],
                z2 = p[2]->clip.z * iz[2];
    const float dz0 = z0 - z2, dz1 = z1 - z2;
    const float dznx = dw0dx * dz0 + dw1dx * dz1;
    const float di0 = iz[0] - iz[2], di1 = iz[1] - iz[2];
    const float diwx = dw0dx * di0 + dw1dx * di1;

    // Pour les surfaces eclairees : numerateurs d'attributs multiplies par 1/w.
    float du0 = 0, du1 = 0, dv0 = 0, dv1 = 0;
    float dwX0 = 0, dwX1 = 0, dwY0 = 0, dwY1 = 0, dwZ0 = 0, dwZ1 = 0;
    float dnX0 = 0, dnX1 = 0, dnY0 = 0, dnY1 = 0, dnZ0 = 0, dnZ1 = 0;
    float dtX0 = 0, dtX1 = 0, dtY0 = 0, dtY1 = 0, dtZ0 = 0, dtZ1 = 0;
    du0 = p[0]->u * iz[0] - p[2]->u * iz[2];
    du1 = p[1]->u * iz[1] - p[2]->u * iz[2];
    dv0 = p[0]->v * iz[0] - p[2]->v * iz[2];
    dv1 = p[1]->v * iz[1] - p[2]->v * iz[2];
    if constexpr (Lit) {
      dwX0 = p[0]->world.x * iz[0] - p[2]->world.x * iz[2];
      dwX1 = p[1]->world.x * iz[1] - p[2]->world.x * iz[2];
      dwY0 = p[0]->world.y * iz[0] - p[2]->world.y * iz[2];
      dwY1 = p[1]->world.y * iz[1] - p[2]->world.y * iz[2];
      dwZ0 = p[0]->world.z * iz[0] - p[2]->world.z * iz[2];
      dwZ1 = p[1]->world.z * iz[1] - p[2]->world.z * iz[2];
      dnX0 = p[0]->normal.x * iz[0] - p[2]->normal.x * iz[2];
      dnX1 = p[1]->normal.x * iz[1] - p[2]->normal.x * iz[2];
      dnY0 = p[0]->normal.y * iz[0] - p[2]->normal.y * iz[2];
      dnY1 = p[1]->normal.y * iz[1] - p[2]->normal.y * iz[2];
      dnZ0 = p[0]->normal.z * iz[0] - p[2]->normal.z * iz[2];
      dnZ1 = p[1]->normal.z * iz[1] - p[2]->normal.z * iz[2];
      dtX0 = p[0]->tangent.x * iz[0] - p[2]->tangent.x * iz[2];
      dtX1 = p[1]->tangent.x * iz[1] - p[2]->tangent.x * iz[2];
      dtY0 = p[0]->tangent.y * iz[0] - p[2]->tangent.y * iz[2];
      dtY1 = p[1]->tangent.y * iz[1] - p[2]->tangent.y * iz[2];
      dtZ0 = p[0]->tangent.z * iz[0] - p[2]->tangent.z * iz[2];
      dtZ1 = p[1]->tangent.z * iz[1] - p[2]->tangent.z * iz[2];
    }
    for (int py = y0; py <= y1; ++py) {
      float w0 = rowW0, w1 = rowW1;
      float iw = iz[2] + w0 * di0 + w1 * di1;
      float zn = z2 + w0 * dz0 + w1 * dz1;
      const float u2r = p[2]->u * iz[2], v2r = p[2]->v * iz[2];
      float nu = u2r + w0 * du0 + w1 * du1;
      float nv = v2r + w0 * dv0 + w1 * dv1;
      float nwx = 0, nwy = 0, nwz = 0, nnx = 0, nny = 0, nnz = 0, ntx = 0, nty = 0, ntz = 0;
      if constexpr (Lit) {
        nwx = p[2]->world.x * iz[2] + w0 * dwX0 + w1 * dwX1;
        nwy = p[2]->world.y * iz[2] + w0 * dwY0 + w1 * dwY1;
        nwz = p[2]->world.z * iz[2] + w0 * dwZ0 + w1 * dwZ1;
        nnx = p[2]->normal.x * iz[2] + w0 * dnX0 + w1 * dnX1;
        nny = p[2]->normal.y * iz[2] + w0 * dnY0 + w1 * dnY1;
        nnz = p[2]->normal.z * iz[2] + w0 * dnZ0 + w1 * dnZ1;
        ntx = p[2]->tangent.x * iz[2] + w0 * dtX0 + w1 * dtX1;
        nty = p[2]->tangent.y * iz[2] + w0 * dtY0 + w1 * dtY1;
        ntz = p[2]->tangent.z * iz[2] + w0 * dtZ0 + w1 * dtZ1;
      }
      const size_t row = size_t(py) * w;
      for (int px = x0; px <= x1; ++px) {
        float w2 = 1.f - w0 - w1;
        if (w0 >= -1e-5f && w1 >= -1e-5f && w2 >= -1e-5f) {
          size_t k = row + size_t(px);
          float d = std::clamp(zn * 0.5f + 0.5f, 0.f, 1.f);
          if (d < depth[k]) {
            if (depthOnly) {
              depth[k] = d;
            } else {
              float invIw = fastReciprocal(iw);
              Frag f;
              f.iz = iw;
              f.zNdc = zn;
              f.izZ = zn;
              f.u = nu * invIw;
              f.v = nv * invIw;
              if constexpr (Lit) {
                f.world = {nwx * invIw, nwy * invIw, nwz * invIw};
                f.normal = {nnx * invIw, nny * invIw, nnz * invIw};
                f.tangent = {ntx * invIw, nty * invIw, ntz * invIw};
              }
              depth[k] = d;
              color[k] = shade(f);
            }
          }
        }
        w0 += dw0dx; w1 += dw1dx;
        iw += diwx; zn += dznx;
        nu += dw0dx * du0 + dw1dx * du1;
        nv += dw0dx * dv0 + dw1dx * dv1;
        if constexpr (Lit) {
          nwx += dw0dx * dwX0 + dw1dx * dwX1;
          nwy += dw0dx * dwY0 + dw1dx * dwY1;
          nwz += dw0dx * dwZ0 + dw1dx * dwZ1;
          nnx += dw0dx * dnX0 + dw1dx * dnX1;
          nny += dw0dx * dnY0 + dw1dx * dnY1;
          nnz += dw0dx * dnZ0 + dw1dx * dnZ1;
          ntx += dw0dx * dtX0 + dw1dx * dtX1;
          nty += dw0dx * dtY0 + dw1dx * dtY1;
          ntz += dw0dx * dtZ0 + dw1dx * dtZ1;
        }
      }
      rowW0 += dw0dy; rowW1 += dw1dy;
    }
  }

  float sampleShadow(Vec3 world, float bias) const {
    if (!shadowsEnabled || shadowMap.empty()) return 1.f;
    Vec4 lp = transform(lightViewProj, world);
    if (lp.w <= 1e-6f) return 1.f;
    float nx = lp.x / lp.w, ny = lp.y / lp.w, nz = lp.z / lp.w;
    if (nx < -1.f || nx > 1.f || ny < -1.f || ny > 1.f || nz < -1.f || nz > 1.f) return 1.f;
    int sx = int((nx * 0.5f + 0.5f) * shadowSize);
    int sy = int((ny * 0.5f + 0.5f) * shadowSize);
    sx = std::clamp(sx, 0, shadowSize - 1);
    sy = std::clamp(sy, 0, shadowSize - 1);
    float d = depth01(nz);
    float lit = 0.f;
    for (int oy = -1; oy <= 1; ++oy) {
      for (int ox = -1; ox <= 1; ++ox) {
        int px = std::clamp(sx + ox, 0, shadowSize - 1);
        int py = std::clamp(sy + oy, 0, shadowSize - 1);
        lit += d - bias <= shadowMap[size_t(py) * shadowSize + px] ? 1.f : 0.f;
      }
    }
    return lit / 9.f;
  }

  void rasterDepth(const ClipVertex& a, const ClipVertex& b, const ClipVertex& c) {
    if (a.clip.w <= 1e-6f || b.clip.w <= 1e-6f || c.clip.w <= 1e-6f) return;
    const ClipVertex* p[3] = {&a, &b, &c};
    float x[3], y[3], z[3];
    for (int i = 0; i < 3; ++i) {
      float iw = 1.f / p[i]->clip.w;
      x[i] = (p[i]->clip.x * iw * 0.5f + 0.5f) * shadowSize;
      y[i] = (0.5f - p[i]->clip.y * iw * 0.5f) * shadowSize;
      z[i] = depth01(p[i]->clip.z * iw);
    }
    float area = (x[1] - x[0]) * (y[2] - y[0]) - (x[2] - x[0]) * (y[1] - y[0]);
    if (std::fabs(area) < 1e-6f) return;
    float ia = 1.f / area;
    int x0 = std::max(0, int(std::floor(std::min({x[0], x[1], x[2]}))));
    int x1 = std::min(shadowSize - 1, int(std::ceil(std::max({x[0], x[1], x[2]}))));
    int y0 = std::max(0, int(std::floor(std::min({y[0], y[1], y[2]}))));
    int y1 = std::min(shadowSize - 1, int(std::ceil(std::max({y[0], y[1], y[2]}))));
    for (int py = y0; py <= y1; ++py) {
      float fy = py + 0.5f;
      for (int px = x0; px <= x1; ++px) {
        float fx = px + 0.5f;
        float w0 = ((x[1] - fx) * (y[2] - fy) - (x[2] - fx) * (y[1] - fy)) * ia;
        float w1 = ((x[2] - fx) * (y[0] - fy) - (x[0] - fx) * (y[2] - fy)) * ia;
        float w2 = 1.f - w0 - w1;
        if (w0 < -1e-5f || w1 < -1e-5f || w2 < -1e-5f) continue;
        float d = w0 * z[0] + w1 * z[1] + w2 * z[2];
        size_t k = size_t(py) * shadowSize + px;
        if (d < shadowMap[k]) shadowMap[k] = d;
      }
    }
  }

  void drawMesh(const Mesh& mesh, const Mat4& model, const Material& mat, const Mat4& vp,
                const Frustum* frustum, bool depthOnly, bool receiveShadow = true) {
    if (!mesh.valid()) return;
    if (!depthOnly && frustum) {
      // Transformation des 8 coins de la boite locale pour le test de frustum.
      Aabb wb;
      const Vec3& lo = mesh.bounds.lo;
      const Vec3& hi = mesh.bounds.hi;
      for (int i = 0; i < 8; ++i)
        wb.add(transformPoint(model, {i & 1 ? hi.x : lo.x, i & 2 ? hi.y : lo.y, i & 4 ? hi.z : lo.z}));
      if (!frustum->intersects(wb)) {
        if (statsEnabled) ++trianglesCulled;
        return;
      }
    }
    if (statsEnabled) ++drawCalls;
    auto clipVert = [&](const Vertex& v) {
      Vec4 wp = transform(model, v.pos);
      ClipVertex cv;
      cv.world = {wp.x / wp.w, wp.y / wp.w, wp.z / wp.w};
      cv.clip = transform(vp, cv.world);
      cv.normal = normalize(transformDir(model, v.normal));
      cv.tangent = normalize(transformDir(model, v.tangent));
      cv.u = v.u;
      cv.v = v.v;
      return cv;
    };
    const bool hasTex = mat.texture && mat.texture->valid();
    const bool hasNormalMap = mat.normalMap && mat.normalMap->valid();
    const bool hasRoughMap = mat.roughnessMap && mat.roughnessMap->valid();
    const bool hasPoints = !pointLights.empty();
    const bool hasDir = lightIntensity > 0.f &&
                        (lightColor.x > 0.f || lightColor.y > 0.f || lightColor.z > 0.f);
    const float matRough = std::clamp(mat.roughness, 0.04f, 1.f);
    const float matMetal = std::clamp(mat.metallic, 0.f, 1.f);
    const float matReflect = std::clamp(mat.reflectivity, 0.f, 1.f);
    const float matEmissive = std::max(0.f, mat.emissive);
    const float matNormalStrength = mat.normalStrength;
    const bool matFiltered = mat.filtered;
    const bool matUnlit = mat.unlit;
    const float uvU = mat.uvScaleU, uvV = mat.uvScaleV;
    for (size_t i = 0; i + 2 < mesh.indices.size(); i += 3) {
      uint32_t ia = mesh.indices[i], ib = mesh.indices[i + 1], ic = mesh.indices[i + 2];
      if (ia >= mesh.vertices.size() || ib >= mesh.vertices.size() || ic >= mesh.vertices.size())
        continue;
      ClipVertex tri[3] = {clipVert(mesh.vertices[ia]), clipVert(mesh.vertices[ib]),
                           clipVert(mesh.vertices[ic])};
      ClipVertex poly[4];
      int n = clipNear(tri, poly);
      for (int k = 1; k + 1 < n; ++k) {
        const ClipVertex& a = poly[0];
        const ClipVertex& b = poly[k];
        const ClipVertex& c = poly[k + 1];
        if (statsEnabled) ++trianglesDrawn;
        if (depthOnly) {
          rasterDepth(a, b, c);
          continue;
        }
        auto shade = [&](const Frag& f) -> uint32_t {
          float uu = f.u * uvU, vv = f.v * uvV;
          uint32_t texel = hasTex ? (matFiltered ? mat.texture->sampleBilinear(uu, vv)
                                                 : mat.texture->sample(uu, vv))
                                  : 0xFFFFFFFFu;
          uint32_t tint = mat.color;
          if (matUnlit) {
            if (!hasTex) return tint;
            uint32_t ur = uint32_t(((texel >> 16) & 255u) * ((tint >> 16) & 255u) / 255u);
            uint32_t ug = uint32_t(((texel >> 8) & 255u) * ((tint >> 8) & 255u) / 255u);
            uint32_t ub = uint32_t((texel & 255u) * (tint & 255u) / 255u);
            return 0xFF000000u | (ur << 16) | (ug << 8) | ub;
          }
          float r = float((texel >> 16) & 255) * (1.f / 255.f) *
                    (float((tint >> 16) & 255) * (1.f / 255.f));
          float g = float((texel >> 8) & 255) * (1.f / 255.f) *
                    (float((tint >> 8) & 255) * (1.f / 255.f));
          float b = float(texel & 255) * (1.f / 255.f) *
                    (float(tint & 255) * (1.f / 255.f));
          if (linearPipeline) {
            r = kSrgbDecode[size_t((texel >> 16) & 255)] *
                kSrgbDecode[size_t((tint >> 16) & 255)];
            g = kSrgbDecode[size_t((texel >> 8) & 255)] *
                kSrgbDecode[size_t((tint >> 8) & 255)];
            b = kSrgbDecode[size_t(texel & 255)] * kSrgbDecode[size_t(tint & 255)];
          }
          Vec3 N = fastNormalize(f.normal);
          if (hasNormalMap) {
            uint32_t nm = mat.normalMap->sampleBilinear(uu, vv);
            float nx = float((nm >> 16) & 255) * (2.f / 255.f) - 1.f;
            float ny = float((nm >> 8) & 255) * (2.f / 255.f) - 1.f;
            float nz = float(nm & 255) * (2.f / 255.f) - 1.f;
            Vec3 T = f.tangent - N * dot(N, f.tangent);
            if (dot(T, T) < 1e-8f) T = Vec3{1, 0, 0};
            T = fastNormalize(T);
            Vec3 B = cross(N, T);
            N = fastNormalize(T * (nx * matNormalStrength) + B * (ny * matNormalStrength) +
                              N * nz);
          }
          float rough = matRough;
          if (hasRoughMap)
            rough = std::clamp(rough * (float((mat.roughnessMap->sampleBilinear(uu, vv) >> 16) &
                                             255) * (1.f / 255.f)), 0.04f, 1.f);
          float metal = matMetal;
          Vec3 toCam = cameraPos - f.world;
          Vec3 V = fastNormalize(toCam);
          float NdotV = std::max(0.001f, dot(N, V));
          float invMetal = 1.f - metal;
          Vec3 F0{0.04f + (r - 0.04f) * metal, 0.04f + (g - 0.04f) * metal,
                  0.04f + (b - 0.04f) * metal};
          float alpha = rough * rough;
          float a2 = alpha * alpha;
          float k = (rough + 1.f) * (rough + 1.f) * 0.125f;
          float oneMinusK = 1.f - k;
          float gvDen = NdotV * oneMinusK + k;
          Vec3 Lo{0, 0, 0};
          auto addLight = [&](Vec3 L, Vec3 radiance, float shadow) {
            float NdotL = dot(N, L);
            if (NdotL <= 0.f) return;
            Vec3 vl = V + L;
            float invVL = fastInvSqrt(dot(vl, vl));
            if (invVL <= 0.f) return;
            float NdotH = std::max(0.f, dot(N, vl) * invVL);
            float VdotH = std::max(0.f, (NdotV + dot(V, L)) * invVL);
            float nh2 = NdotH * NdotH;
            float den = nh2 * (a2 - 1.f) + 1.f;
            // Forme combinee de Cook-Torrance : une seule reciproque.
            float specDen = 12.5663706f * den * den * (NdotL * oneMinusK + k) * gvDen + 1e-10f;
            float specScale = a2 * fastReciprocal(specDen);
            float f5 = pow5(1.f - VdotH);
            float Fr = F0.x + (1.f - F0.x) * f5;
            float Fg = F0.y + (1.f - F0.y) * f5;
            float Fb = F0.z + (1.f - F0.z) * f5;
            float diff = NdotL * shadow;
            // Diffuse Lambert (1/pi) et speculaire Cook-Torrance deja normalisee.
            const float kInvPi = 0.318309886f;
            Lo.x += ((1.f - Fr) * invMetal * r * kInvPi + specScale * Fr) * radiance.x * diff;
            Lo.y += ((1.f - Fg) * invMetal * g * kInvPi + specScale * Fg) * radiance.y * diff;
            Lo.z += ((1.f - Fb) * invMetal * b * kInvPi + specScale * Fb) * radiance.z * diff;
          };
          if (hasDir) {
            float shadowDir = receiveShadow ? sampleShadow(f.world, 0.0022f) : 1.f;
            addLight(-lightDir, lightColor * (lightIntensity * 3.14159265f), shadowDir);
          }
          if (hasPoints) {
            for (size_t li = 0; li < pointLights.size() && li < 8; ++li) {
              const PointLight& pl = pointLights[li];
              Vec3 toL = pl.position - f.world;
              float d2 = dot(toL, toL);
              if (d2 >= pl.radius * pl.radius || d2 < 1e-8f) continue;
              float invD = fastInvSqrt(d2);
              float dist = d2 * invD;
              float att = 1.f - dist / pl.radius;
              att = att * att * fastReciprocal(1.f + d2 * 0.12f);
              addLight(toL * invD, pl.color * (pl.intensity * 3.14159265f * att), 1.f);
            }
          }
          // Ambiante hemispherique.
          float hemi = N.y * 0.5f + 0.5f;
          float ambI = ambient * (linearPipeline ? 1.4f : 1.f) * (1.f - metal * 0.7f);
          Lo.x += r * (0.10f + 0.26f * hemi) * ambI;
          Lo.y += g * (0.09f + 0.37f * hemi) * ambI;
          Lo.z += b * (0.08f + 0.60f * hemi) * ambI;
          if (matReflect > 0.f) {
            Vec3 R = N * (2.f * NdotV) - V;
            float up = std::clamp(R.y * 0.5f + 0.5f, 0.f, 1.f);
            float fres = pow5(1.f - NdotV);
            float env = (matReflect + (1.f - matReflect) * fres) * (1.f - rough * 0.75f);
            Lo.x += (0.35f + 0.35f * up) * env * (F0.x * 0.75f + 0.25f * r * invMetal);
            Lo.y += (0.45f + 0.35f * up) * env * (F0.y * 0.75f + 0.25f * g * invMetal);
            Lo.z += (0.72f + 0.20f * up) * env * (F0.z * 0.75f + 0.25f * b * invMetal);
          }
          Lo.x += r * matEmissive * 2.2f;
          Lo.y += g * matEmissive * 2.2f;
          Lo.z += b * matEmissive * 2.2f;
          if (linearPipeline && fogDensity > 0.f) {
            float dw = dot(toCam, toCam);
            float fd = std::max(0.f, dw * fastInvSqrt(dw) - fogStart) * fogDensity;
            float fog = 1.f - fastExpNeg(fd * fd);
            Lo.x += (kSrgbDecode[size_t((fogColor >> 16) & 255)] - Lo.x) * fog;
            Lo.y += (kSrgbDecode[size_t((fogColor >> 8) & 255)] - Lo.y) * fog;
            Lo.z += (kSrgbDecode[size_t(fogColor & 255)] - Lo.z) * fog;
          }
          if (linearPipeline) {
            float r2 = acesTone(Lo.x * exposure);
            float g2 = acesTone(Lo.y * exposure);
            float b2 = acesTone(Lo.z * exposure);
            return 0xFF000000u | (linearToSrgb8(r2) << 16) | (linearToSrgb8(g2) << 8) |
                   linearToSrgb8(b2);
          }
          auto cl = [](float v) { return uint32_t(std::clamp(v, 0.f, 1.f) * 255.f + 0.5f); };
          return 0xFF000000u | (cl(Lo.x) << 16) | (cl(Lo.y) << 8) | cl(Lo.z);
        };
        if (depthOnly)
          raster<false>(a, b, c, true, shade);
        else if (mat.unlit)
          raster<false>(a, b, c, false, shade);
        else
          raster<true>(a, b, c, false, shade);
      }
    }
  }

  static float lumaOf(uint32_t c) {
    return (0.2126f * float((c >> 16) & 255) + 0.7152f * float((c >> 8) & 255) +
            0.0722f * float(c & 255)) / 255.f;
  }

  // Bloom : extraction des hautes lumieres, flou gaussien separable,
  // puis composition additive douce dans l'image.
  void applyBloom() {
    if (w < 8 || h < 8) return;
    const int bw = std::max(1, w / 4), bh = std::max(1, h / 4);
    bloomA_.resize(size_t(bw) * bh);
    bloomB_.resize(size_t(bw) * bh);
    const float threshold = 0.62f, knee = 0.30f;
    for (int by = 0; by < bh; ++by) {
      for (int bx = 0; bx < bw; ++bx) {
        int x0 = bx * w / bw, x1 = std::max(x0 + 1, (bx + 1) * w / bw);
        int y0 = by * h / bh, y1 = std::max(y0 + 1, (by + 1) * h / bh);
        float sr = 0, sg = 0, sb = 0;
        int cnt = 0;
        for (int y = y0; y < y1; ++y)
          for (int x = x0; x < x1; ++x) {
            uint32_t c = color[size_t(y) * w + x];
            float pr = float((c >> 16) & 255), pg = float((c >> 8) & 255), pb = float(c & 255);
            float lum = (0.2126f * pr + 0.7152f * pg + 0.0722f * pb) / 255.f;
            float k = std::clamp((lum - threshold) / knee, 0.f, 1.f);
            k = k * k * (3.f - 2.f * k);
            sr += pr * k; sg += pg * k; sb += pb * k;
            ++cnt;
          }
        float inv = cnt ? 1.f / float(cnt) : 0.f;
        sr *= inv; sg *= inv; sb *= inv;
        uint32_t r = uint32_t(std::min(255.f, sr));
        uint32_t g = uint32_t(std::min(255.f, sg));
        uint32_t b = uint32_t(std::min(255.f, sb));
        bloomA_[size_t(by) * bw + bx] = 0xFF000000u | (r << 16) | (g << 8) | b;
      }
    }
    // Flou horizontal puis vertical (noyau 1 4 6 4 1).
    static const int offs[5] = {-2, -1, 0, 1, 2};
    static const int wgt[5] = {1, 4, 6, 4, 1};
    bloomB_.assign(size_t(bw) * bh, 0xFF000000u);
    for (int y = 0; y < bh; ++y) {
      for (int x = 0; x < bw; ++x) {
        int r = 0, g = 0, b = 0;
        for (int k = 0; k < 5; ++k) {
          int sx = std::clamp(x + offs[k], 0, bw - 1);
          uint32_t c = bloomA_[size_t(y) * bw + sx];
          r += int((c >> 16) & 255) * wgt[k];
          g += int((c >> 8) & 255) * wgt[k];
          b += int(c & 255) * wgt[k];
        }
        bloomB_[size_t(y) * bw + x] = 0xFF000000u | (uint32_t(r / 16) << 16) |
                                      (uint32_t(g / 16) << 8) | uint32_t(b / 16);
      }
    }
    for (int y = 0; y < bh; ++y) {
      for (int x = 0; x < bw; ++x) {
        int r = 0, g = 0, b = 0;
        for (int k = 0; k < 5; ++k) {
          int sy = std::clamp(y + offs[k], 0, bh - 1);
          uint32_t c = bloomB_[size_t(sy) * bw + x];
          r += int((c >> 16) & 255) * wgt[k];
          g += int((c >> 8) & 255) * wgt[k];
          b += int(c & 255) * wgt[k];
        }
        bloomA_[size_t(y) * bw + x] = 0xFF000000u | (uint32_t(r / 16) << 16) |
                                      (uint32_t(g / 16) << 8) | uint32_t(b / 16);
      }
    }
    float strength = std::clamp(bloomStrength, 0.f, 2.f);
    if (strength <= 0.f) return;
    for (int y = 0; y < h; ++y) {
      int by = std::min(bh - 1, y * bh / h);
      for (int x = 0; x < w; ++x) {
        int bx = std::min(bw - 1, x * bw / w);
        uint32_t src = color[size_t(y) * w + x];
        uint32_t bl = bloomA_[size_t(by) * bw + bx];
        auto add = [&](int sh) {
          float c = float((src >> sh) & 255);
          float b = float((bl >> sh) & 255);
          return uint32_t(std::clamp(c + b * strength, 0.f, 255.f));
        };
        color[size_t(y) * w + x] = 0xFF000000u | (add(16) << 16) | (add(8) << 8) | add(0);
      }
    }
  }

  // Antialiasing spatial adaptatif : lisse uniquement les zones de fort
  // contraste le long du gradient dominant (approche FXAA simplifiee).
  void applyFxaa() {
    if (w < 3 || h < 3) return;
    postColor_ = color;
    for (int y = 1; y < h - 1; ++y) {
      for (int x = 1; x < w - 1; ++x) {
        size_t k = size_t(y) * w + x;
        uint32_t c = postColor_[k];
        uint32_t l = postColor_[k - 1], r = postColor_[k + 1];
        uint32_t u = postColor_[k - w], d = postColor_[k + w];
        float lc = lumaOf(c), ll = lumaOf(l), lr = lumaOf(r), lu = lumaOf(u), ld = lumaOf(d);
        float hi = std::max({lc, ll, lr, lu, ld});
        float lo = std::min({lc, ll, lr, lu, ld});
        float contrast = hi - lo;
        if (contrast < 0.09f) continue;
        float dirH = std::fabs(ll + lr - 2.f * lc);
        float dirV = std::fabs(lu + ld - 2.f * lc);
        uint32_t blend;
        if (dirH >= dirV) {
          blend = (((l >> 24) + (r >> 24)) / 2 << 24) |
                  (((((l >> 16) & 255) + ((r >> 16) & 255)) / 2) << 16) |
                  (((((l >> 8) & 255) + ((r >> 8) & 255)) / 2) << 8) |
                  (((l & 255) + (r & 255)) / 2);
        } else {
          blend = (((u >> 24) + (d >> 24)) / 2 << 24) |
                  (((((u >> 16) & 255) + ((d >> 16) & 255)) / 2) << 16) |
                  (((((u >> 8) & 255) + ((d >> 8) & 255)) / 2) << 8) |
                  (((u & 255) + (d & 255)) / 2);
        }
        float amount = std::clamp(contrast * 1.7f, 0.f, 0.55f);
        auto mixCh = [&](int sh) {
          float a = float((c >> sh) & 255), b = float((blend >> sh) & 255);
          return uint32_t(a + (b - a) * amount + 0.5f);
        };
        color[k] = 0xFF000000u | (mixCh(16) << 16) | (mixCh(8) << 8) | mixCh(0);
      }
    }
  }

  void applyGrade() {
    if (std::fabs(contrast - 1.f) < 1e-4f && std::fabs(saturation - 1.f) < 1e-4f &&
        vignette <= 1e-4f && grain <= 1e-4f)
      return;
    const float inv = 1.f / std::max(1.f, float(std::min(w, h)) * 0.5f);
    const float cx = float(w - 1) * 0.5f, cy = float(h - 1) * 0.5f;
    for (int y = 0; y < h; ++y) {
      for (int x = 0; x < w; ++x) {
        uint32_t c = color[size_t(y) * w + x];
        float r = float((c >> 16) & 255) / 255.f;
        float g = float((c >> 8) & 255) / 255.f;
        float b = float(c & 255) / 255.f;
        r = (r - 0.5f) * contrast + 0.5f;
        g = (g - 0.5f) * contrast + 0.5f;
        b = (b - 0.5f) * contrast + 0.5f;
        float l = 0.2126f * r + 0.7152f * g + 0.0722f * b;
        r = l + (r - l) * saturation;
        g = l + (g - l) * saturation;
        b = l + (b - l) * saturation;
        if (vignette > 1e-4f) {
          float dx = (float(x) - cx) * inv, dy = (float(y) - cy) * inv;
          float d = dx * dx + dy * dy;
          float v = 1.f - vignette * std::clamp(d * 0.55f, 0.f, 1.f);
          r *= v; g *= v; b *= v;
        }
        if (grain > 1e-4f) {
          uint32_t hsh = uint32_t(x) * 374761393u + uint32_t(y) * 668265263u +
                         gradeSeed * 1442695041u;
          hsh = (hsh ^ (hsh >> 13)) * 1274126177u;
          float n = float((hsh ^ (hsh >> 16)) & 0xFFFFu) / 65535.f - 0.5f;
          r += n * grain; g += n * grain; b += n * grain;
        }
        auto q = [](float v) { return uint32_t(std::clamp(v, 0.f, 1.f) * 255.f + 0.5f); };
        color[size_t(y) * w + x] = 0xFF000000u | (q(r) << 16) | (q(g) << 8) | q(b);
      }
    }
  }

  void postProcess() {
    if (bloom) applyBloom();
    applyGrade();
    if (fxaa) applyFxaa();
  }

  // Passe principale : culling, ombres, tri par couche puis dessin.
  void render(const std::vector<DrawItem>& items, const Camera& cam, const DirectionalLight& light,
              bool doPost = true) {
    if (int(color.size()) != w * h) resize(w, h);
    lightDir = normalize(light.direction);
    lightColor = light.color;
    lightIntensity = light.intensity;
    ambient = light.ambient;
    shadowsEnabled = light.shadows;
    cameraPos = cam.position;
    drawCalls = trianglesDrawn = trianglesCulled = 0;

    // Tri stable par couche (les objets opaques restent tries).
    std::vector<const DrawItem*> order;
    order.reserve(items.size());
    for (const DrawItem& it : items)
      if (it.mesh && it.mesh->valid()) order.push_back(&it);
    std::stable_sort(order.begin(), order.end(),
                     [](const DrawItem* a, const DrawItem* b) { return a->layer < b->layer; });

    if (shadowsEnabled) {
      // Boite englobante de la scene pour cadrer la carte d'ombres.
      Aabb scene;
      for (const DrawItem* it : order) {
        if (!it->castShadow) continue;
        const Vec3& lo = it->mesh->bounds.lo;
        const Vec3& hi = it->mesh->bounds.hi;
        for (int i = 0; i < 8; ++i)
          scene.add(transformPoint(it->model, {i & 1 ? hi.x : lo.x, i & 2 ? hi.y : lo.y,
                                               i & 4 ? hi.z : lo.z}));
      }
      if (scene.valid) {
        shadowMap.assign(size_t(shadowSize) * shadowSize, 1.f);
        Vec3 center = scene.center();
        float radius = std::max(1.f, length(scene.hi - scene.lo) * 0.6f);
        Vec3 up = std::fabs(lightDir.y) > 0.95f ? Vec3{0, 0, 1} : Vec3{0, 1, 0};
        Mat4 lv = Mat4::lookAt(center - lightDir * (radius * 2.f), center, up);
        Mat4 lp = Mat4::ortho(-radius, radius, -radius, radius, 0.05f, radius * 4.f + 10.f);
        lightViewProj = lp * lv;
        for (const DrawItem* it : order) {
          if (!it->castShadow) continue;
          drawMesh(*it->mesh, it->model, it->material, lightViewProj, nullptr, true, false);
        }
      } else {
        shadowsEnabled = false;
      }
    }
    Frustum frustum = Frustum::fromViewProj(cam.viewProj);
    for (const DrawItem* it : order)
      drawMesh(*it->mesh, it->model, it->material, cam.viewProj, &frustum, false,
               it->receiveShadow);
    if (doPost) postProcess();
  }
};

// --------------------------------------------------------- peau de squelette
struct Bone {
  int parent = -1;
  Vec3 offset{0, 0, 0};
  Vec3 rotation{0, 0, 0};  // Euler XYZ en radians
  Mat4 local() const {
    return Mat4::translation(offset) * Mat4::rotationY(rotation.y) *
           Mat4::rotationX(rotation.x) * Mat4::rotationZ(rotation.z);
  }
};

struct Skeleton {
  std::vector<Bone> bones;
  std::vector<Mat4> world;

  void compute() {
    world.resize(bones.size());
    for (size_t i = 0; i < bones.size(); ++i) {
      const Bone& b = bones[i];
      Mat4 l = b.local();
      if (b.parent >= 0 && size_t(b.parent) < i)
        world[i] = world[size_t(b.parent)] * l;
      else
        world[i] = l;
    }
  }
};

struct SkinnedMesh {
  Mesh base;
  std::vector<std::array<int, 4>> boneIndex;
  std::vector<std::array<float, 4>> boneWeight;

  void bind(const Mesh& mesh) {
    base = mesh;
    boneIndex.assign(base.vertices.size(), {0, 0, 0, 0});
    boneWeight.assign(base.vertices.size(), {1, 0, 0, 0});
  }
  void setWeight(size_t vertex, int bone, float weight) {
    if (vertex >= boneWeight.size() || bone < 0) return;
    boneWeight[vertex][0] = weight;
    boneIndex[vertex][0] = bone;
  }
  // Deforme dans un maillage deja alloue (aucune allocation par image).
  void deformInto(const Skeleton& sk, Mesh& out) const {
    out.vertices = base.vertices;
    out.indices = base.indices;
    if (sk.world.empty()) { out.bounds = base.bounds; return; }
    for (size_t i = 0; i < base.vertices.size(); ++i) {
      Vec3 p{0, 0, 0}, n{0, 0, 0}, tg{0, 0, 0};
      float total = 0.f;
      for (int k = 0; k < 4; ++k) {
        float wt = boneWeight[i][k];
        int bi = boneIndex[i][k];
        if (wt <= 0.f || bi < 0 || size_t(bi) >= sk.world.size()) continue;
        const Mat4& bm = sk.world[size_t(bi)];
        p += transformPoint(bm, base.vertices[i].pos) * wt;
        n += transformDir(bm, base.vertices[i].normal) * wt;
        tg += transformDir(bm, base.vertices[i].tangent) * wt;
        total += wt;
      }
      if (total > 1e-6f) {
        out.vertices[i].pos = p * (1.f / total);
        out.vertices[i].normal = normalize(n);
        out.vertices[i].tangent = normalize(tg);
      }
    }
    out.computeBounds();
  }
  Mesh deform(const Skeleton& sk) const {
    Mesh out;
    deformInto(sk, out);
    return out;
  }
};

// ------------------------------------------------------------- particules
struct Particle {
  Vec3 pos, vel;
  float life = 0, maxLife = 1;
  float size = 2;
  uint32_t color = 0xFFFFFFFFu;
};

struct ParticleSystem {
  std::vector<Particle> particles;
  float gravity = -9.8f;
  uint32_t seed = 1;

  float random01() {
    seed = seed * 1664525u + 1013904223u;
    return float((seed >> 8) & 0xFFFF) / 65535.f;
  }
  void emit(Vec3 pos, Vec3 vel, float life, float size, uint32_t color) {
    if (particles.size() >= 1024) return;
    Particle p;
    p.pos = pos; p.vel = vel; p.life = p.maxLife = std::max(0.01f, life);
    p.size = size; p.color = color;
    particles.push_back(p);
  }
  void burst(Vec3 pos, int count, float speed, float life, uint32_t color) {
    for (int i = 0; i < count; ++i) {
      Vec3 dir{random01() * 2.f - 1.f, random01() * 2.f - 1.f, random01() * 2.f - 1.f};
      emit(pos, normalize(dir) * (speed * (0.4f + 0.6f * random01())),
           life * (0.6f + 0.4f * random01()), 1.f + random01() * 2.f, color);
    }
  }
  void update(float dt) {
    for (Particle& p : particles) {
      p.life -= dt;
      p.vel.y += gravity * dt;
      p.pos += p.vel * dt;
    }
    particles.erase(std::remove_if(particles.begin(), particles.end(),
                                   [](const Particle& p) { return p.life <= 0.f; }),
                    particles.end());
  }
  int draw(Renderer& r, const Camera& cam) const {
    int drawn = 0;
    float f = 1.f / std::tan(cam.fovY * 0.5f);
    float aspect = r.h > 0 ? float(r.w) / r.h : 1.f;
    for (const Particle& p : particles) {
      Vec4 c = transform(cam.viewProj, p.pos);
      if (c.w <= 1e-4f) continue;
      float nx = c.x / c.w, ny = c.y / c.w, nz = c.z / c.w;
      if (nx < -1 || nx > 1 || ny < -1 || ny > 1 || nz < -1 || nz > 1) continue;
      int sx = int((nx * 0.5f + 0.5f) * r.w);
      int sy = int((0.5f - ny * 0.5f) * r.h);
      float d = Renderer::depth01(nz);
      int sz = std::max(1, int(p.size));
      float fade = std::clamp(p.life / p.maxLife, 0.f, 1.f);
      uint32_t col = p.color;
      uint32_t a = uint8_t(float((col >> 24) & 255) * fade);
      col = (col & 0x00FFFFFFu) | (a << 24);
      for (int dy = -sz; dy <= sz; ++dy)
        for (int dx = -sz; dx <= sz; ++dx) {
          if (dx * dx + dy * dy > sz * sz) continue;
          int x = sx + dx, y = sy + dy;
          if (x < 0 || y < 0 || x >= r.w || y >= r.h) continue;
          size_t k = size_t(y) * r.w + x;
          if (d >= r.depth[k]) continue;
          r.color[k] = col;
          ++drawn;
        }
    }
    (void)f; (void)aspect;
    return drawn;
  }
};

}  // namespace gpx3d
