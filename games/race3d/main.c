// RACE 3D GPX : course pseudo-3D en perspective pour la VM GPX 320x180.
// Adaptation jouable en C du gameplay de race3d.hpp (route, virages, adversaires,
// nitro, frein, chrono) avec menus, sous-titres et sauvegarde du record.
#include "gpxlib.h"

#define W 320
#define H 180
#define HOR 62
#define HF 11000
#define FX 22
#define RX 900
#define STEP 50
#define KMAX 75
#define NEAR 90
#define LAPS 3
#define LAPLEN 36000
#define STARTZ 1000
#define MAGIC 0x52433344

static const int SINT[360] = {
  0, 17, 35, 52, 70, 87, 105, 122, 139, 156, 174, 191,
  208, 225, 242, 259, 276, 292, 309, 326, 342, 358, 375, 391,
  407, 423, 438, 454, 469, 485, 500, 515, 530, 545, 559, 574,
  588, 602, 616, 629, 643, 656, 669, 682, 695, 707, 719, 731,
  743, 755, 766, 777, 788, 799, 809, 819, 829, 839, 848, 857,
  866, 875, 883, 891, 899, 906, 914, 921, 927, 934, 940, 946,
  951, 956, 961, 966, 970, 974, 978, 982, 985, 988, 990, 993,
  995, 996, 998, 999, 999, 1000, 1000, 1000, 999, 999, 998, 996,
  995, 993, 990, 988, 985, 982, 978, 974, 970, 966, 961, 956,
  951, 946, 940, 934, 927, 921, 914, 906, 899, 891, 883, 875,
  866, 857, 848, 839, 829, 819, 809, 799, 788, 777, 766, 755,
  743, 731, 719, 707, 695, 682, 669, 656, 643, 629, 616, 602,
  588, 574, 559, 545, 530, 515, 500, 485, 469, 454, 438, 423,
  407, 391, 375, 358, 342, 326, 309, 292, 276, 259, 242, 225,
  208, 191, 174, 156, 139, 122, 105, 87, 70, 52, 35, 17,
  0, -17, -35, -52, -70, -87, -105, -122, -139, -156, -174, -191,
  -208, -225, -242, -259, -276, -292, -309, -326, -342, -358, -375, -391,
  -407, -423, -438, -454, -469, -485, -500, -515, -530, -545, -559, -574,
  -588, -602, -616, -629, -643, -656, -669, -682, -695, -707, -719, -731,
  -743, -755, -766, -777, -788, -799, -809, -819, -829, -839, -848, -857,
  -866, -875, -883, -891, -899, -906, -914, -921, -927, -934, -940, -946,
  -951, -956, -961, -966, -970, -974, -978, -982, -985, -988, -990, -993,
  -995, -996, -998, -999, -999, -1000, -1000, -1000, -999, -999, -998, -996,
  -995, -993, -990, -988, -985, -982, -978, -974, -970, -966, -961, -956,
  -951, -946, -940, -934, -927, -921, -914, -906, -899, -891, -883, -875,
  -866, -857, -848, -839, -829, -819, -809, -799, -788, -777, -766, -755,
  -743, -731, -719, -707, -695, -682, -669, -656, -643, -629, -616, -602,
  -588, -574, -559, -545, -530, -515, -500, -485, -469, -454, -438, -423,
  -407, -391, -375, -358, -342, -326, -309, -292, -276, -259, -242, -225,
  -208, -191, -174, -156, -139, -122, -105, -87, -70, -52, -35, -17,
};
static int isin(int deg) {
  deg %= 360;
  if (deg < 0) deg += 360;
  return SINT[deg];
}
static int iabs(int v) { return v < 0 ? -v : v; }
static int clamp(int v, int a, int b) { return v < a ? a : (v > b ? b : v); }
static int mini(int a, int b) { return a < b ? a : b; }

static int center(int z) {
  int a = (z * 360) / 5200;
  int b = (z * 360) / 1900 + 130;
  return (850 * isin(a) + 420 * isin(b)) / 1000;
}

static inline void bf_sound(int hz, int ms, int vol) {
  register int v0 asm("$2") = 30;
  register int a0 asm("$4") = hz, a1 asm("$5") = ms, a2 asm("$6") = vol;
  asm volatile("syscall" : "+r"(v0) : "r"(a0), "r"(a1), "r"(a2)
               : "$8","$9","$10","$11","$12","$13","$14","$15","$24","$25","memory");
}
struct Sfx { int hz, ms, vol, delay; };
static struct Sfx sfxq[8];
static int sfxN;
static void sfx_add(int hz, int ms, int vol, int delay) {
  if (sfxN >= 8) return;
  sfxq[sfxN].hz = hz; sfxq[sfxN].ms = ms; sfxq[sfxN].vol = vol; sfxq[sfxN].delay = delay;
  sfxN++;
}
static void sfx_update(void) {
  int i;
  if (sfxN <= 0) return;
  if (sfxq[0].delay > 0) { sfxq[0].delay--; return; }
  bf_sound(sfxq[0].hz, sfxq[0].ms, sfxq[0].vol);
  for (i = 0; i + 1 < sfxN; i++) sfxq[i] = sfxq[i + 1];
  sfxN--;
}

static void quad(int x1, int y1, int x2, int y2, int x3, int y3, int x4, int y4,
                 int r, int g, int b) {
  gpx_color(r, g, b);
  gpx_tri(x1, y1, x2, y2, x3, y3);
  gpx_tri(x1, y1, x3, y3, x4, y4);
}

// --------------------------------------------------------------- etat
enum { ST_TITLE, ST_HELP, ST_INFO, ST_RACE, ST_FINISH };
struct Save { int magic, bestFrames, bestLap, races, wins; };
static struct Save sv;
static int state, menuSel, tick;
static int pZ, pX, spd, steer, nitro, lap, raceTime, lapStart, bestLapRun;
static int startZ, lapTarget, shake, crashCd, offT, newRecord, finished;
static int camZ, camX, boosting;
static int msgT;
static char msg1[32], msg2[32];
static int prevA, prevB, prevZ, prevL, prevR, prevU, prevD;
static u32 rng = 20261231u;
struct Opp { int z, x, spd, col; };
static struct Opp opp[6];
static int oppOrder[6];

static void copy_msg(char* d, const char* s) {
  int i = 0;
  while (s[i] && i < 31) { d[i] = s[i]; i++; }
  d[i] = 0;
}
static void subtitle(const char* a, const char* b, int t) {
  copy_msg(msg1, a ? a : "");
  copy_msg(msg2, b ? b : "");
  msgT = t;
}
static void fmt_time(int frames, char* o) {
  int sec, m, s, t;
  if (frames < 0) frames = 0;
  sec = frames / 60;
  m = sec / 60; s = sec % 60;
  t = (frames % 60) / 6;
  o[0] = '0' + m / 10; o[1] = '0' + m % 10; o[2] = ':';
  o[3] = '0' + s / 10; o[4] = '0' + s % 10; o[5] = '.';
  o[6] = '0' + t; o[7] = 0;
}
static void save_write(void) {
  sv.magic = MAGIC;
  if (sv.bestFrames < 0) sv.bestFrames = 0;
  if (sv.bestLap < 0) sv.bestLap = 0;
  if (sv.races < 0) sv.races = 0;
  if (sv.wins < 0) sv.wins = 0;
  gpx_save_write(&sv, (int)sizeof sv);
}
static void load_save(void) {
  sv.magic = 0;
  if (gpx_save_load(&sv, (int)sizeof sv) != (int)sizeof sv || sv.magic != MAGIC) {
    sv.magic = MAGIC; sv.bestFrames = 0; sv.bestLap = 0; sv.races = 0; sv.wins = 0;
  }
  if (sv.bestFrames < 0) sv.bestFrames = 0;
  if (sv.bestLap < 0) sv.bestLap = 0;
  if (sv.races < 0) sv.races = 0;
  if (sv.wins < 0) sv.wins = 0;
}

// --------------------------------------------------------------- decor
static void draw_sky(int t) {
  int i, y, h, x;
  // Ciel degrade.
  for (i = 0; i < 8; i++) {
    gpx_box(0, i * 8, W, 8, 18 + i * 5, 34 + i * 8, 70 + i * 11);
  }
  // Soleil.
  gpx_color(255, 214, 130);
  gpx_circle(248, 36, 16);
  gpx_box(232, 36, 33, 8, 255, 224, 154);
  // Nuages lents.
  for (i = 0; i < 4; i++) {
    x = ((i * 97 + t / (5 + i)) % 380) - 30;
    y = 12 + i * 9;
    gpx_box(x, y, 30 + i * 4, 3, 122, 140, 166);
    gpx_box(x + 6, y - 3, 18 + i * 2, 3, 138, 154, 178);
  }
  // Montagnes lointaines.
  gpx_color(52, 72, 104);
  gpx_box(0, HOR - 12, W, 14, 52, 72, 104);
  for (i = 0; i < 9; i++) {
    int px = i * 46 - 18 + ((t / 40) % 46);
    int hh = 16 + ((i * 7) % 15);
    gpx_tri(px, HOR, px + 26, HOR - hh, px + 52, HOR);
  }
  // Ligne d'horizon et sol.
  gpx_box(0, HOR, W, H - HOR, 44, 92, 48);
  gpx_box(0, HOR, W, 2, 68, 122, 64);
  (void)h;
}

static void draw_tree(int x, int y, int size, int seed) {
  int th = size;
  int tw;
  if (th < 3) return;
  tw = th / 8; if (tw < 1) tw = 1;
  gpx_box(x - tw / 2, y - th / 3, tw + 1, th / 3, 78, 50, 30);
  if (seed & 1) {
    gpx_color(30, 92, 44);
    gpx_tri(x - th / 2, y - th / 3, x, y - th, x + th / 2, y - th / 3);
    gpx_color(40, 112, 52);
    gpx_tri(x - th / 3, y - th / 2, x, y - th * 4 / 5, x + th / 3, y - th / 2);
  } else {
    gpx_color(28, 84, 54);
    gpx_circle(x, y - th / 2, th / 3);
    gpx_color(44, 116, 64);
    gpx_circle(x - th / 10, y - th * 3 / 5, th / 4);
  }
}

static void draw_track(int cam, int camx, int t) {
  int baseIdx = (cam + NEAR) / STEP;
  int k, s, zN, zF, dN, dF, yN, yF;
  int cn, cf, sn, sf, wn, wf, rn, rf;
  int xn, xf, sN, sF;
  camx += ((t & 1) ? shake * 3 : -shake * 3);
  // Sol uniforme sous l'horizon.
  gpx_box(0, HOR, W, H - HOR, 44, 92, 48);
  for (k = KMAX; k >= 0; --k) {
    int sid, hsh;
    s = baseIdx + k;
    zN = s * STEP;
    zF = zN + STEP;
    dN = zN - cam;
    dF = zF - cam;
    if (dN < 40) continue;
    yN = HOR + HF / dN;
    yF = HOR + HF / dF;
    if (yF >= H) continue;
    if (yN > H + 4) yN = H + 4;
    sid = s;
    // Herbe alternee.
    if (sid & 1) gpx_box(0, yF, W, yN - yF + 1, 46, 100, 50);
    else gpx_box(0, yF, W, yN - yF + 1, 40, 88, 44);
    cn = center(zN) - camx;
    cf = center(zF) - camx;
    sn = 160 + (cn * FX) / dN;
    sf = 160 + (cf * FX) / dF;
    wn = (RX * FX) / dN;
    wf = (RX * FX) / dF;
    // Bordures rouge/blanc.
    rn = ((RX + 130) * FX) / dN;
    rf = ((RX + 130) * FX) / dF;
    if (sid & 1) quad(sn - rn, yN, sn - wn, yN, sf - wf, yF, sf - rf, yF, 214, 52, 46);
    else quad(sn - rn, yN, sn - wn, yN, sf - wf, yF, sf - rf, yF, 238, 238, 232);
    if (sid & 1) quad(sn + wn, yN, sn + rn, yN, sf + rf, yF, sf + wf, yF, 214, 52, 46);
    else quad(sn + wn, yN, sn + rn, yN, sf + rf, yF, sf + wf, yF, 238, 238, 232);
    // Chaussee.
    if (sid & 1) quad(sn - wn, yN, sn + wn, yN, sf + wf, yF, sf - wf, yF, 58, 60, 68);
    else quad(sn - wn, yN, sn + wn, yN, sf + wf, yF, sf - wf, yF, 66, 68, 76);
    // Ligne centrale discontinue.
    if ((sid & 3) < 2) {
      int ln = (22 * FX) / dN; if (ln < 1) ln = 1;
      int lf = (22 * FX) / dF; if (lf < 1) lf = 1;
      quad(sn - ln, yN, sn + ln, yN, sf + lf, yF, sf - lf, yF, 232, 228, 190);
    }
    // Arbres sur les bas-cotes.
    hsh = (int)((unsigned int)(sid * 2654435761u) >> 16);
    if ((hsh & 7) == 0 && dN < 2400) {
      int side = (hsh & 16) ? 1 : -1;
      int off = RX + 170 + ((hsh >> 5) & 255);
      int zt = zN + STEP / 2;
      int dt = zt - cam;
      int xt, yt, sz;
      if (dt > 50) {
        xt = 160 + ((center(zt) + side * off - camx) * FX) / dt;
        yt = HOR + HF / dt;
        sz = (600 + ((hsh >> 12) & 255)) * FX / dt;
        if (sz > 70) sz = 70;
        if (xt > -20 && xt < W + 20) draw_tree(xt, yt, sz, hsh >> 3);
      }
    }
  }
}

static void draw_car(int x, int y, int w, int h, int r, int g, int b, int steerTilt) {
  int hw = w / 2;
  if (w < 3) w = 3;
  if (h < 2) h = 2;
  // Ombre.
  gpx_box(x - hw - 1, y - 1, w + 2, 2, 18, 24, 20);
  // Roues.
  gpx_box(x - hw, y - h / 4, w / 5, h / 4 + 1, 18, 18, 22);
  gpx_box(x + hw - w / 5, y - h / 4, w / 5, h / 4 + 1, 18, 18, 22);
  // Carrosserie arriere.
  gpx_box(x - hw + w / 10, y - h * 3 / 4, w - w / 5, h * 3 / 4, r, g, b);
  gpx_box(x - hw + w / 5, y - h, w - w * 2 / 5 + steerTilt / 4, h / 3, r * 2 / 3, g * 2 / 3, b * 2 / 3);
  // Vitre arriere.
  gpx_box(x - hw / 2 + steerTilt / 3, y - h * 7 / 8, hw, h / 5, 28, 38, 52);
  // Feux arriere.
  gpx_box(x - hw + w / 8, y - h / 2, w / 5, h / 8, 240, 70, 50);
  gpx_box(x + hw - w / 8 - w / 5, y - h / 2, w / 5, h / 8, 240, 70, 50);
  // Plaque.
  gpx_box(x - w / 8, y - h / 3, w / 4, h / 8, 225, 225, 205);
}

static void draw_opponents(int cam, int camx, int playerX) {
  int i, j;
  static const int cols[6][3] = {
    {38, 108, 222}, {230, 230, 230}, {238, 190, 44},
    {34, 34, 40}, {42, 158, 92}, {188, 94, 34}
  };
  for (i = 0; i < 6; i++) oppOrder[i] = i;
  for (i = 0; i < 6; i++)
    for (j = i + 1; j < 6; j++)
      if (opp[oppOrder[j]].z < opp[oppOrder[i]].z) {
        int tmp = oppOrder[i]; oppOrder[i] = oppOrder[j]; oppOrder[j] = tmp;
      }
  for (i = 0; i < 6; i++) {
    int id = oppOrder[i];
    int z = opp[id].z;
    int d = z - cam;
    int x, y, w, h;
    if (d < 70 || d > KMAX * STEP) continue;
    x = 160 + ((center(z) + opp[id].x - camx) * FX) / d;
    y = HOR + HF / d;
    if (y > H + 20) continue;
    w = (390 * FX) / d;
    if (w < 4) w = 4;
    if (w > 120) w = 120;
    h = w * 2 / 3;
    if (h < 2) h = 2;
    draw_car(x, y, w, h, cols[opp[id].col][0], cols[opp[id].col][1], cols[opp[id].col][2], 0);
  }
  (void)playerX;
}

static void draw_player(int x, int y, int r, int g, int b, int st, int boost) {
  int w = 56, h = 34;
  if (boost) {
    int fl = (tick & 1) ? 3 : 1;
    gpx_color(90, 190, 255);
    gpx_tri(x - 14, y + 2, x - 5, y + 4, x - 10, y + 6 + fl * 2);
    gpx_tri(x + 14, y + 2, x + 5, y + 4, x + 10, y + 6 + fl * 2);
    gpx_color(255, 230, 120);
    gpx_box(x - 12, y + 4, 7, 4 + fl, 255, 230, 120);
    gpx_box(x + 5, y + 4, 7, 4 + fl, 255, 230, 120);
  }
  gpx_box(x - 30, y + 1, 60, 5, 18, 24, 20);
  gpx_box(x - 27, y - 5, 12, 8, 14, 14, 18);
  gpx_box(x + 15, y - 5, 12, 8, 14, 14, 18);
  // Aileron et carrosserie.
  gpx_box(x - 26, y - 14, 52, 9, r, g, b);
  gpx_box(x - 22 + st / 3, y - 30, 44 - st / 4, 18, r, g, b);
  gpx_box(x - 17 + st / 3, y - 26, 34, 10, 28, 38, 54);
  gpx_box(x - 14, y - 12, 28, 3, r / 2, g / 2, b / 2);
  gpx_box(x - 24, y - 8, 9, 4, 246, 68, 52);
  gpx_box(x + 15, y - 8, 9, 4, 246, 68, 52);
  gpx_box(x - 7, y - 5, 14, 4, 232, 232, 210);
  gpx_box(x - 8 + st / 2, y - 33, 16, 3, 150, 20, 22);
  (void)w; (void)h;
}

static void draw_hud(void) {
  char b[32];
  gpx_box(6, 5, 92, 32, 12, 16, 22);
  gpx_box(6, 5, 92, 1, 226, 170, 86);
  b[0] = 'T'; b[1] = 'O'; b[2] = 'U'; b[3] = 'R'; b[4] = ' ';
  b[5] = '0' + lap; b[6] = '/'; b[7] = '0' + LAPS; b[8] = 0;
  gpx_text(12, 9, b, 240, 240, 240, 1);
  b[0] = 'T'; b[1] = 'E'; b[2] = 'M'; b[3] = 'P'; b[4] = 'S'; b[5] = ' '; b[6] = 0;
  fmt_time(raceTime, b + 6);
  gpx_text(12, 21, b, 240, 220, 150, 1);
  gpx_text(12, 30, "RECORD", 160, 170, 184, 1);
  if (sv.bestFrames > 0) {
    fmt_time(sv.bestFrames, b);
    gpx_text(58, 30, b, 160, 170, 184, 1);
  }

  // Vitesse.
  gpx_box(224, 6, 90, 34, 12, 16, 22);
  gpx_box(224, 6, 90, 1, 226, 170, 86);
  gpx_num(230, 13, (u32)((spd * 4) / 16), 255, 255, 255, 2);
  gpx_text(294, 23, "KM/H", 160, 170, 184, 1);
  gpx_box(230, 32, 78, 3, 44, 50, 58);
  gpx_bar(230, 32, 78, 3, spd, 1400, 226, 170, 86, 44, 50, 58);

  // Jauge nitro.
  gpx_box(8, H - 15, 116, 10, 12, 16, 22);
  gpx_bar(11, H - 12, 110, 4, nitro, 1000, 80, 190, 255, 40, 48, 58);
  gpx_text(130, H - 15, "NITRO", 120, 190, 240, 1);

  if (sv.bestLap > 0 || bestLapRun > 0) {
    int best = sv.bestLap;
    if (bestLapRun > 0 && (best == 0 || bestLapRun < best)) best = bestLapRun;
    fmt_time(best, b);
    gpx_text(250, H - 15, "MEILLEUR TOUR", 150, 160, 174, 1);
    gpx_text(282, H - 8, b, 235, 235, 235, 1);
  }
}

static void draw_message(void) {
  int w;
  if (msgT <= 0) return;
  w = gpx_text_width(msg1, 2);
  gpx_box(160 - w / 2 - 6, 78, w + 12, 22, 12, 16, 22);
  gpx_text_center(160, 84, msg1, 255, 230, 150, 2);
  if (msg2[0]) gpx_text_center(160, 104, msg2, 240, 240, 240, 1);
}

static void draw_race(void) {
  char b[32];
  draw_sky(tick);
  draw_track(camZ, camX, tick);
  draw_opponents(camZ, camX, pX);
  {
    int px = 160 + (pX * FX) / 250;
    draw_player(px, 170, 188, 18, 22, steer * 2, boosting);
  }
  draw_hud();
  draw_message();
  if (finished) b[0] = 0;
}

// --------------------------------------------------------------- ecrans
static void draw_panel(int x, int y, int w, int h) {
  gpx_box(x + 3, y + 3, w, h, 6, 8, 12);
  gpx_box(x, y, w, h, 14, 18, 24);
  gpx_box(x, y, w, 2, 226, 170, 86);
  gpx_box(x, y + h - 1, w, 1, 46, 52, 60);
}

static void draw_title(void) {
  int i;
  static const char* items[3] = {"COURSE", "COMMANDES", "FICHE DU JEU"};
  char b[32];
  draw_sky(tick);
  draw_track(camZ, camX, tick);
  camZ += 16;
  gpx_box(0, 0, W, 9, 8, 10, 14);
  gpx_box(0, 9, W, 66, 10, 14, 20);
  gpx_box(0, 75, W, 2, 226, 170, 86);
  gpx_text_center(160, 16, "RACE 3D", 255, 240, 200, 5);
  gpx_text_center(160, 54, "GPX RACING  -  VIRTIX STUDIO CODING", 170, 184, 200, 1);
  draw_panel(64, 86, 192, 72);
  for (i = 0; i < 3; i++) {
    int y = 94 + i * 20;
    if (i == menuSel) {
      gpx_box(72, y - 3, 176, 17, 226, 170, 86);
      gpx_text_center(160, y, items[i], 22, 18, 12, 2);
      gpx_text(78, y + 1, ">", 22, 18, 12, 2);
    } else {
      gpx_text_center(160, y, items[i], 232, 236, 242, 2);
    }
  }
  if (sv.bestFrames > 0) {
    fmt_time(sv.bestFrames, b);
    gpx_text(12, 164, "RECORD", 170, 180, 194, 1);
    gpx_text(54, 164, b, 240, 230, 180, 1);
  }
  gpx_text_center(160, 168, "A VALIDER  -  B RETOUR", 160, 172, 186, 1);
}

static void draw_help(void) {
  draw_sky(tick);
  gpx_box(0, 0, W, H, 10, 14, 20);
  draw_panel(28, 16, 264, 148);
  gpx_text(44, 26, "COMMANDES", 255, 220, 140, 2);
  gpx_box(44, 48, 40, 2, 226, 170, 86);
  gpx_text(44, 58, "FLECHES / JOYSTICK : DIRIGER", 232, 236, 242, 1);
  gpx_text(44, 74, "A (OU ESPACE) : ACCELERER", 232, 236, 242, 1);
  gpx_text(44, 90, "B (OU ENTREE) : FREINER", 232, 236, 242, 1);
  gpx_text(44, 106, "Z (OU E) : NITRO", 120, 200, 255, 1);
  gpx_text(44, 126, "3 TOURS. EVITEZ LES VOITURES ET LES", 170, 180, 194, 1);
  gpx_text(44, 138, "BORDURES. FRANCHISSEZ LA LIGNE !", 170, 180, 194, 1);
  gpx_text_center(160, 150, "A OU B : RETOUR", 226, 170, 86, 1);
}

static void draw_info(void) {
  char b[32];
  draw_sky(tick);
  gpx_box(0, 0, W, H, 10, 14, 20);
  draw_panel(24, 12, 272, 156);
  gpx_text(40, 22, "RACE 3D", 255, 230, 160, 3);
  gpx_text(40, 52, "JEU GPX 320X180  -  1 JOUEUR", 170, 180, 194, 1);
  gpx_box(40, 66, 48, 2, 226, 170, 86);
  gpx_text(40, 76, "AUTEUR : VIRTIX STUDIO CODING", 235, 235, 235, 1);
  gpx_text(40, 92, "COURSE PSEUDO-3D : VIRAGES, COLLINES,", 200, 208, 218, 1);
  gpx_text(40, 104, "ADVERSAIRES, NITRO, FREIN, CHRONO.", 200, 208, 218, 1);
  gpx_text(40, 120, "RECORD :", 170, 180, 194, 1);
  if (sv.bestFrames > 0) {
    fmt_time(sv.bestFrames, b);
    gpx_text(100, 120, b, 255, 230, 160, 1);
  } else gpx_text(100, 120, "A ETABLIR", 160, 170, 184, 1);
  gpx_text(40, 134, "MEILLEUR TOUR :", 170, 180, 194, 1);
  if (sv.bestLap > 0) {
    fmt_time(sv.bestLap, b);
    gpx_text(130, 134, b, 235, 235, 235, 1);
  } else gpx_text(130, 134, "A ETABLIR", 160, 170, 184, 1);
  gpx_text(40, 150, "COURSES :", 170, 180, 194, 1);
  gpx_num(102, 150, (u32)sv.races, 235, 235, 235, 1);
  gpx_text_center(160, 162, "A OU B : RETOUR", 226, 170, 86, 1);
}

static void draw_finish(void) {
  char b[32], c[32];
  draw_sky(tick);
  draw_track(camZ, camX, tick);
  draw_opponents(camZ, camX, pX);
  gpx_box(0, 0, W, H, 8, 10, 14);
  draw_panel(42, 26, 236, 126);
  gpx_text_center(160, 38, "COURSE TERMINEE", 255, 230, 160, 2);
  gpx_box(92, 60, 136, 2, 226, 170, 86);
  fmt_time(raceTime, b);
  gpx_text(70, 72, "TEMPS", 170, 180, 194, 1);
  gpx_text(150, 70, b, 255, 255, 255, 2);
  if (newRecord) gpx_text_center(160, 94, "NOUVEAU RECORD !", 120, 220, 150, 2);
  else {
    fmt_time(sv.bestFrames, c);
    gpx_text(70, 96, "RECORD", 170, 180, 194, 1);
    gpx_text(150, 96, c, 235, 235, 235, 1);
  }
  if (bestLapRun > 0) {
    fmt_time(bestLapRun, c);
    gpx_text(70, 114, "MEILLEUR TOUR", 170, 180, 194, 1);
    gpx_text(170, 114, c, 235, 235, 235, 1);
  }
  gpx_text_center(160, 134, "A : REJOUER   B : MENU", 226, 170, 86, 1);
}

// --------------------------------------------------------------- course
static void respawn_opp(int i, int ahead) {
  int span = 1400 + (int)(gpx_rand(&rng) % 2200);
  opp[i].z = pZ + (ahead ? 900 : 1800) + span;
  opp[i].x = ((int)(gpx_rand(&rng) % 1300)) - 650;
  opp[i].spd = 280 + (int)(gpx_rand(&rng) % 230); // Q4 : 17.5 a 31.8
  opp[i].col = (int)(gpx_rand(&rng) % 6);
}
static void start_race(void) {
  int i;
  startZ = STARTZ;
  pZ = STARTZ;
  pX = 0;
  spd = 14 * 16;
  steer = 0;
  nitro = 1000;
  lap = 1;
  raceTime = 0;
  lapStart = 0;
  bestLapRun = 0;
  shake = 0;
  crashCd = 0;
  offT = 0;
  newRecord = 0;
  finished = 0;
  boosting = 0;
  camZ = pZ - 120;
  camX = center(camZ) + pX / 2;
  msgT = 0;
  for (i = 0; i < 6; i++) {
    opp[i].z = pZ + 700 + i * 620;
    opp[i].x = ((i * 370) % 1300) - 650;
    opp[i].spd = 300 + (i * 35) % 180;
    opp[i].col = i;
  }
  state = ST_RACE;
  subtitle("GO !", "3 TOURS - ATTENTION AUX VOITURES", 130);
  sfx_add(880, 80, 60, 0);
  sfx_add(1100, 130, 64, 10);
}
static void finish_race(void) {
  int i;
  finished = 1;
  sv.races++;
  if (sv.bestFrames <= 0 || raceTime < sv.bestFrames) {
    sv.bestFrames = raceTime;
    newRecord = 1;
    sv.wins++;
  }
  if (bestLapRun > 0 && (sv.bestLap <= 0 || bestLapRun < sv.bestLap))
    sv.bestLap = bestLapRun;
  save_write();
  state = ST_FINISH;
  sfx_add(523, 100, 60, 0);
  sfx_add(659, 100, 60, 10);
  sfx_add(784, 120, 64, 20);
  sfx_add(1046, 220, 68, 32);
  (void)i;
}
static void update_race(struct GpxPad* p) {
  int tx = p->right - p->left;
  int maxSpd;
  int i;
  raceTime++;
  if (shake > 0) shake--;
  if (crashCd > 0) crashCd--;
  if (offT > 0) offT--;
  if (msgT > 0) msgT--;
  // Direction lissee.
  if (tx > steer) steer++;
  else if (tx < steer) steer--;
  boosting = (p->bomb && nitro > 20) ? 1 : 0;
  if (boosting) { nitro -= 4; if (nitro < 0) nitro = 0; }
  else { nitro += 2; if (nitro > 1000) nitro = 1000; }
  maxSpd = boosting ? 86 * 16 : 62 * 16;
  if (p->fire || boosting) {
    spd += boosting ? 6 : 3;
    if (spd > maxSpd) spd -= 2;
  } else if (p->dash) {
    spd -= 9;
    if (spd < 7 * 16) spd = 7 * 16;
  } else {
    spd -= 1;
    if (spd < 12 * 16) spd = 12 * 16;
  }
  if (p->dash && p->fire) spd -= 4;
  if (spd < 6 * 16) spd = 6 * 16;
  // Direction laterale et derive dans les virages.
  pX += steer * (6 + spd / 320);
  if (steer == 0) {
    int zc = pZ;
    int d = center(zc + 180) - center(zc);
    pX -= d / 7;
  }
  // Hors-piste.
  if (iabs(pX) > RX - 120) {
    spd -= 7;
    if (spd < 8 * 16) spd = 8 * 16;
    if (offT <= 0) {
      offT = 30;
      shake = 3;
      sfx_add(90, 55, 50, 0);
      subtitle("HORS PISTE !", "RALENTISSEZ", 45);
    }
  }
  if (pX > RX - 40) pX = RX - 40;
  if (pX < -(RX - 40)) pX = -(RX - 40);
  if (spd > maxSpd + 20 * 16) spd = maxSpd + 20 * 16;
  pZ += (spd + 8) / 16;
  camZ = pZ - 120;
  camX = center(camZ) + (pX * 55) / 100;
  // Adversaires.
  for (i = 0; i < 6; i++) {
    int dz, dx;
    opp[i].z += (opp[i].spd + 8) / 16;
    if (opp[i].z < pZ - 700 || opp[i].z > pZ + 5200) respawn_opp(i, opp[i].z < pZ);
    dz = opp[i].z - pZ;
    dx = opp[i].x - pX;
    if (crashCd <= 0 && iabs(dz) < 150 && iabs(dx) < 210) {
      int push = (pX >= opp[i].x) ? 1 : -1;
      spd = spd * 55 / 100;
      if (spd < 8 * 16) spd = 8 * 16;
      crashCd = 40;
      shake = 8;
      pX += push * 150;
      opp[i].z += 220;
      sfx_add(70, 180, 72, 0);
      sfx_add(120, 90, 60, 4);
      subtitle("CHOC !", "ACCROCHE AVEC UN ADVERSAIRE", 55);
    }
  }
  // Tours.
  if (pZ >= startZ + lap * LAPLEN) {
    int lapTime = raceTime - lapStart;
    if (bestLapRun <= 0 || lapTime < bestLapRun) bestLapRun = lapTime;
    lapStart = raceTime;
    if (lap >= LAPS) {
      finish_race();
      return;
    }
    lap++;
    sfx_add(700, 70, 56, 0);
    sfx_add(980, 110, 62, 8);
    if (lap == 2) subtitle("TOUR 2", "ENCORE DEUX TOURS", 80);
    else subtitle("DERNIER TOUR", "TOUT DONNER !", 80);
  }
}
static void update_title(struct GpxPad* p, int eA, int eB, int eU, int eD) {
  if (eU) { menuSel = (menuSel + 2) % 3; sfx_add(700, 24, 38, 0); }
  if (eD) { menuSel = (menuSel + 1) % 3; sfx_add(700, 24, 38, 0); }
  if (eA) {
    sfx_add(900, 50, 50, 0);
    if (menuSel == 0) start_race();
    else if (menuSel == 1) state = ST_HELP;
    else state = ST_INFO;
  }
  (void)p; (void)eB;
}

// --------------------------------------------------------------- boucle
void _start(void) {
  struct GpxPad p;
  int eA, eB, eZ, eL, eR, eU, eD;
  load_save();
  state = ST_TITLE;
  menuSel = 0;
  tick = 0;
  msgT = 0;
  prevA = prevB = prevZ = prevL = prevR = prevU = prevD = 0;
  pZ = STARTZ; pX = 0; spd = 0; nitro = 1000; lap = 1;
  camZ = pZ - 120; camX = center(camZ);
  raceTime = 0; lapStart = 0; bestLapRun = 0; finished = 0;
  for (;;) {
    gpx_read_pad(&p);
    eA = p.fire && !prevA;
    eB = p.dash && !prevB;
    eZ = p.bomb && !prevZ;
    eL = p.left && !prevL;
    eR = p.right && !prevR;
    eU = p.up && !prevU;
    eD = p.down && !prevD;
    prevA = p.fire; prevB = p.dash; prevZ = p.bomb;
    prevL = p.left; prevR = p.right; prevU = p.up; prevD = p.down;
    tick++;
    sfx_update();
    if (state == ST_TITLE) {
      update_title(&p, eA, eB, eU, eD);
      if (state == ST_TITLE) draw_title();
      else if (state == ST_RACE) draw_race();
      else if (state == ST_HELP) draw_help();
      else draw_info();
    } else if (state == ST_HELP) {
      if (eA || eB) { state = ST_TITLE; sfx_add(600, 30, 40, 0); }
      draw_help();
    } else if (state == ST_INFO) {
      if (eA || eB) { state = ST_TITLE; sfx_add(600, 30, 40, 0); }
      draw_info();
    } else if (state == ST_RACE) {
      update_race(&p);
      if (state == ST_RACE) draw_race();
      else draw_finish();
    } else {
      if (eA) { sfx_add(900, 50, 50, 0); start_race(); draw_race(); }
      else if (eB) { state = ST_TITLE; menuSel = 0; sfx_add(520, 30, 40, 0); draw_title(); }
      else draw_finish();
    }
    gpx_frame();
  }
}
