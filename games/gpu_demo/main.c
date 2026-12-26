// Copyright (c) 2026 VIRTIX STUDIO. Tous droits reserves.
// GPU DEMO : teste le GPU virtuel (ligne, triangle, sprite, cercle) et les
// sauvegardes. Compile avec tools/gpxcc.
#include "gpxlib.h"

struct Save {
  int magic, launches, best;
};

static const unsigned char SPR[] = {
  8, 0, 8, 0,
  0, 0, 0, 0xFC, 0xFC, 0, 0, 0,
  0, 0, 0xFF, 0xFF, 0xFF, 0xFF, 0, 0,
  0, 0xFF, 0xFF, 0x1F, 0x1F, 0xFF, 0xFF, 0,
  0xFF, 0xFF, 0xFF, 0x1F, 0x1F, 0xFF, 0xFF, 0xFF,
  0xFF, 0xE0, 0xFF, 0xFF, 0xFF, 0xFF, 0xE0, 0xFF,
  0xE0, 0xE0, 0, 0xFF, 0xFF, 0, 0xE0, 0xE0,
  0xE0, 0, 0, 0xFC, 0xFC, 0, 0, 0xE0,
  0, 0, 0, 0xE0, 0xE0, 0, 0, 0,
};

void _start(void) {
  struct Save sv;
  struct GpxPad p;
  int x = 152, y = 120, flip = 0, t = 0, tick = 0, secs = 0, i;
  int got = gpx_save_load(&sv, (int)sizeof sv);
  if (got != (int)sizeof sv || sv.magic != 0x47505831) {
    sv.magic = 0x47505831;
    sv.launches = 0;
    sv.best = 0;
  }
  sv.launches++;
  gpx_save_write(&sv, (int)sizeof sv);

  for (;;) {
    gpx_read_pad(&p);
    if (p.left) { x -= 3; flip = 1; }
    if (p.right) { x += 3; flip = 0; }
    if (p.up) y -= 3;
    if (p.down) y += 3;
    if (x < 0) x = 0;
    if (x > 304) x = 304;
    if (y < 30) y = 30;
    if (y > 160) y = 160;

    t++;
    if (++tick == 60) {
      tick = 0;
      secs++;
      if (secs > sv.best) {
        sv.best = secs;
        gpx_save_write(&sv, (int)sizeof sv);
      }
    }
    int w = t & 63;
    if (w > 32) w = 64 - w;

    gpx_color(12, 16, 40);
    gpx_cls();
    for (i = 0; i < 6; i++) gpx_box(0, 30 + i * 25, 320, 12, 18 + i * 3, 24 + i * 3, 56 + i * 5);

    gpx_color(80, 200, 255);
    gpx_line(0, 30, x + 16, y + 16);
    gpx_line(319, 30, x + 16, y + 16);
    gpx_color(255, 170, 40);
    gpx_tri(240, 70 + w, 205, 130, 275, 130);
    gpx_color(120, 255, 140);
    gpx_circle(60, 110, 14 + (w >> 2));
    gpx_sprite(SPR, x, y, 0x200 | flip);

    gpx_text(4, 4, "GPU DEMO", 255, 255, 255, 1);
    gpx_text(4, 14, "LANCEMENTS", 150, 170, 210, 1);
    gpx_num(66, 14, (u32)sv.launches, 255, 222, 110, 1);
    gpx_text(100, 14, "RECORD", 150, 170, 210, 1);
    gpx_num(140, 14, (u32)sv.best, 255, 222, 110, 1);
    gpx_text(160, 14, "S", 150, 170, 210, 1);
    gpx_frame();
  }
}
