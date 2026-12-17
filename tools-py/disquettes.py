#!/usr/bin/env python3
"""Version disquettes : les fichiers du jeu (emu/hd) repartis sur 3 disquettes de 800 Ko (80 pistes, 10 secteurs,
double face : lues par tous les TOS du STE), images .ST pour Hatari et pour la copie sur de vraies disquettes.

Repartition (docs/disquettes.md) : un ecran de chargement est lu sur la disquette encore dans le lecteur, avant de
demander la suivante : les ecrans d'entree dans un niveau sont avec la plaine (disquette 1), ceux de sortie avec le
niveau. Chaque disquette porte un marqueur BEAST1M.Dn (fichier vide) que le jeu cherche pour savoir laquelle est dans
le lecteur, et DISQUE.BIN (le message "INSERT DISK n", make_ecrans.py).

Usage : disquettes.py DOSSIER[:DOSSIER...] DOSSIER_DES_IMAGES   -> BEAST1M1.ST, BEAST1M2.ST, BEAST1M3.ST
(chaque fichier : du premier dossier qui l'a ; le Makefile met build/disquettes, le programme compresse, avant emu/hd)
"""
import os
import struct
import sys
import time

COMMUNS = ["DISQUE.BIN"]
DISQUES = {
    1: ["BEAST.PRG",                                                        # programme (BEAST1M.PRG compresse)
        "PSY.PCS", "REFL.PCS", "TITRE.PCS", "TABL16.BIN", "SONIN1M.BIN", "SONINTRO.COR",     # intro (tableau en 16 couleurs)
        "TITRE1M.BIN",                                                      # ecran de titre
        "PLAIN2P.BIN", "OBJ2P1M.BIN", "OBJP0.BIN", "OBJP4.BIN", "SONPL1M.BIN", "SONPLAIN.COR",  # plaine
        "CHMARAIS.BIN", "CHARBRE.BIN", "CHPUITE.BIN", "CHCHATE.BIN",        # ecrans : partie, entrees
        "CRANE.BIN"],                                                       # mort (sans la musique de fin)
    2: ["SOUTER.OVL", "SOUTR1M.BIN", "SOUTZ0.BIN", "SOUTZ1.BIN", "SOUTZ2.BIN",  # arbre et puits
        "SONPU1M.BIN", "SONPUITS.COR",
        "CHARBRS.BIN", "CHPUITS.BIN", "CHPUITC.BIN",                        # ecrans de sortie
        "JET1M.BIN", "SONJE1M.BIN", "SONJET.COR",                           # jetpack (zones 8-9)
        "CHJETS.BIN"],                                                      # sortie de la zone 9 (-> zone 10)
    3: ["SOUTER.OVL", "CHAT1M.BIN", "CHATZ0.BIN", "CHATZ1.BIN", "CHATZ2.BIN",  # chateau
        "SONCH1M.BIN", "SONCHAT.COR",
        "CHCHATS.BIN", "CHCHATT.BIN",                                       # ecrans de sortie
        "PLFIN2P.BIN", "OBJF2P1M.BIN", "SONPL1M.BIN", "SONPLAIN.COR",         # zone 10
        "FELIC.BIN",                                                        # fin du jeu
        "CRANE.BIN", "SONFIN.BIN", "SONFIN.COR"],                           # mort (avec la musique de fin)
}

# geometrie : 80 pistes x 2 faces x 10 secteurs de 512 octets ; FAT12, 2 secteurs par cluster
SECTEUR, SPT, FACES, PISTES = 512, 10, 2, 80
TOTAL = SPT * FACES * PISTES
SPC, RESERVES, NFAT, RACINE = 2, 1, 2, 112
SPF = 3                                     # secteurs par FAT (800 clusters x 1,5 octet)
DEBUT_DONNEES = RESERVES + NFAT * SPF + RACINE * 32 // SECTEUR
CLUSTERS = (TOTAL - DEBUT_DONNEES) // SPC
CLUSTER = SPC * SECTEUR


def secteur_boot(numero):
    """Secteur de demarrage non executable (somme des mots differente de $1234) avec le BPB du format."""
    b = bytearray(SECTEUR)
    b[0:2] = b"\x60\x38"
    b[2:8] = b"BEAST1"
    b[8:11] = bytes([0x42, 0x31, numero])   # numero de serie
    struct.pack_into("<HBHBHHBHHHH", b, 11, SECTEUR, SPC, RESERVES, NFAT, RACINE, TOTAL, 0xF9, SPF, SPT, FACES, 0)
    s = sum(struct.unpack(">256H", b)) & 0xFFFF
    if s == 0x1234:                         # (jamais executable)
        b[510] ^= 1
    return bytes(b)


def entree_repertoire(nom, cluster, taille, attr=0x20):
    base, _, ext = nom.partition(".")
    t = time.localtime()
    heure = (t.tm_hour << 11) | (t.tm_min << 5) | (t.tm_sec // 2)
    date = ((t.tm_year - 1980) << 9) | (t.tm_mon << 5) | t.tm_mday
    return (base.ljust(8).encode() + ext.ljust(3).encode() + bytes([attr]) + bytes(10)
            + struct.pack("<HHHI", heure, date, cluster, taille))


def image(numero, fichiers, dossier):
    fat = [0xFF9, 0xFFF] + [0] * CLUSTERS
    donnees = bytearray(CLUSTERS * CLUSTER)
    racine = bytearray()
    libre = 2
    for nom in fichiers:
        if nom == f"BEAST1M.D{numero}":
            contenu = b""
        else:
            chemin = next((os.path.join(dd, nom) for dd in dossier.split(":") if os.path.exists(os.path.join(dd, nom))),
                          None)
            if chemin is None:
                raise SystemExit(f"{nom} : introuvable dans {dossier}")
            contenu = open(chemin, "rb").read()
        n = (len(contenu) + CLUSTER - 1) // CLUSTER
        if libre - 2 + n > CLUSTERS:
            raise SystemExit(f"disquette {numero} pleine : {nom} ne tient pas")
        premier = libre if n else 0
        for k in range(n):
            c = libre + k
            fat[c] = c + 1 if k < n - 1 else 0xFFF
            o = (c - 2) * CLUSTER
            donnees[o:o + CLUSTER] = contenu[k * CLUSTER:(k + 1) * CLUSTER].ljust(CLUSTER, b"\0")
        libre += n
        racine += entree_repertoire(nom, premier, len(contenu))
    if len(racine) > RACINE * 32:
        raise SystemExit(f"disquette {numero} : trop de fichiers")
    f = bytearray()
    for i in range(0, len(fat), 2):        # FAT12 : 2 entrees sur 3 octets
        a = fat[i]
        b = fat[i + 1] if i + 1 < len(fat) else 0
        f += bytes([a & 0xFF, ((a >> 8) & 0x0F) | ((b & 0x0F) << 4), b >> 4])
    f = bytes(f[:SPF * SECTEUR]).ljust(SPF * SECTEUR, b"\0")
    img = secteur_boot(numero) + f * NFAT + bytes(racine).ljust(RACINE * 32, b"\0") + bytes(donnees)
    assert len(img) == TOTAL * SECTEUR
    return img, (libre - 2) * CLUSTER


def main():
    source, sortie = sys.argv[1:3]
    os.makedirs(sortie, exist_ok=True)
    for n, liste in DISQUES.items():
        fichiers = liste + COMMUNS + [f"BEAST1M.D{n}"]
        img, occupe = image(n, fichiers, source)
        nom = os.path.join(sortie, f"BEAST1M{n}.ST")
        open(nom, "wb").write(img)
        print(f"{os.path.basename(nom)} : {len(fichiers)} fichiers, {occupe // 1024} Ko sur {CLUSTERS * CLUSTER // 1024}"
              f" ({(CLUSTERS * CLUSTER - occupe) // 1024} Ko libres)")


if __name__ == "__main__":
    main()
