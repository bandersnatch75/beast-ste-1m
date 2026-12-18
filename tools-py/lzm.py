#!/usr/bin/env python3
"""Compresseur lzm en Python, pour la conversion chez le joueur (tools-py/install_ste.py) : meme resultat, octet pour
octet, que tools-c/lzm.c (format et algorithme : voir ce fichier ; decompression : src/lzm.s). Le joueur n'a pas besoin
d'un compilateur C ; un peu plus lent, numpy pour comparer les longues copies.

Usage : lzm.py entree sortie
"""
import struct
import sys

import numpy as np

FENETRE = 65535
MINI = 2
HBITS = 16
PROFONDEUR = 512
BLOC = 256


def compresser(contenu):
    """Octets -> fichier lzm (en-tete compris). Decompression sur place verifiee, comme lzm.c."""
    octets = len(contenu)
    n = (octets + 1) // 2
    brut = contenu + bytes(octets & 1) + bytes(8)
    a = np.frombuffer(brut, ">u2").astype(np.uint16)
    src = a.tolist()
    # hache de chaque position : mot i | mot i + 1 << 16, multiplie (32 bits), HBITS bits du haut
    v = a[:n + 3].astype(np.uint64)
    h = (((v[:-1] | (v[1:] << np.uint64(16))) * np.uint64(2654435761)) & np.uint64(0xFFFFFFFF)) >> np.uint64(32 - HBITS)
    hache = h.astype(np.int32).tolist()
    tete = [-1] * (1 << HBITS)
    prec = [-1] * (n + 1)
    dst = []

    def egaux(i, j):
        """Longueur commune des mots a partir de i et de j (j < i), bornee par la fin."""
        l, m = 0, n - i
        # les premiers mots en Python (le cas courant : courts), puis par blocs croissants
        while l < m and l < 16:
            if src[j + l] != src[i + l]:
                return l
            l += 1
        t = BLOC
        while l < m:
            k = min(t, m - l)
            diff = np.flatnonzero(a[j + l:j + l + k] != a[i + l:i + l + k])
            if len(diff):
                return l + int(diff[0])
            l += k
            t *= 2
        return l

    def chercher(i):
        if i + MINI > n:
            return 0, 0
        meilleure, dist = 0, 0
        j = tete[hache[i]]
        k = 0
        while j >= 0 and k < PROFONDEUR and i - j <= FENETRE:
            if src[j + meilleure] == src[i + meilleure]:
                l = egaux(i, j)
                if l > meilleure:
                    meilleure, dist = l, i - j
            j = prec[j]
            k += 1
        return (meilleure, dist) if meilleure >= MINI else (0, 0)

    def longueur(val):
        while val >= 65535:
            dst.append(65535)
            val -= 65535
        dst.append(val)

    i = lit = ecart = 0
    limite = n - MINI                            # (inserer : seulement si i + MINI <= n)
    while i < n:
        l1, d1 = chercher(i)
        if i <= limite:
            s = hache[i]
            prec[i] = tete[s]
            tete[s] = i
        if not l1:
            i += 1
            continue
        l2 = chercher(i + 1)[0] if i + 1 < n else 0
        if l2 > l1 + 1:
            i += 1
            continue
        L, M = i - lit, l1 - MINI
        dst.append((min(L, 255) << 8) | min(M, 255))
        if L >= 255:
            longueur(L - 255)
        dst.extend(src[lit:i])
        dst.append(d1)
        if M >= 255:
            longueur(M - 255)
        for k in range(i + 1, min(i + l1, limite + 1)):
            s = hache[k]
            prec[k] = tete[s]
            tete[s] = k
        i += l1
        lit = i
        ecart = max(ecart, i - len(dst))
    if lit < n:
        L = n - lit
        dst.append(min(L, 255) << 8)
        if L >= 255:
            longueur(L - 255)
        dst.extend(src[lit:n])
    ecart += 8
    verifier(dst, src[:n], ecart)
    return b"LZM1" + struct.pack(">LL", 2 * n, 2 * ecart) + np.array(dst, np.uint16).astype(">u2").tobytes()


def verifier(flux, attendu, ecart):
    """Decompression sur place, comme src/lzm.s (la sortie ne doit jamais rattraper la lecture)."""
    n, nd = len(attendu), len(flux)
    b = [0] * max(n, ecart + nd)
    b[ecart:ecart + nd] = flux
    o, p = 0, ecart
    while o < n:
        jeton = b[p]
        p += 1
        L, M = jeton >> 8, jeton & 255
        if L == 255:
            while True:
                c = b[p]
                p += 1
                L += c
                if c != 65535:
                    break
        if L and o >= p:
            raise ValueError("lzm : sur place impossible")
        b[o:o + L] = b[p:p + L]
        o += L
        p += L
        if o >= n:
            break
        d = b[p]
        p += 1
        if M == 255:
            while True:
                c = b[p]
                p += 1
                M += c
                if c != 65535:
                    break
        M += MINI
        if o + M > p:
            raise ValueError("lzm : sur place impossible")
        if d >= M:
            b[o:o + M] = b[o - d:o - d + M]
            o += M
        else:
            for _ in range(M):
                b[o] = b[o - d]
                o += 1
    if o != n or b[:n] != attendu:
        raise ValueError("lzm : verification echouee")


if __name__ == "__main__":
    donnees = open(sys.argv[1], "rb").read()
    open(sys.argv[2], "wb").write(compresser(donnees))
