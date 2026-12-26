// Copyright (c) 2026 VIRTIX STUDIO. Tous droits reserves.
// ZONE ROUGE : top-down shooter GPX (GPU virtuel + sauvegarde du record).
#include "gpxlib.h"

#define W 320
#define H 180
#define MAXB 20
#define MAXE 14
#define MAXF 12
#define MAGIC 0x5A524F55

struct Save { int magic, best; };
struct Bul { int x, y, dx, dy, on; };
struct Ene { int x, y, hp, kind, on; };
struct Fx { int x, y, t; };

static const unsigned char SPR_P[] = {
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
static const unsigned char SPR_E[] = {
  8, 0, 8, 0,
  0, 0xE0, 0, 0, 0, 0, 0xE0, 0,
  0, 0, 0xE0, 0xE0, 0xE0, 0xE0, 0, 0,
  0, 0xE0, 0xE0, 0xE0, 0xE0, 0xE0, 0xE0, 0,
  0xE0, 0xE0, 0xFC, 0xE0, 0xE0, 0xFC, 0xE0, 0xE0,
  0xE0, 0xE0, 0xE0, 0xE0, 0xE0, 0xE0, 0xE0, 0xE0,
  0, 0xE0, 0, 0xE0, 0xE0, 0, 0xE0, 0,
  0, 0xA0, 0, 0, 0, 0, 0xA0, 0,
  0xA0, 0, 0, 0, 0, 0, 0, 0xA0,
};

static struct Bul bul[MAXB];
static struct Ene ene[MAXE];
static struct Fx fx[MAXF];
static int px, py, fxd, fyd, cd, lives, inv, score, kills, wave, spawnT, tick, best, mt;
static u32 seed = 2463534242u;

static int rnd(int n) { return (int)((gpx_rand(&seed) >> 8) % (u32)n); }
static int esize(int k) { return k ? 24 : 16; }
static int hit(int ax, int ay, int as, int bx, int by, int bs) {
  return ax < bx + bs && bx < ax + as && ay < by + bs && by < ay + as;
}

static void newgame(void) {
  int i;
  px = 152; py = 100; fxd = 0; fyd = -1; cd = 0; lives = 3; inv = 0;
  score = 0; kills = 0; wave = 1; spawnT = 30; tick = 0;
  for (i = 0; i < MAXB; i++) bul[i].on = 0;
  for (i = 0; i < MAXE; i++) ene[i].on = 0;
  for (i = 0; i < MAXF; i++) fx[i].t = 0;
}

static void spawn(void) {
  int i, s;
  for (i = 0; i < MAXE; i++) {
    if (ene[i].on) continue;
    ene[i].on = 1;
    ene[i].kind = (wave >= 2 && rnd(4) == 0) ? 1 : 0;
    ene[i].hp = ene[i].kind ? 3 : 1;
    s = rnd(4);
    if (s == 0) { ene[i].x = rnd(W); ene[i].y = -24; }
    else if (s == 1) { ene[i].x = rnd(W); ene[i].y = H; }
    else if (s == 2) { ene[i].x = -24; ene[i].y = 20 + rnd(H - 20); }
    else { ene[i].x = W; ene[i].y = 20 + rnd(H - 20); }
    return;
  }
}

static void boom(int x, int y) {
  int i;
  for (i = 0; i < MAXF; i++) {
    if (fx[i].t <= 0) { fx[i].x = x; fx[i].y = y; fx[i].t = 14; return; }
  }
}

// Retourne 1 quand la partie est perdue.
static int update(struct GpxPad* p) {
  int i, j, mx, my, es, ex, ey;
  tick++;
  mx = p->right - p->left;
  my = p->down - p->up;
  px += mx * 2;
  py += my * 2;
  if (mx || my) { fxd = mx; fyd = my; }
  if (px < 0) px = 0;
  if (px > W - 16) px = W - 16;
  if (py < 20) py = 20;
  if (py > H - 16) py = H - 16;
  if (inv > 0) inv--;

  if (cd > 0) cd--;
  if (p->fire && cd == 0) {
    for (i = 0; i < MAXB; i++) {
      if (bul[i].on) continue;
      bul[i].on = 1; bul[i].x = px + 6; bul[i].y = py + 6;
      bul[i].dx = fxd * 5; bul[i].dy = fyd * 5;
      cd = 8;
      break;
    }
  }
  for (i = 0; i < MAXB; i++) {
    if (!bul[i].on) continue;
    bul[i].x += bul[i].dx;
    bul[i].y += bul[i].dy;
    if (bul[i].x < -4 || bul[i].x > W || bul[i].y < 0 || bul[i].y > H) bul[i].on = 0;
  }

  if (--spawnT <= 0) {
    spawn();
    spawnT = 48 - wave * 4;
    if (spawnT < 12) spawnT = 12;
  }

  for (i = 0; i < MAXE; i++) {
    if (!ene[i].on) continue;
    es = esize(ene[i].kind);
    ex = ene[i].x + (es >> 1);
    ey = ene[i].y + (es >> 1);
    if (ene[i].kind == 0 || (tick & 1)) {
      if (ex < px + 8) ene[i].x++; else if (ex > px + 8) ene[i].x--;
      if (ey < py + 8) ene[i].y++; else if (ey > py + 8) ene[i].y--;
    }
    for (j = 0; j < MAXB; j++) {
      if (!bul[j].on || !hit(ene[i].x, ene[i].y, es, bul[j].x, bul[j].y, 4)) continue;
      bul[j].on = 0;
      if (--ene[i].hp <= 0) {
        ene[i].on = 0;
        score += ene[i].kind ? 30 : 10;
        kills++;
        wave = 1 + kills / 10;
        boom(ex, ey);
      }
      break;
    }
    if (ene[i].on && inv == 0 && hit(px + 2, py + 2, 12, ene[i].x, ene[i].y, es)) {
      ene[i].on = 0;
      boom(ex, ey);
      inv = 90;
      if (--lives <= 0) return 1;
    }
  }
  for (i = 0; i < MAXF; i++) if (fx[i].t > 0) fx[i].t--;
  return 0;
}

static void draw(void) {
  int i;
  gpx_color(10, 14, 30);
  gpx_cls();
  for (i = 0; i < W; i += 40) gpx_box(i, 18, 1, H - 18, 20, 28, 56);
  for (i = 18; i < H; i += 40) gpx_box(0, i, W, 1, 20, 28, 56);
  gpx_color(255, 230, 90);
  for (i = 0; i < MAXB; i++) if (bul[i].on) gpx_circle(bul[i].x + 2, bul[i].y + 2, 2);
  for (i = 0; i < MAXE; i++)
    if (ene[i].on) gpx_sprite(SPR_E, ene[i].x, ene[i].y, (ene[i].kind ? 3 : 2) << 8);
  if (inv == 0 || (inv & 4)) gpx_sprite(SPR_P, px, py, 2 << 8);
  gpx_color(120, 255, 140);
  gpx_circle(px + 8 + fxd * 14, py + 8 + fyd * 14, 2);
  gpx_color(255, 160, 40);
  for (i = 0; i < MAXF; i++) if (fx[i].t > 0) gpx_circle(fx[i].x, fx[i].y, 16 - fx[i].t);
  gpx_box(0, 0, W, 16, 6, 8, 20);
  gpx_text(4, 4, "SCORE", 150, 170, 210, 1);
  gpx_num(40, 4, (u32)score, 255, 222, 110, 1);
  gpx_text(100, 4, "VAGUE", 150, 170, 210, 1);
  gpx_num(136, 4, (u32)wave, 255, 222, 110, 1);
  gpx_text(170, 4, "RECORD", 150, 170, 210, 1);
  gpx_num(210, 4, (u32)best, 255, 222, 110, 1);
  gpx_color(255, 70, 70);
  for (i = 0; i < lives; i++) gpx_circle(280 + i * 12, 8, 4);
}

void _start(void) {
  struct Save sv;
  struct GpxPad p;
  int state = 0, prevFire = 0, edge;
  if (gpx_save_load(&sv, (int)sizeof sv) != (int)sizeof sv || sv.magic != MAGIC) {
    sv.magic = MAGIC;
    sv.best = 0;
  }
  best = sv.best;
  for (;;) {
    gpx_read_pad(&p);
    edge = p.fire && !prevFire;
    prevFire = p.fire;
    if (state == 1) {
      if (update(&p)) {
        state = 2;
        if (score > best) {
          best = score;
          sv.best = best;
          gpx_save_write(&sv, (int)sizeof sv);
        }
      }
      draw();
    } else {
      mt++;
      seed += 12345u;
      gpx_color(10, 14, 30);
      gpx_cls();
      gpx_text_center(160, 40, state == 0 ? "ZONE ROUGE" : "GAME OVER", 255, 80, 80, 3);
      if (state == 0) {
        gpx_text_center(160, 80, "TOP-DOWN SHOOTER", 150, 170, 210, 1);
        gpx_text_center(160, 100, "JOYSTICK : BOUGER", 200, 210, 230, 1);
        gpx_text_center(160, 112, "A : TIRER DANS LA DIRECTION VISEE", 200, 210, 230, 1);
      } else {
        gpx_text(110, 84, "SCORE", 150, 170, 210, 1);
        gpx_num(150, 84, (u32)score, 255, 222, 110, 1);
      }
      gpx_text(110, 130, "RECORD", 150, 170, 210, 1);
      gpx_num(156, 130, (u32)best, 255, 222, 110, 1);
      if (mt & 32) gpx_text_center(160, 154, "A : COMMENCER", 255, 255, 255, 1);
      if (edge) { newgame(); state = 1; }
    }
    gpx_frame();
  }
}
