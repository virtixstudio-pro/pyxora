// Copyright (c) 2026 VIRTIX STUDIO. Tous droits reserves.
// VILLE EN RUINE : jeu GPX de test de performance.
// Scene de ville detruite tres chargee (batiments, incendies, fumee, vehicules,
// motos, pietons, policiers, pluie, braises) et boutons d'effets.
#include "gpxlib.h"

#define W 320
#define H 180
#define MAGIC 0x52554E31

#define ST_TITLE 0
#define ST_HELP 1
#define ST_INFO 2
#define ST_PLAY 3

struct Particle { int x, y, vx, vy, life, kind; };
struct Save { int magic, tests, bestFps, bestMs; };

static struct Save sv;
static int state = ST_TITLE, menuSel, tick;
static int optFire = 1, optSmoke = 1, optTraffic = 1, optRain = 1, optHeavy = 2;
static int btnSel;
static int perfOn, perfStart, perfFrames, perfDone, perfElapsed, perfFps, perfMs;
static int showFps = 1;
static u32 rng = 0x51C0FFEEu;
static int prevA, prevB, prevZ, prevL, prevR, prevU, prevD;
static struct Particle parts[72];
static int msgT;
static char msg[40];
static int seedInit;

static int iabs(int v) { return v < 0 ? -v : v; }
static int clampv(int v, int a, int b) { return v < a ? a : (v > b ? b : v); }

static void copy_msg(const char* s) {
  int i = 0;
  if (!s) { msg[0] = 0; return; }
  while (s[i] && i < 39) { msg[i] = s[i]; i++; }
  msg[i] = 0;
}

static void load_save(void) {
  sv.magic = 0; sv.tests = 0; sv.bestFps = 0; sv.bestMs = 0;
  if (gpx_save_load(&sv, (int)sizeof sv) == (int)sizeof sv && sv.magic == MAGIC) {
    if (sv.tests < 0) sv.tests = 0;
    if (sv.bestFps < 0) sv.bestFps = 0;
  } else {
    sv.magic = MAGIC; sv.tests = 0; sv.bestFps = 0; sv.bestMs = 0;
  }
}
static void save_write(void) {
  sv.magic = MAGIC;
  gpx_save_write(&sv, (int)sizeof sv);
}

static void init_parts(void) {
  int i;
  for (i = 0; i < 72; i++) {
    parts[i].x = (int)(gpx_rand(&rng) % W);
    parts[i].y = (int)(gpx_rand(&rng) % 120);
    parts[i].vx = (int)(gpx_rand(&rng) % 3) - 1;
    parts[i].vy = (int)(gpx_rand(&rng) % 2) + 1;
    parts[i].life = 20 + (int)(gpx_rand(&rng) % 80);
    parts[i].kind = i % 3;
  }
  seedInit = 1;
}

static void update_parts(void) {
  int i;
  for (i = 0; i < 72; i++) {
    struct Particle* p = &parts[i];
    p->x += p->vx;
    p->y += p->vy;
    if (p->x < -4) p->x = W + 4;
    if (p->x > W + 4) p->x = -4;
    if (p->y > H + 2) {
      p->y = (p->kind == 1) ? 72 : 0;
      p->x = (int)(gpx_rand(&rng) % W);
    }
    p->life--;
    if (p->life <= 0) {
      p->life = 20 + (int)(gpx_rand(&rng) % 90);
      p->kind = (int)(gpx_rand(&rng) % 3);
      if (p->kind == 2) { p->y = 20 + (int)(gpx_rand(&rng) % 40); p->x = (int)(gpx_rand(&rng) % W); }
    }
  }
}

static int obj_count(void) {
  int n = 10;
  if (optFire) n += 6;
  if (optSmoke) n += 34;
  if (optTraffic) n += 18;
  if (optRain) n += 40;
  n += optHeavy * 16;
  return n;
}

static void start_test(void) {
  perfOn = 1; perfDone = 0; perfFrames = 0;
  perfStart = (int)gpx_time_ms();
  perfElapsed = 0; perfFps = 0; perfMs = 0;
  copy_msg("TEST DE PERFORMANCE EN COURS");
  msgT = 150;
}

static void finish_test(void) {
  int now = (int)gpx_time_ms();
  int el = now - perfStart;
  if (el < 1) el = 1;
  perfElapsed = el;
  perfFps = perfFrames * 1000 / el;
  perfMs = el / (perfFrames > 0 ? perfFrames : 1);
  perfOn = 0; perfDone = 1;
  sv.tests++;
  if (perfFps > sv.bestFps) { sv.bestFps = perfFps; sv.bestMs = perfMs; }
  save_write();
  copy_msg("TEST TERMINE - Z POUR RELANCER");
  msgT = 240;
}

// --------------------------------------------------------------- decor
static void draw_sky(void) {
  int i;
  for (i = 0; i < 12; i++) {
    gpx_box(0, i * 9, W, 9, 12 + i * 2, 14 + i * 2, 24 + i * 3);
  }
  gpx_color(210, 204, 176);
  gpx_circle(258, 32, 11);
  gpx_box(244, 30, 30, 5, 15, 18, 30);
  gpx_box(248, 24, 20, 4, 15, 18, 30);
  // Nuages de cendre.
  for (i = 0; i < 5; i++) {
    int x = ((i * 83 + tick / 3) % 380) - 30;
    gpx_box(x, 28 + i * 11, 54, 5, 24 + i * 3, 25 + i * 3, 32 + i * 2);
    gpx_box(x + 10, 24 + i * 11, 30, 5, 26 + i * 3, 27 + i * 3, 34 + i * 2);
  }
}

static void draw_ruin(int x, int base, int w, int h, int seed) {
  int i, j, wx, wy;
  int r = 34 + seed % 18, g = 32 + seed % 14, b = 36 + seed % 16;
  // Silhouette en ruine avec toit casse.
  gpx_box(x, base - h, w, h, r, g, b);
  gpx_box(x + 3, base - h - 4, w / 3, 4, r + 8, g + 8, b + 8);
  gpx_box(x + w / 2, base - h, w / 2, 4, 10, 12, 18);
  // Etage casse.
  for (i = 0; i < 5; i++) {
    int ch = (seed * 7 + i * 11) % (w / 2);
    gpx_box(x + ch, base - h - 2 + (i & 1) * 2, w / 3, 3 + (i & 1) * 2, 10, 12, 18);
  }
  // Fenetres sombres et quelques braises.
  for (j = 0; j < h / 14; j++) {
    for (i = 0; i < w / 13; i++) {
      int lit = ((seed + i * 5 + j * 7) % 11) == 0;
      wx = x + 5 + i * 13;
      wy = base - h + 8 + j * 14;
      if (wy > base - 6 || wx + 7 > x + w - 3) continue;
      if (((seed * 3 + i * 7 + j * 11) % 9) < 3) {
        gpx_box(wx, wy, 7, 9, 8, 9, 14);
      } else if (lit) {
        gpx_box(wx, wy, 7, 9, 204, 128 + (seed % 40), 44);
        gpx_box(wx + 1, wy + 1, 5, 7, 236, 178, 80);
      } else {
        gpx_box(wx, wy, 7, 9, 20, 24, 32);
      }
    }
  }
  // Fissures.
  gpx_color(16, 16, 22);
  gpx_line(x + w / 3, base - h + 4, x + w / 2, base - 8);
  gpx_line(x + w / 2, base - h + 12, x + w / 3, base - 20);
}

static void draw_city(void) {
  int i, bx, by, n;
  draw_sky();
  // Trois plans de bâtiments en ruine.
  for (i = 0; i < 10; i++) {
    int x = i * 36 - 12;
    int h = 40 + ((i * 37 + 13) % 46);
    gpx_box(x, 84 - h, 30, h, 22 + (i % 4) * 4, 24 + (i % 3) * 4, 30 + (i % 5) * 3);
  }
  n = 6 + optHeavy;
  for (i = 0; i < n; i++) {
    bx = (i * 63 + 7) % 350 - 20;
    by = 128;
    draw_ruin(bx, by, 46 + (i % 3) * 8, 46 + ((i * 29) % 34), i + 3);
  }
  // Tour penchee et grue.
  gpx_box(250, 24, 12, 104, 40, 38, 42);
  gpx_box(252, 30, 8, 5, 210, 170, 74);
  gpx_box(252, 44, 8, 5, 210, 170, 74);
  gpx_box(252, 58, 8, 5, 210, 170, 74);
  gpx_box(262, 28, 46, 3, 60, 54, 48);
  gpx_box(300, 28, 2, 28, 80, 72, 62);
  gpx_box(294, 54, 14, 4, 98, 86, 62);
  // Sol, trottoir et route fissuree.
  gpx_box(0, 128, W, 22, 46, 46, 50);
  gpx_box(0, 132, W, 2, 72, 72, 78);
  gpx_box(0, 150, W, 30, 28, 29, 34);
  gpx_box(0, 150, W, 2, 60, 60, 66);
  for (i = 0; i < 12; i++) {
    int x = (i * 37 + 11) % W;
    gpx_box(x, 160 + (i % 3) * 5, 16 + (i % 4) * 5, 1, 52, 52, 58);
    gpx_box((x + 13) % W, 140 + (i % 4) * 3, 1, 8, 58, 58, 62);
  }
  // Arbres morts.
  for (i = 0; i < 4; i++) {
    int tx = 24 + i * 82;
    gpx_box(tx, 108, 4, 26, 34, 28, 24);
    gpx_color(34, 28, 24);
    gpx_line(tx + 2, 118, tx - 8, 106);
    gpx_line(tx + 2, 114, tx + 12, 102);
    gpx_line(tx + 2, 109, tx - 4, 98);
  }
}

static void draw_fire(int x, int y, int seed) {
  int i;
  for (i = 0; i < 4; i++) {
    int ph = (tick / 3 + seed * 7 + i * 5) % 9;
    int h = 10 + ph + (i & 1) * 4;
    int w = 7 - i;
    gpx_box(x - w + (i % 2), y - h, w * 2, h, 210 - i * 20, 62 + i * 26, 24);
    gpx_box(x - w / 2 + (i % 2), y - h + 2, w, h - 4, 246, 150 - i * 10, 40);
  }
  gpx_box(x - 2, y - 3, 4, 6, 255, 220, 120);
}

static void draw_traffic(void) {
  int i;
  for (i = 0; i < 4; i++) {
    int x = ((i * 97 + tick * (1 + (i & 1))) % 380) - 34;
    int y = 152 + (i % 2) * 12;
    // Voiture brûlée.
    gpx_box(x, y, 34, 11, 86 + i * 8, 44, 36);
    gpx_box(x + 6, y - 5, 18, 6, 74 + i * 7, 38, 32);
    gpx_box(x + 8, y - 3, 6, 3, 24, 26, 32);
    gpx_box(x + 16, y - 3, 6, 3, 24, 26, 32);
    gpx_box(x + 4, y + 11, 7, 4, 16, 16, 20);
    gpx_box(x + 23, y + 11, 7, 4, 16, 16, 20);
    if (optFire && (i & 1)) draw_fire(x + 26, y - 3, i);
  }
  // Motos.
  for (i = 0; i < 3; i++) {
    int x = ((i * 131 + tick * 2) % 400) - 30;
    int y = 166 + (i % 2) * 5;
    gpx_color(28, 28, 34);
    gpx_circle(x, y, 5);
    gpx_circle(x + 16, y, 5);
    gpx_box(x + 2, y - 6, 12, 4, 160 + i * 20, 48, 40);
    gpx_box(x + 12, y - 10, 3, 6, 64, 64, 72);
    gpx_box(x + 10, y - 11, 8, 2, 30, 30, 36);
  }
  // Pietons, malfaiteurs et policiers.
  for (i = 0; i < 10; i++) {
    int x = ((i * 53 + tick * (1 + (i % 3))) % 360) - 16;
    int y = 137 + (i % 4) * 6;
    int walk = ((tick / 5) + i) & 1;
    int cop = (i % 5) == 0;
    int bodyR = cop ? 40 : 110 + (i % 3) * 30;
    int bodyG = cop ? 66 : 58 + (i % 4) * 22;
    int bodyB = cop ? 150 : 44 + (i % 2) * 30;
    gpx_box(x, y - 14, 6, 10, bodyR, bodyG, bodyB);
    gpx_box(x + (walk ? 0 : 1), y - 4, 2, 5, 26, 28, 36);
    gpx_box(x + 4 - (walk ? 1 : 0), y - 4, 2, 5, 26, 28, 36);
    gpx_box(x + 1, y - 19, 4, 4, 198 + (i % 3) * 10, 152 + (i % 2) * 18, 118);
    if (cop) {
      gpx_box(x - 1, y - 20, 8, 2, 28, 58, 140);
      gpx_box(x + 6, y - 11, 6, 2, 30, 32, 38);
    }
  }
}

static void draw_smoke_and_rain(void) {
  int i;
  if (optSmoke) {
    for (i = 0; i < 34; i++) {
      struct Particle* p = &parts[i];
      int sz = 3 + (i % 4) * 2;
      int c = 52 + (i % 5) * 10;
      gpx_color(c, c + 2, c + 6);
      gpx_circle(p->x, p->y - (optRain ? 60 : 0) + 56, sz);
    }
  }
  if (optRain) {
    for (i = 0; i < 40; i++) {
      int x = (i * 47 + tick * 7) % (W + 30) - 10;
      int y = (i * 29 + tick * 11) % (H + 20) - 10;
      gpx_color(92, 106, 132);
      gpx_line(x, y, x - 3, y + 8);
    }
  }
  if (optFire) {
    draw_fire(72, 128, 1);
    draw_fire(146, 128, 2);
    draw_fire(224, 128, 3);
    draw_fire(286, 128, 4);
  }
    if (optSmoke) {
    for (i = 34; i < 72; i++) {
      struct Particle* p = &parts[i];
      if ((i & 1) == 0) {
        gpx_color(180, 92, 34);
        gpx_box(p->x, 18 + (i % 40), 2, 2, 236, 120, 40);
      } else {
        gpx_color(64, 60, 56);
        gpx_box(p->x + 2, 30 + (i % 50), 3, 3, 74, 70, 64);
      }
    }
  }
}

static void draw_scene(void) {
  if (!seedInit) init_parts();
  if (tick % 2 == 0) update_parts();
  draw_city();
  if (optTraffic) draw_traffic();
  draw_smoke_and_rain();
  // Lueur orange au sol.
  if (optFire) {
    gpx_box(52, 150, 54, 3, 180, 86, 32);
    gpx_box(126, 150, 54, 3, 180, 86, 32);
    gpx_box(204, 150, 54, 3, 180, 86, 32);
  }
}

// --------------------------------------------------------------- interface
static void panel(int x, int y, int w, int h) {
  gpx_box(x, y, w, h, 8, 10, 16);
  gpx_box(x, y, w, 1, 226, 170, 86);
  gpx_box(x, y + h - 1, w, 1, 226, 170, 86);
  gpx_box(x, y, 1, h, 226, 170, 86);
  gpx_box(x + w - 1, y, 1, h, 226, 170, 86);
}

static void draw_title(void) {
  int i;
  static const char* ITEMS[4] = {"JOUER", "TEST DE PERFORMANCE", "COMMANDES", "FICHE DU JEU"};
  draw_scene();
  gpx_box(0, 0, W, H, 8, 10, 14);
  gpx_box(0, 0, W, 182, 8, 10, 20);
  gpx_color(8, 10, 20);
  // Scene en bandeau.
  gpx_box(0, 24, W, 70, 10, 12, 22);
  for (i = 0; i < 8; i++) {
    int x = i * 42;
    int h = 26 + ((i * 19) % 32);
    gpx_box(x, 94 - h, 34, h, 30 + i * 2, 26 + i, 30 + i * 2);
    gpx_box(x + 6, 94 - h + 8, 5, 6, 18, 20, 28);
    gpx_box(x + 18, 94 - h + 20, 5, 6, 18, 20, 28);
  }
  gpx_box(0, 94, W, 2, 226, 170, 86);
  gpx_text_center(160, 6, "VILLE EN RUINE", 248, 225, 155, 2);
  gpx_text_center(160, 22, "TEST DE PERFORMANCE GPX", 200, 205, 218, 1);
  panel(54, 100, 212, 66);
  for (i = 0; i < 4; i++) {
    int y = 106 + i * 14;
    if (i == menuSel) {
      gpx_box(64, y - 1, 192, 12, 226, 170, 86);
      gpx_text_center(160, y, ITEMS[i], 24, 18, 12, 1);
    } else {
      gpx_text_center(160, y, ITEMS[i], 230, 232, 238, 1);
    }
  }
  gpx_text_center(160, 171, "AUTEUR : VIRTIX STUDIO CODING", 230, 220, 195, 1);
}

static void draw_help(void) {
  static const char* LINES[12] = {
    "FLECHES / JOYSTICK : CHOISIR",
    "A : VALIDER / ACTIVER UN BOUTON",
    "B : RETOUR AU MENU",
    "Z EN JEU : LANCER UN TEST DE 5 S",
    "BOUTONS : FEU, FUMEE, TRAFIC,",
    "PLUIE ET DENSITE DE LA VILLE",
    "LA SCENE EST TRES CHARGE :",
    "RUINES, INCENDIES, VOITURES,",
    "MOTOS, PIETONS, POLICIERS,",
    "FUMEE, BRAISES ET PLUIE",
    "LES FPS SONT MESURES PAR L'HOTE",
    "LES RECORDS SONT SAUVEGARDES"
  };
  int i;
  draw_scene();
  gpx_box(0, 0, W, H, 102, 104, 110);
  panel(10, 8, 300, 164);
  gpx_text_center(160, 14, "COMMANDES", 248, 225, 155, 2);
  for (i = 0; i < 12; i++) gpx_text_center(160, 34 + i * 11, LINES[i], 220, 224, 232, 1);
}

static void draw_info(void) {
  static const char* LINES[12] = {
    "GENRE : TEST DE PERFORMANCE GPX",
    "AUTEUR : VIRTIX STUDIO CODING",
    "FORMAT : GPXG / XV / ZIP",
    "SCENE : VILLE EN RUINE 320X180",
    "BATIMENTS EFFONDRES, TOUR, GRUE",
    "INCENDIES, FUMEE, BRAISES, PLUIE",
    "VOITURES, MOTOS, PIETONS, POLICE",
    "BOUTONS D'EFFETS ET DE DENSITE",
    "CHRONOMETRE ET FPS PAR SYSCALL 32",
    "RECORDS SAUVEGARDES DANS LE JEU",
    "TEST AUTOMATIQUE DE 5 SECONDES",
    "A / B : RETOUR"
  };
  int i;
  draw_scene();
  gpx_box(0, 0, W, H, 102, 104, 110);
  panel(10, 8, 300, 164);
  gpx_text_center(160, 14, "FICHE DU JEU", 248, 225, 155, 2);
  for (i = 0; i < 12; i++) gpx_text_center(160, 34 + i * 11, LINES[i], 220, 224, 232, 1);
}

static void draw_buttons(void) {
  static const char* NAMES[5] = {"FEU", "FUMEE", "TRAFIC", "PLUIE", "DENSITE"};
  int i, x = 6;
  for (i = 0; i < 5; i++) {
    int on = i == 0 ? optFire : (i == 1 ? optSmoke : (i == 2 ? optTraffic : (i == 3 ? optRain : optHeavy > 1)));
    int w = i == 4 ? 58 : 48;
    int sel = (i == btnSel);
    gpx_box(x, 4, w, 14, on ? (sel ? 226 : 150) : 40, on ? (sel ? 170 : 108) : 44, on ? 86 : 52);
    if (sel) gpx_box(x, 17, w, 2, 250, 224, 150);
    gpx_text(x + 4, 8, NAMES[i], on ? 24 : 190, on ? 18 : 194, on ? 12 : 202, 1);
    x += w + 4;
  }
  gpx_box(274, 4, 40, 14, perfOn ? 180 : 38, perfOn ? 60 : 42, perfOn ? 40 : 50);
  gpx_text(279, 8, perfOn ? "STOP" : "TEST", 240, 236, 220, 1);
}

static void draw_hud(void) {
  char fb[16];
  int i;
  gpx_box(0, 0, W, 20, 8, 10, 16);
  draw_buttons();
  gpx_text(6, 23, "A : BOUTON   Z : TEST 5S   B : MENU", 186, 190, 198, 1);
  if (showFps) {
    // FPS instantane hote via l'horloge GPX.
    static int lastMs, lastFrame;
    int now = (int)gpx_time_ms();
    int fps = 0;
    if (now - lastMs >= 500) {
      int df = tick - lastFrame;
      int dm = now - lastMs;
      if (dm > 0) fps = df * 1000 / dm;
      lastMs = now; lastFrame = tick;
      if (fps > 0 && !perfDone) perfFps = fps;
    }
    i = perfFps;
    if (i < 10) { fb[0] = '0' + i; fb[1] = 0; }
    else { fb[0] = '0' + (i / 10) % 10; fb[1] = '0' + i % 10; fb[2] = 0; }
    gpx_text(W - 78, 4, fb, 248, 228, 150, 1);
    gpx_text(W - 66, 4, "FPS", 200, 205, 214, 1);
  }
  gpx_text(6, 165, "OBJETS", 160, 164, 172, 1);
  gpx_num(48, 165, (u32)obj_count(), 236, 228, 190, 1);
  if (perfOn) {
    int ms = (int)gpx_time_ms() - perfStart;
    if (ms < 0) ms = 0;
    if (ms > 5000) ms = 5000;
    gpx_box(6, 174, 308, 4, 36, 38, 44);
    gpx_box(6, 174, ms * 308 / 5000, 4, 226, 170, 86);
    if (ms >= 5000) finish_test();
  } else if (perfDone) {
    gpx_text_center(160, 172, "TEST TERMINE - Z POUR RELANCER", 248, 224, 150, 1);
  }
  if (msgT > 0) {
    gpx_text_center(160, 154, msg, 248, 224, 150, 1);
    msgT--;
  }
}

static void draw_play(void) {
  draw_scene();
  draw_hud();
}

static void read_pad(int* eA, int* eB, int* eZ, int* eL, int* eR, int* eU, int* eD) {
  u32 r = gpx_input();
  int a, b, z, l, rr, u, d;
  if (r & 0xFFC0u) {
    l = (r & 256u) != 0; rr = (r & 512u) != 0;
    u = (r & 64u) != 0; d = (r & 128u) != 0;
    a = (r & 1024u) != 0; b = (r & 2048u) != 0; z = (r & 4096u) != 0;
  } else {
    l = (r & 1u) != 0; rr = (r & 2u) != 0;
    u = (r & 4u) != 0; d = (r & 8u) != 0;
    a = (r & 4u) != 0; b = (r & 16u) != 0; z = (r & 32u) != 0;
  }
  *eA = a && !prevA; *eB = b && !prevB; *eZ = z && !prevZ;
  *eL = l && !prevL; *eR = rr && !prevR; *eU = u && !prevU; *eD = d && !prevD;
  prevA = a; prevB = b; prevZ = z; prevL = l; prevR = rr; prevU = u; prevD = d;
}

int main(void) {
  load_save();
  init_parts();
  for (;;) {
    int eA, eB, eZ, eL, eR, eU, eD;
    read_pad(&eA, &eB, &eZ, &eL, &eR, &eU, &eD);
    tick++;
    if (perfOn) perfFrames++;
    if (state == ST_TITLE) {
      if (eU) { menuSel = (menuSel + 3) % 4; gpx_sound(520, 30, 30); }
      if (eD) { menuSel = (menuSel + 1) % 4; gpx_sound(520, 30, 30); }
      if (eA) {
        gpx_sound(760, 50, 45);
        if (menuSel == 0) { state = ST_PLAY; copy_msg("VILLE EN RUINE - BOUTONS ACTIFS"); msgT = 120; }
        else if (menuSel == 1) { state = ST_PLAY; start_test(); }
        else if (menuSel == 2) state = ST_HELP;
        else state = ST_INFO;
      }
      if (state == ST_TITLE) draw_title();
    } else if (state == ST_PLAY) {
      if (eB) {
        state = ST_TITLE; perfOn = 0;
        gpx_sound(360, 50, 35);
      } else {
        if (eL) { btnSel = (btnSel + 5) % 6; gpx_sound(480, 25, 30); }
        if (eR) { btnSel = (btnSel + 1) % 6; gpx_sound(480, 25, 30); }
        if (eA) {
          gpx_sound(700, 35, 40);
          if (btnSel == 0) optFire = !optFire;
          else if (btnSel == 1) optSmoke = !optSmoke;
          else if (btnSel == 2) optTraffic = !optTraffic;
          else if (btnSel == 3) optRain = !optRain;
          else if (btnSel == 4) { optHeavy = (optHeavy + 1) % 3; if (optHeavy < 1) optHeavy = 1; }
          else if (btnSel == 5) { if (perfOn) finish_test(); else start_test(); }
        }
        if (eZ) { if (perfOn) finish_test(); else start_test(); }
      }
      if (state == ST_PLAY) draw_play();
    } else {
      if (eA || eB) { state = ST_TITLE; gpx_sound(420, 40, 30); }
      if (state == ST_HELP) draw_help(); else draw_info();
    }
    gpx_frame();
  }
}
