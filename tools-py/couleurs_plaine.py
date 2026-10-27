"""Budget de couleurs de la plaine, ligne par ligne (etat sauvegarde de l'original).

Compte, pour chaque bande du fond (playfield 2) : couleurs du fond, et ce qu'ajoutent le premier
plan (playfield 1, 7 couleurs) et le heros (sprites, 15 couleurs). Sert a choisir le decoupage
des 16 couleurs du STE (plans, changements de palette par bande).
Usage : tools/venv/bin/python tools-py/couleurs_plaine.py (lit ~/Projets/beast-falcon).
"""
import os
import sys

import numpy as np

FALCON = os.path.expanduser("~/Projets/beast-falcon")
sys.path.insert(0, os.path.join(FALCON, "tools-py"))
from amiga_screen import line_palettes# noqa: E402
from planar import planar_to_indices# noqa: E402

ETAT = os.path.join(FALCON, "assets", "etat")
BANDES = [0, 22, 63, 82, 91, 97, 170, 172, 175, 182, 189, 200]
VITESSES = ["1", "1/2", "1/3", "1/4", "1/5", "1/2", "1", "2", "3", "4", "5"]


def main():
    mem = open(os.path.join(ETAT, "chip.bin"), "rb").read()
    pals = line_palettes(mem, 0x1EE66)
    idx = planar_to_indices(mem[0x74480:], 320, 200, 3, plane_stride=0x3E80, row_stride=80)
    rgb = np.zeros((200, 320), np.int32)
    for y in range(200):
        rgb[y] = np.array([pals[y][0]] + pals[y][9:16])[idx[y]]
    arbre = open(os.path.join(ETAT, "chip_arbre.bin"), "rb").read()
    pp = line_palettes(arbre, 0x1EE66)[0][1:8]
    print(f"premier plan (zone de l'etat arbre) : {len(set(pp))} couleurs "
          + " ".join(f"{c:03x}" for c in pp))
    print(f"{'bande':>9} {'vit.':>4} {'coul. fond':>10} {'max/ligne':>9}  couleurs")
    tout = set()
    for k in range(len(BANDES) - 1):
        y0, y1 = BANDES[k], BANDES[k + 1]
        cs = set(rgb[y0:y1].flat)
        tout |= cs
        mx = max(len(set(rgb[y].flat)) for y in range(y0, y1))
        print(f"{y0:>3}-{y1 - 1:<3}   {VITESSES[k]:>4} {len(cs):>10} {mx:>9}  "
              + " ".join(f"{c:03x}" for c in sorted(cs)))
    print(f"fond : {len(tout)} couleurs en tout")


if __name__ == "__main__":
    main()
