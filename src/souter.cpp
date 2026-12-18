//======================================================================================================================
//	Prototype des souterrains (STE, AGT) : voir docs/souterrains-ste.md
//
//	Lignes 0-15 : bandeau fixe (noir ; plus tard l'energie). Lignes 16-199 : 184 lignes du souterrain, un "ruban" en
//	2D qui defile en materiel avec le premier plan : lignes de 21 groupes de 16 px qui se suivent, la ligne y du monde
//	a la position y mod R d'un anneau de R lignes (groupe w a ruban + 168 (y mod R) + 8 w : deux groupes visibles en
//	meme temps n'ont jamais la meme adresse). Quand la fenetre passe la fin de l'anneau, la liste du Timer B
//	(src/liste.s) change l'adresse video en cours de trame. Les 2 premieres lignes de l'anneau sont recopiees apres
//	sa fin : le changement peut etre retarde de 1 ou 2 lignes s'il tombe trop pres d'un changement de couleurs
//	(entrees espacees de 2 lignes au moins).
//	A chaque image : groupes pleins qui entrent dans la fenetre de ce tampon (pleins), puis le fond est recompose dans
//	les groupes vides (copie) et melanges (masque) par les tuiles compilees (src/compo_sout.s, tools-py/make_souter.py).
//	Fond : 16 versions decalees ; il defile a mi-vitesse (colonne du fond = (x + camera / 2) mod 320), jamais en y.
//
//	Commandes : fleches (gauche/droite : 2 px par tick, haut/bas : 1 ligne par tick), Echap.
//	Variantes : -DCAMERA=n -DY0=n (depart : x et y du monde du coin haut gauche), -DAUTOTEST=1 (droite et bas, demi-
//	tour aux bords ; 3 : bas seulement ; 9 : immobile ; BENCH sans AUTOTEST : droite), -DBENCH=n (mesure : n images de 2 ticks sans attente),
//	-DFIGE=n (un tick par image, l'image n reste affichee : comparaison au rendu de reference, make_souter.py --ref).
//======================================================================================================================

#include <mint/sysbind.h>
#include <stdio.h>
#include <string.h>

#include "agtsys/common_cpp.h"
#include "agtsys/ealloc.h"
#include "agtsys/system.h"
#include "agtsys/shifter.h"
#include "agtsys/input.h"
#include "agtsys/spritesheet.h"
#include "agtsys/slabsheet.h"
#include "agtsys/entity.h"

#include "souter.h"
#include "chateau.h"						// (constantes du chateau : make_souter.py --chateau)
#if TOUR || TOUR_SAUTS
#include "souter_tour.h"
#endif

#ifdef SOUTER_MODULE								// (jeu complet : le programme, la machine et la pile sont ceux du jeu)
extern machine machinestate;
#else
machine machinestate;

S_SUPER_SSP(AGT_CONFIG_STACK);

AGT_MAIN;
#endif

#ifndef SON										// son des souterrains (banque SONPUITS : morceaux 1-4, bruitages ; docs/son-ste.md) :
#define SON LOGIQUE								//  avec la logique de l'arbre, sauf -DSON=0
#endif
#ifndef SON_FREQ
#define SON_FREQ 0								// 0 = 6258 Hz (choix du proprietaire pour la plaine), 1 = 12517 Hz
#endif
#ifndef SON_AVANCE
#define SON_AVANCE 100							// son mixe d'avance dans les temps morts (ms ; comme le 4 Mo : docs/son-ste.md)
#endif
#ifndef COMPTEUR_ANIME
#define COMPTEUR_ANIME 0						// bandeau : 1 = coeur anime (redessine a chaque image du coeur) ; 0 = fixe,
#endif											//  comme la plaine (le bandeau n'est redessine qu'au changement d'energie)
#ifndef COMPTEUR_IMAGE
#define COMPTEUR_IMAGE 4						// image du coeur fixe (celle de la plaine : choix du proprietaire)
#endif
#ifndef ZONE_DEPART								// (camera libre : jeu de tuiles du depart, 2 = souterrain du puits)
#define ZONE_DEPART 1
#endif
#ifndef CAMERA
#define CAMERA 448
#endif
#ifndef Y0
#define Y0 0
#endif
#ifndef AUTOTEST
#define AUTOTEST 0
#endif
#ifndef BENCH
#define BENCH 0
#endif
#ifndef FIGE
#define FIGE 0
#endif
#ifdef JET_DEPART								// (test : le jetpack)
#define FICHIER "JETPACK.BIN"
#endif
#ifdef CHATEAU_DEPART							// (test : le chateau ; CH_LUMIERE : torche prise)
#define FICHIER "CHATEAU.BIN"
#ifndef CH_LUMIERE
#define CH_LUMIERE 0
#endif
#endif
#ifndef FICHIER									// donnees : SOUTERR6.BIN (trous de 6 px au plus remplis), SOUTER.BIN (exact),
#define FICHIER "SOUTERR6.BIN"					//  SOUTER6.BIN (figes : scintillent, triple tampon)
#endif
#ifndef TOUR_SAUTS
#define TOUR_SAUTS 0
#endif
#ifndef TOUR										// mesure de la composition seule sur TOUR_N fenetres (souter_tour.h)
#define TOUR 0
#endif
#ifndef DIFFICULTE								// difficulte (comme l'ecran de titre : 0 Normal, 1 Easy, 2 Story = energie
#if AUTOTEST || BENCH || FIGE || defined(TRACE)	//  + 0, 10, 30) ; Story pour les essais au joystick, Normal pour les
#define DIFFICULTE 0							//  variantes de test (comparees a beast-falcon)
#else
#define DIFFICULTE 2
#endif
#endif
#ifndef LOGIQUE									// 1 : logique de l'arbre (src/arbre.inl) ; 0 : camera libre (mesures, verifications)
#if (AUTOTEST && AUTOTEST < 7) || BENCH || (FIGE && AUTOTEST < 7) || TOUR
#define LOGIQUE 0
#else
#define LOGIQUE 1
#endif
#endif
#ifdef FC_LENT
#error "1 Mo : pas de code compile, FC_LENT (tout recomposer par lui) impossible"
#endif
#ifndef FOND_COLLE								//  sans mode B : le fond repete de chaque tampon prendrait 177 Ko)
#define FOND_COLLE 2
#endif
#ifndef MODE_B
#define MODE_B 0
#endif
#ifndef FOND_COLLE								// 1 : essai de la version 1 Mo (docs/version-1mo.md) : fond colle au decor (il
#define FOND_COLLE 0							//  defile avec les murs, dans les deux sens : une seule version decalee ;
#endif											//  lignes deja justes gardees tant que la fenetre reste sur le meme groupe ;
												//  2 : idem, le fond se repete en miroir vertical : pas de couture)
#if FOND_COLLE == 2
#define FOND_PERIODE (2 * FH)					// (lignes du motif vertical)
#else
#define FOND_PERIODE FH
#endif
#ifndef MODE_B									// 1 : les lignes sans tuile montrent le fond (rien a composer) ; 0 : toutes en A
#define MODE_B 1
#endif
#ifndef COMPO_FOIS								// mesure : composition faite 0, 1 ou 2 fois par image
#define COMPO_FOIS 1
#endif

static const int H = 200;
static const int FH = SO_FH;					// lignes du souterrain (16-199)
static const int Y_DECOR = SO_BANDEAU;			// premiere ligne du souterrain a l'ecran
static const int NG = 21;
static const int RUBAN_LIGNE = NG * 8;
static const int R = 9 * 25;					// lignes de l'anneau : 9 rangees (une rangee n'est jamais coupee)
static s16 so_cols = SO_COLS;					// colonnes de la carte du fichier (bloc CARTE : jetpack 672, sinon 91)
static inline s32 ruban_taille() { return RUBAN_LIGNE * (s32)(R + 2) + 8 * (s32)(so_cols * 2 + NG) + 256; }
static const int BANDEAU_LIGNE = 160;
static const int FOND_LIGNE = SO_NG_SRC * 8;	// fond : [version 16][ligne 184][groupe 40]
#define CAM_MAX (so_cols * 32 - 336)				// fenetre de 21 groupes dans la carte
static const int Y_MAX = SO_RANGEES * 25 - FH;
static s16 BANDES_Y[2] = { Y_DECOR + 75, Y_DECOR + 150 };	// couleurs du premier plan (copperlist $27620 ; zone 3 :
																//  limite des bandes 0-1 a la ligne 30 a un endroit)

// donnees (SOUTER.BIN, make_souter.py)
static u8 *dat;
static const u8 *ttypes, *fond;
static const u32 *tdata;
static const u16 *pal;							// [bande 3][16]
static u32 *ctab;								// [variante 3][tuile][ligne 25] adresses des entrees
static const u32 *lmask;						// [variante 3][tuile] : bit ly = ligne avec un pixel de tuile
static u32 *cdeb;								// [variante 3][tuile][26] : debut du code de chaque ligne, sortie
static u16 *cases;								// carte de travail : [colonne][rangee] tuile * 25, * 26, * 4
#ifdef SOUT2P									// essai 2 + 2 plans (docs/version-1mo.md) : le fond (4 couleurs) dans les plans 0-1,
// recopie a chaque image par le Blitter au decalage voulu, d'ou la vraie parallaxe avec une seule version du fond ; le
// reste dans les places dont les plans 2-3 ne sont pas nuls. s2p_pl : place du fichier -> place (S2P_PLACES de compacte.py)
static const u8 s2p_pl[16] = { 0, 5, 7, 11, 15, 6, 10, 14, 4, 1, 2, 3, 8, 12, 9, 13 };
#define PL(k) s2p_pl[k]
static const int S2P_LIGNE = 42 * 4;			// fond : [ligne 184][groupe 42] 2 plans (320 px, puis le debut repete)
static u8 *fond2;
#ifndef FB_RESERVE
#define FB_RESERVE 0							// (octets a garder libres apres les rubans du fond seul : tampons_allouer)
#endif
#ifndef FB_PARTOUT
#define FB_PARTOUT 0							// (essai : le ruban du fond seul aussi au chateau et au jetpack)
#endif
#ifndef JET_TIR_MUET
#define JET_TIR_MUET 1							// tirs du jetpack (zones 8-9) sans bruitage ($185), comme beast-ste (choix du
												//  proprietaire : le mixage coutait des images a l'heure ; 0 : avec)
#endif
#ifndef MODE_B2
#define MODE_B2 1								// 1 : lignes sans tuile montrees depuis le ruban du fond seul
#endif
static const int FB_LIGNES = 150, FB_MARGE = 60;	// ruban du fond seul : lignes 0-149 de la fenetre, 168 octets par
static s16 fen_qb;								//  ligne ; groupes de defilement ; colonne au pixel 0 de l'ecran
static const u8 *gtypes;						// [tuile 256][groupe 2] code, premiere ligne, derniere + 1, 0 (s2p_types)
#else
#define PL(k) (k)
#endif
// jeux de tuiles : 0 l'arbre (zone 1), 1 le souterrain du puits (zones 2-3 ; blocs CARTE2...) ; zone_tuiles(k) met
// les pointeurs ci-dessus sur le jeu k (tout est recompose)
struct zone_t { const u8 *carte, *ttypes; const u32 *tdata; u32 *ctab; const u32 *lmask; u32 *cdeb; u16 *cases; const u16 *rang; };
static const u16 *rang;							// (1 Mo) rang de chaque tuile dans tdata (lignes de 12 octets par groupe)
static zone_t zones[2];
static s16 zone_k;								// jeu en cours
static bool paquets;							// (1 Mo : paquets de zone, paquet_charger ; paquet en place)
static char paquet_nom[] = "SOUTZ0.BIN";
static u32 paquet_region, paquet_taille;		// (bloc CODE : decalage et taille de la region des paquets)
static s16 paquet_charge = -1;
static bool cles_invalides;						// (composer_fenetre : tuiles de la fenetre a relire)
static u16 decor_ver;							// change avec la carte (composer_fenetre : rubans plus a jour)

static const int NB_TAMPONS = 2;
#define PAR_TAMPON(x) { x, x }
static u8 *ruban[NB_TAMPONS];
static s16 prec_w[NB_TAMPONS] = PAR_TAMPON(-1000), prec_y[NB_TAMPONS] = PAR_TAMPON(-1000);
static u8 *bandeau[NB_TAMPONS];					// lignes 0-15 : le compteur d'energie (palette pal_bandeau)
static u16 pal_bandeau[NB_TAMPONS][16];			// ligne 0 : places 0-7 du compteur (make_souter.py), 8-15 fixes (fond, heros ;
												//  8 et 14 : couleurs de la creature active)
static u16 pal_b[NB_TAMPONS][3][16];			// palettes des 3 bandes de chaque image (couleurs 1-7 : a_bandes)
static u8 *fond_noir;							// le puits : fond noir (une version, marges comprises)
static u8 *fondb[NB_TAMPONS];					// mode B : fond (version 0) de chaque tampon, le heros y est dessine
static const u8 *img_dat;						// IMG : repertoire (w, h, plans, masque), puis les donnees

// heros (Blitter, src/objets.s) : passes dessinees dans ce tampon, a effacer avant de le recomposer
struct passe_t
{
	u8 *dst;									// premier mot dessine, premiere ligne
	s16 dpas, n;
	const u8 *src;								// plans : groupe du mot lu d'avance (FXSR), premiere ligne
	s16 spas, mots;
	const u8 *msk;								// masque : idem
	s16 mpas, skew;
	u16 *tampon;								// masque decale
	s16 coul;									// flash : couleur (sinon -1)
	s16 debut;									// 1 : le premier mot dessine est le mot 0 de l'objet
};
struct trace_t { u8 *dst; s16 pas, nlongs, n; u8 *sauve; };	// sauve = 0 : ligne B (remise depuis le fond)
static const int TRACES = 64, SAUVE_TAILLE = 20 * 1024;	//  la zone 2 15 216, gardien 12 880, hydre 12 120 ; -DSAUVE_MESURE :
#ifdef SOUTER_OVL								// (module charge a la demande : dans le tas, alloue a l'entree, souterrain)
static trace_t (*traces)[TRACES];
#else
static trace_t traces[NB_TAMPONS][TRACES];
#endif
static s16 nb_traces[NB_TAMPONS];
static u8 *sauve[NB_TAMPONS];						// (SAUVE_TAILLE chacun : alloues au depart)
static u16 *masque_tampon;						// masque decale d'une passe (objets.s : mots x lignes ; au plus 21 groupes x
												//  184 lignes, alloue au depart ; avant : 3 x 52, la taille du heros, que
												//  le gardien debordait)
static s16 heros_img;							// image du heros (rang dans SO_HEROS)
static const u8 *carte;
// tuiles animees : exemplaires de la carte (indice, tuile d'origine ; plus loin : tuiles_animees)
static const int ANIM_MAX = 12;
static s16 anim_n, anim_z[ANIM_MAX];
static s32 anim_i[ANIM_MAX];
static u8 anim_t[ANIM_MAX], anim_sale[ANIM_MAX];	// (sale : bit b = a redessiner dans le tampon b)

#ifndef SOUTER_OVL								// (module charge a la demande, version 1 Mo : par la table du jeu, souter_ovl.h)
extern "C"
{
	extern void *vbl_suite, *vbl_cmd;
	void son_init(u8 *image, const u8 *corrections, long nb, u8 *tampons, long frequence);
	void son_vbl();
	void son_attente();							// temps mort : un tick de son d'avance de plus (src/son.s)
	extern u16 son_avance_ms;
	void son_prep(u8 *fichier);
	void son_prep_arret();
	void son_musique(long n);
	void son_bruitage(long code);
	void son_fin();
	void son_fondu();
}
#endif
#if defined(SON_PREP_F) && SON						// (essai 1 Mo : mixeur prepare pour un morceau, notes choisies dans un budget
static u8 *son_prep_f;							//  de memoire, tools-py/make_sonprep.py --seul ; les autres au mixeur d'origine)
static void prep_suivre(s16 n)					// (avant son_musique(n))
{
	if (!son_prep_f)
		return;
	if (n == SON_PREP_M)
		son_prep(son_prep_f);
	else
		son_prep_arret();
}
#else
static inline void prep_suivre(s16) { }
#endif
// allocations : dans le jeu complet (SOUTER_MODULE), le tas a marque du jeu (mem_alloc : la plaine y est liberee
// sous terre) ; seul, Malloc
#ifdef SOUTER_MODULE
#include "souter_mod.h"
#ifdef SOUTER_OVL
#include "souter_ovl.h"
#endif
static void *alloc(s32 n) { return mem_alloc(n); }
static void *tas_point() { return mem_alloc(0); }	// (fichier.h : un fichier relu, ses allocations rendues)
static void tas_reprendre(void *p) { mem_rendre(p); }
#else
#ifdef MEM_ALLOCS								// (mesure : chaque allocation sur la console, lignes BENCH ; SOUT1MMJ)
static s32 mem_total;
static void *alloc(s32 n) { mem_total += n; printf("BENCH alloc %ld (total %ld)\r\n", (long)n, (long)mem_total); return (void *)Malloc(n); }
#else
static void *alloc(s32 n) { return (void *)Malloc(n); }
#endif
#endif
#include "fichier.h"
static void zone_tuiles(s16 k);
static void carte_ecrire(s32 i, u8 t);
#ifdef PROFIL									// (profil de la logique : postes de arbre_tick)
#ifndef SOUTER_OVL
extern "C" u32 prof_temps();
#endif
static u32 prof_l[8];
#define PROF_L(k, x) { u32 t0_ = prof_temps(); x; prof_l[k] += prof_temps() - t0_; }
#else
#define PROF_L(k, x) x
#endif
#include "arbre.inl"

static shifter_ste shift;

static const int SEGS_MAX = 40;					// segments de composition (lignes en mode A d'une rangee)
struct so_patch_t { u32 adr; s16 dep; } __attribute__((packed));
struct so_seg_t { const u8 *fond; u8 *ruban; const u32 *plan; s16 np; so_patch_t p[11]; } __attribute__((packed));	// ligne a
struct so_compo_t { s16 n; s16 libre; so_seg_t s[SEGS_MAX]; };
struct so_rangees_t { const u16 *cas; const u32 *lmask; u16 *tu25; u32 *masque; s16 nr, impair; u16 *tu26; const u32 *cdeb;
	u32 *plan0; u32 fin; };
struct so_compo_t;
struct so_segs_t { so_compo_t *cfg; s16 nr, ly0, nb, ra; const s16 *bs, *be; const u8 *fv; u8 *ruban; const u32 *plan0;
	const u16 *tu25, *tu26; const u32 *ctab, *cdeb; u32 *plans; u32 fin; };
struct ev_t { s16 y; u8 f; u8 libre; u32 adr; u16 pas; u8 hs, lw; };	// liste : source montree a partir de la ligne y
#ifdef SOUTER_OVL								// (module charge a la demande : tampons de travail alloues a l'entree)
static so_compo_t *ovl_cfg;
static ev_t *ovl_ev;
#endif
struct so_liste_t { u16 *l; const ev_t *ev; s16 n, libre; const u16 *pal1, *pal2; u32 src; u16 pas; s16 libre2; u32 rien;
	const u16 *pal0; };
struct so_pleins_t { u8 *dst; u8 *fin; u32 anneau; const u8 *col, *ttypes, *tdata, *fond; s16 ly, n, pas; const u16 *rang; };
extern "C"
{
	void souter_composer(const so_compo_t *cfg);
	void souter_pleins(const so_pleins_t *p);
	void souter_tous(const so_pleins_t *p);
	void souter_tous12(const so_pleins_t *p);
#ifdef SOUT2P
	struct so_fond2_t;
	struct f2_scan_t;
	void souter_fond2(const so_fond2_t *p);
	void souter_f2_rangee(const f2_scan_t *p);
	void souter_f2_colonne(const u8 *src, u8 *dst, long n);
#endif
	struct so_rangees_t;
	void souter_rangees(const so_rangees_t *p);
	void souter_segments(const so_segs_t *p);
	struct so_liste_t;
	void souter_liste(const so_liste_t *p);
	void souter_fin_segment();
	void objet_passe(const passe_t *p);
	void copie_rect(const u8 *src, long spas, u8 *dst, long dpas, long nlongs, long nlignes);
#ifndef SOUTER_OVL
	void liste_vbl();
	void liste_arret();
	void liste_rien();
	extern u8 *liste_active;
	extern u8 * volatile liste_attente;
	extern u16 liste_rythme;
	extern const u16 *liste_pal0;
	extern u8 * volatile liste_armee;
	void liste_mste();
	extern u32 liste_hist[8];
	void boucle_etalon(long n);
	void prof_demarrer();
	u32 prof_temps();
#endif
}
// profil (BENCH) : temps par poste, tics du Timer A (651 cycles)
static u32 prof[14];
#ifdef FC_DIAG
s16 diag_n, diag_img[40], diag[40][14];
#endif
static s32 prof_images;							// (PROFIL : images comptees)
#ifdef TRACE
static s16 trace[TRACE][13];
#endif
#if TOUR
static u32 tour_t[TOUR_N];
static s16 tour_nb[TOUR_N];
#endif
#define PROF(k, x) { u32 t0_ = prof_temps(); x; prof[k] += prof_temps() - t0_; }

static u32 plans[SEGS_MAX][12];					// plan de chaque segment (11 tuiles + fin de segment)

#ifndef JET_COLLE
#define JET_COLLE 1								// (1 Mo, 2 + 2 : fond du jetpack colle au decor, sans parallaxe ; choix du
#endif											//  proprietaire, 2026-12-18 : 2,3 VBL par image au lieu de 4)
#ifndef F2_INCR
#define F2_INCR 1								// (0 : verification, le fond colle recompose en entier a chaque image)
#endif
static bool f2_colle;							// (fond colle : le jetpack, JET_COLLE ; fond_col, fond2_dessiner)
static char fichier_initiale;					// (S : l'arbre et le puits, C : le chateau, J : le jetpack)
#ifdef SOUT2P
#define SOUTR_FICHIER "SOUTR2P.BIN"
#define SOUTZ_NOM "SO2PZ"
#define CHAT_FICHIER "CHAT2P.BIN"
#define JET_FICHIER "JET2P.BIN"
#define CHATZ_NOM "CH2PZ"
#else
#define SOUTR_FICHIER "SOUTR1M.BIN"
#define SOUTZ_NOM "SOUTZ"
#define CHAT_FICHIER "CHAT1M.BIN"
#define JET_FICHIER "JET1M.BIN"
#define CHATZ_NOM "CHATZ"
#endif
static bool charger(const char *nom)
{
	long taille;
	fichier_initiale = nom[0];
#ifdef SOUT2P
	f2_colle = JET_COLLE && nom[0] == 'J';
#endif
	nom = nom[0] == 'C' ? CHAT_FICHIER : nom[0] == 'J' ? JET_FICHIER : SOUTR_FICHIER;
#ifdef SOUT2P
	static const int FOND_OCTETS = S2P_LIGNE * FH;
#else
	static const int FOND_OCTETS = FOND_LIGNE * FH;
#endif
	u8 *fond_m = (u8 *)alloc(FOND_OCTETS);		// (le fond : avant le fichier, dont la fin, le bloc FOND, est
	if (!fond_m)										//  rendue apres sa copie ; le miroir est lu a l'envers :
		return false;									//  fond_bande)
	dat = lire_fichier(nom, &taille);
	if (!dat)
		return false;
	const u32 *offs = (const u32 *)dat;
	so_cols = (s16)((offs[SO_CARTE + 1] - offs[SO_CARTE]) / SO_RANGEES - SO_COLS_G - SO_COLS_D);	// (bloc CARTE
																			//  borde, multiple de 4 octets)
	fond = dat + offs[SO_FOND];
	{											//  lignes, ce que la fenetre peut lire : ligne y0 mod 2 FH, puis FH lignes)
		memcpy(fond_m, fond, FOND_OCTETS);
#ifdef SOUT2P
		fond2 = fond_m;
#endif
#ifdef SOUTER_OVL								// (le bloc FOND, le dernier du fichier : rendu au tas)
		mem_rendre((void *)fond);
#elif !defined(SOUTER_MODULE)
		Mshrink((void *)dat, (long)(fond - dat));
#endif
		fond = fond_m - (s32)SO_PAD * FOND_LIGNE;	// (FH lignes ; plus loin : fond += SO_PAD lignes)
	}
	CHRONO_ECRIRE(nom);
	pal = (const u16 *)(dat + offs[SO_PAL]);
	img_dat = dat + offs[SO_IMG];
	mort_table = dat + offs[SO_MORT];
	ob_crea = dat + offs[SO_CREA];
	ob_enb = dat + offs[SO_ENB];
	apal = (const u16 *)(dat + offs[SO_APAL]);
	saut_table = (const s8 *)(dat + offs[SO_SAUT]);
	static const s16 blocs[2][7] = { { SO_CARTE, SO_TTYPES, SO_TDATA, SO_CODE, SO_CTAB, SO_LMASK, SO_CDEB },
		{ SO_CARTE2, SO_TTYPES2, SO_TDATA2, SO_CODE2, SO_CTAB2, SO_LMASK2, SO_CDEB2 } };
	for (s16 k = 0; k < 2; k++)
	{
		const s16 *bl = blocs[k];
		zone_t &z = zones[k];
		if (k && offs[bl[0]] == offs[bl[1]])		// (pas de 2e jeu de tuiles : chateau, blocs vides)
		{
			z = zones[0];
			continue;
		}
		z.carte = dat + offs[bl[0]] + SO_COLS_G * SO_RANGEES;	// (colonnes de bordure avant : indices negatifs)
		z.ttypes = dat + offs[bl[1]];
		z.tdata = (const u32 *)(dat + offs[bl[2]]);
		z.ctab = z.cdeb = 0;					//  place de LMASK, le rang de chaque tuile)
		z.lmask = 0;
		z.cases = 0;
		z.rang = (const u16 *)(dat + offs[bl[5]]);
#if LOGIQUE
		for (s32 i = 0; i < (s32)so_cols * SO_RANGEES && anim_n < ANIM_MAX; i++)	// exemplaires des tuiles animees
			if (z.carte[i] == 0x58 || (z.carte[i] == 0x4f && !k))	// (la griffe : zone 1 seulement)
			{
				anim_z[anim_n] = k;
				anim_i[anim_n] = i;
				anim_t[anim_n++] = z.carte[i];
			}
#endif
	}
	paquets = false;							// (le jetpack : sans paquets ; l'etat du module est garde d'une visite a l'autre)
	if (offs[SO_CODE + 1] > offs[SO_CODE])		// (paquets de zone : bloc CODE = decalage et taille de la region, depuis le
	{											//  bloc IMG, nombre de paquets, tuiles dans les paquets : compacte.py)
		const u32 *pc = (const u32 *)(dat + offs[SO_CODE]);
		u8 *region = (u8 *)img_dat + pc[0];
		paquet_region = pc[0];
		paquet_taille = pc[1];
		paquets = true;
		paquet_charge = -1;
		memcpy(paquet_nom, nom[0] == 'C' ? CHATZ_NOM : SOUTZ_NOM, 5);	// (CHATZ0.BIN... : le chateau, sans tuiles)
		if (pc[3])								// (tuiles dans les paquets : le paquet en place a celles de son jeu au
			for (s16 k = 0; k < 2; k++)			//  debut de la region)
			{
				zones[k].ttypes = region;
				zones[k].rang = (const u16 *)(region + 12800);
				zones[k].tdata = (const u32 *)(region + 12800 + 512);
#ifdef SOUT2P
				gtypes = region + 12800 + 512;
				zones[k].tdata = (const u32 *)(region + 12800 + 512 + 2048);
#endif
			}
	}
#ifdef SOUT2P
	if (offs[SO_CTAB + 1] > offs[SO_CTAB])		// (chateau, jetpack : types 2 + 2 des tuiles a la place de CTAB, compacte.py)
		gtypes = dat + offs[SO_CTAB];
#endif
	zone_k = -1;
	zone_tuiles(ZONE_DEPART >= 2);
	fond += (u32)SO_PAD * FOND_LIGNE;			// (marges avant et apres : lignes hors de la fenetre)
#if FOND_COLLE == 1
	for (s16 v = 1; v < 4; v++)					// fond colle : version 0 recopiee a la place des versions 1-3 (lignes
		memcpy((u8 *)fond + (u32)v * FH * FOND_LIGNE, fond, (u32)FH * FOND_LIGNE);	//  0-735 : le fond qui se repete
												//  verticalement, lu a partir de la ligne FH + y0 mod FH)
#endif
	return true;
}

// ---------------------------------------------------------------------------------------------------------------------
//	Composition

// groupes pleins des groupes [wa, wz) des lignes [ya, yz) du monde : ecrits dans le ruban (une colonne de groupes
// par appel de souter_pleins, src/compo_sout.s)
static const u8 *fond_fen;						// fond de l'image : ligne 0 de la fenetre, groupe w0 (fige)
static bool fen_noir;							// (1 Mo) fond noir : fond_noir n'a qu'une ligne (pas 0)
static s16 fen_w0, fen_y0;

// tuiles animees (pleines dans l'arbre) : exemplaires de la carte (indice, tuile d'origine) ; a chaque changement
// d'image, la carte (pour les groupes qui entreront dans la fenetre) et les cellules visibles de chaque tampon

static void pleins_rect(s16 b, s16 wa, s16 wz, s16 ya, s16 yz);

#if FOND_COLLE
// fond colle : cases de la carte changees, a redessiner dans chaque tampon (bit b de sale_m) quand elles sont visibles
// (au lieu de tout redessiner) ; liste pleine : tout redessiner
static const int SALES_MAX = 16;
static s32 sale_i[SALES_MAX];
static u8 sale_m[SALES_MAX];
static s16 sale_n;
#endif
// (1 Mo, l'arbre et le puits) paquets de zone (compacte.py souter1m, paquets_zone) : 0 la zone 1 (jeu de tuiles 0, ses
// creatures, son systeme B, chenilles, guerriers), 1 la zone 2 (jeu 1, ses creatures, systeme B, monstre), 2 la zone 3
// (jeu 1, ses creatures et systeme B), dans une region a la fin du bloc IMG ; relu quand la zone change (au dessin
// suivant : paquet_suivre), les objets de l'ancienne zone retires (leurs images ne sont plus la)
static bool paquet_charger(s16 k)
{
	char *nom = paquet_nom;
	nom[5] = (char)('0' + k);
	bool ok;
	u32 t[4];									// region, "LZM1", taille, ecart
	do
	{
		long f = ouvrir(nom);
		if (f < 0)
			return false;
		long fl = Fseek(0, (short)f, 2) - 16;
		Fseek(0, (short)f, 0);
		ok = Fread((short)f, 16, t) == 16 && t[1] == 0x4c5a4d31	// (en-tete d'une autre disquette : rien ecrit hors
			&& t[0] == paquet_region && t[3] + fl <= paquet_taille && t[2] <= paquet_taille	//  de la region)
			&& Fread((short)f, fl, (u8 *)img_dat + t[0] + t[3]) == fl;
		Fclose((short)f);
	}
	while (!disque_lu());						// (une autre disquette : demandee, le paquet relu)
	if (ok)
	{
		u8 *d = (u8 *)img_dat + t[0];
		lzm_depack(d + t[3], d, t[2]);
	}
	paquet_charge = k;
	return ok;
}
static void paquet_suivre()
{
	if (!paquets)
		return;
#if LOGIQUE
	s16 k = a_chateau ? a_zone - 5 : zone_k == 0 ? 0 : a_zone == 3 ? 2 : 1;	// (chateau : zones 5-7)
#else
	s16 k = zone_k;
#endif
	if (k == paquet_charge)
		return;
#if LOGIQUE
	if (paquet_charge >= 0)						// (pas au premier : le depart du souterrain)
	{
		m_actif = 0;
		eb_vider();
		chenilles_vider();
		guerriers_vider();
		gouttes_vider();
		if (a_chateau)
			ea_vider();							// (debris et bonus du systeme A)
	}
#endif
	paquet_charger(k);
}
static void zone_tuiles(s16 k)					// jeu de tuiles k : tout sera recompose (groupes pleins compris)
{

#if FOND_COLLE
	sale_n = 0;									// (tout est redessine)
#endif
	zone_k = k;
	const zone_t &z = zones[k];
	carte = z.carte;
	ttypes = z.ttypes;
	tdata = z.tdata;
	ctab = z.ctab;
	lmask = z.lmask;
	cdeb = z.cdeb;
	cases = z.cases;
	rang = z.rang;
	for (s16 b = 0; b < NB_TAMPONS; b++)
		prec_w[b] = prec_y[b] = -1000;
	cles_invalides = true;
	decor_ver++;
}

// case i de la carte en cours (statue de la zone 2...) : carte et carte de travail ; le rendu suit quand la case entre
// dans la fenetre (sinon : zone_tuiles)
static void carte_ecrire(s32 i, u8 t)
{
	decor_ver++;
#if FOND_COLLE
	{
		s16 k = 0;
		while (k < sale_n && sale_i[k] != i)
			k++;
		if (k == SALES_MAX)
			for (s16 b = 0; b < NB_TAMPONS; b++)
				prec_w[b] = -1000;
		else
		{
			if (k == sale_n)
				sale_i[sale_n++] = i;
			sale_m[k] = (1 << NB_TAMPONS) - 1;
		}
	}
#endif
	((u8 *)carte)[i] = t;
}
#if LOGIQUE
static void tuiles_animees()					// (apres la logique : images du moment dans la carte)
{
	for (s16 k = 0; k < anim_n; k++)
	{
		if (anim_z[k] != zone_k)
			continue;
		s32 i = anim_i[k];
		u8 t = tuile_animee(anim_t[k]);
		if (carte[i] == t)
			continue;
		((u8 *)carte)[i] = t;
		anim_sale[k] = (1 << NB_TAMPONS) - 1;
	}
}

static void tuiles_animees_dessiner(s16 b, s16 w0, s16 y0)	// cellules visibles a redessiner dans le tampon b
{
	for (s16 k = 0; k < anim_n; k++)
	{
		if (anim_z[k] != zone_k || !(anim_sale[k] & (1 << b)))
			continue;
		anim_sale[k] &= ~(1 << b);
		s16 c = anim_i[k] / SO_RANGEES, r = anim_i[k] % SO_RANGEES;
		s16 wa = 2 * c, wz = wa + 2, ya = 25 * r, yz = ya + 25;
		if (wa < w0)
			wa = w0;
		if (wz > w0 + NG)
			wz = w0 + NG;
		if (ya < y0)
			ya = y0;
		if (yz > y0 + FH)
			yz = y0 + FH;
		pleins_rect(b, wa, wz, ya, yz);
	}
}
#endif

#if FOND_COLLE
static bool fc_tous = true;						// pleins_rect : tous les groupes (sinon les pleins seuls)
#endif
// (1 Mo) le fond n'a que ses FH lignes : la ligne r du motif en miroir (periode 2 FH) est la ligne r, ou 2 FH - 1 - r
// lue a l'envers ; fen_yf : ligne du motif en haut de la fenetre, fen_col : colonne (octets, version 0)
static s16 fen_yf, fen_col;
static void fond_bande(s16 a, s16 yz, const u8 **f, s16 *pas, s16 *n)	// lignes du monde [a, yz) : la premiere bande
{
	s16 r = (s16)((fen_yf + (a - fen_y0)) % (2 * FH));
	if (r < 0)
		r += 2 * FH;
	s16 phys, run;
	if (r < FH)
	{
		phys = r;
		run = FH - r;
		*pas = FOND_LIGNE;
	}
	else
	{
		phys = 2 * FH - 1 - r;
		run = 2 * FH - r;
		*pas = -FOND_LIGNE;
	}
	*n = run < yz - a ? run : yz - a;
	*f = fond + (s32)FOND_LIGNE * phys + fen_col;
}
static void pleins_bande(s16 b, s16 wa, s16 wz, s16 ya, s16 yz, const u8 *fy, s16 pas);
static void pleins_rect(s16 b, s16 wa, s16 wz, s16 ya, s16 yz)
{
	if (wa >= wz || ya >= yz)
		return;
	if (!fen_noir)								// (1 Mo : par bandes du miroir)
	{
		for (s16 a = ya; a < yz; )
		{
			const u8 *f;
			s16 pas, n;
			fond_bande(a, yz, &f, &pas, &n);
			pleins_bande(b, wa, wz, a, a + n, f, pas);
			a += n;
		}
		return;
	}
	pleins_bande(b, wa, wz, ya, yz, fond_fen, 0);
}
static void pleins_bande(s16 b, s16 wa, s16 wz, s16 ya, s16 yz, const u8 *fy, s16 pas)	// (fy : fond de la ligne ya,
{																						//  colonne w0)
	static so_pleins_t p;
	p.anneau = (u32)RUBAN_LIGNE * R;
	p.ly = ya % 25;
	p.n = yz - ya;
	u16 off = (u16)(RUBAN_LIGNE * (ya % R));
	for (s16 w = wa; w < wz; w++)
	{
		p.dst = ruban[b] + off + 8 * w;
		p.fin = ruban[b] + (u16)(RUBAN_LIGNE * R) + 8 * w;
		p.col = carte + (w >> 1) * SO_RANGEES + ya / 25;
		p.ttypes = ttypes + (w & 1);
		p.tdata = (const u8 *)tdata + 12 * (w & 1);
		p.rang = rang;
		p.pas = pas;							// (souter_tous12 : FOND_LIGNE, a l'envers -FOND_LIGNE ; fond noir : 0)
		p.fond = fy + 8 * (w - fen_w0);
#if FOND_COLLE && !defined(FC_LENT)
		if (fc_tous)
			souter_tous12(&p);					// (1 Mo : lignes de 12 octets, par rang)
		else
			souter_pleins(&p);					// (redessin complet : pleins, puis la composition)
#else
		souter_pleins(&p);
#endif
	}
}

// groupes pleins de la fenetre (w0, y0) absents de la fenetre precedente de ce tampon (les autres y sont encore : une
// cellule visible garde son adresse tant qu'elle reste visible) : lignes nouvelles, puis colonnes nouvelles
static bool pl_col;								// (pleins de l'image : seulement des colonnes entieres, [pl_a, pl_z) ; le fond
static s16 pl_a, pl_z;							//  colle du jetpack n'est compose que la : fond2_dessiner)
static void pleins(s16 b, s16 w0, s16 y0)
{
	s16 pw = prec_w[b], py = prec_y[b];
	prec_w[b] = w0;
	prec_y[b] = y0;
	pl_col = y0 == py;
	pl_a = pl_z = w0;
	if (w0 - pw >= NG || pw - w0 >= NG || y0 - py >= FH || py - y0 >= FH)
	{
		pl_col = true;
		pl_z = w0 + NG;
		pleins_rect(b, w0, w0 + NG, y0, y0 + FH);
		return;
	}
	if (w0 < pw)
		pl_z = pw;
	else if (w0 > pw)
	{
		pl_a = pw + NG;
		pl_z = w0 + NG;
	}
	s16 ca = y0 > py ? y0 : py, cz = y0 < py ? y0 + FH : py + FH;	// lignes communes [ca, cz)
	pleins_rect(b, w0, w0 + NG, y0, ca);
	pleins_rect(b, w0, w0 + NG, cz, y0 + FH);
	if (w0 < pw)
		pleins_rect(b, w0, pw, ca, cz);
	else
		pleins_rect(b, pw + NG, w0 + NG, ca, cz);
}

// Lignes en mode B de l'image en cours (declarees ici : le heros en a besoin)
static const int B_MAX = 16, B_MIN = 8;		// (un segment B coute ~9000 cycles par image : 2 entrees, 2 segments A)
static s16 nb_b, b_s[B_MAX], b_e[B_MAX];
static s16 fen_q;								// colonne du fond au pixel 0 de l'ecran (mode B)
#if FOND_COLLE
static s16 fc_dy;
#ifdef SOUT2P
static const int FB_LIGNE = RUBAN_LIGNE;
static inline u32 fondb_rangee(s16, s16 L) { return (u32)(L - Y_DECOR); }
#else
static const int FB_LIGNE = FOND_LIGNE;
// mode B, fond colle : rangee du tampon du fond (fondb : le motif repete, FOND_PERIODE + FH lignes) montree a la ligne
// d'ecran L (les lignes d'un segment B se suivent dans fondb)
static inline u32 fondb_rangee(s16 y0, s16 L)
{
	return (u32)(((y0 + fc_dy + L - Y_DECOR) % FOND_PERIODE + FOND_PERIODE) % FOND_PERIODE);
}
#endif
#else
static inline u32 fondb_rangee(s16, s16 L) { return (u32)(L - Y_DECOR); }
#endif

#ifdef SOUT2P
static const bool SAUVE_B = true;				// (le fond du ruban de fond est en 2 plans : sauve comme le reste)
#else
static const bool SAUVE_B = false;
#endif
static void heros_effacer(s16 b)
{
	s32 vers_fond = (s32)(fond - fondb[b]);
	for (s16 i = nb_traces[b] - 1; i >= 0; i--)
	{
		const trace_t &t = traces[b][i];
		if (t.sauve)
			copie_rect(t.sauve, 4 * t.nlongs, t.dst, t.pas, t.nlongs, t.n);
		else
			copie_rect(t.dst + vers_fond, t.pas, t.dst, t.pas, t.nlongs, t.n);
	}
	nb_traces[b] = 0;
}

static inline s16 lw(const u8 *p) { return *(const s16 *)p; }
static inline u32 ll(const u8 *p) { return *(const u32 *)p; }

// image img (bloc IMG) : son pixel 0 de la ligne l0 a l'ecran en (x, ligne y de la fenetre), h lignes (-1 : toutes) ;
// coul >= 0 : silhouette de cette couleur (flash). Une passe par suite de lignes de meme mode (A : ruban, coupee a la
// fin de l'anneau ; B : fond du tampon) ; ce qu'elle recouvre dans le ruban est sauve (heros_effacer le remet).
static u8 *d_sauve;
static const int IMG_ENTREE = 16;				// repertoire IMG : w, h, plans, masque, dx, dy (images recadrees)
// (1 Mo) images retournees du heros, des extensions et des objets en main : le fichier n'a que leur entree (w, h, dx, dy ;
// plans = $ffffffff, masque = rang de l'image normale : compacte.py souter1m) ; fabriquees dans un tampon (le corps, ou
// l'extension : dessines dans la meme image), refait quand l'image change : groupes dans l'ordre inverse, bits retournes
// (comme heros_retourne de la plaine) ; l'image retournee est recadree sur ses pixels : le bloc commence 16 w - (colonne
// apres le dernier pixel) plus a gauche
static u8 rev8[256];
static u8 ret_buf[2][4096];
static s16 ret_img[2] = { -1, -1 };
static const u8 *img_entree(s16 img)
{
	const u8 *ef = img_dat + IMG_ENTREE * img;
	if (ll(ef + 4) != 0xffffffffUL)
		return ef;
	s16 k = img >= SO_EXT && img < SO_COEUR ? 1 : 0;	// (extensions et objets en main ; le heros arme du chateau : le corps)
	u8 *buf = ret_buf[k];
	if (ret_img[k] == img)
		return buf;
	if (!rev8[1])
		for (s16 i = 0; i < 256; i++)
		{
			u8 r = 0;
			for (s16 j = 0; j < 8; j++)
				if (i & (1 << j))
					r |= (u8)(0x80 >> j);
			rev8[i] = r;
		}
	const u8 *en = img_dat + IMG_ENTREE * (s16)ll(ef + 8);
	s16 w = lw(en), h = lw(en + 2);
	const u16 *ms = (const u16 *)(img_dat + ll(en + 8)), *ps = (const u16 *)(img_dat + ll(en + 4));
	u32 om = IMG_ENTREE + 8, op = om + 2L * (w + 2) * h;	// (8 octets avant le masque : le mot lu d'avance des plans
	if (op + 8L * w * h > sizeof(ret_buf[0]))				//  tombe dans le masque)
		return en;
	s16 col = 0;								// colonne a droite du dernier pixel de l'image
	for (s16 y = 0; y < h; y++)
		for (s16 g = w; g >= 1; g--)
		{
			u16 m = ms[(s32)y * (w + 2) + g];
			if (m)
			{
				s16 c = 16 * g;
				while (!(m & 1))
				{
					m >>= 1;
					c--;
				}
				if (c > col)
					col = c;
				break;
			}
		}
	for (s16 i = 0; i < IMG_ENTREE; i++)
		buf[i] = ef[i];
	*(u32 *)(buf + 4) = (u32)(buf + op) - (u32)img_dat;
	*(u32 *)(buf + 8) = (u32)(buf + om) - (u32)img_dat;
	*(s16 *)(buf + 12) = (s16)(*(const s16 *)(ef + 12) - (16 * w - col));
	u16 *md = (u16 *)(buf + om);
	for (s16 y = 0; y < h; y++, ms += w + 2, md += w + 2)
	{
		md[0] = md[w + 1] = 0;
		for (s16 i = 0; i < w; i++)
		{
			u16 m = ms[w - i];
			md[1 + i] = (u16)((rev8[m & 255] << 8) | rev8[m >> 8]);
		}
	}
	u16 *pd = (u16 *)(buf + op);
	for (s16 y = 0; y < h; y++, ps += 4 * w, pd += 4 * w)
		for (s16 i = 0; i < w; i++)
			for (s16 p = 0; p < 4; p++)
			{
				u16 m = ps[4 * (w - 1 - i) + p];
				pd[4 * i + p] = (u16)((rev8[m & 255] << 8) | rev8[m >> 8]);
			}
	ret_img[k] = img;
	return buf;
}

// lignes [l0, l0 + h) de l'image d'origine (h < 0 : jusqu'a la fin), son pixel 0 en x et sa ligne l0 en y -> les memes
// pour l'image recadree (coin dx, dy dans l'origine) ; faux s'il ne reste aucune ligne
static bool recadrer(const u8 *e, s16 &x, s16 &y, s16 &l0, s16 &h)
{
	s16 dy = lw(e + 14), hh = lw(e + 2);
	s16 la = l0 > dy ? l0 : dy, lz = h < 0 ? dy + hh : l0 + h;
	if (lz > dy + hh)
		lz = dy + hh;
	if (la >= lz)
		return false;
	y += la - l0;
	x += lw(e + 12);
	l0 = la - dy;
	h = lz - la;
	return true;
}

static void dessiner_image(s16 b, s16 cam, s16 y0, s16 img, s16 x, s16 y, s16 l0 = 0, s16 h = -1, s16 coul = -1)
{
	const u8 *e = img_entree(img);
	if (!recadrer(e, x, y, l0, h))
		return;
	s16 w = lw(e);
	const u8 *plans = img_dat + ll(e + 4), *masque = img_dat + ll(e + 8);
	s16 spas = 8 * w, mpas = 2 * (w + 2);		// (plans : w groupes par ligne ; masque : w + 2, les bords vides)
#ifdef SOUT2P
	s16 qq = fen_qb;
#else
	s16 qq = fen_q;
#endif
	s16 L = Y_DECOR + y, Lf = L + h;
	if (L < Y_DECOR)							// (saut : coupe en haut de la fenetre)
		L = Y_DECOR;
	if (Lf > H)
		Lf = H;
	s16 ib = 0;
	while (L < Lf && nb_traces[b] < TRACES)
	{
		while (ib < nb_b && b_e[ib] <= L)
			ib++;
		bool mb = ib < nb_b && b_s[ib] <= L;
		s16 z = Lf;
		if (mb && b_e[ib] < z)
			z = b_e[ib];
		if (!mb && ib < nb_b && b_s[ib] < z)
			z = b_s[ib];
		s16 px, glo;							// glo : premier groupe visible de la ligne
		u8 *ligne;
		s16 pas;
		if (mb)
		{
			px = qq + x;
			glo = qq >> 4;
			ligne = fondb[b] + FB_LIGNE * (fondb_rangee(fen_y0, b_s[ib]) + (u32)(L - b_s[ib]));	// (comme la liste :
																								//  depuis le debut du segment)
			pas = FB_LIGNE;
		}
		else
		{
			s16 p = (s16)((y0 + L - Y_DECOR) % R);
			if (p + (z - L) > R)
				z = L + (R - p);				// (fin de l'anneau)
			px = cam + x;
			glo = cam >> 4;
			ligne = ruban[b] + (u16)(RUBAN_LIGNE * p);
			pas = RUBAN_LIGNE;
		}
		s16 g = px >> 4, s = px & 15, n = z - L, l = l0 + L - Y_DECOR - y;
		s16 nw = s ? w + 1 : w;					// groupes couverts, decoupes aux 21 groupes visibles (comme la plaine)
		s16 i0 = glo - g, i1 = glo + NG - g;
		if (i0 < 0)
			i0 = 0;
		if (i1 > nw)
			i1 = nw;
		if (i1 <= i0)
		{
			L = z;
			continue;
		}
		passe_t pa;
		pa.dst = ligne + 8 * (g + i0);
		pa.dpas = pas;
		pa.n = n;
		pa.src = plans + spas * l + 8 * i0 - 8;	// (groupe du mot lu d'avance : i0 - 1)
		pa.spas = spas;
		pa.mots = i1 - i0;
		pa.msk = masque + mpas * l + 2 * i0;
		pa.mpas = mpas;
		pa.skew = s;
		pa.tampon = masque_tampon;
		pa.coul = coul < 0 ? coul : PL(coul);
		pa.debut = i0 == 0;
		u16 taille = (u16)(8 * pa.mots * n);
		if (((SAUVE_B || !mb) && d_sauve + taille > sauve[b] + SAUVE_TAILLE) || nb_traces[b] >= TRACES)	// (garde : la passe ne
		{																					//  tient pas, pas dessinee)
			L = z;
			continue;
		}
		trace_t &t = traces[b][nb_traces[b]++];
		t.dst = pa.dst;
		t.pas = pas;
		t.nlongs = 2 * pa.mots;
		t.n = n;
		t.sauve = 0;
		if (SAUVE_B || !mb)
		{
			copie_rect(pa.dst, pas, d_sauve, 8 * pa.mots, t.nlongs, n);
			t.sauve = d_sauve;
			d_sauve += taille;
#ifdef SAUVE_MESURE
			{							// (mesure : le plus de sauvegardes dans une image, m $248 ; tentatives refusees : $24c)
				u32 u = (u32)(d_sauve - sauve[b]);
				if (u > *(volatile u32 *)0x248)
					*(volatile u32 *)0x248 = u;
			}
#endif
		}
		objet_passe(&pa);
		L = z;
	}
}

// objets (chenilles, systeme B, creature), puis le heros (et son poing ou son pied tendu : extension de 16 px a cote),
// cache une image sur deux pendant l'invulnerabilite, apres le flash (comme la plaine)
static u16 image_compte;
// priorite derriere le premier plan (l'original : sprites sous le playfield du premier plan, $37b46 / $37b48) : apres le
// dessin d'un objet, les pixels opaques des tuiles sont recopies par-dessus dans son rectangle (x, y de la fenetre, wpx
// pixels, lignes [ya, yz) de la fenetre) ; lignes en mode B : pas de tuiles, rien a faire
static void pp_par_dessus(s16 b, s16 cam, s16 y0, s16 x, s16 ya, s16 yz, s16 wpx)
{
	s16 g0 = cam >> 4, wa = (cam + x) >> 4, wz = (cam + x + wpx - 1) >> 4;
	if (wa < g0)
		wa = g0;
	if (wz > g0 + NG - 1)
		wz = g0 + NG - 1;
	if (ya < 0)
		ya = 0;
	if (yz > FH)
		yz = FH;
	if (ya >= yz)
		return;
	s16 ib = 0;
	s16 wy = y0 + ya, r = wy / 25, ly = wy - 25 * r, p = wy % R;	// (puis de ligne en ligne, sans division)
	const u8 *col = carte + (wa >> 1) * SO_RANGEES;
	for (s16 l = ya; l < yz; l++)
	{
		s16 L = Y_DECOR + l;
		while (ib < nb_b && b_e[ib] <= L)
			ib++;
		if (!(ib < nb_b && b_s[ib] <= L))		// (ligne en mode B : le fond seul)
		{
			u32 *d = (u32 *)(ruban[b] + (u16)(RUBAN_LIGNE * p) + 8 * wa);
			const u8 *c = col + r;
			for (s16 w = wa; w <= wz; w++, d += 2)
			{
				u8 t = *c;
				if (w & 1)
					c += SO_RANGEES;
				if (!t)
					continue;
				const u32 *e = (const u32 *)((const u8 *)tdata + 600L * rang[t] + 24 * ly + 12 * (w & 1));
				d[0] = (d[0] & e[0]) | e[1];
				d[1] = (d[1] & e[0]) | e[2];
			}
		}
		if (++ly == 25)
		{
			ly = 0;
			r++;
		}
		if (++p == R)
			p = 0;
	}
}

// image dessinee derriere le premier plan : au-dessus de la ligne 150 de la fenetre si haut, en dessous si bas
static void image_derriere(s16 b, s16 cam, s16 y0, s16 img, s16 x, s16 y, bool haut, bool bas, s16 l0 = 0, s16 h = -1,
	s16 coul = -1)
{
	dessiner_image(b, cam, y0, img, x, y, l0, h, coul);
	if (!haut && !bas)
		return;
	const u8 *e = img_entree(img);
	if (!recadrer(e, x, y, l0, h))
		return;
	s16 wpx = 16 * lw(e), ya = haut ? y : 150, yz = bas ? y + h : 150;
	if (ya < y)
		ya = y;
	if (yz > y + h)
		yz = y + h;
	if (ya < yz)
		pp_par_dessus(b, cam, y0, x, ya, yz, wpx);
}

static void heros_dessiner(s16 b, s16 cam, s16 y0)
{
	d_sauve = sauve[b];
#if LOGIQUE
	if (g_expl)									// explosion : premier plan efface au-dessus du sol (lignes 0-149 en mode B :
	{											//  le fond seul), eclats ni au premier ni au dernier tick (sub_30e10)
		if (g_expl != GARDIEN_EXPL && g_expl != 1)
		{
			s16 gi = (GARDIEN_EXPL - 1 - g_expl) >> 2, expl = aw(ob_enb + 14);
			for (s16 t = 0; t < 2; t++)
			{
				const s16 *e = t ? g_eclats2 : g_eclats;
				s16 n = t ? g_n2 : g_n, ox = t ? g_x2 : g_x, oy = t ? g_y2 : g_y;
				for (; n >= 0; n--, e += 3)
				{
					const u8 *en = enb_entete(expl + (e[2] ? EXPL_NB - 1 - gi : gi));
					s16 y = oy + e[1], hh = aw(en + 2);
					if (y + hh > EB_SOL)
						hh = EB_SOL - y;
					if (hh > 0)
						dessiner_image(b, cam, y0, (s16)al(en + 8), ox + e[0] - arbre_camera() - 239, y, 0, hh);
				}
			}
		}
	}
	else
	{
		for (s16 k = 0; k < 2; k++)					// chenilles (collees dans le premier plan de l'original ; ici dessinees
		{											//  par-dessus : meme rendu hors des tuiles), lignes 105-149
			const chen_t &c = k ? chen_b : chen_a;
			if (c.d >= 0 && c.h > 0)
				dessiner_image(b, cam, y0, SO_CHENILLE + c.img, CHEN_X + c.d, CHEN_Y + CHEN_H - c.h, 0, c.h);
		}
		for (s16 k = 0; k < 4; k++)					// guerriers (colles dans le premier plan de l'original), lignes 93-149
		{
			const guer_t &g = k == 0 ? ens_a : k == 1 ? ens_b : k == 2 ? ensg_a : ensg_b;
			if (g.d >= 0 && g.h > 0)
				dessiner_image(b, cam, y0, (k < 2 ? SO_GUERRIER : SO_GUERRIERG) + g.img,
					k < 2 ? CHEN_X - 32 + g.d : 144 - g.d, GUER_Y + GUER_H - g.h, 0, g.h);
		}
		for (s16 i = 0; i < EB_NB; i++)				// systeme B (dans le premier plan de l'original) : a sa derniere position
		{											//  visible, s'il l'etait a ce tick ou au precedent (eb_visible)
			const eb_t &e = enb[i];
			if (!e.actif || (u16)((s16)a_ticks - e.vt) > 1)
				continue;
			const u8 *en = enb_entete(e.vimg);
			s16 hh = aw(en + 2), yy = e.vy, l0 = 0;
			if (yy + hh > EB_SOL)					// (coupe au sol)
				hh = EB_SOL - yy;
			if (a_chateau && a_zone == 8 && yy < JET_LIGNES0)	// (zone 8 : coupe en haut, sous le tronc, $299de)
			{
				l0 = JET_LIGNES0 - yy;
				hh -= l0;
				yy = JET_LIGNES0;
			}
			if (hh > 0)
				dessiner_image(b, cam, y0, (s16)al(en + 8), e.x - arbre_camera() - 239, yy, l0, hh);
		}
		for (s16 i = 0; i < EA_NB; i++)				// systeme A (obstacles, debris, bonus : chateau, tonneau de la zone 2) : dans
		{											//  le premier plan de l'original, comme le systeme B
				const ea_t &o = ena[i];
				if (!o.etat)
					continue;
				const u8 *en = enb_entete(o.img);
				s16 hh = aw(en + 2);
				if (o.y + hh > EB_SOL)
					hh = EB_SOL - o.y;
				if (hh > 0)
					dessiner_image(b, cam, y0, (s16)al(en + 8), o.x - arbre_camera() - 239, o.y, 0, hh);
		}
		if (mon_vis)								// monstre de la zone 2 (colle en bloc dans le premier plan de l'original,
			dessiner_image(b, cam, y0, SO_MONSTRE, MON2_X + mon_d, 0);	//  zeros compris ; ici masque), lignes 0-149
	}
	if (m_actif && !gouttes && !m_retard && m_y >= 0x3c && !m_noir)	// creature (comme dessiner_monstre de beast-falcon ;
																	//  chateau sans la torche : noire, pas dessinee)
	{
		s16 d = m_x - arbre_base();
		if (d >= -0x4e && d < 0x52)
		{
			s16 dr = m_prio;			// derriere le premier plan : lignes 0-149 (bit 0, ou le heros derriere), au
			image_derriere(b, cam, y0, cr_image(m_img), SO_HEROS_X + 2 * d, m_y - M_VSTART,	//  dessous (bit 1)
				(dr & 1) || heros_derriere, (dr & 2) != 0);
		}
	}
	if (b_etat && !m_actif && s_rang == 0x26)	// boule du griffon (apres la creature, qui passe avant)
	{
		s16 x = b_wx - arbre_camera() - 128;
		if (x > -16 && x < 304)
			image_derriere(b, cam, y0, b_img < 5 ? SO_BOULE + b_img : SO_BOULE_FEU + b_img - 5, x, b_y - M_VSTART,
				heros_derriere, false);
	}
	if (p_actif)								// projectile de l'objet 1
		image_derriere(b, cam, y0, SO_PROJ + pj_img + (p_droite ? 2 : 0), 2 * p_x - 128, p_y - M_VSTART, heros_derriere,
			false);
	if (gouttes)								// gouttes (dessinees meme inactives, comme l'original), derriere le
		for (s16 k = 0; k < 2; k++)				//  premier plan avec le heros (heros_derriere)
		{
			const goutte_t &g = k ? gt2 : gt1;
			if (g.y >= M_VSTART)
				image_derriere(b, cam, y0, SO_GOUTTE, 2 * g.x - 128, g.y - M_VSTART, heros_derriere, false);
		}
	if (a_chateau)								// projectiles de l'arme du chateau (sprites devant tout, avant le heros) :
		for (s16 k = 0; k < TIR_NB; k++)		//  x = celui du heros + 2 x (HSTART / 2 - celui du heros), y = VSTART
			if (tirs[k].actif)
				dessiner_image(b, cam, y0, CH_TIR + (k >= 2), SO_HEROS_X + 2 * (tirs[k].hs - TIR_HS_HEROS),
					tirs[k].vs - M_VSTART);
	if (!(mort || flash || !invuln || (image_compte & 1)))	// heros cache une image sur deux pendant
		return;									//  l'invulnerabilite, apres le flash
	bool g = direction < 0;
	s16 c = flash && !mort ? FLASH_COUL : -1;
	bool vol = a_chateau && (a_zone >= 8 || j_phase);	// jetpack (et ses fondus, des le contact) : images du vol, jamais
	if (vol)												//  retournees, pas d'extension
	{
		image_derriere(b, cam, y0, ch_heros_image(heros_img), SO_HEROS_X, heros_y, heros_derriere, false, heros_ligne0,
			heros_haut, c);
		return;
	}
	image_derriere(b, cam, y0, (arme == 3 ? CH_HEROS_A : 0) + heros_img + (g && heros_img < H_ECHELLE ? SO_HEROS_RET : 0),
		SO_HEROS_X - (a_puits ? PUITS_DEC : 0), heros_y, heros_derriere, false, heros_ligne0, heros_haut, c);	// (arme du chateau : $386d0)	// (derriere le premier plan : lignes 0-149, heros_derriere)
	s16 ext = heros_img == H_POING ? 0 : heros_img == H_PBAS ? 1 : heros_img == H_PIED ? 2 : -1;
	if (ext >= 0 && ext < 2 && arme == 1)		// objet en main, bras tendu : poing anime (objet 1 : 4 images, 2 : 5)
		ext = SO_ARME1 + 4 * ext + arme_img + (g ? 8 : 0);
	else if (ext >= 0 && ext < 2 && arme == 2)
		ext = SO_ARME2 + 5 * ext + arme_img + (g ? 10 : 0);
	else if (ext >= 0)
		ext = SO_EXT + ext + (g ? 3 : 0);
	if (ext >= 0 && !mort)
		image_derriere(b, cam, y0, ext, (g ? SO_HEROS_X - 16 : SO_HEROS_X + 32) - (a_puits ? PUITS_DEC : 0), heros_y, heros_derriere, false,
			heros_ligne0, heros_haut, c);
#else
	dessiner_image(b, cam, y0, heros_img, SO_HEROS_X, heros_y);
#endif
}

// compteur d'energie dans le bandeau du tampon b (coeur, puis energie - 8 sur deux chiffres), redessine seulement s'il
// a change depuis la derniere image de ce tampon
static void image_fixe(u8 *tampon, s16 img, s16 x, s16 y)
{
	const u8 *e = img_entree(img);
	x += lw(e + 12);
	y += lw(e + 14);
	s16 w = lw(e), s = x & 15;
	passe_t p;
	p.dst = tampon + (u16)(BANDEAU_LIGNE * y) + 8 * (x >> 4);
	p.dpas = BANDEAU_LIGNE;
	p.n = lw(e + 2);
	p.src = img_dat + ll(e + 4) - 8;			// (groupe du mot lu d'avance : avant l'image)
	p.spas = 8 * w;
	p.mots = s ? w + 1 : w;
	p.msk = img_dat + ll(e + 8);
	p.mpas = 2 * (w + 2);
	p.skew = s;
	p.tampon = masque_tampon;
	p.coul = -1;
	p.debut = 1;
	objet_passe(&p);
}

static s16 bandeau_sig[NB_TAMPONS] = PAR_TAMPON(-1);	// (signature de ce qu'affiche le bandeau de chaque tampon)
static s16 bandeau_sig_raz()
{
	for (s16 b = 0; b < NB_TAMPONS; b++)
		bandeau_sig[b] = -1;
	return 0;
}

static void bandeau_dessiner(s16 b)
{
#if LOGIQUE
	s16 *sig = bandeau_sig;
	s16 e = energie - ENERGIE_MORT;
	if (e < 0)
		e = 0;
	if (e > 99)
		e = 99;
	s16 dz = e / 10, u = e % 10;
	bool c2 = cle2 && !porte_basse;				// (2e cle : effacee a l'ouverture de la porte du bas, $31d7e)
	s16 ci = COMPTEUR_ANIME ? coeur_img : COMPTEUR_IMAGE;
	bool o6 = ch_obj6 && !ch_objet_servi, tor = !o6 && lumiere;	// (objet de la zone 6 du chateau, efface quand il
																	//  a servi ; sinon la torche : a la place de la 2e cle)
	s16 g = (s16)((tor << 15) | (o6 << 14) | (c2 << 13) | (cle << 12) | (ci << 8) | (dz << 4) | u);
	if (sig[b] == g)
		return;
	sig[b] = g;
	u8 *t = bandeau[b];
	for (s16 y = 0; y < Y_DECOR; y++)			// groupes 1-4 (x 16-79) remis au noir
		memset(t + BANDEAU_LIGNE * y + 8, 0, 32);
	image_fixe(t, SO_COEUR + ci, SO_HUD_COEUR_X, 0);
	image_fixe(t, SO_CHIFFRES + dz, SO_HUD_DIZ_X, 1);
	image_fixe(t, SO_CHIFFRES + u, SO_HUD_UNI_X, 1);
	for (s16 y = 0; y < Y_DECOR; y++)			// icones des cles (groupes 16-18)
		memset(t + BANDEAU_LIGNE * y + 8 * (SO_HUD_CLE_X >> 4), 0, 24);
	if (c2)
		image_fixe(t, SO_ICONE_CLE2, SO_HUD_CLE2_X, 1);
	if (cle)
		image_fixe(t, SO_ICONE_CLE, SO_HUD_CLE_X, 1);
	if (o6)
		image_fixe(t, SO_ICONE_OB6, SO_HUD_CLE2_X, 1);
	else if (tor)
		image_fixe(t, SO_ICONE_TORCHE, SO_HUD_CLE2_X, 1);
#else
	(void)b;
#endif
}

static bool proche(s16 a, s16 b) { return a != b && a - b < 2 && b - a < 2; }

// Lignes en mode B (lignes d'ecran [s, e) : sans aucun pixel de tuile dans la fenetre, elles montrent le fond, rien a
// composer) : au moins B_MIN lignes, pas a une ligne d'une autre entree de la liste (ligne 16, bandes de couleurs,
// autres changements de mode : entrees espacees de 2 lignes au moins)
#if FOND_COLLE
// fond colle : decalage du fond (colonne : multiple de 16 ; ligne) garde continu quand la camera saute d'un coup
// (changement de zone : autre carte, autres coordonnees), sinon le fond sautait au passage de la zone 1 a la zone 2
static s16 fc_dx, fc_cam, fc_y;
static u16 fc_complets;							// (mesure : images redessinees en entier)
static bool fc_complet;							// (image en cours)
static bool fc_init;
static void fond_suivre(s16 cam, s16 y0)
{
	if (fc_init)
	{
		s16 ex = cam - fc_cam, ey = y0 - fc_y;
		if (ex > 64 || ex < -64 || ey > 64 || ey < -64)
		{
			s16 dx = (s16)(((fc_dx - ex) % 320 + 320 + 8) % 320);	// (au groupe de 16 px le plus proche)
			fc_dx = dx & ~15;
			fc_dy = (s16)(((fc_dy - ey) % FOND_PERIODE + FOND_PERIODE) % FOND_PERIODE);
		}
	}
	fc_init = true;
	fc_cam = cam;
	fc_y = y0;
}
#endif

#ifdef SOUT2P
// fond de l'image (plans 0-1). Lignes ou la fenetre n'a aucun pixel de tuile (parmi les lignes 0-149 : segments B, b_s /
// b_e) : montrees depuis un petit ruban du fond seul (fondb), que le defilement materiel decale ; il n'y a qu'une colonne a
// y ecrire tous les 16 px du fond. Autres lignes : recopiees dans le ruban par le Blitter (souter_fond2,
// src/compo_sout.s), sauf si le fond y est deja a sa place (camera immobile : les objets sont effaces avec leur fond)
struct f2_liste_t { s16 lo, hi; u8 reste[4 + 11 * 12 + 21 * 10 + 2]; };	// (compo_sout.s : FC_xx)
struct f2_scan_t { const u8 *gt, *td; const u16 *rang; const u8 *col; f2_liste_t *out; s16 imp, libre; };
struct f2_morceau_t { const f2_liste_t *lis; u8 *dst; const u8 *src; s16 n, ly; };
struct so_fond2_t { s16 nb, s; f2_morceau_t r[2 * B_MAX + 12]; };
static const int B2_MIN = 16;					// (une entree de liste : ~800 cycles par VBL)
static bool f2_ok[NB_TAMPONS];
static bool fb_ok[NB_TAMPONS];
static void fondb_suivre(s16 b, s16 fcol)		// ruban du fond seul : colonnes entrees depuis la derniere image du tampon
{
	static s16 a_k[NB_TAMPONS], a_g[NB_TAMPONS];
	s16 g = fcol >> 4, d = (s16)(g - a_g[b]), k;
	if (d > 10)
		d -= 20;
	if (d < -10)
		d += 20;
	k = a_k[b] + d;
	s16 ja, jz;									// colonnes [ja, jz) de la fenetre a ecrire
	if (!fb_ok[b] || d > 3 || d < -3 || k < 0 || k > FB_MARGE)
	{
		k = FB_MARGE / 2;
		ja = 0;
		jz = NG;
	}
	else if (d >= 0)
	{
		ja = NG - d;
		jz = NG;
	}
	else
	{
		ja = 0;
		jz = -d;
	}
	for (s16 j = ja; j < jz; j++)
		souter_f2_colonne(fond2 + 4 * (g + j), fondb[b] + 8 * (k + j), FB_LIGNES);
	fb_ok[b] = true;
	a_k[b] = k;
	a_g[b] = g;
	fen_qb = 16 * k + (fcol & 15);
}

// fond colle : liste de la rangee rg pour les colonnes entrees [pl_a, pl_z) seules (comme souter_f2_rangee :
// compo_sout.s fs_groupe, fs_suite ; FC_SP, FC_MEL)
static void f2_colonnes(f2_liste_t &o, s16 rg, s16 w0)
{
	static const u8 lignes[22] = { 25, 22, 11, 7, 5, 4, 3, 3, 2, 2, 2, 2, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1 };	// (f2_lignes)
	s16 *d = (s16 *)o.reste;
	u8 *m = o.reste + 136;
	s16 deb = -1;
	for (s16 w = pl_a; w <= pl_z; w++)
	{
		u8 code = 1;
		const u8 *g = 0;
		u8 t = 0;
		if (w < pl_z)
		{
			t = carte[(w >> 1) * SO_RANGEES + rg];
			g = gtypes + 8 * t + 4 * (w & 1);
			code = g[0];
		}
		s16 x = w - w0;
		if (code != 1)							// (vide ou melange : dans une suite)
		{
			if (deb < 0)
				deb = x;
			if (code >= 2)
			{
				m[0] = g[1];
				m[1] = g[2];
				*(s16 *)(m + 2) = (s16)(8 * x);
				*(const u8 **)(m + 4) = (const u8 *)tdata + 600L * rang[t] + 12 * (w & 1);
				*(s16 *)(m + 8) = (s16)(2 * (code - 2));
				m += 10;
			}
		}
		else if (deb >= 0)						// (plein, ou la fin : la suite [deb, x))
		{
			s16 n = x - deb;
			d[0] = n;
			d[1] = lignes[n];
			d[2] = (s16)(168 - 4 * n);
			d[3] = (s16)(168 + 8 - 8 * n);
			d[4] = (s16)(4 * deb);
			d[5] = (s16)(8 * deb);
			d += 6;
			deb = -1;
		}
	}
	d[0] = 0;
	*(s16 *)m = 0;
}
static const s16 lis_vide[72] = { 25, 0, 21, 1, 84, 8 };	// (une suite de 21 groupes, aucun melange :
												//  compo_sout.s FC_SP, FC_MEL ; lu jusqu'au mot 70, le 0 qui finit les melanges)
static void fond2_dessiner(s16 b, s16 cam, s16 y0, s16 fcol)
{
	static s16 a_cam[NB_TAMPONS], a_y[NB_TAMPONS], a_f[NB_TAMPONS];
	static u16 a_v[NB_TAMPONS];
	static f2_liste_t lis[9];					// listes des rangees rg0 a rg0 + 8 (lis[rangee % 9])
	static s16 l_rg[9], l_w0 = -1000;
	static so_fond2_t p;
	static u16 l_v;
	nb_b = 0;
	bool sans_b = false, expl = false;
#if LOGIQUE
	if (a_puits || ch_noir)						// (fond noir : deja la, ecrit avec les groupes qui entrent)
	{
		f2_ok[b] = false;
		return;
	}
	sans_b = t_bord != 0;						// (teleporteur : image decalee, tout dans le ruban)
	expl = g_expl != 0;
#endif
	s16 w0 = cam >> 4, cf = (s16)((16 * w0 - cam + fcol + 640) % 320);	// colonne du fond au debut du groupe w0
	s16 rg0 = y0 / 25, ly0 = y0 - 25 * rg0, nr = (s16)((ly0 + FH + 24) / 25);
	if (F2_INCR && f2_colle && f2_ok[b] && pl_col && a_y[b] == y0 && a_v[b] == decor_ver && !expl && !sans_b)
	{											// fond colle : le reste du ruban est deja bon ; seulement les colonnes
		a_cam[b] = cam;							//  entrees (pleins), listes faites ici pour elles seules
		a_f[b] = fcol;
		if (pl_a >= pl_z)
			return;
		so_fond2_t &q = p;						// (les tampons de la composition entiere : listes rendues invalides)
		q.s = cf & 15;
		const u8 *src = fond2 + 4 * (cf >> 4);
		s16 rg = rg0, ly = ly0, pos = (s16)(25 * (rg % 9) + ly), nb = 0;
		for (s16 l = 0; l < FH; )
		{
			s16 n = 25 - ly;
			if (n > FH - l)
				n = FH - l;
			f2_liste_t &c = lis[rg % 9];
			l_rg[rg % 9] = -1;
			f2_colonnes(c, rg, w0);
			f2_morceau_t &r = q.r[nb++];
			r.lis = &c;
			r.dst = ruban[b] + (u16)(RUBAN_LIGNE * pos) + 8 * w0;
			r.src = src;
			r.n = n;
			r.ly = ly;
			src += (u16)(S2P_LIGNE * n);
			l += n;
			pos += n;
			if (pos == R)
				pos = 0;
			ly = 0;
			rg++;
		}
		q.nb = nb;
		PROF(5, souter_fond2(&q));
		return;
	}
	if (l_w0 != w0 || l_v != decor_ver)
		for (s16 k = 0; k < 9; k++)
			l_rg[k] = -1;
	l_w0 = w0;
	l_v = decor_ver;
	static f2_scan_t sc;
	for (s16 r = rg0; r < rg0 + nr; r++)
	{
		s16 k = r % 9;
		if (l_rg[k] == r)
			continue;
		l_rg[k] = r;
		sc.gt = gtypes;
		sc.td = (const u8 *)tdata;
		sc.rang = rang;
		sc.col = carte + (w0 >> 1) * SO_RANGEES + r;
		sc.out = &lis[k];
		sc.imp = w0 & 1;
		PROF(4, souter_f2_rangee(&sc));
	}
	bool rb = fondb[b] != 0;					// (ruban du fond seul : l'arbre et le puits ; pas au chateau ni au jetpack,
	if (rb)										//  faute de memoire, ou il gagne peu)
		PROF(6, fondb_suivre(b, fcol));
	// segments B
#if MODE_B2
	if (!rb)
		;
	else if (expl)									// explosion : lignes 0-149 de la fenetre, le fond seul
	{
		nb_b = 1;
		b_s[0] = Y_DECOR;
		b_e[0] = Y_DECOR + EB_SOL;
	}
	else if (!sans_b)
	{
		static const s16 FIN_B = Y_DECOR + FB_LIGNES;
		s16 s0 = Y_DECOR, der = Y_DECOR, L = Y_DECOR - ly0;	// s0 : debut de la suite de lignes sans tuile ; L : ligne de
		for (s16 r = rg0; r <= rg0 + nr; r++, L += 25)		//  l'ecran de la ligne 0 de la rangee
		{
			s16 eb, suite;
			if (r < rg0 + nr)
			{
				const f2_liste_t &l = lis[r % 9];
				if (l.hi == 0)					// (aucun pixel)
					continue;
				eb = L + l.lo;
				suite = L + l.hi;
			}
			else
				eb = suite = H;
			if (eb > FIN_B)
				eb = FIN_B;
			s16 sb = s0;
			s0 = suite > Y_DECOR ? suite : Y_DECOR;
			while (proche(sb, der) || proche(sb, BANDES_Y[0]) || proche(sb, BANDES_Y[1]))
				sb++;
			while (proche(eb, BANDES_Y[0]) || proche(eb, BANDES_Y[1]))
				eb--;
			if (eb - sb < B2_MIN || nb_b == B_MAX)
				continue;
			b_s[nb_b] = sb;
			b_e[nb_b++] = eb;
			der = eb;
		}
	}
#endif
#ifndef SANS_SAUT
	if (f2_ok[b] && a_cam[b] == cam && a_y[b] == y0 && a_f[b] == fcol && a_v[b] == decor_ver && !expl)
		return;
#endif
	f2_ok[b] = !expl && !sans_b;
	a_cam[b] = cam;
	a_y[b] = y0;
	a_f[b] = fcol;
	a_v[b] = decor_ver;
	p.s = cf & 15;
	const u8 *src = fond2 + 4 * (cf >> 4);
	s16 rg = rg0, ly = ly0, pos = (s16)(25 * (rg % 9) + ly), nb = 0, ib = 0;
	bool ex = expl && !rb;						// explosion sans ruban du fond seul : lignes 0-149 effacees, puis le fond
	if (ex)										//  seul (liste sans tuile)
		prec_w[b] = -1000;						// (tout recompose a l'image suivante)
	for (s16 l = 0; l < FH; )					// l : ligne de la fenetre
	{
		s16 n = 25 - ly;
		if (n > FH - l)
			n = FH - l;
		bool lv = false;
#if LOGIQUE
		if (ex && l < EB_SOL)
		{
			lv = true;
			if (n > EB_SOL - l)
				n = EB_SOL - l;
		}
#endif
		while (ib < nb_b && b_e[ib] - Y_DECOR <= l)
			ib++;
		bool mb = ib < nb_b && b_s[ib] - Y_DECOR <= l;
		if (ib < nb_b)							// (jusqu'au prochain changement de mode)
		{
			s16 z = (mb ? b_e[ib] : b_s[ib]) - Y_DECOR - l;
			if (n > z)
				n = z;
		}
		if (!mb)
		{
			f2_morceau_t &r = p.r[nb++];
			r.lis = lv ? (const f2_liste_t *)lis_vide : &lis[rg % 9];
			r.dst = ruban[b] + (u16)(RUBAN_LIGNE * pos) + 8 * w0;
			if (lv)
				copie_rect(fond_noir, 0, r.dst, RUBAN_LIGNE, 2 * NG, n);
			r.src = src;
			r.n = n;
			r.ly = ly;
		}
		src += (u16)(S2P_LIGNE * n);
		l += n;
		pos += n;
		if (pos == R)
			pos = 0;
		ly += n;
		if (ly == 25)
		{
			ly = 0;
			rg++;
		}
	}
	p.nb = nb;
#ifdef F2_COMPTE								// (mesure : groupes-lignes copies, groupes melanges, passes ; m $3c0)
	{
		volatile s32 *c = (volatile s32 *)0x3c0;
		static s16 pc, py, pf;
		s16 rel = (s16)(((fcol - cam) % 320 + 640) % 320);
		c[5] += cam != pc;						// ($3d4 : camera x changee, $3d8 : y changee, $3dc : fond / decor change)
		c[6] += y0 != py;
		c[7] += rel != pf;
		pc = cam; py = y0; pf = rel;
		c[0]++;
		for (s16 i = 0; i < nb; i++)
		{
			const f2_morceau_t &r = p.r[i];
			const u8 *q = (const u8 *)r.lis + 4;
			for (; *(const s16 *)q; q += 12)
				c[1] += (s32)*(const s16 *)q * r.n;
			q = (const u8 *)r.lis + 4 + 11 * 12 + 4;
			for (; *(const s16 *)q; q += 10)
			{
				s16 a = q[0] > r.ly ? q[0] : r.ly, z = q[1] < r.ly + r.n ? q[1] : r.ly + r.n;
				if (z > a)
				{
					s16 cd = *(const s16 *)(q + 8) >> 1, p0 = cd % 3, p1 = cd / 3;
					c[2]++;
					c[3] += (p0 == 2 ? 2 : 1) + (p1 == 2 ? 2 : 1);
					c[4] += z - a;
				}
			}
		}
	}
#endif
	PROF(5, souter_fond2(&p));
}
#endif

// fcol : colonne du fond au pixel 0 de l'ecran (0-319)
static void composer_fenetre(s16 b, s16 cam, s16 y0, s16 fcol)
{
	paquet_suivre();							// (1 Mo : le paquet de la zone, s'il vient de changer)
	s16 w0 = cam >> 4;
	s16 cf = (s16)((16 * w0 - cam + fcol + 640) % 320);	// colonne du fond au debut du groupe w0
#if FOND_COLLE
	s16 yf = (s16)((y0 + fc_dy) % FOND_PERIODE);	// (ligne du fond en haut de la fenetre)
	fen_yf = yf;
	fen_col = (s16)(8 * (cf >> 4));
#if FOND_COLLE == 2
	const u8 *fv = fond + (u32)FOND_LIGNE * yf + 8 * (cf >> 4);	// (cf : multiple de 16, version 0)
#else
	const u8 *fv = fond + (u32)FOND_LIGNE * (FH + yf) + 8 * (cf >> 4);
#endif
	const u8 *fv_id = fond + 8 * (cf >> 4) + (s32)FOND_LIGNE * fc_dy;	// (le meme fond pour toute ligne du monde, quel
																	//  que soit y0 ; fc_dy : apres un saut de camera)
#else
	const u8 *fv = fond + (u32)FOND_LIGNE * FH * (cf & 15) + 8 * (cf >> 4);
	const u8 *fv_id = 0;
#endif
#ifdef SOUT2P
	fv = fond_noir;								// (les groupes qui entrent : sur du noir ; le fond : fond2_dessiner)
	fv_id = 0;
#endif
#if LOGIQUE
	if (a_puits || ch_noir)						// le puits : fond noir (couleurs du playfield 2 noires) ; le chateau sans la
	{											//  torche (obscurite)
		fv = fond_noir;							// (1 Mo : une ligne nulle, relue : pas 0)
		fv_id = 0;
	}
#endif
	if (!fv_id)
		fv_id = fv;
	// Lignes deja justes dans le ruban de ce tampon (sautees a la composition, comme un segment B) : une ligne de l'anneau
	// garde le decor de sa ligne du monde tant qu'elle reste visible (les objets y sont effaces par leur sauvegarde) ;
	// il suffit que le fond derriere elle n'ait pas change : camera, colonne du fond et ligne du haut identiques a la
	// derniere image du tampon (heros immobile : combats), ou le puits (fond noir et fixe : un simple defilement
	// vertical, seules les lignes nouvelles sont composees). Sauf : carte changee (decor_ver), teleporteur, explosion
	// (lignes en mode B), et les rangees des tuiles animees changees (composees).
	s16 deja_n = 0, deja_s[B_MAX], deja_e[B_MAX];	// lignes d'ecran [deja_s, deja_e) deja justes
#if LOGIQUE
	{
		static s16 pu_y[NB_TAMPONS], pu_cam[NB_TAMPONS], pu_f[NB_TAMPONS];
		static const u8 *pu_fv[NB_TAMPONS];
		static u16 pu_v[NB_TAMPONS];
		static bool pu_ok[NB_TAMPONS];
		#ifdef SANS_SAUT
		bool ok = false;						// (verification : tout recomposer a chaque image)
#else
		bool ok = pu_ok[b] && pu_v[b] == decor_ver && pu_fv[b] == fv_id && !t_bord && !g_expl && !cles_invalides;
#endif
		s16 ca = 0, cz = 0;						// lignes du monde communes
		if (ok && (a_puits || FOND_COLLE) && (FOND_COLLE ? (pu_cam[b] >> 4) == (cam >> 4) : pu_cam[b] == cam)
			&& y0 - pu_y[b] < FH && pu_y[b] - y0 < FH)
		{
			ca = y0 > pu_y[b] ? y0 : pu_y[b];
			cz = y0 < pu_y[b] ? y0 + FH : pu_y[b] + FH;
		}
		else if (ok && pu_cam[b] == cam && pu_y[b] == y0 && pu_f[b] == fcol)
		{
			ca = y0;
			cz = y0 + FH;
		}
		pu_ok[b] = !t_bord && !g_expl;
		pu_v[b] = decor_ver;
		pu_fv[b] = fv_id;
		pu_y[b] = y0;
		pu_cam[b] = cam;
		pu_f[b] = fcol;
		// moins les rangees des tuiles animees a redessiner dans ce tampon (visibles)
		u16 a_composer = 0;						// bit k : rangee y0 / 25 + k
		s16 r0 = y0 / 25;
		for (s16 k = 0; k < anim_n; k++)
		{
			if (anim_z[k] != zone_k || !(anim_sale[k] & (1 << b)))
				continue;
			s16 c = anim_i[k] / SO_RANGEES, r = anim_i[k] % SO_RANGEES - r0;
			if (2 * c + 2 > w0 && 2 * c < w0 + NG && r >= 0 && r < 16)
				a_composer |= 1 << r;
		}
		for (s16 y = ca; y < cz && deja_n < B_MAX; )
		{
			s16 r = y / 25 - r0, fin = 25 * (y / 25) + 25;
			if (fin > cz)
				fin = cz;
			if (!(a_composer & (1 << r)))
			{
				if (deja_n && deja_e[deja_n - 1] == Y_DECOR + y - y0)
					deja_e[deja_n - 1] = Y_DECOR + fin - y0;
				else
				{
					deja_s[deja_n] = Y_DECOR + y - y0;
					deja_e[deja_n++] = Y_DECOR + fin - y0;
				}
			}
			y = fin;
		}
	}
#endif
#if FOND_COLLE && !defined(FC_LENT)			// (FC_LENT : verification, tout recomposer a chaque image)
	{											// fond colle : tout est compose quand il entre (pleins) ; tout redessiner
		static const u8 *t_id[NB_TAMPONS];		//  si le fond (decalage, noir) ou la carte ont change
#ifdef SOUT2P
#if LOGIQUE
		bool noir = a_puits || ch_noir;			// (2 + 2 : les groupes qui entrent toujours sur du noir ; le fond dessine
#else											//  ou non, qui change : tout recomposer, l'ancien fond y resterait)
		bool noir = false;
#endif
		const u8 *id = noir ? fond_noir : fond2;
#else
		bool noir = fv == fond_noir;
		const u8 *id = noir ? fond_noir : fond + fc_dx + (s32)FOND_LIGNE * fc_dy;
#endif
		if (id != t_id[b])
			prec_w[b] = -1000;
		t_id[b] = id;
		s16 pw = prec_w[b], py = prec_y[b];
		fc_complet = w0 - pw >= NG || pw - w0 >= NG || y0 - py >= FH || py - y0 >= FH;
		if (fc_complet)							// redessin complet (depart, autre jeu de tuiles, autre fond) : les pleins
			fc_complets++;						//  (souter_pleins) puis la composition par le code compile, plus rapides
		{
			deja_n = 1;							// sinon aucune ligne a composer a chaque image
			deja_s[0] = Y_DECOR;
			deja_e[0] = Y_DECOR + FH;
		}
	}
#endif
	fond_fen = fv;
	fen_noir = fv == fond_noir;
	fen_w0 = w0;
	fen_y0 = y0;
	fen_q = fcol;
	PROF(13, heros_effacer(b));
#if FOND_COLLE && !defined(FC_LENT)
	fc_tous = true;
#endif
	PROF(0, pleins(b, w0, y0));
#if FOND_COLLE && !defined(FC_LENT)
	fc_tous = true;
	for (s16 k = 0; k < sale_n; )				// cases de la carte changees (carte_ecrire) : dans ce tampon
	{
		if (sale_m[k] & (1 << b))
		{
			sale_m[k] &= ~(1 << b);
			s16 c = (s16)(sale_i[k] / SO_RANGEES), r = (s16)(sale_i[k] % SO_RANGEES);
			s16 wa = 2 * c, wz = wa + 2, ya = 25 * r, yz = ya + 25;
			if (wa < w0)
				wa = w0;
			if (wz > w0 + NG)
				wz = w0 + NG;
			if (ya < y0)
				ya = y0;
			if (yz > y0 + FH)
				yz = y0 + FH;
			pleins_rect(b, wa, wz, ya, yz);
		}
		if (!sale_m[k])
		{
			sale_i[k] = sale_i[--sale_n];
			sale_m[k] = sale_m[sale_n];
		}
		else
			k++;
	}
#endif
#ifdef SOUT2P
	if (!fc_complet)							// (cases visibles changees : leur fond aussi)
		for (s16 k = 0; k < anim_n; k++)
			if (anim_z[k] == zone_k && (anim_sale[k] & (1 << b)))
			{
				s16 c = (s16)(anim_i[k] / SO_RANGEES), r = (s16)(anim_i[k] % SO_RANGEES);
				if (2 * c + 2 > w0 && 2 * c < w0 + NG && 25 * r + 25 > y0 && 25 * r < y0 + FH)
					f2_ok[b] = false;
			}
#endif
#if LOGIQUE
	tuiles_animees_dessiner(b, w0, y0);
#endif
	nb_b = 0;
#if LOGIQUE && !defined(SOUT2P)
	if (g_expl)									// explosion : les lignes 0-149 de la fenetre recoivent le fond seul (les
	{											//  autres versions : en mode B) ; tout est recompose a l'image suivante
		prec_w[b] = -1000;
		for (s16 L = Y_DECOR; L < Y_DECOR + EB_SOL; )
		{
			s16 p = (s16)((y0 + L - Y_DECOR) % R), n = Y_DECOR + EB_SOL - L;
			if (p + n > R)
				n = R - p;						// (fin de l'anneau)
			const u8 *f;
			s16 pas, nb;
			fond_bande(y0 + L - Y_DECOR, y0 + L - Y_DECOR + n, &f, &pas, &nb);	// (une bande du miroir)
			if (fen_noir)
			{
				f = fond_fen;
				pas = 0;
				nb = n;
			}
			copie_rect(f, pas, ruban[b] + (u16)(RUBAN_LIGNE * p) + 8 * w0, RUBAN_LIGNE, 2 * NG, nb);
			L += nb;
		}
	}
#endif
#ifdef SOUT2P
	PROF(1, fond2_dessiner(b, cam, y0, fcol));
#endif
	PROF(8, heros_dessiner(b, cam, y0));
	PROF(10, bandeau_dessiner(b));
	image_compte++;
	// lignes 0 et 1 de l'anneau recopiees apres sa fin (changement d'adresse retarde ; apres le heros)
	u32 *s = (u32 *)(ruban[b] + 8 * w0), *d = (u32 *)(ruban[b] + (u16)(RUBAN_LIGNE * R) + 8 * w0);
	for (s16 k = 0; k < 2 * RUBAN_LIGNE / 4; k++)
		d[k] = s[k];
}

// ---------------------------------------------------------------------------------------------------------------------
//	Liste d'affichage (src/liste.s ; generateur repris de plaine.cpp)

static const int LISTE_ENTETE = 10;
static const int LISTE_MOTS = 3200;			// (au plus ~50 entrees de 54 mots au plus)
static u16 *listes[NB_TAMPONS];						// (LISTE_MOTS chacune : allouees au depart)

// Entrees de la liste : ligne 16 (debut du souterrain), bandes de couleurs, debuts et fins des segments B, et fin de
// l'anneau dans un segment A (lignes 0 et 1 de l'anneau recopiees apres sa fin : le changement d'adresse peut venir
// 0 a 2 lignes apres la fin de l'anneau, pas a une ligne d'une autre entree).
enum { E_VIDEO = 1, E_BANDE1 = 2, E_BANDE2 = 4, E_BANDE0 = 8 };

// teleporteur : lignes noires (index 0) en haut et en bas de la fenetre (t_bord <= 92)
static u16 *noir_lignes;								// (92 * RUBAN_LIGNE + 16 octets nuls : alloues au depart)

static void preparer_liste(s16 b, s16 cam, s16 y0)
{
#if LOGIQUE
	s16 tb = t_bord;							// teleporteur : t_bord lignes noires en haut, image decalee d'autant,
#else											//  t_bord lignes noires en bas
	s16 tb = 0;
#endif
	s16 Hf = H - tb;							// fin de l'image
	s16 by[2] = { (s16)(BANDES_Y[0] + tb), (s16)(BANDES_Y[1] + tb) };
	u16 *l = listes[b];
	while (liste_armee == (u8 *)l) { }
	s16 w0 = cam >> 4;
	u8 hs_a = cam & 15, lw_a = hs_a ? 0 : 4;
#ifdef SOUT2P
	s16 qq = fen_qb;
#else
	s16 qq = fen_q;								// mode B : fond (version 0) a la colonne qq
#endif
	u8 hs_b = qq & 15, lw_b = hs_b ? (FB_LIGNE - 168) / 2 : (FB_LIGNE - 160) / 2;
	const u8 *fb = fondb[b] + 8 * (qq >> 4);
#ifdef SOUTER_OVL
	ev_t *ev = ovl_ev;
#else
	static ev_t ev[3 * B_MAX + 8];
#endif
	s16 n = 0;
	// sources des segments : A depuis la ligne 16 (ou la fin d'un segment B), B ; plus les bandes
	s16 ib = 0;
	s16 L = Y_DECOR;
	if (tb)
	{
		ev_t &e = ev[n++];
		e.y = L;
		e.f = E_VIDEO;
		e.adr = (u32)noir_lignes;
		e.pas = RUBAN_LIGNE;
		e.hs = 0;
		e.lw = 4;
		L += tb;
	}
	while (L < Hf)
	{
		bool mode_b = ib < nb_b && b_s[ib] == L;
		ev_t &e = ev[n++];
		e.y = L;
		e.f = E_VIDEO;
		if (mode_b)
		{
			e.adr = (u32)fb + FB_LIGNE * fondb_rangee(fen_y0, L);
			e.pas = FB_LIGNE;
			e.hs = hs_b;
			e.lw = lw_b;
			L = b_e[ib++];
			continue;
		}
		s16 p = (s16)((y0 + L - Y_DECOR - tb) % R);
		e.adr = (u32)ruban[b] + (u16)(RUBAN_LIGNE * p) + 8 * w0;
		e.pas = RUBAN_LIGNE;
		e.hs = hs_a;
		e.lw = lw_a;
		s16 fin = ib < nb_b ? b_s[ib] : Hf;		// fin du segment A
		s16 wl = L + (R - p);					// ligne qui lirait la position R de l'anneau
		if (wl + 2 < fin)						// changement d'adresse necessaire (sinon : positions R, R + 1)
		{
			s16 j = wl;
			for (s16 d = 0; d < 3; d++)
			{
				j = wl + d;
				if (!proche(j, L) && !proche(j, by[0]) && !proche(j, by[1]) && !proche(j, fin))
					break;
			}
			ev_t &w = ev[n++];
			w.y = j;
			w.f = E_VIDEO;
			w.adr = (u32)ruban[b] + (u16)(RUBAN_LIGNE * (j - wl)) + 8 * w0;
			w.pas = RUBAN_LIGNE;
			w.hs = hs_a;
			w.lw = lw_a;
		}
		L = fin;
	}
	if (tb)
	{
		ev_t &e = ev[n++];
		e.y = Hf;
		e.f = E_VIDEO;
		e.adr = (u32)noir_lignes;
		e.pas = RUBAN_LIGNE;
		e.hs = 0;
		e.lw = 4;
	}
	// bandes de couleurs : fusionnees avec une entree de la meme ligne, sinon inserees (ordre des lignes)
	for (s16 k = 0; k < 2; k++)
	{
		s16 yb = by[k];
		if (yb >= Hf)							// (teleporteur : dans les lignes noires du bas)
			continue;
		s16 i = 0;
		while (i < n && ev[i].y < yb)
			i++;
		if (i < n && ev[i].y == yb)
		{
			ev[i].f |= k ? E_BANDE2 : E_BANDE1;
			continue;
		}
		for (s16 j = n; j > i; j--)
			ev[j] = ev[j - 1];
		n++;
		ev[i].y = yb;
		ev[i].f = k ? E_BANDE2 : E_BANDE1;
	}
	static so_liste_t sl;
	sl.l = l;
#ifdef SOUT2P
	sl.libre = 1;								// (couleurs 1-7 dans leurs places 2 + 2)
#endif
	sl.ev = ev;
	sl.n = n;
	sl.pal1 = pal_b[b][1];
	sl.pal2 = pal_b[b][2];
	sl.src = (u32)bandeau[b];
	sl.pal0 = pal_b[b][0];
	ev[0].f |= E_BANDE0;						// ligne 16 : couleurs de la bande 0 (le bandeau a les siennes)
	sl.pas = BANDEAU_LIGNE;
	sl.rien = (u32)liste_rien;
	souter_liste(&sl);
	*(u32 *)&l[8] = (u32)pal_bandeau[b];		// palette de la ligne 0 : le bandeau (et les places 8-15 de l'ecran)
}

// fenetre bornee a la carte et a ses bordures (une position hors de la carte ne doit pas faire lire ailleurs ; le heros
// peut y aller la ou la carte n'a pas de mur : bord droit des rangees du bas)
static const s16 CAM_MIN_B = -32 * (SO_COLS_G - 1);
#define CAM_MAX_B (32 * (so_cols + SO_COLS_D - 12))
static const s16 Y_MAX_B = (SO_RANGEES - 8) * 25;

static void composer(s16 b, s16 cam, s16 y0, s16 fcol)
{
	if (cam < CAM_MIN_B)
		cam = CAM_MIN_B;
	if (cam > CAM_MAX_B)
		cam = CAM_MAX_B;
	if (y0 < 0)
		y0 = 0;
	if (y0 > Y_MAX_B)
		y0 = Y_MAX_B;
#if FOND_COLLE
#ifndef SOUT2P
	fond_suivre(cam, y0);
	fcol = (s16)(((cam + fc_dx) % 320 + 320) % 320);
#endif
#endif
	for (s16 k = 0; k < 3; k++)					// couleurs des bandes de cette image
	{
		u16 *p = pal_b[b][k];
		for (s16 c = 0; c < 16; c++)
			p[PL(c)] = pal[c];
#if LOGIQUE
		const u16 *a = apal + 7 * (eclair_blanc && k < 2 ? a_blanc : a_bandes[k]);	// (eclair : bandes 0-1 blanches)
		for (s16 c = 0; c < 7; c++)
			p[PL(1 + c)] = a[c];
#endif
	}
#if LOGIQUE
	static const u16 so_dyn[][2] = SO_DYN;		// (objets en sprites : goutte, boule, boule en feu, projectile)
	const u16 *c = 0;							// places 8 et 14 (lignes 0-199) : couleurs des gouttes, sinon de la
	if (gouttes)								//  creature active, sinon de la boule, sinon du projectile
		c = so_dyn[0];
	else if (m_actif)
		c = cr_coul(m_rang);
	else if (b_etat && s_rang == 0x26)
		c = so_dyn[b_img < 5 ? 1 : 2];
	else if (p_actif)
		c = so_dyn[3];
	if (c)
	{
		pal_bandeau[b][PL(8)] = c[0];
		if (!a_chateau)							// (chateau : place 14 fixe, la couleur claire de l'arme)
			pal_bandeau[b][PL(14)] = c[1];
	}
	if (a_chateau)
		pal_bandeau[b][PL(14)] = pal[14];
	if (flash && !mort)							// heros touche : silhouette blanche (place 14, comme le pagne de la
		pal_bandeau[b][PL(FLASH_COUL)] = 0xfff;		//  plaine) ; la 2e couleur de la creature l'est aussi, 5 ticks
#endif
#if LOGIQUE
	tuiles_animees();
#endif
	composer_fenetre(b, cam, y0, fcol);
	PROF(2, preparer_liste(b, cam, y0));
#ifdef ETALON
	PROF(7, boucle_etalon(10000));				// (essai : 120000 cycles sans interruption = 0.75 VBL)
#endif

}

// image du heros (prototype : pas encore la logique du jeu) : echelle si on monte ou descend (26-30 en aller-retour,
// une tous les 4 ticks, ECHELLE_TICKS de beast-falcon), course (1-6, une tous les 5 ticks : ANIM_TICKS de jeu.inl)
// si on avance, sinon debout ; retournee vers la gauche
static void heros_tick(s16 dx, s16 dy)
{
	static s16 dir = 1, action = 0, t = 0;
	s16 a = dy ? 2 : dx ? 1 : 0;
	if (a != action)
	{
		action = a;
		t = 0;
	}
	if (dx)
		dir = dx > 0 ? 1 : -1;
	static const s8 echelle[8] = { 24, 25, 26, 27, 28, 27, 26, 25 };
	if (a == 2)
		heros_img = echelle[(t >> 2) & 7];
	else
		heros_img = (a ? 1 + (t / 5) % 6 : 0) + (dir < 0 ? SO_HEROS_RET : 0);
	t++;
}

// colonne du fond au pixel 0 de l'ecran : logique : s_fond_p de la fenetre de l'original (pixel 0 a l'ecran x 16) ;
// camera libre : camera / 2
static inline s16 fond_col(s16 cam)
{
#ifdef SOUT2P
	if (f2_colle)								// (jetpack : le fond suit le decor, colonne du groupe w0 multiple de 16)
		return (s16)(((cam % 320) + 320) % 320);
#endif
#if FOND_COLLE && !defined(SOUT2P)
	return (s16)(((cam % 320) + 320) % 320);	// (le fond suit le decor : colonne du groupe w0 multiple de 16)
#elif LOGIQUE
	(void)cam;
	return (s16)((s_fond_p + 320 - 16) % 320);
#else
	return (s16)((cam >> 1) % 320);
#endif
}

// commandes : joystick (port 1), joypad du port A (src/joypad.h) ou clavier (fleches, Espace = feu)
#include "joypad.h"
static u8 __attribute__((unused)) commandes()
{
	clavier_suivi();								// (octet du clavier perdu : etat des joysticks redemande)
	u8 j = joy1;
	if (key_states[0x48])
		j |= J_HAUT;
	if (key_states[0x50])
		j |= J_BAS;
	if (key_states[0x4b])
		j |= J_GAUCHE;
	if (key_states[0x4d])
		j |= J_DROITE;
	if (key_states[0x39])
		j |= J_FEU;
	pad_lire();									// joypad du port A (src/joypad.h) : directions, A = feu, B = saut,
	j |= pad_dir;								//  C = saut puis coup de pied (feu une fois en l'air)
	if (pad_boutons & (PAD_B | PAD_C))
		j |= J_HAUT;
	if ((pad_boutons & PAD_C) && saut)
		j |= J_FEU;
	if ((j & (J_GAUCHE | J_DROITE)) == (J_GAUCHE | J_DROITE))
		j &= ~J_GAUCHE;
	return j;
}
#include "commandes.h"

static void montrer(s16 b)
{
#if !BENCH
	u32 ta = prof_temps();
	while (liste_attente) { }
	prof[11] += prof_temps() - ta;
#endif
	liste_attente = (u8 *)listes[b];
}

static s16 tampon_libre(s16 b)
{
	for (;;)
	{
		b = b + 1 == NB_TAMPONS ? 0 : b + 1;
		u8 *l = (u8 *)listes[b];
		// (l'attente d'abord : si le VBL arme l'image en attente entre les deux lectures, ce tampon-la a deja ete ecarte
		// comme en attente ; dans l'autre ordre, il passait pour libre : dessin dans le tampon affiche, puis
		// preparer_liste bloque en attendant qu'il ne le soit plus. Rare en triple tampon, mais possible : jeu fige)
		if (l != liste_attente && l != liste_armee)
			return b;
	}
}

static int echec(const char *m)
{
#ifdef SOUTER_MODULE
	(void)m;									// (jeu complet : le jeu affiche l'erreur)
#else
	printf("%s\r\n", m);
	Crawcin();
#endif
	return -1;
}

#if SON && defined(PROFIL)
static u32 son_temps, son_vbls;					// (profil : temps passe dans son_vbl, VBL comptees)
static void son_vbl_mesure()
{
	u32 t0 = prof_temps();
	son_vbl();
	son_temps += prof_temps() - t0;
	son_vbls++;
}
#endif
#if SON
// son des souterrains : lecteur original (SONPUITS.BIN) et ses corrections (SONPUITS.COR), voir src/son.s
static u8 *son_image, *son_corr, *son_tampons;
static long son_t_corr;

static bool charger_son(char f)					// (initiale du fichier : C chateau, sa banque SONCHAT ; J jetpack, SONJET)
{
	long t;
	son_image = lire_fichier(f == 'C' ? "SONCH1M.BIN" : f == 'J' ? "SONJE1M.BIN" : "SONPU1M.BIN", &t);
	son_corr = lire_fichier(f == 'C' ? "SONCHAT.COR" : f == 'J' ? "SONJET.COR" : "SONPUITS.COR", &son_t_corr);
#ifdef SOUTER_OVL
	son_tampons = ovl->son_tampons;				// (module charge a la demande : les tampons du son du jeu)
#else
	u8 *m = (u8 *)alloc(2 * 2048 + 65 * 256 + 16);	// (src/son.s : anneau DMA, tables de volume)
	son_tampons = m ? (u8 *)(((u32)m + 1) & ~1) : 0;
#endif
	return son_image && son_corr && son_tampons;
}
#endif

// tampons d'image (rubans, fond noir, bandeaux, sauvegardes, listes...) ; module charge a la demande (1 Mo) : apres la
// fin de l'ecran de chargement, qui occupe le haut du tas pendant la lecture (souterrain, plaine.cpp)
static bool tampons_allouer()
{
	for (s16 b = 0; b < NB_TAMPONS; b++)
	{
		u8 *m = (u8 *)alloc(ruban_taille() + 512);
		if (!m)
			return false;
		ruban[b] = (u8 *)(((u32)m + 256 + 255) & ~255);	// (256 octets avant : fenetre qui commence avant la colonne 0)
	}
	for (s16 b = 0; b < NB_TAMPONS; b++)
	{
		if (!b)
		{
			static const int NOIR = 11 * SO_RANGEES > FOND_LIGNE ? 11 * SO_RANGEES : FOND_LIGNE;	// (SOUT2P : aussi 11
			fond_noir = (u8 *)alloc(NOIR);		//  colonnes de tuiles vides) ; (1 Mo : une ligne, relue : so_pleins_t.pas = 0)
			if (!fond_noir)
				return false;
			memset(fond_noir, 0, NOIR);
		}
		fondb[b] = 0;							// (1 Mo : pas de mode B ; SOUT2P : peut-etre, a la fin)
#ifdef SOUT2P
		fb_ok[b] = f2_ok[b] = false;
#endif
	}
	for (s16 b = 0; b < NB_TAMPONS; b++)
	{
		u8 *m = (u8 *)alloc(BANDEAU_LIGNE * Y_DECOR + 256);
		if (!m)
			return false;
		bandeau[b] = (u8 *)(((u32)m + 255) & ~255);
		memset(bandeau[b], 0, BANDEAU_LIGNE * Y_DECOR);
	}
	for (s16 b = 0; b < NB_TAMPONS; b++)
	{
		sauve[b] = (u8 *)alloc(SAUVE_TAILLE);
		listes[b] = (u16 *)alloc(2L * LISTE_MOTS);
		if (!sauve[b] || !listes[b])
			return false;
	}
	masque_tampon = (u16 *)alloc(2L * NG * SO_FH);
	if (!masque_tampon)
		return false;
	if (fichier_initiale == 'S')				// (1 Mo : le teleporteur n'est que dans l'arbre ; pas au chateau ni au jetpack)
	{
		noir_lignes = (u16 *)alloc(92L * RUBAN_LIGNE + 16);
		if (!noir_lignes)
			return false;
		memset(noir_lignes, 0, 92L * RUBAN_LIGNE + 16);
	}
#ifdef SOUT2P
	bool fb_sans = false;
	if (MODE_B2 && (fichier_initiale == 'S' || FB_PARTOUT))	// rubans du fond seul (mode B) : seulement si le tas garde ensuite de
	{											//  quoi finir le niveau (FB_RESERVE : le plus haut atteint dans l'arbre et le
		static const s32 FB_TAILLE = (s32)FB_LIGNES * RUBAN_LIGNE + 8 * (FB_MARGE + 2);	//  puits, moins la position ici, et
#ifdef SOUTER_OVL									//  une marge) ; sinon, comme au chateau et au jetpack :
		void *essai = alloc(NB_TAMPONS * FB_TAILLE + FB_RESERVE);	//  tout dans le ruban (meme image, un peu plus lent ;
		if (essai)								//  docs/version-1mo.md)
			mem_rendre(essai);
		else
			fb_sans = true;
		if (!fb_sans)
#endif
			for (s16 b = 0; b < NB_TAMPONS; b++)
			{
				fondb[b] = (u8 *)alloc(FB_TAILLE);
				if (!fondb[b])
					return false;
				memset(fondb[b], 0, FB_TAILLE);
			}
	}
#ifdef MEM_TAS
	*(volatile long *)0x240 = (long)alloc(4);	// (mesure : ou en est le tas apres les tampons, m $240 ; $244 : son debut)
#endif
#endif
	{
		static const u16 pb[8] = SO_BANDEAU_PAL;
		for (s16 b = 0; b < NB_TAMPONS; b++)
			for (s16 k = 0; k < 16; k++)
				pal_bandeau[b][PL(k)] = k < 8 ? pb[k] : pal[k];
	}
	return true;
}

#ifdef SOUTER_MODULE
static souter_param_t *so_param;				// (jeu complet : entree, energie, difficulte ; au retour : sortie, energie)
static u16 so_liste_noire[12];					// liste sans entree, palette noire : montree avant de rendre la main (le tas
static const u16 so_noir[16] = { 0 };			//  va etre reutilise)
#endif

// chargement, affichage, boucle : seul (SOUTER.PRG) jusqu'a Echap ; dans le jeu complet jusqu'a une sortie
static int souter_principal()
{
#ifndef SOUTER_MODULE
	g_tracked_allocation_ += (int)(&end);
	machinestate.configure();
#if defined(MSTE16) && MSTE16
	liste_mste();								// Mega STE : 16 MHz et cache (src/liste.s)
#endif
	printf("Souterrains (prototype STE) : chargement...\r\n");
	if (!bSTE)
		return echec("STE requis");
#endif
	const char *fichier = FICHIER;
#ifdef SOUTER_MODULE
#ifdef JET_MODULE
	so_param->entree = SO_ENTREE_JETPACK;		// (test du jeu complet : -DJET_MODULE : le jetpack, quelle que soit l'entree)
	so_param->lumiere = 1;
#endif
	if (so_param->entree == SO_ENTREE_CHATEAU)	// (chateau, jetpack : leurs donnees)
		fichier = "CHATEAU.BIN";
	if (so_param->entree == SO_ENTREE_JETPACK)
		fichier = "JETPACK.BIN";
#endif
	if (!charger(fichier))
		return echec("donnees des souterrains : lecture impossible");
#if SON
	if (!charger_son(fichier[0]))				// (CHATEAU.BIN, JETPACK.BIN : leurs banques)
		return echec("son des souterrains : lecture impossible");
#endif
#ifndef SOUTER_OVL
	if (!tampons_allouer())
		return echec("memoire insuffisante");
#endif
#if defined(SON_PREP_F) && SON
	{
		long t;
		son_prep_f = lire_fichier(SON_PREP_F, &t);	// (absent ou memoire pleine : mixeur d'origine)
	}
#endif
#ifndef SOUTER_MODULE
	printf("memoire libre : %ld octets\r\n", (long)Malloc(-1));
#endif

	s16 cam = CAMERA, y0 = Y0;
	heros_y = SO_HEROS_Y;
#if LOGIQUE
#ifdef SOUTER_MODULE
	energie_bonus = so_param->bonus;
	lumiere = so_param->lumiere;
#ifdef JET_MODULE
	arme = 3;
#endif
	arbre_depart(so_param->entree == SO_ENTREE_PUITS ? ENTREE_PUITS : so_param->entree == SO_ENTREE_CHATEAU ?
		ENTREE_CHATEAU : so_param->entree == SO_ENTREE_JETPACK ? ENTREE_JETPACK : ENTREE_ARBRE);
	energie = so_param->energie;
	souter_sortie = SORTIE_AUCUNE;
#else
	arbre_partie();
#ifdef JET_DEPART								// (test : -DJET_DEPART : le jetpack, JETPACK.BIN, arme en main ; -DJET_BASE)
	lumiere = 1;
	arme = 3;
	arbre_depart(ENTREE_JETPACK);
#elif defined(CHATEAU_DEPART)					// (test : -DCHATEAU_DEPART : le chateau, CHATEAU.BIN ; -DCH_LUMIERE=1 :
	lumiere = CH_LUMIERE;						//  torche prise)
	arbre_depart(ENTREE_CHATEAU);
#elif defined(PUITS_DEPART)						// (test : -DPUITS_DEPART : entree par le puits, en haut de l'echelle)
	arbre_depart(ENTREE_PUITS);
#else
	arbre_depart();
#endif
#endif
	cam = a_puits ? PUITS_X0 + PUITS_DEC : a_x - 1 - 32 * a_coldec;
	y0 = 25 * s_rang + s_sous;
#endif
	s16 dx = 1, dy = 1;
	long __attribute__((unused)) bench_vbl = 0;
	{
#ifndef SOUTER_MODULE
		machinestate.save();
		shift.configure();
		shift.save();
		machinestate.claim();
		AGT_InstallInputService();
		clavier_installer();						// (src/clavier.s, a la place de l'interruption d'AGT)
		shift.set_fieldmode(false);
		shift.init(STLow200);
		for (s16 bb = 0; bb < 2; bb++)
			for (s16 k = 0; k < 16; k++)
				shift.setcolour(bb, 0, k, pal[k]);
#endif
#ifdef SOUTER_MODULE
		paquet_suivre();						// (1 Mo : le paquet de la zone du depart lu pendant l'ecran de chargement,
		if (so_param->attente && !so_param->attente())	// (jeu complet : fin de l'ecran de chargement ; Echap)
		{
			so_param->sortie = SO_SORTIE_ECHAP;
			return 0;
		}
#endif
#ifdef SOUTER_OVL								// (1 Mo : apres l'ecran de chargement, le haut du tas rendu)
		if (!tampons_allouer())
			return echec("memoire insuffisante");
#endif
		liste_pal0 = pal;
		*(volatile u32 *)0xa0 = (u32)liste_vbl;
#if SON
		son_avance_ms = SON_AVANCE;
#if defined(SON_DEMI) && !defined(SOUTER_OVL)
		{
			extern u16 son_demi __asm__("_son_demi");
			son_demi = SON_DEMI;				// (essai : mixage a mi-frequence, src/son.s)
		}
#endif
		son_init(son_image, son_corr, son_t_corr / 6, son_tampons, SON_FREQ);
#ifdef SON_ESSAI								// (mesure : 1 = sans le lecteur, 2 = sans le mixage)
		{
			extern u16 son_essai __asm__("_son_essai");
			son_essai = SON_ESSAI;
		}
#endif
		prep_suivre(a_musique);
		son_musique(a_musique);					// (morceau du depart : 1 dans l'arbre)
#ifdef PROFIL
		vbl_suite = (void *)son_vbl_mesure;		// (profil : son_vbl chronometre)
#else
		vbl_suite = (void *)son_vbl;			// apres liste_vbl, a chaque VBL
#endif
#endif
		vbl_cmd = (void *)cmd_vbl;				// (commandes de chaque VBL : src/commandes.h)
#if BENCH
		liste_rythme = 1;
		prof_demarrer();
#endif
#ifdef PROFIL									// (profil pendant une partie : -DPROFIL avec AUTOTEST=7 et TRACE)
		prof_demarrer();
#endif
#if TOUR
		for (s16 k = 0; k < TOUR_N; k++)
		{
			cam = 16 * tour_pos[k][0];
			y0 = 25 * tour_pos[k][1];
			composer_fenetre(1, cam, y0, fond_col(cam));	// (tampons hors de l'ecran : pleins deja ecrits ensuite)
			prof[1] = prof[4] = 0;
			composer_fenetre(1, cam, y0, fond_col(cam));
			tour_t[k] = prof[1] + prof[4];		// composition et decoupe
			tour_nb[k] = nb_b;					// segments B (2 entrees de liste chacun)
		}
#endif
#if FOND_COLLE
		fc_init = false;						// (nouvelle entree : pas de continuite avec la derniere)
		fc_dx = fc_dy = 0;
#endif
		composer(0, cam, y0, fond_col(cam));
		liste_active = (u8 *)listes[0];
		for (s16 k = 0; k < 9; k++)
			prof[k] = 0;
		u32 __attribute__((unused)) t_debut = prof_temps();
		s16 b = 0;
		s16 vbl_prec = g_vbl;
		s16 image = 0;
#if BENCH
		s16 vbl_debut = g_vbl;
#endif
		bool __attribute__((unused)) fin = false;
		for (;;)
		{
			if (key_states[1] || fin)
				break;
#ifdef SOUTER_MODULE
			if (souter_sortie != SORTIE_AUCUNE)	// (sortie ou fin de partie : retour au jeu)
				break;
#endif
#if BENCH
			if (image == BENCH)
			{
				bench_vbl = (s16)(vbl_debut - g_vbl);
				prof[3] = prof_temps() - t_debut;
				break;
			}
			s16 ticks = 2;
#else
			{
				u32 ta = prof_temps();
				while ((s16)(vbl_prec - g_vbl) < 2)
				{
#if SON && SON_AVANCE
					son_attente();				// (temps mort : le son d'avance)
#endif
				}
				prof[11] += prof_temps() - ta;
			}
			s16 ticks = (s16)(vbl_prec - g_vbl);
			vbl_prec = g_vbl;
			if (ticks > 4)
				ticks = 4;
#endif
#if FIGE
			ticks = 1;
			if (image >= FIGE)
				continue;
#endif
			cmd_image(ticks);
			for (s16 t = 0; t < ticks; t++)
			{
#if LOGIQUE
				PROF(9, arbre_tick(cmd_tick()));
#ifdef SOUTER_MODULE
				if (souter_sortie != SORTIE_AUCUNE)
					break;
#endif
#ifdef TRACE
				if (a_ticks >= 1 && a_ticks <= TRACE)	// (essai : positions de chaque tick, comparees a beast-falcon ; a_ticks
												//  = 0 ecrivait avant le tableau)
				{
					s16 *tr = trace[a_ticks - 1];
					tr[0] = a_x;
					tr[1] = s_rang;
					tr[2] = s_sous;
					tr[3] = heros_img >= 100 ? heros_img - 71 : heros_img;	// (vol : numeros de beast-falcon, 29-31)
					tr[4] = direction;
					tr[5] = m_actif;
					tr[6] = m_x;
					tr[7] = m_y;
					tr[8] = energie;
#ifdef TRACE_BOSS								// (boss de la zone 9 : coups du haut, du bas, mort ; zone)
					tr[9] = boss_a;
					tr[10] = boss_b;
					tr[11] = boss_mort;
					tr[12] = a_zone;
#elif defined(TRACE_BANDES)						// (jeux de couleurs des bandes, priorite du heros)
					tr[9] = a_bandes[2];
					tr[10] = a_bandes[0];
					tr[11] = a_bandes[1];
					tr[12] = heros_derriere;
#else
#ifdef TRACE_MON								// (monstre de la zone 2 : coups recus, x, d, eclair)
					tr[9] = mon_coups;
					tr[10] = mon_x;
					tr[11] = mon_d;
					tr[12] = a_eclair;
#else
#ifdef TRACE_BOULE								// (boule : etat, y, image ; x du projectile)
					tr[9] = b_etat;
					tr[10] = b_y;
					tr[11] = b_img;
					tr[12] = p_x;
#else
#ifdef TRACE_GOUT								// (gouttes : mots actif, x/y de chacune)
					tr[9] = gt1.w;
					tr[10] = (gt1.x << 8) | gt1.y;
					tr[11] = gt2.w;
					tr[12] = (gt2.x << 8) | gt2.y;
#else
#ifdef TRACE_GUER								// (guerrier : 1 = A, 2 = B, 3 = A de gauche, 4 = B de gauche)
					{
						const guer_t &g = TRACE_GUER == 1 ? ens_a : TRACE_GUER == 2 ? ens_b : TRACE_GUER == 3 ? ensg_a : ensg_b;
						tr[9] = g.actif;
						tr[10] = g.x;
						tr[11] = g.img;
						tr[12] = g.h;
					}
#else
#ifdef TRACE_EA								// (systeme A, emplacement 0, a la place du systeme B)
					tr[9] = ena[0].etat;
					tr[10] = ena[0].x;
					tr[11] = ena[0].y;
					tr[12] = arbre_base();
#else
#ifdef TRACE_CHEN								// (chenille A a la place du systeme B)
					tr[9] = chen_a.actif;
					tr[10] = chen_a.x;
					tr[11] = chen_a.img;
					tr[12] = chen_a.h;
#else
#ifdef TRACE_EB1
					const s16 ie = 1;			// (systeme B : emplacement 1)
#else
					const s16 ie = 0;
#endif
					tr[9] = enb[ie].actif;
					tr[10] = enb[ie].x;
					tr[11] = enb[ie].y;
					tr[12] = enb[ie].pas;
#endif
#endif
#endif
#endif
#endif
#endif
#endif
				}
				if (a_ticks == TRACE)
					fin = true;
#endif
				cam = a_puits ? PUITS_X0 + PUITS_DEC : a_x - 1 - 32 * a_coldec;	// (beast-falcon : pixel 0 de l ecran en a_x - 1 ;
																	//  zone 2 : carte du puits ; le puits : x fixe)
				y0 = 25 * s_rang + s_sous;
				continue;
#endif
				s16 cam_av = cam, y0_av = y0;
#if AUTOTEST || BENCH
				if (AUTOTEST != 3 && AUTOTEST != 9)
				{
					if (cam + 2 * dx > CAM_MAX || cam + 2 * dx < 0)
						dx = -dx;
					cam += 2 * dx;
				}
				if (AUTOTEST == 1 || AUTOTEST == 3)
				{
					if (y0 + dy > Y_MAX || y0 + dy < 0)
						dy = -dy;
					y0 += dy;
				}
#else
				if (key_states[0x4b] && cam >= 2)
					cam -= 2;
				if (key_states[0x4d] && cam + 2 <= CAM_MAX)
					cam += 2;
				if (key_states[0x48] && y0 > 0)
					y0--;
				if (key_states[0x50] && y0 < Y_MAX)
					y0++;
#endif
				heros_tick(cam - cam_av, y0 - y0_av);
			}
			b = tampon_libre(b);
#ifdef FC_DIAG									// (diagnostic : postes des images longues, en centiemes de VBL)
			static u32 av_[14];
			extern s16 diag_n, diag_img[40], diag[40][14];
			for (s16 k_ = 0; k_ < 14; k_++)
				av_[k_] = prof[k_];
#endif
			PROF(12, composer(b, cam, y0, fond_col(cam)));
#ifdef FC_DIAG
			if (prof[12] - av_[12] > 120 && diag_n < 40)
			{
				diag_img[diag_n] = (s16)image;
				for (s16 k_ = 0; k_ < 14; k_++)
					diag[diag_n][k_] = (s16)((prof[k_] - av_[k_]) * 100 / 246);
				diag_n++;
			}
#endif
			montrer(b);
			image++;
			prof_images++;
		}
#ifdef SOUTER_MODULE
#if SON
		if (souter_sortie == SORTIE_MORT)		// jingle de mort ($2a1a4), dans l'ecran de jeu (comme ecran_fin de la
		{										//  plaine : morceau 0 de la banque, 175 VBL)
			prep_suivre(0);
			son_musique(0);
			for (s16 n = 0; n < 175; n++)
			{
				s16 v = g_vbl;
				while (g_vbl == v) { }
			}
		}
#endif
		memset(so_liste_noire, 0, sizeof(so_liste_noire));	// (en-tete de liste : aucune entree ; +8 adresse video, +16
		*(u32 *)&so_liste_noire[4] = (u32)so_noir;			//  palette : noire)
		*(const u16 **)&so_liste_noire[8] = so_noir;
		liste_attente = 0;
		liste_active = (u8 *)so_liste_noire;
		{
			s16 v = g_vbl;
			while (g_vbl == v) { }
		}
		vbl_cmd = 0;							// (le module va etre libere)
#if SON
		vbl_suite = 0;
		prep_suivre(-1);
		son_fin();
#endif
		so_param->sortie = souter_sortie != SORTIE_AUCUNE ? souter_sortie : SORTIE_ECHAP;
		so_param->energie = energie;
		so_param->direction = direction;
		return 0;
#endif
		*(volatile u32 *)0xa0 = 0;
		vbl_cmd = 0;							// (le module va etre libere)
#if SON
		vbl_suite = 0;
		prep_suivre(-1);
		son_fin();
#endif
		liste_arret();
		shift.restore();
		AGT_RemoveInputService();
		machinestate.restore();
	}
#if TOUR
	for (s16 k = 0; k < TOUR_N; k++)
		printf("BENCH tour %d %d %ld %d\r\n", tour_pos[k][0], tour_pos[k][1], (long)(tour_t[k] * 651), tour_nb[k]);
#endif
#ifdef TRACE
#if FOND_COLLE
	printf("BENCH fond colle : %u images redessinees en entier\r\n", fc_complets);
#endif
#ifdef FC_DIAG
	for (s16 i = 0; i < diag_n; i++)
	{
		printf("BENCH image %d :", diag_img[i]);
		for (s16 k = 0; k < 14; k++)
			printf(" %d:%d", k, diag[i][k]);
		printf("\r\n");
	}
#endif
	printf("BENCH affichage : images par duree a l'ecran (0-7 VBL) :");
	for (s16 k = 0; k < 8; k++)
		printf(" %ld", (long)liste_hist[k]);
	printf("\r\n");
	for (s16 t = 1; t <= TRACE; t++)
	{
		const s16 *tr = trace[t - 1];
		printf("BENCH tick %d a_x %d rang %d sous %d img %d dir %d m_actif %d m_x %d m_y %d energie %d eb_actif %d eb_x %d"
			" eb_y %d eb_pas %d\r\n", t, tr[0], tr[1], tr[2], tr[3], tr[4], tr[5], tr[6], tr[7], tr[8], tr[9], tr[10], tr[11],
			tr[12]);
	}
#endif
#ifdef PROFIL
	{
		static const char *nom[14] = { "pleins", "composition", "liste", "", "decoupe", " tuiles", " lignes B",
			" segments", "objets", "logique", "bandeau", "attente", "image (tout)", "effacement" };
		u32 tout = 0;
		for (s16 k = 0; k < 14; k++)
			if (k == 9 || k == 11 || k == 12)
				tout += prof[k];
		printf("BENCH profil : %ld images ; par image, en centiemes de VBL (le son, dans les interruptions, est compte dans"
			" chaque poste)\r\n", (long)prof_images);
		for (s16 k = 0; k < 14; k++)
			if (*nom[k])
			{
				long c = (long)((u32)(prof[k] / prof_images) * 651 * 100 / 160256);
				printf("BENCH   %-12s %ld\r\n", nom[k], c);
			}
		printf("BENCH   %-12s %ld\r\n", "total", (long)((u32)(tout / prof_images) * 651 * 100 / 160256));
#if SON
		printf("BENCH   son : %ld centiemes de VBL par VBL, %ld par image\r\n",
			(long)((u32)(son_temps / son_vbls) * 651 * 100 / 160256), (long)((u32)(son_temps / prof_images) * 651 * 100 / 160256));
#endif
		static const char *nl[8] = { "", "points", "chenilles", "guerriers", "systeme B", "creatures", "heros", "fin" };
		for (s16 k = 1; k < 8; k++)
			printf("BENCH    logique %-10s %ld\r\n", nl[k], (long)((u32)(prof_l[k] / prof_images) * 651 * 100 / 160256));
	}
#endif
#if BENCH
	long c100 = bench_vbl * 100 / BENCH;
	printf("BENCH souterrain camera %d y %d (AUTOTEST %d) : %ld.%02ld VBL par image (%d images)\r\n", CAMERA, Y0,
		AUTOTEST, c100 / 100, c100 % 100, BENCH);
	static const char *nom[9] = { "pleins", "composition", "liste", "total", "decoupe", " tuiles", " lignes B", " segments",
		"heros" };
	for (s16 k = 0; k < 9; k++)
	{
		long c = (long)(prof[k] * 651 / BENCH * 100 / 160256);
		printf("BENCH   %-12s %ld.%02ld VBL\r\n", nom[k], c / 100, c % 100);
	}
#endif
	return 0;
}

#ifndef SOUTER_MODULE
entitydef_t entity_dictionary[] =
{
};
#endif

#ifdef SOUTER_MODULE
// --- dans le jeu complet (src/souter_mod.cpp, src/souter_mod.h) ------------------------------------------------------

void souterrain_nouvelle_partie(short bonus)
{
	energie_bonus = bonus;
	arbre_partie();
}

bool souterrain_cle2() { return cle2 != 0; }

bool souterrain(souter_param_t &p)
{
#ifdef SOUTER_OVL								// (tampons de travail dans le tas : hors de l'etat garde par le jeu)
	traces = (trace_t (*)[TRACES])alloc((s32)sizeof(trace_t) * NB_TAMPONS * TRACES);
	ix_p = (index_t *)alloc(3 * (s32)sizeof(index_t));
	ovl_cfg = (so_compo_t *)alloc((s32)sizeof(so_compo_t));
	ovl_ev = (ev_t *)alloc((s32)sizeof(ev_t) * (3 * B_MAX + 8));
	if (!traces || !ix_p || !ovl_cfg || !ovl_ev)
		return false;
#endif
	so_param = &p;
	anim_n = 0;									// (la carte et les donnees sont relues a chaque entree)
	for (s16 b = 0; b < NB_TAMPONS; b++)
		nb_traces[b] = 0;
	bandeau_sig_raz();
	image_compte = 0;
	return souter_principal() == 0;
}
#ifdef SOUTER_OVL								// (module charge a la demande : point d'entree, appele par src/ovl_debut.s
ovl_t *ovl;										//  apres les constructeurs statiques)
extern "C" { u16 liste_delai, liste_tours; }					// (src/compo_sout.s : la copie du module)
static ovl_exports_t ovl_exports = { souterrain, souterrain_nouvelle_partie, souterrain_cle2 };
extern "C" ovl_exports_t *ovl_entree(ovl_t *t)
{
	ovl = t;
	liste_delai = *t->liste_delai;
	liste_tours = *t->liste_tours;
	return &ovl_exports;
}
#endif
#else
int AGT_EntryPoint()
{
	return souter_principal();
}
#endif
