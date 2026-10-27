"""Apercu : couleurs des creatures de l'arbre avec 2 places dynamiques (docs/souterrains-ste.md). Les places 8 (654,
brun clair du fond -> fusionne dans 544) et 14 (ddd, reflets du heros -> fusionne dans 767) deviennent les couleurs de
la creature active (les 2 plus frequentes de son image), les autres couleurs de la creature : la plus proche parmi
les places fixes et ces 2. Planche : creatures actuelles (places fixes), puis avec 2 places dynamiques, sur le fond ;
puis le fond et le heros avant / apres les fusions. Usage : apercu_creatures_souter.py sortie.png
"""
import os
import struct
import sys

import numpy as np
from PIL import Image

sys.path.insert(0, os.path.dirname(__file__))
import make_souter as ms  # noqa: E402

FALCON = ms.FALCON
sys.path.insert(0, os.path.join(FALCON, "tools-py"))
import make_assets as ma  # noqa: E402
import make_objets as mo  # noqa: E402
import planar  # noqa: E402
import hero_img as h  # noqa: E402

FIXES = [0x654, 0x544, 0x433, 0x322, 0x767, 0xA00, 0xDDD, 0x348]
FIXES2 = [0x544, 0x433, 0x322, 0x767, 0xA00, 0x348]      # sans 654 ni ddd


def d(a, b):
    return int(((ms.rgb(a) - ms.rgb(b)) ** 2).sum())


def proche(dispo, c):
    return min(dispo, key=lambda p: d(p, c))


def image_creature(m, f, etape=0):
    table, _ = ma.simuler_creature(m, f)
    coul = struct.unpack(">6H", f[0xE:0x1A])
    e = m[table + 14 * etape:table + 14 * etape + 14]
    img, _, _, _, hh = struct.unpack(">LbbbB", e[:8])
    if f[0x24] == 1:
        ind = mo.sprite2(m, img, hh) | (mo.sprite2(m, img + 4 * hh + 8, hh) << 2)
        pal = list(ma.HERO_PAL)
        pal[13:16] = list(coul[:3])
        pal[9:12] = [c or ma.HERO_PAL[9 + k] for k, c in enumerate(coul[3:])]
    else:
        ind = np.hstack([mo.sprite2(m, img, hh), mo.sprite2(m, img + 4 * hh + 8, hh)])
        pal = [0] + list(coul[:3])
    return np.array(pal)[ind], ind > 0


def main():
    m = open(os.path.join(ms.mp.ETAT, "maison3.bin"), "rb").read()
    fiches = [m[ma.CREATURES_Z1 + 0x28 * i:ma.CREATURES_Z1 + 0x28 * (i + 1)] for i in (1, 2, 5, 6)]
    fond = planar.planar_to_indices(open(os.path.join(ms.mp.JEU, "38610.bin"), "rb").read(), 320, 184, 3)
    fpal = [0, 0x654, 0x544, 0x433, 0x322, 0x767, 0x654, 0x433]
    fpal2 = [0, 0x544, 0x544, 0x433, 0x322, 0x767, 0x544, 0x433]
    lignes = []
    for mode in range(3):
        img = np.array(fpal if mode < 2 else fpal2)[fond[60:120, 0:200]].astype(np.int32)
        x = 4
        for f in fiches:
            mots, alpha = image_creature(m, f)
            if mode == 0:
                dispo = [0] + FIXES
            else:
                cs, n = np.unique(mots[alpha], return_counts=True)
                dyn = [int(c) for c in cs[np.argsort(-n)][:2]]
                dispo = [0] + FIXES2 + dyn
            hh, ww = mots.shape
            for yy in range(min(hh, 56)):
                for xx in range(ww):
                    if alpha[yy, xx]:
                        img[2 + yy, x + xx] = proche(dispo, int(mots[yy, xx])) or 0x322
            x += ww + 8
        lignes.append(img)
    # heros avec et sans ddd
    hmem = bytes(0x20000) + open(os.path.join(ms.mp.JEU, "385f0.bin"), "rb").read()
    for dispo in ([0] + FIXES, [0] + FIXES2):
        img = np.array(fpal)[fond[60:120, 0:200]].astype(np.int32)
        for k, i in enumerate((0, 2, 4)):
            fr = h.frame16(hmem, 0x20004 + i * 2 * h.FRAME)
            for yy in range(52):
                for xx in range(32):
                    if fr[yy, xx]:
                        img[4 + yy, 10 + 50 * k + xx] = proche(dispo, ma.HERO_PAL[fr[yy, xx]])
        lignes.append(img)
    out = np.concatenate([np.concatenate([l, np.full((2, l.shape[1]), 0xF0F)]) for l in lignes])
    rgb8 = np.stack([(out >> 8) & 15, (out >> 4) & 15, out & 15], -1).astype(np.uint8) * 17
    Image.fromarray(rgb8).resize((out.shape[1] * 3, out.shape[0] * 3), Image.NEAREST).save(sys.argv[1])


if __name__ == "__main__":
    main()
