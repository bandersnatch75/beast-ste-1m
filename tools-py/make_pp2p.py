"""Premier plan de la plaine (arbres) en 2 + 2 plans (2026-11-26, demande du proprietaire ; BEAST2P.PRG, `-DPP2P=1`,
plaine.cpp ; donnees PP2P.BIN).

Lignes 22-174 (sous le bandeau, jusqu'a l'herbe haute) : le fond dans les plans 0-1 (valeurs 1-3, 0 jamais), les arbres
dans les plans 2-3 (0 = transparent, priorite des arbres par la palette).
- Fond : par zone de palette (ciel 22-96, montagnes 97-169, herbe haute 170-174), les 3 places qui ont le plus de pixels
  (le bleu du ciel impose) ; une couleur d'une autre place est tramee entre deux des 3 de sa ligne (tramage ordonne fixe
  au motif du fond, ecart jusqu'a 3 crans ; sans trame jusqu'au 2026-11-26). Les couleurs gardees suivent leurs places : le degrade derriere les pitons (raster de la
  place 1) reste.
- Arbres : 3 des 7 couleurs du premier plan de l'original (ARBRES_F : f, ses places 8 + f d'avant), pas de moyennes :
  le jeu ecrit a chaque image dans les places 4 w + g la couleur 8 + f_w de la palette du premier plan du moment
  (position : gris du chateau, du puits ; eclair, explosion). Les autres couleurs : tramage ordonne fixe au monde entre
  deux des trois (couleurs du depart), le rendu exact (trous non remplis).
- Palette d'une ligne : 0 noir, 1-3 le fond, 4 w + g l'arbre w ; places 4, 8, 12 (fond 0, jamais affiche) : 12 le rouge
  a00 (yeux du heros, WELCOME, LIGHT!), 4 et 8 : par zone des objets (22-75, 76-96, 97-169, 170-174), les deux couleurs du
  heros qui le rendent le mieux avec celles de la ligne (8 : son pagne bleu 348 sur les lignes 76-169) (make_objets.py PP2P=1 : OBJ2P.BIN, objets dans ces couleurs).
  Zone 10 (PALPF) : le fond converti (palette de la zone 10), ses deux couleurs du heros.
- Deux regions (COL_B, SEUIL_B) : les arbres (trio A) et le chateau avec la zone 10 (trio B, ses gris : le mur exact ;
  plantes et porte grises) ; le jeu choisit le trio selon la camera du premier plan (zone 10 : toujours B).
Sortie (gros-boutiste) : y0, y1, tuiles, fA1-3, fB1-3, COL_B, SEUIL_B, colonnes (mots) ; PAL et PALPF [lignes][16] mots
STE ; FOND [lignes][40 groupes][plans 0, 1] mots (version 0 du fond, valeurs 1-3 tramees) ; CARTE [colonnes][rangees] mots (numeros de tuile : ceux de CARTER
de PLAINM8.BIN dans la region A, des tuiles ajoutees dans la region B) ; TUILES [tuile][25 lignes][2 groupes] mots longs
(plan 2, plan 3), la tuile 0 vide.
Usage : python tools-py/make_pp2p.py [build/data [sortie.bin]]
"""
import os
import struct
import sys

import numpy as np

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import make_mur2p as mm  # noqa: E402
import make_plaine as mp  # noqa: E402

Y0, Y1 = 22, mp.AP_H
ZONES = [(22, 76), (76, 80), (80, 97), (97, 170), (170, 175)]
GARDEES = {22: [1, 4, 8], 80: [1, 4, 8]}  # (22-96 avant le 2026-11-27 : une zone, places 1 4 8 ; 76-79 a part : le bleu du ciel
                                           #  de l'horizon, place 6, make_plaine.HORIZON_BLEU, sinon rendu en gris 999)
ZONES_OBJETS = [(22, 76), (76, 97), (97, 170), (170, 175)]	# (make_objets.py ZONES : places 4 et 8 par zone)
TMAX_ARBRES = 3
TMAX_FOND = 3
# region B (la statue, colonnes 424-426, deja dans la palette du chateau, puis le chateau, colonnes 436 et plus ; toute la
# zone 10, qui commence au chateau) : son trio. Des piliers (colonnes 317-326) a la statue, 97 colonnes vides : une
# fenetre de 320 px (pixels camera + 3 a camera + 322 de la carte) ne montre jamais les deux. Trio B a partir de la camera
# du premier plan SEUIL_B : la statue pas encore entree (camera + 322 < COL_B * 32), les piliers sortis depuis longtemps
COL_B = 424
SEUIL_B = COL_B * 32 - 330
ROUGE = 0xA00                                   # place 12 : yeux du heros, WELCOME, LIGHT!
PAGNE = {(76, 97): 0x348, (97, 170): 0x348}     # place 8 imposee : le pagne bleu du heros (peu de pixels, mais sa couleur)
POIDS16 = (1 << np.arange(15, -1, -1)).astype(np.int64)


def d2(a, b):
    return int(((mm.rgb(a) - mm.rgb(b)) ** 2).sum())


def poids_heros():
    """{couleur : pixels} des images du heros (make_plaine.HEROS_PAL)."""
    n = {}
    for f in mp.heros_images():
        for i, k in zip(*np.unique(f[f > 0], return_counts=True)):
            c = mp.HEROS_PAL[int(i)]
            n[c] = n.get(c, 0) + int(k)
    return n


def libres(poids, dispo, fixe=None):
    """deux couleurs (places 4 et 8) qui, avec les couleurs dispo de la ligne, rendent le mieux les pixels poids (ecart
    moyen, pas son carre : une couleur rare et lointaine, le blanc, ne prend pas une place). fixe : celle de la place 8."""
    cand = sorted(poids)
    best = None
    for a in cand:
        for b in ([fixe] if fixe else cand):
            if not fixe and b <= a and len(cand) > 1:
                continue
            e = sum(k * min(d2(c, x) for x in list(dispo) + [a, b]) ** 0.5 for c, k in poids.items())
            if best is None or e < best[0]:
                best = (e, a, b)
    return best[1], best[2]


def fond_places(chemin):
    """index (places) du fond version 0 de PLAINM8.BIN : [200][320]."""
    d = open(chemin, "rb").read()
    off = struct.unpack(">L", d[0:4])[0]
    pas = 16 * 40 * 8
    idx = np.zeros((mp.H, 320), np.uint8)
    for y in range(mp.H):
        row = np.frombuffer(d, ">u2", count=80, offset=off + y * pas).reshape(20, 4).astype(np.int64)
        bits = (row[:, :, None] >> np.arange(15, -1, -1)) & 1          # [groupe][plan][pixel]
        idx[y] = (bits * (1 << np.arange(4))[None, :, None]).sum(1).reshape(320)
    return idx


INFO = {}  # (recette d'INSTALL.PRG, recette_ste.py : tuiles de A, paires de B, tables de tramage f -> (va, vb, k))


def main(argv=None):
    argv = sys.argv[1:] if argv is None else argv
    a = argv + ["build/data", "build/data/PP2P.BIN"][len(argv):]
    donnees, sortie = a[0], a[1]
    plainm8 = os.path.join(donnees, "PLAINM8.BIN")
    pal = mm.lire_pal(plainm8)
    idx = fond_places(plainm8)
    sv = sys.stdout
    sys.stdout = open(os.devnull, "w")
    _, (_, pal_pp, _, _, _, carte_r, rendus) = mp.construire(0, 0, 0)         # rendu exact (trous non remplis)
    _, (fond8, _, _, _, pal8, carte_r8, _) = mp.construire(6, 8, 97)          # (memes tuiles de rendu que PLAINM8)
    fidx = np.zeros(fond8.shape, np.uint8)
    for y in range(fond8.shape[0]):
        inv = {int(pal8[y, k]): k for k in range(1, 9)}
        fidx[y] = np.vectorize(inv.get)(fond8[y])
    pal10 = mp.palettes_pf(pal8, fidx)                                         # (zone 10, PALPF)
    sys.stdout = sv
    assert list(carte_r) == list(carte_r8)
    n = len(rendus) - 10                                                       # (les 10 dernieres : le mur)
    # arbres : 3 des 7 couleurs du premier plan, par region de la carte (A : colonnes < COL_B, les arbres, couleurs du
    # depart ; B : le chateau et la zone 10, couleurs du chateau, sans trame pour le choix : le mur exact)
    import make_assets as ma
    jeu = open(os.path.join(mp.FALCON, "assets", "extracted", "mem_jeu.bin"), "rb").read()
    a_ch = ma.PP_PASSAGES[-1][1]
    pal_ch = [0] + [int.from_bytes(jeu[a_ch + 2 * i:a_ch + 2 * i + 2], "big") for i in range(7)]
    f_de = {int(pal_pp[f]): f for f in range(1, 8)}
    nc = len(carte_r) // mp.RANGEES
    regions = {}
    for nom, cols, coul, tmax in (("A", range(COL_B), list(pal_pp), TMAX_ARBRES), ("B", range(COL_B, nc), pal_ch, 0)):
        ts = sorted({carte_r[c * mp.RANGEES + r] for c in cols for r in range(mp.RANGEES)} - {0})
        assert all(t < n for t in ts)
        poids = {}
        for t in ts:
            r = rendus[t]
            for c, k in zip(*np.unique(r[r >= 0], return_counts=True)):
                cc = int(coul[f_de[int(c)]])
                poids[cc] = poids.get(cc, 0) + int(k)
        assert len(f_de) == 7 and len(set(coul[1:])) == 7
        old = mm.TRAME_MAX
        mm.TRAME_MAX = tmax
        tr = mm.choisir_trio(poids, seules=True)
        mm.TRAME_MAX = old
        fs_r = [list(coul).index(c) for c in tr]
        regions[nom] = (ts, coul, tr, fs_r)
        print(f"arbres {nom} : " + " ".join(f"{c:03x} (f {f})" for c, f in zip(tr, fs_r)) + " ; avant : "
              + " ".join(f"{c:03x}:{k}" for c, k in sorted(poids.items(), key=lambda kv: -kv[1])))
    ta, fs = regions["A"][2], regions["A"][3]
    pals = np.zeros((Y1 - Y0, 16), np.int32)
    pals10 = np.zeros((Y1 - Y0, 16), np.int32)
    trames = {}                                 # ligne -> {place : (va, vb, k)} (recette d'INSTALL.PRG)
    fond2 = np.zeros((Y1 - Y0, 640), np.uint8)  # valeurs 1-3 du fond des lignes Y0-Y1, 640 px (version 0)
    # fond : 3 places par zone, les autres couleurs tramees entre deux des trois (2026-11-26, demande du proprietaire :
    # montagnes et nuages tramees ; avant : la plus proche)
    xs = np.arange(640)
    for z0, z1 in ZONES:
        n_pl = {}
        for y in range(z0, z1):
            for k, c in zip(*np.unique(idx[y], return_counts=True)):
                if k:
                    n_pl[int(k)] = n_pl.get(int(k), 0) + int(c)
        gardees = sorted(n_pl, key=lambda k: -n_pl[k])[:3]
        if z0 == 22 and 1 not in gardees:
            gardees = [1] + gardees[:2]
        gardees = sorted(gardees)
        gardees = GARDEES.get(z0, gardees)
        print(f"fond {z0}-{z1 - 1} : places {gardees} (pixels : {n_pl})")
        for y in range(z0, z1):
            trio = [pal[y][k] for k in gardees]
            t = {k: mm.choix(pal[y][k], trio, TMAX_FOND, exacte=True) for k in range(1, 9) if n_pl.get(k)}
            trames[y] = t
            ligne = idx[y][xs % 320]
            for k, (va, vb, kk) in t.items():
                m = ligne == k
                b = np.array([mm.BAYER4[y % 4][x % 4] for x in range(4)])[xs % 4]
                fond2[y - Y0][m] = np.where(b < kk, vb, va)[m]
            for g in range(1, 4):
                pals[y - Y0, g] = trio[g - 1]
                pals10[y - Y0, g] = pal10[y][gardees[g - 1]]     # (zone 10 : la couleur de la place gardee)
            for w in range(1, 4):
                pals[y - Y0, 4 * w + 1:4 * w + 4] = pals10[y - Y0, 4 * w + 1:4 * w + 4] = ta[w - 1]
            pals[y - Y0, 12] = pals10[y - Y0, 12] = ROUGE
    # places 4 et 8 : couleurs du heros par zone des objets (fond de la zone : ses couleurs stables)
    ph = poids_heros()
    for nom, pp in (("plaine", pals), ("zone 10", pals10)):
        for z0, z1 in ZONES_OBJETS:
            dispo = {int(pp[y - Y0, g]) for y in range(z0, z1) for g in range(1, 4)
                     if all(pp[yy - Y0, g] == pp[z0 - Y0, g] for yy in range(z0, z1))} | set(ta) | {ROUGE}
            c4, c8 = libres({c: k for c, k in ph.items() if c not in dispo}, dispo, PAGNE.get((z0, z1)))
            pp[z0 - Y0:z1 - Y0, 4], pp[z0 - Y0:z1 - Y0, 8] = c4, c8
            print(f"{nom} {z0}-{z1 - 1} : places 4 et 8 {c4:03x} {c8:03x}")
    # tuiles : celles de A dans le trio A (memes numeros), celles de B ajoutees a la suite dans le trio B ; carte propre
    tuiles = [(t, "A") for t in range(n)]
    num_b = {}
    for t in regions["B"][0]:
        num_b[t] = len(tuiles)
        tuiles.append((t, "B"))
    carte = list(carte_r)
    for c in range(COL_B, nc):
        for r in range(mp.RANGEES):
            t = carte[c * mp.RANGEES + r]
            if t:
                carte[c * mp.RANGEES + r] = num_b[t]
    fb = regions["B"][3]
    out = struct.pack(">12H", Y0, Y1, len(tuiles), *fs, *fb, COL_B, SEUIL_B, nc)
    for pp in (pals, pals10):
        out += b"".join(struct.pack(">16H", *[mp.ste(int(c)) for c in p]) for p in pp)
    for y in range(Y1 - Y0):                    # FOND : plans 0 et 1 de la version 0 (40 groupes)
        v = fond2[y].reshape(40, 16).astype(np.int64)
        out += b"".join(struct.pack(">2H", int((g & 1) @ POIDS16), int(((g >> 1) & 1) @ POIDS16)) for g in v)
    out += struct.pack(f">{len(carte)}H", *carte)
    tramee = {}
    for t, reg in tuiles:
        _, coul, tr, _ = regions[reg]
        r = rendus[t]
        for ly in range(25):
            for g in range(2):
                v = np.zeros(16, np.int64)
                for k in range(16):
                    c = int(r[ly, 16 * g + k]) if t else -1
                    if c >= 0:
                        cc = int(coul[f_de[c]])
                        key = (reg, cc, ly % 4, (16 * g + k) % 4)
                        if key not in tramee:
                            tramee[key] = mm.tramer(cc, tr, ly, 16 * g + k, TMAX_ARBRES)
                        v[k] = tramee[key]
                out += struct.pack(">2H", int((v & 1) @ POIDS16), int(((v >> 1) & 1) @ POIDS16))
    open(sortie, "wb").write(out)
    print(f"{sortie} : {len(out)} octets, {len(tuiles)} tuiles ({len(num_b)} du chateau)")
    INFO.update(n=n, b=list(regions["B"][0]), nc=nc, ent=24 + 64 * (Y1 - Y0) + 160 * (Y1 - Y0), trames=trames, idx=idx,
                tables={k: [(0, 0, 0)] + [mm.choix(int(coul[f]), tr, TMAX_ARBRES) for f in range(1, 8)]
                        for k, (_, coul, tr, _) in regions.items()})


if __name__ == "__main__":
    main()
