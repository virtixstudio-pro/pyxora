// Copyright (c) 2026 VIRTIX STUDIO. Tous droits réservés.
// Tests sans fenêtre de la phase 1 : curseur volume et éléments d'interface.
#include <cmath>
#include <cstdio>
#include <functional>
#include <memory>
#include <vector>

#include "pyxora_ui.hpp"

using namespace pyx;

namespace {

struct Step {
  bool up = false, down = false, click = false;
};

struct Script {
  std::vector<Step> steps;
  size_t i = 0;
  void apply(Input& in) {
    Step s = i < steps.size() ? steps[i] : Step{};
    in.cur[int(Key::VolUp)] = s.up;
    in.cur[int(Key::VolDown)] = s.down;
    in.mouse[0] = s.click;
    ++i;
  }
};

Script* g_script = nullptr;
double g_time = 0;

struct FakePlatform : Platform {
  void poll(Input& in) override {
    g_time += 1.0001 / 60.0;
    if (g_script) g_script->apply(in);
  }
  void present(const Canvas&) override {}
  double time() const override { return g_time; }
};

int g_fail = 0;
#define CHECK(c) do { if (!(c)) { std::fprintf(stderr, "ECHEC %s:%d : %s\n", __FILE__, __LINE__, #c); ++g_fail; } } while (0)

void warm(std::vector<Step>& v, int n = 1) { v.insert(v.end(), n, Step{}); }
void tap(std::vector<Step>& v, bool up) {
  Step s; if (up) s.up = true; else s.down = true;
  v.push_back(s);
  v.push_back(Step{});
}
void hold(std::vector<Step>& v, bool up, int frames = 40) {
  Step s; if (up) s.up = true; else s.down = true;
  for (int i = 0; i < frames; ++i) v.push_back(s);
  v.push_back(Step{});
}

void resetFocus() { focus() = Focus{}; }

void testVisibleAtLaunch() {
  resetFocus();
  Script script;
  warm(script.steps, 3);
  g_script = &script; g_time = 0;
  Pyxora g("test", 320, 240);
  bool shown = false, first = false, second = true;
  int frames = 0;
  g.run([&](Pyxora& g) {
    bool a = enFocus(g), b = enFocus(g);
    if (frames == 0) { shown = focus().shown; first = a; second = b; }
    if (++frames >= int(script.steps.size())) g.quit();
  });
  CHECK(shown);
  CHECK(first);
  CHECK(!second);
}

void testNavigationLoop() {
  resetFocus();
  Script script;
  warm(script.steps, 2);
  tap(script.steps, true);
  tap(script.steps, true);
  tap(script.steps, true);
  tap(script.steps, false);
  warm(script.steps);
  g_script = &script; g_time = 0;
  Pyxora g("test", 320, 240);
  std::vector<int> seen;
  int frames = 0;
  g.run([&](Pyxora& g) {
    for (int i = 0; i < 3; ++i) enFocus(g);
    seen.push_back(focus().index);
    if (++frames >= int(script.steps.size())) g.quit();
  });
  std::vector<int> expected = {0, 0, 0, 1, 1, 2, 2, 0, 0, 2, 2};
  CHECK(seen == expected);
}

void testLongPressValidate() {
  resetFocus();
  Script script;
  warm(script.steps, 2);
  hold(script.steps, true);
  warm(script.steps, 2);
  g_script = &script; g_time = 0;
  Pyxora g("test", 320, 240);
  int clicks = 0, frames = 0;
  g.run([&](Pyxora& g) {
    if (button(g, "OK", 100, 100, 100, 40)) ++clicks;
    if (++frames >= int(script.steps.size())) g.quit();
  });
  CHECK(clicks == 1);
}

void testTouchHidesAndVolumeReveals() {
  resetFocus();
  Script script;
  warm(script.steps, 2);
  { Step s; s.click = true; script.steps.push_back(s); }
  warm(script.steps);
  warm(script.steps);
  tap(script.steps, true);
  warm(script.steps);
  tap(script.steps, true);
  warm(script.steps);
  g_script = &script; g_time = 0;
  Pyxora g("test", 320, 240);
  std::vector<bool> shown;
  std::vector<int> idx;
  int frames = 0;
  g.run([&](Pyxora& g) {
    for (int i = 0; i < 3; ++i) enFocus(g);
    shown.push_back(focus().shown);
    idx.push_back(focus().index);
    if (++frames >= int(script.steps.size())) g.quit();
  });
  // frames : 0-1 chaud, 2 clic, 3-4 caché, 5 appui Volume, 6 relâche,
  // 7 pause, 8-9 nouvel appui court, 10 pause.
  CHECK(!shown[2]);
  CHECK(!shown[3]);
  CHECK(!shown[4]);
  CHECK(shown[5]);
  CHECK(idx[5] == 0);
  CHECK(idx[6] == 0);
  CHECK(idx[7] == 0);
  CHECK(idx[9] == 1);
  CHECK(idx[10] == 1);
}

void testDisabledCursor() {
  resetFocus();
  Script script;
  warm(script.steps, 2);
  tap(script.steps, true);
  warm(script.steps, 2);
  tap(script.steps, true);
  warm(script.steps);
  g_script = &script; g_time = 0;
  Pyxora g("test", 320, 240);
  int frames = 0, idxAfterEnable = -1, idxAfterTap = -1;
  bool shownWhileDisabled = false, shownAfterEnable = false;
  g.run([&](Pyxora& g) {
    g.volumeCursor() = frames >= 5;
    for (int i = 0; i < 2; ++i) enFocus(g);
    if (frames < 5 && focus().shown) shownWhileDisabled = true;
    if (frames == 5) { shownAfterEnable = focus().shown; idxAfterEnable = focus().index; }
    if (frames == 7) idxAfterTap = focus().index;
    if (++frames >= int(script.steps.size())) g.quit();
  });
  CHECK(!shownWhileDisabled);
  CHECK(shownAfterEnable);
  CHECK(idxAfterEnable == 0);
  CHECK(idxAfterTap == 1);
}

void testSliderAdjust() {
  resetFocus();
  Script script;
  warm(script.steps, 2);
  hold(script.steps, true);
  warm(script.steps);
  tap(script.steps, true);
  tap(script.steps, true);
  tap(script.steps, false);
  warm(script.steps);
  hold(script.steps, true);
  warm(script.steps);
  tap(script.steps, true);
  warm(script.steps);
  g_script = &script; g_time = 0;
  Pyxora g("test", 320, 240);
  float vie = 50;
  int frames = 0;
  g.run([&](Pyxora& g) {
    slider(g, "Vie", vie, 0, 100, 40, 40, 240);
    if (++frames >= int(script.steps.size())) g.quit();
  });
  CHECK(std::fabs(vie - 55.f) < 0.01f);
  CHECK(!focus().reglage);
}

}  // namespace

namespace pyx {
std::unique_ptr<Platform> Platform::create(const char*, int, int) {
  return std::make_unique<FakePlatform>();
}
}  // namespace pyx

int main() {
  testVisibleAtLaunch();
  testNavigationLoop();
  testLongPressValidate();
  testTouchHidesAndVolumeReveals();
  testDisabledCursor();
  testSliderAdjust();
  if (g_fail) {
    std::fprintf(stderr, "%d echec(s)\n", g_fail);
    return 1;
  }
  std::printf("Phase 1 : tests sans fenetre OK\n");
  return 0;
}
