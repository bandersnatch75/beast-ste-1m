//======================================================================================================================
//	Logique de l'arbre-maison (zone 1), portee de beast-falcon (src/arbre.i, src/souterrain.i ; voir aussi
//	docs/analysis.md de beast-falcon, "The tree house") : marche contre les murs, demi-tour, saut, echelles
//	(approche, montee, descente, fin de montee automatique, sortie), chute, points de passage (couleurs des bandes).
//	Coups du heros, accroupi, coup recu, mort, coeur du compteur : ceux de la plaine (src/jeu.inl), dans l'ordre de
//	l'arbre de beast-falcon. Creatures (cle, potion), systeme B, chenilles, guerriers, gouttes, boule du griffon (objet 1,
//	projectiles), tuiles animees, teleporteur.
//	Pas encore : passages de zone, musique, priorite du heros (derriere le premier plan), sortie a gauche et fin de
//	partie (ici : retour au depart).
//	Un tick de 50 Hz par appel (arbre_tick), valeurs de l'original telles quelles.
//	Inclus par souter.cpp (carte, tables) ; commandes : J_* (bits du joystick).
//======================================================================================================================

enum { J_HAUT = 1, J_BAS = 2, J_GAUCHE = 4, J_DROITE = 8, J_FEU = 128 };

// images du heros (rangs dans IMG : make_souter.py HEROS_IMAGES, ceux de la plaine) ; retournees : + SO_HEROS_RET
enum { H_DEBOUT = 0, H_COURSE = 6, H_SAUT = 7, H_TROIS_QUARTS = 8, H_FACE = 9, H_MORT = 10, H_POING_A = 14, H_POING_B = 15,
	H_POING = 16, H_BAS_A = 17, H_BAS = 18, H_PBAS_A = 19, H_PBAS_B = 20, H_PBAS = 21, H_PIED_A = 22, H_PIED = 23,
	H_ECHELLE = 24 };

static const s16 ARBRE_X0 = 0x1f4 - 468;		// a_x au depart (etat maison3) : x carte du pixel 0 de l'original
static const s16 ARBRE_BASE0 = 0x60e - ARBRE_X0 / 2;
static const s16 ANIM_TICKS = 5, ECHELLE_TICKS = 4;
static const s16 ENERGIE_MAX = 20, ENERGIE_MORT = 8, MORT_TICKS = 5, INVULN_TICKS = 80, FLASH_TICKS = 5;
static const s16 FLASH_COUL = 14;				// silhouette du heros touche : place 14, blanche pendant le flash (la 2e
												//  couleur de la creature l'est aussi : accepte par le proprietaire, essai
												//  d'un flash 767 sans changer la palette le 2026-10-16)
// tuiles relatives au pointeur de carte (colonne (a_x + 15) / 32, rangee s_rang)
static const s16 T_DROITE = 5 * SO_RANGEES + 5, T_GAUCHE = 4 * SO_RANGEES + 5, T_HAUT = 4 * SO_RANGEES + 5,
	T_BAS = 4 * SO_RANGEES + 6, T_BAS2 = 4 * SO_RANGEES + 7;

static const u16 *apal;							// [jeu 6][7] couleurs 1-7 des bandes (SOUTER.BIN, APAL)
static const s8 *saut_table;					// (SAUT)

static s32 a_ticks;								// ticks depuis l'entree (scripts de test)
static s16 energie_bonus = DIFFICULTE == 2 ? 30 : DIFFICULTE == 1 ? 10 : 0;	// (difficulte : souter.cpp ; le jeu complet la
																				//  donne a l'entree)
static s16 a_x, s_rang, s_sous, direction, heros_y, anim_cpt, energie = ENERGIE_MAX;
static s16 demi_tour, saut, montee, saut_avant, pied, pied_pas;
static s16 poing, poing_bas, poing_pas, poing_tests, accroupi, acc_pas;
static s16 invuln, flash, mort, cri_mort, heros_ligne0, heros_haut = SO_HEROS_H, coeur_cpt = 1, coeur_img;
static bool fin_partie;
static const u8 *mort_table;
// creatures (voir plus bas)
static s16 m_actif, m_retard, m_idx, m_cpt, m_x, m_y, m_y0, m_img, m_h, m_mort, m_chute, m_arret;
static s16 m_prio;								// derriere le premier plan ($37b46/$37b48 = $23) : bit 0 lignes 0-149, bit 1 en bas
static u8 m_cpts[8];
static const u8 *m_fiche, *m_table;
static s16 cle, potion;							// objets pris ($382d8, $382dc)
static s16 cle2, potion3, objet3;				// souterrain du puits : 2e cle, potion et objet de la zone 3 ($382d9, $382dd,
												//  $382de)
static s16 porte_basse;							// porte du bas ouverte ($382da)
static s16 barriere_ouverte;					// gardien de la zone 3 tue : barriere effacee ($382ee)
static s16 a_puits;								// dans le puits (zone 3, colonne 81, x fixe : puits_tick)
static s16 a_chateau;							// au chateau (zones 5-7, CHATEAU.BIN : src/chateau.inl ; $382e4 = 2)
static s16 lumiere;								// torche prise dans la plaine ($382db) : sans, l'obscurite au chateau
static s16 a_porte;								// porte du chateau prise : ticks restants ($37c80)
static s16 hydre_morte, ch_objet_servi;			// (chateau : hydre tuee, $382f6 ; objet de la zone 6 utilise, $382f3)
static s16 ch_obj6, hydre_coups;				// (chateau : objet de la zone 6 pris, $382f2 ; coups sur l'hydre, $382f7)
static bool ch_noir;							// chateau sans la torche : fond dessine en noir (souter.cpp)
static s16 a_blanc;								// jeu de couleurs blanc de l'eclair (APAL : A_BLANC, au chateau CH_BLANC)
static s16 a_musique = 1;						// morceau en cours ($382ae) : 1 l'arbre, 2, 3, 4 le puits
static void musique(s16 n)
{
	a_musique = n;
#if SON
	prep_suivre(n);
	son_musique(n);
#endif
}
static s16 eb0_etape;							// (systeme B : pas encore ; evt_63a)
static s16 coup_k, coup_zone;
static s16 m_rang;
static bool m_noir;								// (chateau sans la torche : creature noire, pas dessinee)
static void chateau_arme_prise();
static void chateau_obj6_prise();
								// rang de la fiche de la creature active (ses couleurs : places 8 et 14)
static s16 a_ycam;								// ligne du haut de la fenetre au tick precedent (les creatures suivent)
						// (SOUTER.BIN, MORT : image, premiere ligne, hauteur, dy)
static s16 a_echelle, a_approche, a_pas, a_monte, a_descend, a_quitte, p_cpt, p_img, p_sens;
static s16 a_chute, a_chute_pas, a_chute_lignes, a_cible, a_trou, a_atterri;
static s16 s_fond_p;							// colonne du fond au pixel 0 de la fenetre de l'original
static s16 a_bandes[3];							// jeu de couleurs de chaque bande
static bool a_sortie;

static const s16 demi_tour_images[] = { H_TROIS_QUARTS, H_FACE, H_FACE, H_TROIS_QUARTS, 0 };
enum { POING_SORTIE = 1, POING_TENDU = 2, POING_RETOUR = 3, POING_NB_TESTS = 3, POING_RETOUR_TICKS = 3 };
enum { ACC_DESCEND = 1, ACC_BAS = 2, ACC_RELEVE = 3 };
static const s16 poing_sortie[] = { 0, H_POING_A, H_POING };							// $2d834
static const s16 poing_retour[] = { H_POING_B, H_POING_A };								// $2d870
static const s16 poing_sortie_bas[] = { H_BAS, H_PBAS_A, H_PBAS };						// $2d844
static const s16 poing_retour_bas[] = { H_PBAS_B, H_PBAS_A };							// $2d87c
static const s16 acc_descente[] = { 0, H_BAS_A, H_BAS };									// $2e320
static const s16 acc_releve[] = { H_BAS_A, 0 };											// $2e330
enum { PIED_TEST = -1, PIED_FIN = -2 };
static const s16 pied_etapes[] = { H_PIED_A, PIED_TEST, H_PIED, H_PIED_A, H_SAUT, PIED_FIN };	// $2d854
static const s8 fosse_marche[] = { 1,0,1,0,1,0,1,1,1,1,1,1,2,2,2,2,3,3,3,3,4,4,4,4,5,	// $2c7fa
								   5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5 };	// $2c813 (apres un saut)

// Points de passage (table $366f2) : base, rangee, couleurs des bandes 0-2 en regardant a gauche, puis a droite
// (-1 : inchangee ; le 4e octet de l'original, priorite du heros, n'est pas encore pris)
// jeux de couleurs (APAL, rangs des constantes A_* de beast-falcon) : zone 1 V S C R D E ; zone 2 Z ($5af9e), Z2E
// (entree $3beba), Z2R, Z2B, puis ceux des points de passage ; zone 3 ; eclair (blanc), apres la mort du gardien
enum { A_V, A_S, A_C, A_R, A_D, A_E, A_Z, A_Z2E, A_Z2R, A_Z2B, A_Z2_00, A_Z2_C8, A_Z2_D6, A_Z2_46, A_Z2_1C, A_Z2_F2,
	A_Z2_54, A_Z2_2A, A_Z2_38, A_Z3_BA, A_Z3_C8, A_Z3_D6, A_Z3_E4, A_Z3_90, A_Z3_F2, A_PUITS, A_BLANC, A_GARDE,
	A_K = -1 };
// 4e octet : priorite du heros (A_DEVANT, A_DERRIERE : pas encore rendue) ou limite des bandes 0 et 1 (lignes 75, 30)
enum { A_DEVANT = 1, A_DERRIERE, A_LIM75, A_LIM30 };
// av : changement avance de 32 px (16 unites de base) dans le sens de la marche (1 : vers la droite, -1 : vers la
// gauche) : le STE montre 16 px de plus de chaque cote que l'original ; une echelle dans cette marge y paraissait dans
// les couleurs d'avant le point (choix du proprietaire, 2026-10-14 ; ecart avec l'original et beast-falcon)
struct point_t { s16 base, rang; s8 g[4], d[4]; s8 av; };
static const point_t arbre_table[] = {			// zone 1 (table $366f2)
	{ 0x649, 0, { A_V, A_V, A_V, 0 }, { A_S, A_S, A_S, A_DEVANT } },
	{ 0x650, 0xd, { A_S, A_S, A_S, A_DEVANT }, { A_K, A_C, A_K, 0 } },
	{ 0x744, 0xd, { A_K, A_C, A_K, 0 }, { A_S, A_S, A_S, A_DEVANT } },
	{ 0x6a7, 0x1e, { A_S, A_K, A_K, 0 }, { A_R, A_K, A_K, 0 } },
	{ 0x805, 0x1e, { A_R, A_D, A_K, 0 }, { A_S, A_S, A_S, A_DEVANT } },
	{ 0x648, 0x1e, { A_S, A_S, A_S, A_DEVANT }, { A_K, A_D, A_K, A_DERRIERE } },
	{ 0x69e, 0x1e, { A_K, A_D, A_K, A_DERRIERE }, { A_K, A_D, A_K, A_DERRIERE } },
	{ 0x7d6, 0x26, { A_K, A_D, A_K, A_DERRIERE }, { A_S, A_S, A_S, A_DEVANT } },
	{ 0x706, 0x26, { A_E, A_E, A_K, A_DERRIERE }, { A_S, A_D, A_K, A_DERRIERE } },
	{ 0x814, 0x2e, { A_K, A_D, A_K, A_DERRIERE }, { A_S, A_S, A_S, A_DEVANT } },
	{ 0x65a, 0x2e, { A_S, A_S, A_S, A_DEVANT }, { A_K, A_D, A_K, 0 } },
	{ -1, 0, { 0 }, { 0 } } };
static const point_t arbre_table2[] = {			// zone 2 (table $36776, routines $3733e-$374a6)
	{ 0x1ece, 0, { A_Z2_00, A_Z2_00, A_K, 0 }, { A_Z, A_Z, A_Z, 0 } },
	{ 0x1c5f, 0xc, { A_K, A_K, A_Z2_D6, 0 }, { A_K, A_K, A_Z2_C8, 0 } },
	{ 0x1cfe, 0xc, { A_K, A_K, A_Z2_C8, 0 }, { A_K, A_K, A_Z2R, 0 } },
	{ 0x1f26, 0xc, { A_K, A_Z2B, A_K, 0 }, { A_Z, A_Z, A_Z, 0 }, 1 },
	{ 0x1e0e, 6, { A_K, A_Z2_46, A_K, 0 }, { A_K, A_Z2B, A_K, 0 } },
	{ 0x1ee6, 6, { A_K, A_Z2B, A_K, 0 }, { A_Z, A_Z, A_Z, 0 }, 1 },
	{ 0x1fe6, 0x14, { A_Z2_F2, A_Z2_1C, A_K, 0 }, { A_Z, A_Z, A_Z, 0 }, 1 },
	{ 0x1d80, 0x14, { A_Z2_54, A_Z2_54, A_K, 0 }, { A_Z2_F2, A_Z2_1C, A_K, 0 } },
	{ 0x1c4d, 0x14, { A_Z, A_Z, A_Z, 0 }, { A_Z2_54, A_Z2_54, A_K, 0 } },
	{ 0x1cc4, 0, { A_Z2_2A, A_Z2_2A, A_K, 0 }, { A_Z2_00, A_Z2_00, A_K, 0 } },
	{ 0x1c9e, 0x1c, { A_Z, A_Z, A_Z, 0 }, { A_Z2_38, A_Z2_38, A_K, 0 } },
	{ 0x1f9d, 0x1c, { A_Z2_38, A_Z2_38, A_K, 0 }, { A_Z, A_Z, A_Z, 0 }, 1 },
	{ -1, 0, { 0 }, { 0 } } };
static const point_t arbre_table3[] = {			// zone 3 (loc_367be, routines $374bc-$375d4)
	{ 0x1f4e, 0x24, { A_Z3_BA, A_Z3_BA, A_K, 0 }, { A_Z, A_Z, A_Z, 0 } },
	{ 0x1def, 0x24, { A_Z, A_Z, A_Z, 0 }, { A_Z3_BA, A_Z3_BA, A_K, 0 } },
	{ 0x1c46, 0x33, { A_Z, A_Z, A_Z, 0 }, { A_Z3_C8, A_Z3_D6, A_K, 0 }, -1 },
	{ 0x1d96, 0x33, { A_Z3_C8, A_Z3_D6, A_K, 0 }, { A_Z, A_Z, A_Z, 0 }, 1 },
	{ 0x1e4f, 0x33, { A_Z, A_Z, A_Z, 0 }, { A_Z3_E4, A_Z3_E4, A_K, 0 } },
	{ 0x1fd1, 0x33, { A_Z3_E4, A_Z3_E4, A_K, 0 }, { A_Z3_90, A_Z3_90, A_K, 0 } },
	{ 0x2097, 0x33, { A_Z, A_Z, A_Z, 0 }, { A_Z, A_Z, A_Z, 0 } },
	{ 0x1c4f, 0x24, { A_Z, A_Z, A_Z, A_LIM75 }, { A_Z3_C8, A_Z3_F2, A_K, A_LIM30 } },
	{ -1, 0, { 0 }, { 0 } } };

// Zones (beast-falcon arbre_zone1-3) : 1 l'arbre ; 2 et 3 le souterrain du puits (sa carte et ses tuiles : jeu 1 du
// rendu, colonnes de l'arbre - 38, base + $1388, camera + 10000 ; la zone 3 garde la carte et la camera de la zone 2)
static s16 a_coldec, a_basedec, a_totem, heros_derriere;
static const s16 ARBRE_Z2_COLS = 38, ARBRE_Z2_BASE = 0x1388, ARBRE_Z2_CAM = 10000;
// chateau (src/chateau.inl) : rangee de la carte = $382e2 - CH_R ; a_x au depart (colonne 36 du pointeur $45664) ;
// base = a_x / 2 + CHATEAU_BASE0 ; camera = 2 x base
static const s16 CH_R = 24, CHATEAU_X0 = 36 * 32, CHATEAU_BASE0 = 0x2000 - CHATEAU_X0 / 2;

static inline s16 arbre_base() { return (a_x >> 1) + ARBRE_BASE0 + a_basedec; }

static u8 arbre_tuile(s16 off)					// tuile relative au pointeur de carte
{
	s16 c = ((a_x + 15) >> 5) - a_coldec;
	s32 i = (s32)c * SO_RANGEES + s_rang + off;		// (bornee a la carte et a ses bordures : hors de la carte, l'original
	if (i < -SO_COLS_G * SO_RANGEES)			//  lit d'autres donnees)
		i = -SO_COLS_G * SO_RANGEES;
	if (i >= (s32)(so_cols + SO_COLS_D) * SO_RANGEES)
		i = (s32)(so_cols + SO_COLS_D) * SO_RANGEES - 1;
	return carte[i];
}

static inline bool echelle_tuile(u8 t) { return t >= 0xa9 && t <= 0xaf; }
static s16 a_zone = 1;							// (zones : plus loin)
static inline bool sol_tuile(u8 t) { return t >= 0xa4 && (t <= 0xa9 || (t == 0xaa && a_zone == 1)); }	// (zone 1 : $aa)
static inline bool tuile_vide(u8 t) { return t == 0 || (a_zone == 1 && t >= 0x32 && t <= 0x35); }	// (zone 1 : trous)

static u16 alea;								// (graine de beast-falcon : 0 au depart)
// Tuiles animees (dessin des colonnes $2acd2, sub_3604a, sub_360a0 ; beast-falcon arbre_tuiles_anim), a chaque tick :
// la tuile $58 (flammes) montre les tuiles $58, $59, $5a, 8 ticks chacune ; en zone 1, la tuile $4f, au hasard, $4d,
// $4e, $4f ou $4e (table $36104) toutes les 6 ticks. L'original anime chaque tuile entree a l'ecran (5 emplacements
// $37ba8, chacun avec son compteur ; $4f : l'emplacement 0 seulement) ; ici, comme beast-falcon, toutes en meme temps.
// Le rendu (souter.cpp, tuiles_animees) change la carte et redessine les exemplaires visibles.
static s16 t4f_cpt = 1, t58_cpt = 1, t58_img;
static u8 t4f_img = 0x4f;
static u16 hasard()								// octet pseudo-aleatoire (beast-falcon hasard)
{
	alea = (u16)(alea * 25173u + 13849u);
	return alea >> 8;
}

static void tuiles_anim()
{
	if (!--t58_cpt)
	{
		t58_cpt = 8;
		if (++t58_img == 3)
			t58_img = 0;
	}
	if (a_zone == 1 && !--t4f_cpt)				// (zone 1)
	{
		t4f_cpt = 6;
		static const u8 t4f[] = { 0x4d, 0x4e, 0x4f, 0x4e };
		t4f_img = t4f[hasard() & 3];
	}
}

static u8 tuile_animee(u8 t)					// tuile montree a la place de t (s_remap de beast-falcon)
{
	return t == 0x58 ? (u8)(0x58 + t58_img) : t == 0x4f ? t4f_img : t;
}

static void eb_vider();							// (systeme B : plus loin)
static bool chenille_bloque();					// (chenilles : plus loin)
static void chenilles_vider();
static bool guerrier_bloque(s16 sens);
static void guerriers_vider();
static void gouttes_vider();
static void statue_poser(bool poser);			// (zones : plus loin)
// monstre de la zone 2 (sub_3095c ; beast-falcon arbre_monstre) : x en unites de camera ($37e72), 0 = aucun
static s16 mon_x, mon_coups, mon_idx, mon_cpt, mon_v, mon_vis, mon_d;
static s16 a_eclair;							// eclair du premier plan ($37e8c)
static bool eclair_blanc;						// (bandes 0 et 1 en blanc : rendu)
// explosion (monstre de la zone 2, gardien de la zone 3) : jeu arrete g_expl ticks ; coin g_x, g_y (unites du systeme
// B), eclats (x, y, sens) ; deuxieme table (la statue) si g_n2 >= 0
static s16 g_expl, g_x, g_y, g_x2, g_y2, g_n, g_n2;
static const s16 *g_eclats, *g_eclats2;
static void (*g_fin)();
static const s16 MON2_DEPART = 0x2f54, MON2_X = 145, MON2_COUPS = 0x13;
static const s16 GARDIEN_ECLAIR = 4, GARDIEN_EXPL = 30, EXPL_NB = 7;
static s16 levier;								// levier de la zone 2 baisse ($382df)
static s16 gardien_coups;						// coups recus par le gardien de la zone 3
static u8 barriere_orig[4];						// (tuiles de la barriere avant leur effacement : remises a la partie suivante)
static bool barriere_effacee;
static void barriere_carte();
static s16 monstre2_coup(s16 p);
static bool levier_coup();
static void arbre_zone1();
static void arbre_zone2();
static void arbre_zone3();
static s16 b_etat, p_actif, arme, boule_brisee, arme_img, arme_cpt;
static s16 t_phase, t_cpt, t_bord;				// teleporteur : phase (0, 1 fermeture, 2 ouverture) ; lignes cachees
static s16 p_droite, p_x, p_y, pj_cpt, pj_img;	// projectile de l'objet 1 (plus loin)

static void index_construire();
static void puits_mode();
static void musique(s16 n);
static void arbre_fin();						// (sortie, fin de partie : plus loin)
static void chateau_entree();					// (src/chateau.inl)
static void chateau_out();
static void jet_entree();
static bool chateau_mur();
static bool obstacle_bloque(s16 d);
static bool obstacle_poing(s16 camera, s16 d3, s16 d4, s16 d5);
static void ea_vider();
static void ea_detruits_raz();
static bool chateau_feu(u8 j);
static void chateau_usage();
static void chateau_tirs();
static void tirs_vider();
static void hydre_logique();
static void chateau_eclair();
static void obstacles_logique();

// nouvelle partie : l'etat des souterrains qui survit aux allers et retours (beast-falcon : remis a une nouvelle partie,
// beast.s) : objets pris, levier, boule brisee, objet en main, gardien, barriere ; energie au maximum
static void arbre_partie()
{
	energie = ENERGIE_MAX + energie_bonus;
	cle = potion = eb0_etape = 0;
	cle2 = potion3 = objet3 = porte_basse = 0;
#ifdef ARBRE_LEVIER								// (test : levier de la zone 2 baisse)
	levier = 1;
#else
	levier = 0;
#endif
	gardien_coups = barriere_ouverte = 0;
	hydre_morte = ch_objet_servi = ch_obj6 = hydre_coups = 0;	// (chateau)
	ea_detruits_raz();							// obstacles intacts (chateau, tonneau de la zone 2)
#ifdef ARBRE_ARME1								// (test : objet 1 en main, celui de la boule du griffon)
	arme = boule_brisee = 1;
#else
	arme = boule_brisee = 0;
#endif
#ifdef ARBRE_ARME								// (test : objet de la zone 3 en main, pour le gardien)
	objet3 = 1;
	arme = 2;
#endif
#ifdef ARBRE_CLE2								// (test : 2e cle prise, gardien tue, pour la porte du bas)
	cle2 = barriere_ouverte = 1;
#endif
}

// entree dans les souterrains (beast-falcon souterrain_niveau) : par la porte de l'arbre (en haut a gauche) ou par le
// puits (en haut de son echelle) ; l'etat du niveau (ennemis, creatures, statue, monstre...) repart de zero
enum { ENTREE_ARBRE, ENTREE_PUITS, ENTREE_CHATEAU, ENTREE_JETPACK };
static void arbre_depart(s16 entree = ENTREE_ARBRE)
{
	a_chateau = entree == ENTREE_CHATEAU || entree == ENTREE_JETPACK;
	index_construire();
	ea_vider();
	tirs_vider();
#ifdef ARBRE_X										// (test : -DARBRE_X=n -DARBRE_RANG=r : depart ailleurs, comme beast-falcon)
	a_x = ARBRE_X;
#else
	a_x = ARBRE_X0;
#endif
	s_sous = 0;
#ifdef ARBRE_RANG
	s_rang = ARBRE_RANG;
#else
	s_rang = 0;
#endif
	direction = 1;
	heros_y = SO_HEROS_Y;
	heros_img = H_DEBOUT;
	anim_cpt = 1;
	demi_tour = saut = montee = saut_avant = 0;
	a_echelle = a_approche = a_pas = a_monte = a_descend = a_quitte = 0;
	a_chute = a_trou = a_atterri = 0;
	if (entree != ENTREE_JETPACK)				// (jetpack : le fond continue celui du chateau, etats z8_4-6)
		s_fond_p = 0;
	a_bandes[0] = a_bandes[1] = a_bandes[2] = A_V;	// couleurs de l'entree ($4238a partout)
	BANDES_Y[0] = Y_DECOR + 75;
	heros_derriere = 0;
	if (entree != ENTREE_CHATEAU && (a_totem || barriere_effacee))	// (partie precedente : la statue et la barriere remises dans la carte du puits)
	{
		zone_tuiles(1);
		if (a_totem)
			statue_poser(false);
		if (barriere_effacee)
			for (s16 k = 0; k < 4; k++)
				carte_ecrire(81 * SO_RANGEES + 53 + k, barriere_orig[k]);
		barriere_effacee = false;
	}
	a_totem = 0;
	arbre_zone1();
#ifdef ARBRE_ZONE								// (test : -DARBRE_ZONE=2 ou 3, ARBRE_X en coordonnees de l'arbre)
	if (ARBRE_ZONE == 2)
		arbre_zone2();
	else
		arbre_zone3();
	a_totem = 1;
	a_bandes[0] = a_bandes[1] = a_bandes[2] = A_Z;	// couleurs $5af9e partout (sub_37178)
#endif
	a_sortie = false;
	a_ticks = 0;
	pied = poing = poing_tests = accroupi = 0;
	invuln = flash = mort = cri_mort = heros_ligne0 = 0;
	heros_haut = SO_HEROS_H;
	fin_partie = false;
	m_actif = 0;
	eb_vider();
	chenilles_vider();
	guerriers_vider();
	gouttes_vider();
	b_etat = p_actif = t_phase = t_bord = a_puits = 0;
	a_musique = 1;								// (musique du souterrain, morceau 1 : demandee par l'appelant)
	mon_x = mon_coups = mon_vis = a_eclair = g_expl = 0;
	eclair_blanc = false;
	arme_img = 0;
	arme_cpt = 1;
	alea = 0;
	t4f_cpt = t58_cpt = 1;
	t58_img = 0;
	t4f_img = 0x4f;
	if (entree == ENTREE_PUITS)					// par le puits : en haut de l'echelle (beast-falcon puits_haut)
	{
		s_rang = 0;
		puits_mode();
		musique(4);
	}
	a_porte = 0;
	ch_noir = false;
	a_blanc = A_BLANC;
	if (entree == ENTREE_CHATEAU)				// chateau (CHATEAU.BIN) : son arrivee (src/chateau.inl), panneau "OUT"
	{											//  ($40224, sub_29e22)
		a_blanc = 16;							// (CH_BLANC)
		chateau_entree();
		chateau_out();
	}
	else if (entree == ENTREE_JETPACK)			// jetpack (JETPACK.BIN) : zone 8, fondu d'arrivee (src/jetpack.inl)
	{
		a_blanc = 16;
		jet_entree();
	}
	if (!a_chateau && barriere_ouverte && a_zone >= 2)	// gardien deja tue : barriere effacee (carte relue)
		barriere_carte();
	a_ycam = 25 * s_rang + s_sous;
}

// --- coups et coup recu : comme la plaine (src/jeu.inl) ; les coups ne touchent encore rien ------------------------
static void bruit(u16 code)						// bruitage (lecteur original : src/son.s)
{
#if SON
	son_bruitage(code);
#else
	(void)code;
#endif
}



static void frapper_heros()						// coup recu (sub_2ca1e)
{
	if (invuln)
		return;
	bruit(a_chateau && a_zone >= 8 ? 0x180 + (a_ticks & 1) : 0x383);	// (zones 8-9 : $180 / $181, sub_2ca1e)
	invuln = INVULN_TICKS;
	flash = FLASH_TICKS;
	energie--;
}

// --- creatures (sub_29c68, loc_35412) : comme la plaine (src/jeu.inl), avec les branches des souterrains de
// beast-falcon (src/beast.s) : apparition seulement au bord d'une rangee (s_sous = 0), sous-zone = rangee, cle et
// potions prises : plus d'apparition ; y qui suit le defilement vertical (arbre_tick, fin)
static const u8 *ob_crea;						// (SOUTER.BIN, CREA : make_souter.py creatures_bloc)
static const int CF_TAILLE = 24, CR_ETAPE = 20;	// (fiche : make_souter.py creatures_bloc)
static const s16 M_VSTART = 44;					// y de l'original (VSTART) de la ligne 0 de la fenetre
static const s8 m_chute8[] = { -5,-4,-3,-3,-2,-2,-2,-1,-1,-1,0,0,1,1,1,2,2,2,3,3,4,5,6 };	// $29c24

static inline s16 aw(const u8 *p) { return *(const s16 *)p; }
static inline u32 al(const u8 *p) { return *(const u32 *)p; }
static inline const u8 *cr_fiches() { return ob_crea + SO_CR_ENTETE; }
static inline const u8 *cr_tables() { return ob_crea + al(ob_crea); }
static inline s16 cr_image(s16 i) { return (s16)al(ob_crea + al(ob_crea + 4) + 4 * i); }	// rang dans IMG
static inline const u16 *cr_coul(s16 f) { return (const u16 *)(ob_crea + al(ob_crea + 8)) + 2 * f; }	// places 8 et 14

static void monstre_apparait(const u8 *f)		// sub_29e22 ; une creature encore visible n'est pas remplacee ($29efa)
{
	if (s_sous)									// (sous terre : seulement au bord d'une rangee)
		return;
	if (m_actif && !m_retard)
	{
		s16 d = arbre_base() - m_x;
		if (d <= 0x5a && d > -0x52 && m_y <= 0xf4 && m_y + m_h > 0x2c)
			return;
	}
	m_fiche = f;
	m_rang = (s16)((f - cr_fiches()) / CF_TAILLE);
	m_table = cr_tables() + aw(f + 6);
	m_actif = 1;
	m_arret = 0;
	m_idx = 0;
	m_mort = 0;
	for (s16 k = 0; k < 8; k++)
		m_cpts[k] = 0;
	m_x = aw(f + 2);
	m_y = m_y0 = f[10];
	m_retard = f[11];
	m_prio = aw(f + 18) & 3;					// ($29fb8 : $37b46 = $1e, $37b48 = $20 de la fiche)
	m_img = aw(m_table);
	m_h = aw(m_table + 8);
	m_cpt = aw(m_table + 10);
	m_noir = a_chateau && a_zone < 8 && !lumiere && aw(f + 6) != CH_CR_OUT_TAB;	// (chateau sans la torche : noire,
}																			//  sauf le panneau "OUT" : $2a04c)

// objet pris (attache 1 : $35714, puis loc_3165e selon le x de depart de la fiche) : cle, potions
static void monstre_pris()
{
	m_actif = 0;
	s16 x = aw(m_fiche + 2);
	if (x == 0x61a)								// cle ($3166e) : son $300, "FIND THE DOOR IT OPENS", icone
	{
		cle = 1;
		bruit(0x300);
		monstre_apparait(cr_fiches() + CF_TAILLE * SO_CR_CLE_MSG);
	}
	else if (x == 0x6a5)						// potion ($31704) : "FULL STRENGTH", son $30e, energie au maximum
	{
		potion = 1;
		bruit(0x30e);
		energie = ENERGIE_MAX + energie_bonus;	// (plafond de la difficulte : energie_plafond de beast-falcon)
		monstre_apparait(cr_fiches() + CF_TAILLE * SO_CR_POTION_MSG);
	}
	else if (x == 0x1c3c)						// 2e cle (souterrain du puits, $31696) : son $300, icone
	{
		cle2 = 1;
		bruit(0x300);
	}
	else if (x == 0x202f)						// potion de la zone 3 ($316de) : energie au maximum
	{
		potion3 = 1;
		bruit(0x30e);
		energie = ENERGIE_MAX + energie_bonus;
		monstre_apparait(cr_fiches() + CF_TAILLE * SO_CR_POTION3_MSG);
	}
	else if (x == 0x1cc1)						// objet de la zone 3 ($3172a) : son $30e, message (selon le y de la prise) ;
	{											//  en main ($382ea = 2)
		objet3 = 1;
		arme = 2;
		bruit(0x30e);
		monstre_apparait(cr_fiches() + CF_TAILLE * (m_y == 0xa0 ? SO_CR_OBJ3_MSG2 : SO_CR_OBJ3_MSG));
	}
	else if (x == 0x1e78)						// l'arme du chateau (loc_317a8)
		chateau_arme_prise();
	else if (x == 0x22dd)						// objet de la zone 6 du chateau (loc_31874)
		chateau_obj6_prise();
}

static s16 gouttes;								// gouttes en cours ($37c08) : la creature n'avance ni ne s'affiche
static void monstre_logique()					// loc_35412
{
	if (!m_actif || gouttes)
		return;
	if (m_retard)
	{
		m_retard--;
		return;
	}
	const u8 *a1;
	if (!m_cpt)									// etape suivante
	{
		a1 = m_table + CR_ETAPE * m_idx;
		s16 ret = aw(a1 + 14);
		bool saute = false;
		if (ret)
		{
			u8 &c = m_cpts[aw(a1 + 18)];
			if (!c)
				c = a1[17];
			if (--c)
			{
				m_idx -= ret;
				saute = true;
			}
		}
		if (!saute)
			m_idx = aw(a1 + 12) ? 0 : m_idx + 1;
		a1 = m_table + CR_ETAPE * m_idx;
		m_cpt = aw(a1 + 10);
		if (!m_mort)
			m_y = (m_y + aw(a1 + 2)) & 0xff;
	}
	m_cpt--;
	a1 = m_table + CR_ETAPE * m_idx;
	if (m_mort)									// projete : +/- 2, chute
	{
		m_x += m_mort == 2 ? 2 : -2;
		s16 c = m_chute++;
		m_y = (m_y + m_chute8[c < 23 ? c : 22]) & 0xff;
		if (m_y >= 0xdc)
		{
			m_actif = 0;
			return;
		}
	}
	else
	{
		m_img = aw(a1);
		m_h = aw(a1 + 8);
		m_x += aw(a1 + 4);
		if (!(aw(m_fiche + 18) & 8))			// priorite ($35522) : devant tant que x est entre x min et x max de la
		{										//  fiche, sinon celle de $1e en haut et en bas (beast-falcon monstre_prio)
			bool devant = m_x >= (s16)aw(m_fiche + 20) && m_x <= (s16)aw(m_fiche + 22);
			m_prio = !devant && (aw(m_fiche + 18) & 1) ? 3 : 0;
		}
		s16 dx = m_x - aw(m_fiche + 4);
		if ((dx >= -1 && dx <= 2) || m_fiche[14] == m_y)	// x limite ($3556a), y de fin ($35584)
		{
			if (m_fiche[13] || m_arret)			// fin du cycle : disparait, ou recommence
				m_actif = 0;
			else
			{
				m_x = aw(m_fiche + 2);
				m_y = m_y0;						// (que le defilement vertical a suivi)
				m_idx = 0;
				for (s16 k = 0; k < 8; k++)
					m_cpts[k] = 0;
				m_img = aw(m_table);
				m_h = aw(m_table + 8);
				m_cpt = aw(m_table + 10);
			}
			return;
		}
		m_y = (m_y + aw(a1 + 6)) & 0xff;
	}
	u8 att = m_fiche[12];						// contact ($35610)
	if (att == 0xff)
		return;
	s16 d1 = m_x - arbre_base();
	if (d1 < (att == 1 ? -2 : -8) || d1 > 10)
		return;
	s16 d2 = heros_y + M_VSTART + 2;
	s16 b = m_y + m_h;
	if (accroupi == ACC_BAS)
		b -= 14;
	if (b < d2 || d2 + 0x2d < m_y)
		return;
	if (m_prio & 1)								// derriere le premier plan : ni coup ni prise ($3568a : $37b46 = $23)
		return;
	if (att == 1)
		monstre_pris();
	else
		frapper_heros();
}

// index des tables par zone (1-3) et rangee, dans l'ordre des tables (le premier qui correspond reste le meme) : fiches
// des creatures, bases d'arret, groupes du systeme B ; fait une fois (index_construire, au depart)
struct index_t { u8 deb[10][SO_RANGEES], n[10][SO_RANGEES]; u8 liste[128]; };	// (zones 1-3 ; chateau : 5-9)
#ifdef SOUTER_OVL								// (module charge a la demande : tampons de travail dans le tas, pas dans l'etat
static index_t *ix_p;							//  garde entre deux visites : souterrain, src/souter_ovl.h)
#define ix_cr (ix_p[0])
#define ix_ar (ix_p[1])
#define ix_eb (ix_p[2])
#else
static index_t ix_cr, ix_ar, ix_eb;
#endif
static const u8 *eb_groupes[64];				// (adresse de chaque groupe du systeme B)

static void index_ajouter(index_t &ix, s16 nb, s16 (*zone)(s16), s16 (*rang)(s16))
{
	s16 k = 0;
	for (s16 z = 1; z < 10; z++)
		for (s16 r = 0; r < SO_RANGEES; r++)
		{
			ix.deb[z][r] = (u8)k;
			for (s16 i = 0; i < nb; i++)
				if (zone(i) == z && rang(i) == r)
					ix.liste[k++] = (u8)i;
			ix.n[z][r] = (u8)(k - ix.deb[z][r]);
		}
}

static void creatures_logique()					// sub_29c68 ; sous-zone = rangee $382e2
{
	s16 base = arbre_base();
	static const struct { s16 base, sz; const s16 *pris; } objets_pris[] = {	// objets pris : plus d'apparition
		{ 0x669, 0x2e, &cle }, { 0x6ea, 0x33, &potion }, { 0x652, 0x33, &potion }, { 0x1fdc, 0x1c, &potion3 },	//  (sub_29e22)
		{ 0x2046, 0x21, &potion3 }, { 0x1c86, 0, &cle2 }, { 0x1c4f, 0x24, &objet3 } };
	const u8 *li = ix_cr.liste + ix_cr.deb[a_zone][s_rang];
	for (s16 k = ix_cr.n[a_zone][s_rang]; k > 0; k--)
	{
		const u8 *f = cr_fiches() + CF_TAILLE * *li++;
		if (aw(f) == base)
		{
			bool pris = false;
			for (const auto &o : objets_pris)
				if (o.base == base && o.sz == s_rang + (a_chateau && a_zone < 8 ? CH_R : 0))	// (la sous-zone)
				{
					pris = *o.pris != 0;
					break;
				}
			if (pris)
				continue;
			monstre_apparait(f);
			monstre_logique();
			return;
		}
	}
	li = ix_ar.liste + ix_ar.deb[a_zone][s_rang];	// bases d'arret (base, sous-zone, zone)
	for (s16 k = ix_ar.n[a_zone][s_rang]; k > 0; k--)
	{
		const u8 *a = ob_crea + al(ob_crea + 12) + 6 * *li++;
		if (aw(a) == base && m_actif && !s_sous)
		{
			if (m_fiche[13] || m_fiche[12])
				m_actif = 0;
			else
				m_arret = 1;
		}
	}
	monstre_logique();
}

// le monstre est-il touche ? (loc_2ce88...) : d7 = ecart en hauteur, d2 = hauteur de la zone
static bool monstre_touche(s16 d7, s16 d2)
{
	if (!m_actif || !m_fiche[15])
		return false;
	s16 d1 = m_x - arbre_base();
	s16 d3 = 2;
	if (direction < 0)
	{
		d1 = -d1;
		d3 = 1;
		if (d1 < -2)
			return false;
	}
	else if (d1 < -1)
		return false;
	if (d1 > 0x16)
		return false;
	s16 y0 = heros_y + M_VSTART + d7;
	if (m_y + m_h < y0 || y0 + d2 < m_y)
		return false;
	m_mort = d3;
	bruit(0x385);
	m_chute = 0;
	return true;
}

static void evt_63a()							// evenement de la base $63a, rangee 0 (sub_35ff6)
{
	if (eb0_etape || !m_actif || m_idx || arbre_base() != 0x63a || s_rang)
		return;
	bruit(0x304);
	m_idx = 1;
	m_cpt = 10;
	eb0_etape = 1;
}

// --- systeme B (sub_29544) : objets pilotes par script ; comme la plaine (src/jeu.inl), branches des souterrains de
// beast-falcon : groupes reperes par zone, base et rangee, camera du souterrain (a_x + 468), sol en ligne 150,
// rangee 0 jusqu'a la base $620 sans contact ; chaque objet est dessine a sa derniere position visible s'il l'etait a
// ce tick ou au precedent (eb_visible : un objet qui clignote un tick sur deux reste visible a 25 img/s)
struct eb_t
{
	s16 actif, x, y, pas, cpt;
	u8 rep[4];
	s16 bmin, bmax, ylim, xlim;
	const u8 *script;							// etape 0 (16 octets par etape ; nombre d'etapes en -2)
	s16 rang;
	u8 frappe, proj;
	s16 mort, chute;
	s16 vt, vy, vimg;							// dernier tick ou il etait visible, son y et son image
};
static const int EB_NB = 12, EB_ETAPE = 16, EB_OBJ = 18, EB_CHUTE_NB = 20, EB_SOL = 150;
static eb_t enb[EB_NB];
static const u8 *ob_enb;						// (SOUTER.BIN, ENB : make_souter.py enb_bloc)
static const s8 eb_chute_tombe[] = { 1,2,3,4,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5 };				// $2951c
static const s8 eb_chute_proj[] = { -6,-5,-4,-3,-2,-2,-1,-1,-1,0,0,1,1,1,2,2,3,4,5,6 };		// $294e4
static const s16 POING_D = 0x1a8, POING_G = 0x170, POING_MARGE_B = 0xc;

static inline s16 arbre_camera() { return a_chateau ? a_x + 2 * (a_zone >= 8 ? 0x2500 - 3 * 32 / 2 : CHATEAU_BASE0) : a_x + 468 + (a_zone >= 2 ? ARBRE_Z2_CAM : 0); }	// $382d4
static inline const u8 *enb_scripts() { return ob_enb + al(ob_enb); }
static inline const u8 *enb_entete(s16 img) { return ob_enb + al(ob_enb + 4) + 12 * img; }	// l, h, 0, rang IMG

static void eb_vider()
{
	for (s16 i = 0; i < EB_NB; i++)
		enb[i].actif = 0;
}

static void eb_visible(eb_t &e)
{
	s16 img = aw(e.script + EB_ETAPE * e.pas);
	if (e.y + aw(enb_entete(img) + 2) <= 0 || e.y >= EB_SOL)	// au-dessus de l'ecran, sous le sol
		return;
	e.vy = e.y;
	e.vimg = img;
	e.vt = (s16)a_ticks;
}

static void index_construire()					// (a chaque entree : jeu complet, les donnees changent)
{
	index_ajouter(ix_cr, aw(ob_crea + 16), [](s16 i) { return aw(cr_fiches() + CF_TAILLE * i + 16); },
		[](s16 i) { return (s16)(aw(cr_fiches() + CF_TAILLE * i + 8)	// (chateau, zones 5-7 : sous-zone $382e2 ;
			- (a_chateau && aw(cr_fiches() + CF_TAILLE * i + 16) < 8 ? CH_R : 0)); });	//  jetpack : la rangee)
	index_ajouter(ix_ar, aw(ob_crea + 18), [](s16 i) { return aw(ob_crea + al(ob_crea + 12) + 6 * i + 4); },
		[](s16 i) { return aw(ob_crea + al(ob_crea + 12) + 6 * i + 2); });
	const u8 *g = ob_enb + 20;
	for (s16 n = 0; n < aw(ob_enb + 12); n++)
	{
		eb_groupes[n] = g;
		g += 8 + EB_OBJ * aw(g + 6);
	}
	index_ajouter(ix_eb, aw(ob_enb + 12), [](s16 i) { return aw(eb_groupes[i]); }, [](s16 i) { return aw(eb_groupes[i] + 4); });
}

static void ennemis_logique()
{
	s16 base = arbre_base();
	bool vivant = false;
	for (s16 i = 0; i < EB_NB; i++)
		vivant |= enb[i].actif != 0;
	if (!vivant)								// aucun objet : un groupe a faire apparaitre ?
	{
		const u8 *li = ix_eb.liste + ix_eb.deb[a_zone][s_rang];
		for (s16 n = ix_eb.n[a_zone][s_rang]; n > 0; n--)
		{
			const u8 *g = eb_groupes[*li++];
			s16 b = aw(g + 2), nb = aw(g + 6);
			g += 8;
			if (b == base)
			{
				s16 camera = arbre_camera();
				for (s16 k = 0; k < nb; k++, g += EB_OBJ)
				{
					eb_t &e = enb[k];
					e.actif = 1;
					e.vt = (s16)a_ticks - 100;	// (pas encore visible)
					e.x = aw(g) + camera;
					e.y = aw(g + 2);
					e.bmin = aw(g + 4);
					e.bmax = aw(g + 6);
					e.ylim = aw(g + 8);
					e.xlim = aw(g + 10);
					s16 debut = aw(g + 12), rang = aw(g + 14);
					e.rang = rang;
					e.frappe = g[16];
					e.proj = g[17];
					e.mort = 0;
					const u8 *sc = enb_scripts();
					while (rang--)
						sc += 2 + EB_ETAPE * aw(sc);
					e.script = sc + 2;
					e.pas = debut;
					if (k == 0)
						eb0_etape = debut;
					e.cpt = aw(e.script + EB_ETAPE * debut + 6);
					e.rep[0] = e.rep[1] = e.rep[2] = e.rep[3] = 0;
				}
				break;
			}
			g += EB_OBJ * nb;
		}
	}
	for (s16 i = 0; i < EB_NB; i++)
	{
		eb_t &e = enb[i];
		if (!e.actif)
			continue;
		const u8 *et;
		if (e.mort)								// touche : plus de script
		{
			const s8 *t = eb_chute_proj;
			if (e.mort == 1)
				t = eb_chute_tombe;
			else
				e.x += e.mort == 2 ? 6 : -6;
			s16 c = e.chute++;
			e.y += t[c < EB_CHUTE_NB ? c : EB_CHUTE_NB - 1];
			if (e.y >= EB_SOL)
			{
				e.actif = 0;
				continue;
			}
			et = e.script + EB_ETAPE * e.pas;
		}
		else
		{
			if (!e.cpt)							// etape finie : suivante
			{
				const u8 *a3 = e.script + EB_ETAPE * e.pas;
				s16 retour = aw(a3 + 10);
				bool saute = false;
				if (retour)
				{
					u8 &r = e.rep[a3[13]];
					if (!r)
						r = a3[12];
					if (--r)
					{
						e.pas -= retour;
						saute = true;
					}
				}
				if (!saute)
				{
					if (aw(a3 + 8))
						e.pas = 0;
					else if (++e.pas >= aw(e.script - 2))
					{
						e.actif = 0;			// au-dela de la derniere etape exportee
						continue;
					}
				}
				e.cpt = aw(e.script + EB_ETAPE * e.pas + 6);
			}
			e.cpt--;
			et = e.script + EB_ETAPE * e.pas;
			e.x += aw(et + 2);
			e.y += aw(et + 4);
		}
		eb_visible(e);
		if (base == e.bmin || base == e.bmax || e.x == e.xlim || e.y == e.ylim)	// disparition ($298a0)
		{
			e.actif = 0;
			continue;
		}
		if (e.mort)								// touche : plus de contact ($298f2)
			continue;
		if (a_chateau)							// chateau ($29902) : zone 9, pas de contact avec les objets 9-11 ($29958) ;
		{										//  rangee $3e au-dela de la base $2240 : pas avec les 3 premiers
			if ((a_zone == 9 && i > 8) || (s_rang == 0x3e - CH_R && base >= 0x2240 && i <= 2))
				continue;
		}
		else if ((s_rang == 6 && base <= 0x1dbc) || (!s_rang && base <= 0x620)	// rangee 6 (levier de la zone 2)
			|| (s_rang == 0x3e && base >= 0x2240 && i <= 2))	//  jusqu'a $1dbc, rangee 0 jusqu'a $620 : pas de contact
			continue;
		s16 d1 = e.x - arbre_camera();			// contact avec le heros ($298cc, $2996a)
		if (d1 >= 0x220)
			continue;
		const u8 *en = enb_entete(aw(et));
		s16 d2 = d1 + 16 * aw(en);
		if (d2 <= 0xff || d2 < 0x18c || d1 >= 0x192)
			continue;
		s16 d4 = heros_y + 2;
		s16 d3 = e.y + aw(en + 2);
		if (accroupi == ACC_BAS)
			d3 -= 14;
		if (d3 <= d4 || d4 + 44 < e.y)
			continue;
		frapper_heros();
	}
}

// --- chenilles (sub_2ae5a, emplacements $37d44 / $37d72, rangee $d ; beast-falcon arbre_chenilles) ----------------
// image 80x45 collee dans le premier plan (ici : dessinee par-dessus, dans ses couleurs), lignes 105-149, x ecran
// 145 + d (d = x - camera) ; avancent a gauche de 1 par tick jusqu'a x $31c, $54 d'ecart avec l'autre ; a d <= $e :
// coup ($32 ticks entre deux) ; bloquent la marche a droite a d <= 8 ; le coup de poing accroupi vers la droite les
// enfonce (table $2ae40). Apparition : base $655 (la premiere, x $37c), ou bases $6a0-$6ff (a camera + $b0, si l'autre
// est a moins de $3c).
struct chen_t { s16 actif, x, img, anim, att, viv, cool, touche, tidx, h, d; };
static const s16 CHEN_H = 45, CHEN_Y = 105, CHEN_X = 145;
static chen_t chen_a, chen_b;
static const u8 chen_enfonce[] = { 1,1,2,2,3,3,4,4,5,5,6,6,0 };	// ($2ae40)

static void chenille_init(chen_t &c)
{
	c.actif = 1;
	c.img = 0;
	c.anim = 5;
	c.att = 0;
	c.viv = 1;
	c.cool = 4;
	c.touche = 0;
	c.h = CHEN_H;
}

static void arbre_chenille(chen_t *c, chen_t &autre)
{
	if (c->actif != 1)
	{
		s16 b = arbre_base();					// apparition ($2aef8)
		if (s_rang != 0xd)
			return;
		if (b >= 0x6a0)
		{
			if (b >= 0x700)
				return;
			s16 cam = arbre_camera();			// si l'autre est deja a moins de $3c ($2afc8)
			if (autre.x - cam > 0x3c)
				return;
			c->x = cam + 0xb0;
			chenille_init(*c);
		}
		else
		{
			if (b != 0x655 || chen_a.actif == 1)	// la premiere ($2af72)
				return;
			chen_a.x = 0x37c;
			chenille_init(chen_a);
			return;								// (rien d'autre a ce tick : le rts de .init)
		}
	}
	if (c->touche)								// touchee : elle s'enfonce ($2b08a)
	{
		u8 d = chen_enfonce[c->tidx++];
		if (!d)
		{
			c->actif = 0;
			c->x = 0;
			return;
		}
		c->h -= d;
	}
	else
	{
		bool fait = false;
		if (c->att)								// fin de l'image d'attaque
		{
			if (--c->anim)
				fait = true;
			else
			{
				c->anim = 4;
				c->att = 0;
				c->img = 5;
			}
		}
		if (!fait)
		{
			s16 d = c->x - arbre_camera();
			if (d <= 0xe)
			{
				if (!invuln)					// coup ($2af26)
				{
					if (c->cool)
						c->cool--;
					else if (c->viv == 1)
					{
						c->cool = 0x32;
						c->anim = 0xa;
						c->att = 1;
						c->img = 6;
						frapper_heros();
					}
				}
			}
			else if (c->x < 0x31c)
			{
				if (!c->img)					// arretee ($2b072)
					c->img = 1;
			}
			else
			{
				s16 e = c->x - autre.x;			// derriere l'autre : on attend ($2b0b0)
				if (!(autre.actif == 1 && e <= 0x54 && e >= 0))
				{
					c->x--;
					if (!--c->anim)
					{
						c->anim = 5;
						if (++c->img == 6)
							c->img = 0;
					}
				}
			}
		}
	}
	s16 d = c->x - arbre_camera();				// ($2b126)
	if (d < 0xb0)
		c->d = d;
}

static void chenilles_vider()
{
	chen_a.actif = chen_b.actif = 0;
	chen_a.x = chen_b.x = 0;
	chen_a.d = chen_b.d = -1;
}

static inline s16 guer_camera() { return arbre_camera(); }
static inline s16 guer_base() { return arbre_base(); }
static const bool GUER_SON = true;				// (son $388 de l'attaque : pas dans la plaine finale, $2b5dc)
#include "guerriers.inl"

static void proj_guerrier(guer_t &g)			// (sub_35b16)
{
	if (!g.actif || g.touche)
		return;
	s16 d = arbre_camera() - 2 * (0x86 - p_x) - g.x;
	if (d > 0xa || d < 0)
		return;
	g.touche = 1;
	g.tidx = 0;
	bruit(0x306);
}


static bool chenille_bloque()
{
	s16 cam = arbre_camera();
	return (chen_a.actif == 1 && chen_a.x - cam <= 8) || (chen_b.actif == 1 && chen_b.x - cam <= 8);
}

static void arbre_chenilles()
{
	chen_a.d = chen_b.d = -1;
	if (a_echelle || a_chute || mon_x)
		return;
	arbre_chenille(&chen_a, chen_b);
	arbre_chenille(&chen_b, chen_a);
}

// coup de poing accroupi vers la droite ($2d548) : la chenille A (d <= $12), la B (active : d <= $12, sinon rien) ;
// ensuite les guerriers (pas encore)
static void arbre_poing_chenille()
{
	if (direction < 0)
		return;
	s16 cam = arbre_camera();
	chen_t *c = 0;
	if (chen_a.actif == 1 && chen_a.x - cam <= 0x12)
		c = &chen_a;
	else if (chen_b.actif)
	{
		if (chen_b.x - cam > 0x12)
			return;
		c = &chen_b;
	}
	else
	{
		guer_t *g;								// ($2d548) ensuite les guerriers : A a d <= $1c, B (actif) a d <= $26
		if (ens_a.actif && ens_a.x - cam <= 0x1c)
			g = &ens_a;
		else if (ens_b.actif && ens_b.x - cam <= 0x26)
			g = &ens_b;
		else
			return;
		if (g->touche)
			return;
		g->touche = 1;
		g->tidx = 0;
		bruit(0x385);
		return;
	}
	if (c->touche)
		return;
	c->touche = 1;
	c->tidx = 0;
	bruit(0x385);
}

// retraits, a chaque tick (loc_31dfe-$31e6a, $31f0c ; beast-falcon arbre_retraits) : l'objet en main est perdu aux bases
// $87e rangee $32, $83c rangee $2e et $730 rangee $16 de l'arbre ($382ea = 0) ; la creature des fiches 4-5 de la zone 3
// (table $39d1e) disparait a la base $1ff6 rangee $1e ; le message de la potion de la zone 3, a la base $1ffc
static void arbre_retraits()
{
	static const s16 armes[][2] = { { 0x87e, 0x32 }, { 0x83c, 0x2e }, { 0x730, 0x16 } };
	s16 b = arbre_base();
	for (s16 k = 0; k < 3; k++)
		if (b == armes[k][0] && s_rang == armes[k][1])
		{
			arme = 0;
			break;
		}
	if (!m_actif)
		return;
	const u8 *f = cr_fiches();
	if ((b == 0x1ff6 && s_rang == 0x1e && (m_fiche == f + CF_TAILLE * (SO_CR_Z3 + 4)
		|| m_fiche == f + CF_TAILLE * (SO_CR_Z3 + 5)))
		|| (a_zone == 3 && b == 0x1ffc && m_fiche == f + CF_TAILLE * SO_CR_POTION3_MSG))
		m_actif = m_arret = 0;
}

// --- teleporteur (sub_31500) : a la base $856 rangee $26 (pas sur une echelle), son $30b ; l'ecran se referme de 4
// lignes par tick en haut et en bas (DIWSTRT $2c -> $84, 23 ticks) ; l'image commence au haut de la fenetre, elle
// descend donc avec lui (et le heros aussi : il reste a sa place dans le decor) ; le heros passe a la base $85e rangee
// $11 (camera $694), devant le premier plan ($37b46 = $24) ; l'ecran se rouvre (24 ticks). Le jeu est arrete pendant
// ce temps (boucles de sub_31500). Rendu : t_bord lignes noires en haut et en bas, image decalee (preparer_liste).
static const s16 TELE_BASE = 0x856, TELE_RANG = 0x26, TELE_DEST_X = 2 * (0x85e - ARBRE_BASE0), TELE_DEST_RANG = 0x11;
static const s16 TELE_FERME = 23, TELE_OUVRE = 24;

static void arbre_tele()
{
	if (t_phase == 1)
	{
		t_bord = 4 * t_cpt++;					// fermeture : 0, 4, ... 88 lignes
		if (t_cpt != TELE_FERME)
			return;
		a_x = TELE_DEST_X;						// arrivee ($31596)
		s_rang = TELE_DEST_RANG;
		s_sous = 0;
		a_ycam = 25 * s_rang;
		t_phase = 2;
		t_cpt = 0;
		return;
	}
	t_bord = 4 * (TELE_OUVRE - 1 - t_cpt++);	// ouverture : 92, 88, ... 0 lignes
	if (t_cpt == TELE_OUVRE)
		t_phase = t_bord = 0;
}

// --- boule du griffon (piege de sprites 6-7, $37d2a ; sub_2c4fc, VBL loc_358ca / loc_3598c ; beast-falcon arbre_boule) :
// a la base $707 rangee $26, tant qu'elle n'est pas brisee ($382e8) : regard a gauche, elle apparait (x HSTART $3e, y
// $92, dans la main $46 ticks) ; regard a droite, elle disparait. Elle monte et redescend dans la main (table $2c4ce :
// y - v par tick ; 20 : y + 7 ; 50 : de nouveau dans la main $46 ticks). Coup de poing debout vers la gauche ($2d344,
// boule_coup) dans la main a moins de 22 px : choc (son $306, images 1-4, 3 ticks chacune) ; au 8e : bris (son $308,
// couleurs du feu, images 5-8, 8 ticks chacune), puis l'objet 1 est en main ($382ea = 1), $382e8, morceau 2.
static const s16 B_REPOS = 0x46;
static const s8 b_rebond[] = { 7,7,7,6,6,6,5,5,5,4,4,4,3,3,2,2,2,1,1,0,1,0,0,-1,0,-1,-1,-2,-2,-2,	// ($2c4ce)
	-3,-3,-4,-4,-4,-5,-5,-5,-6,-6,-6,-7,20,-7,50 };
static s16 b_repos, b_cpt, b_coups, b_choc, b_choc_cpt, b_img, b_wx, b_y;

static void arbre_boule()
{
	if (arbre_base() == 0x707 && s_rang == 0x26 && !boule_brisee)	// apparition (sub_2c4fc)
	{
		if (direction >= 0)
			b_etat = 0;							// regard a droite : plus de boule
		else if (!b_etat)
		{
			b_etat = 1;
			b_repos = 1;
			b_coups = 8;
			b_cpt = B_REPOS;
			b_img = 0;
			b_choc = 0;
			b_y = 0x92;
			b_wx = arbre_camera() + 2 * 0x1f;
		}
	}
	if (!b_etat)
		return;
	if (b_etat == 2)							// bris (loc_3598c)
	{
		if (--b_cpt)
			return;
		b_cpt = 8;
		if (++b_img != 9)
			return;
		b_etat = 0;								// objet 1 en main ($359b2)
		arme = 1;
		arme_img = 0;
		arme_cpt = 1;
		boule_brisee = 1;
		musique(2);
		return;
	}
	if (!b_repos)								// rebond (loc_358ca)
	{
		s16 v = b_rebond[b_cpt++];
		if (v == 20)
			b_y += 7;
		else if (v == 50)
		{
			b_cpt = B_REPOS;
			b_repos = 1;
		}
		else
			b_y -= v;
	}
	else if (!--b_cpt)							// dans la main
		b_repos = 0;
	if (!b_choc)								// animation du choc ($35952)
		return;
	if (--b_choc_cpt)
		return;
	b_choc_cpt = 3;
	if (++b_img == 5)
	{
		b_img = 0;
		b_choc = 0;
	}
}

// coup de poing debout vers la gauche ($2d344) : si elle est la, rien d'autre n'est touche (retour vrai) ; dans la main,
// a moins de 22 px a gauche du heros : choc ou bris
static bool boule_coup()
{
	if (b_etat != 1)
		return false;
	u16 d0 = (u16)(b_wx - arbre_camera()) >> 1;	// ($382ce - $37b16, octets) <= $b
	u8 d2 = (u8)((SO_HEROS_X + 128) / 2 - d0);
	if (d2 > 0xb || !b_repos)
		return true;
	poing_tests = 0;
	if (!--b_coups)
	{
		b_etat = 2;								// bris
		bruit(0x308);
		b_cpt = 8;
		b_img = 5;
		b_choc = 0;
	}
	else
	{
		bruit(0x306);							// choc
		b_choc = 1;
		b_choc_cpt = 3;
		b_img = 1;
	}
	return true;
}

// objet en main, a chaque tick ($33d3c) : bras tendu (images POING, PBAS), image suivante de l'animation du poing tous
// les 6 ticks (objet 1 : 4 images, table $33f6c) ou 3 ticks (objet 2 : 5 images, $33f74) ; sinon le compteur est a 1
static void arme_logique()
{
	if (arme != 1 && arme != 2)
		return;
	if (heros_img != H_POING && heros_img != H_PBAS)
	{
		arme_cpt = 1;
		return;
	}
	if (--arme_cpt)
		return;
	arme_cpt = arme == 1 ? 6 : 3;
	if (++arme_img == (arme == 1 ? 4 : 5))
		arme_img = 0;
}

// projectile de l'objet 1 ($37e6e) : au retour du bras d'un coup de poing (debout ou accroupi, $2d8ce / $2d99e ->
// $2d910), objet 1 en main, s'il n'y en a pas deja un : son $304 ; x HSTART/2 $80 vers la gauche, $8c vers la droite
// (coordonnees d'ecran), y $90 (accroupi $9c). A chaque tick (loc_35a5a) : image suivante tous les 5 ticks (2 images),
// x + / - 3 ; vers la droite : disparait a x >= $dc (le monstre de la zone 2 : pas encore) ; vers la gauche : les
// guerriers venant de la gauche a moins de $a s'enfoncent (son $306, sub_35b16), disparait a x <= $32.
// L'original fait avancer le projectile dans son interruption VBL (50 Hz reels), le reste du jeu dans sa boucle
// principale, qui attend la VBL et ralentit quand l'image est lourde : dans ce combat, le projectile y va plus vite que
// le jeu (constate par le proprietaire, 2026-10-17 : il touche plus souvent, a la meme position). Ici, tout est a 50 Hz :
// PROJ_PAS pas du projectile par tick (2 : comme une boucle a 25 Hz ; -DPROJ_PAS=1 : un pas par tick)
#ifndef PROJ_PAS
#define PROJ_PAS 2
#endif
static void proj_lance()
{
	if (arme != 1 || p_actif)
		return;
	poing_tests = 0;
	bruit(0x304);
	p_actif = 1;
	pj_cpt = 5;
	pj_img = 0;
	p_droite = direction >= 0;
	p_x = p_droite ? 0x8c : 0x80;
	p_y = poing_bas ? 0x9c : 0x90;
}

struct guer_t;
static void proj_guerrier(guer_t &g);

static void arbre_proj()
{
	if (!p_actif)
		return;
	if (!--pj_cpt)
	{
		pj_cpt = 5;
		pj_img ^= 1;
	}
	if (p_droite)
	{
		p_x += 3;								// vers la droite
		if (mon_x && !a_eclair)					// le monstre a d = (x - $86) x 2 + camera - x du monstre, de $46 a $50
		{										//  (sauf pendant un eclair, $35b54)
			s16 d = 2 * (p_x - 0x86) + arbre_camera() - mon_x;
			if (d >= 0x46 && d <= 0x50)
			{
				mon_coups++;					// touche : son $314, eclair
				bruit(0x314);
				a_eclair = GARDIEN_ECLAIR;
				p_actif = 0;
				return;
			}
		}
		if (p_x >= 0xdc)
			p_actif = 0;
		return;
	}
	p_x -= 3;									// vers la gauche
	proj_guerrier(ensg_a);
	proj_guerrier(ensg_b);
	if (p_x <= 0x32)
		p_actif = 0;
}

// --- gouttes de l'arbre (sub_2a0c8, VBL $35338, sub_35372 ; beast-falcon arbre_gouttes) : rangee $2e, base de $730 a
// $815, hors de l'echelle. Deux gouttes ($37c0a, $37c0e : mot actif, octets x HSTART/2 et y VSTART) en sprites 6-7 :
// tant qu'elles sont la, la creature n'avance ni ne s'affiche. Apparition : x pseudo-aleatoire, y $3c ; heros derriere
// le premier plan (ici : pas encore). Avant d'apparaitre, une goutte attend : le compteur est le mot qui suit son
// emplacement dans l'original (pour la 1re : le mot actif de la 2e ; pour la 2e : celui de la creature, $37c12), mis a
// un octet pseudo-aleatoire par l'apparition precedente : effets croises gardes. Chute de 2 lignes par tick (meme une
// goutte inactive : jusqu'a y >= $f4, ou l'emplacement est efface) ; x suit le defilement ; contact : x de $82 a $8e et
// y de y heros - $1e a y heros + $32 (octets ; coup recu, la goutte continue).
struct goutte_t { u16 w; u8 x, y; };
static goutte_t gt1, gt2;
static u16 g_m;									// attente de la 2e (mot $37c12 hors creature)
static s16 g_base;								// base au tick precedent

static void gouttes_vider()
{
	gouttes = 0;
	gt1 = gt2 = goutte_t();
	g_m = 0;
}

static void goutte_tombe(goutte_t &g)			// (sub_35372)
{
	g.y += 2;
	if (g.y >= 0xf4)
	{
		g = goutte_t();
		return;
	}
	if (g.x < 0x82 || g.x > 0x8e)
		return;
	u8 h = (u8)((u8)heros_y - 0x1e);			// (octets, comme l'original : $382cf)
	if (g.y < h || g.y > (u8)(h + 0x50))
		return;
	frapper_heros();
}

static void arbre_gouttes()
{
	s16 base = arbre_base();
	u8 d = (u8)(base - g_base);
	g_base = base;
	if (gouttes)
	{
		gt1.x -= d;								// (sub_2f840 / loc_2f010 : x suit le heros)
		gt2.x -= d;
	}
	if (!a_echelle && s_rang == 0x2e && base >= 0x730 && base <= 0x815)	// apparition (sub_2a0c8)
	{
		goutte_t *g = 0;
		if (gt1.w == 1)
		{
			if (gt2.w != 1)
			{
				gouttes = 1;					// 2e goutte : attente = mot de la creature ($37c12)
				if (m_actif)
				{
					m_actif = 0;				// (1 -> 0 : la creature disparait)
					g_m = 0;
				}
				else if (g_m)
					g_m--;
				else
				{
					g_m = hasard();
					g = &gt2;
				}
			}
		}
		else
		{
			gouttes = 1;						// 1re goutte : attente = mot actif de la 2e
			if (gt2.w)
				gt2.w--;
			else
			{
				gt2.w = (gt2.w & 0xff00) | (u8)hasard();
				g = &gt1;
			}
		}
		if (g)
		{
			u16 x = hasard();					// x ($2a138)
			if (x >= 0xb4)
				x -= 0x38;
			else if (x <= 0x5a)
				x += 0x64;
			g->w = 1;
			g->x = (u8)x;
			g->y = 0x3c;
		}
	}
	if (!gouttes)								// chute (VBL $3535a)
		return;
	goutte_tombe(gt1);
	goutte_tombe(gt2);
	if (!gt1.w && !gt2.w)
		gouttes = 0;
}

// --- guerriers a tete de cochon (sub_2b2fc a droite, sub_2b7ec a gauche ; beast-falcon arbre_guerriers, ----------
// arbre_guerriersg) : tables (rangee, base min, base max, x limite, distance d'attaque, distance de coup) ; a la
// rangee, en passant base min - $50 ou base max + $50 : les deux disparaissent ; entre les deux : apparition (base min
// < base <= base max) a camera + $b0 + hasard (0-63) si l'autre est a moins de $80 (a droite), a camera - $b0 - (0-15)
// sauf si l'autre est a plus de $64 (a gauche) ; ils avancent de 1 par tick (image tous les 7 ticks) jusqu'a la limite,
// $30 d'ecart ; a portee : attaque (images 8, 4, 16 ticks, son $388, coup a la poussee si a la distance de coup),
// $32 ticks de repos. Touches par un coup : ils s'enfoncent (table $2b2b8). Images de 64 px collees dans le premier
// plan (ici : dessinees par-dessus), lignes 93-149 : x ecran 113 + d (a droite), 144 - d (a gauche).
static const s16 guerrier_table[3][6] = { { 0x1e, 0x6a3, 0x7c0, 0x326, 0x2c, 0x30 },	// ($32476)
	{ 0x2e, 0x6b0, 0x7c0, 0x330, 0x2c, 0x30 }, { 0xc, 0x1cca, 0x1ec9, 0x2f80, 0x2e, 0x30 } };
static const s16 guerg_table[4][6] = { { 0x26, 0x748, 0x7a0, 0x4e4, 0x34, 0x38 },		// ($32542)
	{ 0x2e, 0x69a, 0x7e0, 0x552, 0x34, 0x38 }, { 0xc, 0x1cca, 0x1ea0, 0x32e0, 0x36, 0x38 },
	{ 6, 0x1e50, 0x1e97, 0x32e0, 0x38, 0x38 } };


static void guerriers_logique(guer_t &a, guer_t &b, const s16 (*table)[6], s16 n, bool gauche)
{
	a.d = b.d = -1;
	if (a_echelle || a_chute || mon_x)
		return;
	s16 base = arbre_base();
	for (s16 k = 0; k < n; k++)
	{
		const s16 *t = table[k];
		if (t[0] != s_rang)
			continue;
		if (base < t[1] - 0x50 || base > t[2] + 0x50)
			continue;
		if (base == t[1] - 0x50 || base == t[2] + 0x50)	// ($32468)
		{
			a.actif = b.actif = 0;
			a.x = b.x = 0;
			return;
		}
		if (gauche)
		{
			arbre_guerrierg(a, b, t);
			arbre_guerrierg(b, a, t);
		}
		else
		{
			arbre_guerrier(a, b, t);
			arbre_guerrier(b, a, t);
		}
		return;
	}
}


// coup (poing ou pied) : d'abord la creature (si touchee : rien d'autre), puis le systeme B ; hauteur : touche si
// y + hauteur >= d4 et y <= d5 ; largeur en x - camera : POING_D a droite, POING_G a gauche (marge de $c)
static void poing_touche(s16 d4, s16 d5)
{
	if (monstre_touche(coup_k, coup_zone))
	{
		poing_tests = 0;
		return;
	}
	s16 camera = arbre_camera();
	s16 d3 = direction > 0 ? POING_D : POING_G;
	for (s16 i = 0; i < EB_NB; i++)
	{
		eb_t &e = enb[i];
		if (!e.actif || !e.frappe)
			continue;
		const u8 *en = enb_entete(aw(e.script + EB_ETAPE * e.pas));
		s16 d1 = e.x - camera, d2 = d1 + 16 * aw(en);
		if (direction > 0)
			d2 += POING_MARGE_B;
		else
			d1 -= POING_MARGE_B;
		if (d1 > d3 || d2 < d3 || e.y > d5 || e.y + aw(en + 2) < d4)
			continue;
		if (a_zone == 3 && s_rang == 0x33 && arbre_base() >= 0x2000)	// gardien de la zone 3 ($2cfe8) : seul
		{														//  l'emplacement 0 (le dragon) est touche ; il ne tombe pas
			if (i)
				return;
			poing_tests = 0;
			a_eclair = GARDIEN_ECLAIR;
			bruit(0x385);
			if (arme)
				gardien_coups++;
			return;
		}
		poing_tests = 0;
		bruit(0x385);
		e.frappe = 0;
		e.chute = 0;
		e.mort = !e.proj ? 1 : direction > 0 ? 2 : 3;
		break;
	}
	obstacle_poing(camera, d3, d4, d5);			// systeme A (apres le B, comme beast-falcon ; chateau, tonneau de la zone 2)
}

static void poing_test_touche()
{
	coup_k = 0xf;								// (sous terre : $15 lignes plus haut que la plaine)
	coup_zone = 6;
	s16 d4 = 0x87 - 0x15, d5 = 0x8d - 0x15;
	if (poing_bas)
	{
		coup_k = 0x1b;
		d4 = 0x95 - 0x15;
		d5 = 0x9b - 0x15;
	}
	if (direction < 0)							// vers la gauche, debout ou accroupi : guerriers venant de la gauche
	{
		if (arbre_poing_guerrierg())
			return;
		if (!poing_bas && boule_coup())			// debout : la boule du griffon ($2d344)
			return;
	}
	if (poing_bas)								// accroupi : monstre de la zone 2 a $1c ($2d638)
	{
		if (monstre2_coup(0x1c))
			return;
	}
	else if (direction < 0)
	{
		if (levier_coup())						// debout vers la gauche : levier de la zone 2 (loc_2d2d6, $2d46e)
			return;
	}
	else
	{
		if (arbre_poing_guerrier())				// debout vers la droite : guerriers (loc_2cdda), puis le monstre a $26
			return;								//  ($2ce56), rien avec l'objet en main
		if (arme && mon_x)
			return;
		if (monstre2_coup(0x26))
			return;
	}
	poing_touche(d4, d5);
	if (poing_bas)
		arbre_poing_chenille();					// (arbre : le coup accroupi touche les chenilles, puis les guerriers)
}

// coup de poing (sub_2cb52...) : vrai si un coup est en cours (ni saut ni marche ce tick)
static bool poing_logique(u8 j)
{
	if (arme == 3)								// arme du chateau : le feu tire ($2cd64 -> loc_2cbcc)
		return chateau_feu(j);
	s16 d1 = poing;
	if (!d1)
	{
		if (!(j & J_FEU))
			return false;
		if (p_actif)							// projectile en vol : pas de coup ($2cb8c)
			return false;
		if (accroupi && accroupi != ACC_BAS)
			return false;
		poing_bas = accroupi;
		poing = POING_SORTIE;
		if (arme != 1)							// (objet 1 : pas de son a l'elan, $2cd7e)
			bruit(0x380);
		poing_pas = 0;
		d1 = POING_SORTIE;
	}
	if (d1 == POING_SORTIE)
	{
		if (--anim_cpt > 0)
			return true;
		anim_cpt = 1;
		s16 p = poing_pas++;
		if (p == 3)
		{
			poing = POING_TENDU;
			poing_tests = POING_NB_TESTS;
			poing_test_touche();
		}
		else
			heros_img = (poing_bas ? poing_sortie_bas : poing_sortie)[p];
		return true;
	}
	if (d1 == POING_TENDU)
	{
		if (j & J_FEU)
		{
			if (poing_tests)
			{
				poing_tests--;
				poing_test_touche();
			}
		}
		else
		{
			poing_tests = 0;
			poing = POING_RETOUR;
			poing_pas = 0;
		}
		return true;
	}
	if (--anim_cpt > 0)							// retour
		return true;
	anim_cpt = POING_RETOUR_TICKS;
	s16 p = poing_pas++;
	if (p != 2)
	{
		heros_img = (poing_bas ? poing_retour_bas : poing_retour)[p];
		proj_lance();							// objet 1 : projectile au retour du bras ($2d910)
		return true;
	}
	poing = 0;
	anim_cpt = 1;
	if (poing_bas)
	{
		heros_img = H_BAS;						// accroupi : on continue avec l'accroupissement
		return false;
	}
	heros_img = 0;
	return true;
}

static void accroupi_logique(u8 j)				// sub_2e266
{
	s16 d1 = accroupi;
	if (!d1)
	{
		if (!(j & J_BAS))
			return;
		accroupi = ACC_DESCEND;
		acc_pas = 0;
		d1 = ACC_DESCEND;
	}
	if (d1 == ACC_DESCEND)
	{
		if (--anim_cpt > 0)
			return;
		anim_cpt = 2;
		s16 p = acc_pas++;
		if (p == 3)
			accroupi = ACC_BAS;
		else
			heros_img = acc_descente[p];
		return;
	}
	if (d1 == ACC_BAS)
	{
		if (!(j & J_BAS))
		{
			accroupi = ACC_RELEVE;
			acc_pas = 0;
		}
		return;
	}
	if (--anim_cpt > 0)
		return;
	anim_cpt = 3;
	s16 p = acc_pas++;
	if (p == 2)
		accroupi = 0;
	else
		heros_img = acc_releve[p];
}

static void pied_logique(u8 j)					// coup de pied saute (loc_2da48)
{
	if (!pied)
	{
		if (!montee || !(j & J_FEU))
			return;
		pied = 1;
		bruit(0x380);
		pied_pas = 0;
		anim_cpt = 1;
	}
	if (--anim_cpt > 0)
		return;
	anim_cpt = 3;
	s16 e = pied_etapes[pied_pas++];
	if (e == PIED_FIN)
		pied = 0;
	else if (e == PIED_TEST)
	{
		heros_img = H_PIED;
		coup_k = 0x15;
		coup_zone = 8;
		if (direction >= 0 && monstre2_coup(0x2a) == 2)	// vers la droite : monstre de la zone 2 a $2a ($2daf2)
			return;
		poing_touche(heros_y + 42, heros_y + 50);
	}
	else
		heros_img = e;
}

static void mourir()							// loc_318e6
{
	if (!mort)
	{
		mort = 1;
		if (!cri_mort)
		{
			bruit(0x386);
			cri_mort = 1;
		}
		invuln = poing = accroupi = pied = 0;
		if (demi_tour)
		{
			if (demi_tour < 3)
				direction = -direction;
			demi_tour = 0;
		}
	}
	if (--anim_cpt > 0)
		return;
	anim_cpt = MORT_TICKS;
	if (mort == SO_MORT_ETAPES + 1)
	{
		fin_partie = true;
		return;
	}
	const s16 *e = (const s16 *)(mort_table + 8 * (mort - 1));
	mort++;
	heros_img = e[0];
	heros_ligne0 = e[1];
	heros_haut = e[2];
	heros_y += e[3];
}

// Un pas dans le sens d (marche ou saut en avant), sauf contre un mur ; a gauche en colonne 0 rangee 0 : sortie
static void arbre_marche(s16 d)
{
	if (d > 0)
	{
		u8 t = arbre_tuile(T_DROITE);
		if (t == 0xb0 || t == 0xb1)
			return;
		if ((a_chateau && chateau_mur()) || obstacle_bloque(1))	// murs du chateau ($2f67e), obstacles ($2f7ae ; le
																//  tonneau de la zone 2)
			return;
		if (!a_chateau && s_rang == 0x33)		// rangee $33 : porte du bas ($2107, $2f732) et barriere ($2069 tant que le
		{										//  gardien vit, $2f746) ; l'original teste la base avant le pas
			s16 b1 = arbre_base() + 1;
			if (b1 > 0x2107 || (b1 == 0x2069 + 1 && !barriere_ouverte))
				return;
		}
		if (guerrier_bloque(1) || chenille_bloque())	// contre un guerrier ($2f620), une chenille ($2f762)
			return;
		a_x += 2;
		if (++s_fond_p == 320)					// le fond suit a mi-vitesse
			s_fond_p = 0;
		return;
	}
	if (guerrier_bloque(-1))					// contre un guerrier venant de la gauche, a d <= $1c ($2ee20)
		return;
	if (!a_chateau && arbre_base() == 0x6a4 && s_rang == 0x26)	// le griffon ($2ee64 : sous terre, base $6a4, rangee $26 ; absent de
		return;									//  beast-falcon)
	if (!a_chateau && arbre_base() == 0x1c2f && !s_rang)	// (sous terre, base $1c2f rangee 0 : arret, $2ee78 ; absent de
		return;									//  beast-falcon)
	u8 t = arbre_tuile(T_GAUCHE);
	if (t == 0xb2 || t == 0xb3)
		return;
	if (a_zone == 2 && t == 0x89)				// zone 2 : la statue arrete aussi ($2eeba)
		return;
	if (obstacle_bloque(-1))					// obstacle ($2ef4c : chateau, tonneau de la zone 2)
		return;
	if (!a_chateau && !s_rang && a_x < 17)
	{
		a_sortie = true;
		return;
	}
	a_x -= 2;
	if (--s_fond_p < 0)
		s_fond_p = 319;
}

// Sol sous les pieds (sub_2fd32), d rangees de plus : vrai si le heros tombe
static bool arbre_vide(s16 d)
{
	if (s_rang + d > SO_RANGEES - 7)
		return false;
	u8 t5 = arbre_tuile(T_BAS + SO_RANGEES + d), t4 = arbre_tuile(T_BAS + d);
	bool v5 = tuile_vide(t5), v4 = tuile_vide(t4);
	if (v5 && t5 >= 0x32)
		a_trou = 1;
	s16 dx = a_x - ((a_x + 15) & -32);
	if (dx <= 0)
		return v4;
	if (dx >= 8)
		return v5;
	return v4 && v5;
}

// Debut de la chute (sub_2fdf4, sub_2fe2e) : hauteur en rangees jusqu'au sol ; au-dela de 5 rangees, energie - 3
// par rangee (le double sur un trou), energie 6 (mort) pres de l'entree (base <= $625)
static void arbre_tombe()
{
	a_echelle = a_approche = a_pas = a_quitte = a_monte = a_descend = demi_tour = 0;
	heros_img = 1;
	s16 k = 1;
	while (arbre_vide(k))
		k++;
	a_chute_lignes = 25 * k;
	a_cible = 0;
	s16 deg = k - 5;
	if (a_zone == 6)							// zone 6 du chateau : ni degats ni bruit ($2fe9e, $2ff54)
		deg = 0;
	if (deg > 0)
	{
		deg *= 3;
		if (arbre_base() <= 0x625)
		{
			a_cible = 6;
			deg = 0;
		}
		else
			a_cible = energie - deg;
	}
	else
		deg = 0;
	if (a_trou)
	{
		a_cible -= deg;
		a_trou = 0;
	}
	a_chute_pas = a_atterri ? 25 : 0;
	a_chute = 1;
}

static void arbre_chute()						// un tick de chute (sub_2feda)
{
	s16 p = a_chute_pas++;
	s16 dy = p < 50 ? fosse_marche[p] : 5;
	if (!dy)
		return;
	if (dy > a_chute_lignes)
		dy = a_chute_lignes;
	a_chute_lignes -= dy;
	s_sous += dy;
	while (s_sous >= 25)
	{
		s_sous -= 25;
		s_rang++;
	}
	if (a_chute_lignes)
		return;
	a_chute = 0;
	heros_img = H_DEBOUT;
	anim_cpt = 1;
	if (a_cible)
		energie = a_cible < 7 ? 7 : a_cible;
}

// Approche de l'echelle : a moins de 4 pas a gauche ou 3 a droite de sa place (a_x = 32 x colonne) ; un pas par tick
static bool arbre_echelle_test()
{
	s16 d = ((a_x + 15) & -32) - a_x;
	if (d < -8 || d > 6)
		return false;
	a_pas = d >> 1;
	a_approche = 1;
	p_cpt = 3;
	heros_img = H_TROIS_QUARTS;
	return true;
}

static void echelle_image() { heros_img = H_ECHELLE + p_img - 26; }

static void echelle_bas()						// images 26-30 en aller-retour (sub_2e52e)
{
	if (--p_cpt)
		return echelle_image();
	p_cpt = ECHELLE_TICKS;
	if (p_sens)
	{
		if (++p_img == 31)
		{
			p_sens = 0;
			p_img = 30;
		}
	}
	else if (--p_img == 25)
	{
		p_sens = 1;
		p_img = 26;
	}
	echelle_image();
}

static void echelle_haut()						// ($2e0ce)
{
	if (--p_cpt)
		return echelle_image();
	p_cpt = ECHELLE_TICKS;
	if (!p_sens)
	{
		if (++p_img == 31)
		{
			p_sens = 1;
			p_img = 30;
		}
	}
	else if (--p_img == 25)
	{
		p_sens = 0;
		p_img = 26;
	}
	echelle_image();
}

// 4 octets : jeu de couleurs des bandes 0-2 (-1 : inchange) ; priorite du heros, ou limite des bandes 0 et 1
static void arbre_couleurs(const s8 *c)
{
	for (s16 k = 0; k < 3; k++)
		if (c[k] >= 0)
			a_bandes[k] = c[k];
	if (c[3] == A_LIM75 || c[3] == A_LIM30)
		BANDES_Y[0] = Y_DECOR + (c[3] == A_LIM75 ? 75 : 30);
	else if (c[3])
		heros_derriere = c[3] == A_DERRIERE;
}

// carte et tuiles de la zone ($382e0) ; 2 et 3 : celles du puits
static void arbre_zone1()
{
	a_zone = 1;
	a_coldec = a_basedec = 0;
	zone_tuiles(0);
}

static void arbre_zone2()
{
	a_zone = 2;
	a_coldec = ARBRE_Z2_COLS;
	a_basedec = ARBRE_Z2_BASE;
	zone_tuiles(1);
}

static void arbre_zone3()						// ($30fea)
{
	mon_coups = 0;
	arbre_zone2();
	a_zone = 3;
}

// statue de la zone 2 (tuiles $80-$89), colonnes 5-6, rangees 13-17 ($382ec) ; posee a la premiere entree
static u8 statue_orig[10];
static void statue_poser(bool poser)
{
	for (s16 k = 0; k < 5; k++)
		for (s16 c = 0; c < 2; c++)
		{
			s16 i = (5 + c) * SO_RANGEES + 13 + k;
			if (poser)
				statue_orig[5 * c + k] = carte[i];
			carte_ecrire(i, poser ? (u8)(0x80 + 5 * c + k) : statue_orig[5 * c + k]);
		}
}

// vers la zone 2 (loc_31086) : premiere fois, statue, monstre, morceau 3 (pas encore), couleurs $3beba (bandes 0-1 :
// celles du monstre) ; sinon couleurs $3bee4 / $3bf0e ; heros devant le premier plan
static void arbre_vers_zone2()
{
	arbre_zone2();
	heros_img = 0;
	heros_derriere = 0;
	static const s8 c1[4] = { A_Z2E, A_Z2E, A_K, 0 }, c2[4] = { A_Z2R, A_Z2B, A_K, 0 };
	if (a_totem)
		return arbre_couleurs(c2);
	a_totem = 1;
	statue_poser(true);
	musique(3);									// ($31142)
#ifndef SANS_MONSTRE							// (test : comme la copie de travail de beast-falcon)
	mon_x = MON2_DEPART;						// ($37e72)
#endif
	mon_coups = mon_idx = mon_cpt = mon_v = 0;
#ifdef MON_COUPS								// (test : projectiles deja recus, 18 : abattu au suivant)
	mon_coups = MON_COUPS;
#endif
	arbre_couleurs(c1);
}

static void arbre_vers_zone1()					// (loc_30f2c) : couleurs $42398 partout, heros devant
{
	arbre_zone1();
	heros_img = 0;
	static const s8 c[4] = { A_S, A_S, A_S, A_DEVANT };
	arbre_couleurs(c);
}

static const s16 ARBRE_ZONE2_BASE = 0x8ce, ARBRE_ZONE2_RETOUR = 0x1be6, ARBRE_ZONE2_RANG = 0xc;
static const s16 ARBRE_ZONE3_RANG = 0x1c, ARBRE_ZONE3_BASE = 0x1fd6, ARBRE_ZONE3_RETOUR = 0x1fb6;

// --- le puits (loc_28b5a ; beast-falcon puits.i) : il fait partie du reseau des souterrains (zone 3, carte du puits,
// colonne 81) ; fond noir, couleurs $5afac ; le heros reste en x 140, y 101, sur l'echelle, et le puits defile.
// Echelle : bas ou haut tenu, 1 ligne par tick ; tous les 25 ticks, une rangee ; a chaque bord de rangee, la suite n'est
// permise que si la tuile de la colonne 81 + 4, rangee + 6 (bas) ou + 5 (haut) est une echelle ; en bas : arret. En haut,
// haut : sortie (vers la plaine ; ici : retour au depart). Porte du bas : ouverte depuis la zone 3 avec la 2e cle, elle
// mene en bas du puits ; en bas, gauche avec la porte ouverte : retour en zone 3 devant la porte.
// (le STE montre 16 px de plus de chaque cote que l'original : le puits est vu PUITS_DEC px plus a droite, le heros
//  dessine d'autant plus a gauche, pour que la colonne 80 de la carte, un mur absent de l'original, reste hors de
//  l'ecran ; choix du proprietaire, 2026-10-16 : avant, deux marges noires dessinees comme objets, ~1,3 VBL par image)
static const s16 PUITS_DEC = 16;
static const s16 PUITS_COL0 = 81, PUITS_X0 = PUITS_COL0 * 32 - 15, PUITS_BAS = 0xc7 - 0xa9, PORTE_BAS_BASE = 0x2106;

static void puits_mode()
{
	a_puits = 1;
	arbre_zone3();								// (carte et tuiles du puits)
	s_sous = 0;
	static const s8 c[4] = { A_PUITS, A_PUITS, A_PUITS, A_LIM75 };	// couleurs $5afac partout ; fond noir (rendu)
	arbre_couleurs(c);
	heros_derriere = 0;
	m_actif = 0;								// (ni creatures ni ennemis dans le puits)
	eb_vider();
	saut = saut_avant = accroupi = poing = pied = montee = demi_tour = 0;
	a_echelle = a_approche = a_quitte = a_chute = 0;
	heros_y = SO_HEROS_Y;
	p_img = 30;
	p_sens = 0;
	p_cpt = ECHELLE_TICKS;
	echelle_image();
}

static void puits_porte()						// porte du bas (loc_1ea76) : en bas du puits, sur l'echelle, morceau 4
{
	musique(4);
	s_rang = PUITS_BAS;
	puits_mode();
}

static void puits_vers_zone3()					// retour en zone 3 devant la porte du bas (loc_1e9b4) : debout, regard a gauche,
{												//  morceau 2, couleurs $5af9e partout, barriere effacee
	a_puits = 0;
	arbre_zone3();
	a_x = 2 * (PORTE_BAS_BASE - ARBRE_BASE0 - ARBRE_Z2_BASE);
	s_rang = 0x33;
	s_sous = 0;
	a_ycam = 25 * s_rang;
	static const s8 c[4] = { A_Z, A_Z, A_Z, 0 };
	arbre_couleurs(c);
	barriere_carte();
	heros_y = SO_HEROS_Y;
	direction = -1;
	heros_img = 0;
	anim_cpt = 1;
	musique(2);
}

static bool puits_echelle(s16 d)				// tuile de la colonne 81 + 4, rangee + d : une echelle ?
{
	return echelle_tuile(carte[(PUITS_COL0 + 4) * SO_RANGEES + s_rang + d]);
}

static void puits_tick(u8 j)					// un tick dans le puits
{
	if (!s_sous && s_rang == PUITS_BAS && porte_basse && (j & J_GAUCHE))	// en bas, gauche, porte ouverte : retour en
		return puits_vers_zone3();												//  zone 3 (loc_2ec1a, sub_2ebf6)
	if (j & J_BAS)
	{
		if (!s_sous && (s_rang == PUITS_BAS || !puits_echelle(6)))	// au fond : arret (sub_2e72a)
			return;
		echelle_bas();
		if (++s_sous == 25)
		{
			s_sous = 0;
			s_rang++;
		}
		return;
	}
	if (!(j & J_HAUT))
		return;
	if (!s_sous)
	{
		if (!s_rang)							// en haut : sortie
		{
			a_sortie = true;
			return;
		}
		if (!puits_echelle(5))
			return;
	}
	echelle_haut();
	if (--s_sous < 0)
	{
		s_sous = 24;
		s_rang--;
	}
}

static bool arbre_passages()					// passages entre les zones (loc_31d8e, loc_31dc6 ; loc_30fb0, loc_3105e) ;
{												//  vrai : rien d'autre dans ce tick (porte du bas)
	s16 b = arbre_base();
	if (s_rang == 0x33 && b == PORTE_BAS_BASE + 1)	// porte du bas (loc_31d54) : avec la 2e cle, ouverte (icone effacee) ;
	{												//  ouverte : vers le bas du puits (loc_1ea76)
		if (cle2)
			porte_basse = 1;
		if (porte_basse)
		{
			puits_porte();
			return true;
		}
	}
	if (s_rang == ARBRE_ZONE2_RANG)
	{
		if (b == ARBRE_ZONE2_BASE && a_zone != 2)
			arbre_vers_zone2();
		else if (b == ARBRE_ZONE2_RETOUR && a_zone != 1)
			arbre_vers_zone1();
	}
	else if (s_rang == ARBRE_ZONE3_RANG)
	{
		if (b == ARBRE_ZONE3_BASE && a_zone != 3)
		{
			arbre_zone3();
			heros_img = 0;
		}
		else if (b == ARBRE_ZONE3_RETOUR && a_zone != 2)
		{
			arbre_zone2();
			heros_img = 0;
		}
	}
	return false;
}

// a chaque tick s'il existe (pas sur une echelle ni en tombant, $32360) : vitesse par phases (table $30948 : vitesse,
// ticks ; au-dela, la derniere) ; d = x - camera : dessine si d < $b0 (x 145 + d, lignes 0-149), d <= 0 : energie 0
// (mort), plus d'avance (compteur 10000) ; 19 projectiles : il explose ($30b52)
static void monstre_mort();
static void arbre_monstre()
{
	static const s16 mon2_table[][2] = { { -1, 300 }, { 1, 220 }, { -1, 190 }, { 1, 160 }, { -1, 1000 } };
	mon_vis = 0;
	if (!mon_x)
		return;
	if (mon_coups >= MON2_COUPS)
		return monstre_mort();
	if (a_echelle || a_chute)
		return;
	if (--mon_cpt < 0)							// phase suivante ($30a14)
	{
		mon_v = mon2_table[mon_idx][0];
		mon_cpt = mon2_table[mon_idx][1];
		if (mon_idx != 4)
			mon_idx++;
	}
	mon_x += mon_v;
	s16 d = mon_x - (a_x + 468 + (a_zone == 2 ? ARBRE_Z2_CAM : 0));	// (camera de la zone 2 seulement)
	if (d >= 0xb0)
		return;
	if (d <= 0)
	{
		energie = 0;							// rattrape : mort ($30a66)
		if (mon_v != 1)
			mon_x++;
		mon_v = 0;
		mon_cpt = 10000;
	}
	mon_d = d;
	mon_vis = 1;
}

// eclats de l'explosion (x, y, sens : image k ou 6 - k) depuis le coin
static const s16 monstre_eclats[] = { 0,4,0, 0,41,1, 0,79,0, 0,116,1, 32,12,1, 32,50,0, 32,82,1, 32,114,0,	// ($30da8)
	64,0,0, 64,36,1, 64,74,0, 64,106,1, 96,6,1, 96,38,0, 96,76,1, 96,116,0, 128,1,0, 128,43,1, 128,80,0, 128,118,1 };
static const s16 statue_eclats[] = { 0,30,0, 0,60,1, 0,96,0, 32,35,1, 32,69,0, 32,104,1 };	// ($30df8)

// fin de l'explosion du monstre (sub_30bb8, loc_30d64) : l'objet en main est perdu, le monstre et la statue
// disparaissent, heros devant, couleurs $5af9e, puis bande 1 en $3bf0e, morceau 2 (pas encore)
static void monstre_fin()
{
	mon_x = mon_coups = 0;
	arme = 0;
	for (s16 k = 0; k < 5; k++)					// la statue disparait ($44f34-$44f73)
		for (s16 c = 0; c < 2; c++)
			carte_ecrire((5 + c) * SO_RANGEES + 13 + k, 0);
	zone_tuiles(1);								// (cellules deja a l'ecran : tout recomposer)
	heros_derriere = 0;
	static const s8 c[4] = { A_Z, A_Z2B, A_K, 0 };
	arbre_couleurs(c);
	musique(2);
}

// mort du monstre (loc_30b8a, au 19e projectile) : plus d'eclair, bandes 0-1 en couleurs $5b00e, jeu arrete pendant
// l'explosion (20 eclats depuis le monstre, table $30da8, et 6 sur la statue, $30df8), puis monstre_fin
static void monstre_mort()
{
	a_eclair = 0;
	eclair_blanc = false;
	static const s8 c[4] = { A_GARDE, A_GARDE, A_K, 0 };
	arbre_couleurs(c);
	g_x = (mon_x + MON2_X + 239) & -16;			// coin : le monstre (x 145 + d), ligne 0 (x du systeme B : x ecran + camera
	g_y = 0;									//  + 239)
	g_x2 = (5 * 32 + 1216 + 1 + 10468 + 239) & -16;	// la statue : colonne 5 de la carte
	g_y2 = 0;
	g_eclats = monstre_eclats;
	g_n = 19;
	g_eclats2 = statue_eclats;
	g_n2 = 5;
	g_fin = monstre_fin;
	g_expl = GARDIEN_EXPL;
	mon_vis = 0;
}

// coup sur le monstre ($2ce56 debout, $2d638 accroupi, $2daf2 pied saute), a portee p : 0 pas de monstre, 1 monstre hors
// de portee (le coup ne touche rien d'autre, sauf le pied), 2 touche (eclair, son $385, plus de tests du coup)
static s16 monstre2_coup(s16 p)
{
	if (!mon_x)
		return 0;
	if (mon_x - arbre_camera() > p)
		return 1;
	poing_tests = 0;
	a_eclair = GARDIEN_ECLAIR;
	bruit(0x385);
	return 2;
}

// levier de la zone 2 (groupe 10 du systeme B : base $1dff, rangee 6, emplacement 0) : leve (script $44be8) ou baisse
// ($44bfc), $382df. Un coup de poing debout vers la gauche en zone 2, rangee 6, base <= $1dbc le change (son $303 ; le
// coup ne sert a rien d'autre ; le levier n'a pas a etre a portee). Baisse, il coupe la bulle d'energie qui retient
// l'objet de la zone 3 (groupe 6, base $1c4f rangee $24, l'objet x $1cc1 a y 116) : en passant la base $1c50 rangee $24
// (pas sur une echelle), la bulle disparait (emplacements 0-1) et l'objet descend a y $a0 (loc_31e7a) ; a la base
// $1dfe rangee 6, le levier reapparu est montre baisse (loc_31eaa)
static void levier_image()						// le levier (emplacement 0, s'il y est) montre leve ou baisse
{
	eb_t &e = enb[0];
	s16 leve = aw(ob_enb + 16), baisse = aw(ob_enb + 18);
	if (!e.actif || (e.rang != leve && e.rang != baisse))
		return;
	s16 r = levier ? baisse : leve;
	e.rang = r;
	const u8 *sc = enb_scripts();
	while (r--)
		sc += 2 + EB_ETAPE * aw(sc);
	e.script = sc + 2;
	e.pas = 0;
	e.cpt = aw(e.script + 6);
	e.rep[0] = e.rep[1] = e.rep[2] = e.rep[3] = 0;
}

static bool levier_coup()						// coup de poing debout vers la gauche : vrai s'il a servi au levier
{
	if (a_zone != 2 || s_rang != 6 || arbre_base() > 0x1dbc)
		return false;
	poing_tests = 0;							// (un seul changement par coup : $382be)
	bruit(0x303);
	levier ^= 1;
	levier_image();
	return true;
}

static void arbre_levier()						// a chaque tick : effets du levier baisse (loc_31e7a, loc_31eaa)
{
	if (!levier)
		return;
	s16 b = arbre_base();
	if (s_rang == 6 && b == 0x1dfe)
		return levier_image();
	if (a_echelle || s_rang != 0x24 || b != 0x1c50)
		return;
	if (m_actif && aw(m_fiche + 2) == 0x1cc1)	// l'objet descend
		m_y = 0xa0;
	enb[0].actif = enb[1].actif = 0;			// plus de bulle
}

// gardien de la zone 3 (systeme B, groupe de la base $1fd3 rangee $33 : le dragon rouge en emplacement 0, sa flamme en
// 1). Seul le dragon est touche par le coup de poing debout (poing_touche, $2cfe8) : eclair, et un coup compte avec
// l'objet de la zone 3 en main. Au 20e coup, en rangee $33 (loc_31ef6, loc_30e52) : le jeu s'arrete pendant
// l'explosion (premier plan efface, 15 eclats, 7 images de 4 ticks : sub_30bb8), puis la barriere s'ouvre ($382ee,
// colonne 81 de la carte effacee), l'objet n'est plus en main, morceau 2 (pas encore) ; les bandes 0 et 1 gardent les
// couleurs $5b00e. Une fois mort, il ne revient plus (base $1fd4).
static const s16 gardien_eclats[] = { 0,4,0, 0,41,1, 0,79,0, 32,12,1, 32,50,0, 32,82,1, 64,0,0, 64,36,1,	// ($30ef0)
	64,74,0, 96,6,1, 96,38,0, 96,76,1, 128,1,0, 128,43,1, 128,80,0 };

static void barriere_carte()					// barriere effacee de la carte du puits ($460e0 : colonne 81, rangees 53-56)
{
	if (barriere_effacee)
		return;
	barriere_effacee = true;
	for (s16 k = 0; k < 4; k++)
	{
		barriere_orig[k] = carte[81 * SO_RANGEES + 53 + k];
		carte_ecrire(81 * SO_RANGEES + 53 + k, 0);
	}
}

static void gardien_fin()						// fin de l'explosion du gardien
{
	barriere_ouverte = 1;
	gardien_coups = 0;
	arme = 0;
	enb[0].actif = enb[1].actif = 0;
	barriere_carte();
	zone_tuiles(1);								// (cellules deja a l'ecran : tout recomposer)
	musique(2);
}

static void arbre_gardien()
{
	if (s_rang != 0x33)
		return;
	if (barriere_ouverte && arbre_base() == 0x1fd4)
		enb[0].actif = enb[1].actif = 0;
	if (gardien_coups != 20)
		return;
	const eb_t &e = enb[0];						// coin de l'explosion : le dragon a sa hauteur dressee (lignes au-dessus
	g_x = e.x & -16;							//  selon l'etape, loc_30e52)
	s16 d = e.pas == 0 || e.pas == 5 ? 26 : e.pas == 3 || e.pas == 4 ? 0 : 20;
	g_y = e.y - d;
	g_expl = GARDIEN_EXPL;
	g_eclats = gardien_eclats;
	g_n = 14;
	g_n2 = -1;
	g_fin = gardien_fin;
	a_eclair = 0;
	eclair_blanc = false;
	static const s8 c[4] = { A_GARDE, A_GARDE, A_K, 0 };
	arbre_couleurs(c);
}

static void arbre_eclair()						// (sub_3617e) : bandes 0 et 1 blanches 2 ticks, puis leurs couleurs
{
	s16 d = a_eclair;
	if (!d)
		return;
	a_eclair--;
	if (d == GARDIEN_ECLAIR)
		eclair_blanc = true;
	else if (d == 2)
		eclair_blanc = false;
}

static void arbre_points()						// points de passage (sub_3664a) : couleurs des bandes
{
	s16 b = arbre_base();
	s16 sens = direction < 0 ? -1 : 1;
	for (const point_t *p = a_zone == 2 ? arbre_table2 : a_zone == 3 ? arbre_table3 : arbre_table; p->base >= 0; p++)
		if (p->rang == s_rang && (p->base == b || (p->av == sens && p->base - 16 * sens == b)))
		{
			arbre_couleurs(sens < 0 ? p->g : p->d);
			return;
		}
	if (a_zone == 3)							// zone 3, rangee $33 : morceau 3 a la base $1fe9, 2 a $1f90 ($3682a)
	{
		if (s_rang == 0x33)
		{
			if (a_musique != 3 && b == 0x1fe9)
				musique(3);
			else if (a_musique == 3 && b == 0x1f90)
				musique(2);
		}
		return;
	}
	if (a_zone != 1 || s_rang != 0x26)			// zone 1, rangee $26 ($3667a) : bruitage $301 en deca de la base $722 (si
		return;									//  l'etape de depart de l'emplacement 0 du systeme B, $37eac, est nulle ;
	if (b <= 0x722 && !eb0_etape)				//  l'original teste aussi l'octet $37ed2 de cet emplacement, pas suivi ici) ;
		bruit(0x301);							//  morceau 3 a la base $712, 2 a $7b4, tant que la boule n'est pas brisee
	if (boule_brisee)							//  ($382e8 ; absent de beast-falcon : apres le bris, la musique repassait
		return;									//  au morceau 3 puis au 2 en repartant a droite)
	if (a_musique != 3)
	{
		if (b == 0x712)
			musique(3);
	}
	else if (b == 0x7b4)
		musique(2);
}

static void echelle_tick(u8 j)					// sur l'echelle ($37c4a)
{
	bool monte = a_monte != 0;
	if (!monte && (j & J_HAUT))
		monte = s_sous || echelle_tuile(arbre_tuile(T_HAUT));	// au bord d'une rangee : echelle au-dessus ?
	if (monte)
	{
		echelle_haut();
		if (--s_sous < 0)
		{
			s_sous = 24;
			s_rang--;
		}
		if (a_monte)
			a_monte--;
		return;
	}
	if (j & J_HAUT)								// haut sans echelle au-dessus : rien
		return;
	bool desc = a_descend != 0;
	if (!desc && (j & J_BAS))
		desc = s_sous || echelle_tuile(arbre_tuile(T_BAS));
	if (desc)
	{
		echelle_bas();
		if (++s_sous == 25)
		{
			s_sous = 0;
			s_rang++;
		}
		if (a_descend)
			a_descend--;
		return;
	}
	if (j & J_BAS)
		return;
	s16 d = (j & J_DROITE) ? 1 : (j & J_GAUCHE) ? -1 : 0;	// gauche ou droite : quitter l'echelle (loc_2ec1a)
	if (!d)
		return;
	if (s_sous < 13)
	{
		if (!sol_tuile(arbre_tuile(T_BAS)))		// sol sous les pieds (tuiles $a4-$aa) ?
			return;
		a_monte = s_sous;						// pas encore au bord : on finit de monter
		if (a_monte)
			return;
		direction = d;							// descente de l'echelle (loc_2ec98)
		a_echelle = 0;
		a_quitte = 1;
		p_cpt = 1;
		heros_img = H_FACE;
		return;
	}
	if (sol_tuile(arbre_tuile(T_BAS2)))		// plus pres de la rangee suivante : on finit de descendre
		a_descend = 25 - s_sous;
}

// Scripts de test (comme ARBRE_SCRIPT de beast-falcon, src/beast.s) : (fin exclue, joystick), sur a_ticks
#if AUTOTEST == 7
#ifndef ARBRE_SCRIPT
#define ARBRE_SCRIPT 1
#endif
#if ARBRE_SCRIPT == 1
// a droite jusqu'a l'echelle de la colonne 14, descente, un pas a droite (le tronc arrete ensuite le heros), retour,
// remontee, a gauche jusqu'a la sortie (saut en route)
static const u16 arbre_script[] = { 30, 0, 174, J_DROITE, 190, 0, 400, J_BAS, 410, 0, 412, J_DROITE, 425, 0, 433, J_DROITE,
	440, 0, 453, J_GAUCHE, 460, 0, 680, J_HAUT, 690, 0, 692, J_GAUCHE, 700, 0, 800, J_GAUCHE, 803, J_GAUCHE | J_HAUT,
	1000, J_GAUCHE, 0 };
#endif
#if ARBRE_SCRIPT == 3
// (depart -DARBRE_X=128 -DARBRE_RANG=30) : a gauche jusqu'a la chute dans la fosse aux piques, puis gauche, droite, saut
static const u16 arbre_script[] = { 30, 0, 120, J_GAUCHE, 300, 0, 340, J_GAUCHE, 400, J_DROITE, 403, J_HAUT, 500, 0, 0 };
#endif
#if ARBRE_SCRIPT == 4
// (depart -DARBRE_X=128 -DARBRE_RANG=30) : chute dans la fosse, tout a gauche, tout a droite, sauts dans les deux sens
static const u16 arbre_script[] = { 30, 0, 120, J_GAUCHE, 300, 0, 600, J_GAUCHE, 1000, J_DROITE, 1005, J_DROITE | J_HAUT,
	1100, J_DROITE, 1200, J_GAUCHE, 1205, J_GAUCHE | J_HAUT, 1500, J_GAUCHE, 0 };
#endif
#if ARBRE_SCRIPT == 5
// coups : poing debout, poing accroupi, saut et coup de pied, saut en avant et coup de pied (ARBRE_SCRIPT=30 ajoute a
// une copie de beast-falcon pour la comparaison)
static const u16 arbre_script[] = { 30, 0, 60, J_FEU, 80, 0, 120, J_BAS, 140, J_BAS | J_FEU, 160, J_BAS, 180, 0,
	200, J_HAUT, 205, J_HAUT | J_FEU, 230, 0, 260, J_DROITE | J_HAUT, 265, J_DROITE | J_HAUT | J_FEU, 300, 0, 0 };
#endif
#if ARBRE_SCRIPT == 6
// (depart -DARBRE_X=128 -DARBRE_RANG=30) : chute dans la fosse aux piques, mort (ARBRE_SCRIPT=31 de la copie)
static const u16 arbre_script[] = { 30, 0, 120, J_GAUCHE, 400, 0, 0 };
#endif
#if ARBRE_SCRIPT == 7
// cle de l'arbre (depart -DARBRE_X=240 -DARBRE_RANG=46) : saut du trou, prise (script 5 de beast-falcon)
static const u16 arbre_script[] = { 30, 0, 75, J_GAUCHE, 78, J_GAUCHE | J_HAUT, 200, J_GAUCHE, 0 };
#endif
#if ARBRE_SCRIPT == 8
// idem, puis a droite : chute dans le trou, potion (script 6 de beast-falcon)
static const u16 arbre_script[] = { 30, 0, 75, J_GAUCHE, 78, J_GAUCHE | J_HAUT, 150, J_GAUCHE, 160, 0, 430, J_DROITE, 0 };
#endif
#if ARBRE_SCRIPT == 9
// a droite (creature verte de la rangee $33 : SOUTERCB)
static const u16 arbre_script[] = { 10, 0, 60, J_DROITE, 0 };
#endif
#if ARBRE_SCRIPT == 10
// chenille (depart -DARBRE_X=100 -DARBRE_RANG=13) : a droite jusqu'a elle, coup de poing accroupi, puis a droite
// (script 8 de beast-falcon)
static const u16 arbre_script[] = { 30, 0, 170, J_DROITE, 175, 0, 179, J_BAS, 200, J_BAS | J_FEU, 260, J_BAS, 280, 0,
	400, J_DROITE, 0 };
#endif
#if ARBRE_SCRIPT == 11 || ARBRE_SCRIPT == 13
// guerriers venant de droite (depart -DARBRE_X=320 -DARBRE_RANG=30, couloir des guerriers) : a droite, puis coups de
// poing et pas a droite en alternance ; 13 : le meme depuis -DARBRE_X=164 -DARBRE_RANG=46 (gouttes)
static const u16 arbre_script[] = { 30, 0, 60, J_DROITE, 150, 0, 160, J_FEU, 170, 0, 180, J_DROITE, 200, J_FEU, 210, 0, 220, J_DROITE, 240, J_FEU, 250, 0, 260, J_DROITE, 280, J_FEU, 290, 0, 300, J_DROITE, 320, J_FEU, 330, 0, 340, J_DROITE, 360, J_FEU, 370, 0, 380, J_DROITE, 400, J_FEU, 410, 0, 420, J_DROITE, 440, J_FEU, 450, 0, 460, J_DROITE, 480, J_FEU, 490, 0, 500, J_DROITE, 520, J_FEU, 530, 0, 540, J_DROITE, 560, J_FEU, 570, 0, 580, J_DROITE, 600, J_FEU, 610, 0, 620, J_DROITE, 640, J_FEU, 650, 0, 660, J_DROITE, 680, J_FEU, 690, 0, 700, J_DROITE, 720, J_FEU, 730, 0, 740, J_DROITE, 760, J_FEU, 770, 0, 780, J_DROITE, 800, J_FEU, 810, 0, 820, J_DROITE, 840, J_FEU, 850, 0, 860, J_DROITE, 880, J_FEU, 890, 0, 900, J_DROITE, 920, J_FEU, 930, 0, 940, J_DROITE, 960, J_FEU, 970, 0, 980, J_DROITE, 1100, 0, 0 };
#endif
#if ARBRE_SCRIPT == 12
// guerriers venant de gauche (depart -DARBRE_X=800 -DARBRE_RANG=38, entre le teleporteur et la boule du griffon) :
// pas a gauche et coups de poing en alternance, puis coups de poing
static const u16 arbre_script[] = { 30, 0, 100, J_GAUCHE, 110, J_FEU, 120, 0, 130, J_GAUCHE, 140, J_FEU, 150, 0, 160, J_GAUCHE, 170, J_FEU, 180, 0, 190, J_GAUCHE, 200, J_FEU, 210, 0, 220, J_GAUCHE, 230, J_FEU, 240, 0, 250, J_GAUCHE, 260, J_FEU, 270, 0, 280, J_GAUCHE, 290, J_FEU, 300, 0, 310, J_GAUCHE, 320, J_FEU, 330, 0, 340, J_GAUCHE, 350, J_FEU, 360, 0, 370, J_GAUCHE, 380, J_FEU, 390, 0, 400, J_GAUCHE, 410, J_FEU, 420, 0, 430, J_GAUCHE, 440, J_FEU, 450, 0, 460, J_GAUCHE, 470, J_FEU, 480, 0, 490, J_GAUCHE, 500, J_FEU, 510, 0, 520, 0, 530, J_FEU, 540, 0, 550, 0, 560, J_FEU, 570, 0, 580, 0, 590, J_FEU, 600, 0, 610, 0, 620, J_FEU, 630, 0, 640, 0, 650, J_FEU, 660, 0, 670, 0, 680, J_FEU, 690, 0, 700, 0, 710, J_FEU, 720, 0, 730, 0, 740, J_FEU, 750, 0, 760, 0, 770, J_FEU, 780, 0, 790, 0, 800, J_FEU, 810, 0, 820, 0, 830, J_FEU, 840, 0, 850, 0, 860, J_FEU, 870, 0, 880, 0, 890, J_FEU, 900, 0, 910, 0, 920, J_FEU, 930, 0, 940, 0, 950, J_FEU, 960, 0, 970, 0, 980, J_FEU, 990, 0, 0 };
#endif
#if ARBRE_SCRIPT == 14
// boule du griffon (depart -DARBRE_X=552 -DARBRE_RANG=38) : a gauche jusqu'a elle, puis coups de poing (8 ticks sur
// 24) jusqu'au bris, puis projectiles (script 15 de beast-falcon)
static const u16 arbre_script[] = { 30, 0, 140, J_GAUCHE, 160, 0, 168, J_FEU, 184, 0, 192, J_FEU, 208, 0, 216, J_FEU, 232, 0, 240, J_FEU, 256, 0, 264, J_FEU, 280, 0, 288, J_FEU, 304, 0, 312, J_FEU, 328, 0, 336, J_FEU, 352, 0, 360, J_FEU, 376, 0, 384, J_FEU, 400, 0, 408, J_FEU, 424, 0, 432, J_FEU, 448, 0, 456, J_FEU, 472, 0, 480, J_FEU, 496, 0, 504, J_FEU, 520, 0, 528, J_FEU, 544, 0, 552, J_FEU, 568, 0, 576, J_FEU, 592, 0, 600, J_FEU, 616, 0, 624, J_FEU, 640, 0, 648, J_FEU, 664, 0, 672, J_FEU, 688, 0, 696, J_FEU, 712, 0, 720, J_FEU, 736, 0, 744, J_FEU, 760, 0, 768, J_FEU, 784, 0, 792, J_FEU, 808, 0, 816, J_FEU, 832, 0, 840, J_FEU, 856, 0, 864, J_FEU, 880, 0, 888, J_FEU, 904, 0, 912, J_FEU, 928, 0, 936, J_FEU, 952, 0, 960, J_FEU, 976, 0, 984, J_FEU, 1000, 0, 1008, J_FEU, 1024, 0, 1032, J_FEU, 1048, 0, 1056, J_FEU, 1072, 0, 1080, J_FEU, 1096, 0, 1104, J_FEU, 1120, 0, 0 };
#endif
#if ARBRE_SCRIPT == 15
// teleporteur (depart -DARBRE_X=1188 -DARBRE_RANG=38, BEASTJ de beast-falcon) : a droite, puis a droite a l'arrivee
static const u16 arbre_script[] = { 30, 0, 60, J_DROITE, 200, 0, 300, J_DROITE, 0 };
#endif
#if ARBRE_SCRIPT == 16
// a gauche depuis la droite du griffon (depart -DARBRE_X=552 -DARBRE_RANG=38), jusqu'au mur de lave
static const u16 arbre_script[] = { 30, 0, 400, J_GAUCHE, 0 };
#endif
#if ARBRE_SCRIPT == 17
// passage en zone 2 et fuite (depart -DARBRE_X=1400 -DARBRE_RANG=12 ; script 7 de beast-falcon)
static const u16 arbre_script[] = { 30, 0, 55, J_DROITE, 70, 0, 400, J_GAUCHE, 0 };
#endif
#if ARBRE_SCRIPT == 18
// zone 2 : a droite en permanence (depart -DARBRE_X=1400 -DARBRE_RANG=12)
static const u16 arbre_script[] = { 30, 0, 1500, J_DROITE, 0 };
#endif
#if ARBRE_SCRIPT == 19
// monstre de la zone 2 (depart -DARBRE_X=1400 -DARBRE_RANG=12) : passage, puis coups de poing vers la droite (8 ticks
// sur 24) pendant qu'il approche (script 13 de beast-falcon)
static const u16 arbre_script[] = { 30, 0, 55, J_DROITE, 70, 0, 78, J_FEU, 94, 0, 102, J_FEU, 118, 0, 126, J_FEU, 142, 0, 150, J_FEU, 166, 0, 174, J_FEU, 190, 0, 198, J_FEU, 214, 0, 222, J_FEU, 238, 0, 246, J_FEU, 262, 0, 270, J_FEU, 286, 0, 294, J_FEU, 310, 0, 318, J_FEU, 334, 0, 342, J_FEU, 358, 0, 366, J_FEU, 382, 0, 390, J_FEU, 406, 0, 414, J_FEU, 430, 0, 438, J_FEU, 454, 0, 462, J_FEU, 478, 0, 486, J_FEU, 502, 0, 510, J_FEU, 526, 0, 534, J_FEU, 550, 0, 558, J_FEU, 574, 0, 582, J_FEU, 598, 0, 606, J_FEU, 622, 0, 630, J_FEU, 646, 0, 654, J_FEU, 670, 0, 678, J_FEU, 694, 0, 702, J_FEU, 718, 0, 726, J_FEU, 742, 0, 750, J_FEU, 766, 0, 774, J_FEU, 790, 0, 798, J_FEU, 814, 0, 822, J_FEU, 838, 0, 846, J_FEU, 862, 0, 870, J_FEU, 886, 0, 894, J_FEU, 910, 0, 918, J_FEU, 934, 0, 942, J_FEU, 958, 0, 966, J_FEU, 982, 0, 990, J_FEU, 1006, 0, 1014, J_FEU, 1030, 0, 1038, J_FEU, 1054, 0, 1062, J_FEU, 1078, 0, 1086, J_FEU, 1102, 0, 1110, J_FEU, 1126, 0, 1134, J_FEU, 1150, 0, 1158, J_FEU, 1174, 0, 1182, J_FEU, 1198, 0, 1206, J_FEU, 1222, 0, 1230, J_FEU, 1246, 0, 1254, J_FEU, 1270, 0, 1278, J_FEU, 1294, 0, 1302, J_FEU, 1318, 0, 1326, J_FEU, 1342, 0, 1350, J_FEU, 1366, 0, 1374, J_FEU, 1390, 0, 1398, J_FEU, 1414, 0, 1422, J_FEU, 1438, 0, 1446, J_FEU, 1462, 0, 1470, J_FEU, 1486, 0, 1494, J_FEU, 1510, 0, 0 };
#endif
#if ARBRE_SCRIPT == 20
// projectiles sur le monstre (meme depart, -DARBRE_ARME1) : passage, puis coups de poing rapides vers la droite
// (script 16 de beast-falcon)
static const u16 arbre_script[] = { 30, 0, 55, J_DROITE, 70, 0, 74, J_FEU, 80, 0, 84, J_FEU, 90, 0, 94, J_FEU, 100, 0, 104, J_FEU, 110, 0, 114, J_FEU, 120, 0, 124, J_FEU, 130, 0, 134, J_FEU, 140, 0, 144, J_FEU, 150, 0, 154, J_FEU, 160, 0, 164, J_FEU, 170, 0, 174, J_FEU, 180, 0, 184, J_FEU, 190, 0, 194, J_FEU, 200, 0, 204, J_FEU, 210, 0, 214, J_FEU, 220, 0, 224, J_FEU, 230, 0, 234, J_FEU, 240, 0, 244, J_FEU, 250, 0, 254, J_FEU, 260, 0, 264, J_FEU, 270, 0, 274, J_FEU, 280, 0, 284, J_FEU, 290, 0, 294, J_FEU, 300, 0, 304, J_FEU, 310, 0, 314, J_FEU, 320, 0, 324, J_FEU, 330, 0, 334, J_FEU, 340, 0, 344, J_FEU, 350, 0, 354, J_FEU, 360, 0, 364, J_FEU, 370, 0, 374, J_FEU, 380, 0, 384, J_FEU, 390, 0, 394, J_FEU, 400, 0, 404, J_FEU, 410, 0, 414, J_FEU, 420, 0, 424, J_FEU, 430, 0, 434, J_FEU, 440, 0, 444, J_FEU, 450, 0, 454, J_FEU, 460, 0, 464, J_FEU, 470, 0, 474, J_FEU, 480, 0, 484, J_FEU, 490, 0, 494, J_FEU, 500, 0, 504, J_FEU, 510, 0, 514, J_FEU, 520, 0, 524, J_FEU, 530, 0, 534, J_FEU, 540, 0, 544, J_FEU, 550, 0, 554, J_FEU, 560, 0, 564, J_FEU, 570, 0, 574, J_FEU, 580, 0, 584, J_FEU, 590, 0, 594, J_FEU, 600, 0, 604, J_FEU, 610, 0, 614, J_FEU, 620, 0, 624, J_FEU, 630, 0, 634, J_FEU, 640, 0, 644, J_FEU, 650, 0, 654, J_FEU, 660, 0, 664, J_FEU, 670, 0, 674, J_FEU, 680, 0, 684, J_FEU, 690, 0, 694, J_FEU, 700, 0, 704, J_FEU, 710, 0, 714, J_FEU, 720, 0, 724, J_FEU, 730, 0, 734, J_FEU, 740, 0, 744, J_FEU, 750, 0, 754, J_FEU, 760, 0, 764, J_FEU, 770, 0, 774, J_FEU, 780, 0, 784, J_FEU, 790, 0, 794, J_FEU, 800, 0, 804, J_FEU, 810, 0, 814, J_FEU, 820, 0, 824, J_FEU, 830, 0, 834, J_FEU, 840, 0, 844, J_FEU, 850, 0, 854, J_FEU, 860, 0, 864, J_FEU, 870, 0, 0 };
#endif
#if ARBRE_SCRIPT == 21
// monstre de la zone 2 abattu (depart -DARBRE_X=1400 -DARBRE_RANG=12, -DARBRE_ARME1) : passage, recul jusqu'a la
// statue, demi-tour, coups de poing rapides vers la droite (projectiles)
static const u16 arbre_script[] = { 30, 0, 55, J_DROITE, 70, 0, 160, J_GAUCHE, 162, 0, 164, J_DROITE, 166, 0, 170, J_FEU, 176, 0, 180, J_FEU, 186, 0, 190, J_FEU, 196, 0, 200, J_FEU, 206, 0, 210, J_FEU, 216, 0, 220, J_FEU, 226, 0, 230, J_FEU, 236, 0, 240, J_FEU, 246, 0, 250, J_FEU, 256, 0, 260, J_FEU, 266, 0, 270, J_FEU, 276, 0, 280, J_FEU, 286, 0, 290, J_FEU, 296, 0, 300, J_FEU, 306, 0, 310, J_FEU, 316, 0, 320, J_FEU, 326, 0, 330, J_FEU, 336, 0, 340, J_FEU, 346, 0, 350, J_FEU, 356, 0, 360, J_FEU, 366, 0, 370, J_FEU, 376, 0, 380, J_FEU, 386, 0, 390, J_FEU, 396, 0, 400, J_FEU, 406, 0, 410, J_FEU, 416, 0, 420, J_FEU, 426, 0, 430, J_FEU, 436, 0, 440, J_FEU, 446, 0, 450, J_FEU, 456, 0, 460, J_FEU, 466, 0, 470, J_FEU, 476, 0, 480, J_FEU, 486, 0, 490, J_FEU, 496, 0, 500, J_FEU, 506, 0, 510, J_FEU, 516, 0, 520, J_FEU, 526, 0, 530, J_FEU, 536, 0, 540, J_FEU, 546, 0, 550, J_FEU, 556, 0, 560, J_FEU, 566, 0, 570, J_FEU, 576, 0, 580, J_FEU, 586, 0, 590, J_FEU, 596, 0, 600, J_FEU, 606, 0, 610, J_FEU, 616, 0, 620, J_FEU, 626, 0, 630, J_FEU, 636, 0, 640, J_FEU, 646, 0, 650, J_FEU, 656, 0, 660, J_FEU, 666, 0, 670, J_FEU, 676, 0, 680, J_FEU, 686, 0, 690, J_FEU, 696, 0, 700, J_FEU, 706, 0, 710, J_FEU, 716, 0, 720, J_FEU, 726, 0, 730, J_FEU, 736, 0, 740, J_FEU, 746, 0, 750, J_FEU, 756, 0, 760, J_FEU, 766, 0, 770, J_FEU, 776, 0, 780, J_FEU, 786, 0, 790, J_FEU, 796, 0, 800, J_FEU, 806, 0, 810, J_FEU, 816, 0, 820, J_FEU, 826, 0, 830, J_FEU, 836, 0, 840, J_FEU, 846, 0, 850, J_FEU, 856, 0, 860, J_FEU, 866, 0, 870, J_FEU, 876, 0, 880, J_FEU, 886, 0, 890, J_FEU, 896, 0, 900, J_FEU, 906, 0, 910, J_FEU, 916, 0, 920, J_FEU, 926, 0, 930, J_FEU, 936, 0, 940, J_FEU, 946, 0, 950, J_FEU, 956, 0, 960, J_FEU, 966, 0, 970, J_FEU, 976, 0, 980, J_FEU, 986, 0, 990, J_FEU, 996, 0, 1000, J_FEU, 1006, 0, 1010, J_FEU, 1016, 0, 1020, J_FEU, 1026, 0, 1030, J_FEU, 1036, 0, 1040, J_FEU, 1046, 0, 1050, J_FEU, 1056, 0, 1060, J_FEU, 1066, 0, 1070, J_FEU, 1076, 0, 1080, J_FEU, 1086, 0, 1090, J_FEU, 1096, 0, 1100, J_FEU, 1106, 0, 1110, J_FEU, 1116, 0, 1120, J_FEU, 1126, 0, 1130, J_FEU, 1136, 0, 1140, J_FEU, 1146, 0, 1150, J_FEU, 1156, 0, 1160, J_FEU, 1166, 0, 1170, J_FEU, 1176, 0, 1180, J_FEU, 1186, 0, 1190, J_FEU, 1196, 0, 1200, J_FEU, 1206, 0, 1210, J_FEU, 1216, 0, 1220, J_FEU, 1226, 0, 1230, J_FEU, 1236, 0, 1240, J_FEU, 1246, 0, 1250, J_FEU, 1256, 0, 1260, J_FEU, 1266, 0, 1270, J_FEU, 1276, 0, 1280, J_FEU, 1286, 0, 1290, J_FEU, 1296, 0, 1300, J_FEU, 1306, 0, 1310, J_FEU, 1316, 0, 1320, J_FEU, 1326, 0, 1330, J_FEU, 1336, 0, 1340, J_FEU, 1346, 0, 1350, J_FEU, 1356, 0, 1360, J_FEU, 1366, 0, 1370, J_FEU, 1376, 0, 1380, J_FEU, 1386, 0, 1390, J_FEU, 1396, 0, 1400, J_FEU, 1406, 0, 1410, J_FEU, 1416, 0, 1420, J_FEU, 1426, 0, 1430, J_FEU, 1436, 0, 1440, J_FEU, 1446, 0, 1450, J_FEU, 1456, 0, 1460, J_FEU, 1466, 0, 1470, J_FEU, 1476, 0, 1480, J_FEU, 1486, 0, 1490, J_FEU, 1496, 0, 1500, J_FEU, 1506, 0, 1510, J_FEU, 1516, 0, 1520, J_FEU, 1526, 0, 1530, J_FEU, 1536, 0, 1540, J_FEU, 1546, 0, 1550, J_FEU, 1556, 0, 1560, J_FEU, 1566, 0, 0 };
#endif
#if ARBRE_SCRIPT == 22
static const u16 arbre_script[] = { 30, 0, 9999, J_GAUCHE, 0 };	// a gauche en permanence (script 39 de la copie de travail)
#endif
#if ARBRE_SCRIPT == 23
static const u16 arbre_script[] = { 30, 0, 9999, J_DROITE, 0 };	// a droite en permanence (script 9 de beast-falcon)
#endif
#if ARBRE_SCRIPT == 24
// levier de la zone 2 (depart de BEASTV) : a gauche au-dela de $1dbc, coup de poing vers la gauche (baisse), puis un
// autre (leve) (script 12 de beast-falcon)
static const u16 arbre_script[] = { 30, 0, 130, J_GAUCHE, 150, 0, 160, J_FEU, 200, 0, 250, J_FEU, 280, 0, 0 };
#endif
#if ARBRE_SCRIPT == 25
// porte du bas (depart de BEASTU : -DARBRE_X=3812 -DARBRE_RANG=51 -DARBRE_ZONE=3 -DARBRE_CLE2) : a droite jusqu'a la
// porte (bas du puits), a gauche (retour), a droite, puis en haut du puits (script 11 de beast-falcon)
static const u16 arbre_script[] = { 30, 0, 80, J_DROITE, 150, 0, 160, J_GAUCHE, 220, 0, 260, J_DROITE, 300, 0, 1100, J_HAUT,
	0 };
#endif
#if ARBRE_SCRIPT == 26
// gardien (depart de BEASTR : -DARBRE_X=3212 -DARBRE_RANG=51 -DARBRE_ZONE=3 -DARBRE_ARME) : a droite jusqu'a la
// barriere, puis coups de poing (feu 8 ticks sur 24), puis a droite (script 10 de beast-falcon)
static const u16 arbre_script[] = { 30, 0, 230, J_DROITE, 238, J_FEU, 254, 0, 262, J_FEU, 278, 0, 286, J_FEU, 302, 0, 310, J_FEU, 326, 0, 334, J_FEU, 350, 0, 358, J_FEU, 374, 0, 382, J_FEU, 398, 0, 406, J_FEU, 422, 0, 430, J_FEU, 446, 0, 454, J_FEU, 470, 0, 478, J_FEU, 494, 0, 502, J_FEU, 518, 0, 526, J_FEU, 542, 0, 550, J_FEU, 566, 0, 574, J_FEU, 590, 0, 598, J_FEU, 614, 0, 622, J_FEU, 638, 0, 646, J_FEU, 662, 0, 670, J_FEU, 686, 0, 694, J_FEU, 710, 0, 718, J_FEU, 734, 0, 742, J_FEU, 758, 0, 766, J_FEU, 782, 0, 790, J_FEU, 806, 0, 814, J_FEU, 830, 0, 838, J_FEU, 854, 0, 862, J_FEU, 878, 0, 886, J_FEU, 902, 0, 910, J_FEU, 926, 0, 934, J_FEU, 950, 0, 958, J_FEU, 974, 0, 982, J_FEU, 998, 0, 1006, J_FEU, 1022, 0, 1030, J_FEU, 1046, 0, 1054, J_FEU, 1070, 0, 1078, J_FEU, 1094, 0, 1102, J_FEU, 1118, 0, 1126, J_FEU, 1142, 0, 1150, J_FEU, 1166, 0, 1174, J_FEU, 1190, 0, 1590, J_DROITE, 0 };
#endif
#if ARBRE_SCRIPT == 27
// jeu complet (module de BEASTPM, entree par le puits) : en haut, jusqu'a la sortie du puits
static const u16 arbre_script[] = { 30, 0, 3000, J_HAUT, 0 };
#endif
#if ARBRE_SCRIPT == 28
// jeu complet (module de BEASTAM, entree par la porte de l'arbre) : a gauche, jusqu'a la sortie de l'arbre
static const u16 arbre_script[] = { 30, 0, 3000, J_GAUCHE, 0 };
#endif
#if ARBRE_SCRIPT == 32
// chateau, hydre (script 20 de beast-falcon ; depart -DCHATEAU_ZONE=7 -DCHATEAU_RANG=0x3e -DCHATEAU_X=1888 -DCH_ARME=1) : a droite jusqu'a
// elle, puis tirs (feu 6 ticks sur 12)
static const u16 arbre_script[] = { 30, 0, 420, J_DROITE, 426, J_FEU, 432, 0, 438, J_FEU, 444, 0, 450, J_FEU, 456, 0, 462, J_FEU, 468, 0, 474,
	J_FEU, 480, 0, 486, J_FEU, 492, 0, 498, J_FEU, 504, 0, 510, J_FEU, 516, 0, 522, J_FEU, 528, 0, 534, J_FEU, 540,
	0, 546, J_FEU, 552, 0, 558, J_FEU, 564, 0, 570, J_FEU, 576, 0, 582, J_FEU, 588, 0, 594, J_FEU, 600, 0, 606,
	J_FEU, 612, 0, 618, J_FEU, 624, 0, 630, J_FEU, 636, 0, 642, J_FEU, 648, 0, 654, J_FEU, 660, 0, 666, J_FEU, 672,
	0, 678, J_FEU, 684, 0, 690, J_FEU, 696, 0, 702, J_FEU, 708, 0, 714, J_FEU, 720, 0, 726, J_FEU, 732, 0, 738,
	J_FEU, 744, 0, 750, J_FEU, 756, 0, 762, J_FEU, 768, 0, 774, J_FEU, 780, 0, 786, J_FEU, 792, 0, 798, J_FEU, 804,
	0, 810, J_FEU, 816, 0, 822, J_FEU, 828, 0, 834, J_FEU, 840, 0, 846, J_FEU, 852, 0, 858, J_FEU, 864, 0, 870,
	J_FEU, 876, 0, 882, J_FEU, 888, 0, 894, J_FEU, 900, 0, 1100, J_DROITE, 0 };
#endif
#if ARBRE_SCRIPT == 35
// jetpack, zone 8 (script 23 de beast-falcon ; depart -DJET_DEPART -DJET_BASE=0x2500) : a droite en tirant (feu 6
// ticks sur 12)
static const u16 arbre_script[] = { 30, 0, 36, J_DROITE | J_FEU, 42, J_DROITE, 48, J_DROITE | J_FEU, 54, J_DROITE, 60, J_DROITE | J_FEU, 66,
	J_DROITE, 72, J_DROITE | J_FEU, 78, J_DROITE, 84, J_DROITE | J_FEU, 90, J_DROITE, 96, J_DROITE | J_FEU, 102,
	J_DROITE, 108, J_DROITE | J_FEU, 114, J_DROITE, 120, J_DROITE | J_FEU, 126, J_DROITE, 132, J_DROITE | J_FEU,
	138, J_DROITE, 144, J_DROITE | J_FEU, 150, J_DROITE, 156, J_DROITE | J_FEU, 162, J_DROITE, 168, J_DROITE |
	J_FEU, 174, J_DROITE, 180, J_DROITE | J_FEU, 186, J_DROITE, 192, J_DROITE | J_FEU, 198, J_DROITE, 204, J_DROITE
	| J_FEU, 210, J_DROITE, 216, J_DROITE | J_FEU, 222, J_DROITE, 228, J_DROITE | J_FEU, 234, J_DROITE, 240,
	J_DROITE | J_FEU, 246, J_DROITE, 252, J_DROITE | J_FEU, 258, J_DROITE, 264, J_DROITE | J_FEU, 270, J_DROITE,
	276, J_DROITE | J_FEU, 282, J_DROITE, 288, J_DROITE | J_FEU, 294, J_DROITE, 300, J_DROITE | J_FEU, 306,
	J_DROITE, 312, J_DROITE | J_FEU, 318, J_DROITE, 324, J_DROITE | J_FEU, 330, J_DROITE, 336, J_DROITE | J_FEU,
	342, J_DROITE, 348, J_DROITE | J_FEU, 354, J_DROITE, 360, J_DROITE | J_FEU, 366, J_DROITE, 372, J_DROITE |
	J_FEU, 378, J_DROITE, 384, J_DROITE | J_FEU, 390, J_DROITE, 396, J_DROITE | J_FEU, 402, J_DROITE, 408, J_DROITE
	| J_FEU, 414, J_DROITE, 420, J_DROITE | J_FEU, 426, J_DROITE, 432, J_DROITE | J_FEU, 438, J_DROITE, 444,
	J_DROITE | J_FEU, 450, J_DROITE, 456, J_DROITE | J_FEU, 462, J_DROITE, 468, J_DROITE | J_FEU, 474, J_DROITE,
	480, J_DROITE | J_FEU, 486, J_DROITE, 492, J_DROITE | J_FEU, 498, J_DROITE, 504, J_DROITE | J_FEU, 510,
	J_DROITE, 516, J_DROITE | J_FEU, 522, J_DROITE, 528, J_DROITE | J_FEU, 534, J_DROITE, 540, J_DROITE | J_FEU,
	546, J_DROITE, 552, J_DROITE | J_FEU, 558, J_DROITE, 564, J_DROITE | J_FEU, 570, J_DROITE, 576, J_DROITE |
	J_FEU, 582, J_DROITE, 588, J_DROITE | J_FEU, 594, J_DROITE, 600, J_DROITE | J_FEU, 606, J_DROITE, 612, J_DROITE
	| J_FEU, 618, J_DROITE, 624, J_DROITE | J_FEU, 630, J_DROITE, 636, J_DROITE | J_FEU, 642, J_DROITE, 648,
	J_DROITE | J_FEU, 654, J_DROITE, 660, J_DROITE | J_FEU, 666, J_DROITE, 672, J_DROITE | J_FEU, 678, J_DROITE,
	684, J_DROITE | J_FEU, 690, J_DROITE, 696, J_DROITE | J_FEU, 702, J_DROITE, 708, J_DROITE | J_FEU, 714,
	J_DROITE, 720, J_DROITE | J_FEU, 726, J_DROITE, 732, J_DROITE | J_FEU, 738, J_DROITE, 744, J_DROITE | J_FEU,
	750, J_DROITE, 756, J_DROITE | J_FEU, 762, J_DROITE, 768, J_DROITE | J_FEU, 774, J_DROITE, 780, J_DROITE |
	J_FEU, 786, J_DROITE, 792, J_DROITE | J_FEU, 798, J_DROITE, 804, J_DROITE | J_FEU, 810, J_DROITE, 816, J_DROITE
	| J_FEU, 822, J_DROITE, 828, J_DROITE | J_FEU, 834, J_DROITE, 840, J_DROITE | J_FEU, 846, J_DROITE, 852,
	J_DROITE | J_FEU, 858, J_DROITE, 864, J_DROITE | J_FEU, 870, J_DROITE, 876, J_DROITE | J_FEU, 882, J_DROITE,
	888, J_DROITE | J_FEU, 894, J_DROITE, 900, J_DROITE | J_FEU, 906, J_DROITE, 912, J_DROITE | J_FEU, 918,
	J_DROITE, 924, J_DROITE | J_FEU, 930, J_DROITE, 936, J_DROITE | J_FEU, 942, J_DROITE, 948, J_DROITE | J_FEU,
	954, J_DROITE, 960, J_DROITE | J_FEU, 966, J_DROITE, 972, J_DROITE | J_FEU, 978, J_DROITE, 984, J_DROITE |
	J_FEU, 990, J_DROITE, 996, J_DROITE | J_FEU, 1002, J_DROITE, 1008, J_DROITE | J_FEU, 1014, J_DROITE, 1020,
	J_DROITE | J_FEU, 1026, J_DROITE, 1032, J_DROITE | J_FEU, 1038, J_DROITE, 1044, J_DROITE | J_FEU, 1050,
	J_DROITE, 1056, J_DROITE | J_FEU, 1062, J_DROITE, 1068, J_DROITE | J_FEU, 1074, J_DROITE, 1080, J_DROITE |
	J_FEU, 1086, J_DROITE, 1092, J_DROITE | J_FEU, 1098, J_DROITE, 1104, J_DROITE | J_FEU, 1110, J_DROITE, 1116,
	J_DROITE | J_FEU, 1122, J_DROITE, 1128, J_DROITE | J_FEU, 1134, J_DROITE, 1140, J_DROITE | J_FEU, 1146,
	J_DROITE, 1152, J_DROITE | J_FEU, 1158, J_DROITE, 1164, J_DROITE | J_FEU, 1170, J_DROITE, 1176, J_DROITE |
	J_FEU, 1182, J_DROITE, 1188, J_DROITE | J_FEU, 1194, J_DROITE, 1200, J_DROITE | J_FEU, 1206, J_DROITE, 1212,
	J_DROITE | J_FEU, 1218, J_DROITE, 1224, J_DROITE | J_FEU, 1230, J_DROITE, 1236, J_DROITE | J_FEU, 1242,
	J_DROITE, 1248, J_DROITE | J_FEU, 1254, J_DROITE, 1260, J_DROITE | J_FEU, 1266, J_DROITE, 1272, J_DROITE |
	J_FEU, 1278, J_DROITE, 1284, J_DROITE | J_FEU, 1290, J_DROITE, 1296, J_DROITE | J_FEU, 1302, J_DROITE, 1308,
	J_DROITE | J_FEU, 1314, J_DROITE, 1320, J_DROITE | J_FEU, 1326, J_DROITE, 1332, J_DROITE | J_FEU, 1338,
	J_DROITE, 1344, J_DROITE | J_FEU, 1350, J_DROITE, 1356, J_DROITE | J_FEU, 1362, J_DROITE, 1368, J_DROITE |
	J_FEU, 1374, J_DROITE, 1380, J_DROITE | J_FEU, 1386, J_DROITE, 1392, J_DROITE | J_FEU, 1398, J_DROITE, 1404,
	J_DROITE | J_FEU, 1410, J_DROITE, 1416, J_DROITE | J_FEU, 1422, J_DROITE, 1428, J_DROITE | J_FEU, 1434,
	J_DROITE, 1440, J_DROITE | J_FEU, 1446, J_DROITE, 1452, J_DROITE | J_FEU, 1458, J_DROITE, 1464, J_DROITE |
	J_FEU, 1470, J_DROITE, 1476, J_DROITE | J_FEU, 1482, J_DROITE, 1488, J_DROITE | J_FEU, 1494, J_DROITE, 1500,
	J_DROITE | J_FEU, 1506, J_DROITE, 1512, J_DROITE | J_FEU, 1518, J_DROITE, 1524, J_DROITE | J_FEU, 1530,
	J_DROITE, 1536, J_DROITE | J_FEU, 1542, J_DROITE, 1548, J_DROITE | J_FEU, 1554, J_DROITE, 1560, J_DROITE |
	J_FEU, 1566, J_DROITE, 1572, J_DROITE | J_FEU, 1578, J_DROITE, 1584, J_DROITE | J_FEU, 1590, J_DROITE, 1596,
	J_DROITE | J_FEU, 1602, J_DROITE, 1608, J_DROITE | J_FEU, 1614, J_DROITE, 1620, J_DROITE | J_FEU, 1626,
	J_DROITE, 1632, J_DROITE | J_FEU, 1638, J_DROITE, 1644, J_DROITE | J_FEU, 1650, J_DROITE, 1656, J_DROITE |
	J_FEU, 1662, J_DROITE, 1668, J_DROITE | J_FEU, 1674, J_DROITE, 1680, J_DROITE | J_FEU, 1686, J_DROITE, 1692,
	J_DROITE | J_FEU, 1698, J_DROITE, 1704, J_DROITE | J_FEU, 1710, J_DROITE, 1716, J_DROITE | J_FEU, 1722,
	J_DROITE, 1728, J_DROITE | J_FEU, 1734, J_DROITE, 1740, J_DROITE | J_FEU, 1746, J_DROITE, 1752, J_DROITE |
	J_FEU, 1758, J_DROITE, 1764, J_DROITE | J_FEU, 1770, J_DROITE, 1776, J_DROITE | J_FEU, 1782, J_DROITE, 1788,
	J_DROITE | J_FEU, 1794, J_DROITE, 1800, J_DROITE | J_FEU, 1806, J_DROITE, 1812, J_DROITE | J_FEU, 1818,
	J_DROITE, 1824, J_DROITE | J_FEU, 1830, J_DROITE, 1836, J_DROITE | J_FEU, 1842, J_DROITE, 1848, J_DROITE |
	J_FEU, 1854, J_DROITE, 1860, J_DROITE | J_FEU, 1866, J_DROITE, 1872, J_DROITE | J_FEU, 1878, J_DROITE, 1884,
	J_DROITE | J_FEU, 1890, J_DROITE, 1896, J_DROITE | J_FEU, 1902, J_DROITE, 1908, J_DROITE | J_FEU, 1914,
	J_DROITE, 1920, J_DROITE | J_FEU, 1926, J_DROITE, 1932, J_DROITE | J_FEU, 1938, J_DROITE, 1944, J_DROITE |
	J_FEU, 1950, J_DROITE, 1956, J_DROITE | J_FEU, 1962, J_DROITE, 1968, J_DROITE | J_FEU, 1974, J_DROITE, 1980,
	J_DROITE | J_FEU, 1986, J_DROITE, 1992, J_DROITE | J_FEU, 1998, J_DROITE, 2004, J_DROITE | J_FEU, 2010,
	J_DROITE, 2016, J_DROITE | J_FEU, 2022, J_DROITE, 2028, J_DROITE | J_FEU, 2034, J_DROITE, 2040, J_DROITE |
	J_FEU, 2046, J_DROITE, 2052, J_DROITE | J_FEU, 2058, J_DROITE, 2064, J_DROITE | J_FEU, 2070, J_DROITE, 2076,
	J_DROITE | J_FEU, 2082, J_DROITE, 2088, J_DROITE | J_FEU, 2094, J_DROITE, 2100, J_DROITE | J_FEU, 2106,
	J_DROITE, 2112, J_DROITE | J_FEU, 2118, J_DROITE, 2124, J_DROITE | J_FEU, 2130, J_DROITE, 2136, J_DROITE |
	J_FEU, 2142, J_DROITE, 2148, J_DROITE | J_FEU, 2154, J_DROITE, 2160, J_DROITE | J_FEU, 2166, J_DROITE, 2172,
	J_DROITE | J_FEU, 2178, J_DROITE, 2184, J_DROITE | J_FEU, 2190, J_DROITE, 2196, J_DROITE | J_FEU, 2202,
	J_DROITE, 2208, J_DROITE | J_FEU, 2214, J_DROITE, 2220, J_DROITE | J_FEU, 2226, J_DROITE, 2232, J_DROITE |
	J_FEU, 2238, J_DROITE, 2244, J_DROITE | J_FEU, 2250, J_DROITE, 2256, J_DROITE | J_FEU, 2262, J_DROITE, 2268,
	J_DROITE | J_FEU, 2274, J_DROITE, 2280, J_DROITE | J_FEU, 2286, J_DROITE, 2292, J_DROITE | J_FEU, 2298,
	J_DROITE, 2304, J_DROITE | J_FEU, 2310, J_DROITE, 2316, J_DROITE | J_FEU, 2322, J_DROITE, 2328, J_DROITE |
	J_FEU, 2334, J_DROITE, 2340, J_DROITE | J_FEU, 2346, J_DROITE, 2352, J_DROITE | J_FEU, 2358, J_DROITE, 2364,
	J_DROITE | J_FEU, 2370, J_DROITE, 2376, J_DROITE | J_FEU, 2382, J_DROITE, 2388, J_DROITE | J_FEU, 2394,
	J_DROITE, 2400, J_DROITE | J_FEU, 2406, J_DROITE, 2412, J_DROITE | J_FEU, 2418, J_DROITE, 2424, J_DROITE |
	J_FEU, 2430, J_DROITE, 2436, J_DROITE | J_FEU, 2442, J_DROITE, 2448, J_DROITE | J_FEU, 2454, J_DROITE, 2460,
	J_DROITE | J_FEU, 2466, J_DROITE, 2472, J_DROITE | J_FEU, 2478, J_DROITE, 2484, J_DROITE | J_FEU, 2490,
	J_DROITE, 2496, J_DROITE | J_FEU, 2502, J_DROITE, 2508, J_DROITE | J_FEU, 2514, J_DROITE, 2520, J_DROITE |
	J_FEU, 2526, J_DROITE, 2532, J_DROITE | J_FEU, 2538, J_DROITE, 2544, J_DROITE | J_FEU, 2550, J_DROITE, 2556,
	J_DROITE | J_FEU, 2562, J_DROITE, 2568, J_DROITE | J_FEU, 2574, J_DROITE, 2580, J_DROITE | J_FEU, 2586,
	J_DROITE, 2592, J_DROITE | J_FEU, 2598, J_DROITE, 2604, J_DROITE | J_FEU, 2610, J_DROITE, 2616, J_DROITE |
	J_FEU, 2622, J_DROITE, 2628, J_DROITE | J_FEU, 2634, J_DROITE, 2640, J_DROITE | J_FEU, 2646, J_DROITE, 2652,
	J_DROITE | J_FEU, 2658, J_DROITE, 2664, J_DROITE | J_FEU, 2670, J_DROITE, 2676, J_DROITE | J_FEU, 2682,
	J_DROITE, 2688, J_DROITE | J_FEU, 2694, J_DROITE, 2700, J_DROITE | J_FEU, 2706, J_DROITE, 2712, J_DROITE |
	J_FEU, 2718, J_DROITE, 2724, J_DROITE | J_FEU, 2730, J_DROITE, 2736, J_DROITE | J_FEU, 2742, J_DROITE, 2748,
	J_DROITE | J_FEU, 2754, J_DROITE, 2760, J_DROITE | J_FEU, 2766, J_DROITE, 2772, J_DROITE | J_FEU, 2778,
	J_DROITE, 2784, J_DROITE | J_FEU, 2790, J_DROITE, 2796, J_DROITE | J_FEU, 2802, J_DROITE, 2808, J_DROITE |
	J_FEU, 2814, J_DROITE, 2820, J_DROITE | J_FEU, 2826, J_DROITE, 2832, J_DROITE | J_FEU, 2838, J_DROITE, 2844,
	J_DROITE | J_FEU, 2850, J_DROITE, 2856, J_DROITE | J_FEU, 2862, J_DROITE, 2868, J_DROITE | J_FEU, 2874,
	J_DROITE, 2880, J_DROITE | J_FEU, 2886, J_DROITE, 2892, J_DROITE | J_FEU, 2898, J_DROITE, 2904, J_DROITE |
	J_FEU, 2910, J_DROITE, 2916, J_DROITE | J_FEU, 2922, J_DROITE, 2928, J_DROITE | J_FEU, 2934, J_DROITE, 2940,
	J_DROITE | J_FEU, 2946, J_DROITE, 2952, J_DROITE | J_FEU, 2958, J_DROITE, 2964, J_DROITE | J_FEU, 2970,
	J_DROITE, 2976, J_DROITE | J_FEU, 2982, J_DROITE, 2988, J_DROITE | J_FEU, 2994, J_DROITE, 3000, J_DROITE |
	J_FEU, 3006, J_DROITE, 3012, J_DROITE | J_FEU, 3018, J_DROITE, 3024, J_DROITE | J_FEU, 3030, J_DROITE, 3036,
	J_DROITE | J_FEU, 3042, J_DROITE, 3048, J_DROITE | J_FEU, 3054, J_DROITE, 3060, J_DROITE | J_FEU, 3066,
	J_DROITE, 3072, J_DROITE | J_FEU, 3078, J_DROITE, 3084, J_DROITE | J_FEU, 3090, J_DROITE, 3096, J_DROITE |
	J_FEU, 3102, J_DROITE, 3108, J_DROITE | J_FEU, 3114, J_DROITE, 3120, J_DROITE | J_FEU, 3126, J_DROITE, 3132,
	J_DROITE | J_FEU, 3138, J_DROITE, 3144, J_DROITE | J_FEU, 3150, J_DROITE, 3156, J_DROITE | J_FEU, 3162,
	J_DROITE, 3168, J_DROITE | J_FEU, 3174, J_DROITE, 3180, J_DROITE | J_FEU, 3186, J_DROITE, 3192, J_DROITE |
	J_FEU, 3198, J_DROITE, 3204, J_DROITE | J_FEU, 3210, J_DROITE, 3216, J_DROITE | J_FEU, 3222, J_DROITE, 3228,
	J_DROITE | J_FEU, 3234, J_DROITE, 3240, J_DROITE | J_FEU, 3246, J_DROITE, 3252, J_DROITE | J_FEU, 3258,
	J_DROITE, 3264, J_DROITE | J_FEU, 3270, J_DROITE, 3276, J_DROITE | J_FEU, 3282, J_DROITE, 3288, J_DROITE |
	J_FEU, 3294, J_DROITE, 3300, J_DROITE | J_FEU, 3306, J_DROITE, 3312, J_DROITE | J_FEU, 3318, J_DROITE, 3324,
	J_DROITE | J_FEU, 3330, J_DROITE, 3336, J_DROITE | J_FEU, 3342, J_DROITE, 3348, J_DROITE | J_FEU, 3354,
	J_DROITE, 3360, J_DROITE | J_FEU, 3366, J_DROITE, 3372, J_DROITE | J_FEU, 3378, J_DROITE, 3384, J_DROITE |
	J_FEU, 3390, J_DROITE, 3396, J_DROITE | J_FEU, 3402, J_DROITE, 3408, J_DROITE | J_FEU, 3414, J_DROITE, 3420,
	J_DROITE | J_FEU, 3426, J_DROITE, 3432, J_DROITE | J_FEU, 3438, J_DROITE, 3444, J_DROITE | J_FEU, 3450,
	J_DROITE, 3456, J_DROITE | J_FEU, 3462, J_DROITE, 3468, J_DROITE | J_FEU, 3474, J_DROITE, 3480, J_DROITE |
	J_FEU, 3486, J_DROITE, 3492, J_DROITE | J_FEU, 3498, J_DROITE, 3504, J_DROITE | J_FEU, 3510, J_DROITE, 3516,
	J_DROITE | J_FEU, 3522, J_DROITE, 3528, J_DROITE | J_FEU, 3534, J_DROITE, 3540, J_DROITE | J_FEU, 3546,
	J_DROITE, 3552, J_DROITE | J_FEU, 3558, J_DROITE, 3564, J_DROITE | J_FEU, 3570, J_DROITE, 3576, J_DROITE |
	J_FEU, 3582, J_DROITE, 3588, J_DROITE | J_FEU, 3594, J_DROITE, 3600, J_DROITE | J_FEU, 3606, J_DROITE, 3612,
	J_DROITE | J_FEU, 3618, J_DROITE, 3624, J_DROITE | J_FEU, 3630, J_DROITE, 0 };
#endif
#if ARBRE_SCRIPT == 36
// jetpack, boss de la zone 9 (script 24 de beast-falcon ; depart -DJET_DEPART -DJET_BASE=0x3300 -DJET_CLE) : a droite
// jusqu'au mur, en haut : tirs ; en bas : tirs ; puis a droite (porte)
static const u16 arbre_script[] = { 30, 0, 330, J_DROITE, 370, J_HAUT, 376, J_FEU, 382, 0, 388, J_FEU, 394, 0, 400, J_FEU, 406, 0, 412, J_FEU, 418,
	0, 424, J_FEU, 430, 0, 436, J_FEU, 442, 0, 448, J_FEU, 454, 0, 460, J_FEU, 466, 0, 472, J_FEU, 478, 0, 484,
	J_FEU, 490, 0, 496, J_FEU, 502, 0, 508, J_FEU, 514, 0, 520, J_FEU, 526, 0, 532, J_FEU, 538, 0, 544, J_FEU, 550,
	0, 556, J_FEU, 562, 0, 568, J_FEU, 574, 0, 580, J_FEU, 586, 0, 592, J_FEU, 598, 0, 604, J_FEU, 610, 0, 616,
	J_FEU, 622, 0, 628, J_FEU, 634, 0, 640, J_FEU, 646, 0, 652, J_FEU, 658, 0, 664, J_FEU, 670, 0, 676, J_FEU, 682,
	0, 688, J_FEU, 694, 0, 700, J_FEU, 706, 0, 712, J_FEU, 718, 0, 724, J_FEU, 730, 0, 790, J_BAS, 796, J_FEU, 802,
	0, 808, J_FEU, 814, 0, 820, J_FEU, 826, 0, 832, J_FEU, 838, 0, 844, J_FEU, 850, 0, 856, J_FEU, 862, 0, 868,
	J_FEU, 874, 0, 880, J_FEU, 886, 0, 892, J_FEU, 898, 0, 904, J_FEU, 910, 0, 916, J_FEU, 922, 0, 928, J_FEU, 934,
	0, 940, J_FEU, 946, 0, 952, J_FEU, 958, 0, 964, J_FEU, 970, 0, 976, J_FEU, 982, 0, 988, J_FEU, 994, 0, 1000,
	J_FEU, 1006, 0, 1012, J_FEU, 1018, 0, 1024, J_FEU, 1030, 0, 1036, J_FEU, 1042, 0, 1048, J_FEU, 1054, 0, 1060,
	J_FEU, 1066, 0, 1072, J_FEU, 1078, 0, 1084, J_FEU, 1090, 0, 1096, J_FEU, 1102, 0, 1108, J_FEU, 1114, 0, 1120,
	J_FEU, 1126, 0, 1132, J_FEU, 1138, 0, 1144, J_FEU, 1150, 0, 1350, J_DROITE, 1351, 0, 0 };
#endif
#if ARBRE_SCRIPT == 37
// jetpack (script 22 de beast-falcon, BEASTJT : depart -DCHATEAU_ZONE=7 -DCHATEAU_RANG=0x3e -DCHATEAU_X=2304 -DCH_HYDRE=1
// -DCH_ARME=1) : a droite jusqu'au jetpack, zone 8 ; haut, bas, droite, gauche
static const u16 arbre_script[] = { 30, 0, 200, J_DROITE, 260, 0, 300, J_HAUT, 330, J_BAS, 360, J_DROITE, 420, J_GAUCHE,
	440, 0, 0 };
#endif
#if ARBRE_SCRIPT == 31
// chateau, obstacle de l'arme (script 19 de beast-falcon ; depart -DCHATEAU_ZONE=6 -DCHATEAU_RANG=0x3e -DCHATEAU_X=640,
// a droite) : a gauche jusqu'a lui, coups de poing accroupi (le coffre est bas), puis a gauche (l'arme), a droite
static const u16 arbre_script[] = { 30, 0, 220, J_GAUCHE, 228, J_BAS, 236, J_BAS | J_FEU, 252, 0, 260, J_BAS,
	268, J_BAS | J_FEU, 284, 0, 292, J_BAS, 300, J_BAS | J_FEU, 316, 0, 324, J_BAS, 332, J_BAS | J_FEU, 348, 0,
	648, J_GAUCHE, 668, 0, 728, J_DROITE, 0 };
#endif
#if ARBRE_SCRIPT == 30
// chateau : a gauche en permanence depuis la porte (passage en zone 6 a la base $1f64, points de couleurs)
static const u16 arbre_script[] = { 30, 0, 3000, J_GAUCHE, 0 };
#endif
#if ARBRE_SCRIPT == 29
// chateau (script 18 de beast-falcon, BEASTCT) : a droite, a gauche (retour devant la porte), haut : sortie par la porte
static const u16 arbre_script[] = { 30, 0, 150, J_DROITE, 170, 0, 296, J_GAUCHE, 310, 0, 313, J_HAUT, 0 };
#endif
#if ARBRE_SCRIPT == 39
// tonneau de la zone 2 (script 26 de beast-falcon ; depart -DARBRE_ZONE=2 -DARBRE_X=3080 -DARBRE_RANG=0) : a droite
// jusqu'a lui, un coup de poing, a droite (la fiole)
static const u16 arbre_script[] = { 30, 0, 200, J_DROITE, 210, J_FEU, 230, 0, 600, J_DROITE, 0 };
#endif
#if ARBRE_SCRIPT == 38
// puits (depart -DPUITS_DEPART) : descente jusqu'en bas, remontee, sortie (comme BEASTP de beast-falcon ; mesure)
static const u16 arbre_script[] = { 30, 0, 700, J_BAS, 720, 0, 2000, J_HAUT, 0 };
#endif
#if ARBRE_SCRIPT == 2
// echelle de la colonne 14, puis a gauche jusqu'a celle de la colonne 6, qui finit en l'air (chute de 3 rangees)
static const u16 arbre_script[] = { 30, 0, 174, J_DROITE, 190, 0, 400, J_BAS, 410, 0, 412, J_GAUCHE, 417, 0, 545, J_GAUCHE,
	560, 0, 800, J_BAS, 900, 0, 960, J_DROITE, 0 };
#endif
static u8 script_joystick()					// (de proche en proche : les ticks augmentent, sauf au depart d'une partie)
{
	static const u16 *p = arbre_script;
	if (a_ticks <= 1)
		p = arbre_script;
	while (*p && a_ticks >= (s32)p[0])
		p += 2;
	return *p ? (u8)p[1] : 0;
}
#endif

#if AUTOTEST == 8
// (test : joystick au hasard, une nouvelle commande tous les 8 a 71 ticks ; ALEA = graine)
#ifndef ALEA
#define ALEA 1
#endif
static u8 hasard_joystick()
{
	static u32 x = ALEA;
	static s16 reste;
	static u8 j;
	if (--reste <= 0)
	{
		x = x * 1103515245 + 12345;
		static const u8 cmd[16] = { 0, J_DROITE, J_GAUCHE, J_HAUT, J_BAS, J_DROITE | J_HAUT, J_GAUCHE | J_HAUT, J_DROITE,
			J_FEU, J_FEU, J_BAS | J_FEU, J_HAUT | J_FEU, J_DROITE | J_HAUT | J_FEU, J_GAUCHE, J_DROITE, J_FEU };
		j = cmd[(x >> 16) & 15];
		reste = 8 + ((x >> 20) & 63);
	}
	return j;
}
#endif

// sortie (a gauche de l'arbre, en haut du puits) ou fin de partie : dans le jeu complet (SOUTER_MODULE), le tick suivant
// n'a pas lieu, souterrain() rend la main avec la raison ; seul (SOUTER.PRG), une nouvelle partie dans l'arbre
enum { SORTIE_AUCUNE = -1, SORTIE_ARBRE, SORTIE_PUITS, SORTIE_MORT, SORTIE_ECHAP, SORTIE_CHATEAU, SORTIE_JETPACK, SORTIE_FIN };	// (= SO_SORTIE_*)
static s16 souter_sortie = SORTIE_AUCUNE;
static void ycam_suivre()						// defilement vertical : les creatures suivent ($37c2b, sub_2e58c)
{
	s16 yc = 25 * s_rang + s_sous;
	s16 d = a_ycam - yc;
	a_ycam = yc;
	if (d)
	{
		m_y = (m_y + d) & 0xff;
		m_y0 = (m_y0 + d) & 0xff;
	}
}

#include "chateau.inl"
#include "jetpack.inl"

static void arbre_fin()
{
#ifdef SOUTER_MODULE
	souter_sortie = fin_partie ? SORTIE_MORT : j_phase == 2 ? SORTIE_JETPACK : a_zone == 9 ? SORTIE_FIN
		: a_chateau ? SORTIE_CHATEAU : a_puits ? SORTIE_PUITS : SORTIE_ARBRE;	// (jetpack : JETPACK.BIN ; zone 9 :
																					//  la porte, la zone 10)
	if (a_chateau && arme == 3)					// l'arme reste au chateau (sub_2a944, $28eb0)
		arme = 0;
#else
	bool jet = a_chateau && (a_zone >= 8 || j_phase);	// (seul : le jetpack repart dans le jetpack, JETPACK.BIN)
	arbre_partie();
	arbre_depart(jet ? ENTREE_JETPACK : a_chateau ? ENTREE_CHATEAU : ENTREE_ARBRE);
	musique(1);
#endif
}

static void arbre_tick(u8 j)
{
#ifdef PROFIL
	u32 t_debut = prof_temps();
#endif
	a_ticks++;
	if (!--coeur_cpt)							// coeur : une image tous les energie / 4 ticks ($3473e)
	{
		coeur_cpt = energie >> 2;
		if (!coeur_cpt)
			coeur_cpt = 1;
		if (++coeur_img == SO_COEUR_NB)
			coeur_img = 0;
	}
	if (invuln)
		invuln--;
	if (flash)
		flash--;
	arme_logique();
#if AUTOTEST == 7
	j = script_joystick();
#elif AUTOTEST == 8
	j = hasard_joystick();
#if TOUR_SAUTS									// (test : replace toutes les 1000 ticks sur une position de souter_tour.h)
	if (a_ticks % 1000 == 0)
	{
		s16 k = (s16)((a_ticks / 1000) % TOUR_N);
		a_x = 16 * tour_pos[k][0] + 64;		// (le heros 4 colonnes plus loin que le bord de la fenetre)
		s_rang = tour_pos[k][1];
		s_sous = 0;
		a_echelle = a_approche = a_pas = a_monte = a_descend = a_quitte = a_chute = saut = demi_tour = 0;
		heros_y = SO_HEROS_Y;
	}
#endif
#endif
#ifdef DEBUG_MEM
	{										// (test : position en $200 pour le debogueur de Hatari)
		volatile s16 *m = (volatile s16 *)0x200;	// (pas $380-$3ff : le TOS y range son rapport de plantage)
		m[0] = (s16)a_ticks;
		m[1] = a_x;
		m[2] = s_rang;
		m[3] = s_sous;
		m[4] = heros_img;
		m[5] = direction;
	}
#endif
	if (a_puits)								// dans le puits : l'echelle seulement
	{
		puits_tick(j);
		if (a_sortie)							// (sortie vers la plaine : seul, retour au depart)
			arbre_fin();
		return;
	}
	if (t_phase)								// teleporteur en cours : le jeu est arrete
	{
		arbre_tele();
		return;
	}
	if (g_expl)									// explosion du monstre ou du gardien : le jeu est arrete (sub_30bb8)
	{
		if (!--g_expl)
			g_fin();
		return;
	}
#ifdef MORT_AUTO
	if (a_ticks == MORT_AUTO)					// (test : mort au tick MORT_AUTO depuis l'entree)
		energie = ENERGIE_MORT - 1;
#endif
	if (energie < ENERGIE_MORT)					// mort ($31a9c) : plus de commandes
	{
		mourir();
		goto fin;
	}
	if (j_phase)								// fondus du jetpack (src/jetpack.inl) : le jeu est arrete
	{
		jet_fondu();
		if (a_sortie)
			arbre_fin();
		return;
	}
	if (a_chateau && a_zone >= 8)				// niveau du jetpack : le vol (src/jetpack.inl)
	{
		jet_tick(j);
		if (a_sortie)
		{
			arbre_fin();
			return;
		}
		jet_points();
		jet_ennemis();
		ycam_suivre();
		if (a_sortie || fin_partie)
			arbre_fin();
		return;
	}
	if (a_chateau)								// chateau : passages entre les zones 5-7 (src/chateau.inl)
	{
		chateau_passages();
		if (j_phase)							// le jetpack touche : rien d'autre dans ce tick (loc_3126e)
			return;
	}
	else if (arbre_base() == TELE_BASE && s_rang == TELE_RANG && !a_echelle)	// teleporteur (sub_31500)
	{
		bruit(0x30b);
		t_phase = 1;
		t_cpt = 0;
		heros_img = 0;							// ($37b2a = 0)
		anim_cpt = 1;
		return;
	}
	if (!a_chateau && arbre_passages())
		return;
	if (a_chute)
	{
		arbre_chute();
		goto fin;
	}
	if (!saut && arbre_vide(0))
	{
		arbre_tombe();
		a_atterri = 0;
		goto fin;
	}
	a_atterri = 0;
	if (a_porte)								// porte du chateau prise ($37c80) : plus de commandes
	{
		chateau_porte();
		goto fin;
	}
	if (ch_usage)								// objet de la zone 6 utilise ($382f4, sub_32792)
	{
		chateau_usage();
		goto fin;
	}
	if (a_echelle)
	{
		echelle_tick(j);
		goto fin;
	}
	if (a_pas)									// approche de l'echelle : un pas par tick (sub_30028)
	{
		if (a_pas < 0)
		{
			a_pas++;
			a_x -= 2;
		}
		else
		{
			a_pas--;
			a_x += 2;
		}
	}
	if (a_approche)								// images 24 (3 ticks), 25 (4 ticks), puis sur l'echelle
	{
		if (--p_cpt)
			goto fin;
		p_cpt = ECHELLE_TICKS;
		if (a_approche == 1)
		{
			a_approche = 2;
			heros_img = H_FACE;
			goto fin;
		}
		a_approche = 0;
		a_echelle = 1;
		p_img = 26;
		echelle_image();
		goto fin;
	}
	if (a_quitte)								// descente de l'echelle : 25 (1 tick), 24 (4 ticks), debout
	{
		if (--p_cpt)
			goto fin;
		if (a_quitte != 2)
		{
			a_quitte = 2;
			p_cpt = ECHELLE_TICKS;
			heros_img = H_TROIS_QUARTS;
			goto fin;
		}
		a_quitte = 0;
		heros_img = H_DEBOUT;
		anim_cpt = 1;
		goto fin;
	}
	if (demi_tour)								// (comme dans la plaine)
	{
		heros_img = demi_tour_images[demi_tour - 1];
		if (demi_tour == 3)
			direction = -direction;
		if (++demi_tour == 6)
			demi_tour = 0;
		goto fin;
	}
	if (saut)
		pied_logique(j);						// saut en cours : coup de pied possible
	else
	{
		if (poing_logique(j))					// coup de poing (sub_2cb52), avant le reste
			goto fin;
		if (accroupi)
		{
			accroupi_logique(j);
			goto fin;
		}
		if (j & J_HAUT)							// haut : echelle ou saut
		{
			if (a_chateau && chateau_haut_bloque())	// (chateau, rangee $3e avant la base $1e9d : rien, $2de22)
				goto fin;
			u8 t = arbre_tuile(T_HAUT);
			if ((t == 0xaf || (t == 0xae && a_zone == 1)) && arbre_echelle_test())	// ($af ; zone 1 : $ae aussi)
				goto fin;
			if (a_chateau && chateau_porte_test())	// porte du chateau ($2df7e)
				goto fin;
			bruit(0x382);
			heros_img = H_SAUT;
			saut = montee = 1;
			pied = saut_avant = 0;
			s16 d = (j & J_DROITE) ? 1 : (j & J_GAUCHE) ? -1 : 0;
			if (d && d == direction)
				saut_avant = d;
		}
		else if (j & J_BAS)						// bas : echelle, sinon accroupi
		{
			u8 t = arbre_tuile(T_BAS);
			if (!((t == 0xa9 || (t == 0xaa && a_zone == 1)) && arbre_echelle_test()))	// ($a9 ; zone 1 : $aa aussi)
				accroupi_logique(j);
			goto fin;
		}
		else
		{
			s16 d = (j & J_DROITE) ? 1 : (j & J_GAUCHE) ? -1 : 0;
			if (!d)
			{
				heros_img = H_DEBOUT;
				anim_cpt = 1;
				goto fin;
			}
			if (d != direction)
			{
				demi_tour = 1;
				goto fin;
			}
			if (--anim_cpt <= 0)				// (l'original anime avant le test du mur)
			{
				anim_cpt = ANIM_TICKS;
				if (++heros_img > H_COURSE)
					heros_img = 1;
			}
			arbre_marche(d);
			goto fin;
		}
	}
	{											// saut (table $2dc8a)
		s8 v = saut_table[saut - 1];
		saut++;
		if (v == 0x32)
		{
			heros_y += 5;
			heros_img = H_DEBOUT;
			saut = montee = pied = 0;
			a_atterri = 1;
		}
		else
		{
			if (v == -1)
				montee = 0;
			heros_y -= v;
		}
		if (saut_avant)
			arbre_marche(saut_avant);
		if (!saut)
			saut_avant = 0;
	}
fin:
#ifdef PROFIL
	u32 t_fin = prof_temps();
	prof_l[6] += t_fin - t_debut;				// (du debut du tick a fin : le heros)
#endif
	if (a_chateau)								// chateau : couleurs (src/chateau.inl), creatures, systeme B ; A : pas encore
	{
		chateau_points();
		PROF_L(5, creatures_logique());
		PROF_L(4, ennemis_logique());			// systeme B (sub_29544)
		obstacles_logique();					// systeme A (sub_2bee6)
		chateau_tirs();							// projectiles de l'arme (VBL $34c3e)
		hydre_logique();
		chateau_eclair();						// (sub_3617e)
		goto fin_ennemis;
	}
	PROF_L(1, arbre_points());
	arbre_monstre();
	PROF_L(2, arbre_chenilles());
	PROF_L(3, guerriers_logique(ens_a, ens_b, guerrier_table, 3, false));
	PROF_L(3, guerriers_logique(ensg_a, ensg_b, guerg_table, 4, true));
	PROF_L(4, ennemis_logique());				// systeme B (sub_29544)
	obstacles_logique();						// systeme A (sub_2bee6 : le tonneau de la zone 2)
	arbre_eclair();
	tuiles_anim();
	arbre_gardien();
	arbre_levier();
	arbre_retraits();
	arbre_boule();
	for (s16 k = 0; k < PROJ_PAS; k++)			// (projectile : PROJ_PAS pas par tick, voir PROJ_PAS)
		arbre_proj();
	arbre_gouttes();
	PROF_L(5, creatures_logique());
	evt_63a();
fin_ennemis:
	ycam_suivre();
#ifdef PROFIL
	prof_l[7] += prof_temps() - t_fin;			// (de fin a la fin du tick)
#endif
	if (a_sortie || fin_partie)					// (sortie vers la plaine, fin de partie : seul, retour au depart)
		arbre_fin();
}


