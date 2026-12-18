#!/usr/bin/env python3
"""Les disques du joueur -> ce que les outils de donnees lisent ("bring your own disks", docs/byod-ste.md) :
assets/extracted (memoire au depart du jeu, fichiers du jeu) et assets/etat (les 28 etats), sans emulateur.

Transcription de src/convert.i de beast-falcon (cv_edition, cv_mem, cv_entry, cv_state, cv_ntsc, cv_zone10), dont les
resultats sont verifies au bit pres contre shots/static : memes tables de constantes (state_loads.json, pal_map.json).
Seul le depaqueteur de l'original (sub_28960, ici depaquete) travaille sur place : sa sortie recouvre le debut des
donnees compressees, un depaquetage "propre" differe a cet endroit.

Sources : deux images IPF (ipf.py), ou les fichiers d'une installation WHDLoad (Init, Disk.1, Disk.2) ; editions US
(NTSC) ou europeenne (PAL, SPS 1357), reconnues a la longueur de leurs pistes.

Usage : disques.py <dossier des disques> <dossier de sortie (assets/ y est cree)>
"""
import hashlib
import json
import os
import struct
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import ipf  # noqa: E402  (beast-falcon)

ICI = os.path.dirname(os.path.abspath(__file__))
PISTE_NTSC, PISTE_PAL = 0x190C, 6200
TABLE_NTSC, TABLE_PAL = 0x385B0, 0x385A6      # table des fichiers du jeu : 44 entrees {decalage, taille}
ENTREES = 44
BOOT = 0x126                                  # Init + $126 : le code depaquete en $8 par le secteur d'amorcage
LOADER_NTSC, LOADER_PAL = 0, 0xD4             # le chargeur, compresse, dans Disk.1
LOADER_ADR, LOADER_TABLE = 0x68000, 0x69200   # le chargeur en memoire et sa table de 8 fichiers
# les 8 fichiers du chargeur, dans son ordre (memimage.py, extract_files.py)
PIECES = [(0x500, "000500_code_intro.bin"), (0x6C780, "06c780_intro_2.bin"), (0x763C0, "0763c0_intro_image.bin"),
          (0x6C780, "06c780_intro_4.bin"), (0x32000, "032000_brut_128k.bin"), (0x1E986, "01e986_jeu_code.bin"),
          (0x27620, "027620_jeu_2.bin"), (0x58F00, "058f00_jeu_3.bin")]
TAMPON = 0x40000                              # taille depaquetee maximale d'un fichier (CV_TMP_SIZE)
SIGNATURE = 43                                # entree $38708 : la signature du disque
PF2_FICHIER, PF1_FICHIER = 2, 1               # entrees $385c0 et $385b8 : playfield 2, mur et barriere de la plaine
PAL_DECALAGES = {1: (-0xC1C0, 0), 2: (0, -0xA988)}
# Zone 10 (static_states.py, zone10_colours : ce que make_assets.py lit du segment d'entree de la zone 10)
Z10_ETATS = {"jet10": 0x126, "pf1": 0x168, "pf2": 0x26E, "pf3": 0x2A0, "pf4": 0x5DF, "pf5": 0x903, "pf6": 0x9B9,
             "pf7": 0xB09, "pf8": 0xCDC}          # (bases du monde des etats)
Z10_TABLE = 0x5B38E
Z10_COPIES = [(0x1EEAC, 0x1F72C, 7, 4), (0x1F58C, 0x1FE0C, 6, 4), (0x1F5E8, 0x1FE68, 7, 4),
              (0x1F66C, 0x1FEEC, 7, 4), (0x1F5A8, 0x1FE28, 8, 8), (0x1F000, 0x1F880, 10, 4)]
Z10_CONST = [(0x1F488, 0x100), (0x1FD08, 0x100), (0x1F258, 0x223), (0x1FAD8, 0x223),
             (0x1F25C, 0x112), (0x1FADC, 0x112), (0x1F260, 0x001), (0x1FAE0, 0x001)]
Z10_PP = (0x1EF00, 0x1F780)
# Empreintes des donnees attendues (memoire au depart du jeu et fichiers de la table, dans l'ordre) : d'autres disques
# (abimes, crackes, autre edition) sont refuses, ils ne donneraient pas le jeu. Valeurs de nous, rien de l'original.
EMPREINTES = {"NTSC": "7c413ebdc9781c1b9c1453418d926665a37aafbd5933a622a21b1abf2726b635",
              "PAL": "987fef2f143ad9382a7cbf4e6b7e27a8349b9669e58e69b68f2d974d57e425b7"}


class DisquesInvalides(Exception):
    """Message pour le joueur."""


def depaqueter(data, debut=0):
    """Bloc ByteKiller a la position debut de data -> sortie (bytes), ou None si la somme de controle est fausse."""
    mem = bytearray(data[debut:])
    n = struct.unpack(">I", mem[:4])[0]
    if n < 16 or n > len(mem):
        return None
    taille = struct.unpack(">I", mem[n - 4:n])[0]
    sortie = bytearray(taille)
    ok = _sur_place(bytes(mem), 0, sortie, 0)
    return bytes(sortie) if ok else None


def _sur_place(lire, a0, ecrire, a1):
    """Le depaqueteur de l'original : donnees compressees en lire[a0:], sortie en ecrire[a1:] (les deux peuvent etre
    le meme tampon : la lecture voit alors ce qui a deja ete ecrit, comme sur l'Amiga). -> somme de controle juste."""
    pos = a0 + int.from_bytes(lire[a0:a0 + 4], "big") - 4
    fin = a1 + int.from_bytes(lire[pos:pos + 4], "big")
    pos -= 4
    somme = int.from_bytes(lire[pos:pos + 4], "big")
    pos -= 4
    mots = int.from_bytes(lire[pos:pos + 4], "big")
    somme ^= mots
    dst = fin

    def bit():
        nonlocal mots, pos, somme
        b = mots & 1
        mots >>= 1
        if mots == 0:
            pos -= 4
            mots = int.from_bytes(lire[pos:pos + 4], "big")
            somme ^= mots
            b = mots & 1
            mots = (mots >> 1) | 0x80000000
        return b

    def bits(n):
        v = 0
        for _ in range(n):
            v = (v << 1) | bit()
        return v

    while dst > a1:
        if not bit():
            if not bit():
                n = bits(3) + 1                 # 00 : 1 a 8 octets
            else:
                off = bits(8)                   # 01 : copie de 2 octets
                n = 2
                for _ in range(n):
                    dst -= 1
                    ecrire[dst] = ecrire[dst + off]
                continue
        else:
            t = bits(2)
            if t == 3:
                n = bits(8) + 9                 # 111 : 9 a 264 octets
            elif t < 2:
                off = bits(9 + t)               # 100, 101 : copie de 3 ou 4 octets
                for _ in range(t + 3):
                    dst -= 1
                    ecrire[dst] = ecrire[dst + off]
                continue
            else:
                n = bits(8)                     # 110 : copie de n + 1 octets
                off = bits(12)
                for _ in range(n + 1):
                    dst -= 1
                    ecrire[dst] = ecrire[dst + off]
                continue
        for _ in range(n):
            dst -= 1
            ecrire[dst] = bits(8)
    return somme == 0


class Disques:
    """Une edition : ses images (disposition WHDLoad), sa memoire au depart du jeu, ses fichiers."""

    def __init__(self, init, d1, d2):
        self.init, self.images = init, {1: d1, 2: d2}
        # (un nombre entier de pistes : longueur de Disk.2, comme cv_edition)
        piste = PISTE_NTSC if len(d2) % PISTE_NTSC == 0 else PISTE_PAL if len(d2) % PISTE_PAL == 0 else 0
        if not piste:
            raise DisquesInvalides("tracks of an unknown length: neither the US nor the European release")
        self.piste, self.pal = piste, piste == PISTE_PAL
        self.nom = "PAL" if self.pal else "NTSC"
        self.table = TABLE_PAL if self.pal else TABLE_NTSC
        self.zones = []
        if self.pal:
            carte = json.load(open(os.path.join(ICI, "pal_map.json")))["zones"]
            num = lambda x: int(x[1:], 16) if isinstance(x, str) else x  # noqa: E731
            self.zones = [tuple(num(v) for v in z) for z in carte]
        self._cache = {}
        self.mem = self.memoire()
        self.bruts, self.fichiers = self.lire_table()

    def virtuel(self, off, taille, disque):
        """Decalage virtuel du jeu -> octets de l'image (regle du fichier .slave de WHDLoad, sotb_disk.py), ou None."""
        if not self.pal:
            if off > 0xC53E8:
                disque = 2
            if off >= 0x86A08:
                off -= 0xAF54
        if disque != 2:
            off -= self.piste
            if off < 0:
                return None
        d = self.images[disque]
        return d[off:off + taille] if off + taille <= len(d) else None

    def memoire(self):
        boot = depaqueter(self.init, BOOT)
        if boot is None:
            raise DisquesInvalides("the bootblock does not unpack: not the expected disks")
        charge = depaqueter(self.images[1], LOADER_PAL if self.pal else LOADER_NTSC)
        if charge is None:
            raise DisquesInvalides("the loader does not unpack: not the expected disks")
        mem = bytearray(0x80000)
        self.pieces = {"boot_0008.bin": boot, "loader_68000.bin": charge}
        mem[8:8 + len(boot)] = boot
        mem[LOADER_ADR:LOADER_ADR + len(charge)] = charge
        for k, (adr, nom) in enumerate(PIECES):
            t = LOADER_TABLE - LOADER_ADR + 8 * k
            off, taille = struct.unpack(">II", charge[t:t + 8])
            brut = self.virtuel(off, taille, 1)
            if brut is None:
                raise DisquesInvalides("a file is outside the disks: not the expected ones")
            d = depaqueter(brut) if self.compresse(brut) else None
            d = brut if d is None else d
            self.pieces[nom] = d
            mem[adr:adr + len(d)] = d
        return bytes(mem)

    @staticmethod
    def compresse(b):
        n = int.from_bytes(b[:4], "big")
        if n < 16 or n > len(b):
            return False
        u = int.from_bytes(b[n - 4:n], "big")
        return n <= u <= TAMPON

    def valide(self, r):
        """Octets lus sur un disque -> le fichier (bloc ByteKiller depaquete, ou musique : commence par le movem du
        lecteur), ou None."""
        if self.compresse(r):
            d = depaqueter(r)
            if d is not None:
                return d
        return r if r[:2] == b"\x48\xe7" else None

    def lire_table(self):
        """-> {entree : {disque : donnees compressees}}, {entree : {disque : fichier}} : les fichiers valides de la
        table sur chaque disque (certains decalages en ont un sur chaque disque : le jeu lit le disque du lecteur)."""
        bruts, fichiers = {}, {}
        for e in range(ENTREES):
            t = self.table + 8 * e
            off, taille = struct.unpack(">II", self.mem[t:t + 8])
            for disque in (1, 2):
                for r in self.lectures(off, taille, disque):
                    if r is None or len(r) != taille:
                        continue
                    f = self.valide(r)
                    if f is not None:
                        bruts.setdefault(e, {})[disque] = r
                        fichiers.setdefault(e, {})[disque] = f
                        break
        return bruts, fichiers

    def lectures(self, off, taille, disque):
        if not self.pal:
            yield self.virtuel(off, taille, disque)
            return
        d = self.images[disque]
        for s in PAL_DECALAGES[disque]:
            p = off + s
            if p >= 0 and p + taille <= len(d):
                yield d[p:p + taille]

    def signature(self, disque):
        """Fichier $38708 : les 4 octets qui identifient le disque."""
        p = 0x190C if disque == 2 else LOADER_PAL if self.pal else LOADER_NTSC
        return self.images[disque][p:p + 4]

    def vers_ntsc(self, mem):
        """Sa memoire dans la disposition de la version NTSC (Edition.ntsc, cv_ntsc : les adresses de nos outils)."""
        if not self.zones:
            return mem
        out = bytearray(mem)
        for debut, fin, dec in self.zones:
            if dec:
                out[debut:fin] = mem[debut + dec:fin + dec]
        return bytes(out)

    def depaqueter_etat(self, m, a0, a1):
        """Depaqueteur de l'original sur place (sub_28960). Le meme fichier revient dans beaucoup d'etats : resultat
        garde (il ne depend que des donnees compressees et de l'ecart entre elles et la sortie)."""
        n = int.from_bytes(m[a0:a0 + 4], "big")
        cle = (bytes(m[a0:a0 + n]), a0 - a1)
        res = self._cache.get(cle)
        taille = int.from_bytes(m[a0 + n - 4:a0 + n], "big")
        if res is None:
            _sur_place(m, a0, m, a1)
            self._cache[cle] = bytes(m[a1:a1 + taille])
        else:
            m[a1:a1 + taille] = res

    def fichier_depaquete(self, e):
        """Comme cv_unpfile : le disque 2, sinon le 1."""
        f = self.fichiers[e]
        return f.get(2) or f[1]

    def etat(self, nom, evenements):
        """Un etat (cv_state, static_states.py) : memoire du depart, chargements et depaquetages de sa recette,
        playfields de la plaine, disposition NTSC, couleurs de la zone 10."""
        m = bytearray(self.mem)
        charges = set()
        for ev in evenements:
            if ev[0] == "load":
                e = (ev[1] - TABLE_NTSC) // 8
                dest, disque = ev[2], ev[3]
                charges.add(e)
                if e == SIGNATURE:
                    d = self.signature(disque)
                else:
                    b = self.bruts.get(e)
                    if not b:
                        raise DisquesInvalides("a file is on neither disk: not the expected disks")
                    d = b.get(disque) or b[min(b)]
                m[dest:dest + len(d)] = d
            else:
                self.depaqueter_etat(m, ev[1], ev[2])
        if PF2_FICHIER in charges:              # playfield 2 (sub_325b0) : chaque ligne du fichier deux fois en $74480
            f = self.fichier_depaquete(PF2_FICHIER)
            for k in range(3 * 200):
                ligne = f[40 * k:40 * k + 40]
                m[0x74480 + 80 * k:0x74480 + 80 * k + 80] = ligne + ligne
        if PF1_FICHIER in charges:              # mur et barriere (sub_3265a) : lignes 179-199 du playfield 1
            f = self.fichier_depaquete(PF1_FICHIER)
            for p in range(3):
                for y in range(21):
                    ligne = f[(p * 21 + y) * 40:(p * 21 + y) * 40 + 40]
                    o = 0x5BAC0 + p * 0x41A0 + (179 + y) * 84
                    m[o:o + 80] = ligne + ligne
        m = self.vers_ntsc(bytes(m))
        if nom in Z10_ETATS:
            m = couleurs_zone10(nom, m)
        return m


def couleurs_zone10(nom, mem):
    """static_states.zone10_colours : les mots de couleur que make_assets.py lit du segment d'entree de la zone 10."""
    import make_assets as ma
    m = bytearray(mem)
    src = Z10_TABLE
    for d1, d2, n, pas in Z10_COPIES:
        for k in range(n):
            for d in (d1, d2):
                m[d + k * pas:d + k * pas + 2] = mem[src:src + 2]
            src += 2
    for a, v in Z10_CONST:
        m[a:a + 2] = v.to_bytes(2, "big")
    for a in range(0x1EE66, 0x1FF66, 4):
        if m[a:a + 4] == b"\x01\x80\x06\x78":
            m[a + 2:a + 4] = b"\x01\x00"
    t = ma.PF_PP_START
    for base, droite, _ in ma.PF_PASSAGES:
        if Z10_ETATS[nom] >= base:
            t = droite
    for k in range(7):
        for d in Z10_PP:
            m[d + 4 * k:d + 4 * k + 2] = mem[t + 2 * k:t + 2 * k + 2]
    return bytes(m)


def lire_source(dossier):
    """Les fichiers du joueur dans ce dossier (noms sans tenir compte de la casse) -> Disques."""
    noms = {n.lower(): os.path.join(dossier, n) for n in os.listdir(dossier)}
    ipfs = sorted(n for n in noms if n.endswith(".ipf"))
    un = noms.get("disk1.ipf") or next((noms[n] for n in ipfs if "disk 1" in n or "disk1" in n), None)
    deux = noms.get("disk2.ipf") or next((noms[n] for n in ipfs if "disk 2" in n or "disk2" in n), None)
    if un and deux:
        b1, b2 = open(un, "rb").read(), open(deux, "rb").read()
        d1, r1, _, _ = ipf.whdload_image(b1)
        d2, r2, _, _ = ipf.whdload_image(b2)
        if r1 != r2:
            raise DisquesInvalides("the two IPF images are not of the same release")
        return Disques(ipf.bootblock(b1), d1, d2)
    if all(k in noms for k in ("init", "disk.1", "disk.2")):
        return Disques(*(open(noms[k], "rb").read() for k in ("init", "disk.1", "disk.2")))
    raise DisquesInvalides("the game's disks are not there: put either two IPF images (DISK1.IPF, DISK2.IPF) or the "
                           "files of a WHDLoad install (Init, Disk.1, Disk.2) in the folder")


def empreinte(mem_ntsc, fichiers):
    h = hashlib.sha256(mem_ntsc)
    for e in sorted(fichiers):                  # (contenus distincts : un disque PAL en IPF garde des pistes de plus,
        for c in sorted(set(fichiers[e].values())):   #  coupees par WHDLoad, ou se trouve une copie de 2 fichiers)
            h.update(c)
    return h.hexdigest()


def verifier(d):
    """Refuse des disques abimes ou d'une autre version (ils ne donneraient pas le jeu)."""
    if empreinte(d.vers_ntsc(d.mem), d.fichiers) != EMPREINTES[d.nom]:
        raise DisquesInvalides("these disks are not the expected ones (damaged, or another release of the game)")


def ecrire(d, sortie):
    """-> <sortie>/assets/extracted (mem_jeu.bin, pieces, jeu/*.bin, comme extract_game.py) et assets/etat."""
    ext = os.path.join(sortie, "assets", "extracted")
    etats = os.path.join(sortie, "assets", "etat")
    jeu = os.path.join(ext, "jeu")
    os.makedirs(jeu, exist_ok=True)
    os.makedirs(etats, exist_ok=True)
    mem_ntsc = d.vers_ntsc(d.mem)
    open(os.path.join(ext, "mem_jeu.bin"), "wb").write(mem_ntsc)
    for nom, b in d.pieces.items():
        open(os.path.join(ext, nom), "wb").write(b)
    for e in range(ENTREES):
        nom = f"{TABLE_NTSC + 8 * e:05x}"
        if e == SIGNATURE:
            open(os.path.join(jeu, nom + ".bin"), "wb").write(d.signature(2))
            continue
        f = d.fichiers.get(e)
        if not f:
            raise DisquesInvalides("a file is on neither disk: not the expected disks")
        if len(f) == 2 and f[1] != f[2]:
            open(os.path.join(jeu, nom + "_disk1.bin"), "wb").write(f[1])
        open(os.path.join(jeu, nom + ".bin"), "wb").write(f.get(2) if len(f) == 2 and f[1] != f[2] else f[min(f)])
    num = lambda x: int(x[1:], 16) if isinstance(x, str) and x.startswith("$") else x  # noqa: E731
    recettes = json.load(open(os.path.join(ICI, "state_loads.json")))
    for nom in sorted(recettes):
        evs = [[e[0]] + [num(x) for x in e[1:]] for e in recettes[nom]]
        open(os.path.join(etats, nom + ".bin"), "wb").write(d.etat(nom, evs) + bytes(0x180000))


def main():
    d = lire_source(sys.argv[1])
    ecrire(d, sys.argv[2])
    print(d.nom, empreinte(d.vers_ntsc(d.mem), d.fichiers))


if __name__ == "__main__":
    try:
        main()
    except DisquesInvalides as e:
        sys.exit(f"Stopped: {e}")
