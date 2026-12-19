//======================================================================================================================
//	Ecrans du jeu complet (BEASTSTE.PRG, -DECRANS=1 ; inclus par plaine.cpp), d'apres beast-falcon :
//	- ecran du materiel (ajout du portage, avant l'intro) : machine, processeur, TOS, moniteur, memoire, Blitter, en
//	  texte du TOS sur l'ecran du bureau (comme beast-falcon src/materiel.i) ; materiel incompatible (STF, TT, Falcon,
//	  moniteur monochrome, moins de 4 Mo) : message, une touche, retour au bureau. Avant qu'AGT ne prenne la machine ;
//	  pendant ce temps, chargement de l'intro et calcul de ses fondus ;
//	- intro (beast-falcon src/intro.i) : "Psygnosis presents", "An Amiga game by Reflections", titre "Beast", puis le
//	  grand tableau, en images PhotoChrome (src/pcs.s, tools-py/make_pcs.py), sur la musique de l'intro, aux instants
//	  de l'original ; le bouton (ou Espace) abrege les premiers ecrans, Echap passe l'intro ;
//	- fin de partie (beast-falcon ecran_fin) : crane du Beast, musique de fin, fondus.
//======================================================================================================================

#include "ecrans.h"

extern "C"
{
	void pcs_ouvrir();
	void pcs_fermer();
	void pcs_fondu(const u16 *src, u16 *dst, long mots, const u16 *table);
	void pcs_table(u16 *table, const u16 *niveaux);
	void pcs_montrer(const u8 *image, const u16 *bch, const u16 *cch, long lignes);
	long pcs_entree();
	extern volatile u32 pcs_vbls;
	extern void *pcs_suite;
	extern volatile u32 pcs_sauts;
	void son_fondu();
	void son_arret();
	extern volatile u16 son_fini;
}

static const char VERSION_STE[] = "V0.6";	// (0.3.2-0.4 : meme numero que beast-falcon ; 0.5 : le STE seul)

// XBIOS 5 (Setscreen du ST ; le 4e mot ne sert qu'au Falcon avec rez = 3)
static inline void Setscreen(void *log, void *phys, s16 rez) { VsetScreen(log, phys, rez, 0); }

// ---------------------------------------------------------------------------------------------------------------------
//	Petites aides de texte (police 5 x 7 du menu de l'ecran de titre : titre_menu)

static s16 ec_longueur(const char *t)
{
	s16 n = 0;
	while (t[n])
		n++;
	return n;
}

// petites aides de mise en forme (pas de sprintf dans l'edition de liens minimale d'AGT)
static char *ec_copie(char *d, const char *s)
{
	while (*s)
		*d++ = *s++;
	*d = 0;
	return d;
}

static char *ec_nombre(char *d, u32 n)
{
	char t[12];
	s16 k = 0;
	do
	{
		t[k++] = (char)('0' + n % 10);
		n /= 10;
	} while (n);
	while (k)
		*d++ = t[--k];
	*d = 0;
	return d;
}

static char *ec_hexa(char *d, u32 n, s16 chiffres)	// BCD (versions, annees)
{
	for (s16 k = chiffres - 1; k >= 0; k--)
		*d++ = "0123456789ABCDEF"[(n >> (4 * k)) & 15];
	*d = 0;
	return d;
}

// ---------------------------------------------------------------------------------------------------------------------
//	Materiel

enum { M_ST, M_STE, M_MEGASTE, M_TT, M_FALCON, M_AUTRE };
struct materiel_t
{
	s16 machine;
	u16 tos, annee;
	bool emutos;
	u8 etos[3];
	bool mono;
	s16 hz;
	u32 memoire;
	bool blitter;
	u16 cpu;									// 0 (68000), 10, 20, 30...
	s16 mhz;									// frequence (0 : inconnue)
};

static bool cookie(u32 id, u32 *v)
{
	const u32 *jar = *(const u32 *const *)0x5a0;
	if (!jar)
		return false;
	for (; jar[0]; jar += 2)
		if (jar[0] == id)
		{
			*v = jar[1];
			return true;
		}
	return false;
}

static void detecter(materiel_t &m)
{
	u32 mch;
	m.machine = M_ST;							// pas de boite a cookies (TOS 1.0-1.04) : un ST
	if (cookie(0x5f4d4348, &mch))				// '_MCH'
	{
		u16 h = (u16)(mch >> 16);
		m.machine = h == 0 ? M_ST : h == 1 ? ((mch & 0xffff) == 0x10 ? M_MEGASTE : (mch & 0xffff) ? M_AUTRE : M_STE) :
			h == 2 ? M_TT : h == 3 ? M_FALCON : M_AUTRE;
	}
	const u8 *os = *(const u8 *const *)0x4f2;	// _sysbase : en-tete du TOS
	m.tos = *(const u16 *)(os + 2);
	m.annee = (u16)*(const u32 *)(os + 0x18);	// os_date : $MMDDYYYY en BCD
	m.emutos = *(const u32 *)(os + 0x2c) == 0x45544f53;	// 'ETOS'
	m.etos[0] = m.etos[1] = m.etos[2] = 0;
	if (m.emutos && *(const u32 *)(os + 0x34) == 0x4f535848)	// 'OSXH' : version d'EmuTOS
		for (s16 k = 0; k < 3; k++)
			m.etos[k] = os[0x3c + k];
	m.mono = Getrez() == 2 || (m.machine <= M_MEGASTE && !(*(volatile u8 *)0xfffffa01 & 0x80));
	m.hz = (*(volatile u8 *)0xffff820a & 2) ? 50 : 60;
	m.memoire = *(const u32 *)0x42e;			// phystop
	m.blitter = (Blitmode(-1) & 2) != 0;
	u32 c;
	m.cpu = cookie(0x5f435055, &c) ? (u16)c : 0;	// '_CPU' (absent : 68000)
	// frequence, par le materiel : ST, STE 8 ; Mega STE 16 si le jeu l'y a mis (liste_mste, avant cet ecran) ; TT 32 ;
	// Falcon $ffff8007 bit 0 (16 / 8) ; 68040, 68060 : inconnue (comme beast-falcon)
	m.mhz = m.machine <= M_STE ? 8 : m.machine == M_MEGASTE ? (MSTE16 ? 16 : 8) : m.machine == M_TT ? 32 :
		m.machine == M_FALCON ? ((*(volatile u8 *)0xffff8007 & 1) ? 16 : 8) : 0;
	if (m.cpu >= 40)
		m.mhz = 0;
}

// ---------------------------------------------------------------------------------------------------------------------
//	Images PhotoChrome (tools-py/make_pcs.py) et leurs fondus : 16 paliers comme l'original (palier k : chaque
//	composante - k, sans descendre sous 0 ; 15 = noir), calcules au chargement (pendant l'affichage, le 68000 n'a que
//	~35 lignes libres par trame : trop peu pour les recalculer)

struct image_pcs_t
{
	u8 *fichier;
	const u8 *image;
	u16 *pal[15];								// palettes (Blitter, puis 68000) des paliers 0-14
	s16 lignes;
	long mots;									// mots de palette par palier
};

static u8 *lire_fichier(const char *nom, long *taille);

static bool pcs_charger(image_pcs_t &p, const char *nom)
{
	long t;
	p.fichier = lire_fichier(nom, &t);
	if (!p.fichier || *(const u32 *)p.fichier != 0x50435331)	// 'PCS1'
		return false;
	p.lignes = *(const s16 *)(p.fichier + 4);
	p.image = p.fichier + 8;
	p.pal[0] = (u16 *)(p.fichier + 8 + 160 + 224L * (p.lignes + 2));
	p.mots = 42L * p.lignes + 10L * (p.lignes + 1);
	for (s16 k = 1; k < 15; k++)
		p.pal[k] = 0;
	return true;
}

// composante STE (bit de poids faible en bit 3) <-> niveau 0-15
static inline u16 niv(u16 n) { return (u16)(((n & 7) << 1) | (n >> 3)); }
static inline u16 ste_n(u16 v) { return (u16)(((v & 1) << 3) | (v >> 1)); }

static u16 fondu_ste(u16 c, s16 k)
{
	u16 r = 0;
	for (s16 sh = 0; sh <= 8; sh += 4)
	{
		s16 v = (s16)niv((u16)((c >> sh) & 15)) - k;
		r |= (u16)(ste_n((u16)(v < 0 ? 0 : v)) << sh);
	}
	return r;
}

// tables des 14 paliers intermediaires (4096 mots chacune), puis les palettes de chaque palier (src/pcs.s : ~30 cycles
// par couleur)
// (1 Mo, docs/version-1mo.md : fondus en 8 paliers, les paliers pairs ; images chargees par deux ; musique a
// mi-frequence, SONIN1M.BIN)
static const s16 PAS_PALIER = 2;				// (palier impair k : celui de k + 1, un cran plus sombre)
static const s16 NB_TABLES = 14 / PAS_PALIER;

static bool pcs_paliers(image_pcs_t &p, u16 *tables)
{
	for (s16 k = PAS_PALIER; k < 15; k += PAS_PALIER)
	{
		p.pal[k] = (u16 *)Malloc(2 * p.mots);
		if (!p.pal[k])
			return false;
		pcs_fondu(p.pal[0], p.pal[k], p.mots, tables + 4096L * (k / PAS_PALIER - 1));
	}
	for (s16 k = 1; k < 15; k += 2)
		p.pal[k] = p.pal[k + 1];
	return true;
}

static void tables_fondu(u16 *tables)
{
	for (s16 k = PAS_PALIER; k < 15; k += PAS_PALIER)
	{
		u16 niveaux[16];
		for (u16 n = 0; n < 16; n++)
			niveaux[n] = fondu_ste(n, k);
		pcs_table(tables + 4096L * (k / PAS_PALIER - 1), niveaux);
	}
}

static void pcs_liberer(image_pcs_t &p)
{
	for (s16 k = 14; k >= 1; k--)
	{
		if (p.pal[k] && k % PAS_PALIER == 0)
			Mfree(p.pal[k]);
		p.pal[k] = 0;
	}
	if (p.fichier)
		Mfree(p.fichier);
	p.fichier = 0;
}

static void pcs_palier(const image_pcs_t &p, s16 k)
{
	if (k >= 15)
		pcs_montrer(0, 0, 0, 2);
	else
		pcs_montrer(p.image, p.pal[k], p.pal[k] + 42L * p.lignes, p.lignes);
}

// ---------------------------------------------------------------------------------------------------------------------
//	Ecran du materiel (TOS) et chargement de l'intro

static void *tos_log, *tos_phys;
static s16 tos_rez;

static const int INTRO_NB = 3;
static const char *const intro_noms[INTRO_NB] = { "PSY.PCS", "REFL.PCS", "TITRE.PCS" };
static u8 *tabl16;								// palette et image (lu avec TITRE ; libere une fois a l'ecran)
static image_pcs_t intro_img[INTRO_NB];
static u8 *intro_son, *intro_corr;
static long intro_t_corr;

#ifndef MATERIEL_VBL
#define MATERIEL_VBL 150						// ecran du materiel : au moins 3 s (une touche l'abrege)
#endif

// Bureau tel qu'au lancement, avant AGT (superviseur, par Supexec depuis main) : ecran, resolution, mode du Falcon,
// palettes ST et Falcon
static void *bur_log, *bur_phys;
static s16 bur_rez, bur_mode = -1;			// (bur_mode : Falcon seulement)
static u16 bur_pal[16];
static u32 bur_rgb[256];

static s16 bur_vitesse = -1;						// Mega STE : $ffff8e21 (AGT le met a 8 MHz sans le rendre)

static long bureau_noter()
{
	bur_log = Logbase();
	bur_phys = Physbase();
	bur_rez = Getrez();
	for (s16 c = 0; c < 16; c++)
		bur_pal[c] = (u16)Setcolor(c, -1);
	u32 mch = 0;
	bool ck = cookie(0x5f4d4348, &mch);			// '_MCH'
	if (ck && mch == 0x00010010)				// Mega STE
		bur_vitesse = *(volatile u8 *)0xffff8e21;
	if (ck && (mch >> 16) == 3)					// Falcon
	{
		bur_mode = (s16)VsetMode(-1);
		VgetRGB(0, 256, bur_rgb);
	}
	return 0;
}

// retour au bureau dans son mode (fin du jeu, echec au chargement, materiel refuse) : AGT est passe en moyenne
// resolution, et le Falcon ne garde pas le mode ST qu'AGT a mis. L'ecran ST
// (32000 octets) ne depasse pas celui du bureau : VsetScreen en un temps (cf. beast-falcon falcon.i)
static long vitesse_rendre()
{
	*(volatile u8 *)0xffff8e21 = (u8)bur_vitesse;
	return 0;
}

static void bureau_rendre()
{
	if (bur_vitesse >= 0)
		Supexec(vitesse_rendre);
	if (bur_mode >= 0)
		VsetScreen(bur_log, bur_phys, 3, bur_mode);
	else
		Setscreen(bur_log, bur_phys, bur_rez);
	Setpalette(bur_pal);						// (ecrite a la VBL : avant celle du Falcon)
	Vsync();
	if (bur_mode >= 0 && !(bur_mode & 0x80))	// mode du Falcon (en mode compatible ST, STMODES : palette ST seule)
	{
		VsetRGB(0, 256, bur_rgb);
		Vsync();
	}
}

// apres l'intro : ecran du bureau, palette noire jusqu'a la fin (AGT sauve cet etat ; bureau_rendre remet la
// resolution et la palette du bureau)
static void tos_rendre()
{
	static const u16 noir[16] = { 0 };
	Setscreen(tos_log, tos_phys, tos_rez);
	Setpalette((void *)noir);
	Vsync();
	Vsync();
}

// images i0 a i1 - 1 et leurs paliers
static bool charger_images(s16 i0, s16 i1)
{
	for (s16 i = i0; i < i1; i++)
		if (!pcs_charger(intro_img[i], intro_noms[i]))
			return false;
	u16 *tables = (u16 *)Malloc(2L * 4096 * NB_TABLES);
	if (!tables)
		return false;
	tables_fondu(tables);
	bool ok = true;
	for (s16 i = i0; i < i1 && ok; i++)
		ok = pcs_paliers(intro_img[i], tables);
	Mfree(tables);
	return ok;
}

static bool charger_intro()
{
	DISQUE_VOULU(1);
	intro_son = lire_fichier("SONIN1M.BIN", &intro_t_corr);	//  qui suit REFL : intro_paire2)
	intro_corr = lire_fichier("SONINTRO.COR", &intro_t_corr);
	return intro_son && intro_corr && charger_images(0, 2);
}

static void liberer_intro()
{
	if (intro_corr)
		Mfree(intro_corr);
	if (intro_son)
		Mfree(intro_son);
	intro_son = intro_corr = 0;
	if (tabl16)									// (Echap : le tableau n'a pas ete montre)
		Mfree(tabl16);
	tabl16 = 0;
	for (s16 i = INTRO_NB - 1; i >= 0; i--)
		pcs_liberer(intro_img[i]);
}

// Texte du TOS (Cconws, sequences VT52) sur l'ecran du bureau, sans changement video (comme beast-falcon
// src/materiel.i) : marche dans toutes les resolutions, monochrome compris. Bloc de MT_LARG colonnes centre, noms en
// colonne 0, valeurs en colonne MT_COL.
static const s16 MT_COL = 11, MT_LARG = 38;
static s16 mt_c0;								// colonne du bloc

static void mt_txt(const char *t) { (void)Cconws(t); }

static void mt_pos(s16 ligne, s16 col)			// ESC Y
{
	char t[5] = { 27, 'Y', (char)(32 + ligne), (char)(32 + col), 0 };
	mt_txt(t);
}

static void mt_centre(s16 ligne, const char *t)
{
	s16 c = (s16)((MT_LARG - ec_longueur(t)) / 2);
	mt_pos(ligne, (s16)(mt_c0 + (c < 0 ? 0 : c)));
	mt_txt(t);
}

static void mt_ligne(s16 ligne, const char *nom, const char *valeur)
{
	mt_pos(ligne, mt_c0);
	mt_txt(nom);
	mt_pos(ligne, (s16)(mt_c0 + MT_COL));
	mt_txt(valeur);
}

static s16 colonnes_tos()						// Line-A : V_CEL_MX (-44) + 1
{
	register const u8 *la asm("a0");
	__asm__ volatile(".dc.w 0xa000" : "=r"(la) : : "d0", "d1", "d2", "a1", "a2", "cc", "memory");
	return (s16)(*(const s16 *)(la - 44) + 1);
}

static void mt_vider()
{
	while (Bconstat(2))
		Bconin(2);
}

// false : materiel incompatible (message affiche, touche attendue)
static bool ecran_materiel()
{
	tos_log = Logbase();
	tos_phys = Physbase();
	tos_rez = Getrez();
	materiel_t m;
	detecter(m);
	son_tampons = son_tampons_allouer();		// (avant les donnees de l'intro, liberees ensuite)
#ifdef MEM_ATTENTE
	printf("BENCH debut : plus grand bloc libre %ld\r\n", (long)Malloc(-1));
#endif
	mt_c0 = (s16)((colonnes_tos() - MT_LARG) / 2);
	if (mt_c0 < 0)
		mt_c0 = 0;

	mt_txt("\033E\033f");							// (ecran efface, curseur cache)
	mt_centre(1, "\033p SHADOW OF THE BEAST \033q");
	char t[64], *d;
	d = ec_copie(t, "ATARI STE VERSION ");
	ec_copie(d, VERSION_STE + 1);				// (sans le V)
	mt_centre(2, t);
	static const char *const machines[] = { "ATARI ST", "ATARI STE", "ATARI MEGA STE", "ATARI TT030",
		"ATARI FALCON030", "UNKNOWN" };
	s16 y = 5;
	mt_ligne(y++, "MACHINE", machines[m.machine]);
	d = ec_copie(t, "680");
	if (m.cpu < 10)								// (68000 : _CPU = 0)
		*d++ = '0';
	d = ec_nombre(d, m.cpu);
	if (m.mhz)
	{
		d = ec_copie(d, ", ");
		d = ec_nombre(d, m.mhz);
		ec_copie(d, " MHZ");
	}
	mt_ligne(y++, "CPU", t);
	if (m.emutos)								// "1.62 (1992)" ou "EMUTOS 1.4 (2.06, 2025)"
	{
		d = ec_copie(t, "EMUTOS ");
		d = ec_nombre(d, m.etos[0]);
		*d++ = '.';
		d = ec_nombre(d, m.etos[1]);
		if (m.etos[2])
		{
			*d++ = '.';
			d = ec_nombre(d, m.etos[2]);
		}
		d = ec_copie(d, " (");
	}
	else
		d = t;
	d = ec_hexa(d, m.tos >> 8, 1);
	*d++ = '.';
	d = ec_hexa(d, m.tos & 0xff, 2);
	d = ec_copie(d, m.emutos ? ", " : " (");
	d = ec_hexa(d, m.annee, 4);
	ec_copie(d, ")");
	mt_ligne(y++, "TOS", t);
	if (m.mono)
		mt_ligne(y++, "MONITOR", "MONOCHROME");
	else
	{
		d = ec_copie(t, "COLOUR (RGB / TV), ");
		d = ec_nombre(d, (u32)m.hz);
		ec_copie(d, " HZ");
		mt_ligne(y++, "MONITOR", t);
	}
	d = ec_nombre(t, m.memoire >> 10);
	ec_copie(d, " KB");
	mt_ligne(y++, "ST-RAM", t);
	mt_ligne(y++, "BLITTER", m.blitter ? "YES" : "NO");
	y += 2;

	bool ste = m.machine == M_STE || m.machine == M_MEGASTE;
	static const u32 MEM_MIN = 0x100000;
	static const char *const MEM_TXT = "1 MB OF ST-RAM";
	bool ok = ste && !m.mono && m.memoire >= MEM_MIN && m.blitter && bSTE;
	if (!ok)
	{
		mt_centre(y++, "SORRY, THIS GAME NEEDS:");
		if (!ste || !bSTE)
			mt_centre(++y, "AN ATARI STE OR MEGA STE");
		if (m.memoire < MEM_MIN)
			mt_centre(++y, MEM_TXT);
		if (m.mono)
			mt_centre(++y, "A COLOUR MONITOR OR TV");
		if (!m.blitter && ste)
			mt_centre(++y, "A BLITTER");
		y += 3;
		mt_centre(y, "PRESS A KEY TO RETURN TO THE DESKTOP");
		mt_vider();
		Bconin(2);
		mt_txt("\033E\033e");					// (ecran efface, curseur rendu)
		bureau_rendre();
		return false;
	}
	mt_centre(y, "LOADING...");
	long v0 = *(volatile long *)0x462;
	bool charge = charger_intro();
	if (!charge)
	{
		mt_centre((s16)(y + 2), "INTRO FILES MISSING");
		liberer_intro();
	}
	while (*(volatile long *)0x462 - v0 < MATERIEL_VBL && !Bconstat(2))
		Vsync();
	mt_vider();
	mt_txt("\033E");							// (curseur cache ; ecran efface)
	return true;
}

// ---------------------------------------------------------------------------------------------------------------------
//	Intro (beast-falcon src/intro.i) : instants en VBL depuis le lancement de la musique (valeurs PAL de l'original)

static const u32 INTRO_PSY_FIN = 0x2a8, INTRO_REFL_FIN = 0x58e, INTRO_TITRE = 0x600, INTRO_TITRE_FIN = 0xc30;
static const s16 INTRO_PALIER = 5;				// VBL par palier de fondu (sub_6851e)
#ifndef INTRO_AUTO
#define INTRO_AUTO (10 * 50)					// tableau sans appui : suite apres 10 s (l'original attend le bouton)
#endif
static const s16 INTRO_FONDU_MAXI = 5 * 50;		// attente maximale du fondu de la musique
static u32 intro_t0;
static bool intro_echap;

static bool intro_vbl()							// une VBL ; true : bouton, Espace, Entree ou Echap
{
	u32 v = pcs_vbls;
	while (pcs_vbls == v) { }
	long e = pcs_entree();
	static bool pad_prec = true;				// joypad : A, sur l'appui seulement (comme les touches)
	bool a = pad_feu(false);
	if (a && !pad_prec)
		e |= 1;
	pad_prec = a;
	if (e & 2)
		intro_echap = true;
	return (e & 3) != 0;
}

static bool intro_attendre(u32 fin)
{
	while (pcs_vbls - intro_t0 < fin)
		if (intro_vbl())
			return true;
	return false;
}

// fondu d'entree (paliers 15 -> 0), affichee jusqu'a la VBL fin, fondu de sortie ; true : bouton (ecran noir)
static bool intro_image(const image_pcs_t &p, u32 fin)
{
	for (s16 k = 15; k >= 0; k--)
	{
		pcs_palier(p, k);
		for (s16 v = 0; v < INTRO_PALIER; v++)
			if (intro_vbl())
			{
				pcs_palier(p, 15);
				return true;
			}
	}
	if (intro_attendre(fin))
	{
		pcs_palier(p, 15);
		return true;
	}
	for (s16 k = 0; k <= 15; k++)
	{
		pcs_palier(p, k);
		for (s16 v = 0; v < INTRO_PALIER; v++)
			intro_vbl();
	}
	return false;
}


#ifndef INTRO
#define INTRO 1									// 0 : pas d'intro (variantes de test)
#endif

static bool etape_son(const char *t)			// (mesure, MEM_ATTENTE : trames ou le son n'etait pas fini)
{
#ifdef INTRO_ETAPES								// (mesure : VBL depuis le debut de la musique et trames ou le son n'etait pas
	{											//  fini, a chaque etape : m $250-$290 du debogueur ; la console bloque pendant
		static s16 n;							//  l'affichage PhotoChrome)
		((volatile u32 *)0x250)[2 * n] = pcs_vbls - intro_t0;
		((volatile u32 *)0x250)[2 * n + 1] = pcs_sauts;
		n++;
	}
	(void)t;
#elif defined(MEM_ATTENTE)
	static u32 s0;
	printf("BENCH %s : son pas fini %ld fois\r\n", t, (long)(pcs_sauts - s0));
	s0 = pcs_sauts;
#else
	(void)t;
#endif
	return false;
}

// (1 Mo) pendant le noir apres REFL : PSY et REFL liberees, TITRE et le tableau lus. L'affichage PhotoChrome est
// referme (il coupe les interruptions du MFP, horloge du TOS comprise : pas de lecture du disque sous lui) ; la
// musique continue depuis la file VBL du TOS ; le temps passe est ajoute au compteur de l'intro (pcs_vbls)
static void intro_vbl_tos() { son_vbl(); }
static s16 file_vbl_ajouter(void (*r)())		// routine dans une place libre de la file VBL du TOS ; -1 : pleine
{
	void (**file)() = *(void (***)())0x456;
	s16 nf = *(volatile s16 *)0x454;
	for (s16 k = 0; k < nf; k++)
		if (!file[k])
		{
			file[k] = r;
			return k;
		}
	return -1;
}
static void file_vbl_retirer(s16 k)
{
	if (k >= 0)
		(*(void (***)())0x456)[k] = 0;
}

// le tableau en 16 couleurs (TABL16.BIN, make_ecrans.py tableau16 : 16 couleurs, 32000 octets ; compresse), dans un
// bloc a lui jusqu'a son affichage
static const s32 TABL16_MAX = 32032 + 256;		// (decompression sur place : le flux un peu au-dela de l'image)
static bool tabl16_lire()
{
	tabl16 = (u8 *)Malloc(TABL16_MAX);
	if (!tabl16)
		return false;
	bool ok = false;
	u32 t[3];									// "LZM1", taille, ecart
	long f;
	do
	{
		f = ouvrir("TABL16.BIN");
		if (f < 0)
			break;
		long n = Fseek(0, (short)f, 2) - 12;
		Fseek(0, (short)f, 0);
		ok = Fread((short)f, 12, t) == 12 && t[0] == 0x4c5a4d31 && t[1] == 32032 && (long)t[2] + n <= TABL16_MAX
			&& Fread((short)f, n, tabl16 + t[2]) == n;
		Fclose((short)f);
	}
	while (!disque_lu());						// (une autre disquette : demandee, le fichier relu)
	if (ok)
		lzm_depack(tabl16 + t[2], tabl16, 32032);
	if (!ok)
	{
		Mfree(tabl16);
		tabl16 = 0;
	}
	return ok;
}

static bool intro_paire2()
{
	pcs_montrer(0, 0, 0, 2);
	intro_vbl();
	pcs_fermer();
	u32 v0 = *(volatile u32 *)0x462;
	s16 f = pcs_suite ? file_vbl_ajouter(intro_vbl_tos) : -1;
	pcs_liberer(intro_img[1]);
	pcs_liberer(intro_img[0]);
	bool ok = charger_images(2, INTRO_NB) && tabl16_lire();
	file_vbl_retirer(f);
	u32 dv = *(volatile u32 *)0x462 - v0;
	pcs_ouvrir();
	pcs_vbls += dv;
	return ok;
}

// (1 Mo) le tableau en 16 couleurs, apres TITRE (affichage PhotoChrome referme) : sur l'ecran du TOS, en basse
// resolution (hors du tas : il reste a l'ecran pendant la lecture de la plaine, tableau16_fin), fondu par la palette ;
// la musique depuis la file VBL du TOS, jusqu'a la fin de son fondu ; clavier et joystick scrutes (pcs_entree) :
// l'interruption de l'ACIA est coupee jusqu'a tableau16_fin (le reste du MFP tourne : l'horloge du TOS, le lecteur)
static u16 tabl16_pal[16];
static bool tabl16_montre;
static u8 tabl16_ierb;							// IERB du MFP avant (bit 6 : l'ACIA)
static void tabl16_palier(s16 k)				// palier k : 0 l'image, 15 noir
{
	for (s16 c = 0; c < 16; c++)
		((volatile u16 *)0xffff8240)[c] = fondu_ste(tabl16_pal[c], k);
}
static bool tabl16_vbl()						// une VBL (du TOS) ; true : bouton, Espace, Entree ou Echap
{
	u32 v = *(volatile u32 *)0x462;
	while (*(volatile u32 *)0x462 == v) { }
	long e = pcs_entree();
	static bool pad_prec = true;				// joypad : A, sur l'appui seulement (comme les touches)
	bool a = pad_feu(false);
	if (a && !pad_prec)
		e |= 1;
	pad_prec = a;
	if (e & 2)
		intro_echap = true;
	return (e & 3) != 0;
}
static void intro_tableau16()
{
	for (s16 c = 0; c < 16; c++)
		tabl16_pal[c] = ((const u16 *)tabl16)[c];
	tabl16_ierb = *(volatile u8 *)0xfffffa09;
	*(volatile u8 *)0xfffffa09 = (u8)(tabl16_ierb & ~0x40);
	tabl16_palier(15);
	Setscreen(tos_log, tos_phys, 0);			// basse resolution (l'ecran est efface)
	Vsync();
	tabl16_palier(15);
	const u32 *src = (const u32 *)(tabl16 + 32);
	u32 *dst = (u32 *)tos_phys;
	for (s16 k = 0; k < 8000; k++)
		dst[k] = src[k];
	Mfree(tabl16);
	tabl16 = 0;
	tabl16_montre = true;
	s16 f = file_vbl_ajouter(intro_vbl_tos);
	for (s16 k = 15; k >= 0; k--)
	{
		tabl16_palier(k);
		for (s16 v = 0; v < INTRO_PALIER; v++)
			tabl16_vbl();
	}
	pcs_entree();								// (un appui pendant le fondu ne compte pas)
	for (s16 v = 0; v < INTRO_AUTO && !intro_echap; v++)
		if (tabl16_vbl())
			break;
	son_fondu();								// fondu de la musique ($554), jusqu'a sa fin
	for (s16 v = 0; v < INTRO_FONDU_MAXI && !son_fini; v++)
		tabl16_vbl();
	file_vbl_retirer(f);
}

// apres la lecture de la plaine : fondu de sortie du tableau (1 Mo), le clavier rendu au TOS ; true : il etait montre
static bool tableau16_fin()
{
	if (!tabl16_montre)
		return false;
	for (s16 k = 0; k <= 15; k++)
	{
		tabl16_palier(k);
		for (s16 v = 0; v < INTRO_PALIER; v++)
			Vsync();
	}
	while (*(volatile u8 *)0xfffffc00 & 1)		// (octets du clavier arrives pendant ce temps : jetes)
		(void)*(volatile u8 *)0xfffffc02;
	*(volatile u8 *)0xfffffa09 = tabl16_ierb;
	tabl16_montre = false;
	return true;
}

static void intro()
{
	if (!INTRO || !intro_img[0].fichier)					// (fichiers absents : pas d'intro)
		return;
	intro_echap = false;
#ifndef INTRO_FREQ
#define INTRO_FREQ 0							// 6258 Hz (12517 : le mixage ne tient plus dans le temps libre de
#endif											//  l'affichage PhotoChrome : 68000 sature, voir docs/ecrans-ste.md)
#ifndef INTRO_DEMI
#define INTRO_DEMI 0							// mixage de chaque trame pendant l'intro (2026-12-19 ; 1 : une sur deux,
#endif											//  comme le jeu ; docs/version-1mo.md)
	extern u16 son_demi_intro __asm__("_son_demi");
	u16 demi_jeu = son_demi_intro;
	son_demi_intro = INTRO_DEMI;
	son_init(intro_son, intro_corr, intro_t_corr / 6, son_tampons, INTRO_FREQ);
	son_demi_intro = demi_jeu;					// (pris par son_init : le reste du jeu garde le sien)
	son_musique(0);
#ifndef INTRO_SON
#define INTRO_SON 1
#endif
	pcs_suite = INTRO_SON ? (void *)son_vbl : 0;
	pcs_ouvrir();
	intro_t0 = pcs_vbls;
#define ETAPE(t) etape_son(t)
	bool saut = intro_image(intro_img[0], INTRO_PSY_FIN) || ETAPE("psy") || intro_image(intro_img[1], INTRO_REFL_FIN)
		|| ETAPE("refl")
		|| !intro_paire2()
		|| intro_attendre(INTRO_TITRE) || ETAPE("noir") || intro_image(intro_img[2], INTRO_TITRE_FIN)
		|| ETAPE("titre");
	(void)saut;
	if (!intro_echap && !tabl16)				// (bouton avant le noir : le tableau n'est pas encore lu)
		intro_paire2();
	ETAPE("tableau");
	pcs_montrer(0, 0, 0, 2);
	intro_vbl();
	pcs_fermer();
	pcs_suite = 0;
	if (!intro_echap && tabl16)
		intro_tableau16();
	son_fin();
#ifdef MEM_ATTENTE
	printf("BENCH intro : %ld VBL, son pas fini a temps %ld fois\r\n", (long)(pcs_vbls - intro_t0), (long)pcs_sauts);
#endif
	*(volatile u16 *)0xffff8240 = 0;
}

// ---------------------------------------------------------------------------------------------------------------------
//	Fin de partie (beast-falcon ecran_fin, loc_2a190 de l'original) : crane du Beast (CRANE.BIN, 16 couleurs), musique
//	de fin (SONFIN, morceau 0) jusqu'a sa fin (au plus FIN_ATTENTE VBL), fondus de 16 paliers de FIN_PALIER VBL. Affiche
//	par la liste d'affichage : une liste sans entree (ligne 0 : adresse ; palette : liste_pal0). Fichiers lus a la
//	mort (memoire : ~110 Ko de moins en permanence).

static const s32 IMG_MAX = 32032 + 256;		// image compressee de 32032 octets (palette, image) : decompression sur
												//  place, le flux un peu au-dela (lzm : ecart + flux)
static const s16 FIN_ATTENTE = 60 * 50, FIN_PALIER = 4, FIN_JINGLE = 175;	// (jingle : 3,5 s)
static u16 crane_pal[16][16];					// paliers 0 (l'image) a 15 (noir)
static volatile u16 liste_crane[LISTE_ENTETE + 2];

// a la mort, dans les copies du fond (fond0b_bloc, 192 Ko, recopiees ensuite) : crane (32 Ko, de quoi afficher), puis
// la banque son de fin et ses corrections (corrigee a chaque fois : image neuve)
// fichier nom dans d (au plus max octets ; compresse : lzm, decompresse sur place) ; -1 : illisible ; demander : si absent,
// demander sa disquette (version disquettes ; non : un fichier facultatif, la musique de fin)
static long lire_dans(const char *nom, u8 *d, long max, bool demander = true)
{
	u32 tete[3];
	long n, e = 0;
	bool lzm;
	do
	{
		long f = demander ? ouvrir(nom) : Fopen(nom, 0);
		if (f < 0)
			return -1;
		lzm = Fread((short)f, 12, tete) == 12 && tete[0] == 0x4c5a4d31;	// "LZM1" : taille, ecart, flux
		if (lzm)
		{
			long flux = Fseek(0, (short)f, 2) - 12;
			Fseek(12, (short)f, 0);
			n = (long)tete[1];
			e = (long)tete[2];
			if (n > max || e + flux > max || Fread((short)f, flux, d + e) != flux)
				n = -1;
		}
		else
		{
			Fseek(0, (short)f, 0);
			n = Fread((short)f, max, d);
		}
		Fclose((short)f);
	}
	while (demander && !disque_lu());			// (une autre disquette : demandee, le fichier relu ; pas pour le message
	if (lzm && n >= 0)							//  de disque_demander lui-meme)
		lzm_depack(d + e, d, (u32)n);
	return n;
}

static void attendre_vbl(s16 n)
{
	for (; n > 0; n--)
	{
		s16 v = g_vbl;
		while (g_vbl == v) { }
	}
}

static void ecran_fin(bool jingle = true)
{
	static const u16 noir[16] = { 0 };
	if (jingle)									// jingle de mort : morceau 0 de la banque en cours, dans l'ecran de
	{											//  jeu ($2a1a4 ; l'original le coupe une fois le crane charge, ici
		son_musique(0);							//  une duree fixe : sa 1re phrase ; souterrains : souter.cpp)
		attendre_vbl(FIN_JINGLE);
	}
	son_fin();
	volatile u16 *l = liste_crane;				// liste sans entree : ecran noir d'abord (les copies du fond
	l[0] = 0;									//  vont etre ecrasees)
	l[1] = 0;
#ifdef FOND0B_REDUIT
	u8 *crane = ruban_phys[0];						// (copies reduites : la musique de fin seule y tient ; le ruban 0 est
#else											//  recompose en entier ensuite, fenetre_prec)
	u8 *crane = fond0b_bloc;
#endif
	l[4] = (u16)((u32)crane >> 16);
	l[5] = (u16)(u32)crane;
	l[6] = 0;									// HSCROLL, LINEWID
	l[8] = l[9] = 0;							// palette : liste_pal0 (fondus)
	liste_pal0 = noir;
	while (liste_attente) { }
	liste_attente = (u8 *)l;
	while (*(u8 *volatile *)&liste_active != (u8 *)l) { }
	attendre_vbl(1);
#ifdef FOND0B_REDUIT
	u8 *fs = fond0b_bloc, *fc = fs + 80000;
	static_assert((s32)NB_TAMPONS * (FB_Y1 - FB_Y0) * FOND0_LIGNE >= 80000 + 4096, "ecran_fin : musique de fin");
	static_assert(RUBAN_TAILLE - 255 >= IMG_MAX, "ecran_fin : crane");
#else
	u8 *fs = crane + 32000, *fc = fs + 80000;
#endif
	long nc = -1;
	bool ok = lire_dans("CRANE.BIN", crane, IMG_MAX) == 32032;	// (compresse : une seule lecture, palette en tete)
	bool musique = false;
	if (ok)
	{
		for (s16 c = 0; c < 16; c++)
			crane_pal[0][c] = ((const u16 *)crane)[c];
		for (s16 k = 0; k < 32000; k++)			// (l'image apres la palette)
			crane[k] = crane[k + 32];
		musique = lire_dans("SONFIN.BIN", fs, 80000, false) > 0 && (nc = lire_dans("SONFIN.COR", fc, 4096, false)) > 0;
	}
	if (ok)
	{
		for (s16 k = 1; k < 16; k++)
			for (s16 c = 0; c < 16; c++)
				crane_pal[k][c] = fondu_ste(crane_pal[0][c], k);
		if (musique)
			son_init(fs, fc, nc / 6, son_tampons, SON_FREQ);
		else									// (version disquettes : la musique de fin n'est que sur la disquette 3 ;
			son_init(son_image, son_corr, 0, son_tampons, SON_FREQ);	//  ailleurs, le jingle de mort de la plaine)
		for (s16 k = 15; k >= 0; k--)			// fondu d'entree
		{
			attendre_vbl(FIN_PALIER);
			*(const u16 *volatile *)&liste_pal0 = crane_pal[k];
		}
		son_musique(0);							// musique de fin ($2a2ca), jusqu'a son dernier temps (sans elle : le jingle)
		bool relache = false;					// bouton : il faut l'avoir relache (tenu a la mort)
		for (s16 v = 0; v < FIN_ATTENTE; v++)
		{
			attendre_vbl(1);
			if (key_states[1])
				break;
			bool feu = (joy1 & 0x80) || key_states[0x39] || pad_feu();
			if (!feu)
				relache = true;
			else if (relache)
				break;
			if (son_fini && v > 10)
				break;
		}
		for (s16 k = 0; k < 16; k++)			// fondu de sortie
		{
			attendre_vbl(FIN_PALIER);
			*(const u16 *volatile *)&liste_pal0 = crane_pal[k];
		}
		son_fin();
	}
	liste_pal0 = noir;							// (reste noire : seule la liste du crane n'a pas sa palette ;
	attendre_vbl(1);							//  la premiere image de l'ecran de titre la remplace)
	recopier_fond0b();
#ifdef FOND0B_REDUIT
	for (s16 b = 0; b < NB_TAMPONS; b++)		// (le crane etait dans le ruban 0)
		fenetre_prec[b] = -1000;
	plans_deja = false;
#endif
	son_init(son_image, son_corr, 0, son_tampons, SON_FREQ);	// banque de la plaine (deja corrigee)
}

// Fin du jeu (beast-falcon ecran_felicitations ; $386a8, $36350-$3642a de l'original) : boss de la zone 10 abattu,
// fondu de la musique, ecran "Congratulations" (FELIC.BIN, make_ecrans.py felic : couleurs 0-7), fondu d'entree comme
// l'ecran de fin de partie ; l'original s'arrete la (boucle sans fin) : ici jusqu'au bouton (relache puis appuye) ou
// Echap (ou FIN_AUTO VBL, test), fondu de sortie, puis l'ecran de titre.
static void ecran_felicitations()
{
	static const u16 noir[16] = { 0 };
	son_fondu();
	for (s16 v = 0; v < INTRO_FONDU_MAXI && !son_fini; v++)
		attendre_vbl(1);
	son_fin();
	volatile u16 *l = liste_crane;				// liste sans entree : ecran noir d'abord
	l[0] = 0;
	l[1] = 0;
	u8 *img = fond0b_bloc;
	l[4] = (u16)((u32)img >> 16);
	l[5] = (u16)(u32)img;
	l[6] = 0;
	l[8] = l[9] = 0;
	liste_pal0 = noir;
	while (liste_attente) { }
	liste_attente = (u8 *)l;
	while (*(u8 *volatile *)&liste_active != (u8 *)l) { }
	attendre_vbl(1);
	if (lire_dans("FELIC.BIN", img, IMG_MAX) == 32032)	// (compresse : une seule lecture, palette en tete)
	{
		for (s16 c = 0; c < 16; c++)
			crane_pal[0][c] = ((const u16 *)img)[c];
		for (s16 k = 0; k < 32000; k++)			// (l'image apres la palette)
			img[k] = img[k + 32];
		for (s16 k = 1; k < 16; k++)
			for (s16 c = 0; c < 16; c++)
				crane_pal[k][c] = fondu_ste(crane_pal[0][c], k);
		for (s16 k = 15; k >= 0; k--)			// fondu d'entree
		{
			attendre_vbl(FIN_PALIER);
			*(const u16 *volatile *)&liste_pal0 = crane_pal[k];
		}
		bool relache = false;
		for (s16 v = 0; ; v++)
		{
			attendre_vbl(1);
#ifdef FIN_AUTO
			if (v >= FIN_AUTO)
				break;
			continue;
#endif
			if (key_states[1])
				break;
			bool feu = (joy1 & 0x80) || key_states[0x39] || pad_feu();
			if (!feu)
				relache = true;
			else if (relache)
				break;
		}
		for (s16 k = 0; k < 16; k++)			// fondu de sortie
		{
			attendre_vbl(FIN_PALIER);
			*(const u16 *volatile *)&liste_pal0 = crane_pal[k];
		}
	}
	liste_pal0 = noir;
	attendre_vbl(1);
	recopier_fond0b();
}

// ---------------------------------------------------------------------------------------------------------------------
//	Ecran de chargement (beast-falcon src/chargement.i, loc_2a74e-$2aa16 de l'original), entre l'ecran de titre et la
//	partie : image (CH<nom>.BIN, make_ecrans.py : 224 x 117 en x 48, y 20) et texte qui defile dessous, 2 px de haute
//	resolution par VBL. L'Amiga affiche le texte en haute resolution (lignes 175-190, 1 plan) : ici en **moyenne
//	resolution** (640 px, 4 couleurs), par la liste d'affichage : a la ligne 175, $ff8260 = 1 et la couleur 1 = celle du
//	texte ; a la ligne 192, retour en basse resolution (la VBL suivante remet la palette de l'image). (Sous Hatari,
//	une resolution ecrite dans la bordure droite de la ligne y - 1 vaut deja pour cette ligne : retour a la ligne 191,
//	la derniere ligne du texte s'affichait en basse resolution ; lignes 174 et 191 vides : sans effet dans les deux cas.) Meme memoire : 160
//	octets par ligne dans les deux resolutions ; en moyenne resolution, 2 plans entrelaces (un mot par plan et par
//	groupe de 16 px) : le texte dans le plan 0. A la VBL t, les bits 2t + 2 a 2t + 577 de la bande du texte, recopies
//	par le 68000 aux pixels 32-607 (36 mots, ~80 lignes de temps, dans l'interruption VBL : finies avant la ligne 175).
//	Ecran dans les copies du fond (fond0b_bloc, comme le crane), puis recopiees, ou en haut du tas (entree d'un
//	souterrain). Fin : bouton ou Espace (relache depuis l'arrivee), ou 360 VBL apres la fin du texte ; Echap : retour a
//	l'ecran de titre (comme en jeu).

static const s16 CHARG_X = 48, CHARG_Y = 20, CHARG_H = 117, CHARG_G = 14;	// image : x, y, lignes, groupes de 16 px
static const s16 CHARG_TXT_Y = 175, CHARG_TXT_H = 16;	// texte : premiere ligne, lignes
static const s16 CHARG_TXT_G0 = 2, CHARG_TXT_G = 36;	// groupes de 16 px (moyenne resolution) : x 32 a 607
static u16 liste_charg[LISTE_ENTETE + 100];
static u16 liste_noire[LISTE_ENTETE];

static void montrer_liste(u16 *l)
{
	while (liste_attente) { }
	liste_attente = (u8 *)l;
	while (*(u8 *volatile *)&liste_active != (u8 *)l) { }
}

static inline void liste_ecran(u16 *l, const u8 *ecran, const u16 *palette)
{
	l[4] = (u16)((u32)ecran >> 16);				// adresse video de la ligne 0
	l[5] = (u16)(u32)ecran;
	l[6] = 0;									// HSCROLL, LINEWID
	*(const u16 **)&l[8] = palette;
}

// Les donnees du niveau suivant sont lues pendant l'ecran (comme l'original et beast-falcon) : charg_debut montre
// l'image et lance le texte, qui defile par l'interruption VBL (charg_vbl, appelee par liste_vbl : vbl_texte) pendant que
// le jeu lit et decompresse (src/fichier.h) ; charg_fin attend la fin de l'ecran. L'ecran : 32000 octets + le fichier
// (CHARG_ZONE), hors de ce qui est lu pendant ce temps (sortie d'un souterrain : fond0b_bloc, alloue en premier par
// plaine_charger ; entree : en haut du tas, retire du tas le temps du chargement : charg_entree).
static const s32 CHARG_ZONE = 32000 + 26 * 1024;	// (version disquettes : le message de la fin, DISQUE_MSG)
static const s32 CHARG_TETE = 19 * 2, CHARG_IMAGE = (s32)CHARG_H * CHARG_G * 8;	// fichier : palette (16), couleur du
																			//  texte, octets par ligne de la bande, derniere VBL ;
																			//  image ; bande du texte
extern "C" { extern void *vbl_texte; }
static struct
{
	u8 *ecran;
	const u8 *txt;
	u16 bande, fin, v;
	bool partie, relache, echap, copie_fond0b;
	volatile bool fini;
	const u16 *volatile message;				// (version disquettes) bande fixe a montrer a la place du texte, meme
	volatile bool retracer;						//  l'ecran fini (toujours montre) ; retracer : le texte une fois ensuite
} charg;

// a chaque VBL (interruption) : texte de la VBL v (bits 2v + 2 a 2v + 577 de la bande), bouton, Echap
static void charg_vbl()
{
	const u16 *m = charg.message;
	if (charg.fini && !m && !charg.retracer)
		return;
	u16 v = charg.v;
	u16 *dl = (u16 *)(charg.ecran + 160 * CHARG_TXT_Y) + 2 * CHARG_TXT_G0;
	if (m)										// (version disquettes : "INSERT DISK", fixe ; le texte reprend ensuite)
	{
		for (s16 y = 0; y < CHARG_TXT_H; y++, dl += 80)
		{
			u16 *d = dl;
			for (s16 k = 0; k < CHARG_TXT_G; k++, d += 2)
				*d = *m++;
		}
		return;
	}
	u16 o = (u16)(2 * v + 2);
	const u16 *s0 = (const u16 *)charg.txt + (o >> 4);
	u16 dec = (u16)(16 - (o & 15));
	for (s16 y = 0; y < CHARG_TXT_H; y++, s0 += charg.bande / 2, dl += 80)
	{
		const u16 *s = s0;
		u16 *d = dl;
		for (s16 k = 0; k < CHARG_TXT_G; k++, s++, d += 2)
			*d = (u16)(*(const u32 *)s >> dec);
	}
	if (charg.fini)								// (texte fige, apres le message)
	{
		charg.retracer = false;
		return;
	}
#ifdef CHARG_AUTO
	if (v == CHARG_AUTO)						// (test : fin apres CHARG_AUTO VBL)
		charg.fini = true;
#ifdef CHARG_ECHAP
	static bool echap_fait = false;				// (test : Echap sur le premier ecran)
	if (charg.fini && !echap_fait)
	{
		echap_fait = true;
		charg.partie = false;
	}
#endif
#endif
	if (!key_states[1])
		charg.echap = true;
	else if (charg.echap)
	{
		charg.partie = false;
		charg.fini = true;
	}
	bool feu = (joy1 & 0x80) || key_states[0x39] || pad_feu();
	if (!feu)
		charg.relache = true;					// (bouton de l'ecran de titre encore tenu)
	else if (charg.relache)
		charg.fini = true;
	if (++charg.v > charg.fin)
		charg.fini = true;
}

// l'ecran nom (CHARG_ZONE octets a ecran) ; false : fichier illisible (ecran noir, charg_fin rend la partie)
// liste de l'ecran de chargement : ecran, palette de l'image, couleur du texte (lignes 175-191 en moyenne resolution)
static void charg_liste(u8 *ecran, const u16 *palette, u16 coul)
{
	u16 *l = liste_charg;						// changements de resolution (lignes 175 et 192)
	code_t c = { l + LISTE_ENTETE, 0 };
	etat_liste es = { 0, 0, 0, 0 };
	entree(c, l, es, CHARG_TXT_Y, (u16)(u32)(ecran + 160 * CHARG_TXT_Y));
	c.octet(1, 0x8260);							// moyenne resolution
	c.mot_(coul, 0x8242);
	fin_entree(c, es);
	entree(c, l, es, CHARG_TXT_Y + CHARG_TXT_H + 1, (u16)(u32)(ecran + 160 * (CHARG_TXT_Y + CHARG_TXT_H + 1)));
	c.octet(0, 0x8260);							// basse resolution
	fin_entree(c, es);
	liste_ecran(l, ecran, palette);				// palette de l'image d'un coup (comme l'original)
}

#ifdef DISQUETTES
static u8 *disque_ecran;						// zone de l'ecran de chargement en preparation (charg_debut), 0 : aucune
#endif

static bool charg_debut(const char *nom, u8 *ecran)
{
	static const u16 noir[16] = { 0 };
#ifdef DISQUETTES
	disque_ecran = ecran;						// (son fichier peut etre sur la disquette demandee : disque_attendre)
#endif
	charg.ecran = ecran;
	charg.copie_fond0b = ecran == fond0b_bloc;
	charg.partie = true;
	charg.fini = true;
	liste_noire[0] = 0;							// ecran noir (sans entree) pendant la lecture
	liste_ecran(liste_noire, ecran, noir);
	montrer_liste(liste_noire);
	attendre_vbl(1);
	u16 *f = (u16 *)(ecran + 32000);
	long n = lire_dans(nom, (u8 *)f, CHARG_ZONE - 32000);
	if (n <= CHARG_TETE + CHARG_IMAGE)
		return false;
	u16 coul = f[16];
	const u32 *img = (const u32 *)(f + 19);
	charg.bande = f[17];
	charg.fin = f[18];
	charg.txt = (const u8 *)img + CHARG_IMAGE;
	u32 *e = (u32 *)ecran;
	for (s16 k = 0; k < 8000; k++)
		e[k] = 0;
	for (s16 y = 0; y < CHARG_H; y++)
	{
		u32 *d = (u32 *)(ecran + (u16)(160 * (CHARG_Y + y)) + CHARG_X / 2);
		for (s16 k = 0; k < 2 * CHARG_G; k++)
			*d++ = *img++;
	}
	charg_liste(ecran, f, coul);
	charg.v = 0;
	charg.relache = charg.echap = false;
	charg.message = 0;
	charg.retracer = false;
	charg.fini = false;
	montrer_liste(liste_charg);
	vbl_texte = (void *)charg_vbl;
	return true;
}

// attend la fin de l'ecran (bouton, Echap, ou la fin du texte) ; true : la partie ; false : Echap (l'ecran de titre)
static bool charg_fin()
{
	while (!charg.fini) { }
	vbl_texte = 0;
#ifdef DISQUETTES
	disque_ecran = 0;
#endif
	montrer_liste(liste_noire);
	attendre_vbl(1);
	*(volatile u8 *)0xffff8260 = 0;				// (basse resolution, si la liste a ete quittee entre les lignes 175 et 191)
	if (charg.copie_fond0b)
		recopier_fond0b();
	return charg.partie;
}


#ifdef DISQUETTES
// Version disquettes (docs/disquettes.md) : changement de disquette. Chaque disquette a son marqueur BEAST1M.Dn ;
// DISQUE.BIN (make_ecrans.py disque) : couleur du texte, puis les bandes fixes (16 lignes de CHARG_TXT_G mots) "Please
// insert disk one / two / three", dans la police des ecrans de chargement. Le message remplace le texte de l'ecran de
// chargement en cours, sinon il est seul sur un ecran noir (dans la zone de l'ecran en preparation, ou en haut du
// tas, libre a ce moment : les allocations suivent la lecture du fichier) ; la disquette est cherchee toutes les
// DISQUE_ATTENTE VBL.
static const s32 DISQUE_MSG = CHARG_ZONE - 4096;	// DISQUE.BIN : a la fin de la zone (apres le fichier de l'ecran)
static const s16 DISQUE_ATTENTE = 25;
extern "C" void disque_changement();			// (src/disque.s)

// la disquette n est-elle dans le lecteur A: ? Son secteur de demarrage, lu directement (le GEMDOS garde le
// repertoire de la precedente : le VBL du TOS, qui voit les changements, ne tourne pas pendant le jeu) : octets 8-10
// "B1n" (tools-py/disquettes.py)
static bool disque_dans_lecteur(s16 n, u8 *tampon)
{
	return Floprd(tampon, 0L, 0, 1, 0, 0, 1) == 0 && tampon[8] == 'B' && tampon[9] == '1' && tampon[10] == n;
}

static bool disque_marqueur(s16 n)
{
	char m[] = "BEAST1M.D0";
	m[9] = (char)('0' + n);
	long f = Fopen(m, 0);
	if (f < 0)
		return false;
	Fclose((short)f);
	return true;
}

static void disque_demander(s16 n, u8 *secteur);
static bool disque_attendre()
{
	s16 n = disque_voulu;
	if (n < 1 || n > 3 || disque_marqueur(n))	// (la bonne disquette est la : le fichier manque vraiment)
		return false;
	u16 secteur[256];							// (secteur de demarrage lu : sur la pile, pas de memoire en plus)
	disque_demander(n, (u8 *)secteur);
	return true;
}

// apres la lecture d'un fichier (fichier.h) : la disquette voulue est-elle toujours la ? Non : elle est demandee
// (false : le fichier lu vient d'une autre, a relire)
static bool disque_lu()
{
	static s16 lecteur = -1;					// (lance depuis le disque dur : rien a verifier)
	if (lecteur < 0)
		lecteur = (s16)Dgetdrv();
	s16 n = disque_voulu;
	u16 secteur[256];
	if (lecteur != 0 || n < 1 || n > 3 || disque_dans_lecteur(n, (u8 *)secteur))
		return true;
	disque_demander(n, (u8 *)secteur);
	return false;
}

static void disque_demander(s16 n, u8 *secteur)
{
	bool en_charg = vbl_texte == (void *)charg_vbl;	// (l'ecran de chargement est montre, son texte fini ou non)
	if (!en_charg && !disque_ecran && !tas)		// (au lancement, l'intro : l'ecran du materiel en texte TOS, pas
	{											//  encore de tas ni de nos interruptions)
		char m[] = "\r\n  PLEASE INSERT DISK 0\r\n";
		m[23] = (char)('0' + n);
		(void)Cconws(m);
		do
			for (s16 k = 0; k < DISQUE_ATTENTE; k++)
				Vsync();
		while (!disque_dans_lecteur(n, secteur));
		disque_changement();
		return;
	}
	u8 *ecran = en_charg ? charg.ecran : disque_ecran ? disque_ecran : tas + ((tas_taille - CHARG_ZONE) & ~255);
	u16 *msg = (u16 *)(ecran + DISQUE_MSG);
	disque_changement();						// (le message de la disquette qui est la : son repertoire)
	long nm = lire_dans("DISQUE.BIN", (u8 *)msg, 4096, false);
	const u16 *bande = nm >= 2 + 3 * CHARG_TXT_H * CHARG_TXT_G * 2 ? msg + 1 + (n - 1) * CHARG_TXT_H * CHARG_TXT_G : 0;
	static const u16 noir_msg[16] = { 0 };
	if (en_charg)
		charg.message = bande;
	else if (bande)								// ecran noir et le message
	{
		u32 *e = (u32 *)ecran;
		for (s16 k = 0; k < 8000; k++)
			e[k] = 0;
		charg_liste(ecran, noir_msg, msg[0]);
		charg.ecran = ecran;
		charg.message = bande;
		charg.fini = false;
		montrer_liste(liste_charg);
		vbl_texte = (void *)charg_vbl;
	}
	do
		attendre_vbl(DISQUE_ATTENTE);
	while (!disque_dans_lecteur(n, secteur));
	disque_changement();						// (le GEMDOS relira son repertoire)
	if (en_charg)
	{
		charg.retracer = true;					// (texte fini : celui d'avant, une fois)
		charg.message = 0;
	}
	else if (bande)
	{
		charg.fini = true;
		vbl_texte = 0;
		charg.message = 0;
		liste_noire[0] = 0;
		liste_ecran(liste_noire, ecran, noir_msg);
		montrer_liste(liste_noire);
		attendre_vbl(1);
		*(volatile u8 *)0xffff8260 = 0;			// (basse resolution)
	}
}
#endif

// ---------------------------------------------------------------------------------------------------------------------
//	Ecran de titre (beast-falcon src/attract.i, attract mode de l'original loc_2a4b8) : la plaine qui defile comme une
//	marche a droite, sans heros ni premier plan (ni arbres, ni puits : lignes en mode B, defilement materiel), le mur,
//	le grand arbre de l'attract mode ($33ae8 : de droite a gauche, pause hors de l'ecran), sur la musique de la plaine
//	(morceau 1). En haut, un bandeau fixe (lignes 0 a TITRE_BANDE - 1) : le ciel fige, la lune, le gros dirigeable
//	(fixe, a gauche : TITRE_GROS_X), le logo BEAST. Palette du bandeau : places 0-7 du ciel (la place 8, 778,
//	fusionnee avec 777), 8-10 les bleus du gros dirigeable, 11-15 les couleurs 3-7 du logo (ses couleurs 1 et 2, 60
//	pixels sur ~8900, prennent le gris aaa du ciel et la plus proche des autres). Sous le bandeau, les places 9-11 : les
//	couleurs du grand arbre. Le menu (difficulte : Normal, Easy, Story = energie + 0, 10, 30 ; gauche / droite ou
//	touches 1-3) et la version sont des objets dessines a chaque image sur les montagnes. Bouton (ou Espace) : fondu
//	de la musique, puis la partie. Echap (relachee depuis l'arrivee) : retour au bureau. (Pas de mode graphique.)

#include "titre.h"

#if !TITRE2P
static u8 *titre_logo;							// TITREL.BIN (make_ecrans.py)
static u8 *titre_bande;							// bandeau fixe : TITRE_BANDE lignes de 160 octets
static u8 *titre_fondh;							// (1 Mo) lignes 0 a FOND_Y0 - 1 du fond (FONDH1M.BIN)
static u16 *pal_origine;						// palette des lignes 0-174 : d'origine
static u16 pal_bandeau0[16 * BANDEAU];			// (1 Mo) lignes du bandeau de la palette d'origine (le reste : celle du jeu)
#endif
static u16 *pal_jeu;							// palette des lignes 0-174 en jeu
static u8 *bandeau_jeu[NB_TAMPONS];
#ifndef DIFFICULTE
#define DIFFICULTE 0							// (-DDIFFICULTE=n : au lancement, 0 Normal, 1 Easy, 2 Story ; variantes sans titre)
#endif
static s16 difficulte = DIFFICULTE;
static s16 titre_bouton;						// 0, ou ticks restants du fondu de la musique
static bool titre_echap;						// Echap relachee depuis l'arrivee sur l'ecran de titre
static u8 titre_joy;							// commandes au tick precedent
static bool titre_mur_foret;					// (le mur est toujours visible sur l'ecran de titre)
static const s32 TITRE_CAM0 = 2 * PL_BASE_DEPART, TITRE_CAM_FIN = 2 * (ZONE4_DEBUT - 400);	// (avant la zone 4)
static s32 titre_retour;						// recul de la camera en fin de parcours : multiple de la periode du decor

// periode (en base) du decor sous le bandeau : le decalage d'une bande, (base num + P) / den mod 320, revient
// apres 320 den / pgcd(num, 320 den) ; le mur ((base 7 + 45) mod 320) apres 320 ; ppcm de tout
static s32 pgcd(s32 a, s32 b) { while (b) { s32 t = a % b; a = b; b = t; } return a; }
static void titre_periode()
{
	s32 per = 320 / pgcd(PL_MUR_NUM, 320);
	for (s16 y = TITRE_BANDE; y < H; y++)
	{
		const u16 *p = &phases[3 * y];
		s32 t = 320L * p[2] / pgcd(p[0], 320L * p[2]);
		per = per / pgcd(per, t) * t;
	}
	s32 n = (TITRE_CAM_FIN - TITRE_CAM0) / (2 * per);
	titre_retour = 2 * per * (n > 0 ? n : 1);
}
static const char *const diff_noms[3] = { "NORMAL", "EASY", "STORY" };
static const s16 diff_bonus[3] = { 0, 10, 30 };
// grand arbre (attract.i : AT_ARBRE_*, HSTART / 2 = $37b69, pause $37b6a) : x ecran = 2 h - 128 ; depart et pause a
// h = $e0 (l'original : $d8 et $dc, x = 304 et 312, caches par la fenetre de 288 px de l'Amiga ; le STE montre 320 px)
static const s16 ARBRE_H0 = 0xe0, ARBRE_P0 = 400, ARBRE_HP = 0xe0, ARBRE_P = 125;
static s16 arbre_h, arbre_p;
#if !TITRE2P
static u8 arbre_e[OB_ENTREE], menu_e[2][OB_ENTREE];	// entrees d'objet (format de make_objets.py) ; menu : texte, version
static const u8 *arbre_base;
static s16 arbre_y;
static const u16 *arbre_coul;					// 3 couleurs (places 9-11 sous le bandeau)
#endif
static const s16 MENU_PLACE = TITRE2P ? 4 : 12;				// texte du menu sous le bandeau : place libre (pas de premier plan), gris
static const u16 MENU_GRIS = 0xccc;				//  999 comme beast-falcon (mot STE : bit de poids faible en bit 3)
#if !TITRE2P
// lune (beast-falcon dessiner_ciel) : fixe, dans le bandeau, derriere les nuages (sur le bleu du ciel seulement) et le
// logo ; couleurs : les places 1-8 les plus proches sur chaque ligne ; dessinee une fois. (Dirigeables : pas pour
// l'instant : les redessiner dans le bandeau a chaque pas coutait trop, docs/ecrans-ste.md.)
struct ciel_obj_t { s16 w, h, x, y, ng; u16 *lignes; };	// lignes : h x ng x 5 mots (masque, 4 plans)
#ifndef TITRE_GROS_X
#define TITRE_GROS_X 0							// gros dirigeable fixe, a gauche (x ; -1 : pas de dirigeable)
#endif
static ciel_obj_t lune, gros;
// place 8 (778, quasi 777) libre pour le gros dirigeable : seulement sur ses lignes, d'un bloc (ligne par ligne, selon
// la couleur dominante, elle changeait sur des lignes consecutives : entrees de liste trop proches, image decalee)
static inline bool place8_libre(s16 y) { return y >= gros.y && y < gros.y + gros.h; }
static u8 bleu[TITRE_BANDE];					// place du bleu du ciel de chaque ligne du bandeau
#endif

static const s16 MENU_W = 20, MENU_H = 9;		// (largeur maximale en groupes)
#if !TITRE2P
static u8 *menu_obj[2];
#endif
static u8 (*menu_pix)[16 * MENU_W];				// (1 Mo) brouillon du texte du menu (titre_menu)
static s16 menu_y, menu_x[2];

#if !TITRE2P
static inline u16 tl_mot(s16 k) { return *(const u16 *)(titre_logo + 2 * k); }
#endif

#if !TITRE2P
static void entree_objet(u8 *e8, s16 w, s16 h, u32 o_masque, u32 o_plans)
{
	u16 *e = (u16 *)e8;
	e[0] = (u16)w;
	e[1] = (u16)h;
	*(u32 *)&e[2] = o_masque;
	for (s16 z = 0; z < 4; z++)					// (memes couleurs dans toutes les zones)
		*(u32 *)&e[4 + 2 * z] = o_plans;
	e[12] = e[13] = 0;							// (pas de recadrage : dx, dy)
}
#endif

static bool titre_pret;							// (1 Mo) deja lu au lancement, sous le tableau de l'intro (AGT_EntryPoint)
#if TITRE2P
#include "titre2p.inl"
#else
static bool charger_titre()
{
	long t;
	DISQUE_VOULU(1);
	region_pos = region_deb;					//  celle d'origine = celle du jeu sauf les lignes du bandeau)
	zone_objets = -1;							// (images de zone a relire en sortant : titre_sortir)
	titre_logo = lire_fichier("TITREL.BIN", &t);
	titre_bande = (u8 *)alloc((long)TITRE_BANDE * BANDEAU_LIGNE + 2);
	titre_fondh = lire_fichier("FONDH1M.BIN", &t);	//  sont sous le bandeau du jeu, mais visibles ici : titre_bandeau)
	if (!titre_fondh)
		titre_bande = 0;
	menu_obj[0] = (u8 *)alloc((long)MENU_H * (MENU_W + 2) * 10);
	menu_obj[1] = (u8 *)alloc((long)MENU_H * (MENU_W + 2) * 10);
	pal_origine = (u16 *)alloc(2L * 16 * AP_H);
	pal_jeu = (u16 *)alloc(2L * 16 * AP_H);
	menu_pix = (u8 (*)[16 * MENU_W])alloc((long)MENU_H * 16 * MENU_W);
	if (!menu_pix)
		pal_jeu = 0;
	if (!titre_logo || !titre_bande || !menu_obj[0] || !menu_obj[1] || !pal_origine || !pal_jeu)
	{
		region_pos = 0;
		return false;
	}
	for (s16 k = 0; k < 16 * AP_H; k++)
		pal_jeu[k] = pal_origine[k] = pal[k];
	for (s16 k = 0; k < 16 * BANDEAU; k++)
		pal_origine[k] = pal_bandeau0[k];
	// apres le logo (en-tete, palettes, ng x h x 5 mots) : le grand arbre
	s16 ng = (s16)tl_mot(0), h = (s16)tl_mot(1);
	u32 o = 10 + 16L * TITRE_BANDE + 10L * ng * h;
	const u16 *a = (const u16 *)(titre_logo + o);
	s16 w = (s16)a[0], ha = (s16)a[1];
	arbre_y = (s16)a[2];
	arbre_coul = a + 3;
	o += 12;
	entree_objet(arbre_e, w, ha, o, o + 2L * ha * (w + 2));
	arbre_base = titre_logo;
	menu_y = (s16)tl_mot(4);
	titre_periode();
	// apres l'arbre (en-tete 6 mots, masque et plans) : lune et dirigeables
	o += (long)ha * (w + 2) * 2 + (long)ha * w * 8;	// (masque : w + 2 groupes par ligne ; plans : w)
	const u16 *c = (const u16 *)(titre_logo + o) + 1;
	{											// (lignes du dirigeable d'abord : place8_libre, couleurs de la lune)
		const u16 *g = c + 4 + (long)c[0] * c[1];
		gros.y = (s16)g[3];
		gros.h = (s16)g[1];
	}
	for (s16 k = 0; k < 2; k++)
	{
		ciel_obj_t &co = k ? gros : lune;
		co.w = (s16)c[0];
		co.h = (s16)c[1];
		co.x = (s16)c[2];
		co.y = (s16)c[3];
		co.ng = (s16)((co.w + 15) / 16 + 1);
		c += 4;
		co.lignes = (u16 *)alloc(10L * co.h * co.ng);
		if (!co.lignes)
		{
			region_pos = 0;
			return false;
		}
		u16 *d = co.lignes;
		for (s16 r = 0; r < co.h; r++)
		{
			u16 pl[11];								// couleur la plus proche parmi les places 1-10 de la ligne du bandeau
			for (s16 kk = 1; kk <= 7; kk++)			//  (1-7 : le ciel ; 8-10 : les bleus du dirigeable)
				pl[kk] = pal_origine[16 * (co.y + r) + kk];
			for (s16 kk = 8; kk <= 10; kk++)
				pl[kk] = *(const u16 *)(titre_logo + 10 + 16L * (co.y + r) + 2 * (kk - 8));
			if (!place8_libre((s16)(co.y + r)))
				pl[8] = pal_origine[16 * (co.y + r) + 8];
			for (s16 g = 0; g < co.ng; g++, d += 5)
			{
				d[0] = d[1] = d[2] = d[3] = d[4] = 0;
				for (s16 i = 0; i < 16; i++)
				{
					s16 xx = (s16)(16 * g + i);
					if (xx >= co.w || !(c[xx] & 0x8000))
						continue;
					u16 v = c[xx];
					s16 r0 = (s16)((v >> 8) & 15), g0 = (s16)((v >> 4) & 15), b0 = (s16)(v & 15), best = 1;
					long db = 1L << 30;
					for (s16 kk = 1; kk <= 10; kk++)
					{
						if (niv((u16)((pl[kk] >> 8) & 15)) == 6 && niv((u16)((pl[kk] >> 4) & 15)) == 7
							&& niv((u16)(pl[kk] & 15)) == 8)	// (pas le bleu du ciel : l'objet y disparaitrait)
							continue;
						s16 dr = (s16)(niv((u16)((pl[kk] >> 8) & 15)) - r0), dg = (s16)(niv((u16)((pl[kk] >> 4) & 15)) - g0),
							dbb = (s16)(niv((u16)(pl[kk] & 15)) - b0);
						long dd = 3L * dr * dr + 4L * dg * dg + 2L * dbb * dbb;
						if (dd < db)
						{
							db = dd;
							best = kk;
						}
					}
					u16 bit = (u16)(0x8000 >> i);
					d[0] |= bit;
					for (s16 pp = 0; pp < 4; pp++)
						if ((best >> pp) & 1)
							d[1 + pp] |= bit;
				}
			}
			c += co.w;
		}
	}
	region_pos = 0;
	return true;
}

// groupe de l'objet (ligne r) pour le groupe g de l'ecran, l'objet a x : masque et plans decales (5 mots)
static inline void ciel_groupe(const ciel_obj_t &co, s16 r, s16 x, s16 g, u16 *out)
{
	s16 rel = (s16)(g - (x >> 4)), sh = (s16)(x & 15);
	const u16 *l = co.lignes + 5L * co.ng * r;
	for (s16 k = 0; k < 5; k++)
	{
		u16 cur = rel >= 0 && rel < co.ng ? l[5 * rel + k] : 0;
		u16 prev = rel >= 1 && rel - 1 < co.ng ? l[5 * (rel - 1) + k] : 0;
		out[k] = sh ? (u16)((cur >> sh) | (prev << (16 - sh))) : cur;
	}
}

// objet derriere les nuages (sur le bleu du ciel seulement) dans les plans p (groupe g, ligne y)
static inline void ciel_poser(const ciel_obj_t &co, s16 x, s16 y, s16 g, u16 *p)
{
	s16 r = (s16)(y - co.y);
	if (r < 0 || r >= co.h || g < (x >> 4) || g > (x >> 4) + co.ng)
		return;
	u16 o[5];
	ciel_groupe(co, r, x, g, o);
	if (!o[0])
		return;
	u16 ciel = 0xffff;
	for (s16 pp = 0; pp < 4; pp++)
		ciel &= (bleu[y] >> pp) & 1 ? p[pp] : (u16)~p[pp];
	u16 m = o[0] & ciel;
	for (s16 pp = 0; pp < 4; pp++)
		p[pp] = (u16)((p[pp] & ~m) | (o[1 + pp] & m));
}

#endif

// menu (texte bord de noir, police 5 x 7) -> deux objets a la largeur des textes (lignes de w + 2 groupes, le premier
// vide), places comme sur beast-falcon : le selecteur au centre (ligne menu_y, sur les montagnes), la version a droite
// 10 lignes plus bas (beast-falcon : en bas a droite, sur l'herbe, ou les objets ne vont pas ici)
static void titre_menu()
{
	char tx[40], *q = ec_copie(tx, "DIFFICULTY  < ");
	q = ec_copie(q, diff_noms[difficulte]);
	ec_copie(q, " >");
	const char *textes[2] = { tx, VERSION_STE };
	s16 xs[2] = { (s16)((320 - 6 * ec_longueur(tx)) / 2), (s16)(316 - 6 * ec_longueur(VERSION_STE)) };
	const u8 coul[2] = { MENU_PLACE, MENU_PLACE };
	for (s16 i = 0; i < 2; i++)
	{
		u8 (*pix)[16 * MENU_W] = menu_pix;		// (1 Mo : dans la region des images de zone, charger_titre)
		s16 lpx = (s16)(6 * ec_longueur(textes[i]) + 1), w = (s16)((lpx + 15) / 16);
		for (s16 y = 0; y < MENU_H; y++)
			for (s16 x = 0; x < 16 * w; x++)
				pix[y][x] = 0xff;				// transparent
		for (s16 passe = 0; passe < 2; passe++)	// bordure noire, puis les lettres
		{
			s16 x = 1;
			for (const char *c = textes[i]; *c; c++, x += 6)
			{
				u8 ch = (u8)*c;
				if (ch < 32 || ch > 95)
					ch = ' ';
				const u8 *g = police5x7[ch - 32];
				for (s16 r = 0; r < 7; r++)
					for (s16 k = 0; k < 5; k++)
						if (g[r] & (0x10 >> k))
						{
							if (passe)
								pix[1 + r][x + k] = coul[i];
							else
								for (s16 dy = 0; dy <= 2; dy++)
									for (s16 dx = -1; dx <= 1; dx++)
										pix[r + dy][x + k + dx] = 0;
						}
			}
		}
#if TITRE2P
		t2_menu_texte(i, pix, w);
#else
		u16 *m = (u16 *)menu_obj[i], *pl = m + MENU_H * (w + 2);
		for (s16 y = 0; y < MENU_H; y++)
			for (s16 g = 0; g < w + 2; g++)
			{
				u16 mm = 0, p4[4] = { 0, 0, 0, 0 };
				if (g > 0 && g <= w)
					for (s16 k = 0; k < 16; k++)
					{
						u8 c = pix[y][16 * (g - 1) + k];
						if (c == 0xff)
							continue;
						u16 bit = (u16)(0x8000 >> k);
						mm |= bit;
						for (s16 pp = 0; pp < 4; pp++)
							if ((c >> pp) & 1)
								p4[pp] |= bit;
					}
				*m++ = mm;
				if (g > 0 && g <= w)			// (plans : les w groupes de l'image seulement)
					for (s16 pp = 0; pp < 4; pp++)
						*pl++ = p4[pp];
			}
		entree_objet(menu_e[i], w, MENU_H, 0, 2L * MENU_H * (w + 2));
#endif
		menu_x[i] = (s16)(xs[i] - 1);
	}
}

#if !TITRE2P
// le ciel (fond0, decalage 0), la lune et le logo dans le bandeau fixe ; bleu du ciel de chaque ligne : sa couleur la
// plus frequente
static void titre_bandeau()
{
	for (s16 y = 0; y < TITRE_BANDE; y++)
	{
		const u32 *s = (const u32 *)(fond0 + (long)FOND0_LIGNE * y);
		if (y < FOND_Y0)
			s = (const u32 *)(titre_fondh + (long)FOND0_LIGNE * y);
		u32 *d = (u32 *)(titre_bande + (long)BANDEAU_LIGNE * y);
		for (s16 k = 0; k < BANDEAU_LIGNE / 4; k++)
			d[k] = s[k];
		u16 nb[16] = { 0 };
		const u16 *w = (const u16 *)d;
		for (s16 g = 0; g < 20; g++, w += 4)
			for (s16 i = 0; i < 16; i += 2)		// (un pixel sur deux suffit)
			{
				u16 bit = (u16)(0x8000 >> i);
				s16 c = (s16)(((w[0] & bit) ? 1 : 0) | ((w[1] & bit) ? 2 : 0) | ((w[2] & bit) ? 4 : 0) | ((w[3] & bit) ? 8 : 0));
				nb[c]++;
			}
		s16 m = 0;
		for (s16 c = 1; c < 16; c++)
			if (nb[c] > nb[m])
				m = c;
		bleu[y] = (u8)m;
		if (place8_libre(y))					// place 8 (778) -> 6 (777) sur les lignes du gros dirigeable
		{
			u16 *dw = (u16 *)d;
			for (s16 g = 0; g < 20; g++, dw += 4)
			{
				u16 m8 = (u16)(dw[3] & ~dw[2] & ~dw[1] & ~dw[0]);
				dw[3] &= (u16)~m8;
				dw[2] |= m8;
				dw[1] |= m8;
			}
		}
	}
	for (s16 y = lune.y; y < lune.y + lune.h; y++)
	{
		u16 *d = (u16 *)(titre_bande + (long)BANDEAU_LIGNE * y);
		for (s16 g = (s16)(lune.x >> 4); g <= (lune.x >> 4) + lune.ng && g < 20; g++)
			ciel_poser(lune, lune.x, y, g, d + 4 * g);
	}
#if TITRE_GROS_X >= 0
	for (s16 y = gros.y; y < gros.y + gros.h; y++)	// gros dirigeable fixe
	{
		u16 *d = (u16 *)(titre_bande + (long)BANDEAU_LIGNE * y);
		for (s16 g = (s16)(TITRE_GROS_X >> 4); g <= (TITRE_GROS_X >> 4) + gros.ng && g < 20; g++)
			ciel_poser(gros, TITRE_GROS_X, y, g, d + 4 * g);
	}
#endif
	s16 ng = (s16)tl_mot(0), h = (s16)tl_mot(1), x = (s16)tl_mot(2), y0 = (s16)tl_mot(3);
	const u16 *s = (const u16 *)(titre_logo + 10 + 16L * TITRE_BANDE);
	for (s16 y = 0; y < h; y++)
	{
		u16 *d = (u16 *)(titre_bande + (long)BANDEAU_LIGNE * (y0 + y) + (x >> 1));
		for (s16 g = 0; g < ng; g++, s += 5, d += 4)
		{
			u16 mm = (u16)~s[0];
			for (s16 p = 0; p < 4; p++)
				d[p] = (u16)((d[p] & mm) | s[1 + p]);
		}
	}
}

// objets de l'ecran de titre (dessiner_objets) : le grand arbre (derriere le bandeau : coupe a sa fin), le menu
static void titre_dessiner()
{
	s16 x = (s16)(2 * arbre_h - 128);
#ifdef TITRE_SANS_ARBRE
	x = 320;
#endif
	if (x > -128 && x < 320)
		objet_e(arbre_e, arbre_base, x, arbre_y);
	for (s16 i = 0; i < 2; i++)
		objet_e(menu_e[i], menu_obj[i], menu_x[i], (s16)(menu_y - 1 + 10 * i));
}

// palette des lignes 0-174 : celle d'origine ; dans le bandeau, places 8-15 de TITREL.BIN (bleus du dirigeable,
// couleurs du logo : fixes, pas d'entree de liste en plus) ; dessous, places 9-11 : le grand arbre, place 12 : le texte
// du menu
static void titre_palette()
{
	u16 *pw = (u16 *)pal;
	for (s16 k = 0; k < 16 * AP_H; k++)
		pw[k] = pal_origine[k];
	const u16 *lp = (const u16 *)(titre_logo + 10);	// places 8-15 de chaque ligne du bandeau : les bleus du
	for (s16 y = 0; y < TITRE_BANDE; y++)				//  dirigeable, les couleurs du logo (place 8 : seulement
		for (s16 k = place8_libre(y) ? 0 : 1; k < 8; k++)	//  si elle est libre)
			pw[16 * y + 8 + k] = lp[8 * y + k];
	for (s16 y = TITRE_BANDE; y < AP_H; y++)
	{
		for (s16 k = 0; k < 7; k++)
			pw[16 * y + 9 + k] = arbre_coul[k < 3 ? k : 0];
		pw[16 * y + MENU_PLACE] = MENU_GRIS;	// (meme couleur sur toutes les lignes : pas d'entree de liste en plus)
	}
	for (s16 k = 0; k < 16; k++)
		pal0_titre[k] = pw[k];
	preparer_palette();
}
#endif

static void jeu_palette()
{
	u16 *pw = (u16 *)pal;
	for (s16 k = 0; k < 16 * AP_H; k++)
		pw[k] = pal_jeu[k];
	preparer_palette();
}

static void mur_toujours(bool v)				// mur visible meme en foret (ecran de titre : pas d'arbres)
{
	if (mur_foret == v)
		return;
	mur_foret = v;
	mur_bascule = true;
	plan_mur_w0 = -1000;
#if MUR2P
	for (s16 b = 0; b < NB_TAMPONS; b++)		// (les trous changent : plans 2-3 du mur a reecrire)
		mur2_prec[b] = -1000;
#endif
}

static void titre_entrer()
{
	finale_quitter();							// (zone 10 : la plaine de la zone 0 relue)
	bool deja = en_titre;						// (Echap sur l'ecran du marais : deja au titre, titre_sortir pas appele)
	if (!titre_pret)
		charger_titre();						// (1 Mo : dans la region des images de zone)
	else										// (lu au lancement, avant plaine_activer, qui ecrit la palette du bandeau
		for (s16 k = 0; k < 16 * AP_H; k++)		//  du jeu dans pal : pal_jeu comme charger_titre l'aurait copiee ici)
			pal_jeu[k] = pal[k];
	titre_pret = false;
	ticks_jeu = 0;
	en_titre = true;
#if TITRE2P
	bandeau_h = t2->lh;							// (lignes t2->lh a TITRE_BANDE - 1 : mode B, le ciel d'origine)
	t2_ciel_h = TITRE_BANDE;
	t2_ciel_base = (u16)(TITRE_CAM0 / 2 % t2_per);
#else
	bandeau_h = TITRE_BANDE;
	for (s16 b = 0; b < NB_TAMPONS; b++)
		bandeau[b] = titre_bande;
#endif
	titre_ciel = AP_H;
	titre_bandeau();
	titre_menu();
	titre_palette();
	if (!deja)									// (sinon l'etat force du titre etait garde : mur visible en foret ensuite)
		titre_mur_foret = mur_foret;
	mur_toujours(true);
	plans_deja = false;
	structure_ver++;
	depart_plaine(TITRE_CAM0, false);			// (etat du jeu remis : rien ne bouge que le decor)
	arbre_h = ARBRE_H0;
	arbre_p = ARBRE_P0;
	musique = -1;
	son_musique(1);								// musique de l'attract mode (sub_1ea5c)
	titre_bouton = 0;
	titre_echap = false;
	clavier_perdu = 0xff;						// (etat des joysticks redemande a chaque ecran de titre)
	titre_joy = 0xff;							// (directions deja tenues : pas de bascule)
}

// titre -> partie : l'ecran du marais (la plaine est deja en memoire ; true : la partie, false : Echap) ; (1 Mo) les images de la zone 0, a la place de
// celles du titre, lues pendant l'ecran (apres : ~8 s de noir sur disquette ; Echap : titre_entrer relit le titre)
static bool partie_ecran()
{
	charg_debut("CHMARAIS.BIN", fond0b_bloc);
	for (s16 k = 0; k < 16 * AP_H; k++)			// (pal_jeu est dans la region, que les images vont recouvrir :
		((u16 *)pal)[k] = pal_jeu[k];			//  copiee d'abord ; titre_sortir : preparer_palette)
	pal_jeu = 0;
	s16 z = zone;
	en_titre = false;
	zone = 0;
	objets_zone_suivre();
	zone = z;
	en_titre = true;
	return charg_fin();
}

static void titre_sortir()
{
	en_titre = false;
	bandeau_h = BANDEAU;
	titre_ciel = 0;
#if TITRE2P
	t2_ciel_h = 0;
#endif
	for (s16 b = 0; b < NB_TAMPONS; b++)
		bandeau[b] = bandeau_jeu[b];
	if (pal_jeu)
		jeu_palette();
	else										// (1 Mo : pal_jeu deja copiee pendant l'ecran du marais, partie_ecran)
		preparer_palette();
	mur_toujours(titre_mur_foret);
	plans_deja = false;
	structure_ver++;
	energie_bonus = diff_bonus[difficulte];
	souterrain_nouvelle_partie(energie_bonus);	// (etat des souterrains : objets pris, levier... de zero)
	depart_plaine(CAMERA, CAMERA == 2 * PL_BASE_DEPART);
	ticks_jeu = 0;
	objets_zone_suivre();						// (1 Mo : les images de la zone 0 relues dans la region, a la place du titre)
}

// un tick de l'ecran de titre : 0 rien, 1 la partie commence, 2 retour au bureau
static s16 titre_tick(u8 j)
{
	ticks_jeu++;
	cam += 2;									// le fond : un pas de marche a droite (sub_2f840)
	if (cam >= TITRE_CAM_FIN)					// (avant la zone 4 : retour d'un multiple de la periode du decor
		cam -= titre_retour;					//  visible : pas de saut)
#if TITRE2P
	t2_tick();
#endif
	if (arbre_p)								// grand arbre ($33ae8)
		arbre_p--;
	else
	{
		if (arbre_h == ARBRE_HP)
			arbre_p = ARBRE_P;
		arbre_h = (s16)((arbre_h - 1) & 0xff);
	}
	if (titre_bouton)							// fondu de la musique ($554), jusqu'a sa fin ($af0)
		return son_fini || --titre_bouton == 0 ? 1 : 0;
#ifdef ECHAP_AUTO
	if (ticks_jeu == ECHAP_AUTO)				// (test : Echap au tick ECHAP_AUTO de l'ecran de titre)
		return 2;
#endif
	if (!key_states[1])
		titre_echap = true;
	else if (titre_echap)
		return 2;
	u8 nouveau = (u8)(j & ~titre_joy);
	titre_joy = j;
#ifdef TITRE_AUTO
	if (ticks_jeu % 100000 == TITRE_AUTO)		// (test : bouton au tick TITRE_AUTO de l'ecran de titre)
		nouveau |= J_FEU;
#endif
	s16 d = difficulte;
	if (nouveau & J_GAUCHE)
		d = d ? d - 1 : 2;
	if (nouveau & J_DROITE)
		d = d < 2 ? d + 1 : 0;
	static const u8 chiffres[3][2] = { { 0x6d, 0x02 }, { 0x6e, 0x03 }, { 0x6f, 0x04 } };	// pave, rangee : 1-3
	for (s16 k = 0; k < 3; k++)
		if (key_states[chiffres[k][0]] || key_states[chiffres[k][1]] || (pad_touches & (2 << k)))	// (joypad : 1-3,
			d = k;																			//  pad_touches de commandes())
	if (d != difficulte)
	{
		difficulte = d;
		titre_menu();
	}
	if (nouveau & J_FEU)
	{
		son_fondu();
		titre_bouton = INTRO_FONDU_MAXI;
	}
	return 0;
}
