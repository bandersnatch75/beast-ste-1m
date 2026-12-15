"""Objets de la plaine (STE) -> build/data/OBJETS.BIN + objets.h : heros, affichage de l'energie,
ennemis (systemes A et B de l'original), creatures, pieges, message WELCOME, et leurs tables.

Les images sont dessinees par le Blitter (src/objets.s), decalees au dessin : pas de versions
decalees (la memoire est le facteur limitant, 4 Mo). Le masque est decale par le Blitter dans un
tampon, puis sert de masque de fin, ligne par ligne.

Couleurs : une image en couleurs de l'original ($0RGB) est convertie, pour chaque zone de palette
(ZONES : lignes ou les couleurs de la palette ne changent pas, voir make_plaine.py), vers la
couleur la plus proche parmi les places stables de la zone : 4 variantes, choisies ligne par ligne
au dessin selon la ligne de l'ecran. Les ennemis des systemes A et B sont dans les couleurs du
premier plan de l'original (1-7 -> places 9-15, les memes sur les lignes 0-174) : une variante.

Format de OBJETS.BIN (gros-boutiste), offsets en tete (mots longs) : voir objets.h.
- IMG : par image, 24 octets : mots largeur w (groupes de 16 px), hauteur h ; longs decalage du
  masque, puis des plans de chaque zone (variantes identiques partagees) dans DATA.
- DATA : plans [ligne][groupe 0..w+1][4 plans] ; masque [ligne][groupe 0..w+1] (1 = pixel de
  l'image). Groupes 0 et w + 1 vides (lus par le Blitter quand il decale l'image).
- ENB : systemes B (zones 0 et 4) et A de la plaine, format enb8.bin de beast-falcon (make_assets.py enb_bin),
  sans les images : dans les en-tetes d'images (largeur, hauteur, taille, decalage), le decalage
  est le rang de l'image dans IMG.
- CREA : creatures, format creatures8.bin de beast-falcon (make_assets.py creatures), zones 0 et 4,
  monstre de la statue, "LIGHT!" ; decalages d'images remplaces par les rangs dans IMG (pas d'images).
- SAUT, MORT, CHUTE : tables du saut, de la mort et de la chute des debris (comme beast-falcon).
- PALS : couleurs 9-15 (premier plan) de l'eclair (obstacle touche), puis de l'explosion.
- PP : palettes du premier plan selon la position : mots nombre de palettes, de passages, rang de
  la palette du depart ; palettes (7 mots : couleurs 9-15) ; passages (mots base, palette a
  droite, a gauche).
Usage : python tools-py/make_objets.py [sortie]   (defaut build/data)
"""
import os
import struct
import sys

import numpy as np

FALCON = os.path.expanduser("~/Projets/beast-falcon")
sys.path.insert(0, os.path.join(FALCON, "tools-py"))
sys.path.insert(0, os.path.dirname(__file__))
import hero_img as h  # noqa: E402
import make_assets as ma  # noqa: E402
import make_plaine as mp  # noqa: E402

ETAT = os.path.join(FALCON, "assets", "etat")
JEU = os.path.join(FALCON, "assets", "extracted", "jeu")
AP_H = 175

# --- palettes des zones ----------------------------------------------------------------------


# zones de palette des objets : ciel, bas du ciel (ombres du heros, make_plaine.py CIEL_BAS),
# montagnes, herbe haute (le degrade des montagnes, place 1, et la place rouge des lignes de WELCOME
# ne coupent pas : places instables dans leur zone)
ZONES = [(0, 76), (76, 97), (97, 170), (170, 175)]
ZONES_DIR = 4  # decalages de plans par image dans IMG
IMG_ENTREE = 28  # octets par image dans IMG : w, h, masque, 4 variantes, dx, dy (coin du recadrage)
RECADRE = os.environ.get("OBJETS_RECADRE", "1") != "0"
PLACES_ARBRES = range(9, 16)  # couleurs du premier plan : changent selon la position (palettes de l'original)


def zones_palette(pal):
    """[(y0, y1, {place: couleur})] : places stables (meme couleur sur toutes les lignes) de chaque
    zone, sans celles des arbres."""
    return [(y0, y1, {k: int(pal[y0, k]) for k in range(16) if k not in PLACES_ARBRES
                      and all(pal[y, k] == pal[y0, k] for y in range(y0, y1))}) for y0, y1 in ZONES]


def dist(a, b):
    return sum((((a >> s) & 15) - ((b >> s) & 15)) ** 2 for s in (0, 4, 8))


def proche(stables, c):
    return min(stables, key=lambda k: (dist(stables[k], c), k))


# --- images ------------------------------------------------------------------------------------


def plans4(idx):
    """Indices (..., 16) -> 4 mots de plan (..., 4)."""
    bits = (idx[..., None, :].astype(np.uint16) >> np.arange(4)[:, None]) & 1
    return (bits << np.arange(15, -1, -1).astype(np.uint16)).sum(-1).astype(">u2")


# zone des images ajoutees (version 1 Mo : objets_zones.bin, compacte.py objets1m) : None = toujours en memoire, 0 ou 4 :
# celles des creatures et ennemis d'une seule zone (chargees au passage de zone)
ZONE_IMG = None


class Images:
    def __init__(self, zones):
        self.zones = zones
        self.dir, self.data = [], bytearray()
        self.zone_img = []

    def ajouter_indices(self, variantes, alpha):
        """variantes : [(h, W) indices STE 0-15] (une, ou une par zone) ; alpha (h, W) : pixels de
        l'image. -> rang. Masque : lignes de w + 2 groupes, un groupe vide avant (le Blitter lit le mot
        precedent : FXSR) et apres (decalee, l'image deborde d'un groupe) ; plans : lignes de w groupes
        (ce que le Blitter y lit hors de l'image est coupe par le masque decale). Variantes identiques
        partagees."""
        # recadrage sur les pixels de l'image (OBJETS_RECADRE=0 : boites entieres) : coin (dx, dy) dans le repertoire
        dx = dy = 0
        if RECADRE and alpha.any():
            ys, xs = np.nonzero(alpha)
            dy, dx = int(ys.min()), int(xs.min())
            alpha = alpha[dy:ys.max() + 1, dx:xs.max() + 1]
            variantes = [ind[dy:dy + alpha.shape[0], dx:dx + alpha.shape[1]] for ind in variantes]
        hh, ww = alpha.shape
        w = (ww + 15) // 16
        o_var, faits = [], {}
        for ind in variantes:
            large = np.zeros((hh, 16 * (w + 2)), np.uint8)
            large[:, 16:16 + ww] = np.where(alpha, ind, 0)
            b = plans4(large.reshape(hh, w + 2, 16))[:, 1:w + 1].tobytes()	# (plans : sans les groupes de bord)
            if b not in faits:
                faits[b] = len(self.data)
                self.data += b
            o_var.append(faits[b])
        o_var += [o_var[-1]] * (ZONES_DIR - len(o_var))
        o_m = len(self.data)
        op = np.zeros((hh, 16 * (w + 2)), np.uint8)
        op[:, 16:16 + ww] = alpha
        self.data += plans4(op.reshape(hh, w + 2, 16))[..., 0].tobytes()
        self.dir.append(struct.pack(">HHL4Lhh", w, hh, o_m, *o_var, dx, dy))
        self.zone_img.append(ZONE_IMG)
        return len(self.dir) - 1

    def ajouter_couleurs(self, mots, alpha, places=None, zones=None):
        """Image en couleurs $0RGB (alpha : pixels) -> une variante par zone de palette (ou une
        seule, dans les places donnees). zones : rangs des zones ou l'image peut se montrer (les
        autres prennent la variante de la plus proche : memoire)."""
        if zones is not None:
            vs = {z: self.ajouter_couleurs_z(mots, alpha, self.zones[z][2]) for z in zones}
            return self.ajouter_indices([vs[min(zones, key=lambda z: abs(z - k))]
                                         for k in range(len(self.zones))], alpha)
        variantes = []
        for st in [places] if places else [st for _, _, st in self.zones]:
            variantes.append(self.ajouter_couleurs_z(mots, alpha, st))
        return self.ajouter_indices(variantes, alpha)

    def ajouter_couleurs_z(self, mots, alpha, st):
        """Indices de l'image dans les places st (couleur la plus proche)."""
        cache = {}
        ind = np.zeros(mots.shape, np.uint8)
        for (y, x) in zip(*np.nonzero(alpha)):
            c = int(mots[y, x])
            if c not in cache:
                cache[c] = proche(st, c)
            ind[y, x] = cache[c]
        return ind

    def ajouter_pal(self, ind, pal, zones=None):
        """Indices (0 = transparent) dans la palette pal ($0RGB) -> rang."""
        pal = np.array(pal, np.int32)
        return self.ajouter_couleurs(pal[ind], ind > 0, zones=zones)


# --- heros -------------------------------------------------------------------------------------
HEROS_IMAGES = [0, 1, 2, 3, 4, 5, 6, 19, 24, 25, 20, 21, 31, 32, 7, 8, 9, 12, 13, 14, 15, 16, 22, 23]
HEROS_MORTS = (20, 21, 31, 32)  # grises (mort) seulement
ZONES_HEROS = [1, 2, 3]  # lignes 80 (haut du saut) a 174
# (rangs comme beast-falcon : HEROS8_SAUT 7, TROIS_QUARTS 8, FACE 9, mort 10-13, POING_A 14...)
HEROS_RANGS = {"SAUT": 7, "TROIS_QUARTS": 8, "FACE": 9, "MORT": 10, "POING_A": 14, "POING_B": 15,
               "POING": 16, "BAS_A": 17, "BAS": 18, "PBAS_A": 19, "PBAS_B": 20, "PBAS": 21,
               "PIED_A": 22, "PIED": 23, "COURSE": 6}


def heros(imgs, cst):
    hmem = bytes(0x20000) + open(os.path.join(JEU, "385f0.bin"), "rb").read()
    frames = [h.frame16(hmem, 0x20004 + i * 2 * h.FRAME) for i in HEROS_IMAGES]
    gris = [ma.HERO_DEATH.get(c, c) for c in ma.HERO_PAL]
    r0 = None
    for sens in (False, True):
        for i, f in zip(HEROS_IMAGES, frames):
            r = imgs.ajouter_pal(np.fliplr(f) if sens else f, gris if i in HEROS_MORTS else ma.HERO_PAL,
                                 ZONES_HEROS)
            r0 = r if r0 is None else r0
    cst["OB_HEROS"] = r0
    cst["OB_HEROS_NB"] = len(HEROS_IMAGES)
    for k, v in HEROS_RANGS.items():
        cst[f"HEROS_{k}"] = v
    # extensions (le poing qui depasse du corps : 3e paire de sprites, 16 px)
    exts = []
    for i in sorted(ma.HERO8_EXTENSIONS):
        adr = ma.HERO8_EXTENSIONS[i]
        e = np.zeros((h.H, 16), np.uint8)
        for k in range(2):
            raw = np.frombuffer(hmem[adr + 4 + k * h.BAND:adr + 4 + k * h.BAND + h.H * 4], ">u2")
            raw = raw.reshape(h.H, 2).astype(np.int64)
            bits = (raw[:, :, None] >> np.arange(15, -1, -1)) & 1
            e |= ((bits[:, 0] | (bits[:, 1] << 1)) << (2 * k)).astype(np.uint8)
        exts.append((i, e))
    r0 = None
    for sens in (False, True):
        for i, e in exts:
            r = imgs.ajouter_pal(np.fliplr(e) if sens else e, ma.HERO_PAL, ZONES_HEROS)
            r0 = r if r0 is None else r0
    cst["OB_EXT"] = r0
    cst["OB_EXT_NB"] = len(exts)
    for k, (i, _) in enumerate(exts):
        cst[f"HEROS_EXT_{HEROS_IMAGES.index(i)}"] = k
    # couleur du flash (heros blanc) dans chaque zone : la plus claire
    for z, (y0, _, st) in enumerate(imgs.zones):
        cst[f"FLASH_Z{z}"] = proche(st, 0xFFF)
        if y0 == 97:  # montagnes : pas de blanc ; la place du pagne devient blanche pendant le flash
            cst[f"FLASH_Z{z}"] = 8  # (plaine.cpp, FLASH_PLACE)


# --- affichage de l'energie --------------------------------------------------------------------


# places 0-7 du bandeau : noir, fond du cadran, contour, fond du bandeau (bleu du ciel, demande du proprietaire),
# aiguille, trace (2 magentas), points rouges
BANDEAU_PAL = [0x000, 0x005, 0x660, 0x678, 0x66B, 0xB0B, 0x606, 0xC00]
BANDEAU_FOND = 3
# places 8-15 du bandeau : degrade des chiffres (une place toutes les 2 lignes ; 9-15 sont celles des arbres sur les
# lignes suivantes, reecrites a la ligne 22 : plaine.cpp) ; bruns du fonce au clair (lisibles sur le ciel ; l'original :
# du bleu au brun, une couleur par ligne)
BANDEAU_DEGRADE = [0x321, 0x432, 0x543, 0x654, 0x765, 0x876, 0x987, 0xA98]


def hud(imgs, cst):
    e5 = open(os.path.join(ETAT, "etat5.bin"), "rb").read()
    pal5 = mp.line_palettes(e5, 0x1EE66)

    def bits(adr, n):
        w = np.frombuffer(e5[adr + 4:adr + 4 + 4 * n], ">u2").reshape(n, 2).astype(int)
        b = (w[:, :, None] >> np.arange(15, -1, -1)) & 1
        return b[:, 0] | (b[:, 1] << 1)

    # places des lignes 0-14 (make_plaine.py, HUD_*) : contour et fond du cadran, chiffres (une couleur)
    places = {k: int(imgs.pal[0, k]) for k in range(16) if k not in PLACES_ARBRES and k != mp.PLACES['chiffres']}

    def image(ind, y0):
        mots = np.zeros(ind.shape, np.int32)
        for y in range(ind.shape[0]):
            for x in range(16):
                if ind[y, x]:
                    mots[y, x] = pal5[y0 + y][16 + ind[y, x]]
        return imgs.ajouter_couleurs(mots, ind > 0, places)

    def chiffre(ind):
        return imgs.ajouter_indices([np.where(ind > 0, mp.PLACES['chiffres'], 0).astype(np.uint8)], ind > 0)
    cst["OB_CHIFFRES"] = chiffre(bits(0x594F0, 14))
    for u in range(1, 10):
        chiffre(bits(0x594F0 + u * 0x40, 14))
    cst["OB_COEUR"] = image(bits(ma.HUD_HEART, 15) | (bits(ma.HUD_HEART + 0x44, 15) << 2), 0)
    for k in range(1, ma.HUD_HEART_IMAGES):
        a2 = ma.HUD_HEART + k * 0x88
        image(bits(a2, 15) | (bits(a2 + 0x44, 15) << 2), 0)
    cst["OB_COEUR_NB"] = ma.HUD_HEART_IMAGES
    cst["HUD_DIZ_X"], cst["HUD_UNI_X"], cst["HUD_COEUR_X"] = ma.HUD_TENS_X, ma.HUD_UNITS_X, ma.HUD_HEART_X
    cst["HUD_CHIFFRES_Y"] = 1
    # bandeau fixe (plaine.cpp, BANDEAU) : sa palette (places 1-8 ; 9-15 : celles des arbres, ecrites
    # par la ligne 0) et le compteur dans ces couleurs : fond du cadran, contour, aiguille (les 2 bleus
    # de l'original en un), trace (2 magentas), points rouges, chiffres (degrade en deux tons : place 8)
    places_b = {k: c for k, c in enumerate(BANDEAU_PAL) if k != BANDEAU_FOND}
    deg = np.array([8 + (ly * len(BANDEAU_DEGRADE)) // 14 for ly in range(14)], np.uint8)[:, None]
    for u in range(10):
        ind = bits(0x594F0 + u * 0x40, 14)
        r = imgs.ajouter_indices([np.where(ind > 0, deg, 0).astype(np.uint8)], ind > 0)
        if u == 0:
            cst["OB_BCHIFFRES"] = r

    def image_b(ind):
        mots = np.zeros(ind.shape, np.int32)
        for y in range(ind.shape[0]):
            for x in range(16):
                if ind[y, x]:
                    mots[y, x] = pal5[y][16 + ind[y, x]]
        return imgs.ajouter_couleurs(mots, ind > 0, places_b)
    cst["OB_BCOEUR"] = image_b(bits(ma.HUD_HEART, 15) | (bits(ma.HUD_HEART + 0x44, 15) << 2))
    for k in range(1, ma.HUD_HEART_IMAGES):
        a2 = ma.HUD_HEART + k * 0x88
        image_b(bits(a2, 15) | (bits(a2 + 0x44, 15) << 2))
    # icone de la torche (zone 4, $3c328 recopiee dans les sprites 6-7 de l'affichage : lignes 1-14, x 280,
    # couleurs 16-31 du haut de l'ecran), dans les couleurs du bandeau
    z4 = open(os.path.join(ETAT, f"{ma.ZONE4_STATE}.bin"), "rb").read()
    w_ = np.frombuffer(z4[ma.HUD_TORCH:ma.HUD_TORCH + 112], ">u2").reshape(2, 14, 2).astype(int)
    b_ = (w_[..., None] >> np.arange(15, -1, -1)) & 1
    ind = (b_[0, :, 0] | (b_[0, :, 1] << 1)) | ((b_[1, :, 0] | (b_[1, :, 1] << 1)) << 2)
    mots = np.zeros(ind.shape, np.int32)
    for y in range(ind.shape[0]):
        for x in range(16):
            if ind[y, x]:
                mots[y, x] = pal5[1 + y][16 + ind[y, x]]
    cst["OB_BTORCHE"] = imgs.ajouter_couleurs(mots, ind > 0, places_b)
    cst["HUD_TORCHE_X"], cst["HUD_TORCHE_Y"] = ma.HUD_TORCH_X, 1
    cst["BANDEAU_PAL"] = "{ " + ", ".join(f"0x{mp.ste(c):03x}" for c in BANDEAU_PAL[1:]) + " }"
    cst["BANDEAU_DEGRADE"] = "{ " + ", ".join(f"0x{mp.ste(c):03x}" for c in BANDEAU_DEGRADE) + " }"
    cst["BANDEAU_FOND"] = BANDEAU_FOND


# --- message WELCOME ---------------------------------------------------------------------------


def welcome(imgs, cst):
    etat, y0, y1, x0, x1, num = ma.WELCOME
    mots, alpha = ma.sprite_crop(etat, y0, y1, x0, x1, num)
    # ses lignes ont une place rouge (make_plaine.py, WELCOME_ROUGE) : tout le message dans cette place ; plaine.cpp
    # (message_degrade) y met le degrade de l'original, une couleur toutes les deux lignes
    places = {mp.PLACES['welcome']: mp.WELCOME_ROUGE}
    cst["OB_WELCOME"] = imgs.ajouter_couleurs(mots, alpha, places)
    cst["WELCOME_X"], cst["WELCOME_Y"] = ma.WELCOME_X if hasattr(ma, "WELCOME_X") else x0 + 16, y0
    # "IT OPENS" (porte de l'arbre-maison, etat maison1) : meme place, memes couleurs
    mots, alpha = ma.sprite_crop(*ma.OPENS)
    cst["OB_OUVRE"] = imgs.ajouter_couleurs(mots, alpha, places)
    # porte ouverte de l'arbre-maison (sub_2dd8e : $3aea0, 32x46, 3 plans du premier plan) : couleurs f du premier
    # plan -> places 8 + f (qui suivent sa palette du moment)
    import planar
    m1 = open(os.path.join(ETAT, "maison1.bin"), "rb").read()
    porte = planar.planar_to_indices(m1[ma.DOOR_ADR:ma.DOOR_ADR + 3 * ma.DOOR_H * ma.DOOR_L // 8],
                                     ma.DOOR_L, ma.DOOR_H, 3)
    cst["OB_PORTE"] = imgs.ajouter_indices([np.where(porte > 0, porte + 8, 0).astype(np.uint8)], porte > 0)


# --- ennemis (systemes A et B) ----------------------------------------------------------------


def ennemis(imgs, cst):
    """enb8 de beast-falcon, images remplacees : couleurs du premier plan 1-7 -> places 9-15."""
    def images_ste(images, mems):
        entetes = bytearray()
        global ZONE_IMG
        for z, cle in sorted(images):
            mem, adr = mems[z], cle & 0xFFFFFF
            e = adr - ma.EXPLOSION                # (l'explosion : rangee avec la 1re zone, servie dans toutes)
            ZONE_IMG = None if FIN or (0 <= e < ma.EXPLOSION_NB * 0x168 and e % 0x168 == 0) else z
            w, hh, plan = images[(z, cle)]
            ind = np.zeros((hh, 16 * w), np.uint8)
            for p_ in range(3):
                b_ = np.frombuffer(mem[adr + p_ * plan:adr + (p_ + 1) * plan], np.uint8).reshape(hh, 2 * w)
                ind |= np.unpackbits(b_, axis=1) << p_
            r = imgs.ajouter_indices([np.where(ind > 0, ind + 8, 0).astype(np.uint8)], ind > 0)
            entetes += struct.pack(">HHLL", w, hh, 0, r)
        ZONE_IMG = None
        return entetes, b""
    garde = ma.eb_images_bin
    ma.eb_images_bin = images_ste
    try:
        etat7 = open(os.path.join(ETAT, "etat7.bin"), "rb").read()
        z4 = open(os.path.join(ETAT, f"{ma.ZONE4_STATE}.bin"), "rb").read()
        # zone 0, puis zone 4 (fin de la plaine : $3916e, 6 groupes ; pas de systeme A)
        if FIN:                          # zone 10 (etat pf1 : $38f14, 7 groupes ; systeme A $3aea0, 4 : pierres tombales)
            pf = open(os.path.join(ETAT, ma.PF_STATE + ".bin"), "rb").read()
            enb, ecst = ma.enb_bin([(10, ma.eb_groups(pf, ma.PF_ENB, ma.PF_ENB_NB))], {10: pf}, ma.PF_ENA,
                                   ma.PF_ENA_NB, None)
        else:
            groupes = ma.eb_groups(etat7, ma.ENEMIES_B_TABLE, ma.ENEMIES_B_NB)
            groupes4 = ma.eb_groups(z4, ma.ENEMIES_B_Z4, ma.ENEMIES_B_Z4_NB)
            enb, ecst = ma.enb_bin([(0, [groupes[g] for g in ma.ENEMIES_B_DOORS]), (4, groupes4)],
                                   {0: etat7, 4: z4}, ma.ENEMIES_A_TABLE, ma.ENEMIES_A_NB, (0, ma.GOBLIN_SCRIPT))
    finally:
        ma.eb_images_bin = garde
    cst["ENA_FICHES"] = ecst["ENA_CARDS"]
    cst["ENA_FICHE"] = ecst["ENA_CARD"]
    cst["ENB_ENTETE"] = ecst["ENB_HEADER"]
    return enb, etat7[ma.FALL_TABLE:ma.FALL_TABLE + ma.FALL_NB]


# --- creatures (sprites 6-7 de l'original) -----------------------------------------------------


def sprite2(m, adr, hh):
    raw = np.frombuffer(m[adr + 4:adr + 4 + hh * 4], ">u2").reshape(hh, 2).astype(np.int64)
    bits = (raw[:, :, None] >> np.arange(15, -1, -1)) & 1
    return (bits[:, 0] | (bits[:, 1] << 1)).astype(np.uint8)


def lignes_creature(m, f, maxt=4000, debut=0):
    """Comme make_assets.simuler_creature : {adresse de l'etape : (ligne min, ligne max)} des lignes de
    l'ecran couvertes (y VSTART - 44, hauteur de l'etape) jusqu'a la fin du parcours."""
    x, xlim = struct.unpack(">hh", f[4:8])
    table, y, yfin = struct.unpack(">L", f[8:12])[0], f[0x22], f[0x26]
    e_ = lambda i: m[table + 14 * i:table + 14 * (i + 1)]  # noqa: E731
    idx, cnt, dur, vues = debut, {}, e_(debut)[8], {}
    for _ in range(maxt):
        if dur == 0:
            e = e_(idx)
            ret, saut = struct.unpack(">h", e[10:12])[0], False
            if ret:
                k = e[13]
                cnt[k] = cnt.get(k, 0) or e[12]
                cnt[k] -= 1
                if cnt[k]:
                    idx, saut = idx - ret // 14, True
            if not saut:
                idx = 0 if e[9] else idx + 1
            e = e_(idx)
            dur, y = e[8], (y + struct.unpack("b", e[4:5])[0]) & 255
        dur -= 1
        e = e_(idx)
        a = table + 14 * idx
        y0, y1 = y - M_VSTART, y - M_VSTART + e[7]
        p_ = vues.get(a, (y0, y1))
        vues[a] = (min(p_[0], y0), max(p_[1], y1))
        x += struct.unpack("b", e[5:6])[0]
        if -1 <= x - xlim <= 2 or y == yfin:
            break
        y = (y + struct.unpack("b", e[6:7])[0]) & 255
    return vues


M_VSTART = 44           # y VSTART de l'original -> ligne de l'ecran
TORCHE_FICHE, TORCHE_PLACE, TORCHE_JAUNE = 14, 2, 0xA94  # torche de la zone 4 : fiche, place et couleur du jaune
LIGNES_MARGE = 4        # zones des creatures : marge autour des lignes simulees
# Zone 10, la plaine finale (beast-falcon finale.i, FINALE.DAT ; etat pf1) : OBJFIN.BIN, meme format et memes rangs pour
# le heros, l'energie, les messages et les pieges ; images dans la palette de la zone 10 (make_plaine.py palettes_pf) ;
# systemes B et A, creatures de la zone 10 ; premier plan selon la position de la zone 10 ; squelettes (images des
# guerriers de l'arbre, contenu de la zone 10). Constantes : finale.h (FIN_*).
FIN = False
# zone 10 : creatures brunes ou sombres sur le fond brun et rouge (choix du proprietaire, 2026-10-17) : couleurs de la
# fiche -> de la plus claire a la plus sombre, couleurs de la bande des montagnes
FIN_RECOLORE = {(0x211, 0x322, 0x433): (0x999, 0x656, 0x211),     # chauves-souris : gris clair, mauve, brun sombre
                (0x544, 0x433, 0x322): (0x999, 0x656, 0x211),     # oiseaux
                (0x334, 0x223, 0x112): (0x999, 0xA00, 0x211),     # demon aile (bleu-violet) : rouge
                (0x343, 0x232, 0x121): (0x999, 0xA00, 0x211)}     # goule (verte) : rouge


def creatures(imgs, cst):
    """Comme make_assets.creatures (plaine : zones 0 et 4, monstre de la statue, "LIGHT!"), images en IMG.
    Fiches : zone 0 (CREATURES_NB), zone 4 (CREATURES_Z4_NB), puis CR_STATUE et CR_LIGHT (lancees par le jeu) ;
    mot zone de chaque fiche (+16) et de chaque base d'arret (+4) : les deux zones chargent des donnees
    differentes aux memes adresses (cles (zone, adresse))."""
    if FIN:                              # zone 10 ($29d32 : $3a8d0, 30 fiches, pas de bases d'arret ni de fiches lancees)
        mems = {10: open(os.path.join(ETAT, ma.PF_STATE + ".bin"), "rb").read()}
        table_zones = [(10, ma.PF_CREATURES + 0x28 * i) for i in range(ma.PF_CREATURES_NB)]
        liste = list(table_zones)
    else:
        mems = {0: open(os.path.join(ETAT, "statue.bin"), "rb").read(),
                4: open(os.path.join(ETAT, f"{ma.ZONE4_STATE}.bin"), "rb").read()}
        table_zones = ([(0, ma.CREATURES_TABLE + 0x28 * i) for i in range(ma.CREATURES_NB)]
                       + [(4, ma.CREATURES_Z4 + 0x28 * i) for i in range(ma.CREATURES_Z4_NB)])
        liste = table_zones + [(0, ma.MONSTER_CARD), (4, ma.LIGHT_CARD)]
    fiches = [(z, mems[z][a:a + 0x28]) for z, a in liste]
    tables, images = {}, []
    lignes = {}  # (zone, adresse de l'etape) -> (ligne min, ligne max) : zones de palette des images
    def noter(z, vues, frappe):
        for a, (y0, y1) in vues.items():
            if frappe:  # projetee, elle tombe jusqu'au bas de l'ecran
                y1 = AP_H
            p_ = lignes.get((z, a), (y0, y1))
            lignes[(z, a)] = (min(p_[0], y0), max(p_[1], y1))
    for k_f, (z, f) in enumerate(fiches):
        m = mems[z]
        assert f[0x24] in (0, 1, 0xFF) and f[0x25] == 1
        table, n = ma.simuler_creature(m, f)
        noter(z, lignes_creature(m, f), f[0x27])
        e0 = m[table:table + 14]
        if z == 0 and k_f < len(table_zones) and e0[9] and e0[8] == 1:  # attend l'evenement de la base $63a
            n = max(n, ma.simuler_creature(m, f, begin=1)[1])
            noter(z, lignes_creature(m, f, debut=1), f[0x27])
        coul = struct.unpack(">6H", f[0xE:0x1A])
        cle = (z, table)
        n = max(n, tables.get(cle, (0,))[0])
        assert tables.get(cle, (n, coul, f[0x24]))[1:] == (coul, f[0x24]), "table partagee"
        tables[cle] = (n, coul, f[0x24])
    d_tab, off_tab, zones_img = bytearray(), {}, {}
    for (z, table), (n, coul, att) in tables.items():
        off_tab[(z, table)] = len(d_tab)
        for i in range(n):
            e = mems[z][table + 14 * i:table + 14 * (i + 1)]
            img, dy, dx, dyt, hh, dur, boucle, ret, cn, c = struct.unpack(">LbbbBBBhBB", e)
            assert ret % 14 == 0 and 0 < hh < 200, (z, hex(table), i)
            cle = (z, img, hh, coul, att)
            if cle not in images:
                images.append(cle)
            y0, y1 = lignes.get((z, table + 14 * i), (0, AP_H))  # (etape jamais atteinte : partout)
            zi = images.index(cle)
            zl = zones_img.get(zi, (y0, y1))
            zones_img[zi] = (min(zl[0], y0), max(zl[1], y1))
            d_tab += struct.pack(">hhhhhhhhhh", images.index(cle), dy, dx, dyt, hh,
                                 dur, 1 if boucle else 0, ret // 14, cn, c)
    d_fiches = bytearray()
    for z, f in fiches:
        base, sz, x, xlim = struct.unpack(">HHhh", f[:8])
        derriere = ((1 if struct.unpack(">H", f[0x1E:0x20])[0] == 0x23 else 0)
                    | (2 if struct.unpack(">H", f[0x20:0x22])[0] == 0x23 else 0))
        d_fiches += struct.pack(">HhhHHBBBBBBHH", base, x, xlim, off_tab[(z, struct.unpack(">L", f[8:12])[0])],
                                sz, f[0x22], f[0x23], f[0x24], f[0x25], f[0x26], f[0x27], z, derriere)
    les_arrets = () if FIN else ((0, ma.CREATURES_STOPS, ma.CREATURES_NB_STOPS),
                                 (4, ma.CREATURES_Z4_STOPS, ma.CREATURES_Z4_NB_STOPS))
    arrets = b"".join(mems[z][a + 4 * i:a + 4 * i + 4] + struct.pack(">H", z)  # base, sous-zone, zone
                      for z, a, n in les_arrets for i in range(n))
    rangs = []
    coul_light = coul_torche = None
    if not FIN:
        coul_light = struct.unpack(">6H", mems[4][ma.LIGHT_CARD + 0xE:ma.LIGHT_CARD + 0x1A])
        f_torche = ma.CREATURES_Z4 + 0x28 * TORCHE_FICHE
        coul_torche = struct.unpack(">6H", mems[4][f_torche + 0xE:f_torche + 0x1A])
    cst["TORCHE_PLACE"], cst["TORCHE_JAUNE"] = TORCHE_PLACE, f"0x{mp.ste(TORCHE_JAUNE):03x}"
    cst["LIGHT_PLACE"], cst["LIGHT_ROUGE"] = mp.PLACES["welcome"], f"0x{mp.ste(mp.WELCOME_ROUGE):03x}"
    global ZONE_IMG
    for k_i, (z, adr, hh, coul, att) in enumerate(images):
        ZONE_IMG = None if FIN else z
        m = mems[z]
        y0, y1 = zones_img[k_i]
        y0, y1 = y0 - LIGNES_MARGE, y1 + LIGNES_MARGE
        zs = [k for k, (a, b, _) in enumerate(imgs.zones) if a < y1 and y0 < b] or [0]
        z_premiere = zs[0]
        if os.environ.get("TOUTES_ZONES"):  # verification : toutes les variantes (avant le 2026-10-13)
            zs = None
        c29 = list(coul[:3])
        rec = next((v for k_, v in FIN_RECOLORE.items() if sorted(k_) == sorted(c29)), None) if FIN else None
        if rec:                          # (zone 10 : FIN_RECOLORE)
            lum = sorted(range(3), key=lambda k_: -sum((c29[k_] >> s_) & 15 for s_ in (0, 4, 8)))
            for k_, c_ in zip(lum, rec):
                c29[k_] = c_
        c25 = [c or ma.HERO_PAL[9 + k] for k, c in enumerate(coul[3:])]
        if att == 1:  # attaches : 16 couleurs (heros ; 25-27 et 29-31 de la fiche)
            ind = sprite2(m, adr, hh) | (sprite2(m, adr + 4 * hh + 8, hh) << 2)
            pal = list(ma.HERO_PAL)
            pal[13:16], pal[9:12] = c29, c25
        else:  # 2 sprites cote a cote : couleurs 29-31
            ind = np.hstack([sprite2(m, adr, hh), sprite2(m, adr + 4 * hh + 8, hh)])
            pal = [0] + c29
        if coul == coul_torche and z == 4:
            # torche accrochee au mur (lignes 69-109) : flamme en jaune et rouge devant le chateau (choix du
            # proprietaire ; sinon grise) : places 2 (jaune, lignes 76-96, plaine.cpp TORCHE_LIGNE) et de WELCOME
            # (rouge, lignes 70-96) ; le mur du chateau y cache les nuages (LIGHT_CAMERA), le heros n'utilise pas
            # la place 2 sur ces lignes
            mots, alpha = np.array(pal, np.int32)[ind], ind > 0
            rouge = {mp.PLACES["welcome"]: mp.WELCOME_ROUGE}
            vz = []
            for k_z, (_, _, st) in enumerate(imgs.zones):
                pl = dict(st)
                if k_z in (0, 1):
                    pl.update(rouge)
                if k_z == 1:
                    pl[TORCHE_PLACE] = TORCHE_JAUNE
                vz.append(imgs.ajouter_couleurs_z(mots, alpha, pl))
            rangs.append(imgs.ajouter_indices(vz, alpha))
            continue
        if not FIN and coul[:3] == (0xC00, 0x900, 0x600) and z_premiere <= 1:
            # panneau "IN" des portes : rouge aussi sur ses lignes au-dessus de 97 : place 7 (plaine.cpp, PANNEAU_LIGNE)
            mots, alpha = np.array(pal, np.int32)[ind], ind > 0
            vs = {}
            for k_z in (zs if zs is not None else range(len(imgs.zones))):
                pl = dict(imgs.zones[k_z][2])
                if k_z == 1:
                    pl[7] = mp.WELCOME_ROUGE
                vs[k_z] = imgs.ajouter_couleurs_z(mots, alpha, pl)
            rangs.append(imgs.ajouter_indices([vs[min(vs, key=lambda q: abs(q - k))] for k in range(len(imgs.zones))], alpha))
            continue
        if coul == coul_light:
            # "LIGHT!" (rouges sombres 800/600/400 ; lignes 82-92) : en rouge et noir comme WELCOME et le "IN" de
            # la porte (choix du proprietaire) : la place de WELCOME prend ce rouge jusqu'a la ligne 96 devant le
            # chateau (plaine.cpp, LIGHT_CAMERA : le mur du chateau y cache les nuages)
            places = {0: 0, mp.PLACES["welcome"]: mp.WELCOME_ROUGE}
            rangs.append(imgs.ajouter_couleurs(np.array(pal, np.int32)[ind], ind > 0, places))
            continue
        rangs.append(imgs.ajouter_pal(ind, pal, zs))
    ZONE_IMG = None
    offs = b"".join(struct.pack(">L", r) for r in rangs)
    o_arr = ma.CR_HEADER + len(d_fiches)
    o_tab = o_arr + len(arrets)
    o_offs = o_tab + len(d_tab)
    o_img = o_offs + len(offs)
    tete = struct.pack(">LLLLHH", o_tab, o_offs, o_img, o_arr, len(table_zones), len(arrets) // 6)
    cst["CR_STATUE"] = len(table_zones)
    cst["CR_LIGHT"] = len(table_zones) + 1
    cst["CR_DEPART"] = ma.CREATURES_START
    cst["CR_ENTETE"] = ma.CR_HEADER
    return tete + bytes(d_fiches) + arrets + bytes(d_tab) + offs


# --- pieges (pic, piege au sol, fosse) ---------------------------------------------------------


def pieges(imgs, cst):
    m = open(os.path.join(ETAT, "statue.bin"), "rb").read()
    pal_pic = list(ma.HERO_PAL)
    pal_pic[9:12], pal_pic[13:16] = [0xAAA, 0x999, 0x888], [0x666, 0x555, 0x444]
    pic = sprite2(m, ma.SPIKE_IMAGE, ma.SPIKE_H) | (sprite2(m, ma.SPIKE_IMAGE + 4 * ma.SPIKE_H + 8, ma.SPIKE_H) << 2)
    cst["OB_PIC"] = imgs.ajouter_pal(pic, pal_pic, [1, 2, 3])
    cst["PIC_H"] = ma.SPIKE_H
    cst["OB_PIEGE"] = None
    for adr in ma.HAZARD_IMAGES:
        r = imgs.ajouter_pal(sprite2(m, adr, ma.HAZARD_H), [0, 0x555, 0x444, 0x333], [2, 3])
        cst["OB_PIEGE"] = cst["OB_PIEGE"] if cst["OB_PIEGE"] is not None else r
    cst["OB_FOSSE"] = None
    for adr in ma.PIT_IMAGES:
        ind = np.hstack([sprite2(m, adr, ma.PIT_H), sprite2(m, adr + 0x14, ma.PIT_H)])
        r = imgs.ajouter_pal(ind, [0, 0x450, 0x340, 0x230], [3])
        cst["OB_FOSSE"] = cst["OB_FOSSE"] if cst["OB_FOSSE"] is not None else r


# --- tables du heros ---------------------------------------------------------------------------


def tables_heros():
    mem = open(os.path.join(ETAT, "chip.bin"), "rb").read()
    fin = mem.index(b"\x32", ma.JUMP_TABLE)
    saut = mem[ma.JUMP_TABLE:fin + 1]
    mort = bytearray()
    for e in range(10):
        adr = ma.DEATH_TABLE + 4 * e
        ptr, haut, dy = (int.from_bytes(mem[adr:adr + 2], "big"), mem[adr + 2],
                         struct.unpack("b", mem[adr + 3:adr + 4])[0])
        img, ligne = divmod(ptr, 2 * h.FRAME)
        assert ligne % 4 == 0 and ligne // 4 + haut <= h.H, (e, hex(ptr), haut)
        mort += struct.pack(">hhhh", HEROS_IMAGES.index(img), ligne // 4, haut, dy)
    return bytes(saut), bytes(mort)


def construire():
    _, (fond, pal_pp, carte, tuiles, pal, carte_r, rendus) = mp.construire(6, 8, 97)
    if FIN:                              # (zone 10 : palette de chaque ligne PALPF)
        fidx = np.zeros(fond.shape, np.uint8)
        for y in range(fond.shape[0]):
            inv = {int(pal[y, k]): k for k in range(1, 9)}
            fidx[y] = np.vectorize(inv.get)(fond[y])
        pal = mp.palettes_pf(pal, fidx)
    imgs = Images(zones_palette(pal))
    imgs.pal = pal
    cst = {}
    heros(imgs, cst)
    hud(imgs, cst)
    welcome(imgs, cst)
    pieges(imgs, cst)
    crea = creatures(imgs, cst)
    enb, chute = ennemis(imgs, cst)
    if FIN:                              # squelettes : moteur des guerriers de l'arbre, images aux memes adresses (contenu
        pf = open(os.path.join(ETAT, ma.PF_STATE + ".bin"), "rb").read()   # de la zone 10), couleurs du premier plan
        import planar                    #  (places 9-15) ; boites de 64 px (rangees a droite ou a gauche)
        for nom, liste, droite in (("FIN_GUERRIER", ma.WARRIOR_IMAGES, True),
                                   ("FIN_GUERRIERG", ma.WARRIORG_IMAGES, False)):
            cst[nom] = len(imgs.dir)
            for a, larg in liste:
                ind = planar.planar_to_indices(pf[a:a + 3 * larg * ma.WARRIOR_H // 8], larg, ma.WARRIOR_H, 3)
                boite = np.zeros((ma.WARRIOR_H, 64), np.uint8)
                x0 = 64 - larg if droite else 0
                boite[:, x0:x0 + larg] = ind
                imgs.ajouter_indices([np.where(boite > 0, boite + 8, 0).astype(np.uint8)], boite > 0)
        cst["FIN_GUERRIER_H"] = ma.WARRIOR_H
    saut, mort = tables_heros()
    # palettes du premier plan (places 9-15) : eclair (obstacle touche) et explosion du gobelin
    jeu = open(os.path.join(FALCON, "assets", "extracted", "mem_jeu.bin"), "rb").read()
    pals = b"".join(struct.pack(">7H", *[mp.ste(int.from_bytes(jeu[a + 2 * i:a + 2 * i + 2], "big"))
                                         for i in range(7)]) for a in (ma.PP_LIGHTNING, ma.PP_EXPLOSION))
    # palettes du premier plan selon la position (zone 0, loc_36e0e : 11 passages ; zone 4, loc_36daa :
    # 4, leurs bases ne recoupent pas celles de la zone 0) : en passant par la base d'un passage,
    # palette de droite ou de gauche selon le sens
    passages, depart, mem_pp = ma.PP_PASSAGES, ma.PP_START, jeu
    if FIN:                              # zone 10 (loc_36ff0, table $37074 ; palettes de l'etat pf1) et le flash du boss
        passages, depart = ma.PF_PASSAGES, ma.PF_PP_START
        mem_pp = open(os.path.join(ETAT, ma.PF_STATE + ".bin"), "rb").read()
    adrs = sorted({depart} | {x for _, d_, g in passages for x in (d_, g)} | ({ma.PF_PP_FLASH} if FIN else set()))
    if FIN:
        cst["FIN_PP_FLASH"] = adrs.index(ma.PF_PP_FLASH)
    pp = struct.pack(">HHH", len(adrs), len(passages), adrs.index(depart))
    for a in adrs:
        pp += struct.pack(">7H", *[mp.ste(int.from_bytes(mem_pp[a + 2 * i:a + 2 * i + 2], "big")) for i in range(7)])
    for b_, d_, g in passages:
        pp += struct.pack(">HHH", b_, adrs.index(d_), adrs.index(g))
    cst["MORT_ETAPES"] = len(mort) // 8
    blocs = [("IMG", b"".join(imgs.dir)), ("DATA", bytes(imgs.data)), ("ENB", enb), ("CREA", crea),
             ("SAUT", saut), ("MORT", mort), ("CHUTE", chute), ("PALS", pals), ("PP", pp)]
    return blocs, cst, imgs


def ecrire(sortie):
    blocs, cst, imgs = construire()
    if FIN:                              # OBJFIN.BIN, finale.h : constantes propres a la zone 10
        nom = "OBJFIN.BIN"
        with open(os.path.join(sortie, nom), "wb") as f:
            off, offs = 4 * len(blocs), []
            for _, d in blocs:
                offs.append(off)
                off += (len(d) + 3) & ~3
            f.write(struct.pack(f">{len(blocs)}L", *offs))
            for _, d in blocs:
                f.write(d + bytes(((len(d) + 3) & ~3) - len(d)))
        with open(os.path.join(sortie, "finale.h"), "w") as f:
            f.write("// genere par tools-py/make_objets.py --finale\n#pragma once\n")
            f.write("#define FIN_FLASH_Z { " + ", ".join(str(cst[f"FLASH_Z{z}"]) for z in range(len(imgs.zones)))
                    + " }  // couleur du flash du heros par zone (zone 10)\n")
            for k, v in cst.items():
                if k.startswith("FIN_"):
                    f.write(f"#define {k} {v}\n")
            f.write(f"#define FIN_ENA_FICHES {cst['ENA_FICHES']}\n")
            f.write("#define FIN_ZONES_Y0 { " + ", ".join(str(y0) for y0, _, _ in imgs.zones) + " }\n")
            f.write(f"static_assert({len(imgs.zones)} == OB_ZONES, \"OBJFIN.BIN : zones de palette\");\n")
            for k in ("OB_HEROS", "OB_EXT", "OB_CHIFFRES", "OB_COEUR", "OB_BCHIFFRES", "OB_BCOEUR", "OB_WELCOME",
                      "OB_PORTE", "OB_PIC", "OB_PIEGE", "OB_FOSSE", "CR_ENTETE", "ENB_ENTETE", "ENA_FICHE"):
                f.write(f"static_assert({cst[k]} == {k}, \"OBJFIN.BIN : {k} differe de OBJETS.BIN\");\n")
        print(f"{nom} : {off} octets, {len(imgs.dir)} images")
        return
    os.makedirs(sortie, exist_ok=True)
    off, offs = 4 * len(blocs), []
    for _, d in blocs:
        offs.append(off)
        off += (len(d) + 3) & ~3
    with open(os.path.join(sortie, "objets_zones.bin"), "wb") as f:	# (version 1 Mo : zone de chaque image, 255 :
        f.write(bytes(255 if z is None else z for z in imgs.zone_img))	#  toutes ; compacte.py objets1m)
    with open(os.path.join(sortie, "OBJETS.BIN"), "wb") as f:
        f.write(struct.pack(f">{len(blocs)}L", *offs))
        for _, d in blocs:
            f.write(d + bytes(((len(d) + 3) & ~3) - len(d)))
    with open(os.path.join(sortie, "objets.h"), "w") as f:
        f.write("// genere par tools-py/make_objets.py\n#pragma once\n")
        for k, (b, d) in enumerate(blocs):
            f.write(f"#define OB_BLOC_{b} {k}  // {len(d)} octets\n")
        f.write(f"#define OB_NB {len(imgs.dir)}  // images\n")
        f.write(f"#define OB_ENTREE {IMG_ENTREE}  // octets par image (IMG : w, h, masque, 4 variantes, dx, dy)\n")
        f.write(f"#define OB_ZONES {len(imgs.zones)}  // zones de palette (variantes des images en couleurs)\n")
        f.write("#define OB_ZONES_Y0 { " + ", ".join(str(y0) for y0, _, _ in imgs.zones) + " }\n")
        f.write("#define FLASH_Z { " + ", ".join(str(cst.pop(f"FLASH_Z{z}")) for z in range(len(imgs.zones)))
                + " }  // couleur du flash du heros par zone\n")
        for k, v in cst.items():
            f.write(f"#define {k} {v}\n")
    print(f"OBJETS.BIN : {off} octets, {len(imgs.dir)} images ; zones :",
          ", ".join(f"{y0}-{y1 - 1} ({len(st)} places)" for y0, y1, st in imgs.zones))


if __name__ == "__main__":
    if len(sys.argv) > 1 and sys.argv[1] == "--finale":
        FIN = True
        del sys.argv[1]
    ecrire(sys.argv[1] if len(sys.argv) > 1 else "build/data")
