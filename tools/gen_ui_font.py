#!/usr/bin/env python3
# Copyright (c) 2026 VIRTIX STUDIO. Tous droits reserves.
# Genere pyxora_font.hpp : sous-ensembles TTF Regular et Bold pour l'interface.
# Utilisation : python3 tools/gen_ui_font.py [regular.ttf bold.ttf]
import os, shutil, subprocess, sys, tempfile
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
UNICODES = "U+0020-007E,U+00A0-00FF,U+2013,U+2014,U+2018,U+2019,U+201C,U+201D,U+2026,U+20AC"

def trouver(cands):
    for p in cands:
        if Path(p).exists():
            return p
    raise SystemExit("police introuvable : " + ", ".join(cands))

def subset(src, dst):
    tool = shutil.which("pyftsubset")
    if tool:
        subprocess.run([tool, src, "--unicodes=" + UNICODES, "--output-file=" + dst,
                        "--layout-features=", "--drop-tables+=GSUB,GPOS,GDEF"],
                       check=True, stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
        return Path(dst).read_bytes()
    from fontTools import subset as ft
    codes = []
    for part in UNICODES.split(","):
        lo, _, hi = part[2:].partition("-")
        codes.extend(range(int(lo, 16), int(hi or lo, 16) + 1))
    font = ft.load_font(src)
    opts = ft.Options()
    opts.layout_features = []
    opts.drop_tables += ["GSUB", "GPOS", "GDEF"]
    sub = ft.Subsetter(options=opts)
    sub.populate(unicodes=codes)
    sub.subset(font)
    font.save(dst)
    return Path(dst).read_bytes()

def tableau(nom, data):
    lignes = [f"static const unsigned char {nom}[] = {{"]
    for i in range(0, len(data), 20):
        lignes.append("  " + ",".join("0x%02X" % b for b in data[i:i + 20]) + ",")
    lignes.append("};")
    lignes.append(f"static const int {nom}Size = {len(data)};")
    return "\n".join(lignes)

def main():
    reg = sys.argv[1] if len(sys.argv) > 1 else trouver([
        "/data/data/com.termux/files/usr/share/fonts/TTF/DejaVuSansCondensed.ttf",
        "/usr/share/fonts/truetype/dejavu/DejaVuSans.ttf",
        "/system/fonts/RobotoStatic-Regular.ttf"])
    bold = sys.argv[2] if len(sys.argv) > 2 else trouver([
        "/data/data/com.termux/files/usr/share/fonts/TTF/DejaVuSansCondensed-Bold.ttf",
        "/usr/share/fonts/truetype/dejavu/DejaVuSans-Bold.ttf",
        "/system/fonts/RobotoStatic-Bold.ttf"])
    with tempfile.TemporaryDirectory(prefix="pyxfont_") as tmp:
        r = subset(reg, os.path.join(tmp, "regular.ttf"))
        b = subset(bold, os.path.join(tmp, "bold.ttf"))
    entete = (
        "// Copyright (c) 2026 VIRTIX STUDIO. Tous droits reserves.\n"
        "// Polices vectorielles embarquees pour l'interface (sous-ensemble ASCII/Latin-1\n"
        "// de DejaVu Sans Condensed, licence Bitstream Vera / DejaVu, voir THIRD_PARTY.md).\n"
        "// Genere par tools/gen_ui_font.py.\n"
        "#pragma once\n")
    (ROOT / "pyxora_font.hpp").write_text(
        entete + tableau("pyxoraFontRegular", r) + "\n\n" + tableau("pyxoraFontBold", b) + "\n")
    print("pyxora_font.hpp : regular %d octets, bold %d octets" % (len(r), len(b)))

if __name__ == "__main__":
    main()
