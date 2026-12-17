"""Essai : mur et herbe des lignes 175-199 en 2 + 2 plans (idee du 2026-11-26, d'apres une autre adaptation STE).

Herbe (fond) dans les plans 0-1 (valeurs 1-3, 0 jamais utilise : la couleur 0 est aussi la bordure), mur dans les
plans 2-3 (valeurs 1-3, 0 = transparent). Palette d'une ligne : place g = herbe g, places 4 w + g = mur w (priorite du
mur par la palette, comme les 5 + 3 plans de beast-falcon). Le mur n'est plus compose sur l'herbe : ses plans 2-3 sont
ecrits une fois par colonne qui entre dans le ruban, l'herbe recopiee dans les plans 0-1 a chaque image (plaine.cpp,
MUR2P).

Couleurs : herbe, 3 au plus par zone de lignes (les autres : la plus proche) ; mur, 3 couleurs pour toutes les lignes
(7 dans l'original : choisies pour l'erreur la plus faible, tramage ordonne 4 x 4 entre deux d'entre elles, trame
fixe au motif du mur : elle defile avec lui).

Entree : build/data/PLAINM8.BIN (palette des lignes : places 1-8 de l'herbe), mur de l'original (make_plaine.py).
Sortie MUR2P.BIN (gros-boutiste) :
  LUT [25 lignes 175-199][16] octets : place de l'herbe dans PLAINM8 -> valeur 1-3 (plans 0-1) ;
  PAL [25][16] mots STE ;
  P23 [21 lignes 179-199][20 groupes du motif] mots longs : plans 2-3 du mur (plan 2, plan 3) ;
  PALPF [25][16] mots STE : PAL pour la zone 10 (couleurs de PALPF de PLAINM8.BIN, aux memes places).
Usage : python tools-py/make_mur2p.py [build/data/PLAINM8.BIN [sortie.bin [apercu.png]]]
"""
import itertools
import os
import struct
import sys

import numpy as np

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import make_plaine as mp  # noqa: E402

Y0 = mp.AP_H                                  # 175 : herbe basse
ZONES_HERBE = [(175, 179), (179, 184), (184, 189), (189, 200)]
BAYER = np.array([[0, 8, 2, 10], [12, 4, 14, 6], [3, 11, 1, 9], [15, 7, 13, 5]]) / 16 + 1 / 32


def rgb(c):
    return np.array([(c >> 8) & 15, (c >> 4) & 15, c & 15], float)


def de_ste(w):
    """mot STE -> $0RGB 4 bits (inverse de make_plaine.ste)."""
    return ((w & 0x777) << 1) | ((w & 0x888) >> 3)


def lire_pal(chemin, bloc=5):
    """palette des lignes d'un fichier de la plaine : bloc PAL (5), ou PALPF (9, zone 10)."""
    d = open(chemin, "rb").read()
    off = struct.unpack(">L", d[4 * bloc:4 * bloc + 4])[0]
    return [[de_ste(v) for v in struct.unpack(">16H", d[off + 32 * y:off + 32 * y + 32])] for y in range(mp.H)]


def proche(c, choix):
    return min(choix, key=lambda k: ((rgb(c) - rgb(k)) ** 2).sum())


def melange(c, a, b):
    """meilleur melange de a et b pour c : (erreur, t) avec c ~ a + t (b - a), t dans [0, 1]."""
    va, vb, vc = rgb(a), rgb(b), rgb(c)
    d = vb - va
    n = (d * d).sum()
    t = 0.0 if n == 0 else float(np.clip(((vc - va) * d).sum() / n, 0, 1))
    return (((va + t * d - vc) ** 2).sum(), t)


TRAME_MAX = int(os.environ.get("TRAME_MAX", "2"))  # tramage seulement entre couleurs a au plus n crans par composante


def tramable(a, b, tmax=None):
    return np.abs(rgb(a) - rgb(b)).max() <= (TRAME_MAX if tmax is None else tmax)


def choix(c, trio, tmax=None, exacte=False):
    """Tramage d'un pixel de couleur c entre deux des 3 couleurs : (va, vb, k), valeurs 1-3 ; le pixel en (y, x) vaut vb
    si BAYER4[y % 4][x % 4] < k, sinon va (k de 0 a 16). exacte : une couleur du trio n'est pas tramee (make_arbre2p).
    (La recette d'INSTALL.PRG transmet ces decisions au STE : tools-py/recette_ste.py, op trame.)"""
    if exacte and c in trio:
        v = 1 + trio.index(c)
        return v, v, 0
    e, a, b, t = min((melange(c, a, b)[0], a, b, melange(c, a, b)[1]) for a in trio for b in trio
                     if tramable(a, b, tmax))
    return 1 + trio.index(a), 1 + trio.index(b), sum(1 for B in range(16) if 32 * t > 2 * B + 1)


BAYER4 = [[0, 8, 2, 10], [12, 4, 14, 6], [3, 11, 1, 9], [15, 7, 13, 5]]  # (BAYER = BAYER4 / 16 + 1 / 32)


def tramer(c, trio, y, x, tmax=None, exacte=False):
    """valeur 1-3 du pixel de couleur c en (y, x)."""
    va, vb, k = choix(c, trio, tmax, exacte)
    return vb if BAYER4[y % 4][x % 4] < k else va


def couleurs_mur(mur, mur_pal):
    """3 couleurs pour tout le mur : erreur ponderee la plus faible, chaque couleur rendue par le meilleur melange de
    deux des trois (ou une seule)."""
    poids = {}
    for y in range(mp.MUR_H):
        for i, n in zip(*np.unique(mur[y], return_counts=True)):
            if i:
                c = mur_pal[y][i]
                poids[c] = poids.get(c, 0) + int(n)
    return choisir_trio(poids), poids


def choisir_trio(poids, fixe=None, seules=False):
    """3 couleurs pour des pixels {couleur $0RGB: nombre} : candidates = les couleurs et les moyennes de deux d'entre
    elles (seules : les couleurs seulement) ; erreur ponderee avec le meilleur melange tramable. fixe : couleur imposee
    (le bleu du ciel)."""
    orig = sorted(poids)
    cand = set(orig)
    for a, b in itertools.combinations(orig, 2 if not seules else 99):
        cand.add(int(sum(((((a >> s) & 15) + ((b >> s) & 15)) // 2) << s for s in (0, 4, 8))))
    meilleur = None
    for trio in itertools.combinations(sorted(cand), 3):
        if fixe is not None and fixe not in trio:
            continue
        e = sum(n * min(melange(c, a, b)[0] for a in trio for b in trio if tramable(a, b)) for c, n in poids.items())
        if meilleur is None or e < meilleur[0]:
            meilleur = (e, trio)
    return list(meilleur[1])


def construire(plainm8):
    pal = lire_pal(plainm8)
    fond, _, _, _ = mp.charger()
    mur, mur_pal = mp.charger_mur()
    # herbe : 3 couleurs par zone
    lut = np.zeros((mp.H - Y0, 16), np.uint8)
    herbe = {}
    for z0, z1 in ZONES_HERBE:
        n = {}
        for y in range(z0, z1):
            for c, k in zip(*np.unique(fond[y], return_counts=True)):
                n[int(c)] = n.get(int(c), 0) + int(k)
        trois = sorted(n, key=lambda c: -n[c])[:3]
        while len(trois) < 3:
            trois.append(trois[-1])
        for y in range(z0, z1):
            herbe[y] = trois
            for k in range(1, 9):
                if pal[y][k] in n:
                    lut[y - Y0, k] = 1 + trois.index(proche(pal[y][k], trois))
        perdues = {c: proche(c, trois) for c in n if c not in trois}
        print(f"herbe {z0}-{z1 - 1} : {' '.join(f'{c:03x}' for c in trois)}"
              + (f" (fusionnees : {' '.join(f'{a:03x}->{b:03x}' for a, b in perdues.items())})" if perdues else ""))
    trio, poids = couleurs_mur(mur, mur_pal)
    print("mur : " + " ".join(f"{c:03x}" for c in trio) + " (original : "
          + " ".join(f"{c:03x}:{n}" for c, n in sorted(poids.items(), key=lambda kv: -kv[1])) + ")")
    # mur tramé : valeur 1-3 par pixel
    m2 = np.zeros((mp.MUR_H, 320), np.uint8)
    for y in range(mp.MUR_H):
        for x in range(320):
            i = mur[y, x]
            if not i:
                continue
            c = mur_pal[y][i]
            m2[y, x] = tramer(c, trio, y, x)
    # palettes
    pals = np.zeros((mp.H - Y0, 16), np.int32)
    for y in range(Y0, mp.H):
        for g in range(4):
            pals[y - Y0, g] = 0 if g == 0 else herbe[y][g - 1]
            for w in range(1, 4):
                pals[y - Y0, 4 * w + g] = trio[w - 1]
    # plans 2-3 du mur, par groupe du motif
    p23 = bytearray()
    for y in range(mp.MUR_H):
        for j in range(20):
            px = m2[y, 16 * j:16 * j + 16].astype(np.uint16)
            poids16 = (1 << np.arange(15, -1, -1)).astype(np.uint16)
            p23 += struct.pack(">2H", int((px & 1) @ poids16), int(((px >> 1) & 1) @ poids16))
    # zone 10 (palette PALPF : chaque couleur de la zone 0 a la sienne, place par place) : memes places, ses couleurs
    palpf = lire_pal(plainm8, 9)

    def en_zone10(y, c):
        for yy in [y] + list(range(Y0, mp.H)):
            for k in range(1, 16):
                if pal[yy][k] == c:
                    return palpf[yy][k]
        return c
    pals10 = np.array([[0] + [en_zone10(y, int(c)) for c in pals[y - Y0][1:]] for y in range(Y0, mp.H)])
    data = bytes(lut) + b"".join(struct.pack(">16H", *[mp.ste(int(c)) for c in p]) for p in pals) + bytes(p23)
    data += b"".join(struct.pack(">16H", *[mp.ste(int(c)) for c in p]) for p in pals10)
    print("zone 10 : herbe " + " / ".join(" ".join(f"{c:03x}" for c in pals10[y - Y0][1:4]) for y in (175, 179, 184, 189))
          + ", mur " + " ".join(f"{c:03x}" for c in pals10[4][4:16:4]))
    return data, (fond, herbe, trio, m2, mur)


def apercu(png, fond, herbe, trio, m2, mur, mur_pal_orig):
    """Lignes 175-199 : original (en haut), 2 + 2 plans (en bas), agrandies 3 fois (motif du mur sur l'herbe, x 0-319)."""
    from PIL import Image
    h = mp.H - Y0
    img = np.zeros((2 * h + 2, 320, 3), np.uint8)
    for y in range(Y0, mp.H):
        for x in range(320):
            c0 = int(fond[y, x])
            c1 = proche(c0, herbe[y])
            if y >= mp.MUR_Y and mur[y - mp.MUR_Y, x]:
                c0 = mur_pal_orig[y - mp.MUR_Y][mur[y - mp.MUR_Y, x]]
                c1 = trio[m2[y - mp.MUR_Y, x] - 1]
            img[y - Y0, x] = rgb(c0) * 17
            img[h + 2 + y - Y0, x] = rgb(c1) * 17
    Image.fromarray(img).resize((960, (2 * h + 2) * 3), Image.NEAREST).save(png)
    print(png)


if __name__ == "__main__":
    a = sys.argv[1:] + ["build/data/PLAINM8.BIN", "build/data/MUR2P.BIN"][len(sys.argv) - 1:]
    data, (fond, herbe, trio, m2, mur) = construire(a[0])
    open(a[1], "wb").write(data)
    print(f"{a[1]} : {len(data)} octets")
    if len(a) > 2:
        apercu(a[2], fond, herbe, trio, m2, mur, mp.charger_mur()[1])
