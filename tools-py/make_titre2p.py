"""Essai : ecran de titre en 2 + 2 plans (2026-11-26, suite de l'essai du mur, docs/ecrans-ste.md).

Bandeau du titre (lignes 0-96, tout le ciel) : les nuages dans les plans 0-1 (valeurs 1-3, 0 jamais : couleur de la
bordure), le logo dans les plans 2-3 (0 = transparent), priorite du logo par la palette. Le logo ne bouge plus : ses
plans sont ecrits une fois dans les 3 tampons du bandeau ; les nuages sont recopies a chaque image par le Blitter
(decalage de chaque bande : les nuages defilent sous le logo). Lune et dirigeable : pas dans l'essai.

Couleurs : ciel, 3 par bande de nuages (lignes 0-21, 22-62, 63-81, 82-90, 91-96 : changements de palette a ces lignes,
places 1-3 seulement) ; logo, 3 couleurs (5 avant). Tramage ordonne 4 x 4 entre deux couleurs proches (TRAME_MAX de
make_mur2p.py) ; la trame des nuages est fixee au motif du ciel : elle defile avec lui.

Entrees : etat de l'original (make_plaine.charger : ciel), build/data/TITREL.BIN (logo, deja reduit et en couleurs
du STE), build/data/PLAINM8.BIN (palette du ciel : couleurs des places 1-7 du logo).
Sortie TITRE2P.BIN (gros-boutiste) :
  en-tete : ng, h, x, y du logo (mots) ;
  PAL [97 lignes][16] mots STE ;
  CIEL [97][40 groupes : motif de 320 px deux fois][plan 0, plan 1] mots ;
  LOGO [h][ng][plan 2, plan 3] mots.
Usage : python tools-py/make_titre2p.py [build/data [sortie.bin [apercu.png]]]
"""
import os
import struct
import sys

import numpy as np

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import make_plaine as mp  # noqa: E402
from make_mur2p import choisir_trio, de_ste, lire_pal, rgb, tramer  # noqa: E402

BANDE = 97
# zones de palette du ciel : les bandes de nuages (make_plaine.BANDES ; les pixels du gros dirigeable comptent dans le
# choix des 3 couleurs de leurs bandes ; essai : zones coupees a ses lignes 20-46, couture visible dans les nuages a la
# ligne 47)
ZONES_CIEL = [(0, 22), (22, 63), (63, 76), (76, 82), (82, 91), (91, 97)]  # (76 : le gris 777 de l horizon, tramee jusqu au 2026-11-26)
GROS_X = 0                                    # gros dirigeable fixe a gauche (TITRE_GROS_X de ecrans.inl)
LUNE_TRAME = 3                                # la lune (789, 89a : a peine plus claire que le bleu 678) : tramee entre le bleu
                                              #  et le gris suivant (999), sinon elle disparaissait
POIDS_GROS = 4                                # poids de ses pixels dans le choix des couleurs (peu nombreux)
# DEVANT=1 (TITRE2D.BIN, T2_DEVANT de ecrans.inl) : le gros dirigeable devant les nuages, dans les plans 2-3 comme le
# logo (fixe), ses 3 bleus dans les places 4, 8, 12 de ses lignes (nuages 0 : jamais affichees par eux) ; il ne compte
# plus dans le choix des couleurs des nuages ; pas d'objet derriere les nuages (0). Bloc en plus a la fin : y, h, premier
# groupe, groupes, puis par ligne et par groupe : plan 2, plan 3.
DEVANT = os.environ.get("DEVANT") == "1"


def trio_de(poids, dominante=False):
    """3 couleurs pour des pixels {couleur: nombre} (meme critere que le mur : erreur avec tramage entre proches)."""
    if len(poids) <= 3:
        t = sorted(poids)
        return t + [t[-1]] * (3 - len(t))
    return choisir_trio(poids, max(poids, key=poids.get) if dominante else None)


def lire_logo(chemin, pal_ciel):
    """TITREL.BIN -> (ng, h, x, y, image [h][16 ng] couleurs $0RGB, -1 transparent)."""
    d = open(chemin, "rb").read()
    ng, h, x, y0, _ = struct.unpack(">5H", d[:10])
    lp = [[de_ste(v) for v in struct.unpack(">8H", d[10 + 16 * y:26 + 16 * y])] for y in range(BANDE)]
    o = 10 + 16 * BANDE
    img = -np.ones((h, 16 * ng), np.int32)
    for ly in range(h):
        for g in range(ng):
            m, *p = struct.unpack(">5H", d[o:o + 10])
            o += 10
            for k in range(16):
                bit = 0x8000 >> k
                if m & bit:
                    i = sum(1 << q for q in range(4) if p[q] & bit)
                    y = y0 + ly
                    img[ly, 16 * g + k] = lp[y][i - 8] if i >= 8 else pal_ciel[y][i]
    return ng, h, x, y0, img


def lire_objets_ciel(chemin):
    """lune et gros dirigeable de TITREL.BIN (apres le logo et le grand arbre) : [(x, y, image [h][w] $0RGB, -1)]."""
    d = open(chemin, "rb").read()
    ng, h = struct.unpack(">2H", d[:4])
    o = 10 + 16 * BANDE + 10 * ng * h
    w, ha = struct.unpack(">2H", d[o:o + 4])
    o += 12 + ha * (w + 2) * 2 + ha * w * 8
    n = struct.unpack(">H", d[o:o + 2])[0]
    o += 2
    res = []
    for i in range(n):
        W, H, X, Y = struct.unpack(">4H", d[o:o + 8])
        o += 8
        m = np.array(struct.unpack(f">{W * H}H", d[o:o + 2 * W * H])).reshape(H, W)
        o += 2 * W * H
        res.append((X if i == 0 else GROS_X, Y, np.where(m & 0x8000, m & 0xFFF, -1)))
    return res


def construire(donnees):
    pal_ciel = lire_pal(os.path.join(donnees, "PLAINM8.BIN"))
    fond, _, _, _ = mp.charger()
    y0_, y1_ = mp.HORIZON_BLEU                  # (comme le jeu : le trait de l'horizon dans le bleu du ciel)
    fond[y0_:y1_][fond[y0_:y1_] == 0x778] = 0x678
    ng, h, lx, ly0, logo = lire_logo(os.path.join(donnees, "TITREL.BIN"), pal_ciel)
    # ciel : 3 couleurs par bande, trame
    ciel = np.zeros((BANDE, 320), np.uint8)
    trios, bleus = {}, {}
    objets = lire_objets_ciel(os.path.join(donnees, "TITREL.BIN"))
    for y0, y1 in ZONES_CIEL:
        poids = {}
        for y in range(y0, y1):
            for c, n in zip(*np.unique(fond[y], return_counts=True)):
                poids[int(c)] = poids.get(int(c), 0) + int(n)
        bleu = max(poids, key=poids.get)
        for i, (ox, oy, im) in enumerate(objets):
            for y in range(max(y0, oy), min(y1, oy + im.shape[0])):
                for c, n in zip(*np.unique(im[y - oy][im[y - oy] >= 0], return_counts=True)):
                    poids[int(c)] = poids.get(int(c), 0) + int(n) * ((0 if DEVANT else POIDS_GROS) if i else 1)
        trio = choisir_trio(poids, bleu)            # (le bleu du ciel garde : sinon une bande changeait de bleu)
        print(f"ciel {y0}-{y1 - 1} : {' '.join(f'{c:03x}' for c in trio)} (original : "
              + " ".join(f"{c:03x}:{n}" for c, n in sorted(poids.items(), key=lambda kv: -kv[1])) + ")")
        cache = {}
        for y in range(y0, y1):
            trios[y] = trio
            bleus[y] = 1 + trio.index(bleu)
            for x in range(320):
                c = int(fond[y, x])
                k = (c, y % 4, x % 4)
                if k not in cache:
                    cache[k] = tramer(c, trio, y, x)
                ciel[y, x] = cache[k]
    # logo : 3 couleurs
    poids = {}
    for c, n in zip(*np.unique(logo[logo >= 0], return_counts=True)):
        poids[int(c)] = int(n)
    tl = trio_de(poids)
    print("logo : " + " ".join(f"{c:03x}" for c in tl) + " (avant : "
          + " ".join(f"{c:03x}:{n}" for c, n in sorted(poids.items(), key=lambda kv: -kv[1])) + ")")
    l2 = np.zeros(logo.shape, np.uint8)
    for yy in range(h):
        for xx in range(logo.shape[1]):
            if logo[yy, xx] >= 0:
                l2[yy, xx] = tramer(int(logo[yy, xx]), tl, ly0 + yy, lx + xx)
    # palettes
    pals = np.zeros((BANDE, 16), np.int32)
    for y in range(BANDE):
        for g in range(1, 4):
            pals[y, g] = trios[y][g - 1]
        for w in range(1, 4):
            pals[y, 4 * w:4 * w + 4] = tl[w - 1]
    if DEVANT:
        gx, gy, gim = objets[1]
        gcoul = sorted({int(c) for c in gim[gim >= 0].flat})
        assert len(gcoul) <= 3, gcoul
        for y in range(gy, gy + gim.shape[0]):
            for w, c in enumerate(gcoul):
                pals[y, 4 * (w + 1)] = c
    poids16 = (1 << np.arange(15, -1, -1)).astype(np.int64)

    def deux_plans(px):
        px = px.astype(np.int64)
        return struct.pack(">2H", int((px & 1) @ poids16), int(((px >> 1) & 1) @ poids16))
    out = struct.pack(">4H", ng, h, lx, ly0)
    out += b"".join(struct.pack(">16H", *[mp.ste(int(c)) for c in p]) for p in pals)
    for y in range(BANDE):
        for j in range(40):
            out += deux_plans(ciel[y, (16 * j + np.arange(16)) % 320])
    for yy in range(h):
        for g in range(ng):
            out += deux_plans(l2[yy, 16 * g:16 * g + 16])
    # lune et dirigeable : derriere les nuages (seulement sur le bleu du ciel : valeur `bleu` de la ligne), tramés dans
    # les 3 couleurs de leurs lignes ; par ligne : n groupes non vides, e0, e1 (bits de la valeur du bleu en masques),
    # puis par groupe : octet dans la ligne, masque, plan 0, plan 1
    out += struct.pack(">H", 0 if DEVANT else len(objets))   # (DEVANT : pas d'objet derriere les nuages)
    vues = []
    for i, (ox, oy, im) in enumerate([] if DEVANT else objets):
        hh, ww = im.shape
        tmax = LUNE_TRAME if i == 0 else None
        out += struct.pack(">2H", oy, hh)
        v = np.zeros(im.shape, np.uint8)
        for yy in range(hh):
            y = oy + yy
            vb = bleus[y]
            groupes = []
            for g in range(20):
                px = np.full(16, -1)
                for k in range(16):
                    xx = 16 * g + k - ox
                    if 0 <= xx < ww:
                        px[k] = im[yy, xx]
                if (px < 0).all():
                    continue
                vals = np.array([tramer(int(c), trios[y], y, 16 * g + k, tmax) if c >= 0 else 0 for k, c in enumerate(px)])
                for k in range(16):
                    if 0 <= 16 * g + k - ox < ww:
                        v[yy, 16 * g + k - ox] = vals[k]
                m = int((px >= 0).astype(np.int64) @ poids16)
                groupes.append(struct.pack(">H", 8 * g) + struct.pack(">H", m) + deux_plans(vals))
            out += struct.pack(">3H", len(groupes), 0xFFFF if vb & 1 else 0, 0xFFFF if vb & 2 else 0) + b"".join(groupes)
        vues.append((ox, oy, v))
    if DEVANT:
        gx, gy, gim = objets[1]
        hh, ww = gim.shape
        g0, gn = gx // 16, (gx % 16 + ww + 15) // 16
        out += struct.pack(">4H", gy, hh, g0, gn)
        for yy in range(hh):
            for g in range(gn):
                px = np.full(16, -1)
                for k in range(16):
                    xx = 16 * (g0 + g) + k - gx
                    if 0 <= xx < ww:
                        px[k] = gim[yy, xx]
                w = np.array([1 + gcoul.index(int(c)) if c >= 0 else 0 for c in px], np.int64)
                out += deux_plans(w)                # (masque : plan 2 | plan 3, valeurs 1-3)
    return out, (fond, ciel, trios, logo, l2, tl, lx, ly0, bleus, vues)


def apercu(png, fond, ciel, trios, logo, l2, tl, lx, ly0, bleus, vues=()):
    """bandeau fige : avant (ciel d'origine, logo d'avant) a gauche, 2 + 2 plans a droite, agrandi 2 fois."""
    from PIL import Image
    img = np.zeros((BANDE, 650, 3), np.uint8) + 255
    for y in range(BANDE):
        for x in range(320):
            c0 = int(fond[y, x])
            c1 = trios[y][ciel[y, x] - 1]
            if ciel[y, x] == bleus[y]:                         # (bleu : la lune, le dirigeable derriere les nuages)
                for ox, oy, v in vues:
                    if 0 <= y - oy < v.shape[0] and 0 <= x - ox < v.shape[1] and v[y - oy, x - ox]:
                        c1 = trios[y][v[y - oy, x - ox] - 1]
            ly, lxx = y - ly0, x - lx
            if 0 <= ly < logo.shape[0] and 0 <= lxx < logo.shape[1] and logo[ly, lxx] >= 0:
                c0 = int(logo[ly, lxx])
                c1 = tl[l2[ly, lxx] - 1]
            img[y, x] = rgb(c0) * 17
            img[y, 330 + x] = rgb(c1) * 17
    Image.fromarray(img).resize((1300, 2 * BANDE), Image.NEAREST).save(png)
    print(png)


if __name__ == "__main__":
    a = sys.argv[1:] + ["build/data", "build/data/TITRE2D.BIN" if DEVANT else "build/data/TITRE2P.BIN"][len(sys.argv) - 1:]
    data, (fond, ciel, trios, logo, l2, tl, lx, ly0, bleus, vues) = construire(a[0])
    open(a[1], "wb").write(data)
    print(f"{a[1]} : {len(data)} octets")
    if len(a) > 2:
        apercu(a[2], fond, ciel, trios, logo, l2, tl, lx, ly0, bleus, vues)
