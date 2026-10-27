"""Points de couleurs du chateau et marges du STE (docs/chateau-ste.md) : le STE montre 16 px de plus que l'original de
chaque cote (320 px au lieu de 288). En marchant vers un point de passage, une tuile peut entrer dans cette marge avant
que le point ne change les couleurs de sa bande : elle y parait dans les couleurs d'avant (l'echelle rouge de la zone 7).
Pour chaque point (src/chateau.inl ch_table5-7) et chaque sens : pixels de tuiles dans la marge d'arrivee, pendant les
`PAS` pas (2 px chacun) qui precedent le point, dont la couleur change entre le jeu d'avant (celui de l'autre sens) et
celui d'apres ; les points avances (av, 32 px) sont sautes : rien ne doit rester. Usage : marges_chateau.py
"""
import os
import re
import sys

import numpy as np

sys.path.insert(0, os.path.dirname(__file__))
import make_souter as ms  # noqa: E402

sys.path.insert(0, os.path.join(ms.FALCON, "tools-py"))
import make_assets as ma  # noqa: E402

PAS = 16                                   # pas avant le point (32 px : le changement avance de l'arbre)
CH_R = 24
X0 = 36 * 32
BASE0 = 0x2000 - X0 // 2


def jeux():
    mem = open(os.path.join(ms.mp.ETAT, ms.CH_PAL_ETAT + ".bin"), "rb").read()
    return [ms.palette_pp(mem, a) for a in ma.CASTLE_PALETTES]


def points():
    """(zone, base, rangee de la carte, couleurs a gauche, a droite) de src/chateau.inl."""
    src = open(os.path.join(os.path.dirname(__file__), "..", "src", "chateau.inl")).read()
    noms = {"CH_DEF": 0, "CH_N1": 1, "CH_C4": 6, "CH_D2": 7, "CH_E0": 8, "CH_EE": 9, "CH_FC": 10, "CH_0A": 11,
            "CH_18": 12, "CH_26": 13, "CH_34": 14, "CH_42": 15, "CH_BLANC": 16, "CH_K": -1}
    chd = "{ CH_DEF, CH_DEF, CH_DEF, 75 }"
    res = []
    for z in (5, 6, 7):
        bloc = re.search(r"ch_table%d\[\] = \{(.*?)\{ -1, 0" % z, src, re.S).group(1).replace("CHD", chd)
        for m in re.finditer(r"\{ (0x[0-9a-f]+), (0x[0-9a-f]+) - CH_R, \{([^}]*)\}, \{([^}]*)\}(?:, (-?\d+))? \}", bloc):
            def jeu(t):
                v = [x.strip() for x in t.split(",")]
                return [noms[x] for x in v[:3]] + [int(v[3], 0)]
            res.append((z, int(m.group(1), 16), int(m.group(2), 16) - CH_R, jeu(m.group(3)), jeu(m.group(4)),
                        int(m.group(5) or 0)))
    return res


def defauts(carte, tuiles, pal, z, b, r, sens, avant, apres, devant):
    """Pixels de tuiles de la marge qui ont la mauvaise couleur : devant (marge d'arrivee, 8 pas avant le point : l'original
    ne les montre qu'apres, dans les couleurs d'apres) ou derriere (marge de depart, 8 pas apres le point, pas compris :
    l'original ne les montrait qu'avant, dans les couleurs d'avant)."""
    n = 0
    for k in range(1, 9) if devant else range(0, 8):
        bb = b - sens * k if devant else b + sens * k
        cam = 2 * (bb - BASE0) - 1         # x monde du pixel 0 de l'ecran STE (a_x - 1)
        cote_droit = (sens > 0) == devant
        xs = range(304, 320) if cote_droit else range(0, 16)
        jeu = avant if devant else apres   # jeu montre par le STE
        lim0 = jeu[3] or 75
        for ly in range(ms.FH):
            y = 25 * r + ly
            rg, sy = divmod(y, 25)
            if rg >= ms.RANGEES:
                break
            bande = 0 if ly < lim0 else 1 if ly < 150 else 2
            ja, jb = avant[bande], apres[bande]
            if jb < 0 or ja < 0 or ja == jb:
                continue
            for x in xs:
                X = cam + x
                c = X // 32
                if not 0 <= c < ms.COLS:
                    continue
                v = tuiles[carte[c * ms.RANGEES + rg]][sy, X % 32]
                if v and pal[ja][v - 1] != pal[jb][v - 1]:
                    n += 1
    return n


def main():
    """Pour chaque point et chaque sens (au point d'origine) : defauts devant et derriere, et le deplacement conseille du
    point (-16 : 32 px vers la gauche, +16 : vers la droite), compare a celui de src/chateau.inl."""
    carte, tuiles = ms.tuiles_chateau()
    tuiles = ms.remplir_trous(tuiles, 6)
    pal = jeux()
    for z, b, r, g, d, dec in points():
        for sens, avant, apres in ((1, g, d), (-1, d, g)):
            dv = defauts(carte, tuiles, pal, z, b, r, sens, avant, apres, True)
            dr = defauts(carte, tuiles, pal, z, b, r, sens, avant, apres, False)
            if not dv and not dr:
                continue
            # (defaut devant en marchant a droite, ou derriere a gauche : le point a deplacer a gauche ; et l'inverse)
            gauche = (dv and sens > 0) or (dr and sens < 0)
            droite = (dr and sens > 0) or (dv and sens < 0)
            conseil = -16 if gauche and not droite else 16 if droite and not gauche else None
            actuel = dec
            reste = (defauts(carte, tuiles, pal, z, b + dec, r, sens, avant, apres, True)
                     + defauts(carte, tuiles, pal, z, b + dec, r, sens, avant, apres, False))
            ok = ("ok" if actuel == conseil else "A CHANGER") + f", reste {reste}"
            print(f"zone {z} base ${b:x} rangee ${r + CH_R:x} vers la {'droite' if sens > 0 else 'gauche'} : devant {dv}, "
                  f"derriere {dr} -> {conseil if conseil is not None else 'les deux !'} (actuel {actuel}) {ok}")


if __name__ == "__main__":
    main()
