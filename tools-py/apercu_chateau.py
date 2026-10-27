"""Apercu des couleurs du chateau (STE : places 8-15 partagees par le fond et le heros, docs/chateau-ste.md).
Scene de l'arrivee (premier plan, fond, heros arme), en couleurs de l'original puis pour chaque option : places 9-11
(les bruns du fond, partages avec les gris du heros), 12-15 ; le fond, le heros et l'arme prennent la place la plus
proche. Usage : apercu_chateau.py sortie.png
"""
import os
import sys

import numpy as np
from PIL import Image, ImageDraw

sys.path.insert(0, os.path.dirname(__file__))
import make_souter as ms  # noqa: E402

FALCON = os.path.expanduser("~/Projets/beast-falcon")
sys.path.insert(0, os.path.join(FALCON, "tools-py"))
import hero_img as h  # noqa: E402
import make_assets as ma  # noqa: E402

CAMERA, Y0 = 1000, 520
# (8 : creature ; 12 767, 13 a00, 15 348 : heros)
OPTIONS = {
    "A : bruns du fond exacts (443 332 221), arme abd": [0x544, 0x443, 0x332, 0x221, 0x767, 0xA00, 0xABD, 0x348],
    "B : gris neutres (444 333 222), arme abd": [0x544, 0x444, 0x333, 0x222, 0x767, 0xA00, 0xABD, 0x348],
    "C : comme A, 767 -> 656 (heros moins rose)": [0x544, 0x443, 0x332, 0x221, 0x656, 0xA00, 0xABD, 0x348],
}
DYN = (8,)


def rgb(c):
    return np.array([(c >> 8) & 15, (c >> 4) & 15, c & 15])


def proche(places, c):
    """Place (0, 9-15) la plus proche de c (noir compris)."""
    dispo = [(0, 0)] + [(8 + k, v) for k, v in enumerate(places) if 8 + k not in DYN]
    return min(dispo, key=lambda kv: int(((rgb(kv[1]) - rgb(c)) ** 2).sum()))[0]


def scene(places=None):
    """Image 320x200 $0RGB : places None = couleurs de l'original."""
    carte, tuiles = ms.tuiles_chateau()
    mem = open(os.path.join(ms.mp.ETAT, ms.CH_PAL_ETAT + ".bin"), "rb").read()
    pp = [0] + ms.palette_pp(mem, ma.CASTLE_PALETTES[0])
    import planar
    f = planar.planar_to_indices(open(os.path.join(ms.mp.JEU, "38678.bin"), "rb").read(), 320, ms.FH, 3)
    fc = np.array(ms.CH_FOND_COUL)[f]
    amem = bytes(0x20000) + open(os.path.join(ma.EXTRACTED, "jeu", "386d0.bin"), "rb").read()
    pal_h = list(ma.HERO_PAL)
    pal_h[9:12] = ma.WEAPON3_COL
    hc = np.array(pal_h)[np.fliplr(h.frame16(amem, 0x20004))]   # (fichier tourne vers la gauche)
    hc[np.fliplr(h.frame16(amem, 0x20004)) == 0] = -1
    conv = (lambda c: c) if places is None else (lambda c: ([0] + [0] * 8 + places[1:])[proche(places, c)]
                                                 if c else 0)
    conv_v = np.vectorize(conv)
    img = np.zeros((200, 320), np.int64)
    for i in range(ms.FH):
        y = Y0 + i
        r, ly = divmod(y, 25)
        for x in range(320):
            X = CAMERA + x
            v = tuiles[carte[(X // 32) * ms.RANGEES + r]][ly, X % 32]
            img[ms.BANDEAU + i, x] = pp[v] if v else fc[i, (x + CAMERA // 2) % 320]
    img[ms.BANDEAU:] = np.where(img[ms.BANDEAU:] == img[ms.BANDEAU:], img[ms.BANDEAU:], 0)
    # le fond (pas le premier plan) dans les places
    for i in range(ms.FH):
        y = Y0 + i
        r, ly = divmod(y, 25)
        for x in range(320):
            X = CAMERA + x
            if not tuiles[carte[(X // 32) * ms.RANGEES + r]][ly, X % 32]:
                img[ms.BANDEAU + i, x] = conv(int(img[ms.BANDEAU + i, x]))
    hx, hy = ms.HEROS_X - 20, ms.BANDEAU + ms.HEROS_Y + 20
    for ly in range(hc.shape[0]):
        for x in range(32):
            if hc[ly, x] >= 0:
                img[hy + ly, hx + x] = conv(int(hc[ly, x]))
    return img


def png(img, zoom=2):
    rgb_ = np.stack([(img >> 8) & 15, (img >> 4) & 15, img & 15], -1).astype(np.uint8) * 17
    return Image.fromarray(rgb_).resize((320 * zoom, 200 * zoom), Image.NEAREST)


def main():
    lignes = [("original (Amiga, Falcon)", scene())] + [(n, scene(p)) for n, p in OPTIONS.items()]
    W = Image.new("RGB", (640 * 2, (400 + 20) * ((len(lignes) + 1) // 2)), (40, 40, 40))
    d = ImageDraw.Draw(W)
    for k, (nom, img) in enumerate(lignes):
        x, y = 640 * (k % 2), 420 * (k // 2)
        W.paste(png(img), (x, y + 20))
        z = png(img, 4).crop((4 * (ms.HEROS_X - 60), 4 * (ms.BANDEAU + ms.HEROS_Y), 4 * (ms.HEROS_X + 40),
                              4 * (ms.BANDEAU + ms.HEROS_Y + 80)))
        W.paste(z, (x + 640 - 400 - 4, y + 20 + 400 - 320 - 4))
        d.text((x + 6, y + 4), nom, fill=(255, 255, 255))
    W.save(sys.argv[1] if len(sys.argv) > 1 else "apercu_chateau.png")


if __name__ == "__main__":
    main()
