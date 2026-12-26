// Copyright (c) 2026 VIRTIX STUDIO. Tous droits reserves.
// Moteur GPX d'un niveau 3D/2.5D (.gpx25) : le code est fixe, les donnees du
// niveau sont ajoutees apres le binaire et pointees par g_scene_ptr (0x11223344).
#include "gpxlib.h"

#define FP 256
#define MAGIC_PTR 0x11223344u

enum { T_GRASS = 0, T_STONE = 1, T_WOOD = 2, T_WATER = 3, T_LAVA = 4, T_WALL = 5 };
enum { O_SPAWN = 0, O_COIN = 1, O_SLIME = 2, O_CRATE = 3, O_GOAL = 4, O_HEART = 5, O_SPIKE = 6 };
enum { M_ADVENTURE = 0, M_RACE = 1, M_ARENA = 2, M_SMASH = 3 };

struct SObj { u32 type; s32 x; s32 y; };
struct SceneData {
  s32 cols, rows, mode, timeLimit, objCount, nameLen;
  u8 kinds[1024];
  u8 heights[1024];
  struct SObj objs[1];
};

static struct SceneData* volatile g_scene_ptr = (struct SceneData*)MAGIC_PTR;

#define MAXOBJ 2048
static u8 g_active[MAXOBJ];
static s32 g_cols, g_rows, g_mode, g_timeLimit, g_objCount, g_maxH;
static const char* g_name;

static s32 g_px, g_py, g_fx, g_fy;
static s32 g_hearts, g_score, g_invuln, g_attackT, g_attackCd, g_dashT, g_dashCd;
static s32 g_timeFrames, g_coinsTotal, g_coinsGot, g_slimesTotal, g_slimesLeft;
static s32 g_cratesTotal, g_cratesLeft, g_hasGoal, g_won, g_lost, g_flash;
static s32 g_prevFire, g_prevDash, g_prevConfirm;
static s32 g_state;  // 0 = titre, 1 = jeu
static s32 g_ticks;
static u32 g_rng;

// Particules et etoiles.
#define NPART 32
static s32 pt_x[NPART], pt_y[NPART], pt_vx[NPART], pt_vy[NPART], pt_life[NPART], pt_col[NPART];
#define NSTAR 56
static s32 st_x[NSTAR], st_y[NSTAR], st_s[NSTAR];

static const struct SObj* obj_at(int i) { return &g_scene_ptr->objs[i]; }

static int cell_idx(int c, int r) { return r * g_cols + c; }
static int inside(int c, int r) { return c >= 0 && r >= 0 && c < g_cols && r < g_rows; }
static int kind_at(int c, int r) { return inside(c, r) ? g_scene_ptr->kinds[cell_idx(c, r)] : T_GRASS; }
static int height_at(int c, int r) { return inside(c, r) ? g_scene_ptr->heights[cell_idx(c, r)] : 0; }
static int walkable_kind(int k) { return k != T_WATER && k != T_LAVA && k != T_WALL; }
static int abs_i(int v) { return v < 0 ? -v : v; }
static s32 rnd(void) {
  u32 x = g_rng;
  x ^= x << 13; x ^= x >> 17; x ^= x << 5;
  g_rng = x;
  return (s32)(x & 0x7FFF);
}

static s32 floor_h(int fx, int fy) {
  int c = fx >> 8, r = fy >> 8;
  return height_at(c, r) * 5;
}
static int near_crate(int fx, int fy) {
  for (int i = 0; i < g_objCount; ++i) {
    if (!g_active[i]) continue;
    const struct SObj* o = obj_at(i);
    if (o->type != O_CRATE) continue;
    int dx = o->x - fx, dy = o->y - fy;
    if (dx > -88 && dx < 88 && dy > -88 && dy < 88 && dx * dx + dy * dy < 78 * 78) return i;
  }
  return -1;
}
static int can_enter(int nx, int ny, int breakCrate) {
  if (nx < 62 || ny < 62 || nx > g_cols * FP - 62 || ny > g_rows * FP - 62) return 0;
  int c = nx >> 8, r = ny >> 8;
  if (!inside(c, r)) return 0;
  int k = kind_at(c, r);
  if (k == T_WALL || k == T_WATER || k == T_LAVA) return 0;
  int ch = height_at(g_px >> 8, g_py >> 8), nh = height_at(c, r);
  if (nh > ch + 1) return 0;
  int ci = near_crate(nx, ny);
  if (ci >= 0) {
    if (breakCrate) {
      g_active[ci] = 0;
      if (g_cratesLeft > 0) --g_cratesLeft;
      g_score += 50;
      return 1;
    }
    return 0;
  }
  return 1;
}

static void burst(int x, int y, int n, int col) {
  for (int i = 0; i < n; ++i) {
    int slot = -1;
    for (int k = 0; k < NPART; ++k) if (pt_life[k] <= 0) { slot = k; break; }
    if (slot < 0) slot = i % NPART;
    pt_x[slot] = x * 16; pt_y[slot] = y * 16;
    pt_vx[slot] = ((rnd() & 7) - 4) * 16;
    pt_vy[slot] = ((rnd() & 7) - 4) * 16;
    pt_life[slot] = 10 + (rnd() & 15);
    pt_col[slot] = col;
  }
}

static void update_particles(void) {
  for (int i = 0; i < NPART; ++i) {
    if (pt_life[i] <= 0) continue;
    --pt_life[i];
    pt_x[i] += pt_vx[i]; pt_y[i] += pt_vy[i];
  }
}

static int goal_open(void) {
  if (g_mode == M_RACE) return 1;
  if (g_mode == M_ARENA) return g_slimesLeft <= 0;
  if (g_mode == M_SMASH) return g_cratesLeft <= 0;
  return g_coinsGot >= g_coinsTotal;
}

static void hurt(void) {
  if (g_invuln > 0 || g_won || g_lost || g_dashT > 0) return;
  --g_hearts;
  g_invuln = 75;
  g_attackT = 0;
  g_flash = 6;
  burst(g_px >> 8, (g_py >> 8) - 8, 8, 3);
  if (g_hearts <= 0) { g_hearts = 0; g_lost = 1; }
}

static void init_objects(void) {
  g_cols = g_scene_ptr->cols; g_rows = g_scene_ptr->rows;
  g_mode = g_scene_ptr->mode; g_timeLimit = g_scene_ptr->timeLimit;
  g_objCount = g_scene_ptr->objCount;
  if (g_cols < 1) g_cols = 1;
  if (g_cols > 32) g_cols = 32;
  if (g_rows < 1) g_rows = 1;
  if (g_rows > 32) g_rows = 32;
  if (g_mode < 0 || g_mode > 3) g_mode = 0;
  if (g_timeLimit < 10) g_timeLimit = 10;
  if (g_objCount > MAXOBJ) g_objCount = MAXOBJ;
  int n = g_cols * g_rows;
  g_maxH = 0;
  for (int i = 0; i < n; ++i) { int h = g_scene_ptr->heights[i]; if (h > g_maxH) g_maxH = h; }
  g_name = (const char*)(&g_scene_ptr->objs[g_objCount]);
  g_coinsTotal = g_coinsGot = g_slimesTotal = g_slimesLeft = 0;
  g_cratesTotal = g_cratesLeft = 0;
  g_hasGoal = 0;
  int sx = -1, sy = -1;
  for (int i = 0; i < g_objCount; ++i) {
    const struct SObj* o = obj_at(i);
    g_active[i] = 1;
    if (o->type == O_SPAWN && sx < 0) { sx = o->x; sy = o->y; }
    if (o->type == O_COIN) ++g_coinsTotal;
    if (o->type == O_SLIME) { ++g_slimesTotal; ++g_slimesLeft; }
    if (o->type == O_CRATE) { ++g_cratesTotal; ++g_cratesLeft; }
    if (o->type == O_GOAL) g_hasGoal = 1;
  }
  if (sx < 0) {
    for (int r = 0; r < g_rows && sx < 0; ++r)
      for (int c = 0; c < g_cols; ++c)
        if (walkable_kind(kind_at(c, r)) && height_at(c, r) == 0) { sx = c * FP + 128; sy = r * FP + 128; break; }
  }
  if (sx < 0) { sx = 128; sy = 128; }
  g_px = sx; g_py = sy; g_fx = 0; g_fy = 1;
  g_hearts = 3; g_score = 0; g_invuln = 0; g_attackT = 0; g_attackCd = 0;
  g_dashT = 0; g_dashCd = 0; g_timeFrames = 0; g_won = 0; g_lost = 0; g_flash = 0;
  for (int i = 0; i < NPART; ++i) pt_life[i] = 0;
}

static void reset_run(void) {
  init_objects();
  g_state = 1;
}

static void attack_now(void) {
  g_attackT = 8; g_attackCd = 18;
  int pxc = g_px, pyc = g_py;
  for (int i = 0; i < g_objCount; ++i) {
    if (!g_active[i]) continue;
    const struct SObj* o = obj_at(i);
    if (o->type != O_SLIME && o->type != O_CRATE) continue;
    int dx = o->x - pxc, dy = o->y - pyc;
    int lim = o->type == O_SLIME ? 294 : 307;
    if (dx > -lim && dx < lim && dy > -lim && dy < lim && dx * dx + dy * dy < lim * lim) {
      g_active[i] = 0;
      if (o->type == O_SLIME) {
        if (g_slimesLeft > 0) --g_slimesLeft;
        g_score += 200;
        burst(o->x >> 8, (o->y >> 8) - 8, 8, 1);
      } else {
        if (g_cratesLeft > 0) --g_cratesLeft;
        g_score += 50;
        burst(o->x >> 8, (o->y >> 8) - 6, 5, 4);
      }
    }
  }
}

static void update_game(struct GpxPad* p) {
  if (g_won || g_lost) return;
  ++g_timeFrames; ++g_ticks;
  if (g_invuln > 0) --g_invuln;
  if (g_attackT > 0) --g_attackT;
  if (g_attackCd > 0) --g_attackCd;
  if (g_dashT > 0) --g_dashT;
  if (g_dashCd > 0) --g_dashCd;
  if (g_flash > 0) --g_flash;
  update_particles();

  if (g_mode == M_RACE && g_timeFrames >= g_timeLimit * 60) {
    g_lost = 1;
    return;
  }
  if (p->fire && g_attackCd <= 0) attack_now();
  if (p->dash && g_dashCd <= 0) {
    g_dashT = 9; g_dashCd = 34;
    if (g_fx == 0 && g_fy == 0) { g_fx = 1; g_fy = 0; }
    if (g_invuln < 14) g_invuln = 14;
  }

  if (g_dashT > 0) {
    int nx = g_px + g_fx * 24, ny = g_py + g_fy * 24;
    if (can_enter(nx, g_py, 1)) g_px = nx;
    if (can_enter(g_px, ny, 1)) g_py = ny;
  } else {
    int sx = (p->right ? 1 : 0) - (p->left ? 1 : 0);
    int sy = (p->down ? 1 : 0) - (p->up ? 1 : 0);
    int wx = sx + sy, wy = sy - sx;
    if (wx > -2 && wx < 2 && wy > -2 && wy < 2) {
      int step = 10;
      if (wx > 0) g_fx = 1; else if (wx < 0) g_fx = -1;
      if (wy > 0) g_fy = 1; else if (wy < 0) g_fy = -1;
      int dx = wx * step, dy = wy * step;
      if (wx != 0 && wy != 0) { dx = wx * 7; dy = wy * 7; }
      if (dx != 0 && can_enter(g_px + dx, g_py, 0)) g_px += dx;
      if (dy != 0 && can_enter(g_px, g_py + dy, 0)) g_py += dy;
    }
  }

  // Slimes : poursuite lente, contact blessant (ou elimines par le dash).
  for (int i = 0; i < g_objCount; ++i) {
    if (!g_active[i]) continue;
    const struct SObj* o = obj_at(i);
    if (o->type != O_SLIME) continue;
    struct SObj* m = (struct SObj*)o;
    int dx = g_px - m->x, dy = g_py - m->y;
    int d2 = dx * dx + dy * dy;
    if (d2 > 150 * 150) {
      int mx = m->x, my = m->y;
      if (dx > 4) mx += 3; else if (dx < -4) mx -= 3;
      if (dy > 4) my += 3; else if (dy < -4) my -= 3;
      int c = mx >> 8, r = my >> 8;
      if (inside(c, r) && walkable_kind(kind_at(c, r)) && height_at(c, r) <= 1 && near_crate(mx, my) < 0) {
        m->x = mx; m->y = my;
      }
      dx = g_px - m->x; dy = g_py - m->y; d2 = dx * dx + dy * dy;
    }
    if (d2 < 161 * 161) {
      if (g_dashT > 0) {
        g_active[i] = 0;
        if (g_slimesLeft > 0) --g_slimesLeft;
        g_score += 200;
        burst(m->x >> 8, (m->y >> 8) - 8, 8, 1);
      } else {
        hurt();
      }
    }
  }

  // Objets : pieces, coeurs, pics, sortie.
  for (int i = 0; i < g_objCount; ++i) {
    if (!g_active[i]) continue;
    const struct SObj* o = obj_at(i);
    int dx = o->x - g_px, dy = o->y - g_py;
    int d2 = dx * dx + dy * dy;
    if (o->type == O_COIN && d2 < 141 * 141) {
      g_active[i] = 0; ++g_coinsGot; g_score += 100;
      burst(o->x >> 8, (o->y >> 8) - 8, 5, 2);
    } else if (o->type == O_HEART && d2 < 141 * 141 && g_hearts < 3) {
      g_active[i] = 0; ++g_hearts; g_score += 100;
      burst(o->x >> 8, (o->y >> 8) - 8, 5, 3);
    } else if (o->type == O_SPIKE && d2 < 108 * 108) {
      hurt();
    } else if (o->type == O_GOAL && d2 < 174 * 174 && goal_open()) {
      g_won = 1; g_score += 500;
      if (g_mode == M_RACE) g_score += ((g_timeLimit * 60 - g_timeFrames) >> 5) * 10;
      burst(o->x >> 8, (o->y >> 8) - 12, 12, 5);
    }
  }
  if (!g_won && !g_lost && !g_hasGoal) {
    if (g_mode == M_ARENA && g_slimesTotal > 0 && g_slimesLeft <= 0) { g_won = 1; g_score += 500; }
    else if (g_mode == M_SMASH && g_cratesTotal > 0 && g_cratesLeft <= 0) { g_won = 1; g_score += 500; }
    else if (g_mode == M_ADVENTURE) {
      if (g_coinsTotal > 0 && g_coinsGot >= g_coinsTotal) { g_won = 1; g_score += 500; }
      else if (g_coinsTotal == 0 && g_slimesTotal > 0 && g_slimesLeft <= 0) { g_won = 1; g_score += 500; }
    }
  }
}

// ------------------------------------------------------------ affichage
static void tile_rgb(int k, int checker, int h, int* r, int* g, int* b) {
  int R = 104, G = 178, B = 86;
  if (k == T_STONE) { R = 150; G = 156; B = 172; }
  else if (k == T_WOOD) { R = 176; G = 126; B = 78; }
  else if (k == T_WATER) { R = 54; G = 136; B = 220; }
  else if (k == T_LAVA) { R = 232; G = 92; B = 48; }
  else if (k == T_WALL) { R = 92; G = 100; B = 124; }
  int f = 256 - (checker ? 16 : 0) + (h > 3 ? 12 : h * 3);
  *r = (R * f) >> 8; *g = (G * f) >> 8; *b = (B * f) >> 8;
}

static int g_vx, g_vy;  // origine de projection

static void draw_tile(int c, int r, int ox, int oy) {
  int k = kind_at(c, r);
  int h = height_at(c, r);
  if (k == T_WALL && h < 2) h = 2;
  int px = ox + (c - r) * 7;
  int topY = oy + (c + r) * 4 - h * 5 - 5;
  int rr, gg, bb;
  tile_rgb(k, (c + r) & 1, h, &rr, &gg, &bb);
  // Face laterale (profondeur) puis dessus : effet bloc 3D.
  gpx_box(px - 6, topY + 7, 12, 4 + h * 5, rr * 55 >> 8, gg * 55 >> 8, bb * 55 >> 8);
  gpx_box(px - 8, topY, 16, 11, rr, gg, bb);
  if (k == T_GRASS) gpx_box(px - 3, topY + 3, 6, 2, rr - 24, gg - 22, bb - 16);
  else if (k == T_STONE) gpx_box(px - 4, topY + 4, 8, 1, rr + 18, gg + 18, bb + 20);
  else if (k == T_WOOD) gpx_box(px - 6, topY + 5, 12, 1, rr - 44, gg - 32, bb - 20);
  else if (k == T_WATER) {
    int sh = ((g_ticks >> 3) + c * 3 + r * 2) & 7;
    gpx_box(px - 5 + sh, topY + 4, 6, 1, 160, 214, 255);
  } else if (k == T_LAVA) {
    int sh = (g_ticks + c * 5) & 3;
    gpx_box(px - 3 + sh, topY + 4, 5, 2, 255, 190, 66);
  } else if (k == T_WALL) {
    gpx_box(px - 7, topY + 3, 14, 1, rr + 20, gg + 20, bb + 24);
    gpx_box(px - 1, topY + 4, 1, 6, rr - 30, gg - 30, bb - 26);
  }
}

static void draw_scene_tiles(int ox, int oy, int overlayTint) {
  (void)overlayTint;
  for (int sum = 0; sum <= g_cols + g_rows - 2; ++sum) {
    int c0 = sum - (g_rows - 1); if (c0 < 0) c0 = 0;
    int c1 = sum; if (c1 > g_cols - 1) c1 = g_cols - 1;
    for (int c = c0; c <= c1; ++c) draw_tile(c, sum - c, ox, oy);
  }
}

static void draw_shapes(int ox, int oy) {
  // Tri par profondeur (x + y) : objet + joueur.
  int order[2048];
  int n = 0;
  for (int i = 0; i < g_objCount && n < 2047; ++i) {
    if (!g_active[i]) continue;
    int t = obj_at(i)->type;
    if (t == O_SPAWN) continue;
    order[n++] = i + 1;
  }
  if (g_state == 1 && n < 2047) order[n++] = 0;  // 0 = joueur
  for (int i = 1; i < n; ++i) {
    int v = order[i];
    int key = v == 0 ? (g_px + g_py) : (obj_at(v - 1)->x + obj_at(v - 1)->y);
    int j = i - 1;
    while (j >= 0) {
      int k = order[j];
      int kk = k == 0 ? (g_px + g_py) : (obj_at(k - 1)->x + obj_at(k - 1)->y);
      if (kk <= key) break;
      order[j + 1] = k; --j;
    }
    order[j + 1] = v;
  }
  for (int oi = 0; oi < n; ++oi) {
    int id = order[oi];
    if (id == 0) {
      // Joueur : petit heros bleu.
      int fx = g_px, fy = g_py;
      int sx = ox + ((fx - fy) >> 8) * 7;
      int sy = oy + ((fx + fy) >> 8) * 4 - floor_h(fx, fy);
      if (g_invuln > 0 && ((g_ticks >> 1) & 1)) continue;
      int bob = ((g_ticks >> 3) & 1);
      gpx_box(sx - 5, sy - 2, 10, 3, 18, 24, 40);
      gpx_box(sx - 4, sy - 13 - bob, 8, 11, 72, 126, 232);
      gpx_box(sx - 2, sy - 13 - bob, 4, 11, 124, 170, 250);
      gpx_box(sx - 4, sy - 17 - bob, 8, 4, 238, 84, 72);
      gpx_box(sx - 3, sy - 12 - bob, 2, 2, 244, 198, 150);
      gpx_box(sx + 1, sy - 12 - bob, 2, 2, 244, 198, 150);
      if (g_dashT > 0) {
        gpx_box(sx - g_fx * 8 - (g_fx < 0 ? 6 : 0), sy - 9, 6, 4, 120, 210, 255);
      }
      if (g_attackT > 0) {
        int ax = sx + g_fx * 12 - (g_fx < 0 ? 6 : 0);
        int ay = sy - 8 + g_fy * 6 - 3;
        gpx_box(ax, ay, 6, 6, 255, 240, 190);
        gpx_box(ax + 1, ay + 1, 4, 4, 255, 180, 70);
      }
      continue;
    }
    const struct SObj* o = obj_at(id - 1);
    int sx = ox + ((o->x - o->y) >> 8) * 7;
    int sy = oy + ((o->x + o->y) >> 8) * 4 - floor_h(o->x, o->y);
    int t = o->type;
    if (t == O_COIN) {
      int bob = ((g_ticks >> 2) + id) & 1;
      gpx_box(sx - 3, sy - 8 - bob, 6, 7, 178, 122, 26);
      gpx_box(sx - 2, sy - 10 - bob, 4, 8, 250, 210, 54);
      gpx_box(sx - 1, sy - 8 - bob, 2, 4, 255, 244, 180);
    } else if (t == O_SLIME) {
      int sq = ((g_ticks >> 2) + id) & 1;
      gpx_box(sx - 6, sy - 8 - sq, 12, 8, 148, 42, 112);
      gpx_box(sx - 5, sy - 10 - sq, 10, 9, 216, 82, 158);
      gpx_box(sx - 4, sy - 8 - sq, 2, 2, 20, 16, 28);
      gpx_box(sx + 2, sy - 8 - sq, 2, 2, 20, 16, 28);
      gpx_box(sx - 3, sy - 12 - sq, 5, 2, 255, 184, 226);
    } else if (t == O_CRATE) {
      gpx_box(sx - 6, sy - 11, 12, 12, 132, 88, 48);
      gpx_box(sx - 5, sy - 13, 10, 11, 204, 150, 86);
      gpx_box(sx - 5, sy - 9, 10, 1, 104, 66, 34);
      gpx_box(sx - 1, sy - 13, 1, 11, 104, 66, 34);
    } else if (t == O_GOAL) {
      int pulse = (g_ticks >> 3) & 3;
      int open = goal_open();
      int r0 = open ? 72 : 70, g0 = open ? 214 : 84, b0 = open ? 228 : 104;
      gpx_box(sx - 8, sy - 22, 16, 18, 20, 44, 66);
      gpx_box(sx - 6 - pulse, sy - 20, 12 + pulse * 2, 16, r0, g0, b0);
      gpx_box(sx - 3, sy - 18, 6, 12, 16, 30, 52);
      gpx_box(sx - 8, sy - 5, 16, 3, r0, g0, b0);
    } else if (t == O_HEART) {
      int bob = ((g_ticks >> 2) + id) & 1;
      gpx_box(sx - 5, sy - 10 - bob, 5, 4, 208, 52, 86);
      gpx_box(sx, sy - 10 - bob, 5, 4, 208, 52, 86);
      gpx_box(sx - 4, sy - 7 - bob, 8, 3, 232, 74, 108);
      gpx_box(sx - 2, sy - 4 - bob, 4, 2, 208, 52, 86);
    } else if (t == O_SPIKE) {
      gpx_box(sx - 8, sy - 2, 16, 3, 76, 82, 102);
      gpx_box(sx - 6, sy - 8, 4, 7, 198, 206, 222);
      gpx_box(sx - 1, sy - 10, 4, 9, 226, 232, 246);
      gpx_box(sx + 4, sy - 8, 4, 7, 176, 184, 204);
    }
  }
}

static void draw_particles(int ox, int oy) {
  for (int i = 0; i < NPART; ++i) {
    if (pt_life[i] <= 0) continue;
    int wx = pt_x[i] >> 4, wy = pt_y[i] >> 4;
    int px = ox + (wx - wy) * 7;
    int py = oy + (wx + wy) * 4 - 8;
    int c = pt_col[i];
    int r = 255, g = 230, b = 180;
    if (c == 1) { r = 255; g = 120; b = 160; }
    else if (c == 2) { g = 214; b = 60; }
    else if (c == 3) { r = 246; g = 96; b = 128; }
    else if (c == 4) { r = 204; g = 150; b = 86; }
    else if (c == 5) { r = 90; g = 220; b = 236; }
    gpx_box(px, py, 2, 2, r, g, b);
  }
}

static char* app_str(char* d, const char* s) { while (*s) *d++ = *s++; *d = 0; return d; }
static char* app_num(char* d, u32 v) {
  static const u32 pw[10] = {1000000000u,100000000u,10000000u,1000000u,100000u,10000u,1000u,100u,10u,1u};
  static const char digs[] = "0123456789";
  int started = 0;
  for (int i = 0; i < 10; ++i) {
    int n = 0;
    while (v >= pw[i]) { v -= pw[i]; ++n; }
    if (n > 0 || started || i == 9) { *d++ = digs[n]; started = 1; }
  }
  *d = 0;
  return d;
}
static const char* mode_label(int m) {
  if (m == M_RACE) return "COURSE";
  if (m == M_ARENA) return "ARENE";
  if (m == M_SMASH) return "CASSE";
  return "AVENTURE";
}

static void draw_hud(void) {
  gpx_box(0, 0, 320, 17, 8, 10, 20);
  gpx_box(0, 17, 320, 1, 96, 148, 255);
  char name[18];
  int i = 0;
  if (g_name) while (i < 17 && g_name[i]) { name[i] = g_name[i]; ++i; }
  name[i] = 0;
  gpx_text(4, 5, name, 200, 214, 240, 1);
  // Coeurs a droite.
  for (int k = 0; k < 3; ++k) {
    int hx = 320 - 108 + k * 10, hy = 5;
    int on = k < g_hearts;
    gpx_box(hx, hy, 3, 2, on ? 240 : 46, on ? 74 : 50, on ? 108 : 70);
    gpx_box(hx + 3, hy, 3, 2, on ? 240 : 46, on ? 74 : 50, on ? 108 : 70);
    gpx_box(hx, hy + 2, 6, 2, on ? 208 : 40, on ? 52 : 44, on ? 86 : 62);
    gpx_box(hx + 1, hy + 4, 4, 1, on ? 208 : 40, on ? 52 : 44, on ? 86 : 62);
  }
  char buf[64];
  char* p = app_str(buf, "SCORE ");
  app_num(p, (u32)g_score);
  gpx_text(212, 5, buf, 255, 222, 110, 1);
  // Ligne objectif.
  p = buf;
  if (g_mode == M_RACE) {
    int left = g_timeLimit - g_timeFrames / 60;
    if (left < 0) left = 0;
    p = app_str(p, "TEMPS "); p = app_num(p, (u32)left); p = app_str(p, "S");
  } else if (g_mode == M_ARENA) {
    p = app_str(p, "SLIMES "); p = app_num(p, (u32)(g_slimesTotal - g_slimesLeft));
    p = app_str(p, "/"); p = app_num(p, (u32)g_slimesTotal);
  } else if (g_mode == M_SMASH) {
    p = app_str(p, "CAISSES "); p = app_num(p, (u32)(g_cratesTotal - g_cratesLeft));
    p = app_str(p, "/"); p = app_num(p, (u32)g_cratesTotal);
  } else {
    p = app_str(p, "PIECES "); p = app_num(p, (u32)g_coinsGot);
    p = app_str(p, "/"); p = app_num(p, (u32)g_coinsTotal);
  }
  (void)p;
  gpx_text(4, 21, buf, 186, 204, 238, 1);
  if (!g_won && !g_lost && g_timeFrames < 480)
    gpx_text_center(160, 170, "A ATTAQUE  B DASH", 150, 166, 200, 1);
}

static void draw_title(int ox, int oy) {
  // Fond etoile.
  for (int i = 0; i < 12; ++i) {
    int r = 10 + (i * 8) / 11, g = 14 + (i * 10) / 11, b = 30 + (i * 18) / 11;
    gpx_box(0, i * 15, 320, 16, r, g, b);
  }
  for (int i = 0; i < NSTAR; ++i) {
    int c = 60 + (i & 3) * 12;
    gpx_box(st_x[i], st_y[i], (i & 7) == 0 ? 2 : 1, 1, c, c + 30, c + 60);
  }
  draw_scene_tiles(ox, oy, 1);

  gpx_box(36, 44, 248, 100, 10, 14, 28);
  gpx_box(36, 44, 248, 2, 96, 148, 255);
  gpx_box(36, 142, 248, 2, 96, 148, 255);
  char name[48];
  int i = 0;
  if (g_name) while (i < 47 && g_name[i]) { name[i] = g_name[i]; ++i; }
  name[i] = 0;
  int sc = 2;
  if (gpx_text_width(name, 2) > 224) sc = 1;
  gpx_text_center(160, 56 + (sc == 1 ? 6 : 0), name, 236, 240, 250, sc);
  gpx_text_center(160, 84, mode_label(g_mode), 96, 180, 255, 1);
  if (g_mode == M_RACE) gpx_text_center(160, 98, "ATTEINS LA SORTIE A TEMPS", 190, 206, 238, 1);
  else if (g_mode == M_ARENA) gpx_text_center(160, 98, "ELIMINE TOUS LES SLIMES", 190, 206, 238, 1);
  else if (g_mode == M_SMASH) gpx_text_center(160, 98, "CASSE TOUTES LES CAISSES", 190, 206, 238, 1);
  else gpx_text_center(160, 98, "RAMASSE LES PIECES ET SORS", 190, 206, 238, 1);
  if ((g_ticks >> 4) & 1) gpx_text_center(160, 122, "A JOUER", 255, 222, 110, 1);
  gpx_text_center(160, 134, "B QUITTER", 150, 166, 200, 1);
}

static void draw_overlay(void) {
  gpx_box(64, 60, 192, 72, 10, 12, 24);
  gpx_box(64, 60, 192, 2, g_won ? 255 : 230, g_won ? 210 : 80, g_won ? 90 : 90);
  gpx_box(64, 130, 192, 2, g_won ? 255 : 230, g_won ? 210 : 80, g_won ? 90 : 90);
  gpx_text_center(160, 70, g_won ? "NIVEAU TERMINE" : "PERDU", g_won ? 255 : 240, g_won ? 216 : 90, g_won ? 90 : 110, 2);
  char buf[32];
  char* p = app_str(buf, "SCORE "); app_num(p, (u32)g_score);
  gpx_text_center(160, 92, buf, 220, 228, 246, 1);
  gpx_text_center(160, 112, "A REJOUER", 255, 222, 110, 1);
  gpx_text_center(160, 122, "B TITRE", 150, 166, 200, 1);
}

void _start(void) {
  init_objects();
  g_rng = 0x51A7C3u;
  for (int i = 0; i < NSTAR; ++i) { st_x[i] = rnd() % 316; st_y[i] = rnd() % 176; st_s[i] = 1 + (rnd() & 3); }
  for (int i = 0; i < NPART; ++i) pt_life[i] = 0;
  g_state = 0;
  g_ticks = 0;
  g_prevFire = g_prevDash = g_prevConfirm = 0;
  for (;;) {
    struct GpxPad p;
    gpx_read_pad(&p);
    int fireEdge = p.fire && !g_prevFire;
    int dashEdge = p.dash && !g_prevDash;
    ++g_ticks;
    // Etoiles defilantes.
    for (int i = 0; i < NSTAR; ++i) {
      st_y[i] += st_s[i];
      if (st_y[i] > 179) { st_y[i] = 0; st_x[i] = rnd() % 316; }
    }
    if (g_state == 0) {
      if (fireEdge) { reset_run(); g_prevFire = p.fire; g_prevDash = p.dash; g_prevConfirm = p.fire || p.dash; }
      else if (dashEdge) { gpx_quit(); return; }
    } else {
      if (g_won || g_lost) {
        if (fireEdge) reset_run();
        else if (dashEdge) { g_state = 0; }
      } else {
        update_game(&p);
        if (g_prevConfirm == 0 && (p.fire || p.dash)) g_prevConfirm = 1;
      }
    }
    g_prevFire = p.fire; g_prevDash = p.dash;

    // -------------------------------------------------------------- rendu
    for (int i = 0; i < 12; ++i) {
      int r = 12 + i * 2, g = 16 + i * 2, b = 34 + i * 3;
      gpx_box(0, 18 + i * 14, 320, 15, r, g, b);
    }
    if (g_state == 0) {
      int ox = 160 - ((g_cols / 2 - g_rows / 2) * 7);
      int oy = 132 - ((g_cols / 2 + g_rows / 2) * 4) - g_maxH * 3;
      draw_title(ox, oy);
    } else {
      // Camera centree sur le heros.
      int ox = 160 - (((g_px - g_py) >> 8) * 7);
      int oy = 102 - (((g_px + g_py) >> 8) * 4) + floor_h(g_px, g_py);
      // Cadre de jeu entre HUD et bord bas.
      gpx_box(0, 18, 320, 1, 20, 28, 50);
      draw_scene_tiles(ox, oy, 0);
      draw_shapes(ox, oy);
      draw_particles(ox, oy);
      // Flash de degats : bordure rouge.
      if (g_flash > 0) {
        gpx_box(0, 18, 320, 2, 240, 60, 70);
        gpx_box(0, 178, 320, 2, 240, 60, 70);
        gpx_box(0, 18, 2, 162, 240, 60, 70);
        gpx_box(318, 18, 2, 162, 240, 60, 70);
      }
      draw_hud();
      if (g_won || g_lost) draw_overlay();
    }
    gpx_frame();
  }
}
