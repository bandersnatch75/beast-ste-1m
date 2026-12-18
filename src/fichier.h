// Lecture des fichiers de donnees, compresses (lzm, tools-c/lzm.c) ou non, et versions decalees du fond
// recalculees au chargement (src/lzm.s ; docs/fichiers-ste.md). Inclus par plaine.cpp et souter.cpp, apres leur
// alloc().
#ifndef FICHIER_H
#define FICHIER_H

extern "C" {
void lzm_depack(const u8 *flux, u8 *dest, u32 taille);
void fond_versions(u8 *fond, u32 lignes, u32 pas_ligne, u32 pas_version);
void fond_versions_pas(u8 *fond, u32 lignes, u32 pas_ligne, u32 pas_version, u32 pas);
void fond_version_une(u8 *fond, u32 lignes, u32 pas_ligne, u32 ecart, u32 s);
}

// Version disquettes (le jeu complet et le module des souterrains : docs/disquettes.md) : un fichier absent, alors que
// la disquette attendue (disque_voulu : 1 intro, titre, plaine ; 2 arbre, puits, jetpack ; 3 chateau, zone 10) n'est
// pas dans le lecteur, la fait demander (disque_attendre, ecrans.inl ; module : par la table du jeu), puis relire
#if (defined(PLAINE_1M) && ECRANS) || defined(SOUTER_OVL)
#define DISQUETTES
#endif
// Une disquette changee pendant la partie, le GEMDOS ne le voit pas (le VBL du TOS ne tourne pas) : il lit les secteurs
// de l'autre disquette avec le repertoire de la premiere. Apres chaque fichier lu, avant de s'en servir : disque_lu
// (son secteur de demarrage) ; une autre disquette : la bonne demandee, le fichier relu (ses allocations rendues :
// tas_point, tas_reprendre)
#if defined(DISQUETTES) && !defined(SOUTER_OVL)
static s16 disque_voulu;						// disquette des donnees en cours de lecture (0 : pas de demande)
static bool disque_attendre();					// (ecrans.inl) true : elle n'etait pas la, elle est demandee et inseree
static bool disque_lu();						// (ecrans.inl) true : la disquette voulue est toujours la
#define DISQUE_VOULU(n) (disque_voulu = (n))
#else
#define DISQUE_VOULU(n) ((void)0)
#endif
#ifndef DISQUETTES
static inline bool disque_lu() { return true; }
#endif
static long ouvrir(const char *nom)
{
	long f = Fopen(nom, 0);
#ifdef DISQUETTES
	while (f < 0 && (disque_attendre() || !disque_lu()))
		f = Fopen(nom, 0);
#endif
	return f;
}

#ifdef CHRONO_LECTURE
// mesure (BENCH, console TOS ; aussi en $220 : derniere lecture, decompression, fond) en 1/200 s (_hz_200, $4ba : lu
// en superviseur)
#define CHRONO(x, k) { u32 t0_ = *(volatile u32 *)0x4ba; x; ((volatile u16 *)0x220)[k] = (u16)(*(volatile u32 *)0x4ba - t0_); }
#define CHRONO_ECRIRE(nom) printf("BENCH %s : lecture %d ms, decompression %d ms, fond %d ms\r\n", nom, \
	5 * ((volatile u16 *)0x220)[0], 5 * ((volatile u16 *)0x220)[1], 5 * ((volatile u16 *)0x220)[2])
#else
#define CHRONO(x, k) x
#define CHRONO_ECRIRE(nom)
#endif

// fichier entier dans un bloc alloue ; *taille = taille des donnees (decompressees) ; 0 si illisible ; VERIF_LECTURE : somme
// des donnees (BENCH), a comparer a celle du fichier d'origine
static u8 *lire_fichier(const char *nom, long *taille)
{
	u8 *d;
	for (;;)
	{
#ifdef DISQUETTES
		void *marque = tas_point();
#endif
		long f = ouvrir(nom);
		if (f < 0)
			return 0;
		u32 tete[3];
		long t = Fseek(0, (short)f, 2), n = 0, ecart = 0;
		Fseek(0, (short)f, 0);
		u8 *a = 0;								// (alloue, meme si la lecture echoue)
		bool ok = false, lzm = false;
		if (t > 12 && Fread((short)f, 12, tete) == 12 && tete[0] == 0x4c5a4d31)	// "LZM1" : taille, ecart, flux
		{
			long flux = t - 12;
			n = (long)tete[1];
			ecart = (long)tete[2];
			lzm = true;
			a = (u8 *)alloc(n > ecart + flux ? n : ecart + flux);
			if (a)
				CHRONO(ok = Fread((short)f, flux, a + ecart) == flux, 0);
			*taille = n;
		}
		else
		{
			Fseek(0, (short)f, 0);
			a = (u8 *)alloc(t);
			if (a)
				CHRONO(ok = Fread((short)f, t, a) == t, 0);
			*taille = t;
		}
		Fclose((short)f);
#ifdef DISQUETTES
		if (!disque_lu())						// (une autre disquette : demandee ; le fichier relu)
		{
			if (marque)
				tas_reprendre(marque);
			else if (a)
				Mfree(a);
			continue;
		}
#endif
		d = ok ? a : 0;
		if (d && lzm)
			CHRONO(lzm_depack(d + ecart, d, (u32)n), 1);
		break;
	}
#ifdef VERIF_LECTURE
	if (d)
	{
		u32 somme = 0;
		for (const u32 *p = (const u32 *)d; p < (const u32 *)(d + (*taille & ~3)); p++)
			somme += *p;
		printf("BENCH %s : %ld octets, somme %08lx\r\n", nom, *taille, (unsigned long)somme);
	}
#endif
	return d;
}

// versions 1-15 du fond (du fichier, ou a zero dans un fichier compresse) recalculees depuis la version 0 ; VERIF_LECTURE :
// somme des versions avant et apres (un fichier non compresse doit donner la meme)
static void __attribute__((unused)) fond_regenerer(u8 *fond, u32 lignes, u32 pas_ligne, u32 pas_version)
{
#ifdef VERIF_LECTURE
	const u32 *v = (const u32 *)(fond + pas_version), *fin = (const u32 *)(fond + (lignes - 1) * pas_ligne
		+ 15 * pas_version + 40 * 8);
	u32 avant = 0, apres = 0;
	for (const u32 *p = v; p < fin; p++)
		avant += *p;
#endif
	CHRONO(fond_versions(fond, lignes, pas_ligne, pas_version), 2);
#ifdef VERIF_LECTURE
	for (const u32 *p = v; p < fin; p++)
		apres += *p;
	printf("BENCH fond : somme %08lx -> %08lx\r\n", (unsigned long)avant, (unsigned long)apres);
#endif
}

#endif
