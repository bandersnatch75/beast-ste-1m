"""Images de l'intro et de la fin de partie (comme beast-falcon : make_assets.py intro, crane8) -> build/data.

Intro (loader $68000 de l'original) : "Psygnosis presents", "An Amiga game by Reflections", titre "Beast"
(320 x 200 x 32 couleurs) et le grand tableau (capture fournie par le proprietaire, beast-falcon
assets/intro/tableau.png) : images PhotoChrome (tools-py/make_pcs.py, affichage src/pcs.s) de 408 x 199,
calees sur la fenetre normale 320 x 200 (pixels de meme forme : basse resolution PAL des deux machines ; ligne 0
de l'ecran perdue : synchronisation), tableau reduit a 320 x 240 puis coupe a 199 lignes.

Usage : make_intro.py <dossier de sortie> [nom...]  (noms : psy refl titre tableau ; defaut : tous)
"""
import os
import struct
import sys

import numpy as np
from PIL import Image

ICI = os.path.dirname(os.path.abspath(__file__))
FALCON = os.environ.get("BEAST_FALCON") or os.path.expanduser("~/Projets/beast-falcon")   # (convertisseur : son dossier)
sys.path.insert(0, os.path.join(FALCON, "tools-py"))
sys.path.insert(0, ICI)
import make_assets as fa  # noqa: E402  (constantes et chemins de beast-falcon)
import make_pcs  # noqa: E402

H = make_pcs.LIGNES_MAX
W = make_pcs.LARGEUR
TABLEAU = os.path.join(FALCON, "assets", "intro", "tableau.png")
TABLEAU_TAILLE = (320, 240)              # 4:3, coupe a la hauteur de la fenetre


def palettes_intro():
    ld = open(os.path.join(fa.EXTRACTED, "loader_68000.bin"), "rb").read()
    mot = lambda a: struct.unpack(">H", ld[a - fa.INTRO_LOADER:a - fa.INTRO_LOADER + 2])[0]  # noqa: E731
    pals = {"psy": [mot(0x685FA + 2 * i) for i in range(32)],
            "titre": [mot(0x68A3A + 2 * i) for i in range(8)] + [mot(0x68B3A + 2 * i) for i in range(24)]}
    refl = [0] * 32
    for k, i in enumerate((5, 6, 17)):
        refl[i] = mot(0x68694 - 15 * 6 + 2 * k)
    for k, i in enumerate(fa.INTRO_REFL_29):
        refl[i] = mot(0x68A00 - 15 * 58 + 2 * k)
    pals["refl"] = refl
    return pals


def amiga5(d, pal):
    """5 plans de 8000 octets (320 x 200) + palette 12 bits -> RVB (200, 320, 3)."""
    plans = np.frombuffer(d, ">u2").reshape(5, 200, 20)
    bits = (plans[..., None] >> np.arange(15, -1, -1)) & 1
    idx = (bits * (1 << np.arange(5))[:, None, None, None]).sum(0).reshape(200, 320)
    rgb = np.array([[((c >> 8) & 15) * 17, ((c >> 4) & 15) * 17, (c & 15) * 17] for c in pal], np.uint8)
    return rgb[idx]


def centrer(img):
    """Image dans la fenetre normale de l'ecran (320 x 200 : pixels X_FENETRE..+319 de l'image PhotoChrome,
    lignes 0-198 = lignes 1-199 de l'ecran : la ligne 0 est celle de la synchronisation) ; plus grande : centree,
    coupee."""
    toile = np.zeros((H, W, 3), np.uint8)
    h, w = img.shape[:2]
    if h == 200:
        img = img[1:]                       # (ligne 0 de l'ecran : synchronisation)
        h = 199
    sy = max(0, (h - H) // 2)
    sx = max(0, (w - 320) // 2)
    img = img[sy:sy + H, sx:sx + 320]
    h, w = img.shape[:2]
    y0 = (H - h) // 2
    x0 = make_pcs.X_FENETRE + (320 - w) // 2
    toile[y0:y0 + h, x0:x0 + w] = img
    return toile


def tableau_disque():
    """Le tableau des disques (le joueur n'a pas apporte d'image) : 640 x 400 x 16 couleurs ($69220 en $32000), palette
    $68e3a du chargeur (comme make_assets.py painting_disk8 ; beast-ste make_intro.py)."""
    from planar import planar_to_indices
    d = open(os.path.join(fa.EXTRACTED, "032000_brut_128k.bin"), "rb").read()
    ld = open(os.path.join(fa.EXTRACTED, "loader_68000.bin"), "rb").read()
    a = fa.INTRO_PAINTING_PAL - fa.INTRO_LOADER
    pal = struct.unpack(">16H", ld[a:a + 32])
    rgb = np.array([[((c >> 8) & 15) * 17, ((c >> 4) & 15) * 17, (c & 15) * 17] for c in pal], np.uint8)
    return Image.fromarray(rgb[planar_to_indices(d, 640, 400, 4)])


def tableau():
    """Le tableau de l'intro en 320 x 240 : la capture du proprietaire (beast-falcon assets/intro/tableau.png) ; chez le
    joueur (convertisseur, docs/byod-1mo.md) : son image (BEAST_TABLEAU), sinon celle des disques."""
    chemin = os.environ.get("BEAST_TABLEAU") or TABLEAU
    im = Image.open(chemin).convert("RGB") if os.path.exists(chemin) else tableau_disque()
    return im.resize(TABLEAU_TAILLE, Image.LANCZOS)


def source(nom):
    if nom == "tableau":
        return centrer(np.array(tableau()))
    fichier = dict(fa.INTRO_IMAGES)[{"titre": "title"}.get(nom, nom)]  # (noms anglais de beast-falcon)
    d = open(os.path.join(fa.EXTRACTED, fichier), "rb").read()
    return centrer(amiga5(d, palettes_intro()[nom]))


FICHIERS = {"psy": "PSY.PCS", "refl": "REFL.PCS", "titre": "TITRE.PCS", "tableau": "TABLEAU.PCS"}


def main():
    sortie = sys.argv[1]
    noms = sys.argv[2:] or list(FICHIERS)
    os.makedirs(sortie, exist_ok=True)
    for nom in noms:
        img = source(nom)
        chemin = os.path.join(sortie, FICHIERS[nom])
        make_pcs.ecrire(chemin, img, exact=nom != "tableau")  # (32 couleurs de l'Amiga : telles quelles sur le STE ; comme beast-ste)
        if os.environ.get("APERCU"):
            Image.fromarray(img).save(os.path.join(sortie, f"{nom}_src.png"))
            Image.fromarray(make_pcs.rendu(chemin)[:, make_pcs.XMIN:]).save(os.path.join(sortie, f"{nom}_pcs.png"))
        print(f"{FICHIERS[nom]} : {os.path.getsize(chemin)} octets")


if __name__ == "__main__":
    main()
