"""Etude du moteur des souterrains sur STE : travail de composition par image, sur toute la carte.

Souterrains de l'original (docs/analysis.md de beast-falcon) : premier plan = carte de
91 colonnes x 59 rangees de tuiles 32x25 en 3 plans (7 couleurs), defilement horizontal de 2 px
par pas et vertical (echelles : 1 ligne par tick) ; fond = image 320x184 en 3 plans (7 couleurs),
qui defile a mi-vitesse horizontalement, jamais verticalement ; fenetre de 184 lignes.

Hypothese comme la plaine (docs/plaine-ste.md, mode A) : l'ecran defile en materiel avec le premier
plan ; les groupes de 16 px pleins (tuile opaque) ne coutent rien, le fond est recompose dans les
groupes vides (copie) et melanges (masque). Un groupe vide ou melange dont le fond est noir sur ses
16 px (la ou il l'est dans l'image du fond) coute comme un groupe vide.
Usage : ~/Projets/beast-falcon/tools/venv/bin/python tools-py/groupes_souterrains.py
"""
import os
import sys

import numpy as np

FALCON = os.path.expanduser("~/Projets/beast-falcon")
sys.path.insert(0, os.path.join(FALCON, "tools-py"))
from tiles import tile_indices# noqa: E402
import planar  # noqa: E402

JEU = os.path.join(FALCON, "assets", "extracted", "jeu")
ETAT = os.path.join(FALCON, "assets", "etat")
RANGEES, COLS = 59, 91
H = 184                 # lignes affichees
GROUPES = 21            # 320 px + 1 groupe pour le defilement fin materiel
CYCLES_VBL = 160256
CYC_VIDE, CYC_MELANGE = 41, 111   # mesures de la plaine (BENCHC.PRG), mode A
CYC_B_MELANGE, CYC_B_PLEIN, CYC_B_RESTAURE = 114, 41, 32  # mode B : tuile sur le fond, restauration

# (nom, carte, tuiles, fond) ; tuiles de l'arbre et du puits transformees apres le chargement :
# prises dans un etat (comme make_assets.py de beast-falcon)
SOUTERRAINS = [
    ("arbre (zone 1)", ("etat", "maison3", 0x44E00), ("etat", "maison3", 0x46300, 256), "38610.bin"),
    ("souterrain du puits (zones 2-3)", ("etat", "puits3", 0x44E00), ("etat", "passage1", 0x46300, 192),
     "38610.bin"),
    ("chateau (zones 5-7)", ("fichier", "38680.bin"), ("fichier", "38688.bin", 256), "38678.bin"),
]


def lire(src, n=None):
    if src[0] == "etat":
        mem = open(os.path.join(ETAT, src[1] + ".bin"), "rb").read()
        return mem[src[2]:src[2] + (n or RANGEES * COLS)]
    return open(os.path.join(JEU, src[1]), "rb").read()


def types_tuiles(jeu, n):
    """[tuile][ligne][groupe 0-1] -> 0 vide, 1 melange, 2 plein ; et nombre de pixels opaques."""
    t = np.zeros((n, 25, 2), np.uint8)
    for k in range(n):
        idx = tile_indices(jeu, k)
        for g in range(2):
            op = (idx[:, 16 * g:16 * g + 16] != 0).sum(axis=1)
            t[k, :, g] = np.where(op == 0, 0, np.where(op == 16, 2, 1))
    return t


def etude(nom, src_carte, src_tuiles, fichier_fond):
    carte = np.frombuffer(lire(src_carte), np.uint8)[:RANGEES * COLS].reshape(COLS, RANGEES)
    n = src_tuiles[-1]
    jeu = lire(src_tuiles[:-1], 300 * n) if src_tuiles[0] == "etat" else lire(src_tuiles)
    t = types_tuiles(jeu, n)
    fond = planar.planar_to_indices(open(os.path.join(JEU, fichier_fond), "rb").read(), 320, H, 3)
    fond_noir = (fond.reshape(H, 20, 16) == 0).all(axis=2)          # [ligne][groupe]
    # monde : [groupe de 16 px][ligne] -> type
    monde = np.zeros((COLS * 2, RANGEES * 25), np.uint8)
    for c in range(COLS):
        for r in range(RANGEES):
            ty = t[min(carte[c, r], n - 1)]
            monde[2 * c:2 * c + 2, r * 25:(r + 1) * 25] = ty.T
    pleins = (monde == 2).mean()
    print(f"\n== {nom} : tuiles {n}, groupes du monde : vides {(monde == 0).mean() * 100:.0f} %, "
          f"melanges {(monde == 1).mean() * 100:.0f} %, pleins {pleins * 100:.0f} % ; "
          f"fond noir : {fond_noir.mean() * 100:.0f} % des groupes")
    # fenetres : chaque colonne de 16 px, chaque rangee (ligne 0 = 25 r) ; le heros (x 140, y 101)
    # doit etre dans un passage : tuile sous ses pieds (c + 4, r + 5) pas pleine
    couts, couts_noir, couts_hyb, pos = [], [], [], []
    for r in range(RANGEES - 7):
        for g0 in range(0, COLS * 2 - GROUPES):
            c = g0 // 2
            if c + 4 >= COLS or (monde[2 * (c + 4):2 * (c + 4) + 2, (r + 4) * 25:(r + 5) * 25] == 2).mean() > 0.5:
                continue
            fen = monde[g0:g0 + GROUPES, 25 * r:25 * r + H]
            pos.append((g0, r))
            nb = [(fen == k).sum() for k in range(3)]
            couts.append((nb[0] * CYC_VIDE + nb[1] * CYC_MELANGE) / CYCLES_VBL)
            # fond decale de g0 * 8 px (mi-vitesse) : groupes ou il est noir -> copie seulement
            noir = np.roll(fond_noir, -(g0 // 2) % 20, axis=1)
            noir = np.concatenate([noir, noir[:, :1]], axis=1).T     # [groupe 21][ligne]
            # hybride par ligne : A, ou B (la ligne montre le fond, tuiles dessinees puis effacees)
            a = (fen == 0).sum(0) * CYC_VIDE + (fen == 1).sum(0) * CYC_MELANGE
            b = ((fen == 1).sum(0) * (CYC_B_MELANGE + CYC_B_RESTAURE)
                 + (fen == 2).sum(0) * (CYC_B_PLEIN + CYC_B_RESTAURE))
            couts_hyb.append(np.minimum(a, b).sum() / CYCLES_VBL)
            m = (fen == 1)
            couts_noir.append(((fen == 0).sum() * CYC_VIDE + (m & noir).sum() * CYC_VIDE
                               + (m & ~noir).sum() * CYC_MELANGE) / CYCLES_VBL)
    for titre, cc in (("mode A", couts), ("mode A, fond noir = copie", couts_noir),
                      ("hybride A/B par ligne", couts_hyb)):
        cc = np.array(cc)
        print(f"  {titre:28} : {len(cc)} fenetres ; VBL min {cc.min():.2f}  moyenne {cc.mean():.2f}  "
              f"90 % {np.percentile(cc, 90):.2f}  max {cc.max():.2f} ; > 1 VBL : {(cc > 1).mean() * 100:.0f} %")
        pires = np.argsort(cc)[::-1][:3]
        print("    pires fenetres (groupe de 16 px, rangee du haut) : "
              + ", ".join(f"({pos[k][0]}, {pos[k][1]}) {cc[k]:.2f}" for k in pires))
    # tout recompose (pas de defilement materiel) : 21 x 184 groupes
    print(f"  tout recompose (21 x {H} groupes) : copie {21 * H * CYC_VIDE / CYCLES_VBL:.2f} VBL, "
          f"melange {21 * H * CYC_MELANGE / CYCLES_VBL:.2f} VBL")


def main():
    for s in SOUTERRAINS:
        etude(*s)


if __name__ == "__main__":
    main()
