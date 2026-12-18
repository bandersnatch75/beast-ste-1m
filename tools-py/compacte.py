#!/usr/bin/env python3
"""Fichier de donnees du jeu -> version compressee pour le disque (docs/fichiers-ste.md).

Les versions decalees 1-15 du fond (bloc FOND de make_plaine.py / make_souter.py) sont mises a zero : le jeu les
recalcule au chargement depuis la version 0 (src/lzm.s, fond_versions : version s, groupe j, plan p =
(w[j] << s) | (w[j + 1] >> (16 - s)), w[40] = w[0]) ; ce calcul est verifie ici sur les donnees d'origine. Puis
compression par lzm (tools-c/lzm.c, qui verifie la decompression sur place), lue par lire_fichier
(src/fichier.h).

Usage : compacte.py plaine|plaine4|plaine1m|objets1m|souter|brut entree sortie
  plaine1m : version 1 Mo (plaine.cpp -DPLAINE_1M) : FOND = la version 0 seule ([ligne 200][groupe 40]), CODE et CTAB
    vides, un bloc de plus a la fin : les lignes 175-199 (herbe), version 0, 42 groupes par ligne (decalee par le
    Blitter a chaque image : herbe_blit) ;
  objets1m : OBJETS.BIN pour la version 1 Mo (plaine.cpp -DPLAINE_1M) : les images retournees du heros et de ses
    extensions (OB_HEROS + OB_HEROS_NB..., OB_EXT + OB_EXT_NB...) gardent leur entree (w, h, dx, dy) mais plus leurs
    donnees (retournees au dessin : heros_retourne) ; les images des creatures et ennemis d'une seule zone
    (build/data/objets_zones.bin) sont dans une region commune aux deux zones, apres les autres : celles de la zone 0 y
    sont, OBJZ0.BIN et OBJZ4.BIN (a cote de la sortie : decalage de la region, puis son contenu) la remplissent au
    passage de zone ; une seule variante de couleur par image (celle de la zone de palette 2, lignes 97-169 : les
    montagnes), sauf le heros et ses extensions (quatre : sa tete monte dans la zone 1 au saut) ; objets1m4 : toutes
    les variantes (OBJ1M4.BIN, OBJW0.BIN, OBJW4.BIN : plaine.cpp -DQUATRE_VARIANTES, comparaisons a la version 4 Mo) ;
  plaine4 : comme plaine, fond reduit a 4 versions (decalages 0, 4, 8, 12 : [ligne 200][version 4][groupe 40]) ; essai
    de la version 1 Mo (plaine.cpp -DFOND_V=4) ;
  plaine : fond = bloc 0, [ligne 200][version 16][groupe 40] ;
  souter : fond = bloc 7 (SOUTERR6.BIN, CHATEAU.BIN, JETPACK.BIN), 25 lignes de marge, [version 16][ligne 184][groupe 40] ;
  brut : compression seule.
"""
import os
import re
import struct
import subprocess
import sys
import tempfile

import numpy as np

LZM = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "build", "lzm")


def donnee(nom):
    """Fichier fait par les generateurs : a cote de l'entree (build/data, ou les donnees du convertisseur du joueur),
    sinon dans build/data du depot."""
    p = os.path.join(ENTREE_DIR, nom)
    return p if os.path.exists(p) else os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "build", "data", nom)


def lzm_fichier(contenu):
    """Contenu -> fichier lzm (en-tete "LZM1" compris) : l'outil build/lzm (tools-c/lzm.c), ou dans le convertisseur du
    joueur (sans compilateur) tools-py/lzm.py, au meme resultat ; les deux verifient la decompression sur place."""
    if not os.path.exists(LZM):
        import lzm
        return lzm.compresser(contenu)
    with tempfile.NamedTemporaryFile(delete=False) as t:
        t.write(contenu)
    sortie_t = t.name + ".lzm"
    try:
        subprocess.run([LZM, t.name, sortie_t], check=True, stdout=subprocess.DEVNULL)
        return open(sortie_t, "rb").read()
    finally:
        os.unlink(t.name)
        if os.path.exists(sortie_t):
            os.unlink(sortie_t)
NG = 40                     # groupes par ligne d'une version
LIGNE = NG * 8              # octets


def fond_geometrie(genre, d):
    """-> (debut de la version 0, lignes, pas d'une ligne, pas d'une version)."""
    n = struct.unpack(">L", d[:4])[0] // 4
    offs = list(struct.unpack(f">{n}L", d[:4 * n])) + [len(d)]
    if genre == "plaine":
        lignes = 200
        geo = offs[0], lignes, 16 * LIGNE, LIGNE
        assert offs[1] - offs[0] == lignes * 16 * LIGNE, "bloc FOND de la plaine"
    else:
        pad, lignes = 25, 184
        geo = offs[7] + pad * LIGNE, lignes, LIGNE, lignes * LIGNE
        assert offs[8] - offs[7] >= (2 * pad + 16 * lignes) * LIGNE, "bloc FOND du souterrain"
    return geo


def versions(v0):
    """v0 : mots [ligne, groupe 40, plan 4] -> [version 16, ligne, groupe, plan] (calcul de fond_versions)."""
    w = v0.astype(np.uint32)
    suiv = np.roll(w, -1, axis=1)
    res = [v0]
    for s in range(1, 16):
        res.append((((w << s) | (suiv >> (16 - s))) & 0xffff).astype(np.uint16))
    return np.stack(res)


def compacter(genre, d):
    d = bytearray(d)
    debut, lignes, pas_l, pas_v = fond_geometrie(genre, d)
    mots = np.frombuffer(bytes(d), ">u2")

    def vue(v):  # mots de la version v : [ligne, groupe, plan]
        idx = (debut + v * pas_v) // 2 + (np.arange(lignes)[:, None] * pas_l // 2 + np.arange(NG * 4)[None, :])
        return idx

    v0 = mots[vue(0)].reshape(lignes, NG, 4)
    calc = versions(v0)
    for v in range(1, 16):
        orig = mots[vue(v)].reshape(lignes, NG, 4)
        assert np.array_equal(orig, calc[v]), f"version {v} du fond : le calcul ne retrouve pas les donnees"
    z = np.frombuffer(bytes(d), np.uint8).copy()
    for v in range(1, 16):
        i = vue(v)
        z[(2 * i).ravel()] = 0
        z[(2 * i + 1).ravel()] = 0
    return bytes(z)


def reduire(d, nv):
    """Fichier de la plaine compacte (versions 1-15 a zero) -> bloc FOND de nv versions (la version 0, le reste a zero :
    fond_versions_pas les calcule), offsets des blocs suivants recalcules."""
    n = struct.unpack(">L", d[:4])[0] // 4
    offs = list(struct.unpack(f">{n}L", d[:4 * n])) + [len(d)]
    lignes = 200
    v0 = np.frombuffer(d[offs[0]:offs[1]], np.uint8).reshape(lignes, 16, LIGNE)[:, 0]
    fond = np.zeros((lignes, nv, LIGNE), np.uint8)
    fond[:, 0] = v0
    blocs = [fond.tobytes()] + [d[offs[k]:offs[k + 1]] for k in range(1, n)]
    off, res = 4 * n, []
    for b in blocs:
        res.append(off)
        off += len(b)                    # (blocs deja arrondis a 4 octets)
    return struct.pack(f">{n}L", *res) + b"".join(blocs)


FOND_Y0 = 22                             # plaine1m : premiere ligne du fond gardee (BANDEAU, plaine.cpp)


def herbe2p(v, lut):
    """lignes 175-199 du fond (plans ST, [25][groupes][4 mots]) -> place -> valeur 1-3 (plans 0-1), plans 2-3 a zero."""
    r = np.zeros_like(v)
    for y in range(v.shape[0]):
        for b in range(16):
            place = sum((((v[y, :, p] >> b) & 1).astype(np.uint16) << p) for p in range(4))
            val = lut[y][place].astype(np.uint16)
            for p in range(2):
                r[y, :, p] |= ((val >> p) & 1) << b
    return r


def arbres2p(blocs, pp, finale=False):
    """(essai PP2P, docs/version-1mo.md) plaine1m avec MUR2P -> tous les arbres en 2 + 2 plans avec la vraie parallaxe.
    pp : PP2P.BIN (make_pp2p.py). Fond des lignes 22-174 en plans 0-1 (FOND : 4 plans, pour l'affichage direct ;
    bloc de plus : plans 0-1 seuls, 42 groupes par ligne, pour la recopie du Blitter), palette de ces lignes ; carte :
    tuiles renumerotees, colonnes 474 et suivantes (zone 10) vides (finale : PLFIN2P.BIN, colonnes 461 et
    suivantes seules, palette de la zone 10) ; TTYPES : [tuile] (decalage de la demi-tuile du groupe
    0, du groupe 1) dans TDATA ; TDATA : demi-tuiles distinctes, [25 lignes] plans 2-3 (un mot long), la premiere vide."""
    COLS = 474
    h = struct.unpack(">12H", pp[:24])
    y0, y1, nt, nc = h[0], h[1], h[2], h[11]
    assert y0 == FOND_Y0 and y1 == 175
    nl = y1 - y0
    o = 24 + 2 * 32 * nl
    fond = np.frombuffer(pp, ">u2", nl * 80, o).reshape(nl, 40, 2)
    carte = np.frombuffer(pp, ">u2", nc * 7, o + 160 * nl).reshape(nc, 7).copy()
    tuiles = np.frombuffer(pp, np.uint8, nt * 200, o + 160 * nl + 14 * nc).reshape(nt, 25, 2, 4)
    if finale:
        carte[:461] = 0
    else:
        carte[COLS:] = 0
    op = 24 + (32 * nl if finale else 0)  # (palettes : la plaine, puis la zone 10)
    f4 = np.zeros((nl, 40, 4), ">u2")
    f4[:, :, :2] = fond
    assert len(blocs[0]) == (200 - y0) * LIGNE
    blocs[0] = f4.tobytes() + blocs[0][nl * LIGNE:]
    blocs[5] = blocs[5][:32 * y0] + pp[op:op + 32 * nl] + blocs[5][32 * y1:]
    demi, data, index, num = {bytes(100): 0}, bytearray(100), [(0, 0)], {0: 0}
    for t in sorted({int(t) for t in carte.flat} - {0}):
        e = []
        for g in range(2):
            b = tuiles[t, :, g].tobytes()
            if b not in demi:
                demi[b] = len(data)
                data += b
            e.append(demi[b])
        num[t] = len(index)
        index.append(tuple(e))
    assert len(index) <= 344, len(index)         # (PL_MUR0 : les tableaux [PL_NTUILES] de plaine.cpp)
    index += [(0, 0)] * (354 - len(index))
    blocs[8] = np.vectorize(num.get)(carte).astype(">u2").tobytes()
    blocs[3] = b"".join(struct.pack(">LL", *e) for e in index)
    blocs[4] = bytes(data)
    f42 = np.concatenate([fond, fond[:, 20:22]], 1).astype(">u2").tobytes()
    blocs.append(struct.pack(">8H", *h[3:9], h[10], 0) + f42)  # (couleurs f des trios A et B, camera du trio B)
    print(f"arbres2p : {len(num)} tuiles, {len(demi)} demi-tuiles ({len(data)} octets), fond {len(f42)} octets")


def plaine1m(d, fond_y0=FOND_Y0, finale=False, mur2p=None, pp2p=None):
    """Fichier de la plaine compacte (versions 1-15 a zero) -> version 1 Mo (voir l'usage). finale : PLFIN1M.BIN, la
    zone 10 (les tuiles de ses colonnes, 461 et suivantes ; sa palette PALPF a la place de PAL)."""
    n = struct.unpack(">L", d[:4])[0] // 4
    offs = list(struct.unpack(f">{n}L", d[:4 * n])) + [len(d)]
    lignes = 200
    f = np.frombuffer(d[offs[0]:offs[1]], np.uint8).reshape(lignes, 16, LIGNE)
    blocs = [d[offs[k]:offs[k + 1]] for k in range(n)]
    blocs[0] = f[fond_y0:, 0].tobytes()   # (lignes 0-21 : sous le bandeau, jamais lues en jeu ; plaine.cpp, FOND_Y0)
    if fond_y0 and not finale and not mur2p:           # (elles le sont sur l'ecran de titre : FONDH1M.BIN, lu avec lui, ecrans.inl)
        with open(os.path.join(SORTIE_DIR, "FONDH1M.BIN"), "wb") as f_:
            f_.write(lzm_flux(f[:fond_y0, 0].tobytes())[0])	# (compresse : 7 -> 2,4 Ko, place sur la disquette 1)
    blocs[6] = b""                       # CODE
    blocs[7] = b""                       # CTAB
    if finale:                           # (zone 10 : sa palette a la place de PAL)
        blocs[5] = blocs[9]
    blocs[9] = b""                       # PALPF (palette de la zone 10 : dans PLFIN1M.BIN seulement)
    # (plaine1mb : fond entier, pour les variantes de mesure sans bandeau)
    # lignes des seules tuiles gardees (SANS_ARBRES = 3 : colonnes 0-99, la foret de gauche ; 436-473, le chateau ;
    # 109-111, le puits, construit en objet), a la place de TTYPES et de TDATA : chaque tuile en deux flux, un par groupe
    # (composer_bord1m, src/compo.s : une colonne de groupes, ligne apres ligne) : 25 entrees, un mot (type x 4 << 8 |
    # taille de l'entree) puis les donnees : vide rien, plein les plans (0-1.l, 2-3.l), melange et fige le masque (un mot)
    # puis les plans ; flux identiques partages. TTYPES -> l'index : [tuile] (decalage du flux du groupe 0, du groupe 1) dans
    # le bloc des flux, $ffffffff : absente. Les 10 tuiles du mur (composer_mur, a chaque image) gardent le format fixe
    # (REC = 28 octets par ligne : +0 mot (type0 x 4 + type1) x 4, +2 type0 x 4, +3 type1 x 4, +4 groupe 0 : masque.l,
    # plans 0-1.l, 2-3.l ; +16 groupe 1) : un bloc de plus (apres l'herbe)
    ttypes = np.frombuffer(blocs[3], np.uint8)
    nt = len(ttypes) // 50
    ttypes = ttypes.reshape(nt, 25, 2)
    tdata = np.frombuffer(blocs[4], ">u4").reshape(nt, 25, 6)
    carte_r = np.frombuffer(blocs[8], ">u2").reshape(-1, 7)
    gardees = set()
    for c0, c1 in ((461, len(carte_r)),) if finale else ((0, 100), (109, 112), (436, 474)):
        gardees |= {int(t) for t in carte_r[c0:c1].flat}
    gardees -= {0} | set(range(nt - 10, nt))
    idx = np.full((nt, 2), 0xFFFFFFFF, ">u4")
    flux, deja = bytearray(), {}
    for t in sorted(gardees):
        for g in range(2):
            f_ = bytearray()
            for ly in range(25):
                ty = int(ttypes[t, ly, g])
                m, p01, p23 = (int(v) for v in tdata[t, ly, 3 * g:3 * g + 3])
                dn = b"" if ty == 0 else struct.pack(">LL", p01, p23) if ty == 2 else struct.pack(">HLL", m & 0xFFFF, p01, p23)
                f_ += struct.pack(">BB", ty * 4, 2 + len(dn)) + dn
            f_ = bytes(f_)
            if f_ not in deja:
                deja[f_] = len(flux)
                flux += f_
            idx[t, g] = deja[f_]
    murrec = bytearray()
    for t in range(nt - 10, nt):
        for ly in range(25):
            t0, t1 = int(ttypes[t, ly, 0]), int(ttypes[t, ly, 1])
            murrec += struct.pack(">HBB6L", (t0 * 4 + t1) * 4, t0 * 4, t1 * 4, *[int(v) for v in tdata[t, ly]])
    blocs[3] = idx.tobytes()
    blocs[4] = bytes(flux)
    print(f"plaine1m : {len(gardees)} tuiles gardees sur {nt}, {len(deja)} flux distincts sur {2 * len(gardees)} "
          f"({len(flux)} octets ; mur {len(murrec)})")
    h = f[175:, 0].reshape(25, 40, 8)    # herbe (lignes 175-199) : la version 0, 42 groupes par ligne (le motif de 20
    blocs.append(np.concatenate([h, h[:, 20:22]], 1).tobytes())  # groupes repete : lecture d'avance du Blitter)
    blocs.append(bytes(murrec))
    if mur2p:                            # (essai MUR2P : herbe et mur en 2 + 2 plans, make_mur2p.py)
        lut = np.frombuffer(mur2p[:400], np.uint8).reshape(25, 16)
        pals, p23, pals10 = mur2p[400:1200], mur2p[1200:2880], mur2p[2880:3680]
        v = f[175:, 0].reshape(25, 40, 8).copy().view(">u2").astype(np.uint16)
        v2 = herbe2p(v, lut)
        blocs[0] = blocs[0][:-25 * LIGNE] + v2.astype(">u2").tobytes()
        blocs[5] = blocs[5][:175 * 32] + (pals10 if finale else pals) + blocs[5][200 * 32:]
        blocs[-2] = np.concatenate([v2, v2[:, 20:22]], 1)[:, :, :2].astype(">u2").tobytes()  # (plans 0-1 seuls)
        blocs[-1] = p23                  # plans 2-3 du mur : [21 lignes][20 groupes] mots longs
    if pp2p:
        arbres2p(blocs, pp2p, finale)
    n2 = len(blocs)
    off, res = 4 * n2, []
    for b in blocs:
        res.append(off)
        off += (len(b) + 3) & ~3
    return struct.pack(f">{n2}L", *res) + b"".join(b + bytes(((len(b) + 3) & ~3) - len(b)) for b in blocs)


def lzm_flux(contenu):
    """Contenu -> flux lzm (outil build/lzm : verifie la decompression sur place) : (flux, place pour le
    decompresser sur place : max(taille, ecart + flux))."""
    c = lzm_fichier(contenu)
    assert c[:4] == b"LZM1"
    n_, ecart = struct.unpack(">LL", c[4:12])
    assert n_ == len(contenu)
    return c, max(n_, ecart + len(c) - 12)


# --- essai 2 + 2 plans des souterrains (souter.cpp -DSOUT2P, docs/version-1mo.md) : le fond (noir et les 3 bruns, places 0
# et 9-11) dans les plans 0-1, tout le reste dans les places dont les plans 2-3 ne sont pas nuls. Les bits des plans 0-1
# des couleurs 1-7 du premier plan (1 : 01 ; 2-4 : 11 ; 5-7 : 10) sont choisis pour que les tuiles melangees coutent le
# moins de passes du Blitter (3,0 au lieu de 4 en moyenne) et que la liste ecrive ces 7 couleurs en 4 instructions.
S2P_PLACES = [0, 5, 7, 11, 15, 6, 10, 14, 4, 1, 2, 3, 8, 12, 9, 13]      # place du fichier -> place (souter.cpp : s2p_pl)
S2P_NG = 42                              # groupes par ligne du fond (320 px, puis le debut repete), 2 plans
S2P = False


def s2p_mots(b):
    """Mots de 4 plans entrelaces (p0 p1 p2 p3) : places changees par S2P_PLACES."""
    a = np.frombuffer(b, ">u2").reshape(-1, 4)
    bits = np.unpackbits(a.astype(">u2").view(np.uint8).reshape(-1, 4, 2), axis=2)   # [groupe][plan][px]
    v = bits[:, 0] | bits[:, 1] << 1 | bits[:, 2] << 2 | bits[:, 3] << 3
    v = np.array(S2P_PLACES, np.uint8)[v]
    return np.packbits(np.stack([(v >> p) & 1 for p in range(4)], axis=1), axis=2).tobytes()


def s2p_fichier(d):
    """SOUTERR6.BIN avec les places 2 + 2 (tuiles et images ; le fond : s2p_fond)."""
    n = struct.unpack(">L", d[:4])[0] // 4
    offs = list(struct.unpack(f">{n}L", d[:4 * n])) + [len(d)]
    r = bytearray(d)
    for k in (2, 17):                    # TDATA, TDATA2 : masque.l, 4 plans, 0.l
        t = np.frombuffer(d[offs[k]:offs[k + 1]], np.uint8).reshape(-1, 16).copy()
        t[:, 4:12] = np.frombuffer(s2p_mots(t[:, 4:12].tobytes()), np.uint8).reshape(-1, 8)
        r[offs[k]:offs[k + 1]] = t.tobytes()
    img = d[offs[9]:offs[10]]
    nimg = min(struct.unpack(">L", img[16 * i + 4:16 * i + 8])[0] for i in range(8)) // 16
    faits = set()
    for i in range(nimg):
        w, h, op, _ = struct.unpack(">HHLL", img[16 * i:16 * i + 12])
        if op not in faits:
            faits.add(op)
            r[offs[9] + op:offs[9] + op + 8 * w * h] = s2p_mots(img[op:op + 8 * w * h])
    return bytes(r)


def ste_rgb(c):
    return np.array([(((c >> s) & 7) << 1) | ((c >> (s + 3)) & 1) for s in (8, 4, 0)], float)


def s2p_fond(b, pal):
    """Fond en 4 plans (40 groupes par ligne, version 0) -> 2 plans (S2P_NG groupes par ligne). Pixels hors des 4
    couleurs du fond (places 0, 9, 10, 11 du fichier ; pal : 16 couleurs STE du fichier) : la plus proche des 4 (l'arbre :
    les reflets 888, 98 pixels -> le brun le plus clair ; le chateau : 48 pixels rouges ; le jetpack : 1 716 pixels
    clairs, 667 et 600)."""
    a = np.frombuffer(b, ">u2").reshape(-1, 40, 4)
    bits = np.unpackbits(a.astype(">u2").view(np.uint8).reshape(-1, 40, 4, 2), axis=3)   # [ligne][groupe][plan][px]
    v = sum(bits[:, :, p].astype(np.uint8) << p for p in range(4))
    fondc = (0, 9, 10, 11)
    remap = np.zeros(16, np.uint8)
    for c in range(16):
        remap[c] = fondc.index(c) if c in fondc else min(range(4), key=lambda k: (
            ((ste_rgb(pal[c]) - ste_rgb(pal[fondc[k]])) ** 2).sum(), k))
    hors = {c: int((v == c).sum()) for c in range(16) if c not in fondc and (v == c).any()}
    print(f"souter2p : pixels du fond hors des 4 couleurs {hors} -> {[int(remap[c]) for c in hors]}")
    w = remap[v]
    pl = np.packbits(np.stack([(w >> p) & 1 for p in range(2)], axis=2), axis=3).reshape(-1, 40, 2, 2)
    a2 = pl.view(">u2").reshape(-1, 40, 2)
    return np.concatenate([a2, a2[:, :S2P_NG - 40]], axis=1).astype(">u2").tobytes()


def s2p_types(td, lm):
    """[tuile 256][groupe 2] : code, premiere ligne non vide, derniere + 1, 0. Code : 0 vide, 1 plein (25 lignes),
    sinon 2 + p0 + 3 p1, p = ce que les pixels opaques ont dans le plan : 0 zeros, 1 uns, 2 les deux."""
    rang = np.frombuffer(lm, ">u2")
    t = np.frombuffer(td, ">u2").reshape(-1, 25, 2, 6)
    r = bytearray()
    for k in range(256):
        for g in range(2):
            m, pl = t[rang[k], :, g, 0], t[rang[k], :, g, 2:]
            if (m == 0xFFFF).all():
                r += bytes(4)
            elif not m.any():
                r += bytes([1, 0, 25, 0])
            else:
                li = np.flatnonzero(m != 0xFFFF)
                c = []
                for p in (0, 1):
                    c.append(0 if not pl[:, p].any() else 1 if (pl[:, p] == 0xFFFF - m).all() else 2)
                r += bytes([2 + c[0] + 3 * c[1], li[0], li[-1] + 1, 0])
    return bytes(r)


def souter1m(d):
    """Fichier d'un souterrain (SOUTERR6.BIN, CHATEAU.BIN, JETPACK.BIN) -> version 1 Mo (souter.cpp -DSOUTER_1M) : FOND =
    la version 0 seule (184 lignes ; le miroir et ses marges sont faits au chargement), plus de code compile (blocs
    CODE, CTAB, LMASK, CDEB des deux jeux de tuiles vides : tout est compose par souter_tous)."""
    n = struct.unpack(">L", d[:4])[0] // 4
    offs = list(struct.unpack(f">{n}L", d[:4 * n])) + [len(d)]
    blocs = [d[offs[k]:offs[k + 1]] for k in range(n)]
    debut, lignes, pas_l, _ = fond_geometrie("souter", d)
    blocs[7] = d[debut:debut + lignes * LIGNE]
    if S2P:
        blocs[7] = s2p_fond(blocs[7], struct.unpack(">16H", d[offs[8]:offs[8] + 32]))   # (PAL : bande 0)
    for k in (3, 4, 5, 6, 18, 19, 20, 21):  # CODE, CTAB, LMASK, CDEB ; CODE2... (build/data/souter.h)
        blocs[k] = b""
    # lignes des tuiles : celles de la carte et celles que la logique y ecrit (animees $4d-$4f, $58-$5a ; statue $80-$89 ;
    # boss du jetpack $d2-$d9), 12 octets par groupe et par ligne (masque.l, plans 0-1.l, 2-3.l : le remplissage de 4
    # octets retire) : [rang][ligne 25][groupe 2] ; a la place de LMASK, le rang de chaque tuile (mots ; une tuile
    # absente : celui de la tuile 0, vide) ; souter_tous12 (src/compo_sout.s)
    extra = set(range(0x4D, 0x50)) | set(range(0x58, 0x5B)) | set(range(0x80, 0x8A)) | set(range(0xD2, 0xDA)) | {0}
    for ct, td, lm in ((0, 2, 5), (15, 17, 20)):
        if offs[td] == offs[td + 1]:
            continue
        gard = sorted(set(d[offs[ct]:offs[ct + 1]]) | extra)
        tdat = np.frombuffer(d[offs[td]:offs[td + 1]], np.uint8).reshape(-1, 25, 2, 16)
        rang = np.full(256, gard.index(0), ">u2")
        for i, t in enumerate(gard):
            rang[t] = i
        blocs[td] = b"".join(tdat[t, :, :, :12].tobytes() for t in gard)
        blocs[lm] = rang.tobytes()
        print(f"souter1m : tuiles gardees {len(gard)} ({len(blocs[td])} octets)")
        if S2P and offs[15] == offs[16]:    # (chateau, jetpack : un jeu de tuiles, pas dans des paquets ; les types 2 + 2 a
            blocs[4] = s2p_types(blocs[td], blocs[lm])   #  la place de CTAB : souter.cpp, gtypes)
    # images retournees du heros, des extensions et des objets en main (memes rangs dans les trois fichiers) : fabriquees
    # au dessin depuis l'image normale (souter.cpp, img_entree) ; leur entree garde w, h, dx, dy, plans = $ffffffff,
    # masque = le rang de l'image normale ; leurs donnees sont retirees du bloc IMG
    img = blocs[9]
    nimg = min(struct.unpack(">L", img[16 * i + 4:16 * i + 8])[0] for i in range(8)) // 16
    ret = {}
    retournees = [(29, 0, 24), (56, 53, 3), (67, 59, 8), (85, 75, 10)]
    zc = os.path.join(ENTREE_DIR, "chateau_zones.bin")
    chateau = offs[15] == offs[16] and os.path.exists(zc)   # (le chateau et le jetpack : un jeu de tuiles)
    if chateau:                          # heros arme (CH_HEROS_A de chateau.h : 29 images, puis 24 retournees)
        cha = int(re.search(r"#define CH_HEROS_A (\d+)", open(os.path.join(ENTREE_DIR, "chateau.h")).read()).group(1))
        retournees.append((cha + 29, cha, 24))
    for a_, b_, nb in retournees:
        for i in range(nb):
            ret[a_ + i] = b_ + i
    rep, morceaux = bytearray(img[:16 * nimg]), {}
    for i in range(nimg):
        w, h, op, om = struct.unpack(">HHLL", img[16 * i:16 * i + 12])
        if i in ret:
            continue
        morceaux[op] = w * h * 8
        morceaux[om] = (w + 2) * h * 2
    data, remap = bytearray(), {}
    for o in sorted(morceaux):
        remap[o] = 16 * nimg + len(data)
        data += img[o:o + morceaux[o]]
    for i in range(nimg):
        w, h, op, om = struct.unpack(">HHLL", img[16 * i:16 * i + 12])
        if i in ret:
            struct.pack_into(">LL", rep, 16 * i + 4, 0xFFFFFFFF, ret[i])
        else:
            struct.pack_into(">LL", rep, 16 * i + 4, remap[op], remap[om])
    print(f"souter1m : images {len(img)} -> {len(rep) + len(data)} octets ({len(ret)} retournees au dessin)")
    blocs[9] = bytes(rep) + bytes(data)
    zf = os.path.join(ENTREE_DIR, "souter_zones.bin")
    if offs[15] != offs[16] and os.path.exists(zf):  # (deux jeux de tuiles : l'arbre et le puits)
        zones = open(zf, "rb").read()
        paquets_zone(blocs, rep, data, [z - 1 if z in (1, 2, 3) else -1 for z in zones],
                     ((1, 2, 5), (16, 17, 20), (16, 17, 20)), "SO2PZ" if S2P else "SOUTZ")
    elif chateau:
        # chateau (CHAT1M) : paquets des zones 5, 6, 7 ; sans les images de l'arbre (zones 1-2) ni du jetpack (8-9) ;
        # jetpack (JET1M) : les images des zones 8-9 restent communes, sans celles de l'arbre ni du chateau
        zones = open(zc, "rb").read()
        if NOM.startswith("CHATEAU"):
            paquet = [z - 5 if z in (5, 6, 7) else -2 if z in (1, 2, 8, 9) else -1 for z in zones]
            paquets_zone(blocs, rep, data, paquet, None, "CH2PZ" if S2P else "CHATZ")
        else:                            # (en vol, ni le heros sans arme, ni ses extensions ou objets en main : les rangs
            coeur = int(re.search(r"#define SO_COEUR (\d+)", open(os.path.join(ENTREE_DIR, "souter.h")).read()).group(1))
            paquet = [-2 if z in (1, 2, 5, 6, 7) or i < coeur else -1 for i, z in enumerate(zones)]   #  avant SO_COEUR)
            paquets_zone(blocs, rep, data, paquet, None, None)
    ordre = [k for k in range(n) if k != 7] + [7]   # (FOND en dernier : rendu au tas apres sa copie, souter.cpp)
    off, res = 4 * n, [0] * n
    for k in ordre:
        res[k] = off
        off += (len(blocs[k]) + 3) & ~3
    print(f"souter1m : {len(d)} -> {off} octets")
    return struct.pack(f">{n}L", *res) + b"".join(blocs[k] + bytes(((len(blocs[k]) + 3) & ~3) - len(blocs[k]))
                                                  for k in ordre)


def paquets_zone(blocs, rep, data, paquet, jeux, prefixe):
    """(souter1m) images par paquet de zone : paquet[i] = k >= 0 (dans le paquet k), -1 (commune), -2 (retiree : jamais
    dessinee dans ce fichier ; son entree garde w, h, dx, dy, ses donnees au debut du repertoire). Arbre et puits (jeux) :
    0 la zone 1 (jeu de tuiles 0), 1 la zone 2, 2 la zone 3 (jeu 1) ; chaque paquet commence par les types (12 800
    octets), rangs (512) et lignes des tuiles de son jeu (jeux : (ttypes, tdata, lmask) de chaque paquet). Chateau : les
    zones 5, 6, 7, sans tuiles. Les paquets vont dans une region a la fin du bloc IMG (vide dans le fichier) ; fichiers
    <prefixe>0.BIN... : decalage de la region (depuis le debut du bloc IMG), puis le flux lzm (decompresse sur place).
    Bloc CODE : decalage et taille de la region, nombre de paquets, tuiles dans les paquets (0/1) ; blocs TTYPES, TDATA,
    LMASK (rangs) des jeux des paquets vides. Sans prefixe : images retirees seulement. souter.cpp : paquet_charger."""
    nimg = len(rep) // 16
    assert len(paquet) == nimg, (len(paquet), nimg)
    morceaux, communs = {}, {}
    for i in range(nimg):
        w, h, op, om = struct.unpack(">HHLL", rep[16 * i:16 * i + 12])
        if op == 0xFFFFFFFF or paquet[i] == -2:
            continue
        for o, t in ((op, w * h * 8), (om, (w + 2) * h * 2)):
            (morceaux.setdefault(paquet[i], {}) if paquet[i] >= 0 else communs)[o] = t
    nouv, remap = bytearray(), {}
    base = 16 * nimg
    for o in sorted(communs):
        remap[o] = base + len(nouv)
        nouv += data[o - base:o - base + communs[o]]
    nouv += bytes((-len(nouv)) % 4)
    region = base + len(nouv)
    contenus, places = [], []
    for k in range(max(paquet) + 1 if prefixe else 0):
        c = bytearray()
        if jeux:
            ty, td, lm = jeux[k]
            assert len(blocs[ty]) == 12800 and len(blocs[lm]) == 512
            c += bytearray(blocs[ty]) + bytearray(blocs[lm])
            if S2P:
                c += s2p_types(blocs[td], blocs[lm])     # (2 048 octets : souter.cpp, gtypes)
            c += blocs[td]
            c += bytes((-len(c)) % 4)
        for o in sorted(morceaux.get(k, {})):
            remap[o] = region + len(c)
            c += data[o - base:o - base + morceaux[k][o]]
        flux, place = lzm_flux(bytes(c))
        contenus.append(flux)
        places.append(place)
        print(f"souter1m : paquet {k} : {len(c)} octets ({len(flux)} compresses)")
    for ty, td, lm in jeux or ():
        for b in (ty, td, lm):
            blocs[b] = b""
    taille = (max(places) + 3) & ~3 if places else 0
    retirees = 0
    for i in range(nimg):
        w, h, op, om = struct.unpack(">HHLL", rep[16 * i:16 * i + 12])
        if op == 0xFFFFFFFF:
            continue
        if paquet[i] == -2:
            struct.pack_into(">LL", rep, 16 * i + 4, 0, 0)
            retirees += 1
        else:
            struct.pack_into(">LL", rep, 16 * i + 4, remap[op], remap[om])
    blocs[9] = bytes(rep) + bytes(nouv) + bytes(taille)
    if prefixe:
        blocs[3] = struct.pack(">LLLL", region, taille, len(contenus), 1 if jeux else 0)
        for k, flux in enumerate(contenus):
            with open(os.path.join(SORTIE_DIR, f"{prefixe}{k}.BIN"), "wb") as f:
                f.write(struct.pack(">L", region) + flux)
    print(f"souter1m : region des paquets {taille} octets (images communes {len(nouv)}, {retirees} retirees)")


def objets1m(d, une=2, prefixe="OBJZ"):
    """OBJETS.BIN -> sans les donnees des images retournees du heros et des extensions (voir l'usage). une : rang de la
    zone de palette dont la variante sert pour toutes les images sauf le heros et ses extensions (None : toutes les
    variantes, objets1m4), prefixe : des fichiers de zone (None : OBJFIN.BIN, la zone 10 : toutes les images en
    memoire, ni region ni fichiers de zone)."""
    cst = {}
    for l in open(donnee("objets.h")):
        p_ = l.split()
        if len(p_) >= 3 and p_[0] == "#define" and p_[2].lstrip("-").isdigit():
            cst[p_[1]] = int(p_[2])
    n = struct.unpack(">L", d[:4])[0] // 4
    offs = list(struct.unpack(f">{n}L", d[:4 * n])) + [len(d)]
    blocs = [bytearray(d[offs[k]:offs[k + 1]]) for k in range(n)]
    rep, data = blocs[0], bytes(blocs[1])
    nb = len(rep) // 28
    sans = set(range(cst["OB_HEROS"] + cst["OB_HEROS_NB"], cst["OB_HEROS"] + 2 * cst["OB_HEROS_NB"]))
    sans |= set(range(cst["OB_EXT"] + cst["OB_EXT_NB"], cst["OB_EXT"] + 2 * cst["OB_EXT_NB"]))
    if prefixe:
        zones = open(donnee("objets_zones.bin"), "rb").read()
        if nb > len(zones):              # (OBJ2P.BIN : sans les images riches de la fin ; bloc LIBRE : seulement les
            nb = len(zones)              #  couleurs de remplacement, [nombre de palettes][palette][3 mots])
            rep = blocs[0] = rep[:28 * nb]
            reps = blocs[9][4 * 6 * 2:]
            blocs[9] = reps[:2 + 6 * struct.unpack(">H", reps[:2])[0]]
        assert len(zones) == nb
    else:
        if n > 9:                        # (OBJF2P.BIN : bloc LIBRE, vide, pas lu en 1 Mo)
            n = 9
            del blocs[n:]
        zones = bytes([255]) * nb
    heros = set(range(cst["OB_HEROS"], cst["OB_HEROS"] + cst["OB_HEROS_NB"]))
    heros |= set(range(cst["OB_EXT"], cst["OB_EXT"] + cst["OB_EXT_NB"]))
    if une is not None:                  # (une variante : celle de la zone une, dans les 4 decalages ; le heros garde
        for i in range(nb):              #  celles des zones 1 (sa tete au sommet d'un saut) et 2 ; la zone 3 (ses pieds,
            ov = struct.unpack(">4L", rep[28 * i + 8:28 * i + 24])   #  lignes 170-174) prend celle de la zone 2 (choix
            if i in heros:                                            #  du proprietaire, 2026-10-17, pour TOS 2.06)
                struct.pack_into(">4L", rep, 28 * i + 8, ov[0], ov[1], ov[2], ov[2])
            else:
                struct.pack_into(">4L", rep, 28 * i + 8, *[ov[une]] * 4)
    morceaux = {255: {}, 0: {}, 4: {}}    # zone -> {debut -> longueur} (plans d'une variante, masque) des images gardees
    for i in range(nb):
        w, h, om = struct.unpack(">HHL", rep[28 * i:28 * i + 8])
        ov = struct.unpack(">4L", rep[28 * i + 8:28 * i + 24])
        if i in sans:
            continue
        m = morceaux[zones[i]]
        m[om] = (w + 2) * h * 2
        for o in ov:
            m[o] = w * h * 8
    nouv, remap = bytearray(), {}
    for o in sorted(morceaux[255]):
        remap[o] = len(nouv)
        nouv += data[o:o + morceaux[255][o]]
    region = len(nouv)
    contenus = {}
    if not prefixe:
        return objets1m_fin(blocs, rep, nouv, remap, sans, n, len(data))
    for z in (0, 4):
        c = bytearray()
        for o in sorted(morceaux[z]):
            remap[o] = region + len(c)
            c += data[o:o + morceaux[z][o]]
        contenus[z] = c
    # fichiers de zone compresses (lzm) ; la region doit tenir la decompression sur place (le flux lu a + ecart)
    comp, taille = {}, 0
    for z in (0, 4):
        comp[z] = lzm_fichier(contenus[z])
        assert comp[z][:4] == b"LZM1"
        n_, ecart = struct.unpack(">LL", comp[z][4:12])
        assert n_ == len(contenus[z])
        taille = max(taille, n_, ecart + len(comp[z]) - 12)
    taille = (taille + 3) & ~3
    nouv += contenus[0] + bytes(taille - len(contenus[0]))
    for z in (0, 4):
        with open(os.path.join(SORTIE_DIR, f"{prefixe}{z}.BIN"), "wb") as f:
            f.write(struct.pack(">L", region) + comp[z])
    print(f"objets1m : region des zones {region} + {taille} octets (zone 0 {len(contenus[0])} -> {len(comp[0])}, "
          f"zone 4 {len(contenus[4])} -> {len(comp[4])})")
    for i in range(nb):
        if i in sans:
            struct.pack_into(">L4L", rep, 28 * i + 4, 0, 0, 0, 0, 0)
            continue
        om = struct.unpack(">L", rep[28 * i + 4:28 * i + 8])[0]
        ov = struct.unpack(">4L", rep[28 * i + 8:28 * i + 24])
        struct.pack_into(">L4L", rep, 28 * i + 4, remap[om], *[remap[o] for o in ov])
    print(f"objets1m : donnees {len(data)} -> {len(nouv)} octets ({len(sans)} images retournees au dessin)")
    blocs[0], blocs[1] = rep, nouv
    off, res = 4 * n, []
    for b in blocs:
        res.append(off)
        off += (len(b) + 3) & ~3
    return struct.pack(f">{n}L", *res) + b"".join(bytes(b) + bytes(((len(b) + 3) & ~3) - len(b)) for b in blocs)


def objets1m_fin(blocs, rep, nouv, remap, sans, n, avant):
    """(objets1m, OBJFIN.BIN) repertoire remis aux nouveaux decalages, sans region."""
    for i in range(len(rep) // 28):
        if i in sans:
            struct.pack_into(">L4L", rep, 28 * i + 4, 0, 0, 0, 0, 0)
            continue
        om = struct.unpack(">L", rep[28 * i + 4:28 * i + 8])[0]
        ov = struct.unpack(">4L", rep[28 * i + 8:28 * i + 24])
        struct.pack_into(">L4L", rep, 28 * i + 4, remap[om], *[remap[o] for o in ov])
    print(f"objets1m : donnees {avant} -> {len(nouv)} octets ({len(sans)} images retournees au dessin)")
    blocs[0], blocs[1] = rep, nouv
    off, res = 4 * n, []
    for b in blocs:
        res.append(off)
        off += (len(b) + 3) & ~3
    return struct.pack(f">{n}L", *res) + b"".join(bytes(b) + bytes(((len(b) + 3) & ~3) - len(b)) for b in blocs)


def main():
    global SORTIE_DIR
    genre, entree, sortie = sys.argv[1:4]
    SORTIE_DIR = os.path.dirname(os.path.abspath(sortie))
    global ENTREE_DIR, NOM
    ENTREE_DIR = os.path.dirname(os.path.abspath(entree))
    NOM = os.path.basename(entree)
    d = open(entree, "rb").read()
    if genre == "objets1m":
        d = objets1m(d)
    elif genre == "objets1mp":           # (PP2P : OBJ2P.BIN, toutes les variantes)
        d = objets1m(d, None, "OBJP")
    elif genre == "objets1m4":
        d = objets1m(d, None, "OBJW")
    elif genre == "objfin1m":            # OBJFIN.BIN (zone 10) -> OBJF1M.BIN ; objfin1m4 : toutes les variantes (comparaisons)
        d = objets1m(d, 2, None)
    elif genre == "objfin1m4":
        d = objets1m(d, None, None)
    elif genre == "souter1m":
        d = souter1m(d)
    elif genre == "souter2p":            # (essai 2 + 2 plans : SOUTR2P.BIN, SO2PZ0-2.BIN)
        global S2P
        S2P = True
        d = souter1m(s2p_fichier(d))
    elif genre == "plaine1m":
        d = plaine1m(compacter("plaine", d))
    elif genre == "plfin1m":
        d = plaine1m(compacter("plaine", d), finale=True)
    elif genre in ("plaine1mp", "plfin1mp"):  # (arbres aussi ; 3e et 4e fichiers : MUR2P.BIN, PP2P.BIN ; plfin : zone 10)
        d = plaine1m(compacter("plaine", d), finale=genre == "plfin1mp", mur2p=open(sys.argv[4], "rb").read(), pp2p=open(sys.argv[5], "rb").read())
    elif genre == "plaine1mb2":
        d = plaine1m(compacter("plaine", d), 0, mur2p=open(sys.argv[4], "rb").read())
    elif genre in ("plaine1m2", "plfin1m2"):  # (essai : herbe et mur en 2 + 2 plans ; 3e fichier : MUR2P.BIN)
        d = plaine1m(compacter("plaine", d), finale=genre == "plfin1m2", mur2p=open(sys.argv[4], "rb").read())
    elif genre == "plaine1mb":
        d = plaine1m(compacter("plaine", d), 0)
    elif genre == "plaine4":
        d = reduire(compacter("plaine", d), 4)
    elif genre != "brut":
        d = compacter(genre, d)
    open(sortie, "wb").write(lzm_fichier(d))
    print(f"{os.path.basename(sortie)} : {len(open(entree, 'rb').read())} -> {os.path.getsize(sortie)} octets")


if __name__ == "__main__":
    main()
