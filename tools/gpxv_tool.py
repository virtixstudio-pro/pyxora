#!/usr/bin/env python3
# Copyright (c) 2026 VIRTIX STUDIO. Tous droits reserves.
# Outil GPXV : cree des videos 320x180 RGB332 RLE pour GPX Game.
#   gpxv_tool.py demo sortie.gpxv [--frames N] [--fps F]
#   gpxv_tool.py from-ppm sortie.gpxv --fps F image1.ppm [image2.ppm ...]
#   gpxv_tool.py info fichier.gpxv
import argparse, math, os, re, struct, sys

W, H = 320, 180

def rgb332(r, g, b):
    return ((r * 7 + 127) // 255 << 5) | ((g * 7 + 127) // 255 << 2) | ((b * 3 + 127) // 255)

def encode_frame(px):
    # px : liste de codes RGB332 (W*H)
    out = bytearray()
    n = len(px); i = 0
    while i < n:
        c = px[i]; j = i + 1
        while j < n and px[j] == c and j - i < 255:
            j += 1
        out.append(j - i); out.append(c); i = j
    return struct.pack('<I', len(out)) + bytes(out)

def write_gpxv(path, frames, fps):
    data = bytearray(b'GPXV' + struct.pack('<HHHHII', 1, fps, W, H, len(frames), 0))
    for f in frames:
        data += encode_frame(f)
    open(path, 'wb').write(data)
    return len(data)

def load_ppm(path):
    d = open(path, 'rb').read()
    # Entete P6 avec commentaires possibles.
    toks = []; i = 0
    while len(toks) < 4:
        while i < len(d) and d[i] in b' \t\r\n': i += 1
        if d[i:i+1] == b'#':
            while i < len(d) and d[i] not in b'\r\n': i += 1
            continue
        j = i
        while j < len(d) and d[j] not in b' \t\r\n': j += 1
        toks.append(d[i:j]); i = j
    if toks[0] != b'P6': raise RuntimeError('PPM P6 attendu')
    w, h, mx = int(toks[1]), int(toks[2]), int(toks[3])
    i += 1
    raw = d[i:i + w * h * 3]
    if len(raw) < w * h * 3: raise RuntimeError('PPM tronque')
    out = []
    for y in range(H):
        sy = min(h - 1, y * h // H)
        for x in range(W):
            sx = min(w - 1, x * w // W)
            k = (sy * w + sx) * 3
            out.append(rgb332(raw[k], raw[k+1], raw[k+2]))
    return out

def load_font():
    txt = open(os.path.join(os.path.dirname(os.path.abspath(__file__)), 'gpx_font.h')).read()
    glyphs = []
    for line in txt.splitlines():
        t = line.strip()
        if t.startswith('{0x') and t.endswith('},'):
            vals = [int(x, 16) for x in t[1:-2].split(',') if x.strip()]
            if len(vals) == 5: glyphs.append(vals)
    m = re.search(r'gpx_font_map\[96\]\s*=\s*\{([^}]*)\}', txt, re.S)
    mp = [int(x) for x in m.group(1).replace('\n', '').split(',') if x.strip()]
    return glyphs, mp

FONT, FONT_MAP = load_font()

def draw_rect(px, x, y, w, h, c):
    x0, y0 = max(0, x), max(0, y)
    x1, y1 = min(W, x + w), min(H, y + h)
    if x0 >= x1 or y0 >= y1: return
    row = [c] * (x1 - x0)
    for yy in range(y0, y1):
        px[yy * W + x0: yy * W + x1] = row

def text_width(s, sc):
    return (len(s) * 6 - 1) * sc if s else 0

def draw_text(px, x, y, s, c, sc=1):
    cx = x
    for ch in s:
        o = ord(ch.upper())
        idx = FONT_MAP[o - 32] if 32 <= o < 128 else -1
        if idx >= 0:
            g = FONT[idx]
            for row in range(7):
                for col in range(5):
                    if (g[col] >> row) & 1:
                        draw_rect(px, cx + col * sc, y + row * sc, sc, sc, c)
        cx += 6 * sc

def demo_frames(nframes, fps):
    glyph_cols = {
        'A': [0x7E,0x11,0x11,0x11,0x7E], 'B': [0x7F,0x49,0x49,0x49,0x36],
        'C': [0x3E,0x41,0x41,0x41,0x22], 'D': [0x7F,0x41,0x41,0x22,0x1C],
        'E': [0x7F,0x49,0x49,0x49,0x41], 'F': [0x7F,0x09,0x09,0x09,0x01],
        'G': [0x3E,0x41,0x49,0x49,0x7A], 'H': [0x7F,0x08,0x08,0x08,0x7F],
        'I': [0x00,0x41,0x7F,0x41,0x00], 'J': [0x20,0x40,0x41,0x3F,0x01],
        'K': [0x7F,0x08,0x14,0x22,0x41], 'L': [0x7F,0x40,0x40,0x40,0x40],
        'M': [0x7F,0x02,0x0C,0x02,0x7F], 'N': [0x7F,0x04,0x08,0x10,0x7F],
        'O': [0x3E,0x41,0x41,0x41,0x3E], 'P': [0x7F,0x09,0x09,0x09,0x06],
        'R': [0x7F,0x09,0x19,0x29,0x46], 'S': [0x46,0x49,0x49,0x49,0x31],
        'T': [0x01,0x01,0x7F,0x01,0x01], 'U': [0x3F,0x40,0x40,0x40,0x3F],
        'V': [0x1F,0x20,0x40,0x20,0x1F], 'X': [0x63,0x14,0x08,0x14,0x63],
        'Y': [0x07,0x08,0x70,0x08,0x07], ' ':[0,0,0,0,0], '-':[8,8,8,8,8],
        '0':[0x3E,0x51,0x49,0x45,0x3E], '1':[0x00,0x42,0x7F,0x40,0x00],
        '2':[0x42,0x61,0x51,0x49,0x46], '3':[0x21,0x41,0x45,0x4B,0x31],
    }
    def text(px, x, y, s, col, sc):
        cx = x
        for ch in s:
            g = glyph_cols.get(ch)
            if g:
                for row in range(7):
                    for cxi in range(5):
                        if (g[cxi] >> row) & 1:
                            draw_rect(px, cx + cxi * sc, y + row * sc, sc, sc, col)
            cx += 6 * sc
    frames = []
    for fi in range(nframes):
        t = fi / nframes
        ang = 2 * math.pi * t
        px = [0] * (W * H)
        # Fond degrade en bandes.
        for y in range(H):
            band = y // 20
            v = max(0, 6 - band)
            col = rgb332(6 + v * 2, 10 + v * 3, 24 + v * 5)
            px[y * W:(y + 1) * W] = [col] * W
        # Etoiles defilantes (boucle).
        for k in range(34):
            sx = (k * 73 + 11) % W
            sy = int((k * 47 + fi * (2 + k % 3) * 2) % H)
            b = 120 + (k % 4) * 30
            c = rgb332(b, min(255, b + 30), min(255, b + 60))
            draw_rect(px, sx, sy, 2 if k % 7 == 0 else 1, 1, c)
        # Planete a droite (bandes simples, compression RLE efficace).
        pcx, pcy = 258, 58
        for yy in range(-34, 35):
            half = int(math.sqrt(max(0, 34 * 34 - yy * yy)))
            base = rgb332(228, 112, 64)
            if yy < -12: base = rgb332(246, 148, 86)
            elif yy > 14: base = rgb332(190, 86, 54)
            draw_rect(px, pcx - half, pcy + yy, 2 * half + 1, 1, base)
            draw_rect(px, pcx + half - 14, pcy + yy, 14, 1, rgb332(150, 66, 48))
        draw_rect(px, pcx - 16, pcy - 20, 12, 8, rgb332(255, 186, 120))
        # Anneau de planete.
        for a in range(0, 360, 4):
            ra = math.radians(a)
            rx = int(math.cos(ra) * 52); ry = int(math.sin(ra) * 14)
            draw_rect(px, pcx + rx, pcy + 6 + ry, 2, 1, rgb332(255, 220, 140))
        # Vaisseau anime.
        shipx = 64 + int(math.sin(ang) * 28)
        shipy = 112 + int(math.cos(ang * 2) * 8)
        # Flamme.
        draw_rect(px, shipx - 3, shipy + 9, 7, 8, rgb332(255, 140, 40))
        draw_rect(px, shipx - 2, shipy + 9, 5, 12, rgb332(255, 224, 120))
        # Ailes et fuselage.
        draw_rect(px, shipx - 17, shipy - 4, 34, 10, rgb332(80, 150, 250))
        draw_rect(px, shipx - 25, shipy + 3, 50, 6, rgb332(52, 102, 200))
        draw_rect(px, shipx - 9, shipy - 11, 18, 22, rgb332(120, 184, 255))
        draw_rect(px, shipx - 5, shipy - 7, 10, 9, rgb332(230, 244, 255))
        draw_rect(px, shipx - 3, shipy - 5, 6, 5, rgb332(60, 120, 230))
        # Tir periodique.
        lx = shipx
        ly = (shipy - 18 - (fi * 7) % 70)
        if ly > 30:
            draw_rect(px, lx - 2, ly, 4, 12, rgb332(255, 240, 160))
            draw_rect(px, lx - 1, ly - 4, 2, 8, rgb332(120, 230, 255))
        # Textes.
        tit = 'GPX VIDEO'
        tx = (W - (len(tit) * 6 - 1) * 3) // 2
        glow = rgb332(90 + int(50 * (0.5 + 0.5 * math.sin(ang))), 170, 255)
        draw_rect(px, tx - 10, 22, (len(tit) * 6 - 1) * 3 + 20, 33, rgb332(6, 10, 24))
        text(px, tx, 26, tit, rgb332(240, 246, 255), 3)
        text(px, 74, 50, 'DEMO FORMAT GPXV', rgb332(120, 200, 255), 1)
        # Barre de progression.
        draw_rect(px, 0, 170, W, 10, rgb332(8, 12, 26))
        draw_rect(px, 0, 170, W, 1, rgb332(60, 110, 190))
        draw_rect(px, 0, 172, int(W * fi / max(1, nframes - 1)), 6, rgb332(96, 190, 255))
        frames.append(px)
    return frames

def main():
    ap = argparse.ArgumentParser()
    sub = ap.add_subparsers(dest='cmd', required=True)
    d = sub.add_parser('demo'); d.add_argument('out'); d.add_argument('--frames', type=int, default=60); d.add_argument('--fps', type=int, default=20)
    p = sub.add_parser('from-ppm'); p.add_argument('out'); p.add_argument('--fps', type=int, default=24); p.add_argument('images', nargs='+')
    i = sub.add_parser('info'); i.add_argument('file')
    a = ap.parse_args()
    if a.cmd == 'demo':
        frames = demo_frames(a.frames, a.fps)
        n = write_gpxv(a.out, frames, a.fps)
        print('OK %s : %d images, %d octets' % (a.out, len(frames), n))
    elif a.cmd == 'from-ppm':
        frames = [load_ppm(f) for f in a.images]
        n = write_gpxv(a.out, frames, a.fps)
        print('OK %s : %d images, %d octets' % (a.out, len(frames), n))
    elif a.cmd == 'info':
        b = open(a.file, 'rb').read()
        if b[:4] != b'GPXV': print('pas GPXV'); sys.exit(1)
        ver, fps, w, h, n, flags = struct.unpack_from('<HHHHII', b, 4)
        print('GPXV v%d %dx%d %d i/s %d images (%d octets)' % (ver, w, h, fps, n, len(b)))

if __name__ == '__main__':
    main()
