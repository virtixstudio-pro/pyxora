// Copyright (c) 2026 VIRTIX STUDIO. Tous droits reserves.
// BRUTAL FIGHTER : jeu de boxe arcade en perspective GPU pour la VM GPX.
// 5 combattants, ring, foule, arbitre, 3 rounds, specials, KO, sous-titres
// francais et annonces sonores synthetisees (syscall 30).
#include "gpxlib.h"

#define W 320
#define H 180
#define MAGIC 0x42464758
#define PH_INTRO 0
#define PH_FIGHT 1
#define PH_KO 2
#define PH_ROUND 3
#define ST_TITLE 0
#define ST_HELP 1
#define ST_INFO 2
#define ST_SELECT 3
#define ST_MATCH 4
#define ST_END 5
#define ST_CINE 6

struct Fighter {
  int x, z, hp, sp;
  int atkT, atkKind, hitDone, cd;
  int guard, guardT, flash, stun, down;
  int aiT, aiMX, aiMZ, walk;
};
struct Save { int magic, streak, best, fights, kos; };
struct Sfx { int hz, ms, vol, delay; };
struct Particle { int x, y, vx, vy, life, r, g, b; };

// --------------------------------------------------------------- profils
static const char* NAMES[5] = {
  "KARIM VOLT", "BRUNO ROCHE", "DIEGO SOL", "IVAN OURSON", "LENA VIPERE"
};
static const char* SPECIALS[5] = {
  "ECLAIR", "MARTEAU", "TORNADE", "OURS", "MORS"
};
static const char* STYLES[5] = {
  "AGILE", "PUISSANT", "EQUILIBRE", "ROBUSTE", "TECHNIQUE"
};
static const int SPD[5] = {3, 2, 2, 2, 3};
static const int POW[5] = {100, 125, 105, 120, 95};
static const int DEF[5] = {95, 110, 105, 125, 90};
static const int TR[5] = {30, 200, 40, 130, 150};
static const int TG[5] = {110, 40, 160, 80, 50};
static const int TB[5] = {220, 45, 70, 45, 190};
static const int GL[5] = {245, 200, 240, 230, 60};
static const int GG[5] = {190, 30, 210, 120, 220};
static const int GB[5] = {40, 30, 50, 30, 230};
static const int SK[5] = {190, 220, 160, 205, 135};
static const int SG[5] = {130, 170, 105, 150, 85};
static const int SB[5] = {90, 140, 70, 115, 60};
static const int HR[5] = {22, 90, 35, 60, 30};
static const int HG[5] = {20, 50, 25, 40, 15};
static const int HB[5] = {24, 25, 20, 25, 40};

// --------------------------------------------------------------- etat
static struct Fighter pl, op;
static struct Save sv;
static u32 rng = 0x51A7C3F1u;
static int tick, state = ST_TITLE;
static int menuSel, selected, oppIdx;
static int levelSel, cineT;
static int roundNum, roundsP, roundsO, roundT;
static int phase, phaseT, roundWinner, introLen, matchWinner, matchEndT;
static int specialT, specialOwner, shake, flashScreen, subT;
static const char* sub1;
static const char* sub2;
static int prevA, prevB, prevZ, prevL, prevR, prevU, prevD;
static const char* LEVELS[3] = {"FACILE", "NORMAL", "EXPERT"};
static int crowdX[72], crowdY[72], crowdR[72], crowdG[72], crowdB[72], crowdP[72];
static struct Sfx sfxq[20];
static int sfxN;
static struct Particle parts[28];
static int shakeX;

static int iabs(int v) { return v < 0 ? -v : v; }
static int isign(int v) { return v > 0 ? 1 : (v < 0 ? -1 : 0); }
static int clamp(int v, int a, int b) { return v < a ? a : (v > b ? b : v); }
static int rnd(int n) { return n <= 1 ? 0 : (int)((gpx_rand(&rng) >> 8) % (u32)n); }

static inline void bf_sound(int hz, int ms, int vol) {
  register int v0 asm("$2") = 30;
  register int a0 asm("$4") = hz, a1 asm("$5") = ms, a2 asm("$6") = vol;
  asm volatile("syscall" : "+r"(v0) : "r"(a0), "r"(a1), "r"(a2)
               : "$8","$9","$10","$11","$12","$13","$14","$15","$24","$25","memory");
}
static void sfx_add(int hz, int ms, int vol, int delay) {
  int i;
  if (sfxN >= 20) return;
  sfxq[sfxN].hz = clamp(hz, 40, 4000);
  sfxq[sfxN].ms = clamp(ms, 10, 2000);
  sfxq[sfxN].vol = clamp(vol, 0, 100);
  sfxq[sfxN].delay = delay;
  sfxN++;
}
static void sfx_update(void) {
  int i = 0;
  while (i < sfxN) {
    if (sfxq[i].delay > 0) { sfxq[i].delay--; i++; continue; }
    bf_sound(sfxq[i].hz, sfxq[i].ms, sfxq[i].vol);
    sfxq[i] = sfxq[--sfxN];
  }
}
static void subtitle(const char* a, const char* b, int frames) {
  sub1 = a; sub2 = b; subT = frames;
}
static void spawn_burst(int x, int y, int n, int r, int g, int b) {
  int i;
  for (i = 0; i < 28 && n > 0; i++) {
    if (parts[i].life > 0) continue;
    parts[i].x = x; parts[i].y = y;
    parts[i].vx = rnd(7) - 3; parts[i].vy = -rnd(5) - 1;
    parts[i].life = 10 + rnd(12);
    parts[i].r = r; parts[i].g = g; parts[i].b = b;
    n--;
  }
}
static void parts_update(void) {
  int i;
  for (i = 0; i < 28; i++) {
    if (parts[i].life <= 0) continue;
    parts[i].x += parts[i].vx; parts[i].y += parts[i].vy;
    parts[i].vy++; parts[i].life--;
  }
}
static void parts_draw(void) {
  int i;
  for (i = 0; i < 28; i++) {
    if (parts[i].life <= 0) continue;
    gpx_box(parts[i].x, parts[i].y, 2, 2, parts[i].r, parts[i].g, parts[i].b);
  }
}

// --------------------------------------------------------- projection
static int proj_x(int wx, int wz) {
  int d = 300 - wz;
  return 160 + (wx * 230) / d + shakeX;
}
static int proj_floor(int wz) {
  int d = 300 - wz;
  return 92 + 16100 / d;
}
static int proj_h(int wz) {
  int d = 300 - wz;
  return 16100 / d;
}
static void proj_point(int wx, int wz, int wy, int* sx, int* sy) {
  int d = 300 - wz;
  *sx = 160 + (wx * 230) / d + shakeX;
  *sy = 92 + ((70 - wy) * 230) / d;
}

// --------------------------------------------------------- primitives
static void box(int x, int y, int w, int h, int r, int g, int b) {
  gpx_box(x, y, w, h, r, g, b);
}
static void line(int x0, int y0, int x1, int y1, int r, int g, int b) {
  gpx_color(r, g, b);
  gpx_line(x0, y0, x1, y1);
}
static void thick(int x0, int y0, int x1, int y1, int t, int r, int g, int b) {
  int i, o = t / 2;
  for (i = -o; i <= o; i++) {
    if (t > 2 && i == 0) continue;
    line(x0, y0 + i, x1, y1 + i, r, g, b);
  }
  if (t > 2) line(x0, y0, x1, y1, r, g, b);
}
static void disc(int x, int y, int rad, int r, int g, int b) {
  if (rad < 1) rad = 1;
  gpx_color(r, g, b);
  gpx_circle(x, y, rad);
}
static void tri(int x0, int y0, int x1, int y1, int x2, int y2, int r, int g, int b) {
  gpx_color(r, g, b);
  gpx_tri(x0, y0, x1, y1, x2, y2);
}
static void txt(int x, int y, const char* s, int r, int g, int b, int sc) {
  gpx_text(x, y, s, r, g, b, sc);
}
static void txtc(int x, int y, const char* s, int r, int g, int b, int sc) {
  gpx_text_center(x, y, s, r, g, b, sc);
}

// --------------------------------------------------------------- decor
static void init_crowd(void) {
  int i, row, col;
  for (i = 0; i < 72; i++) {
    row = i / 18; col = i % 18;
    crowdX[i] = 4 + col * 18 + (row & 1) * 8;
    crowdY[i] = 30 + row * 21;
    crowdP[i] = i * 37;
    switch (i % 6) {
      case 0: crowdR[i] = 150; crowdG[i] = 60; crowdB[i] = 70; break;
      case 1: crowdR[i] = 60; crowdG[i] = 100; crowdB[i] = 160; break;
      case 2: crowdR[i] = 140; crowdG[i] = 120; crowdB[i] = 60; break;
      case 3: crowdR[i] = 100; crowdG[i] = 70; crowdB[i] = 140; break;
      case 4: crowdR[i] = 70; crowdG[i] = 130; crowdB[i] = 110; break;
      default: crowdR[i] = 150; crowdG[i] = 110; crowdB[i] = 90; break;
    }
  }
}
static void draw_crowd(void) {
  int i, row, x, y, bob;
  // Gradins sombres et foule animee.
  for (row = 0; row < 4; row++) {
    int gy = 26 + row * 21;
    box(0, gy + 14, W, 5, 16, 16, 30);
    for (x = 0; x < W; x += 40) box(x + row * 7, gy + 14, 2, 5, 26, 26, 46);
  }
  for (i = 0; i < 72; i++) {
    bob = (((tick + crowdP[i] * 3) / 14) & 1);
    x = crowdX[i]; y = crowdY[i] + bob;
    box(x, y + 5, 7, 10, crowdR[i], crowdG[i], crowdB[i]);
    box(x + 1, y + 12, 2, 4, crowdR[i] / 2, crowdG[i] / 2, crowdB[i] / 2);
    box(x + 4, y + 12, 2, 4, crowdR[i] / 2, crowdG[i] / 2, crowdB[i] / 2);
    disc(x + 3, y + 2, 3, (crowdR[i] * 3) / 4 + 55, (crowdG[i] * 3) / 4 + 45,
         (crowdB[i] * 3) / 4 + 35);
    if (((tick + crowdP[i] * 7) % 131) < 3) {
      disc(x + 3, y, 2, 255, 250, 220);
    }
    if (((tick / 8) + i) % 13 < 5) {
      // Bras leves et cris de la foule.
      box(x - 1, y - 2, 2, 5, 225, 186, 140);
      box(x + 5, y - 3, 2, 5, 225, 186, 140);
    }
  }
  for (i = 0; i < 5; i++) {
    int bx = 12 + ((i * 61 + tick / 18) % 280);
    int by = 20 + (i % 3) * 9;
    if (((tick / 40) + i) % 3 == 0) {
      txt(bx, by, "ALLEZ !", 250, 228, 150, 1);
    }
  }
}
static void draw_ring_floor(void) {
  int x0 = proj_x(-106, -105), y0 = proj_floor(-105);
  int x1 = proj_x(106, -105), y1 = y0;
  int x2 = proj_x(106, 105), y2 = proj_floor(105);
  int x3 = proj_x(-106, 105), y3 = y2;
  int cx, cy, r;
  // Jupe avant et tablier.
  box(0, y2, W, H - y2, 24, 18, 24);
  box(0, y2, W, 2, 110, 30, 36);
  // Tapis du ring en deux triangles.
  tri(x0, y0, x1, y1, x2, y2, 32, 42, 70);
  tri(x0, y0, x2, y2, x3, y3, 32, 42, 70);
  // Bordure claire du tapis.
  line(x0, y0, x1, y1, 190, 195, 210);
  line(x1, y1, x2, y2, 190, 195, 210);
  line(x2, y2, x3, y3, 190, 195, 210);
  line(x3, y3, x0, y0, 190, 195, 210);
  line(x0, y0 + 1, x1, y1 + 1, 70, 80, 110);
  line(x1, y1, x2 - 2, y2 - 2, 70, 80, 110);
  line(x3, y3, x0 + 2, y0 + 2, 70, 80, 110);
  // Logo central peint sur la toile.
  cx = proj_x(0, 6);
  cy = proj_floor(6);
  r = 19;
  disc(cx, cy, r, 226, 170, 86);
  disc(cx, cy, r - 3, 32, 42, 70);
  disc(cx, cy, 6, 226, 170, 86);
  box(cx - 13, cy - 2, 26, 4, 226, 170, 86);
  txtc(cx, cy - 13, "BF", 245, 235, 210, 1);
}
static void draw_post(int wx, int wz, int padR, int padG, int padB) {
  int x, yf, yt;
  yf = proj_floor(wz);
  yt = yf - (54 * 230) / (300 - wz);
  thick(proj_x(wx, wz), yf, proj_x(wx, wz), yt, 4, 150, 155, 170);
  box(proj_x(wx, wz) - 3, yf - 2, 7, 5, 90, 90, 105);
  box(proj_x(wx, wz) - 4, yt, 9, 12, padR, padG, padB);
  box(proj_x(wx, wz) - 4, yt, 9, 3, 245, 245, 250);
}
static void draw_ropes_side(int z, int nearSide) {
  int h, xl, xr, yl, yr;
  int heights[3] = {18, 32, 46};
  int cols[3][3] = {{230, 70, 70}, {235, 235, 240}, {70, 120, 230}};
  for (h = 0; h < 3; h++) {
    proj_point(-106, z, heights[h], &xl, &yl);
    proj_point(106, z, heights[h], &xr, &yr);
    line(xl, yl, xr, yr, cols[h][0], cols[h][1], cols[h][2]);
    if (nearSide) line(xl, yl + 1, xr, yr + 1, cols[h][0] / 2, cols[h][1] / 2, cols[h][2] / 2);
  }
}
static void draw_ropes_side_x(int xw, int nearSide) {
  int h, x0, y0, x1, y1;
  int heights[3] = {18, 32, 46};
  int cols[3][3] = {{230, 70, 70}, {235, 235, 240}, {70, 120, 230}};
  (void)nearSide;
  for (h = 0; h < 3; h++) {
    proj_point(xw, -105, heights[h], &x0, &y0);
    proj_point(xw, 105, heights[h], &x1, &y1);
    line(x0, y0, x1, y1, cols[h][0] / 2, cols[h][1] / 2, cols[h][2] / 2);
  }
}
static void draw_referee(void) {
  int sx = proj_x(-72, -80);
  int fy = proj_floor(-80);
  int h = (16100 / (300 + 80)) * 88 / 100;
  int top = fy - h;
  int i, tw = h / 5;
  // Jambes et chaussures.
  box(sx - tw / 2 - 2, fy - h / 3, tw / 3, h / 3, 28, 28, 34);
  box(sx + tw / 2 - tw / 3 + 2, fy - h / 3, tw / 3, h / 3, 28, 28, 34);
  box(sx - tw / 2 - 4, fy - 2, tw / 2 + 1, 3, 12, 12, 16);
  box(sx + 1, fy - 2, tw / 2 + 3, 3, 12, 12, 16);
  // Chemise rayee noir et blanc.
  box(sx - tw / 2, top + h / 4, tw, h / 3, 235, 235, 240);
  for (i = 0; i < 4; i++) box(sx - tw / 2 + i * (tw / 4), top + h / 4, 2, h / 3, 20, 20, 26);
  // Bras et tete.
  thick(sx - tw / 2, top + h / 4 + 3, sx - tw - 2, top + h / 2 + 2, 2, 220, 155, 115);
  thick(sx + tw / 2, top + h / 4 + 3, sx + tw + 2, top + h / 2 + 2, 2, 220, 155, 115);
  disc(sx, top + h / 8, h / 8, 220, 160, 120);
  box(sx - h / 8, top + h / 8 - h / 8 - 1, h / 4, h / 16, 25, 20, 20);
  // Pantalon noir.
  box(sx - tw / 2, top + h / 4 + h / 3, tw, h / 8, 18, 18, 24);
}
static void draw_stage(void) {
  int i;
  gpx_clear(8, 10, 22);
  for (i = 0; i < 8; i++) {
    box(0, i * 5, W, 5, 8 + i * 2, 10 + i * 2, 22 + i * 4);
  }
  // Poutres et projecteurs.
  box(0, 0, W, 8, 18, 18, 28);
  for (i = 0; i < 5; i++) box(20 + i * 62, 7, 22, 3, 42, 42, 56);
  for (i = 0; i < 4; i++) {
    int lx = 40 + i * 80;
    int ly = 10;
    disc(lx, ly, 5, 45, 45, 58);
    disc(lx, ly + 1, 3, 255, 238, 170);
    tri(lx - 2, ly + 4, lx + 2, ly + 4, lx - 26 + i * 17, 128, 42, 48, 82);
    tri(lx - 2, ly + 4, lx + 2, ly + 4, lx + 30 - i * 19, 128, 42, 48, 82);
  }
  draw_crowd();
  // Banderole au-dessus du ring.
  box(98, 112, 124, 13, 18, 20, 34);
  box(98, 112, 124, 1, 226, 170, 86);
  box(98, 124, 124, 1, 226, 170, 86);
  txtc(160, 115, "BRUTAL FIGHTER", 245, 225, 175, 1);
  draw_ring_floor();
  // Cordes du fond et des cotes, arbitre.
  draw_ropes_side_x(-106, 0);
  draw_ropes_side_x(106, 0);
  draw_ropes_side(-105, 0);
  draw_post(-106, -105, 200, 45, 45);
  draw_post(106, -105, 45, 80, 200);
  draw_referee();
}
static void draw_ring_front(void) {
  draw_ropes_side(105, 1);
  draw_post(-106, 105, 200, 45, 45);
  draw_post(106, 105, 45, 80, 200);
}

// --------------------------------------------------------------- boxeurs
static void draw_figure(int sx, int fy, int h, int idx, int facing, int kind,
                        int atkT, int guard, int flash, int down, int walk) {
  int skin_r = SK[idx], skin_g = SG[idx], skin_b = SB[idx];
  int tr_r = TR[idx], tr_g = TG[idx], tr_b = TB[idx];
  int gl_r = GL[idx], gl_g = GG[idx], gl_b = GB[idx];
  int hair_r = HR[idx], hair_g = HG[idx], hair_b = HB[idx];
  int shadow_r = 10, shadow_g = 10, shadow_b = 15;
  if (h < 18) h = 18;

  if (down) {
    int lw = h * 58 / 100;
    int body_y = fy - h / 5;
    int dir = facing >= 0 ? 1 : -1;
    disc(sx, fy - 2, h / 6, 12, 12, 18);
    box(sx - lw / 2, body_y, lw, h / 6, skin_r, skin_g, skin_b);
    box(sx - lw / 3, body_y + h / 8, lw / 2, h / 9, tr_r, tr_g, tr_b);
    box(sx - dir * lw / 2 - 4, fy - h / 6, lw / 3, h / 10, skin_r, skin_g, skin_b);
    box(sx + dir * lw / 2 - 3, fy - h / 4, lw / 4, h / 10, skin_r, skin_g, skin_b);
    disc(sx + dir * lw / 2 + 2, body_y - h / 12, h / 10, hair_r, hair_g, hair_b);
    disc(sx + dir * lw / 2 + 2, body_y - h / 16, h / 12, skin_r, skin_g, skin_b);
    disc(sx - dir * h / 5, body_y + h / 3, h / 12, gl_r, gl_g, gl_b);
    disc(sx + dir * h / 6, body_y + h / 3, h / 12, gl_r, gl_g, gl_b);
    // Etoiles du K.O.
    if ((tick / 5) & 1) {
      disc(sx - dir * h / 4, fy - h / 2, 2, 255, 235, 120);
      disc(sx + dir * h / 5, fy - h / 3, 2, 255, 235, 120);
    }
    return;
  }

  {
    int lunge = 0;
    int bx = sx, bob, torso_w, torso_h, leg_h, leg_w, hip_y, torso_y, head_cy, head_r;
    int step, sh_y, sxl, sxr, gxl, gyl, gxr, gyr, gr, shoulder_r;
    if (kind == 1 && atkT > 2 && atkT < 11) lunge = facing * h * 4 / 100;
    if (kind == 2 && atkT > 4 && atkT < 21) lunge = facing * h * 7 / 100;
    bx = sx + lunge;
    bob = walk ? ((walk / 6) & 1) : (((tick / 14) + idx) & 1);
    torso_w = h * 29 / 100; if (torso_w < 6) torso_w = 6;
    torso_h = h * 34 / 100;
    leg_h = h * 31 / 100;
    leg_w = h / 9; if (leg_w < 3) leg_w = 3;
    head_r = h * 11 / 100; if (head_r < 3) head_r = 3;
    hip_y = fy - leg_h;
    torso_y = hip_y - torso_h;
    head_cy = torso_y - head_r - h * 2 / 100 - bob;
    torso_y -= bob; hip_y -= bob;
    gr = h / 10; if (gr < 3) gr = 3;
    shoulder_r = h / 15; if (shoulder_r < 2) shoulder_r = 2;

    // Ombre plate au sol.
    box(sx - h / 5, fy - 1, h * 2 / 5, 3, shadow_r, shadow_g, shadow_b);
    disc(sx - h / 5, fy, 2, shadow_r, shadow_g, shadow_b);
    disc(sx + h / 5, fy, 2, shadow_r, shadow_g, shadow_b);

    // Jambes et chaussures.
    step = walk ? (((walk / 6) & 1) ? h / 24 : 0) : 0;
    box(bx - torso_w / 2 - leg_w / 3 + step, hip_y, leg_w, leg_h - 1, skin_r, skin_g, skin_b);
    box(bx + torso_w / 2 - leg_w * 2 / 3 - step, hip_y, leg_w, leg_h - 1, skin_r, skin_g, skin_b);
    box(bx - torso_w / 2 - leg_w / 3 + step - 1, fy - h / 22, leg_w + 2, h / 22, 22, 22, 28);
    box(bx + torso_w / 2 - leg_w * 2 / 3 - step - 1, fy - h / 22, leg_w + 2, h / 22, 22, 22, 28);

    // Short et ceinture.
    box(bx - torso_w / 2 - 2, hip_y - h * 6 / 100, torso_w + 4, h * 16 / 100, tr_r, tr_g, tr_b);
    box(bx - torso_w / 2 - 2, hip_y - h * 6 / 100, torso_w + 4, 2, 245, 240, 220);
    box(bx - torso_w / 2 - 2, hip_y - h * 6 / 100 + 3, torso_w + 4, 1, tr_r / 2, tr_g / 2, tr_b / 2);

    // Torse et liseres liseres.
    box(bx - torso_w / 2, torso_y, torso_w, torso_h, skin_r, skin_g, skin_b);
    box(bx - torso_w / 2, torso_y, 2, torso_h, tr_r, tr_g, tr_b);
    box(bx + torso_w / 2 - 2, torso_y, 2, torso_h, tr_r, tr_g, tr_b);
    box(bx - torso_w / 2 + 2, torso_y + torso_h / 3, torso_w - 4, 1, skin_r / 2 + 25, skin_g / 2 + 25, skin_b / 2 + 25);
    box(bx - torso_w / 2 + 2, torso_y + torso_h * 2 / 3, torso_w - 4, 1, skin_r / 2 + 25, skin_g / 2 + 25, skin_b / 2 + 25);

    // Tete, cheveux, yeux.
    disc(bx, head_cy - head_r / 3, head_r, hair_r, hair_g, hair_b);
    disc(bx, head_cy + head_r / 4, head_r * 4 / 5, skin_r, skin_g, skin_b);
    box(bx + facing * head_r / 2 - 1, head_cy + head_r / 4, 2, 2, 25, 20, 25);
    box(bx - facing * head_r / 2 - 1, head_cy + head_r / 4, 2, 2, 25, 20, 25);
    box(bx - head_r / 3 + facing * head_r / 3, head_cy + head_r / 2, head_r * 2 / 3, 1, 120, 60, 55);
    if (idx == 1 || idx == 3) {
      box(bx - head_r / 2, head_cy + head_r * 2 / 3, head_r, 2, hair_r, hair_g, hair_b);
    }

    // Bras et gants : garde, jab, direct, special.
    sh_y = torso_y + torso_h / 6;
    sxl = bx - torso_w / 2; sxr = bx + torso_w / 2;
    gxl = bx - torso_w / 2 - h / 11 + facing * h / 26;
    gyl = torso_y + torso_h * 58 / 100;
    gxr = bx + torso_w / 2 + h / 11 + facing * h / 26;
    gyr = torso_y + torso_h * 42 / 100;
    if (guard) {
      gxl = bx - h / 14 + facing * h / 28;
      gxr = bx + h / 14 + facing * h / 28;
      gyl = head_cy + h / 8;
      gyr = head_cy + h / 8;
      sh_y = torso_y + torso_h / 4;
    } else if (kind == 1 && atkT > 0) {
      if (atkT > 2 && atkT < 11) {
        if (facing >= 0) { gxr = bx + torso_w / 2 + h * 27 / 100; gyr = torso_y + torso_h * 36 / 100; }
        else { gxl = bx - torso_w / 2 - h * 27 / 100; gyl = torso_y + torso_h * 36 / 100; }
      }
      if (facing >= 0) gxl = bx - h / 18; else gxr = bx + h / 18;
    } else if (kind == 2 && atkT > 0) {
      if (atkT > 4 && atkT < 21) {
        if (facing >= 0) { gxr = bx + torso_w / 2 + h * 34 / 100; gyr = torso_y + torso_h * 40 / 100; }
        else { gxl = bx - torso_w / 2 - h * 34 / 100; gyl = torso_y + torso_h * 40 / 100; }
      }
      if (facing >= 0) gxl = bx - h / 17; else gxr = bx + h / 17;
    } else if (kind == 3 && atkT > 0) {
      gxr = bx + facing * h * 30 / 100; gyr = torso_y + torso_h / 2;
      gxl = bx - facing * h * 16 / 100; gyl = torso_y + torso_h / 3;
    }
    thick(sxl, sh_y, gxl, gyl, 2, skin_r, skin_g, skin_b);
    thick(sxr, sh_y, gxr, gyr, 2, skin_r, skin_g, skin_b);
    disc(sxl, sh_y, shoulder_r, skin_r, skin_g, skin_b);
    disc(sxr, sh_y, shoulder_r, skin_r, skin_g, skin_b);
    disc(gxl, gyl, gr, gl_r, gl_g, gl_b);
    disc(gxr, gyr, gr, gl_r, gl_g, gl_b);
    disc(gxl - 1, gyl - 1, gr / 3, clamp(gl_r + 35, 0, 255), clamp(gl_g + 35, 0, 255), clamp(gl_b + 35, 0, 255));
    disc(gxr - 1, gyr - 1, gr / 3, clamp(gl_r + 35, 0, 255), clamp(gl_g + 35, 0, 255), clamp(gl_b + 35, 0, 255));
    // Coup special : halo autour des gants.
    if (kind == 3 && atkT > 0) {
      disc(gxr, gyr, gr + 3, 255, 245, 170);
      disc(gxr, gyr, gr, gl_r, gl_g, gl_b);
    }

    // Impact lumineux.
    if (flash > 0 && (flash & 2)) {
      int cy = torso_y + torso_h / 2;
      int sz = h / 7;
      thick(bx - sz, cy - sz, bx + sz, cy + sz, 1, 255, 250, 210);
      thick(bx - sz, cy + sz, bx + sz, cy - sz, 1, 255, 250, 210);
      disc(bx, cy, 2, 255, 255, 235);
    }
  }
}

static void draw_boxer(struct Fighter* f, int idx, int facing) {
  int sx = proj_x(f->x, f->z);
  int fy = proj_floor(f->z);
  int h = proj_h(f->z);
  draw_figure(sx, fy, h, idx, facing, f->atkKind, f->atkT, f->guard,
              f->flash, f->down, f->walk);
}

static void draw_scene(int with_fighters) {
  int pface, oface;
  draw_stage();
  if (with_fighters) {
    pface = op.x >= pl.x ? 1 : -1;
    oface = pl.x >= op.x ? 1 : -1;
    if (pl.z <= op.z) {
      draw_boxer(&pl, selected, pface);
      draw_boxer(&op, oppIdx, oface);
    } else {
      draw_boxer(&op, oppIdx, oface);
      draw_boxer(&pl, selected, pface);
    }
    parts_draw();
  }
  draw_ring_front();
  if (with_fighters && specialT > 0) {
    int t = specialT;
    if (t > 36) {
      int i;
      for (i = 0; i < 8; i++) {
        int y = 30 + i * 17 + ((tick * 3) % 11);
        box(0, y, W, 2, 255, 225, 130);
      }
    } else {
      int cx = specialOwner == 1 ? proj_x(pl.x, pl.z) : proj_x(op.x, op.z);
      int cy = (specialOwner == 1 ? proj_floor(pl.z) - proj_h(pl.z) / 2
                                   : proj_floor(op.z) - proj_h(op.z) / 2);
      int i;
      for (i = 0; i < 12; i++) {
        int a = i * 30 + tick * 7;
        int x1 = cx + (gpx_rand(&rng) % 25) - 12;
        int y1 = cy + (gpx_rand(&rng) % 25) - 12;
        line(cx, cy, x1, y1, 255, 235, 160);
        if (a < 0) break;
      }
      disc(cx, cy, 6 + (48 - t) / 3, 255, 245, 190);
    }
  }
}

// --------------------------------------------------------------- interface
static void panel(int x, int y, int w, int h) {
  box(x, y, w, h, 8, 10, 20);
  box(x, y, w, 1, 226, 170, 86);
  box(x, y + h - 1, w, 1, 226, 170, 86);
  box(x, y, 1, h, 226, 170, 86);
  box(x + w - 1, y, 1, h, 226, 170, 86);
  box(x + 3, y + 3, w - 6, 1, 55, 50, 45);
}
static void draw_hud(void) {
  int sec = (roundT + 59) / 60;
  int pw = gpx_text_width(NAMES[selected], 1);
  int ow = gpx_text_width(NAMES[oppIdx], 1);
  int pr = 80, pg = 210, pb = 120;
  if (pl.hp < 55) { pr = 235; pg = 195; pb = 60; }
  if (pl.hp < 25) { pr = 240; pg = 75; pb = 65; }
  box(0, 0, W, 32, 8, 9, 16);
  box(0, 32, W, 1, 62, 52, 48);
  txt(6, 2, NAMES[selected], 235, 230, 215, 1);
  txt(W - 6 - ow, 2, NAMES[oppIdx], 235, 230, 215, 1);
  gpx_bar(6, 11, 120, 6, pl.hp, 100, pr, pg, pb, 42, 34, 40);
  gpx_bar(194, 11, 120, 6, op.hp, 100, 235, 80, 70, 42, 34, 40);
  gpx_bar(6, 20, 120, 3, pl.sp, 100, 245, 205, 90, 36, 32, 42);
  gpx_bar(194, 20, 120, 3, op.sp, 100, 245, 205, 90, 36, 32, 42);
  // Chrono et rounds gagnes.
  if (sec >= 10) gpx_num(148, 2, (u32)sec, sec <= 10 ? 250 : 245, sec <= 10 ? 90 : 235,
                         sec <= 10 ? 70 : 190, 2);
  else gpx_num(154, 2, (u32)sec, 250, 90, 70, 2);
  txt(143, 21, "ROUND", 170, 180, 200, 1);
  gpx_num(179, 21, (u32)roundNum, 245, 225, 150, 1);
  if (roundsP > 0) disc(120, 8, 3, 80, 160, 245);
  if (roundsP > 1) disc(128, 8, 3, 80, 160, 245);
  if (roundsO > 0) disc(192, 8, 3, 240, 85, 70);
  if (roundsO > 1) disc(200, 8, 3, 240, 85, 70);
  if (pl.sp >= 100 && ((tick / 8) & 1)) txt(6, 25, "SPECIAL PRET !", 255, 230, 120, 1);
  if (op.sp >= 100 && ((tick / 8) & 1)) txt(256, 25, "SPECIAL !", 255, 115, 95, 1);
}
static void draw_subtitle(void) {
  if (subT <= 0 || sub1 == 0) return;
  box(4, 152, 312, 26, 8, 10, 18);
  box(4, 152, 312, 1, 226, 170, 86);
  box(4, 177, 312, 1, 226, 170, 86);
  if (sub2 != 0 && sub2[0]) {
    txtc(160, 154, sub1, 248, 238, 205, 1);
    txtc(160, 165, sub2, 248, 238, 205, 1);
  } else {
    txtc(160, 160, sub1, 248, 238, 205, 1);
  }
}
static void draw_match_banner(void) {
  static const char* ROUNDS[3] = {"ROUND 1", "ROUND 2", "ROUND 3"};
  if (phase == PH_INTRO) {
    int r = clamp(roundNum, 1, 3) - 1;
    txtc(162, 58, ROUNDS[r], 70, 20, 22, 3);
    txtc(160, 56, ROUNDS[r], 248, 225, 165, 3);
    if ((tick / 10) & 1) txtc(160, 84, "COMBATTEZ !", 240, 235, 220, 1);
  } else if (phase == PH_KO) {
    if ((tick / 4) & 1) txtc(160, 54, "K.O. !", 252, 232, 140, 4);
    else txtc(160, 54, "K.O. !", 245, 240, 235, 4);
  } else if (phase == PH_ROUND) {
    txtc(160, 56, "ROUND TERMINE", 248, 225, 165, 2);
  }
}
static void draw_cine(void) {
  int i, t = cineT;
  shakeX = 0;
  draw_scene(0);
  // Lumieres de scene : faisceaux colores et strobes.
  for (i = 0; i < 4; i++) {
    int lx = 40 + i * 80;
    int col = ((tick / 6 + i) & 1) ? 210 : 80;
    box(lx - 4, 0, 8, 4, col, col / 2 + 60, 70);
    tri(lx - 1, 4, lx + 1, 4, lx + (i & 1 ? 22 : -22), 128,
        col, 60, 90);
  }
  box(0, 0, W, H, 6, 8, 16);
  // Deux boxeurs face a face sur le ring.
  draw_figure(108, 144, 66, selected, 1, 0, 0, 0, 0, 0, 0);
  draw_figure(212, 144, 66, oppIdx, -1, 0, 0, 0, 0, 0, 0);
  box(80, 10, 160, 18, 8, 10, 18);
  box(80, 10, 160, 1, 226, 170, 86);
  box(80, 27, 160, 1, 226, 170, 86);
  txtc(160, 14, "VIRTIX STUDIO CODING PRESENTE", 248, 228, 170, 1);
  txtc(160, 38, "BRUTAL FIGHTER", 250, 225, 160, 3);
  txtc(160, 62, "CINEMATIQUE D'ENTREE", 200, 206, 220, 1);
  // Cartouche des noms.
  box(10, 154, 118, 20, 10, 14, 24);
  box(10, 154, 118, 1, 226, 170, 86);
  txtc(69, 160, NAMES[selected], 248, 236, 200, 1);
  box(192, 154, 118, 20, 10, 14, 24);
  box(192, 154, 118, 1, 226, 170, 86);
  txtc(251, 160, NAMES[oppIdx], 248, 236, 200, 1);
  txtc(160, 160, "VS", 255, 220, 120, 2);
  txtc(160, 128, "NIVEAU : ", 200, 206, 220, 1);
  txtc(210, 128, LEVELS[levelSel], 250, 220, 130, 1);
  if (t > 24 && (tick / 10) & 1) txtc(160, 174, "A : PASSER", 190, 196, 208, 1);
}
static void draw_title(void) {
  draw_stage();
  draw_ring_front();
  txt(36, 26, "BRUTAL FIGHTER", 70, 22, 26, 3);
  txt(34, 24, "BRUTAL FIGHTER", 250, 225, 155, 3);
  txtc(160, 55, "BOXE ARCADE EN PERSPECTIVE - JEU GPX", 205, 210, 225, 1);
  panel(74, 72, 172, 86);
  {
    static const char* ITEMS[3] = {"COMBATTRE", "COMMANDES", "FICHE DU JEU"};
    int i;
    for (i = 0; i < 3; i++) {
      int y = 80 + i * 23;
      if (i == menuSel) {
        box(86, y, 148, 19, 226, 170, 86);
        txtc(160, y + 6, ITEMS[i], 24, 18, 12, 1);
      } else {
        txtc(160, y + 6, ITEMS[i], 230, 232, 238, 1);
      }
    }
  }
  box(0, 160, W, 20, 8, 10, 18);
  box(0, 160, W, 1, 226, 170, 86);
  txtc(160, 163, "AUTEUR : VIRTIX STUDIO CODING", 230, 220, 195, 1);
  txt(12, 172, "RECORD", 170, 180, 200, 1);
  gpx_num(50, 172, (u32)sv.best, 255, 225, 130, 1);
  txt(92, 172, "SERIE", 170, 180, 200, 1);
  gpx_num(128, 172, (u32)sv.streak, 255, 225, 130, 1);
  txt(238, 172, "A : VALIDER", 235, 230, 215, 1);
}
static void draw_help(void) {
  static const char* LINES[11] = {
    "JOYSTICK / FLECHES : DEPLACER",
    "A  (OU ESPACE) : JAB RAPIDE",
    "B  (OU ENTRER) : DIRECT LOURD",
    "Z  (OU E)      : GARDE",
    "Z JAUGE PLEINE : ATTAQUE SPECIALE",
    "LA JAUGE MONTE EN FRAPPANT",
    "3 ROUNDS DE 45 SECONDES",
    "K.O. OU DECISION AUX POINTS",
    "PREMIER A 2 ROUNDS GAGNES",
    "SAUVEGARDE AUTOMATIQUE PAR ROUND",
    "A / B : RETOUR"
  };
  int i;
  shakeX = 0;
  draw_stage();
  draw_ring_front();
  panel(16, 12, 288, 156);
  txtc(160, 20, "COMMANDES", 248, 225, 155, 2);
  for (i = 0; i < 11; i++) {
    txtc(160, 42 + i * 11, LINES[i], i == 10 ? 240 : 215, i == 10 ? 190 : 220,
         i == 10 ? 120 : 230, 1);
  }
}
static void draw_info(void) {
  static const char* LINES[10] = {
    "GENRE : BOXE ARCADE EN PERSPECTIVE",
    "AUTEUR : VIRTIX STUDIO CODING",
    "FORMAT : GPXG / XV / ZIP",
    "5 COMBATTANTS - 3 ROUNDS",
    "3 NIVEAUX : FACILE, NORMAL, EXPERT",
    "RING, FOULE QUI CRIE, ARBITRE",
    "LUMMIERES, SPECIALS ET CINEMATIQUE",
    "VOIX FRANCAISES ET SOUS-TITRES",
    "RECORD ET SERIE SAUVEGARDES",
    "A / B : RETOUR"
  };
  int i;
  shakeX = 0;
  draw_stage();
  draw_ring_front();
  panel(18, 14, 284, 152);
  txtc(160, 22, "FICHE DU JEU", 248, 225, 155, 2);
  txtc(160, 45, "BRUTAL FIGHTER", 250, 235, 200, 2);
  for (i = 0; i < 8; i++) {
    txtc(160, 62 + i * 10, LINES[i], i == 9 ? 240 : 205, i == 9 ? 190 : 212,
         i == 9 ? 120 : 225, 1);
  }
}
static void draw_select(void) {
  int i, nameW = gpx_text_width(NAMES[selected], 2);
  shakeX = 0;
  draw_stage();
  draw_ring_front();
  panel(12, 12, 296, 156);
  txtc(160, 20, "CHOISIS TON COMBATTANT", 248, 225, 155, 1);
  box(22, 36, 276, 102, 14, 16, 24);
  box(22, 36, 276, 1, 70, 62, 52);
  box(112, 36, 1, 102, 70, 62, 52);
  // Portrait du combattant.
  draw_figure(68, 130, 78, selected, 1, 0, 0, 0, 0, 0, 0);
  tri(28, 82, 38, 75, 38, 89, 226, 170, 86);
  tri(292, 82, 282, 75, 282, 89, 226, 170, 86);
  // Nom, style, special.
  txt(126, 42, NAMES[selected], 250, 235, 200, 2);
  if (nameW > 170) txt(120, 42, NAMES[selected], 250, 235, 200, 2);
  txt(126, 62, "STYLE :", 150, 160, 185, 1);
  txt(176, 62, STYLES[selected], 240, 220, 160, 1);
  txt(126, 74, "SPECIAL :", 150, 160, 185, 1);
  txt(182, 74, SPECIALS[selected], 255, 210, 110, 1);
  // Statistiques.
  txt(126, 90, "VITESSE", 190, 198, 212, 1);
  gpx_bar(184, 91, 96, 5, SPD[selected], 5, 90, 180, 245, 36, 38, 50);
  txt(126, 102, "PUISSANCE", 190, 198, 212, 1);
  gpx_bar(184, 103, 96, 5, POW[selected] - 70, 60, 245, 140, 100, 36, 38, 50);
  txt(126, 114, "DEFENSE", 190, 198, 212, 1);
  gpx_bar(184, 115, 96, 5, DEF[selected] - 70, 60, 130, 230, 140, 36, 38, 50);
  txt(126, 129, "NIVEAU :", 150, 160, 185, 1);
  txt(182, 129, LEVELS[levelSel], 240, 200, 120, 1);
  txt(238, 129, "HAUT/BAS", 130, 140, 160, 1);
  // Pied de panneau.
  if ((tick / 10) & 1) txt(24, 148, "GAUCHE / DROITE", 220, 210, 170, 1);
  txt(24, 158, "A : COMBATTRE   B : RETOUR", 230, 230, 235, 1);
  txt(190, 158, "RECORD", 160, 170, 190, 1);
  gpx_num(232, 158, (u32)sv.best, 255, 225, 130, 1);
  (void)i;
}
static void draw_end(void) {
  int i, title_w;
  const char* title;
  int tr = 250, tg = 225, tb = 155;
  draw_scene(1);
  panel(34, 28, 252, 128);
  if (matchWinner == 1) { title = "VICTOIRE !"; }
  else if (matchWinner == 2) { title = "DEFAITE"; tr = 240; tg = 90; tb = 75; }
  else { title = "MATCH NUL"; tr = 210; tg = 210; tb = 220; }
  title_w = gpx_text_width(title, 3);
  txtc(160, 38, title, tr, tg, tb, 3);
  for (i = 0; i < 3; i++) disc(148 + i * 12, 60, 2, 226, 170, 86);
  txt(52, 70, "COMBATTANT :", 170, 180, 200, 1);
  txt(130, 70, NAMES[selected], 245, 232, 195, 1);
  txt(52, 82, "ADVERSAIRE  :", 170, 180, 200, 1);
  txt(130, 82, NAMES[oppIdx], 245, 232, 195, 1);
  txt(52, 94, "ROUNDS :", 170, 180, 200, 1);
  gpx_num(108, 94, (u32)roundsP, 245, 225, 150, 1);
  txt(118, 94, "-", 200, 200, 210, 1);
  gpx_num(130, 94, (u32)roundsO, 245, 225, 150, 1);
  txt(52, 106, "SERIE :", 170, 180, 200, 1);
  gpx_num(98, 106, (u32)sv.streak, 255, 225, 130, 1);
  txt(130, 106, "RECORD :", 170, 180, 200, 1);
  gpx_num(178, 106, (u32)sv.best, 255, 225, 130, 1);
  txt(52, 118, "COMBATS :", 170, 180, 200, 1);
  gpx_num(106, 118, (u32)sv.fights, 225, 230, 240, 1);
  txt(140, 118, "K.O. :", 170, 180, 200, 1);
  gpx_num(172, 118, (u32)sv.kos, 225, 230, 240, 1);
  if ((tick / 10) & 1) txtc(160, 140, "A : REJOUER   B : MENU", 245, 220, 150, 1);
  (void)title_w;
}

// --------------------------------------------------------------- combat
static void clamp_fighter(struct Fighter* f) {
  f->x = clamp(f->x, -84, 84);
  f->z = clamp(f->z, -84, 84);
}
static void clear_fighter(struct Fighter* f, int x, int z) {
  int i;
  f->x = x; f->z = z; f->hp = 100; f->sp = 0;
  f->atkT = 0; f->atkKind = 0; f->hitDone = 0; f->cd = 0;
  f->guard = 0; f->guardT = 0; f->flash = 0; f->stun = 0; f->down = 0;
  f->aiT = 0; f->aiMX = 0; f->aiMZ = 0; f->walk = 0;
  (void)i;
}
static void reset_round(void) {
  int i;
  clear_fighter(&pl, -26, 38);
  clear_fighter(&op, 26, -32);
  roundT = 45 * 60;
  phase = PH_INTRO;
  phaseT = 0;
  roundWinner = 0;
  specialT = 0;
  specialOwner = 0;
  for (i = 0; i < 28; i++) parts[i].life = 0;
  sfxN = 0;
}
static void choose_opponent(void) {
  do { oppIdx = rnd(5); } while (oppIdx == selected);
}
static void start_match(void) {
  sv.fights++;
  roundNum = 1;
  roundsP = 0;
  roundsO = 0;
  reset_round();
  introLen = 150;
  phaseT = 0;
  state = ST_MATCH;
  subtitle("MESDAMES ET MESSIEURS,", "BIENVENUE A BRUTAL FIGHTER !", 150);
  gpx_voice(19);
  sfx_add(880, 130, 72, 0);
  sfx_add(880, 170, 72, 16);
}
static void begin_cine(void) {
  choose_opponent();
  cineT = 0;
  state = ST_CINE;
  gpx_voice(17);
  sfx_add(520, 120, 62, 0);
  sfx_add(660, 140, 62, 14);
}
static void start_ko(int winner) {
  phase = PH_KO;
  phaseT = 0;
  roundWinner = winner;
  specialT = 0;
  shake = 10;
  flashScreen = 6;
  if (winner == 1) {
    op.hp = 0; op.down = 1; op.atkT = 0; op.atkKind = 0;
    op.guard = 0; op.guardT = 0; sv.kos++;
  } else {
    pl.hp = 0; pl.down = 1; pl.atkT = 0; pl.atkKind = 0;
    pl.guard = 0;
  }
  subtitle("K.O. !", 0, 120);
  gpx_voice(22);
  sfx_add(95, 320, 85, 0);
  sfx_add(70, 420, 80, 10);
  sfx_add(900, 160, 55, 18);
}
static void save_game(void) {
  sv.magic = MAGIC;
  if (sv.best < 0) sv.best = 0;
  if (sv.streak < 0) sv.streak = 0;
  if (sv.fights < 0) sv.fights = 0;
  if (sv.kos < 0) sv.kos = 0;
  gpx_save_write(&sv, (int)sizeof sv);
}

static void end_match(int winner) {
  int newRecord = 0;
  state = ST_END;
  matchWinner = winner;
  matchEndT = 0;
  if (winner == 1) {
    sv.streak++;
    if (sv.streak > sv.best) { sv.best = sv.streak; newRecord = 1; }
    subtitle("BRAVO CHAMPION !", NAMES[selected], 180);
    gpx_voice(23);
    if (newRecord) gpx_voice(26);
    sfx_add(523, 110, 68, 0);
    sfx_add(659, 110, 68, 12);
    sfx_add(784, 130, 70, 24);
    sfx_add(1046, 220, 75, 38);
  } else if (winner == 2) {
    sv.streak = 0;
    subtitle("L'ADVERSAIRE REMPORTE LE COMBAT !", 0, 180);
    gpx_voice(25);
    sfx_add(392, 150, 62, 0);
    sfx_add(330, 160, 62, 15);
    sfx_add(262, 240, 62, 32);
  } else {
    sv.streak = 0;
    subtitle("MATCH NUL !", 0, 180);
    sfx_add(330, 180, 60, 0);
    sfx_add(330, 220, 55, 22);
  }
  save_game();
}
static void finish_round(void) {
  if (roundWinner == 1) roundsP++;
  else if (roundWinner == 2) roundsO++;
  if (roundsP >= 2 || roundsO >= 2 || roundNum >= 3) {
    if (roundsP > roundsO) end_match(1);
    else if (roundsO > roundsP) end_match(2);
    else end_match(0);
    return;
  }
  save_game();  // point de sauvegarde a chaque round
  roundNum++;
  reset_round();
  introLen = 100;
  phaseT = 0;
  subtitle("QUE LE COMBAT COMMENCE !", 0, 100);
  if (roundNum == 1) gpx_voice(19);
  else if (roundNum == 2) gpx_voice(20);
  else gpx_voice(21);
  sfx_add(880, 110, 72, 0);
  sfx_add(880, 150, 72, 14);
}
static void trigger_special(int owner) {
  int tx, ty, dmg;
  flashScreen = 6;
  shake = 9;
  if (owner == 1) {
    pl.sp = 0; pl.atkT = 0; pl.atkKind = 0; pl.guard = 0;
    specialT = 48; specialOwner = 1;
    dmg = 28 * POW[selected] / DEF[oppIdx];
    if (dmg < 8) dmg = 8;
    op.hp -= dmg; if (op.hp < 0) op.hp = 0;
    op.flash = 16; op.stun = 36; op.atkT = 0; op.atkKind = 0;
    op.guard = 0; op.guardT = 0;
    op.x += (op.x >= pl.x ? 1 : -1) * 8;
    clamp_fighter(&op);
    tx = proj_x(op.x, op.z); ty = proj_floor(op.z) - proj_h(op.z) / 2;
    spawn_burst(tx, ty, 14, 255, 225, 120);
    subtitle("ATTAQUE SPECIALE !", SPECIALS[selected], 100);
    gpx_voice(24);
    sfx_add(440, 80, 70, 0);
    sfx_add(660, 80, 72, 5);
    sfx_add(880, 100, 76, 10);
    sfx_add(1180, 160, 80, 16);
  } else {
    op.sp = 0; op.atkT = 0; op.atkKind = 0; op.guard = 0; op.guardT = 0;
    specialT = 48; specialOwner = 2;
    dmg = 25 * POW[oppIdx] / DEF[selected];
    if (dmg < 8) dmg = 8;
    pl.hp -= dmg; if (pl.hp < 0) pl.hp = 0;
    pl.flash = 16; pl.stun = 36; pl.atkT = 0; pl.atkKind = 0; pl.guard = 0;
    pl.x += (pl.x >= op.x ? 1 : -1) * 8;
    clamp_fighter(&pl);
    tx = proj_x(pl.x, pl.z); ty = proj_floor(pl.z) - proj_h(pl.z) / 2;
    spawn_burst(tx, ty, 14, 255, 120, 100);
    subtitle("ATTAQUE SPECIALE !", SPECIALS[oppIdx], 100);
    gpx_voice(24);
    sfx_add(330, 80, 68, 0);
    sfx_add(440, 80, 70, 5);
    sfx_add(550, 100, 72, 10);
    sfx_add(220, 180, 78, 16);
  }
}
static void resolve_player_hit(void) {
  int dx, dz, reach, base, dmg, blocked, tx, ty, push, s;
  if (pl.hitDone) return;
  pl.hitDone = 1;
  dx = op.x - pl.x; dz = op.z - pl.z;
  reach = pl.atkKind == 1 ? 48 : 56;
  if (iabs(dx) > reach || iabs(dz) > 66) return;
  base = pl.atkKind == 1 ? 6 : 12;
  dmg = base * POW[selected] / DEF[oppIdx];
  if (dmg < 1) dmg = 1;
  blocked = op.guard && op.stun <= 0;
  tx = proj_x(op.x, op.z);
  ty = proj_floor(op.z) - proj_h(op.z) / 2;
  if (blocked) {
    dmg /= 4; if (dmg < 1) dmg = 1;
    sfx_add(240, 55, 55, 0);
    spawn_burst(tx, ty, 4, 140, 200, 255);
  } else {
    sfx_add(pl.atkKind == 1 ? 150 : 95, pl.atkKind == 1 ? 55 : 95, 85, 0);
    spawn_burst(tx, ty, pl.atkKind == 1 ? 5 : 9, 255, 215, 120);
    shake = pl.atkKind == 1 ? 3 : 6;
    if (pl.atkKind == 2 || rnd(100) < 18)
      subtitle("QUEL CROCHET DEVASTATEUR !", 0, 90);
  }
  op.hp -= dmg; if (op.hp < 0) op.hp = 0;
  op.flash = 10;
  op.stun = blocked ? 3 : (pl.atkKind == 1 ? 7 : 14);
  if (!blocked) {
    op.atkT = 0; op.atkKind = 0; op.hitDone = 0;
    op.guard = 0; op.guardT = 0;
  }
  push = blocked ? 1 : (pl.atkKind == 1 ? 2 : 4);
  s = isign(dx); if (!s) s = pl.x < op.x ? 1 : -1;
  op.x += s * push; clamp_fighter(&op);
  pl.sp += pl.atkKind == 1 ? 8 : 15; if (pl.sp > 100) pl.sp = 100;
  op.sp += pl.atkKind == 1 ? 4 : 8; if (op.sp > 100) op.sp = 100;
  if (op.hp <= 0) start_ko(1);
}
static void resolve_opp_hit(void) {
  int dx, dz, reach, base, dmg, blocked, tx, ty, push, s;
  if (op.hitDone) return;
  op.hitDone = 1;
  dx = pl.x - op.x; dz = pl.z - op.z;
  reach = op.atkKind == 1 ? 46 : 54;
  if (iabs(dx) > reach || iabs(dz) > 66) return;
  base = op.atkKind == 1 ? 6 : 12;
  dmg = base * POW[oppIdx] / DEF[selected];
  if (dmg < 1) dmg = 1;
  blocked = pl.guard && pl.stun <= 0;
  tx = proj_x(pl.x, pl.z);
  ty = proj_floor(pl.z) - proj_h(pl.z) / 2;
  if (blocked) {
    dmg /= 4; if (dmg < 1) dmg = 1;
    sfx_add(220, 55, 55, 0);
    spawn_burst(tx, ty, 4, 140, 200, 255);
  } else {
    sfx_add(op.atkKind == 1 ? 140 : 85, op.atkKind == 1 ? 55 : 95, 82, 0);
    spawn_burst(tx, ty, op.atkKind == 1 ? 5 : 9, 255, 150, 110);
    shake = op.atkKind == 1 ? 3 : 7;
    if (op.atkKind == 2 || rnd(100) < 16)
      subtitle("L'ADVERSAIRE FRAPPE FORT !", 0, 90);
  }
  pl.hp -= dmg; if (pl.hp < 0) pl.hp = 0;
  pl.flash = 10;
  pl.stun = blocked ? 3 : (op.atkKind == 1 ? 7 : 14);
  if (!blocked) { pl.atkT = 0; pl.atkKind = 0; pl.guard = 0; }
  push = blocked ? 1 : (op.atkKind == 1 ? 2 : 4);
  s = isign(dx); if (!s) s = op.x < pl.x ? 1 : -1;
  pl.x += s * push; clamp_fighter(&pl);
  op.sp += op.atkKind == 1 ? 8 : 15; if (op.sp > 100) op.sp = 100;
  pl.sp += op.atkKind == 1 ? 4 : 8; if (pl.sp > 100) pl.sp = 100;
  if (pl.hp <= 0) start_ko(2);
}
static void start_player_attack(int kind) {
  int dx, dz;
  if (pl.atkT > 0 || pl.cd > 0 || pl.stun > 0) return;
  pl.atkKind = kind;
  pl.atkT = kind == 1 ? 12 : 24;
  pl.hitDone = 0;
  pl.cd = kind == 1 ? 22 : 44;
  pl.guard = 0;
  sfx_add(kind == 1 ? 520 : 340, kind == 1 ? 35 : 65, 34, 0);
  dx = op.x - pl.x; dz = op.z - pl.z;
  if (op.stun <= 0 && op.atkT <= 0 && iabs(dx) < 72 && iabs(dz) < 72 &&
      rnd(100) < 20 + DEF[oppIdx] / 7) {
    op.guard = 1;
    op.guardT = 30;
  }
}
static void start_opp_attack(int kind) {
  op.atkKind = kind;
  op.atkT = kind == 1 ? 12 : 24;
  op.hitDone = 0;
  op.cd = kind == 1 ? 42 : 72;
  op.guard = 0;
  op.guardT = 0;
  sfx_add(kind == 1 ? 300 : 220, kind == 1 ? 35 : 65, 30, 0);
}
static void update_player(struct GpxPad* p, int edgeA, int edgeB, int edgeZ) {
  int mx = p->right - p->left;
  int mz = p->down - p->up;
  if (pl.cd > 0) pl.cd--;
  if (pl.flash > 0) pl.flash--;
  if (pl.stun > 0) { pl.stun--; pl.guard = 0; }
  if (pl.atkT > 0) {
    pl.atkT--;
    if (!pl.hitDone && pl.atkT == (pl.atkKind == 1 ? 8 : 14)) {
      resolve_player_hit();
      if (phase != PH_FIGHT) return;
    }
    if (pl.atkT == 0) { pl.atkKind = 0; pl.hitDone = 0; }
  }
  if (pl.stun <= 0 && pl.atkT <= 0 && edgeZ && pl.sp >= 100) {
    int dx = op.x - pl.x, dz = op.z - pl.z;
    if (iabs(dx) < 78 && iabs(dz) < 82) {
      trigger_special(1);
      return;
    }
    subtitle("TROP LOIN POUR LE SPECIAL !", 0, 70);
    sfx_add(160, 90, 42, 0);
  }
  pl.guard = (p->bomb && pl.stun <= 0 && pl.atkT <= 0) ? 1 : 0;
  if (pl.stun <= 0 && pl.atkT <= 0) {
    if (!pl.guard && pl.cd <= 0) {
      if (p->fire) start_player_attack(1);
      else if (edgeB) start_player_attack(2);
    }
    if (pl.atkT <= 0) {
      int spd = SPD[selected];
      if (pl.guard) spd = (spd + 1) / 2;
      if (mx || mz) {
        pl.x += mx * spd;
        pl.z += mz * spd;
        pl.walk++;
      } else pl.walk = 0;
      clamp_fighter(&pl);
    }
  }
}
static void update_opponent(void) {
  int dx, dz, adx, adz, spd;
  if (op.cd > 0) op.cd--;
  if (op.flash > 0) op.flash--;
  if (op.guardT > 0) { op.guardT--; if (op.guardT == 0) op.guard = 0; }
  if (op.stun > 0) { op.stun--; op.guard = 0; op.walk = 0; return; }
  if (op.atkT > 0) {
    op.atkT--;
    if (!op.hitDone && op.atkT == (op.atkKind == 1 ? 8 : 14)) {
      resolve_opp_hit();
      if (phase != PH_FIGHT) return;
    }
    if (op.atkT == 0) { op.atkKind = 0; op.hitDone = 0; }
    return;
  }
  dx = pl.x - op.x; dz = pl.z - op.z;
  adx = iabs(dx); adz = iabs(dz);
  if (op.aiT > 0) op.aiT--;
  if (op.aiT <= 0) {
    op.aiT = 22 + rnd(34) - levelSel * 4;
    if (op.aiT < 12) op.aiT = 12;
    if (adx > 36 || adz > 40) {
      op.aiMX = isign(dx); op.aiMZ = isign(dz);
      if (rnd(100) < 30) op.aiMX = rnd(2) ? 1 : -1;
    } else {
      op.aiMX = rnd(100) < 45 ? -isign(dx) : 0;
      op.aiMZ = rnd(100) < 35 ? -isign(dz) : 0;
      if (rnd(100) < 20) op.aiMX = -isign(dx);
    }
  }
  if (op.aiMX || op.aiMZ) {
    spd = SPD[oppIdx];
    if (op.guard) spd = (spd + 1) / 2;
    op.x += op.aiMX * spd;
    op.z += op.aiMZ * spd;
    op.walk++;
  } else op.walk = 0;
  clamp_fighter(&op);
  dx = pl.x - op.x; dz = pl.z - op.z;
  adx = iabs(dx); adz = iabs(dz);
  if (op.cd <= 0 && !op.guard && adx < 48 && adz < 64) {
    if (op.sp >= 100 && rnd(100) < 75) {
      trigger_special(2);
      return;
    }
    if (rnd(100) < 18 + roundNum * 3 + levelSel * 8) {
      start_opp_attack(rnd(100) < 30 ? 2 : 1);
    }
  }
}
static void update_match(struct GpxPad* p, int edgeA, int edgeB, int edgeZ) {
  int dur;
  if (specialT > 0) {
    specialT--;
    if (specialT == 0) {
      if (pl.hp <= 0) start_ko(2);
      else if (op.hp <= 0) start_ko(1);
    }
    return;
  }
  if (phase == PH_INTRO) {
    phaseT++;
    if (phaseT >= introLen) {
      phase = PH_FIGHT;
      phaseT = 0;
      roundT = 45 * 60;
      gpx_voice(18);
      sfx_add(990, 110, 70, 0);
    }
    return;
  }
  if (phase == PH_FIGHT) {
    if (roundT > 0) roundT--;
    if (roundT <= 0) {
      phase = PH_ROUND;
      phaseT = 0;
      if (pl.hp > op.hp) {
        roundWinner = 1;
        subtitle("ROUND TERMINE !", NAMES[selected], 90);
      } else if (op.hp > pl.hp) {
        roundWinner = 2;
        subtitle("ROUND TERMINE !", NAMES[oppIdx], 90);
      } else {
        roundWinner = 0;
        subtitle("ROUND TERMINE !", "EGALITE !", 90);
      }
      sfx_add(600, 170, 68, 0);
      return;
    }
    if (roundT % 360 == 0) {
      subtitle("LA FOULE CRIE !", "ALLEZ ! ALLEZ !", 55);
      sfx_add(300, 75, 34, 0);
      sfx_add(380, 75, 30, 7);
      sfx_add(250, 90, 30, 14);
    }
    update_player(p, edgeA, edgeB, edgeZ);
    if (phase != PH_FIGHT || specialT > 0) return;
    update_opponent();
    return;
  }
  if (phase == PH_KO || phase == PH_ROUND) {
    phaseT++;
    dur = phase == PH_KO ? 120 : 90;
    if (phaseT >= dur) finish_round();
  }
}

// --------------------------------------------------------------- boucle
void _start(void) {
  struct GpxPad p;
  int edgeA, edgeB, edgeZ, edgeL, edgeR, edgeU, edgeD;
  init_crowd();
  sv.magic = 0;
  if (gpx_save_load(&sv, (int)sizeof sv) != (int)sizeof sv || sv.magic != MAGIC) {
    sv.magic = MAGIC;
    sv.streak = 0;
    sv.best = 0;
    sv.fights = 0;
    sv.kos = 0;
  }
  if (sv.streak < 0) sv.streak = 0;
  if (sv.best < 0) sv.best = 0;
  if (sv.fights < 0) sv.fights = 0;
  if (sv.kos < 0) sv.kos = 0;
  prevA = prevB = prevZ = prevL = prevR = prevU = prevD = 0;
  menuSel = 0;
  selected = 0;
  oppIdx = 1;
  state = ST_TITLE;
  for (;;) {
    gpx_read_pad(&p);
    edgeA = p.fire && !prevA;
    edgeB = p.dash && !prevB;
    edgeZ = p.bomb && !prevZ;
    edgeL = p.left && !prevL;
    edgeR = p.right && !prevR;
    edgeU = p.up && !prevU;
    edgeD = p.down && !prevD;
    prevA = p.fire; prevB = p.dash; prevZ = p.bomb;
    prevL = p.left; prevR = p.right; prevU = p.up; prevD = p.down;
    tick++;
    if (subT > 0) subT--;
    if (shake > 0) shake--;
    if (flashScreen > 0) flashScreen--;
    shakeX = shake > 0 ? ((tick & 1) ? 2 : -2) : 0;
    parts_update();
    sfx_update();

    if (state == ST_TITLE) {
      shakeX = 0;
      if (edgeU) { menuSel = (menuSel + 2) % 3; sfx_add(700, 24, 38, 0); }
      if (edgeD) { menuSel = (menuSel + 1) % 3; sfx_add(700, 24, 38, 0); }
      if (edgeA) {
        sfx_add(900, 55, 52, 0);
        if (menuSel == 0) state = ST_SELECT;
        else if (menuSel == 1) state = ST_HELP;
        else state = ST_INFO;
      }
      draw_title();
    } else if (state == ST_HELP) {
      if (edgeA || edgeB) { state = ST_TITLE; sfx_add(600, 35, 42, 0); }
      draw_help();
    } else if (state == ST_INFO) {
      if (edgeA || edgeB) { state = ST_TITLE; sfx_add(600, 35, 42, 0); }
      draw_info();
    } else if (state == ST_SELECT) {
      if (edgeL) { selected = (selected + 4) % 5; sfx_add(720, 24, 38, 0); }
      if (edgeR) { selected = (selected + 1) % 5; sfx_add(720, 24, 38, 0); }
      if (edgeU) { levelSel = (levelSel + 2) % 3; sfx_add(760, 24, 38, 0); }
      if (edgeD) { levelSel = (levelSel + 1) % 3; sfx_add(760, 24, 38, 0); }
      if (edgeA) {
        sfx_add(950, 60, 58, 0);
        begin_cine();
      } else if (edgeB) {
        state = ST_TITLE;
        sfx_add(520, 35, 42, 0);
      }
      if (state == ST_SELECT) draw_select();
      else if (state == ST_CINE) draw_cine();
    } else if (state == ST_CINE) {
      cineT++;
      if ((edgeA && cineT > 24) || cineT > 190) {
        sfx_add(900, 50, 55, 0);
        start_match();
      }
      if (state == ST_CINE) draw_cine();
      else {
        draw_scene(1);
        draw_hud();
        draw_match_banner();
        draw_subtitle();
      }
    } else if (state == ST_MATCH) {
      update_match(&p, edgeA, edgeB, edgeZ);
      if (state == ST_MATCH) {
        draw_scene(1);
        draw_hud();
        draw_match_banner();
        if (specialT > 30) {
          if ((tick / 4) & 1) txtc(160, 86, "ATTAQUE SPECIALE !", 255, 240, 170, 2);
          txtc(160, 104, specialOwner == 1 ? SPECIALS[selected] : SPECIALS[oppIdx],
               255, 220, 120, 1);
        }
        draw_subtitle();
        if (flashScreen > 2) {
          box(0, 0, W, 2, 255, 250, 220);
          box(0, H - 2, W, 2, 255, 250, 220);
          box(0, 0, 2, H, 255, 250, 220);
          box(W - 2, 0, 2, H, 255, 250, 220);
        }
      } else draw_end();
    } else if (state == ST_END) {
      matchEndT++;
      if (edgeA) {
        sfx_add(900, 55, 52, 0);
        begin_cine();
      } else if (edgeB) {
        state = ST_TITLE;
        menuSel = 0;
        subT = 0;
        sfx_add(520, 35, 42, 0);
      }
      if (state == ST_END) draw_end();
      else if (state == ST_CINE) draw_cine();
      else {
        draw_scene(1);
        draw_hud();
        draw_match_banner();
        draw_subtitle();
      }
    }
    gpx_frame();
  }
}
