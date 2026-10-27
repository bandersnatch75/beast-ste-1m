"""Estimation du travail de composition des lignes 0-174 de la plaine, sur toute la carte.

Hypothese (docs/plaine-ste.md) : l'ecran des lignes 0-174 defile en materiel avec le premier
plan (arbres, tuiles 32x25 alignees sur les groupes de 16 px) ; a chaque image, le fond est
recompose dans les groupes vides (copie) et melanges (masque), les groupes pleins ne coutent rien.
Usage : tools/venv/bin/python tools-py/groupes_plaine.py [cycles_vide cycles_melange cycles_plein]
"""
import os
import sys

import numpy as np

FALCON = os.path.expanduser("~/Projets/beast-falcon")
sys.path.insert(0, os.path.join(FALCON, "tools-py"))
from tiles import TILE_W, tile_indices# noqa: E402

JEU = os.path.join(FALCON, "assets", "extracted", "jeu")
RANGEES = 7
GROUPES = 21  # 320 px affiches + 1 groupe pour le defilement fin materiel
CYCLES_VBL = 160256  # STE PAL : 8.0107 MHz / 50.05 Hz


def types_tuiles(tuiles):
    """[tuile][ligne][groupe 0-1] -> 0 vide, 1 melange, 2 plein."""
    n = len(tuiles) // 300
    t = np.zeros((n, 25, 2), np.uint8)
    for k in range(n):
        idx = tile_indices(tuiles, k)
        for g in range(2):
            op = (idx[:, 16 * g:16 * g + 16] != 0).sum(axis=1)
            t[k, :, g] = np.where(op == 0, 0, np.where(op == 16, 2, 1))
    return t


def main():
    cyc = [float(v) for v in sys.argv[1:4]] or [44.0, 120.0, 12.0]
    carte = open(os.path.join(JEU, "385f8.bin"), "rb").read()
    tuiles = open(os.path.join(JEU, "38600.bin"), "rb").read()
    t = types_tuiles(tuiles)
    cols = len(carte) // RANGEES
    # groupes de 16 px du monde : [groupe][ligne 0-174] -> type
    monde = np.zeros((cols * 2, RANGEES * 25), np.uint8)
    for c in range(cols):
        for r in range(RANGEES):
            ty = t[carte[c * RANGEES + r]]
            for g in range(2):
                monde[2 * c + g, r * 25:(r + 1) * 25] = ty[:, g]
    res = []
    for g0 in range(0, cols * 2 - GROUPES):
        fen = monde[g0:g0 + GROUPES]
        nb = [(fen == k).sum() for k in range(3)]
        res.append((g0 * 16, nb, sum(n * c for n, c in zip(nb, cyc))))
    couts = np.array([r[2] for r in res]) / CYCLES_VBL
    print(f"carte : {cols} colonnes ({cols * TILE_W} px) ; cycles vide/melange/plein = {cyc}")
    print(f"composition (VBL de 20 ms) : min {couts.min():.2f}  moyenne {couts.mean():.2f}  "
          f"max {couts.max():.2f}  ; > 1 VBL : {(couts > 1).mean() * 100:.0f} % de la carte")
    for cam in (576, 3136):
        r = res[cam // 16]
        print(f"camera {cam:>5} : vides {r[1][0]}, melanges {r[1][1]}, pleins {r[1][2]} -> "
              f"{r[2] / CYCLES_VBL:.2f} VBL")
    k = int(couts.argmax())
    print(f"pire : camera {res[k][0]} : {res[k][1]} -> {couts[k]:.2f} VBL")


if __name__ == "__main__":
    main()


def par_ligne(cyc=(44.0, 120.0, 12.0), cout_ligne_libre=0.0):
    """Variante : une ligne sans aucun pixel d'arbre montre directement le tampon du fond de sa
    bande (adresse video + decalage fin choisis ligne par ligne) : elle ne coute rien."""
    carte = open(os.path.join(JEU, "385f8.bin"), "rb").read()
    tuiles = open(os.path.join(JEU, "38600.bin"), "rb").read()
    t = types_tuiles(tuiles)
    cols = len(carte) // RANGEES
    monde = np.zeros((cols * 2, RANGEES * 25), np.uint8)
    for c in range(cols):
        for r in range(RANGEES):
            ty = t[carte[c * RANGEES + r]]
            for g in range(2):
                monde[2 * c + g, r * 25:(r + 1) * 25] = ty[:, g]
    couts, libres = [], []
    for g0 in range(0, cols * 2 - GROUPES):
        fen = monde[g0:g0 + GROUPES]
        arbre = (fen != 0).any(axis=0)  # lignes avec au moins un pixel d'arbre
        f = fen[:, arbre]
        c = sum((f == k).sum() * cyc[k] for k in range(3)) + (~arbre).sum() * cout_ligne_libre
        couts.append(c / CYCLES_VBL)
        libres.append((~arbre).sum())
    couts = np.array(couts)
    print(f"par ligne : min {couts.min():.2f}  moyenne {couts.mean():.2f}  max {couts.max():.2f} VBL ;"
          f" lignes libres en moyenne {np.mean(libres):.0f}/175 ; > 1 VBL : "
          f"{(couts > 1).mean() * 100:.0f} %")
    for cam in (576, 3136):
        print(f"  camera {cam}: {couts[cam // 16]:.2f} VBL, {libres[cam // 16]} lignes libres")
    print("  repartition :", " ".join(f"<{s}: {(couts < s).mean() * 100:.0f}%" for s in (0.25, 0.5, 0.75, 1.0, 1.5)))


if __name__ == "__main__" and os.environ.get("PAR_LIGNE"):
    par_ligne()


def hybride(a=(44.0, 120.0, 12.0), b=(0.0, 172.0, 92.0)):
    """Variante : chaque ligne prend le mode le moins cher. A = fond compose dans les trous du
    tampon des arbres ; B = arbres dessines (puis effaces) sur le tampon du fond de la bande."""
    carte = open(os.path.join(JEU, "385f8.bin"), "rb").read()
    tuiles = open(os.path.join(JEU, "38600.bin"), "rb").read()
    t = types_tuiles(tuiles)
    cols = len(carte) // RANGEES
    monde = np.zeros((cols * 2, RANGEES * 25), np.uint8)
    for c in range(cols):
        for r in range(RANGEES):
            ty = t[carte[c * RANGEES + r]]
            for g in range(2):
                monde[2 * c + g, r * 25:(r + 1) * 25] = ty[:, g]
    couts = []
    for g0 in range(0, cols * 2 - GROUPES):
        fen = monde[g0:g0 + GROUPES]
        n = np.stack([(fen == k).sum(axis=0) for k in range(3)])  # [type][ligne]
        ca = (n * np.array(a)[:, None]).sum(axis=0)
        cb = (n * np.array(b)[:, None]).sum(axis=0)
        couts.append(np.minimum(ca, cb).sum() / CYCLES_VBL)
    couts = np.array(couts)
    print(f"hybride : min {couts.min():.2f}  moyenne {couts.mean():.2f}  max {couts.max():.2f} VBL ;"
          f" > 1 VBL : {(couts > 1).mean() * 100:.0f} %")
    for cam in (576, 3136):
        print(f"  camera {cam}: {couts[cam // 16]:.2f} VBL")
    print("  repartition :", " ".join(f"<{s}: {(couts < s).mean() * 100:.0f}%" for s in (0.25, 0.5, 0.75, 1.0, 1.5)))


if __name__ == "__main__" and os.environ.get("HYBRIDE"):
    hybride()
