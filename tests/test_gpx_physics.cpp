// Copyright (c) 2026 VIRTIX STUDIO. Tous droits reserves.
// Tests sans fenetre de la physique GPX : gravite, collisions, requetes, pas fixe.
#include <cmath>
#include <cstdio>

#include "gpx/physics.hpp"

using namespace gpx3;
namespace {
int g_fail = 0;
#define CHECK(c) do { if (!(c)) { std::fprintf(stderr, "ECHEC %s:%d : %s\n", __FILE__, __LINE__, #c); ++g_fail; } } while (0)

void testGravityAndGround() {
  PhysicsWorld w;
  int groundId = w.addBox(BodyType::Static, {0, -0.5f, 0}, {10, 0.5f, 10}).id;
  int sphereId = w.addSphere(BodyType::Dynamic, {0, 2.f, 0}, 0.5f).id;
  Body* sphere = w.find(sphereId);
  CHECK(sphere != nullptr && w.find(groundId) != nullptr);
  if (!sphere) return;
  sphere->restitution = 0.f;
  sphere->friction = 0.5f;
  CHECK(!aabbOverlap(w.worldBox(*sphere), w.worldBox(*w.find(groundId))));
  int frames = 0;
  while (!sphere->onGround && frames < 240) {
    w.advance(1.f / 60.f);
    ++frames;
  }
  CHECK(sphere->onGround);
  CHECK(frames < 90);
  CHECK(std::fabs(sphere->pos.y - 0.5f) < 0.08f);
  CHECK(std::fabs(sphere->vel.y) < 0.05f);
  CHECK(sphere->groundContact == groundId);
  CHECK(w.steps > 10);
  // Une impulsion horizontale est amortie par le sol.
  sphere->vel.x = 1.5f;
  for (int i = 0; i < 20; ++i) w.advance(1.f / 60.f);
  CHECK(std::fabs(sphere->vel.x) < 1.5f);
}

void testBoxLanding() {
  PhysicsWorld w;
  int groundId = w.addBox(BodyType::Static, {0, -0.5f, 0}, {8, 0.5f, 8}).id;
  int crateId = w.addBox(BodyType::Dynamic, {0, 3.f, 0}, {0.5f, 0.5f, 0.5f}).id;
  w.find(crateId)->restitution = 0.f;
  for (int i = 0; i < 180; ++i) w.advance(1.f / 60.f);
  Body* crate = w.find(crateId);
  CHECK(crate->onGround);
  CHECK(std::fabs(crate->pos.y - 0.5f) < 0.02f);
  CHECK(std::fabs(crate->vel.y) < 0.02f);
  CHECK(w.find(groundId) != nullptr);
  // Empeche de traverser un mur statique.
  int wallId = w.addBox(BodyType::Static, {2.f, 1.f, 0}, {0.25f, 1.f, 4.f}).id;
  crate = w.find(crateId);
  crate->pos = {1.2f, 0.5f, 0};
  crate->vel = {6.f, 0.f, 0.f};
  for (int i = 0; i < 60; ++i) w.advance(1.f / 60.f);
  const Body* wall = w.find(wallId);
  CHECK(crate->pos.x < wall->pos.x - 0.25f - 0.5f + 0.05f);
}

void testSphereSphere() {
  PhysicsWorld w;
  w.settings.gravity = {0, 0, 0};
  int aId = w.addSphere(BodyType::Dynamic, {-0.2f, 0, 0}, 1.f).id;
  int bId = w.addSphere(BodyType::Dynamic, {0.2f, 0, 0}, 1.f).id;
  Body* a = w.find(aId);
  Body* b = w.find(bId);
  a->mass = b->mass = 1.f;
  a->restitution = b->restitution = 0.5f;
  a->vel = {1.f, 0, 0};
  b->vel = {-1.f, 0, 0};
  w.stepFixed(1.f / 60.f);
  // Separation : les deux corps s'eloignent et rebondissent.
  float sep = b->pos.x - a->pos.x;
  CHECK(sep >= 1.98f);
  CHECK(a->vel.x < 0.f && b->vel.x > 0.f);
  // Une sphere statique ne doit pas etre deplacee.
  PhysicsWorld s;
  s.settings.gravity = {0, 0, 0};
  int fixedId = s.addSphere(BodyType::Static, {0, 0, 0}, 1.f).id;
  int mobId = s.addSphere(BodyType::Dynamic, {1.5f, 0, 0}, 1.f).id;
  s.find(mobId)->vel = {-2.f, 0, 0};
  s.stepFixed(1.f / 60.f);
  Body* fixed = s.find(fixedId);
  Body* mob = s.find(mobId);
  CHECK(fixed->pos.x == 0.f && fixed->pos.y == 0.f);
  CHECK(mob->pos.x >= 1.99f);
  CHECK(mob->vel.x >= 0.f);
}

void testBoxPush() {
  PhysicsWorld w;
  w.settings.gravity = {0, 0, 0};
  int aId = w.addBox(BodyType::Dynamic, {0, 0, 0}, {0.5f, 0.5f, 0.5f}).id;
  int bId = w.addBox(BodyType::Dynamic, {0.6f, 0, 0}, {0.5f, 0.5f, 0.5f}).id;
  w.stepFixed(1.f / 60.f);
  float gap = w.find(bId)->pos.x - w.find(aId)->pos.x;
  CHECK(std::fabs(gap - 1.f) < 0.02f);
  // Empilement : contact vertical reconnu.
  PhysicsWorld st;
  st.addBox(BodyType::Static, {0, -0.5f, 0}, {4, 0.5f, 4});
  int highId = st.addBox(BodyType::Dynamic, {0, 1.f, 0}, {0.5f, 0.5f, 0.5f}).id;
  st.find(highId)->restitution = 0.f;
  for (int i = 0; i < 120; ++i) st.advance(1.f / 60.f);
  Body* high = st.find(highId);
  CHECK(high->onGround && std::fabs(high->pos.y - 0.5f) < 0.02f);
}

void testQueries() {
  PhysicsWorld w;
  int floorId = w.addBox(BodyType::Static, {0, -0.5f, 0}, {5, 0.5f, 5}).id;
  int blockId = w.addBox(BodyType::Static, {3, 1.f, 0}, {1.f, 1.f, 1.f}).id;
  w.find(floorId)->layers = 1u;
  w.find(blockId)->layers = 2u;
  RayHit hit;
  CHECK(w.raycast({0, 4, 0}, {0, -1, 0}, 10.f, hit));
  CHECK(hit.body == floorId);
  CHECK(std::fabs(hit.distance - 4.f) < 1e-4f);
  CHECK(hit.normal.y > 0.99f);
  CHECK(std::fabs(hit.point.y) < 1e-4f);
  // Masque de couche : rayon au-dessus du bloc, couche 2 uniquement.
  RayHit hit2;
  CHECK(w.raycast({3, 4, 0}, {0, -1, 0}, 10.f, hit2, 2u));
  CHECK(hit2.body == blockId);
  CHECK(std::fabs(hit2.distance - 2.f) < 1e-4f);
  CHECK(w.raycast({3, 4, 0}, {0, -1, 0}, 10.f, hit2, 1u));
  CHECK(hit2.body == floorId);
  CHECK(std::fabs(hit2.distance - 4.f) < 1e-4f);
  CHECK(!w.raycast({0, 4, 0}, {0, 1, 0}, 5.f, hit2));
  CHECK(!w.raycast({8, 4, 8}, {0, -1, 0}, 10.f, hit2, 1u));
  // Direction non normalisee et portee limitee.
  CHECK(!w.raycast({0, 4, 0}, {0, -5, 0}, 3.f, hit2));
  CHECK(w.overlapCount({0, 0.5f, 0}, 0.6f, 1u) == 1);
  CHECK(w.overlapCount({0, 5, 0}, 0.6f, 1u) == 0);
  // Desactive : ignore par les requetes.
  w.find(floorId)->enabled = false;
  CHECK(!w.raycast({0, 4, 0}, {0, -1, 0}, 10.f, hit2, 1u));
}

void testFixedStepAccumulator() {
  PhysicsWorld w;
  w.addBox(BodyType::Static, {0, -0.5f, 0}, {10, 0.5f, 10});
  int sphereId = w.addSphere(BodyType::Dynamic, {0, 1.f, 0}, 0.5f).id;
  CHECK(w.advance(1.f / 120.f) == 0);
  CHECK(w.advance(1.f / 120.f) == 1);
  // Une frame longue est bornee en sous-pas et ne s'emballe pas.
  int n = w.advance(0.2f);
  CHECK(n <= w.settings.maxSubSteps);
  for (int i = 0; i < 300; ++i) w.advance(1.f / 60.f);
  const Body* sp = w.find(sphereId);
  CHECK(sp != nullptr);
  if (sp) CHECK(sp->pos.y > -1.f);
}

}  // namespace

int main() {
  testGravityAndGround();
  testBoxLanding();
  testSphereSphere();
  testBoxPush();
  testQueries();
  testFixedStepAccumulator();
  if (g_fail) {
    std::fprintf(stderr, "%d echec(s)\n", g_fail);
    return 1;
  }
  std::printf("GPX Physique : pas fixe, collisions, requetes et stabilite OK\n");
  return 0;
}
