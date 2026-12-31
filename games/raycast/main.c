// RAYCAST : raycaster 3D pour GPX Game (virgule fixe 12 bits, sans libc)
#include "gpxlib.h"
#include "sintab.h"
#define MW 16
#define MH 16
#define NC 160
#define CW (320 / NC)
static const char* M[MH] = {
"2222222222222222","2000000000000002","2011100000033302","2010000000000302",
"2010004400000002","2000004400000002","2000000000011102","2220000000010002",
"2000000000010002","2000333000000002","2000300000004402","2000300000004002",
"2000000110000002","2011000010000002","2000000000000002","2222222222222222"};
static const unsigned char C[5][3] = {{0,0,0},{190,80,55},{150,150,165},{60,140,75},{70,100,185}};
static int px = 6144, py = 6144, ang = 0;
static int sn(int a) { return SIN[a & 1023]; }
static int cs(int a) { return SIN[(a + 256) & 1023]; }
static int cell(int x, int y) {
  if (x < 0 || y < 0 || x >= MW || y >= MH) return 2;
  return M[y][x] - '0';
}
static int iabs(int v) { return v < 0 ? -v : v; }
void _start(void) {
  struct GpxPad p;
  int i;
  for (;;) {
    gpx_read_pad(&p);
    if (p.left) ang = (ang - 10) & 1023;
    if (p.right) ang = (ang + 10) & 1023;
    if (p.up || p.down) {
      int s = p.up ? 260 : -260;
      int nx = px + ((cs(ang) * s) >> 12), ny = py + ((sn(ang) * s) >> 12);
      int ax = nx + (nx > px ? 600 : (nx < px ? -600 : 0));
      int ay = ny + (ny > py ? 600 : (ny < py ? -600 : 0));
      if (!cell(ax >> 12, py >> 12)) px = nx;
      if (!cell(px >> 12, ay >> 12)) py = ny;
    }
    for (i = 0; i < 6; i++) {
      gpx_box(0, i * 15, 320, 15, 10 + i * 6, 14 + i * 7, 40 + i * 9);
      gpx_box(0, 90 + i * 15, 320, 15, 30 + i * 9, 26 + i * 8, 22 + i * 6);
    }
    {
      int dirx = cs(ang), diry = sn(ang);
      int plx = (-diry * 2703) >> 12, ply = (dirx * 2703) >> 12;
      for (i = 0; i < NC; i++) {
        int cam = (i * 8192) / NC - 4096;
        int rdx = dirx + ((plx * cam) >> 12), rdy = diry + ((ply * cam) >> 12);
        int mx = px >> 12, my = py >> 12;
        int ddx = rdx ? ((1 << 24) / iabs(rdx)) : (1 << 18);
        int ddy = rdy ? ((1 << 24) / iabs(rdy)) : (1 << 18);
        int sx, sy, sdx, sdy, side = 0, hit = 0, n, d, lh, top, h, wx, s, t;
        if (ddx > (1 << 18)) ddx = 1 << 18;
        if (ddy > (1 << 18)) ddy = 1 << 18;
        if (rdx < 0) { sx = -1; sdx = ((px & 4095) * ddx) >> 12; }
        else { sx = 1; sdx = ((4096 - (px & 4095)) * ddx) >> 12; }
        if (rdy < 0) { sy = -1; sdy = ((py & 4095) * ddy) >> 12; }
        else { sy = 1; sdy = ((4096 - (py & 4095)) * ddy) >> 12; }
        for (n = 0; n < 24 && !hit; n++) {
          if (sdx < sdy) { sdx += ddx; mx += sx; side = 0; }
          else { sdy += ddy; my += sy; side = 1; }
          hit = cell(mx, my);
        }
        if (!hit) continue;
        d = side ? sdy - ddy : sdx - ddx;
        if (d < 256) d = 256;
        lh = (230 * 4096) / d;
        top = 90 - lh / 2; h = lh;
        if (top < 0) { h += top; top = 0; }
        if (top + h > 180) h = 180 - top;
        wx = (side ? px + ((d * rdx) >> 12) : py + ((d * rdy) >> 12)) & 4095;
        s = 255 - (d >> 7);
        if (s < 30) s = 30;
        if (side) s = (s * 3) >> 2;
        if ((wx >> 10) & 1) s = (s * 230) >> 8;
        if ((wx & 1023) < 70) s = (s * 6) / 10;
        t = hit > 4 ? 4 : hit;
        gpx_box(i * CW, top, CW, h, (C[t][0] * s) >> 8, (C[t][1] * s) >> 8, (C[t][2] * s) >> 8);
      }
    }
    gpx_text(4, 4, "RAYCAST", 255, 255, 255, 1);
    gpx_frame();
  }
}
