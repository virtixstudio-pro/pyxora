// Copyright (c) 2026 VIRTIX STUDIO. Tous droits reserves.
// Tests sans fenetre : pas fixe, limitation de cadence et mesures reelles de frame.
#include <chrono>
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <thread>

#include "pyxora.hpp"

namespace {
int g_fail = 0;
#define CHECK(c) do { if (!(c)) { std::fprintf(stderr, "ECHEC %s:%d : %s\n", __FILE__, __LINE__, #c); ++g_fail; } } while (0)

class FakePlatform : public pyx::Platform {
 public:
  double time() const override {
    using namespace std::chrono;
    return duration<double>(steady_clock::now().time_since_epoch()).count();
  }
  void poll(pyx::Input&) override {}
  void present(const pyx::Canvas&) override { ++presented; }
  int presented = 0;
};

struct TimedGame : pyx::Game {
  int frames = 0, stats = 0;
  double lastFps = 0, lastBusy = 0;
  float lastDt = 0;
  void update(float dt, pyx::Input& in) override {
    ++frames;
    lastDt = dt;
    if (frames >= 16) in.quit = true;
  }
  void onFrameStats(double fps, double busyMs) override {
    ++stats;
    lastFps = fps;
    lastBusy = busyMs;
  }
};

void testFixedStepAndCap() {
  FakePlatform plat;
  CHECK(plat.maxFps() == 60);
  CHECK(plat.vsync());
  plat.configureDisplay(30, false);
  CHECK(plat.maxFps() == 30 && !plat.vsync());
  TimedGame game;
  const double t0 = plat.time();
  int rc = pyx::runOn(plat, game, 320, 180);
  const double elapsed = plat.time() - t0;
  CHECK(rc == 0);
  CHECK(game.frames == 16);
  CHECK(std::fabs(game.lastDt - 1.f / 60.f) < 1e-6f);
  CHECK(plat.presented >= 7);
  CHECK(game.stats >= 6);
  // 16 pas de 1/60 s a 30 FPS : environ 0,27 s, jamais une rafale non limitee.
  CHECK(elapsed >= 0.22);
  CHECK(elapsed <= 1.8);
  // Les statistiques sont issues de l'horloge reelle, pas du pas fixe.
  CHECK(game.lastFps > 10.0 && game.lastFps < 90.0);
  CHECK(game.lastBusy >= 0.0);
  CHECK(game.lastBusy < 50.0);
}

struct SplitGame : pyx::Game {
  int updates = 0, renders = 0, rendersWithoutUpdate = 0;
  bool wantRender = true;
  float minAlpha = 2.f, maxAlpha = -1.f;
  bool updateHappened = false;
  void update(float, pyx::Input& in) override {
    ++updates;
    updateHappened = true;
    if (updates >= 12) in.quit = true;
  }
  bool wantsRenderFrame() const override { return wantRender; }
  void renderFrame(pyx::Canvas&, double alpha) override {
    ++renders;
    if (!updateHappened) ++rendersWithoutUpdate;
    minAlpha = std::min(minAlpha, float(alpha));
    maxAlpha = std::max(maxAlpha, float(alpha));
  }
};

void testRenderDecoupledFromFixedStep() {
  FakePlatform plat;
  plat.configureDisplay(144, false);
  SplitGame game;
  int rc = pyx::runOn(plat, game, 320, 180);
  CHECK(rc == 0);
  CHECK(game.updates == 12);
  // Le rendu continu peut depasser le nombre de pas de simulation 60 Hz.
  CHECK(game.renders >= game.updates);
  CHECK(game.rendersWithoutUpdate > 0);
  CHECK(game.minAlpha >= 0.f && game.maxAlpha <= 1.f);
  CHECK(game.maxAlpha > 0.5f);
}

void testUncappedAndDisplayState() {
  FakePlatform plat;
  plat.configureDisplay(0, true);
  // Cap a 0 : pas d'attente, la boucle avance aussi vite que possible.
  TimedGame game;
  const double t0 = plat.time();
  pyx::runOn(plat, game, 320, 180);
  const double elapsed = plat.time() - t0;
  CHECK(game.frames == 16);
  CHECK(elapsed < 0.5);
  CHECK(plat.presented >= 1);
  // Setter de politique borne les valeurs via Pyxora non instancie ici.
  plat.configureDisplay(240, true);
  CHECK(plat.maxFps() == 240);
}

}  // namespace

int main() {
  testFixedStepAndCap();
  testRenderDecoupledFromFixedStep();
  testUncappedAndDisplayState();
  if (g_fail) {
    std::fprintf(stderr, "%d echec(s)\n", g_fail);
    return 1;
  }
  std::printf("GPX Cadence : pas fixe, limite FPS et mesures reelles OK\n");
  return 0;
}
