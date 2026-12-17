"""Ecran de titre anime de la version 1 Mo (TITRE1M.BIN, src/titre2p.inl, docs/version-1mo.md) : bandeau du logo et
nuages de make_titre2p.py (DEVANT=1 : logo et gros dirigeable dans les plans 2-3), grand arbre de l'attract mode a sa taille
d'origine en plans 2-3. Le decor sous le bandeau est celui du jeu (PLAIN2P.BIN : deja dans les plans 0-1), pas une copie.

Entrees : build/data/PLAINM8.BIN, TITREL.BIN (make_plaine.py, make_ecrans.py), etat de l'original (arbre).
Sortie (gros-boutiste) :
  en-tete, 14 mots : LH (lignes du bandeau), ng, h, x, y du logo, TW, TH, ligne du haut de l'arbre, ligne du menu, y, h,
    groupes du dirigeable, 2 mots libres ;
  COUL [3] mots STE (arbre), 1 mot libre ; PAL [LH][16] mots STE ; CIEL [LH][40 groupes][plan 0, plan 1] mots ;
  LOGO [h][ng][plan 2, plan 3] ; DIRIGEABLE [h][groupes][plan 2, plan 3] ; ARBRE [TH][TW + 2][plan 2, plan 3].
Usage : python tools-py/make_titre1m.py [build/data [sortie.bin]]
"""
import os
import struct
import sys

import numpy as np

os.environ["DEVANT"] = "1"
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import make_ecrans as me  # noqa: E402
import make_plaine as mp  # noqa: E402
import make_titre2p as mt  # noqa: E402

POIDS16 = (1 << np.arange(15, -1, -1)).astype(np.int64)


def arbre():
    """valeurs 0-3 [h][w], 3 couleurs $0RGB, ligne du haut (make_arbre2p.py de beast-ste)."""
    etat, y0, y1, x0, x1 = me.fa.ATTRACT_TREE
    mots, alpha = me.fa.sprite_crop(etat, y0, y1, x0, x1, cop=0x27A58)
    coul = sorted({int(c) for c in mots[alpha]}, key=lambda c: -int((mots[alpha] == c).sum()))
    assert len(coul) <= 3, coul
    v = np.zeros(alpha.shape, np.uint8)
    for k, c in enumerate(coul):
        v[alpha & (mots == c)] = 1 + k
    return v, coul + [coul[-1]] * (3 - len(coul)), me.ARBRE_SOL - alpha.shape[0]


def construire(donnees):
    t, _ = mt.construire(donnees)
    ng, h, x, y = struct.unpack(">4H", t[:8])
    lh = y + h
    o = 8
    pal = t[o:o + 32 * lh]
    o += 32 * mt.BANDE
    ciel = t[o:o + 160 * lh]
    o += 160 * mt.BANDE
    logo = t[o:o + 4 * ng * h]
    o += 4 * ng * h
    nb, gy, gh, _, gn = struct.unpack(">5H", t[o:o + 10])
    assert nb == 0                              # (DEVANT : pas d'objet derriere les nuages)
    gros = t[o + 10:]
    assert len(gros) == 4 * gh * gn
    v, coul, ty = arbre()
    th, w = v.shape
    tw = (w + 15) // 16
    vp = np.zeros((th, 16 * (tw + 2)), np.int64)
    vp[:, 16:16 + w] = v
    a = b"".join(struct.pack(">2H", int((px & 1) @ POIDS16), int(((px >> 1) & 1) @ POIDS16))
                 for l in vp for px in l.reshape(-1, 16))
    return (struct.pack(">14H", lh, ng, h, x, y, tw, th, ty, me.MENU_Y, gy, gh, gn, 0, 0)
            + struct.pack(">4H", *[mp.ste(c) for c in coul], 0) + pal + ciel + logo + gros + a)


if __name__ == "__main__":
    a = sys.argv[1:] + ["build/data", "build/data/TITRE1M.BIN"][len(sys.argv) - 1:]
    d = construire(a[0])
    open(a[1], "wb").write(d)
    print(f"{a[1]} : {len(d)} octets")
