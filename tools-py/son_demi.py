#!/usr/bin/env python3
"""Banque son (SONPLAIN.BIN, SONPUITS.BIN, SONCHAT.BIN, SONJET.BIN : image du lecteur de David Whittaker chargee en $500)
-> version 1 Mo, echantillons a mi-frequence (docs/version-1mo.md, "Son de la plaine"). Les adresses de chaque banque
(tables des instruments et des bruitages, table des boucles, ecart des bruitages) sont retrouvees dans le code du lecteur
(comme beast-falcon make_assets.py sound_bank) ; ci-dessous, celles de la plaine.

Le STE mixe a 6258 Hz : rien au-dela de 3,1 kHz. Des echantillons de 12 516 Hz et plus (instruments a 19 900 Hz,
bruitages a 19 900-23 700 Hz), on garde un octet sur deux, sans filtre : le mixeur du STE prend deja l'echantillon le
plus proche a 6258 Hz, sans filtre : il choisit a peu pres les memes octets qu'avant. Sauf les echantillons faits
surtout d'aigus (plus d'energie au-dessus du quart de leur frequence qu'en dessous : la cymbale, instrument 5, 1520
octets) : le mixeur les replie dans toute la bande, et un octet sur deux changeait ce repli (graves de la musique 2 :
-6,5 dB entre 62 et 125 Hz) ; filtres, ils devenaient deux fois plus faibles. En-tete (longueur.l,
frequence.w) : longueur / 2, frequence telle que le lecteur calcule une periode de base double de l'originale
(3579545 // frequence : meme hauteur, au cycle pres) ; table des instruments du lecteur ($c9a, 12 octets : +4 decalage
de la boucle en octets, -1 sans boucle) : decalage / 2 (pair). Seule difference de jeu : le vibrato garde son pas de
periode (+-1, 2) : moitie moins profond. Les instruments restent a $1d6c
(table parcourue par le lecteur), suivis de leurs 64 octets de silence, puis des donnees qui les suivaient ($14df0-$15cac :
lues relativement a la fin des instruments, pointeur $16e4(a3) = fin + 64 ; le bruitage $300 y lit a + $280), puis
des bruitages (l'ecart `adda.l #$13f40,a0` du lecteur corrige) : l'ordre de l'original, resserre. Code du lecteur
inchange : les corrections (SONPLAIN.COR) restent valables.

Intro (SONIN1M.BIN, 2026-12-19, choix du proprietaire apres ecoute) : seuls les instruments sans aigus et sans boucle
(3, 7, 8 : au plus 2 % d'ecart dans le mixeur, contre 21-32 % pour les autres) passent a mi-frequence (`--seuls`) : la
banque tient sur la disquette 1, la musique est presque celle de la version 4 Mo (enregistrements compares : 23 dB de
rapport signal / erreur, 1,4 dB avant). L'instrument 6, lui aussi sans aigus, a une boucle : divise, sa boucle se decale
d'un octet et toute la musique s'en eloigne (1,5 dB).

Usage : son_demi.py BANQUE.BIN sortie.bin [--seuls i,j,...]   (--seuls : ces instruments seulement, les autres tels quels)
"""
import os
import struct
import sys

import numpy as np


BASE = 0x500
HORLOGE = 0x369E99             # move.l #$369e99,d2 ; divu.w frequence,d2
# (plaine : instruments a $1d6c (lea $1d6c(pc),a0), 8 ; table des boucles $c9a (lea $c9a(pc),a5) ; bruitages a $1d6c +
# $13f40 (adda.l #$13f40,a0 en $14ce), 10 ; entre les deux, $14df0-$15cac)


def analyse(mem):
    """Adresses de la banque, dans le code du lecteur : les deux boucles qui calculent les periodes de base
    (move.l #$369e99,d2), instruments puis bruitages : lea table(pc),a0 [adda.l #ecart,a0] lea boucles(pc),a5
    moveq #n-1,d1 -> (instr, nb, table_i), (ecart, adresse de l'adda.l, nb)."""
    sys.path.insert(0, os.path.join(os.environ.get("BEAST_FALCON") or os.path.expanduser("~/Projets/beast-falcon"),
                                    "tools-py"))
    import rdisasm
    code, _, _ = rdisasm.explore(bytes(mem), [0x500, 0x50E, 0x51C, 0x52A, 0x538, 0x546, 0x554, 0x55E])
    pcs = sorted(code)
    blocs = []
    for i, pc in enumerate(pcs):
        if code[pc].mnemonic == "move.l" and code[pc].op_str.startswith("#$369e99"):
            v = {}
            for q in pcs[max(0, i - 30):i]:
                ins = code[q]
                if ins.mnemonic.startswith("lea") and ins.op_str.endswith("(pc), a0"):
                    v["a0"] = int(ins.op_str.split("(")[0].lstrip("$"), 16)
                elif ins.mnemonic.startswith("adda.l") and ins.op_str.startswith("#$") and ins.op_str.endswith("a0"):
                    v["ecart"], v["ecart_pc"] = int(ins.op_str.split(",")[0].lstrip("#$"), 16), q
                elif ins.mnemonic.startswith("lea") and ins.op_str.endswith("(pc), a5"):
                    v["a5"] = int(ins.op_str.split("(")[0].lstrip("$"), 16)
                elif ins.mnemonic == "moveq" and ins.op_str.endswith("d1"):
                    v["n"] = int(ins.op_str.split(",")[0].lstrip("#$"), 16) + 1
            blocs.append(v)
    if len(blocs) == 1:                  # (banque de l'intro : instruments seulement, pas de bruitages)
        i = blocs[0]
        return (i["a0"], i["n"], i["a5"]), None
    assert len(blocs) == 2 and "ecart" in blocs[1] and blocs[1]["a0"] == blocs[0]["a0"], blocs
    i, b = blocs
    return (i["a0"], i["n"], i["a5"]), (b["ecart"], b["ecart_pc"], b["n"])
SEUIL = 2 * 6258               # frequence a partir de laquelle on divise par 2


def table(mem, a, n):
    """[(longueur, frequence, donnees)] de n entrees a partir de a ; et l'adresse de fin."""
    res = []
    for _ in range(n):
        lg, f = struct.unpack(">IH", mem[a:a + 6])
        res.append((lg, f, bytes(mem[a + 6:a + 6 + lg])))
        a += 6 + lg
    return res, a


def demi(donnees):
    """Echantillons 8 bits -> un octet sur deux (longueur paire : le lecteur la compte en mots)."""
    y = donnees[::2]
    return y[:len(y) & ~1]


def frequence_demi(f):
    """Frequence de l'en-tete pour une periode de base double : HORLOGE // nf == 2 * (HORLOGE // f)."""
    p = 2 * (HORLOGE // f)
    nf = HORLOGE // p
    while HORLOGE // nf > p:
        nf += 1
    while HORLOGE // nf < p:
        nf -= 1
    assert HORLOGE // nf == p, (f, nf)
    return nf


def aigu(d):
    """L'echantillon est-il fait surtout d'aigus (au-dela du quart de sa frequence) ?"""
    x = np.frombuffer(d, np.int8).astype(np.float64)
    e = np.abs(np.fft.rfft(x - x.mean())) ** 2
    return e[len(e) // 2:].sum() > e[:len(e) // 2].sum()


SEULS = None                             # (--seuls : rangs des instruments a diviser ; None : tous)


def entree(lg, f, d, rang=None):
    if f < SEUIL or aigu(d) or (SEULS is not None and rang not in SEULS):
        return struct.pack(">IH", lg, f) + d, None
    d2 = demi(d)
    return struct.pack(">IH", len(d2), frequence_demi(f)) + d2, (f, lg, len(d2))


def main():
    global SEULS
    src, dst = sys.argv[1:3]
    if "--seuls" in sys.argv:
        SEULS = {int(x) for x in sys.argv[sys.argv.index("--seuls") + 1].split(",")}
    img = open(src, "rb").read()
    mem = bytearray(BASE) + bytearray(img)
    (INSTR, NB_INSTR, TABLE_I), br = analyse(mem)
    instr, fin_i = table(mem, INSTR, NB_INSTR)
    silence = bytes(mem[fin_i:fin_i + 0x40])
    assert not any(silence)
    if br is None:                       # (sans bruitages : les donnees qui suivent les instruments restent telles quelles)
        print(f"son_demi : instruments ${INSTR:x} ({NB_INSTR}), boucles ${TABLE_I:x}, pas de bruitages")
        ECART = ECART_PC = None
        SEQ0 = SEQ1 = fin_i + 0x40
        bruits, fin_b = [], fin_i + 0x40
    else:
        ECART, ECART_PC, NB_BRUIT = br
        print(f"son_demi : instruments ${INSTR:x} ({NB_INSTR}), boucles ${TABLE_I:x}, bruitages ${INSTR + ECART:x} "
              f"({NB_BRUIT}, ecart en ${ECART_PC:x})")
        SEQ0, SEQ1 = fin_i + 0x40, INSTR + ECART
        bruits, fin_b = table(mem, INSTR + ECART, NB_BRUIT)
    assert fin_b <= len(mem) and SEQ0 <= SEQ1
    out = bytearray(mem[:INSTR])
    for i, (lg, f, d) in enumerate(instr):
        e, info = entree(lg, f, d, i)
        out += e
        if info:
            b = struct.unpack(">I", out[TABLE_I + 12 * i + 4:TABLE_I + 12 * i + 8])[0]
            if b != 0xFFFFFFFF:
                struct.pack_into(">I", out, TABLE_I + 12 * i + 4, (b // 2) & ~1)
            print(f"instrument {i} ({f} Hz) : {info[1]} -> {info[2]} octets, boucle "
                  f"{'aucune' if b == 0xFFFFFFFF else f'{b} -> {(b // 2) & ~1}'}")
    out += silence
    out += mem[SEQ0:SEQ1]
    tb = len(out)
    for lg, f, d in bruits:
        e, info = entree(lg, f, d)
        out += e
        if info:
            print(f"bruitage {f} Hz : {info[1]} -> {info[2]} octets")
    out += mem[fin_b:]                   # (la fin de l'image, apres les bruitages)
    if ECART_PC is not None:
        assert struct.unpack(">I", out[ECART_PC + 2:ECART_PC + 6])[0] == ECART
        struct.pack_into(">I", out, ECART_PC + 2, tb - INSTR)
    res = bytes(out[BASE:])
    open(dst, "wb").write(res)
    print(f"son_demi : {len(img)} -> {len(res)} octets (bruitages a ${tb:x})")


if __name__ == "__main__":
    main()
