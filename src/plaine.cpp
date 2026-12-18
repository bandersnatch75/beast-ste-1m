//======================================================================================================================
//	Prototype de la plaine (STE, AGT) : voir docs/plaine-ste.md
//
//	Lignes 0-174 : "ruban" (lignes de 21 groupes de 16 px qui se suivent en memoire) qui defile en materiel avec le
//	premier plan (arbres) : un groupe d'arbre a toujours la meme adresse, quelle que soit la camera. A chaque image,
//	le fond est recompose dans les groupes vides (copie) et melanges (masque) par des tuiles compilees (src/compo.s,
//	code genere par tools-py/make_plaine.py) ; les groupes pleins et figes deja dans ce ruban ne coutent rien.
//	Mode B : une ligne sans arbre dans la fenetre (et l'herbe, lignes 175-199) montre directement le fond (fond0 :
//	version 0, 320 octets par ligne) avec le decalage de sa bande : rien a composer.
//	Liste d'affichage (src/liste.s) : le Timer B change adresse video, HSCROLL, LINEWID et couleurs aux lignes qui le
//	demandent (changements de mode, de bande en mode B, de palette).
//
//	Objets (heros, ennemis, creatures, pieges, energie) : dessines par le Blitter (src/objets.s), logique du jeu dans
//	src/jeu.inl ; voir docs/ennemis-ste.md.
//
//	Variantes : -DCAMERA=n (camera de depart, px du premier plan), -DAUTOTEST=1 (marche a droite en continu ; 2 : a
//	gauche), -DBENCH=n (mesure : n images sans attente, temps par image sur la console), -DFIGE=n (un tick par image,
//	l'image n reste affichee : captures comparables au pixel pres), -DFICHIER=\"PLAINE.BIN\" (donnees ; defaut PLAINM8.BIN :
//	trous remplis, voir docs/plaine-ste.md),
//	-DMODE_B=0 (toutes les lignes composees), -DBENCH_PARTIE=n (mesure : 1 lignes 0-174 en double, 5 colonnes du bord
//	en double, 9 sans composition), -DBENCH_TOUR=1 (histogramme de la duree des images, camera jusqu'au chateau),
//	-DLISTE_TEST=n (essai du Timer B : la couleur n change a des lignes connues), -DLISTE_DUMP=1 (releve des entrees de
//	la liste : ligne, cible du compteur video, attente restante).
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

#include "plaine.h"
#include "objets.h"
#include "finale.h"

machine machinestate;

S_SUPER_SSP(AGT_CONFIG_STACK);

#if ECRANS
// AGT passe en moyenne resolution ST (AGT_EntryPointPre) avant AGT_EntryPoint : le mode du bureau est note avant
// (bureau_noter, src/ecrans.inl), pour le remettre en sortie (sur Falcon, le GEM revenait dans un mode qui n'etait
// plus le sien : 2 bombes ; sur STE, bureau en moyenne resolution)
static long bureau_noter();
#define main agt_main
AGT_MAIN;
#undef main
int main(int argc, char **argv)
{
	Supexec(bureau_noter);
	return agt_main(argc, argv);
}
#else
AGT_MAIN;
#endif

#ifndef CAMERA
#define CAMERA (2 * PL_BASE_DEPART)			// depart de l'original : camera $c1c = 2 x base $60e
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
#ifndef MODE_B
#define MODE_B 1
#endif
#define MUR_FENETRE								//  changement d'image (rendu compare a PLAINER*)
#define DOUBLE_TAMPON
#ifdef DOUBLE_TAMPON							// (1 Mo) double tampon : affiche, puis en attente ou en cours de dessin
#define NB_TAMPONS_N 2
#define PAR_TAMPON(x) { x, x }
#else
#define NB_TAMPONS_N 3							// triple tampon : affiche, en attente, en cours de dessin
#define PAR_TAMPON(x) { x, x, x }
#endif
#ifndef FOND_V
#define FOND_V 16							// versions decalees du fond en memoire (16 : exact ; 4 : fond reduit, essai de
#endif										//  la version 1 Mo : le fond suit les arbres par pas de 16 / FOND_V px)
#if FOND_V == 16
#define FOND_Q 0							// (log2 de 16 / FOND_V)
#elif FOND_V == 8
#define FOND_Q 1
#elif FOND_V == 4
#define FOND_Q 2
#elif FOND_V == 2
#define FOND_Q 3
#else
#error "FOND_V : 16, 8, 4 ou 2"
#endif
#if defined(ANCRE_CAMERA) && !defined(ANCRES)	// (un seul intervalle : de ANCRE_CAMERA a la fin, reference au debut)
#define ANCRES { { ANCRE_CAMERA, 32767, ANCRE_CAMERA } }
#endif
#ifdef ANCRES
static const s32 ancres_p[][3] = ANCRES;		// fond ancre : intervalles de cameras { a, b, r } (voir composer)
#ifndef ANCRES_FIN								// zone 10 (cameras du premier plan, PF_CARTE_DEC compris) : le chateau du depart
#define ANCRES_FIN { { -32000, 15200, 14972 }, { 17568, 18464, 17568 }, { 21184, 32767, 21184 } }	//  (colonnes 461-473,
#endif											//  reference : le depart), le rocher (560-575) et le boss (673-676), references a
static const s32 ancres_f[][3] = ANCRES_FIN;	//  leur entree ; entre eux, la parallaxe
#ifndef ANCRES_FIN_Y0							// (zone 10) premiere ligne du premier plan de chaque intervalle : seules les bandes
#define ANCRES_FIN_Y0 { 0, 75, 100 }			//  du fond qui la depassent sont ancrees (rocher : rangees 3-6, boss : 4-6 ; les
#endif											//  nuages du haut gardent leur parallaxe)
static const s16 ancres_f_y[] = ANCRES_FIN_Y0;
static const s16 NA_P = sizeof(ancres_p) / sizeof(ancres_p[0]), NA_F = sizeof(ancres_f) / sizeof(ancres_f[0]);
static const s16 NA_MAX = NA_P > NA_F ? NA_P : NA_F;
#endif
#ifndef QUANT_PAS								// arrondi de la position des bandes par rapport aux arbres (px) : celui du
#define QUANT_PAS (16 / FOND_V)				//  fond reduit ; QUANT_Y0-Y1 : seulement les bandes qui commencent dans ces
#endif										//  lignes (ex. 97-170 : les montagnes ; essai, docs/plaine-ste.md)
#ifndef QUANT_Y0
#define QUANT_Y0 0
#endif
#ifndef QUANT_Y1
#define QUANT_Y1 200
#endif
#ifndef LISTE_TEST
#define LISTE_TEST 0
#endif
#ifndef SON
#define SON 1						// son (docs/son-ste.md) : 0 = muet
#endif
#ifndef MUR_FORET							// mur en foret : 1 visible (comme l'original), 0 cache (defaut depuis le 2026-10-13,
#if FIGE || ((AUTOTEST == 1 || AUTOTEST == 2) && !BENCH_TOUR)	//  choix du proprietaire ; touche M : bascule) ; visible
#define MUR_FORET 1							//  dans les variantes comparees au rendu de reference
#else
#define MUR_FORET 0
#endif
#endif
#ifndef SON_FREQ
#define SON_FREQ 0					// 0 = 6258 Hz (choix du proprietaire), 1 = 12517 Hz
#endif
#ifndef ETALON_PLAINE
#define ETALON_PLAINE 0
#endif
#ifndef PROFIL
#define PROFIL 0
#endif
#ifndef BENCH_DEBUT
#define BENCH_DEBUT -1							// BENCH_TOUR : fin du parcours en marchant a gauche (camera)
#endif
#ifndef BENCH_FIN
#define BENCH_FIN (2 * 0x1c86)					// BENCH_TOUR : fin du parcours (camera ; defaut : le chateau, ZONE4_FIN)
#endif
#ifndef BENCH_TOUR
#define BENCH_TOUR 0
#endif
#ifndef MSTE16
#define MSTE16 3								// Mega STE : 16 MHz et cache (2 : sans le cache ; 0 : 8 MHz, comme AGT le laisse ; src/liste.s)
#endif
#ifndef LISTE_DUMP
#define LISTE_DUMP 0
#endif
#ifndef BENCH_PARTIE
#define BENCH_PARTIE 0
#endif
#ifndef ENNEMIS									// ennemis, creatures, pieges (pas dans les variantes de mesure et de
#if (AUTOTEST && AUTOTEST < 3) || FIGE || BENCH	// verification du decor, comparees au rendu de reference)
#define ENNEMIS 0
#else
#define ENNEMIS 1
#endif
#endif
#ifndef FEU_PERIODE								// AUTOTEST=3 : feu FEU_DUREE ticks sur FEU_PERIODE
#define FEU_PERIODE 30
#endif
#ifndef FEU_DUREE
#define FEU_DUREE 10
#endif
#ifndef PP2P									// 1 : essai, tous les arbres en 2 + 2 plans (fond dans les plans 0-1, arbres dans
#define PP2P 0									//  les plans 2-3) avec la vraie parallaxe, sans fond ancre ni colonnes enlevees
#endif											//  (docs/version-1mo.md ; BEAST1M)
#if PP2P
#define BANDEAU 22
#define MUR2P 1
#define FICHIER "PLAIN2P.BIN"					// (compacte.py plaine1mp)
#define FICHIER_FIN "PLFIN2P.BIN"				// (zone 10 : compacte.py plfin1mp)
#include "objets2p.h"							// (objets dans la palette 2 + 2 : make_objets.py, PP2P=1 ; OBJ2P.BIN, OBJF2P.BIN)
#include "finale2p.h"
#undef FIN_FLASH_Z
#define FIN_FLASH_Z P2_FIN_FLASH_Z
#undef FLASH_Z
#define FLASH_Z P2_FLASH_Z
#undef LIGHT_PLACE
#define LIGHT_PLACE P2_LIGHT_PLACE
#endif
#ifndef BANDEAU								// lignes 0 a BANDEAU - 1 : bandeau noir fixe avec le compteur d'energie (comme le
#define BANDEAU (ENNEMIS ? 22 : 0)
#ifndef MUR2P
#define MUR2P 0									// 1 : herbe et mur (lignes 175-199) en 2 + 2 plans (essai, docs/version-1mo.md)
#endif
#if MUR2P										// (compacte.py plaine1m2 / plfin1m2 : herbe, mur et palette deja convertis)
#if ENNEMIS
#define FICHIER "PLAIN2M.BIN"
#else
#define FICHIER "PLAIN2MB.BIN"					// (sans bandeau : fond entier)
#endif
#define FICHIER_FIN "PLFIN2M.BIN"
#endif
#if !defined(FICHIER)		// (1 Mo : fond en une version, herbe en 16, sans code compile : compacte.py ;
#if ENNEMIS										//  sans les lignes 0-21 du fond, sous le bandeau ; sans bandeau, variantes de
#define FICHIER "PLAIN1M.BIN"					//  mesure : PLAIN1MB.BIN, avec)
#else
#define FICHIER "PLAIN1MB.BIN"
#endif
#endif			//  mode Performance de beast-falcon) ; 0 : ciel et compteur dessine chaque image
#endif
#ifndef COMPTEUR_ANIME
#define COMPTEUR_ANIME 0						// bandeau : 1 = cadran anime (redessine a chaque image du cadran)
#endif
#ifndef COMPTEUR_IMAGE
#define COMPTEUR_IMAGE 4						// image du cadran fixe : la trace magenta vive au milieu (choix du proprietaire)
#endif
#ifndef ECRANS
#define ECRANS 0								// jeu complet (BEASTSTE.PRG) : ecran du materiel, intro, ecran de titre, fin de
#endif											//  partie (src/ecrans.inl)
#if ECRANS
#define SOUTER_OVERLAY							// (1 Mo : souterrains en module charge a la demande, SOUTER.OVL : src/souter_ovl.h)
#ifndef OVL_FICHIER
#define OVL_FICHIER "SOUTER.OVL"				// (variantes de test : un module a joystick scripte, src/var/SOUTOVL*.cpp)
#endif
#endif
#ifndef ENERGIE_DEPART
#define ENERGIE_DEPART 20						// $382d6 ; 8 : mort au premier coup (test)
#endif

#ifndef TITRE2P
#define TITRE2P (ECRANS && PP2P)				// ecran de titre anime, en 2 + 2 plans (src/titre2p.inl)
#endif

static const int H = 200;
static const int AP_H = 175;					// lignes du premier plan (7 rangees de 25)
static const int NG = 21;						// groupes par ligne du ruban (320 px + 1 pour le defilement fin)
static const int RUBAN_LIGNE = NG * 8;			// 168 octets
static const int NG_SRC = 40;					// groupes par ligne de fond (2 motifs de 320 px)
static const int FOND0_LIGNE = NG_SRC * 8;
static const int FOND_Y0 = BANDEAU;				// (1 Mo) premiere ligne du fond dans le fichier (compacte.py plaine1m)
static const s32 FOND_PAS = (s32)FOND_V * NG_SRC * 8;	// entre deux lignes du fond (toutes ses versions)		// 320 octets (fond0)
static const int RANGEES = 7;
#ifndef RUBAN_ANNEAU
#define RUBAN_ANNEAU 224						// (1 Mo) ruban en anneau : marge de RUBAN_ANNEAU groupes (voir composer ;
														//  la foret de gauche, groupes 0-200, y tient entiere)
#endif
#ifdef RUBAN_ANNEAU
static const int RUBAN_TAILLE = RUBAN_LIGNE * H + 8 * (RUBAN_ANNEAU + NG) + 256;
#else
static const int RUBAN_TAILLE = RUBAN_LIGNE * H + 8 * (PL_CARTE_COLS * 2 + NG) + 256;
#endif

// donnees (PLAINE.BIN)
static u8 *dat;
static const u8 *fond;
static const u16 *phases;
static const u8 *carte;
static const u8 *ttypes;
static const u32 *tdata;
static const u16 *pal;
static u32 *ctab;								// tuiles compilees : [variante 3][tuile][ligne 25] adresses
static u8 *fond0;								// fond, version 0, 320 octets par ligne (mode B) : l'original
static s16 anc_calc = -1;						// (1 Mo) intervalle ancre dont anc_buf a le fond (composer)
static s16 anc_prep_i = -1, anc_prep_y;			// (1 Mo) preparation de anc_buf en cours : intervalle, prochaine ligne
static const u8 *fondh;							// (1 Mo) l'herbe, lignes 175-199 : version 0, 42 groupes par ligne
static const int HERBE_PAS = 42 * (MUR2P ? 4 : 8);	// (MUR2P : plans 0-1 seuls)
#if PP2P
static u16 pp2_fa[3], pp2_fb[3];				// couleur f (8 + f de la palette du premier plan) de l'arbre w = 1-3 : trio A
static s32 pp2_seuil;							//  (arbres), trio B (chateau) a partir de la camera pp2_seuil
static const u8 *fond2p;						// fond des lignes 22-174, plans 0-1, 42 groupes de 4 octets par ligne (virtuel :
static const int F2P_PAS = 42 * 4;				//  ligne 0)
#endif
static u8 *anc_buf;								// (1 Mo) fond ancre : lignes 0-174, chaque bande a la version de son decalage
static const int ANC_PAS = NG_SRC * 8;			//  dans l'intervalle en cours (calcule en y entrant)
static u8 *fond0b[NB_TAMPONS_N];				// sa copie pour chaque tampon (le heros y est dessine, puis efface)
static u8 *fond0b_bloc;							// les copies, d'un bloc (ECRANS : crane et musique de fin a la mort)
#define FOND0B_REDUIT							// (1 Mo) les copies n'ont que les lignes ou vont les objets : sous le
#ifdef FOND0B_REDUIT
static const int FB_Y0 = BANDEAU, FB_Y1 = AP_H;	// (fond0b[b] : comme si la copie commencait a la ligne 0)
#else
static const int FB_Y0 = 0, FB_Y1 = H;
#endif

static void recopier_fond0b()
{
	for (s16 b = 0; b < NB_TAMPONS_N; b++)
	{
		u32 *d = (u32 *)(fond0b[b] + (s32)FB_Y0 * FOND0_LIGNE);
		const u32 *sr = (const u32 *)(fond0 + (s32)FB_Y0 * FOND0_LIGNE);
		for (s32 k = 0; k < (s32)(FB_Y1 - FB_Y0) * 320 / 4; k++)
			d[k] = sr[k];
	}
}
static const u8 *ob_img, *ob_data;				// objets (OBJETS.BIN, make_objets.py) : repertoire des images, donnees
static const u16 *ob_pals;						// couleurs 9-15 de l'eclair, puis de l'explosion

// deux rubans (double tampon) et la fenetre (premier groupe) de leur derniere image
static const int NB_TAMPONS = NB_TAMPONS_N;	// tampons d'image (voir PLAINE_1M)
static u8 *ruban[NB_TAMPONS];					// groupe du monde w de la ligne y : ruban + 168 y + 8 w (adresse virtuelle)
static u8 *ruban_phys[NB_TAMPONS];				// debut du tampon (RUBAN_ANNEAU : ruban = ruban_phys - 8 ruban_base)
#ifdef RUBAN_ANNEAU
static s16 ruban_base[NB_TAMPONS];				// premier groupe du monde au debut du tampon
#endif
static s16 fenetre_prec[NB_TAMPONS] = PAR_TAMPON(-1000);

static shifter_ste shift;

// ruban du mur (lignes 179-199) : defile en materiel avec le mur ; groupe du monde w a mur_ruban + 168 y + 8 w
static const int MUR_W_MAX = (PL_MUR_NUM * 12400L + PL_MUR_P + 320) / 16 + 32;
#if MUR2P										// plans 2-3 du mur gardes d'une image a l'autre, seules les colonnes qui
static const int MUR_ANNEAU = 84;				//  entrent sont ecrites : le ruban defile sur 84 groupes, puis est recentre
static const int MUR_TAILLE = RUBAN_LIGNE * PL_MUR_H + 8 * MUR_ANNEAU + 256;	// (meme taille que le ruban en 4 plans)
static s16 mur2_base[NB_TAMPONS], mur2_prec[NB_TAMPONS] = PAR_TAMPON(-1000);	// groupe au debut ; fenetre deja ecrite
#define MUR_DEC(w) ((w) - mur2_base[b])
#elif defined(MUR_FENETRE)						// (1 Mo) le ruban du mur ne tient que la fenetre : il est recompose en entier a
static const int MUR_TAILLE = RUBAN_LIGNE * 25 + 256;	//  chaque fenetre nouvelle et aucun objet n'y va (25 lignes :
														//  composer_bord, PLAINE_1M, ecrit les 25 lignes d'une tuile)
#define MUR_DEC(w) 0
#else
static const int MUR_TAILLE = RUBAN_LIGNE * PL_MUR_H + 8 * MUR_W_MAX + 256;
#define MUR_DEC(w) (w)
#endif
static u8 *mur_ruban[NB_TAMPONS];
static s16 mur_w0, mur_hs;						// fenetre et decalage fin du mur de l'image en cours

// assembleur (src/compo.s, src/liste.s)
struct bande_t { s16 n; s16 libre; const u8 *src; };
struct compo_t { u8 *dst; const u32 *lignes; const u32 *tuiles; s16 nb; s16 libre; bande_t b[12]; };
struct bord_ligne_t { u32 decalage; const u8 *const *src; };	// composer_bord : fond d'une ligne (source de sa bande)
extern "C"
{
	void composer_code(const compo_t *cfg);
	void code_copie();
	void code_fin_ligne();
	void composer_lignes(const compo_t *cfg);
	void code_copie2();
	void code_fin_ligne2();
	struct ligne_t;
	void retoucher_lignes(long w0, const u8 *mode, ligne_t *lg, u32 *plans, const u32 *suites, const u32 *plan_vide,
		long n);
	struct bord_ligne_t;
	void composer_bord(u8 *dst, const u16 *carte, const u32 *tuiles, long groupe, const bord_ligne_t *lignes, long k8,
		long rangees, long rang0, long tous);
	void composer_bord1m(u8 *dst, const u16 *carte, const u32 *tuiles, long groupe, const bord_ligne_t *lignes, long k8,
		long rangees, long rang0, long tous);
	struct passe_t;
	void objet_passe(const passe_t *p);
	struct mur_t { u8 *dst; s16 n, libre; const u8 **fond; const u8 **grp; const u8 **typ; };
	void composer_mur(const mur_t *m);
	void herbe_2p_blit(u8 *dst, const u8 *src, long lignes, long s);
	struct run2p_t { u8 *dst; const u8 *src; s16 n, s; };
	void fond_2p_runs(const run2p_t *r, long n);
	void herbe_blit(u8 *dst, const u8 *src, long lignes, long s);
	void copie_rect(const u8 *src, long spas, u8 *dst, long dpas, long nlongs, long nlignes);
	void liste_vbl();
	void liste_arret();
	extern void *vbl_suite, *vbl_cmd;
	void son_init(u8 *image, const u8 *corrections, long nb, u8 *tampons, long frequence);
	void son_vbl();
	void son_musique(long n);
	void son_bruitage(long code);
	void son_fin();
	void son_attente();
	extern u16 son_avance_ms;
	void son_prep(u8 *fichier);
	void son_prep_arret();
	void boucle_etalon(long n);
	extern u8 *liste_active;
	extern u8 * volatile liste_attente;
	extern u16 liste_rythme;
	extern u32 liste_hist[8];
	extern const u16 *liste_pal0;
	extern u8 * volatile liste_armee;
	extern u16 liste_delai, liste_tours;
	extern u8 mste_vitesse;
	void liste_mste();
}
static const int REC = 28;						// enregistrement d'une ligne de tuile (composer_bord)
static u8 *recs;								// [tuile][ligne 25] enregistrements
static u32 tuile_recs[PL_NTUILES];				// tuile -> ses enregistrements
static u32 tuile_g[PL_NTUILES][2];				//  [tuile][groupe] -> flux, compacte.py plaine1m, composer_bord1m)
static const u8 *murrec;						// (enregistrements des 10 tuiles du mur, format fixe)
#define COMPOSER_BORD(d, c, g, l, k, r, r0, t) composer_bord1m(d, c, &tuile_g[0][0], g, l, k, r, r0, t)
// entree du flux de la tuile t, groupe g, a la ligne ly (+0 type x 4, +1 taille, +2 donnees)
static const u8 *flux_entree(u16 t, s16 g, s16 ly)
{
	const u8 *e = (const u8 *)tdata + ((const u32 *)ttypes)[2 * t + g];	// (index du fichier : utilisable des le chargement)
	while (ly--)
		e += e[1];
	return e;
}
static const u16 *carte_r;						// carte de rendu (PLAINE.BIN) : tuile de rendu (tuile, rangee), 0 = vide
static u32 lignes_arbre[PL_NTUILES][2];			// [tuile][groupe] : bit ly = cette ligne a un pixel d'arbre
static u8 arbre_groupe[2 * PL_CARTE_COLS + NG];	// groupe du monde -> lignes avec un pixel d'arbre (sous le bandeau)
static s16 bandes_y0[16], nb_bandes;			// bandes du fond (lignes de meme decalage), y0 et fin (H)
static const u8 *fond_bandes[16];				// fond de la premiere ligne de chaque bande (version 0, groupe 0)
static s16 bande_de[H];							// ligne -> bande
static s16 bandeau_h = BANDEAU;					// lignes du bandeau fixe : BANDEAU en jeu, plus sur l'ecran de titre
static s16 titre_ciel;							// ecran de titre : lignes bandeau_h a titre_ciel - 1 en mode B (pas de
												//  premier plan, comme l'attract mode de l'original)
#if TITRE2P
static u16 t2_ciel_base;						// position du ciel du titre (un pas par tick, modulo sa periode)
static s16 t2_ciel_h;							// lignes du ciel qui la suivent (titre : 0 a TITRE_BANDE - 1 ; 0 en jeu)
#endif
static bool finale;								// zone 10 (src/finale.inl) : OBJFIN.BIN et la palette PALPF chargees
static bool en_titre;							// ecran de titre (ECRANS) : pas de heros ni de compteur

#include "jeu.inl"
#if ECRANS
#include "souter_mod.h"
#endif

// ---------------------------------------------------------------------------------------------------------------------

// fichier entier en memoire (taille dans *taille)
// Tas a marque (jeu complet) : un seul bloc pris apres l'intro, decoupe a la demande ; la plaine y est chargee au-dessus de
// la marque ; sous terre, on revient a la marque (la plaine est liberee d'un coup) et les souterrains s'y servent, puis on
// y revient encore et la plaine est relue (memes allocations dans le meme ordre : memes adresses). Avant le tas (intro,
// ecran du materiel) : Malloc / Mfree.
static u8 *tas;
static s32 tas_taille, tas_pos, tas_marque;
#ifdef MEM_TAS
static s32 tas_max;								// (mesure : le plus haut atteint)
static s16 mem_partie;							// (mesure : partie du jeu en cours, mem_alloc)
#endif
static s32 tas_limite;							// (tas_taille ; moins l'ecran de chargement pendant la lecture d'un
												//  souterrain : charg_entree)

void *mem_alloc(long n)							// (aussi pour le moteur des souterrains : src/souter_mod.h)
{
	n = (n + 3) & ~3;
#ifdef MEM_ALLOCS								// (mesure : chaque allocation et son appelant, console ; BEAST1ML)
	printf("BENCH alloc %ld a %ld par %lx\r\n", n, (long)tas_pos, (long)__builtin_return_address(0));
#endif
	if (tas_pos + n > tas_limite)
	{
#ifdef MEM_TAS
		printf("BENCH tas insuffisant : %ld demandes a %ld (limite %ld, taille %ld)\r\n", n, (long)tas_pos, (long)tas_limite,
			(long)tas_taille);
		((volatile long *)0x220)[0] = n;		// (la console ne sort plus pendant la partie : m $220-$22c du debogueur)
		((volatile long *)0x220)[1] = tas_pos;
		((volatile long *)0x220)[2] = tas_limite;
		((volatile long *)0x220)[3] = tas_taille;
#endif
		return 0;
	}
	void *p = tas + tas_pos;
	tas_pos += n;
#ifdef MEM_TAS
	{											// (le plus haut par partie du jeu, m $260-$277 : 0 plaine, 1 arbre, 2 puits,
		volatile long *pm = (volatile long *)0x260 + mem_partie;	//  3 chateau, 4 jetpack, 5 zone 10 ; $278 : la
		if (tas_pos > *pm)											//  taille du tas)
			*pm = tas_pos;
		*(volatile long *)0x278 = tas_taille;
		*(volatile long *)0x244 = (long)tas;
	}
	if (tas_pos > tas_max)
		tas_max = tas_pos;
	((volatile long *)0x230)[0] = tas_max;		// (m $230-$238 du debogueur : le plus haut, la limite)
	((volatile long *)0x230)[1] = tas_limite;
#endif
	return p;
}

// (1 Mo) region des images de zone (objets_zone_suivre) : l'ecran de titre y met ses donnees (charger_titre, a chaque
// entree : pas d'ennemis ni de creatures sur l'ecran de titre) ; region_pos != 0 : alloc y prend (pas de memoire en plus)
static u8 *region_deb, *region_fin, *region_pos;
static void *alloc(long n)
{
	if (region_pos)
	{
		n = (n + 3) & ~3;
		if (region_pos + n > region_fin)
			return 0;
		void *p = region_pos;
		region_pos += n;
		return p;
	}
	return tas ? mem_alloc(n) : (void *)Malloc(n);
}
static const long TAS_RESERVE = 4096;
static void __attribute__((unused)) *tas_point() { return region_pos ? (void *)region_pos : tas ? (void *)(tas + tas_pos) : 0; }
static void __attribute__((unused)) tas_reprendre(void *p)				// (fichier.h : un fichier relu, ses allocations rendues)
{
	if (region_pos)
		region_pos = (u8 *)p;
	else
		tas_pos = (u8 *)p - tas;
}

#include "fichier.h"

// son de la plaine : lecteur original (SONPLAIN.BIN) et ses corrections (SONPLAIN.COR), voir src/son.s
static u8 *son_image, *son_corr, *son_tampons;
static long son_t_corr;

static u8 *son_tampons_allouer()
{
	u8 *t = (u8 *)alloc(2 * 2048 + 33 * 256 + 16);	// (src/son.s : anneau DMA de 2048 trames de 2 octets, 33 tables de volume :
	return t ? (u8 *)(((u32)t + 1) & ~1) : 0;
}

static bool __attribute__((unused)) charger_son()
{
	long t;
#if !defined(SON_COMPLET)	// (1 Mo : echantillons a mi-frequence, tools-py/son_demi.py ; memes corrections)
	son_image = lire_fichier("SONPL1M.BIN", &t);
#else
	son_image = lire_fichier("SONPLAIN.BIN", &t);
#endif
	son_corr = lire_fichier("SONPLAIN.COR", &son_t_corr);
	if (!son_tampons)							// (jeu complet : deja alloues pour l'intro)
		son_tampons = son_tampons_allouer();
	return son_image && son_corr && son_tampons;
}

#if SANS_ARBRES == 3
// puits en objet (essai 1 Mo, docs/version-1mo.md) : groupes PUITS_G0 a PUITS_G0 + PUITS_W - 1 de la carte de rendu,
// lignes PUITS_Y0 a PUITS_Y0 + PUITS_H - 1, au format des images de OBJETS.BIN (src/objets.s : plans en lignes de w
// groupes ; masque : lignes de w + 2 mots, les mots 0 et w + 1 vides, 1 = pixel de l'image ; 4 variantes : les memes)
static const s16 PUITS_G0 = 218, PUITS_W = 6, PUITS_Y0 = 89, PUITS_H = 84;
static u8 *puits_e;								// entree (OB_ENTREE octets), puis les donnees ; 0 : pas construit
static void *alloc(long n);
static void puits_construire()
{
	const s16 w2 = PUITS_W + 2;
	u32 o_plans = 32, o_masque = o_plans + 8L * PUITS_W * PUITS_H, taille = o_masque + 2L * w2 * PUITS_H;
	puits_e = (u8 *)alloc(taille);
	if (!puits_e)
		return;
	memset(puits_e, 0, taille);
	u16 *e = (u16 *)puits_e;
	e[0] = PUITS_W;
	e[1] = PUITS_H;
	*(u32 *)(puits_e + 4) = o_masque;
	for (s16 z = 0; z < 4; z++)
		*(u32 *)(puits_e + 8 + 4 * z) = o_plans;
	e[12] = 0;									// (dx, dy : pas de recadrage)
	e[13] = 0;
	for (s16 y = 0; y < PUITS_H; y++)
	{
		s16 yy = PUITS_Y0 + y, r = yy / 25, ly = yy % 25;
		for (s16 i = 0; i < PUITS_W; i++)
		{
			s16 g = PUITS_G0 + i;
			u16 t = carte_r[(s32)(g >> 1) * RANGEES + r];
			if (!t)
				continue;
			u32 *pl = (u32 *)(puits_e + o_plans + 8L * (PUITS_W * y + i));
			const u8 *fe = flux_entree(t, g & 1, ly);
			u32 m = 0xffffffff;					// (vide : le fond garde, plans a zero ; plein : masque 0)
			pl[0] = pl[1] = 0;
			if (fe[0])
			{
				const u32 *td = (const u32 *)(fe + 2);
				if (fe[0] == 8)
					m = 0;
				else
				{
					m = *(const u16 *)td;		// (masque : un mot, compacte.py plaine1m)
					td = (const u32 *)(fe + 4);
				}
				pl[0] = td[0];
				pl[1] = td[1];
			}
			((u16 *)(puits_e + o_masque))[w2 * y + i + 1] = (u16)~(u16)m;
		}
	}
}
#endif

static bool charger(const char *nom)
{
	long taille;								// (taille variable : le code des tuiles compilees depend du seuil des
	dat = lire_fichier(nom, &taille);			//  trous figes)
	if (!dat)
		return false;
	const u32 *offs = (const u32 *)dat;
	fond = dat + offs[PL_FOND];
	fond -= (s32)FOND_Y0 * FOND0_LIGNE;			//  lues : fond virtuel ; compacte.py plaine1m)
	phases = (const u16 *)(dat + offs[PL_PHASES]);
	carte = dat + offs[PL_CARTE];
	ttypes = dat + offs[PL_TTYPES];
	tdata = (const u32 *)(dat + offs[PL_TDATA]);
	fondh = dat + offs[PL_NBLOCS];
	murrec = dat + offs[PL_NBLOCS + 1];				// (FOND : la version 0 seule ; l'herbe, lignes 175-199 : la version 0 en 42
												//  groupes par ligne, decalee par le Blitter : herbe_blit)
	CHRONO_ECRIRE(nom);
	pal = (const u16 *)(dat + offs[PL_PAL]);
	carte_r = (const u16 *)(dat + offs[PL_CARTER]);
#ifdef SANS_ARBRES
#if SANS_ARBRES == 2							// essai : plus de premier plan, sauf le chateau (colonnes 436-473 de la
	memset((u16 *)carte_r, 0, 2L * 436 * RANGEES);	//  carte, x 13952-15167)
	memset((u16 *)carte_r + 474L * RANGEES, 0, 2L * (PL_CARTE_COLS - 474) * RANGEES);
#elif SANS_ARBRES == 3							// idem, mais la foret de gauche (colonnes 0-99, x 0-3199 : l'arbre-maison) gardee
	if (finale)									// (zone 10 : ses colonnes, 461 et suivantes : le chateau, le rocher, le boss ;
		memset((u16 *)carte_r, 0, 2L * 461 * RANGEES);	//  1 Mo : PLFIN1M.BIN n'a que leurs tuiles)
	else
	{
	puits_construire();							//  et le puits en objet (colonnes 109-111, construit depuis ses tuiles)
	memset((u16 *)carte_r + 100L * RANGEES, 0, 2L * (436 - 100) * RANGEES);
	memset((u16 *)carte_r + 474L * RANGEES, 0, 2L * (PL_CARTE_COLS - 474) * RANGEES);
	}
#else
	memset((u16 *)carte_r, 0, 2L * PL_CARTE_COLS * RANGEES);	// essai : plus de premier plan (arbres, piliers, chateau)
#endif
#endif
	ctab = (u32 *)(dat + offs[PL_CTAB]);
#if PP2P
	{
		const u16 *h = (const u16 *)(dat + offs[PL_NBLOCS + 2]);
		for (s16 w = 0; w < 3; w++)
		{
			pp2_fa[w] = h[w];
			pp2_fb[w] = h[3 + w];
		}
		pp2_seuil = h[6];
		fond2p = (const u8 *)(h + 8) - (s32)FOND_Y0 * F2P_PAS;
	}
#endif
	return true;
}

// objets (make_objets.py) : images, tables des ennemis, des creatures, du heros
#if PP2P
static const u16 *ob_reps;						// sans arbre a l'ecran, couleurs des places 4 w + 1 choisies pour les ennemis A
#endif											//  et B (cairns, statue : gris, pas le rouge des arbres) : nombre de palettes
												//  du premier plan, puis [palette][w] (make_objets.py representants)
static s16 zone_objets;							// (1 Mo) zone des images de la region (objets_zone_suivre)
static s16 ret_heros_img = -1, ret_ext_img = -1;
struct lignes_z_t { s16 a[4], b[4]; };				// par variante de couleurs : lignes [a, b[ d'une image (vide : a >= b)
static lignes_z_t ret_heros_l, ret_ext_l;			// (lignes deja retournees de chaque variante)
static u8 ret_heros_z, ret_ext_z;					// (variantes de couleurs retournees de l'image faite)	// (images retournees deja faites : heros_retourne ; refaites apres
static bool charger_objets()
{
	long t;
#if PP2P
	u8 *d = lire_fichier(finale ? "OBJF2P1M.BIN" : "OBJ2P1M.BIN", &t);	// (toutes les variantes de couleur : compacte.py objets1mp)
#elif defined(QUATRE_VARIANTES)							// (1 Mo : une variante de couleur par image sauf le heros ; ici toutes,
	u8 *d = lire_fichier(finale ? "OBJF1M4.BIN" : "OBJ1M4.BIN", &t);	//  comparaisons a la version 4 Mo : compacte.py objets1m4)
#else
	u8 *d = lire_fichier(finale ? "OBJF1M.BIN" : "OBJ1M.BIN", &t);	// (zone 10 : compacte.py objfin1m)
#endif
	zone_objets = 0;							// (OBJ1M.BIN : les images de la zone 0 dans la region)
	ret_heros_img = ret_ext_img = -1;
	if (!d)
		return false;
	const u32 *offs = (const u32 *)d;
	ob_img = d + offs[OB_BLOC_IMG];
	ob_data = d + offs[OB_BLOC_DATA];
	ob_enb = d + offs[OB_BLOC_ENB];
	ob_crea = d + offs[OB_BLOC_CREA];
	ob_saut = d + offs[OB_BLOC_SAUT];
	ob_mort = d + offs[OB_BLOC_MORT];
	ob_chute = d + offs[OB_BLOC_CHUTE];
	ob_pals = (const u16 *)(d + offs[OB_BLOC_PALS]);
	ob_pp = d + offs[OB_BLOC_PP];
#if PP2P
	ob_reps = finale ? 0 : (const u16 *)(d + offs[P2_BLOC_LIBRE]);	// (compacte.py objets1mp ; zone 10 : pas de bloc)
#endif
	region_deb = region_fin = 0;				// region des images de zone : de son decalage (en tete de OBJZ0.BIN) a la
	if (!finale)								//  fin des donnees
	{
#if PP2P
		long f = ouvrir("OBJP0.BIN");
#elif defined(QUATRE_VARIANTES)
		long f = ouvrir("OBJW0.BIN");
#else
		long f = ouvrir("OBJZ0.BIN");
#endif
		u32 r;
		if (f >= 0)
		{
			bool lu = Fread((short)f, 4, &r) == 4;
			Fclose((short)f);
			if (lu && disque_lu())				// (sinon : une autre disquette, relue ; pas de region)
			{
				region_deb = (u8 *)ob_data + r;
				region_fin = d + offs[OB_BLOC_DATA + 1];
			}
		}
	}
	return true;
}

static bool meme_bande(s16 a, s16 b)
{
	return phases[a * 3] == phases[b * 3] && phases[a * 3 + 1] == phases[b * 3 + 1]
		&& phases[a * 3 + 2] == phases[b * 3 + 2];
}

// genres des lignes de tuiles (paire de groupes) : [tuile][0 : X, 1 : S], bit ly (E : ni l'un ni l'autre), faits par
// preparer_lignes (preparer s'en sert avant comme brouillon)
static u32 masques[PL_NTUILES][2];

static inline s16 nb_bits(u32 m)
{
	s16 n = 0;
	for (; m; m &= m - 1)
		n++;
	return n;
}

// enregistrements des lignes de tuiles (composer_bord), carte de rendu, lignes d'arbre, bandes, fond0
// (preparations au chargement : boucles par pointeurs, sans multiplication ni indice 32 bits par element ; 68000)
static bool preparer()
{
	// (1 Mo : les tuiles gardees en flux, un par groupe, dans le fichier a la place de TDATA ; TTYPES : l'index, [tuile]
	// [groupe] -> decalage du flux, $ffffffff : absente ; les 10 tuiles du mur : enregistrements de format fixe, murrec ;
	// compacte.py plaine1m)
	const u32 *ix = (const u32 *)ttypes;
#if !PP2P
	anc_buf = (u8 *)alloc((s32)(AP_H - FOND_Y0) * ANC_PAS);	// (sans les lignes du bandeau : virtuel, comme fond)
	anc_calc = anc_prep_i = -1;
	if (!anc_buf)
		return false;
	anc_buf -= (s32)FOND_Y0 * ANC_PAS;
#endif
	fond0 = (u8 *)fond;							// (le fichier n'a que la version 0)
	for (s16 t = 0; t < PL_NTUILES; t++)
	{
		lignes_arbre[t][0] = lignes_arbre[t][1] = 0;
		tuile_recs[t] = 0;
		if (MUR2P && t >= PL_MUR0 && t < PL_MUR0 + 10)
			continue;							// (murrec : les plans 2-3 du mur, pas des tuiles)
		if (t >= PL_MUR0 && t < PL_MUR0 + 10)
		{
			const u8 *r = murrec + (s32)(t - PL_MUR0) * 25 * REC;
			tuile_recs[t] = (u32)r;
			for (s16 ly = 0; ly < 25; ly++, r += REC)
			{
				if (r[2])
					lignes_arbre[t][0] |= 1UL << ly;
				if (r[3])
					lignes_arbre[t][1] |= 1UL << ly;
			}
			continue;
		}
		for (s16 g = 0; g < 2; g++)
		{
			tuile_g[t][g] = 0;
			if (ix[2 * t + g] == 0xffffffff)
				continue;
			const u8 *e = (const u8 *)tdata + ix[2 * t + g];
			tuile_g[t][g] = (u32)e;
#if PP2P										// (demi-tuile : 25 mots longs, plans 2-3)
			for (s16 ly = 0; ly < 25; ly++)
				if (((const u32 *)e)[ly])
					lignes_arbre[t][g] |= 1UL << ly;
			continue;
#endif
			for (s16 ly = 0; ly < 25; ly++, e += e[1])
				if (e[0])
					lignes_arbre[t][g] |= 1UL << ly;
		}
	}
	if (false)
	{
	const u8 *ty = ttypes;
	const u32 *td = tdata;
	u8 *r = recs;
	for (s16 t = 0; t < PL_NTUILES; t++)
	{
		tuile_recs[t] = (u32)r;
		u32 a0 = 0, a1 = 0, m = 1;
		for (s16 ly = 0; ly < 25; ly++, m += m)
		{
			u8 t0 = *ty++, t1 = *ty++;
			if (t0)
				a0 |= m;
			if (t1)
				a1 |= m;
			*(u16 *)r = (u16)((t0 * 4 + t1) * 4);
			r[2] = t0 * 4;
			r[3] = t1 * 4;
			u32 *d = (u32 *)(r + 4);
			d[0] = td[0]; d[1] = td[1]; d[2] = td[2]; d[3] = td[3]; d[4] = td[4]; d[5] = td[5];
			td += 6;
			r += REC;
		}
		lignes_arbre[t][0] = a0;
		lignes_arbre[t][1] = a1;
	}
	}
	// densite d'arbres par groupe du monde (mur cache en foret) : lignes avec un pixel d'arbre, sous le bandeau ;
	// nombre de lignes de chaque demi-tuile d'abord (brouillon dans masques : [tuile][groupe][toutes, sous le bandeau])
	u8 *nb = (u8 *)masques;
	static_assert(sizeof(masques) >= PL_NTUILES * 4, "masques : brouillon de preparer");
	for (s16 t = 0; t < PL_NTUILES; t++)
		for (s16 h = 0; h < 2; h++)
		{
			u32 m = lignes_arbre[t][h];
			*nb++ = (u8)nb_bits(m);
			*nb++ = (u8)nb_bits(BANDEAU > 0 ? m & ~((1UL << BANDEAU) - 1) : m);
		}
	const u16 *ct = carte_r;
	u8 *ag = arbre_groupe;
	for (s16 c = 0; c < PL_CARTE_COLS; c++, ct += RANGEES)
		for (s16 h = 0; h < 2; h++)
		{
			const u8 *nh = (const u8 *)masques + h * 2;
			s16 n = nh[ct[0] * 4 + 1];				// (rangee 0 : sous le bandeau)
			for (s16 rg = 1; rg < RANGEES; rg++)
				n += nh[ct[rg] * 4];
			*ag++ = (u8)n;
		}
	nb_bandes = 0;
	for (s16 y = 0; y < H; y++)
	{
		if (y == 0 || y == AP_H || !meme_bande(y, y - 1))
			bandes_y0[nb_bandes++] = y;
		bande_de[y] = nb_bandes - 1;
	}
	bandes_y0[nb_bandes] = H;
	for (s16 k = 0; k < nb_bandes; k++)			// (lignes 0-174 : le fond ancre, voir composer ; herbe : fondh)
		fond_bandes[k] = fond + (s32)bandes_y0[k] * FOND0_LIGNE;
	return true;
}

// ---------------------------------------------------------------------------------------------------------------------
//	Divisions 16 bits (divu.w) : les valeurs de la plaine tiennent sur 16 bits ; gcc appellerait sa division 32 bits
//	logicielle (~0.3 VBL par image pour les 11 bandes)

static inline u16 divu16(u32 n, u16 d, u16 *reste)
{
	__asm__("divu.w %1,%0" : "+d"(n) : "dm"(d) : "cc");
	*reste = (u16)(n >> 16);
	return (u16)n;
}

static inline u32 mulu16(u16 a, u16 b)			// 16 x 16 -> 32 bits (gcc appelle une routine 32 bits)
{
	u32 r = a;
	__asm__("mulu.w %1,%0" : "+d"(r) : "dm"(b) : "cc");
	return r;
}

// decalage o de la bande k (comme l'original : fonction de la base seule)
static inline u16 decalage16(s16 k, u16 base)
{
	const u16 *p = &phases[bandes_y0[k] * 3];
	u16 r, q = divu16(mulu16(base, p[0]) + p[1], p[2], &r);
	divu16(q, 320, &r);
	return r;
}

// ---------------------------------------------------------------------------------------------------------------------
//	Plans des lignes 0-174 (arbres, src/compo.s : composer_lignes) : pour chaque ligne, la liste des morceaux de code de
//	toute la largeur du monde (plans du monde, faits au chargement) ; les tuiles qui sur cette ligne ne font que
//	recopier le fond (E) ou sauter des groupes pleins ou figes (S) sont fusionnees en une entree (n groupes), les autres
//	(X) ont leur morceau (paire de groupes). Le plan d'une fenetre est une tranche de cette liste : seuls trois mots
//	sont retouches (entree de gauche et de droite rognees, fin de ligne apres), et remis quand la fenetre bouge.
//	Mur : plans par rangee (tables de 25 adresses, composer_code).

static u32 tab_fin[25];							// fin de ligne (mur)
static u32 plan_vide2[1];						// ligne en mode B : rien
static u32 plans_lignes[AP_H];					// ligne -> premiere entree de son plan
// mode de chaque ligne : A = ruban des arbres (compose) ; B = fond0 direct (ligne sans arbre dans la fenetre, herbe
// 175-178) ; M = ruban du mur (lignes 179-199 : mur compose sur l'herbe)
enum { LIGNE_A = 0, LIGNE_B = 1, LIGNE_M = 2, LIGNE_H = 3 };	// H : bandeau (tampon fixe, BANDEAU)
static u8 mode_l[H];							// (adresse paire : lue en mots longs)
static u16 structure_ver = 1;					// change avec mode_l (liste d'affichage a regenerer)

enum { G_E = 0, G_S = 1, G_X = 2 };				// genre d'une entree : recopie, saut, morceau
// (structures lues par retoucher_lignes, src/compo.s)
struct info_t { u16 n, t100; u8 g, libre[3]; };	// entree : groupes, tuile * 100 (X : octets dans ct1/ct2), genre
struct ligne_t
{
	u32 *pse;									// entree de gauche (dans les adresses de code du plan du monde)
	info_t *psi;								// son info
	u32 *pee;									// entree de droite
	info_t *pei;
	s16 sg, eg;									// leur premier groupe
	u32 v[3];									// mots d'origine sous les retouches
	const u32 *ct1, *ct2;						// morceaux des demi-tuiles (variantes 1, 2) de cette ligne
	s16 retouche, libre;
};
static_assert(sizeof(ligne_t) == 44, "ligne_t : voir LG_TAILLE dans compo.s");
static_assert(sizeof(info_t) == 8, "info_t : 8 octets");
static ligne_t lg[AP_H];
static u8 modes_a[AP_H];						// toutes les lignes en mode A (mesure)
static u32 plans_essai[AP_H];
static u16 code_saut[NG * 6];					// saut de n groupes : lea 8n(a0),a0 ; lea 8n(a1),a1 ; suite2 (12 octets)

static void preparer_tables_code()
{
	for (s16 ly = 0; ly < 25; ly++)
		tab_fin[ly] = (u32)code_fin_ligne;
	plan_vide2[0] = (u32)code_fin_ligne2;
	for (s16 n = 1; n <= NG; n++)
	{
		u16 *c = &code_saut[(n - 1) * 6];
		c[0] = 0x41E8; c[1] = 8 * n; c[2] = 0x43E9; c[3] = 8 * n; c[4] = 0x2A5A; c[5] = 0x4ED5;
	}
}

static inline u32 adr_suite(u8 g, s16 n)		// recopie ou saut de n groupes (1-21)
{
	return g == G_E ? (u32)code_copie2 + (NG - n) * 4 : (u32)&code_saut[(n - 1) * 6];
}

static u32 suites[NG + 1][2];					// [n][genre E, S] : adresse_suite (retoucher_lignes)

static void preparer_suites()
{
	for (s16 n = 1; n <= NG; n++)
	{
		suites[n][G_E] = adr_suite(G_E, n);
		suites[n][G_S] = adr_suite(G_S, n);
	}
}

static u8 bit_bas[256];						// octet -> rang de son bit le plus bas
static const u32 LIGNES25 = (1UL << 25) - 1;

// lignes d'une rangee qui commencent une entree dans la colonne de la tuile t (tuile X, ou genre different de celui de
// la colonne precedente : lignes E, S de la colonne precedente dans le, ls, mis a jour ; 0 avant la 1re colonne)
static inline u32 nouvelles(u16 t, u32 &le, u32 &ls, u32 &x)
{
	x = masques[t][0];
	u32 s = masques[t][1], e = LIGNES25 & ~(x | s);
	u32 nv = LIGNES25 & ~((e & le) | (s & ls));
	le = e;
	ls = s;
	return nv;
}

// entree en cours de chaque ligne de la rangee (2e passe)
struct curseur_t { u32 *e; info_t *q; const u8 *morceaux; u32 libre; };

// lignes de nv dans la colonne c (t100 = 100 x tuile ; genres x, s) : fin de l'entree en cours (c > 0), nouvelle
// entree (c < PL_CARTE_COLS) ; une entree garde sa colonne de depart dans n jusqu'a sa fin (n = 2 x colonnes)
// (fonction a part : gcc 4.6 garde alors ses variables dans les registres)
static void __attribute__((noinline)) entrees_colonne(curseur_t *cur, u32 nv, u32 x, u32 s, s16 c, u16 t100)
{
	for (; nv; nv >>= 8, x >>= 8, s >>= 8, cur += 8)
	{
		u8 xb = (u8)x, sb = (u8)s;				// (genres des 8 lignes de cur)
		for (u8 b = (u8)nv; b; b &= b - 1)
		{
			u8 bit = b & -b;
			curseur_t *k = cur + bit_bas[b];
			info_t *q = k->q;
			if (c)								// fin de l'entree en cours
			{
				u16 n = (u16)(2 * (c - q->n));
				q->n = n;
				if (q->g != G_X)
					*k->e = suites[n < NG ? n : NG][q->g];	// (> 21 : toujours rognee)
			}
			if (c == PL_CARTE_COLS)
				continue;
			k->q = ++q;
			u32 *e = ++k->e;
			q->n = (u16)c;
			q->t100 = t100;
			if (xb & bit)
			{
				q->g = G_X;
				*e = *(const u32 *)(k->morceaux + t100);
			}
			else
				q->g = sb & bit ? G_S : G_E;
		}
	}
}

// Les 25 lignes d'une rangee de la carte (y = 25 rg + ly) sont traitees ensemble : un mot de 32 bits par colonne (bit
// ly), seules les lignes qui commencent une entree sont visitees (14 400 entrees pour 134 400 couples ligne, colonne).
static bool __attribute__((unused)) preparer_lignes()
{
	const u8 *ty = ttypes;
	for (s16 t = 0; t < PL_NTUILES; t++)
	{
		u32 x = 0, s = 0, m = 1;
		for (s16 ly = 0; ly < 25; ly++, m += m)
		{
			u8 a = *ty++, b = *ty++;
			if (t && (a || b))
			{
				if (a >= 2 && b >= 2)
					s |= m;
				else
					x |= m;
			}
		}
		masques[t][0] = x;
		masques[t][1] = s;
	}
	for (s16 i = 1; i < 256; i++)
	{
		s16 k = 0;
		while (!((i >> k) & 1))
			k++;
		bit_bas[i] = (u8)k;
	}
	// 1re passe : nombre d'entrees de chaque ligne, par compteurs "verticaux" (bit ly de cpt[i] = bit i du compteur de
	// la ligne ly : une addition de 32 bits compte pour les 25 lignes ; 768 colonnes au plus : 10 bits)
	s16 nb_l[AP_H];
	s32 total = 0;
	for (s16 rg = 0; rg < RANGEES; rg++)
	{
		u32 cpt[10] = { 0 };
		const u16 *ct = carte_r + rg;
		u32 le = 0, ls = 0, x;
		for (s16 c = 0; c < PL_CARTE_COLS; c++, ct += RANGEES)
			for (u32 *p = cpt, r = nouvelles(*ct, le, ls, x); r; p++)
			{
				u32 retenue = *p & r;
				*p ^= r;
				r = retenue;
			}
		for (s16 ly = 0; ly < 25; ly++)
		{
			s16 n = 0;
			for (s16 i = 9; i >= 0; i--)
				n = n * 2 + (s16)((cpt[i] >> ly) & 1);
			nb_l[rg * 25 + ly] = n;
			total += n + 1;
		}
	}
	u8 *m = (u8 *)alloc(total * (4 + sizeof(info_t)));
	if (!m)
		return false;
	u32 *pe = (u32 *)m;
	info_t *pi = (info_t *)(pe + total);
	// 2e passe : entrees
	curseur_t cur[25];
	for (s16 rg = 0; rg < RANGEES; rg++)
	{
		for (s16 ly = 0; ly < 25; ly++)
		{
			ligne_t &L = lg[rg * 25 + ly];
			L.pse = L.pee = pe;
			L.psi = L.pei = pi;
			L.sg = L.eg = 0;
			L.retouche = 0;
			L.ct1 = ctab + PL_NTUILES * 25 + ly;
			L.ct2 = ctab + 2 * PL_NTUILES * 25 + ly;
			cur[ly].e = pe - 1;
			cur[ly].q = pi - 1;
			cur[ly].morceaux = (const u8 *)(ctab + ly);	// (morceau de la tuile t : + 100 t)
			s16 n = nb_l[rg * 25 + ly];
			pe[n] = (u32)code_fin_ligne2;			// fin du monde (jamais atteinte)
			pi[n].n = 0x4000;						// (premier groupe + n tient sur 16 bits signes)
			pi[n].g = G_E;
			pi[n].t100 = 0;
			pe += n + 1;
			pi += n + 1;
		}
		const u16 *ct = carte_r + rg;
		u32 le = 0, ls = 0, x;
		for (s16 c = 0; c < PL_CARTE_COLS; c++, ct += RANGEES)
		{
			u16 t = *ct;
			u32 nv = nouvelles(t, le, ls, x);
			if (nv)
				entrees_colonne(cur, nv, x, ls, c, t * 100);
		}
		entrees_colonne(cur, LIGNES25, 0, 0, PL_CARTE_COLS, 0);	// fin des entrees
	}
	return true;
}

// changements de palette (fixes) : premiere et derniere couleur changees a chaque ligne (z < 0 : aucune)
static s8 pal_a[H], pal_z[H];
static u8 bande_debut[H];						// premiere ligne d'une bande

// panneau "IN" des portes (lignes 94-174) : une seule variante de couleurs par image en 1 Mo, celle des montagnes (place 7 :
// le rouge, a partir de la ligne 97) ; la place 7 le prend des la ligne 91 (celle d'un changement de bande) tant qu'un
// panneau est affiche (sinon 323 : ombres de la tete du heros en saut). Avant (2026-12-15) : haut des lettres violet
static const s16 PANNEAU_LIGNE = 91, PANNEAU_PLACE = 7;
static u16 *panneau_imm[NB_TAMPONS];
static inline bool panneau_rouge() { return !PP2P && !finale; }
// bandeau : premiere des places des arbres reecrites a chaque image (arbres_imm ; PP2P : places 5-15, celles des arbres
// 4 w + g ; 4, 8, 12 : couleurs libres, fixes)
static const s16 ARB_P0 = PP2P ? 5 : 9;
static bool plans_deja;							// false : modes des lignes a refaire (bandeau change)
static bool message_vu;							// message a l'ecran : lignes du degrade dans la liste
static u16 pal_ver;								// change a chaque preparer_palette (lignes a entree de la liste)
static void preparer_palette()
{
	pal_ver++;
	message_vu = false;							// (message_degrade le remet a l'image suivante)
	for (s16 y = 1; y < H; y++)
	{
		const u16 *p = &pal[y * 16], *q = &pal[(y - 1) * 16];
		s16 a = 16, z = -1;
		for (s16 k = 0; k < 16; k++)
			if (p[k] != q[k])
			{
				if (a == 16)
					a = k;
				z = k;
			}
		if (bandeau_h && y == bandeau_h)		// fin du bandeau : les couleurs des arbres (9-15) toujours ecrites
		{									//  (reecrites a chaque image : couleurs_arbres)
			if (a > ARB_P0)
				a = ARB_P0;
			z = 15;
		}
		if (y == AP_H)							// sous le premier plan (mur) : ses couleurs 9-15 toujours ecrites (au-dessus,
		{										//  celles des arbres changent selon la position ; zone 10 : des couleurs du
			if (a > ARB_P0)							//  mur peuvent egaler celles du depart)
				a = ARB_P0;
			z = 15;
		}
#if PP2P										// (2 + 2 : les places du flash et de la torche toujours ecrites a leur ligne :
		s16 force = y == 97 ? 8 : y == 76 ? TORCHE_PLACE : -1;	//  immediats ; FLASH_LIGNE, FLASH_PLACE, TORCHE_LIGNE)
		if (force >= 0)
		{
			if (a > force)
				a = force;
			if (z < force)
				z = force;
		}
#endif
		if (y == PANNEAU_LIGNE && panneau_rouge())
		{
			if (a > PANNEAU_PLACE)
				a = PANNEAU_PLACE;
			if (z < PANNEAU_PLACE)
				z = PANNEAU_PLACE;
		}
		pal_a[y] = (s8)a;
		pal_z[y] = (s8)z;
		bande_debut[y] = bande_de[y] != bande_de[y - 1];
	}
}

// WELCOME et IT OPENS (lignes 70-79) : le degrade de rouges de l'original (une couleur par ligne : 522 733 944 b55 d66 b55
// 944 733 522 311), une couleur toutes les deux lignes (la liste ne change pas a deux lignes consecutives) dans la place
// du rouge, seulement tant que le message est affiche (avant, 2026-12-15 : rouge a00 et noir)
#define STE_(c) (u16)((((c) >> 1) & 0x777) | (((c) << 3) & 0x888))
static const s16 MESSAGE_Y0 = 70, MESSAGE_Y1 = 80;
static const u16 message_rouges[5] = { STE_(0x622), STE_(0xA44), STE_(0xD66), STE_(0x944), STE_(0x411) };
static s16 message_refaire;						// images ou tout recomposer apres un changement (une par tampon)
static s8 message_a[6], message_z[6];			// (pal_a, pal_z sans message)
static void message_degrade(bool vu)
{
	if (vu == message_vu)
		return;
	message_vu = vu;
	for (s16 k = 0; k < 6; k++)					// (ligne 80 : couleur normale remise)
	{
		s16 y = MESSAGE_Y0 + 2 * k;
		if (vu)
		{
			message_a[k] = pal_a[y];
			message_z[k] = pal_z[y];
			if (pal_a[y] > LIGHT_PLACE)
				pal_a[y] = LIGHT_PLACE;
			if (pal_z[y] < LIGHT_PLACE)
				pal_z[y] = LIGHT_PLACE;
		}
		else
		{
			pal_a[y] = message_a[k];
			pal_z[y] = message_z[k];
		}
	}
	structure_ver++;
	plans_deja = false;							// (modes des lignes : espacement refait)
	message_refaire = NB_TAMPONS;
}

static void mode_a(s16 y)						// ligne y composee (mode A)
{
	mode_l[y] = LIGNE_A;
}

// La liste ne sait pas changer a la ligne 1 ni a deux lignes consecutives (src/liste.s : declenchement une ligne plus
// tot) : une ligne libre qui creerait un tel changement repasse en mode A (lignes 0-174 ; la suite est toujours en B).
static inline bool evenement(s16 y)				// la ligne y a une entree
{
	return mode_l[y] != mode_l[y - 1] || (mode_l[y] == LIGNE_B && bande_debut[y]) || pal_z[y] >= 0;
}

// seules les lignes ou le mode change peuvent etre en conflit (les autres entrees sont fixes)
static void espacer_entrees()
{
	for (s16 tour = 0; tour < 4; tour++)
	{
		bool change = false;
		const u8 *m = mode_l;
		for (s16 y = 1; y < AP_H; y++)
		{
			if (m[y] == m[y - 1] || (y > 1 && !evenement(y - 1) && !evenement(y + 1)))
				continue;
			// conflit : changement de mode a la ligne 1 ou a cote d'une autre entree
			mode_a(m[y] == LIGNE_B ? y : y - 1);
			change = true;
		}
		if (!change)
			break;
	}
}

// modes des lignes (une ligne sans pixel d'arbre dans la fenetre : mode B), puis retouches des plans des lignes A
// Mur absent en foret (MUR_FORET = 0 ou touche M) : des trous dans le mur, dans ses propres coordonnees (il defile
// 3.5 fois plus vite que les arbres), un par foret. Foret = bases ou la densite (groupes de 16 px avec un pixel
// d'arbre, ligne par ligne, dans la fenetre, lignes BANDEAU-174) depasse MUR_DENSITE ; clairieres de moins de
// MUR_CLAIRIERE pas fusionnees. Entree dans la foret (base Bs) : la fin du mur est au bord droit de l'ecran, puis
// defile jusqu'a disparaitre ; sortie (base Be) : son debut entre par la droite (et l'inverse en marchant a gauche).
// Densites : depart 710, 150 px a gauche 1945, foret dense 2600-2900. (Avant : au moins 120 lignes avec un arbre :
// le grand arbre du depart cachait le mur.) Ecran entierement dans un trou : lignes 179-199 en herbe directe (mode B).
static bool mur_foret = MUR_FORET, mur_visible = true, mur_bascule;
static const s16 MUR_DENSITE = 1500, MUR_CLAIRIERE = 46;
// devant le chateau (zone 4, idee du proprietaire : piliers et ruines couvrent toutes les lignes, ~0.3 VBL de mur en
// moins) : plus de mur a partir de cette base, comme une foret qui va jusqu'au chateau ; le premier pilier (colonne
// 424) entre a la camera ~13245, le mur a fini de defiler (~46 pas) juste avant
static const s16 MUR_CHATEAU = 0x19a0;
static const int MUR_TROUS_MAX = 32;
static s16 mur_trous[MUR_TROUS_MAX][2], nb_mur_trous;	// [G1, G2[ en groupes du monde du mur
static s16 plan_mur_w0 = -1000;


static void preparer_plans(s16 w0)
{
	const u16 *carte0 = carte_r + (s32)(w0 >> 1) * RANGEES;
	// lignes de chaque rangee avec un pixel d'arbre dans la fenetre : si rien n'a change (foret dense : presque
	// toujours), les modes, l'espacement des entrees et la liste restent les memes (~40 000 cycles de moins)
	u32 masques[RANGEES];
	static u32 masques_prec[RANGEES];
	static bool mur_modes;
	bool pareil = plans_deja && mur_modes == mur_visible;
	mur_modes = mur_visible;
	for (s16 rg = 0; rg < RANGEES; rg++)
	{
		u32 arbre = 0;
		const u16 *ct = carte0 + rg;
		for (s16 w = w0; w < w0 + NG; ct += RANGEES)
		{
			u16 t = *ct;
			s16 n = (w & 1) ? 1 : (w + 1 < w0 + NG ? 2 : 1);	// groupes de cette tuile dans la fenetre
			if (t)
			{
				if (n == 2)
					arbre |= lignes_arbre[t][0] | lignes_arbre[t][1];
				else
					arbre |= lignes_arbre[t][w & 1];
			}
			w += n;
		}
		masques[rg] = arbre;
		pareil &= arbre == masques_prec[rg];
		masques_prec[rg] = arbre;
	}
	plans_deja = true;
	if (pareil)
		return;
	u8 *ml = mode_l;
	for (s16 rg = 0; rg < RANGEES; rg++)
	{
		u32 arbre = masques[rg];
		for (s16 ly = 0; ly < 25; ly++, arbre >>= 1)
			*ml++ = (MODE_B && !(arbre & 1)) ? LIGNE_B : LIGNE_A;
	}
	for (s16 y = 0; y < bandeau_h; y++)
		mode_l[y] = LIGNE_H;
	for (s16 y = bandeau_h; y < titre_ciel; y++)
		mode_l[y] = LIGNE_B;
	for (s16 y = AP_H; y < H; y++)
		mode_l[y] = y < PL_MUR_Y || !mur_visible ? LIGNE_B : LIGNE_M;	// herbe, puis mur sur l'herbe
	espacer_entrees();
	static u32 mode_prec[H / 4];				// structure de la liste d'affichage changee ? (mots longs : memcmp et
	const u32 *ml4 = (const u32 *)mode_l;		//  memcpy de la bibliotheque d'AGT vont octet par octet)
	bool change = false;
	for (s16 k = 0; k < H / 4; k++)
		if (mode_prec[k] != ml4[k])
		{
			mode_prec[k] = ml4[k];
			change = true;
		}
	if (change)
		structure_ver++;
}

// plan du mur : une seule "rangee" (lignes 179-199), colonne c du monde -> tuile PL_MUR0 + c mod 10 (motif de 320 px)
static u8 plan_mur[256];
static u32 plans_mur_lignes[PL_MUR_H];

static u32 tab_herbe[2][25];					// groupes du mur dans un trou : herbe recopiee (1 ou 2 groupes)

static inline bool dans_trou(s16 w)
{
	if (mur_foret)
		return false;
	for (s16 i = 0; i < nb_mur_trous; i++)
		if (w >= mur_trous[i][0] && w < mur_trous[i][1])
			return true;
	return false;
}

#if MUR2P
// Plans 2-3 du mur dans le ruban du tampon b : seulement les colonnes entrees dans la fenetre depuis la derniere image de ce
// tampon (comme beast-ste). Le groupe w de la ligne y partage sa place avec les groupes w +- 21 k des lignes y -+ k, jamais
// dans la meme fenetre. Fenetre sortie des MUR_ANNEAU groupes du ruban : recentre, tout est reecrit.
static void mur2p_base(s16 b)					// (avant tout usage de MUR_DEC pour cette image)
{
	s16 d = mur_w0 - mur2_base[b];
	if (mur2_prec[b] != -1000 && d >= 0 && d <= MUR_ANNEAU)
		return;
	mur2_base[b] = mur2_prec[b] != -1000 && mur_w0 < mur2_prec[b] ? mur_w0 - (MUR_ANNEAU - 4) : mur_w0 - 4;
	mur2_prec[b] = -1000;
}
static void mur2p_colonnes(u8 *rm, s16 b)
{
	static const u32 zero[PL_MUR_H] = { 0 };
	s16 w0 = mur_w0, p = mur2_prec[b], a, z;
	if (p == -1000 || p - w0 >= NG || w0 - p >= NG)
		a = w0, z = w0 + NG - 1;
	else if (w0 > p)
		a = p + NG, z = w0 + NG - 1;
	else
		a = w0, z = p - 1;
	u16 j;
	divu16((u32)(u16)a, 20, &j);				// (groupe du motif)
	for (s16 w = a; w <= z; w++, j = j == 19 ? 0 : j + 1)
	{
		bool t = dans_trou(w);
		const u32 *s = t ? zero : (const u32 *)murrec + j;
		s16 ps = t ? 0 : 20;
		u32 *d = (u32 *)(rm + 8 * (s32)MUR_DEC(w) + 4);
		for (s16 y = 0; y < PL_MUR_H; y++, d += RUBAN_LIGNE / 4, s += ps)
			*d = *s;
	}
	mur2_prec[b] = w0;
}
#endif

// au moins un groupe du mur visible dans la fenetre du mur (groupes mw0 a mw0 + 20, ou 19 sans decalage fin) ?
static bool mur_present(s16 mw0, s16 hs)
{
	if (mur_foret)
		return true;
	s16 fin = mw0 + (hs ? NG : NG - 1);
	for (s16 i = 0; i < nb_mur_trous; i++)
		if (mw0 >= mur_trous[i][0] && fin <= mur_trous[i][1])
			return false;
	return true;
}

// Bords des trous cales sur des colonnes vides du motif du mur (320 px, colonnes de 16 px 2, 3 et 19 : rien ;
// signale par le proprietaire : la coupe tombait au milieu de la barriere) : la fin du mur avant une colonne vide
// (premier groupe du trou en colonne 2 ou 19), sa reprise juste apres (colonne 4 ou 0) ; le plus proche.
static const s16 coupe_fin[2] = { 2, 19 }, coupe_debut[2] = { 4, 0 };

static s16 caler_trou(s16 g, const s16 *col, s16 n)
{
	for (s16 d = 0; d < 10; d++)
		for (s16 sgn = -1; sgn <= 1; sgn += 2)
		{
			s16 h = g + sgn * d;
			u16 c;
			divu16((u32)(u16)h, 20, &c);
			for (s16 k = 0; k < n; k++)
				if (c == col[k])
					return h;
		}
	return g;
}

static void preparer_trous_mur()
{
	for (s16 ly = 0; ly < 25; ly++)
	{
		tab_herbe[0][ly] = (u32)code_copie + (NG - 1) * 4;
		tab_herbe[1][ly] = (u32)code_copie + (NG - 2) * 4;
	}
	// forets : bases ou la densite de la fenetre des arbres (w0 = (2 base + 3) / 16) depasse MUR_DENSITE
	static s16 foret[64][2];
	s16 nf = 0, bs = -1, wd = -1, densite = 0;
	const s16 BASE_MAX = (s16)((2L * PL_CARTE_COLS * 16 - 340) / 2);
	for (s16 b = 0; b <= BASE_MAX + 1; b++)
	{
		if (b == MUR_CHATEAU + 1 && b <= BASE_MAX)
			b = BASE_MAX + 1;					// (au-dela du chateau, toujours la foret : rien ne change jusqu'au bout)
		bool f = false;
		if (b <= BASE_MAX)
		{
			s16 w0 = (s16)((2 * b + 3) >> 4);
			if (w0 == wd + 1 && wd >= 0)		// (la fenetre avance d'un groupe : glissement)
			{
				densite += arbre_groupe[w0 + NG - 1] - arbre_groupe[wd];
				wd = w0;
			}
			else if (w0 != wd)
			{
				densite = 0;
				for (s16 w = w0; w < w0 + NG; w++)
					densite += arbre_groupe[w];
				wd = w0;
			}
			f = densite > MUR_DENSITE || b >= MUR_CHATEAU;
		}
		if (f && bs < 0)
			bs = b;
		else if (!f && bs >= 0)
		{
			if (nf > 0 && bs - foret[nf - 1][1] < MUR_CLAIRIERE)
				foret[nf - 1][1] = b;			// clairiere courte : la foret precedente continue
			else if (nf < 64)
			{
				foret[nf][0] = bs;
				foret[nf][1] = b;
				nf++;
			}
			bs = -1;
		}
	}
	// trous du mur : [mu(Bs) + 320, mu(Be) + 320[ (mu : pixel du monde du mur au bord gauche de l'ecran)
	nb_mur_trous = 0;
	for (s16 i = 0; i < nf && nb_mur_trous < MUR_TROUS_MAX; i++)
	{
		s32 m1 = (s32)foret[i][0] * PL_MUR_NUM + PL_MUR_P + 304 + 320;
		s32 m2 = (s32)foret[i][1] * PL_MUR_NUM + PL_MUR_P + 304 + 320;
		mur_trous[nb_mur_trous][0] = caler_trou((s16)((m1 + 8) >> 4), coupe_fin, 2);
		mur_trous[nb_mur_trous][1] = caler_trou((s16)((m2 + 8) >> 4), coupe_debut, 2);
		nb_mur_trous++;
	}
}

static void preparer_plan_mur(s16 w0)
{
	u32 *e = (u32 *)plan_mur;
	u16 c10;
	divu16((u32)(w0 >> 1), 10, &c10);			// colonne mod 10
	for (s16 w = w0; w < w0 + NG; )
	{
		bool trou = dans_trou(w);
		s16 n = (!(w & 1) && w + 1 < w0 + NG && dans_trou(w + 1) == trou) ? 2 : 1;	// (bord d'un trou : demi-tuile)
		s16 var = n == 2 ? 0 : (w & 1) ? 2 : 1;
		if (trou)
			*e++ = (u32)tab_herbe[n - 1];
		else
			*e++ = (u32)&ctab[((s32)var * PL_NTUILES + PL_MUR0 + c10) * 25];
		w += n;
		if (!(w & 1) && ++c10 == 10)			// tuile suivante
			c10 = 0;
	}
	*e = (u32)tab_fin;
	for (s16 y = 0; y < PL_MUR_H; y++)
		plans_mur_lignes[y] = (u32)plan_mur;
}

// ---------------------------------------------------------------------------------------------------------------------
//	Liste d'affichage d'un tampon (src/liste.s) : une entree = un morceau de code genere (ecritures immediates), declenche
//	par le Timer B a la fin de la ligne qui precede l'entree

static const int LISTE_MOTS = 1280;				// (1 Mo : 848 mots au plus mesures, -DSAUVE_MESURE : m $244 ; docs/version-1mo.md)
static const int LISTE_ENTETE = 10;				// mots avant le code (src/liste.s)
static u16 listes[NB_TAMPONS][LISTE_MOTS];

// generateur de code 68000 (ecritures en adresse courte absolue $ffff8xxx / $fffffaxx)
struct code_t
{
	u16 *p;
	u16 *suivant;								// immediat a completer : adresse de l'entree suivante
	u16 *cible;									// immediat du cmp.w de l'attente de la derniere entree
	inline void mot(u16 m) { *p++ = m; }
	inline void octet(u8 v, u16 adr) { mot(0x11FC); mot(v); mot(adr); }			// move.b #v,adr.w
	inline void long_(u32 v, u16 adr) { mot(0x21FC); mot(v >> 16); mot((u16)v); mot(adr); }	// move.l #v,adr.w
	inline void mot_(u16 v, u16 adr) { mot(0x31FC); mot(v); mot(adr); }			// move.w #v,adr.w
};

struct affichage_t { u32 adr; u8 hs, lw; };

// registres video d'une ligne : ruban (mode A) ou fond0 avec le decalage de sa bande (mode B) ; decalages des lignes
// en tables (gcc appelle une routine lente pour une multiplication 32 bits)
static u16 off_ruban[H], off_fond0[H];			// 168 y, 320 y (< 65536)

static void preparer_offsets()
{
	for (s16 y = 0; y < H; y++)
	{
		off_ruban[y] = (u16)(RUBAN_LIGNE * (u16)y);
		off_fond0[y] = (u16)(FOND0_LIGNE * (u16)y);
	}
}

static u8 *bandeau[NB_TAMPONS];					// bandeau fixe (BANDEAU lignes de 160 octets)
static const int BANDEAU_LIGNE = 160;

static inline void registres(affichage_t &a, s16 y, s16 b, s16 w0, s32 camera, const s16 *p0)
{
	if (mode_l[y] == LIGNE_H)
	{
		a.adr = (u32)bandeau[b] + (u16)(BANDEAU_LIGNE * y);
		a.hs = 0;
		a.lw = 0;
	}
	else if (mode_l[y] == LIGNE_M)
	{
		a.adr = (u32)mur_ruban[b] + (u16)(off_ruban[y] - off_ruban[PL_MUR_Y]) + 8 * (u32)(u16)MUR_DEC(mur_w0);
		a.hs = mur_hs;
		a.lw = a.hs ? 0 : 4;
	}
	else if (mode_l[y] == LIGNE_B)
	{
		s16 p = p0[bande_de[y]];
		a.adr = (u32)(y >= FB_Y1 ? fond0 : fond0b[b]) + off_fond0[y] + 8 * (u32)(u16)(p >> 4);	// (sous FB_Y1 :
																	//  aucun objet, une bande commence a AP_H)
		a.hs = p & 15;
		a.lw = a.hs ? (FOND0_LIGNE - 168) / 2 : (FOND0_LIGNE - 160) / 2;
	}
	else
	{
		a.adr = (u32)ruban[b] + off_ruban[y] + 8 * (u32)(u16)w0;
		a.hs = (camera + 3) & 15;
		a.lw = a.hs ? 0 : 4;
	}
}

// Comptage du Timer B jamais arrete : le MFP recharge le compteur depuis son registre de donnees a chaque interruption.
// L'entree k ecrit donc l'ecart entre les entrees k + 1 et k + 2 ; le VBL arme la premiere (ligne - 1) puis ecrit
// l'ecart vers la deuxieme. Le retard d'une interruption ne decale pas la suite. (Arreter, ecrire puis relancer le
// compteur ne le rechargeait pas toujours sous Hatari : entrees en avance.)
struct etat_liste
{
	s16 n, y_prec;
	u16 *tbdr1, *tbdr2;							// immediats "move.b #ecart,tbdr" des deux dernieres entrees
};

extern "C" void liste_rien();					// fin de chaine (src/liste.s)

#if LISTE_DUMP
static s16 dump_y[64], dump_n;
static u16 dump_cible[64];
static volatile u16 dump_reste[64];				// d1 apres l'attente (29 environ : une ligne d'attente ; -1 = abandon)
static volatile u16 dump_lu[64];				// derniere valeur lue du compteur
#endif

// debut d'une entree (ligne y >= 2, declenchee a la fin de la ligne y - 2) : ecarts, chainage, puis attente du debut
// de la ligne y : le compteur d'adresse video (mots $ff8207/$ff8209) atteint `cible` (fin de la ligne y - 1)
static void entree(code_t &c, u16 *liste, etat_liste &e, s16 y, u16 cible)
{
#if LISTE_DUMP
	if (dump_n < 64)
	{
		dump_y[dump_n] = y;
		dump_cible[dump_n++] = cible;
	}
#endif
	if (e.n == 0)
	{
		liste[0] = y - 1;						// declenchement une ligne plus tot
		liste[1] = 0;
		*(u32 *)&liste[2] = (u32)c.p;
	}
	else
	{
		if (e.n == 1)
			liste[1] = y - e.y_prec;			// ecart vers la deuxieme entree (ecrit par le VBL)
		else
			*e.tbdr2 = y - e.y_prec;			// ecrit par l'entree n - 2
		c.suivant[0] = (u16)((u32)c.p >> 16);	// vecteur ecrit par l'entree precedente
		c.suivant[1] = (u16)(u32)c.p;
	}
	e.y_prec = y;
	e.n++;
	c.mot(0x48E7); c.mot(0xC080);				// movem.l d0-d1/a0,-(sp)
	c.mot(0x41F8); c.mot(0x8207);				// lea $ffff8207.w,a0
	c.mot(0x7200 | liste_tours);							// moveq #40,d1 (au plus ~3 lignes d'attente)
	c.mot(0x0108); c.mot(0x0000);				// .w: movep.w 0(a0),d0
	c.mot(0x0C40); c.cible = c.p; c.mot(cible);	// cmp.w #cible,d0
	c.mot(0x57C9); c.mot(0xFFF6);				// dbeq d1,.w
	if (liste_delai)							// Mega STE a 16 MHz (src/liste.s, liste_mste)
	{
		c.mot(0x7200 | liste_delai);			// moveq #delai,d1
		c.mot(0x51C9); c.mot(0xFFFE);			// .d: dbra d1,.d
	}
#if LISTE_DUMP
	if (dump_n <= 64)
	{
		u32 a = (u32)&dump_reste[dump_n - 1];
		c.mot(0x33C1); c.mot(a >> 16); c.mot((u16)a);	// move.w d1,a.l
		a = (u32)&dump_lu[dump_n - 1];
		c.mot(0x33C0); c.mot(a >> 16); c.mot((u16)a);	// move.w d0,a.l
	}
#endif
}

// fin d'une entree : ecart (complete plus tard ; 0 = 256 lignes : plus rien avant le VBL), vecteur (complete par
// l'entree suivante ; sinon fin de chaine), fin d'interruption
static void fin_entree(code_t &c, etat_liste &e)
{
	c.mot(0x11FC); e.tbdr2 = e.tbdr1; e.tbdr1 = c.p; c.mot(0); c.mot(0xFA21);	// move.b #ecart,tbdr
	u32 rien = (u32)liste_rien;
	c.mot(0x21FC); c.suivant = c.p; c.mot(rien >> 16); c.mot((u16)rien); c.mot(0x0120);	// move.l #suivante,$120.w
	c.mot(0x08B8); c.mot(0); c.mot(0xFA0F);		// bclr #0,isra (fin d'interruption)
	c.mot(0x4CDF); c.mot(0x0103);				// movem.l (sp)+,d0-d1/a0
	c.mot(0x4E73);								// rte
}

// flash du heros (blanc) dans les montagnes : la couleur de la place FLASH_PLACE, ecrite a la ligne FLASH_LIGNE par
// la liste, devient blanche pendant le flash (le heros y est dessine en silhouette) ; immediat de cette ecriture par
// tampon
static const s16 FLASH_LIGNE = 97, FLASH_PLACE = 8;
static u16 *flash_imm[NB_TAMPONS];

// "LIGHT!" (torche de la zone 4, lignes 82-92) en rouge et noir : la place de WELCOME (LIGHT_PLACE),
// remise au gris des nuages a la ligne LIGHT_LIGNE, garde son rouge jusqu'a la ligne 96 a partir de la camera
// LIGHT_CAMERA (le mur du chateau couvre alors toute la largeur des lignes 76-96 : pas de nuages visibles)
static const s16 LIGHT_LIGNE = 80;
static const s32 LIGHT_CAMERA = 14046;
static u16 *light_imm[NB_TAMPONS];

// torche accrochee au mur (zone 4) : jaune de sa flamme dans la place TORCHE_PLACE (gris clair du ciel, que le heros
// n'utilise pas sur ces lignes), ecrite a la ligne TORCHE_LIGNE (bas du ciel), a partir de LIGHT_CAMERA ; le rouge :
// la place de WELCOME, comme LIGHT! (make_objets.py)
static const s16 TORCHE_LIGNE = 76;
static u16 *torche_imm[NB_TAMPONS];

// bandeau : les places 9-15 y servent au degrade des chiffres ; a la ligne BANDEAU, la liste ecrit les couleurs des
// arbres, qui changent (position, eclair, explosion) : immediats de ces ecritures par tampon, reecrits a chaque image
static u16 *arbres_imm[NB_TAMPONS][16 - ARB_P0];

// flash : immediat de la place `place` (flash du heros, LIGHT!)
// sauf_arbres (PP2P, lignes sous le bandeau) : les places des arbres (4 w + g) ne sont pas reecrites (leur couleur, celle
// de la position, est ecrite a la ligne du bandeau a chaque image)
static inline bool place_arbre(s16 i)
{
	return i >= 5 && (i & 3);
}
static void couleurs(code_t &c, const u16 *p, s16 a, s16 z, u16 **flash = 0, u16 **arbres = 0, s16 place = FLASH_PLACE,
	bool sauf_arbres = false)
{
#define SAUTEE(k) (PP2P && sauf_arbres && place_arbre(k))
	for (s16 i = a; i <= z; )
	{
		if (SAUTEE(i))
		{
			i++;
			continue;
		}
		bool paire = i < z && !SAUTEE(i + 1);
		if (flash && (i == place || (i + 1 == place && paire)))
			*flash = c.p + (i == place ? 1 : 2);	// (move.w #v,adr / move.l #(v1:v2),adr)
		if (arbres)
		{
			if (i >= ARB_P0)
				arbres[i - ARB_P0] = c.p + 1;
			if (paire && i + 1 >= ARB_P0)
				arbres[i + 1 - ARB_P0] = c.p + 2;
		}
		if (paire)
		{
			c.long_(((u32)p[i] << 16) | p[i + 1], (u16)(0x8240 + 2 * i));
			i += 2;
		}
		else
		{
			c.mot_(p[i], (u16)(0x8240 + 2 * i));
			i++;
		}
	}
#undef SAUTEE
}

#if PROFIL
static u32 prof_entrees;
#endif
#if LISTE_TEST
// essai du Timer B : la couleur de la place LISTE_TEST (un gris du ciel) change a des lignes connues
static const s16 essai_lignes[] = { 10, 20, 30, 40, 46, 52, 57, 62, 66, 70, 73, 76, 79, 81, 83, 0 };	// ecarts >= 2
static void preparer_liste(s16 b, s16 w0, s32, const s16 *)
{
	u16 *l = listes[b];
	while (liste_armee == (u8 *)l) { }
	code_t c = { l + LISTE_ENTETE, 0 };
	etat_liste e = { 0, 0, 0, 0 };
	l[0] = 0;
	for (s16 i = 0; essai_lignes[i]; i++)
	{
		// (lignes 0-96 en mode A dans cet essai : MODE_B = 0)
		entree(c, l, e, essai_lignes[i], (u16)(u32)(ruban[b] + (s32)RUBAN_LIGNE * essai_lignes[i] + 8 * w0));
		c.mot_((i & 1) ? 0x00f : 0xf00, (u16)(0x8240 + 2 * LISTE_TEST));
		fin_entree(c, e);
	}
}
#else
// Les couleurs sont fixes ; la structure de la liste (lignes des entrees, ecritures) ne depend que de mode_l : elle
// n'est regeneree que si mode_l change (structure_ver). Sinon seules les valeurs variables sont reecrites : cible de
// l'attente (fin de la ligne y - 1) et registres video.
struct retouche_t
{
	s16 y;
	u16 *cible;									// immediat du cmp.w de l'attente
	u16 *video;									// 0, ou immediat du premier move.b (les suivants : + 3 mots)
};
static const int RETOUCHES = 100;
static retouche_t retouches[NB_TAMPONS][RETOUCHES];
static s16 nb_retouches[NB_TAMPONS];
static u16 liste_ver[NB_TAMPONS];

static inline u16 cible_de(s16 y, s16 b, s16 w0, s32 camera, const s16 *p0)
{
	affichage_t prec;							// ligne y - 1 : son debut + sa longueur = debut naturel de la ligne y
	registres(prec, y - 1, b, w0, camera, p0);
	u8 m = mode_l[y - 1];
	return (u16)(prec.adr + (m == LIGNE_B ? FOND0_LIGNE : m == LIGNE_H ? BANDEAU_LIGNE : RUBAN_LIGNE));
}

static inline void ecrire_video(u16 *v, const affichage_t &r)
{
	v[0] = (u8)(r.adr >> 16);
	v[3] = (u8)(r.adr >> 8);
	v[6] = (u8)r.adr;
	v[9] = r.hs;
	v[12] = r.lw;
}

static void preparer_liste(s16 b, s16 w0, s32 camera, const s16 *p0)
{
	u16 *l = listes[b];
	while (liste_armee == (u8 *)l) { }			// encore affichee (mesures sans attente) : attendre la VBL
	retouche_t *rt = retouches[b];
	if (liste_ver[b] == structure_ver)
	{
		for (s16 n = nb_retouches[b]; n > 0; n--, rt++)
		{
			if (rt->y < bandeau_h && !rt->video)	// (dans le bandeau fixe : rien ne bouge)
				continue;
			*rt->cible = cible_de(rt->y, b, w0, camera, p0);
			if (rt->video)
			{
				affichage_t r;
				registres(r, rt->y, b, w0, camera, p0);
				ecrire_video(rt->video, r);
			}
#if PROFIL
			prof_entrees++;
#endif
		}
		return;
	}
	liste_ver[b] = structure_ver;
	flash_imm[b] = 0;
	light_imm[b] = 0;
	torche_imm[b] = 0;
	panneau_imm[b] = 0;
	for (s16 k = 0; k < 16 - ARB_P0; k++)
		arbres_imm[b][k] = 0;
#if LISTE_DUMP
	dump_n = b * 32;
#endif
	code_t c = { l + LISTE_ENTETE, 0 };
	etat_liste e = { 0, 0, 0, 0 };
	l[0] = 0;
	s16 n = 0;
	// lignes a entree : les memes pour les deux tampons (modes, palette, bandeau) : cherchees une fois par disposition
	// (2026-12-17, comme beast-ste ; avant : les 198 lignes parcourues a chaque liste refaite, la moitie de son cout)
	static s16 le_y[H];
	static s16 le_n = -1, le_h;
	static u16 le_ver, le_pal;
	static bool le_titre;
	if (le_n < 0 || le_ver != structure_ver || le_pal != pal_ver || le_h != bandeau_h || le_titre != en_titre)
	{
		le_ver = structure_ver;
		le_pal = pal_ver;
		le_h = bandeau_h;
		le_titre = en_titre;
		le_n = 0;
		for (s16 y = 2; y < H; y++)				// (rien a la ligne 1 : espacer_entrees)
		{
			bool video = mode_l[y] != mode_l[y - 1] || (mode_l[y] == LIGNE_B && bande_debut[y]);
			bool pre = BANDEAU && y == bandeau_h - 2 && !en_titre && !video && pal_z[y] < 0 && pal_z[bandeau_h] >= 0;
			if (video || pal_z[y] >= 0 || pre)
				le_y[le_n++] = y;
		}
	}
	for (s16 i = 0; i < le_n; i++)
	{
		s16 y = le_y[i];
		bool video = mode_l[y] != mode_l[y - 1] || (mode_l[y] == LIGNE_B && bande_debut[y]);
		s16 z = pal_z[y];
		bool pre = BANDEAU && y == bandeau_h - 2 && !en_titre && !video && z < 0 && pal_z[bandeau_h] >= 0;
		if (!video && z < 0 && !pre)
			continue;
		const u16 *p = &pal[y * 16];
		u16 p_message[16];
		if (message_vu && y >= MESSAGE_Y0 && y < MESSAGE_Y1 && !(y & 1))
		{
			for (s16 k = 0; k < 16; k++)
				p_message[k] = p[k];
			p_message[LIGHT_PLACE] = message_rouges[(y - MESSAGE_Y0) >> 1];
			p = p_message;
		}
		s16 a = pal_a[y];
		if (c.p > l + LISTE_MOTS - 80 || n == RETOUCHES)
			break;
		// fin du bandeau (jeu) : toute la palette change, trop d'ecritures pour la bordure (les premiers pixels de la ligne
		// gardaient parfois des couleurs du bandeau) ; ses dernieres lignes n'ont que la couleur BANDEAU_FOND (et 0, la
		// bordure) : une entree a la ligne y - 2 ecrit deja les autres couleurs de la ligne y (pre), celle de la ligne y
		// l'adresse video, le decalage et les couleurs 0 et BANDEAU_FOND (coupe)
		bool coupe = BANDEAU && y == bandeau_h && !en_titre && z >= 0;
		if (pre)
		{
			entree(c, l, e, y, cible_de(y, b, w0, camera, p0));
			rt->y = y;
			rt->cible = c.cible;
			rt->video = 0;
			const u16 *pb = &pal[bandeau_h * 16];
			for (s16 i = pal_a[bandeau_h]; i <= pal_z[bandeau_h]; )
			{
				if (i == 0 || i == BANDEAU_FOND)
				{
					i++;
					continue;
				}
				if (i >= ARB_P0)
					arbres_imm[b][i - ARB_P0] = c.p + 1;
				if (i < pal_z[bandeau_h] && i + 1 != BANDEAU_FOND)
				{
					if (i + 1 >= ARB_P0)
						arbres_imm[b][i + 1 - ARB_P0] = c.p + 2;
					c.long_(((u32)pb[i] << 16) | pb[i + 1], (u16)(0x8240 + 2 * i));
					i += 2;
				}
				else
				{
					c.mot_(pb[i], (u16)(0x8240 + 2 * i));
					i++;
				}
			}
			fin_entree(c, e);
			rt++;
			n++;
			continue;
		}
		entree(c, l, e, y, cible_de(y, b, w0, camera, p0));
		rt->y = y;
		rt->cible = c.cible;
		rt->video = 0;
#if PROFIL
		prof_entrees++;
#endif
		if (video)
		{
			rt->video = c.p + 1;
			affichage_t r;
			registres(r, y, b, w0, camera, p0);
			c.octet((u8)(r.adr >> 16), 0x8205);
			c.octet((u8)(r.adr >> 8), 0x8207);
			c.octet((u8)r.adr, 0x8209);
			c.octet(r.hs, 0x8265);
			c.octet(r.lw, 0x820F);
		}
		if (coupe)								// (le reste de la palette : ci-dessus)
		{
			if (a == 0)
				c.mot_(p[0], 0x8240);
			if (a <= BANDEAU_FOND && BANDEAU_FOND <= z)
				c.mot_(p[BANDEAU_FOND], (u16)(0x8240 + 2 * BANDEAU_FOND));
		}
		else if (z >= 0)
			couleurs(c, p, a, z,
					 y == FLASH_LIGNE ? &flash_imm[b] : y == LIGHT_LIGNE ? &light_imm[b] : y == TORCHE_LIGNE ? &torche_imm[b]
					 : y == PANNEAU_LIGNE && panneau_rouge() ? &panneau_imm[b] : 0,
					 bandeau_h && y == bandeau_h && !en_titre ? arbres_imm[b] : 0,
					 y == LIGHT_LIGNE ? LIGHT_PLACE : y == TORCHE_LIGNE ? TORCHE_PLACE : y == PANNEAU_LIGNE ? PANNEAU_PLACE : FLASH_PLACE,
					 PP2P && bandeau_h && y > bandeau_h && y < AP_H && !en_titre);
		fin_entree(c, e);
		rt++;
		n++;
	}
	nb_retouches[b] = n;
#ifdef SAUVE_MESURE
	{											// (mesure : mots de la liste d'affichage au plus, m $244 du debogueur)
		u32 u = (u32)(c.p - l);
		if (u > *(volatile u32 *)0x244)
			*(volatile u32 *)0x244 = u;
	}
#endif
}
#endif

// ---------------------------------------------------------------------------------------------------------------------
//	Profil (-DPROFIL=1) : Timer A du MFP en compteur libre (prediviseur 200 : un tic = 651 cycles), une interruption
//	par tour compte les tours (src/liste.s, prof_temps). Temps reel (interruptions comprises), par poste.

extern "C" { void prof_demarrer(); u32 prof_temps(); }
#if BENCH_PARTIE == 7
u32 essai_t[5];
#endif
#if PROFIL
static const int NPROF = 13;
static u32 prof_appels;
static const char *const prof_nom[NPROF] = { "effacer objets", "bandes (C)", "arbres", "bord", "mur (sauf compo)",
	"objets", "liste", "image (total)", "plans (C)", "mur (compo)", "retouches", "ennemis", "heros" };
static u32 prof[NPROF], prof_images;
static u32 prof_av[NPROF], prof_nav;			// images ou la fenetre avance (plans refaits)
static u32 prof_t;

static u32 prof_essai, prof_essai2;
static void prof_init()
{
	prof_demarrer();
	for (s16 y = 0; y < AP_H; y++)
		mode_l[y] = LIGNE_A;
	u32 t0 = prof_temps();
	prof_essai = prof_temps() - t0;
	t0 = prof_temps();
	for (s16 i = 0; i < 10; i++)
		preparer_plans(13760 / 16 + i);
	prof_essai2 = prof_temps() - t0;
	prof_t = prof_temps();
}

static inline u32 prof_lire()					// tics depuis le point precedent
{
	u32 t = prof_temps();
	u32 d = t - prof_t;
	prof_t = t;
	return d;
}
#define PROF(k) (prof[k] += prof_lire())
#else
#define PROF(k)
#endif

// ---------------------------------------------------------------------------------------------------------------------
//	Objets (heros, ennemis, creatures, pieges, energie : src/objets.s, tools-py/make_objets.py), dessines en dernier, par
//	le Blitter, dans le ruban (lignes en mode A) ou dans la copie du fond du tampon (mode B), comme l'etait le heros.
//	Un objet est coupe en passes : lignes consecutives de meme destination (mode, bande en mode B), donc de meme decalage
//	fin, et de meme zone de palette (variante des couleurs) ; chaque passe est decoupee a la fenetre affichee (le ruban
//	ne doit pas deborder : un groupe hors de la fenetre est celui d'une autre ligne). Ce qu'il recouvre est remis a la
//	prochaine image du tampon, dans l'ordre inverse : lignes A depuis une copie faite avant le dessin, lignes B depuis
//	fond0.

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
static_assert(sizeof(passe_t) == 32, "passe_t : voir src/objets.s");
#if BENCH_PARTIE == 7
static passe_t essai_passe;
static u32 essai_n[2];
#endif

struct trace_t { u8 *dst; s16 pas, nlongs, n; u8 *sauve; };	// sauve = 0 : ligne B (remise depuis fond0)
#if PP2P && !defined(SAUVE_1M)
#define SAUVE_1M 6400							// (arbres partout ; mesure, PLAINEPS : 3 176 au plus)
#endif
#ifndef SAUVE_1M								//  l'arbre ouverte, le heros arrive par la droite ; tour de la plaine : 3 176,
#define SAUVE_1M 4800							//  zone 10 : 2 624 ; -DSAUVE_MESURE : m $240 ; au-dela, l'objet n'est pas
#endif											//  dessine ; docs/version-1mo.md)
static const int TRACES = PP2P ? 128 : 64, SAUVE_TAILLE = SAUVE_1M;
static trace_t traces[NB_TAMPONS][TRACES];
static s16 nb_traces[NB_TAMPONS];
static u8 *sauve_pool[NB_TAMPONS];
static u16 masque_tampon[900];					// (1 Mo : la plus grande image, rang 257, 9 + 1 groupes x 85 lignes = 850 mots)
static s8 zone_de[AP_H];						// ligne -> zone de palette des objets
static const s16 flash_z0[OB_ZONES] = FLASH_Z, flash_z10[OB_ZONES] = FIN_FLASH_Z;
static const s16 *flash_z = flash_z0;			// (zone 10 : couleurs de sa palette)

static void preparer_zones()
{
	static const s16 y0[OB_ZONES] = OB_ZONES_Y0;
	flash_z = finale ? flash_z10 : flash_z0;
	for (s16 y = 0, z = 0; y < AP_H; y++)
	{
		while (z + 1 < OB_ZONES && y >= y0[z + 1])
			z++;
		zone_de[y] = (s8)z;
	}
}

// segments des lignes 0-174 de meme mode, de meme bande (mode B) et de meme zone : refaits quand les modes changent
struct segment_t { s16 y1; u8 mode; s8 zone; s16 bande; };	// lignes de la fin du precedent a y1
static segment_t segs[AP_H];
static s16 nb_segs;
static u16 segs_ver;

static void preparer_segments()
{
	if (segs_ver == structure_ver)
		return;
	segs_ver = structure_ver;
	nb_segs = 0;
	for (s16 y = 0; y < AP_H; )
	{
		segment_t &g = segs[nb_segs++];
		g.mode = mode_l[y];
		g.zone = zone_de[y];
		g.bande = bande_de[y];
		y++;
		while (y < AP_H && mode_l[y] == g.mode && zone_de[y] == g.zone && (g.mode != LIGNE_B || bande_de[y] == g.bande))
			y++;
		g.y1 = y;
	}
}

static void objets_effacer(s16 b)
{
	s32 vers_fond0 = (s32)(fond0 - fond0b[b]);
	for (s16 i = nb_traces[b] - 1; i >= 0; i--)
	{
		const trace_t &t = traces[b][i];
		if (t.sauve)
			copie_rect(t.sauve, 4 * t.nlongs, t.dst, t.pas, t.nlongs, t.n);
		else
			copie_rect(t.dst + vers_fond0, t.pas, t.dst, t.pas, t.nlongs, t.n);
	}
	nb_traces[b] = 0;
}

// image du tampon en cours : contexte du dessin
static s16 d_b, d_w0;
static s32 d_camera;
static const s16 *d_p0;
static u8 *d_sauve, *d_sauve_fin;

// image img (rang dans OBJETS.BIN) : son pixel 0 de la ligne l0 a l'ecran en (x, y) ; h lignes (-1 : toutes), coupees
// a la ligne bas ; flash : silhouette de la couleur claire de chaque zone
// (e : entree de OB_ENTREE octets de l'image, decalages depuis base ; objet() : image de OBJETS.BIN ; image recadree
// sur ses pixels : coin (dx, dy) de la boite d'origine, les lignes l0 a l0 + h sont celles de la boite d'origine)
#ifdef RETOURNE_VERIF
static u8 objet_zones;							// (verification : zones des passes du dernier objet_e)
static u32 retourne_zones;						// (images retournees dessinees avec une variante pas faite)
static u32 retourne_essais, retourne_erreurs;	// (verification : lignes retournees, mots differents de la version C)
#endif
static void objet_e(const u8 *e, const u8 *base, s16 x, s16 y, s16 l0 = 0, s16 h = -1, s16 bas = AP_H,
	bool flash = false)
{
	s16 w = lw(e), dx = sw(e + 24), dy = sw(e + 26), hr = lw(e + 2);
	{
		s16 a = l0 > dy ? l0 : dy;				// premiere ligne dessinee (de la boite d'origine)
		s16 f = h < 0 || l0 + h > dy + hr ? dy + hr : l0 + h;
		if (f <= a)
			return;
		x += dx;
		y += a - l0;
		h = f - a;
		l0 = a - dy;
	}
	s16 y0 = y < bandeau_h ? bandeau_h : y, y1 = y + h;	// (cache par le bandeau)
	if (bas > AP_H)
		bas = AP_H;
	if (y1 > bas)
		y1 = bas;
	if (y0 >= y1 || x <= -16 * (w + 1) || x >= 320)
		return;
	const u8 *msk0 = base + ll(e + 4);
	u16 spas = (u16)(8 * w), mpas = (u16)(2 * (w + 2));	// (plans : w groupes par ligne ; masque : w + 2, les bords vides)
	trace_t *tr = traces[d_b];
	s16 &ntr = nb_traces[d_b];
	const segment_t *sg = segs;
	while (sg->y1 <= y0)
		sg++;
	for (s16 yy = y0; yy < y1; sg++)
	{
		u8 m = sg->mode;
		s16 bande = sg->bande, z = sg->zone;
#ifdef RETOURNE_VERIF
		objet_zones |= z >= 0 && z < 4 ? (u8)(1 << z) : (u8)15;
#endif
		s16 yf = sg->y1 < y1 ? sg->y1 : y1;
		s32 px;
		u8 *ligne;
		s16 glo, pas;
		if (m == LIGNE_A)
		{
			px = d_camera + 3 + x;
			ligne = ruban[d_b] + off_ruban[yy];
			glo = d_w0;
			pas = RUBAN_LIGNE;
		}
		else
		{
			s16 p = d_p0[bande];
			px = p + x;
			ligne = fond0b[d_b] + off_fond0[yy];
			glo = p >> 4;
			pas = FOND0_LIGNE;
		}
		s16 g = (s16)(px >> 4), s = (s16)(px & 15);
		s16 nw = s ? w + 1 : w;
		s16 i0 = glo - g, i1 = glo + NG - g;
		if (i0 < 0)
			i0 = 0;
		if (i1 > nw)
			i1 = nw;
		s16 n = yf - yy;
		if (i1 > i0 && ntr < TRACES)
		{
			passe_t p;
			u16 l = (u16)(l0 + yy - y);
			p.dst = ligne + 8 * (s32)(g + i0);
			p.dpas = pas;
			p.n = n;
			p.src = base + ll(e + 8 + 4 * z) + mulu16(l, spas) + 8 * i0 - 8;	// (groupe du mot lu d'avance : i0 - 1)
			p.spas = spas;
			p.mots = i1 - i0;
			p.msk = msk0 + mulu16(l, mpas) + 2 * i0;
			p.mpas = mpas;
			p.skew = s;
			p.tampon = masque_tampon;
			p.coul = flash ? flash_z[z] : -1;
			p.debut = i0 == 0;
			trace_t &t = tr[ntr];
			t.dst = p.dst;
			t.pas = pas;
			t.nlongs = 2 * p.mots;
			t.n = n;
			t.sauve = 0;
			bool ok = true;
			if (m == LIGNE_A)					// copie de ce qui sera recouvert
			{
				u32 taille = mulu16(8 * p.mots, n);
				if (d_sauve + taille > d_sauve_fin)
					ok = false;
				else
				{
#if BENCH_PARTIE == 7
					u32 e0 = prof_temps();
#endif
					copie_rect(p.dst, pas, d_sauve, 8 * p.mots, t.nlongs, n);
#if BENCH_PARTIE == 7
					essai_t[2] += prof_temps() - e0;
#endif
					t.sauve = d_sauve;
					d_sauve += taille;
#ifdef SAUVE_MESURE
					{							// (mesure : le plus de sauvegardes dans une image, m $240 du debogueur)
						u32 u = (u32)(d_sauve - (d_sauve_fin - SAUVE_TAILLE));
						if (u > *(volatile u32 *)0x240)
							*(volatile u32 *)0x240 = u;
					}
#endif
				}
			}
			if (ok && (u32)p.mots * n <= sizeof(masque_tampon) / 2)
			{
				ntr++;
#if BENCH_PARTIE == 7
				u32 e0 = prof_temps();
#endif
				objet_passe(&p);
#if BENCH_PARTIE == 7
				essai_t[3] += prof_temps() - e0;
				essai_t[4] += n;
				if (n > essai_passe.n)
					essai_passe = p;
#endif
			}
		}
		yy = yf;
	}
}

// (1 Mo) images retournees du heros et de ses extensions : OBJ1M.BIN n'a que leur entree (w, h, dx, dy) ; elles sont
// fabriquees depuis l'image normale dans un tampon (refait quand l'image demandee change) : groupes dans l'ordre inverse,
// bits de chaque mot retournes. L'image retournee du fichier est recadree sur ses pixels ; le bloc retourne commence
// pad = 16 w - (largeur des pixels) plus a gauche : dx - pad (rendu identique)
static u8 rev8[256];
extern "C" {									// (src/retourne.s : les boucles de heros_retourne)
void retourner_masque(const u16 *ms, u16 *md, u32 w, u32 h, const u8 *rev8);
void retourner_plans(const u16 *ps, u16 *pd, u32 w, u32 h, const u8 *rev8);
}
// (1 Mo) variantes de couleurs (zones de palette des segments, bits 0-3) des lignes ou objet_e dessinera l'image e en y
// (memes calculs que lui)
// lz : lignes de l'image (recadree) dessinees avec chaque variante
static u8 zones_objet(const u8 *e, s16 y, s16 l0, s16 h, lignes_z_t &lz)
{
	for (s16 z = 0; PP2P && z < 4; z++)
	{
		lz.a[z] = 32767;
		lz.b[z] = -1;
	}
	s16 dy = sw(e + 26), hr = lw(e + 2);
	s16 a = l0 > dy ? l0 : dy, f = h < 0 || l0 + h > dy + hr ? dy + hr : l0 + h;
	if (f <= a)
		return 0;
	s16 y0 = y + a - l0, y1 = y0 + f - a;
	if (y0 < bandeau_h)
		y0 = bandeau_h;
	if (y1 > AP_H)
		y1 = AP_H;
	if (y0 >= y1)
		return 0;
	u8 z = 0;
	const segment_t *sg = segs;
	while (sg->y1 <= y0)
		sg++;
	s16 haut = y + dy - l0;						// (ligne de l'ecran de la ligne 0 de l'image)
	for (s16 yy = y0;; yy = sg->y1, sg++)
	{
		z |= sg->zone >= 0 && sg->zone < 4 ? (u8)(1 << sg->zone) : (u8)15;
		s16 za = sg->zone >= 0 && sg->zone < 4 ? sg->zone : 0, zb = sg->zone >= 0 && sg->zone < 4 ? sg->zone : 3;
		s16 yf = sg->y1 < y1 ? sg->y1 : y1;
		for (; PP2P && za <= zb; za++)
		{
			if (yy - haut < lz.a[za])
				lz.a[za] = yy - haut;
			if (yf - haut > lz.b[za])
				lz.b[za] = yf - haut;
		}
		if (sg->y1 >= y1)
			break;
	}
	return z;
}

// image img = img_n retournee, dans buf : l'en-tete et le masque a chaque changement d'image ; les plans de chaque
// variante de couleurs seulement quand une ligne de sa zone est dessinee (zones : zones_objet ; deja_z : faites)
static const u8 *heros_retourne(s16 img, s16 img_n, u8 *buf, s32 taille, s16 &deja, u8 &deja_z, u8 zones,
	const lignes_z_t &lz, lignes_z_t &deja_l)
{
	const u8 *en = ob_img + OB_ENTREE * img_n;
	if (deja != img)
	{
		if (!rev8[1])
			for (s16 i = 0; i < 256; i++)
			{
				u8 r = 0;
				for (s16 k = 0; k < 8; k++)
					if (i & (1 << k))
						r |= (u8)(0x80 >> k);
				rev8[i] = r;
			}
		const u8 *ef = ob_img + OB_ENTREE * img;
		s16 w = lw(en), h = lw(en + 2);
		const u16 *ms = (const u16 *)(ob_data + ll(en + 4));
		u32 om = 32, ov[4];
		s32 fin = om + 2L * (w + 2) * h;
		for (s16 z = 0; z < 4; z++)					// variantes de couleurs : les memes plans partages
		{
			ov[z] = 0;
			for (s16 k = 0; k < z; k++)
				if (ll(en + 8 + 4 * k) == ll(en + 8 + 4 * z))
					ov[z] = ov[k];
			if (!ov[z])
			{
				ov[z] = fin;
				fin += 8L * w * h;
			}
		}
		if (fin > taille)
			return 0;
		s16 col = 0;								// colonne a droite du dernier pixel de l'image : le dernier groupe non vide
		for (s16 g = w; g >= 1 && !col; g--)	//  (OU de ses mots du masque), son dernier pixel
		{
			u16 m = 0;
			const u16 *mg = ms + g;
			for (s16 y = 0; y < h; y++, mg += w + 2)
				m |= *mg;
			if (m)
			{
				col = (s16)(16 * g);
				while (!(m & 1))
				{
					m >>= 1;
					col--;
				}
			}
		}
#ifdef RETOURNE_VERIF
		{											// (verification : la recherche d'avant)
			s16 c0 = 0;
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
						if (c > c0)
							c0 = c;
						break;
					}
				}
			if (c0 != col)
				retourne_erreurs++;
		}
#endif
		for (s16 k = 0; k < OB_ENTREE; k++)
			buf[k] = ef[k];
		*(u32 *)(buf + 4) = om;
		for (s16 z = 0; z < 4; z++)
			*(u32 *)(buf + 8 + 4 * z) = ov[z];
		*(s16 *)(buf + 24) = (s16)(sw(ef + 24) - (16 * w - col));
		retourner_masque(ms, (u16 *)(buf + om), (u32)w, (u32)h, rev8);	// (src/retourne.s)
#ifdef RETOURNE_VERIF
		{											// (verification : la version C d'avant, comparee)
			const u16 *s_ = ms;
			const u16 *md = (const u16 *)(buf + om);
			for (s16 y = 0; y < h; y++, s_ += w + 2, md += w + 2)
			{
				retourne_essais++;
				if (md[0] || md[w + 1])
					retourne_erreurs++;
				for (s16 i = 0; i < w; i++)
				{
					u16 m = s_[w - i];
					if (md[1 + i] != (u16)((rev8[m & 255] << 8) | rev8[m >> 8]))
						retourne_erreurs++;
				}
			}
		}
#endif
		deja = img;
		deja_z = 0;
		for (s16 z = 0; z < 4; z++)
			deja_l.a[z] = deja_l.b[z] = 0;
	}
	s16 w = lw(en), h = lw(en + 2);
	u32 ov[4];
	for (s16 z = 0; z < 4; z++)
		ov[z] = *(const u32 *)(buf + 8 + 4 * z);
	for (s16 z = 0; z < 4; z++)
	{
		if (!(zones & (1 << z)))
			continue;
		s16 a = PP2P ? lz.a[z] : 0, f = PP2P ? lz.b[z] : h, da = deja_l.a[z], df = deja_l.b[z];
		if (a >= da && f <= df)
			continue;
		// (PP2P) seulement les lignes dessinees avec cette variante (sans : l'image entiere, une variante le plus souvent), en
		// completant d'un seul tenant celles deja faites (saut : l'image monte ou descend dans les zones)
		if (da >= df)
			da = df = a;
		if (a > da)
			a = da;
		if (f < df)
			f = df;
		const u16 *ps = (const u16 *)(ob_data + ll(en + 8 + 4 * z));
		u16 *pr = (u16 *)(buf + ov[z]);
		s16 pas = 4 * w;
		if (a < da)
			retourner_plans(ps + mulu16(a, pas), pr + mulu16(a, pas), (u32)w, (u32)(da - a), rev8);
		if (f > df)
			retourner_plans(ps + mulu16(df, pas), pr + mulu16(df, pas), (u32)w, (u32)(f - df), rev8);
		for (s16 k = 0; k < 4; k++)				// (variantes aux memes plans : faites aussi)
			if (ov[k] == ov[z])
			{
				deja_z |= (u8)(1 << k);
				deja_l.a[k] = a;
				deja_l.b[k] = f;
			}
#ifdef RETOURNE_VERIF
		const u16 *pd = (const u16 *)(buf + ov[z]);
		ps += mulu16(a, pas);
		pd += mulu16(a, pas);
		for (s16 y = a; y < f; y++, ps += 4 * w, pd += 4 * w)
			for (s16 i = 0; i < w; i++)
				for (s16 p_ = 0; p_ < 4; p_++)
				{
					u16 v = ps[4 * (w - 1 - i) + p_];
					if (pd[4 * i + p_] != (u16)((rev8[v & 255] << 8) | rev8[v >> 8]))
						retourne_erreurs++;
				}
#endif
	}
	return buf;
}
static u8 ret_heros[PP2P ? 3008 : 2176], ret_ext[640];		// (le plus grand : heros 2 112 octets, deux variantes de couleur ; extension 512 ;
												//  trop petit : pas dessinee)

// (1 Mo) images des creatures et ennemis d'une seule zone : une region de ob_data, celles de la zone 0 (OBJ1M.BIN) ou de
// la zone 4 (OBJZ0.BIN, OBJZ4.BIN : decalage de la region, puis son contenu ; compacte.py objets1m), relue au passage
// de zone (comme l'original, qui charge les ennemis de la zone 4 a la base $13de) ; seulement quand plus rien de
// l'ancienne zone n'est actif (un groupe d'ennemis, une creature encore la apres le passage) ; si une creature de la
// nouvelle zone apparait avant : ce qui reste de l'ancienne est retire
static void objets_zone_suivre()
{
	if (finale || en_titre || zone == zone_objets || (zone != 0 && zone != 4))
		return;
	bool vieux = false, neuf = false;
	for (s16 i = 0; i < EB_NB; i++)
		if (enb[i].actif)
			(enb_zone == zone ? neuf : vieux) = true;
	if (m_actif)
		(lw(m_fiche + 16) == zone ? neuf : vieux) = true;
	if (vieux && !neuf)
		return;
	if (vieux)
	{
		for (s16 i = 0; i < EB_NB; i++)
			if (enb[i].actif && enb_zone != zone)
				enb[i].actif = 0;
		if (m_actif && lw(m_fiche + 16) != zone)
			m_actif = 0;
	}
#if PP2P
	char nom[] = "OBJP0.BIN";
#elif defined(QUATRE_VARIANTES)
	char nom[] = "OBJW0.BIN";
#else
	char nom[] = "OBJZ0.BIN";
#endif
	nom[4] = (char)('0' + zone);
	for (;;)
	{
		long f = ouvrir(nom);					// (decalage de la region, puis un flux lzm : decompresse sur place, le flux
		if (f < 0)								//  lu a + ecart ; la region en tient compte, compacte.py)
			break;
		u32 tete[4];							// region, "LZM1", taille, ecart
		u8 *d = 0;
		long flux = Fseek(0, (short)f, 2) - 16;
		Fseek(0, (short)f, 0);
		if (Fread((short)f, 16, tete) == 16 && tete[1] == 0x4c5a4d31)
		{
			d = (u8 *)ob_data + tete[0];		// (en-tete d'une autre disquette : rien ecrit hors de la region)
			if (d != region_deb || d + tete[3] + flux > region_fin || d + tete[2] > region_fin
				|| Fread((short)f, flux, d + tete[3]) != flux)
				d = 0;
		}
		Fclose((short)f);
		if (!disque_lu())						// (une autre disquette : demandee, le fichier relu)
			continue;
		if (d)
			lzm_depack(d + tete[3], d, tete[2]);
		break;
	}
	zone_objets = zone;
}

// image fixe img au pixel x de la ligne y d'un tampon lineaire (bandeau : lignes de 160 octets), une variante
static inline void objet(s16 img, s16 x, s16 y, s16 l0 = 0, s16 h = -1, s16 bas = AP_H, bool flash = false)
{
	objet_e(ob_img + OB_ENTREE * img, ob_data, x, y, l0, h, bas, flash);
}

static void objet_fixe(u8 *tampon, s16 pas, s16 img, s16 x, s16 y)
{
	const u8 *e = ob_img + OB_ENTREE * img;
	x += sw(e + 24);							// (image recadree : coin de sa boite d'origine)
	y += sw(e + 26);
	s16 w = lw(e), h = lw(e + 2), s = x & 15;
	passe_t p;
	p.dst = tampon + mulu16(y, pas) + 8 * (x >> 4);
	p.dpas = pas;
	p.n = h;
	p.src = ob_data + ll(e + 8) - 8;			// (groupe du mot lu d'avance : avant l'image)
	p.spas = 8 * w;
	p.mots = s ? w + 1 : w;
	p.msk = ob_data + ll(e + 4);
	p.mpas = 2 * (w + 2);
	p.skew = s;
	p.tampon = masque_tampon;
	p.coul = -1;
	p.debut = 1;
	objet_passe(&p);
}

// n groupes du bandeau a la couleur de son fond (BANDEAU_FOND : bleu du ciel)
static void remplir_bandeau(u8 *d, s16 n)
{
	u16 *m = (u16 *)d;
	for (s16 g = 0; g < n; g++)
		for (s16 p = 0; p < 4; p++)
			*m++ = (BANDEAU_FOND >> p) & 1 ? 0xffff : 0;
}

// bandeau du tampon b : compteur et icone de la torche redessines seulement s'ils ont change depuis la derniere image
// de ce tampon (zones remises a la couleur du fond : groupes 1-4 et 17-18, lignes 0-15)
static s16 bandeau_sig[NB_TAMPONS] = PAR_TAMPON(-1);	// (-1 : bandeau vide, remis a chaque chargement de la plaine)
static void dessiner_bandeau(s16 b, s16 coeur, s16 dz, s16 u, bool torche)
{
	s16 *sig = bandeau_sig;
	s16 g = (s16)((torche ? 0x1000 : 0) | (coeur << 8) | (dz << 4) | u);
	if (sig[b] == g)
		return;
	sig[b] = g;
	u8 *t = bandeau[b];
	for (s16 y = 0; y < 16; y++)
	{
		remplir_bandeau(t + BANDEAU_LIGNE * y + 8, 4);
		remplir_bandeau(t + BANDEAU_LIGNE * y + 8 * (HUD_TORCHE_X >> 4), 2);
	}
	objet_fixe(t, BANDEAU_LIGNE, OB_BCOEUR + coeur, HUD_COEUR_X, 0);
	objet_fixe(t, BANDEAU_LIGNE, OB_BCHIFFRES + dz, HUD_DIZ_X, HUD_CHIFFRES_Y);
	objet_fixe(t, BANDEAU_LIGNE, OB_BCHIFFRES + u, HUD_UNI_X, HUD_CHIFFRES_Y);
	if (torche)
		objet_fixe(t, BANDEAU_LIGNE, OB_BTORCHE, HUD_TORCHE_X, HUD_TORCHE_Y);
}

static inline s16 img_enb(s16 i) { return (s16)ll(enb_entete(i) + 8); }	// image du systeme B / A -> rang dans IMG
static u16 image_compte;						// images composees (clignotement du heros)

static void titre_dessiner();					// (ECRANS : src/ecrans.inl)

// tous les objets de l'image, dans l'ordre de l'original (premier plan, sprites, affichage)
static void dessiner_objets(s16 b, s16 w0, s32 camera, const s16 *p0)
{
	d_b = b;
	d_w0 = w0;
	d_camera = zone == 10 ? camera + PF_CARTE_DEC : camera;	// (ruban : camera du premier plan ; zone 10 : carte decalee)
	d_p0 = p0;
	d_sauve = sauve_pool[b];
	d_sauve_fin = d_sauve + SAUVE_TAILLE;
	image_compte++;
	preparer_segments();
	if (en_titre)								// ecran de titre : le grand arbre et le menu, rien d'autre
	{
		titre_dessiner();
		return;
	}
#if SANS_ARBRES == 3
	if (puits_e && zone != 10)					// puits (objet, avant les ennemis et le heros)
	{
		s32 x = 16L * PUITS_G0 - camera - 3;
		if (x > -16L * (PUITS_W + 1) && x < 320)
			objet_e(puits_e, puits_e, (s16)x, PUITS_Y0);
	}
#endif
	s16 base = (s16)(camera >> 1);
	s16 xpp = (s16)camera + OBJ_FENETRE;		// objets A et B : x ecran = x - xpp
#if ENNEMIS
	// premier plan : systeme B, puis A, puis l'explosion (dessines dans le premier plan de l'original)
	for (s16 i = 0; i < EB_NB; i++)
		if (enb[i].actif)
			objet(img_enb(sw(enb[i].script + EB_ETAPE * enb[i].pas)), enb[i].x - xpp, enb[i].y, 0, -1, SOL);
	for (s16 i = 0; i < EA_NB; i++)
		if (ena[i].etat)
			objet(img_enb(ena[i].img), ena[i].x - xpp, ena[i].y, 0, -1, SOL);
	if (en_explosion)
		for (s16 k = 0; k < expl_n; k++)
		{
			const s16 *e = &expl_table[3 * k];
			objet(img_enb(enb_expl() + (e[2] ? EXPL_NB - 1 - expl_img : expl_img)), expl_x + e[0] - xpp,
				expl_y + e[1], 0, -1, SOL);
		}
	// squelettes de la zone 10 (colles dans le premier plan de l'original ; ici dessines par-dessus), lignes 117-173 :
	// x 113 + d (venant de droite), 144 - d (de gauche), comme les guerriers des souterrains (souter.cpp)
	if (zone == 10)
		for (s16 k = 0; k < 4; k++)
		{
			const guer_t &g = k == 0 ? ens_a : k == 1 ? ensg_a : k == 2 ? ensg_b : ens_b;
			if (g.d >= 0 && g.h > 0)
				objet((k == 0 || k == 3 ? FIN_GUERRIER : FIN_GUERRIERG) + g.img, PF_VUE + (k == 0 || k == 3 ? 113 + g.d : 144 - g.d),
					PF_GUER_Y + GUER_H - g.h, 0, g.h, SOL);
		}
	// sprites 6-7 de l'original : pic > creature > piege (un seul a la fois)
	if (pic_actif)
	{
		s16 y = pic_y - M_VSTART;
		if (y < SOL)
			objet(OB_PIC, 2 * (pic_w - base) - 128, y, 0, -1, SOL);
	}
	else if (m_actif && !m_retard && m_y >= 0x3c && m_x - base >= -0x4e && m_x - base < 0x52)
		objet((s16)cr_image(m_img), HEROS_X + 2 * (m_x - base), m_y - M_VSTART);
	else if (piege_actif && !m_actif)
		objet(OB_PIEGE + piege_img, 2 * (piege_w - base) - 128, PIEGE_Y - M_VSTART);
	if (fosse)
		objet(OB_FOSSE + fosse_img, 2 * 0x88 - 128, 0xd9 - M_VSTART);
#endif
	PROF(11);
	// porte ouverte de l'arbre-maison (sub_2dd8e : collee dans le premier plan a l'entree, jusqu'au changement de
	// niveau), sous le heros
	if (porte_x)
		objet(OB_PORTE, porte_x, PORTE_Y);
	// heros (cache une image sur deux pendant l'invulnerabilite, apres le flash), et son poing tendu ; zone 10 : la vue
	// est decalee (PF_VUE)
	const s16 HEROS_X = ::HEROS_X + (zone == 10 ? PF_VUE : 0);
	if (mort || flash || !invuln || (image_compte & 1))
	{
		s16 dg = direction < 0 ? OB_HEROS_NB : 0;
		if (dg)									// (1 Mo : image retournee fabriquee au dessin)
		{
			lignes_z_t lz;
			const u8 *er = heros_retourne(OB_HEROS + dg + heros_img, OB_HEROS + heros_img, ret_heros, sizeof(ret_heros),
				ret_heros_img, ret_heros_z, zones_objet(ob_img + OB_ENTREE * (OB_HEROS + dg + heros_img), heros_y, heros_ligne0,
				heros_haut, lz), lz, ret_heros_l);
			if (er)
			{
#ifdef RETOURNE_VERIF
				objet_zones = 0;
#endif
				objet_e(er, er, HEROS_X, heros_y, heros_ligne0, heros_haut, AP_H, flash && !mort);
#ifdef RETOURNE_VERIF
				if (objet_zones & ~ret_heros_z)
					retourne_zones++;
#endif
			}
		}
		else
		objet(OB_HEROS + dg + heros_img, HEROS_X, heros_y, heros_ligne0, heros_haut, AP_H, flash && !mort);
		s16 ext = heros_img == HEROS_POING ? HEROS_EXT_16 : heros_img == HEROS_PBAS ? HEROS_EXT_21 :
			heros_img == HEROS_PIED ? HEROS_EXT_23 : -1;
		if (ext >= 0 && !mort)
		{
			if (direction < 0)					// (1 Mo : extension retournee fabriquee au dessin)
			{
				lignes_z_t lz;
				const u8 *er = heros_retourne(OB_EXT + ext + OB_EXT_NB, OB_EXT + ext, ret_ext, sizeof(ret_ext), ret_ext_img,
					ret_ext_z, zones_objet(ob_img + OB_ENTREE * (OB_EXT + ext + OB_EXT_NB), heros_y, heros_ligne0, heros_haut, lz),
					lz, ret_ext_l);
				if (er)
				{
#ifdef RETOURNE_VERIF
					objet_zones = 0;
#endif
					objet_e(er, er, HEROS_X - 16, heros_y, heros_ligne0, heros_haut, AP_H, flash != 0);
#ifdef RETOURNE_VERIF
					if (objet_zones & ~ret_ext_z)
						retourne_zones++;
#endif
				}
			}
			else
			objet(OB_EXT + ext + (direction < 0 ? OB_EXT_NB : 0), direction < 0 ? HEROS_X - 16 : HEROS_X + 32,
				heros_y, heros_ligne0, heros_haut, AP_H, flash != 0);
		}
	}
	PROF(12);
	if (welcome)
		objet(welcome_img ? OB_OUVRE : OB_WELCOME, WELCOME_X, WELCOME_Y);
	// energie : coeur, puis (energie - 8) sur deux chiffres (pas dans les variantes comparees au rendu de reference)
	if (!ENNEMIS)
		return;
	s16 e = energie - ENERGIE_MORT;
	if (e < 0)
		e = 0;
	if (e > 99)
		e = 99;
	u16 u;
	u16 dz = divu16((u32)e, 10, &u);
#if BANDEAU
	dessiner_bandeau(b, COMPTEUR_ANIME ? coeur_img : COMPTEUR_IMAGE, dz, u, lumiere);
#else
	objet(OB_COEUR + coeur_img, HUD_COEUR_X, 0);
	objet(OB_CHIFFRES + dz, HUD_DIZ_X, HUD_CHIFFRES_Y);
	objet(OB_CHIFFRES + u, HUD_UNI_X, HUD_CHIFFRES_Y);
#endif
}

// palette de la ligne 0 de l'image (couleurs 9-15 : celles des arbres et des objets A et B sur les lignes 0-174) :
// celle de la position (pp_courante), ou l'eclair (obstacle touche), ou l'explosion du gobelin
static const int PP_MAX = 16;
static u16 pal0_eclair[16], pal0_expl[16], pal0_pp[PP_MAX][16];
static const u16 *palette_arbres()				// (places 9-15 : couleurs des arbres de l'image)
{
	if (en_explosion)
		return pal0_expl;
	if (eclair)
		return pal0_eclair;
	return pal0_pp[pp_courante];
}

static u16 pal0_jeu[16], pal0_titre[16];		// (ECRANS) palette de la ligne 0 de chaque mode : copies, les listes deja
												//  pretes ne changent pas quand pal change de mode
static const u16 *palette_image()				// ligne 0 : avec le bandeau, la sienne (arbres : ligne BANDEAU)
{
	if (ECRANS)
		return en_titre ? pal0_titre : pal0_jeu;
	return BANDEAU ? pal : palette_arbres();
}

static void preparer_palettes_objets()
{
	const u16 *pp = (const u16 *)(ob_pp + 6);
	for (s16 k = 0; k < 16; k++)
	{
		pal0_eclair[k] = k >= 9 ? ob_pals[k - 9] : pal[k];
		pal0_expl[k] = k >= 9 ? ob_pals[7 + k - 9] : pal[k];
		for (s16 i = 0; i < lw(ob_pp) && i < PP_MAX; i++)
			pal0_pp[i][k] = k >= 9 ? pp[7 * i + k - 9] : pal[k];
	}
}

// ---------------------------------------------------------------------------------------------------------------------
//	Une image dans le tampon b

static void effacer_premier_plan(s32 camera);

#ifdef ANCRES
static s16 anc_ut[2][NA_MAX][16], anc_dt[2][NA_MAX][16];	// fond ancre, par table (plaine, zone 10) : position de chaque
static bool anc_faits[2];									//  bande par rapport au premier plan ; ecart apres l'intervalle
#endif
// (1 Mo) fond ancre de l'intervalle i dans anc_buf : chaque bande a sa version (Blitter), n lignes de plus au plus ;
// anc_calc : l'intervalle prepare (-1 au chargement de la plaine : anc_buf neuf). Prepare par tranches avant d'entrer
// dans l'intervalle (composer : ANC_TRANCHE lignes par image ; en une fois, ~150 lignes : une image en retard, un
// a-coup a la premiere entree)
#ifndef ANC_TRANCHE
#define ANC_TRANCHE 24							// (-DANC_TRANCHE=0 : sans preparation a l'approche, pour mesurer)
#endif
static bool anc_preparer(s16 (*anc_u)[16], s16 i, s16 n)
{
	if (anc_calc == i)
		return true;
	if (anc_prep_i != i)
	{
		anc_calc = -1;							// (anc_buf va changer)
		anc_prep_i = i;
		anc_prep_y = FOND_Y0;					// (lignes du bandeau : pas dans anc_buf)
	}
	s16 j = 0;
	while (anc_prep_y < AP_H && n > 0)
	{
		while (bandes_y0[j + 1] <= anc_prep_y)
			j++;
		s16 ya = anc_prep_y, yb = bandes_y0[j + 1] < AP_H ? bandes_y0[j + 1] : AP_H;
		if (yb > ya + n)
			yb = ya + n;
		u8 *src = (u8 *)fond + (s32)ya * FOND0_LIGNE, *dst = anc_buf + (s32)ya * ANC_PAS;
		s16 sv = anc_u[i][j] & 15;
		if (sv)
			fond_version_une(src, (u32)(yb - ya), FOND0_LIGNE, (u32)(dst - src), (u32)sv);
		else
			for (s32 q = 0; q < (s32)(yb - ya) * FOND0_LIGNE / 4; q++)
				((u32 *)dst)[q] = ((const u32 *)src)[q];
		n -= yb - ya;
		anc_prep_y = yb;
	}
	if (anc_prep_y < AP_H)
		return false;
	anc_calc = i;
	anc_prep_i = -1;
	return true;
}

#if PP2P
// arbres (plans 2-3) des colonnes w de la fenetre [w0, w0 + NG[ absentes de celle de la derniere image du tampon (pw0)
static void pp2p_colonnes(u8 *r, s16 w0, s16 pw0)
{
	for (s16 w = w0; w < w0 + NG; w++)
	{
		if (w >= pw0 && w < pw0 + NG)
			continue;
		const u16 *ct = carte_r + (s32)(w >> 1) * RANGEES;
		s16 demi = w & 1;
		u8 *d = r + 8 * (s32)w + 4 + off_ruban[FOND_Y0];
		for (s16 rg = 0; rg < RANGEES; rg++)
		{
			const u32 *e = (const u32 *)tuile_g[ct[rg]][demi];
			s16 n = 25;
			if (rg == 0)
			{
				e += FOND_Y0;
				n -= FOND_Y0;
			}
			for (; n > 0; n--, d += RUBAN_LIGNE)
				*(u32 *)d = *e++;
		}
	}
}
#endif

// camera : celle du jeu (2 x base) ; zone 10 (src/finale.inl) : le premier plan d'une camera decalee (cr), le fond
// et le mur a la base de la zone 0 qui lui correspond
static void composer(s16 b, s32 camera_jeu)
{
	if (zone == 10)
		camera_jeu -= PF_VUE;					// (zone 10 : vue decalee, src/finale.inl)
	message_degrade(welcome && !en_titre && zone != 10);
	s32 camera = camera_jeu;
#ifdef ANCRES
	const s16 tf = zone == 10;					// (table des intervalles : la plaine, ou la zone 10)
	const s32 (*ancres)[3] = tf ? ancres_f : ancres_p;
	const s16 NA = tf ? NA_F : NA_P;
#endif
	u16 base = (u16)(camera >> 1);
	if (zone == 10)
	{
		camera += PF_CARTE_DEC;
		base += PF_FOND_DEC;
		if (ap_efface == 1)						// boss abattu : premier plan efface (sub_36448)
			effacer_premier_plan(camera);
	}
	s16 w0 = (s16)((camera + 3) >> 4);
#ifdef RUBAN_ANNEAU
	// (1 Mo) le tampon ne tient que RUBAN_ANNEAU groupes de defilement au-dela de la fenetre (au lieu de toute la carte) :
	// base changee -> ruban neuf (recompose en entier, comme au retour des souterrains ; les objets de l'image precedente
	// s'effacent a leurs anciennes adresses, dans le tampon, puis recouvertes). Recomposer un intervalle ancre (arbres :
	// lignes en mode A) coute plusieurs VBL : pres d'un intervalle, la base est fixe (son debut - 8 groupes), choisie
	// avant d'y entrer et gardee 16 groupes apres en etre sorti, l'intervalle tenant dans la marge ; ailleurs (sans
	// arbres, recomposition presque gratuite) : recentree quand la fenetre sort de la marge
	{
		s16 voulu = -32768;
#if PP2P										// (tout le parcours : recentre en sortant de la marge, du cote d'ou l'on vient ; les
		if (w0 < ruban_base[b] || w0 > ruban_base[b] + RUBAN_ANNEAU - 12 * b)	//  deux tampons pas a la meme image)
			voulu = w0 < ruban_base[b] ? (s16)(w0 - RUBAN_ANNEAU + 20) : (s16)(w0 - 8);
#else
		for (s16 i = 0; i < NA; i++)
		{
			s32 a = ancres[i][0], bb = ancres[i][1];
			s32 bmax = tf ? 2L * PF_DROITE + PF_CARTE_DEC - PF_VUE : 2L * ZONE4_FIN;	// (camera la plus a droite)
			if (bb > bmax)
				bb = bmax;
			s16 ga = a <= 0 ? 0 : (s16)((a + 3) >> 4), gb = (s16)((bb + 3) >> 4) + 16, g0 = (s16)(ga - 8);
			if (gb <= g0 + RUBAN_ANNEAU && w0 >= g0 && w0 <= gb)
				voulu = g0;
		}
#endif
		if (voulu == -32768 && (w0 < ruban_base[b] || w0 > ruban_base[b] + RUBAN_ANNEAU))
			voulu = (s16)(w0 - RUBAN_ANNEAU / 2);
		if (voulu != -32768 && voulu != ruban_base[b])
		{
			ruban_base[b] = voulu;
			ruban[b] = ruban_phys[b] - 8 * (s32)voulu;
			fenetre_prec[b] = -1000;
		}
	}
#endif
	s16 pw0 = fenetre_prec[b];
	u8 *r = ruban[b];
	// camera identique a la derniere image de ce tampon (heros immobile : combats) : le ruban et celui du mur sont
	// encore justes (le fond, le mur et leurs decalages ne dependent que de la camera ; les objets y sont effaces par
	// leur sauvegarde) : ni lignes en mode A, ni bord, ni mur a recomposer (comme les souterrains, souter.cpp) ;
	// sauf ruban neuf (fenetre_prec), modes des lignes a refaire, ecran de titre. -DSANS_SAUT : tout recomposer.
	static s32 cam_prec[NB_TAMPONS] = PAR_TAMPON(-1);
#ifdef SANS_SAUT
	bool meme = false;
#else
	bool meme = cam_prec[b] == camera && pw0 == w0 && plans_deja && !mur_bascule && !en_titre && !message_refaire;
	if (message_refaire)
		message_refaire--;
#endif

#if PROFIL
	prof_lire();
	u32 prof_snap[NPROF];
	for (s16 k = 0; k < NPROF; k++)
		prof_snap[k] = prof[k];
	bool prof_avance = w0 != fenetre_prec[b] && false;
#endif
	objets_effacer(b);
	PROF(0);

	// mur : visible si un de ses groupes affiches n'est pas dans un trou (forets) ; sinon herbe directe (modes)
	{
		u32 mu = (u32)base * PL_MUR_NUM + PL_MUR_P + 304;
		bool mv = mur_present((s16)(mu >> 4), (s16)(mu & 15));
		if (mv != mur_visible)
		{
			mur_visible = mv;
			mur_bascule = true;
		}
	}
	// les plans ne dependent que de la fenetre (w0) : refaits seulement quand elle avance d'un groupe
	static s16 plans_w0 = -1000;
	// (plans_deja : bandeau change ; ecran de titre : modes fixes, pas de lignes en mode A)
	if ((w0 != plans_w0 && !en_titre) || mur_bascule || !plans_deja)
	{
		mur_bascule = false;
		preparer_plans(w0);
		PROF(8);
		PROF(10);
		plans_w0 = w0;
#if PROFIL
		prof_avance = true;
#endif
#if PROFIL
		prof_appels++;
#endif
	}
	PROF(8);

	static compo_t cfg;
	cfg.dst = r + 8 * (s32)w0;
	cfg.lignes = plans_lignes;
	cfg.tuiles = tuile_recs;
	cfg.nb = 0;
	u16 c, w0m;
	divu16((u32)(camera + 19), 320, &c);		// (camera + 19) mod 320
	divu16((u32)w0, 20, &w0m);					// w0 mod 20
#if QUANT_PAS > 1
	u16 om_herbe;								// position du mur (comme plus bas) : reference de l'herbe
	divu16((u32)base * PL_MUR_NUM + PL_MUR_P + 304 + 16, 320, &om_herbe);
#endif
	s16 p0[16];									// mode B : premier pixel du fond affiche, par bande
#if PP2P
	const u8 *src2p[16];						// fond en 2 plans : premier groupe de la bande a l'ecran, decalage
	s16 s2p[16];
#endif
	s16 dec_bande[16];							// decalage de chaque bande (une fois par image)
	for (s16 k = 0; k < nb_bandes; k++)
	{
		s16 y0 = bandes_y0[k], y1 = bandes_y0[k + 1];
		s16 o = (s16)decalage16(k, base);
#if TITRE2P
		if (en_titre && y1 <= t2_ciel_h)		// ciel du titre : sa propre horloge
			o = (s16)decalage16(k, t2_ciel_base);
#endif
#ifdef ANCRES
		// essai (version 1 Mo, docs/version-1mo.md) : dans chaque intervalle de cameras [a, b] (un decor du premier plan
		// a l'ecran : la foret de gauche, le chateau), les bandes des lignes 0-174 ne sont plus en parallaxe : elles avancent
		// avec le premier plan, a leur position par rapport a lui a la camera de reference r (a ou b) : une seule version
		// decalee par bande. Pas de saut a r ; a l'autre bout, la parallaxe reprend avec un ecart (delta) garde ensuite
		// (le fond n'est plus a la position de l'original apres un intervalle de reference a : invisible)
		if (y0 < AP_H && !en_titre)				// (zone 10 aussi : 1 Mo, le premier plan lit le fond ancre ; ecran de
												//  titre : pas de premier plan, la parallaxe partout)
		{
			s16 (*anc_u)[16] = anc_ut[tf], (*anc_d)[16] = anc_dt[tf];
			bool &anc_fait = anc_faits[tf];
			if (!anc_fait)
			{
				for (s16 j = 0; j < nb_bandes; j++)
				{
					s16 d = 0;
					for (s16 i = 0; i < NA; i++)
					{
						if (tf && bandes_y0[j + 1] <= ancres_f_y[i])	// (bande au-dessus du premier plan de l'intervalle :
						{												//  pas ancree, son ecart ne change pas)
							anc_u[i][j] = 0;
							anc_d[i][j] = d;
							continue;
						}
						s32 r = ancres[i][2], bb = ancres[i][1];
						s32 fd = tf ? PF_FOND_DEC - (PF_CARTE_DEC >> 1) : 0;	// (base du fond d'une camera du premier
						s16 u = (s16)((decalage16(j, (u16)((r >> 1) + fd)) + d - (r + 19) % 320 + 640) % 320);	//  plan)
						anc_u[i][j] = u;
						if (bb < 32000)			// (apres l'intervalle : la parallaxe + l'ecart a la fin de l'intervalle)
							d = (s16)(((bb + 19) % 320 + u - decalage16(j, (u16)((bb >> 1) + fd)) + 640) % 320);
						anc_d[i][j] = d;
					}
				}
				anc_fait = true;
			}
			s16 d = 0;
			bool dans = false;
			for (s16 i = 0; i < NA && camera >= ancres[i][0]; i++)
			{
				if (camera <= ancres[i][1])
				{
					if (tf && y1 <= ancres_f_y[i])		// (zone 10 : bande au-dessus du premier plan de l'intervalle)
						break;
					o = (s16)((c + anc_u[i][k]) % 320);
					dans = true;
					// (1 Mo) fond ancre de l'intervalle i (le reste, s'il n'a pas ete prepare avant d'y entrer)
					anc_preparer(anc_u, i, AP_H);
					break;
				}
				d = anc_d[i][k];
			}
			if (!dans && d)
				o = (s16)((o + d) % 320);
		}
#endif
#if QUANT_PAS > 1
		// fond reduit : decalage de la bande arrondi pour que sa position par rapport aux arbres (lignes 0-174) ou au mur
		// (herbe) soit un multiple de 16 / FOND_V ; les lignes en mode B (fond0) prennent le meme : pas de dechirure
		if (y0 >= QUANT_Y0 && y0 < QUANT_Y1)
		{
			s16 q = o - (s16)(y0 < AP_H ? c : om_herbe);
			if (q < 0)
				q += 320;
			o -= q & (QUANT_PAS - 1);
			if (o < 0)
				o += 320;
		}
#endif
		dec_bande[k] = o;
		p0[k] = o >= 16 ? o - 16 : o + 304;		// (o - 16) mod 320
		if (y0 >= AP_H)
			continue;
		s16 u = o - (s16)c;						// (o - camera - 19) mod 320
		if (u < 0)
			u += 320;
		s16 j0 = w0m + (u >> 4);
		if (j0 >= 20)
			j0 -= 20;
#if PP2P
		src2p[k] = fond2p + (s32)y0 * F2P_PAS + 4 * j0;
		s2p[k] = u & 15;
#endif
		cfg.b[cfg.nb].n = y1 - y0;
		cfg.b[cfg.nb].src = anc_buf + (s32)y0 * ANC_PAS + j0 * 8;	// (la version est deja celle de la bande)
		cfg.nb++;
	}
#if defined(ANCRES) && !PP2P
	{											// (1 Mo) hors des intervalles ancres : celui qui approche (a moins de 640 px)
		s16 proche = -1;						//  est prepare par tranches (anc_preparer)
		s32 dmin = 640;
		for (s16 i = 0; i < NA; i++)
		{
			s32 dist = camera < ancres[i][0] ? ancres[i][0] - camera : camera > ancres[i][1] ? camera - ancres[i][1] : -1;
			if (dist < 0)
			{
				proche = -1;
				break;
			}
			if (dist < dmin)
			{
				dmin = dist;
				proche = i;
			}
		}
		if (proche >= 0 && anc_faits[tf] && ANC_TRANCHE)
			anc_preparer(anc_ut[tf], proche, ANC_TRANCHE);
	}
#endif
	PROF(1);
#if BENCH_PARTIE != 9
#ifdef ANCRES
	// fond ancre (essai 1 Mo) : le fond ne bouge pas par rapport au premier plan dans l'intervalle ; une image dans le meme
	// intervalle que la derniere de ce tampon ne compose que les colonnes qui entrent dans sa fenetre, tous les groupes
	// (composer_bord, tous) ; la premiere de l'intervalle : toute la fenetre de meme
	s16 anc_i = -1;
#ifndef ANCRE_LENT								// (ANCRE_LENT : verification, tout recomposer a chaque image)
	for (s16 i = 0; i < NA && camera >= ancres[i][0]; i++)	// (zone 10 aussi : sa camera du premier plan)
		if (camera <= ancres[i][1])
		{
			anc_i = i;
			break;
		}
#endif
	static s16 anc_prec[NB_TAMPONS] = PAR_TAMPON(-1);
	if (anc_i >= 0 && !en_titre && !meme)
	{
		s16 pa = anc_prec[b] == anc_i ? pw0 : -1000;
		static bord_ligne_t bl[AP_H];			// (fond de chaque ligne : comme bord_lignes)
		s16 y = 0;
		for (s16 k = 0; k < cfg.nb; k++)
			for (s16 i = 0; i < cfg.b[k].n && y < AP_H; i++, y++)
			{
				bl[y].decalage = (u32)i * ANC_PAS;
				bl[y].src = &cfg.b[k].src;
			}
		s16 r0 = tf ? ancres_f_y[anc_i] / (AP_H / RANGEES) - 1 : 0;	// (zone 10 : rangees au-dessus du premier plan de
		if (r0 < 0)										//  l'intervalle, vides : lignes du fond, jamais lues dans le
			r0 = 0;										//  ruban, sauf la derniere ligne au-dessus : une rangee de
		for (s16 w = w0; w < w0 + NG; w++)				//  marge)
			if (w < pa || w >= pa + NG)
				COMPOSER_BORD(r + 8 * (s32)w, carte_r + (s32)(w >> 1) * RANGEES, w & 1, bl, 8 * (w - w0),
					RANGEES - r0, r0, 1);
	}
	if (!meme)
		anc_prec[b] = en_titre ? -1 : anc_i;
	if (anc_i < 0)
#endif
#if PP2P
	if (!en_titre && !meme)						// arbres : colonnes qui entrent (plans 2-3), puis le fond des lignes en mode A
	{											//  (plans 0-1, suites de lignes d'une bande, decalees par le Blitter)
		pp2p_colonnes(r, w0, pw0);
		PROF(3);
		static run2p_t runs[AP_H / 2 + 8];		// (refaites seulement quand les modes des lignes changent)
		static struct { s16 k; u16 dst, src; } fixes[AP_H / 2 + 8];
		static s16 nr;
		static u16 runs_ver;
		if (runs_ver != structure_ver)
		{
			runs_ver = structure_ver;
			nr = 0;
			for (s16 y = FOND_Y0; y < AP_H; )
			{
				if (mode_l[y] != LIGNE_A)
				{
					y++;
					continue;
				}
				s16 k = bande_de[y], y0 = y;
				while (y < AP_H && mode_l[y] == LIGNE_A && bande_de[y] == k)
					y++;
				fixes[nr].k = k;
				fixes[nr].dst = off_ruban[y0];
				fixes[nr].src = (u16)((y0 - bandes_y0[k]) * F2P_PAS);
				runs[nr++].n = y - y0;
			}
		}
		u8 *rw = r + 8 * (s32)w0;
		for (s16 i = 0; i < nr; i++)
		{
			s16 k = fixes[i].k;
			runs[i].dst = rw + fixes[i].dst;
			runs[i].src = src2p[k] + fixes[i].src;
			runs[i].s = s2p[k];
		}
		fond_2p_runs(runs, nr);
		PROF(2);
	}
#endif
	if (false)									// (1 Mo : hors des intervalles ancres, aucune tuile a l'ecran)
	if (!en_titre && !meme)						// (ecran de titre : aucune ligne du ruban affichee ; il est recompose
	{											//  en entier au debut de la partie : fenetre_prec)
	composer_lignes(&cfg);
	PROF(2);
#if BENCH_PARTIE == 1
	composer_lignes(&cfg);
#endif
	// groupes pleins et figes des colonnes qui n'etaient pas dans la fenetre de ce ruban ; fond d'une ligne (figes) :
	// source de sa bande dans cfg + son decalage dans la bande (table faite une fois : les bandes ne changent pas)
	static bord_ligne_t bord_lignes[AP_H];
	static bool bord_fait;
	if (!bord_fait)
	{
		s16 y = 0;
		for (s16 k = 0; k < cfg.nb; k++)
			for (s16 i = 0; i < cfg.b[k].n && y < AP_H; i++, y++)
			{
				bord_lignes[y].decalage = (u32)i * FOND_PAS;
				bord_lignes[y].src = &cfg.b[k].src;
			}
		bord_fait = true;
	}
	for (s16 w = w0; w < w0 + NG; w++)
		if (w < pw0 || w >= pw0 + NG)
		{
			COMPOSER_BORD(r + 8 * (s32)w, carte_r + (s32)(w >> 1) * RANGEES, w & 1, bord_lignes, 8 * (w - w0), RANGEES, 0, 0);
#if BENCH_PARTIE == 5
			COMPOSER_BORD(r + 8 * (s32)w, carte_r + (s32)(w >> 1) * RANGEES, w & 1, bord_lignes, 8 * (w - w0), RANGEES, 0, 0);
#endif
		}
	}
	PROF(3);
#endif
	fenetre_prec[b] = en_titre ? -1000 : w0;
	cam_prec[b] = en_titre ? -1 : camera;

	// mur (lignes 179-199) : ruban qui defile avec le mur, entierement recompose a chaque image (herbe dans ses trous,
	// groupes pleins ecrits par le code de ses tuiles : pas de passe du bord)
	static s16 mur_prec[NB_TAMPONS] = PAR_TAMPON(-1000);	// (fenetre du mur composee dans chaque ruban du mur)
	if (!mur_visible)
		for (s16 k = 0; k < NB_TAMPONS; k++)
		{
			mur_prec[k] = -1000;
#if MUR2P
			mur2_prec[k] = -1000;
#endif
		}
	if (mur_visible)
	{
		u32 mu = (u32)base * PL_MUR_NUM + PL_MUR_P + 304;	// monde du mur au pixel 0 de l'ecran (+ 320 : positif)
		mur_w0 = (s16)(mu >> 4);
		mur_hs = (s16)(mu & 15);
		u16 om, mw0m;
		divu16(mu + 16, 320, &om);				// decalage du mur o = (base * 7 + 45) mod 320
		divu16((u32)mur_w0, 20, &mw0m);
#if MUR2P
		mur2p_base(b);							// (pas de plan : pas de tuiles du mur)
#else
		if (mur_w0 != plan_mur_w0)
		{
			preparer_plan_mur(mur_w0);
			plan_mur_w0 = mur_w0;
		}
#endif
		static compo_t cm;
		static s16 hb_y[16], hb_j0[16], hb_s[16];
		u8 *rm = mur_ruban[b];
		cm.dst = rm + 8 * (s32)MUR_DEC(mur_w0);
		cm.lignes = plans_mur_lignes;
		cm.tuiles = tuile_recs;
		cm.nb = 0;
		for (s16 k = 0; k < nb_bandes; k++)
		{
			s16 y0 = bandes_y0[k], y1 = bandes_y0[k + 1];
			if (y1 <= PL_MUR_Y)
				continue;
			s16 o = dec_bande[k];
			s16 u = o - (s16)om;					// herbe vue du mur : (o_herbe - o_mur) mod 320
			if (u < 0)
				u += 320;
			s16 j0 = mw0m + (u >> 4);
			if (j0 >= 20)
				j0 -= 20;
			s16 saut = y0 < PL_MUR_Y ? PL_MUR_Y - y0 : 0;
			hb_y[cm.nb] = y0 + saut;			// (1 Mo : herbe decalee par le Blitter, voir plus bas)
			hb_j0[cm.nb] = j0;
			hb_s[cm.nb] = u & 15;
			cm.b[cm.nb].n = y1 - y0 - saut;
			cm.b[cm.nb].src = fond_bandes[k] + (((u & 15) >> FOND_Q) * NG_SRC + j0) * 8 + (s32)saut * FOND_PAS;
			cm.nb++;
		}
#if BENCH_PARTIE != 9
		PROF(4);
		if (!meme || mur_w0 != mur_prec[b])		// (camera identique : le mur aussi, sauf s'il vient de reapparaitre)
		{
#if MUR2P
			mur2p_colonnes(rm, b);
			for (s16 k = 0; k < cm.nb; k++)
				herbe_2p_blit(cm.dst + (s32)(hb_y[k] - PL_MUR_Y) * RUBAN_LIGNE,
					fondh + (s32)(hb_y[k] - AP_H) * HERBE_PAS + 4 * hb_j0[k], cm.b[k].n, hb_s[k]);
#else
			// (1 Mo : sans code compile) composer_mur (src/compo.s) : ligne par ligne, les 21 groupes de la fenetre ; tuile
			// du mur PL_MUR0 + colonne mod 10, ou trou (le fond : l'herbe) ; fond de chaque ligne : celui de cm
			// herbe : chaque bande decalee par le Blitter dans le ruban du mur (herbe_blit), puis les pierres par-dessus
			// (composer_mur avec le ruban lui-meme comme fond)
			static const u8 *fl[PL_MUR_H], *grp[NG], *typ[NG];
			for (s16 k = 0; k < cm.nb; k++)
#ifdef HERBE_C									// (verification : le decalage par le 68000)
				for (s16 l = 0; l < cm.b[k].n; l++)
				{
					const u16 *sr = (const u16 *)(fondh + (s32)(hb_y[k] - AP_H + l) * HERBE_PAS + 8 * hb_j0[k]);
					u16 *d = (u16 *)(rm + (s32)(hb_y[k] - PL_MUR_Y + l) * RUBAN_LIGNE);
					s16 sv = hb_s[k];
					for (s16 g = 0; g < NG; g++)
						for (s16 pp = 0; pp < 4; pp++)
							d[4 * g + pp] = sv ? (u16)((sr[4 * g + pp] << sv) | (sr[4 * g + 4 + pp] >> (16 - sv))) : sr[4 * g + pp];
				}
#else
				herbe_blit(rm + (s32)(hb_y[k] - PL_MUR_Y) * RUBAN_LIGNE, fondh + (s32)(hb_y[k] - AP_H) * HERBE_PAS + 8 * hb_j0[k],
					cm.b[k].n, hb_s[k]);
#endif
			for (s16 i = 0; i < PL_MUR_H; i++)
				fl[i] = rm + (s32)i * RUBAN_LIGNE;
			u16 c10;
			divu16((u32)(mur_w0 >> 1), 10, &c10);
			for (s16 w = mur_w0; w < mur_w0 + NG; w++)
			{
				s16 g = w - mur_w0;
				if (dans_trou(w))
					typ[g] = 0;
				else
				{
					const u8 *r = (const u8 *)tuile_recs[PL_MUR0 + c10];
					grp[g] = r + ((w & 1) ? 16 : 4);
					typ[g] = r + ((w & 1) ? 3 : 2);
				}
				if ((w & 1) && ++c10 == 10)
					c10 = 0;
			}
			static mur_t mt;
			mt.dst = rm;
			mt.n = PL_MUR_H;
			mt.libre = 1;						// (l'herbe est deja dans le ruban : vides et trous sautes)
			mt.fond = fl;
			mt.grp = grp;
			mt.typ = typ;
			composer_mur(&mt);
#endif
		}
		mur_prec[b] = mur_w0;
		PROF(9);
#endif
	}
	PROF(4);

	dessiner_objets(b, w0, camera_jeu, p0);
	PROF(5);
#if BENCH_PARTIE == 7
	extern u32 essai_t[5];
	for (s16 k = 0; k < 20; k++)				// mesure : cout des objets (effacement + dessin) x 20, en tics du
	{											// Timer A (651 cycles)
		u32 t0 = prof_temps();
		objets_effacer(b);
		u32 t1 = prof_temps();
		dessiner_objets(b, w0, camera_jeu, p0);
		essai_t[0] += t1 - t0;
		essai_t[1] += prof_temps() - t1;
	}
	if (essai_passe.n >= 40)
	{
		passe_t q = essai_passe;
		for (s16 k = 0; k < 2; k++)
		{
			q.n = k ? 40 : 1;
			u32 t0 = prof_temps();
			for (s16 i = 0; i < 200; i++)
				objet_passe(&q);
			essai_n[k] += prof_temps() - t0;
		}
	}
#endif

	// affichage : la liste, avec les registres de la ligne 0 en tete (ecrits par liste_vbl)
	preparer_liste(b, w0, camera, p0);
	if (flash_imm[b])
		*flash_imm[b] = flash && !mort ? 0xfff : pal[FLASH_LIGNE * 16 + FLASH_PLACE];
	if (light_imm[b])
		*light_imm[b] = camera_jeu >= LIGHT_CAMERA ? LIGHT_ROUGE : pal[LIGHT_LIGNE * 16 + LIGHT_PLACE];
	if (torche_imm[b])
		*torche_imm[b] = camera_jeu >= LIGHT_CAMERA ? TORCHE_JAUNE : pal[TORCHE_LIGNE * 16 + TORCHE_PLACE];
	if (panneau_imm[b])							// (fiche d'attache $ff : les panneaux)
		*panneau_imm[b] = !en_titre && m_actif && !m_retard && m_fiche[12] == 0xff ? LIGHT_ROUGE : pal[PANNEAU_LIGNE * 16 + PANNEAU_PLACE];
#if BANDEAU
	{
		const u16 *pa = palette_arbres();
#if PP2P										// (2 + 2 : places 4 w + g = la couleur f_w du premier plan, trio de la region)
		const u16 *fs = camera >= pp2_seuil ? pp2_fb : pp2_fa;
		const u16 *reps = 0;
		if (ob_reps && !en_titre && zone != 10 && pa == pal0_pp[pp_courante] && (u16)pp_courante < ob_reps[0])
		{										// aucun arbre a l'ecran : couleurs des ennemis A et B (ob_reps)
			static s16 c0_vu = -1, c1_vu;
			static bool arbre;
			s16 c0 = (s16)((camera + 3) >> 5), c1 = (s16)((camera + 322) >> 5);
			if (c0 != c0_vu || c1 != c1_vu)
			{
				c0_vu = c0;
				c1_vu = c1;
				arbre = false;
				const u16 *t = carte_r + (s32)c0 * RANGEES;
				for (s16 k = (s16)((c1 - c0 + 1) * RANGEES); k > 0 && !arbre; k--)
					arbre = *t++ != 0;
			}
			if (!arbre)
				reps = ob_reps + 1 + 3 * pp_courante;
		}
		for (s16 w = 1; w <= 3; w++)
		{
			u16 c = reps ? reps[w - 1] : pa[8 + fs[w - 1]];
			for (s16 g = 1; g <= 3; g++)
			{
				u16 *i = arbres_imm[b][4 * w + g - ARB_P0];
				if (i)
					*i = c;
			}
		}
#else
		for (s16 k = 0; k < 7; k++)
			if (arbres_imm[b][k])
				*arbres_imm[b][k] = pa[9 + k];
#endif
	}
#endif
	affichage_t r0;
	registres(r0, 0, b, w0, camera, p0);
	u16 *l = listes[b];
	*(u32 *)&l[4] = r0.adr;
	l[6] = (u16)((r0.hs << 8) | r0.lw);
	*(const u16 **)&l[8] = palette_image();
	PROF(6);
#if PROFIL
	if (prof_avance)
	{
		for (s16 k = 0; k < NPROF; k++)
			prof_av[k] += prof[k] - prof_snap[k];
		prof_nav++;
	}
#endif
}

// boss de la zone 10 abattu : plus rien dans le premier plan (la bete et l'oeuf etaient dans la carte : colonnes de la
// fenetre videes ; plans et rubans refaits)
static void effacer_premier_plan(s32 camera)
{
	u16 *c = (u16 *)carte_r + (camera >> 5) * RANGEES;
	for (s16 k = 0; k < 12 * RANGEES; k++)
		c[k] = 0;
	for (s16 b = 0; b < NB_TAMPONS; b++)
		fenetre_prec[b] = -1000;
	plans_deja = false;
	ap_efface = 2;
}

// image du tampon b terminee : liste_vbl la montrera (2 VBL au moins apres la precedente). En mesure sans attente
// (BENCH) : elle remplace celle en attente.
static void montrer(s16 b)
{
#if !BENCH
	while (liste_attente) { }
#endif
	liste_attente = (u8 *)listes[b];
}

// tampon libre : ni affiche (arme), ni en attente
static s16 tampon_libre(s16 b)
{
	for (;;)
	{
		b = b + 1 == NB_TAMPONS ? 0 : b + 1;
		u8 *l = (u8 *)listes[b];
		// (l'attente d'abord : si le VBL arme l'image en attente entre les deux lectures, ce tampon-la a deja ete ecarte
		// comme en attente ; dans l'autre ordre, il passait pour libre : dessin dans le tampon affiche, preparer_liste
		// bloque. Rare en triple tampon, a chaque image en double : DOUBLE_TAMPON)
		if (l != liste_attente && l != liste_armee)
			return b;
	}
}

static void palette_ligne0()
{
	// apres shift.init() (comme les exemples d'AGT)
	for (s16 b = 0; b < 2; b++)
		for (s16 c = 0; c < 16; c++)
			shift.setcolour(b, 0, c, pal[c]);
}

// ---------------------------------------------------------------------------------------------------------------------
//	Commandes : joystick (port 1), joypad du port A (src/joypad.h) ou clavier (fleches, Espace = feu)
#include "joypad.h"

static u8 __attribute__((unused)) commandes()		// (inutilisee dans les variantes AUTOTEST)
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

// ---------------------------------------------------------------------------------------------------------------------

#if ECRANS
static void finale_quitter();
#include "ecrans.inl"
#else
static void titre_dessiner() { }
#endif

#ifdef MEM_TAS
#define MEM_TRACE(t) printf("BENCH %s : tas %ld\r\n", t, tas_pos)
#elif defined(MEM_ATTENTE)
#define MEM_TRACE(t) printf("BENCH %s : plus grand bloc libre %ld\r\n", t, (long)Malloc(-1))
#else
#define MEM_TRACE(t)
#endif

// echec au chargement : message sur l'ecran du TOS
static int echec(const char *m, const char *nom = "")
{
#if ECRANS
	bureau_rendre();
#endif
	printf("%s%s\r\n", nom, m);
	Crawcin();
	return -1;
}

#ifdef CHRONO_LECTURE
#define CHRONO_PAS(t) printf("BENCH plaine_charger %s : %ld ms\r\n", t, 5L * (long)*(volatile u32 *)0x4ba)
#else
#define CHRONO_PAS(t)
#endif
// donnees et tampons de la plaine (au lancement, puis au retour des souterrains : tas revenu a la marque) ; 0, ou le
// message d'erreur. ecran : ecran de chargement montre pendant la lecture (dans fond0b_bloc, alloue d'abord ; recopie
// par charg_fin), 0 : ecran noir.
static const char *plaine_charger(const char *ecran = 0)
{
	DISQUE_VOULU(finale ? 3 : 1);				// (version disquettes : la plaine sur la 1, la zone 10 sur la 3)
#ifdef MEM_TAS
	mem_partie = finale ? 5 : 0;
#endif
	fond0b_bloc = (u8 *)alloc((s32)NB_TAMPONS * (FB_Y1 - FB_Y0) * FOND0_LIGNE);	// (d'un seul bloc : l'ecran de fin et les ecrans
	if (!fond0b_bloc)												//  de chargement s'en servent)
		return "memoire insuffisante";
#if ECRANS
	if (ecran)
		charg_debut(ecran, fond0b_bloc);
#else
	(void)ecran;
#endif
	CHRONO_PAS("debut");
#if !defined(FICHIER_FIN)
#define FICHIER_FIN "PLFIN1M.BIN"				// (1 Mo, zone 10 : ses tuiles et sa palette, compacte.py plfin1m)
#endif
#ifdef FICHIER_FIN
	if (finale)
	{
		if (!charger(FICHIER_FIN))
			return FICHIER_FIN " : lecture impossible";
	}
	else
#endif
	if (!charger(FICHIER))
		return FICHIER " : lecture impossible";
	MEM_TRACE("plaine chargee");
	CHRONO_PAS("plaine chargee");
#if SON
	if (!charger_son())
		return "SONPLAIN.BIN / .COR : lecture impossible";
#endif
	if (!charger_objets())
		return "OBJETS.BIN : lecture impossible";
	MEM_TRACE("objets charges");
	CHRONO_PAS("objets charges");
#if ECRANS && !TITRE2P
	for (s16 k = 0; k < 16 * BANDEAU; k++)		//  zone ; ici : les lignes du bandeau de la palette d'origine, que le jeu
		pal_bandeau0[k] = pal[k];				//  remplace)
#endif
	MEM_TRACE("titre charge");
	CHRONO_PAS("titre charge");
	preparer_tables_code();
	preparer_suites();
	if (!preparer())							//  sont visibles que dans les intervalles ancres, composees par composer_bord)
		return "memoire insuffisante";
	MEM_TRACE("prepare");
	CHRONO_PAS("prepare");
	preparer_trous_mur();
	for (s16 b = 0; b < NB_TAMPONS; b++)
	{
		ruban[b] = (u8 *)alloc(RUBAN_TAILLE);
		if (!ruban[b])
			return "memoire insuffisante";
		ruban[b] = ruban_phys[b] = (u8 *)(((u32)ruban[b] + 255) & ~255);
#ifdef RUBAN_ANNEAU
		ruban_base[b] = 0;
#endif
		mur_ruban[b] = (u8 *)alloc(MUR_TAILLE);
		if (!mur_ruban[b])
			return "memoire insuffisante";
		mur_ruban[b] = (u8 *)(((u32)mur_ruban[b] + 255) & ~255);
		fond0b[b] = fond0b_bloc + ((s32)b * (FB_Y1 - FB_Y0) - FB_Y0) * FOND0_LIGNE;
		bandeau[b] = (u8 *)alloc(BANDEAU * BANDEAU_LIGNE + 2);
		if (!bandeau[b])
			return "memoire insuffisante";
#if ECRANS
		bandeau_jeu[b] = bandeau[b];
#endif
		remplir_bandeau(bandeau[b], BANDEAU * BANDEAU_LIGNE / 8);
		bandeau_sig[b] = -1;					// (retour d'un souterrain, energie inchangee : le compteur manquait)
		sauve_pool[b] = (u8 *)alloc(SAUVE_TAILLE);
		if (!sauve_pool[b])
			return "memoire insuffisante";
	}
	MEM_TRACE("tampons alloues");
#if defined(HERBE_TEST)
	{											// (verification de herbe_blit contre le calcul du 68000, s = 0-15, 21 lignes)
		u8 *ta = mur_ruban[0], *tb = mur_ruban[1];
		for (s16 sv = 0; sv < 16; sv++)
		{
			herbe_blit(ta, fondh + 8 * 3, PL_MUR_H, sv);
			for (s16 l = 0; l < PL_MUR_H; l++)
			{
				const u16 *sr = (const u16 *)(fondh + (s32)l * HERBE_PAS + 8 * 3);
				u16 *d = (u16 *)(tb + (s32)l * RUBAN_LIGNE);
				for (s16 g = 0; g < NG; g++)
					for (s16 pp = 0; pp < 4; pp++)
						d[4 * g + pp] = sv ? (u16)((sr[4 * g + pp] << sv) | (sr[4 * g + 4 + pp] >> (16 - sv))) : sr[4 * g + pp];
			}
			s16 err = 0, l0 = -1;
			for (s16 i = 0; i < PL_MUR_H * NG * 4; i++)
				if (((u16 *)ta)[i] != ((u16 *)tb)[i] && err++ == 0)
					l0 = i;
			printf("BENCH herbe s %d : %d mots differents (premier %d)\r\n", sv, err, l0);
			if (sv == 0)
			{
				const u16 *A = (const u16 *)ta, *B = (const u16 *)tb;
				{
					s16 ou = -1;
					for (s16 i = 0; i < 4000; i++)
						if (A[i] == B[84] && A[i + 4] == B[88])
						{
							ou = i;
							break;
						}
					printf("BENCH ligne 1 trouvee au mot %d du tampon ; YC apres : %d\r\n", ou, *(volatile u16 *)0xffff8a38);
					volatile u16 *bl = (volatile u16 *)0xffff8a20;
					printf("BENCH blitter : SXI %d SYI %d DXI %d DYI %d XC %d src %08lx dst %08lx (ta %08lx fondh %08lx)\r\n",
						(s16)bl[0], (s16)bl[1], (s16)bl[7], (s16)bl[8], bl[11], *(volatile u32 *)0xffff8a24, *(volatile u32 *)0xffff8a32,
						(u32)ta, (u32)fondh);
				}
				printf("BENCH ligne 1 blit : %04x %04x %04x %04x %04x %04x %04x %04x\r\n", A[84], A[85], A[86], A[87], A[88], A[89], A[90], A[91]);
				printf("BENCH ligne 1 C    : %04x %04x %04x %04x %04x %04x %04x %04x\r\n", B[84], B[85], B[86], B[87], B[88], B[89], B[90], B[91]);
				const u16 *F = (const u16 *)fondh;
				for (s16 l = 0; l < 3; l++)
					printf("BENCH fondh ligne %d grp 3-4 : %04x %04x %04x %04x %04x %04x %04x %04x\r\n", l, F[l * 168 + 12], F[l * 168 + 13], F[l * 168 + 14], F[l * 168 + 15], F[l * 168 + 16], F[l * 168 + 17], F[l * 168 + 18], F[l * 168 + 19]);
			}
		}
	}
#endif
	if (!ecran)
		recopier_fond0b();
#ifdef MEM_TAS
	printf("BENCH tas : plaine jusqu'a %ld\r\n", tas_pos);
#endif
	CHRONO_PAS("fin");
	return 0;
}

// mise en route de la plaine (au lancement, puis au retour des souterrains) : palette, liste d'affichage, son,
// preparations des palettes et des objets
static void plaine_activer()
{
	for (s16 b = 0; b < NB_TAMPONS; b++)		// rubans neufs (retour des souterrains) : groupes pleins et figes a
	{											//  ecrire dans toute la fenetre, modes des lignes a refaire ; plus rien
		fenetre_prec[b] = -1000;				//  a effacer (traces de la derniere image : adresses de l'ancien tas, la
		nb_traces[b] = 0;						//  zone 10 n'a pas les memes objets)
	}
	plans_deja = false;
	palette_ligne0();
	liste_pal0 = pal;
	*(volatile u32 *)0xa0 = (u32)liste_vbl;		// VBServiceVec : appele par le VBL d'AGT
#if SON
#ifdef SON_DEMI
	{
		extern u16 son_demi __asm__("_son_demi");
		son_demi = SON_DEMI;					// (mesure : 0 = mixage a 6258 Hz ; defaut du 1 Mo : mi-frequence, src/son.s)
	}
#endif
	son_init(son_image, son_corr, son_t_corr / 6, son_tampons, SON_FREQ);
#if !ECRANS
	son_musique(musique);						// musique du depart (2 ; 3 : variante placee en zone 4)
#endif
	musique = -1;
	vbl_suite = (void *)son_vbl;				// apres liste_vbl, a chaque VBL
	vbl_cmd = (void *)cmd_vbl;					// (commandes de chaque VBL : src/commandes.h)
#endif
#if BANDEAU
	{										// palette du bandeau (places 1-7, puis degrade des chiffres 8-15)
		static const u16 pb[7] = BANDEAU_PAL, pd[8] = BANDEAU_DEGRADE;
		u16 *pw = (u16 *)pal;
		for (s16 y = 0; y < BANDEAU; y++)
		{
			for (s16 k = 0; k < 7; k++)
				pw[y * 16 + 1 + k] = pb[k];
			if (finale)							// (zone 10, ciel rouge : fond du bandeau noir, comme dans les souterrains)
				pw[y * 16 + BANDEAU_FOND] = 0;
			for (s16 k = 0; k < 8; k++)
				pw[y * 16 + 8 + k] = pd[k];
		}
	}
#endif
	preparer_palette();
	preparer_offsets();
	preparer_zones();
	preparer_palettes_objets();
#if ECRANS
	for (s16 k = 0; k < 16; k++)
		pal0_jeu[k] = pal[k];
#endif
}

#if ECRANS
// Souterrains (beast-falcon souterrain_niveau : arbre_niveau par la porte de l'arbre, puits_niveau par le puits) :
// fondu de la musique, ecran de chargement de l'entree, puis la plaine liberee (tas revenu a la marque) et le moteur des
// souterrains (src/souter_mod.h) ; au retour, la plaine relue et remise en route, puis selon la sortie : ecran de
// chargement et retour a la plaine (a gauche de l'arbre : base $14e, regard a gauche ; en haut du puits : base $69e),
// ou l'ecran de fin (mort), ou l'ecran de titre (Echap). Retour : false = l'ecran de titre.
static const s16 ARBRE_SORTIE_BASE = 0x14e;		// (loc_3018c)
static bool pf_mur_foret;						// (mur en foret de la zone 0, garde pendant la zone 10)

// fin de la zone 10 (mort, boss abattu, Echap) : la plaine relue avec les objets et la palette de la zone 0 (ecran noir
// pendant la lecture), le mur en foret de la zone 0
static void finale_quitter()
{
	if (!finale)
		return;
	static const u16 noir[16] = { 0 };
	liste_noire[0] = 0;
	liste_ecran(liste_noire, fond0b_bloc, noir);
	montrer_liste(liste_noire);
	attendre_vbl(1);
	vbl_suite = 0;								// (le lecteur de la plaine est dans le tas)
	son_fin();
	finale = false;
	zone = 0;
	tas_pos = tas_marque;
	const char *err = plaine_charger();
	if (err)
	{
		echec(err);
		Pterm0();
	}
	plaine_activer();
	mur_toujours(pf_mur_foret);
}
static void finale_entree()						// la zone 10 (src/finale.inl ; plaine relue avec ses objets et sa palette)
{
	finale_depart();
	pf_mur_foret = mur_foret;
	mur_toujours(true);							// (pas de forets : le mur partout, sans les trous de la zone 0)
	plans_deja = false;
	structure_ver++;
}
// ecran de chargement de l'entree d'un souterrain : en haut du tas (retire du tas pendant la lecture) ; souter_attente :
// appelee par le module quand ses donnees sont lues (src/souter_mod.h) : fin de l'ecran, le tas rendu
static bool souter_attente()
{
	bool partie = charg_fin();
	tas_limite = tas_taille;
	return partie;
}

#ifdef SOUTER_OVERLAY
// (1 Mo) le moteur des souterrains : SOUTER.OVL (src/souter_ovl.h), lu a chaque entree sous terre a la marque du tas
// (la plaine y est liberee), reloge (table de relocation du format PRG), son etat (donnees et BSS : objets pris,
// levier...) remis depuis ovl_etat (pris sous la marque, au lancement) ; le jeu garde ici ce qu'il lui demandait
#include "souter_ovl.h"
static void mem_rendre(void *p)					// (module : la fin de sa derniere allocation rendue au tas)
{
	if ((u8 *)p >= tas && (u8 *)p <= tas + tas_pos)
		tas_pos = ((u8 *)p - tas + 3) & ~3;
}
static ovl_t ovl_table = { mem_alloc, mem_rendre, son_init, son_vbl, son_musique, son_bruitage, son_fin, son_fondu, liste_vbl,
	liste_arret, liste_rien, liste_mste, boucle_etalon, prof_temps, prof_demarrer, &liste_active, &liste_attente,
	&liste_rythme, &liste_pal0, &liste_armee, liste_hist, &vbl_suite, &g_vbl, &joy1, key_states, &liste_delai, 0, &vbl_cmd, disque_attendre,
	clavier_suivi, &bMegaSTE, &liste_tours, son_attente, &son_avance_ms, son_prep, son_prep_arret, disque_lu };
static u8 *ovl_etat, *ovl_base;					// etat garde, et adresse du module quand il a ete pris
static u32 ovl_etat_n;
static bool ovl_etat_ok, ovl_nouvelle = true, ovl_cle2;
static s16 ovl_bonus;

void souterrain_nouvelle_partie(short bonus)	// (applique au prochain chargement du module)
{
	ovl_nouvelle = true;
	ovl_bonus = bonus;
	ovl_cle2 = false;
}

bool souterrain_cle2() { return ovl_cle2; }

static u32 ovl_tete(u8 *h, long f)				// en-tete du format PRG : texte, donnees, BSS, symboles ; 0 : illisible
{
	return Fread((short)f, 28, h) == 28 && *(u16 *)h == 0x601a ? 1 : 0;
}

#include "ovl_etat.h"
static bool ovl_etat_prendre()					// (au lancement, sous la marque du tas : la taille de l'etat de SOUTER.OVL,
{												//  build/data/ovl_etat.h, sans lire le module : il n'est pas sur la
	ovl_etat_n = OVL_ETAT_N;					//  disquette du lancement ; un module de test d'une autre taille ne garde
	ovl_etat = (u8 *)alloc((s32)ovl_etat_n);	//  pas d'etat d'une visite a l'autre)
	return ovl_etat != 0;
}

bool souterrain(souter_param_t &p)
{
	s32 marque_ovl = tas_pos;
relire:
	tas_pos = marque_ovl;
	long f = ouvrir(OVL_FICHIER);
	if (f < 0)
		return false;
	u8 h[28];
	if (!ovl_tete(h, f))
	{
		Fclose((short)f);
		return false;
	}
	u32 tl = *(u32 *)(h + 2), dl = *(u32 *)(h + 6), bl = *(u32 *)(h + 10), sl = *(u32 *)(h + 14);
	u8 *m = (u8 *)mem_alloc((long)(tl + dl + bl));
	bool ok = m && Fread((short)f, (long)(tl + dl), m) == (long)(tl + dl);
	long rn = 0;
	u8 *r = tas + tas_pos;						// table de relocation : lue dans le tas libre, sans le prendre
	if (ok)
	{
		Fseek((long)sl, (short)f, 1);
		rn = Fread((short)f, tas_limite - tas_pos, r);
	}
	Fclose((short)f);
	if (!disque_lu())							// (une autre disquette : demandee, le module relu)
		goto relire;
	if (!ok)
		return false;
	if (rn >= 4 && *(u32 *)r)
	{
		u8 *q = m + *(u32 *)r;
		*(u32 *)q += (u32)m;
		for (u8 *b = r + 4; *b; b++)
		{
			if (*b == 1)
				q += 254;
			else
			{
				q += *b;
				*(u32 *)q += (u32)m;
			}
		}
	}
	u8 *db = m + tl;
	if (ovl_nouvelle || !ovl_etat_ok || dl + bl != ovl_etat_n)
		memset(db + dl, 0, bl);
	else if (m == ovl_base)
		memcpy(db, ovl_etat, dl + bl);
	else
		memcpy(db + dl, ovl_etat + dl, bl);		// (ailleurs : pas les donnees, elles ont des adresses relogees)
	ovl_table.son_tampons = son_tampons;		// (alloues au lancement, hors du tas)
	ovl_exports_t *x = ((ovl_exports_t *(*)(ovl_t *))m)(&ovl_table);
	if (ovl_nouvelle)
	{
		x->nouvelle_partie(ovl_bonus);
		ovl_nouvelle = false;
	}
#ifdef MEM_TAS
	tas_max = tas_pos;
#endif
	bool res = x->souterrain(p);
#ifdef MEM_TAS
	printf("BENCH souterrain : tas %ld au plus (marque %ld, taille %ld), sortie %d\r\n", (long)tas_max, (long)tas_marque,
		(long)tas_taille, p.sortie);
#endif
	ovl_cle2 = x->cle2();
	if (dl + bl == ovl_etat_n)
	{
		memcpy(ovl_etat, db, dl + bl);
		ovl_etat_ok = true;
		ovl_base = m;
	}
	return res;
}
#endif

static bool niveau_souterrain(s16 niveau)
{
	son_fondu();
	for (s16 v = 0; v < INTRO_FONDU_MAXI && !son_fini; v++)
		attendre_vbl(1);
	vbl_suite = 0;								// (le lecteur de la plaine est dans le tas : arrete avant de le reutiliser)
	son_fin();
	tas_pos = tas_marque;
	tas_limite = (tas_taille - CHARG_ZONE) & ~3;	// l'ecran de l'entree en haut du tas, la plaine liberee : le souterrain
	DISQUE_VOULU(niveau == NIVEAU_CHATEAU ? 3 : 2);	// (version disquettes : l'arbre et le puits sur la 2, le chateau sur la 3 ;
												//  l'ecran de l'entree aussi)
	charg_debut(niveau == NIVEAU_PUITS ? "CHPUITE.BIN" : niveau == NIVEAU_CHATEAU ? "CHCHATE.BIN" : "CHARBRE.BIN",
		tas + tas_limite);						//  est lu pendant l'ecran (souter_attente)
	souter_param_t p;
	p.entree = niveau == NIVEAU_PUITS ? SO_ENTREE_PUITS : niveau == NIVEAU_CHATEAU ? SO_ENTREE_CHATEAU : SO_ENTREE_ARBRE;
	p.energie = energie;
	p.lumiere = lumiere;
	p.direction = 1;
	p.bonus = energie_bonus;
	p.attente = souter_attente;
	for (;;)
	{
		p.sortie = SO_SORTIE_ECHAP;
#ifdef MEM_TAS
		mem_partie = 1 + p.entree;				// (1 arbre, 2 puits, 3 chateau, 4 jetpack)
#endif
		if (!souterrain(p))						// (donnees illisibles : retour devant l'entree)
			p.sortie = niveau == NIVEAU_PUITS ? SO_SORTIE_PUITS : niveau == NIVEAU_CHATEAU ? SO_SORTIE_CHATEAU :
				SO_SORTIE_ARBRE;
		if (tas_limite != tas_taille)			// (echec avant la fin de la lecture : l'ecran arrete)
		{
			charg.fini = true;
			souter_attente();
		}
		if (p.sortie != SO_SORTIE_JETPACK)
			break;
		tas_pos = tas_marque;					// le jetpack touche (fondu au noir fait) : JETPACK.BIN a la place de
		p.entree = SO_ENTREE_JETPACK;			//  CHATEAU.BIN, sans ecran de chargement (comme l'original)
		DISQUE_VOULU(2);						// (version disquettes : le jetpack sur la 2)
		p.attente = 0;
	}
#ifdef MEM_TAS
	printf("BENCH tas : %ld octets, souterrains jusqu'a %ld, sortie %d\r\n", tas_taille, tas_pos, p.sortie);
	((volatile long *)0x210)[0] = tas_taille;		// (la console ne sort plus pendant la partie : lecture par le
	((volatile long *)0x210)[1] = tas_pos;			//  debogueur de Hatari, m $210-$21c)
	((volatile long *)0x210)[2] = p.sortie;
#endif
	// la plaine relue pendant l'ecran de la sortie ("The castle door slams shut behind you..." : la zone 10 ; "You step
	// outside again..." : avec la torche, ou sans, loc_28d60 ; "Perhaps a key would have helped ?" sans la 2e cle ;
	// "That wasn't a very valiant effort !") ; mort, Echap : ecran noir
	const char *ecran = p.sortie == SO_SORTIE_MORT || p.sortie == SO_SORTIE_ECHAP ? 0 : p.sortie == SO_SORTIE_FIN ?
		"CHJETS.BIN" : p.sortie == SO_SORTIE_CHATEAU ? (lumiere ? "CHCHATT.BIN" : "CHCHATS.BIN") :
		p.sortie == SO_SORTIE_PUITS ? (souterrain_cle2() ? "CHPUITS.BIN" : "CHPUITC.BIN") : "CHARBRS.BIN";
	if (!ecran)									// (mort, Echap : la liste noire montree est dans le module des souterrains,
	{											//  que la plaine va recouvrir : celle du jeu a la place, sinon la VBL lit
		static const u16 noir[16] = { 0 };		//  une liste ecrasee et saute n'importe ou)
		liste_noire[0] = 0;
		liste_ecran(liste_noire, tas, noir);
		montrer_liste(liste_noire);
		attendre_vbl(1);
	}
	tas_pos = tas_marque;
	finale = p.sortie == SO_SORTIE_FIN;			// (zone 10 : OBJFIN.BIN, palette PALPF)
	const char *err = plaine_charger(ecran);
	if (err)
	{
		vbl_texte = 0;
		echec(err);
		Pterm0();
	}
	bool partie = ecran ? charg_fin() : true;
	plaine_activer();
	energie = p.energie;
	switch (p.sortie)
	{
	case SO_SORTIE_MORT:
		ecran_fin(false);						// (jingle joue par le module des souterrains)
		return false;
	case SO_SORTIE_ECHAP:
		return false;
	default:
		break;
	}
	if (!partie)								// (Echap pendant l'ecran : l'ecran de titre)
		return false;
	switch (p.sortie)
	{
	case SO_SORTIE_FIN:							// (src/finale.inl)
		finale_entree();
		break;
	case SO_SORTIE_CHATEAU:
		retour_plaine(CH_SORTIE_BASE, p.direction);
		break;
	case SO_SORTIE_PUITS:
		retour_plaine(PUITS_SORTIE_BASE, 1);
		break;
	default:
		retour_plaine(ARBRE_SORTIE_BASE, -1);
		break;
	}
	return true;
}
#endif

int AGT_EntryPoint()
{
	g_tracked_allocation_ += (int)(&end);

	machinestate.configure();
#if MSTE16
	mste_vitesse = MSTE16;						// (2 : 16 MHz sans cache ; 3 : avec)
	liste_mste();								// Mega STE : 16 MHz et cache (AGT l'a mis a 8 MHz)
#endif
#if ECRANS
	// ecran du materiel (et chargement de l'intro), puis l'intro ; materiel incompatible : retour au bureau
	if (!ecran_materiel())
		return 0;
	MEM_TRACE("intro chargee");
	intro();
	liberer_intro();
	MEM_TRACE("intro liberee");
	if (!tabl16_montre)							// (1 Mo : le tableau reste a l'ecran pendant la lecture de la plaine)
		tos_rendre();							// ecran du bureau (palette noire), ecran du materiel libere
#else
	printf("Plaine (STE) : chargement...\r\n");
	if (!bSTE)
		return echec("STE requis");
#endif
	MEM_TRACE("fin de partie chargee");
#if ECRANS
	tas_taille = (long)Malloc(-1) - TAS_RESERVE;	// tas a marque : toute la memoire libre (moins une reserve pour le TOS)
	tas = (u8 *)Malloc(tas_taille);
	if (!tas)
		return echec("memoire insuffisante");
	tas_marque = tas_pos = 0;
	tas_limite = tas_taille;
#ifdef SOUTER_OVERLAY
	if (!ovl_etat_prendre())					// (1 Mo : l'etat du module des souterrains, sous la marque)
		return echec(OVL_FICHIER " : lecture impossible");
	tas_marque = tas_pos;
#endif
#endif
#ifdef MEM_TAS
	printf("BENCH tas : %ld octets\r\n", tas_taille);
#endif
	{
		const char *err = plaine_charger();
#if ECRANS
		if (err && tableau16_fin())				// (1 Mo : le tableau de l'intro, montre pendant la lecture)
			tos_rendre();
#endif
		if (err)
			return echec(err);
	}

#if !ECRANS
	printf("memoire libre : %ld octets\r\n", (long)Malloc(-1));
#elif defined(MEM_ATTENTE)
	// (tas : toute la memoire libre ; marge = ce qui reste quand la plaine est chargee ; les souterrains en prennent
	//  ~32 Ko de moins sous Hatari)
	printf("BENCH tas (jeu complet) : %ld octets, plaine %ld, marge %ld\r\n", (long)tas_taille, (long)tas_pos,
		(long)(tas_taille - tas_pos));
#endif
#ifdef MEM_ATTENTE
	Crawcin();									// (mesure de la memoire : le message reste a l'ecran)
#endif
	s32 camera = CAMERA;
	s16 dir = AUTOTEST == 2 ? -1 : 1;
	depart_plaine(CAMERA, CAMERA == 2 * PL_BASE_DEPART);
	direction = dir;
#if ECRANS
	titre_pret = charger_titre();				// (1 Mo : lu ici, sous le tableau de l'intro s'il est a l'ecran ; apres
	if (tableau16_fin())						// (1 Mo : le tableau de l'intro, montre pendant la lecture)
		tos_rendre();
#endif
	long __attribute__((unused)) bench_vbl = 0;
	static u32 etalon_vbl;
#if BENCH_TOUR
	static long tour_hist[8], tour_vbl;
	static s32 tour_lent_cam[256];				// (images de 4 VBL et plus : camera, duree)
	static s16 tour_lent_d[256], tour_lent_n;
#endif

	{
		machinestate.save();
		shift.configure();
		shift.save();
		machinestate.claim();
		AGT_InstallInputService();
		clavier_installer();						// (src/clavier.s, a la place de l'interruption d'AGT)

		shift.set_fieldmode(false);
		shift.init(STLow200);
		plaine_activer();
#if ECRANS
		titre_entrer();								// ecran de titre (musique 1)
#ifdef SANS_TITRE
		titre_sortir();								// (test : partie tout de suite)
#endif
#ifdef DEPART_FINALE
		{											// (test : depart dans la zone 10 : la plaine relue avec ses donnees)
			vbl_suite = 0;
			son_fin();
			finale = true;
			tas_pos = tas_marque;
#ifdef MEM_TAS
			tas_max = tas_pos;					// (mesure : la zone 10 seule)
#endif
			const char *err = plaine_charger();
			if (err)
				return echec(err);
			plaine_activer();
			finale_entree();
		}
#endif
		camera = cam;
#endif

#if BENCH
		liste_rythme = 1;
#endif
#if PROFIL
		prof_init();
#elif BENCH_PARTIE == 7
		prof_demarrer();
#endif
		// premiere image
		composer(0, camera);
		liste_active = (u8 *)listes[0];

		s16 b = 0;
		s16 vbl_prec = g_vbl;
		s16 image = 0;
#if BENCH
		s16 vbl_debut = g_vbl;
#endif
		for (;;)
		{
#if ECRANS
			if (key_states[1] && !en_titre)	// Echap en jeu : partie abandonnee, ecran de titre (et de la : le bureau)
				titre_entrer();
#else
			if (key_states[1])			// Echap
				break;
#endif
#if BENCH_TOUR
			// parcours de toute la plaine : duree de chaque image (en VBL, au plus 7)
			{
				static s16 v_prec = g_vbl;
				if (image > 0)
				{
					s16 d = (s16)(v_prec - g_vbl);
					tour_hist[d > 7 ? 7 : d]++;
					tour_vbl += d;
					if (d >= 4 && tour_lent_n < 256 && camera >= 2500)
					{
						tour_lent_cam[tour_lent_n] = camera;
						tour_lent_d[tour_lent_n++] = d;
					}
				}
				v_prec = g_vbl;
				if (camera >= BENCH_FIN || camera <= BENCH_DEBUT)
					break;
			}
#endif
#if BENCH
			if (image == BENCH)
			{
				bench_vbl = (s16)(vbl_debut - g_vbl);	// (g_vbl d'AGT decroit)
				break;
			}
			s16 ticks = 2;
#else
			// Quality : 25 img/s, une image toutes les 2 VBL au moins ; logique a 50 Hz
			// (g_vbl d'AGT decroit a chaque VBL)
			while ((s16)(vbl_prec - g_vbl) < 2) { }
			s16 ticks = (s16)(vbl_prec - g_vbl);
			vbl_prec = g_vbl;
			if (ticks > 4)
				ticks = 4;
#endif
#if FIGE
			ticks = 1;
			if (image >= FIGE)
			{
#if ETALON_PLAINE
				// mesure : part du processeur prise par les interruptions (VBL, liste, son), image figee
				volatile u32 *vbc = (volatile u32 *)0x462;
				u32 v = *vbc;
				while (*vbc == v) { }
				v = *vbc;
				boucle_etalon(1000000);			// 12 M cycles = 74.9 VBL sans interruption
				etalon_vbl = *vbc - v;
				break;
#endif
				continue;
			}
#endif
#if ECRANS
			bool quitter = false;
			if (niveau_demande)					// arbre, puits : les souterrains (niveau_souterrain)
			{
				s16 n = niveau_demande;
				niveau_demande = 0;
				if (!niveau_souterrain(n))
					titre_entrer();				// (Echap, fin de partie)
				plans_deja = false;
				structure_ver++;
				vbl_prec = g_vbl;
				continue;
			}
#endif
			cmd_image(ticks);
			for (s16 t = 0; t < ticks; t++)
			{
#if ECRANS
				if (en_titre)
				{
					s16 r = titre_tick(cmd_tick());
					if (r == 2)
					{
						quitter = true;
						break;
					}
					if (r == 1)					// ecran de chargement, puis la partie (musique 2 : depart_plaine)
					{
						if (partie_ecran())
							titre_sortir();
						else
							titre_entrer();		// (Echap)
					}
				}
				else
#endif
				{
				u8 j;						// commandes de ce tick
#if (AUTOTEST || BENCH) && !LISTE_DUMP
				if (cam >= 2 * ZONE4_FIN)	// demi-tour aux extremites du niveau (a droite : le chateau)
					dir = -1;
				if (cam < 32)
					dir = 1;
				j = dir > 0 ? J_DROITE : J_GAUCHE;
#if AUTOTEST == 3
				j = J_DROITE | (ticks_jeu % FEU_PERIODE < FEU_DUREE ? J_FEU : 0);	// combat : droite et coups de poing
#elif AUTOTEST == 4
				j = J_GAUCHE;				// gauche en permanence (fosse de l'extremite gauche)
#elif AUTOTEST == 7
				j = J_GAUCHE | (ticks_jeu % FEU_PERIODE < FEU_DUREE ? J_FEU : 0);	// gauche et coups de poing (images retournees)
#elif AUTOTEST == 8
				{							// comme 5, tourne a gauche : accroupi + poing, saut + pied, saut en avant
					u16 t = (u16)(ticks_jeu % 300);
					j = t < 4 ? J_GAUCHE : t < 70 ? J_BAS | (t >= 30 && t < 40 ? J_FEU : 0) : t >= 100 && t < 102 ? J_HAUT :
						t >= 104 && t < 108 ? J_FEU : t >= 170 && t < 172 ? J_HAUT | J_GAUCHE : t >= 172 && t < 200 ? J_GAUCHE :
						t >= 230 && t < 260 ? J_FEU : 0;
				}
#elif AUTOTEST == 6
				// droite jusqu'a la camera AUTOTEST_CIBLE, puis saut sur place toutes les 2 s (torche de la zone 4)
#ifdef AUTOTEST_GAUCHE							// (vers la gauche jusqu'a la camera cible : arrivee par la droite)
				j = cam > AUTOTEST_CIBLE ? J_GAUCHE : ticks_jeu % 100 < 2 ? J_HAUT : 0;
#else
				j = cam < AUTOTEST_CIBLE ? J_DROITE : ticks_jeu % 100 < 2 ? J_HAUT : 0;
#endif
#elif AUTOTEST == 5
				{							// actions : accroupi + poing accroupi, saut + coup de pied, saut en avant
					u16 t = (u16)(ticks_jeu % 300);
					j = t < 70 ? J_BAS | (t >= 30 && t < 40 ? J_FEU : 0) : t >= 100 && t < 102 ? J_HAUT :
						t >= 104 && t < 108 ? J_FEU : t >= 170 && t < 172 ? J_HAUT | J_DROITE : t >= 172 && t < 200 ? J_DROITE :
						t >= 230 && t < 260 ? J_FEU : 0;
				}
#endif
#ifdef AUTOTEST_SAUT
				if (ticks_jeu % AUTOTEST_SAUT < 2)	// (mesure : un saut toutes les AUTOTEST_SAUT ticks, en marchant)
					j |= J_HAUT;
#endif
#else
				j = cmd_tick();
#ifdef MARCHE_AUTO
				j = J_DROITE;					// (test : marche a droite en continu, ennemis compris)
#endif
#endif
#ifdef MORT_AUTO
				if (ticks_jeu == MORT_AUTO)		// (test : coup recu au tick MORT_AUTO de la partie)
					frapper_heros();
#endif
				logique(j);
				if (niveau_demande)			// entree prise : une derniere image (sub_327f8), puis le niveau (en
				{							//  haut de la boucle)
#if !ECRANS
					niveau_demande = entree_t = heros_img = 0;	// (sans les ecrans : on reste dans la plaine)
#endif
					break;
				}
#if ECRANS
				if (fin_partie)				// fin de la mort : ecran de fin, puis l'ecran de titre ; boss de la zone 10
				{							//  abattu : l'ecran "Congratulations" (fin_partie = 2)
					if (fin_partie == 2)
						ecran_felicitations();
					else
						ecran_fin();
					titre_entrer();
					break;
				}
#else
				if (fin_partie)				// fin de la mort : nouvelle partie (pas encore d'ecran de fin)
					depart_plaine(CAMERA, CAMERA == 2 * PL_BASE_DEPART);
#endif
				}
#if SON
				if (musique >= 0)			// changement de zone, nouvelle partie
				{
					son_musique(musique);
					musique = -1;
				}
#endif
			}
#if ECRANS
			if (quitter)
				break;
#endif
			camera = cam;
			objets_zone_suivre();				// (1 Mo : images des creatures et ennemis de la zone)
			// tampon ni affiche ni en attente (triple tampon : une image en retard n'empeche pas de commencer la
			// suivante ; jamais de dessin dans le tampon affiche : pas de dechirement)
			b = tampon_libre(b);
#ifdef TITRE_CHARGE
			if (en_titre)						// (mesure : TITRE_CHARGE cycles de plus par image : boucle_etalon,
				boucle_etalon(TITRE_CHARGE / 12);	//  12 cycles par tour)
#endif
			composer(b, camera);
			montrer(b);
			image++;
#if PROFIL
			{
				static u32 t0;
				u32 t = prof_temps();
				if (image > 1)
				{
					prof[7] += t - t0;
					prof_images++;
				}
				t0 = t;
			}
#endif
		}

		*(volatile u32 *)0xa0 = 0;
		vbl_suite = 0;
#if SON
		son_fin();
#endif
		liste_arret();
		shift.restore();
		AGT_RemoveInputService();
		machinestate.restore();
	}
#if ECRANS
	bureau_rendre();								// resolution et palette du bureau (notees avant AGT)
#ifdef TITRE_ENTREES
	printf("BENCH entrees du titre :");
	for (s16 y = 1; y < H; y++)
		if (mode_l[y] != mode_l[y - 1] || (mode_l[y] == LIGNE_B && bande_debut[y]) || pal_z[y] >= 0)
			printf(" %d%s", y, pal_z[y] >= 0 ? "p" : "");
	printf("\r\n");
#endif
#ifdef TITRE_MESURE
	printf("BENCH ecran de titre : images par duree a l'ecran (0-7 VBL) :");
	for (s16 k = 0; k < 8; k++)
		printf(" %ld", (long)liste_hist[k]);
	printf("\r\n");
#endif
#endif

#if LISTE_DUMP
	printf("BENCH entrees (ligne:cible) ruban0 %04x ruban1 %04x fond0 %04x :", (u16)(u32)ruban[0], (u16)(u32)ruban[1],
		(u16)(u32)fond0);
	for (s16 i = 0; i < dump_n && i < 30; i++)
		printf(" %d:%04x:%d:%04x", dump_y[i], dump_cible[i], (s16)dump_reste[i], dump_lu[i]);
	printf("\r\n");
#endif
#if PROFIL
	printf("BENCH profil (SON %d, %ld images, VBL par image, interruptions comprises) ; entrees de liste par image : %ld.%ld ; plans : %ld ; essai %ld tics\r\n",
		SON, (long)prof_images, (long)(prof_entrees * 10 / prof_images / 10), (long)(prof_entrees * 10 / prof_images % 10), (long)prof_appels, (long)prof_essai);
	printf("BENCH essais (10 appels, cycles par appel) : retoucher_lignes %ld, preparer_plans %ld\r\n",
		(long)(prof_essai * 651 / 10), (long)(prof_essai2 * 651 / 10));
	for (s16 k = 0; k < NPROF; k++)
	{
		long c = (long)(prof[k] * 651 / prof_images * 100 / 160256);	// centiemes de VBL
		long c2 = prof_nav ? (long)(prof_av[k] * 651 / prof_nav * 100 / 160256) : 0;	// images ou la fenetre avance
		printf("BENCH   %-15s %ld.%02ld   (fenetre qui avance : %ld.%02ld)\r\n", prof_nom[k], c / 100, c % 100, c2 / 100,
			c2 % 100);
	}
	printf("BENCH   (%ld images ou la fenetre avance)\r\n", (long)prof_nav);
#endif
#ifdef RETOURNE_VERIF
	printf("BENCH retourne : %ld lignes de masque, %ld mots differents de la version C, %ld dessins avec une variante pas faite\r\n",
		(long)retourne_essais, (long)retourne_erreurs, (long)retourne_zones);
#endif
#if ETALON_PLAINE
	printf("BENCH etalon %ld VBL (74.9 sans interruption) : interruptions %ld %%\r\n", (long)etalon_vbl,
		(long)((etalon_vbl * 1000 - 74900) / etalon_vbl / 10));
#endif
#if BENCH_TOUR
	{
		long n = 0;
		for (s16 k = 0; k < 8; k++)
			n += tour_hist[k];
		printf("BENCH tour (%ld images) : moyenne %ld.%02ld VBL ; images de 0-7 VBL :", n, tour_vbl / n,
			tour_vbl * 100 / n % 100);
		for (s16 k = 0; k < 8; k++)
			printf(" %ld", tour_hist[k]);
		printf("\r\n");
		printf("BENCH images lentes (camera:VBL) :");
		for (s16 k = 0; k < tour_lent_n; k++)
			printf(" %ld:%d", (long)tour_lent_cam[k], tour_lent_d[k]);
		printf("\r\n");
		printf("BENCH affichage : images par duree a l'ecran (0-7 VBL) :");
		for (s16 k = 0; k < 8; k++)
			printf(" %ld", (long)liste_hist[k]);
		printf("\r\n");
	}
#elif BENCH
#if BENCH_PARTIE == 7
	printf("BENCH passe du heros (%d mots) : 1 ligne %ld cycles, 40 lignes %ld cycles\r\n", essai_passe.mots,
		(long)(essai_n[0] * 651 / 200), (long)(essai_n[1] * 651 / 200));
	printf("BENCH dont copies %ld, objet_passe %ld cycles (lignes %ld)\r\n", (long)(essai_t[2] * 651 / (20L * BENCH)),
		(long)(essai_t[3] * 651 / (20L * BENCH)), (long)(essai_t[4] / (20L * BENCH)));
	printf("BENCH objets : effacer %ld, dessiner %ld cycles ; passes %d, sauve %ld octets\r\n",
		(long)(essai_t[0] * 651 / (20L * BENCH)), (long)(essai_t[1] * 651 / (20L * BENCH)), nb_traces[0],
		(long)(d_sauve - sauve_pool[d_b]));
#endif
	long c100 = bench_vbl * 100 / BENCH;
	printf("BENCH camera %ld : %ld.%02ld VBL par image (%d images)\r\n", (long)CAMERA, c100 / 100, c100 % 100, BENCH);
#endif
	return 0;
}

entitydef_t entity_dictionary[] =
{
};
