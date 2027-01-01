// Copyright (c) 2026 VIRTIX STUDIO. Tous droits reserves.
// Petite bibliotheque C pour ecrire des jeux GPX (VM 32 bits, ecran 320x180).
// Aucun appel libc : uniquement les syscalls 1,2,3,4,5,10 et des rectangles.
#pragma once

#include "gpx_font.h"

typedef unsigned char u8;
typedef signed char s8;
typedef unsigned short u16;
typedef signed short s16;
typedef unsigned int u32;
typedef int s32;

#define GPX_W 320
#define GPX_H 180
#define GPX_PI 31415

static inline void gpx_color(int r, int g, int b) {
  register int v0 asm("$2") = 1;
  register int a0 asm("$4") = r, a1 asm("$5") = g, a2 asm("$6") = b;
  asm volatile("syscall" : "+r"(v0) : "r"(a0), "r"(a1), "r"(a2)
               : "$8","$9","$10","$11","$12","$13","$14","$15","$24","$25","memory");
}
static inline void gpx_rect(int x, int y, int w, int h) {
  register int v0 asm("$2") = 2;
  register int a0 asm("$4") = x, a1 asm("$5") = y, a2 asm("$6") = w, a3 asm("$7") = h;
  asm volatile("syscall" : "+r"(v0) : "r"(a0), "r"(a1), "r"(a2), "r"(a3)
               : "$8","$9","$10","$11","$12","$13","$14","$15","$24","$25","memory");
}
static inline void gpx_frame(void) {
  register int v0 asm("$2") = 3;
  asm volatile("syscall" : "+r"(v0) :: "$8","$9","$10","$11","$12","$13","$14","$15","$24","$25","memory");
}
static inline u32 gpx_input(void) {
  register int v0 asm("$2") = 4;
  asm volatile("syscall" : "+r"(v0) :: "$8","$9","$10","$11","$12","$13","$14","$15","$24","$25","memory");
  return (u32)v0;
}
static inline void gpx_cls(void) {
  register int v0 asm("$2") = 5;
  asm volatile("syscall" : "+r"(v0) :: "$8","$9","$10","$11","$12","$13","$14","$15","$24","$25","memory");
}
static inline void gpx_quit(void) {
  register int v0 asm("$2") = 10;
  asm volatile("syscall" : "+r"(v0) :: "$8","$9","$10","$11","$12","$13","$14","$15","$24","$25","memory");
}
// GPU virtuel (couleur courante de gpx_color). Les calculs sont faits par
// l'emulateur : ils ne consomment pas le budget d'instructions du jeu.
static inline void gpx_line(int x0, int y0, int x1, int y1) {
  register int v0 asm("$2") = 11;
  register int a0 asm("$4") = x0;
  register int a1 asm("$5") = y0;
  register int a2 asm("$6") = x1;
  register int a3 asm("$7") = y1;
  asm volatile("syscall" : "+r"(v0) : "r"(a0), "r"(a1), "r"(a2), "r"(a3)
               : "$8","$9","$10","$11","$12","$13","$14","$15","$24","$25","memory");
}
static inline void gpx_tri(int x0, int y0, int x1, int y1, int x2, int y2) {
  int v[6] = {x0, y0, x1, y1, x2, y2};
  register int v0 asm("$2") = 12;
  register const int* a0 asm("$4") = v;
  asm volatile("syscall" : "+r"(v0) : "r"(a0)
               : "$8","$9","$10","$11","$12","$13","$14","$15","$24","$25","memory");
}
// Sprite : { largeur_lo, largeur_hi, hauteur_lo, hauteur_hi, pixels RGB332... }
// (octet 0 = transparent). flags : 1 = miroir, (echelle << 8).
static inline void gpx_sprite(const void* spr, int x, int y, int flags) {
  register int v0 asm("$2") = 13;
  register const void* a0 asm("$4") = spr;
  register int a1 asm("$5") = x;
  register int a2 asm("$6") = y;
  register int a3 asm("$7") = flags;
  asm volatile("syscall" : "+r"(v0) : "r"(a0), "r"(a1), "r"(a2), "r"(a3)
               : "$8","$9","$10","$11","$12","$13","$14","$15","$24","$25","memory");
}
static inline void gpx_circle(int cx, int cy, int rad) {
  register int v0 asm("$2") = 14;
  register int a0 asm("$4") = cx;
  register int a1 asm("$5") = cy;
  register int a2 asm("$6") = rad;
  asm volatile("syscall" : "+r"(v0) : "r"(a0), "r"(a1), "r"(a2)
               : "$8","$9","$10","$11","$12","$13","$14","$15","$24","$25","memory");
}
// Son : tonalite synthetisee (syscall 30).
static inline void gpx_sound(int hz, int ms, int vol) {
  register int v0 asm("$2") = 30;
  register int a0 asm("$4") = hz, a1 asm("$5") = ms, a2 asm("$6") = vol;
  asm volatile("syscall" : "+r"(v0) : "r"(a0), "r"(a1), "r"(a2)
               : "$8","$9","$10","$11","$12","$13","$14","$15","$24","$25","memory");
}
// Horloge hote en millisecondes (syscall 32) : utile pour mesurer les FPS.
static inline u32 gpx_time_ms(void) {
  register int v0 asm("$2") = 32;
  asm volatile("syscall" : "+r"(v0)
               :: "$8","$9","$10","$11","$12","$13","$14","$15","$24","$25","memory");
  return (u32)v0;
}
// Voix : demande a l'hote de jouer la voix id (banque vocale), syscall 31.
static inline void gpx_voice(int id) {
  register int v0 asm("$2") = 31;
  register int a0 asm("$4") = id;
  asm volatile("syscall" : "+r"(v0) : "r"(a0)
               : "$8","$9","$10","$11","$12","$13","$14","$15","$24","$25","memory");
}
// Sauvegarde du jeu (65536 octets max, un fichier par jeu).
// gpx_save_load : renvoie le nombre d'octets lus (0 = pas de sauvegarde).
static inline int gpx_save_load(void* dst, int n) {
  register int v0 asm("$2") = 20;
  register void* a0 asm("$4") = dst;
  register int a1 asm("$5") = n;
  asm volatile("syscall" : "+r"(v0) : "r"(a0), "r"(a1)
               : "$8","$9","$10","$11","$12","$13","$14","$15","$24","$25","memory");
  return v0;
}
// gpx_save_write : renvoie 1 si la sauvegarde est ecrite.
static inline int gpx_save_write(const void* src, int n) {
  register int v0 asm("$2") = 21;
  register const void* a0 asm("$4") = src;
  register int a1 asm("$5") = n;
  asm volatile("syscall" : "+r"(v0) : "r"(a0), "r"(a1)
               : "$8","$9","$10","$11","$12","$13","$14","$15","$24","$25","memory");
  return v0;
}
static inline void gpx_print(int v) {
  register int v0 asm("$2") = 7;
  register int a0 asm("$4") = v;
  asm volatile("syscall" : "+r"(v0) : "r"(a0)
               : "$8","$9","$10","$11","$12","$13","$14","$15","$24","$25","memory");
}

// Remplit l'ecran d'une couleur.
static inline void gpx_clear(int r, int g, int b) {
  gpx_color(r, g, b);
  gpx_cls();
}
// Rectangle colore.
static inline void gpx_box(int x, int y, int w, int h, int r, int g, int b) {
  if (w <= 0 || h <= 0) return;
  gpx_color(r, g, b);
  gpx_rect(x, y, w, h);
}

static inline int gpx_len(const char* s) {
  int n = 0;
  while (s[n]) ++n;
  return n;
}
static inline int gpx_text_width(const char* s, int sc) {
  if (!s[0]) return 0;
  int w = 0;
  int n = gpx_len(s);
  for (int i = 0; i < n; ++i) w += 6 * sc;
  return w - sc;
}
// Texte 5x7 : chaque ligne du glyphe est dessinee en segments de rectangles.
static inline void gpx_text(int x, int y, const char* s, int r, int g, int b, int sc) {
  if (sc < 1) sc = 1;
  gpx_color(r, g, b);
  int cx = x;
  for (int i = 0; s[i]; ++i) {
    int c = (u8)s[i];
    int idx = -1;
    if (c >= 32 && c < 128) idx = gpx_font_map[c - 32];
    if (idx >= 0) {
      const unsigned char* gl = gpx_font[idx];
      u8 mask = 1;
      for (int row = 0; row < 7; ++row) {
        int start = -1;
        for (int col = 0; col <= 5; ++col) {
          int on = 0;
          if (col < 5 && (gl[col] & mask) != 0) on = 1;
          if (on && start < 0) start = col;
          if (!on && start >= 0) {
            gpx_rect(cx + start * sc, y + row * sc, (col - start) * sc, sc);
            start = -1;
          }
        }
        mask <<= 1;
      }
    }
    cx += 6 * sc;
  }
}
static inline void gpx_text_center(int cx, int y, const char* s, int r, int g, int b, int sc) {
  gpx_text(cx - gpx_text_width(s, sc) / 2, y, s, r, g, b, sc);
}
// Nombre decimal sans division : soustractions de puissances de 10.
static inline void gpx_num(int x, int y, u32 v, int r, int g, int b, int sc) {
  static const u32 pw[10] = {1000000000u, 100000000u, 10000000u, 1000000u, 100000u,
                             10000u, 1000u, 100u, 10u, 1u};
  static const char* digs = "0123456789";
  char out[12];
  int n = 0, started = 0;
  for (int i = 0; i < 10; ++i) {
    int d = 0;
    while (v >= pw[i]) { v -= pw[i]; ++d; }
    if (d > 0 || started || i == 9) {
      // un seul chiffre par puissance (d <= 9)
      out[n++] = digs[d];
      started = 1;
    }
  }
  out[n] = 0;
  gpx_text(x, y, out, r, g, b, sc);
}
static inline void gpx_bar(int x, int y, int w, int h, int value, int maxv,
                           int fr, int fg, int fb, int br, int bg, int bb) {
  if (maxv < 1) maxv = 1;
  if (value < 0) value = 0;
  if (value > maxv) value = maxv;
  gpx_box(x, y, w, h, br, bg, bb);
  // Remplissage par accumulation : aucune multiplication ni division.
  int step = 0, rem = 0;
  for (int i = 0; i < w; ++i) {
    rem += value;
    if (rem >= maxv) {
      rem -= maxv;
      step = i + 1;
    }
  }
  if (step > 0) gpx_box(x, y, step, h, fr, fg, fb);
}
static inline u32 gpx_rand(u32* s) {
  u32 x = *s;
  x ^= x << 13;
  x ^= x >> 17;
  x ^= x << 5;
  *s = x;
  return x;
}

// Entrees unifiees : anciens bits 1/2/4/8/16/32 et bits etendus 64..4096.
struct GpxPad {
  int left, right, up, down, fire, dash, bomb;
  int confirm, confirmPrev;
  u32 raw;
};
static inline void gpx_read_pad(struct GpxPad* p) {
  u32 r = gpx_input();
  p->raw = r;
  if (r & (64u | 128u | 256u | 512u | 1024u | 2048u | 4096u)) {
    p->left = (r & 256u) != 0;
    p->right = (r & 512u) != 0;
    p->up = (r & 64u) != 0;
    p->down = (r & 128u) != 0;
    p->fire = (r & 1024u) != 0;
    p->dash = (r & 2048u) != 0;
    p->bomb = (r & 4096u) != 0;
  } else {
    p->left = (r & 1u) != 0;
    p->right = (r & 2u) != 0;
    p->up = (r & 4u) != 0;
    p->down = (r & 8u) != 0;
    p->fire = (r & 4u) != 0;
    p->dash = (r & 16u) != 0;
    p->bomb = (r & 32u) != 0;
  }
  p->confirm = p->fire;
  (void)p->confirmPrev;
}
