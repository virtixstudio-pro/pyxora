// Copyright (c) 2026 VIRTIX STUDIO. Tous droits reserves.
// LISIERE NOIRE : aventure 3D pseudo-perspective en foret pour la VM GPX.
// 5 missions, ennemis, cristaux, baies, phare, inventaire, cinematique
// d'ouverture, voix francaises (syscall 31), sauvegarde de la progression.
#include "gpxlib.h"

#define W 320
#define H 180
#define MAGIC 0x4C4E4F31
#define ST_TITLE 0
#define ST_HELP 1
#define ST_INFO 2
#define ST_INTRO 3
#define ST_PLAY 4
#define ST_PAUSE 5
#define ST_DEAD 6
#define ST_END 7

struct Save {
  int magic, mission, done, amber, hp, berries, bark, shards, best;
};
struct Tree { int x, z, seed; };
struct Obj { int on, x, z, kind, hp, cd, flash, hit; };
struct Spark { int x, y, vx, vy, life, r, g, b; };
struct MissionDef {
  int type, target, reward;
  const char* title;
  const char* brief;
};

static const struct MissionDef MISSIONS[5] = {
  {0, 3, 4, "PURIFIER LA CLAIRIERE", "DETRUISEZ 3 CRISTAUX CORROMPUS"},
  {1, 3, 5, "CHASSER LES VEILLEURS", "ABATTEZ 3 VEILLEURS DE NOIRVEINE"},
  {2, 1, 3, "ATTEINDRE LE PHARE", "REJOIGNEZ LE PHARE AU FOND DE LA FORET"},
  {3, 4, 4, "RECOLTER LES BAIES", "CUEILLEZ 4 BAIES DE LUNE"},
  {0, 4, 6, "PURGER NOIRVEINE", "DETRUISEZ 4 CRISTAUX ET BRISEZ LE SCEAU"}
};

static struct Save sv;
static int state = ST_TITLE, menuSel, tick;
static int mission, doneInMission, hp, amber, berries, bark, shards;
static int px, pz, dashT, atkT, hitFlash, hurtCd, msgT;
static int hasSave, prevA, prevB, prevZ, prevL, prevR, prevU, prevD;
static int edgeA, edgeB, edgeZ, edgeL, edgeR, edgeU, edgeD;
static char msg1[44], msg2[44];
static int introT, cineT, shake;
static u32 rng = 0x4C495349u;
static struct Tree trees[18];
static struct Obj objs[8];
static int nObj;
static int beaconOn, beaconX, beaconZ;
static struct Spark sparks[20];
static int footT;

static int iabs(int v) { return v < 0 ? -v : v; }
static int clampv(int v, int a, int b) { return v < a ? a : (v > b ? b : v); }
static int rnd(int n) { return n <= 1 ? 0 : (int)((gpx_rand(&rng) >> 8) % (u32)n); }

static void copy_msg(char* d, const char* s, int maxn) {
  int i = 0;
  if (!s) { d[0] = 0; return; }
  while (s[i] && i < maxn - 1) { d[i] = s[i]; i++; }
  d[i] = 0;
}
static void subtitle(const char* a, const char* b, int t) {
  copy_msg(msg1, a, 44);
  copy_msg(msg2, b, 44);
  msgT = t;
}

// --------------------------------------------------------------- sauvegarde
static void save_write(void) {
  sv.magic = MAGIC;
  sv.mission = mission; sv.done = doneInMission; sv.amber = amber; sv.hp = hp;
  sv.berries = berries; sv.bark = bark; sv.shards = shards;
  gpx_save_write(&sv, (int)sizeof sv);
  hasSave = 1;
}
static void save_load(void) {
  sv.magic = 0;
  if (gpx_save_load(&sv, (int)sizeof sv) != (int)sizeof sv || sv.magic != MAGIC) {
    sv.magic = MAGIC; sv.mission = 0; sv.done = 0; sv.amber = 0; sv.hp = 100;
    sv.berries = 0; sv.bark = 0; sv.shards = 0; sv.best = 0;
    hasSave = 0;
    return;
  }
  if (sv.mission < 0 || sv.mission > 4) sv.mission = 0;
  if (sv.hp <= 0) sv.hp = 100;
  if (sv.amber < 0) sv.amber = 0;
  hasSave = 1;
}

// --------------------------------------------------------------- effets
static void spark_add(int x, int y, int n, int r, int g, int b) {
  int i;
  for (i = 0; i < 20 && n > 0; i++) {
    if (sparks[i].life > 0) continue;
    sparks[i].x = x; sparks[i].y = y;
    sparks[i].vx = rnd(7) - 3; sparks[i].vy = -rnd(5) - 1;
    sparks[i].life = 8 + rnd(10);
    sparks[i].r = r; sparks[i].g = g; sparks[i].b = b;
    n--;
  }
}
static void sparks_update(void) {
  int i;
  for (i = 0; i < 20; i++) {
    if (sparks[i].life <= 0) continue;
    sparks[i].x += sparks[i].vx; sparks[i].y += sparks[i].vy;
    sparks[i].vy++; sparks[i].life--;
  }
}
static void sparks_draw(void) {
  int i;
  for (i = 0; i < 20; i++) {
    if (sparks[i].life <= 0) continue;
    gpx_box(sparks[i].x, sparks[i].y, 2, 2, sparks[i].r, sparks[i].g, sparks[i].b);
  }
}

// --------------------------------------------------------------- monde
static int build_tree_ok(int x, int z, int i) {
  if (iabs(x) < 12 && iabs(z) < 10) return 0;
  return 1;
}
static void gen_trees(void) {
  int i;
  for (i = 0; i < 18; i++) {
    int x, z, tries = 0;
    do {
      x = rnd(260) - 130;
      z = 8 + rnd(205);
      tries++;
    } while (!build_tree_ok(x, z, i) && tries < 12);
    trees[i].x = x; trees[i].z = z; trees[i].seed = rnd(97) + 3;
  }
}
static void setup_mission(void) {
  int i, target = MISSIONS[mission].target, type = MISSIONS[mission].type;
  nObj = 0;
  beaconOn = 0;
  for (i = 0; i < 8; i++) { objs[i].on = 0; objs[i].kind = 0; objs[i].hp = 0; }
  for (i = 0; i < 20; i++) sparks[i].life = 0;
  if (type == 2) {
    beaconOn = 1;
    beaconX = clampv(px + (mission & 1 ? 68 : -68), -120, 120);
    beaconZ = clampv(pz + 82, 30, 208);
    return;
  }
  for (i = 0; i < target && i < 8; i++) {
    int x = clampv(px + rnd(130) - 65, -128, 128);
    int z = clampv(pz + 34 + rnd(85), 12, 214);
    objs[nObj].on = 1;
    objs[nObj].x = x; objs[nObj].z = z;
    objs[nObj].kind = type == 1 ? 2 : (type == 3 ? 1 : 0);
    objs[nObj].hp = type == 1 ? 100 : 1;
    objs[nObj].cd = rnd(30);
    objs[nObj].flash = 0; objs[nObj].hit = 0;
    nObj++;
  }
}
static void start_new(void) {
  mission = 0; doneInMission = 0; amber = 0; hp = 100;
  berries = 0; bark = 0; shards = 0;
  px = 0; pz = 26; dashT = 0; atkT = 0; hitFlash = 0; hurtCd = 0; msgT = 0;
  gen_trees();
  setup_mission();
  subtitle("LISIERE NOIRE", "TROUVEZ LES CRISTAUX CORROMPUS", 160);
  gpx_voice(30);
  state = ST_PLAY;
  save_write();
}
static void start_continue(void) {
  mission = clampv(sv.mission, 0, 4);
  doneInMission = clampv(sv.done, 0, MISSIONS[mission].target - 1);
  amber = sv.amber; hp = sv.hp > 0 ? sv.hp : 100;
  berries = sv.berries; bark = sv.bark; shards = sv.shards;
  px = 0; pz = 26; dashT = 0; atkT = 0; hitFlash = 0; hurtCd = 0; msgT = 0;
  gen_trees();
  setup_mission();
  subtitle("LISIERE NOIRE", "BON RETOUR, VEILLEUR", 150);
  gpx_voice(30);
  state = ST_PLAY;
}

static void mission_done(void) {
  int reward = MISSIONS[mission].reward;
  amber += reward;
  shards += 1 + (mission & 1);
  if (mission == 3) berries += 4;
  if (mission == 1 || mission == 4) bark += 1;
  doneInMission = 0;
  mission++;
  if (mission > 4) {
    mission = 4;
    sv.best = amber;
    save_write();
    state = ST_END;
    gpx_voice(28);
    gpx_sound(660, 80, 55);
    gpx_sound(880, 140, 60);
    return;
  }
  hp += 18;
  if (hp > 100) hp = 100;
  save_write();
  setup_mission();
  subtitle(MISSIONS[mission].title, MISSIONS[mission].brief, 170);
  gpx_voice(30);
  gpx_voice(31);
  gpx_sound(740, 90, 55);
}
static void die(void) {
  hp = 0;
  state = ST_DEAD;
  gpx_voice(29);
  gpx_sound(140, 260, 70);
  gpx_sound(95, 320, 66);
}
static void retry_mission(void) {
  hp = 100;
  doneInMission = 0;
  px = 0; pz = 26; hurtCd = 0; hitFlash = 0;
  setup_mission();
  state = ST_PLAY;
  subtitle(MISSIONS[mission].title, MISSIONS[mission].brief, 130);
}

// --------------------------------------------------------------- entrees
static void read_edges(void) {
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
  edgeL = l && !prevL; edgeR = rr && !prevR; edgeU = u && !prevU; edgeD = d && !prevD;
  edgeA = a && !prevA; edgeB = b && !prevB; edgeZ = z && !prevZ;
  prevL = l; prevR = rr; prevU = u; prevD = d; prevA = a; prevB = b; prevZ = z;
}
static int pressed_a(void) { return edgeA; }
static int held_b(void) { return prevB; }
static int pressed_b(void) { return edgeB; }
static int pressed_z(void) { return edgeZ; }
static int pressed_l(void) { return edgeL; }
static int pressed_r(void) { return edgeR; }
static int pressed_u(void) { return edgeU; }
static int pressed_d(void) { return edgeD; }

// --------------------------------------------------------------- jeu
static int nearest_obj(void) {
  int i, best = -1, bd = 34;
  for (i = 0; i < nObj; i++) {
    int d;
    if (!objs[i].on) continue;
    d = iabs(px - objs[i].x) + iabs(pz - objs[i].z);
    if (d < bd) { bd = d; best = i; }
  }
  return best;
}

static void update_play(void) {
  int dx = 0, dz = 0, spd = 3, i, eA = pressed_a(), eB = pressed_b(), eZ = pressed_z();
  int eL = pressed_l(), eR = pressed_r(), eU = pressed_u(), eD = pressed_d();
  if (msgT > 0) msgT--;
  if (shake > 0) shake--;
  if (hitFlash > 0) hitFlash--;
  if (hurtCd > 0) hurtCd--;
  if (atkT > 0) atkT--;
  if (dashT > 0) dashT--;
  if (eB) {
    state = ST_PAUSE;
    gpx_sound(420, 40, 32);
    return;
  }
  if (eZ && dashT <= 0) {
    dashT = 14;
    gpx_sound(560, 45, 38);
  }
  if (dashT > 0) spd = 6;
  if (eL) dx -= spd;
  if (eR) dx += spd;
  if (eU) dz += spd;
  if (eD) dz -= spd;
  if (dx && dz) { dx = dx * 3 / 4; dz = dz * 3 / 4; }
  px = clampv(px + dx, -132, 132);
  pz = clampv(pz + dz, 8, 214);
  if (dx || dz) footT++;
  if (eA && atkT <= 0) {
    int target = -1, bd = 44;
    atkT = 16;
    gpx_sound(300, 40, 36);
    for (i = 0; i < nObj; i++) {
      int d;
      if (!objs[i].on || objs[i].kind != 2) continue;
      d = iabs(px - objs[i].x) + iabs(pz - objs[i].z);
      if (d < bd) { bd = d; target = i; }
    }
    if (target >= 0) {
      objs[target].hp -= 45;
      objs[target].flash = 10;
      spark_add(160, 120, 5, 255, 190, 90);
      if (objs[target].hp <= 0) {
        objs[target].on = 0;
        doneInMission++;
        bark += 1;
        gpx_sound(220, 110, 55);
      }
    } else {
      int j = nearest_obj();
      if (j >= 0) {
        if (objs[j].kind == 0) {
          objs[j].on = 0;
          doneInMission++;
          amber += 1;
          spark_add(160, 120, 7, 120, 210, 230);
          gpx_sound(760, 80, 48);
        } else if (objs[j].kind == 1) {
          objs[j].on = 0;
          doneInMission++;
          berries += 1;
          spark_add(160, 120, 5, 180, 150, 240);
          gpx_sound(900, 70, 45);
        }
      } else if (beaconOn && iabs(px - beaconX) + iabs(pz - beaconZ) < 42) {
        beaconOn = 0;
        doneInMission++;
        gpx_sound(520, 100, 52);
      }
    }
  }
  // Ennemis : approche, attaque au contact.
  for (i = 0; i < nObj; i++) {
    int ddx, ddz, dist;
    if (!objs[i].on || objs[i].kind != 2) continue;
    if (objs[i].flash > 0) objs[i].flash--;
    if (objs[i].cd > 0) objs[i].cd--;
    ddx = px - objs[i].x; ddz = pz - objs[i].z;
    dist = iabs(ddx) + iabs(ddz);
    if (dist < 105 && dist > 16) {
      int mx = ddx > 0 ? 1 : (ddx < 0 ? -1 : 0);
      int mz = ddz > 0 ? 1 : (ddz < 0 ? -1 : 0);
      if (mx && mz) { mx = (mx > 0) ? 1 : -1; }
      objs[i].x += mx;
      if ((tick + i) & 1) objs[i].z += mz;
    }
    if (dist < 18 && objs[i].cd <= 0 && hurtCd <= 0) {
      int dmg = 9 + (mission >= 3 ? 3 : 0);
      hp -= dmg;
      hurtCd = 34;
      objs[i].cd = 55;
      hitFlash = 12;
      shake = 5;
      spark_add(150, 150, 4, 230, 80, 60);
      gpx_sound(150, 90, 52);
      if (hp <= 0) { die(); return; }
    }
  }
  sparks_update();
  if (doneInMission >= MISSIONS[mission].target && (MISSIONS[mission].type != 2 || !beaconOn)) {
    mission_done();
  }
}

// --------------------------------------------------------------- projection
static int cam_x(void) { return px * 2 / 3; }
static int cam_z(void) { return pz; }
static int project_x(int ox, int oz, int* sy, int* sc, int* depthOut) {
  int depth = oz - cam_z();
  int persp;
  if (depth < 14) return -999;
  persp = 4800 / (depth + 12);
  *sy = 74 + persp;
  *sc = 4200 / (depth + 12);
  if (depthOut) *depthOut = depth;
  return 160 + (ox - cam_x()) * persp / 120 + shake * ((tick & 1) ? 1 : -1) / 2;
}
static void draw_figure(int sx, int sy, int h, int kind, int flash, int bob, int seed) {
  int tr, tg, tb, hr, hg, hb, skinR, skinG, skinB;
  if (h < 10) h = 10;
  if (kind == 2) { tr = 62; tg = 42; tb = 74; hr = 148; hg = 92; hb = 210; }
  else if (kind == 3) { tr = 46; tg = 54; tb = 70; hr = 52; hg = 62; hb = 86; }
  else { tr = 48; tg = 82; tb = 58; hr = 66; hg = 110; hb = 82; }
  if (flash > 0 && (flash & 2)) { tr = 245; tg = 230; tb = 180; }
  skinR = 206; skinG = 166; skinB = 128;
  if (kind == 2) { skinR = 170; skinG = 188; skinB = 176; }
  // ombre.
  gpx_box(sx - h / 5, sy - 2, h * 2 / 5, 3, 8, 10, 14);
  // jambes.
  gpx_box(sx - h / 10 - 1 + bob, sy - h / 4, h / 8, h / 4, tr / 2, tg / 2, tb / 2);
  gpx_box(sx + h / 22 + 1 - bob, sy - h / 4, h / 8, h / 4, tr / 2, tg / 2, tb / 2);
  // torse / cape.
  gpx_box(sx - h / 7, sy - h * 3 / 4, h * 2 / 7, h / 2, tr, tg, tb);
  gpx_box(sx - h / 5, sy - h * 2 / 3, h / 14, h / 2, tr / 2 + 12, tg / 2 + 12, tb / 2 + 12);
  // bras.
  gpx_box(sx - h / 5 - h / 18, sy - h * 3 / 4 + 2, h / 16, h / 3, skinR, skinG, skinB);
  gpx_box(sx + h / 5, sy - h * 3 / 4 + 2, h / 16, h / 3, skinR, skinG, skinB);
  // tete et capuche.
  gpx_box(sx - h / 12, sy - h - h / 16, h / 6, h / 4, skinR, skinG, skinB);
  gpx_box(sx - h / 10, sy - h - h / 16, h / 5, h / 10, hr, hg, hb);
  if (kind == 2) {
    // yeux luisants du veilleur.
    gpx_box(sx - h / 16, sy - h + h / 12, 2, 2, 250, 236, 130);
    gpx_box(sx + h / 20, sy - h + h / 12, 2, 2, 250, 236, 130);
  }
  if (seed & 1) gpx_box(sx + h / 7, sy - h * 5 / 6, 2, h / 2, 190, 170, 120);
  if (kind == 2) gpx_box(sx - h / 4, sy - h * 3 / 4, h / 2, 1, 30, 26, 44);
}
static void draw_tree_far(int sx, int sy, int h, int seed) {
  int i;
  if (h < 8) h = 8;
  gpx_box(sx - h / 22 - 1, sy - h, h / 11 + 2, h, 34 + (seed & 7), 28 + (seed & 3), 24);
  for (i = 0; i < 4; i++) {
    int lw = h / 3 - i * h / 14;
    if (lw < 3) lw = 3;
    int ly = sy - h + i * h / 6;
    int col = 24 + (seed % 17) + i * 4;
    gpx_box(sx - lw / 2, ly, lw, h / 6 + 2, col, col + 26, col + 10);
    gpx_box(sx - lw / 6, ly - 2, lw / 3, h / 8, col + 10, col + 36, col + 14);
  }
}

static void draw_forest(void) {
  int i, j;
  // Ciel nocturne et brume.
  for (i = 0; i < 10; i++) gpx_box(0, i * 8, W, 8, 10 + i * 2, 14 + i * 2, 24 + i * 2);
  gpx_color(190, 204, 196);
  gpx_circle(250, 30, 11);
  gpx_box(246, 26, 20, 8, 10 + 16, 14 + 16, 24 + 16);
  for (i = 0; i < 5; i++) {
    int x = ((i * 71 + tick / 4) % 360) - 20;
    gpx_box(x, 62 + i * 4, 58, 3, 22 + i * 3, 28 + i * 3, 34 + i * 3);
  }
  // Lisiere lointaine.
  for (i = 0; i < 16; i++) {
    int x = i * 21 - 8;
    int h = 22 + ((i * 13) % 26);
    gpx_box(x, 80 - h, 14, h, 14, 24, 20);
    gpx_box(x + 4, 80 - h - 4, 8, 6, 18, 32, 24);
  }
  // Sol forestier et chemin.
  gpx_box(0, 80, W, 100, 18, 28, 22);
  for (i = 0; i < 8; i++) {
    int y = 86 + i * 12;
    gpx_box(146 - i * 3, y, 28 + i * 6, 2, 38, 48, 36);
  }
  // Arbres projetes tries du plus loin au plus proche.
  {
    int order[18];
    int n = 18;
    int sy[18], sc[18], sx[18];
    for (i = 0; i < n; i++) {
      int d;
      sx[i] = project_x(trees[i].x, trees[i].z, &sy[i], &sc[i], &d);
      order[i] = i;
      if (sx[i] == -999) { order[i] = -1; }
    }
    for (i = 0; i < n; i++) {
      if (order[i] < 0) continue;
      for (j = i + 1; j < n; j++) {
        if (order[j] < 0) continue;
        if (trees[order[i]].z < trees[order[j]].z) {
          int t = order[i]; order[i] = order[j]; order[j] = t;
        }
      }
    }
    for (i = 0; i < n; i++) {
      int k = order[i];
      if (k < 0 || sx[k] < -60 || sx[k] > W + 60) continue;
      draw_tree_far(sx[k], sy[k], sc[k], trees[k].seed);
    }
  }
  // Objets de mission tries par profondeur.
  {
    int order[8], n = 0;
    for (i = 0; i < nObj && n < 8; i++) {
      if (objs[i].on) { order[n] = i; n++; }
    }
    for (i = 0; i < n; i++)
      for (j = i + 1; j < n; j++)
        if (objs[order[i]].z < objs[order[j]].z) { int t = order[i]; order[i] = order[j]; order[j] = t; }
    if (beaconOn) {
      int sy, sc, d, bx = project_x(beaconX, beaconZ, &sy, &sc, &d);
      if (bx != -999 && bx > -40 && bx < W + 40) {
        int h = sc * 9 / 10; if (h < 12) h = 12;
        gpx_box(bx - h / 10, sy - h, h / 5, h, 96, 98, 104);
        gpx_box(bx - h / 7, sy - h, h * 2 / 7, h / 7, 224, 178, 88);
        gpx_box(bx - h / 12, sy - h - h / 10, h / 6, h / 10, 250, 232, 150);
        gpx_box(bx - h / 5, sy - h - h / 3, h * 2 / 5, h / 5, 250, 236, 170);
      }
    }
    for (i = 0; i < n; i++) {
      struct Obj* o = &objs[order[i]];
      int sy, sc, d, ox = project_x(o->x, o->z, &sy, &sc, &d);
      if (ox == -999 || ox < -50 || ox > W + 50) continue;
      if (o->kind == 0) {
        int h = sc / 2; if (h < 8) h = 8;
        gpx_box(ox - 2, sy - 2, 4, 2, 18, 20, 24);
        gpx_color(86, 190, 220);
        gpx_tri(ox, sy - h - 4, ox - h / 3, sy - 2, ox + h / 3, sy - 2);
        gpx_color(170, 236, 250);
        gpx_tri(ox, sy - h, ox - h / 5, sy - 3, ox + h / 8, sy - 3);
        if ((tick / 8 + i) & 1) {
          gpx_box(ox - h / 2, sy - h / 3, 2, 2, 150, 230, 250);
          gpx_box(ox + h / 2, sy - h / 2, 2, 2, 150, 230, 250);
        }
      } else if (o->kind == 1) {
        int h = sc / 4; if (h < 5) h = 5;
        gpx_box(ox - 2, sy - h, 4, h, 42, 70, 44);
        gpx_color(160, 132, 230);
        gpx_circle(ox, sy - h, 4 + (sc / 30));
        gpx_box(ox + 1, sy - h - 3, 2, 2, 226, 204, 250);
        gpx_box(ox - 3, sy - h - 2, 2, 2, 226, 204, 250);
      } else {
        draw_figure(ox, sy, sc * 3 / 4, 2, o->flash, 0, order[i]);
        if (o->hp < 100) gpx_bar(ox - 12, sy - sc * 3 / 4 - 10, 24, 3, o->hp, 100, 210, 70, 80, 34, 30, 40);
      }
    }
  }
  // Heros de dos au premier plan.
  {
    int bob = ((footT / 5) & 1);
    int h = 58;
    int sx = 160, sy = 166;
    gpx_box(sx - 12, sy - 2, 26, 4, 8, 10, 14);
    gpx_box(sx - 7 + (bob ? 0 : -2), sy - 18, 6, 18, 28, 34, 32);
    gpx_box(sx + 2 + (bob ? 0 : 2), sy - 18, 6, 18, 28, 34, 32);
    gpx_box(sx - 9, sy - 44, 18, 28, 38, 70, 52);
    gpx_box(sx - 12, sy - 48, 8, 26, 32, 60, 46);
    gpx_box(sx - 6, sy - 64, 12, 12, 60, 48, 38);
    gpx_box(sx - 7, sy - 66, 14, 5, 46, 38, 30);
    gpx_box(sx + 8, sy - 40, 3, 24, 120, 104, 70);
    gpx_box(sx + 5, sy - 26, 10, 3, 200, 174, 96);
    gpx_box(sx - 10, sy - 44, 4, 16, 62, 112, 82);
    if (atkT > 0) {
      gpx_color(226, 206, 150);
      gpx_line(sx + 9, sy - 34, sx + 28, sy - 44);
      gpx_box(sx + 26, sy - 48, 5, 8, 190, 186, 170);
    }
  }
  sparks_draw();
  if (hitFlash > 0 && (hitFlash & 2)) {
    gpx_box(0, 0, W, 3, 210, 70, 60);
    gpx_box(0, H - 3, W, 3, 210, 70, 60);
  }
}

static void draw_subtitle(void) {
  if (msgT <= 0 || !msg1[0]) return;
  gpx_box(4, 151, 312, 25, 8, 10, 18);
  gpx_box(4, 151, 312, 1, 226, 170, 86);
  gpx_text_center(160, 154, msg1, 248, 236, 202, 1);
  if (msg2[0]) gpx_text_center(160, 164, msg2, 248, 236, 202, 1);
}
static void draw_hud(void) {
  int sec = MISSIONS[mission].target - doneInMission;
  gpx_box(0, 0, W, 24, 8, 10, 16);
  gpx_box(0, 24, W, 1, 64, 58, 48);
  gpx_text(6, 3, "LISIERE NOIRE", 240, 222, 172, 1);
  gpx_text(6, 13, MISSIONS[mission].title, 200, 204, 214, 1);
  gpx_text(178, 3, "MISSION", 160, 166, 176, 1);
  gpx_num(224, 3, (u32)(mission + 1), 248, 226, 150, 1);
  gpx_text(178, 13, "RESTE", 160, 166, 176, 1);
  gpx_num(214, 13, (u32)(sec < 0 ? 0 : sec), 248, 226, 150, 1);
  gpx_bar(6, 141, 72, 5, hp, 100, hp < 35 ? 230 : 90, hp < 35 ? 70 : 184, hp < 35 ? 60 : 110, 34, 34, 40);
  gpx_text(82, 140, "VIE", 190, 194, 200, 1);
  gpx_text(6, 153, "OR", 190, 180, 140, 1);
  gpx_num(22, 153, (u32)amber, 244, 216, 130, 1);
  gpx_text(6, 164, "BAIES", 170, 176, 186, 1);
  gpx_num(40, 164, (u32)berries, 200, 186, 240, 1);
  gpx_text(6, 175, "ECORCE", 170, 176, 186, 1);
  gpx_num(46, 175, (u32)bark, 196, 164, 124, 1);
  if (beaconOn) {
    int dir = beaconX > px ? 1 : (beaconX < px ? -1 : 0);
    gpx_text(W - 108, 164, dir > 0 ? "PHARE >" : (dir < 0 ? "< PHARE" : "PHARE"), 180, 226, 206, 1);
  }
  if (dashT > 0) gpx_text(W - 60, 174, "ELAN", 120, 200, 230, 1);
  draw_subtitle();
}

static void draw_title(void) {
  int i;
  static const char* ITEMS[4] = {"NOUVELLE AVENTURE", "CONTINUER", "COMMANDES", "FICHE DU JEU"};
  // Foret de nuit en fond.
  for (i = 0; i < 10; i++) gpx_box(0, i * 8, W, 8, 8 + i * 2, 12 + i * 2, 20 + i * 2);
  gpx_color(190, 206, 196);
  gpx_circle(258, 30, 10);
  for (i = 0; i < 14; i++) {
    int x = i * 24 - 6;
    int h = 30 + ((i * 17) % 38);
    gpx_box(x, 150 - h, 16, h, 12 + (i % 3) * 4, 24 + (i % 3) * 5, 18 + (i % 2) * 4);
    gpx_box(x + 4, 150 - h - 5, 8, h / 3, 16 + (i % 4) * 3, 32 + (i % 3) * 6, 22);
  }
  gpx_box(0, 150, W, 30, 16, 24, 18);
  gpx_box(0, 0, W, H, 8, 10, 14);
  gpx_box(0, 0, W, 44, 8, 10, 18);
  gpx_box(0, 44, W, 2, 226, 170, 86);
  gpx_text_center(160, 8, "LISIERE NOIRE", 248, 226, 156, 3);
  gpx_text_center(160, 32, "LES VEILLEURS DE NOIRVEINE", 200, 206, 218, 1);
  // Silhouette de veilleur et cristaux.
  gpx_color(86, 190, 220);
  gpx_tri(40, 96, 28, 132, 52, 132);
  gpx_color(160, 232, 250);
  gpx_tri(40, 104, 32, 130, 44, 130);
  draw_figure(270, 136, 42, 2, 0, 0, 1);
  gpx_box(58, 92, 204, 74, 8, 11, 18);
  gpx_box(58, 92, 204, 1, 226, 170, 86);
  gpx_box(58, 165, 204, 1, 226, 170, 86);
  for (i = 0; i < 4; i++) {
    int y = 98 + i * 16;
    int on = (i == 1 && !hasSave);
    if (i == menuSel) {
      gpx_box(66, y - 2, 188, 14, 226, 170, 86);
      gpx_text_center(160, y, ITEMS[i], 24, 18, 12, 1);
    } else {
      gpx_text_center(160, y, ITEMS[i], on ? 100 : 232, on ? 104 : 234, on ? 110 : 238, 1);
    }
  }
  gpx_text_center(160, 172, "AUTEUR : VIRTIX STUDIO CODING", 230, 220, 195, 1);
}
static void draw_help(void) {
  static const char* LINES[11] = {
    "FLECHES / JOYSTICK : MARCHER",
    "A : FRAPPER OU INTERAGIR",
    "B : PAUSE ET INVENTAIRE",
    "Z : ELAN RAPIDE",
    "DETRUISEZ LES CRISTAUX BLEUS",
    "ABATTEZ LES VEILLEURS VIOLETS",
    "CUEILLEZ LES BAIES DE LUNE",
    "REJOIGNEZ LE PHARE QUAND IL EST LA",
    "5 MISSIONS - SAUVEGARDE AUTOMATIQUE",
    "LES VOIX FRANCAISES SONT JOUEES PAR L'HOTE",
    "A / B : RETOUR"
  };
  int i;
  draw_forest();
  gpx_box(0, 0, W, H, 100, 102, 108);
  gpx_box(10, 8, 300, 164, 8, 11, 18);
  gpx_box(10, 8, 300, 1, 226, 170, 86);
  gpx_box(10, 171, 300, 1, 226, 170, 86);
  gpx_text_center(160, 15, "COMMANDES", 248, 226, 156, 2);
  for (i = 0; i < 11; i++) gpx_text_center(160, 38 + i * 11, LINES[i], 220, 224, 232, 1);
}
static void draw_info(void) {
  static const char* LINES[11] = {
    "GENRE : AVENTURE 3D EN FORET",
    "AUTEUR : VIRTIX STUDIO CODING",
    "FORMAT : GPXG / XV / ZIP",
    "5 MISSIONS : CRISTAUX, CHASSE,",
    "PHARE, BAIES DE LUNE, PURGE",
    "FORET PROCEDURALE, ENNEMIS, PHARE",
    "INVENTAIRE, VIE, OR ET ELAN",
    "CINEMATIQUE D'OUVERTURE",
    "VOIX FRANCAISES ET SOUS-TITRES",
    "SAUVEGARDE DE LA PROGRESSION",
    "A / B : RETOUR"
  };
  int i;
  draw_forest();
  gpx_box(0, 0, W, H, 100, 102, 108);
  gpx_box(10, 8, 300, 164, 8, 11, 18);
  gpx_box(10, 8, 300, 1, 226, 170, 86);
  gpx_box(10, 171, 300, 1, 226, 170, 86);
  gpx_text_center(160, 15, "FICHE DU JEU", 248, 226, 156, 2);
  for (i = 0; i < 11; i++) gpx_text_center(160, 38 + i * 11, LINES[i], 220, 224, 232, 1);
}
static void draw_intro(void) {
  int t = introT;
  draw_forest();
  gpx_box(0, 0, W, 26, 4, 5, 8);
  gpx_box(0, H - 26, W, 26, 4, 5, 8);
  if (t < 90) {
    gpx_text_center(160, 78, "VIRTIX STUDIO CODING", 232, 218, 178, 2);
    gpx_text_center(160, 100, "PRESENTE", 180, 186, 196, 1);
  } else if (t < 185) {
    gpx_text_center(160, 66, "LISIERE NOIRE", 248, 226, 156, 3);
    gpx_text_center(160, 96, "LES VEILLEURS DE NOIRVEINE", 200, 208, 220, 1);
  } else if (t < 280) {
    gpx_text_center(160, 78, "LA FORET DE NOIRVEINE EST CORROMPUE.", 232, 228, 210, 1);
    gpx_text_center(160, 94, "LES VEILLEURS ATTENDENT LEUR HEURE.", 232, 228, 210, 1);
    gpx_text_center(160, 112, "DEBOUT, VEILLEUR.", 244, 206, 130, 2);
  } else {
    gpx_text_center(160, 82, "LISIERE NOIRE", 248, 226, 156, 2);
    gpx_text_center(160, 106, "A : COMMENCER", 232, 228, 210, 1);
  }
  if (t > 24 && (tick / 12) & 1) gpx_text_center(160, 162, "A : PASSER", 190, 194, 200, 1);
}
static void draw_pause(void) {
  draw_forest();
  draw_hud();
  gpx_box(58, 40, 204, 108, 8, 11, 18);
  gpx_box(58, 40, 204, 1, 226, 170, 86);
  gpx_box(58, 147, 204, 1, 226, 170, 86);
  gpx_text_center(160, 48, "INVENTAIRE", 248, 226, 156, 2);
  gpx_text(78, 72, "OR AMBRE", 196, 190, 170, 1);
  gpx_num(230, 72, (u32)amber, 244, 216, 130, 1);
  gpx_text(78, 86, "BAIES DE LUNE", 196, 190, 170, 1);
  gpx_num(230, 86, (u32)berries, 200, 186, 240, 1);
  gpx_text(78, 100, "ECORCE SOMBRE", 196, 190, 170, 1);
  gpx_num(230, 100, (u32)bark, 196, 164, 124, 1);
  gpx_text(78, 114, "ECLATS DE BRAISE", 196, 190, 170, 1);
  gpx_num(230, 114, (u32)shards, 240, 164, 100, 1);
  gpx_text_center(160, 134, "MISSION :", 160, 170, 182, 1);
  gpx_text_center(160, 144, MISSIONS[mission].brief, 226, 220, 200, 1);
  gpx_text_center(160, 158, "A : REPRENDRE   B : MENU", 240, 216, 150, 1);
}
static void draw_dead(void) {
  draw_forest();
  gpx_box(0, 0, W, H, 70, 18, 20);
  gpx_box(30, 48, 260, 84, 8, 10, 16);
  gpx_box(30, 48, 260, 1, 220, 90, 80);
  gpx_box(30, 131, 260, 1, 220, 90, 80);
  gpx_text_center(160, 60, "VOUS ETES TOMBE", 242, 110, 96, 2);
  gpx_text_center(160, 86, "LA FORET RECLAME UN VEILLEUR.", 220, 214, 200, 1);
  gpx_text_center(160, 104, "A : REESSAYER   B : MENU", 240, 216, 150, 1);
}
static void draw_end(void) {
  int i;
  for (i = 0; i < 10; i++) gpx_box(0, i * 18, W, 18, 16 + i * 4, 26 + i * 5, 32 + i * 4);
  gpx_color(248, 220, 140);
  gpx_circle(160, 42, 22);
  gpx_box(0, 128, W, 52, 18, 30, 22);
  gpx_box(40, 62, 240, 104, 8, 11, 18);
  gpx_box(40, 62, 240, 1, 226, 170, 86);
  gpx_box(40, 165, 240, 1, 226, 170, 86);
  gpx_text_center(160, 70, "NOIRVEINE EST SAUVEE", 248, 226, 156, 2);
  gpx_text_center(160, 92, "LES VEILLEURS REPOSENT ENFIN.", 220, 222, 212, 1);
  gpx_text_center(160, 108, "OR AMBRE RECOLTE", 190, 196, 204, 1);
  gpx_num(200, 108, (u32)amber, 244, 216, 130, 1);
  gpx_text_center(160, 126, "A : RECOMMENCER   B : MENU", 240, 216, 150, 1);
  gpx_text_center(160, 152, "AUTEUR : VIRTIX STUDIO CODING", 230, 220, 195, 1);
}

static void draw_play_all(void) {
  draw_forest();
  draw_hud();
}

int main(void) {
  int i;
  save_load();
  gen_trees();
  setup_mission();
  for (i = 0; i < 20; i++) sparks[i].life = 0;
  for (;;) {
    read_edges();
    tick++;
    if (state == ST_TITLE) {
      if (pressed_u()) { menuSel = (menuSel + 3) % 4; gpx_sound(520, 30, 30); }
      if (pressed_d()) { menuSel = (menuSel + 1) % 4; gpx_sound(520, 30, 30); }
      if (pressed_a()) {
        gpx_sound(700, 50, 42);
        if (menuSel == 0) {
          start_new();
          state = ST_INTRO;
          introT = 0;
          gpx_voice(27);
          gpx_voice(30);
        } else if (menuSel == 1) {
          if (hasSave) start_continue();
          else { gpx_sound(240, 60, 40); }
        } else if (menuSel == 2) state = ST_HELP;
        else state = ST_INFO;
      }
      if (state == ST_TITLE) draw_title();
    } else if (state == ST_INTRO) {
      introT++;
      if ((pressed_a() && introT > 24) || introT > 360) {
        state = ST_PLAY;
        subtitle(MISSIONS[mission].title, MISSIONS[mission].brief, 170);
      }
      if (state == ST_INTRO) draw_intro();
    } else if (state == ST_PLAY) {
      update_play();
      if (state == ST_PLAY) draw_play_all();
      else if (state == ST_PAUSE) draw_pause();
      else if (state == ST_DEAD) draw_dead();
      else if (state == ST_END) draw_end();
    } else if (state == ST_PAUSE) {
      if (pressed_a()) state = ST_PLAY;
      else if (pressed_b()) { state = ST_TITLE; msgT = 0; }
      if (state == ST_PAUSE) draw_pause();
    } else if (state == ST_DEAD) {
      if (pressed_a()) retry_mission();
      else if (pressed_b()) { state = ST_TITLE; msgT = 0; }
      if (state == ST_DEAD) draw_dead();
    } else if (state == ST_END) {
      if (pressed_a()) {
        start_new();
      } else if (pressed_b()) { state = ST_TITLE; msgT = 0; }
      if (state == ST_END) draw_end();
    } else if (state == ST_HELP) {
      if (pressed_a() || pressed_b()) state = ST_TITLE;
      if (state == ST_HELP) draw_help();
    } else {
      if (pressed_a() || pressed_b()) state = ST_TITLE;
      if (state == ST_INFO) draw_info();
    }
    gpx_frame();
  }
}
