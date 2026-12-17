#!/usr/bin/env python3
"""Echantillons prepares pour le mixeur rapide du STE (docs/son-ste.md, "Mixeur prepare").

Le lecteur de David Whittaker (banque de beast-falcon) tourne dans un emulateur 68000 (machine68k, comme
beast-falcon tools-py/sound_ref.py) sur les morceaux donnes ; chaque note (depart du DMA d'une voix) est rangee par
sa cle : segment de depart (adresse, longueur) et segment de boucle (les registres de Paula a la fin du premier tick).
Pour chaque cle et chaque hauteur de base (la periode la plus frequente d'une note : le vibrato est retire), le son
de la note est reechantillonne a 6258 Hz d'un seul tenant (attaque puis boucle deroulee), en octets non signes
(echantillon + 128) : le mixeur n'a plus qu'a lire 4 trames par mot long, decaler (volume en puissance de 2) et
additionner.

Usage : make_sonprep.py banque.bin sortie.bin morceau... [--wav ref.wav morceau secondes] [--sauf ADR]... [--seul ADR]...
  (--seul : seules ces notes preparees, les autres au mixeur d'origine : version 1 Mo, un budget de memoire)
  (python de beast-falcon : ~/Projets/beast-falcon/tools/venv/bin/python)

Une note bouclee : l'attaque, puis assez de boucles pour un retour en arriere d'un nombre entier de boucles
(multiple de 4 trames a 0,5 % pres ; tout l'echantillon boucle : ses donnees seules) ; une note dont la boucle est le silence du lecteur : l'attaque seule.

Format de sortie (gros-boutiste) :
  "SPR1", nb cles.w, nb variantes.w, nb periodes.w, 0.w
  cles (18 octets) : debut.l (depuis l'image du lecteur), longueur.w (mots, comme Paula), boucle.l, longueur.w,
                     index dans la table des periodes.w, periode minimale.w, nombre de periodes.w
  periodes (2 octets) : variante.w de chaque periode de pmin a pmax (la hauteur de base la plus proche) : une
                     lecture directe a chaque tick (le vibrato change la periode presque a chaque tick)
  variantes (16 octets) : donnees.l (depuis le debut du fichier), trames.l (multiple de 4), retour.l (trames
                     ramenees en arriere a la fin des donnees : un nombre entier de boucles ; 0 : la note s'arrete),
                     periode de base.w, attaque.w (trames, multiple de 4 : a cette position, les registres de Paula
                     doivent etre la boucle de la cle, sinon la note s'arrete)
  donnees : octets non signes.
"""
import collections
import math
import os
import struct
import sys
import wave

ICI = os.path.dirname(os.path.abspath(__file__))
BF = os.environ.get("BEAST_FALCON", os.path.expanduser("~/Projets/beast-falcon"))
sys.path.insert(0, os.path.join(BF, "tools-py"))   # (sound_ref.py de beast-falcon ; convertisseur : a cote, dans ICI)
sys.path.insert(0, ICI)
import machine68k as m68k  # noqa: E402
import sound_ref as sr  # noqa: E402

CLOCK = 3546895
FREQ = 6258
FPT, FPT_FRAC = 125, 267           # trames par tick (1/10000) : son_fpt, son_fpt_frac de src/son.s
PER_MIN = 124
RETOUR_MIN = 128                   # trames d'un retour en arriere au moins (fin des donnees d'une note bouclee)
GROUPE = 0.02                      # bases a 2 % pres : la meme variante (vibrato +-0,6 % ; demi-ton : 6 %)
TICKS_MAX = 15000                  # 300 s par morceau au plus (boucle detectee avant)


class Pilote(sr.Driver):
    def __init__(self, image):
        self.mc = m68k.Machine(m68k.CPUType.M68000, 2048)
        self.mem = self.mc.mem
        self.chip = bytes(0x500) + image
        self.mem.w_block(0, self.chip)
        self.mem.w16(sr.BACK, 0x60FE)
        self.paula = sr.Paula()
        p = self.paula
        self.mem.reserve_special_range(0xDF)
        self.mem.set_special_range_write_funcs(0xDF0000, 1, lambda a, v: None, p.w16, p.w32)
        self.mem.set_special_range_read_funcs(0xDF0000, 1, lambda a: 0, lambda a: 0, lambda a: 0)
        self.mem.set_special_range_write_funcs(0xBF0000, 1, lambda a, v: None, lambda a, v: None,
                                               lambda a, v: None)
        self.mem.set_special_range_read_funcs(0xBF0000, 1, lambda a: 0, lambda a: 0, lambda a: 0)

    def tick(self):  # (sound_ref.Driver.tick remet a zero une autre liste que celle que Paula remplit)
        self.paula.writes = []
        self.call(0x50E)
        return list(self.paula.writes)

    def etat(self):
        return bytes(self.mem.r_block(0x500, 0x18E0 - 0x500))


def journal(image, num, ticks=TICKS_MAX):
    """Ecritures dans Paula, tick par tick, jusqu'a la boucle du morceau (deux tours) ou ticks."""
    p = Pilote(image)
    p.call(0x500, num)
    vus, j = {}, []
    for t in range(ticks):
        e = p.etat()
        if e in vus:
            debut = vus[e]
            j += j[debut:t]            # un second tour : les notes qui passent la boucle
            break
        vus[e] = t
        j.append(p.tick())
    return j, p.chip


def trames_par_tick(n):
    """Trames produites a chaque tick, par 4 (son_produire : la dette de trames, arrondie a 4)."""
    acc, dette, r = 0, 0, []
    for _ in range(n):
        d = FPT
        acc += FPT_FRAC
        if acc >= 10000:
            acc -= 10000
            d += 1
        dette += d
        k = dette & ~3
        dette -= k
        r.append(k)
    return r


class Voix:
    """Registres et etat d'une voix, comme src/son.s (son_dma, VX_*)."""

    def __init__(self):
        self.act = False
        self.dep = False
        self.deb = 0
        self.lon = 0


def parcourir(j, visiter):
    """Rejoue le journal comme le STE : DMACON, registres ; visiter(t, k, voix, reg) apres chaque tick."""
    reg = sr.Paula()
    vx = [Voix() for _ in range(4)]
    for t, ecr in enumerate(j):
        for v, o, val in ecr:
            if v < 0:
                if val & 0x8000:
                    on = val & 0xF
                    for k in range(4):
                        if on & (1 << k) and not vx[k].act:
                            vx[k].act = vx[k].dep = True
                            vx[k].deb, vx[k].lon = reg.lc[k], reg.len[k]
                else:
                    for k in range(4):
                        if val & (1 << k):
                            vx[k].act = False
                reg.w16(0xDFF096, val)
            else:
                reg.w16(0xDFF0A0 + 16 * v + o, val)
        visiter(t, vx, reg)


def silence_boucle(chip, adr, lmots):
    """Boucle courte toute a zero (le silence du lecteur) : la note s'arrete a la fin de son attaque."""
    if lmots > 32:
        return False
    return not any(chip[adr:adr + 2 * max(lmots, 1)])


def per_de(reg, k):
    return max(reg.per[k], PER_MIN)


def regrouper(compte):
    """Hauteurs de base -> groupes de bases a GROUPE pres ; chaque groupe : sa base la plus frequente."""
    r, groupe = [], []
    for b in sorted(compte):
        if groupe and (b - groupe[0]) > GROUPE * groupe[0]:
            r.append(max(groupe, key=lambda x: (compte[x], -x)))
            groupe = []
        groupe.append(b)
    if groupe:
        r.append(max(groupe, key=lambda x: (compte[x], -x)))
    return set(r)


def construire(banque, morceaux, sauf=(), seul=None):
    """Notes des morceaux -> cles, variantes (cle, hauteur de base), periodes -> variante.
    Cle d'une note : son debut (adresse, longueur) et sa boucle, c'est-a-dire les registres de Paula au tick ou
    l'attaque se termine (comme Paula, qui les reprend a la fin du segment ; le lecteur ne met souvent le silence en
    boucle qu'au tick qui suit le depart) ; une seule cle par debut (la boucle la plus frequente)."""
    image = open(banque, "rb").read()
    notes = []                               # [debut, [periodes par tick], [registres (lc, len) par tick], ticks]
    chip = None
    for num in morceaux:
        j, chip = journal(image, num)
        ntr = trames_par_tick(len(j))
        cour = [None] * 4

        def vis(t, vx, reg):
            for k in range(4):
                v = vx[k]
                if v.dep:
                    v.dep = False
                    if v.act and v.deb - 0x500 not in sauf and (seul is None or v.deb - 0x500 in seul):
                        cour[k] = [(v.deb, v.lon), [], [], []]
                        notes.append(cour[k])
                    else:
                        cour[k] = None
                if not v.act:
                    cour[k] = None
                if cour[k] is not None:
                    cour[k][1].append(per_de(reg, k))
                    cour[k][2].append((reg.lc[k], reg.len[k]))
                    cour[k][3].append(ntr[t])
        parcourir(j, vis)
        print(f"morceau {num} : {len(j)} ticks ({len(j) / 50:.0f} s)", file=sys.stderr)
    bases = collections.defaultdict(collections.Counter)
    vues = collections.defaultdict(set)
    boucles = collections.defaultdict(collections.Counter)
    for deb, pers, regs, tailles in notes:
        if not pers:
            continue
        b = collections.Counter(pers).most_common(1)[0][0]
        bases[deb][b] += 1
        vues[deb].update(pers)
        att = 2 * deb[1] * FREQ * b / CLOCK  # trames de l'attaque a la hauteur de base
        f = 0
        for r, n in zip(regs, tailles):
            f += n
            if f >= att:                     # le tick ou l'attaque finit : la boucle de Paula
                boucles[deb][r] += 1
                break
    cles, par_debut = [], {}
    for deb in sorted(bases):
        bou = boucles[deb].most_common(1)[0][0] if boucles[deb] else deb
        c = (deb[0], deb[1], bou[0], bou[1])
        cles.append(c)
        par_debut[deb] = c
        # bases voisines (a GROUPE pres : le vibrato deplace la plus frequente d'une note) : une seule (sinon le
        # vibrato passe de l'une a l'autre a chaque tick, la position sautant a chaque fois : un frottement)
        bases[deb] = regrouper(bases[deb])
    variantes = []                           # (cle, base)
    index_var = {}
    table_per = {}
    for c in cles:
        deb = (c[0], c[1])
        bs = sorted(bases[deb])
        for b in bs:
            index_var[(c, b)] = len(variantes)
            variantes.append((c, b))
        table_per[c] = sorted((p, index_var[(c, min(bs, key=lambda b: (abs(b - p), b)))]) for p in vues[deb])
    return image, chip, cles, variantes, table_per, notes


def longueurs(chip, variantes):
    """Pour chaque variante : trames de l'attaque, trames d'une boucle, boucle silencieuse."""
    r = []
    for (deb, lon, bdeb, blon), base in variantes:
        pas = CLOCK / base / FREQ            # octets de l'echantillon par trame
        att = 2 * lon / pas
        boucle = 2 * max(blon, 1) / pas
        r.append((att, boucle, silence_boucle(chip, bdeb, blon)))
    return r


def retour_boucle(boucle):
    """Un nombre entier de boucles, proche d'un multiple de 4 trames (au moins RETOUR_MIN trames : moins de morceaux
    de mixage)."""
    best = None
    for m in range(1, 200):
        x = m * boucle
        if x < RETOUR_MIN:
            continue
        j = 4 * round(x / 4)
        err = abs(j - x) / x
        if best is None or err < best[0] - 1e-9:
            best = (err, j)
        if err < 0.005:
            break
    return best[1]


class Mixeur:
    """Le mixeur prepare du STE (src/son.s), en Python : positions, changements de hauteur, fins, volumes."""

    def __init__(self, cles, variantes, table_per, nb_trames, retours, attaques):
        self.cle_index = {c: i for i, c in enumerate(cles)}
        self.par_debut = {(c[0], c[1]): c for c in cles}
        self.attaques = attaques             # trames de l'attaque (multiple de 4) : la boucle y est verifiee
        self.variantes = variantes
        self.table_per = table_per
        self.nb = nb_trames
        self.retours = retours
        self.maxi = [0] * len(variantes)

    def var_de(self, cle, per):
        t = self.table_per[cle]              # (src/son.s : table directe de pmin a pmax, bornee)
        per = min(max(per, t[0][0]), t[-1][0])
        return min(t, key=lambda e: (abs(e[0] - per), e[0]))[1]

    def jouer(self, j, rendu=None, donnees=None):
        """Rejoue le journal ; avec rendu : les trames de chaque cote (liste de listes)."""
        ntr = trames_par_tick(len(j))
        etat = [dict(cle=None, var=-1, pos=0, pper=0, fin=False) for _ in range(4)]
        sortie = []

        def vis(t, vx, reg):
            n = ntr[t]
            vals = [[0] * n for _ in range(4)]
            for k in range(4):
                v, e = vx[k], etat[k]
                if v.dep:
                    v.dep = False
                    e.update(cle=self.par_debut.get((v.deb, v.lon)), var=-1, pos=0, pper=0, fin=False)
                if not v.act or e['cle'] is None or e['fin']:
                    continue
                per = per_de(reg, k)
                if per != e['pper']:
                    nv = self.var_de(e['cle'], per)
                    if e['var'] >= 0 and nv != e['var']:
                        e['pos'] = (e['pos'] * self.variantes[nv][1] // self.variantes[e['var']][1]) & ~3
                        if self.nb and e['pos'] >= self.nb[nv]:
                            e['pos'] = self.nb[nv] - 4
                    e['var'], e['pper'] = nv, per
                vol = min(reg.flight[k], 64)
                d = decalage(vol)
                i = 0
                while i < n:
                    var = e['var']
                    if self.nb:
                        m = min(n - i, self.nb[var] - e['pos'])
                    else:
                        m = n - i
                    att = self.attaques[var]
                    if e['pos'] < att:               # (src/son.s : morceau arrete a la fin de l'attaque)
                        m = min(m, att - e['pos'])
                    if rendu is not None and d:
                        dat, o = donnees[var], e['pos']
                        b = 128 >> d
                        for q in range(m):
                            vals[k][i + q] = (dat[o + q] >> d) - b
                    avant = e['pos']
                    e['pos'] += m
                    i += m
                    if avant < att <= e['pos'] and (reg.lc[k], reg.len[k]) != e['cle'][2:]:
                        e['fin'] = True              # fin de l'attaque : pas la boucle preparee, la note s'arrete
                        break
                    if e['pos'] > self.maxi[var]:
                        self.maxi[var] = e['pos']
                    if self.nb and e['pos'] >= self.nb[var]:
                        if self.retours[var]:
                            e['pos'] -= self.retours[var]
                        else:
                            e['fin'] = True
                            break
            if rendu == "voix":                # (essai : les 4 voix separees)
                for q in range(n):
                    sortie.append((vals[0][q], vals[1][q], vals[2][q], vals[3][q]))
            elif rendu is not None:
                for q in range(n):
                    sortie.append((vals[0][q] + vals[3][q], vals[1][q] + vals[2][q]))
        parcourir(j, vis)
        return sortie


def decalage(vol):
    """Volume 0-64 -> decalage du mixeur (64 : 1, comme la table du STE / 2 ; 0 : muet)."""
    if vol <= 0:
        return 0
    return min(7, 1 + round(math.log2(64 / vol)))


def reechantillonner(chip, cle, base, n):
    deb, lon, bdeb, blon = cle
    dd = base * FREQ                         # (en entiers : le meme calcul sur le STE, op_reech d'INSTALL.PRG)
    la, lb = 2 * lon, 2 * max(blon, 1)
    out = bytearray(n)
    for f in range(n):
        i = f * CLOCK // dd
        if i < la:
            b = chip[deb + i]
        else:
            b = chip[bdeb + (i - la) % lb]
        out[f] = (b + 128) & 0xFF
    return bytes(out)


def main():
    a = sys.argv[1:]
    wav = None
    if "--wav" in a:
        i = a.index("--wav")
        wav = (a[i + 1], int(a[i + 2]), float(a[i + 3]))
        a = a[:i] + a[i + 4:]
    sauf = set()
    while "--sauf" in a:                     # (--sauf ADR : notes qui commencent a ADR, hexadecimal depuis l'image du lecteur,
        i = a.index("--sauf")                #  laissees au mixeur d'origine : un fichier plus petit)
        sauf.add(int(a[i + 1], 16))
        a = a[:i] + a[i + 2:]
    seul = None
    while "--seul" in a:                     # (--seul ADR : seules ces notes preparees ; version 1 Mo)
        i = a.index("--seul")
        seul = (seul or set()) | {int(a[i + 1], 16)}
        a = a[:i] + a[i + 2:]
    banque, sortie, morceaux = a[0], a[1], [int(x) for x in a[2:]]
    image, chip, cles, variantes, table_per, notes = construire(banque, morceaux, sauf, seul)
    lg = longueurs(chip, variantes)
    retours = [0 if s else retour_boucle(b) for (_, b, s) in lg]
    attaques = [4 * math.ceil(att / 4) for (att, _, _) in lg]
    # premiere passe : positions atteintes (donnees sans fin)
    mx = Mixeur(cles, variantes, table_per, None, retours, attaques)
    for num in morceaux:
        mx.jouer(journal(image, num)[0])
    nb = []
    for v, ((att, boucle, sil), r) in enumerate(zip(lg, retours)):
        (deb, lon, bdeb, blon), _ = variantes[v]
        if sil:                              # attaque seule, puis la note s'arrete
            n = 4 * math.ceil(att / 4)
        elif (deb, lon) == (bdeb, blon):     # tout l'echantillon boucle : r trames = un nombre entier de boucles
            n = r
        else:                                # attaque et un retour (des boucles) : on revient en arriere de r
            n = 4 * math.ceil((att + r) / 4) + 4
        if mx.maxi[v] + 4 < n:               # jamais joue plus loin : donnees coupees (la note s'arreterait la)
            n = 4 * math.ceil(mx.maxi[v] / 4) + 4
            if n - r < (0 if (deb, lon) == (bdeb, blon) else att):
                retours[v] = 0
        nb.append(n)
    donnees = [reechantillonner(chip, c, b, n) for (c, b), n in zip(variantes, nb)]
    # verification : seconde passe avec les vraies longueurs (retours, fins)
    mx2 = Mixeur(cles, variantes, table_per, nb, retours, attaques)
    for num in morceaux:
        mx2.jouer(journal(image, num)[0])
    # fichier
    directe = {}
    for c in cles:
        t = table_per[c]
        pmin, pmax = t[0][0], t[-1][0]
        directe[c] = (pmin, [min(t, key=lambda e: (abs(e[0] - p), e[0]))[1] for p in range(pmin, pmax + 1)])
    nper = sum(len(directe[c][1]) for c in cles)
    tete = 12 + 18 * len(cles) + 2 * nper + 16 * len(variantes)
    f = bytearray(b"SPR1" + struct.pack(">HHHH", len(cles), len(variantes), nper, 0))
    ip = 0
    for c in cles:
        deb, lon, bdeb, blon = c
        pmin, tv = directe[c]
        f += struct.pack(">IHIHHHH", deb - 0x500, lon, bdeb - 0x500, blon, ip, pmin, len(tv))
        ip += len(tv)
    for c in cles:
        for v in directe[c][1]:
            f += struct.pack(">H", v)
    o = tete
    for (c, b), n, r, d, at in zip(variantes, nb, retours, donnees, attaques):
        f += struct.pack(">IIIHH", o, n, r, b, min(at, 0xFFFC))
        o += len(d)
    for d in donnees:
        f += d
    open(sortie, "wb").write(f)
    print(f"{sortie} : {len(cles)} cles, {len(variantes)} variantes, {nper} periodes, "
          f"{sum(nb) / 1024:.0f} Ko de donnees, {len(f)} octets", file=sys.stderr)
    if wav:
        nom, num, secs = wav
        j = journal(image, num, int(secs * 50))[0][:int(secs * 50)]
        s = mx2.jouer(j, rendu=True, donnees=donnees)
        with wave.open(nom, "wb") as w:
            w.setnchannels(2)
            w.setsampwidth(2)
            w.setframerate(FREQ)
            w.writeframes(struct.pack(f"<{2 * len(s)}h", *[256 * x for t in s for x in t]))
        print(f"{nom} : {len(s)} trames", file=sys.stderr)


if __name__ == "__main__":
    main()
