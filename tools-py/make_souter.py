"""Prototype des souterrains (STE) : donnees de l'arbre-maison -> build/data/SOUTER.BIN + souter.h.

Voir docs/souterrains-ste.md. Carte de l'arbre (etat maison3 de beast-falcon : 91 colonnes x 59
rangees, colonne par colonne), tuiles 32x25 en 3 plans (etat maison3 : transformees apres le
chargement), fond 320x184 en 3 plans (fichier $38610).
Couleurs (places de la palette du STE) : 0 noir ; 1-7 premier plan (changent selon la bande et la
position) ; 8-15 fixes : le fond (FOND_PLACES) et, plus tard, le heros.
Blocs de SOUTER.BIN (table d'offsets en tete) :
  CARTE  [colonne][rangee] octets, bordee de COLS_G colonnes de roche avant, COLS_D vides apres
  TTYPES [tuile][ligne 25][groupe 2] : 0 vide, 1 melange, 2 plein, 3 fige (melange d'au plus `seuil` pixels
         transparents : compose une seule fois, en entrant dans la fenetre ; ses trous gardent ce fond-la)
  TDATA  [tuile][ligne 25][groupe 2] : masque.l (1 = fond garde), plans 0-1.l, plans 2-3.l, 0.l (16 octets ;
         groupes pleins et figes : entree dans la fenetre)
  CODE   tuiles compilees : une routine par tuile, entree a chaque ligne (tuile_code)
  CTAB   [variante 3 : paire, groupe 0, groupe 1][tuile][ligne 25] offsets des entrees dans CODE
  LMASK  [variante 3][tuile] u32 : bit ly = la ligne ly a un pixel de tuile
  CDEB   [variante 3][tuile][26] offsets du code de chaque ligne (fin de segment : bra.w ecrit la), puis la sortie
  FOND   PAD lignes vides, [version 16][ligne 184][groupe 40] 4 plans : version s, groupe k = colonnes
         16 k + s a 16 k + s + 15 du fond (repete) ; place des couleurs FOND_PLACES ; PAD lignes vides
  PAL    [bande 3][16] mots STE
  IMG    images (heros, extensions, coeur, chiffres : images_bloc) : repertoire, puis plans et masques
  MORT   animation de la mort (mort_table)
  CREA   creatures de l'arbre (creatures_bloc ; images dans IMG)
  ENB    systeme B de l'arbre (enb_bloc ; images dans IMG)
  APAL   [jeu 6 : V S C R D E][7] couleurs 1-7 du premier plan (STE)
  SAUT   ecarts de y du saut (octets signes ; $32 : atterrissage)
Usage : make_souter.py sortie [seuil | Rseuil] (-> SOUTER.BIN, SOUTER<seuil>.BIN : trous figes, SOUTERR<seuil>.BIN :
trous remplis) | --ref CAMERA Y0 sortie.png [seuil des trous remplis] [image du heros]
"""
import os
import struct
import sys

import numpy as np

sys.path.insert(0, os.path.dirname(__file__))
import make_plaine as mp  # noqa: E402

FALCON = mp.FALCON
from planar import planar_to_indices# noqa: E402
from tiles import tile_indices# noqa: E402

ETAT_ARBRE = "maison3"
RANGEES, COLS = 59, 91
COLS_G, COLS_D = 8, 12                   # colonnes de bordure de la carte (bloc CARTE) a gauche et a droite
NTUILES = 256
FH = 184                                 # lignes du fond (fenetre des souterrains)
BANDEAU = 16                             # lignes 0-15 : bandeau fixe (energie) ; decor en 16-199
NG_SRC = 40
# premier plan a l'arrivee dans l'arbre : table $4238a (les 3 bandes de la copperlist $27620)
PAL_ARRIVEE = 0x4238A
# Places 8-15 (fixes) : le fond et le heros (choix du proprietaire, option 2 de apercu_heros_souter.py) : les bruns
# du fond (couleurs 9-12 de l'original, $305be : 654 543 432 321) rapproches d'un cran de bleu et partages avec les
# gris du heros (545 434 323), puis 4 places du heros ; les 3 couleurs rares du fond (888 555 333 : 98, 178, 245
# pixels) fusionnees dans les plus proches.
# Places 8 et 14 : couleurs de la creature active (choix du proprietaire, apercu_creatures_souter.py), reecrites a
# chaque image : le brun clair du fond (654) est fusionne dans 544, les reflets du heros (ddd) dans 767.
PLACES_FIXES = [0x544, 0x544, 0x433, 0x322, 0x767, 0xA00, 0x767, 0x348]   # places 8-15 (8, 14 : par defaut)
PLACES_DYN = (8, 14)
FOND_COUL = [0x000, 0x654, 0x543, 0x432, 0x321, 0x888, 0x555, 0x333]     # index du fichier -> couleur d'origine


def rgb(c):
    return np.array([(c >> 8) & 15, (c >> 4) & 15, c & 15])


def place_fixe(c):
    """Place (0 ou 8-15) de la couleur fixe la plus proche de c."""
    dispo = [(0, 0)] + [(8 + k, v) for k, v in enumerate(PLACES_FIXES) if 8 + k not in PLACES_DYN]
    return min(dispo, key=lambda kv: int(((rgb(kv[1]) - rgb(c)) ** 2).sum()))[0]


FOND_PLACES = [0] + [place_fixe(c) for c in FOND_COUL[1:]]   # index du fichier -> place
# Heros (beast-falcon tools-py/hero_img.py : 32x52, 16 couleurs) : debout, course (1-6), saut (19), trois quarts (24),
# face (25), echelle (26-30) ; puis les 10 premieres retournees (vers la gauche ; l'echelle ne l'est jamais). Y : ligne de la fenetre du haut de l'image (comme beast-falcon S_HEROS_Y).
# images du heros : celles de la plaine (make_objets.py HEROS_IMAGES, memes rangs : 7 saut, 8 trois quarts, 9 face,
# 10-13 mort (grises), 14-16 poing, 17-18 accroupi, 19-21 poing accroupi, 22-23 pied), puis l'echelle (24-28) ; puis
# les 24 premieres retournees ; puis les extensions (poing tendu 16, poing accroupi 21, pied 23 : 16 px dessines a
# cote ; puis retournees), le coeur du compteur (14 images), les chiffres (10)
HEROS_IMAGES = [0, 1, 2, 3, 4, 5, 6, 19, 24, 25, 20, 21, 31, 32, 7, 8, 9, 12, 13, 14, 15, 16, 22, 23, 26, 27, 28, 29, 30]
HEROS_MORTS = (20, 21, 31, 32)
HEROS_RETOURNEES = 24
HEROS_X, HEROS_Y = 140, 101


def tuiles_arbre():
    mem = open(os.path.join(mp.ETAT, ETAT_ARBRE + ".bin"), "rb").read()
    carte = mem[0x44E00:0x44E00 + RANGEES * COLS]
    jeu = mem[0x46300:0x46300 + 300 * NTUILES]
    return mem, carte, [tile_indices(jeu, t) for t in range(NTUILES)]


# Zone 2 (et 3) : le souterrain du puits, atteint par l'arbre (beast-falcon make_assets.py puits, arbre : carte $44e00 de
# l'etat puits3, 192 tuiles en $46300 de l'etat passage1 ; completees ici a 256 tuiles vides)
ETAT_PUITS, ETAT_Z2, TUILES_Z2 = "puits3", "passage1", 192


def tuiles_zone2():
    mem = open(os.path.join(mp.ETAT, ETAT_PUITS + ".bin"), "rb").read()
    carte = mem[0x44E00:0x44E00 + RANGEES * COLS]
    m2 = open(os.path.join(mp.ETAT, ETAT_Z2 + ".bin"), "rb").read()
    jeu = m2[0x46300:0x46300 + 300 * TUILES_Z2]
    return m2, carte, [tile_indices(jeu, t) for t in range(TUILES_Z2)] + [np.zeros((25, 32), np.uint8)] * (
        NTUILES - TUILES_Z2)


def tuiles_zone(z):
    return tuiles_zone2() if z >= 2 else tuiles_arbre()


# Jeux de couleurs du premier plan de l'arbre (sub_3664a ; beast-falcon ARBRE_PALETTES : V S C R D E), dans maison3
ARBRE_PALETTES = [0x4238A, 0x42398, 0x423A6, 0x423B4, 0x423C2, 0x423D0]
SAUT_TABLE = 0x2DC8A                     # ecarts de y du saut (beast-falcon make_assets.py : octets signes jusqu'a $32)


def palette_pp(mem, adr):
    return [struct.unpack(">H", mem[adr + 2 * k:adr + 2 * k + 2])[0] for k in range(7)]


def fond_indices():
    return planar_to_indices(open(os.path.join(mp.JEU, "38610.bin"), "rb").read(), 320, FH, 3)


def remplir_trous(tuiles, seuil):
    """Trous remplis (comme PLAINM8 dans la plaine) : dans un groupe de 16 px d'au plus `seuil` pixels transparents,
    chaque pixel transparent prend la couleur du pixel opaque le plus proche de sa ligne dans le groupe (a gauche si
    egalite) : le groupe devient plein, sans le scintillement des trous figes (triple tampon)."""
    res = []
    for t in tuiles:
        t = t.copy()
        for ly in range(25):
            for g in range(2):
                px = t[ly, 16 * g:16 * g + 16]
                trous = np.flatnonzero(px == 0)
                if 0 < len(trous) <= seuil:
                    op = np.flatnonzero(px != 0)
                    for i in trous:
                        px[i] = px[op[np.argmin(abs(op - i) * 2 + (op > i))]]
        res.append(t)
    return res


def blocs_tuiles(carte, tuiles, seuil, bord_g, suffixe=""):
    """Blocs CARTE, TTYPES, TDATA, CODE, CTAB, LMASK, CDEB d'une carte et de ses tuiles (suffixe : zone 2)."""
    assert max(carte) < NTUILES
    ttypes, tdata, gs_all = bytearray(), bytearray(), []
    for t in tuiles:
        for ly in range(25):
            for g in range(2):
                px = t[ly, 16 * g:16 * g + 16]
                op = int((px != 0).sum())
                ty = 0 if op == 0 else 2 if op == 16 else 3 if 16 - op <= seuil else 1
                p = mp.plans(px)                   # places 1-7 = index de la tuile (plan 3 nul)
                m = mp.plans((px == 0) * 1)[0]     # 1 = fond garde
                ttypes.append(ty)
                tdata += struct.pack(">2H4H2H", m, m, *p, 0, 0)
                gs_all.append((ty, (m << 16) | m, (p[0] << 16) | p[1], (p[2] << 16) | p[3]))
    # tuiles compilees : une routine par tuile et par variante (paire, groupe 0, groupe 1), entree a chaque ligne ;
    # LMASK : bit ly = la ligne ly de la variante a un pixel de tuile (sinon la ligne peut montrer le fond : mode B)
    code, uniques, tab, deb, lmask = bytearray(), {}, [], [], []
    for var in range(3):
        for k in range(NTUILES):
            gl = [[gs_all[(k * 25 + ly) * 2 + g] for g in ((0, 1), (0,), (1,))[var]] for ly in range(25)]
            c, ent, dl = tuile_code(gl)
            if c not in uniques:
                uniques[c] = len(code)
                code += c
            tab.extend(uniques[c] + e for e in ent)
            deb.extend(uniques[c] + d for d in dl)
            lmask.append(sum(1 << ly for ly in range(25) if any(g[0] for g in gl[ly])))
    print(f"tuiles compilees{suffixe} : {len(uniques)} routines, {len(code)} octets")
    carte_b = bytes([bord_g] * (COLS_G * RANGEES)) + bytes(carte) + bytes(COLS_D * RANGEES)
    return [("CARTE" + suffixe, carte_b), ("TTYPES" + suffixe, bytes(ttypes)), ("TDATA" + suffixe, bytes(tdata)),
            ("CODE" + suffixe, bytes(code)), ("CTAB" + suffixe, struct.pack(f">{len(tab)}L", *tab)),
            ("LMASK" + suffixe, struct.pack(f">{len(lmask)}L", *lmask)),
            ("CDEB" + suffixe, struct.pack(f">{len(deb)}L", *deb))]


# Jeux de couleurs des zones 2 et 3 (beast-falcon make_assets.py ARBRE_Z2_PALETTES, ARBRE_Z3_PALETTES dans passage1,
# ARBRE_PAL_GARDIEN dans l'etat des creatures de la zone 3) : rangs 6-27 de APAL (constantes A_* de beast-falcon)
ARBRE_Z2_PALETTES = [0x5AF9E, 0x3BEBA, 0x3BEE4, 0x3BF0E, 0x3BF00, 0x3BEC8, 0x3BED6, 0x3BF46,
                     0x3BF1C, 0x3BEF2, 0x3BF54, 0x3BF2A, 0x3BF38]
ARBRE_Z3_PALETTES = [0x5AFBA, 0x5AFC8, 0x5AFD6, 0x5AFE4, 0x5AF90, 0x5AFF2, 0x5AFAC]
ARBRE_PAL_GARDIEN = [0x36170, 0x5B00E]


def apal_bloc(mem):
    sys.path.insert(0, os.path.join(FALCON, "tools-py"))
    import make_assets as ma
    m2 = open(os.path.join(mp.ETAT, ETAT_Z2 + ".bin"), "rb").read()
    mp3 = open(os.path.join(mp.ETAT, ma.CREATURES_Z3_STATE + ".bin"), "rb").read()
    jeux = ([(mem, a) for a in ARBRE_PALETTES] + [(m2, a) for a in ARBRE_Z2_PALETTES + ARBRE_Z3_PALETTES]
            + [(mp3, a) for a in ARBRE_PAL_GARDIEN])
    return b"".join(struct.pack(">7H", *[mp.ste(c) for c in palette_pp(mm, a)]) for mm, a in jeux)


def construire(seuil=0, remplir=False):
    mem, carte, tuiles = tuiles_arbre()
    _, carte2, tuiles2 = tuiles_zone2()
    if remplir:
        tuiles = remplir_trous(tuiles, seuil)
        tuiles2 = remplir_trous(tuiles2, seuil)
        seuil = 0
    # carte bordee : colonnes avant la colonne 0 (la fenetre peut y commencer : fosse aux piques, colonnes 2-7 ; l'original
    # y lit d'autres donnees) en roche ($18, comme les colonnes 0-1), apres la fin vides (l'original : des zeros) ; zone 2 :
    # vides des deux cotes
    t1 = blocs_tuiles(carte, tuiles, seuil, 0x18)
    t2 = blocs_tuiles(carte2, tuiles2, seuil, 0, "2")
    return t1, t2, mem


def construire_suite(seuil=0, remplir=False):
    t1, t2, mem = construire(seuil, remplir)
    # fond : [version 16][ligne 184][groupe 40] (le fond se repete tous les 320 px) ; PAD lignes de marge avant et
    # apres (lignes hors de la fenetre des rangees du haut et du bas : composees, jamais montrees)
    f = np.array(FOND_PLACES, np.uint8)[fond_indices()]
    triple = np.concatenate([f, f, f], axis=1)
    fond = bytearray(PAD * FOND_LIGNE)
    for sh in range(16):
        for y in range(FH):
            for k in range(NG_SRC):
                fond += struct.pack(">4H", *mp.plans(triple[y, 16 * k + sh:16 * k + sh + 16]))
    fond += bytes(PAD * FOND_LIGNE)
    pal = palettes(mem)
    blocs = t1 + [("FOND", bytes(fond)),
             ("PAL", struct.pack(">48H", *[mp.ste(c) for c in pal])), ("IMG", images_bloc()[0]), ("MORT", mort_table()),
             ("CREA", images_bloc()[1]["_CREA"]), ("ENB", images_bloc()[1]["_ENB"]),
             ("APAL", apal_bloc(mem)), ("SAUT", saut_table())] + t2
    return blocs



# --- Chateau (zones 5-7 : moteur des souterrains, comme l'original ; beast-falcon make_assets.py chateau) : carte $38680
# (91 x 59), 256 tuiles $38688, fond $38678 (320x184 x 3 plans) ; couleurs du premier plan : jeux de 7 couleurs
# (CHATEAU_PALETTES de beast-falcon, etat welcome). CHATEAU.BIN : memes blocs, dans le meme ordre que SOUTER (les
# blocs de la zone 2 vides).
# Places 8-15 (option B du proprietaire, 2026-10-15, tools-py/apercu_chateau.py) : 8 creature ; 9-11 gris neutres
# partages par le fond (ses bruns 443 332 221) et le heros (545 434 323) ; 12-13 et 15 heros (767 a00 348) ; 14 la
# couleur claire de l'arme (abd, et les reflets ddd du heros). Fond : 021 (1 800 pixels) et 232 -> 222, 610 -> a00,
# 555 -> 444.
CH_PLACES = [0x544, 0x444, 0x333, 0x222, 0x767, 0xA00, 0xABD, 0x348]
PROFIL_CH = False                         # (images_bloc : creatures et ennemis du chateau, chateau_blocs)
CH_DYN = (8,)
CH_FOND_COUL = [0x000, 0x443, 0x332, 0x221, 0x232, 0x021, 0x610, 0x555]   # index du fichier -> couleur ($5b214)
CH_FOND_PLACES = [0, 9, 10, 11, 11, 11, 13, 9]                            # index du fichier -> place
CH_PAL_ETAT = "welcome"


def ch_place(c):
    dispo = [(0, 0)] + [(8 + k, v) for k, v in enumerate(CH_PLACES) if 8 + k not in CH_DYN]
    return min(dispo, key=lambda kv: int(((rgb(kv[1]) - rgb(c)) ** 2).sum()))[0]


def tuiles_chateau():
    carte = open(os.path.join(mp.JEU, "38680.bin"), "rb").read()[:RANGEES * COLS]
    jeu = open(os.path.join(mp.JEU, "38688.bin"), "rb").read()
    return carte, [tile_indices(jeu, t) for t in range(NTUILES)]


def ch_fond():
    """Fond du chateau en places (index du fichier -> CH_FOND_COUL -> place)."""
    places = CH_FOND_PLACES
    f = planar_to_indices(open(os.path.join(mp.JEU, "38678.bin"), "rb").read(), 320, FH, 3)
    return np.array(places, np.uint8)[f]


def ch_palettes():
    """[bande 3][16] couleurs $0RGB : jeu CH_DEF ($5b206) sur les 3 bandes, places 8-15."""
    sys.path.insert(0, os.path.join(FALCON, "tools-py"))
    import make_assets as ma
    mem = open(os.path.join(mp.ETAT, CH_PAL_ETAT + ".bin"), "rb").read()
    return ([0] + palette_pp(mem, ma.CASTLE_PALETTES[0]) + CH_PLACES) * 3


def ch_apal():
    """Jeux de couleurs du premier plan du chateau (CHATEAU_PALETTES de beast-falcon, rangs CH_* de chateau.i)."""
    sys.path.insert(0, os.path.join(FALCON, "tools-py"))
    import make_assets as ma
    mem = open(os.path.join(mp.ETAT, CH_PAL_ETAT + ".bin"), "rb").read()
    return b"".join(struct.pack(">7H", *[mp.ste(c) for c in palette_pp(mem, a)]) for a in ma.CASTLE_PALETTES)


def fond_bloc(f):
    """[version 16][ligne 184][groupe 40] (le fond se repete tous les 320 px), PAD lignes de marge avant et apres."""
    triple = np.concatenate([f, f, f], axis=1)
    fond = bytearray(PAD * FOND_LIGNE)
    for sh in range(16):
        for y in range(FH):
            for k in range(NG_SRC):
                fond += struct.pack(">4H", *mp.plans(triple[y, 16 * k + sh:16 * k + sh + 16]))
    return bytes(fond + bytes(PAD * FOND_LIGNE))


# Zone 8, le jetpack (loc_3126e) : carte $386e8 (672 colonnes de 8 tuiles, completees a 59 rangees : le format du
# moteur), fond $386f0, tuiles du chateau ; JETPACK.BIN (memes blocs que CHATEAU.BIN, autres carte et fond : le jeu le
# charge a la place du chateau, comme l'original). Couleurs du fond (fin du fondu d'arrivee, $5b2ca : 667 334 112 600
# 223 445 556) : PROVISOIRES, dans les places du chateau (gris neutres).
JET_RANGEES, JET_COLS = 8, 672
JET_FOND_PLACES = [0, 12, 10, 11, 13, 11, 9, 9]


def tuiles_jet():
    jet = np.frombuffer(open(os.path.join(mp.JEU, "386e8.bin"), "rb").read(), np.uint8)[:JET_COLS * JET_RANGEES]
    carte = np.zeros((JET_COLS, RANGEES), np.uint8)
    carte[:, :JET_RANGEES] = jet.reshape(JET_COLS, JET_RANGEES)
    return bytes(carte.tobytes())


def jet_fond():
    f = planar_to_indices(open(os.path.join(mp.JEU, "386f0.bin"), "rb").read(), 320, FH, 3)
    return np.array(JET_FOND_PLACES, np.uint8)[f]


def chateau_blocs(seuil=6, jet=False):
    carte, tuiles = tuiles_chateau()
    if jet:
        carte = tuiles_jet()
    tuiles = remplir_trous(tuiles, seuil)            # (trous remplis, comme SOUTERR6.BIN)
    t1 = blocs_tuiles(carte, tuiles, 0, 0)
    # images (memes rangs que SOUTER : heros, extensions, compteur, icones...) dans les places du chateau
    # (creatures, systemes A et B : ceux du chateau, PROFIL_CH ; les images de l'arbre restent, rangs constants)
    global PLACES_FIXES, PLACES_DYN, PROFIL_CH
    garde = PLACES_FIXES, PLACES_DYN, PROFIL_CH
    PLACES_FIXES, PLACES_DYN, PROFIL_CH = CH_PLACES, CH_DYN, True
    try:
        img, cst = images_bloc()
    finally:
        PLACES_FIXES, PLACES_DYN, PROFIL_CH = garde
    souter = {"IMG": img, "MORT": mort_table(), "CREA": cst["_CREA"], "ENB": cst["_ENB"], "SAUT": saut_table()}
    chateau_blocs.cst = {k: v for k, v in cst.items() if k.startswith("CH_")}
    vides = [(nom + "2", b"") for nom in ("CARTE", "TTYPES", "TDATA", "CODE", "CTAB", "LMASK", "CDEB")]
    return t1 + [("FOND", fond_bloc(jet_fond() if jet else ch_fond())),
                 ("PAL", struct.pack(">48H", *[mp.ste(c) for c in ch_palettes()])), ("IMG", souter["IMG"]),
                 ("MORT", souter["MORT"]), ("CREA", souter["CREA"]), ("ENB", souter["ENB"]), ("APAL", ch_apal()),
                 ("SAUT", souter["SAUT"])] + vides


def ecrire_chateau(sortie):
    global ZONES_DIR
    ZONES_DIR = sortie
    noms_souter = [b for b, _ in construire_suite(6, True)]
    for nom, jet in (("CHATEAU.BIN", False), ("JETPACK.BIN", True)):
        blocs = chateau_blocs(jet=jet)
        assert [b for b, _ in blocs] == noms_souter, f"{nom} : blocs dans l'ordre de SOUTER"
        off, offs = 4 * len(blocs), []
        for _, d in blocs:
            offs.append(off)
            off += (len(d) + 3) & ~3
        with open(os.path.join(sortie, nom), "wb") as f:
            f.write(struct.pack(f">{len(blocs)}L", *offs))
            for _, d in blocs:
                f.write(d + bytes(((len(d) + 3) & ~3) - len(d)))
        print(f"{nom} : {off} octets")
    with open(os.path.join(sortie, "chateau.h"), "w") as f:
        f.write("// genere par tools-py/make_souter.py --chateau\n#pragma once\n")
        for k, v in chateau_blocs.cst.items():
            f.write(f"#define {k} {v}\n")



def reference_chateau(camera, y0, png, jet=False):
    """Ecran attendu du chateau (comme reference) : couleurs CH_DEF, sans heros ; jet : la zone 8 (JETPACK.BIN)."""
    from PIL import Image
    carte, tuiles = tuiles_chateau()
    tuiles = remplir_trous(tuiles, 6)
    pal, f = ch_palettes(), ch_fond()
    cols = COLS
    if jet:
        carte, f, cols = tuiles_jet(), jet_fond(), JET_COLS
    img = np.zeros((200, 320), np.int32)
    for i in range(FH):
        y = y0 + i
        r, ly = divmod(y, 25)
        for x in range(320):
            X = camera + x
            c = X // 32
            v = tuiles[carte[c * RANGEES + r]][ly, X % 32] if 0 <= c < cols else 0
            img[BANDEAU + i, x] = pal[v] if v else pal[f[i, (x + camera // 2) % 320]]
    rgb_ = np.stack([(img >> 8) & 15, (img >> 4) & 15, img & 15], -1).astype(np.uint8) * 17
    Image.fromarray(rgb_).save(png)
    print(png)


PAD = 25                                 # lignes de marge du fond (avant et apres)
FOND_LIGNE = NG_SRC * 8                  # 320 octets entre deux lignes d'une version du fond
RUBAN_LIGNE = 168
LEA_A0, LEA_A1 = 0x41E8, 0x43E9          # lea d16(a0),a0 ; lea d16(a1),a1


def tuile_code(lignes):
    """Routine d'une tuile (lignes : 25 listes de groupes (type, masque.l, p01.l, p23.l)) -> (code, entrees, debuts) :
    entrees[k] = offset (octets) ou commencer a la ligne k ; debuts[k] = offset du code de la ligne k (25 : la
    sortie) : pour finir avant la ligne k, l'aiguillage y ecrit un bra.w vers la sortie, puis remet le code.
    Registres : a0 = fond, a1 = ruban (a l'entree : debut de la ligne k de la tuile), a3 / a4 = ces memes adresses
    (gardees par l'aiguillage). Vide : copie, melange : (fond & masque) | tuile, plein ou fige : rien (deja dans le
    ruban). Les sauts (lignes, groupes pleins) sont regroupes en un lea avant l'acces suivant ; sortie : a0 / a1 sur
    la meme ligne de la tuile suivante (a3 / a4 + largeur), puis move.l (a2)+,a5 ; move.l a0,a3 ; move.l a1,a4 ;
    jmp (a5)."""
    larg = 8 * len(lignes[0])
    mots = []
    pos = [0, 0]                         # position courante de a0, a1 (octets depuis le debut de la tuile)
    debuts = []                          # (mot de debut de ligne, position attendue)

    def aller(c0, c1):
        for k, (c, op) in enumerate(((c0, LEA_A0), (c1, LEA_A1))):
            d = c - pos[k]
            if d:
                assert -32768 <= d < 32768
                mots.extend([op, d & 0xFFFF])
                pos[k] = c
    for ly, gs in enumerate(lignes):
        debuts.append((len(mots), tuple(pos)))
        for j, (ty, m, p01, p23) in enumerate(gs):
            if ty >= 2:                      # plein ou fige : deja dans le ruban
                continue
            aller(ly * FOND_LIGNE + 8 * j, ly * RUBAN_LIGNE + 8 * j)
            if ty == 0:
                mots.extend(mp.OP_COPIE)
            else:
                for p in (p01, p23):
                    mots.extend([0x2018, 0x0280, m >> 16, m & 0xFFFF, 0x0080, p >> 16, p & 0xFFFF, 0x22C0])
            pos[0] += 8
            pos[1] += 8
    if any(len(mots) - m == 1 for m, _ in debuts):
        mots.append(0x4E71)              # nop : un bra.w ecrit en debut de ligne ne doit pas deborder sur la sortie
    sortie = len(mots)
    mots.extend([0x41EB, larg, 0x43EC, larg,  # lea larg(a3),a0 ; lea larg(a4),a1
                 0x2A5A, 0x2648, 0x2849, 0x4ED5])  # move.l (a2)+,a5 ; a0->a3 ; a1->a4 ; jmp (a5)
    # entrees : directes si la position attendue en debut de ligne est celle de l'entree (debut de la ligne),
    # sinon un relais : lea, lea, bra.w
    entrees = []
    for ly, (m0, p) in enumerate(debuts):
        d0, d1 = p[0] - ly * FOND_LIGNE, p[1] - ly * RUBAN_LIGNE
        if not d0 and not d1:
            entrees.append(2 * m0)
            continue
        entrees.append(2 * len(mots))
        if d0:
            mots.extend([LEA_A0, d0 & 0xFFFF])
        if d1:
            mots.extend([LEA_A1, d1 & 0xFFFF])
        mots.extend([0x6000, (2 * (m0 - len(mots)) - 2) & 0xFFFF])
    return struct.pack(f">{len(mots)}H", *mots), entrees, [2 * m for m, _ in debuts] + [2 * sortie]


def palettes(mem):
    """[bande 3][16] couleurs $0RGB de l'Amiga."""
    pp = palette_pp(mem, PAL_ARRIVEE)
    p = [0] + pp + PLACES_FIXES
    return p * 3


def saut_table():
    """Table du saut, lue dans le code du jeu (etat chip.bin de beast-falcon, comme make_assets.py)."""
    mem = open(os.path.join(mp.ETAT, "chip.bin"), "rb").read()
    fin = mem.index(b"\x32", SAUT_TABLE)
    return mem[SAUT_TABLE:fin + 1]


ZONES_IMG = {}                             # rang d'image -> zone (1-3 ; sinon commune) : build/data/souter_zones.bin
ZONES_DIR = "build/data"                   # (ecrire : le dossier de sortie)


def images_bloc():
    """IMG : repertoire (par image : mots largeur en groupes w, hauteur h, longs offsets des plans et du masque depuis
    le debut du bloc, mots dx, dy : coin du recadrage dans l'image d'origine), puis les donnees (format de src/objets.s : plans : lignes de w groupes ;
    masque : lignes de w + 2 mots, les mots 0 et w + 1 vides, 1 = pixel de l'image). -> (bloc, constantes)."""
    sys.path.insert(0, os.path.join(FALCON, "tools-py"))
    import hero_img as h
    import make_assets as ma
    import make_objets as mo
    import planar
    hmem = bytes(0x20000) + open(os.path.join(mp.JEU, "385f0.bin"), "rb").read()
    vers = {k: place_fixe(c) for k, c in enumerate(ma.HERO_PAL)}
    gris = {k: place_fixe(ma.HERO_DEATH.get(c, c)) for k, c in enumerate(ma.HERO_PAL)}
    imgs, cst = [], {}
    ZONES_IMG.clear()

    def coul(f, tab):
        return np.vectorize(lambda v: tab[v] if v else 0)(f).astype(np.uint8)
    heros = [coul(h.frame16(hmem, 0x20004 + i * 2 * h.FRAME), gris if i in HEROS_MORTS else vers) for i in HEROS_IMAGES]
    imgs += heros + [np.fliplr(f) for f in heros[:HEROS_RETOURNEES]]
    cst["SO_HEROS_RET"] = len(HEROS_IMAGES)
    exts = []
    for i in sorted(ma.HERO8_EXTENSIONS):  # images 9, 16, 23 de l'original (rangs 16, 21, 23)
        adr = ma.HERO8_EXTENSIONS[i]
        e = np.zeros((h.H, 16), np.uint8)
        for k in range(2):
            raw = np.frombuffer(hmem[adr + 4 + k * h.BAND:adr + 4 + k * h.BAND + h.H * 4], ">u2")
            raw = raw.reshape(h.H, 2).astype(np.int64)
            bits = (raw[:, :, None] >> np.arange(15, -1, -1)) & 1
            e |= ((bits[:, 0] | (bits[:, 1] << 1)) << (2 * k)).astype(np.uint8)
        exts.append(coul(e, vers))
    cst["SO_EXT"] = len(imgs)
    imgs += exts + [np.fliplr(e) for e in exts]
    # objet en main (beast-falcon make_assets.py ARME1_IMAGES, ARME2_IMAGES) : l'extension devient une animation de 15
    # lignes, 8 lignes sous le haut du heros (+ 12 accroupi) ; objet 1 (boule du griffon brisee, table $33f6c : 4 images
    # de 6 ticks, SO_ARME1), objet 2 (de la zone 3, "power punch", table $33f74 : 5 images de 3 ticks, SO_ARME2) ;
    # debout, puis accroupi, puis retournees
    for nom, liste in (("SO_ARME1", ma.WEAPON1_IMAGES), ("SO_ARME2", ma.WEAPON2_IMAGES)):
        arm = []
        for y0 in (ma.WEAPON_Y, ma.WEAPON_Y_BOTTOM):
            for adr in liste:
                e = np.zeros((h.H, 16), np.uint8)
                for k in range(2):
                    raw = np.frombuffer(hmem[adr + 4 + k * 0x1B0:adr + 4 + k * 0x1B0 + ma.WEAPON_H * 4], ">u2")
                    raw = raw.reshape(ma.WEAPON_H, 2).astype(np.int64)
                    bits = (raw[:, :, None] >> np.arange(15, -1, -1)) & 1
                    e[y0:y0 + ma.WEAPON_H] |= ((bits[:, 0] | (bits[:, 1] << 1)) << (2 * k)).astype(np.uint8)
                arm.append(coul(e, vers))
        cst[nom] = len(imgs)
        imgs += arm + [np.fliplr(e) for e in arm]
    # compteur (bandeau, lignes 0-15) : coeur dans les places 1-7 du bandeau (BANDEAU_PAL de make_objets.py, sans
    # le fond), chiffres en degrade dans les places fixes (bruns du fonce au clair, puis 767, ddd)
    e5 = open(os.path.join(mp.ETAT, "etat5.bin"), "rb").read()
    pal5 = mp.line_palettes(e5, 0x1EE66)

    def bits2(adr, n):
        w = np.frombuffer(e5[adr + 4:adr + 4 + 4 * n], ">u2").reshape(n, 2).astype(int)
        b = (w[:, :, None] >> np.arange(15, -1, -1)) & 1
        return b[:, 0] | (b[:, 1] << 1)
    places_b = [(k, c) for k, c in enumerate(mo.BANDEAU_PAL) if k and k != mo.BANDEAU_FOND]
    cst["SO_COEUR"] = len(imgs)
    for k in range(ma.HUD_HEART_IMAGES):
        a2 = ma.HUD_HEART + k * 0x88
        ind = bits2(a2, 15) | (bits2(a2 + 0x44, 15) << 2)
        img = np.zeros(ind.shape, np.uint8)
        for y, x in zip(*np.nonzero(ind)):
            c = pal5[y][16 + ind[y, x]]
            img[y, x] = min(places_b, key=lambda kc: int(((rgb(kc[1]) - rgb(c)) ** 2).sum()))[0]
        imgs.append(img)
    cst["SO_COEUR_NB"] = ma.HUD_HEART_IMAGES
    degrade = [11, 11, 11, 10, 10, 10, 10, 9, 9, 9, 9, 12, 12, 12]   # 322 433 544 767 (pas 8 ni 14 : dynamiques)
    cst["SO_CHIFFRES"] = len(imgs)
    for u in range(10):
        ind = bits2(0x594F0 + u * 0x40, 14)
        imgs.append(np.where(ind > 0, np.array(degrade, np.uint8)[:, None], 0).astype(np.uint8))
    cst["SO_HUD_DIZ_X"], cst["SO_HUD_UNI_X"], cst["SO_HUD_COEUR_X"] = ma.HUD_TENS_X, ma.HUD_UNITS_X, ma.HUD_HEART_X
    cst["SO_BANDEAU_PAL"] = "{ " + ", ".join(f"0x{mp.ste(c if k != mo.BANDEAU_FOND else 0):03x}"
                                          for k, c in enumerate(mo.BANDEAU_PAL)) + " }"
    # icone de la cle (prise : bandeau, x 260 ; $3b790 de maison3 : 2 paires de sprites attaches 16x14, couleurs
    # 16-31 du haut de l'ecran) : couleur la plus proche parmi celles du bandeau
    # (2e cle : $3f870 de passage1, x 280, meme format)
    dispo_b = places_b + [(8 + k, v) for k, v in enumerate(PLACES_FIXES) if 8 + k not in PLACES_DYN]
    # (torche, $3c328 de z4_1, et objet de la zone 6 du chateau, $3c678 : a la place de la 2e cle, comme beast-falcon)
    lire_e = lambda e: open(os.path.join(mp.ETAT, e + ".bin"), "rb").read()  # noqa: E731
    for nom, m3, adr in (("SO_ICONE_CLE", lire_e(ma.HUD_KEY_STATE), ma.HUD_KEY),
                         ("SO_ICONE_CLE2", lire_e(ma.HUD_KEY2_STATE), ma.HUD_KEY2),
                         ("SO_ICONE_TORCHE", lire_e(ma.HUD_TORCH_STATE), ma.HUD_TORCH),
                         ("SO_ICONE_OB6", ma.castle_mem(6), ma.HUD_OBJ6)):
        w_ = np.frombuffer(m3[adr:adr + 112], ">u2").reshape(2, 14, 2).astype(int)
        b_ = (w_[..., None] >> np.arange(15, -1, -1)) & 1
        ind = (b_[0, :, 0] | (b_[0, :, 1] << 1)) | ((b_[1, :, 0] | (b_[1, :, 1] << 1)) << 2)
        img = np.zeros(ind.shape, np.uint8)
        for y, x in zip(*np.nonzero(ind)):
            c = pal5[1 + y][16 + ind[y, x]]
            img[y, x] = min(dispo_b, key=lambda kc: int(((rgb(kc[1]) - rgb(c)) ** 2).sum()))[0]
        cst[nom] = len(imgs)
        imgs.append(img)
    cst["SO_HUD_CLE_X"], cst["SO_HUD_CLE2_X"] = ma.HUD_KEY_X, ma.HUD_TORCH_X
    # creatures de l'arbre (zone 1)
    crea, ccst = creatures_bloc(imgs, PROFIL_CH)
    cst.update(ccst)
    # systeme B de l'arbre (zone 1)
    cst["_ENB"] = enb_bloc_chateau(imgs, cst) if PROFIL_CH else enb_bloc(imgs, cst)
    # chenilles (sub_2ae5a, etat maison7 : 7 images de 80x45 en 3 plans, 6 de marche et l'attaque), dans les couleurs
    # du premier plan (places 1-7 : lignes 105-149, la bande 1)
    m7 = open(os.path.join(mp.ETAT, ma.CATERPILLAR_STATE + ".bin"), "rb").read()
    t = ma.CATERPILLAR_H * ma.CATERPILLAR_L // 8
    cst["SO_CHENILLE"] = len(imgs)
    for k in range(ma.CATERPILLAR_NB):
        a = ma.CATERPILLAR_ADR + k * 3 * t
        imgs.append(planar.planar_to_indices(m7[a:a + 3 * t], ma.CATERPILLAR_L, ma.CATERPILLAR_H, 3).astype(np.uint8))
    # guerriers a tete de cochon (sub_2b2fc / sub_2b7ec, etat maison3 : 3 de marche, 2 d'attaque, la poussee en 64 px),
    # dans une boite de 64 px : rangees a droite (venant de droite, SO_GUERRIER) ou a gauche (venant de gauche,
    # SO_GUERRIERG) ; couleurs du premier plan (lignes 93-149, la bande 1)
    mg = open(os.path.join(mp.ETAT, ma.WARRIOR_STATE + ".bin"), "rb").read()
    for nom, liste, droite in (("SO_GUERRIER", ma.WARRIOR_IMAGES, True), ("SO_GUERRIERG", ma.WARRIORG_IMAGES, False)):
        cst[nom] = len(imgs)
        for a, larg in liste:
            img = planar.planar_to_indices(mg[a:a + 3 * larg * ma.WARRIOR_H // 8], larg, ma.WARRIOR_H, 3)
            boite = np.zeros((ma.WARRIOR_H, 64), np.uint8)
            x0 = 64 - larg if droite else 0
            boite[:, x0:x0 + larg] = img
            imgs.append(boite)
    # monstre de la zone 2 (sub_3095c, etat passage1 : image $41386, 160x150 en 3 plans), couleurs du premier plan ;
    # l'original le colle en bloc (zeros compris) dans le premier plan, lignes 0-149 : ici une image masquee
    m2 = open(os.path.join(mp.ETAT, ETAT_Z2 + ".bin"), "rb").read()
    t_m = ma.MONSTER2_H * ma.MONSTER2_L // 8
    for i in range(cst["SO_CHENILLE"], len(imgs)):  # (chenilles, guerriers : l'arbre, zone 1)
        ZONES_IMG[i] = 1
    ZONES_IMG[len(imgs)] = 2
    cst["SO_MONSTRE"] = len(imgs)
    imgs.append(planar.planar_to_indices(m2[ma.MONSTER2_ADR:ma.MONSTER2_ADR + 3 * t_m], ma.MONSTER2_L,
                                         ma.MONSTER2_H, 3).astype(np.uint8))
    # objets de l'arbre en sprites (beast-falcon make_assets.py creatures, souterrain ; etat "boule") : boule du
    # griffon (9 images 16x16 attachees : normale, choc 1-4, bris 5-8 dans les couleurs du feu), projectile de l'objet 1
    # (4 images 32x45 : gauche 0-1, droite 2-3), goutte (16x31, un sprite) ; chaque jeu de couleurs a ses 2 couleurs
    # dynamiques (places 8 et 14 : SO_DYN, dans l'ordre goutte, boule, boule en feu, projectile)
    mb = open(os.path.join(mp.ETAT, ma.BALL_STATE + ".bin"), "rb").read()
    def att(adr, hh, coul):
        ind = mo.sprite2(mb, adr, hh) | (mo.sprite2(mb, adr + 4 * hh + 8, hh) << 2)
        pal = list(ma.HERO_PAL)
        pal[13:16], pal[9:12] = coul[:3], coul[3:6]
        return ind, pal
    jeux = [("SO_GOUTTE", [(mo.sprite2(mb, ma.DROP_IMAGE, ma.DROP_H), [0] + ma.DROP_COL)]),
            ("SO_BOULE", [att(a, 16, ma.BALL_COL[0]) for a in ma.BALL_IMAGES[:5]]),
            ("SO_BOULE_FEU", [att(a, 16, ma.BALL_COL[1]) for a in ma.BALL_IMAGES[5:]]),
            ("SO_PROJ", [tuple(np.hstack(x) if k == 0 else x[0] for k, x in enumerate(zip(att(a, ma.PROJ_H, ma.PROJ_COL),
                         att(a + 0x178, ma.PROJ_H, ma.PROJ_COL)))) for a in ma.PROJ_IMAGES])]
    dyn_t = []
    for nom, liste in jeux:
        cc = {}
        for ind, pal in liste:
            for v, n in zip(*np.unique(ind[ind > 0], return_counts=True)):
                cc[pal[v]] = cc.get(pal[v], 0) + int(n)
        dy2 = ([c for c, _ in sorted(cc.items(), key=lambda kv: -kv[1])] + [0x544, 0x767])[:2]
        dyn_t.append(dy2)
        dispo = [(8 + k, v) for k, v in enumerate(PLACES_FIXES) if 8 + k not in PLACES_DYN] + list(zip(PLACES_DYN, dy2))
        cst[nom] = len(imgs)
        for ind, pal in liste:
            tab_c = {v: min(dispo, key=lambda kv: int(((rgb(kv[1]) - rgb(pal[v])) ** 2).sum()))[0]
                     for v in set(ind[ind > 0].tolist())}
            imgs.append(np.vectorize(lambda v: tab_c[v] if v else 0)(ind).astype(np.uint8))
    cst["SO_DYN"] = "{ " + ", ".join("{ 0x%03x, 0x%03x }" % (mp.ste(a), mp.ste(b)) for a, b in dyn_t) + " }"
    if PROFIL_CH:                        # (goutte, boule, projectile de l'objet 1 : l'arbre ; au chateau, a d'autres rangs
        for i in range(cst["SO_GOUTTE"], len(imgs)):    #  que ceux de souter.h : jamais dessines, comme les chenilles)
            ZONES_IMG[i] = 1
    if PROFIL_CH:
        # chateau : heros arme ($382ea = 3, fichier $386d0 en $20000 ; couleurs 25-27 de l'arme, loc_317a8 : beast-falcon
        # heros8a) : memes rangs que le heros (HEROS_IMAGES, puis les retournees) ; le fichier est tourne vers la gauche
        # (sauf l'echelle) ; puis les projectiles (16x9, 2 plans, $3c12c a droite, $3c184 a gauche, couleurs de l'arme)
        amem = bytes(0x20000) + open(os.path.join(mp.JEU, "386d0.bin"), "rb").read()
        pal_a = list(ma.HERO_PAL)
        pal_a[9:12] = ma.WEAPON3_COL
        vers_a = {k: place_fixe(c) for k, c in enumerate(pal_a)}
        gris_a = {k: place_fixe(ma.HERO_DEATH.get(c, c)) for k, c in enumerate(pal_a)}
        armes = []
        for i in HEROS_IMAGES:
            f = h.frame16(amem, 0x20004 + i * 2 * h.FRAME)
            if i not in range(26, 31):
                f = np.fliplr(f)
            armes.append(coul(f, gris_a if i in HEROS_MORTS else vers_a))
        cst["CH_HEROS_A"] = len(imgs)
        imgs += armes + [np.fliplr(f) for f in armes[:HEROS_RETOURNEES]]
        # vol avec le jetpack (zones 8-9, banque armee : images 10-11 vers la gauche, 16-17 vers la droite, 7-8 le
        # demi-tour ; jamais retournees) : 10, 11, 17 de l'original (16, 7, 8 : dans CH_HEROS_A)
        cst["CH_VOL"] = len(imgs)
        for i in (10, 11, 17):
            imgs.append(coul(np.fliplr(h.frame16(amem, 0x20004 + i * 2 * h.FRAME)), vers_a))
        m5 = ma.castle_mem(5)
        cst["CH_TIR"] = len(imgs)
        for adr in ma.SHOT_IMAGES:
            raw = np.frombuffer(m5[adr:adr + ma.SHOT_H * 4], ">u2").reshape(ma.SHOT_H, 2).astype(np.int64)
            bits = (raw[:, :, None] >> np.arange(15, -1, -1)) & 1
            ind = (bits[:, 0] | (bits[:, 1] << 1)).astype(np.uint8)
            tab = [0] + [place_fixe(c) for c in ma.WEAPON3_COL]
            imgs.append(np.array(tab, np.uint8)[ind])
    # repertoire et donnees ; chaque image est recadree sur ses pixels (lignes et colonnes transparentes des bords
    # enlevees : moins de groupes a dessiner, sauver et remettre) : dx, dy = position du recadrage dans l'image
    rep, data = bytearray(), bytearray()
    base = 16 * len(imgs)
    for f in imgs:
        ys, xs = np.nonzero(f)
        dx = dy = 0
        if len(ys) and os.environ.get("SOUTER_RECADRE", "1") != "0":	# (SOUTER_RECADRE=0 : sans, pour comparer)
            dy, dx = int(ys.min()), int(xs.min())
            f = f[dy:int(ys.max()) + 1, dx:int(xs.max()) + 1]
        hh, ww = f.shape
        w = (ww + 15) // 16
        large = np.zeros((hh, 16 * (w + 2)), np.uint8)
        large[:, 16:16 + ww] = f
        o_p = base + len(data)
        for y in range(hh):						# (plans : les w groupes de l'image ; masque : w + 2)
            for g in range(1, w + 1):
                data += struct.pack(">4H", *mp.plans(large[y, 16 * g:16 * g + 16]))
        o_m = base + len(data)
        for y in range(hh):
            for g in range(w + 2):
                data += struct.pack(">H", mp.plans((large[y, 16 * g:16 * g + 16] != 0) * 1)[0])
        rep += struct.pack(">HHLLhh", w, hh, o_p, o_m, dx, dy)
    cst["SO_IMG_NB"] = len(imgs)
    cst["_CREA"] = crea
    os.makedirs(ZONES_DIR, exist_ok=True)  # zone de chaque image (version 1 Mo : paquets de zone, compacte.py souter1m)
    with open(os.path.join(ZONES_DIR, "chateau_zones.bin" if PROFIL_CH else "souter_zones.bin"), "wb") as f:
        f.write(bytes(ZONES_IMG.get(i, 0) for i in range(len(imgs))))
    return bytes(rep + data), cst


CR_ENTETE = 20


def creatures_bloc(imgs, chateau=False):
    """CREA : creatures de l'arbre-maison (zone 1 ; beast-falcon make_assets.py creatures, souterrain) au format de la
    plaine STE (make_objets.py creatures, lu par la logique de jeu.inl) : en-tete (longs : tables, rangs des images,
    (libre), bases d'arret ; mots : fiches de zone, bases d'arret), fiches de 24 o (mots base, x, x limite, table,
    sous-zone ; octets y, retard, attache, fin, y de fin, frappable ; mots zone, derriere le premier plan, x min et x max
    devant le premier plan), bases d'arret
    (mots base, sous-zone, zone), etapes de 20 o (mots image, dy au changement d'etape, dx, dy par tick, hauteur,
    duree, boucle, retour, N, rang du compteur), un long par image : rang dans IMG, puis (SO_CR_COUL) par fiche 2 mots :
    ses couleurs dynamiques (places 8 et 14 : les 2 plus frequentes de ses images). Fiches : les 8 de la zone 1, puis
    les messages de la cle et des potions (CR_CLE_MSG, CR_POTION_MSG). Autres couleurs : la plus proche parmi les
    places fixes et ces 2 (les couleurs du premier plan changent selon la position)."""
    sys.path.insert(0, os.path.join(FALCON, "tools-py"))
    import make_assets as ma
    import make_objets as mo
    if chateau:                          # chateau (beast-falcon CREATURES_CH : zones 5-7, sans bases d'arret ; l'arme)
        zch = ma.CREATURES_CH                # (zones 8-9 : le jetpack ; zone 9 sans creatures, ses messages)
        mems = {z: ma.castle_mem(z) for z, *_ in zch}
        table_zones = [(z, a_ + 0x28 * i) for z, a_, n_, *_ in zch for i in range(n_)]
        speciales = [(6, ma.CR_CH_WEAPON), (9, ma.J9_OPENS_CARD), (9, ma.J9_CLOSED_CARD)]
        noms = ["CH_CR_ARME", "CH_CR_J9_OUVRE", "CH_CR_J9_FERME"]
        les_arrets = ()
    else:
        mems = {1: open(os.path.join(mp.ETAT, ma.CREATURES_Z1_STATE + ".bin"), "rb").read(),
                2: open(os.path.join(mp.ETAT, ma.CREATURES_Z2_STATE + ".bin"), "rb").read(),
                3: open(os.path.join(mp.ETAT, ma.CREATURES_Z3_STATE + ".bin"), "rb").read()}
        table_zones = ([(1, ma.CREATURES_Z1 + 0x28 * i) for i in ma.CREATURES_Z1_CARDS]
                       + [(2, ma.CREATURES_Z2 + 0x28 * i) for i in range(ma.CREATURES_Z2_NB)]
                       + [(3, ma.CREATURES_Z3 + 0x28 * i) for i in range(ma.CREATURES_Z3_NB)])
        speciales = ([(1, ma.KEY_MSG_CARD), (1, ma.POTION_MSG_CARD), (3, ma.POTION3_MSG_CARD)]
                     + [(3, a_) for a_ in ma.OBJ3_MSG_CARDS])
        noms = ["SO_CR_CLE_MSG", "SO_CR_POTION_MSG", "SO_CR_POTION3_MSG", "SO_CR_OBJ3_MSG", "SO_CR_OBJ3_MSG2"]
        les_arrets = ((1, ma.CREATURES_Z1_STOPS, ma.CREATURES_Z1_NB_STOPS),
                      (2, ma.CREATURES_Z2_STOPS, ma.CREATURES_Z2_NB_STOPS),
                      (3, ma.CREATURES_Z3_STOPS, ma.CREATURES_Z3_NB_STOPS))
    fiches = [(z, mems[z][a_:a_ + 0x28]) for z, a_ in table_zones + speciales]
    tables, images = {}, []
    for k_f, (z, f) in enumerate(fiches):
        table, n = ma.simuler_creature(mems[z], f)
        e0 = mems[z][table:table + 14]
        if z == 1 and k_f < len(table_zones) and e0[9] and e0[8] == 1:   # attend l'evenement de la base $63a
            n = max(n, ma.simuler_creature(mems[z], f, begin=1)[1])
        coul = struct.unpack(">6H", f[0xE:0x1A])
        n = max(n, tables.get((z, table), (0,))[0])
        tables[(z, table)] = (n, coul, f[0x24])
    d_tab, off_tab = bytearray(), {}
    for (z, table), (n, coul, att) in tables.items():
        off_tab[(z, table)] = len(d_tab)
        for i in range(n):
            e = mems[z][table + 14 * i:table + 14 * (i + 1)]
            img, dy, dx, dyt, hh, dur, boucle, ret, cn, c = struct.unpack(">LbbbBBBhBB", e)
            cle_ = (z, img, hh, coul, att)
            if cle_ not in images:
                images.append(cle_)
            d_tab += struct.pack(">hhhhhhhhhh", images.index(cle_), dy, dx, dyt, hh, dur, 1 if boucle else 0,
                                 ret // 14, cn, c)
    d_fiches = bytearray()
    for z, f in fiches:
        base, sz, x, xlim = struct.unpack(">HHhh", f[:8])
        # derriere le premier plan ($37b46 = $23) a l'apparition : bit 0 lignes 0-149 ($1e), bit 1 en bas ($20) ; ensuite
        # a chaque tick ($35522) : devant tant que x est entre $1a et $1c, sinon $1e en haut et en bas ; bit 3 : jamais
        # de bascule (table $3a7c8, $37c48) ; mots x min, x max (beast-falcon monstre_prio)
        tab = struct.unpack(">L", f[8:12])[0]
        derriere = ((1 if struct.unpack(">H", f[0x1E:0x20])[0] == 0x23 else 0)
                    | (2 if struct.unpack(">H", f[0x20:0x22])[0] == 0x23 else 0)
                    | (8 if tab == 0x3A7C8 else 0))
        xa, xz = struct.unpack(">hh", f[0x1A:0x1E])
        d_fiches += struct.pack(">HhhHHBBBBBBHHhh", base, x, xlim, off_tab[(z, tab)], sz,
                                f[0x22], f[0x23], f[0x24], f[0x25], f[0x26], f[0x27], z, derriere, xa, xz)
    arrets = b"".join(mems[z][a_ + 4 * i:a_ + 4 * i + 4] + struct.pack(">H", z)
                      for z, a_, n in les_arrets for i in range(n))
    # couleurs des images (avant la conversion) ; par jeu de couleurs (fiches) : ses 2 plus frequentes -> places 8, 14
    def indices(z, adr, hh, coul, att):
        m = mems[z]
        c29 = list(coul[:3])
        c25 = [c or ma.HERO_PAL[9 + k] for k, c in enumerate(coul[3:])]
        if att == 1:
            ind = mo.sprite2(m, adr, hh) | (mo.sprite2(m, adr + 4 * hh + 8, hh) << 2)
            pal = list(ma.HERO_PAL)
            pal[13:16], pal[9:12] = c29, c25
        else:
            ind = np.hstack([mo.sprite2(m, adr, hh), mo.sprite2(m, adr + 4 * hh + 8, hh)])
            pal = [0] + c29
        return ind, pal
    compte = {}
    for z, adr, hh, coul, att in images:
        ind, pal = indices(z, adr, hh, coul, att)
        cc = compte.setdefault((coul, att), {})
        for v, n in zip(*np.unique(ind[ind > 0], return_counts=True)):
            cc[pal[v]] = cc.get(pal[v], 0) + int(n)
    dyn = {k: ([c for c, _ in sorted(cc.items(), key=lambda kv: -kv[1])] + [0x544, 0x767])[:2] for k, cc in compte.items()}
    rangs = []
    for z, adr, hh, coul, att in images:     # attaches : 16 couleurs (celles du heros ; 25-27 et 29-31 de la fiche) ;
        ind, pal = indices(z, adr, hh, coul, att)  # sinon 2 sprites cote a cote : couleurs 29-31
        dy2 = dyn[(coul, att)]
        dispo = ([(8 + k, v) for k, v in enumerate(PLACES_FIXES) if 8 + k not in PLACES_DYN]
                 + list(zip(PLACES_DYN, dy2)))
        tab_c = {}
        for v in set(ind[ind > 0].tolist()):
            tab_c[v] = min(dispo, key=lambda kv: int(((rgb(kv[1]) - rgb(pal[v])) ** 2).sum()))[0]
        rangs.append(len(imgs))
        ZONES_IMG[len(imgs)] = z
        imgs.append(np.vectorize(lambda v: tab_c[v] if v else 0)(ind).astype(np.uint8))
    offs = b"".join(struct.pack(">L", r) for r in rangs)
    o_arr = CR_ENTETE + len(d_fiches)
    o_tab = o_arr + len(arrets)
    o_offs = o_tab + len(d_tab)
    o_coul = o_offs + len(offs)
    # (3e long : decalage des couleurs des fiches, SO_CR_COUL ; le chateau a le sien)
    tete = struct.pack(">LLLLHH", o_tab, o_offs, o_coul, o_arr, len(table_zones), len(arrets) // 6)
    cst = {nom: len(table_zones) + k for k, nom in enumerate(noms)}
    cst["SO_CR_ENTETE"] = CR_ENTETE
    if chateau:                          # panneau "OUT" (fiche 13 de la zone 5, lance a l'arrivee) et sa table (la
        cst["CH_CR_OUT"] = ma.CR_CH_OUT  #  seule visible sans la torche)
        cst["CH_CR_OUT_TAB"] = off_tab[(5, ma.CR_CH_OUT_TABLE)]
    else:
        cst["SO_CR_Z3"] = len(ma.CREATURES_Z1_CARDS) + ma.CREATURES_Z2_NB   # premiere fiche de la zone 3
    # couleurs dynamiques de chaque fiche (places 8 et 14), apres les rangs des images : o_coul = o_offs + len(offs)
    coul_f = b"".join(struct.pack(">2H", *[mp.ste(c) for c in dyn[(struct.unpack(">6H", f[0xE:0x1A]), f[0x24])]])
                      for _, f in fiches)
    cst["SO_CR_COUL" if not chateau else "CH_CR_COUL"] = o_coul
    return tete + bytes(d_fiches) + arrets + bytes(d_tab) + offs + coul_f, cst


def enb_bloc(imgs, cst):
    """ENB : systemes B et A des souterrains (zones 1-3 : maison3, passage1, puits3 ; beast-falcon make_assets.py
    ennemis_b_souterrain) : en-tete (longs : decalages des scripts, des entetes d'images, 0 ; mots : nombre de groupes,
    rang de la 1re image de l'explosion (7 images), rangs des scripts du levier leve et baisse ; 20 octets en tout),
    groupes (mots zone, base, rangee, nombre d'objets, puis les objets de 18 o : mots x, y, base min, base max, y limite,
    x limite, premiere etape, rang du script ; octets frappable, projete), scripts (mot nombre d'etapes, puis etapes de
    16 o : mots image, dx, dy, duree, boucle, retour, octets N, compteur, puis 2 mots), entetes d'images (mots largeur
    en groupes, hauteur, longs 0 et rang dans IMG). Couleurs du premier plan (1-7) : les places 1-7 (celles des
    bandes). Systeme A (3e long de l'en-tete : son decalage ; comme enb_bloc_chateau) : le tonneau de la zone 2
    (beast-falcon make_assets.py ENNEMIS_A_SOUT) ; constantes SO_EA_NB, SO_EA_FICHES."""
    sys.path.insert(0, os.path.join(FALCON, "tools-py"))
    import make_assets as ma
    mems, zones = {}, []
    for z, etat, table, nb in ma.ENEMIES_B_UNDER:
        mems[z] = open(os.path.join(mp.ETAT, etat + ".bin"), "rb").read()
        zones.append((z, ma.eb_groups(mems[z], table, nb)))
    scripts, images = ma.eb_scripts_images(zones, mems)
    groupes_a = ma.system_a_groups(ma.ENEMIES_A_UNDER, mems, images)
    scripts[(2, ma.LEVER_LOWERED)] = 1  # (etape 1 du levier, qui boucle sur elle-meme)
    st = mems[2][ma.LEVER_LOWERED:ma.LEVER_LOWERED + 0x14]
    images[(2, struct.unpack(">L", st[:4])[0])] = (st[12], st[13], struct.unpack(">H", st[14:16])[0])
    for k in range(ma.EXPLOSION_NB):
        images[(3, ma.EXPLOSION + k * 0x168)] = (2, 30, 120)
    img_rang = {a: i for i, a in enumerate(sorted(images))}
    expl = img_rang[(3, ma.EXPLOSION)]
    scr_rang = {a: i for i, a in enumerate(sorted(scripts))}
    d_grp, n = bytearray(), 0
    for zz, groupes in zones:
        for base, rang, fiches in groupes:
            d_grp += struct.pack(">HHHH", zz, base, rang, len(fiches)) + ma.eb_objects(fiches, zz, scr_rang)
            n += 1
    d_a, n_fiches = ma.system_a_bin(groupes_a, img_rang, lambda z: 0)
    cst["SO_EA_NB"], cst["SO_EA_FICHES"] = len(groupes_a), n_fiches
    d_scr = ma.eb_scripts_bin(scripts, mems, img_rang, images)
    entetes = bytearray()
    for zz, cle in sorted(images):
        adr = cle & 0xFFFFFF
        w, hh, plan = images[(zz, cle)]
        ind = np.zeros((hh, 16 * w), np.uint8)
        for p_ in range(3):
            b_ = np.frombuffer(mems[zz][adr + p_ * plan:adr + (p_ + 1) * plan], np.uint8).reshape(hh, 2 * w)
            ind |= np.unpackbits(b_, axis=1) << p_
        entetes += struct.pack(">HHLL", w, hh, 0, len(imgs))
        if (cle & 0xFFFFFF) not in [ma.EXPLOSION + k * 0x168 for k in range(ma.EXPLOSION_NB)]:
            ZONES_IMG[len(imgs)] = zz    # (explosion : commune)
        imgs.append(ind.astype(np.uint8))
    o_a = 20 + len(d_grp)
    o_scr = o_a + len(d_a)
    o_ent = o_scr + len(d_scr)
    print(f"systemes B et A des souterrains : {n} groupes B, {len(groupes_a)} groupes A, {len(scripts)} scripts, "
          f"{len(images)} images")
    return struct.pack(">LLLHHHH", o_scr, o_ent, o_a, n, expl, scr_rang[(2, ma.LEVER_RAISED)],
                       scr_rang[(2, ma.LEVER_LOWERED)]) + bytes(d_grp) + bytes(d_a) + bytes(d_scr) + bytes(entetes)


def enb_bloc_chateau(imgs, cst):
    """ENB du chateau (beast-falcon make_assets.py ennemis_b_chateau, zones 5-7) : meme format que enb_bloc (3e long :
    decalage du systeme A ; pas de levier : rangs -1), et le systeme A apres les groupes du systeme B : par groupe,
    mots zone, base, rangee (de la carte), nombre d'objets, puis les objets de 40 o (comme ENA_FICHE de la plaine :
    mots x, y, base min, base max, bloque, image, coups, fiche, 1er debris, bonus, bonus pris, valeur, hauteur ;
    14 octets dx, dy des debris et du bonus). Constantes : CH_EA_NB (groupes), CH_EA_FICHES."""
    sys.path.insert(0, os.path.join(FALCON, "tools-py"))
    import make_assets as ma
    mems, zones = {}, []
    for z, table, nb in ma.ENEMIES_B_CH:       # (zones 5-9 : le chateau et le jetpack)
        mems[z] = ma.castle_mem(z)
        zones.append((z, ma.eb_groups(mems[z], table, nb)))
    # scripts du boss poses par le jeu quand une partie est detruite ($32022, $3205e : CH_EB_BOSS_A, B)
    fausses = [bytes(12) + struct.pack(">HL", 0, a_) + bytes(2) for a_ in ma.BOSS_SCRIPTS]
    scripts, images = ma.eb_scripts_images(zones + [(9, [(0, 0, fausses)])], mems)
    groupes_a = []
    for z, table, nb in ma.ENEMIES_A_CH:
        m, pos = mems[z], table
        for g in range(nb):
            base, rang, n = struct.unpack(">HHH", m[pos:pos + 6])
            fiches = [m[pos + 6 + 0x30 * k:pos + 6 + 0x30 * (k + 1)] for k in range(n + 1)]
            groupes_a.append((z, base, rang, fiches, [pos + 6 + 0x30 * k for k in range(n + 1)]))
            pos += 6 + 0x30 * (n + 1)
            for f in fiches:
                w, h = struct.unpack(">HH", f[8:12])
                images[(z, struct.unpack(">L", f[0x20:0x24])[0])] = (w, h, 2 * w * h)
                for k in range(6):
                    images[(z, struct.unpack(">L", f[0x24:0x28])[0] + k * 0x78)] = (1, 20, 40)
                if f[0x1E] > 2:
                    for o in (0x28, 0x2C):
                        images[(z, struct.unpack(">L", f[o:o + 4])[0])] = (2, 32, 128)
    for k in range(ma.EXPLOSION_NB):
        images[(5, ma.EXPLOSION + k * 0x168)] = (2, 30, 120)
    img_rang = {a_: i for i, a_ in enumerate(sorted(images))}
    expl = img_rang[(5, ma.EXPLOSION)]
    scr_rang = {a_: i for i, a_ in enumerate(sorted(scripts))}
    d_grp, n = bytearray(), 0
    for z, groupes in zones:
        for base, rang, fiches in groupes:
            d_grp += struct.pack(">HHHH", z, base, rang - ma.ch_r(z), len(fiches)) + ma.eb_objects(fiches, z, scr_rang)
            n += 1
    d_a, n_fiches, numeros = bytearray(), 0, {}
    for z, base, rang, fiches, adrs in groupes_a:
        d_a += struct.pack(">HHHH", z, base, rang - ma.ch_r(z), len(fiches))
        for f, a_f in zip(fiches, adrs):
            jum = (z, a_f + struct.unpack(">h", f[0x1C:0x1E])[0])   # obstacle detruit : sa jumelle aussi ($2d1b2)
            if jum in numeros:
                num = numeros[jum]
            else:
                num, n_fiches = n_fiches, n_fiches + 1
            numeros[(z, a_f)] = num
            x, y, bmin, bmax = struct.unpack(">hhHH", f[:8])
            adr = lambda o: struct.unpack(">L", f[o:o + 4])[0]  # noqa: E731
            deb = img_rang[(z, adr(0x24))]
            bonus = (img_rang[(z, adr(0x28))], img_rang[(z, adr(0x2C))]) if f[0x1E] > 2 else (-1, -1)
            d_a += struct.pack(">hhHHHHHHhhhHH", x, y, bmin, bmax, f[0xC], img_rang[(z, adr(0x20))],
                               f[0x1F], num, deb, *bonus, f[0x1E], f[0x1D]) + f[0xE:0x1C]
    d_scr = ma.eb_scripts_bin(scripts, mems, img_rang, images)
    entetes = bytearray()
    for zz, cle in sorted(images):
        adr_ = cle & 0xFFFFFF
        w, hh, plan = images[(zz, cle)]
        ind = np.zeros((hh, 16 * w), np.uint8)
        for p_ in range(3):
            b_ = np.frombuffer(mems[zz][adr_ + p_ * plan:adr_ + (p_ + 1) * plan], np.uint8).reshape(hh, 2 * w)
            ind |= np.unpackbits(b_, axis=1) << p_
        entetes += struct.pack(">HHLL", w, hh, 0, len(imgs))
        if (zz, cle) != (5, ma.EXPLOSION) and not (5, ma.EXPLOSION) <= (zz, cle) < (5, ma.EXPLOSION + ma.EXPLOSION_NB * 0x168):
            ZONES_IMG[len(imgs)] = zz         # (version 1 Mo : paquets de zone ; l'explosion sert partout : commune)
        imgs.append(ind.astype(np.uint8))
    o_a = 20 + len(d_grp)
    o_scr = o_a + len(d_a)
    o_ent = o_scr + len(d_scr)
    cst["CH_EA_NB"], cst["CH_EA_FICHES"] = len(groupes_a), n_fiches
    cst["CH_EB_BOSS_A"], cst["CH_EB_BOSS_B"] = scr_rang[(9, ma.BOSS_SCRIPTS[0])], scr_rang[(9, ma.BOSS_SCRIPTS[1])]
    e7 = open(os.path.join(mp.ETAT, "etat7.bin"), "rb").read()  # debris : dy par tick ($2bebc, chute8 de beast-falcon)
    cst["CH_CHUTE"] = "{ " + ", ".join(str(struct.unpack("b", e7[ma.FALL_TABLE + k:ma.FALL_TABLE + k + 1])[0])
                                     for k in range(ma.FALL_NB)) + " }"
    print(f"systemes B et A du chateau : {n} groupes B, {len(groupes_a)} groupes A, {len(scripts)} scripts, "
          f"{len(images)} images")
    return struct.pack(">LLLHHhh", o_scr, o_ent, o_a, n, expl, -1, -1) + bytes(d_grp) + bytes(d_a) + bytes(d_scr) \
        + bytes(entetes)


def mort_table():
    """MORT : 10 etapes (mots image : rang dans HEROS_IMAGES, premiere ligne, hauteur, dy ; comme make_objets.py)."""
    sys.path.insert(0, os.path.join(FALCON, "tools-py"))
    import hero_img as h
    import make_assets as ma
    mem = open(os.path.join(mp.ETAT, "chip.bin"), "rb").read()
    d = bytearray()
    for e in range(10):
        adr = ma.DEATH_TABLE + 4 * e
        ptr, haut, dy = int.from_bytes(mem[adr:adr + 2], "big"), mem[adr + 2], struct.unpack("b", mem[adr + 3:adr + 4])[0]
        img, ligne = divmod(ptr, 2 * h.FRAME)
        d += struct.pack(">hhhh", HEROS_IMAGES.index(img), ligne // 4, haut, dy)
    return bytes(d)


def heros_images():
    """Images du heros dans les places de la palette (reference : rangs comme le bloc IMG)."""
    sys.path.insert(0, os.path.join(FALCON, "tools-py"))
    import hero_img as h
    import make_assets as ma
    hmem = bytes(0x20000) + open(os.path.join(mp.JEU, "385f0.bin"), "rb").read()
    vers = {k: place_fixe(c) for k, c in enumerate(ma.HERO_PAL)}
    res = [np.vectorize(lambda v: vers[v] if v else 0)(h.frame16(hmem, 0x20004 + i * 2 * h.FRAME)).astype(np.uint8)
           for i in HEROS_IMAGES]
    return res + [np.fliplr(f) for f in res[:HEROS_RETOURNEES]]


def fenetres_heros(carte, tuiles):
    """Fenetres (groupe de 16 px, rangee du haut) ou le heros (x 140, y 101) est dans un passage : tuile sous ses
    pieds (c + 4, r + 5) pas pleine a plus de moitie (comme groupes_souterrains.py)."""
    pleine = np.array([(t != 0).mean() > 0.5 for t in tuiles])
    res = []
    for r in range(RANGEES - 7):
        for g0 in range(0, COLS * 2 - 21):
            c = g0 // 2
            if c + 4 < COLS and not pleine[carte[(c + 4) * RANGEES + r + 4]]:
                res.append((g0, r))
    return res


TOUR_N = 64  # fenetres mesurees par SOUTERT (une sur len / TOUR_N)


def ecrire_tour(sortie, carte, tuiles):
    f = fenetres_heros(carte, tuiles)
    pas = len(f) / TOUR_N
    choix = [f[int(k * pas)] for k in range(TOUR_N)]
    with open(os.path.join(sortie, "souter_tour.h"), "w") as fh:
        fh.write("// genere par tools-py/make_souter.py : fenetres mesurees par SOUTERT (groupe, rangee)\n")
        fh.write(f"#define TOUR_N {TOUR_N}\nstatic const s16 tour_pos[TOUR_N][2] = {{\n")
        fh.write(",\n".join(f"\t{{ {g}, {r} }}" for g, r in choix) + "\n};\n")


def nom_fichier(seuil, remplir=False):
    if remplir:
        return f"SOUTERR{seuil}.BIN"
    return f"SOUTER{seuil}.BIN" if seuil else "SOUTER.BIN"


def ecrire(sortie, seuil=0, remplir=False):
    global ZONES_DIR
    ZONES_DIR = sortie
    blocs = construire_suite(seuil, remplir)
    _, carte, tuiles = tuiles_arbre()
    if not seuil:                        # (en-tetes : ceux du fichier exact, les blocs sont les memes)
        ecrire_tour(sortie, carte, tuiles)
    os.makedirs(sortie, exist_ok=True)
    off, offs = 4 * len(blocs), []
    for _, d in blocs:
        offs.append(off)
        off += (len(d) + 3) & ~3
    with open(os.path.join(sortie, nom_fichier(seuil, remplir)), "wb") as f:
        f.write(struct.pack(f">{len(blocs)}L", *offs))
        for _, d in blocs:
            f.write(d + bytes(((len(d) + 3) & ~3) - len(d)))
    if seuil:
        print(f"{nom_fichier(seuil, remplir)} : {off} octets")
        return
    with open(os.path.join(sortie, "souter.h"), "w") as f:
        f.write("// genere par tools-py/make_souter.py\n#pragma once\n")
        for k, (b, d) in enumerate(blocs):
            f.write(f"#define SO_{b} {k}  // {len(d)} octets\n")
        f.write(f"#define SO_NBLOCS {len(blocs)}\n#define SO_TAILLE {off}\n")
        f.write(f"#define SO_RANGEES {RANGEES}\n#define SO_COLS {COLS}\n#define SO_NTUILES {NTUILES}\n")
        f.write(f"#define SO_COLS_G {COLS_G}  // colonnes de bordure avant la colonne 0 (bloc CARTE)\n"
                f"#define SO_COLS_D {COLS_D}\n")
        f.write(f"#define SO_FH {FH}\n#define SO_BANDEAU {BANDEAU}\n#define SO_NG_SRC {NG_SRC}\n")
        f.write(f"#define SO_PAD {PAD}  // lignes de marge avant le fond\n")
        f.write(f"#define SO_HEROS_H 52\n#define SO_HEROS_X {HEROS_X}\n#define SO_HEROS_Y {HEROS_Y}\n")
        for k, v in images_bloc()[1].items():
            if not k.startswith("_"):
                f.write(f"#define {k} {v}\n")
        f.write(f"#define SO_MORT_ETAPES 10\n")
    print(f"{nom_fichier(seuil)} : {off} octets")


def trous_figes(camera, y0, seuil):
    """[200][320] : pixels transparents des groupes figes (seuil) de la fenetre : la seule difference permise entre
    une capture en mouvement de SOUTER<seuil>.BIN et le rendu de reference."""
    _, carte, tuiles = tuiles_arbre()
    m = np.zeros((200, 320), bool)
    for i in range(FH):
        y = y0 + i
        r, ly = divmod(y, 25)
        for x in range(320):
            X = camera + x
            t = tuiles[carte[(X // 32) * RANGEES + r]]
            g = t[ly, (X % 32) // 16 * 16:(X % 32) // 16 * 16 + 16]
            n0 = int((g == 0).sum())
            m[BANDEAU + i, x] = 0 < n0 <= seuil and t[ly, X % 32] == 0
    return m


def reference(camera, y0, png, remplir=0, heros=None, zone=1):
    """Ecran attendu (320x200) : bandeau noir (lignes 0-15), puis 184 lignes du souterrain : premier
    plan du monde (x = camera + px, y = y0 + ligne), sinon fond a la colonne (px + camera / 2) mod 320 ; zone 2 : carte
    et tuiles du puits (couleurs de l'arrivee dans l'arbre, comme SOUTER.PRG sans la logique)."""
    from PIL import Image
    mem, _, _ = tuiles_arbre()
    _, carte, tuiles = tuiles_zone(zone)
    if remplir:
        tuiles = remplir_trous(tuiles, remplir)
    pal = palettes(mem)
    f = np.array(FOND_PLACES)[fond_indices()]
    img = np.zeros((200, 320), np.int32)
    for i in range(FH):
        y = y0 + i
        r, ly = divmod(y, 25)
        for x in range(320):
            X = camera + x
            v = tuiles[carte[(X // 32) * RANGEES + r]][ly, X % 32]
            img[BANDEAU + i, x] = pal[v] if v else pal[f[i, (x + camera // 2) % 320]]
    if heros is not None:                # image `heros` (rang dans heros_images), devant le decor
        hi = heros_images()[heros]
        for ly in range(hi.shape[0]):
            for x in range(32):
                if hi[ly, x]:
                    img[BANDEAU + HEROS_Y + ly, HEROS_X + x] = pal[hi[ly, x]]
    rgb = np.stack([(img >> 8) & 15, (img >> 4) & 15, img & 15], -1).astype(np.uint8) * 17
    Image.fromarray(rgb).save(png)
    print(png)


if __name__ == "__main__":
    if len(sys.argv) > 1 and sys.argv[1] == "--figes":
        # --figes CAMERA Y0 SEUIL capture.png reference.png : differences hors des trous figes
        from PIL import Image
        cap, ref = [np.array(Image.open(f).convert("RGB")).astype(int) for f in sys.argv[5:7]]
        cap = cap[::2, ::2] if cap.shape[0] == 400 else cap
        d = ((cap + 8) // 17 != (ref + 8) // 17).any(axis=2)
        m = trous_figes(int(sys.argv[2], 0), int(sys.argv[3], 0), int(sys.argv[4]))
        print(f"{d.sum()} pixels differents, dont {(d & ~m).sum()} hors des trous figes ({m.sum()} pixels de trous)")
        sys.exit(1 if (d & ~m).any() else 0)
    if len(sys.argv) > 1 and sys.argv[1] == "--chateau":     # --chateau SORTIE : CHATEAU.BIN
        ecrire_chateau(sys.argv[2] if len(sys.argv) > 2 else "build/data")
        sys.exit(0)
    if len(sys.argv) > 1 and sys.argv[1] in ("--ref-chateau", "--ref-jet"):  # --ref-chateau / --ref-jet CAMERA Y0 png
        reference_chateau(int(sys.argv[2], 0), int(sys.argv[3], 0), sys.argv[4], sys.argv[1] == "--ref-jet")
        sys.exit(0)
    if len(sys.argv) > 1 and sys.argv[1] == "--ref":
        reference(int(sys.argv[2], 0), int(sys.argv[3], 0), sys.argv[4], int(sys.argv[5]) if len(sys.argv) > 5 else 0,
                  int(sys.argv[6]) if len(sys.argv) > 6 and int(sys.argv[6]) >= 0 else None,
                  int(sys.argv[7]) if len(sys.argv) > 7 else 1)
    else:
        a = sys.argv[2] if len(sys.argv) > 2 else "0"   # n : trous figes ; Rn : trous remplis
        ecrire(sys.argv[1] if len(sys.argv) > 1 else "build/data", int(a.lstrip("R")), a.startswith("R"))
