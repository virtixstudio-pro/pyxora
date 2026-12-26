#!/usr/bin/env python3
# Copyright (c) 2026 VIRTIX STUDIO. Tous droits reserves.
# Compile le moteur C tools/gpx25_engine.c en GPXG et l'embarque dans
# gpx25_template.hpp (octets du code + offset du pointeur de scene).
import os, struct, subprocess, sys, tempfile
here = os.path.dirname(os.path.abspath(__file__))
root = os.path.dirname(here)
out = os.path.join(root, 'gpx25_template.hpp')
tmp = tempfile.mkdtemp(prefix='gpx25tpl_')
gpxg = os.path.join(tmp, 'engine.gpxg')
r = subprocess.run([os.path.join(here, 'gpxcc'), os.path.join(here, 'gpx25_engine.c'), '-o', gpxg],
                   capture_output=True, text=True)
if r.returncode:
    sys.stderr.write(r.stderr); sys.exit(1)
b = open(gpxg, 'rb').read()
ver, entry, size = struct.unpack_from('<HII', b, 4)
code = b[14:14+size]
marker = b'\x44\x33\x22\x11'
pos = code.find(marker)
if pos < 0 or code.find(marker, pos + 1) >= 0:
    sys.stderr.write('marqueur de scene introuvable ou multiple\n'); sys.exit(1)
lines = []
lines.append('// Copyright (c) 2026 VIRTIX STUDIO. Tous droits reserves.')
lines.append('// Moteur GPX 3D precompile (tools/gpx25_engine.c). Genere par tools/gen_gpx25_template.py.')
lines.append('#pragma once')
lines.append('#include <cstdint>')
lines.append('namespace pyx { namespace g25 {')
lines.append('constexpr uint32_t TPL_SLOT = %du;' % pos)
lines.append('constexpr uint32_t TPL_SIZE = %du;' % len(code))
lines.append('static const uint8_t TPL_CODE[%d] = {' % len(code))
for i in range(0, len(code), 16):
    lines.append('  ' + ','.join('%d' % v for v in code[i:i+16]) + ',')
lines.append('};')
lines.append('} }')
open(out, 'w').write('\n'.join(lines) + '\n')
print('template %s : %d octets, slot %d' % (out, len(code), pos))
