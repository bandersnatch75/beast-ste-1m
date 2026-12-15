"""Conversion d'une image RVB en image PhotoChrome pour src/pcs.s (affichage de dml/AGT adapte).

Table des positions (mesuree sous Hatari : PCSCAL.PRG, PCSCALM.PRG ; x ecran, pixel 0 de l'image a x = 8,
408 px utiles) : sur la ligne y, la couleur c (0-13) prend la palette 0 du Blitter a X0(c) = 5 + 8 c, la 1 a
X0 + 112, la 2 a X0 + 224 ; avant X0 : la palette 2 de la ligne precedente (c < 6 ; noir sur la ligne 0) ou la
valeur ecrite par le 68000 a la fin de la ligne precedente (c >= 6 : C[y]). Le 68000 ecrit C[y + 1] (couleurs
6-15) a la fin de la ligne y : visible pour les couleurs 6-11 a partir de T(c) (357, 361, 385, 389, 405, 409) ;
14 et 15 ne changent qu'une fois par ligne (C[y], ecrites hors de l'ecran).

Methode (ligne par ligne, de haut en bas) : valeurs libres de la ligne (palettes du Blitter, C[y] 12-15, C[y + 1]
6-11 : la fin de la ligne), les autres fixees par la ligne precedente ; k-moyennes contraintes (chaque pixel prend
la plus proche des 16 valeurs presentes a son x, chaque valeur la moyenne de ses pixels), couleurs du STE (4 bits
par composante), puis diffusion d'erreur (Floyd-Steinberg) vers la droite et la ligne suivante.

Sortie (gros-boutiste) : 'PCS1', mot lignes N, mot 0 ; image (160 octets, puis 224 octets par ligne, N + 2
lignes) ; palettes du Blitter (42 mots par ligne) ; palettes du 68000 (10 mots par ligne, N + 1 lignes).
"""
import struct
import numpy as np

XMIN, XMAX = 8, 416                      # pixels utilisables (x ecran)
LARGEUR = XMAX - XMIN                    # 408
LIGNES_MAX = 199                         # zone normale de l'ecran (src/pcs.s, HAUT_OUVERT = 0)
X_FENETRE = 40                           # pixel de l image au bord gauche de la fenetre normale (x ecran 48, mesure)
T_FIN = {6: 357, 7: 361, 8: 385, 9: 389, 10: 405, 11: 409}


def x0(c):
    return 5 + 8 * c


# variables d'une ligne : ('P', p, c) palette p du Blitter, ('C', c) = C[y], ('N', c) = C[y + 1],
# ('Q', c) = palette 2 de la ligne precedente
def variable(c, x):
    if c >= 14:
        return ('C', c)
    if x < x0(c):
        return ('Q', c) if c < 6 else ('C', c)
    if x < x0(c) + 112:
        return ('P', 0, c)
    if x < x0(c) + 224:
        return ('P', 1, c)
    if c in T_FIN and x >= T_FIN[c]:
        return ('N', c)
    return ('P', 2, c)


VARS = sorted({variable(c, x) for c in range(16) for x in range(XMIN, XMAX)})
VID = {v: i for i, v in enumerate(VARS)}
# A[x][c] : variable de la couleur c au pixel x (x = 0 : XMIN)
A = np.array([[VID[variable(c, x)] for c in range(16)] for x in range(XMIN, XMAX)])


# convertir_exact : autour d'un changement, la couleur qui change ne sert pas (position des changements sur un vrai Mega STE :
# ~2 pixels plus tot que sous Hatari, vu le 2026-12-15). AX = A, ou GARDE : indice interdit a ce x. La couleur 0 (noire
# partout) et les autres changements vers la meme variable n'en ont pas besoin.
GARDE = len(VARS)
GARDE_AVANT, GARDE_APRES = 4, 2          # pixels avant le changement mesure sous Hatari, pixels a partir de lui
AX = A.copy()
for _c in range(1, 16):
    for _x in range(1, LARGEUR):
        if A[_x, _c] != A[_x - 1, _c]:
            AX[max(0, _x - GARDE_AVANT):_x + GARDE_APRES, _c] = GARDE


# Tout est en entiers (valeurs en 1/16 de niveau 0-255) : meme resultat ici et sur le STE (INSTALL.PRG, docs/byod-ste.md)
UN = 16                                  # unites par niveau 0-255
NIV = 17 * UN                            # entre deux niveaux du STE
ITER_DEPART, ITER = 3, 4                 # k-moyennes simples, puis contraintes (ligne par ligne)
MIN_T, MAX_T = -64 * UN, 320 * UN
POIDS_I = (3, 4, 2)


def niveau(v):
    """Composantes en unites -> niveaux STE (0-15) en unites."""
    return np.clip((v + NIV // 2) // NIV, 0, 15) * NIV


def ste(rgb):
    """(r, v, b) en unites, multiples de NIV -> mot de couleur du STE (bit de poids faible en bit 3)."""
    m = 0
    for k, sh in zip(rgb, (8, 4, 0)):
        n = int(k) // NIV
        m |= (((n & 1) << 3) | (n >> 1)) << sh
    return m


def distances(cible, vx):
    """cible [..., 3], vx [..., 3] -> somme des carres ponderes, sur des ecarts en niveaux 0-255 (table sur le STE)."""
    e = (cible - vx) >> 4
    return (e[..., 0] ** 2) * POIDS_I[0] + (e[..., 1] ** 2) * POIDS_I[1] + (e[..., 2] ** 2) * POIDS_I[2]


def moyenne(lignes):
    """Moyenne entiere (arrondie) de valeurs >= MIN_T."""
    n = len(lignes)
    return ((lignes - MIN_T).sum(0) + n // 2) // n + MIN_T


VALS = None  # (liste : valeurs finales des variables de chaque ligne, multiples de NIV ; la recette d'INSTALL.PRG les donne au
# moteur pour le tableau des disques : il ne fait plus que le dernier passage, recette_ste.py intro)
DEPART = np.array([x * (LARGEUR - 1) // 15 for x in range(16)])  # pixels de depart des k-moyennes
# domaine de chaque variable : les x de la ligne ou une couleur la prend (un seul intervalle)
DOM = [np.nonzero((A == i).any(1))[0] for i in range(len(VARS))]


def convertir(img):
    """img : tableau (N, 408, 3) en 0-255 (pixels x ecran 8-415). -> (image, bch, cch) en octets."""
    n = img.shape[0]
    assert n <= LIGNES_MAX and img.shape[1] == LARGEUR
    src = img.astype(np.int32) * UN
    err = np.zeros((n + 1, LARGEUR + 2, 3), np.int32)
    fixe = {}                                    # valeurs fixees par la ligne precedente (Q, C 6-11)
    for c in range(6):
        fixe[('Q', c)] = np.zeros(3, np.int32)   # ligne 0 : noir avant X0
    idx_tout = np.zeros((n, LARGEUR), np.uint8)
    bch = np.zeros((n, 3, 14), np.uint16)
    cch = np.zeros((n + 1, 10), np.uint16)       # couleurs 6-15
    xs = np.arange(LARGEUR)
    for y in range(n):
        cible = np.clip(src[y] + err[y, 1:-1], MIN_T, MAX_T)
        val = np.zeros((len(VARS), 3), np.int32)
        libre = np.ones(len(VARS), bool)
        fixe[('P', 0, 0)] = fixe[('P', 2, 0)] = np.zeros(3, np.int32)   # couleur 0 : noire a gauche (x < 8, hors de l'image)
        for v, c in fixe.items():
            if v not in VID:                     # (couleur 0 : palette 0 des x = 5)
                continue
            val[VID[v]] = c
            libre[VID[v]] = False
        # depart : k-moyennes simples des pixels de la ligne (16 centres), une par couleur
        cent = cible[DEPART].copy()
        for _ in range(ITER_DEPART):
            k = distances(cible[:, None, :], cent[None, :, :]).argmin(1)
            for j in range(16):
                m = k == j
                if m.any():
                    cent[j] = moyenne(cible[m])
        for i, v in enumerate(VARS):
            if libre[i]:
                val[i] = cent[v[-1]]
        # k-moyennes contraintes
        for _ in range(ITER):
            d = distances(cible[:, None, :], val[A])
            k = d.argmin(1)
            pris = A[xs, k]
            pire = d[xs, k]
            for i in np.nonzero(libre)[0]:
                m = pris == i
                if m.any():
                    val[i] = moyenne(cible[m])
                elif len(DOM[i]):                # inutilisee : le pixel le plus mal servi de son domaine
                    x = DOM[i][pire[DOM[i]].argmax()]
                    val[i] = cible[x]
                    pire[x] = 0
        val[libre] = niveau(val[libre])
        if VALS is not None:
            VALS.append(val.copy())
        # choix des pixels avec diffusion d'erreur
        vx = val[A]
        idx = np.zeros(LARGEUR, np.uint8)
        report = np.zeros(3, np.int32)
        for x in range(LARGEUR):
            t = np.clip(src[y, x] + err[y, x + 1] + report, MIN_T, MAX_T)
            j = int(distances(t, vx[x]).argmin())
            idx[x] = j
            q = ((t - vx[x, j]) * 27) >> 5
            report = (q * 7) >> 4
            err[y + 1, x] += (q * 3) >> 4
            err[y + 1, x + 1] += (q * 5) >> 4
            err[y + 1, x + 2] += q >> 4
        idx_tout[y] = idx
        # palettes de la ligne
        for p in range(3):
            for c in range(14):
                bch[y, p, c] = ste(val[VID[('P', p, c)]])
        for c in range(6, 16):
            cch[y, c - 6] = ste(val[VID[('C', c)]])
        for c in range(6, 12):
            cch[y + 1, c - 6] = ste(val[VID[('N', c)]])
        fixe = {('Q', c): val[VID[('P', 2, c)]] for c in range(6)}
        fixe.update({('C', c): val[VID[('N', c)]] for c in range(6, 12)})
    return _image(idx_tout), bch.astype(">u2").tobytes(), cch.astype(">u2").tobytes()


def _image(idx_tout):
    """Indices [N, 408] -> image : 160 octets, puis 224 octets par ligne (26 groupes de 4 plans), N + 2 lignes."""
    n = idx_tout.shape[0]
    image = np.zeros(160 + 224 * (n + 2), np.uint8)
    for y in range(n):
        pix = np.zeros(416, np.uint8)
        pix[:LARGEUR] = idx_tout[y]
        g = pix.reshape(26, 16)
        bits = (g[..., None] >> np.arange(4)) & 1                       # [groupe][pixel][plan]
        mots = (bits * (1 << np.arange(15, -1, -1))[None, :, None]).sum(1)  # [groupe][plan]
        image[160 + 224 * y:160 + 224 * y + 208] = np.frombuffer(mots.astype(">u2").tobytes(), np.uint8)
    return image.tobytes()


def convertir_exact(img):
    """Image dont les couleurs existent sur le STE (composantes n x 17 : les images de 32 couleurs de l'Amiga, 12 bits comme
    le STE) : chaque couleur d'une ligne prend une variable libre, en un seul passage, sans moyenne ni diffusion d'erreur (un
    calcul de quelques secondes sur le STE, op_pcsx). Plus de place : la couleur disponible la plus proche. -> (image, bch, cch)"""
    n = img.shape[0]
    assert n <= LIGNES_MAX and img.shape[1] == LARGEUR and not (img % 17).any()
    niv = img.astype(np.int32) // 17
    code = (niv[..., 0] << 8) | (niv[..., 1] << 4) | niv[..., 2]
    fin = [int(d[-1]) if len(d) else -1 for d in DOM]
    a = AX.tolist()
    fixe = {('Q', c): 0 for c in range(6)}
    idx_tout = np.zeros((n, LARGEUR), np.uint8)
    bch = np.zeros((n, 3, 14), np.uint16)
    cch = np.zeros((n + 1, 10), np.uint16)

    def mot(c):
        return ste((((c >> 8) & 15) * NIV, ((c >> 4) & 15) * NIV, (c & 15) * NIV))

    def dist(u, v):
        dr, dv, db = (u >> 8) - (v >> 8), ((u >> 4) & 15) - ((v >> 4) & 15), (u & 15) - (v & 15)
        return POIDS_I[0] * dr * dr + POIDS_I[1] * dv * dv + POIDS_I[2] * db * db

    for y in range(n):
        ligne = code[y].tolist()
        val = [-1] * len(VARS)                   # -1 : libre
        # couleur 0 noire partout (3 palettes) : sur un vrai Mega STE, les palettes changent ~2 pixels plus tot que sous
        # Hatari (2026-12-15) ; une autre couleur 0 au milieu faisait une colonne de points a x = 115-116 dans le noir
        fixe[('P', 0, 0)] = fixe[('P', 1, 0)] = fixe[('P', 2, 0)] = 0
        for v, c in fixe.items():
            if v in VID:
                val[VID[v]] = c
        val.append(0x4000)                       # GARDE : jamais egale, jamais libre, toujours la plus lointaine
        for x, c in enumerate(ligne):
            vars_x = a[x]
            for j in range(16):
                if val[vars_x[j]] == c:
                    idx_tout[y, x] = j
                    break
            else:
                k = LARGEUR - 1                  # sa derniere utilisation dans la ligne
                while ligne[k] != c:
                    k -= 1
                bien, loin = -1, -1              # la plus courte qui tient jusque-la ; sinon la plus longue
                for j in range(16):
                    i = vars_x[j]
                    if val[i] != -1:
                        continue
                    if fin[i] >= k and (bien < 0 or fin[i] < fin[vars_x[bien]]):
                        bien = j
                    if loin < 0 or fin[i] > fin[vars_x[loin]]:
                        loin = j
                j = bien if bien >= 0 else loin
                if j >= 0:
                    val[vars_x[j]] = c
                else:                            # plus de place : la plus proche (la premiere des ex aequo)
                    j = min(range(16), key=lambda m: dist(c, val[vars_x[m]]))
                idx_tout[y, x] = j
        val = [0 if v < 0 else v for v in val]
        for p in range(3):
            for c in range(14):
                bch[y, p, c] = mot(val[VID[('P', p, c)]])
        for c in range(6, 16):
            cch[y, c - 6] = mot(val[VID[('C', c)]])
        for c in range(6, 12):
            cch[y + 1, c - 6] = mot(val[VID[('N', c)]])
        fixe = {('Q', c): val[VID[('P', 2, c)]] for c in range(6)}
        fixe.update({('C', c): val[VID[('N', c)]] for c in range(6, 12)})
    return _image(idx_tout), bch.astype(">u2").tobytes(), cch.astype(">u2").tobytes()


def ecrire(chemin, img, exact=False):
    image, bch, cch = convertir_exact(img) if exact else convertir(img)
    with open(chemin, "wb") as f:
        f.write(b"PCS1" + struct.pack(">HH", img.shape[0], 0))
        f.write(image)
        f.write(bch)
        f.write(cch)


def rendu(chemin):
    """Image affichee (RVB 416 x N, x ecran) d'apres le fichier : verification sans Hatari."""
    d = open(chemin, "rb").read()
    n = struct.unpack(">H", d[4:6])[0]
    o = 8
    image = np.frombuffer(d[o:o + 160 + 224 * (n + 2)], np.uint8)
    o += 160 + 224 * (n + 2)
    bch = np.frombuffer(d[o:o + 84 * n], ">u2").reshape(n, 3, 14)
    o += 84 * n
    cch = np.frombuffer(d[o:o + 20 * (n + 1)], ">u2").reshape(n + 1, 10)

    def rgb(m):
        r = []
        for sh in (8, 4, 0):
            k = (m >> sh) & 15
            r.append((((k & 7) << 1) | (k >> 3)) * 17)
        return r
    out = np.zeros((n, 416, 3), np.uint8)
    for y in range(n):
        mots = np.frombuffer(image[160 + 224 * y:160 + 224 * y + 208].tobytes(), ">u2").reshape(26, 4)
        bits = (mots[:, None, :] >> np.arange(15, -1, -1)[None, :, None]) & 1
        pix = (bits * (1 << np.arange(4))[None, None, :]).sum(2).reshape(416)
        for x in range(XMIN, XMAX):
            c = int(pix[x - XMIN])
            v = variable(c, x)
            if v[0] == 'P':
                m = bch[y, v[1], c]
            elif v[0] == 'Q':
                m = bch[y - 1, 2, c] if y else 0
            elif v[0] == 'C':
                m = cch[y, c - 6]
            else:
                m = cch[y + 1, c - 6]
            out[y, x] = rgb(int(m))
    return out
