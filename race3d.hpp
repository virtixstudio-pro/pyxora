// Course 3D GPX : moteur logiciel (z-buffer, Gouraud perspective, brouillard). VIRTIX STUDIO.
#pragma once
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <string>
#include <vector>
#include "pyxora.hpp"

namespace r3d {
using namespace pyx;
struct V3 { float x = 0, y = 0, z = 0; };
inline V3 operator+(V3 a, V3 b) { return {a.x + b.x, a.y + b.y, a.z + b.z}; }
inline V3 operator-(V3 a, V3 b) { return {a.x - b.x, a.y - b.y, a.z - b.z}; }
inline V3 operator*(V3 a, float s) { return {a.x * s, a.y * s, a.z * s}; }
inline float dot(V3 a, V3 b) { return a.x * b.x + a.y * b.y + a.z * b.z; }
inline V3 cross(V3 a, V3 b) { return {a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x}; }
inline V3 norm(V3 a) { float l = std::sqrt(dot(a, a)); return l > 1e-6f ? a * (1.f / l) : V3{0, 1, 0}; }
struct Col { float r = 0, g = 0, b = 0; };
inline Col mix(Col a, Col b, float t) { return {a.r + (b.r - a.r) * t, a.g + (b.g - a.g) * t, a.b + (b.b - a.b) * t}; }
inline float spow(float a, float e) { return a < 0 ? -std::pow(-a, e) : std::pow(a, e); }

struct Mesh {
  std::vector<V3> v, n; std::vector<std::array<int, 3>> f;
  void finish() {
    V3 c; for (auto& p : v) c = c + p;
    c = c * (1.f / float(std::max<size_t>(1, v.size())));
    n.assign(v.size(), V3{});
    for (auto& t : f) {
      V3 fn = cross(v[t[1]] - v[t[0]], v[t[2]] - v[t[0]]);
      if (dot(fn, (v[t[0]] + v[t[1]] + v[t[2]]) * (1.f / 3) - c) < 0) fn = fn * -1.f;
      for (int k = 0; k < 3; ++k) n[t[k]] = n[t[k]] + fn;
    }
    for (auto& q : n) q = norm(q);
  }
};
inline Mesh ellip(V3 s, float e, V3 o, int nu = 9, int nv = 18) {
  Mesh m;
  for (int i = 0; i <= nu; ++i) {
    float u = -1.5708f + 3.14159f * i / nu;
    for (int j = 0; j < nv; ++j) {
      float w = 6.28318f * j / nv;
      m.v.push_back({o.x + s.x * spow(std::cos(u), e) * spow(std::cos(w), e), o.y + s.y * spow(std::sin(u), e),
                     o.z + s.z * spow(std::cos(u), e) * spow(std::sin(w), e)});
    }
  }
  for (int i = 0; i < nu; ++i)
    for (int j = 0; j < nv; ++j) {
      int a = i * nv + j, b = i * nv + (j + 1) % nv, c = a + nv, d = b + nv;
      m.f.push_back({a, b, c}); m.f.push_back({b, d, c});
    }
  m.finish(); return m;
}
inline Mesh cyl(float r, float hw, V3 o, int ns = 14) {
  Mesh m;
  for (int k = 0; k < 2; ++k)
    for (int i = 0; i < ns; ++i) {
      float a = 6.28318f * i / ns;
      m.v.push_back({o.x + (k ? hw : -hw), o.y + r * std::cos(a), o.z + r * std::sin(a)});
    }
  m.v.push_back({o.x - hw, o.y, o.z}); m.v.push_back({o.x + hw, o.y, o.z});
  for (int i = 0; i < ns; ++i) {
    int j = (i + 1) % ns;
    m.f.push_back({i, j, ns + i}); m.f.push_back({j, ns + j, ns + i});
    m.f.push_back({2 * ns, j, i}); m.f.push_back({2 * ns + 1, ns + i, ns + j});
  }
  m.finish(); return m;
}
inline Mesh cone(float r, float h, float y0, int ns = 8) {
  Mesh m;
  for (int i = 0; i < ns; ++i) { float a = 6.28318f * i / ns; m.v.push_back({r * std::cos(a), y0, r * std::sin(a)}); }
  m.v.push_back({0, y0 + h, 0});
  for (int i = 0; i < ns; ++i) m.f.push_back({i, (i + 1) % ns, ns});
  m.finish(); return m;
}

struct Mat { Col base; float spec = 0, env = 0; Col emis; };

struct Ren {
  static constexpr int RW = 480, RH = 270;
  std::vector<float> zb = std::vector<float>(RW * RH);
  std::vector<uint32_t> fb = std::vector<uint32_t>(RW * RH);
  V3 cp, fw, rt, up; float F = 340, nearZ = 0.25f;
  Col fog{178, 205, 232};
  V3 L = norm({0.35f, 0.8f, -0.45f});
  struct CV { float x, y, z, r, g, b; };
  std::vector<CV> tmp;

  void cam(V3 pos, float yaw, float pit, float fov) {
    cp = pos;
    fw = {std::sin(yaw) * std::cos(pit), std::sin(pit), std::cos(yaw) * std::cos(pit)};
    rt = {std::cos(yaw), 0, -std::sin(yaw)};
    up = cross(fw, rt);
    F = RW * 0.5f / std::tan(fov * 0.5f);
  }
  void clear(float yaw, float pit) {
    int hz = int(RH * 0.5f + std::tan(pit) * F);
    uint32_t mc = 0xFF000000u | (92u << 16) | (116u << 8) | 150u;
    for (int y = 0; y < RH; ++y) {
      float t = hz > 0 ? std::min(1.f, std::max(0.f, float(y) / hz)) : 1.f;
      Col c = mix({46, 102, 196}, fog, std::pow(t, 1.7f));
      uint32_t px = 0xFF000000u | (uint32_t(c.r) << 16) | (uint32_t(c.g) << 8) | uint32_t(c.b);
      for (int x = 0; x < RW; ++x) fb[y * RW + x] = px;
    }
    for (int x = 0; x < RW; ++x) {
      float u = x + yaw * 520.f;
      float h = 30 + 20 * std::sin(u * 0.017f) + 11 * std::sin(u * 0.049f + 1.3f) + 5 * std::sin(u * 0.13f + 0.4f);
      for (int y = std::max(0, hz - int(h)); y < std::min(RH, hz + 1); ++y) fb[y * RW + x] = mc;
    }
    std::fill(zb.begin(), zb.end(), 0.f);
  }
  void raster(const CV& a, const CV& b, const CV& c) {
    const CV* p[3] = {&a, &b, &c};
    float sx[3], sy[3], iz[3], cr[3], cg[3], cb[3];
    for (int i = 0; i < 3; ++i) {
      iz[i] = 1.f / p[i]->z;
      sx[i] = RW * 0.5f + p[i]->x * iz[i] * F; sy[i] = RH * 0.5f - p[i]->y * iz[i] * F;
      cr[i] = p[i]->r * iz[i]; cg[i] = p[i]->g * iz[i]; cb[i] = p[i]->b * iz[i];
    }
    float area = (sx[1] - sx[0]) * (sy[2] - sy[0]) - (sx[2] - sx[0]) * (sy[1] - sy[0]);
    if (std::fabs(area) < 1e-4f) return;
    int x0 = std::max(0, int(std::floor(std::min({sx[0], sx[1], sx[2]}))));
    int x1 = std::min(RW - 1, int(std::ceil(std::max({sx[0], sx[1], sx[2]}))));
    int y0 = std::max(0, int(std::floor(std::min({sy[0], sy[1], sy[2]}))));
    int y1 = std::min(RH - 1, int(std::ceil(std::max({sy[0], sy[1], sy[2]}))));
    float ia = 1.f / area;
    auto cl = [](float v) { return v < 0 ? 0u : v > 255 ? 255u : uint32_t(v); };
    for (int y = y0; y <= y1; ++y)
      for (int x = x0; x <= x1; ++x) {
        float px = x + 0.5f, py = y + 0.5f;
        float w0 = ((sx[1] - px) * (sy[2] - py) - (sx[2] - px) * (sy[1] - py)) * ia;
        float w1 = ((sx[2] - px) * (sy[0] - py) - (sx[0] - px) * (sy[2] - py)) * ia;
        float w2 = 1.f - w0 - w1;
        if (w0 < 0 || w1 < 0 || w2 < 0) continue;
        float z = w0 * iz[0] + w1 * iz[1] + w2 * iz[2];
        size_t k = size_t(y) * RW + x;
        if (z <= zb[k]) continue;
        zb[k] = z;
        float s = 1.f / z;
        fb[k] = 0xFF000000u | cl((w0 * cr[0] + w1 * cr[1] + w2 * cr[2]) * s) << 16 |
                cl((w0 * cg[0] + w1 * cg[1] + w2 * cg[2]) * s) << 8 | cl((w0 * cb[0] + w1 * cb[1] + w2 * cb[2]) * s);
      }
  }
  void tri(CV a, CV b, CV c) {
    CV in[3] = {a, b, c}, out[4]; int n = 0;
    for (int i = 0; i < 3; ++i) {
      CV p = in[i], q = in[(i + 1) % 3];
      bool pi = p.z >= nearZ, qi = q.z >= nearZ;
      if (pi) out[n++] = p;
      if (pi != qi) {
        float t = (nearZ - p.z) / (q.z - p.z);
        out[n++] = {p.x + (q.x - p.x) * t, p.y + (q.y - p.y) * t, nearZ, p.r + (q.r - p.r) * t, p.g + (q.g - p.g) * t, p.b + (q.b - p.b) * t};
      }
    }
    for (int k = 1; k + 1 < n; ++k) raster(out[0], out[k], out[k + 1]);
  }
  CV vert(V3 p, V3 n, const Mat& m) {
    V3 d = p - cp, vv = norm(cp - p);
    float dist = std::sqrt(dot(d, d));
    float lum = 0.28f + 0.14f * (0.5f + 0.5f * n.y) + 0.85f * std::max(0.f, dot(n, L));
    float sp = m.spec > 0 ? m.spec * std::pow(std::max(0.f, dot(n, norm(L + vv))), 36.f) : 0.f;
    float fr = m.env > 0 ? m.env * (0.15f + std::pow(1.f - std::max(0.f, dot(n, vv)), 3.f)) : 0.f;
    Col c{m.base.r * lum + sp * 255 + 120 * fr + m.emis.r, m.base.g * lum + sp * 255 + 170 * fr + m.emis.g,
          m.base.b * lum + sp * 255 + 230 * fr + m.emis.b};
    c = mix(c, fog, 1.f - std::exp(-dist * 0.0105f));
    return {dot(d, rt), dot(d, up), dot(d, fw), c.r, c.g, c.b};
  }
  void mesh(const Mesh& m, V3 pos, float yaw, float sc, const Mat& mt) {
    float cy = std::cos(yaw), sy = std::sin(yaw);
    tmp.resize(m.v.size());
    for (size_t i = 0; i < m.v.size(); ++i) {
      V3 q = m.v[i] * sc, n = m.n[i];
      tmp[i] = vert(V3{q.x * cy + q.z * sy, q.y, -q.x * sy + q.z * cy} + pos, V3{n.x * cy + n.z * sy, n.y, -n.x * sy + n.z * cy}, mt);
    }
    for (auto& t : m.f) tri(tmp[t[0]], tmp[t[1]], tmp[t[2]]);
  }
  void quad(V3 a, V3 b, V3 c, V3 d, Col col) {
    Mat m; m.base = col;
    CV A = vert(a, {0, 1, 0}, m), B = vert(b, {0, 1, 0}, m), C = vert(c, {0, 1, 0}, m), D = vert(d, {0, 1, 0}, m);
    tri(A, B, C); tri(A, C, D);
  }
};

struct Race3D {
  Ren R; Mesh body, cab, wheel, tail, c1, c2, trunk;
  bool ready = false;
  float z = 0, px = 0, v = 20, steer = 0, nitro = 1, crashT = 0, dist = 0, best = 0, shake = 0, t = 0, yawS = 0, dtL = 0.016f;
  bool braking = false, crashed = false;
  struct T { float z, px, v; int c; } tr[6];
  static float rc(float z) { return 28 * std::sin(z * 0.006f) + 14 * std::sin(z * 0.0137f + 1.f); }
  static float rd(float z) { return 28 * 0.006f * std::cos(z * 0.006f) + 14 * 0.0137f * std::cos(z * 0.0137f + 1.f); }
  static float hsh(float a) { float s = std::sin(a * 12.9898f) * 43758.5453f; return s - std::floor(s); }

  void reset() {
    if (!ready) {
      body = ellip({0.95f, 0.42f, 2.15f}, 0.45f, {0, 0.6f, 0});
      cab = ellip({0.74f, 0.32f, 1.05f}, 0.55f, {0, 1.0f, -0.25f});
      wheel = cyl(0.38f, 0.15f, {0, 0, 0});
      tail = ellip({0.2f, 0.07f, 0.05f}, 0.6f, {0, 0, 0}, 5, 8);
      c1 = cone(1.7f, 3.4f, 1.5f); c2 = cone(1.2f, 2.8f, 3.4f); trunk = cone(0.3f, 2.0f, 0.f, 6);
      ready = true;
    }
    z = 0; px = 0; v = 20; steer = 0; nitro = 1; crashT = 0; dist = 0; shake = 0; t = 0; yawS = 0; crashed = false;
    for (int i = 0; i < 6; ++i) tr[i] = {70.f + i * 48.f, (float(i % 3) - 1.f) * 4.f, 15.f + float((i * 5) % 13), i};
  }
  void update(float dt, float sx, bool brake, bool nit) {
    dt = std::min(dt, 0.05f); dtL = dt; t += dt; braking = brake;
    steer += (sx - steer) * std::min(1.f, dt * 9.f);
    bool boost = nit && nitro > 0.f;
    float vmax = 58.f + (boost ? 22.f : 0.f);
    nitro = boost ? std::max(0.f, nitro - dt * 0.33f) : std::min(1.f, nitro + dt * 0.08f);
    if (brake) v -= 34.f * dt; else if (v < vmax) v += (boost ? 26.f : 13.f) * dt; else v -= 10.f * dt;
    if (std::fabs(px) > 6.6f) v -= std::max(0.f, v - 22.f) * dt * 1.6f;
    v = std::max(5.f, v);
    float dz = v * dt;
    px += steer * (5.5f + v * 0.16f) * dt;
    px -= (rd(z + dz) - rd(z)) * dz * 7.f;
    px = std::min(15.f, std::max(-15.f, px));
    z += dz; dist += dz; best = std::max(best, dist);
    crashT -= dt; shake = std::max(0.f, shake - dt * 1.8f);
    for (int i = 0; i < 6; ++i) {
      T& c = tr[i]; c.z += c.v * dt;
      if (c.z < z - 25.f) { c.z = z + 150.f + hsh(z + i) * 120.f; c.px = float(int(hsh(z * 0.7f + i * 3) * 3) % 3 - 1) * 4.f; c.v = 14.f + hsh(i + z) * 16.f; }
      if (crashT <= 0 && std::fabs(c.z - z) < 4.2f && std::fabs(c.px - px) < 1.95f) {
        v *= 0.35f; crashT = 0.9f; shake = 1.f; crashed = true; px += (px >= c.px ? 1.f : -1.f) * 1.3f; c.z += 14.f;
      }
    }
  }
  void car(V3 pos, float yaw, Col paint, bool lights) {
    Mat mp; mp.base = paint; mp.spec = 0.9f; mp.env = 0.5f;
    Mat mg; mg.base = {14, 18, 26}; mg.spec = 1.3f; mg.env = 0.9f;
    Mat mw; mw.base = {22, 22, 24}; mw.spec = 0.15f;
    Mat ml; ml.base = {110, 8, 8}; float e = lights ? 170.f : 70.f; ml.emis = {e, e * 0.12f, e * 0.08f};
    float cy = std::cos(yaw), sy = std::sin(yaw);
    auto W = [&](float x, float y, float zz) { return V3{x * cy + zz * sy, y, -x * sy + zz * cy} + pos; };
    R.quad(W(-1.2f, 0.03f, -2.5f), W(1.2f, 0.03f, -2.5f), W(1.2f, 0.03f, 2.5f), W(-1.2f, 0.03f, 2.5f), {38, 40, 44});
    R.mesh(body, pos, yaw, 1.f, mp); R.mesh(cab, pos, yaw, 1.f, mg);
    for (int i = 0; i < 4; ++i) R.mesh(wheel, W((i & 1) ? 0.92f : -0.92f, 0.38f, (i & 2) ? -1.35f : 1.35f), yaw, 1.f, mw);
    R.mesh(tail, W(-0.62f, 0.66f, -2.08f), yaw, 1.f, ml); R.mesh(tail, W(0.62f, 0.66f, -2.08f), yaw, 1.f, ml);
  }
  void render(Canvas& cv) {
    yawS += (std::atan2(rc(z + 25.f) + px * 0.6f - (rc(z - 7.f) + px), 32.f) - yawS) * std::min(1.f, dtL * 6.f);
    float shk = shake * std::sin(t * 70.f) * 0.12f;
    R.cam({rc(z - 7.f) + px + shk, 2.7f + std::fabs(shk) * 0.5f, z - 7.f}, yawS, -0.1f, 1.15f + v * 0.0045f);
    R.clear(yawS, -0.1f);
    float z0 = std::floor((z - 12.f) / 6.f) * 6.f;
    for (int i = 0; i < 32; ++i) {
      float za = z0 + 6.f * i, zb = za + 6.f, xa = rc(za), xb = rc(zb);
      int idx = int(std::floor(za / 6.f));
      float j = hsh(float(idx)) * 6.f;
      Col gr = ((idx / 2) & 1) ? Col{56, 110, 46} : Col{50, 100, 42};
      R.quad({xa - 90, 0, za}, {xa - 6.7f, 0, za}, {xb - 6.7f, 0, zb}, {xb - 90, 0, zb}, gr);
      R.quad({xa + 6.7f, 0, za}, {xa + 90, 0, za}, {xb + 90, 0, zb}, {xb + 6.7f, 0, zb}, gr);
      R.quad({xa - 6, 0, za}, {xa + 6, 0, za}, {xb + 6, 0, zb}, {xb - 6, 0, zb}, {64 + j, 66 + j, 70 + j});
      Col cu = (idx & 1) ? Col{200, 40, 36} : Col{225, 225, 225};
      R.quad({xa - 6.7f, 0.05f, za}, {xa - 6.f, 0.05f, za}, {xb - 6.f, 0.05f, zb}, {xb - 6.7f, 0.05f, zb}, cu);
      R.quad({xa + 6.f, 0.05f, za}, {xa + 6.7f, 0.05f, za}, {xb + 6.7f, 0.05f, zb}, {xb + 6.f, 0.05f, zb}, cu);
      Col wl{225, 225, 220};
      for (float o : {-5.6f, 5.6f}) R.quad({xa + o - 0.09f, 0.02f, za}, {xa + o + 0.09f, 0.02f, za}, {xb + o + 0.09f, 0.02f, zb}, {xb + o - 0.09f, 0.02f, zb}, wl);
      if (!(idx & 1)) for (float o : {-2.f, 2.f}) R.quad({xa + o - 0.08f, 0.02f, za}, {xa + o + 0.08f, 0.02f, za}, {xb + o + 0.08f, 0.02f, zb}, {xb + o - 0.08f, 0.02f, zb}, wl);
      for (int sd = 0; sd < 2; ++sd) {
        float h = hsh(float(idx) * 2.f + sd);
        if (h < 0.45f) continue;
        float off = (sd ? 1.f : -1.f) * (9.f + h * 14.f), sc = 0.8f + h * 0.7f;
        V3 tp{xa + off, 0, za + h * 4.f};
        Mat mt; mt.base = {70, 48, 30}; R.mesh(trunk, tp, 0, sc, mt);
        Mat m1; m1.base = {28 + h * 30, 82 + h * 30, 36}; R.mesh(c1, tp, 0, sc, m1);
        Mat m2; m2.base = {34 + h * 30, 96 + h * 30, 40}; R.mesh(c2, tp, 0, sc, m2);
      }
    }
    static const Col pal[6] = {{30, 90, 200}, {235, 235, 235}, {240, 190, 30}, {30, 30, 34}, {40, 160, 90}, {170, 90, 30}};
    for (auto& c : tr) car({rc(c.z) + c.px, 0, c.z}, std::atan(rd(c.z)), pal[c.c % 6], false);
    car({rc(z) + px, 0, z}, std::atan(rd(z)) + steer * 0.18f, {190, 14, 14}, braking);
    int W = cv.w(), H = cv.h();
    for (int y = 0; y < H; ++y) {
      const uint32_t* row = &R.fb[size_t(y * Ren::RH / H) * Ren::RW];
      for (int x = 0; x < W; ++x) cv.put(x, y, row[x * Ren::RW / W]);
    }
  }
  void frame(Pyxora& g, float dt) {
    if (!ready) reset();
    update(dt, g.axisX(), g.axisY() > 0.45f || g.action(1), g.action(0));
    render(*g.canvas());
    char b[48];
    std::snprintf(b, sizeof b, "%d KM/H", int(v * 3.6f));
    g.text(700, 470, b, colors::white, 4);
    std::snprintf(b, sizeof b, "%d M   RECORD %d M", int(dist), int(best));
    g.text(630, 28, b, rgb(235, 240, 255), 2);
    g.rect(700, 512, 220, 10, rgb(20, 24, 40));
    g.rect(700, 512, 220.f * nitro, 10, rgb(90, 200, 255));
    if (crashT > 0.3f) g.text(400, 150, "CHOC !", colors::red, 5);
    if (t < 6.f) g.text(250, 500, "JOYSTICK : DIRIGER   A : NITRO   B : FREIN", rgb(235, 240, 255), 2);
  }
};
}  // namespace r3d
