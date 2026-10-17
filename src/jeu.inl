//======================================================================================================================
//	Logique du jeu dans la plaine (inclus par plaine.cpp) : heros (marche, demi-tour, saut, accroupi, coups), energie,
//	ennemis des systemes A et B, creatures, pieges, fosse. Portage en C++ de la logique de beast-falcon (src/beast.s),
//	elle-meme relevee dans l'original (adresses entre parentheses ; analyse : beast-falcon docs/analyse-chargement.md).
//	Un tick = une VBL de 50 Hz (valeurs de l'original telles quelles). Coordonnees de l'original :
//	- base = camera / 2 ($382d2) ; camera du premier plan = 2 x base ($382d4) ;
//	- objets A et B : x en pixels du premier plan, x ecran = x - camera - OBJ_FENETRE (255 dans la fenetre de
//	  l'original, ecran du STE : + 16) ; y = ligne de l'ecran ;
//	- creatures : x en unites de base (x ecran = 140 + 2 (x - base)), y en lignes VSTART (ecran = y - 44) ;
//	- pieges : hs = HSTART / 2 (x ecran = 2 hs - 128) ;
//	- heros : x ecran 140, y = heros_y (haut de l'image, 122 debout).
//======================================================================================================================

#if !ENNEMIS									// (variantes de verification du decor : logique des ennemis compilee
#pragma GCC diagnostic ignored "-Wunused-function"	//  mais pas appelee)
#endif

static const s16 OBJ_FENETRE = 255 - 16;
static const s16 HEROS_X = 140, HEROS_Y0 = 122, HEROS_HAUT = 52;
static const s16 M_VSTART = 44;
static const s16 SOL = 174;						// objets coupes au sol ($ae), heros : 175

// commandes (bits du joystick du ST)
enum { J_HAUT = 1, J_BAS = 2, J_GAUCHE = 4, J_DROITE = 8, J_FEU = 0x80 };

static const u8 *ob_enb, *ob_crea, *ob_saut, *ob_mort, *ob_chute, *ob_pp;

static inline u16 lw(const u8 *p) { return *(const u16 *)p; }
static inline s16 sw(const u8 *p) { return *(const s16 *)p; }
static inline u32 ll(const u8 *p) { return *(const u32 *)p; }

static void bruit(u16 code)
{
#if SON
	son_bruitage(code);
#else
	(void)code;
#endif
}

static u32 ticks_jeu;
static void bruit2(u16 code) { bruit(code + (ticks_jeu & 1)); }	// code ou code + 1 (l'original tire au hasard)

// --- etat du heros -----------------------------------------------------------------------------------------------------
static s32 cam;									// camera (2 x base)
static inline s16 base_monde() { return (s16)(cam >> 1); }

static s16 direction = 1, heros_y = HEROS_Y0, heros_img, anim_cpt = 1;
static s16 demi_tour, saut, montee, saut_avant, pied, pied_pas;
static s16 poing, poing_bas, poing_pas, poing_tests, accroupi, acc_pas;
static s16 energie = 20, invuln, flash, mort, heros_ligne0, heros_haut = HEROS_HAUT;
static s16 fosse, fosse_img, fosse_cpt, fosse_pas;
static const s8 *fosse_table;
static s16 cri_mort, welcome, welcome_img, porte_x, eclair, coeur_cpt = 1, coeur_img;
static s16 coup_k, coup_zone;
static s16 fin_partie;
static s16 zone;								// 0 ou 4 (fin de la plaine, chateau : zones_logique)
static s16 lumiere;								// torche prise ($382db : zone 4)
static u16 alea = 1;

static const s16 ENERGIE_MAX = 20, ENERGIE_MORT = 8, ANIM_TICKS = 5, MORT_TICKS = 5, INVULN_TICKS = 80;
static s16 energie_bonus;						// difficulte (ecran de titre) : 0 Normal, 10 Easy, 30 Story (beast-falcon)
static const s16 PORTE_Y = 129;					// (porte ouverte de l'arbre-maison : ligne)
static const s16 FLASH_TICKS = 5, WELCOME_TICKS = 250, ECLAIR_TICKS = 2;

enum { POING_SORTIE = 1, POING_TENDU = 2, POING_RETOUR = 3, POING_NB_TESTS = 3, POING_RETOUR_TICKS = 3 };
enum { ACC_DESCEND = 1, ACC_BAS = 2, ACC_RELEVE = 3 };
static const s16 POING_Y0 = 0x87, POING_Y1 = 0x8d, POING_BAS_Y0 = 0x95, POING_BAS_Y1 = 0x9b;
static const s16 POING_D = 0x1a8, POING_G = 0x170, POING_MARGE_B = 0xc;

static const s16 demi_tour_images[] = { HEROS_TROIS_QUARTS, HEROS_FACE, HEROS_FACE, HEROS_TROIS_QUARTS, 0 };
static const s16 poing_sortie[] = { 0, HEROS_POING_A, HEROS_POING };					// $2d834
static const s16 poing_retour[] = { HEROS_POING_B, HEROS_POING_A };					// $2d870
static const s16 poing_sortie_bas[] = { HEROS_BAS, HEROS_PBAS_A, HEROS_PBAS };		// $2d844
static const s16 poing_retour_bas[] = { HEROS_PBAS_B, HEROS_PBAS_A };				// $2d87c
static const s16 acc_descente[] = { 0, HEROS_BAS_A, HEROS_BAS };						// $2e320
static const s16 acc_releve[] = { HEROS_BAS_A, 0 };									// $2e330
enum { PIED_TEST = -1, PIED_FIN = -2 };
static const s16 pied_etapes[] = { HEROS_PIED_A, PIED_TEST, HEROS_PIED, HEROS_PIED_A, HEROS_SAUT, PIED_FIN };	// $2d854
static const s8 fosse_marche[] = { 1,0,1,0,1,0,1,1,1,1,1,1,2,2,2,2,3,3,3,3,4,4,4,4,5 };	// $2c7fa
static const s8 fosse_saut[] = { 5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5 };		// $2c813
static const s8 m_chute8[] = { -5,-4,-3,-3,-2,-2,-2,-1,-1,-1,0,0,1,1,1,2,2,2,3,3,4,5,6 };	// $29c24
static const s8 eb_chute_tombe[] = { 1,2,3,4,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5,5 };				// $2951c
static const s8 eb_chute_proj[] = { -6,-5,-4,-3,-2,-2,-1,-1,-1,0,0,1,1,1,2,2,3,4,5,6 };		// $294e4
static const s16 expl_eclats[] = { 0,4,0, 32,0,1, 0,38,1, 32,34,0 };						// $284d4
static const s16 ea_debris_dx[] = { -2,-4,0,1,2,4 };										// $2c110
static const s16 ea_debris_chute[] = { 3,6,0,2,6,3 };										// $2d222
enum { PIEGE_SON = -1, PIEGE_FIN = -2 };
static const s16 piege_etapes[] = { 0,1,PIEGE_SON,2,2,1,0,PIEGE_FIN };						// $2c9fe

static u8 hasard()								// octet pseudo-aleatoire ($38308 + 7 de l'original)
{
	alea = (u16)(alea * 25173u + 13849u);
	return (u8)(alea >> 8);
}

static void frapper_heros()						// coup recu (sub_2ca1e)
{
#ifdef INVINCIBLE
	return;										// (mesures : le parcours ne s'arrete pas a la mort)
#endif
	if (invuln)
		return;
	bruit2(0x383);
	invuln = INVULN_TICKS;
	flash = FLASH_TICKS;
	energie--;
}

// zone 10, la plaine finale (src/finale.inl) : squelettes (moteur des guerriers de l'arbre), boss, musique
static inline s16 guer_camera() { return (s16)cam; }
static inline s16 guer_base() { return base_monde(); }
static const bool GUER_SON = false;				// (son $388 de l'attaque : pas en zone 10, $2b5dc)
#include "guerriers.inl"
static bool pf_boss_coup();
static bool pf_guerrier_bloque(s16 d);
static void finale_logique();
static const s16 PF_GAUCHE = 0x4c, PF_DROITE = 0xcdc;	// butees de la zone 10 ($2ef18 a gauche, $2f616 a droite : le boss)
static s16 pf_fin;								// boss abattu : explosion (1), puis fin (2) ; jeu arrete
static s16 ap_efface;							// boss abattu : premier plan a effacer (1, plaine.cpp ; puis 2 : fait)

// --- systeme B (sub_29544) : objets pilotes par script, dans le premier plan -----------------------------------------
struct eb_t
{
	s16 actif, x, y, pas, cpt;
	u8 rep[4];
	s16 bmin, bmax, ylim, xlim;
	const u8 *script;							// etape 0 (16 octets par etape ; nombre d'etapes en -2)
	s16 rang;
	u8 frappe, proj;
	s16 mort, chute;
};
static const int EB_NB = 12, EB_ETAPE = 16, EB_OBJ = 18, EB_CHUTE_NB = 20;
static eb_t enb[EB_NB];
static s16 eb0_etape;

// en-tete de ENB (make_assets.py enb_bin)
static inline const u8 *enb_scripts() { return ob_enb + ll(ob_enb + 8); }
static inline const u8 *enb_a() { return ob_enb + ll(ob_enb + 12); }
static inline const u8 *enb_entete(s16 img) { return ob_enb + ll(ob_enb + 16) + 12 * img; }	// l, h, taille, rang IMG
static inline s16 enb_gobelin() { return sw(ob_enb + 32); }
static inline s16 enb_expl() { return sw(ob_enb + 30); }

static s16 enb_zone;							// (1 Mo) zone ou le groupe en cours est apparu
static void ennemis_logique()
{
	s16 base = base_monde();
	bool vivant = false;
	for (s16 i = 0; i < EB_NB; i++)
		vivant |= enb[i].actif != 0;
	if (!vivant)								// aucun objet : un groupe a faire apparaitre ?
	{
		const u8 *g = ob_enb + ENB_ENTETE;		// table de la zone ($29544)
		s16 n = lw(ob_enb);
		if (zone == 4)
		{
			g = ob_enb + ll(ob_enb + 24);
			n = lw(ob_enb + 28);
		}
		for (; n > 0; n--)
		{
			u16 b = lw(g), nb = lw(g + 2);
			g += 4;
			if (b == (u16)base)
			{
				s16 camera = 2 * base;
				enb_zone = zone;				// (1 Mo : zone des images du groupe, objets_zone_suivre)
				for (s16 k = 0; k < nb; k++, g += EB_OBJ)
				{
					eb_t &e = enb[k];
					e.actif = 1;
					e.x = sw(g) + camera;
					e.y = sw(g + 2);
					e.bmin = lw(g + 4);
					e.bmax = lw(g + 6);
					e.ylim = lw(g + 8);
					e.xlim = lw(g + 10);
					s16 debut = lw(g + 12), rang = lw(g + 14);
					e.rang = rang;
					e.frappe = g[16];
					e.proj = g[17];
					e.mort = 0;
					const u8 *s = enb_scripts();
					while (rang--)
						s += 2 + EB_ETAPE * lw(s);
					e.script = s + 2;
					e.pas = debut;
					if (k == 0)
						eb0_etape = debut;
					e.cpt = sw(e.script + EB_ETAPE * debut + 6);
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
			if (e.y >= SOL)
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
				s16 retour = sw(a3 + 10);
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
					if (sw(a3 + 8))
						e.pas = 0;
					else if (++e.pas >= sw(e.script - 2))
					{
						e.actif = 0;			// au-dela de la derniere etape exportee
						continue;
					}
				}
				e.cpt = sw(e.script + EB_ETAPE * e.pas + 6);
			}
			e.cpt--;
			et = e.script + EB_ETAPE * e.pas;
			e.x += sw(et + 2);
			e.y += sw(et + 4);
		}
		// disparition ($298a0)
		if (base == e.bmin || base == e.bmax || e.x == e.xlim || e.y == e.ylim)
		{
			e.actif = 0;
			continue;
		}
		if (e.mort)								// touche : plus de contact (plaine, $382e4 = 0 : pas de regle de la base
			continue;							//  $620, qui est celle de la rangee 0 sous terre, $29924)
		// contact avec le heros ($298cc, $2996a)
		s16 d1 = e.x - 2 * base;
		if (d1 >= 0x220)
			continue;
		const u8 *en = enb_entete(sw(et));
		s16 d2 = d1 + 16 * sw(en);
		if (d2 <= 0xff || d2 < 0x18c || d1 >= 0x192)
			continue;
		s16 d4 = heros_y + 2;
		s16 d3 = e.y + sw(en + 2);
		if (accroupi == ACC_BAS)
			d3 -= 14;
		if (d3 <= d4 || d4 + 44 < e.y)
			continue;
		frapper_heros();
	}
}

// --- systeme A (sub_2bee6) : obstacles destructibles, debris, bonus ---------------------------------------------------
struct ea_t
{
	s16 etat, x, y, bmin, bmax, bloque, img, pv, fiche;
	const u8 *rec;
	s16 chute, cpt;
};
static const int EA_NB = 9, ENA_REC = ENA_FICHE, EA_BONUS_TICKS = 200, CHUTE_NB = 42;
static ea_t ena[EA_NB];
static u8 ea_detruits[ENA_FICHES];

static void ea_etat(ea_t &a, s16 base)			// debris et bonus (loc_2c0be)
{
	if (a.etat < 8)
	{
		s16 c = a.chute++;
		a.y += (s8)ob_chute[c < CHUTE_NB ? c : CHUTE_NB - 1];
		a.x += ea_debris_dx[a.etat - 2];
		if (a.y >= SOL)
			a.etat = 0;
		return;
	}
	if (!--a.cpt || a.y >= SOL)
	{
		a.etat = 0;
		return;
	}
	if (a.etat != 8)
		return;
	s16 d1 = a.x - 2 * base;					// ramasse ? ($2c1e0)
	if (d1 >= 0x196 || d1 + 32 < 0x188)
		return;
	s16 d2 = heros_y + 2;
	s16 b = a.y + sw(a.rec + 24);
	if (accroupi == ACC_BAS)
		b -= 14;
	if (b <= d2 || d2 + 42 < a.y)
		return;
	a.etat = 9;
	bruit(0x30e);
	a.cpt = EA_BONUS_TICKS;
	a.img = sw(a.rec + 20);
	s16 v = sw(a.rec + 22);
	if (v > 100)
		energie -= v - 100;
	else
	{
		energie += v - 2;
		if (energie > ENERGIE_MAX + energie_bonus)	// (plafond : energie_plafond de beast-falcon)
			energie = ENERGIE_MAX + energie_bonus;
	}
}

static void obstacles_logique()
{
	s16 base = base_monde();
	bool actifs = false;
	for (s16 i = 0; i < EA_NB; i++)
	{
		ea_t &a = ena[i];
		if (!a.etat)
			continue;
		if (a.etat != 1)
			ea_etat(a, base);
		else if (base == a.bmin || base == a.bmax)
			a.etat = 0;
		actifs |= a.etat != 0;
	}
	if (actifs || zone == 4)					// (zone 4 : pas de systeme A, sub_2bee6)
		return;
	const u8 *g = enb_a();
	for (s16 n = lw(ob_enb + 6); n > 0; n--)
	{
		u16 b = lw(g), nb = lw(g + 2);
		g += 4;
		if (b == (u16)base)
		{
			for (s16 k = 0; k < nb; k++, g += ENA_REC)
			{
				s16 fiche = lw(g + 14);
				if (ea_detruits[fiche])
					continue;
				ea_t &a = ena[k];
				a.etat = 1;
				a.x = sw(g) + 2 * base;
				a.y = sw(g + 2);
				a.bmin = lw(g + 4);
				a.bmax = lw(g + 6);
				a.bloque = lw(g + 8);
				a.img = lw(g + 10);
				a.pv = lw(g + 12);
				a.fiche = fiche;
				a.rec = g;
			}
			return;
		}
		g += ENA_REC * nb;
	}
}

// --- zones (boucle principale $31f8e / $31fa2) ------------------------------------------------------------------------
// Au passage exact de la base ZONE4_DEBUT en zone 0 : zone 4 (fin de la plaine, chateau : loc_31176, musique 3 ; ses
// tuiles sont choisies par colonne, make_plaine.py) ; au passage de ZONE0_RETOUR en zone 4 : retour en zone 0 (loc_314b4).
static const s16 ZONE4_DEBUT = 0x13de, ZONE0_RETOUR = 0x13a6;
static const s16 ZONE4_FIN = 0x1c86;			// zone 4 : plus de pas a droite ($2f602 : le heros contre la tour)
static s16 musique = -1;						// morceau a lancer (pris par la boucle de plaine.cpp) ; -1 : rien

static s16 morceau = 2;							// morceau en cours de la plaine ($382ae)

static void zones_logique()
{
	if (zone == 10)								// zone 10 : sa musique (src/finale.inl)
	{
		finale_logique();
		return;
	}
	s16 base = base_monde();
	if (!zone)									// zone 0 (loc_36e0e, $36e9a) : morceau 4 (l'air rapide) a l'apparition du
	{											//  gobelin (base $727) ou a la base $1342 ; s'il joue, morceau 3 en
		if (morceau != 4 && (base == 0x727 || base == 0x1342))	//  repassant la base $6af vers la gauche
			morceau = musique = 4;
		else if (morceau == 4 && base == 0x6af)
			morceau = musique = 3;
	}
	if (!zone && base == ZONE4_DEBUT)
		zone = 4, morceau = musique = 3;
	else if (zone && base == ZONE0_RETOUR)
		zone = 0, morceau = musique = 2;
}

// la marche (sens d) est-elle bloquee par un obstacle ? ($2f7ae, $2ef4c) ; ou par le chateau
static bool obstacle_bloque(s16 d)
{
	if (zone == 10 && (base_monde() == (d > 0 ? PF_DROITE : PF_GAUCHE) || pf_guerrier_bloque(d)))
		return true;							// zone 10 : butees, squelettes (src/finale.inl)
	if (zone == 4 && d > 0 && base_monde() == ZONE4_FIN)
		return true;
	s16 camera = 2 * base_monde();
	for (s16 i = 0; i < EA_NB; i++)
	{
		ea_t &a = ena[i];
		if (a.etat != 1 || !a.bloque)
			continue;
		if (d > 0 ? a.x - camera == 0x196 : a.x + 16 * sw(enb_entete(a.img)) - camera == 0x182)
			return true;
	}
	return false;
}

// --- creatures (une a la fois, sprites 6-7 de l'original : $37c12) ---------------------------------------------------
static const int CF_TAILLE = 20, CR_ETAPE = 20;
static s16 m_actif, m_retard, m_idx, m_cpt, m_x, m_y, m_y0, m_img, m_h, m_mort, m_chute, m_arret;
static u8 m_cpts[8];
static const u8 *m_fiche, *m_table;
static inline const u8 *cr_fiches() { return ob_crea + CR_ENTETE; }
static inline const u8 *cr_tables() { return ob_crea + ll(ob_crea); }
static inline u32 cr_image(s16 i) { return ll(ob_crea + ll(ob_crea + 4) + 4 * i); }	// rang dans IMG

static void monstre_apparait(const u8 *f)		// sub_29e22 ; une creature encore visible n'est pas remplacee ($29efa)
{
	if (m_actif && !m_retard)
	{
		s16 d = base_monde() - m_x;
		if (d <= 0x5a && d > -0x52 && m_y <= 0xf4 && m_y + m_h > 0x2c)
			return;
	}
	m_fiche = f;
	m_table = cr_tables() + lw(f + 6);
	m_actif = 1;
	m_arret = 0;
	m_idx = 0;
	m_mort = 0;
	for (s16 k = 0; k < 8; k++)
		m_cpts[k] = 0;
	m_x = sw(f + 2);
	m_y = m_y0 = f[10];
	m_retard = f[11];
	m_img = sw(m_table);
	m_h = sw(m_table + 8);
	m_cpt = sw(m_table + 10);
}

// objet pris (attache 1 : $35714, puis loc_3165e selon le x de depart de la fiche) : dans la plaine, la torche de la
// zone 4 (x $1c50, $31772) : lumiere, son $300, "LIGHT!" (fiche $3fe90), icone dans le bandeau
static void monstre_pris()
{
	m_actif = 0;
	if (sw(m_fiche + 2) != 0x1c50)
		return;
	lumiere = 1;
	bruit(0x300);
	monstre_apparait(cr_fiches() + CF_TAILLE * CR_LIGHT);
}

static void monstre_logique()					// loc_35412
{
	if (!m_actif)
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
		s16 ret = sw(a1 + 14);
		bool saute = false;
		if (ret)
		{
			u8 &c = m_cpts[sw(a1 + 18)];
			if (!c)
				c = a1[17];
			if (--c)
			{
				m_idx -= ret;
				saute = true;
			}
		}
		if (!saute)
			m_idx = sw(a1 + 12) ? 0 : m_idx + 1;
		a1 = m_table + CR_ETAPE * m_idx;
		m_cpt = sw(a1 + 10);
		if (!m_mort)
			m_y = (m_y + sw(a1 + 2)) & 0xff;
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
		m_img = sw(a1);
		m_h = sw(a1 + 8);
		m_x += sw(a1 + 4);
		s16 dx = m_x - sw(m_fiche + 4);
		if ((dx >= -1 && dx <= 2) || m_fiche[14] == m_y)	// x limite ($3556a), y de fin ($35584)
		{
			if (m_fiche[13] || m_arret)			// fin du cycle : disparait, ou recommence
				m_actif = 0;
			else
			{
				m_x = sw(m_fiche + 2);
				m_y = m_y0;
				m_idx = 0;
				for (s16 k = 0; k < 8; k++)
					m_cpts[k] = 0;
				m_img = sw(m_table);
				m_h = sw(m_table + 8);
				m_cpt = sw(m_table + 10);
			}
			return;
		}
		m_y = (m_y + sw(a1 + 6)) & 0xff;
	}
	// contact ($35610)
	u8 att = m_fiche[12];
	if (att == 0xff)
		return;
	s16 d1 = m_x - base_monde();
	if (d1 < (att == 1 ? -2 : -8) || d1 > 10)
		return;
	s16 d2 = heros_y + M_VSTART + 2;
	s16 b = m_y + m_h;
	if (accroupi == ACC_BAS)
		b -= 14;
	if (b < d2 || d2 + 0x2d < m_y)
		return;
	if (lw(m_fiche + 18) & 1)					// derriere le premier plan (souterrains)
		return;
	if (att == 1)
		monstre_pris();
	else
		frapper_heros();
}

static void creatures_logique()					// sub_29c68
{
	s16 base = base_monde();
	const u8 *f = cr_fiches();
	for (s16 i = 0; i < lw(ob_crea + 16); i++, f += CF_TAILLE)
		if (sw(f) == base && !lw(f + 8) && lw(f + 16) == zone)
		{
			monstre_apparait(f);
			monstre_logique();
			return;
		}
	const u8 *a = ob_crea + ll(ob_crea + 12);		// bases d'arret
	for (s16 i = 0; i < lw(ob_crea + 18); i++, a += 6)
		if (sw(a) == base && !lw(a + 2) && lw(a + 4) == zone && m_actif)
		{
			if (m_fiche[13] || m_fiche[12])
				m_actif = 0;
			else
				m_arret = 1;
		}
	monstre_logique();
}

// le monstre est-il touche ? (loc_2ce88...) : d7 = ecart en hauteur, d2 = hauteur de la zone
static bool monstre_touche(s16 d7, s16 d2)
{
	if (!m_actif || !m_fiche[15])
		return false;
	s16 d1 = m_x - base_monde();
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

// evenement de la base $63a (sub_35ff6)
static void evt_63a()
{
	if (eb0_etape || !m_actif || m_idx || base_monde() != 0x63a)
		return;
	bruit(0x304);
	m_idx = 1;
	m_cpt = 10;
	eb0_etape = 1;
}

// --- explosion du gobelin (loc_2d0ba, sub_284ee) ----------------------------------------------------------------------
static s16 en_explosion, expl_x, expl_y, expl_img, expl_cpt;
static const s16 EXPL_TICKS = 5, EXPL_NB = 7;
static const s16 *expl_table = expl_eclats;		// eclats (dx, dy, sens des images) : gobelin, ou le boss de la zone 10
static s16 expl_n = 4;

static void exploser(const eb_t &e)
{
	s16 x = (e.x & -16) + 16;
	if (e.y < 120)
		x += 32;
	expl_x = x;
	expl_y = e.y - 14;
	expl_table = expl_eclats;
	expl_n = 4;
	en_explosion = 1;
	expl_img = 0;
	expl_cpt = EXPL_TICKS;
}

static void expl_logique()
{
	if (en_explosion && !--expl_cpt)
	{
		expl_cpt = EXPL_TICKS;
		if (++expl_img == EXPL_NB)
			en_explosion = 0;
	}
}

// --- coups portes ------------------------------------------------------------------------------------------------------
static void detruire_obstacle(ea_t &a)			// loc_2d1a0
{
	ea_detruits[a.fiche] = 1;
	a.etat = 0;
	const u8 *r = a.rec;
	const s8 *dxdy = (const s8 *)(r + 26);
	for (s16 k = 0; k < 6; k++)
	{
		ea_t &d = ena[3 + k];
		d.etat = 2 + k;
		d.x = a.x + *dxdy++;
		d.y = a.y + *dxdy++;
		d.bloque = 0;
		d.img = sw(r + 16) + k;
		d.chute = ea_debris_chute[k];
		d.rec = r;
	}
	if (sw(r + 22) == 1)						// statue : le monstre en sort
		monstre_apparait(cr_fiches() + CF_TAILLE * CR_STATUE);
	if (sw(r + 22) > 2)							// bonus
	{
		a.etat = 8;
		a.x += *dxdy++;
		a.y += *dxdy++;
		a.bloque = 0;
		a.img = sw(r + 18);
		a.cpt = EA_BONUS_TICKS;
	}
}

// le poing (ou le pied) touche-t-il ? d4-d5 : hauteur
static void poing_touche(s16 d4, s16 d5)
{
	if (monstre_touche(coup_k, coup_zone) || pf_boss_coup())	// (zone 10 : le boss, src/finale.inl)
	{
		poing_tests = 0;
		return;
	}
	s16 camera = 2 * base_monde();
	s16 d3 = direction > 0 ? POING_D : POING_G;
	for (s16 i = 0; i < EB_NB; i++)				// systeme B
	{
		eb_t &e = enb[i];
		if (!e.actif || !e.frappe)
			continue;
		const u8 *en = enb_entete(sw(e.script + EB_ETAPE * e.pas));
		s16 d1 = e.x - camera, d2 = d1 + 16 * sw(en);
		if (direction > 0)
			d2 += POING_MARGE_B;
		else
			d1 -= POING_MARGE_B;
		if (d1 > d3 || d2 < d3 || e.y > d5 || e.y + sw(en + 2) < d4)
			continue;
		poing_tests = 0;
		bruit(0x385);
		if (enb_gobelin() == e.rang)
		{
			e.actif = 0;
			exploser(e);						// le gobelin explose
		}
		else
		{
			e.frappe = 0;
			e.chute = 0;
			e.mort = !e.proj ? 1 : direction > 0 ? 2 : 3;
		}
		break;
	}
	for (s16 i = 0; i < EA_NB; i++)				// systeme A
	{
		ea_t &a = ena[i];
		if (!a.etat)
			continue;
		const u8 *en = enb_entete(a.img);
		s16 d1 = a.x - camera, d2 = d1 + 16 * sw(en);
		if (d1 > d3 || d2 < d3 || a.y > d5 || a.y + sw(en + 2) < d4 || a.etat != 1)
			continue;
		poing_tests = 0;
		if (--a.pv)
		{
			bruit(0x385);
			eclair = ECLAIR_TICKS;				// premier plan blanc
		}
		else
		{
			bruit(0x387);
			detruire_obstacle(a);
		}
		return;
	}
}

static void poing_test_touche()
{
	coup_k = 0xf;
	coup_zone = 6;
	// zone 10 : d'abord les squelettes (memes coups que les guerriers de l'arbre : vers la gauche debout ou accroupi,
	// debout vers la droite)
	if (zone == 10 && (direction < 0 ? arbre_poing_guerrierg() : !poing_bas && arbre_poing_guerrier()))
		return;
	if (poing_bas)
	{
		coup_k = 0x1b;
		poing_touche(POING_BAS_Y0, POING_BAS_Y1);
	}
	else
		poing_touche(POING_Y0, POING_Y1);
}

// coup de poing (sub_2cb52...) : vrai si un coup est en cours (ni saut ni marche ce tick)
static bool poing_logique(u8 j)
{
	s16 d1 = poing;
	if (!d1)
	{
		if (!(j & J_FEU))
			return false;
		if (accroupi && accroupi != ACC_BAS)
			return false;
		poing_bas = accroupi;
		poing = POING_SORTIE;
		bruit2(0x380);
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
		return true;
	}
	poing = 0;
	anim_cpt = 1;
	if (poing_bas)
	{
		heros_img = HEROS_BAS;					// accroupi : on continue avec l'accroupissement
		return false;
	}
	heros_img = 0;
	return true;
}

static bool accroupi_logique(u8 j)				// sub_2e266
{
	s16 d1 = accroupi;
	if (!d1)
	{
		if (!(j & J_BAS))
			return false;
		accroupi = ACC_DESCEND;
		acc_pas = 0;
		d1 = ACC_DESCEND;
	}
	if (d1 == ACC_DESCEND)
	{
		if (--anim_cpt > 0)
			return true;
		anim_cpt = 2;
		s16 p = acc_pas++;
		if (p == 3)
			accroupi = ACC_BAS;
		else
			heros_img = acc_descente[p];
		return true;
	}
	if (d1 == ACC_BAS)
	{
		if (!(j & J_BAS))
		{
			accroupi = ACC_RELEVE;
			acc_pas = 0;
		}
		return true;
	}
	if (--anim_cpt > 0)
		return true;
	anim_cpt = 3;
	s16 p = acc_pas++;
	if (p == 2)
		accroupi = 0;
	else
		heros_img = acc_releve[p];
	return true;
}

static void pied_logique(u8 j)					// coup de pied saute (loc_2da48)
{
	if (!pied)
	{
		if (!montee || !(j & J_FEU))
			return;
		pied = 1;
		bruit2(0x380);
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
		heros_img = HEROS_PIED;
		coup_k = 0x15;
		coup_zone = 8;
		poing_touche(heros_y + 42, heros_y + 50);
	}
	else
		heros_img = e;
}

// --- fosse de l'extremite gauche ($2eefe, sub_2c666, sub_2c794) ------------------------------------------------------
static const s16 FOSSE_BASE = 6;
static bool fosse_test(s16 d)
{
	if (d >= 0 || zone || base_monde() > FOSSE_BASE)	// (carte de la zone 0 : $2eeec)
		return false;
	fosse = 1;
	bruit(0x30f);
	cri_mort = 1;
	fosse_img = 0;
	fosse_cpt = 2;
	fosse_pas = 0;
	fosse_table = saut ? fosse_saut : fosse_marche;
	saut = 0;
	saut_avant = 0;
	poing = 0;
	return true;
}

static void fosse_logique()
{
	switch (fosse)
	{
	case 1:										// ouverture
		if (--fosse_cpt)
			return;
		fosse_cpt = 2;
		if (++fosse_img == 5)
		{
			fosse_img = 4;
			fosse = 2;
		}
		return;
	case 2:										// le heros tombe
	{
		s16 p = fosse_pas++;
		heros_y += fosse_table[p < 25 ? p : 24];
		if (heros_y + M_VSTART >= 0xda)
		{
			fosse = 3;
			bruit(0x386);
			fosse_cpt = 40;
		}
		return;
	}
	case 3:
		if (!--fosse_cpt)
		{
			fosse = 4;
			fosse_cpt = 2;
		}
		return;
	default:									// fermeture
		if (--fosse_cpt)
			return;
		fosse_cpt = 2;
		if (--fosse_img < 0)
		{
			fosse = 0;
			energie = 1;						// il meurt
		}
	}
}

// --- pieges : pic qui jaillit, piege au sol ---------------------------------------------------------------------------
static s16 pic_actif, pic_w, pic_y, pic_sort, pic_attend, pic_monte, pic_tombe;
static s16 piege_actif, piege_w, piege_img, piege_cpt, piege_pas, piege_arme, piege_repos;
static const s16 PIC_BAS = 0xda, PIEGE_Y = 0xd2;

static void pic_logique()
{
	s16 base = base_monde();
	if (!pic_actif)
	{
		if (zone == 10 || m_actif || base < 0x9a0 || (base > 0xbc5 && base < 0x10d1) || base > 0x11ce)
			return;
		pic_actif = 1;
		s16 h = hasard();
		if (h >= 0xc8)
			h -= 0x38;
		else if (h <= 0x5a)
			h += 0x64;
		pic_w = h + base;
		pic_y = PIC_BAS;
		pic_sort = 8;
		pic_attend = pic_monte = pic_tombe = 0;
		return;
	}
	if (pic_tombe)
	{
		pic_y += 4;
		if (!--pic_tombe)
			pic_actif = 0;
	}
	else if (pic_monte)
	{
		pic_y -= 4;
		if (!--pic_monte)
			pic_tombe = 24;
	}
	else if (pic_attend)
	{
		if (!--pic_attend)
		{
			pic_monte = 22;
			bruit(0x30f);
		}
	}
	else
	{
		pic_y--;
		if (!--pic_sort)
			pic_attend = 15;
	}
	s16 hs = pic_w - base;
	if (hs < 0x1e || hs >= 0xfc)
	{
		pic_actif = 0;
		return;
	}
	if (hs >= 0x80 && hs <= 0x92 && (pic_monte | pic_tombe) && heros_y + M_VSTART + 0x2e >= pic_y)
		frapper_heros();
}

static void piege_logique()
{
	s16 base = base_monde();
	if (!piege_actif)
	{
		s16 b = 0x17f, hs = 0xd9;
		if (direction < 0)
		{
			b = 0x21c;
			hs = 0x3c;
		}
		if (zone || base != b)					// (apparition : zone 0 seulement, sub_2c86e)
			return;
		piege_actif = 1;
		piege_w = base + hs;
		piege_cpt = 1;
		piege_pas = piege_img = piege_arme = piege_repos = 0;
		return;
	}
	s16 hs = piege_w - base;
	if (hs == (direction > 0 ? 0x3b : 0xda))
	{
		piege_actif = 0;
		return;
	}
	if (piege_arme && !--piege_cpt)
	{
		s16 e = piege_etapes[piege_pas];
		if (e == PIEGE_FIN)
		{
			piege_repos = 70;
			piege_arme = 0;
			piege_pas = 0;
			piege_cpt = 1;
			return;
		}
		if (e == PIEGE_SON)
		{
			e = 2;
			bruit(0x288);
		}
		piege_img = e;
		piege_cpt = 2;
		piege_pas++;
	}
	if (invuln)
		return;
	if (piege_repos && --piege_repos)
		return;
	if (hs < 0x85 || hs > 0x8d)
		return;
	piege_arme = 1;
	if (heros_y + M_VSTART + 0x2c >= PIEGE_Y)
		frapper_heros();
}

// --- mort ---------------------------------------------------------------------------------------------------------------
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
	if (mort == MORT_ETAPES + 1)
	{
		fin_partie = 1;
		return;
	}
	const u8 *e = ob_mort + 8 * (mort - 1);
	mort++;
	heros_img = sw(e);
	heros_ligne0 = sw(e + 2);
	heros_haut = sw(e + 4);
	heros_y += sw(e + 6);
}

// --- palette du premier plan selon la position (loc_36e0e) ------------------------------------------------------------
static s16 pp_courante;							// rang de la palette (couleurs 9-15 des lignes 0-174)
static inline const u8 *pp_passages() { return ob_pp + 6 + 14 * lw(ob_pp); }

static void passages_pp()						// au passage exact de la base : palette de droite ou de gauche
{
	if (zone == 10)								// zone 10 : seulement sans objet du systeme B actif (loc_36ff0)
		for (s16 i = 0; i < EB_NB; i++)
			if (enb[i].actif)
				return;
	s16 base = base_monde();
	const u8 *p = pp_passages();
	for (s16 n = lw(ob_pp + 2); n > 0; n--, p += 6)
		if (sw(p) == base)
		{
			pp_courante = lw(p + (direction > 0 ? 2 : 4));
			return;
		}
}

static void pp_depart()							// depart : celle du depart, ou (variantes de test) celle de la position
{
	s16 base = base_monde();
	pp_courante = lw(ob_pp + 4);
	const u8 *p = pp_passages();
	for (s16 n = lw(ob_pp + 2); n > 0 && sw(p) <= base; n--, p += 6)
		pp_courante = lw(p + 2);
}

// --- entrees (sub_2dccc : haut pousse debout ou en marche) ---------------------------------------------------------------
// Devant le puits du depart (bases $68e-$6a3) ou la porte de l'arbre-maison ($147-$14e : son $389), au lieu de sauter,
// le heros se tourne (image 3/4) pendant ENTREE_DOS ticks, puis de face, et le jeu change de niveau (loc_28b5a,
// loc_3049a) ; porte du chateau ($1bb9-$1bc6, zone 4 : son $389, loc_2e938).
static const s16 ENTREE_DOS = 5;
enum { NIVEAU_PUITS = 1, NIVEAU_ARBRE, NIVEAU_CHATEAU };
static s16 entree_niveau;							// (niveau de l'entree prise)
static s16 entree_t;								// 0, ou ticks depuis l'entree prise (plus de commandes)
static s16 niveau_demande;						// entree finie : niveau a charger (plaine.cpp)
static const s16 PUITS_BASE0 = 0x68e, PUITS_BASE1 = 0x6a3, ARBRE_BASE0 = 0x147, ARBRE_BASE1 = 0x14e;
static const s16 PUITS_SORTIE_BASE = 0x69e;		// retour a la plaine en sortant du puits (loc_1ebc6)
static const s16 CHATEAU_BASE0 = 0x1bb9, CHATEAU_BASE1 = 0x1bc6, CH_SORTIE_BASE = 0x1bbe;	// (sortie : loc_28d60)

static bool entree_test()
{
	if (zone == 10)								// zone 10 : aucune ($2dd1c)
		return false;
	s16 base = base_monde();
	if (zone == 0 && base >= ARBRE_BASE0 && base <= ARBRE_BASE1)
	{
		bruit(0x389);							// arbre-maison (sub_2dccc) : porte ouverte, "IT OPENS"
		entree_niveau = NIVEAU_ARBRE;
		welcome = WELCOME_TICKS;				// ($37b3e = $fa, $37b42 = $ca9a : meme place que WELCOME)
		welcome_img = 1;
		porte_x = (s16)(((8 - 2 * (base - 0x14a)) & 15) + 128);	// (x 128 + decalage fin du premier plan :
																//  8 a la base $14a, - 2 par pas ; etat maison1)
	}
	else if (base >= PUITS_BASE0 && base <= PUITS_BASE1)
		entree_niveau = NIVEAU_PUITS;
	else if (base >= CHATEAU_BASE0 && base <= CHATEAU_BASE1)
	{
		bruit(0x389);							// porte du chateau ($2df74)
		entree_niveau = NIVEAU_CHATEAU;
	}
	else
		return false;
	entree_t = 1;
	heros_img = HEROS_TROIS_QUARTS;
	return true;
}

static void entree_logique()
{
	if (++entree_t == ENTREE_DOS + 1)
	{
		heros_img = HEROS_FACE;					// ici, l'original change de niveau
		niveau_demande = entree_niveau;
	}
}

// --- depart ------------------------------------------------------------------------------------------------------------
static void depart_plaine(s32 camera, bool vrai_depart)
{
	cam = camera;
	fin_partie = 0;
	cri_mort = 0;
	direction = 1;
	heros_y = HEROS_Y0;
	energie = ENERGIE_DEPART + energie_bonus;
	heros_img = 0;
	anim_cpt = 1;
	demi_tour = saut = saut_avant = poing = accroupi = montee = pied = 0;
	en_explosion = eclair = fosse = eb0_etape = pf_fin = ap_efface = 0;
	guerriers_vider();
	pic_actif = piege_actif = m_actif = 0;
	welcome = vrai_depart ? WELCOME_TICKS : 0;
	welcome_img = porte_x = 0;
	invuln = flash = mort = heros_ligne0 = 0;
	heros_haut = HEROS_HAUT;
	memset(enb, 0, sizeof(enb));
	memset(ena, 0, sizeof(ena));
	memset(ea_detruits, 0, sizeof(ea_detruits));
	coeur_cpt = 1;
	coeur_img = 0;
	entree_t = niveau_demande = 0;
	pp_depart();
	zone = base_monde() >= ZONE4_DEBUT ? 4 : 0;	// (variantes de test placees en zone 4)
	lumiere = 0;
	morceau = musique = zone ? 3 : 2;
}

#if ECRANS
// retour a la plaine a la base `base`, regard dans le sens `dir` (loc_1ebc6 : sortie du puits) : comme un depart, sans
// le message, energie et torche gardees, musique de la plaine (morceau 2, beast-falcon retour_plaine)
static void retour_plaine(s16 base, s16 dir)
{
	s16 e = energie, l = lumiere;
	depart_plaine(2 * (s32)base, false);
	energie = e;
	lumiere = l;
	direction = dir;
	morceau = musique = 2;
}
#endif

#include "finale.inl"

// --- un tick ------------------------------------------------------------------------------------------------------------
static void logique(u8 j)
{
	ticks_jeu++;
	if (!--coeur_cpt)							// coeur : une image tous les energie / 4 ticks ($3473e)
	{
		coeur_cpt = energie >> 2;
		if (!coeur_cpt)
			coeur_cpt = 1;
		if (++coeur_img == OB_COEUR_NB)
			coeur_img = 0;
	}
	if (invuln)
		invuln--;
	if (flash)
		flash--;
	if (welcome)
		welcome--;
	if (eclair)
		eclair--;
	expl_logique();
	if (pf_fin)									// zone 10 : boss abattu, le jeu est arrete (src/finale.inl)
	{
		pf_fin_logique();
		return;
	}
	if (energie < ENERGIE_MORT)
		mourir();
	else if (fosse)
		fosse_logique();
	else if (entree_t)							// entree prise : plus de commandes
		entree_logique();
	else if (demi_tour)
	{
		heros_img = demi_tour_images[demi_tour - 1];
		if (demi_tour == 3)
			direction = -direction;				// images dans le nouveau sens a partir de l'etape 3
		if (++demi_tour == 6)
			demi_tour = 0;
	}
	else
	{
		bool en_saut = saut != 0;
		if (en_saut)
			pied_logique(j);
		else if (poing_logique(j) || accroupi_logique(j))
			goto fin;
		else if ((j & J_HAUT) && entree_test())	// devant une entree : on entre au lieu de sauter
			goto fin;
		else if (j & J_HAUT)
		{
			bruit(0x382);
			heros_img = HEROS_SAUT;
			saut = montee = 1;
			pied = saut_avant = 0;
			s16 d = (j & J_DROITE) ? 1 : (j & J_GAUCHE) ? -1 : 0;
			if (d && d == direction)
				saut_avant = d;
			en_saut = true;
		}
		if (en_saut)
		{
			s8 v = (s8)ob_saut[saut - 1];
			saut++;
			if (v == 0x32)						// atterrissage
			{
				heros_y += 5;
				heros_img = 0;
				saut = montee = pied = 0;
			}
			else
			{
				if (v == -1)
					montee = 0;
				heros_y -= v;
			}
			if (saut_avant)						// en avant : comme la marche, sans animation
			{
				if (fosse_test(saut_avant))
					goto fin;
				if (!obstacle_bloque(saut_avant))
					cam += 2 * saut_avant;
			}
			if (!saut)
				saut_avant = 0;
		}
		else
		{
			s16 d = (j & J_DROITE) ? 1 : (j & J_GAUCHE) ? -1 : 0;
			if (!d)
			{
				heros_img = 0;
				anim_cpt = 1;
			}
			else if (d != direction)
				demi_tour = 1;					// changement de sens : rien d'autre a ce tick
			else if (!fosse_test(d))
			{
				if (!obstacle_bloque(d) && (d > 0 || cam > 2))
					cam += 2 * d;
				if (--anim_cpt <= 0)
				{
					anim_cpt = ANIM_TICKS;
					if (++heros_img > HEROS_COURSE)
						heros_img = 1;
				}
			}
		}
	}
fin:
	passages_pp();
	zones_logique();
#if ENNEMIS
	ennemis_logique();
	obstacles_logique();
	creatures_logique();
	evt_63a();
	piege_logique();
	pic_logique();
	pf_guerriers_logique();
#endif
}
