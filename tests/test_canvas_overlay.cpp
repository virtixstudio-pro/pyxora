// Copyright (c) 2026 VIRTIX STUDIO. Tous droits reserves.
// Tests sans fenetre de la surcouche HUD transparente du Canvas.
#include <cstdint>
#include <cstdio>

#include "pyxora.hpp"

namespace {
int g_fail = 0;
#define CHECK(c) do { if (!(c)) { std::fprintf(stderr, "ECHEC %s:%d : %s\n", __FILE__, __LINE__, #c); ++g_fail; } } while (0)

void testOverlayComposition() {
  pyx::Canvas c(8, 8, 0xFF102030u);
  CHECK(!c.alphaOverlay());
  c.beginOverlay();
  CHECK(c.alphaOverlay());
  CHECK(c.get(0, 0) == 0u);

  // Sur fond transparent : les octets source sont conserves tels quels.
  c.pixel(0, 0, pyx::rgb(200, 100, 50, 128));
  uint32_t d = c.get(0, 0);
  CHECK((d >> 24) == 128u);
  CHECK(((d >> 16) & 255u) == 200u);
  CHECK(((d >> 8) & 255u) == 100u);
  CHECK((d & 255u) == 50u);

  // Composition source-sur sur un pixel deja present.
  c.pixel(0, 0, pyx::rgb(0, 0, 0, 128));
  d = c.get(0, 0);
  CHECK((d >> 24) >= 190u && (d >> 24) <= 194u);
  CHECK(((d >> 16) & 255u) >= 64u && ((d >> 16) & 255u) <= 68u);
  CHECK(((d >> 8) & 255u) >= 31u && ((d >> 8) & 255u) <= 35u);
  CHECK((d & 255u) >= 15u && (d & 255u) <= 19u);

  // Un pixel opaque remplace integralement.
  c.pixel(1, 0, pyx::rgb(255, 249, 231, 255));
  CHECK(c.get(1, 0) == 0xFFFFF9E7u);

  // Retour au mode normal : composition opaque sur fond existant.
  c.endOverlay();
  CHECK(!c.alphaOverlay());
  c.pixel(0, 0, pyx::rgb(255, 255, 255, 128));
  d = c.get(0, 0);
  CHECK((d >> 24) == 255u);
  CHECK(((d >> 16) & 255u) >= 158u && ((d >> 16) & 255u) <= 162u);
  CHECK(((d >> 8) & 255u) >= 142u && ((d >> 8) & 255u) <= 146u);
  CHECK((d & 255u) >= 134u && (d & 255u) <= 138u);

  // clear remet aussi le mode surcouche a zero.
  c.beginOverlay();
  c.clear(pyx::rgb(10, 12, 15));
  CHECK(!c.alphaOverlay());
  CHECK(c.get(0, 0) == 0xFF0A0C0Fu);
}

}  // namespace

int main() {
  testOverlayComposition();
  if (g_fail) {
    std::fprintf(stderr, "%d echec(s)\n", g_fail);
    return 1;
  }
  std::printf("GPX Canvas : surcouche HUD alpha source-sur OK\n");
  return 0;
}
