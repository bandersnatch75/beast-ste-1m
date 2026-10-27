"""Donnees des ecrans du jeu complet (BEAST1M.PRG, src/ecrans.inl) -> build/data :
- ecrans.h : police 5 x 7 du menu de l'ecran de titre de beast-falcon (make_assets.py POLICE_5X7), completee
  des chiffres 5-9, de J, W, X, Z et de quelques signes ; table des caracteres 32-95 (une ligne de 5 bits par
  rangee, bit 4 = colonne de gauche) ;
- TITREL.BIN : logo BEAST de l'ecran de titre (comme beast-falcon make_assets.py attract : page 2 du titre rouge
  $385b0 sans "by Reflections", couleurs de la copperlist $27a58 ligne par ligne), reduit a LOGO_ECHELLE ; ses
  pixels prennent les places 9-15 (indice de l'original 1-7 + 8 : les couleurs des arbres, inutiles dans le
  bandeau fixe de l'ecran de titre), une palette par ligne (7 couleurs) ; en-tete (mots) : groupes de 16 px,
  lignes, x, y, ligne du menu ; puis 8 mots par ligne du bandeau (BANDE lignes), puis par ligne et par groupe :
  masque et 4 plans ; puis le grand arbre de l'attract mode (objet, 3 couleurs : voir arbre()) ;
- CRANE.BIN : ecran de fin de partie (crane du Beast, comme beast-falcon crane8 : fichier $386b0, palette
  $3765a) ramene de 21 a 16 couleurs ; 16 mots de palette du STE puis 32000 octets (basse resolution) ;
- TABL16.BIN : (1 Mo, version disquettes) le grand tableau de l'intro en 16 couleurs (au lieu de TABLEAU.PCS) : meme
  source que make_intro.py, 320 x 240 coupe a 200 lignes, sans tramage ; format du crane ;
- CH<nom>.BIN : ecran de chargement (beast-falcon make_assets.py loading, loc_2a74e de l'original) : voir
  chargement().

Usage : make_ecrans.py <dossier de sortie>
"""
import os
import struct
import sys

import numpy as np
from PIL import Image

ICI = os.path.dirname(os.path.abspath(__file__))
FALCON = os.path.expanduser("~/Projets/beast-falcon")
sys.path.insert(0, os.path.join(FALCON, "tools-py"))
sys.path.insert(0, ICI)
import make_assets as fa  # noqa: E402
import make_intro  # noqa: E402

GLYPHES = {
    "5": ["11111", "10000", "11110", "00001", "00001", "10001", "01110"],
    "6": ["00110", "01000", "10000", "11110", "10001", "10001", "01110"],
    "7": ["11111", "00001", "00010", "00100", "01000", "01000", "01000"],
    "8": ["01110", "10001", "10001", "01110", "10001", "10001", "01110"],
    "9": ["01110", "10001", "10001", "01111", "00001", "00010", "01100"],
    "J": ["00111", "00010", "00010", "00010", "00010", "10010", "01100"],
    "W": ["10001", "10001", "10001", "10101", "10101", "10101", "01010"],
    "X": ["10001", "10001", "01010", "00100", "01010", "10001", "10001"],
    "Z": ["11111", "00001", "00010", "00100", "01000", "10000", "11111"],
    ":": ["00000", "01100", "01100", "00000", "01100", "01100", "00000"],
    "/": ["00001", "00001", "00010", "00100", "01000", "10000", "10000"],
    "-": ["00000", "00000", "00000", "11111", "00000", "00000", "00000"],
    ",": ["00000", "00000", "00000", "00000", "01100", "00100", "01000"],
    "!": ["00100", "00100", "00100", "00100", "00100", "00000", "00100"],
    "+": ["00000", "00100", "00100", "11111", "00100", "00100", "00000"],
    "'": ["00100", "00100", "01000", "00000", "00000", "00000", "00000"],
}


def police():
    p = dict(fa.FONT_5X7)
    p.update(GLYPHES)
    lignes = ["// genere par tools-py/make_ecrans.py - ne pas modifier",
              "// police 5 x 7 (menu de l'ecran de titre de beast-falcon) : caracteres 32-95, 7 rangees de 5 bits",
              "static const u8 police5x7[64][7] = {"]
    for code in range(32, 96):
        g = p.get(chr(code), ["00000"] * 7)
        lignes.append("\t{ " + ", ".join(f"0x{int(r, 2):02x}" for r in g) + f" }},\t// {chr(code)!r}")
    lignes.append("};")
    return "\n".join(lignes) + "\n"


def ste(c):
    """(r, v, b) 0-255 -> mot de couleur du STE."""
    m = 0
    for k, sh in zip(c, (8, 4, 0)):
        n = int(round(k / 17.0))
        m |= (((n & 1) << 3) | (n >> 1)) << sh
    return m


def planaire(idx):
    """indices (200, 320) -> 32000 octets, basse resolution (4 plans entrelaces)."""
    g = idx.reshape(200, 20, 16)
    bits = (g[..., None] >> np.arange(4)) & 1
    mots = (bits * (1 << np.arange(15, -1, -1))[None, None, :, None]).sum(2)
    return mots.astype(">u2").tobytes()


def crane():
    d = open(os.path.join(fa.EXTRACTED, "jeu", fa.SKULL_FILE), "rb").read()
    mem = open(os.path.join(fa.EXTRACTED, "mem_jeu.bin"), "rb").read()
    pal = struct.unpack(">32H", mem[fa.SKULL_PALETTE:fa.SKULL_PALETTE + 64])
    rgb = make_intro.amiga5(d, pal)
    q = Image.fromarray(rgb).quantize(16, method=Image.Quantize.MAXCOVERAGE, dither=Image.Dither.NONE)
    p = np.array(q.getpalette()[:48]).reshape(16, 3)
    idx = np.array(q, np.uint8)
    # noir en couleur 0 (bordures)
    noir = int(((p ** 2).sum(1)).argmin())
    if noir:
        p[[0, noir]] = p[[noir, 0]]
        idx = np.where(idx == 0, 255, idx)
        idx = np.where(idx == noir, 0, idx)
        idx = np.where(idx == 255, noir, idx).astype(np.uint8)
    return struct.pack(">16H", *[ste(c) for c in p]) + planaire(idx)


def tableau16():
    """Le tableau de l'intro (make_intro.TABLEAU) en 16 couleurs du STE, sans tramage (le tableau tient sur la
    disquette 1 : 31 Ko compresse) ; la plus sombre en couleur 0 (bordures)."""
    im = Image.open(make_intro.TABLEAU).convert("RGB").resize(make_intro.TABLEAU_TAILLE, Image.LANCZOS)
    t = (im.size[1] - 200) // 2
    im = im.crop((0, t, 320, t + 200))
    q0 = im.quantize(16, method=Image.Quantize.MEDIANCUT, dither=Image.Dither.NONE)
    p = (np.round(np.array(q0.getpalette()[:48]).reshape(16, 3) / 17) * 17).astype(int)   # (4 bits par composante)
    p = p[np.argsort((p ** 2).sum(1), kind="stable")]                                       # (la plus sombre : 0)
    pim = Image.new("P", (1, 1))
    pim.putpalette([int(x) for x in p.flatten()] + [0] * (768 - 48))
    idx = np.array(im.quantize(palette=pim, dither=Image.Dither.NONE), np.uint8)
    return struct.pack(">16H", *[ste(c) for c in p]) + planaire(idx)


# Fin du jeu (boss de la zone 10 abattu, beast-falcon ecran_felicitations) : "Congratulations", fichier $386a8, meme
# format que le crane (5 plans) mais seulement les couleurs 0-7 : indices tels quels ; palette $3769a (8 couleurs ;
# au-dela, des octets de code : pas utilises)
FELIC_FICHIER, FELIC_PALETTE = "386a8.bin", 0x3769A


def felic():
    d = open(os.path.join(fa.EXTRACTED, "jeu", FELIC_FICHIER), "rb").read()
    plans5 = np.frombuffer(d[:40000], ">u2").reshape(5, 200, 20)
    bits = np.unpackbits(plans5.astype(">u2").view(np.uint8).reshape(5, 200, 40), axis=2)
    idx = sum(bits[k].astype(np.uint8) << k for k in range(5))
    assert idx.max() < 8, idx.max()
    mem = open(os.path.join(fa.EXTRACTED, "mem_jeu.bin"), "rb").read()
    pal = list(struct.unpack(">8H", mem[FELIC_PALETTE:FELIC_PALETTE + 16])) + [0] * 8
    return struct.pack(">16H", *[ste12(c & 0xFFF) for c in pal]) + planaire(idx)


# --- Ecran de chargement (beast-falcon make_assets.py loading, docs/analysis.md) : image 224 x 117 en
# basse resolution (x 48, y 20 : centree) et texte qui defile sous elle, en haute resolution sur l'Amiga (1 plan,
# lignes 175-190, 2 px par VBL) : sur le STE en moyenne resolution (640 px, la ligne 175 change de resolution par
# la liste d'affichage). Texte precalcule en une bande de 16 lignes (1 bit par pixel) : a la VBL t, les 576 pixels
# visibles (x 32 a 607) sont les bits 2t + 2 a 2t + 577 de la bande.
# Couleurs : l'image du marais en a 20 (jusqu'a 19 sur une ligne, autour de la creature) : 4 fusions, choisies par
# un calcul glouton (pixels x distance au carre) en gardant deux rouges pour l'oeil de la creature.
CHARG_FUSIONS = {"marais": {0xF00: 0xA00, 0x700: 0x500, 0x321: 0x311, 0xB88: 0xA77}}
CHARG_TEXTE_COUL = 0x754       # COLOR01 de la bande haute resolution ($28490)
CHARG_ECRANS = {"MARAIS": "marais",   # fichier CH<nom>.BIN -> texte (fa.LOAD_TXTS)
                "PUITE": "puits_entree", "PUITC": "puits_cle", "PUITS": "puits_sortie",
                "ARBRE": "arbre_entree", "ARBRS": "arbre_sortie",
                "CHATE": "chateau_entree", "CHATT": "chateau_torche", "CHATS": "chateau_sortie",
                "JETS": "jet_sortie"}
# noms des textes dans beast-falcon (fa.LOAD_TXTS, en anglais depuis 2026-10-27)
FALCON_TXT = {"marais": "marsh", "puits_entree": "well_entry", "puits_cle": "well_key", "puits_sortie": "well_exit",
              "arbre_entree": "tree_entry", "arbre_sortie": "tree_exit", "chateau_entree": "castle_entry",
              "chateau_torche": "castle_torch", "chateau_sortie": "castle_exit", "jet_sortie": "jet_exit"}
FALCON_IMG = {"marsh": "marais", "well": "puits", "tree": "arbre", "castle": "chateau"}  # image -> nom ici


def ste12(c):
    """couleur de l'Amiga (12 bits) -> mot de couleur du STE (bit de poids faible en tete de chaque composante)."""
    return sum((((n & 1) << 3) | (n >> 1)) << sh for n, sh in (((c >> 8) & 15, 8), ((c >> 4) & 15, 4), (c & 15, 0)))


def chargement(texte):
    """-> CH<nom>.BIN (mots) : 16 couleurs de l'image, couleur du texte, octets par ligne de la bande (B), derniere VBL
    de l'ecran ; image (117 lignes de 14 groupes : 4 plans entrelaces) ; bande du texte (16 lignes de B octets)."""
    import planar
    _, fimg, dec = next(t for t in fa.LOAD_TXTS if t[0] == FALCON_TXT[texte])
    img = FALCON_IMG[fimg]
    f = open(os.path.join(fa.EXTRACTED, "jeu", fa.LOAD_IMAGES[fimg]), "rb").read()
    pal = list(struct.unpack(">32H", f[:64]))
    idx = planar.planar_to_indices(f[64:], 224, 117, 5)
    fus = CHARG_FUSIONS.get(img)
    if fus is None:                                 # fusions gloutonnes : la paire de moindre cout (pixels de la couleur
        fus = {}                                    #  fusionnee x distance au carre) jusqu'a 16 couleurs (noir compris)
        cnt = {}
        for i, n in zip(*np.unique(idx, return_counts=True)):
            cnt[pal[i]] = cnt.get(pal[i], 0) + int(n)
        cnt.pop(0, None)
        rgb3 = lambda c: np.array([(c >> 8) & 15, (c >> 4) & 15, c & 15])
        while len(cnt) + 1 > 16:
            a_, b_ = min(((a, b) for a in cnt for b in cnt if a != b),
                         key=lambda ab: cnt[ab[0]] * int(((rgb3(ab[0]) - rgb3(ab[1])) ** 2).sum()))
            fus = {k: (b_ if v == a_ else v) for k, v in fus.items()}
            fus[a_] = b_
            cnt[b_] += cnt.pop(a_)
        print(f"chargement {texte} : fusions " + ", ".join(f"{a:03x}->{b:03x}" for a, b in fus.items()))
    coul = []                                       # couleurs gardees, noir (bordures) en tete
    for c in [0] + [pal[i] for i in sorted(set(idx.ravel().tolist()))]:
        c = fus.get(c, c)
        if c not in coul:
            coul.append(c)
    assert len(coul) <= 16, f"{img} : {len(coul)} couleurs"
    coul += [0] * (16 - len(coul))
    vers = np.array([coul.index(fus.get(c, c)) if fus.get(c, c) in coul else 0 for c in pal], np.uint8)
    g = vers[idx].reshape(117, 14, 16)
    bits = (g[..., None] >> np.arange(4)) & 1
    image = (bits * (1 << np.arange(15, -1, -1))[None, None, :, None]).sum(2).astype(">u2").tobytes()
    # texte (comme beast-falcon) : lettre posee a la VBL tp au bit 608 + 2 tp de la bande
    police = open(os.path.join(fa.EXTRACTED, "jeu", "385d8.bin"), "rb").read()
    minus = np.unpackbits(np.frombuffer(police[:640], np.uint8)).reshape(16, 320)
    majus = np.unpackbits(np.frombuffer(police[640:], np.uint8)).reshape(16, 416)
    lettres, t = [], 0
    for c in f[fa.LOAD_TXT_OFFSET + dec:]:
        if c == 0xFF:
            break
        if c >= 0x40:
            gl, duree = majus[:, (c - 0x40) * 16:(c - 0x40) * 16 + 16], 8
        else:
            gl, duree = minus[:, c * 10:c * 10 + 10], 5
        lettres.append((t, gl))
        t += duree
    fin = t + fa.LOAD_END_AFTER
    larg = (2 * fin + 2 + fa.LOAD_VISIBLE + 32 + 15) // 16 * 16
    bande = np.zeros((16, larg), np.uint8)
    for tp, gl in lettres:
        x = fa.LOAD_PUT - fa.LOAD_VISIBLE0 + 2 * tp
        bande[:, x:x + gl.shape[1]] |= gl
    print(f"chargement {texte} : {len([c for c in coul if c])} couleurs, {len(lettres)} lettres, fin a la VBL {fin}")
    return (struct.pack(">16H", *[ste12(c) for c in coul]) + struct.pack(">3H", ste12(CHARG_TEXTE_COUL), larg // 8, fin)
            + image + np.packbits(bande, axis=1).tobytes())


DISQUE_TEXTES = ["Please insert disk one", "Please insert disk two", "Please insert disk three"]


def disque():
    """DISQUE.BIN (version disquettes, src/ecrans.inl disque_attendre) : couleur du texte (mot), puis pour chaque
    disquette une bande fixe de 16 lignes de 36 mots (576 pixels, x 32 a 607 en moyenne resolution) : le message
    centre, dans la police des ecrans de chargement (majuscules 16 px, minuscules et espace 10 px)."""
    police = open(os.path.join(fa.EXTRACTED, "jeu", "385d8.bin"), "rb").read()
    minus = np.unpackbits(np.frombuffer(police[:640], np.uint8)).reshape(16, 320)
    majus = np.unpackbits(np.frombuffer(police[640:], np.uint8)).reshape(16, 416)
    out = struct.pack(">H", ste12(CHARG_TEXTE_COUL))
    for texte in DISQUE_TEXTES:
        gl = []
        for ch in texte:
            if ch.isupper():
                k = ord(ch) - ord("A")
                gl.append(majus[:, k * 16:k * 16 + 16])
            else:
                k = 26 if ch == " " else ord(ch) - ord("a")
                gl.append(minus[:, k * 10:k * 10 + 10])
        larg = sum(g.shape[1] for g in gl)
        bande = np.zeros((16, 576), np.uint8)
        x = (576 - larg) // 2
        for g in gl:
            bande[:, x:x + g.shape[1]] |= g
            x += g.shape[1]
        out += np.packbits(bande, axis=1).tobytes()
    return out


BANDE = 97                     # bandeau fixe de l ecran de titre (ciel fige, lune, logo) : lignes 0-96 (tout le ciel)
LOGO_ECHELLE = 0.70
LOGO_Y = 1
MENU_Y = 150                   # ligne du menu (police 5 x 7) : objet sur les montagnes qui defilent, comme beast-falcon
                               #  (ATTRACT_MENU_Y) ; la version 10 lignes plus bas, a droite
CIEL_AAA_PLACE = 2             # place du gris aaa du ciel (lignes du bandeau)
DIRIGEABLE_COUL = [0x345, 0x456, 0x567]  # places 8-10 du bandeau : le gros dirigeable (beast-falcon GROS_DIRIGEABLE)
ARBRE_ECHELLE = 0.7            # grand arbre reduit : en entier sous le bandeau, pose au sol (ligne 174)
ARBRE_SOL = 175
ARBRE_COUL = 3                 # grand arbre de l'attract mode (beast-falcon ATTRACT_ARBRE) : places 9-11 sous le
                               #  bandeau (sans premier plan, les places des arbres de la plaine sont libres)


def logo():
    import amiga_screen as a_s
    from planar import planar_to_indices
    mem = open(os.path.join(fa.STATE, f"{fa.ATTRACT_STATE}.bin"), "rb").read()
    pals = a_s.line_palettes(mem, 0x27A58)
    titre = planar_to_indices(open(os.path.join(fa.EXTRACTED, "jeu", "385b0.bin"), "rb").read(),
                              672, fa.ATTRACT_TITLE_H, 3)
    p2 = titre[:fa.ATTRACT_LOGO_H, 336:].copy()
    y0, x0, x1 = fa.ATTRACT_BY                      # "by" efface, sauf le trait du logo
    by = np.zeros(p2.shape, bool)
    by[y0:, x0:x1] = True
    by[117:119, :132] = False
    p2[by] = 0
    ys, xs = np.nonzero(p2)
    p2 = p2[ys.min():ys.max() + 1, xs.min():xs.max() + 1]
    sy0 = ys.min()
    h0, w0 = p2.shape
    rgba = np.zeros((h0, w0, 4), np.uint8)
    for y in range(h0):
        for k in range(1, 8):
            c = pals[sy0 + y][k]
            rgba[y][p2[y] == k] = [((c >> 8) & 15) * 17, ((c >> 4) & 15) * 17, (c & 15) * 17, 255]
    w, h = round(w0 * LOGO_ECHELLE), round(h0 * LOGO_ECHELLE)
    r = np.array(Image.fromarray(rgba, "RGBA").resize((w, h), Image.LANCZOS)).astype(np.int32)
    xc = (320 - w) // 2                         # centre au pixel pres : decalage dans le premier groupe
    x = xc & ~15
    dx = xc - x
    ng = (dx + w + 15) // 16
    idx = np.zeros((h, 16 * ng), np.uint8)
    lignes = []
    rvb = lambda c: [((c >> 8) & 15) * 17, ((c >> 4) & 15) * 17, (c & 15) * 17]  # noqa: E731
    for y in range(h):
        sy = min(h0 - 1, int(round(y / LOGO_ECHELLE)))
        pal = [pals[sy0 + sy][k] for k in range(1, 8)]
        # couleurs du logo : 3-7 de l'original dans les places 11-15 ; 1 (aaa, 24 pixels) : le gris aaa du ciel (place
        # 2) ; 2 (degrade de la copperlist, 36 pixels) : la plus proche des autres. Places 8-10 du bandeau : les bleus
        # du gros dirigeable (DIRIGEABLE_COUL)
        cibles = [(CIEL_AAA_PLACE, 0xAAA)] + [(11 + j, pal[2 + j]) for j in range(5)]
        lignes.append([ste(rvb(c)) for c in DIRIGEABLE_COUL + [c for _, c in cibles[1:]]])
        cc = np.array([rvb(c) for _, c in cibles])
        opaque = r[y, :, 3] > 110
        d = (((r[y, :, None, :3] - cc[None, :, :]) ** 2).sum(2))
        k = np.array([p for p, _ in cibles])[d.argmin(1)]
        idx[y, dx:dx + w][opaque] = k[opaque]
    pl = []
    for y in range(BANDE):
        pl.append(lignes[min(max(y - LOGO_Y, 0), h - 1)])
    assert LOGO_Y + h <= BANDE, f"logo trop haut ({h} lignes)"
    g = idx.reshape(h, ng, 16)
    bits = (g[..., None] >> np.arange(4)) & 1
    plans = (bits * (1 << np.arange(15, -1, -1))[None, None, :, None]).sum(2)     # [y][g][plan]
    masque = ((g > 0) * (1 << np.arange(15, -1, -1))[None, None, :]).sum(2)
    donnees = np.concatenate([masque[..., None], plans], 2)
    print(f"logo : {16 * ng} x {h} en ({x}, {LOGO_Y})")
    return (struct.pack(">5H", ng, h, x, LOGO_Y, MENU_Y) + np.array(pl, np.uint16).astype(">u2").tobytes()
            + donnees.astype(">u2").tobytes() + arbre() + ciel())


def ciel():
    """Lune du ciel (beast-falcon SPRITES_CIEL : derriere les nuages ; pas les dirigeables, trop couteux a redessiner)
    et gros dirigeable (essai, fixe) -> mot 2, puis pour chacun largeur, hauteur, x, y, puis un mot par pixel : $8000 | couleur $0RGB, ou 0."""
    y0, y1, x0, x1 = fa.SPRITES_SKY["moon"]
    m, a = fa.sprite_crop("chip_v2", y0, y1, x0, x1)
    objets = [(m, a, x0 + fa.SKY_SHIFT_X, y0)]
    etat, y0, y1, x0, x1, numeros = fa.BIG_AIRSHIP     # (essai : gros dirigeable fixe, x choisi par le code)
    m, a = fa.sprite_crop(etat, y0, y1, x0, x1, numeros)
    objets.append((m, a, 0, y0))
    b = struct.pack(">H", len(objets))
    for m, a, x, y in objets:
        h, w = a.shape
        b += struct.pack(">4H", w, h, x, y) + np.where(a, 0x8000 | m, 0).astype(">u2").tobytes()
    return b


def arbre():
    """Grand arbre de l'attract mode (sprites $33ae8, etat titre2 : beast-falcon ATTRACT_ARBRE, 128 x 105, 3
    couleurs) -> mots : groupes w, lignes, y, 3 couleurs du STE (places 9-11) ; puis l'objet (format de
    make_objets.py : lignes de w + 2 groupes, le premier vide) : masque, puis 4 plans."""
    etat, y0, y1, x0, x1 = fa.ATTRACT_TREE
    mots, alpha = fa.sprite_crop(etat, y0, y1, x0, x1, cop=0x27A58)
    coul = sorted({int(c) for c in mots[alpha]}, key=lambda c: -int((mots[alpha] == c).sum()))
    assert len(coul) <= ARBRE_COUL, f"arbre : {len(coul)} couleurs"
    # reduction : RVBA lisse, puis chaque pixel opaque vers la plus proche des 3 couleurs
    rgba = np.zeros(alpha.shape + (4,), np.uint8)
    rgba[..., 0] = ((mots >> 8) & 15) * 17
    rgba[..., 1] = ((mots >> 4) & 15) * 17
    rgba[..., 2] = (mots & 15) * 17
    rgba[..., 3] = alpha * 255
    h0, w0 = alpha.shape
    hh, ww = round(h0 * ARBRE_ECHELLE), round(w0 * ARBRE_ECHELLE)
    r = np.array(Image.fromarray(rgba, "RGBA").resize((ww, hh), Image.LANCZOS)).astype(np.int32)
    alpha = r[..., 3] > 110
    cc = np.array([[((c >> 8) & 15) * 17, ((c >> 4) & 15) * 17, (c & 15) * 17] for c in coul])
    k = (((r[..., None, :3] - cc[None, None]) ** 2).sum(3)).argmin(2)
    mots = np.array(coul)[k]
    y0 = ARBRE_SOL - hh
    w = (ww + 15) // 16
    idx = np.zeros((hh, 16 * (w + 2)), np.uint8)
    for k, c in enumerate(coul):
        idx[:, 16:16 + ww][alpha & (mots == c)] = 9 + k
    g = idx.reshape(hh, w + 2, 16)
    bits = (g[..., None] >> np.arange(4)) & 1
    plans = (bits * (1 << np.arange(15, -1, -1))[None, None, :, None]).sum(2)
    masque = ((g > 0) * (1 << np.arange(15, -1, -1))[None, None, :]).sum(2)
    coul += [0] * (ARBRE_COUL - len(coul))
    ste3 = [ste([((c >> 8) & 15) * 17, ((c >> 4) & 15) * 17, (c & 15) * 17]) for c in coul]
    print(f"arbre : {ww} x {hh}, couleurs {[hex(c) for c in coul]}")
    return (struct.pack(">3H", w, hh, y0) + struct.pack(f">{ARBRE_COUL}H", *ste3)
            + masque.astype(">u2").tobytes() + plans[:, 1:w + 1].astype(">u2").tobytes())


def main():
    sortie = sys.argv[1]
    os.makedirs(sortie, exist_ok=True)
    with open(os.path.join(sortie, "ecrans.h"), "w") as f:
        f.write(police())
    with open(os.path.join(sortie, "CRANE.BIN"), "wb") as f:
        f.write(crane())
    with open(os.path.join(sortie, "FELIC.BIN"), "wb") as f:
        f.write(felic())
    with open(os.path.join(sortie, "TABL16.BIN"), "wb") as f:
        f.write(tableau16())
    with open(os.path.join(sortie, "TITREL.BIN"), "wb") as f:
        f.write(logo())
    with open(os.path.join(sortie, "DISQUE.BIN"), "wb") as f:
        f.write(disque())
    with open(os.path.join(sortie, "titre.h"), "w") as f:
        f.write("// genere par tools-py/make_ecrans.py - ne pas modifier\n")
        f.write(f"static const s16 TITRE_BANDE = {BANDE};\t\t// bandeau fixe de l'ecran de titre (lignes)\n")
    for nom, texte in CHARG_ECRANS.items():
        with open(os.path.join(sortie, f"CH{nom}.BIN"), "wb") as f:
            f.write(chargement(texte))
    print("ecrans.h, titre.h, CRANE.BIN, FELIC.BIN, TABL16.BIN, TITREL.BIN, CH*.BIN")


if __name__ == "__main__":
    main()
