"""Donnees du prototype de la plaine (STE) -> build/data/PLAINE.BIN + plaine.h, et rendu de reference.

Sources (beast-falcon, lecture seule) : etat chip.bin (fond = playfield 2, palette par ligne),
chip_arbre.bin (palette du premier plan, zone verte), fichiers 385f8 (carte) et 38600 (tuiles).

Couleurs : index 0 = noir ; 1-8 = fond (au plus 8 par ligne, place gardee d'une ligne a l'autre) ;
9-15 = arbres (couleur f du premier plan -> 8 + f). Les lignes >= 175 (pas d'arbres) n'utilisent
que 1-8 pour l'instant.
Alignement (comme beast-falcon, ecran de 320 px, fenetre de l'original en x 16-303) :
  arbre au pixel X : carte[camera + X + 3] ; fond : bande[(o + X - 16) mod 320] ;
  o = ((base * num + P) / den) mod 320, camera = 2 * base.

Format de PLAINE.BIN (gros-boutiste), offsets en tete (mots longs) : voir plaine.h.
- FOND : [ligne 200][version v 16][groupe j 40][4 plans] : pixels (16 j + v + k) mod 320.
- PHASES : [ligne 200] (num, P, den) mots.
- CARTE : [colonne 768][rangee 7] octets (numero de tuile de l'original, tuiles de la zone 4 non distinguees).
- CARTER : [colonne 768][rangee 7] mots : tuile de rendu (couple tuile, rangee ; 0 = vide).
- TTYPES : [tuile de rendu][ligne 25][groupe 2] octets : 0 vide, 1 melange, 2 plein, 3 fige (melange d'au
  plus SEUIL pixels transparents : PLAINE<SEUIL>.BIN).
- TDATA : [tuile][ligne 25][groupe 2] : masque (mot long, 1 = fond garde, 2 fois le mot),
  plans 0-1 (mot long), plans 2-3 (mot long) = 12 octets.
- PAL : [ligne 200][16] mots STE.
Usage : python tools-py/make_plaine.py [sortie [seuil [remplir [Y]]]]   (defaut build/data 0 0 0 ;
        PLAINE.BIN, PLAINE<seuil>.BIN, PLAINF<remplir>.BIN ; Y : feuillage seul a partir de la
        ligne Y : PLAINV<remplir>.BIN (Y = 1), PLAINM<remplir>.BIN (Y = 97, montagnes))
        python tools-py/make_plaine.py --ref CAMERA sortie.png [remplir [Y [image du heros]]]
"""
import os
import struct
import sys

import numpy as np

FALCON = os.environ.get("BEAST_FALCON") or os.path.expanduser("~/Projets/beast-falcon")   # (convertisseur : son dossier)
sys.path.insert(0, os.path.join(FALCON, "tools-py"))
from amiga_screen import line_palettes# noqa: E402
from planar import planar_to_indices# noqa: E402
from tiles import tile_indices# noqa: E402

ETAT = os.path.join(FALCON, "assets", "etat")
JEU = os.path.join(FALCON, "assets", "extracted", "jeu")
H, W = 200, 320
AP_H = 175
RANGEES = 7
NG_SRC = 40
BASE_CHARGEMENT, PHASE_CHARGEMENT = 0x60E, 15
BANDES = [(0, 22, (1, 1)), (22, 63, (1, 2)), (63, 82, (1, 3)), (82, 91, (1, 4)), (91, 97, (1, 5)),
          (97, 170, (1, 2)), (170, 172, (1, 1)), (172, 175, (2, 1)), (175, 182, (3, 1)),
          (182, 189, (4, 1)), (189, 200, (5, 1))]


def phase(num, den):
    return num, (PHASE_CHARGEMENT * den - num * BASE_CHARGEMENT) % (320 * den), den


def ste(c):
    """$0RGB Amiga (4 bits par composante) -> mot de palette STE (bit de poids faible en bit 3)."""
    return ((c >> 1) & 0x777) | ((c << 3) & 0x888)


def plans(px):
    """16 index 0-15 -> 4 mots de plan (plan 0 = bit 0), gros-boutiste."""
    px = np.asarray(px, np.uint16)
    poids = (1 << np.arange(15, -1, -1)).astype(np.uint16)
    return [int(((px >> p) & 1) @ poids) for p in range(4)]


def charger():
    mem = open(os.path.join(ETAT, "chip.bin"), "rb").read()
    pals = line_palettes(mem, 0x1EE66)
    idx = planar_to_indices(mem[0x74480:], 320, 200, 3, plane_stride=0x3E80, row_stride=80)
    fond = np.zeros((H, W), np.int32)  # couleur $0RGB de chaque pixel du motif de 320 px
    for y in range(H):
        fond[y] = np.array([pals[y][0]] + pals[y][9:16])[idx[y]]
    arbre = open(os.path.join(ETAT, "chip_arbre.bin"), "rb").read()
    pal_pp = line_palettes(arbre, 0x1EE66)[0][:8]
    carte = open(os.path.join(JEU, "385f8.bin"), "rb").read()
    tuiles = open(os.path.join(JEU, "38600.bin"), "rb").read()
    return fond, pal_pp, carte, tuiles


# Zone 4 (fin de la plaine, chateau) : l'original charge ses tuiles par-dessus les tuiles 101-200
# au passage de la base $13de (beast-falcon : ZONE4_TUILES, etat z4_1, tuiles en $46300). La carte
# n'utilise les tuiles 101-200 de la zone 0 que jusqu'a la colonne 217, celles de la zone 4 qu'a
# partir de la colonne 424 : le choix se fait une fois pour toutes, par colonne (a partir de
# ZONE4_COL : la colonne de la camera au passage, base $13de -> camera 10172).
ZONE4_ETAT, ZONE4_TUILES, ZONE4_COL = "z4_1", (101, 201), 318


def carte_zones(carte, tuiles):
    """Carte (numeros de tuile, liste) et jeu de tuiles avec ceux de la zone 4 ajoutes a la fin :
    tuile t (101-200) d'une colonne >= ZONE4_COL -> n0 + t - 101."""
    n0 = len(tuiles) // 300
    t0, t1 = ZONE4_TUILES
    z4 = open(os.path.join(ETAT, f"{ZONE4_ETAT}.bin"), "rb").read()[0x46300:]
    tuiles = tuiles + z4[300 * t0:300 * t1]
    carte = [n0 + t - t0 if i // RANGEES >= ZONE4_COL and t0 <= t < t1 else t for i, t in enumerate(carte)]
    return carte, tuiles


MUR_Y, MUR_H = 179, 21  # mur et barriere (playfield 1 de l'original), motif de 320 px
MUR_VITESSE = (7, 1)    # px par pas de la base (comme les bandes : phase(7, 1))


def charger_mur():
    """Mur : indices 0-7 du playfield 1 (0 = transparent) [21][320] et ses couleurs [21][8]."""
    mem = open(os.path.join(ETAT, "chip.bin"), "rb").read()
    pals = line_palettes(mem, 0x1EE66)
    pf1 = planar_to_indices(mem[0x5BAC0:], 672, 200, 3, plane_stride=0x41A0, row_stride=84)
    return pf1[MUR_Y:MUR_Y + MUR_H, :320], [pals[MUR_Y + y][:8] for y in range(MUR_H)]


ZONES = [(0, 97), (97, 170), (170, 175), (175, 200)]  # ciel, montagnes, herbe haute, herbe basse


# Palette partagee avec le heros (lignes 122-173 : il n'y avait plus de place) :
# - montagnes (97-169) : 987 -> a98, ba9 -> a98, 765/654/655 -> 766, 778 -> 878 (debut du degrade) :
#   4 places au plus, d'ou 4 places pour le heros (ombres 434 et 323, yeux a00, pagne 348). Les
#   couleurs des arbres (9-15) changent selon la position (palettes du premier plan de l'original) :
#   le heros et les objets en couleurs ne les utilisent pas (2026-10-12, avant : ombres en 442/331) ;
# - herbe haute (170-174) : 4 couleurs, 4 places libres (777, 434, a00, ddd : l'ombre 434 plutot que
#   le pagne 348, jamais a hauteur des pieds ; sinon les ombres des pieds devenaient bleues) ;
# - bas du ciel (lignes 76-96 : heros en saut, haut des creatures) : ccc et 678 n'y servent pas, leurs
#   places (1, 2) prennent les ombres 323 et 434 (sinon les objets y devenaient gris clair ou bleu ciel) ;
# - troncs : couleurs d'origine (essais 544/433/322, 554/443/332, 543/432/321 : les troncs
#   s'eloignaient de l'original).
# - ciel, lignes 70-79 (message WELCOME) : 778 -> 777, sa place (8) prend le rouge a00 (WELCOME_ROUGE).
ZONES_MAX = {(97, 170): 4}
FUSIONS_FOND = {(97, 170): {0x987: 0xA98, 0xBA9: 0xA98, 0x765: 0x766, 0x654: 0x766, 0x655: 0x766,
                            0x778: 0x878}}
HEROS_PLACES = {(97, 170): {5: 0x434, 6: 0x323, 7: 0xA00, 8: 0x348},
                (170, 175): {5: 0x777, 6: 0x434, 7: 0xA00, 8: 0xDDD}}
CIEL_BAS, CIEL_BAS_PLACES = (76, 97), {0xCCC: 0x323, 0x678: 0x434}  # place de la couleur -> nouvelle
# - affichage de l'energie (lignes 0-14) : 777 -> 888 et ccc -> bbb (rares sur ces lignes), 778 n'y sert
#   pas : places pour le contour du cadran (660), son fond (005) et les chiffres (une couleur par ligne
#   dans l'original, degrade du bleu au brun : ici bleu 668 jusqu'a la ligne 7, brun 876 ensuite).
HUD_LIGNES, HUD_FUSIONS = (0, 15), {0x777: 0x888, 0xCCC: 0xBBB}
HUD_COULEURS = {0xCCC: 0x660, 0x777: 0x005}  # place de la couleur -> contour, fond du cadran
HUD_CHIFFRES_DE = 0x778  # place des chiffres
HUD_CHIFFRES_COUL, HUD_CHIFFRES_Y2 = (0x668, 0x876), 8
PLACES = {}  # places choisies (construire) : "welcome", "chiffres" (lues par make_objets.py)
WELCOME_LIGNES, WELCOME_DE, WELCOME_ROUGE = (70, 80), 0x778, 0xA00  # place de 778 -> rouge
HORIZON_BLEU = (76, 80)  # lignes du trait gris (777) de l'horizon, dans le bleu du ciel
TRONCS = {}  # troncs d'origine (553/442/331) : le heros n'en a plus besoin (766, 655)


def palettes(fond):
    """Palette de chaque ligne : fond dans 1-8. Par zone, les couleurs qui ne se montrent jamais
    sur les memes lignes partagent une place (ex. le degrade des montagnes) : peu de changements
    de palette en cours d'image (Nickel ne sait pas changer a chaque ligne)."""
    pal = np.zeros((H, 16), np.int32)
    for z0, z1 in ZONES:
        lignes = {}
        for y in range(z0, z1):
            for c in set(fond[y].flat):
                a, b = lignes.get(c, (y, y))
                lignes[c] = (min(a, y), max(b, y))
        places = []  # [(fin, [(couleur, debut)])]
        for c, (a, b) in sorted(lignes.items(), key=lambda kv: kv[1]):
            libres = [p for p in places if p[0] < a]
            if libres and len(places) >= ZONES_MAX.get((z0, z1), 8):  # partager seulement faute de place
                p = min(libres, key=lambda p: p[0])
                p[0] = b
                p[1].append((c, a))
            else:
                places.append([b, [(c, a)]])
        assert len(places) <= ZONES_MAX.get((z0, z1), 8), f"zone {z0}-{z1} : {len(places)} places"
        for k, (_, suite) in enumerate(places):
            for y in range(z0, z1):
                pal[y, 1 + k] = [c for c, a in suite if a <= y][-1] if suite[0][1] <= y else suite[0][0]
        for k, c in HEROS_PLACES.get((z0, z1), {}).items():
            assert k > len(places), f"zone {z0}-{z1} : place {k} deja prise"
            pal[z0:z1, k] = c
    return pal


# Zone 10, la plaine finale (beast-falcon finale.i, make_assets.py plaine8 ; etat pf1) : meme fond, memes tuiles (la
# carte decalee de 461 colonnes) ; chaque couleur du fond de la zone 0 y a une seule couleur (verifie par beast-falcon) :
# palette de chaque ligne PALPF = celle de la plaine, les places du fond converties (les autres : heros, energie,
# messages, inchangees) ; places 9-15 : premier plan au depart de la zone 10 ($3b098), mur ($5b38e)
PF_ETAT, PF_PP_DEPART = "pf1", 0x3B098
# heros dans les montagnes (lignes 97-169) : en zone 0, ses tons clairs sont ceux du fond (a98, 766 : HEROS_PLACES) ;
# en zone 10 le fond y est rouge sombre (432 211 100) : ses places 5-6 (ombres 434 et 323 en zone 0) prennent un gris
# clair et un gris moyen (ombres : le fond 432 ; les objets de la zone 10 en profitent aussi)
PF_HEROS_PLACES = {(97, 170): {5: 0x999, 6: 0x656}}


def palettes_pf(pal, fidx):
    mem = open(os.path.join(ETAT, "chip.bin"), "rb").read()
    pals = line_palettes(mem, 0x1EE66)
    idx = planar_to_indices(mem[0x74480:], 320, 200, 3, plane_stride=0x3E80, row_stride=80)
    pf = open(os.path.join(ETAT, PF_ETAT + ".bin"), "rb").read()
    p10 = line_palettes(pf, 0x1EE66)
    f = {}
    for y in range(H):
        for i in set(idx[y].flat):
            c1 = pals[y][0] if i == 0 else pals[y][8 + i]
            f.setdefault(c1, p10[y][0] if i == 0 else p10[y][8 + i])
    # couleurs fusionnees dans le fond STE (FUSIONS_FOND, HUD_FUSIONS, WELCOME) : celle de la fusionnee si besoin
    fus = [(a, b) for d in FUSIONS_FOND.values() for a, b in d.items()] + list(HUD_FUSIONS.items()) + [(WELCOME_DE, 0x777)]
    for a, b in fus:
        if b not in f and a in f:
            f[b] = f[a]
    # une place du fond est convertie sur toute la suite de lignes ou sa couleur ne change pas, des qu'une de ces
    # lignes l'utilise (sinon, convertie seulement la ou le fond s'en sert, elle changeait de couleur d'une ligne a
    # l'autre : 60 lignes de changements de palette au lieu de 15, la liste d'affichage ne suivait plus)
    pal10 = pal.copy()
    utilise = [set(int(v) for v in fidx[y].flat) for y in range(H)]
    for k in range(1, 16):
        y0 = 0
        while y0 < H:
            y1 = y0 + 1
            while y1 < H and pal[y1, k] == pal[y0, k]:
                y1 += 1
            if any(k in utilise[y] for y in range(y0, y1)):
                pal10[y0:y1, k] = f.get(int(pal[y0, k]), int(pal[y0, k]))
            y0 = y1
    pp = [int.from_bytes(pf[PF_PP_DEPART + 2 * i:PF_PP_DEPART + 2 * i + 2], "big") for i in range(7)]
    for y in range(AP_H):
        pal10[y, 9:16] = pp
    for y in range(AP_H, H):
        pal10[y, 9:16] = p10[max(y, MUR_Y)][1:8]
    for (z0, z1), pl in PF_HEROS_PLACES.items():
        for k, c in pl.items():
            assert all(k not in set(int(v) for v in fidx[y].flat) for y in range(z0, z1)), k
            pal10[z0:z1, k] = c
    return pal10


def phases_lignes():
    ph = [None] * H
    for y0, y1, (num, den) in BANDES:
        for y in range(y0, y1):
            ph[y] = phase(num, den)
    return ph


def decalage(ph, base):
    num, p, den = ph
    return ((base * num + p) // den) % 320


def construire(seuil=0, remplir=0, feuilles=0):
    fond, pal_pp, carte, tuiles = charger()
    for (z0, z1), fus in FUSIONS_FOND.items():
        for a, b in fus.items():
            fond[z0:z1][fond[z0:z1] == a] = b
    pal_pp = list(pal_pp)
    for f, c in TRONCS.items():
        pal_pp[f] = c
    y0, y1 = WELCOME_LIGNES
    fond[y0:y1][fond[y0:y1] == 0x778] = 0x777
    h0, h1 = HUD_LIGNES
    for a, b in HUD_FUSIONS.items():
        fond[h0:h1][fond[h0:h1] == a] = b
    pal = palettes(fond)

    def place(y, c):
        return [k for k in range(1, 9) if pal[y, k] == c][0]
    PLACES["welcome"] = k = place(y0, 0x778)
    assert not np.isin(fond[y0:y1], 0x778).any()
    pal[y0:y1, k] = WELCOME_ROUGE
    nouv = [(place(h0, a), c) for a, c in HUD_COULEURS.items()]
    PLACES["chiffres"] = k = place(h0, HUD_CHIFFRES_DE)
    for kk, c in nouv + [(k, None)]:
        assert not np.isin(fond[h0:h1], pal[h0:h1, kk]).any(), f"place {kk} utilisee sur les lignes de l'energie"
        if c is not None:
            pal[h0:h1, kk] = c
    pal[h0:HUD_CHIFFRES_Y2, k], pal[HUD_CHIFFRES_Y2:h1, k] = HUD_CHIFFRES_COUL
    y0, y1 = CIEL_BAS
    for a, c in CIEL_BAS_PLACES.items():
        k = place(y0, a)
        assert not np.isin(fond[y0:y1], pal[y0:y1, k]).any(), f"place {k} utilisee dans le bas du ciel"
        pal[y0:y1, k] = c
    for f in range(1, 8):
        pal[:AP_H, 8 + f] = pal_pp[f]
    mur, mur_pal = charger_mur()
    for y in range(AP_H, H):                     # places 9-15 : couleurs du mur (pas d'arbres ici)
        for f in range(1, 8):
            pal[y, 8 + f] = mur_pal[max(y - MUR_Y, 0)][f]
    # index de chaque pixel du fond (dans la palette de sa ligne)
    fidx = np.zeros((H, W), np.uint8)
    for y in range(H):
        inv = {int(pal[y, k]): k for k in range(1, 9)}
        fidx[y] = np.vectorize(inv.get)(fond[y])
    # fond : 16 versions decalees, 40 groupes
    fd = bytearray()
    for y in range(H):
        for v in range(16):
            for j in range(NG_SRC):
                px = fidx[y, (16 * j + v + np.arange(16)) % W]
                fd += struct.pack(">4H", *plans(px))
    ph = phases_lignes()
    phd = b"".join(struct.pack(">3H", *p) for p in ph)
    # tuiles de rendu : une par couple (tuile, rangee) utilise ; 0 = vide
    carte_z, tuiles_z = carte_zones(carte, tuiles)
    paires, carte_r, rendus, tt, td = tuiles_rendu(fond, pal, carte_z, tuiles_z, seuil, remplir, feuilles, mur)
    n = len(paires)
    pal10 = palettes_pf(pal, fidx)
    # lignes 76-79 : le fond de l'horizon (778 d'origine, 777 apres WELCOME) dans le bleu du ciel (demande du proprietaire,
    # 2026-11-27 : un trait gris entre le ciel et la bande mauve) ; la place de 777 y prend 678 (ses quelques pixels de
    # nuage aussi) ; en dernier : les index du fond et les tuiles sont faits (zone 10 : inchangee)
    y0, y1 = HORIZON_BLEU
    k = place(y0, 0x777)
    pal[y0:y1, k] = 0x678
    fond[y0:y1][fond[y0:y1] == 0x777] = 0x678     # (le fond rendu aux autres outils : coherent avec la palette)
    pald = b"".join(struct.pack(">16H", *[ste(int(c)) for c in pal[y]]) for y in range(H))
    palpf = b"".join(struct.pack(">16H", *[ste(int(c)) for c in pal10[y]]) for y in range(H))
    code, ctab = tuiles_compilees(tt, td, n)
    carted = struct.pack(f">{len(carte_r)}H", *carte_r)
    blocs = [("FOND", bytes(fd)), ("PHASES", phd), ("CARTE", carte), ("TTYPES", bytes(tt)),
             ("TDATA", bytes(td)), ("PAL", pald), ("CODE", code), ("CTAB", ctab), ("CARTER", carted),
             ("PALPF", palpf)]
    return blocs, (fond, pal_pp, carte_z, tuiles_z, pal, carte_r, rendus)


HEROS_X, HEROS_Y, HEROS_H = 140, 122, 52     # comme beast-falcon (x ecran 140 = 124 + 16 de centrage)
HEROS_PAL = [0x000, 0x767, 0x777, 0x545, 0x434, 0x323, 0xA00, 0x656,
             0xDDD, 0xBBB, 0x999, 0x888, 0x348, 0x000, 0x000, 0x000]
HEROS_IMAGES = 7                              # 0 debout, 1-6 course ; puis les memes retournees (gauche)


def heros_images():
    """Images du heros (0-6, puis 0-6 retournees) : [14][52][32] indices 0-15 (0 = transparent)."""
    sys.path.insert(0, os.path.join(FALCON, "tools-py"))
    import hero_img as h
    hmem = bytes(0x20000) + open(os.path.join(JEU, "385f0.bin"), "rb").read()
    im = [h.frame16(hmem, 0x20004 + i * 2 * h.FRAME) for i in range(HEROS_IMAGES)]
    return im + [np.fliplr(f) for f in im]


def heros_couleurs(pal):
    """Couleur de chaque indice du heros, ligne par ligne : comme les objets (make_objets.py), la plus
    proche parmi les places stables de la zone de palette de la ligne. [52][16] index de palette."""
    import make_objets as mo
    zones = mo.zones_palette(pal)
    res = []
    for ly in range(HEROS_H):
        y = HEROS_Y + ly
        st = next(st for y0, y1, st in zones if y0 <= y < y1) if y < AP_H else None
        res.append([mo.proche(st, c) if st else 0 for c in HEROS_PAL])
    return res


def tuiles_rendu(fond, pal, carte, tuiles, seuil, remplir, feuilles=0, mur=None):
    """Tuiles de rendu : une par couple (tuile, rangee) utilise dans la carte (une tuile peut servir
    dans plusieurs rangees, donc sur des lignes d'ecran differentes) ; indice 0 = vide.
    remplir : dans un groupe d'au plus `remplir` pixels transparents, les trous prennent la couleur
    du fond la plus frequente sur cette ligne de l'ecran (idee du proprietaire) : le groupe devient
    plein, donc gratuit. Sinon, comme avant : vide, melange, plein, fige (seuil, trous isoles).
    Retour : paires, carte de rendu (mots), rendus [paire] -> 25 x 32 couleurs $0RGB (-1 :
    transparent), types, donnees. Puis les 10 tuiles du mur (colonnes de 32 px du motif, lignes
    179-199 ; "rangee" "mur", lignes 21-24 vides), composees comme les arbres (ruban du mur).
    feuilles (ligne Y, 0 = non) : a partir de la ligne Y, ne remplir que les trous du feuillage
    (pixels d'arbre les plus proches a gauche et a droite sur la ligne de la tuile : des verts,
    couleurs 1-4 du premier plan) ; les bords de tronc et de branche (bruns, 5-7) y restent composes
    (artefacts visibles une fois remplis ou figes, surtout devant les montagnes)."""
    n0 = len(tuiles) // 300
    brutes = [tile_indices(tuiles, k) for k in range(n0)]
    vides = {k for k in range(n0) if not brutes[k].any()}
    paires = [(0, 0)] + sorted({(t, i % RANGEES) for i, t in enumerate(carte) if t not in vides})
    num = {pr: i for i, pr in enumerate(paires)}
    paires += [(c, "mur") for c in range(10)]
    carte_r = [0 if t in vides else num[(t, i % RANGEES)] for i, t in enumerate(carte)]
    assert len(paires) < 65536
    # couleur du fond la plus frequente de chaque ligne, et sa place dans la palette de la ligne
    dom = []
    for y in range(H):
        c, k = np.unique(fond[y], return_counts=True)
        c = int(c[k.argmax()])
        dom.append((c, [i for i in range(1, 9) if pal[y, i] == c][0]))
    tt, td, rendus = bytearray(), bytearray(), []
    for p, (t, r) in enumerate(paires):  # noqa: B007
        if r == "mur":                          # tuile du mur (trous remplis comme le feuillage :
            ti = np.zeros((25, 32), np.uint8)   # il n'y a que de l'herbe derriere)
            ti[:MUR_H] = mur[:, 32 * t:32 * t + 32]
            rendu = np.full((25, 32), -1, np.int32)
            for ly in range(25):
                y = MUR_Y + min(ly, MUR_H - 1)
                for g in range(2):
                    f = ti[ly, 16 * g:16 * g + 16].astype(np.uint16)
                    op = int((f != 0).sum())
                    idx = np.where(f != 0, f + 8, 0)
                    if ly < MUR_H and 0 < op < 16 and 16 - op <= remplir:
                        idx = np.where(f != 0, f + 8, dom[y][1])
                        op = 16
                    tt.append(0 if op == 0 else 2 if op == 16 else 1)
                    m = plans((idx == 0) * 15)[0]
                    pl = plans(idx)
                    td += struct.pack(">HHHHHH", m, m, pl[0], pl[1], pl[2], pl[3])
                    for x in range(16):
                        rendu[ly, 16 * g + x] = -1 if not idx[x] else int(pal[y, int(idx[x])])
            rendus.append(rendu)
            continue
        ti = brutes[t] if p else np.zeros((25, 32), np.uint8)
        isoles = trous_isoles(ti)
        verts = trous_feuillage(ti)
        rendu = np.full((25, 32), -1, np.int32)
        for ly in range(25):
            y = r * 25 + ly
            for g in range(2):
                f = ti[ly, 16 * g:16 * g + 16].astype(np.uint16)
                op = int((f != 0).sum())
                idx = np.where(f != 0, f + 8, 0)
                # feuilles : devant les montagnes (lignes >= MONTAGNES : fond contraste), seulement
                # le feuillage ; dans le ciel (fond presque uni), tous les trous
                if 0 < op < 16 and 16 - op <= remplir and \
                        (not feuilles or y < feuilles or 16 - op <= BORD_FIN
                         or verts[ly, 16 * g:16 * g + 16][f == 0].all()):
                    idx = np.where(f != 0, f + 8, dom[y][1])  # trous remplis : groupe plein
                    op = 16
                # 3 = fige : melange avec au plus `seuil` pixels transparents, tous isoles
                # horizontalement (trame du feuillage), compose seulement a son entree dans la
                # fenetre (ses trous gardent le fond de ce moment). Les bords de tronc (trous
                # contigus) restent composes : figes, ils se voyaient.
                fige = 16 - op <= seuil and isoles[ly, 16 * g:16 * g + 16][f == 0].all()
                tt.append(0 if op == 0 else 2 if op == 16 else 3 if fige else 1)
                m = plans((idx == 0) * 15)[0]  # 1 = transparent
                pl = plans(idx)
                td += struct.pack(">HHHHHH", m, m, pl[0], pl[1], pl[2], pl[3])
                for x in range(16):
                    i = int(idx[x])
                    rendu[ly, 16 * g + x] = -1 if i == 0 else int(pal[y, i])
        rendus.append(rendu)
    print(f"tuiles de rendu : {len(paires) - 10} (tuile, rangee) + 10 du mur")
    return paires, carte_r, rendus, tt, td


BORD_FIN = int(os.environ.get("BORD_FIN", 0))  # essai : bords de tronc remplis s'ils ont au plus n trous


def trous_feuillage(ti):
    """[25][32] : pixel transparent dont les pixels d'arbre les plus proches a gauche et a droite
    (meme ligne de la tuile) sont des verts du feuillage (1-4) ; aucun pixel d'arbre d'un cote : non."""
    res = np.zeros((25, 32), bool)
    for ly in range(25):
        row = ti[ly]
        for x in range(32):
            if row[x]:
                continue
            g = next((row[i] for i in range(x - 1, -1, -1) if row[i]), 0)
            d = next((row[i] for i in range(x + 1, 32) if row[i]), 0)
            res[ly, x] = 1 <= g <= 4 and 1 <= d <= 4
    return res


def trous_isoles(ti):
    """[25][32] : pixel transparent dont les voisins de gauche et de droite sont des pixels d'arbre
    (trame du feuillage ; un bord de tronc a des trous contigus) ; au bord de la tuile, le voisin
    est inconnu : non isole. (Essai avec aussi haut et bas : rien de visible en plus, mais la foret
    a 2.24 VBL au lieu de 2.10.)"""
    op = ti != 0
    p = np.zeros((27, 34), bool)
    p[1:26, 1:33] = op
    return ~op & p[1:26, 0:32] & p[1:26, 2:34]


# --- tuiles compilees (src/compo.s, _composer_code) ---------------------------------------------
# Une ligne de tuile = un morceau de code 68000 : a0 = fond, a1 = ruban (avancent de 8 par groupe) ;
# vide : copie, melange : (fond & masque) | arbre en immediats, plein ou fige : saute (deja dans le
# ruban). Chaque morceau finit par le saut au morceau suivant du plan : a2 -> plan (pointeurs de
# tables de 25 adresses, une par ligne de tuile), d6 = ligne * 4.
OP_COPIE = (0x22D8, 0x22D8)                       # move.l (a0)+,(a1)+ (x2)
SUITE = (0x2A5A, 0x2A75, 0x6000, 0x4ED5)          # move.l (a2)+,a5 ; move.l 0(a5,d6.w),a5 ; jmp (a5) (mur)
SUITE2 = (0x2A5A, 0x4ED5)                          # move.l (a2)+,a5 ; jmp (a5) (arbres : un plan par ligne)


def morceau(groupes, pleins=False):
    """groupes : [(type, masque.l, p01.l, p23.l)] -> code (mots). pleins : groupes pleins ecrits (mur,
    recompose a chaque image : pas de passe du bord) au lieu d'etre sautes."""
    mots, saut0, saut1 = [], 0, 0

    def sauter():
        nonlocal saut0, saut1
        if saut0:
            mots.extend([0x41E8, saut0])               # lea saut(a0),a0
        if saut1:
            mots.extend([0x43E9, saut1])               # lea saut(a1),a1
        saut0 = saut1 = 0
    for ty, m, p01, p23 in groupes:
        if ty in (2, 3) and not pleins:
            saut0 += 8
            saut1 += 8
            continue
        if ty == 2:
            if saut1:
                sauter()
            saut0 += 8
            for p in (p01, p23):                       # move.l #p,(a1)+
                mots.extend([0x22FC, p >> 16, p & 0xFFFF])
            continue
        assert ty != 3 or not pleins
        sauter()
        if ty == 0:
            mots.extend(OP_COPIE)
        else:
            for p in (p01, p23):
                # move.l (a0)+,d0 ; andi.l #m,d0 ; ori.l #p,d0 ; move.l d0,(a1)+
                mots.extend([0x2018, 0x0280, m >> 16, m & 0xFFFF, 0x0080, p >> 16, p & 0xFFFF, 0x22C0])
    sauter()
    mots.extend(SUITE if pleins else SUITE2)
    return struct.pack(f">{len(mots)}H", *mots)


def tuiles_compilees(tt, td, n):
    """CODE : morceaux uniques ; CTAB : [variante 3 (paire, groupe 0, groupe 1)][tuile][ligne 25]
    offsets dans CODE (u32, transformes en adresses au chargement)."""
    code, uniques, tab = bytearray(), {}, []
    for var in range(3):
        for k in range(n):
            for ly in range(25):
                gs = []
                for g in ((0, 1), (0,), (1,))[var]:
                    i = (k * 25 + ly) * 2 + g
                    m, _, p01a, p01b, p23a, p23b = struct.unpack(">6H", td[i * 12:i * 12 + 12])
                    gs.append((tt[i], (m << 16) | m, (p01a << 16) | p01b, (p23a << 16) | p23b))
                c = morceau(gs, k >= n - 10)    # 10 dernieres : le mur
                if c not in uniques:
                    uniques[c] = len(code)
                    code += c
                tab.append(uniques[c])
    print(f"tuiles compilees : {len(uniques)} morceaux, {len(code)} octets")
    return bytes(code), struct.pack(f">{len(tab)}L", *tab)


def nom_fichier(seuil, remplir, feuilles=0):
    if feuilles:
        # feuillage rempli a partir de la ligne `feuilles` (tout au-dessus) ; trous isoles figes
        return f"PLAINV{remplir}.BIN" if feuilles == 1 else f"PLAINM{remplir}.BIN"
    return "PLAINE.BIN" if not seuil and not remplir else f"PLAINE{seuil}.BIN" if not remplir \
        else f"PLAINF{remplir}.BIN"


def ecrire(sortie, seuil=0, remplir=0, feuilles=0):
    blocs, _ = construire(seuil, remplir, feuilles)
    os.makedirs(sortie, exist_ok=True)
    tete = 4 * len(blocs)
    off, offs = tete, []
    for _, d in blocs:
        offs.append(off)
        off += (len(d) + 3) & ~3
    nom = nom_fichier(seuil, remplir, feuilles)
    with open(os.path.join(sortie, nom), "wb") as f:
        f.write(struct.pack(f">{len(blocs)}L", *offs))
        for _, d in blocs:
            f.write(d + bytes(((len(d) + 3) & ~3) - len(d)))
    with open(os.path.join(sortie, "plaine.h"), "w") as f:
        f.write("// genere par tools-py/make_plaine.py\n#pragma once\n")
        for k, (b, d) in enumerate(blocs):
            f.write(f"#define PL_{b} {k}  // {len(d)} octets\n")
        f.write(f"#define PL_NBLOCS {len(blocs)}\n#define PL_TAILLE {off}\n")
        f.write(f"#define PL_CARTE_COLS {len(blocs[2][1]) // RANGEES}\n")
        f.write(f"#define PL_NTUILES {len(blocs[3][1]) // 50}\n")
        f.write(f"#define PL_MUR0 {len(blocs[3][1]) // 50 - 10}  // 10 tuiles du mur (colonnes du motif)\n")
        f.write(f"#define PL_MUR_Y {MUR_Y}\n#define PL_MUR_H {MUR_H}\n")
        num, pm, den = phase(*MUR_VITESSE)
        f.write(f"#define PL_HEROS_X {HEROS_X}\n#define PL_HEROS_Y {HEROS_Y}\n#define PL_HEROS_H {HEROS_H}\n")
        f.write(f"#define PL_HEROS_IMAGES {HEROS_IMAGES}  // puis les memes retournees\n")
        f.write(f"#define PL_MUR_NUM {num}\n#define PL_MUR_P {pm}  // decalage du mur = (base * NUM + P) mod 320\n")
        f.write(f"#define PL_BASE_DEPART 0x{BASE_CHARGEMENT:x}\n")
    print(f"{nom} : {off} octets")


def reference(camera, png, remplir=0, feuilles=0, heros=None):
    """Rendu attendu de l'ecran STE (lignes 0-199) a la camera donnee (base = camera / 2) ; remplir :
    trous remplis comme dans PLAINF<remplir>.BIN (les trous figes, eux, montrent le vrai fond).
    Arbres dans la palette du premier plan de la position (comme pp_depart du jeu : celle du depart,
    puis celle de droite de chaque passage deja franchi)."""
    from PIL import Image
    import make_assets as ma
    _, (fond, pal_pp, carte, tuiles, pal, carte_r, rendus) = construire(0, remplir, feuilles)
    base = camera // 2
    jeu = open(os.path.join(FALCON, "assets", "extracted", "mem_jeu.bin"), "rb").read()
    adr = ma.PP_START
    for b_, d_, _g in ma.PP_PASSAGES:
        if b_ <= base:
            adr = d_
    pp_pos = [int.from_bytes(jeu[adr + 2 * i:adr + 2 * i + 2], "big") for i in range(7)]
    vers_pos = {int(pal_pp[f]): pp_pos[f - 1] for f in range(1, 8)}
    ph = phases_lignes()
    img = np.zeros((H, W), np.int32)
    cache = {}
    larg = len(carte) // RANGEES * 32
    for y in range(H):
        o = decalage(ph[y], base)
        img[y] = fond[y][(o + np.arange(W) - 16) % W]
        if y < AP_H:
            r, ly = divmod(y, 25)
            for x in range(W):
                m = (camera + x + 3) % larg
                c = rendus[carte_r[(m // 32) * RANGEES + r]][ly, m % 32]
                if c >= 0:
                    img[y, x] = vers_pos[int(c)]
        if MUR_Y <= y < MUR_Y + MUR_H:
            num, pm, den = phase(*MUR_VITESSE)
            om = (base * num + pm) // den % 320
            for x in range(W):
                m = (om + x - 16) % 320
                c = rendus[len(rendus) - 10 + m // 32][y - MUR_Y, m % 32]
                if c >= 0:
                    img[y, x] = c
    if heros is not None:                       # heros (image `heros`), devant les arbres
        f, coul = heros_images()[heros], heros_couleurs(pal)
        for ly in range(HEROS_H):
            for x in range(32):
                if f[ly, x]:
                    img[HEROS_Y + ly, HEROS_X + x] = int(pal[HEROS_Y + ly, coul[ly][f[ly, x]]])
    rgb = np.stack([(img >> 8) & 15, (img >> 4) & 15, img & 15], -1).astype(np.uint8) * 17
    Image.fromarray(rgb).save(png)
    print(png)


if __name__ == "__main__":
    if len(sys.argv) > 1 and sys.argv[1] == "--ref":
        reference(int(sys.argv[2], 0), sys.argv[3], int(sys.argv[4]) if len(sys.argv) > 4 else 0,
                  int(sys.argv[5]) if len(sys.argv) > 5 else 0,
                  int(sys.argv[6]) if len(sys.argv) > 6 and sys.argv[6] != "-" else None)
    else:
        a = sys.argv[1:] + ["build/data", "0", "0", "0"][len(sys.argv) - 1:]
        ecrire(a[0], int(a[1]), int(a[2]), int(a[3]))
