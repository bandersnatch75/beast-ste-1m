"""Apercu des couleurs du heros dans les souterrains (STE : 8 places fixes pour le fond et le heros, docs/souterrains-ste.md).
Pour chaque option : places du fond (4 bruns, les 3 couleurs rares fusionnees) et 4 places du heros ; le heros prend
la place la plus proche parmi le noir, le fond et les siennes. Planche : original, puis chaque option, heros sur le
fond de l'arbre, zoom 3. Usage : apercu_heros_souter.py sortie.png
"""
import os
import sys

import numpy as np
from PIL import Image

FALCON = os.path.expanduser("~/Projets/beast-falcon")
sys.path.insert(0, os.path.join(FALCON, "tools-py"))
import hero_img as h  # noqa: E402
import make_assets as ma  # noqa: E402
import planar  # noqa: E402

JEU = os.path.join(FALCON, "assets", "extracted", "jeu")
FOND = [0x000, 0x654, 0x543, 0x432, 0x321, 0x888, 0x555, 0x333]
OPTIONS = {
    "fond inchange": ([0x654, 0x543, 0x432, 0x321], [0x767, 0xA00, 0xDDD, 0x348]),
    "bruns du fond +1 de bleu (partages)": ([0x654, 0x544, 0x433, 0x322], [0x767, 0xA00, 0xDDD, 0x348]),
}
IMAGES = [0, 2, 4, 19, 26]


def rgb(c):
    return np.array([(c >> 8) & 15, (c >> 4) & 15, c & 15])


def proche(dispo, c):
    return min(dispo, key=lambda p: int(((rgb(p) - rgb(c)) ** 2).sum()))


def main():
    hmem = bytes(0x20000) + open(os.path.join(JEU, "385f0.bin"), "rb").read()
    frames = [h.frame16(hmem, 0x20004 + i * 2 * h.FRAME) for i in IMAGES]
    fond = planar.planar_to_indices(open(os.path.join(JEU, "38610.bin"), "rb").read(), 320, 184, 3)[60:120, 0:40 * len(IMAGES)]
    lignes = []
    for nom, (fb, hp) in [("original", (FOND[1:5], None))] + list(OPTIONS.items()):
        dispo = [0] + fb + hp if hp else None
        fpal = [0] + fb + [proche([0] + fb + (hp or []), c) for c in FOND[5:]] if hp else FOND
        img = np.array(fpal)[fond].astype(np.int32)
        for k, f in enumerate(frames):
            for y in range(f.shape[0]):
                for x in range(32):
                    v = f[y, x]
                    if v and y + 4 < img.shape[0]:
                        c = ma.HERO_PAL[v]
                        img[y + 4, 40 * k + 4 + x] = proche(dispo, c) if dispo else c
        lignes.append(img)
        print(nom, ":", {f"{c:03x}": f"{proche(dispo, c):03x}" for c in sorted(set(ma.HERO_PAL[1:13]))} if dispo else "")
    img = np.concatenate([np.concatenate([l, np.full((2, l.shape[1]), 0xF0F)]) for l in lignes])
    rgb8 = np.stack([(img >> 8) & 15, (img >> 4) & 15, img & 15], -1).astype(np.uint8) * 17
    Image.fromarray(rgb8).resize((img.shape[1] * 3, img.shape[0] * 3), Image.NEAREST).save(sys.argv[1])


if __name__ == "__main__":
    main()
