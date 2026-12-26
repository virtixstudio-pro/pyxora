// Copyright (c) 2026 VIRTIX STUDIO. Tous droits reserves.
// OPERATION AURORE : jeu GPX complet (titre, cinematique, combat, boss,
// debriefing et rangs). Compile avec tools/gpxcc.
#include "gpxlib.h"

#define ST_TITLE 0
#define ST_INTRO 1
#define ST_BRIEF 2
#define ST_PLAY 3
#define ST_WIN 4
#define ST_OVER 5

#define MAXPB 48
#define MAXEB 72
#define MAXEN 16
#define MAXPART 96
#define NSTAR 56
#define NPAGES 3

static u32 g_rng = 0x9E3779B9u;
static int g_state = ST_TITLE;
static int g_frame = 0;
static int g_best = 0;

// Etoiles.
static int st_x[NSTAR], st_y[NSTAR], st_s[NSTAR], st_c[NSTAR];

// Particules.
static int pt_x[MAXPART], pt_y[MAXPART], pt_vx[MAXPART], pt_vy[MAXPART];
static int pt_life[MAXPART], pt_col[MAXPART];

// Joueur.
static int g_px, g_py, g_shield, g_invuln, g_fireCd, g_dashT, g_dashCd, g_dashVX, g_dashVY;
static int g_bombs, g_score, g_bombsUsed, g_dronesKilled, g_timeFrames;

// Projectiles.
static int pb_x[MAXPB], pb_y[MAXPB], pb_on[MAXPB];
static int eb_x[MAXEB], eb_y[MAXEB], eb_vx[MAXEB], eb_vy[MAXEB], eb_on[MAXEB];

struct Enemy {
  int on, boss, x, y, vx, vy, hp, maxhp, shootCd, scoreVal, hit, phase;
};
static struct Enemy en[MAXEN];

// Vagues et fin de partie.
static int g_wave;          // 0 drones, 1 drones+, 2 boss
static int g_spawnLeft, g_spawnCd, g_clearDelay, g_bossWait;
static int g_ending;        // 0 aucun, 1 victoire, 2 defaite
static int g_endTimer, g_bannerT, g_shake, g_flash, g_bossPhase2;
static char g_banner[40];

// Cinema.
static int g_page, g_typed, g_pageT;

static const char* g_pages[NPAGES][2] = {
    {"AN 2612. LA TERRE EST PERDUE.",
     "LES CONVOIS FUENT VERS LA COLONIE D'AURORE."},
    {"UN CROISEUR NOIR LES POURSUIT DANS LE SILENCE.",
     "VOUS PILOTEZ LE CHASSEUR AURORE-7."},
    {"OUVRIR LE CORRIDOR ET SAUVER LE CONVOI.",
     "DETRUISEZ LES DRONES PUIS LE CROISEUR NOIR."},
};

static int iabs(int v) { return v < 0 ? -v : v; }
static int imin(int a, int b) { return a < b ? a : b; }
static int imax(int a, int b) { return a > b ? a : b; }
static int clamp(int v, int lo, int hi) { return v < lo ? lo : (v > hi ? hi : v); }

static u32 rnd(void) {
  u32 x = g_rng;
  x ^= x << 13;
  x ^= x >> 17;
  x ^= x << 5;
  g_rng = x;
  return x;
}

static int slen(const char* s) {
  int n = 0;
  while (s[n]) ++n;
  return n;
}

static void set_banner(const char* s, int frames) {
  int i = 0;
  while (s[i] && i < 39) { g_banner[i] = s[i]; ++i; }
  g_banner[i] = 0;
  g_bannerT = frames;
}

// ------------------------------------------------------------- etoiles
static void init_stars(void) {
  for (int i = 0; i < NSTAR; ++i) {
    st_x[i] = (int)(rnd() % 320);
    st_y[i] = (int)(rnd() % 180);
    st_s[i] = 1 + (int)(rnd() % 3);
    st_c[i] = 100 + (int)(rnd() % 3) * 45;
  }
}

static void update_stars(int speed) {
  for (int i = 0; i < NSTAR; ++i) {
    st_y[i] += st_s[i] * speed;
    if (st_y[i] > 180) {
      st_y[i] = 0;
      st_x[i] = (int)(rnd() % 320);
    }
  }
}

static void draw_stars(int ox, int oy) {
  for (int i = 0; i < NSTAR; ++i) {
    int x = st_x[i] + ox;
    int y = st_y[i] + oy;
    if (x < 0) x += 320;
    if (x >= 320) x -= 320;
    if (y < 0) y += 180;
    if (y >= 180) y -= 180;
    int c = st_c[i];
    gpx_box(x, y, (i % 9) == 0 ? 2 : 1, 1, c, c + 28 > 255 ? 255 : c + 28, 255);
  }
}

static void draw_space_bg(int variant) {
  // variant 0 : espace profond, 1 : zone de combat, 2 : briefing.
  for (int i = 0; i < 12; ++i) {
    int r = 6 + (i % 4) * 3 + variant * 2;
    int g = 9 + (i % 4) * 3;
    int b = 22 + (i % 5) * 6 + variant * 4;
    gpx_box(0, i * 15, 320, 15, r, g, b);
  }
}

static void draw_planet(int cx, int cy, int rad, int base) {
  int rr = rad * rad;
  for (int yy = -rad; yy <= rad; ++yy) {
    int half = 0;
    while (half < rad && (half + 1) * (half + 1) + yy * yy <= rr) ++half;
    int r = 228, g = 112, b = 64;
    if (base == 1) { r = 76; g = 150; b = 220; }
    if (base == 2) { r = 160; g = 110; b = 220; }
    if (yy < -rad / 3) { r = imin(255, r + 22); g = imin(255, g + 28); b = imin(255, b + 24); }
    if (yy > rad / 3) { r = r * 82 / 100; g = g * 82 / 100; b = b * 82 / 100; }
    gpx_box(cx - half, cy + yy, 2 * half + 1, 1, r, g, b);
  }
  for (int yy = -rad / 2; yy <= rad / 2; ++yy) {
    int half = 0;
    while (half < rad && (half + 1) * (half + 1) + yy * yy <= rr) ++half;
    int sw = imax(2, half / 2);
    gpx_box(cx + half - sw, cy + yy, sw, 1, 26, 28, 48);
  }
  gpx_box(cx - rad / 3, cy - rad / 2, rad / 3, rad / 5, 255, 214, 170);
}

// ------------------------------------------------------------ particules
static void spawn_burst(int x, int y, int n, int col) {
  for (int i = 0; i < n; ++i) {
    int slot = -1;
    for (int k = 0; k < MAXPART; ++k) if (pt_life[k] <= 0) { slot = k; break; }
    if (slot < 0) slot = (int)(rnd() % MAXPART);
    pt_x[slot] = x * 16;
    pt_y[slot] = y * 16;
    pt_vx[slot] = ((int)(rnd() % 9) - 4) * 16;
    pt_vy[slot] = ((int)(rnd() % 9) - 4) * 16;
    pt_life[slot] = 14 + (int)(rnd() % 24);
    pt_col[slot] = col;
  }
}

static void update_particles(void) {
  for (int i = 0; i < MAXPART; ++i) {
    if (pt_life[i] <= 0) continue;
    --pt_life[i];
    pt_x[i] += pt_vx[i];
    pt_y[i] += pt_vy[i];
  }
}

static void draw_particles(int ox, int oy) {
  for (int i = 0; i < MAXPART; ++i) {
    if (pt_life[i] <= 0) continue;
    int x = (pt_x[i] >> 4) + ox;
    int y = (pt_y[i] >> 4) + oy;
    int c = pt_col[i];
    int r = 255, g = 230, b = 180;
    if (c == 1) { r = 255; g = 120; b = 160; }
    else if (c == 2) { r = 110; g = 220; b = 255; }
    else if (c == 3) { r = 255; g = 86; b = 72; }
    else if (c == 4) { r = 255; g = 190; b = 70; }
    else if (c == 5) { r = 190; g = 140; b = 255; }
    int sz = pt_life[i] > 18 ? 3 : (pt_life[i] > 8 ? 2 : 1);
    gpx_box(x, y, sz, sz, r, g, b);
  }
}

static void clear_particles(void) {
  for (int i = 0; i < MAXPART; ++i) pt_life[i] = 0;
}

// -------------------------------------------------------------- joueur
static void init_mission(void) {
  g_px = 160; g_py = 144;
  g_shield = 100; g_invuln = 60; g_fireCd = 0; g_dashT = 0; g_dashCd = 0;
  g_dashVX = 0; g_dashVY = 0;
  g_bombs = 3; g_score = 0; g_bombsUsed = 0; g_dronesKilled = 0; g_timeFrames = 0;
  for (int i = 0; i < MAXPB; ++i) pb_on[i] = 0;
  for (int i = 0; i < MAXEB; ++i) eb_on[i] = 0;
  for (int i = 0; i < MAXEN; ++i) en[i].on = 0;
  clear_particles();
  g_ending = 0; g_endTimer = 0; g_shake = 0; g_flash = 0; g_bannerT = 0; g_bossPhase2 = 0;
  g_wave = 0; g_spawnLeft = 6; g_spawnCd = 28; g_clearDelay = 0; g_bossWait = 0;
  set_banner("MISSION 1 : DRONES", 120);
}

static void start_mission(void) {
  init_mission();
  g_state = ST_PLAY;
}

static int count_drones(void) {
  int n = 0;
  for (int i = 0; i < MAXEN; ++i) if (en[i].on && !en[i].boss) ++n;
  return n;
}

static int find_enemy(void) {
  for (int i = 0; i < MAXEN; ++i) if (!en[i].on) return i;
  return -1;
}

static void spawn_drone(int wave) {
  int i = find_enemy();
  if (i < 0) return;
  struct Enemy* e = &en[i];
  e->on = 1; e->boss = 0;
  e->x = 26 + (int)(rnd() % 268);
  e->y = -10;
  e->vx = (rnd() & 1) ? 1 : -1;
  e->vy = wave == 0 ? 1 : 1;
  e->maxhp = wave == 0 ? 2 : 3;
  e->hp = e->maxhp;
  e->shootCd = 45 + (int)(rnd() % 70);
  e->scoreVal = wave == 0 ? 150 : 200;
  e->hit = 0; e->phase = 0;
}

static void spawn_boss(void) {
  int i = find_enemy();
  if (i < 0) return;
  struct Enemy* e = &en[i];
  e->on = 1; e->boss = 1; e->x = 160; e->y = -34; e->vx = 1; e->vy = 1;
  e->maxhp = 110; e->hp = 110; e->shootCd = 70; e->scoreVal = 5000;
  e->hit = 0; e->phase = 1;
}

static void spawn_enemy_bullet(int x, int y, int vx, int vy) {
  for (int i = 0; i < MAXEB; ++i) {
    if (!eb_on[i]) {
      eb_on[i] = 1;
      eb_x[i] = x * 16; eb_y[i] = y * 16;
      eb_vx[i] = vx; eb_vy[i] = vy;
      return;
    }
  }
}

static void spawn_player_shot(void) {
  int made = 0;
  for (int i = 0; i < MAXPB && made < 2; ++i) {
    if (!pb_on[i]) {
      pb_on[i] = 1;
      pb_x[i] = ((made == 0 ? g_px - 5 : g_px + 5) << 4);
      pb_y[i] = (g_py - 13) << 4;
      ++made;
    }
  }
}

static void hurt_player(int dmg) {
  if (g_invuln > 0 || g_dashT > 0 || g_ending) return;
  g_shield -= dmg;
  g_invuln = 64;
  g_shake = imax(g_shake, 4);
  spawn_burst(g_px, g_py, 7, 3);
  if (g_shield <= 0) {
    g_shield = 0;
    g_ending = 2;
    g_endTimer = 55;
    g_shake = 13;
    spawn_burst(g_px, g_py, 28, 3);
    spawn_burst(g_px, g_py, 18, 4);
    set_banner("SIGNAL PERDU", 80);
  }
}

static void kill_enemy(struct Enemy* e) {
  if (!e->on) return;
  e->on = 0;
  if (e->boss) {
    g_score += e->scoreVal;
    g_shake = 14;
    spawn_burst(e->x - 20, e->y, 20, 4);
    spawn_burst(e->x + 18, e->y - 8, 22, 3);
    spawn_burst(e->x, e->y + 10, 24, 1);
    g_ending = 1;
    g_endTimer = 105;
    set_banner("CROISEUR DETRUIT", 110);
  } else {
    g_score += e->scoreVal;
    ++g_dronesKilled;
    g_shake = imax(g_shake, 3);
    spawn_burst(e->x, e->y, 10, 1);
    spawn_burst(e->x, e->y, 6, 4);
  }
}

static void bomb_attack(void) {
  if (g_bombs <= 0 || g_ending) return;
  --g_bombs;
  ++g_bombsUsed;
  g_flash = 12;
  g_shake = 11;
  if (g_invuln < 34) g_invuln = 34;
  for (int i = 0; i < MAXEB; ++i) {
    if (eb_on[i]) {
      eb_on[i] = 0;
      spawn_burst(eb_x[i] >> 4, eb_y[i] >> 4, 1, 2);
    }
  }
  for (int i = 0; i < MAXEN; ++i) {
    if (!en[i].on) continue;
    en[i].hp -= en[i].boss ? 14 : 6;
    en[i].hit = 6;
    if (en[i].hp <= 0) kill_enemy(&en[i]);
  }
}

static void update_wave_logic(void) {
  if (g_ending) return;
  if (g_wave < 2) {
    if (g_spawnLeft > 0) {
      --g_spawnCd;
      if (g_spawnCd <= 0) {
        spawn_drone(g_wave);
        --g_spawnLeft;
        g_spawnCd = g_wave == 0 ? 34 : 27;
      }
    } else if (count_drones() == 0) {
      if (g_clearDelay <= 0) g_clearDelay = 55;
      --g_clearDelay;
      if (g_clearDelay <= 0) {
        ++g_wave;
        if (g_wave == 1) {
          g_spawnLeft = 8;
          g_spawnCd = 24;
          g_clearDelay = 0;
          set_banner("MISSION 1 : VAGUE 2", 110);
        } else {
          g_wave = 2;
          g_bossWait = 95;
          set_banner("ALERTE : CROISEUR NOIR", 110);
        }
      }
    }
  } else {
    int bossAlive = 0;
    for (int i = 0; i < MAXEN; ++i) if (en[i].on && en[i].boss) bossAlive = 1;
    if (!bossAlive && !g_ending) {
      if (g_bossWait > 0) {
        --g_bossWait;
        if (g_bossWait == 0) {
          spawn_boss();
          set_banner("MISSION 2 : CROISEUR NOIR", 90);
        }
      }
    }
  }
}

static void update_enemies(void) {
  for (int i = 0; i < MAXEN; ++i) {
    struct Enemy* e = &en[i];
    if (!e->on) continue;
    if (e->hit > 0) --e->hit;
    if (!e->boss) {
      e->y += e->vy;
      e->x += e->vx;
      if (e->x < 18) { e->x = 18; e->vx = 1; }
      if (e->x > 302) { e->x = 302; e->vx = -1; }
      if (e->y > 194) { e->on = 0; continue; }
      if (e->y > 2 && e->y < 128) {
        --e->shootCd;
        if (e->shootCd <= 0) {
          int dx = g_px - e->x;
          int vx = 0;
          if (dx < -22) vx = -20;
          else if (dx > 22) vx = 20;
          spawn_enemy_bullet(e->x, e->y + 8, vx, 34);
          e->shootCd = 70 + (int)(rnd() % 55);
        }
      }
      // Collision directe avec le joueur.
      if (iabs(e->x - g_px) < 14 && iabs(e->y - g_py) < 14) {
        struct Enemy* h = e;
        h->on = 0;
        spawn_burst(h->x, h->y, 12, 4);
        g_shake = imax(g_shake, 5);
        hurt_player(22);
      }
    } else {
      if (e->y < 42) {
        e->y += 1;
      } else {
        if (e->hp < 56 && e->phase == 1) {
          e->phase = 2;
          g_bossPhase2 = 1;
          g_shake = imax(g_shake, 6);
          set_banner("PHASE 2 : FUREUR", 80);
        }
        int sp = e->phase == 2 ? 2 : 1;
        e->x += e->vx * sp;
        if (e->x < 58) { e->x = 58; e->vx = 1; }
        if (e->x > 262) { e->x = 262; e->vx = -1; }
        --e->shootCd;
        if (e->shootCd <= 0) {
          if (e->phase == 1) {
            spawn_enemy_bullet(e->x - 10, e->y + 18, -26, 40);
            spawn_enemy_bullet(e->x, e->y + 20, 0, 46);
            spawn_enemy_bullet(e->x + 10, e->y + 18, 26, 40);
            e->shootCd = 46;
          } else {
            spawn_enemy_bullet(e->x - 14, e->y + 18, -46, 36);
            spawn_enemy_bullet(e->x - 7, e->y + 20, -28, 44);
            spawn_enemy_bullet(e->x, e->y + 22, 0, 50);
            spawn_enemy_bullet(e->x + 7, e->y + 20, 28, 44);
            spawn_enemy_bullet(e->x + 14, e->y + 18, 46, 36);
            if ((int)(rnd() % 3) == 0) {
              int dx = g_px - e->x;
              int vx = 0;
              if (dx < -20) vx = -22;
              else if (dx > 20) vx = 22;
              spawn_enemy_bullet(e->x, e->y + 20, vx, 38);
            }
            e->shootCd = 34;
          }
        }
        if (iabs(e->x - g_px) < 40 && iabs(e->y - g_py) < 24) hurt_player(26);
      }
    }
  }
}

static void update_projectiles(void) {
  // Tirs du joueur.
  for (int i = 0; i < MAXPB; ++i) {
    if (!pb_on[i]) continue;
    pb_y[i] -= 76;
    if (pb_y[i] < 12 * 16) { pb_on[i] = 0; continue; }
    int bx = pb_x[i] >> 4, by = pb_y[i] >> 4;
    for (int j = 0; j < MAXEN; ++j) {
      struct Enemy* e = &en[j];
      if (!e->on) continue;
      int hw = e->boss ? 38 : 10;
      int hh = e->boss ? 22 : 9;
      if (iabs(bx - e->x) <= hw && iabs(by - e->y) <= hh) {
        pb_on[i] = 0;
        e->hp -= 1;
        e->hit = 3;
        spawn_burst(bx, by, 2, 2);
        if (e->hp <= 0) kill_enemy(e);
        break;
      }
    }
  }
  // Tirs ennemis.
  for (int i = 0; i < MAXEB; ++i) {
    if (!eb_on[i]) continue;
    eb_x[i] += eb_vx[i];
    eb_y[i] += eb_vy[i];
    int bx = eb_x[i] >> 4, by = eb_y[i] >> 4;
    if (by > 188 || bx < -10 || bx > 330 || by < -10) { eb_on[i] = 0; continue; }
    if (g_ending == 0 && iabs(bx - g_px) < 7 && iabs(by - g_py) < 7) {
      eb_on[i] = 0;
      hurt_player(12);
    }
  }
}

static void update_play(struct GpxPad* p, int fireEdge, int dashEdge, int bombEdge) {
  (void)fireEdge;
  ++g_timeFrames;
  if (g_bannerT > 0) --g_bannerT;
  if (g_shake > 0) --g_shake;
  if (g_flash > 0) --g_flash;
  if (g_invuln > 0) --g_invuln;
  if (g_fireCd > 0) --g_fireCd;
  if (g_dashCd > 0) --g_dashCd;
  update_particles();
  update_stars(1);

  if (g_ending) {
    --g_endTimer;
    if (g_endTimer <= 0) {
      if (g_score > g_best) g_best = g_score;
      if (g_ending == 1) g_state = ST_WIN;
      else g_state = ST_OVER;
      g_ending = 0;
    }
    return;
  }

  // Bombes et dash.
  if (bombEdge) bomb_attack();
  if (dashEdge && g_dashCd <= 0) {
    g_dashT = 8;
    g_dashCd = 42;
    if (g_invuln < 16) g_invuln = 16;
    g_dashVX = 0; g_dashVY = 0;
    if (p->left) g_dashVX = -5;
    if (p->right) g_dashVX = 5;
    if (p->up) g_dashVY = -5;
    if (p->down) g_dashVY = 5;
    if (g_dashVX == 0 && g_dashVY == 0) g_dashVY = -5;
    spawn_burst(g_px, g_py + 8, 4, 2);
  }
  if (g_dashT > 0) {
    --g_dashT;
    g_px += g_dashVX;
    g_py += g_dashVY;
    if ((g_frame & 1) == 0) spawn_burst(g_px, g_py + 8, 1, 2);
  } else {
    int sp = 2;
    if (p->left) g_px -= sp;
    if (p->right) g_px += sp;
    if (p->up) g_py -= sp;
    if (p->down) g_py += sp;
  }
  g_px = clamp(g_px, 14, 306);
  g_py = clamp(g_py, 38, 170);

  // Tir continu.
  if (p->fire && g_fireCd <= 0) {
    spawn_player_shot();
    g_fireCd = 7;
  }

  update_wave_logic();
  update_enemies();
  update_projectiles();
}

// -------------------------------------------------------------- dessin
static void draw_player_ship(void) {
  if (g_ending == 2 && g_endTimer < 50) return;
  if (g_invuln > 0 && g_dashT <= 0 && ((g_frame >> 1) & 1)) return;
  int x = g_px, y = g_py;
  // Flamme animee.
  int fl = (g_frame >> 1) & 1;
  gpx_box(x - 4, y + 8, 8, 7 + fl * 4, 255, 130, 38);
  gpx_box(x - 2, y + 8, 4, 10 + fl * 5, 255, 226, 130);
  // Ailes.
  gpx_box(x - 16, y - 2, 32, 8, 70, 146, 250);
  gpx_box(x - 22, y + 3, 44, 5, 42, 92, 190);
  gpx_box(x - 13, y - 6, 4, 8, 110, 184, 255);
  gpx_box(x + 9, y - 6, 4, 8, 110, 184, 255);
  // Fuselage.
  gpx_box(x - 8, y - 10, 16, 20, 118, 184, 255);
  gpx_box(x - 5, y - 13, 10, 6, 164, 214, 255);
  gpx_box(x - 4, y - 4, 8, 8, 232, 246, 255);
  gpx_box(x - 2, y - 2, 4, 5, 50, 118, 230);
  // Ailerons lumineux.
  gpx_box(x - 20, y + 7, 5, 2, 96, 220, 255);
  gpx_box(x + 15, y + 7, 5, 2, 96, 220, 255);
}

static void draw_drone(struct Enemy* e) {
  int x = e->x, y = e->y;
  int hit = e->hit > 0;
  int r = hit ? 255 : 168, g = hit ? 255 : 58, b = hit ? 255 : 92;
  gpx_box(x - 9, y - 4, 18, 8, r, g, b);
  gpx_box(x - 5, y - 7, 10, 14, imin(255, r + 34), g + 30, b + 34);
  gpx_box(x - 13, y - 1, 6, 3, 110, 30, 64);
  gpx_box(x + 7, y - 1, 6, 3, 110, 30, 64);
  gpx_box(x - 3, y - 3, 6, 3, 255, 214, 120);
  gpx_box(x - 1, y - 2, 2, 2, 40, 20, 30);
  if (e->maxhp > 2 && e->hp >= e->maxhp) {
    gpx_box(x - 7, y - 8, 14, 1, 250, 150, 90);
  }
}

static void draw_boss(struct Enemy* e) {
  int x = e->x, y = e->y;
  int hit = e->hit > 0;
  int r = hit ? 240 : 62, g = hit ? 240 : 46, b = hit ? 255 : 82;
  int d = e->phase == 2 ? 1 : 0;
  // Ailes massives.
  gpx_box(x - 38, y - 6, 76, 14, r, g, b);
  gpx_box(x - 48, y + 2, 20, 10, r * 3 / 4, g, b);
  gpx_box(x + 28, y + 2, 20, 10, r * 3 / 4, g, b);
  gpx_box(x - 44, y + 10, 10, 8, 36, 26, 48);
  gpx_box(x + 34, y + 10, 10, 8, 36, 26, 48);
  // Coque centrale.
  gpx_box(x - 22, y - 18, 44, 34, 88, 58, 124);
  gpx_box(x - 16, y - 22, 32, 8, 118, 78, 160);
  gpx_box(x - 12, y - 10, 24, 18, 42, 30, 62);
  // Yeux et reacteurs.
  int ey = d ? 255 : 255;
  gpx_box(x - 12, y - 4, 8, 4, ey, d ? 104 : 190, d ? 120 : 90);
  gpx_box(x + 4, y - 4, 8, 4, ey, d ? 104 : 190, d ? 120 : 90);
  gpx_box(x - 3, y + 8, 6, 8, 255, 140, 50);
  gpx_box(x - 30, y + 12, 8, 6, 255, 170, 70);
  gpx_box(x + 22, y + 12, 8, 6, 255, 170, 70);
  gpx_box(x - 20, y + 14, 6, 4, 255, 220, 120);
  gpx_box(x + 14, y + 14, 6, 4, 255, 220, 120);
  if (hit) gpx_box(x - 30, y - 16, 60, 4, 255, 255, 255);
}

static void draw_play_field(void) {
  int ox = 0, oy = 0;
  if (g_shake > 0) {
    ox = (int)(rnd() % (u32)(g_shake * 2 + 1)) - g_shake;
    oy = (int)(rnd() % (u32)(g_shake * 2 + 1)) - g_shake;
  }
  draw_space_bg(1);
  draw_stars(ox, oy);
  // Planete lointaine.
  if (g_wave >= 2) draw_planet(294 + ox, 24 + oy, 18, 2);

  // Tirs joueur.
  for (int i = 0; i < MAXPB; ++i) {
    if (!pb_on[i]) continue;
    int x = (pb_x[i] >> 4) + ox, y = (pb_y[i] >> 4) + oy;
    gpx_box(x - 1, y - 6, 2, 12, 255, 238, 160);
    gpx_box(x - 2, y - 2, 4, 6, 120, 220, 255);
  }
  // Ennemis.
  for (int i = 0; i < MAXEN; ++i) {
    if (!en[i].on) continue;
    if (en[i].boss) draw_boss(&en[i]);
    else {
      struct Enemy* e = &en[i];
      int sx = e->x + ox, sy = e->y + oy;
      e->x = sx; e->y = sy;
      draw_drone(e);
      e->x = sx - ox; e->y = sy - oy;
    }
  }
  // Tirs ennemis.
  for (int i = 0; i < MAXEB; ++i) {
    if (!eb_on[i]) continue;
    int x = (eb_x[i] >> 4) + ox, y = (eb_y[i] >> 4) + oy;
    gpx_box(x - 2, y - 2, 4, 4, 255, 90, 130);
    gpx_box(x - 1, y - 1, 2, 2, 255, 232, 180);
  }
  // Particules et joueur.
  draw_particles(ox, oy);
  if (!(g_ending == 2 && g_endTimer < 50)) {
    int sx = g_px + ox, sy = g_py + oy;
    g_px = sx; g_py = sy;
    draw_player_ship();
    g_px = sx - ox; g_py = sy - oy;
  }
  // Flash bombe.
  if (g_flash > 0) {
    gpx_box(0, 0, 320, 180, 180, 220, 255);
  }
}

static void draw_hud(void) {
  gpx_box(0, 0, 320, 14, 6, 8, 18);
  gpx_box(0, 14, 320, 1, 70, 110, 190);
  gpx_text(4, 4, "BOUCLIER", 150, 170, 210, 1);
  int br = g_shield > 55 ? 90 : (g_shield > 25 ? 230 : 235);
  int bg = g_shield > 55 ? 214 : (g_shield > 25 ? 190 : 78);
  int bb = g_shield > 55 ? 140 : (g_shield > 25 ? 70 : 82);
  gpx_bar(48, 4, 62, 6, g_shield, 100, br, bg, bb, 26, 30, 48);
  gpx_text(118, 4, "SCORE", 150, 170, 210, 1);
  gpx_num(148, 4, (u32)g_score, 255, 222, 110, 1);
  gpx_text(226, 4, "BOMBES", 150, 170, 210, 1);
  for (int i = 0; i < 3; ++i) {
    int on = i < g_bombs;
    gpx_box(264 + i * 12, 4, 8, 6, on ? 120 : 34, on ? 214 : 38, on ? 255 : 54);
    if (on) gpx_box(266 + i * 12, 5, 4, 2, 220, 246, 255);
  }
  // Objectif / barre de boss.
  int bossOn = 0;
  struct Enemy* boss = 0;
  for (int i = 0; i < MAXEN; ++i)
    if (en[i].on && en[i].boss) { bossOn = 1; boss = &en[i]; break; }
  if (bossOn && boss) {
    gpx_text_center(160, 18, "CROISEUR NOIR", 255, 128, 110, 1);
    gpx_bar(100, 28, 120, 4, boss->hp, boss->maxhp, 255, 92, 96, 40, 24, 44);
  } else if (g_wave < 2) {
    gpx_text(6, 18, "DRONES ABATTUS", 176, 194, 228, 1);
    gpx_num(6 + gpx_text_width("DRONES ABATTUS", 1) + 5, 18, (u32)g_dronesKilled, 255, 222, 110, 1);
    gpx_text(6 + gpx_text_width("DRONES ABATTUS", 1) + 5 + gpx_text_width("0", 1) + 3, 18, "/14", 176, 194, 228, 1);
  } else {
    gpx_text(6, 18, "MISSION 2 : CROISEUR", 176, 194, 228, 1);
  }
  if (g_bannerT > 0 && g_banner[0]) {
    int w = gpx_text_width(g_banner, 1);
    gpx_box(160 - w / 2 - 8, 70, w + 16, 18, 10, 12, 26);
    gpx_box(160 - w / 2 - 8, 70, w + 16, 1, 255, 190, 90);
    gpx_text_center(160, 76, g_banner, 255, 224, 120, 1);
  }
}

// ------------------------------------------------------------- ecrans
static void draw_title_screen(void) {
  draw_space_bg(0);
  draw_stars(0, 0);
  draw_planet(270, 42, 26, 1);
  // Aurore boreale stylisee.
  for (int i = 0; i < 18; ++i) {
    int x = i * 18;
    int y = 16 + ((i * 7 + g_frame / 6) % 11);
    int g = 160 + ((i * 13) % 60);
    gpx_box(x, y, 18, 3, 30, g, 150);
    gpx_box(x + 3, y + 3, 12, 2, 20, g - 40, 120);
  }
  gpx_text_center(160, 34, "OPERATION", 226, 236, 252, 2);
  gpx_text_center(160, 52, "AURORE", 255, 220, 96, 3);
  gpx_text_center(160, 84, "LE DERNIER ESPOIR", 120, 200, 255, 1);
  // Vaisseau vitrine.
  gpx_box(0, 98, 320, 1, 40, 70, 120);
  g_px = 160; g_py = 116; g_invuln = 0; g_dashT = 0;
  draw_player_ship();
  if ((g_frame >> 4) & 1)
    gpx_text_center(160, 140, "A : COMMENCER", 255, 224, 120, 1);
  gpx_text_center(160, 156, "B : QUITTER", 150, 166, 200, 1);
  gpx_text_center(160, 170, "VIRTIX STUDIO 2026", 100, 112, 144, 1);
  if (g_best > 0) {
    gpx_text(8, 4, "RECORD", 150, 170, 210, 1);
    gpx_num(48, 4, (u32)g_best, 255, 222, 110, 1);
  }
}

static void draw_typed(int x, int y, const char* s, int shown, int r, int g, int b) {
  char buf[56];
  int i = 0;
  while (s[i] && i < shown && i < 55) { buf[i] = s[i]; ++i; }
  buf[i] = 0;
  gpx_text(x, y, buf, r, g, b, 1);
}

static int page_len(int p) {
  int a = slen(g_pages[p][0]);
  int b = slen(g_pages[p][1]);
  return a > b ? a : b;
}

static void draw_intro_screen(void) {
  draw_space_bg(0);
  draw_stars(0, 0);
  draw_planet(52, 46, 28, 2);
  // Convoi et croiseur en silhouettes.
  for (int i = 0; i < 3; ++i) {
    int x = 210 + i * 28;
    int y = 34 + ((g_frame / 3 + i * 5) % 7);
    gpx_box(x - 10, y, 20, 6, 86, 140, 210);
    gpx_box(x - 5, y - 4, 10, 5, 130, 190, 240);
    gpx_box(x - 2, y + 6, 4, 4, 255, 170, 70);
  }
  int cx = 140 + ((g_frame / 2) % 120);
  gpx_box(cx - 24, 62, 48, 9, 46, 34, 66);
  gpx_box(cx - 10, 58, 20, 14, 78, 52, 108);
  gpx_box(cx - 12, 64, 5, 3, 255, 90, 110);
  gpx_box(cx + 7, 64, 5, 3, 255, 90, 110);
  // Panneau de texte.
  gpx_box(8, 104, 304, 68, 6, 8, 20);
  gpx_box(8, 104, 304, 2, 90, 160, 255);
  gpx_box(8, 170, 304, 2, 90, 160, 255);
  char hdr[32];
  char* q = hdr;
  const char* a = "JOURNAL DE BORD ";
  while (*a) *q++ = *a++;
  *q++ = (char)('1' + (g_page % 9));
  *q++ = '/';
  *q++ = (char)('0' + NPAGES);
  *q = 0;
  gpx_text(20, 111, hdr, 120, 200, 255, 1);
  int maxLen = page_len(g_page);
  int shown = g_typed < maxLen ? g_typed : maxLen;
  draw_typed(20, 126, g_pages[g_page][0], shown, 236, 240, 250);
  draw_typed(20, 140, g_pages[g_page][1], shown, 236, 240, 250);
  gpx_text(20, 158, "A : SUIVANT", 255, 224, 120, 1);
  gpx_text(120, 158, "B : PASSER", 150, 166, 200, 1);
}

static void draw_brief_screen(void) {
  draw_space_bg(2);
  draw_stars(0, 0);
  draw_planet(274, 42, 22, 2);
  gpx_box(26, 16, 268, 148, 6, 8, 20);
  gpx_box(26, 16, 268, 2, 90, 160, 255);
  gpx_box(26, 162, 268, 2, 90, 160, 255);
  gpx_text_center(160, 24, "BRIEFING", 255, 224, 120, 2);
  gpx_text(40, 48, "SECTEUR : COLONIE D'AURORE", 190, 210, 238, 1);
  gpx_text(40, 62, "OBJECTIFS DE LA MISSION", 120, 200, 255, 1);
  gpx_text(48, 76, "1. DETRUIRE LES DEUX VAGUES DE DRONES", 232, 238, 250, 1);
  gpx_text(48, 90, "2. ABATTRE LE CROISEUR NOIR", 232, 238, 250, 1);
  gpx_text(48, 104, "3. GARDER LE BOUCLIER DU AURORE-7", 232, 238, 250, 1);
  gpx_text(40, 120, "COMMANDES", 120, 200, 255, 1);
  gpx_text(48, 132, "A : TIRER   B : DASH   Z : BOMBE", 255, 214, 120, 1);
  if ((g_frame >> 4) & 1)
    gpx_text(104, 148, "A : DECOLLER", 150, 240, 160, 1);
  gpx_text(228, 148, "B : TITRE", 150, 166, 200, 1);
}

static int compute_rank(void) {
  if (g_shield >= 70 && g_score >= 7000) return 3;
  if (g_shield >= 40 || g_score >= 6000) return 2;
  if (g_shield >= 15 || g_score >= 4500) return 1;
  return 0;
}

static void draw_rank_box(int rank, int x, int y) {
  gpx_box(x, y, 74, 82, 10, 12, 26);
  gpx_box(x, y, 74, 2, 255, 210, 90);
  gpx_box(x, y + 80, 74, 2, 255, 210, 90);
  gpx_text_center(x + 37, y + 8, "RANG", 150, 170, 210, 1);
  char letter = 'C'; int r = 180, g = 190, b = 210;
  if (rank == 3) { letter = 'S'; r = 255; g = 220; b = 70; }
  else if (rank == 2) { letter = 'A'; r = 110; g = 220; b = 255; }
  else if (rank == 1) { letter = 'B'; r = 120; g = 230; b = 150; }
  char t[2]; t[0] = letter; t[1] = 0;
  int sc = 5;
  int tw = gpx_text_width(t, sc);
  gpx_text(x + 37 - tw / 2, y + 28, t, r, g, b, sc);
}

static void append_num(char** q, u32 v) {
  static const u32 pw[10] = {1000000000u, 100000000u, 10000000u, 1000000u, 100000u,
                             10000u, 1000u, 100u, 10u, 1u};
  static const char digs[] = "0123456789";
  int started = 0;
  for (int i = 0; i < 10; ++i) {
    int n = 0;
    while (v >= pw[i]) { v -= pw[i]; ++n; }
    if (n > 0 || started || i == 9) { *(*q)++ = digs[n]; started = 1; }
  }
  **q = 0;
}
static void append_str(char** q, const char* s) {
  while (*s) *(*q)++ = *s++;
  **q = 0;
}

static void draw_win_screen(void) {
  draw_space_bg(2);
  draw_stars(0, 0);
  draw_planet(48, 48, 24, 1);
  gpx_box(22, 12, 276, 158, 6, 8, 20);
  gpx_box(22, 12, 276, 2, 120, 230, 160);
  gpx_box(22, 168, 276, 2, 120, 230, 160);
  gpx_text_center(160, 20, "DEBRIEFING", 120, 230, 160, 2);
  gpx_text_center(160, 42, "MISSION ACCOMPLIE", 255, 224, 120, 1);
  char buf[48];
  char* q;
  int y = 58;
  q = buf; append_str(&q, "SCORE          "); append_num(&q, (u32)g_score);
  gpx_text(38, y, buf, 224, 232, 248, 1); y += 13;
  q = buf; append_str(&q, "BOUCLIER       "); append_num(&q, (u32)g_shield); append_str(&q, "%");
  gpx_text(38, y, buf, 224, 232, 248, 1); y += 13;
  q = buf; append_str(&q, "DRONES ABATTUS "); append_num(&q, (u32)g_dronesKilled); append_str(&q, "/14");
  gpx_text(38, y, buf, 224, 232, 248, 1); y += 13;
  q = buf; append_str(&q, "TEMPS          "); append_num(&q, (u32)(g_timeFrames / 60)); append_str(&q, "S");
  gpx_text(38, y, buf, 224, 232, 248, 1); y += 13;
  q = buf; append_str(&q, "BOMBES         "); append_num(&q, (u32)g_bombsUsed);
  gpx_text(38, y, buf, 224, 232, 248, 1); y += 13;
  int rank = compute_rank();
  draw_rank_box(rank, 214, 56);
  gpx_text_center(160, 138, "LE CORRIDOR D'AURORE EST OUVERT", 120, 220, 255, 1);
  gpx_text_center(160, 150, "LE CONVOI EST SAUF", 180, 220, 190, 1);
  if ((g_frame >> 4) & 1)
    gpx_text_center(160, 162, "A : REJOUER   B : TITRE", 255, 224, 120, 1);
  if (rank == 3) gpx_text_center(160, 50, "", 255, 220, 70, 1);
}

static void draw_over_screen(void) {
  draw_space_bg(2);
  draw_stars(0, 0);
  draw_planet(268, 48, 22, 0);
  gpx_box(26, 22, 268, 136, 6, 8, 20);
  gpx_box(26, 22, 268, 2, 235, 84, 96);
  gpx_box(26, 156, 268, 2, 235, 84, 96);
  gpx_text_center(160, 34, "SIGNAL PERDU", 240, 92, 104, 2);
  gpx_text_center(160, 60, "LE CONVOI EST PERDU", 200, 160, 170, 1);
  char buf[40];
  char* q;
  q = buf; append_str(&q, "SCORE          "); append_num(&q, (u32)g_score);
  gpx_text(48, 80, buf, 224, 232, 248, 1);
  q = buf; append_str(&q, "DRONES ABATTUS "); append_num(&q, (u32)g_dronesKilled); append_str(&q, "/14");
  gpx_text(48, 94, buf, 224, 232, 248, 1);
  q = buf; append_str(&q, "TEMPS          "); append_num(&q, (u32)(g_timeFrames / 60)); append_str(&q, "S");
  gpx_text(48, 108, buf, 224, 232, 248, 1);
  gpx_text_center(160, 126, "L'ESPOIR RENAITRA DANS UN AUTRE SAUT", 150, 170, 210, 1);
  if ((g_frame >> 4) & 1)
    gpx_text_center(160, 142, "A : REESSAYER   B : TITRE", 255, 224, 120, 1);
}

static void start_cinematic(void) {
  g_state = ST_INTRO;
  g_page = 0; g_typed = 0; g_pageT = 0;
}

static void next_page_or_brief(void) {
  ++g_page;
  if (g_page >= NPAGES) {
    g_state = ST_BRIEF;
    g_page = 0; g_typed = 0; g_pageT = 0;
  } else {
    g_typed = 0; g_pageT = 0;
  }
}

void _start(void) {
  init_stars();
  clear_particles();
  g_rng = 0x51A7C3u;
  g_frame = 0;
  g_state = ST_TITLE;
  int prevFire = 0, prevDash = 0, prevBomb = 0;
  for (;;) {
    struct GpxPad p;
    gpx_read_pad(&p);
    int fireE = p.fire && !prevFire;
    int dashE = p.dash && !prevDash;
    int bombE = p.bomb && !prevBomb;
    ++g_frame;
    update_stars(g_state == ST_PLAY ? 1 : 1);

    if (g_state == ST_TITLE) {
      update_particles();
      if (fireE) {
        start_cinematic();
      } else if (dashE) {
        gpx_quit();
        return;
      }
    } else if (g_state == ST_INTRO) {
      ++g_pageT;
      if (g_typed < 1000) ++g_typed;
      int maxLen = page_len(g_page);
      if (fireE) {
        if (g_typed < maxLen) g_typed = maxLen;
        else next_page_or_brief();
      } else if (dashE) {
        g_state = ST_BRIEF;
      } else if (g_typed >= maxLen && g_pageT > maxLen + 190) {
        next_page_or_brief();
      }
    } else if (g_state == ST_BRIEF) {
      update_particles();
      if (fireE) start_mission();
      else if (dashE) g_state = ST_TITLE;
    } else if (g_state == ST_PLAY) {
      update_play(&p, fireE, dashE, bombE);
    } else if (g_state == ST_WIN || g_state == ST_OVER) {
      update_particles();
      update_stars(1);
      if (fireE) start_mission();
      else if (dashE) g_state = ST_TITLE;
    }

    // ------------------------------------------------------------- rendu
    if (g_state == ST_TITLE) draw_title_screen();
    else if (g_state == ST_INTRO) draw_intro_screen();
    else if (g_state == ST_BRIEF) draw_brief_screen();
    else if (g_state == ST_PLAY) {
      draw_play_field();
      draw_hud();
    } else if (g_state == ST_WIN) draw_win_screen();
    else draw_over_screen();

    gpx_frame();
    prevFire = p.fire; prevDash = p.dash; prevBomb = p.bomb;
  }
}
