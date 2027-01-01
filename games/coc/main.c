// COC: City of Criminal - jeu GPX 320x180 pour la VM GPX Game.
// Ville ouverte en vue de dessus : vol de voiture, braquage d'epicerie,
// livraison, argent, recherche de police, voix francaises (syscall 31) et
// sauvegarde de la progression.
#include "gpxlib.h"

#define W 320
#define H 180
#define WORLD_W 800
#define WORLD_H 640
#define CELL 160
#define ROAD_HALF 24
#define MAGIC 0x434F4332

#define ST_TITLE 0
#define ST_HELP 1
#define ST_INFO 2
#define ST_PLAY 3
#define ST_OPENING 4
#define ST_CINE 5

#define SHOP_X 400
#define SHOP_Y 132
#define DROP_X 480
#define DROP_Y 320

static int iabs(int v) { return v < 0 ? -v : v; }
static int clampv(int v, int a, int b) { return v < a ? a : (v > b ? b : v); }

static void copy_msg(char* d, const char* s, int maxn) {
  int i = 0;
  if (!s) { d[0] = 0; return; }
  while (s[i] && i < maxn - 1) { d[i] = s[i]; i++; }
  d[i] = 0;
}

// ------------------------------------------------------- files d'evenements
struct SfxEv { int hz, ms, vol, delay; };
static struct SfxEv sfxq[16];
static int sfxN;
static void sfx_add(int hz, int ms, int vol, int delay) {
  if (sfxN >= 16) return;
  sfxq[sfxN].hz = hz; sfxq[sfxN].ms = ms; sfxq[sfxN].vol = vol; sfxq[sfxN].delay = delay;
  sfxN++;
}
static void sfx_update(void) {
  int i;
  if (sfxN <= 0) return;
  if (sfxq[0].delay > 0) { sfxq[0].delay--; return; }
  gpx_sound(sfxq[0].hz, sfxq[0].ms, sfxq[0].vol);
  for (i = 0; i + 1 < sfxN; i++) sfxq[i] = sfxq[i + 1];
  sfxN--;
}

struct VoiceEv { int id, delay; };
static struct VoiceEv vq[8];
static int vqN;
static void voice_add(int id, int delay) {
  if (vqN >= 8) return;
  vq[vqN].id = id; vq[vqN].delay = delay;
  vqN++;
}
static void voice_update(void) {
  int i;
  if (vqN <= 0) return;
  if (vq[0].delay > 0) { vq[0].delay--; return; }
  gpx_voice(vq[0].id);
  for (i = 0; i + 1 < vqN; i++) vq[i] = vq[i + 1];
  vqN--;
}

// --------------------------------------------------------------- etat du jeu
struct Veh { int x, y, vx, vy, dir, r, g, b; };
struct Cop { int on, x, y, cool, swing; };
struct Npc { int on, x, y, vx, vy, kind, phase; };
struct Save { int magic, cash, missions, best, mission; };

static struct Save sv;
static int hasSave;
static int state, menuSel, tick;
static int cash, missions, best, mission, targetCar;
static int health, wanted, evadeT, invuln, shake;
static int px, py, carIdx, bikeIdx;
static int nextAnnounce, nextAnnounceMission;
static int openingT, cineKind, cineT, phoneT;
static int msgT;
static char msg1[48], msg2[48];
static int prevA, prevB, prevZ, prevL, prevR, prevU, prevD;
static u32 rng = 0x51C0C0C1u;
struct Smoke { int x, y, vx, vy, life, r; };
static struct Smoke smoke[18];

static struct Veh cars[8];
static struct Veh bikes[4];
static struct Cop cops[4];
static struct Npc npcs[10];
static int targetBike;
static const int CAR_X[8] = {240, 308, 468, 560, 148, 652, 400, 720};
static const int CAR_Y[8] = {172, 240, 420, 332, 420, 520, 492, 172};
static const int CAR_DIR[8] = {0, 1, 1, 0, 1, 1, 0, 0};
static const int CAR_COL[8][3] = {
  {232, 196, 56}, {52, 118, 224}, {224, 228, 232}, {202, 72, 58},
  {48, 160, 96}, {176, 92, 42}, {128, 84, 186}, {58, 58, 66}
};
static const int BIKE_X[4] = {100, 150, 330, 470};
static const int BIKE_Y[4] = {150, 380, 230, 390};
static const int BIKE_COL[4][3] = {
  {220, 70, 64}, {64, 168, 220}, {232, 190, 70}, {120, 210, 120}
};
static const int NPC_X[10] = {90, 250, 380, 520, 90, 250, 520, 720, 400, 600};
static const int NPC_Y[10] = {140, 140, 140, 140, 300, 300, 300, 300, 460, 460};

static void subtitle(const char* a, const char* b, int t) {
  copy_msg(msg1, a, 48);
  copy_msg(msg2, b, 48);
  msgT = t;
}

static void save_write(void) {
  sv.magic = MAGIC;
  sv.cash = cash; sv.missions = missions; sv.best = best; sv.mission = mission;
  gpx_save_write(&sv, (int)sizeof sv);
  hasSave = 1;
}
static void load_save(void) {
  sv.magic = 0; sv.cash = 0; sv.missions = 0; sv.best = 0; sv.mission = 0;
  if (gpx_save_load(&sv, (int)sizeof sv) != (int)sizeof sv || sv.magic != MAGIC) {
    sv.magic = 0; hasSave = 0;
    return;
  }
  if (sv.cash < 0) sv.cash = 0;
  if (sv.missions < 0) sv.missions = 0;
  if (sv.best < 0) sv.best = 0;
  if (sv.mission < 0 || sv.mission > 3) sv.mission = 0;
  hasSave = 1;
}

static void reset_cars(void) {
  int i;
  for (i = 0; i < 8; i++) {
    cars[i].x = CAR_X[i]; cars[i].y = CAR_Y[i];
    cars[i].vx = 0; cars[i].vy = 0;
    cars[i].dir = CAR_DIR[i];
    cars[i].r = CAR_COL[i][0]; cars[i].g = CAR_COL[i][1]; cars[i].b = CAR_COL[i][2];
  }
  for (i = 0; i < 4; i++) {
    bikes[i].x = BIKE_X[i]; bikes[i].y = BIKE_Y[i];
    bikes[i].vx = 0; bikes[i].vy = 0;
    bikes[i].dir = (i & 1);
    bikes[i].r = BIKE_COL[i][0]; bikes[i].g = BIKE_COL[i][1]; bikes[i].b = BIKE_COL[i][2];
  }
  for (i = 0; i < 10; i++) {
    npcs[i].on = 1;
    npcs[i].x = NPC_X[i]; npcs[i].y = NPC_Y[i];
    npcs[i].vx = (i & 1) ? 1 : -1;
    npcs[i].vy = (i % 3 == 0) ? 1 : ((i % 3 == 1) ? -1 : 0);
    npcs[i].kind = i % 4;
    npcs[i].phase = i * 19;
  }
}

// --------------------------------------------------------------- collisions
static int in_building(int x, int y, int r) {
  int i, j;
  for (j = 0; j < 4; j++) {
    for (i = 0; i < 5; i++) {
      int bx, by;
      if (i == 4 && j == 2) continue;  // parc
      bx = i * CELL + 32;
      by = j * CELL + 32;
      if (x + r > bx && x - r < bx + 96 &&
          y + r > by && y - r < by + 96) return 1;
    }
  }
  return 0;
}
static int is_free(int x, int y, int r) {
  if (x < 8 || x > WORLD_W - 8 || y < 8 || y > WORLD_H - 8) return 0;
  return !in_building(x, y, r);
}

// --------------------------------------------------------------- missions
static void mission_target(int* tx, int* ty) {
  if (mission == 0) {
    *tx = cars[targetCar].x;
    *ty = cars[targetCar].y;
  } else if (mission == 1) {
    *tx = bikes[targetBike].x;
    *ty = bikes[targetBike].y;
  } else if (mission == 2) {
    *tx = SHOP_X; *ty = SHOP_Y;
  } else {
    *tx = DROP_X; *ty = DROP_Y;
  }
}

static void announce_mission(int m) {
  phoneT = 95;
  sfx_add(920, 55, 36, 0);
  sfx_add(920, 55, 36, 12);
  if (m == 0) {
    subtitle("VOL DE VOITURE", "VOLEZ LA VOITURE MARQUEE", 170);
    voice_add(1, 0);
  } else if (m == 1) {
    subtitle("VOL DE MOTO", "VOLEZ LA MOTO MARQUEE", 170);
    voice_add(13, 0);
  } else if (m == 2) {
    subtitle("BRAQUAGE", "ALLEZ A L'EPICERIE ET APPUYEZ A", 170);
    voice_add(2, 0);
  } else {
    subtitle("LIVRAISON", "ALLEZ AU POINT VERT ET APPORTEZ LA MOTO", 170);
    voice_add(3, 0);
  }
}

static void pick_target_car(void) {
  targetCar = (missions + 1) % 8;
  if (targetCar == carIdx) targetCar = (targetCar + 1) % 8;
  targetBike = (missions + 1) % 4;
  if (targetBike == bikeIdx) targetBike = (targetBike + 1) % 4;
}

static void complete_mission(void) {
  int rec = 0;
  if (mission == 0) {
    cash += 120;
    missions++;
    mission = 1;
    subtitle("VEHICULE VOLE !", "+120 $ - UNE MOTO EST MARQUEE", 160);
    sfx_add(620, 60, 50, 0);
    sfx_add(820, 110, 55, 8);
    voice_add(7, 0);
    nextAnnounce = 70;
    nextAnnounceMission = 1;
    pick_target_car();
  } else if (mission == 1) {
    cash += 160;
    missions++;
    mission = 2;
    subtitle("MOTO VOLEE !", "+160 $ - DIRECTION L'EPICERIE", 160);
    sfx_add(700, 60, 50, 0);
    sfx_add(920, 110, 55, 8);
    voice_add(13, 0);
    nextAnnounce = 90;
    nextAnnounceMission = 2;
  } else if (mission == 2) {
    cash += 180;
    missions++;
    mission = 3;
    wanted++;
    if (wanted > 3) wanted = 3;
    evadeT = 0;
    subtitle("CAISSE VIDEE !", "+180 $ - LA POLICE ARRIVE", 160);
    sfx_add(280, 90, 55, 0);
    sfx_add(430, 140, 58, 10);
    voice_add(4, 0);
    voice_add(5, 58);
    nextAnnounce = 140;
    nextAnnounceMission = 3;
    state = ST_CINE;
    cineKind = 1; cineT = 0;
  } else {
    int before = cash;
    cash += 240;
    missions++;
    mission = 0;
    if (cash > best) { best = cash; rec = (before <= best); }
    if (cash > sv.best) { sv.best = cash; rec = 1; }
    subtitle("LIVRAISON REUSSIE !", "+240 $ - NOUVEAU CONTRAT", 160);
    sfx_add(660, 70, 55, 0);
    sfx_add(880, 110, 60, 8);
    sfx_add(1100, 150, 60, 18);
    voice_add(6, 0);
    if (rec) voice_add(11, 75);
    nextAnnounce = rec ? 175 : 90;
    nextAnnounceMission = 0;
    pick_target_car();
  }
  health += 12;
  if (health > 100) health = 100;
  save_write();
}

static void wasted(void) {
  int i;
  cash = cash / 2;
  health = 100;
  wanted = 0;
  evadeT = 0;
  invuln = 120;
  if (carIdx >= 0) { cars[carIdx].vx = 0; cars[carIdx].vy = 0; }
  if (bikeIdx >= 0) { bikes[bikeIdx].vx = 0; bikes[bikeIdx].vy = 0; }
  carIdx = -1; bikeIdx = -1;
  px = 240; py = 150;
  for (i = 0; i < 4; i++) cops[i].on = 0;
  subtitle("ARRETE !", "LA POLICE VOUS A EU. AMENDE 50%", 180);
  sfx_add(150, 180, 70, 0);
  sfx_add(110, 260, 70, 8);
  voice_add(8, 0);
  save_write();
  state = ST_CINE;
  cineKind = 0; cineT = 0;
  voice_add(15, 30);
}

// --------------------------------------------------------------- demarrage
static void start_play(int fresh) {
  int i;
  if (fresh) {
    cash = 0; missions = 0; best = sv.best; mission = 0;
  } else {
    cash = sv.cash; missions = sv.missions; best = sv.best; mission = sv.mission;
  }
  health = 100; wanted = 0; evadeT = 0; invuln = 100; shake = 0;
  px = 240; py = 150; carIdx = -1; bikeIdx = -1;
  reset_cars();
  for (i = 0; i < 4; i++) { cops[i].on = 0; cops[i].x = 0; cops[i].y = 0; cops[i].cool = 0; cops[i].swing = 0; }
  for (i = 0; i < 10; i++) npcs[i].phase = i * 19;
  sfxN = 0; vqN = 0; msgT = 0; phoneT = 0;
  tick = 0;
  if (mission == 0) {
    targetCar = 0;
  } else {
    pick_target_car();
  }
  state = ST_PLAY;
  if (fresh) {
    save_write();
    subtitle("COC", "CITY OF CRIMINAL - BIENVENUE", 130);
    voice_add(0, 0);
    nextAnnounce = 110;
    nextAnnounceMission = 0;
    state = ST_OPENING;
    openingT = 0;
    voice_add(12, 60);
  } else {
    subtitle("COC", "CITY OF CRIMINAL - BON RETOUR", 130);
    voice_add(9, 0);
    nextAnnounce = 120;
    nextAnnounceMission = mission;
  }
}

// --------------------------------------------------------------- police
static void spawn_cop(int i) {
  int x, y;
  if (px < 400) x = 640; else x = 160;
  if (py < 320) y = 480; else y = 160;
  if (cash & 1) { x = 800 - x; }
  if (missions & 1) { y = 640 - y; }
  cops[i].x = x + (int)(gpx_rand(&rng) % 17) - 8;
  cops[i].y = y + (int)(gpx_rand(&rng) % 17) - 8;
  cops[i].on = 1;
  cops[i].cool = 0;
}

static void update_cops(void) {
  int i, nearAny = 0;
  int spd;
  for (i = 0; i < 4; i++) {
    if (i < wanted) {
      if (!cops[i].on) spawn_cop(i);
    } else if (cops[i].on) {
      cops[i].on = 0;
    }
  }
  spd = 2;
  if (wanted >= 2) spd++;
  if (wanted >= 3) spd++;
  for (i = 0; i < 4; i++) {
    struct Cop* c = &cops[i];
    int dx, dy, mx, my, nx, ny, d;
    if (!c->on) continue;
    dx = px - c->x; dy = py - c->y;
    d = iabs(dx) + iabs(dy);
    if (d < 150) nearAny = 1;
    if (c->cool > 0) c->cool--;
    mx = 0; my = 0;
    if (dx > 5) mx = spd; else if (dx < -5) mx = -spd;
    if (dy > 5) my = spd; else if (dy < -5) my = -spd;
    if (mx && my) {
      // Evite le diagonal trop rapide.
      if (mx > 0) mx = spd - 1; else mx = -(spd - 1);
    }
    nx = c->x + mx;
    if (is_free(nx, c->y, 7)) c->x = nx;
    ny = c->y + my;
    if (is_free(c->x, ny, 7)) c->y = ny;
    if (c->swing > 0) c->swing--;
    if (d < 22 && invuln <= 0 && c->cool <= 0) {
      int dmg = 12 + wanted * 4;
      health -= dmg;
      invuln = 36;
      c->cool = 36;
      c->swing = 18;
      shake = 7;
      sfx_add(120, 110, 62, 0);
      sfx_add(360, 55, 45, 4);
      if (health <= 0) { wasted(); return; }
    }
    if ((tick + i * 17) % 52 == 0) {
      sfx_add((tick / 52 + i) & 1 ? 760 : 920, 90, 26, 0);
    }
  }
  if (wanted > 0) {
    if (!nearAny) evadeT++; else evadeT = 0;
    if (evadeT > 480) {
      wanted--;
      evadeT = 0;
      if (wanted == 0) {
        subtitle("RECHERCHE TERMINEE", "LA POLICE VOUS A PERDU DE VUE", 130);
        voice_add(10, 0);
        for (i = 0; i < 4; i++) cops[i].on = 0;
      } else {
        subtitle("RECHERCHE REDUITE", "SEMEZ ENCORE LA POLICE", 100);
        sfx_add(500, 70, 40, 0);
      }
    }
  } else {
    evadeT = 0;
  }
}

// --------------------------------------------------------------- jeu
static void update_smoke(void) {
  int i;
  for (i = 0; i < 18; i++) {
    struct Smoke* m = &smoke[i];
    m->x += m->vx; m->y += m->vy; m->vy--;
    if (m->life > 0) m->life--;
    if (m->life <= 0) {
      if (i < 6 && wanted > 0) {
        // Fumee des vehicules de police / batiments.
        m->x = 60 + (int)(gpx_rand(&rng) % 200) + (i & 1) * 80;
        m->y = 90 + (int)(gpx_rand(&rng) % 60);
        m->vx = (int)(gpx_rand(&rng) % 3) - 1;
        m->vy = -1;
        m->life = 40 + (int)(gpx_rand(&rng) % 60);
        m->r = 5 + (int)(gpx_rand(&rng) % 6);
      }
    }
  }
}
static void spawn_smoke_burst(int x, int y, int n) {
  int i, made = 0;
  for (i = 0; i < 18 && made < n; i++) {
    if (smoke[i].life > 0) continue;
    smoke[i].x = x + (int)(gpx_rand(&rng) % 13) - 6;
    smoke[i].y = y + (int)(gpx_rand(&rng) % 9) - 4;
    smoke[i].vx = (int)(gpx_rand(&rng) % 3) - 1;
    smoke[i].vy = -1 - (int)(gpx_rand(&rng) % 2);
    smoke[i].life = 30 + (int)(gpx_rand(&rng) % 35);
    smoke[i].r = 4 + (int)(gpx_rand(&rng) % 6);
    made++;
  }
}

static void update_npcs(void) {
  int i;
  for (i = 0; i < 10; i++) {
    struct Npc* n = &npcs[i];
    if (!n->on) continue;
    n->phase++;
    if ((n->phase % 90) == 0) {
      n->vx = (int)(gpx_rand(&rng) % 3) - 1;
      n->vy = (int)(gpx_rand(&rng) % 3) - 1;
    }
    if (n->vx) {
      int nx = n->x + n->vx;
      if (nx > 12 && nx < WORLD_W - 12 && nx % CELL > ROAD_HALF || (nx % CELL > 0 && nx % CELL < ROAD_HALF + 8))
        n->x = nx;
      else n->vx = -n->vx;
    }
    if (n->vy) {
      int ny = n->y + n->vy;
      if (ny > 12 && ny < WORLD_H - 12 && (ny % CELL > ROAD_HALF || ny % CELL < ROAD_HALF + 8))
        n->y = ny;
      else n->vy = -n->vy;
    }
    if (n->kind == 2 && (tick + i * 13) % 22 == 0) {
      spawn_smoke_burst(n->x, n->y - 8, 1);
    }
  }
}

static void update_play(struct GpxPad* p, int eA, int eB) {
  int i;
  if (msgT > 0) msgT--;
  if (phoneT > 0) phoneT--;
  if (invuln > 0) invuln--;
  if (shake > 0) shake--;
  if (nextAnnounce > 0) {
    nextAnnounce--;
    if (nextAnnounce == 0) announce_mission(nextAnnounceMission);
  }
  update_smoke();

  if (carIdx >= 0 || bikeIdx >= 0) {
    struct Veh* v = carIdx >= 0 ? &cars[carIdx] : &bikes[bikeIdx];
    int onBike = bikeIdx >= 0;
    int maxs = onBike ? 5 : 4;
    int rad = onBike ? 5 : 8;
    int ax = p->right - p->left;
    int ay = p->down - p->up;
    if (ax) v->vx += ax;
    if (ay) v->vy += ay;
    if (!ax) { v->vx = v->vx * 7 / 8; if (iabs(v->vx) < 1) v->vx = 0; }
    if (!ay) { v->vy = v->vy * 7 / 8; if (iabs(v->vy) < 1) v->vy = 0; }
    v->vx = clampv(v->vx, -maxs, maxs);
    v->vy = clampv(v->vy, -maxs, maxs);
    if (v->vx || v->vy) v->dir = iabs(v->vx) >= iabs(v->vy) ? 0 : 1;
    if (v->vx) {
      int nx = v->x + v->vx;
      if (is_free(nx, v->y, rad)) v->x = nx;
      else { v->vx = 0; sfx_add(90, 40, 30, 0); }
    }
    if (v->vy) {
      int ny = v->y + v->vy;
      if (is_free(v->x, ny, rad)) v->y = ny;
      else { v->vy = 0; sfx_add(90, 40, 30, 0); }
    }
    px = v->x; py = v->y;
    if (onBike && (tick & 1)) spawn_smoke_burst(v->x - v->vx * 2, v->y + 6, 1);
    if (eA && mission == 3) {
      int dx = px - DROP_X, dy = py - DROP_Y;
      if (iabs(dx) + iabs(dy) < 40) {
        complete_mission();
        if (state != ST_PLAY) return;
      }
    }
    if (eB) {
      int ox[4] = {0, 0, -18, 18};
      int oy[4] = {-18, 18, 0, 0};
      int placed = 0;
      for (i = 0; i < 4; i++) {
        int tx = v->x + ox[i], ty = v->y + oy[i];
        if (is_free(tx, ty, 4)) { px = tx; py = ty; placed = 1; break; }
      }
      if (placed) {
        v->vx = 0; v->vy = 0;
        carIdx = -1; bikeIdx = -1;
        sfx_add(430, 40, 35, 0);
      }
    }
  } else {
    int spd = p->bomb ? 3 : 2;
    int sx = (p->right - p->left) * spd;
    int sy = (p->down - p->up) * spd;
    if (sx && sy) { sx = sx * 3 / 4; sy = sy * 3 / 4; }
    if (sx) {
      int nx = px + sx;
      if (is_free(nx, py, 4)) px = nx;
    }
    if (sy) {
      int ny = py + sy;
      if (is_free(px, ny, 4)) py = ny;
    }
    if (eA) {
      int acted = 0;
      if (mission == 2) {
        int dx = px - SHOP_X, dy = py - SHOP_Y;
        if (iabs(dx) + iabs(dy) < 34) {
          complete_mission();
          acted = 1;
          if (state != ST_PLAY) return;
        }
      }
      if (!acted && mission == 3) {
        int dx = px - DROP_X, dy = py - DROP_Y;
        if (iabs(dx) + iabs(dy) < 30) {
          complete_mission();
          acted = 1;
          if (state != ST_PLAY) return;
        }
      }
      if (!acted) {
        int bestD = 999, bestI = -1, onBike = 0;
        for (i = 0; i < 8; i++) {
          int d = iabs(px - cars[i].x) + iabs(py - cars[i].y);
          if (d < bestD) { bestD = d; bestI = i; onBike = 0; }
        }
        for (i = 0; i < 4; i++) {
          int d = iabs(px - bikes[i].x) + iabs(py - bikes[i].y);
          if (d < bestD) { bestD = d; bestI = i; onBike = 1; }
        }
        if (bestI >= 0 && bestD < 28) {
          if (onBike) bikeIdx = bestI; else carIdx = bestI;
          sfx_add(520, 45, 40, 0);
          if (onBike && mission == 1 && bikeIdx == targetBike) {
            complete_mission();
            if (state != ST_PLAY) return;
          }
          if (!onBike && mission == 0 && carIdx == targetCar) {
            complete_mission();
            if (state != ST_PLAY) return;
          }
        }
      }
    }
  }
  if (state != ST_PLAY) return;
  update_npcs();
  update_cops();
}

// --------------------------------------------------------------- rendu ville
static int cam_x(void) { return clampv(px - W / 2, 0, WORLD_W - W); }
static int cam_y(void) { return clampv(py - H / 2, 0, WORLD_H - H); }

static void draw_roads(int cx, int cy) {
  int i, j, k;
  // Trottoirs / sol.
  gpx_box(0, 0, W, H, 70, 74, 78);
  // Routes verticales.
  for (i = 0; i <= 5; i++) {
    int sx = i * CELL - cx;
    if (sx < -30 || sx > W + 30) continue;
    gpx_box(sx - ROAD_HALF, 0, ROAD_HALF * 2, H, 50, 52, 56);
    gpx_box(sx - ROAD_HALF - 2, 0, 2, H, 104, 108, 112);
    gpx_box(sx + ROAD_HALF, 0, 2, H, 104, 108, 112);
    for (k = -1; k < 10; k++) {
      int dy = k * 26 - (cy % 26);
      gpx_box(sx - 1, dy, 2, 10, 190, 170, 90);
    }
  }
  // Routes horizontales.
  for (j = 0; j <= 4; j++) {
    int sy = j * CELL - cy;
    if (sy < -30 || sy > H + 30) continue;
    gpx_box(0, sy - ROAD_HALF, W, ROAD_HALF * 2, 50, 52, 56);
    gpx_box(0, sy - ROAD_HALF - 2, W, 2, 104, 108, 112);
    gpx_box(0, sy + ROAD_HALF, W, 2, 104, 108, 112);
    for (k = -1; k < 14; k++) {
      int dx = k * 26 - (cx % 26);
      gpx_box(dx, sy - 1, 10, 2, 190, 170, 90);
    }
  }
}

static void draw_building(int i, int j, int sx, int sy) {
  int wx, wy;
  int r = 58 + ((i * 29 + j * 43) % 42);
  int g = 66 + ((i * 17 + j * 31) % 38);
  int b = 84 + ((i * 41 + j * 13) % 44);
  if (i == 2 && j == 0) { r = 112; g = 44; b = 44; }
  // Ombre et corps.
  gpx_box(sx + 4, sy + 4, 96, 96, 28, 30, 34);
  gpx_box(sx, sy, 96, 96, r, g, b);
  gpx_box(sx + 2, sy + 2, 92, 4, r + 26, g + 26, b + 26);
  gpx_box(sx + 2, sy + 90, 92, 4, r / 2, g / 2, b / 2);
  // Fenetres.
  for (wy = 0; wy < 3; wy++) {
    for (wx = 0; wx < 4; wx++) {
      int lit = ((i * 3 + j * 5 + wx * 2 + wy * 3) % 5) < 2;
      int x = sx + 12 + wx * 21;
      int y = sy + 12 + wy * 19;
      if (lit) gpx_box(x, y, 11, 11, 224, 202, 116);
      else gpx_box(x, y, 11, 11, 28, 38, 58);
      gpx_box(x, y + 11, 11, 2, 34, 38, 44);
    }
  }
  if (i == 2 && j == 0) {
    // Epicerie : enseigne et porte.
    gpx_box(sx + 8, sy + 66, 80, 14, 236, 190, 70);
    gpx_text_center(sx + 48, sy + 70, "EPICERIE", 36, 24, 16, 1);
    gpx_box(sx + 38, sy + 84, 20, 12, 32, 28, 30);
    gpx_box(sx + 41, sy + 87, 14, 9, 90, 140, 180);
  } else {
    // Porte.
    gpx_box(sx + 42, sy + 84, 12, 12, 34, 30, 34);
    gpx_box(sx + 43, sy + 85, 10, 11, 70, 62, 58);
  }
}

static void draw_park(int sx, int sy) {
  int k;
  gpx_box(sx + 4, sy + 4, 96, 96, 24, 46, 30);
  gpx_box(sx, sy, 96, 96, 34, 88, 44);
  gpx_box(sx + 40, sy, 16, 96, 122, 112, 82);
  gpx_box(sx, sy + 44, 96, 12, 122, 112, 82);
  for (k = 0; k < 4; k++) {
    int tx = sx + (k & 1 ? 70 : 16) + (k >> 1 ? 4 : 0);
    int ty = sy + (k < 2 ? 16 : 68);
    gpx_box(tx - 2, ty, 4, 10, 80, 54, 32);
    gpx_color(26, 118, 52); gpx_circle(tx, ty - 4, 9);
    gpx_color(42, 154, 68); gpx_circle(tx - 2, ty - 6, 6);
  }
}

static void draw_marker(int sx, int sy, int r, int g, int b) {
  int bob = (tick / 8) & 1;
  gpx_color(r, g, b);
  gpx_circle(sx, sy - 16 - bob, 5);
  gpx_tri(sx - 7, sy - 9 - bob, sx + 7, sy - 9 - bob, sx, sy - bob);
  gpx_box(sx - 9, sy + 2, 18, 2, r, g, b);
}

static void draw_car(int sx, int sy, int r, int g, int b, int dir, int player, int police) {
  int w, h, lx, ly;
  if (dir == 0) { w = 20; h = 12; } else { w = 12; h = 20; }
  gpx_box(sx - w / 2 + 2, sy - h / 2 + 2, w, h, 20, 24, 24);
  gpx_box(sx - w / 2, sy - h / 2, w, h, r, g, b);
  if (dir == 0) {
    gpx_box(sx - 6, sy - 4, 8, 8, 32, 42, 56);
    gpx_box(sx + 7, sy - 4, 3, 3, 250, 236, 170);
    gpx_box(sx + 7, sy + 1, 3, 3, 250, 236, 170);
  } else {
    gpx_box(sx - 4, sy - 6, 8, 8, 32, 42, 56);
    gpx_box(sx - 4, sy + 7, 3, 3, 250, 236, 170);
    gpx_box(sx + 1, sy + 7, 3, 3, 250, 236, 170);
  }
  if (police) {
    int flash = (tick / 5) & 1;
    lx = sx - 4; ly = sy - 2;
    gpx_box(lx, ly, 3, 4, flash ? 250 : 80, 40, 40);
    gpx_box(lx + 5, ly, 3, 4, flash ? 80 : 40, 80, flash ? 250 : 230);
  }
  if (player) {
    gpx_box(sx - w / 2 - 1, sy - h / 2 - 1, w + 2, 1, 244, 236, 190);
    gpx_box(sx - w / 2 - 1, sy + h / 2, w + 2, 1, 244, 236, 190);
    gpx_box(sx - w / 2 - 1, sy - h / 2, 1, h, 244, 236, 190);
    gpx_box(sx + w / 2, sy - h / 2, 1, h, 244, 236, 190);
  }
}

static void draw_bike(int sx, int sy, int r, int g, int b, int dir, int player) {
  int w, h;
  if (dir == 0) { w = 18; h = 8; } else { w = 8; h = 18; }
  gpx_box(sx - w / 2 + 1, sy - h / 2 + 1, w, h, 20, 22, 26);
  gpx_color(24, 26, 30);
  if (dir == 0) {
    gpx_circle(sx - 6, sy, 3); gpx_circle(sx + 6, sy, 3);
    gpx_box(sx - 4, sy - 3, 8, 5, r, g, b);
    gpx_box(sx - 1, sy - 6, 2, 4, 60, 64, 72);
    gpx_box(sx - 5, sy - 7, 10, 2, 30, 32, 38);
    gpx_box(sx + 6, sy - 2, 2, 2, 250, 236, 170);
  } else {
    gpx_circle(sx, sy - 6, 3); gpx_circle(sx, sy + 6, 3);
    gpx_box(sx - 3, sy - 4, 5, 8, r, g, b);
    gpx_box(sx - 6, sy - 1, 4, 2, 60, 64, 72);
    gpx_box(sx - 7, sy - 5, 2, 10, 30, 32, 38);
    gpx_box(sx - 2, sy + 6, 2, 2, 250, 236, 170);
  }
  if (player) {
    gpx_box(sx - w / 2 - 1, sy - h / 2 - 1, w + 2, 1, 244, 236, 190);
    gpx_box(sx - w / 2 - 1, sy + h / 2, w + 2, 1, 244, 236, 190);
  }
}

static void draw_npc(int sx, int sy, int kind, int phase, int blue) {
  int bob = ((phase / 7) & 1);
  int shirtR = 92, shirtG = 104, shirtB = 120;
  if (kind == 0) { shirtR = 190; shirtG = 156; shirtB = 96; }
  else if (kind == 1) { shirtR = 88; shirtG = 42; shirtB = 52; }
  else if (kind == 2) { shirtR = 74; shirtG = 84; shirtB = 66; }
  gpx_box(sx - 3, sy + 4, 7, 2, 18, 22, 28);
  gpx_box(sx - 2, sy - 2, 5, 7, shirtR, shirtG, shirtB);
  gpx_box(sx - 3 + (bob ? 0 : -1), sy + 5, 2, 3, 30, 34, 44);
  gpx_box(sx + 1 + (bob ? -1 : 0), sy + 5, 2, 3, 30, 34, 44);
  gpx_box(sx - 2, sy - 8, 4, 5, 214, 174, 132);
  gpx_box(sx - 2, sy - 9, 4, 2, 40, 34, 30);
  if (kind == 0) {
    // Telephone a l'oreille avec lueur bleutee.
    gpx_box(sx + 2, sy - 8, 2, 4, 34, 38, 48);
    gpx_box(sx + 2, sy - 7, 1, 2, 120 + ((phase / 6) & 1) * 100, 190, 240);
  } else if (kind == 1) {
    // Malfaiteur masque et arme.
    gpx_box(sx - 2, sy - 6, 4, 2, 26, 26, 32);
    gpx_box(sx + 3, sy - 1, 4, 1, 190, 190, 200);
  } else if (kind == 2) {
    // Fumeur : cigarette et fumee.
    gpx_box(sx + 2, sy - 6, 2, 1, 236, 230, 210);
    gpx_color(120 + ((phase / 5) & 1) * 30, 122, 126);
    gpx_circle(sx + 4, sy - 10 - ((phase / 5) & 3), 2);
  }
  if (blue && ((phase / 4) & 1)) {
    // Flash de telephone.
    gpx_box(sx - 4, sy - 12, 9, 2, 180, 220, 255);
  }
}

static void draw_person(int sx, int sy) {
  if (invuln > 0 && (tick & 2)) return;
  gpx_box(sx - 4, sy + 5, 9, 3, 20, 24, 30);
  gpx_box(sx - 3, sy - 1, 6, 8, 36, 118, 196);
  gpx_box(sx - 2, sy - 8, 5, 5, 232, 192, 150);
  gpx_box(sx - 3, sy - 9, 7, 2, 40, 32, 28);
  gpx_box(sx - 4, sy + 6, 3, 4, 34, 38, 52);
  gpx_box(sx + 1, sy + 6, 3, 4, 34, 38, 52);
}

static void draw_minimap(void) {
  int i, j, x0 = W - 84, y0 = H - 68;
  gpx_box(x0 - 2, y0 - 2, 82, 66, 12, 16, 22);
  gpx_box(x0, y0, 78, 62, 38, 42, 48);
  // Batiments.
  for (j = 0; j < 4; j++) {
    for (i = 0; i < 5; i++) {
      int bx = x0 + 2 + (i * CELL + 32) / 10;
      int by = y0 + 2 + (j * CELL + 32) / 10;
      if (i == 4 && j == 2) gpx_box(bx, by, 10, 10, 36, 112, 54);
      else if (i == 2 && j == 0) gpx_box(bx, by, 10, 10, 200, 150, 60);
      else gpx_box(bx, by, 10, 10, 76, 84, 96);
    }
  }
  // Cible.
  {
    int tx, ty;
    mission_target(&tx, &ty);
    gpx_box(x0 + 1 + tx / 10 - 2, y0 + 1 + ty / 10 - 2, 5, 5,
            mission == 2 ? 80 : 240, mission == 2 ? 230 : 190, mission == 2 ? 110 : 70);
  }
  // Voitures.
  for (i = 0; i < 8; i++) {
    int cx = x0 + 1 + cars[i].x / 10;
    int cy = y0 + 1 + cars[i].y / 10;
    if (i == targetCar && mission == 0) gpx_box(cx - 2, cy - 2, 4, 4, 248, 224, 90);
    else gpx_box(cx - 1, cy - 1, 2, 2, 140, 150, 164);
  }
  // Police.
  for (i = 0; i < 4; i++)
    if (cops[i].on) {
      int cx = x0 + 1 + cops[i].x / 10;
      int cy = y0 + 1 + cops[i].y / 10;
      gpx_box(cx - 2, cy - 2, 4, 4, (tick / 6) & 1 ? 240 : 70, 50, (tick / 6) & 1 ? 70 : 240);
    }
  // Joueur.
  gpx_box(x0 + 1 + px / 10 - 2, y0 + 1 + py / 10 - 2, 4, 4, 252, 252, 252);
  gpx_box(x0 - 2, y0 - 2, 82, 1, 226, 170, 86);
}

static void draw_hud(void) {
  int i, tx, ty;
  char buf[32];
  mission_target(&tx, &ty);
  gpx_box(0, 0, W, 22, 10, 13, 18);
  gpx_box(0, 22, W, 1, 226, 170, 86);
  gpx_text(6, 4, "$", 250, 214, 98, 1);
  gpx_num(14, 4, (u32)cash, 250, 236, 152, 1);
  gpx_text(78, 4, "M", 160, 170, 184, 1);
  gpx_num(86, 4, (u32)missions, 236, 240, 244, 1);
  // Vie.
  gpx_text(112, 4, "VIE", 160, 170, 184, 1);
  gpx_bar(130, 6, 62, 5, health, 100, 70, 214, 120, 36, 42, 50);
  // Recherche.
  gpx_text(206, 4, "POLICE", 160, 170, 184, 1);
  for (i = 0; i < 3; i++) {
    int x = 252 + i * 13;
    if (i < wanted) {
      gpx_color(248, 92, 62);
      gpx_tri(x, 4, x + 9, 4, x + 4, 14);
    } else {
      gpx_box(x, 6, 8, 6, 52, 58, 68);
    }
  }
  // Objectif compact.
  gpx_box(4, 25, 224, 12, 12, 16, 22);
  buf[0] = 'O'; buf[1] = 'B'; buf[2] = 'J'; buf[3] = 'E'; buf[4] = 'C'; buf[5] = 'T'; buf[6] = 'I'; buf[7] = 'F'; buf[8] = ' '; buf[9] = 0;
  if (mission == 0) {
    copy_msg(buf + 9, "VOITURE MARQUEE", 20);
  } else if (mission == 1) {
    copy_msg(buf + 9, "MOTO MARQUEE", 20);
  } else if (mission == 2) {
    copy_msg(buf + 9, "EPICERIE - BRAQUAGE", 20);
  } else {
    copy_msg(buf + 9, "POINT VERT - LIVRAISON", 20);
  }
  gpx_text(8, 28, buf, 236, 214, 140, 1);
  // Distance.
  {
    int d = (iabs(tx - px) + iabs(ty - py)) / 10;
    gpx_text(164, 28, "DIST", 160, 170, 184, 1);
    gpx_num(192, 28, (u32)d, 170, 184, 198, 1);
    gpx_text(214, 28, "M", 170, 184, 198, 1);
  }
  // Indicateur de direction en haut a droite.
  {
    int dx = tx - px, dy = ty - py;
    int ax = iabs(dx), ay = iabs(dy);
    int sx = 300, sy = 31;
    gpx_color(248, 216, 96);
    if (ax > ay) {
      if (dx > 0) gpx_tri(sx - 5, sy - 4, sx - 5, sy + 4, sx + 5, sy);
      else gpx_tri(sx + 5, sy - 4, sx + 5, sy + 4, sx - 5, sy);
    } else {
      if (dy > 0) gpx_tri(sx - 4, sy - 5, sx + 4, sy - 5, sx, sy + 5);
      else gpx_tri(sx - 4, sy + 5, sx + 4, sy + 5, sx, sy - 5);
    }
  }
  draw_minimap();
  if (phoneT > 0) {
    int px0 = W - 30, py0 = 30;
    int vib = ((tick / 3) & 1) ? 1 : 0;
    gpx_box(px0 + vib, py0, 12, 18, 18, 22, 30);
    gpx_box(px0 + 1 + vib, py0 + 2, 10, 13, 90, 190 + (tick & 1) * 50, 230);
    gpx_box(px0 + 4 + vib, py0 + 15, 4, 2, 160, 170, 186);
    gpx_text_center(160, 42, "APPEL ENTRANT - NOUVEAU CONTRAT", 244, 226, 160, 1);
  }
}

static void draw_play(void) {
  int cx = cam_x(), cy = cam_y();
  int i, j;
  draw_roads(cx, cy);
  // Batiments et parc.
  for (j = 0; j < 4; j++) {
    for (i = 0; i < 5; i++) {
      int sx = i * CELL + 32 - cx;
      int sy = j * CELL + 32 - cy;
      if (sx > W + 8 || sy > H + 8 || sx < -104 || sy < -104) continue;
      if (i == 4 && j == 2) draw_park(sx, sy);
      else draw_building(i, j, sx, sy);
    }
  }
  // Marqueur de mission.
  {
    int tx, ty, sx, sy;
    mission_target(&tx, &ty);
    sx = tx - cx; sy = ty - cy;
    if (sx > -20 && sx < W + 20 && sy > -20 && sy < H + 20) {
      if (mission == 0) draw_marker(sx, sy, 250, 214, 80);
      else if (mission == 1) draw_marker(sx, sy, 246, 150, 70);
      else if (mission == 2) draw_marker(sx, sy, 240, 110, 80);
      else draw_marker(sx, sy, 76, 226, 112);
    }
  }
  // Pietons, malfaiteurs, fumeurs et telephones.
  for (i = 0; i < 10; i++) {
    int sx, sy;
    if (!npcs[i].on) continue;
    sx = npcs[i].x - cx; sy = npcs[i].y - cy;
    if (sx < -16 || sx > W + 16 || sy < -16 || sy > H + 16) continue;
    draw_npc(sx, sy, npcs[i].kind, npcs[i].phase, npcs[i].kind == 0 && (npcs[i].phase % 60) < 8);
  }
  // Fumee (incendies, pots d'echappement, cigarettes).
  for (i = 0; i < 18; i++) {
    if (smoke[i].life <= 0) continue;
    {
      int sx = smoke[i].x - cx, sy = smoke[i].y - cy;
      int c = 58 + smoke[i].r * 4;
      if (sx > -12 && sx < W + 12 && sy > -12 && sy < H + 12) {
        gpx_color(c, c + 2, c + 5);
        gpx_circle(sx, sy, smoke[i].r);
      }
    }
  }
  // Voitures garees / joueur / police.
  for (i = 0; i < 8; i++) {
    int sx = cars[i].x - cx, sy = cars[i].y - cy;
    if (sx < -20 || sx > W + 20 || sy < -20 || sy > H + 20) continue;
    draw_car(sx, sy, cars[i].r, cars[i].g, cars[i].b, cars[i].dir, i == carIdx, 0);
  }
  // Motos.
  for (i = 0; i < 4; i++) {
    int sx = bikes[i].x - cx, sy = bikes[i].y - cy;
    if (sx < -20 || sx > W + 20 || sy < -20 || sy > H + 20) continue;
    draw_bike(sx, sy, bikes[i].r, bikes[i].g, bikes[i].b, bikes[i].dir, i == bikeIdx);
  }
  for (i = 0; i < 4; i++) {
    int sx, sy;
    if (!cops[i].on) continue;
    sx = cops[i].x - cx; sy = cops[i].y - cy;
    if (sx < -24 || sx > W + 24 || sy < -24 || sy > H + 24) continue;
    if (iabs(cops[i].x - px) + iabs(cops[i].y - py) < 46) {
      // Policier a pied qui frappe avec sa matraque.
      int swing = cops[i].swing;
      gpx_box(sx - 4, sy + 4, 8, 3, 20, 24, 30);
      gpx_box(sx - 3, sy - 4, 6, 9, 34, 62, 136);
      gpx_box(sx - 2, sy - 10, 5, 6, 224, 182, 140);
      gpx_box(sx - 4, sy - 12, 9, 3, 26, 54, 126);
      gpx_box(sx - 5, sy - 9, 2, 3, 24, 30, 44);
      if (swing > 0) {
        gpx_color(226, 220, 196);
        gpx_line(sx + 3, sy - 4, sx + 13, sy - 1 - (swing > 9 ? 8 : 0));
        gpx_box(sx + 10, sy - 7 - (swing > 9 ? 8 : 0), 5, 3, 36, 34, 40);
      } else {
        gpx_box(sx + 3, sy - 3, 2, 7, 226, 220, 196);
      }
    } else {
      draw_car(sx, sy, 30, 64, 128, 0, 0, 1);
    }
  }
  if (carIdx < 0 && bikeIdx < 0) draw_person(px - cx, py - cy);
  // Tremblement leger en cas de choc : bandes laterales.
  if (shake > 0) {
    gpx_box(0, 0, 3, H, 180, 40, 32);
    gpx_box(W - 3, 0, 3, H, 180, 40, 32);
  }
  draw_hud();
  // Messages / sous-titres.
  if (msgT > 0) {
    int w = gpx_text_width(msg2, 1);
    if (w < 150) w = 150;
    if (w > 203) w = 203;
    gpx_box(4, H - 30, w + 16, 27, 10, 14, 20);
    gpx_box(4, H - 30, w + 16, 1, 226, 170, 86);
    gpx_text(12, H - 26, msg1, 255, 224, 140, 1);
    gpx_text(12, H - 16, msg2, 230, 236, 242, 1);
  }
}

// --------------------------------------------------------------- ecrans
static void draw_panel(int x, int y, int w, int h) {
  gpx_box(x + 3, y + 3, w, h, 6, 8, 12);
  gpx_box(x, y, w, h, 14, 18, 25);
  gpx_box(x, y, w, 2, 226, 170, 86);
  gpx_box(x, y + h - 1, w, 1, 46, 54, 66);
}

static void draw_title_bg(void) {
  int i, x, h;
  for (i = 0; i < 9; i++)
    gpx_box(0, i * 20, W, 20, 10 + i * 3, 14 + i * 4, 30 + i * 6);
  // Etoiles.
  for (i = 0; i < 34; i++) {
    int sx = (i * 97 + 13) % W;
    int sy = (i * 53 + 7) % 92;
    int tw = ((tick / 20 + i) % 3) != 0;
    if (tw) gpx_box(sx, sy, 1, 1, 190 + (i & 1) * 50, 190, 170);
  }
  // Lune.
  gpx_color(238, 224, 176); gpx_circle(268, 26, 11);
  gpx_color(14, 20, 38); gpx_circle(263, 23, 9);
  // Ligne de buildings lointains.
  for (i = 0; i < 13; i++) {
    x = i * 26 - 8;
    h = 26 + ((i * 37 + 11) % 36);
    gpx_box(x, 112 - h, 24, h + 68, 16 + (i & 1) * 4, 20 + (i & 1) * 5, 38 + (i & 3) * 3);
    gpx_box(x + 3, 112 - h + 6, 6, 5, 200, 180, 96);
    gpx_box(x + 14, 112 - h + 6, 6, 5, 48, 64, 92);
    gpx_box(x + 3, 112 - h + 20, 6, 5, 48, 64, 92);
    gpx_box(x + 14, 112 - h + 20, 6, 5, 200, 180, 96);
  }
  gpx_box(0, 146, W, 34, 12, 16, 24);
}

static void draw_opening(void) {
  int i, t = openingT;
  if (t < 110) {
    gpx_box(0, 0, W, H, 6, 8, 12);
    for (i = 0; i < 8; i++) gpx_box(0, i * 24, W, 1, 16 + i * 3, 20 + i * 4, 34 + i * 5);
    gpx_text_center(160, 66, "VIRTIX STUDIO CODING", 248, 226, 156, 3);
    gpx_text_center(160, 96, "PRESENTE", 180, 190, 204, 1);
    gpx_box(110, 114, 100, 1, 226, 170, 86);
    gpx_text_center(160, 126, "COC - CITY OF CRIMINAL", 232, 224, 202, 1);
    if (t > 24 && (tick / 10) & 1) gpx_text_center(160, 164, "A : PASSER", 170, 176, 188, 1);
    return;
  }
  if (t < 205) {
    draw_title_bg();
    gpx_text_center(160, 24, "COC", 240, 74, 54, 5);
    gpx_text_center(160, 74, "CITY OF CRIMINAL", 250, 224, 166, 2);
    gpx_text_center(160, 98, "UNE OUVRURE VIRTIX STUDIO CODING", 170, 184, 200, 1);
    gpx_text_center(160, 122, "VOIX FRANCAISES ET SOUS-TITRES", 200, 210, 222, 1);
    if ((tick / 10) & 1) gpx_text_center(160, 164, "A : PASSER", 170, 176, 188, 1);
    return;
  }
  {
    // Opening troisieme personne : pieds du heros courant dans la ville,
    // reflets sur la chaussee mouillee, neons et circulation.
    int run = t / 4;
    int stride = (run & 1) ? 7 : -7;
    int bob = (run & 1) ? 0 : 2;
    // Ciel et immeubles.
    for (i = 0; i < 9; i++) gpx_box(0, i * 8, W, 8, 8 + i * 2, 12 + i * 3, 26 + i * 4);
    for (i = 0; i < 12; i++) {
      int x = i * 29 - 6;
      int h = 50 + ((i * 37 + 13) % 60);
      gpx_box(x, 104 - h, 25, h, 16 + (i % 3) * 5, 20 + (i % 4) * 5, 38 + (i % 4) * 6);
      gpx_box(x + 3, 104 - h + 8, 6, 6, ((i * 7 + t / 20) % 5) ? 224 : 40, ((i * 7 + t / 20) % 5) ? 204 : 70, ((i * 7 + t / 20) % 5) ? 118 : 100);
      gpx_box(x + 14, 104 - h + 8, 6, 6, 40, 58, 90);
      gpx_box(x + 3, 104 - h + 26, 6, 6, 40, 58, 90);
      gpx_box(x + 14, 104 - h + 26, 6, 6, ((i + t / 25) % 4) ? 224 : 46, ((i + t / 25) % 4) ? 196 : 68, ((i + t / 25) % 4) ? 110 : 104);
    }
    gpx_box(0, 104, W, 3, 226, 170, 86);
    // Chaussee mouillee.
    gpx_box(0, 107, W, 73, 24, 28, 38);
    for (i = 0; i < 9; i++) {
      int x = ((i * 71 + run * 9) % 380) - 30;
      gpx_box(x, 118 + (i % 3) * 19, 34, 2, 70, 78, 98);
      gpx_box(x + 10, 142 + (i % 2) * 20, 22, 1, 110, 100, 84);
    }
    // Neons reflechis.
    gpx_box(22, 110, 46, 3, 220, 74, 64);
    gpx_box(22, 114, 32, 2, 150, 50, 46);
    gpx_box(248, 110, 50, 3, 74, 190, 226);
    gpx_box(256, 114, 34, 2, 48, 128, 160);
    // Voiture au loin.
    {
      int cx = 40 + ((t * 2) % 300);
      gpx_box(cx, 116, 30, 10, 156, 58, 50);
      gpx_box(cx + 6, 112, 14, 5, 110, 42, 38);
      gpx_box(cx + 26, 118, 4, 3, 250, 236, 170);
    }
    // Heros de dos, troisieme personne.
    {
      int hx = 160, hy = 124;
      // Reflet inverse du heros sur le sol mouille.
      gpx_box(hx - 13, hy + 6, 26, 42, 18, 26, 40);
      gpx_box(hx - 10, hy + 8, 8, 30 + bob, 14, 22, 36);
      gpx_box(hx + 2, hy + 8, 8, 30 - bob, 14, 22, 36);
      gpx_box(hx - 12, hy + 26, 24, 2, 70, 96, 130);
      // Jambes courant (pieds visibles).
      gpx_box(hx - 9, hy + 18 - stride / 2, 7, 24 + stride, 34, 40, 54);
      gpx_box(hx + 2, hy + 18 + stride / 2, 7, 24 - stride, 34, 40, 54);
      gpx_box(hx - 10, hy + 42 - stride / 2, 9, 4, 230, 226, 214);
      gpx_box(hx + 1, hy + 42 + stride / 2, 9, 4, 230, 226, 214);
      // Torse, veste, bras, tete et casquette.
      gpx_box(hx - 13 - bob, hy - 12 + bob, 26, 34, 44, 56, 74);
      gpx_box(hx - 13 - bob, hy - 10 + bob, 5, 26, 228, 172, 82);
      gpx_box(hx + 8 + bob, hy - 10 + bob, 5, 26, 228, 172, 82);
      gpx_box(hx - 15, hy - 6 + bob, 4, 14, 30, 38, 52);
      gpx_box(hx + 11, hy - 6 - bob, 4, 14, 30, 38, 52);
      gpx_box(hx - 8, hy - 28 + bob, 16, 17, 42, 48, 62);
      gpx_box(hx - 9, hy - 32 + bob, 18, 7, 28, 32, 42);
      gpx_box(hx - 7, hy - 24 + bob, 14, 2, 226, 170, 86);
    }
    // Pluie fine.
    for (i = 0; i < 28; i++) {
      int rx = (i * 53 + run * 5) % (W + 20) - 10;
      int ry = (i * 31 + run * 11) % (H - 24) + 4;
      gpx_color(120, 144, 176);
      gpx_line(rx, ry, rx - 2, ry + 6);
    }
    gpx_box(0, 0, W, 22, 8, 10, 16);
    gpx_box(0, 22, W, 1, 226, 170, 86);
    gpx_text_center(160, 5, "COC - CITY OF CRIMINAL", 248, 226, 156, 2);
    gpx_box(56, 160, 208, 14, 8, 10, 16);
    gpx_text_center(160, 164, "A : PASSER L'OUVERTURE", 190, 196, 208, 1);
  }
}

static void draw_cine(void) {
  int i;
  if (cineKind == 0) {
    // Cinematique d'arrestation.
    for (i = 0; i < 9; i++) gpx_box(0, i * 20, W, 20, 8 + i * 2, 10 + i * 2, 20 + i * 3);
    gpx_box(0, 126, W, 54, 28, 30, 38);
    gpx_box(0, 126, W, 2, 70, 74, 86);
    // Voiture de police et gyrophares.
    gpx_box(38, 106, 74, 22, 32, 62, 128);
    gpx_box(50, 96, 40, 12, 24, 50, 110);
    gpx_box(54, 100, 14, 7, 64, 82, 112);
    gpx_box(66, 91, 8, 5, (tick / 5) & 1 ? 250 : 70, 40, 40);
    gpx_box(76, 91, 8, 5, (tick / 5) & 1 ? 70 : 250, 60, 60);
    gpx_box(104, 108, 4, 3, 250, 236, 170);
    // Deux policiers et le heros menottes aux poings.
    for (i = 0; i < 2; i++) {
      int x = 182 + i * 54;
      gpx_box(x - 7, 132, 14, 6, 16, 18, 24);
      gpx_box(x - 6, 100, 12, 30, 34, 62, 136);
      gpx_box(x - 5, 82, 10, 14, 224, 180, 138);
      gpx_box(x - 7, 78, 14, 5, 26, 54, 126);
    }
    gpx_box(142, 104, 22, 32, 66, 74, 92);
    gpx_box(131, 112, 22, 6, 66, 74, 92);
    gpx_box(147, 144, 9, 18, 34, 40, 54);
    gpx_box(159, 144, 9, 18, 34, 40, 54);
    gpx_box(145, 82, 16, 18, 210, 170, 130);
    gpx_box(144, 78, 18, 6, 32, 34, 40);
    gpx_box(148, 100, 10, 2, 190, 196, 208);
    gpx_box(0, 0, W, 30, 8, 10, 16);
    gpx_box(0, 30, W, 1, 226, 170, 86);
    gpx_text_center(160, 8, "CINEMATIQUE - ARRESTATION", 248, 226, 156, 2);
    gpx_box(38, 140, 250, 30, 8, 10, 16);
    gpx_box(38, 140, 250, 1, 220, 90, 80);
    gpx_text_center(160, 146, "LA POLICE VOUS A ARRETE", 244, 112, 96, 2);
    gpx_text_center(160, 160, "AMENDE DE 50% SUR VOTRE BUTIN", 226, 226, 214, 1);
    gpx_text_center(160, 34, "AUTEUR : VIRTIX STUDIO CODING", 190, 200, 214, 1);
  } else {
    // Cinematique de braquage.
    gpx_box(0, 0, W, H, 62, 54, 46);
    gpx_box(0, 120, W, 60, 44, 38, 34);
    gpx_box(24, 44, 118, 40, 236, 190, 70);
    gpx_text_center(83, 56, "EPICERIE", 36, 24, 16, 2);
    gpx_box(28, 86, 110, 44, 48, 42, 38);
    gpx_box(34, 92, 98, 32, 92, 70, 52);
    gpx_box(42, 100, 14, 18, 230, 200, 80);
    gpx_box(62, 100, 14, 18, 212, 74, 62);
    gpx_box(110, 96, 16, 22, 80, 84, 92);
    // Hero et sac de billets.
    gpx_box(202, 96, 24, 38, 44, 56, 74);
    gpx_box(198, 134, 10, 22, 32, 38, 52);
    gpx_box(220, 134, 10, 22, 32, 38, 52);
    gpx_box(204, 72, 18, 20, 212, 172, 132);
    gpx_box(203, 68, 20, 6, 28, 32, 42);
    gpx_box(226, 112, 16, 14, 232, 206, 120);
    gpx_box(229, 109, 4, 5, 232, 206, 120);
    gpx_text_center(160, 22, "CINEMATIQUE - BRAQUAGE", 248, 226, 156, 2);
    gpx_box(20, 148, 280, 26, 8, 10, 16);
    gpx_box(20, 148, 280, 1, 226, 170, 86);
    gpx_text_center(160, 153, "CAISSE VIDEE ! LA POLICE ARRIVE", 244, 122, 96, 1);
    gpx_text_center(160, 164, "AUTEUR : VIRTIX STUDIO CODING", 216, 222, 232, 1);
    for (i = 0; i < 6; i++) {
      if ((tick / 5 + i) & 1) gpx_box(i * 54, 0, 54, 3, 240, 60, 60);
      else gpx_box(i * 54, 0, 54, 3, 70, 110, 240);
    }
  }
  if (cineT > 24 && (tick / 10) & 1) gpx_text_center(160, 172, "A : PASSER", 170, 176, 188, 1);
}

static void draw_title(void) {
  static const char* items[4] = {"NOUVELLE PARTIE", "CONTINUER", "COMMANDES", "FICHE DU JEU"};
  int i;
  draw_title_bg();
  gpx_text_center(160, 12, "COC", 20, 14, 16, 5);
  gpx_text_center(157, 9, "COC", 240, 74, 54, 5);
  gpx_text_center(160, 48, "CITY OF CRIMINAL", 250, 224, 166, 2);
  gpx_text_center(160, 68, "VIRTIX STUDIO CODING", 170, 184, 200, 1);
  draw_panel(42, 78, 236, 98);
  for (i = 0; i < 4; i++) {
    int y = 86 + i * 21;
    int enabled = (i != 1) || hasSave;
    if (i == menuSel) {
      gpx_box(50, y - 3, 220, 18, 226, 170, 86);
      gpx_text_center(160, y, items[i], 22, 18, 14, 2);
      gpx_text(56, y + 1, ">", 22, 18, 14, 2);
    } else if (!enabled) {
      gpx_text_center(160, y, items[i], 94, 100, 112, 2);
    } else {
      gpx_text_center(160, y, items[i], 232, 236, 242, 2);
    }
  }
  if (hasSave) {
    gpx_text(12, 168, "SAUVEGARDE", 160, 170, 184, 1);
    gpx_num(90, 168, (u32)sv.best, 250, 220, 140, 1);
  }
  gpx_text_center(260, 168, "A : VALIDER", 170, 182, 196, 1);
}

static void draw_help(void) {
  draw_title_bg();
  gpx_box(0, 0, W, H, 12, 16, 24);
  draw_panel(18, 10, 284, 160);
  gpx_text(34, 20, "COMMANDES", 255, 222, 144, 2);
  gpx_box(34, 40, 42, 2, 226, 170, 86);
  gpx_text(34, 50, "FLECHES / JOYSTICK : MARCHER OU CONDUIRE", 232, 236, 242, 1);
  gpx_text(34, 64, "A : VOLER UNE VOITURE / INTERAGIR", 232, 236, 242, 1);
  gpx_text(34, 78, "B : SORTIR DU VEHICULE", 232, 236, 242, 1);
  gpx_text(34, 92, "Z : SPRINT A PIED", 232, 236, 242, 1);
  gpx_text(34, 110, "A PIED : BRAQUEZ L'EPICERIE (MISSION)", 170, 184, 198, 1);
  gpx_text(34, 124, "EN VOITURE : LIVREZ AU POINT VERT", 170, 184, 198, 1);
  gpx_text(34, 138, "SEMEZ LA POLICE POUR REDUIRE LA RECHERCHE", 170, 184, 198, 1);
  gpx_text_center(160, 156, "A OU B : RETOUR", 226, 170, 86, 1);
}

static void draw_info(void) {
  char buf[40];
  draw_title_bg();
  gpx_box(0, 0, W, H, 12, 16, 24);
  draw_panel(18, 10, 284, 160);
  gpx_text(34, 20, "COC", 240, 80, 56, 3);
  gpx_text(106, 26, "CITY OF CRIMINAL", 250, 226, 166, 2);
  gpx_box(34, 50, 52, 2, 226, 170, 86);
  gpx_text(34, 60, "JEU GPX 320X180  -  1 JOUEUR", 170, 184, 198, 1);
  gpx_text(34, 74, "AUTEUR : VIRTIX STUDIO CODING", 232, 236, 242, 1);
  gpx_text(34, 90, "VILLE OUVERTE : VOLS VOITURE/MOTO,", 204, 212, 222, 1);
  gpx_text(34, 102, "BRAQUAGE, LIVRAISON, POLICE, MOTOS.", 204, 212, 222, 1);
  gpx_text(34, 118, "OUVERTURE, CINEMATIQUES, VOIX VF,", 204, 212, 222, 1);
  gpx_text(34, 134, "BUTIN TOTAL :", 170, 184, 198, 1);
  gpx_num(112, 134, (u32)sv.cash, 250, 224, 140, 1);
  gpx_text(184, 134, "MEILLEUR :", 170, 184, 198, 1);
  gpx_num(244, 134, (u32)sv.best, 250, 224, 140, 1);
  gpx_text(34, 146, "MISSIONS :", 170, 184, 198, 1);
  gpx_num(94, 146, (u32)sv.missions, 232, 236, 242, 1);
  (void)buf;
  gpx_text_center(160, 158, "A OU B : RETOUR", 226, 170, 86, 1);
}

// --------------------------------------------------------------- menu
static void update_title(struct GpxPad* p, int eA, int eU, int eD) {
  if (eU) { menuSel = (menuSel + 3) % 4; sfx_add(700, 22, 35, 0); }
  if (eD) { menuSel = (menuSel + 1) % 4; sfx_add(700, 22, 35, 0); }
  if (eA) {
    if (menuSel == 0) {
      sfx_add(880, 60, 50, 0);
      start_play(1);
    } else if (menuSel == 1) {
      if (hasSave) {
        sfx_add(880, 60, 50, 0);
        start_play(0);
      } else {
        sfx_add(170, 80, 40, 0);
      }
    } else if (menuSel == 2) {
      state = ST_HELP;
      sfx_add(700, 35, 40, 0);
    } else {
      state = ST_INFO;
      sfx_add(700, 35, 40, 0);
    }
  }
  (void)p;
}

// --------------------------------------------------------------- boucle
void _start(void) {
  struct GpxPad p;
  int eA, eB, eZ, eL, eR, eU, eD;
  load_save();
  state = ST_TITLE;
  menuSel = 0;
  tick = 0; msgT = 0;
  prevA = prevB = prevZ = prevL = prevR = prevU = prevD = 0;
  if (sv.magic != MAGIC) { sv.magic = 0; sv.cash = 0; sv.missions = 0; sv.best = 0; sv.mission = 0; }
  reset_cars();
  px = 240; py = 150; carIdx = -1; cash = 0; missions = 0; mission = 0;
  health = 100; wanted = 0; best = sv.best; targetCar = 0;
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
    voice_update();
    if (state == ST_TITLE) {
      update_title(&p, eA, eU, eD);
    } else if (state == ST_HELP || state == ST_INFO) {
      if (eA || eB) {
        state = ST_TITLE;
        sfx_add(600, 30, 35, 0);
      }
    } else if (state == ST_OPENING) {
      openingT++;
      if ((eA && openingT > 30) || openingT > 420) {
        state = ST_PLAY;
        subtitle("COC", "CITY OF CRIMINAL - BIENVENUE", 130);
        sfx_add(820, 60, 50, 0);
      }
    } else if (state == ST_CINE) {
      cineT++;
      if ((eA && cineT > 30) || cineT > 190) {
        state = ST_PLAY;
        sfx_add(700, 45, 42, 0);
      }
    } else {
      update_play(&p, eA, eB);
    }
    if (state == ST_TITLE) draw_title();
    else if (state == ST_HELP) draw_help();
    else if (state == ST_INFO) draw_info();
    else if (state == ST_OPENING) draw_opening();
    else if (state == ST_CINE) draw_cine();
    else draw_play();
    gpx_frame();
    (void)eZ; (void)eL; (void)eR;
  }
}
