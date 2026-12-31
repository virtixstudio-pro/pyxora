// Copyright (c) 2026 VIRTIX STUDIO. Tous droits reserves.
// CRYPTE DES OMBRES — roguelike d'action pour la VM GPX.
// Compile : tools/gpxcc games/crypte_des_ombres/main.c -o builds/crypte_des_ombres.gpxg --pack
#include "gpxlib.h"

#define COLS 20
#define ROWS 10
#define TILE 16
#define FIELD_Y 20
#define FIELD_W 320
#define FIELD_H 160

#define MAX_ENE 20
#define MAX_ITE 12
#define MAX_BUL 32
#define MAX_PAR 96

#define ST_TITLE 0
#define ST_TRANS 1
#define ST_PLAY 2
#define ST_WIN 3
#define ST_LOSE 4

#define G_EMPTY 0
#define G_WALL 1

#define E_SLIME 0
#define E_BAT 1
#define E_SKEL 2
#define E_GHOST 3
#define E_BOSS 4

#define I_COIN 0
#define I_HEART 1
#define I_SWORD 2

#define EXIT_GX 9
#define EXIT_GY 1

static u8 g_grid[ROWS][COLS];
static u32 g_rng = 0xC0FFEE01u;

static int g_state = ST_TITLE;
static int g_frame = 0;
static int g_floor = 1;
static int g_score = 0;
static int g_bestScore = 0;
static int g_bestFloor = 0;

static int g_px = 154, g_py = 140;
static int g_php = 100, g_pmaxhp = 100, g_patk = 2;
static int g_pcoins = 0;
static int g_pdir = 3;
static int g_swing = 0, g_swingHit = 0;
static int g_invuln = 0;
static int g_dash = 0, g_dashCd = 0, g_dvx = 0, g_dvy = 0;
static int g_cleared = 0, g_exitShown = 0;
static int g_bossAlive = 0;
static int g_winPending = 0;

static int g_transT = 0;
static int g_transFloor = 1;
static int g_bannerT = 0;
static char g_banner[40];

struct Enemy { int type, x, y, hp, maxhp, cd, active, hurt, anim; };
static struct Enemy g_en[MAX_ENE];

struct Item { int type, x, y, active; };
static struct Item g_it[MAX_ITE];

struct Bullet { int x, y, vx, vy, active, hostile, life; };
static struct Bullet g_bu[MAX_BUL];

struct Part { int x, y, vx, vy, life, col; };
static struct Part g_pa[MAX_PAR];

static int iabs(int v) { return v < 0 ? -v : v; }
static int imin(int a, int b) { return a < b ? a : b; }
static int imax(int a, int b) { return a > b ? a : b; }
static int iclamp(int v, int lo, int hi) { return v < lo ? lo : (v > hi ? hi : v); }

static u32 rnd(void) {
  u32 x = g_rng;
  x ^= x << 13;
  x ^= x >> 17;
  x ^= x << 5;
  g_rng = x;
  return x;
}
static int irnd(int n) { return n <= 0 ? 0 : (int)(rnd() % (u32)n); }

static void set_banner(const char* s, int t) {
  int i = 0;
  while (s[i] && i < 39) { g_banner[i] = s[i]; ++i; }
  g_banner[i] = 0;
  g_bannerT = t;
}

static int num_width(u32 v) {
  int nd = 1;
  if (v >= 10) nd = 2;
  if (v >= 100) nd = 3;
  if (v >= 1000) nd = 4;
  if (v >= 10000) nd = 5;
  if (v >= 100000) nd = 6;
  return nd * 6 - 1;
}
static void num_center(int cx, int y, u32 v, int r, int g, int b) {
  gpx_num(cx - num_width(v) / 2, y, v, r, g, b, 1);
}

static int box_hits_wall(int x, int y, int w, int h) {
  if (x < 0 || y < 0 || x + w > FIELD_W || y + h > FIELD_H) return 1;
  int gx0 = x >> 4, gy0 = y >> 4;
  int gx1 = (x + w - 1) >> 4, gy1 = (y + h - 1) >> 4;
  for (int gy = gy0; gy <= gy1; ++gy)
    for (int gx = gx0; gx <= gx1; ++gx)
      if (g_grid[gy][gx] == G_WALL) return 1;
  return 0;
}

static void spawn_particles(int x, int y, int n, int col) {
  for (int i = 0; i < n; ++i) {
    int slot = -1;
    for (int k = 0; k < MAX_PAR; ++k)
      if (g_pa[k].life <= 0) { slot = k; break; }
    if (slot < 0) slot = irnd(MAX_PAR);
    g_pa[slot].x = x;
    g_pa[slot].y = y;
    g_pa[slot].vx = irnd(5) - 2;
    g_pa[slot].vy = irnd(5) - 2;
    g_pa[slot].life = 10 + irnd(16);
    g_pa[slot].col = col;
  }
}
static void update_particles(void) {
  for (int i = 0; i < MAX_PAR; ++i) {
    if (g_pa[i].life <= 0) continue;
    --g_pa[i].life;
    g_pa[i].x += g_pa[i].vx;
    g_pa[i].y += g_pa[i].vy;
  }
}
static void clear_particles(void) {
  for (int i = 0; i < MAX_PAR; ++i) g_pa[i].life = 0;
}

static void drop_item(int type, int x, int y) {
  for (int i = 0; i < MAX_ITE; ++i) {
    if (!g_it[i].active) {
      g_it[i].active = 1;
      g_it[i].type = type;
      g_it[i].x = x;
      g_it[i].y = y;
      return;
    }
  }
}

static void spawn_bullet(int x, int y, int vx, int vy, int hostile) {
  for (int i = 0; i < MAX_BUL; ++i) {
    if (!g_bu[i].active) {
      g_bu[i].active = 1;
      g_bu[i].x = x; g_bu[i].y = y;
      g_bu[i].vx = vx; g_bu[i].vy = vy;
      g_bu[i].hostile = hostile;
      g_bu[i].life = 180;
      return;
    }
  }
}

static void hurt_player(int dmg) {
  if (g_invuln > 0 || g_dash > 0) return;
  g_php -= dmg;
  g_invuln = 40;
  spawn_particles(g_px + 6, g_py + 6, 6, 3);
  if (g_php <= 0) {
    g_php = 0;
    g_state = ST_LOSE;
    if (g_score > g_bestScore) g_bestScore = g_score;
    if (g_floor > g_bestFloor) g_bestFloor = g_floor;
  }
}

static void damage_enemy(struct Enemy* e, int dmg) {
  e->hp -= dmg;
  e->hurt = 5;
  if (e->hp <= 0) {
    e->hp = 0;
    e->active = 0;
    int ex = e->x + (e->type == E_BOSS ? 16 : 6);
    int ey = e->y + (e->type == E_BOSS ? 16 : 6);
    spawn_particles(ex, ey, 8, 1);
    g_score += 15 + g_floor * 10;
    if (e->type == E_BOSS) {
      g_bossAlive = 0;
      g_winPending = 60;
      spawn_particles(ex - 8, ey, 12, 5);
      spawn_particles(ex + 8, ey, 12, 4);
      set_banner("LE SEIGNEUR EST VAINCU", 70);
    } else if (irnd(2) == 0) {
      drop_item(I_COIN, e->x + 2, e->y + 2);
    }
  }
}

static int swing_hits_enemy(struct Enemy* e) {
  int ew = e->type == E_BOSS ? 32 : 12;
  int eh = e->type == E_BOSS ? 32 : 12;
  int ex0 = e->x, ey0 = e->y, ex1 = e->x + ew, ey1 = e->y + eh;
  int px0 = g_px, py0 = g_py, px1 = g_px + 12, py1 = g_py + 12;
  int sx0, sy0, sx1, sy1;
  if (g_pdir == 0) { sx0 = px1; sy0 = py0 - 2; sx1 = px1 + 14; sy1 = py1 + 2; }
  else if (g_pdir == 1) { sx0 = px0 - 2; sy0 = py1; sx1 = px1 + 2; sy1 = py1 + 14; }
  else if (g_pdir == 2) { sx0 = px0 - 14; sy0 = py0 - 2; sx1 = px0; sy1 = py1 + 2; }
  else { sx0 = px0 - 2; sy0 = py0 - 14; sx1 = px1 + 2; sy1 = py0; }
  if (ex1 <= sx0 || ex0 >= sx1 || ey1 <= sy0 || ey0 >= sy1) return 0;
  return 1;
}

static void update_swing_hits(void) {
  if (g_swing <= 0) return;
  for (int i = 0; i < MAX_ENE; ++i) {
    struct Enemy* e = &g_en[i];
    if (!e->active) continue;
    if (g_swingHit & (1 << i)) continue;
    if (swing_hits_enemy(e)) {
      damage_enemy(e, g_patk);
      g_swingHit |= (1 << i);
    }
  }
}

static int count_alive(void) {
  int n = 0;
  for (int i = 0; i < MAX_ENE; ++i) if (g_en[i].active) ++n;
  return n;
}

static void clear_entities(void) {
  for (int i = 0; i < MAX_ENE; ++i) g_en[i].active = 0;
  for (int i = 0; i < MAX_ITE; ++i) g_it[i].active = 0;
  for (int i = 0; i < MAX_BUL; ++i) g_bu[i].active = 0;
}

static void spawn_boss(void) {
  for (int i = 0; i < MAX_ENE; ++i) {
    if (!g_en[i].active) {
      struct Enemy* e = &g_en[i];
      e->active = 1; e->type = E_BOSS;
      e->x = (COLS / 2) * TILE - 16;
      e->y = 3 * TILE;
      e->hp = 18; e->maxhp = 18;
      e->cd = 120; e->hurt = 0; e->anim = 0;
      g_bossAlive = 1;
      return;
    }
  }
}

static void spawn_enemy_at(int slot, int type, int gx, int gy) {
  struct Enemy* e = &g_en[slot];
  e->active = 1; e->type = type;
  e->x = gx * TILE + 2;
  e->y = gy * TILE + 2;
  e->hurt = 0; e->anim = irnd(60);
  e->cd = 40 + irnd(60);
  if (type == E_SLIME) e->hp = 2;
  else if (type == E_BAT) e->hp = 1;
  else if (type == E_SKEL) e->hp = 4;
  else if (type == E_GHOST) e->hp = 3;
  else e->hp = 18;
  e->maxhp = e->hp;
}

static void generate_floor(int floor) {
  for (int gy = 0; gy < ROWS; ++gy)
    for (int gx = 0; gx < COLS; ++gx)
      g_grid[gy][gx] = (gx == 0 || gy == 0 || gx == COLS - 1 || gy == ROWS - 1)
                       ? G_WALL : G_EMPTY;

  clear_entities();
  clear_particles();
  g_swing = 0; g_swingHit = 0;
  g_invuln = 30;
  g_dash = 0; g_dashCd = 0;
  g_bossAlive = 0;
  g_winPending = 0;
  g_exitShown = 0;
  g_px = 154; g_py = 140;

  for (int gx = 9; gx <= 10; ++gx) g_grid[8][gx] = G_EMPTY;

  if (floor < 3) {
    int n = 3 + floor;
    for (int i = 0; i < n; ++i) {
      int gx = 2 + irnd(COLS - 4);
      int gy = 2 + irnd(ROWS - 4);
      if (gy == EXIT_GY && iabs(gx - EXIT_GX) < 2) continue;
      if (gy >= 7 && gx >= 8 && gx <= 11) continue;
      g_grid[gy][gx] = G_WALL;
    }
  }

  if (floor == 3) {
    spawn_boss();
  } else {
    int count = floor == 1 ? 4 : 6;
    for (int i = 0; i < count && i < MAX_ENE; ++i) {
      int tries = 0, gx = 1, gy = 1;
      do {
        gx = 1 + irnd(COLS - 2);
        gy = 1 + irnd(ROWS - 2);
        ++tries;
        if (gy >= 7 && gx >= 8 && gx <= 11) continue;
        if (gy == EXIT_GY && iabs(gx - EXIT_GX) < 2) continue;
        if (g_grid[gy][gx] == G_WALL) continue;
        break;
      } while (tries < 50);
      if (g_grid[gy][gx] == G_WALL) continue;
      int type;
      if (floor == 1) type = irnd(2) == 0 ? E_SLIME : E_BAT;
      else {
        int r = irnd(4);
        if (r == 0) type = E_SLIME;
        else if (r == 1) type = E_BAT;
        else if (r == 2) type = E_SKEL;
        else type = E_GHOST;
      }
      spawn_enemy_at(i, type, gx, gy);
    }
  }

  int itemCount = 2 + irnd(3);
  for (int i = 0; i < itemCount && i < MAX_ITE; ++i) {
    int tries = 0, gx = 1, gy = 1;
    do {
      gx = 1 + irnd(COLS - 2);
      gy = 1 + irnd(ROWS - 2);
      ++tries;
      if (g_grid[gy][gx] == G_WALL) continue;
      break;
    } while (tries < 30);
    if (g_grid[gy][gx] == G_WALL) continue;
    int type = irnd(5) == 0 ? I_HEART : (irnd(8) == 0 ? I_SWORD : I_COIN);
    drop_item(type, gx * TILE + 2, gy * TILE + 2);
  }

  g_floor = floor;
  g_cleared = 0;

  if (floor == 3) {
    set_banner("LE SEIGNEUR DES OMBRES", 100);
  } else {
    char buf[16];
    buf[0]='E'; buf[1]='T'; buf[2]='A'; buf[3]='G'; buf[4]='E'; buf[5]=' ';
    buf[6] = '0' + (floor % 10); buf[7] = 0;
    set_banner(buf, 90);
  }
}

static void move_enemy(struct Enemy* e, int dx, int dy) {
  int s = e->type == E_BOSS ? 32 : 12;
  int nx = e->x + dx;
  int ny = e->y + dy;
  if (e->type == E_BAT || e->type == E_GHOST || e->type == E_BOSS) {
    e->x = iclamp(nx, 0, FIELD_W - s);
    e->y = iclamp(ny, 0, FIELD_H - s);
  } else {
    if (!box_hits_wall(nx, e->y, s, s)) e->x = nx;
    if (!box_hits_wall(e->x, ny, s, s)) e->y = ny;
  }
}

static void update_enemies(void) {
  for (int i = 0; i < MAX_ENE; ++i) {
    struct Enemy* e = &g_en[i];
    if (!e->active) continue;
    if (e->hurt > 0) --e->hurt;
    ++e->anim;
    int dx = g_px - e->x;
    int dy = g_py - e->y;
    int adx = iabs(dx), ady = iabs(dy);

    if (e->type == E_SLIME) {
      if ((g_frame & 3) == 0 && (adx > 4 || ady > 4)) {
        if (adx > ady) move_enemy(e, dx > 0 ? 1 : -1, 0);
        else move_enemy(e, 0, dy > 0 ? 1 : -1);
      }
    } else if (e->type == E_BAT) {
      if ((g_frame & 1) == 0) {
        if (adx > 6) move_enemy(e, dx > 0 ? 2 : -2, 0);
        if (ady > 6) move_enemy(e, 0, dy > 0 ? 2 : -2);
        if (irnd(30) == 0) move_enemy(e, irnd(3) - 1, irnd(3) - 1);
      }
    } else if (e->type == E_SKEL) {
      if ((g_frame & 1) == 0 && (adx > 4 || ady > 4)) {
        if (adx > ady) move_enemy(e, dx > 0 ? 1 : -1, 0);
        else move_enemy(e, 0, dy > 0 ? 1 : -1);
      }
    } else if (e->type == E_GHOST) {
      if ((g_frame & 3) == 0) {
        if (adx > 30 || ady > 30) {
          if (adx > ady) move_enemy(e, dx > 0 ? 1 : -1, 0);
          else move_enemy(e, 0, dy > 0 ? 1 : -1);
        } else if (adx < 15 && ady < 15) {
          move_enemy(e, dx > 0 ? -1 : 1, dy > 0 ? -1 : 1);
        }
      }
      if (e->cd > 0) --e->cd;
      else {
        e->cd = 100 + irnd(40);
        int bx = e->x + 6, by = e->y + 6;
        int bvx = 0, bvy = 0;
        if (dx < -8) bvx = -2; else if (dx > 8) bvx = 2;
        if (dy < -8) bvy = -2; else if (dy > 8) bvy = 2;
        if (bvx == 0 && bvy == 0) bvx = 2;
        spawn_bullet(bx, by, bvx, bvy, 1);
      }
    } else if (e->type == E_BOSS) {
      int phase2 = e->hp <= e->maxhp / 2;
      if (e->cd > 0) --e->cd;
      else {
        e->cd = phase2 ? 40 : 65;
        int bx = e->x + 16, by = e->y + 16;
        spawn_bullet(bx - 12, by, -2, 0, 1);
        spawn_bullet(bx + 12, by, 2, 0, 1);
        spawn_bullet(bx, by - 12, 0, -2, 1);
        spawn_bullet(bx, by + 12, 0, 2, 1);
        if (phase2) {
          spawn_bullet(bx - 8, by - 8, -2, -2, 1);
          spawn_bullet(bx + 8, by - 8, 2, -2, 1);
          spawn_bullet(bx - 8, by + 8, -2, 2, 1);
          spawn_bullet(bx + 8, by + 8, 2, 2, 1);
        }
      }
      if ((g_frame & 3) == 0) {
        if (adx > 50) move_enemy(e, dx > 0 ? 1 : -1, 0);
        if (ady > 50) move_enemy(e, 0, dy > 0 ? 1 : -1);
      }
    }
  }
}

static void update_bullets(void) {
  for (int i = 0; i < MAX_BUL; ++i) {
    struct Bullet* b = &g_bu[i];
    if (!b->active) continue;
    b->x += b->vx;
    b->y += b->vy;
    --b->life;
    if (b->life <= 0 || b->x < 0 || b->y < 0 || b->x >= FIELD_W || b->y >= FIELD_H) {
      b->active = 0;
      continue;
    }
    if (b->hostile && g_invuln == 0 && g_dash == 0) {
      if (b->x >= g_px && b->x < g_px + 12 && b->y >= g_py && b->y < g_py + 12) {
        b->active = 0;
        hurt_player(8);
      }
    }
  }
}

static void enemy_touch_check(void) {
  if (g_invuln > 0 || g_dash > 0) return;
  for (int i = 0; i < MAX_ENE; ++i) {
    struct Enemy* e = &g_en[i];
    if (!e->active) continue;
    int ew = e->type == E_BOSS ? 32 : 12;
    int eh = e->type == E_BOSS ? 32 : 12;
    if (g_px < e->x + ew && g_px + 12 > e->x && g_py < e->y + eh && g_py + 12 > e->y) {
      int dmg = 8;
      if (e->type == E_BAT) dmg = 6;
      else if (e->type == E_SKEL) dmg = 12;
      else if (e->type == E_GHOST) dmg = 6;
      else if (e->type == E_BOSS) dmg = 16;
      hurt_player(dmg);
      return;
    }
  }
}

static void try_move_player(int dx, int dy) {
  if (dx != 0) {
    int nx = g_px + dx;
    if (nx < 0) nx = 0;
    if (nx > FIELD_W - 12) nx = FIELD_W - 12;
    if (!box_hits_wall(nx, g_py, 12, 12)) g_px = nx;
  }
  if (dy != 0) {
    int ny = g_py + dy;
    if (ny < 0) ny = 0;
    if (ny > FIELD_H - 12) ny = FIELD_H - 12;
    if (!box_hits_wall(g_px, ny, 12, 12)) g_py = ny;
  }
}

static void check_pickups(void) {
  for (int i = 0; i < MAX_ITE; ++i) {
    struct Item* it = &g_it[i];
    if (!it->active) continue;
    if (it->x + 8 > g_px && it->x < g_px + 12 && it->y + 8 > g_py && it->y < g_py + 12) {
      it->active = 0;
      if (it->type == I_COIN) { g_pcoins += 1 + irnd(3); g_score += 5; }
      else if (it->type == I_HEART) g_php = imin(g_pmaxhp, g_php + 25);
      else if (it->type == I_SWORD) g_patk += 1;
      spawn_particles(it->x + 4, it->y + 4, 5, 4);
    }
  }
}

static void update_play(struct GpxPad* p, int fireEdge, int dashEdge) {
  ++g_frame;
  if (g_bannerT > 0) --g_bannerT;
  if (g_invuln > 0) --g_invuln;
  if (g_dashCd > 0) --g_dashCd;
  update_particles();

  int dx = 0, dy = 0;
  if (p->left) dx -= 2;
  if (p->right) dx += 2;
  if (p->up) dy -= 2;
  if (p->down) dy += 2;

  if (dx < 0) g_pdir = 2;
  else if (dx > 0) g_pdir = 0;
  else if (dy < 0) g_pdir = 3;
  else if (dy > 0) g_pdir = 1;

  if (dashEdge && g_dashCd <= 0 && g_dash == 0) {
    g_dash = 8;
    g_dashCd = 55;
    g_dvx = 0; g_dvy = 0;
    if (p->left) g_dvx = -5; else if (p->right) g_dvx = 5;
    if (p->up) g_dvy = -5; else if (p->down) g_dvy = 5;
    if (g_dvx == 0 && g_dvy == 0) {
      if (g_pdir == 0) g_dvx = 5;
      else if (g_pdir == 1) g_dvy = 5;
      else if (g_pdir == 2) g_dvx = -5;
      else g_dvy = -5;
    }
  }

  if (g_dash > 0) {
    --g_dash;
    try_move_player(g_dvx, g_dvy);
    if ((g_frame & 1) == 0) spawn_particles(g_px + 6, g_py + 6, 1, 2);
  } else {
    try_move_player(dx, dy);
  }

  if (fireEdge && g_swing == 0) { g_swing = 10; g_swingHit = 0; }
  if (g_swing > 0) { --g_swing; update_swing_hits(); if (g_swing == 0) g_swingHit = 0; }

  check_pickups();
  update_enemies();
  enemy_touch_check();
  update_bullets();

  g_cleared = (count_alive() == 0);

  if (g_floor < 3) {
    if (g_cleared && !g_exitShown) {
      g_exitShown = 1;
      set_banner("PORTE OUVERTE", 60);
    }
    if (g_exitShown) {
      int ex = EXIT_GX * TILE;
      int ey = EXIT_GY * TILE;
      if (g_px + 12 > ex && g_px < ex + TILE && g_py + 12 > ey && g_py < ey + TILE) {
        g_transFloor = g_floor + 1;
        g_transT = 90;
        g_state = ST_TRANS;
      }
    }
  } else {
    if (g_winPending > 0) {
      --g_winPending;
      if (g_winPending == 0) {
        if (g_score > g_bestScore) g_bestScore = g_score;
        if (g_floor > g_bestFloor) g_bestFloor = g_floor;
        g_state = ST_WIN;
      }
    }
  }
}

static void draw_wall_tile(int gx, int gy) {
  int x = gx * TILE, y = FIELD_Y + gy * TILE;
  gpx_box(x, y, TILE, TILE, 66, 46, 36);
  gpx_box(x, y, TILE, 3, 100, 72, 54);
  gpx_box(x, y + TILE - 2, TILE, 2, 38, 26, 20);
}
static void draw_walls(void) {
  for (int gy = 0; gy < ROWS; ++gy)
    for (int gx = 0; gx < COLS; ++gx)
      if (g_grid[gy][gx] == G_WALL) draw_wall_tile(gx, gy);
}
static void draw_exit(void) {
  if (!g_exitShown || g_floor >= 3) return;
  int x = EXIT_GX * TILE, y = FIELD_Y + EXIT_GY * TILE;
  int glow = (g_frame >> 3) & 1;
  gpx_box(x + 2, y + 1, 12, 14, glow ? 180 : 140, glow ? 220 : 180, 255);
  gpx_box(x + 4, y + 3, 8, 12, 40, 60, 100);
  gpx_box(x + 5, y + 5, 6, 8, glow ? 255 : 200, 220, 100);
}
static void draw_floor(void) {
  gpx_box(0, FIELD_Y, FIELD_W, FIELD_H, 26, 28, 38);
  for (int y = 0; y < ROWS; y += 2)
    for (int x = 0; x < COLS; x += 2)
      gpx_box(x * TILE + 4, FIELD_Y + y * TILE + 4, 2, 2, 32, 34, 46);
}
static void draw_particles(void) {
  for (int i = 0; i < MAX_PAR; ++i) {
    if (g_pa[i].life <= 0) continue;
    int c = g_pa[i].col;
    int r = 255, g = 240, b = 180;
    if (c == 1) { r = 255; g = 140; b = 60; }
    else if (c == 2) { r = 100; g = 200; b = 255; }
    else if (c == 3) { r = 255; g = 80; b = 100; }
    else if (c == 4) { r = 200; g = 255; b = 140; }
    else if (c == 5) { r = 255; g = 180; b = 60; }
    int sz = g_pa[i].life > 15 ? 3 : (g_pa[i].life > 6 ? 2 : 1);
    gpx_box(g_pa[i].x, FIELD_Y + g_pa[i].y, sz, sz, r, g, b);
  }
}
static void draw_player(void) {
  if (g_invuln > 0 && ((g_frame >> 1) & 1)) return;
  int x = g_px, y = FIELD_Y + g_py;
  gpx_box(x + 2, y + 9, 3, 3, 30, 50, 110);
  gpx_box(x + 7, y + 9, 3, 3, 30, 50, 110);
  gpx_box(x + 2, y + 4, 8, 5, 60, 120, 220);
  gpx_box(x + 2, y + 6, 8, 1, 255, 210, 80);
  gpx_box(x, y + 5, 2, 3, 60, 120, 220);
  gpx_box(x + 10, y + 5, 2, 3, 60, 120, 220);
  gpx_box(x + 2, y, 8, 4, 180, 200, 220);
  gpx_box(x + 4, y + 1, 4, 2, 40, 40, 60);
  if (g_pdir == 0) gpx_box(x + 11, y + 1, 2, 2, 255, 120, 80);
  else if (g_pdir == 1) gpx_box(x + 5, y + 11, 2, 2, 255, 120, 80);
  else if (g_pdir == 2) gpx_box(x - 1, y + 1, 2, 2, 255, 120, 80);
  else gpx_box(x + 5, y - 2, 2, 2, 255, 120, 80);
  if (g_swing > 0) {
    int len = 14;
    if (g_pdir == 0) {
      gpx_box(x + 12, y + 4, len, 2, 220, 230, 245);
      gpx_box(x + 11, y + 3, 2, 4, 255, 210, 80);
    } else if (g_pdir == 1) {
      gpx_box(x + 5, y + 12, 2, len, 220, 230, 245);
      gpx_box(x + 4, y + 11, 4, 2, 255, 210, 80);
    } else if (g_pdir == 2) {
      gpx_box(x - len, y + 4, len, 2, 220, 230, 245);
      gpx_box(x - 1, y + 3, 2, 4, 255, 210, 80);
    } else {
      gpx_box(x + 5, y - len, 2, len, 220, 230, 245);
      gpx_box(x + 4, y - 1, 4, 2, 255, 210, 80);
    }
  }
}
static void draw_enemy(struct Enemy* e) {
  int x = e->x, y = FIELD_Y + e->y;
  int hurt = e->hurt > 0;
  if (e->type == E_SLIME) {
    int r = hurt ? 255 : 60, g = hurt ? 255 : 200, b = hurt ? 255 : 90;
    int hop = ((e->anim >> 3) & 1) ? 1 : 0;
    gpx_box(x + 1, y + 4 - hop, 10, 8, r, g, b);
    gpx_box(x + 3, y + 3 - hop, 6, 2, imin(255, r + 60), imin(255, g + 20), imin(255, b + 40));
    gpx_box(x + 3, y + 6 - hop, 2, 2, 30, 60, 30);
    gpx_box(x + 7, y + 6 - hop, 2, 2, 30, 60, 30);
    gpx_box(x + 4, y + 10 - hop, 4, 1, 30, 60, 30);
  } else if (e->type == E_BAT) {
    int r = hurt ? 255 : 180, g = hurt ? 255 : 100, b = hurt ? 255 : 220;
    int flap = (e->anim >> 2) & 1;
    gpx_box(x + 4, y + 4, 4, 4, r, g, b);
    if (flap) { gpx_box(x, y + 3, 4, 3, r, g, b); gpx_box(x + 8, y + 3, 4, 3, r, g, b); }
    else { gpx_box(x, y + 5, 4, 3, r, g, b); gpx_box(x + 8, y + 5, 4, 3, r, g, b); }
    gpx_box(x + 5, y + 5, 1, 1, 255, 240, 100);
    gpx_box(x + 6, y + 5, 1, 1, 255, 240, 100);
  } else if (e->type == E_SKEL) {
    int r = hurt ? 255 : 230, g = hurt ? 255 : 230, b = hurt ? 255 : 200;
    gpx_box(x + 2, y, 8, 5, r, g, b);
    gpx_box(x + 4, y + 2, 1, 2, 20, 20, 20);
    gpx_box(x + 7, y + 2, 1, 2, 20, 20, 20);
    gpx_box(x + 3, y + 5, 6, 5, r, g, b);
    gpx_box(x + 3, y + 7, 6, 1, 60, 50, 40);
    gpx_box(x + 3, y + 10, 2, 2, r, g, b);
    gpx_box(x + 7, y + 10, 2, 2, r, g, b);
  } else if (e->type == E_GHOST) {
    int r = hurt ? 255 : 150, g = hurt ? 255 : 220, b = hurt ? 255 : 240;
    int bob = ((e->anim >> 3) & 1) ? 1 : 0;
    gpx_box(x + 2, y + 1 + bob, 8, 8, r, g, b);
    gpx_box(x + 3, y + bob, 6, 2, imin(255, r + 60), imin(255, g + 20), 255);
    gpx_box(x + 2, y + 9 + bob, 2, 2, r, g, b);
    gpx_box(x + 5, y + 9 + bob, 2, 2, r, g, b);
    gpx_box(x + 8, y + 9 + bob, 2, 2, r, g, b);
    gpx_box(x + 4, y + 5 + bob, 1, 2, 30, 40, 60);
    gpx_box(x + 7, y + 5 + bob, 1, 2, 30, 40, 60);
  } else if (e->type == E_BOSS) {
    int r = hurt ? 255 : 180, g = hurt ? 255 : 40, b = hurt ? 255 : 60;
    int phase2 = e->hp <= e->maxhp / 2;
    gpx_box(x + 2, y, 6, 8, 100, 20, 40);
    gpx_box(x + 24, y, 6, 8, 100, 20, 40);
    gpx_box(x + 4, y + 4, 24, 24, r, g, b);
    gpx_box(x + 6, y + 6, 20, 4, imin(255, r + 40), imin(255, g + 30), imin(255, b + 30));
    gpx_box(x + 8, y + 10, 6, 6, 255, 220, 80);
    gpx_box(x + 18, y + 10, 6, 6, 255, 220, 80);
    gpx_box(x + 10, y + 12, 2, 2, 40, 20, 20);
    gpx_box(x + 20, y + 12, 2, 2, 40, 20, 20);
    gpx_box(x + 8, y + 20, 16, 4, 60, 15, 20);
    gpx_box(x + 10, y + 20, 2, 2, 240, 240, 220);
    gpx_box(x + 14, y + 20, 2, 2, 240, 240, 220);
    gpx_box(x + 18, y + 20, 2, 2, 240, 240, 220);
    gpx_box(x, y + 12, 4, 8, 140, 30, 45);
    gpx_box(x + 28, y + 12, 4, 8, 140, 30, 45);
    gpx_box(x + 6, y + 28, 6, 4, 100, 20, 35);
    gpx_box(x + 20, y + 28, 6, 4, 100, 20, 35);
    if (phase2 && ((e->anim >> 2) & 1))
      gpx_box(x + 8, y + 8, 16, 2, 255, 120, 80);
  }
}
static void draw_items(void) {
  for (int i = 0; i < MAX_ITE; ++i) {
    struct Item* it = &g_it[i];
    if (!it->active) continue;
    int x = it->x, y = FIELD_Y + it->y;
    int bob = ((g_frame >> 3) & 1) ? 1 : 0;
    if (it->type == I_COIN) {
      gpx_box(x + 2, y + 2 + bob, 6, 6, 255, 220, 80);
      gpx_box(x + 3, y + 3 + bob, 2, 2, 255, 255, 200);
      gpx_box(x + 5, y + 5 + bob, 2, 2, 200, 160, 40);
    } else if (it->type == I_HEART) {
      gpx_box(x + 1, y + 2 + bob, 3, 3, 255, 80, 100);
      gpx_box(x + 4, y + 2 + bob, 3, 3, 255, 80, 100);
      gpx_box(x + 1, y + 4 + bob, 6, 3, 255, 80, 100);
      gpx_box(x + 2, y + 7 + bob, 4, 1, 255, 80, 100);
      gpx_box(x + 3, y + 8 + bob, 2, 1, 255, 80, 100);
      gpx_box(x + 2, y + 3 + bob, 1, 1, 255, 200, 220);
    } else if (it->type == I_SWORD) {
      gpx_box(x + 3, y + 1 + bob, 2, 6, 220, 230, 245);
      gpx_box(x + 1, y + 4 + bob, 6, 1, 255, 210, 80);
      gpx_box(x + 3, y + 5 + bob, 2, 3, 140, 100, 60);
    }
  }
}
static void draw_bullets(void) {
  for (int i = 0; i < MAX_BUL; ++i) {
    struct Bullet* b = &g_bu[i];
    if (!b->active) continue;
    int x = b->x, y = FIELD_Y + b->y;
    gpx_box(x - 2, y - 2, 4, 4, 255, 120, 60);
    gpx_box(x - 1, y - 1, 2, 2, 255, 230, 180);
  }
}
static void draw_ui(void) {
  gpx_box(0, 0, 320, 20, 18, 20, 32);
  gpx_box(0, 19, 320, 1, 60, 80, 120);

  gpx_text(4, 6, "PV", 200, 220, 240, 1);
  int hpr = g_php > 50 ? 90 : (g_php > 25 ? 230 : 240);
  int hpg = g_php > 50 ? 200 : (g_php > 25 ? 190 : 80);
  int hpb = g_php > 50 ? 120 : (g_php > 25 ? 60 : 80);
  gpx_bar(22, 6, 76, 8, g_php, g_pmaxhp, hpr, hpg, hpb, 40, 30, 50);

  char floorTxt[16];
  floorTxt[0]='E'; floorTxt[1]='T'; floorTxt[2]='A'; floorTxt[3]='G'; floorTxt[4]='E';
  floorTxt[5]=' '; floorTxt[6]='0' + (g_floor % 10); floorTxt[7]=0;
  gpx_text_center(160, 6, floorTxt, 200, 220, 240, 1);

  gpx_text(240, 6, "OR", 255, 220, 80, 1);
  gpx_num(256, 6, (u32)g_pcoins, 255, 240, 140, 1);

  gpx_text(276, 6, "ATQ", 200, 220, 240, 1);
  gpx_num(296, 6, (u32)g_patk, 255, 220, 140, 1);

  for (int i = 0; i < MAX_ENE; ++i) {
    if (g_en[i].active && g_en[i].type == E_BOSS) {
      gpx_text_center(160, 24, "SEIGNEUR DES OMBRES", 255, 120, 140, 1);
      gpx_bar(100, 34, 120, 5, g_en[i].hp, g_en[i].maxhp, 255, 60, 90, 50, 20, 40);
      break;
    }
  }

  if (g_bannerT > 0 && g_banner[0]) {
    int w = gpx_text_width(g_banner, 1);
    gpx_box(160 - w / 2 - 8, 70, w + 16, 18, 10, 12, 26);
    gpx_box(160 - w / 2 - 8, 70, w + 16, 1, 255, 190, 90);
    gpx_text_center(160, 76, g_banner, 255, 224, 120, 1);
  }
}
static void draw_play_field(void) {
  draw_floor();
  draw_walls();
  draw_exit();
  draw_items();
  draw_bullets();
  for (int i = 0; i < MAX_ENE; ++i)
    if (g_en[i].active) draw_enemy(&g_en[i]);
  draw_particles();
  draw_player();
  draw_ui();
}
static void draw_title(void) {
  for (int i = 0; i < 12; ++i)
    gpx_box(0, i * 15, 320, 15, 8 + i * 2, 6 + i, 18 + i * 3);
  gpx_box(0, 130, 320, 50, 40, 30, 26);
  for (int i = 0; i < 10; ++i)
    gpx_box(i * 32, 120, 24, 10, 60, 44, 34);
  for (int i = 0; i < 4; ++i) {
    int x = 40 + i * 80;
    int flame = (g_frame >> 2) & 1;
    gpx_box(x, 100, 4, 20, 80, 60, 40);
    gpx_box(x - 2, 92 - flame * 4, 8, 10, 255, 140, 40);
    gpx_box(x, 94 - flame * 4, 4, 6, 255, 220, 120);
  }
  gpx_text_center(160, 40, "CRYPTE", 255, 220, 90, 3);
  gpx_text_center(160, 68, "DES OMBRES", 226, 236, 252, 2);
  gpx_text_center(160, 92, "ROGUELIKE ACTION", 130, 180, 230, 1);
  if ((g_frame >> 4) & 1)
    gpx_text_center(160, 148, "A : COMMENCER", 255, 224, 120, 1);
  gpx_text_center(160, 162, "B : QUITTER", 150, 166, 200, 1);
  gpx_text_center(160, 172, "VIRTIX STUDIO 2026", 100, 112, 144, 1);
  if (g_bestScore > 0) {
    gpx_text(6, 4, "RECORD", 150, 170, 210, 1);
    gpx_num(48, 4, (u32)g_bestScore, 255, 222, 110, 1);
    gpx_text(120, 4, "ETAGE", 150, 170, 210, 1);
    gpx_num(160, 4, (u32)g_bestFloor, 255, 222, 110, 1);
  }
}
static void draw_trans(void) {
  gpx_box(0, 0, 320, 180, 8, 10, 20);
  for (int i = 0; i < 20; ++i) {
    int x = (i * 37 + g_frame) % 320;
    int y = (i * 23) % 180;
    gpx_box(x, y, 1, 1, 60, 80, 120);
  }
  char buf[16];
  buf[0]='E'; buf[1]='T'; buf[2]='A'; buf[3]='G'; buf[4]='E'; buf[5]=' ';
  buf[6]='0' + (g_transFloor % 10); buf[7]=0;
  gpx_text_center(160, 76, buf, 226, 236, 252, 3);
  int bw = 120;
  int fill = (90 - g_transT) * bw / 90;
  if (fill < 0) fill = 0;
  if (fill > bw) fill = bw;
  gpx_box(100, 130, bw, 4, 60, 40, 50);
  gpx_box(100, 130, fill, 4, 255, 200, 100);
}
static void draw_win(void) {
  gpx_box(0, 0, 320, 180, 8, 10, 20);
  for (int i = 0; i < 40; ++i) {
    int x = (i * 37 + g_frame / 2) % 320;
    int y = (i * 23 + g_frame / 3) % 180;
    gpx_box(x, y, 2, 2, 255, 220, 100);
  }
  gpx_text_center(160, 30, "VICTOIRE", 255, 224, 90, 3);
  gpx_text_center(160, 64, "LE SEIGNEUR EST VAINCU", 226, 236, 252, 1);
  gpx_text_center(160, 82, "LA CRYPTE EST LIBEREE", 200, 220, 240, 1);
  gpx_text_center(160, 104, "SCORE", 150, 170, 210, 1);
  gpx_box(100, 116, 120, 10, 30, 30, 50);
  num_center(160, 118, (u32)g_score, 255, 230, 140);
  if (g_score > g_bestScore) {
    gpx_text_center(160, 132, "NOUVEAU RECORD", 255, 220, 80, 1);
  } else {
    gpx_text_center(160, 132, "RECORD", 150, 170, 210, 1);
    num_center(160, 144, (u32)g_bestScore, 255, 230, 140);
  }
  if ((g_frame >> 4) & 1)
    gpx_text_center(160, 158, "A : REJOUER", 255, 224, 120, 1);
  gpx_text_center(160, 172, "B : TITRE", 150, 166, 200, 1);
}
static void draw_lose(void) {
  gpx_box(0, 0, 320, 180, 8, 6, 16);
  for (int i = 0; i < 20; ++i) {
    int x = (i * 41 + g_frame) % 320;
    int y = (i * 29) % 180;
    gpx_box(x, y, 1, 1, 80, 30, 40);
  }
  gpx_text_center(160, 32, "VOUS ETES MORT", 240, 80, 100, 2);
  gpx_text_center(160, 62, "LA CRYPTE GARDE SES SECRETS", 200, 160, 170, 1);
  gpx_text_center(160, 90, "SCORE", 150, 170, 210, 1);
  gpx_box(100, 102, 120, 10, 30, 30, 50);
  num_center(160, 104, (u32)g_score, 255, 230, 140);
  gpx_text_center(160, 122, "ETAGE ATTEINT", 150, 170, 210, 1);
  gpx_box(140, 134, 40, 10, 30, 30, 50);
  num_center(160, 136, (u32)g_floor, 255, 230, 140);
  if ((g_frame >> 4) & 1)
    gpx_text_center(160, 158, "A : REESSAYER", 255, 224, 120, 1);
}

static void save_best(void) {
  u32 data[2];
  data[0] = (u32)g_bestScore;
  data[1] = (u32)g_bestFloor;
  gpx_save_write(data, 8);
}
static void load_best(void) {
  u32 data[2];
  data[0] = 0; data[1] = 0;
  if (gpx_save_load(data, 8) >= 8) {
    g_bestScore = (int)data[0];
    g_bestFloor = (int)data[1];
  }
}

static void start_game(void) {
  g_floor = 1;
  g_score = 0;
  g_php = 100;
  g_pmaxhp = 100;
  g_patk = 2;
  g_pcoins = 0;
  g_pdir = 3;
  g_swing = 0; g_swingHit = 0;
  g_invuln = 0;
  g_dash = 0; g_dashCd = 0;
  g_winPending = 0;
  generate_floor(1);
  g_state = ST_PLAY;
}
static void enter_next_floor(void) {
  g_php = imin(g_pmaxhp, g_php + 20);
  generate_floor(g_transFloor);
  g_state = ST_PLAY;
}

void _start(void) {
  load_best();
  g_frame = 0;
  g_state = ST_TITLE;
  int prevFire = 0, prevDash = 0;
  for (int gy = 0; gy < ROWS; ++gy)
    for (int gx = 0; gx < COLS; ++gx)
      g_grid[gy][gx] = G_EMPTY;

  for (;;) {
    struct GpxPad p;
    gpx_read_pad(&p);
    int fireEdge = p.fire && !prevFire;
    int dashEdge = p.dash && !prevDash;

    if (g_state == ST_TITLE) {
      ++g_frame;
      if (fireEdge) start_game();
      else if (dashEdge) { gpx_quit(); return; }
    } else if (g_state == ST_TRANS) {
      ++g_frame;
      --g_transT;
      if (g_transT <= 0) enter_next_floor();
    } else if (g_state == ST_PLAY) {
      update_play(&p, fireEdge, dashEdge);
    } else if (g_state == ST_WIN) {
      ++g_frame;
      if (fireEdge || dashEdge) { save_best(); g_state = ST_TITLE; }
    } else if (g_state == ST_LOSE) {
      ++g_frame;
      if (fireEdge || dashEdge) { save_best(); g_state = ST_TITLE; }
    }

    if (g_state == ST_TITLE) draw_title();
    else if (g_state == ST_TRANS) draw_trans();
    else if (g_state == ST_PLAY) draw_play_field();
    else if (g_state == ST_WIN) draw_win();
    else if (g_state == ST_LOSE) draw_lose();

    gpx_frame();
    prevFire = p.fire;
    prevDash = p.dash;
  }
}
