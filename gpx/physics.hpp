// Copyright (c) 2026 VIRTIX STUDIO. Tous droits reserves.
// Physique GPX : pas fixe, gravite, collisions AABB et cercles, requetes 3D.
#pragma once

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <limits>
#include <vector>

#include "gpx/zones.hpp"

namespace gpx3 {

struct Aabb {
  Vec3f min{-0.5f, -0.5f, -0.5f};
  Vec3f max{0.5f, 0.5f, 0.5f};

  Vec3f center() const { return {(min.x + max.x) * 0.5f, (min.y + max.y) * 0.5f, (min.z + max.z) * 0.5f}; }
  Vec3f half() const { return {(max.x - min.x) * 0.5f, (max.y - min.y) * 0.5f, (max.z - min.z) * 0.5f}; }
};

inline bool aabbOverlap(const Aabb& a, const Aabb& b) {
  return a.min.x <= b.max.x && a.max.x >= b.min.x &&
         a.min.y <= b.max.y && a.max.y >= b.min.y &&
         a.min.z <= b.max.z && a.max.z >= b.min.z;
}

inline Aabb bodyAabb(const Aabb& shape, const Vec3f& pos) {
  Aabb r;
  r.min = {shape.min.x + pos.x, shape.min.y + pos.y, shape.min.z + pos.z};
  r.max = {shape.max.x + pos.x, shape.max.y + pos.y, shape.max.z + pos.z};
  return r;
}

enum class BodyType { Static, Dynamic, Kinematic };

struct Body {
  int id = 0;
  BodyType type = BodyType::Dynamic;
  Vec3f pos, vel;
  Aabb box;
  float radius = 0.f;        // si > 0, collision traitee comme sphere/cercle
  float mass = 1.f;
  float restitution = 0.15f;
  float friction = 0.82f;
  float gravityScale = 1.f;
  bool onGround = false;
  bool enabled = true;
  uint32_t mask = 0xFFFFFFFFu;
  uint32_t layers = 1u;
  int groundContact = 0;      // id du corps sol sous le corps, -1 sinon
};

struct StepSettings {
  Vec3f gravity{0.f, -18.f, 0.f};
  float fixedStep = 1.f / 60.f;
  int maxSubSteps = 4;
  int solverIterations = 3;
  float maxSpeed = 30.f;
  float sleepSpeed = 0.02f;
};

struct RayHit {
  bool hit = false;
  int body = -1;
  float distance = 0.f;
  Vec3f point;
  Vec3f normal;
};

class PhysicsWorld {
 public:
  std::vector<Body> bodies;
  StepSettings settings;
  float accumulator = 0.f;
  uint64_t steps = 0;
  int contactsThisStep = 0;

  Body& addBox(BodyType type, const Vec3f& pos, const Vec3f& half) {
    Body b;
    b.id = nextId_++;
    b.type = type;
    b.pos = pos;
    b.box.min = {-half.x, -half.y, -half.z};
    b.box.max = {half.x, half.y, half.z};
    if (type == BodyType::Static) b.mass = 0.f;
    bodies.push_back(b);
    return bodies.back();
  }

  Body& addSphere(BodyType type, const Vec3f& pos, float radius) {
    Body b;
    b.id = nextId_++;
    b.type = type;
    b.pos = pos;
    b.radius = std::max(0.05f, radius);
    b.box.min = {-b.radius, -b.radius, -b.radius};
    b.box.max = {b.radius, b.radius, b.radius};
    if (type == BodyType::Static) b.mass = 0.f;
    bodies.push_back(b);
    return bodies.back();
  }

  Body* find(int id) {
    for (Body& b : bodies)
      if (b.id == id) return &b;
    return nullptr;
  }
  const Body* find(int id) const {
    for (const Body& b : bodies)
      if (b.id == id) return &b;
    return nullptr;
  }

  Aabb worldBox(const Body& b) const { return bodyAabb(b.box, b.pos); }

  // Avance avec un accumulateur et des pas fixes (pas de spirale de temps).
  int advance(float dt) {
    dt = std::clamp(dt, 0.f, 0.25f);
    accumulator += dt;
    const float step = std::max(0.001f, settings.fixedStep);
    int n = 0;
    while (accumulator >= step && n < settings.maxSubSteps) {
      stepFixed(step);
      accumulator -= step;
      ++n;
    }
    if (accumulator > step * float(settings.maxSubSteps)) accumulator = 0.f;
    return n;
  }

  void stepFixed(float dt) {
    contactsThisStep = 0;
    for (Body& b : bodies) {
      if (!b.enabled || b.type != BodyType::Dynamic) continue;
      b.vel.y += settings.gravity.y * b.gravityScale * dt;
      b.vel.x += settings.gravity.x * b.gravityScale * dt;
      b.vel.z += settings.gravity.z * b.gravityScale * dt;
      float speed = std::sqrt(b.vel.x * b.vel.x + b.vel.y * b.vel.y + b.vel.z * b.vel.z);
      if (speed > settings.maxSpeed) {
        float s = settings.maxSpeed / speed;
        b.vel.x *= s; b.vel.y *= s; b.vel.z *= s;
      }
      b.pos.x += b.vel.x * dt;
      b.pos.y += b.vel.y * dt;
      b.pos.z += b.vel.z * dt;
    }
    for (int it = 0; it < std::max(1, settings.solverIterations); ++it) {
      contactsThisStep = 0;
      resolvePairs();
      resolveStaticGround();
    }
    for (Body& b : bodies) {
      if (b.type != BodyType::Dynamic || !b.enabled) continue;
      if (b.onGround) {
        b.vel.x *= b.friction;
        b.vel.z *= b.friction;
        if (std::fabs(b.vel.x) < settings.sleepSpeed) b.vel.x = 0.f;
        if (std::fabs(b.vel.z) < settings.sleepSpeed) b.vel.z = 0.f;
        if (std::fabs(b.vel.y) < settings.sleepSpeed) b.vel.y = 0.f;
      }
    }
    ++steps;
  }

  bool raycast(const Vec3f& from, const Vec3f& dir, float maxDist, RayHit& out,
               uint32_t layerMask = 0xFFFFFFFFu) const {
    out = RayHit{};
    float dlen = std::sqrt(dir.x * dir.x + dir.y * dir.y + dir.z * dir.z);
    if (dlen < 1e-6f || maxDist <= 0.f) return false;
    Vec3f d{dir.x / dlen, dir.y / dlen, dir.z / dlen};
    float best = maxDist;
    for (const Body& b : bodies) {
      if (!b.enabled || (b.layers & layerMask) == 0) continue;
      Aabb w = worldBox(b);
      float tmin = 0.f, tmax = best;
      int axis = -1;
      float sign = 0.f;
      auto slab = [&](float o, float dd, float lo, float hi, int ax) -> bool {
        if (std::fabs(dd) < 1e-7f) return o >= lo && o <= hi;
        float t1 = (lo - o) / dd, t2 = (hi - o) / dd;
        float s = -1.f;
        if (t1 > t2) { std::swap(t1, t2); s = 1.f; }
        if (t1 > tmin) { tmin = t1; axis = ax; sign = s; }
        if (t2 < tmax) tmax = t2;
        return tmin <= tmax;
      };
      if (!slab(from.x, d.x, w.min.x, w.max.x, 0)) continue;
      if (!slab(from.y, d.y, w.min.y, w.max.y, 1)) continue;
      if (!slab(from.z, d.z, w.min.z, w.max.z, 2)) continue;
      if (tmin < 0.f || tmin > best) continue;
      best = tmin;
      out.hit = true;
      out.body = b.id;
      out.distance = tmin;
      out.point = {from.x + d.x * tmin, from.y + d.y * tmin, from.z + d.z * tmin};
      out.normal = {0.f, 0.f, 0.f};
      if (axis == 0) out.normal.x = sign;
      else if (axis == 1) out.normal.y = sign;
      else if (axis == 2) out.normal.z = sign;
      else out.normal.y = 1.f;
    }
    return out.hit;
  }

  int overlapCount(const Vec3f& p, float radius, uint32_t layerMask = 0xFFFFFFFFu) const {
    int count = 0;
    for (const Body& b : bodies) {
      if (!b.enabled || (b.layers & layerMask) == 0) continue;
      if (bodyDistance(b, p) <= radius) ++count;
    }
    return count;
  }

 private:
  float bodyDistance(const Body& b, const Vec3f& p) const {
    if (b.radius > 0.f) return zoneDistance(b.pos, p) - b.radius;
    Aabb w = worldBox(b);
    float dx = std::max({w.min.x - p.x, 0.f, p.x - w.max.x});
    float dy = std::max({w.min.y - p.y, 0.f, p.y - w.max.y});
    float dz = std::max({w.min.z - p.z, 0.f, p.z - w.max.z});
    return std::sqrt(dx * dx + dy * dy + dz * dz);
  }

  static void splitImpulse(Body& a, Body& b, const Vec3f& n, float pen) {
    float ma = a.type == BodyType::Dynamic ? std::max(0.0001f, a.mass) : 0.f;
    float mb = b.type == BodyType::Dynamic ? std::max(0.0001f, b.mass) : 0.f;
    float invA = ma > 0.f ? 1.f / ma : 0.f;
    float invB = mb > 0.f ? 1.f / mb : 0.f;
    float sum = invA + invB;
    if (sum <= 0.f) return;
    if (invA > 0.f) {
      float k = pen * invA / sum;
      a.pos.x -= n.x * k; a.pos.y -= n.y * k; a.pos.z -= n.z * k;
    }
    if (invB > 0.f) {
      float k = pen * invB / sum;
      b.pos.x += n.x * k; b.pos.y += n.y * k; b.pos.z += n.z * k;
    }
    float rvn = (b.vel.x - a.vel.x) * n.x + (b.vel.y - a.vel.y) * n.y + (b.vel.z - a.vel.z) * n.z;
    if (rvn < 0.f) {
      float e = std::min(a.restitution, b.restitution);
      float j = -(1.f + e) * rvn / sum;
      if (invA > 0.f) {
        a.vel.x -= n.x * j * invA; a.vel.y -= n.y * j * invA; a.vel.z -= n.z * j * invA;
      }
      if (invB > 0.f) {
        b.vel.x += n.x * j * invB; b.vel.y += n.y * j * invB; b.vel.z += n.z * j * invB;
      }
    }
    if (n.y > 0.5f && b.type == BodyType::Dynamic) { b.onGround = true; b.groundContact = a.id; }
    if (n.y < -0.5f && a.type == BodyType::Dynamic) { a.onGround = true; a.groundContact = b.id; }
  }

  void resolvePairs() {
    const size_t n = bodies.size();
    for (size_t i = 0; i < n; ++i) {
      Body& a = bodies[i];
      if (!a.enabled) continue;
      for (size_t j = i + 1; j < n; ++j) {
        Body& b = bodies[j];
        if (!b.enabled) continue;
        if (a.type != BodyType::Dynamic && b.type != BodyType::Dynamic) continue;
        if ((a.layers & b.mask) == 0 || (b.layers & a.mask) == 0) continue;
        Aabb wa = worldBox(a), wb = worldBox(b);
        if (!aabbOverlap(wa, wb)) continue;
        // Cas deux cercles/rayons dans le plan XZ (ou spheres si y importe).
        if (a.radius > 0.f && b.radius > 0.f) {
          Vec3f d{b.pos.x - a.pos.x, b.pos.y - a.pos.y, b.pos.z - a.pos.z};
          float dist = std::sqrt(d.x * d.x + d.y * d.y + d.z * d.z);
          float pen = a.radius + b.radius - dist;
          if (pen <= 0.f) continue;
          Vec3f n{0.f, 1.f, 0.f};
          if (dist > 1e-5f) {
            n = {d.x / dist, d.y / dist, d.z / dist};
          } else if (a.type == BodyType::Static) {
            n = {0.f, 1.f, 0.f};
          } else {
            n = {0.f, -1.f, 0.f};
          }
          splitImpulse(a, b, n, pen);
          ++contactsThisStep;
          continue;
        }
        // Boites : penetration minimale sur les trois axes.
        float px = std::min(wa.max.x, wb.max.x) - std::max(wa.min.x, wb.min.x);
        float py = std::min(wa.max.y, wb.max.y) - std::max(wa.min.y, wb.min.y);
        float pz = std::min(wa.max.z, wb.max.z) - std::max(wa.min.z, wb.min.z);
        if (px <= 0.f || py <= 0.f || pz <= 0.f) continue;
        Vec3f n{0.f, 1.f, 0.f};
        float pen = py;
        Vec3f ca = a.pos, cb = b.pos;
        if (px < py && px < pz) {
          pen = px;
          n = {(cb.x >= ca.x) ? 1.f : -1.f, 0.f, 0.f};
        } else if (pz < py) {
          pen = pz;
          n = {0.f, 0.f, (cb.z >= ca.z) ? 1.f : -1.f};
        } else {
          n = {0.f, (cb.y >= ca.y) ? 1.f : -1.f, 0.f};
        }
        splitImpulse(a, b, n, pen);
        ++contactsThisStep;
      }
    }
  }

  void resolveStaticGround() {
    // Filet de securite : tout corps dynamique sous y = -40 est replace.
    for (Body& b : bodies) {
      if (b.type != BodyType::Dynamic || !b.enabled) continue;
      if (b.pos.y < -40.f) {
        b.pos.y = 0.f;
        b.vel = {0.f, 0.f, 0.f};
      }
    }
  }

  int nextId_ = 1;
};

}  // namespace gpx3
