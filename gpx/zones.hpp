// Copyright (c) 2026 VIRTIX STUDIO. Tous droits reserves.
// Gel et degel progressifs par zones : visuels, animations, objets, audio,
// streaming des zones et exemption du joueur.
#pragma once

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <string>
#include <vector>

namespace gpx3 {

struct Vec3f {
  float x = 0, y = 0, z = 0;
};

inline float zoneDistance(const Vec3f& a, const Vec3f& b) {
  float dx = a.x - b.x, dy = a.y - b.y, dz = a.z - b.z;
  return std::sqrt(dx * dx + dy * dy + dz * dz);
}

inline float smooth01(float t) {
  t = std::clamp(t, 0.f, 1.f);
  return t * t * (3.f - 2.f * t);
}

enum class ZoneContent { Visual, Animation, Object, Audio, Effects };

enum class ZonePhase { Thawed, Freezing, Frozen, Thawing };

enum class ZoneEventType { FreezeStarted, Crack, Frozen, ThawStarted, Crystal, Thawed };

struct ZoneEvent {
  int zone = 0;
  ZoneEventType type = ZoneEventType::FreezeStarted;
  float progress = 0.f;
};

struct Zone {
  int id = 0;
  std::string name;
  Vec3f center;
  float radius = 4.f;
  bool freezeTarget = false;
  float progress = 0.f;       // 0 degelé, 1 gelé
  float freezeDuration = 1.4f;
  float thawDuration = 0.9f;
  bool streamed = false;
  bool streaming = false;
  float streamTimer = 0.f;
  float releaseTimer = 0.f;
  uint32_t generation = 1;    // change quand la zone est rechargee
  uint32_t visits = 0;

  ZonePhase phase() const {
    if (progress >= 1.f) return ZonePhase::Frozen;
    if (progress <= 0.f) return ZonePhase::Thawed;
    return freezeTarget ? ZonePhase::Freezing : ZonePhase::Thawing;
  }
  bool settled() const { return progress <= 0.f || progress >= 1.f; }
};

class ZoneSystem {
 public:
  std::vector<Zone> zones;
  std::vector<ZoneEvent> events;
  float streamRadius = 18.f;
  float streamReleaseRadius = 24.f;
  float streamDelay = 0.18f;
  float playerExclusion = 0.35f;
  int loads = 0, unloads = 0;
  float lastUpdate = 0.f;

  Zone& add(const std::string& name, Vec3f center, float radius, int id = -1) {
    Zone z;
    z.id = id >= 0 ? id : nextId_++;
    z.name = name;
    z.center = center;
    z.radius = std::max(0.1f, radius);
    zones.push_back(z);
    return zones.back();
  }

  Zone* find(int id) {
    for (Zone& z : zones)
      if (z.id == id) return &z;
    return nullptr;
  }
  const Zone* find(int id) const {
    for (const Zone& z : zones)
      if (z.id == id) return &z;
    return nullptr;
  }

  void requestFreeze(int id, bool freeze) {
    if (Zone* z = find(id)) z->freezeTarget = freeze;
  }
  void toggleFreeze(int id) {
    if (Zone* z = find(id)) z->freezeTarget = !z->freezeTarget;
  }

  bool contains(const Zone& z, const Vec3f& p, float margin = 0.f) const {
    return zoneDistance(z.center, p) <= z.radius + margin;
  }

  // Facteurs progressifs : 1 = pleinement actif / degelé, 0 = gelé.
  static float factor(const Zone& z, ZoneContent c) {
    float p = std::clamp(z.progress, 0.f, 1.f);
    switch (c) {
      case ZoneContent::Visual: return 1.f - smooth01(p);
      case ZoneContent::Animation: return 1.f - smooth01((p - 0.05f) / 0.8f);
      case ZoneContent::Object: return 1.f - smooth01((p - 0.2f) / 0.75f);
      case ZoneContent::Audio: return 1.f - 0.75f * smooth01(p);
      case ZoneContent::Effects: return 1.f - smooth01((p - 0.08f) / 0.65f);
    }
    return 1.f - p;
  }

  float visualWeight() const {
    float sum = 0.f;
    for (const Zone& z : zones) if (z.streamed) sum += factor(z, ZoneContent::Visual);
    return sum;
  }
  int activeZones() const {
    int n = 0;
    for (const Zone& z : zones) if (z.streamed) ++n;
    return n;
  }
  int frozenZones() const {
    int n = 0;
    for (const Zone& z : zones) if (z.progress >= 0.999f) ++n;
    return n;
  }

  void update(float dt, const Vec3f& player, float playerRadius = 0.4f) {
    dt = std::clamp(dt, 0.f, 0.1f);
    lastUpdate = dt;
    events.clear();
    const float exclusion = playerRadius + playerExclusion;
    for (Zone& z : zones) {
      const float dist = zoneDistance(z.center, player);
      const bool inside = dist <= z.radius + exclusion;
      // Le joueur reste toujours fluide : sa zone ne peut pas se figer.
      if (inside && z.freezeTarget) z.freezeTarget = false;
      const bool wantStream = dist <= (z.streamed ? streamReleaseRadius : streamRadius);
      if (wantStream) {
        z.releaseTimer = 0.f;
        if (!z.streamed) {
          z.streaming = true;
          z.streamTimer += dt;
          float delay = (dist <= z.radius + exclusion + 1.5f) ? 0.f : streamDelay;
          if (z.streamTimer >= delay) {
            z.streamed = true;
            z.streaming = false;
            z.streamTimer = 0.f;
            ++z.generation;
            ++z.visits;
            ++loads;
          }
        }
      } else if (z.streamed) {
        z.streaming = true;
        z.releaseTimer += dt;
        if (z.releaseTimer >= 0.5f && z.settled()) {
          z.streamed = false;
          z.streaming = false;
          z.releaseTimer = 0.f;
          ++unloads;
        }
      } else {
        z.streaming = false;
        z.streamTimer = 0.f;
      }
      if (!z.streamed) continue;
      const float before = z.progress;
      if (z.freezeTarget && !inside) {
        float rate = 1.f / std::max(0.05f, z.freezeDuration);
        z.progress = std::min(1.f, z.progress + rate * dt);
      } else {
        float rate = 1.f / std::max(0.05f, z.thawDuration);
        z.progress = std::max(0.f, z.progress - rate * dt);
      }
      if (before <= 0.f && z.progress > 0.f)
        events.push_back({z.id, ZoneEventType::FreezeStarted, z.progress});
      if (z.freezeTarget && before < 0.35f && z.progress >= 0.35f)
        events.push_back({z.id, ZoneEventType::Crack, z.progress});
      if (before < 1.f && z.progress >= 1.f)
        events.push_back({z.id, ZoneEventType::Frozen, z.progress});
      if (before >= 1.f && z.progress < 1.f)
        events.push_back({z.id, ZoneEventType::ThawStarted, z.progress});
      if (!z.freezeTarget && before > 0.65f && z.progress <= 0.65f && before < 1.f)
        events.push_back({z.id, ZoneEventType::Crystal, z.progress});
      if (before > 0.f && z.progress <= 0.f)
        events.push_back({z.id, ZoneEventType::Thawed, z.progress});
    }
  }

 private:
  int nextId_ = 1;
};

}  // namespace gpx3
