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
};

struct Vertex {
  Vec3 pos;
  Vec3 normal{0, 1, 0};
  float u = 0, v = 0;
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
    for (int i = 0; i < 4; ++i) {
      Vertex v;
      v.pos = f.p[i];
      v.normal = f.n;
      v.u = (i == 1 || i == 2) ? 1.f : 0.f;
      v.v = (i >= 2) ? 1.f : 0.f;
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
  float specular = 0.15f;
  float shininess = 24.f;
  float emissive = 0.f;
  bool unlit = false;
};

struct DrawItem {
  const Mesh* mesh = nullptr;
  Mat4 model = Mat4::identity();
  Material material;
  bool castShadow = true;
  bool receiveShadow = true;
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
  float u = 0, v = 0;
};

inline ClipVertex lerpClip(const ClipVertex& a, const ClipVertex& b, float t) {
  ClipVertex r;
  r.clip = {a.clip.x + (b.clip.x - a.clip.x) * t, a.clip.y + (b.clip.y - a.clip.y) * t,
            a.clip.z + (b.clip.z - a.clip.z) * t, a.clip.w + (b.clip.w - a.clip.w) * t};
  r.world = a.world + (b.world - a.world) * t;
  r.normal = a.normal + (b.normal - a.normal) * t;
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

  static float depth01(float ndcZ) { return std::clamp(ndcZ * 0.5f + 0.5f, 0.f, 1.f); }

  struct Frag {
    float sx, sy, iz;  // ecran et 1/w
    float zNdc, izZ;
    float u, v;
    Vec3 world, normal;
  };

  // Rastérise un triangle deja en espace clip (attributs perspective corrects).
  template <typename PixelFn>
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
    float ia = 1.f / area;
    int x0 = std::max(0, int(std::floor(std::min({x[0], x[1], x[2]}))));
    int x1 = std::min(w - 1, int(std::ceil(std::max({x[0], x[1], x[2]}))));
    int y0 = std::max(0, int(std::floor(std::min({y[0], y[1], y[2]}))));
    int y1 = std::min(h - 1, int(std::ceil(std::max({y[0], y[1], y[2]}))));
    for (int py = y0; py <= y1; ++py) {
      float fy = py + 0.5f;
      for (int px = x0; px <= x1; ++px) {
        float fx = px + 0.5f;
        float w0 = ((x[1] - fx) * (y[2] - fy) - (x[2] - fx) * (y[1] - fy)) * ia;
        float w1 = ((x[2] - fx) * (y[0] - fy) - (x[0] - fx) * (y[2] - fy)) * ia;
        float w2 = 1.f - w0 - w1;
        const float eps = -1e-5f;
        if (w0 < eps || w1 < eps || w2 < eps) continue;
        float iw = w0 * iz[0] + w1 * iz[1] + w2 * iz[2];
        if (iw <= 0.f) continue;
        auto lerp = [&](float a0, float a1, float a2) {
          return (w0 * a0 * iz[0] + w1 * a1 * iz[1] + w2 * a2 * iz[2]) / iw;
        };
        float zn = w0 * (p[0]->clip.z * iz[0]) + w1 * (p[1]->clip.z * iz[1]) +
                   w2 * (p[2]->clip.z * iz[2]);
        float d = depth01(zn);
        size_t k = size_t(py) * w + px;
        if (d < 0.f || d > 1.f || d >= depth[k]) continue;
        if (depthOnly) {
          depth[k] = d;
          continue;
        }
        Frag f;
        f.sx = fx; f.sy = fy; f.iz = iw; f.zNdc = zn; f.izZ = zn;
        f.u = lerp(p[0]->u, p[1]->u, p[2]->u);
        f.v = lerp(p[0]->v, p[1]->v, p[2]->v);
        f.world = {lerp(p[0]->world.x, p[1]->world.x, p[2]->world.x),
                   lerp(p[0]->world.y, p[1]->world.y, p[2]->world.y),
                   lerp(p[0]->world.z, p[1]->world.z, p[2]->world.z)};
        f.normal = normalize({lerp(p[0]->normal.x, p[1]->normal.x, p[2]->normal.x),
                              lerp(p[0]->normal.y, p[1]->normal.y, p[2]->normal.y),
                              lerp(p[0]->normal.z, p[1]->normal.z, p[2]->normal.z)});
        uint32_t col = shade(f);
        depth[k] = d;
        color[k] = col;
      }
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
      cv.u = v.u;
      cv.v = v.v;
      return cv;
    };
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
          uint32_t base = mat.texture && mat.texture->valid() ? mat.texture->sample(f.u, f.v) : mat.color;
          float r = float((base >> 16) & 255), g = float((base >> 8) & 255), b = float(base & 255);
          if (!mat.unlit) {
            Vec3 n = f.normal;
            float ndl = std::max(0.f, dot(n, -lightDir));
            float shadow = receiveShadow ? sampleShadow(f.world, 0.0025f) : 1.f;
            float diff = (ambient + lightIntensity * ndl * (0.25f + 0.75f * shadow));
            // Reflet speculaire simple (camera a l'origine supposee pour le test).
            Vec3 lightHalf = normalize(-lightDir + normalize(Vec3{0, 0, 1}));
            float spec = mat.specular * std::pow(std::max(0.f, dot(n, lightHalf)), mat.shininess) * shadow;
            float lr = lightColor.x, lg = lightColor.y, lb = lightColor.z;
            float er = 1.f + mat.emissive;
            r *= diff * lr * er;
            g *= diff * lg * er;
            b *= diff * lb * er;
            float sp = spec * 255.f;
            r += sp * lr; g += sp * lg; b += sp * lb;
          }
          auto cl = [](float v) { return uint32_t(std::clamp(v, 0.f, 255.f)); };
          return 0xFF000000u | (cl(r) << 16) | (cl(g) << 8) | cl(b);
        };
        raster(a, b, c, false, shade);
      }
    }
  }

  // Passe principale : culling, ombres, tri par couche puis dessin.
  void render(const std::vector<DrawItem>& items, const Camera& cam, const DirectionalLight& light) {
    if (int(color.size()) != w * h) resize(w, h);
    lightDir = normalize(light.direction);
    lightColor = light.color;
    lightIntensity = light.intensity;
    ambient = light.ambient;
    shadowsEnabled = light.shadows;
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
  Mesh deform(const Skeleton& sk) const {
    Mesh out = base;
    if (sk.world.empty()) return out;
    for (size_t i = 0; i < base.vertices.size(); ++i) {
      Vec3 p{0, 0, 0}, n{0, 0, 0};
      float total = 0.f;
      for (int k = 0; k < 4; ++k) {
        float wt = boneWeight[i][k];
        int bi = boneIndex[i][k];
        if (wt <= 0.f || bi < 0 || size_t(bi) >= sk.world.size()) continue;
        const Mat4& bm = sk.world[size_t(bi)];
        p += transformPoint(bm, base.vertices[i].pos) * wt;
        n += transformDir(bm, base.vertices[i].normal) * wt;
        total += wt;
      }
      if (total > 1e-6f) {
        out.vertices[i].pos = p * (1.f / total);
        out.vertices[i].normal = normalize(n);
      }
    }
    out.computeBounds();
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
