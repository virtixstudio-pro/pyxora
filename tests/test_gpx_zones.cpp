// Copyright (c) 2026 VIRTIX STUDIO. Tous droits reserves.
// Tests sans fenetre du gel/degel progressif par zones et du streaming.
#include <cmath>
#include <cstdio>

#include "gpx/zones.hpp"

using namespace gpx3;

namespace {
int g_fail = 0;
#define CHECK(c) do { if (!(c)) { std::fprintf(stderr, "ECHEC %s:%d : %s\n", __FILE__, __LINE__, #c); ++g_fail; } } while (0)

bool hasEvent(const ZoneSystem& sys, int zone, ZoneEventType t) {
  for (const ZoneEvent& e : sys.events)
    if (e.zone == zone && e.type == t) return true;
  return false;
}

void testProgressiveFreezeThaw() {
  ZoneSystem sys;
  Zone& z = sys.add("cristal", {10, 0, 0}, 3.f, 7);
  z.freezeDuration = 1.0f;
  z.thawDuration = 0.5f;
  Vec3f player{0, 0, 0};
  sys.update(0.1f, player);
  sys.update(0.1f, player);
  CHECK(z.streamed);
  sys.requestFreeze(7, true);
  sys.update(0.1f, player);
  CHECK(z.phase() == ZonePhase::Freezing);
  CHECK(std::fabs(z.progress - 0.1f) < 0.001f);
  CHECK(hasEvent(sys, 7, ZoneEventType::FreezeStarted));
  CHECK(!hasEvent(sys, 7, ZoneEventType::Crack));
  // Facteurs progressifs decroissants.
  float v0 = ZoneSystem::factor(*sys.find(7), ZoneContent::Visual);
  sys.update(0.1f, player);
  float v1 = ZoneSystem::factor(*sys.find(7), ZoneContent::Visual);
  CHECK(v1 < v0);
  sys.update(0.1f, player);  // 0.3
  CHECK(ZoneSystem::factor(*sys.find(7), ZoneContent::Visual) >
        ZoneSystem::factor(*sys.find(7), ZoneContent::Animation));
  sys.update(0.1f, player);  // 0.4 : crack franchi
  CHECK(hasEvent(sys, 7, ZoneEventType::Crack));
  for (int i = 0; i < 10; ++i) sys.update(0.1f, player);
  CHECK(z.phase() == ZonePhase::Frozen);
  CHECK(std::fabs(z.progress - 1.f) < 1e-5f);
  CHECK(ZoneSystem::factor(z, ZoneContent::Animation) == 0.f);
  CHECK(ZoneSystem::factor(z, ZoneContent::Effects) == 0.f);
  CHECK(ZoneSystem::factor(z, ZoneContent::Audio) > 0.f);  // attenuation, pas coupure
  CHECK(sys.frozenZones() == 1);

  // Degel : evenements thaw/crystal/thawed et progression inverse.
  sys.requestFreeze(7, false);
  sys.update(0.1f, player);
  CHECK(z.phase() == ZonePhase::Thawing);
  bool sawCrystal = false, sawThawed = false;
  for (int i = 0; i < 5; ++i) {
    sys.update(0.1f, player);
    if (hasEvent(sys, 7, ZoneEventType::Crystal)) sawCrystal = true;
    if (hasEvent(sys, 7, ZoneEventType::Thawed)) sawThawed = true;
  }
  CHECK(sawCrystal);
  for (int i = 0; i < 10; ++i) sys.update(0.1f, player);
  CHECK(z.phase() == ZonePhase::Thawed);
  CHECK(std::fabs(z.progress) < 1e-5f);
  CHECK(sawThawed);
  // Un facteur au degel revient a 1.
  CHECK(ZoneSystem::factor(z, ZoneContent::Visual) == 1.f);
}

void testPlayerExemption() {
  ZoneSystem sys;
  Zone& z = sys.add("salle", {0, 0, 0}, 4.f, 3);
  Vec3f player{1, 0, 0};
  sys.update(0.016f, player);
  CHECK(z.streamed);
  sys.requestFreeze(3, true);
  sys.update(0.016f, player);
  // Le joueur est dans la zone : elle ne se fige pas et sa cible est annulee.
  CHECK(z.progress == 0.f);
  CHECK(!z.freezeTarget);
  // Sortie de zone : la zone se decharge, puis se recharge au retour.
  Vec3f away{40, 0, 0};
  for (int i = 0; i < 10; ++i) sys.update(0.1f, away);
  CHECK(!z.streamed);
  sys.requestFreeze(3, true);
  sys.update(0.1f, away);
  CHECK(z.progress == 0.f);  // non streamee car eloignee
  Vec3f near{8, 0, 0};
  sys.streamRadius = 12.f;
  sys.streamReleaseRadius = 20.f;
  for (int i = 0; i < 6; ++i) sys.update(0.1f, near);
  CHECK(z.streamed);
  CHECK(z.progress > 0.1f);
  // Le joueur entre dans la zone en cours de gel : la cible est retiree et
  // le degel commence, le joueur n'est jamais ralenti.
  for (int i = 0; i < 4; ++i) sys.update(0.1f, player);
  CHECK(!z.freezeTarget);
  CHECK(z.progress < 1.f);
}

void testStreamingAndUnload() {
  ZoneSystem sys;
  sys.add("proche", {0, 0, 0}, 2.f, 1);
  sys.add("loin", {100, 0, 0}, 2.f, 2);
  Zone* nearPtr = sys.find(1);
  Zone* farPtr = sys.find(2);
  sys.streamRadius = 18.f;
  sys.streamReleaseRadius = 24.f;
  sys.update(0.05f, {0, 0, 0});
  CHECK(nearPtr->streamed && !farPtr->streamed);
  CHECK(sys.activeZones() == 1);
  uint32_t gen = nearPtr->generation;
  // Eloignement : liberation apres delai et stabilite.
  for (int i = 0; i < 20; ++i) sys.update(0.05f, {100, 0, 0});
  CHECK(!nearPtr->streamed);
  CHECK(farPtr->streamed);
  CHECK(farPtr->visits >= 1);
  CHECK(sys.unloads >= 1);
  // Retour : rechargement avec nouvelle generation.
  for (int i = 0; i < 4; ++i) sys.update(0.05f, {0, 0, 0});
  CHECK(nearPtr->streamed && nearPtr->generation > gen);
  CHECK(nearPtr->visits >= 2);
  CHECK(sys.loads >= 3);
  // Laisser la zone lointaine se decharger avant de demander son gel.
  for (int i = 0; i < 20; ++i) sys.update(0.05f, {0, 0, 0});
  CHECK(!farPtr->streamed);
  sys.requestFreeze(2, true);
  for (int i = 0; i < 10; ++i) sys.update(0.1f, {0, 0, 0});
  CHECK(farPtr->progress == 0.f);
}

void testSettledState() {
  ZoneSystem sys;
  Zone& z = sys.add("a", {0, 0, 0}, 3.f, 1);
  sys.update(0.01f, {0, 0, 0});
  z.freezeDuration = 0.2f;
  sys.requestFreeze(1, true);
  for (int i = 0; i < 10; ++i) sys.update(0.05f, {10, 0, 0});
  CHECK(z.phase() == ZonePhase::Frozen && z.settled());
  bool sawFrozen = false;
  for (int i = 0; i < 8; ++i) sys.update(0.05f, {10, 0, 0});
  for (const ZoneEvent& e : sys.events)
    if (e.type == ZoneEventType::Frozen) sawFrozen = true;
  // L'evenement Frozen n'est emis qu'une fois.
  for (int i = 0; i < 8; ++i) sys.update(0.05f, {10, 0, 0});
  int count = 0;
  for (const ZoneEvent& e : sys.events)
    if (e.type == ZoneEventType::Frozen) ++count;
  CHECK(count == 0);
  (void)sawFrozen;
}

}  // namespace

int main() {
  testProgressiveFreezeThaw();
  testPlayerExemption();
  testStreamingAndUnload();
  testSettledState();
  if (g_fail) {
    std::fprintf(stderr, "%d echec(s)\n", g_fail);
    return 1;
  }
  std::printf("GPX Zones : gel/degel progressif, streaming et joueur fluide OK\n");
  return 0;
}
