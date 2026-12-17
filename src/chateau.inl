//======================================================================================================================
//	Le chateau (zones 5-7), porte de beast-falcon (src/castle.i ; analyse : docs/analysis.md de beast-falcon,
//	"The castle") : il tourne dans le moteur des souterrains (a_chateau), comme dans l'original. Donnees : CHATEAU.BIN
//	(make_souter.py --chateau : sa carte et ses tuiles dans le jeu 0 du rendu, ses jeux de couleurs dans APAL).
//	Arrivee, zones 5-7 (passages), murs, haut sans effet, porte de sortie, couleurs : points de passage (avec la torche)
//	ou obscurite (sans : docs/chateau-ste.md), musique (banque SONCHAT, morceaux 1-3). Pas encore : creatures,
//	systemes A et B, arme, objet de la zone 6, hydre, le jetpack (zone 8).
//	Inclus par arbre.inl (avant arbre_tick).
//======================================================================================================================

static const s16 CH_PORTE0 = 0x1ff9, CH_PORTE1 = 0x2007;	// porte (rangee $30, haut : $2df7e)
static const s16 CH_HAUT_R = 0x3e, CH_HAUT_BASE = 0x1e9d;	// rangee $3e : haut sans effet avant la base $1e9d ($2de22)
// jeux de couleurs (APAL de CHATEAU.BIN : CHATEAU_PALETTES de beast-falcon) ; CH_K : bande inchangee
enum { CH_DEF, CH_N1, CH_C4 = 6, CH_D2, CH_E0, CH_EE, CH_FC, CH_0A, CH_18, CH_26, CH_34, CH_42, CH_BLANC, CH_K = -1 };
static void chateau_couleurs(const s8 *c);
static void jet_debut();
static void hydre_effacer();
static const s16 CH_OBSCUR_NOIR = 3;			// obscurite : a partir de ce palier, le fond en noir (docs/chateau-ste.md)

static void chateau_out()						// panneau "OUT" a l'arrivee (fiche CH_CR_OUT, $40224 : sub_29e22)
{
	monstre_apparait(cr_fiches() + CF_TAILLE * CH_CR_OUT);
}


// --- systeme A (sub_2bee6) : obstacles destructibles (jarres...), debris, bonus ; l'obstacle de la zone 6 (rangee $3e)
// libere l'arme. Donnees : apres les groupes du systeme B (ENB, 3e long ; make_souter.py enb_bloc_chateau) : par
// groupe zone, base, rangee, nombre d'objets, puis les objets de 40 o (comme ENA_FICHE de la plaine, src/jeu.inl)
struct ea_t
{
	s16 etat, x, y, bmin, bmax, bloque, img, pv, fiche;	// etat : 0 libre, 1 intact, 2-7 debris, 8 bonus, 9 ramasse
	const u8 *rec;
	s16 chute, cpt;
};
static const int EA_NB = 9, ENA_REC = 40, EA_BONUS_TICKS = 200, CHUTE_NB = 42;
static ea_t ena[EA_NB];
static u8 ea_detruits[CH_EA_FICHES + SO_EA_FICHES];	// (chateau, puis souterrains : le tonneau de la zone 2)
static const s8 ch_chute[CHUTE_NB] = CH_CHUTE;	// debris : dy par tick ($2bebc)
static const s16 ea_debris_dx[] = { -2, -4, 0, 1, 2, 4 };	// $2c110
static const s16 ea_debris_chute[] = { 3, 6, 0, 2, 6, 3 };	// $2d222

static void ea_detruits_raz()
{
	for (u16 k = 0; k < sizeof(ea_detruits); k++)
		ea_detruits[k] = 0;
}

static void ea_vider()
{
	for (s16 i = 0; i < EA_NB; i++)
		ena[i].etat = 0;
}

static void ea_etat(ea_t &a, s16 base)			// debris et bonus (loc_2c0be)
{
	if (a.etat < 8)
	{
		s16 c = a.chute++;
		a.y += ch_chute[c < CHUTE_NB ? c : CHUTE_NB - 1];
		a.x += ea_debris_dx[a.etat - 2];
		if (a.y >= EB_SOL)
			a.etat = 0;
		return;
	}
	if (!--a.cpt || a.y >= EB_SOL)
	{
		a.etat = 0;
		return;
	}
	if (a.etat != 8)
		return;
	(void)base;
	s16 d1 = a.x - arbre_camera();				// ramasse ? ($2c1e0 : x - camera $382d4)
	if (d1 >= 0x196 || d1 + 32 < 0x188)
		return;
	s16 d2 = heros_y + 2;
	s16 b = a.y + aw(a.rec + 24);
	if (accroupi == ACC_BAS)
		b -= 14;
	if (b <= d2 || d2 + 42 < a.y)
		return;
	a.etat = 9;
	bruit(0x30e);
	a.cpt = EA_BONUS_TICKS;
	a.img = aw(a.rec + 20);
	s16 v = aw(a.rec + 22);
	if (v > 100)
		energie -= v - 100;
	else
	{
		energie += v - 2;
		if (energie > ENERGIE_MAX + energie_bonus)	// (plafond : energie_plafond de beast-falcon)
			energie = ENERGIE_MAX + energie_bonus;
	}
}

// a chaque tick : apparition d'un groupe (au passage exact de sa base et de sa rangee, si aucun objet actif),
// disparition quand la base vaut une borne ($2c186) ; debris et bonus
static void obstacles_logique()
{
	s16 base = arbre_base();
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
	if (actifs)
		return;
	const u8 *g = ob_enb + al(ob_enb + 8);		// (chateau : CHATEAU.BIN ; arbre et souterrain du puits : le tonneau de
	s16 nf = a_chateau ? 0 : CH_EA_FICHES;		//  la zone 2, SOUTER.BIN ; fiches apres celles du chateau)
	for (s16 n = a_chateau ? CH_EA_NB : SO_EA_NB; n > 0; n--)
	{
		s16 z = aw(g), b = aw(g + 2), r = aw(g + 4), nb = aw(g + 6);
		g += 8;
		if (z == a_zone && b == base && r == s_rang)
		{
			for (s16 k = 0; k < nb; k++, g += ENA_REC)
			{
				s16 fiche = aw(g + 14) + nf;
				if (ea_detruits[fiche])			// deja detruit : ne reapparait plus ($2bfba)
					continue;
				ea_t &a = ena[k];
				a.etat = 1;
				a.x = aw(g) + arbre_camera();		// (camera $382d4 : 2 x base au chateau, arbre_camera sous terre)
				a.y = aw(g + 2);
				a.bmin = aw(g + 4);
				a.bmax = aw(g + 6);
				a.bloque = aw(g + 8);
				a.img = aw(g + 10);
				a.pv = aw(g + 12);
				a.fiche = fiche;
				a.rec = g;
			}
			return;
		}
		g += ENA_REC * nb;
	}
}

// la marche (sens d) est-elle bloquee par un obstacle ? ($2f7ae, $2ef4c) : bord gauche a x - camera = $196 (vers la
// droite), bord droit a $182 (vers la gauche)
static bool obstacle_bloque(s16 d)
{
	s16 camera = arbre_camera();
	for (s16 i = 0; i < EA_NB; i++)
	{
		const ea_t &a = ena[i];
		if (a.etat != 1 || !a.bloque)
			continue;
		if (d > 0 ? a.x - camera == 0x196 : a.x + 16 * aw(enb_entete(a.img)) - camera == 0x182)
			return true;
	}
	return false;
}

static void detruire_obstacle(ea_t &a)			// loc_2d1a0 : 6 debris (emplacements 3-8), le bonus a sa place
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
		d.img = aw(r + 16) + k;
		d.chute = ea_debris_chute[k];
		d.rec = r;
	}
	if (a_chateau && aw(r + 22) == 1)			// l'obstacle de l'arme : elle apparait ($39c80)
		monstre_apparait(cr_fiches() + CF_TAILLE * CH_CR_ARME);
	if (aw(r + 22) > 2)							// bonus
	{
		a.etat = 8;
		a.x += *dxdy++;
		a.y += *dxdy++;
		a.bloque = 0;
		a.img = aw(r + 18);
		a.cpt = EA_BONUS_TICKS;
	}
}

// coup de poing (apres le systeme B) : obstacle intact touche (sub_2d126 / sub_2d130) ; vrai s'il l'est
static bool obstacle_poing(s16 camera, s16 d3, s16 d4, s16 d5)
{
	for (s16 i = 0; i < EA_NB; i++)
	{
		ea_t &a = ena[i];
		if (!a.etat)
			continue;
		const u8 *en = enb_entete(a.img);
		s16 d1 = a.x - camera, d2 = d1 + 16 * aw(en);
		if (d1 > d3 || d2 < d3 || a.y > d5 || a.y + aw(en + 2) < d4 || a.etat != 1)
			continue;
		poing_tests = 0;
		if (--a.pv)
			bruit(0x385);						// (beast-falcon : eclair du premier plan de la plaine, sans effet ici)
		else
		{
			bruit(0x387);
			detruire_obstacle(a);
		}
		return true;
	}
	return false;
}

// l'arme prise (creature x $1e78, loc_317a8) : en main ($382ea = 3), son $30e, plus d'obstacles
static void chateau_arme_prise()
{
	arme = 3;
	bruit(0x30e);
	ea_vider();
}

// --- arme du chateau ($382ea = 3 ; images du heros $386d0 : CH_HEROS_A). Le feu tire au lieu de frapper (loc_2cbcc :
// une fois par appui, $37b7e ; la marche continue), au plus 2 projectiles en vol dans chaque sens (sub_2cb98), son $389.
// Projectile (16x9) : x = camera + $1a (unites de la camera), HSTART / 2 = celui du heros + $d (a gauche : - 5), VSTART =
// celui du heros + $10 (+ $d accroupi) ; a chaque tick ($34c3e) x +/- 6, HSTART +/- 3 ; disparait a HSTART $d8 (a
// gauche $3f). Il touche (dans cet ordre) la creature, le systeme B (sauf en zone 7), le systeme A, et l'hydre (zone 7,
// rangee $3e : un projectile vers la droite a x >= $4564, loc_34fe0).
struct tir_t { s16 actif, x, hs, vs; };
static const s16 TIR_NB = 4, TIR_HS_HEROS = 0x86, TIR_H = 9, HYDRE_X = 0x4564, HYDRE_COUPS = 16;
static tir_t tirs[TIR_NB];						// 0-1 a droite, 2-3 a gauche
static s16 tir_appui;							// feu deja tenu ($37b7e)
static s16 ch_usage;							// objet de la zone 6 en train de servir : ticks ($382f4)

static void tirs_vider()						// (a l'entree, comme beast-falcon souterrain_niveau)
{
	for (s16 k = 0; k < TIR_NB; k++)
		tirs[k].actif = 0;
	tir_appui = ch_usage = 0;
}

static void bruit_coup()						// coup sur une creature ou un objet (sub_2d088) : $385, $182 en zone 8
{
	bruit(a_zone == 8 ? 0x182 : 0x385);
}

// feu avec l'arme (appele par poing_logique) : vrai si l'objet de la zone 6 commence a servir (sinon la marche continue)
static bool chateau_feu(u8 j)
{
	if (!(j & J_FEU))
	{
		tir_appui = 0;							// ($2da32)
		return false;
	}
	if (tir_appui)
		return false;
	tir_appui = 1;
	if (accroupi == ACC_BAS && s_rang == 0x3e - CH_R && direction > 0)	// objet de la zone 6 ($2cd1e) : accroupi,
	{																	//  rangee $3e, regard a droite, base $20dc-$20e8
		s16 b = arbre_base();
		if (b >= 0x20dc && b <= 0x20e8)
		{
			ch_usage = 0x30;					// ($382f4)
			return true;
		}
	}
	tir_t *t = tirs + (direction < 0 ? 2 : 0);	// un emplacement libre dans le sens du regard (2 au plus)
	if (t->actif)
		t++;
	if (t->actif)
		return false;
#if JET_TIR_MUET
	if (a_zone < 8)
#endif
	bruit(a_zone >= 8 ? 0x185 : 0x389);			// ($2cbde)
	t->actif = 1;
	t->x = arbre_camera() + 0x1a;
	t->hs = direction < 0 ? TIR_HS_HEROS - 5 : TIR_HS_HEROS + 0xd;
	t->vs = heros_y + M_VSTART + 0x10 + (accroupi == ACC_BAS ? 0xd : 0);
	return false;
}

// objet de la zone 6 en train de servir ($382f4, sub_32792) : $30 ticks, images 14 / 15 selon le bit 3 du compteur, puis
// 13 ; s'il a ete pris ($382f2) : son $30e, creature effacee, et le passage de la base $20f4 s'ouvre ($382f3)
static void chateau_usage()
{
	heros_img = (ch_usage & 8) ? H_PBAS_A : H_PBAS_B;	// (images 14, 15 de l'original)
	if (--ch_usage)
		return;
	heros_img = H_BAS;							// (image 13)
	if (!ch_obj6)
		return;
	bruit(0x30e);
	m_actif = 0;
	ch_objet_servi = 1;
}

// projectile t contre la creature (sub_34d4c) : frappable et pas deja touchee, x - x tir / 2 de -13 a 6, y qui se
// recouvrent (9 lignes) : projetee (d5 : 2 a droite, 1 a gauche), son $385
static void tir_creature(tir_t &t, s16 d5)
{
	if (!m_actif || m_mort || !m_fiche[15])
		return;
	s16 d1 = m_x - (s16)((u16)t.x >> 1);
	if (d1 > 6 || d1 < -13 || m_y + m_h < t.vs || t.vs + 9 < m_y)
		return;
	m_mort = d5;
	m_chute = 0;
	t.actif = 0;
	heros_derriere = 0;
	bruit_coup();
}

// projectile contre le systeme B (sub_34e64) : x - (x tir + $17c) <= $c, bord droit >= 4, y qui se recouvrent : le
// projectile disparait ; frappable et pas deja touche : il tombe (projete du cote du tir)
static void tir_systeme_b(tir_t &t, bool gauche)
{
	s16 d5 = t.x + 0x17c, d4 = t.vs - M_VSTART;
	for (s16 i = 0; i < (a_zone == 9 ? 9 : EB_NB); i++)	// (zone 9 : objets 0-8 seulement, $34e76)
	{
		eb_t &e = enb[i];
		if (!e.actif)
			continue;
		const u8 *en = enb_entete(aw(e.script + EB_ETAPE * e.pas));
		s16 d0 = e.x - d5;
		if (d0 > 0xc || d0 + 16 * aw(en) < 4 || e.y + aw(en + 2) < d4 || d4 + 9 <= e.y)
			continue;
		t.actif = 0;
		if (!e.frappe || e.mort)
			return;
		bruit_coup();
		e.frappe = 0;
		e.chute = 0;
		e.mort = !e.proj ? 1 : gauche ? 3 : 2;
		return;
	}
}

// projectile contre le systeme A (sub_34f72, 3 premiers emplacements) : obstacle intact, x - (x tir + $17c) <= 6, bord
// droit >= 6, y qui se recouvrent : comme un coup de poing (loc_2d1a0)
static void tir_systeme_a(tir_t &t)
{
	s16 d5 = t.x + 0x17c, d4 = t.vs - M_VSTART;
	for (s16 i = 0; i < 3; i++)
	{
		ea_t &a = ena[i];
		if (a.etat != 1)
			continue;
		const u8 *en = enb_entete(a.img);
		s16 d0 = a.x - d5;
		if (d0 > 6 || d0 + 16 * aw(en) < 6 || d4 > a.y + aw(en + 2) || a.y > d4 + 9)
			continue;
		t.actif = 0;
		if (--a.pv)
			bruit_coup();						// (beast-falcon : eclair du premier plan de la plaine, sans effet ici)
		else
		{
			bruit(a_zone == 8 ? 0x384 : 0x387);	// ($2d24a)
			detruire_obstacle(a);
		}
		return;
	}
}

static void chateau_tirs()						// projectiles, a chaque tick ($34c3e-$34fe0)
{
	for (s16 k = 0; k < TIR_NB; k++)
	{
		tir_t &t = tirs[k];
		if (!t.actif)
			continue;
		bool gauche = k >= 2;
		t.x += gauche ? -6 : 6;
		t.hs += gauche ? -3 : 3;
		if (t.hs == (gauche ? 0x3f : 0xd8))
		{
			t.actif = 0;
			continue;
		}
		tir_creature(t, gauche ? 1 : 2);
	}
	if (a_zone != 7)							// systeme B (sauf en zone 7, $34dd0), puis A
		for (s16 k = 0; k < TIR_NB; k++)
			if (tirs[k].actif)
				tir_systeme_b(tirs[k], k >= 2);
	for (s16 k = 0; k < TIR_NB; k++)
		if (tirs[k].actif)
			tir_systeme_a(tirs[k]);
	if (a_zone != 7 || s_rang != 0x3e - CH_R || hydre_morte)	// hydre ($34fe0) : le 1er projectile a droite, sinon
		return;													//  le 2e
	tir_t *t = 0;
	if (tirs[0].actif)
	{
		if (tirs[0].x >= HYDRE_X)
			t = &tirs[0];
	}
	else if (tirs[1].actif && tirs[1].x >= HYDRE_X)
		t = &tirs[1];
	if (!t)
		return;
	t->actif = 0;								// ($35044) son $314, eclair, un coup de plus
	bruit(0x314);
	a_eclair = 4;
	hydre_coups++;
}

// eclair d'un coup sur l'hydre ($37e8c = 4, sub_3617e) : bandes 0 et 1 blanches tant que le compteur depasse 2, puis
// $5b142 (zone 7)
static const s16 CH_EXPL = 37;					// (APAL : $5b00e, explosion de l'hydre et du boss)
static void chateau_eclair()
{
	s16 d = a_eclair;
	if (!d)
		return;
	a_eclair--;
	static const s8 blanc[4] = { CH_BLANC, CH_BLANC, CH_K, 0 }, z7[4] = { CH_42, CH_42, CH_K, 0 };
	static const s8 blanc9[4] = { CH_BLANC, CH_BLANC, CH_BLANC, 0 }, z9[4] = { 35, 35, 35, 0 };	// (zone 9 : les 3
	if (a_zone == 9)																			//  bandes, puis $5b1dc)
		chateau_couleurs(d > 2 ? blanc9 : z9);
	else
		chateau_couleurs(d > 2 ? blanc : z7);
}

// tuiles de l'hydre effacees de la carte (colonnes 79-84, rangees 38-44) : indice dans la carte, nombre de tuiles
static const s16 hydre_carte[][2] = { { 0x125b, 1 }, { 0x125c, 2 }, { 0x1296, 2 }, { 0x12d1, 1 }, { 0x12d2, 4 },
	{ 0x12d6, 1 }, { 0x130c, 4 }, { 0x1310, 2 }, { 0x1347, 1 }, { 0x1348, 4 }, { 0x134c, 1 }, { 0x1382, 4 },
	{ 0x1386, 2 } };
static void hydre_effacer()
{
	for (const auto &h : hydre_carte)
		for (s16 k = 0; k < h[1]; k++)
			carte_ecrire(h[0] + k, 0);
}

// eclats de l'explosion ($3660a : decalages de 84 octets par ligne -> x, y, sens)
static const s16 hydre_eclats[] = { 0,24,0, 48,49,1, 96,70,1, 48,115,1, 112,109,0, 144,115,1, 64,16,0, 128,10,1,
	176,16,0, 128,55,0, 176,49,0, 176,115,0, 160,85,1, 80,103,0, 32,10,1, 96,41,1 };
static void hydre_fin() { musique(2); }			// fin de l'explosion en zone 7 : morceau 2 ($28728)

// mort de l'hydre au 16e coup ($35066) : emplacements 0-5 du systeme B vides, ses tuiles effacees de la carte, explosion
// (comme celle du gardien : coin = l'emplacement 0), puis le passage de la base $226e s'ouvre ($382f6)
static void hydre_logique()
{
	if (hydre_coups != HYDRE_COUPS)
		return;
	hydre_coups = 0;
	g_x = enb[0].x & -16;
	g_y = enb[0].y;
	for (s16 k = 0; k < 6; k++)
		enb[k].actif = 0;
	hydre_morte = 1;
	hydre_effacer();
	zone_tuiles(0);								// (tuiles visibles : groupes pleins des rubans a reecrire)
	g_expl = GARDIEN_EXPL;
	g_eclats = hydre_eclats;
	g_n = 15;
	g_n2 = -1;
	g_fin = hydre_fin;
	a_eclair = 0;
	static const s8 c[4] = { CH_EXPL, CH_EXPL, CH_K, 0 };	// couleurs de l'explosion, bandes 0 et 1 (sub_284ee)
	chateau_couleurs(c);
}

static void chateau_obj6_prise()				// objet de la zone 6 pris (creature x $22dd, loc_31874) : son $300, icone
{
	ch_obj6 = 1;
	bruit(0x300);
}

// 3 bandes puis limite des bandes 0 et 1 (lignes depuis le haut du decor ; 0 : inchangee)
static void chateau_couleurs(const s8 *c)
{
	for (s16 k = 0; k < 3; k++)
		if (c[k] >= 0)
			a_bandes[k] = c[k];
	if (c[3])
		BANDES_Y[0] = Y_DECOR + (u8)c[3];
}

// zone (5-7) : la carte et les tuiles ne changent pas (seuls les ennemis, plus tard)
static void chateau_zone(s16 z)
{
	for (s16 k = 0; k < CH_EA_FICHES; k++)		// obstacles intacts (fichier de la zone relu)
		ea_detruits[k] = 0;
	a_zone = z;
	a_coldec = 0;
	a_basedec = CHATEAU_BASE0 - ARBRE_BASE0;
}

// arrivee (beast-falcon chateau_entree) : couleurs $5b206 partout (sub_36b92), zone 5, base $2000, rangee $30
static void chateau_entree()
{
	static const s8 defaut[4] = { CH_DEF, CH_DEF, CH_DEF, 75 };
	chateau_couleurs(defaut);
	chateau_zone(5);
	zone_tuiles(0);
	a_x = CHATEAU_X0;
	s_rang = 0x30 - CH_R;
#ifdef CHATEAU_X								// (test : -DCHATEAU_X=n -DCHATEAU_RANG=r, r comme $382e2 ; le fond comme
	a_x = CHATEAU_X;							//  apres la marche, a mi-vitesse)
	s_fond_p = (s16)(((CHATEAU_X - CHATEAU_X0) / 2 + 320 * 20) % 320);
#endif
#ifdef CHATEAU_RANG
	s_rang = CHATEAU_RANG - CH_R;
#endif
#ifdef CHATEAU_ZONE								// (test : -DCHATEAU_ZONE=6 ou 7)
	chateau_zone(CHATEAU_ZONE);
#endif
#ifdef CH_ARME									// (test : -DCH_ARME=1 : arme en main)
	arme = 3;
#endif
#ifdef CH_HYDRE									// (test : -DCH_HYDRE=1 : hydre de la zone 7 tuee, ses tuiles effacees)
	hydre_morte = 1;
	hydre_effacer();
#endif
	direction = 1;
#ifdef CHATEAU_DIR								// (test : -DCHATEAU_DIR=-1 : regard a gauche)
	direction = CHATEAU_DIR;
#endif
}

// passages entre les zones (boucle principale, $31bbe-$31d36), a la base et la rangee exactes : zone de depart, base,
// rangee ($382e2), zone d'arrivee ; vers la zone 6 en rangee $30, ou vers la zone 5 hors des rangees $31 et $39 : heros
// debout (image 0)
static void chateau_passages()
{
	static const s16 table[][4] = { { 5, 0x1f30, 0x19, 6 }, { 5, 0x1f64, 0x30, 6 }, { 5, 0x2070, 0x33, 6 },
		{ 5, 0x2150, 0x3c, 7 }, { 6, 0x1f4b, 0x21, 5 }, { 6, 0x1f95, 0x30, 5 }, { 6, 0x2070, 0x31, 5 },
		{ 7, 0x2150, 0x39, 5 } };
	s16 b = arbre_base(), r = s_rang + CH_R;
	if (a_zone == 7 && r == 0x3e && b == 0x22d9)	// zone 7, rangee $3e, base $22d9 : le jetpack ($31cd2)
	{
		jet_debut();
		return;
	}
	for (s16 k = 0; k < (s16)(sizeof(table) / sizeof(table[0])); k++)
		if (table[k][0] == a_zone && table[k][1] == b && table[k][2] == r)
		{
			s16 z = table[k][3];
			if ((z == 6 && r == 0x30) || (z == 5 && r != 0x31 && r != 0x39))
				heros_img = H_DEBOUT;
			chateau_zone(z);
			return;
		}
}

// marche a droite (avant le pas, $2f67e) : un mur arrete le heros ? Rangee $3e : a la base $226e tant que l'hydre vit
// ($382f6), a la base $20f4 tant que l'objet de la zone 6 n'a pas servi ($382f3)
static bool chateau_mur()
{
	if (s_rang != 0x3e - CH_R)
		return false;
	s16 b = arbre_base();
	return (b == 0x226e && !hydre_morte) || (b == 0x20f4 && !ch_objet_servi);
}

static bool chateau_haut_bloque()				// haut sans effet (rangee $3e avant la base $1e9d, $2de22)
{
	return s_rang == CH_HAUT_R - CH_R && arbre_base() < CH_HAUT_BASE;
}

// haut devant la porte (rangee $30, bases $1ff9-$2006, $2df7e) : le heros se tourne (image 24, 5 ticks : $2df42,
// sub_30136, sans bruit), puis la sortie (loc_28d60)
static const s16 CH_PORTE_TICKS = 5;
static bool chateau_porte_test()
{
	s16 b = arbre_base();
	if (s_rang != 0x30 - CH_R || b < CH_PORTE0 || b >= CH_PORTE1)
		return false;
	a_porte = CH_PORTE_TICKS;
	heros_img = H_TROIS_QUARTS;
	return true;
}

static void chateau_porte()						// un tick de la porte prise : image 25 a la fin, et la sortie
{
	if (--a_porte)
		return;
	heros_img = H_FACE;
	a_sortie = true;
}

// couleurs, a chaque tick ($31ab6, $36a7a). Sans la torche : zone 5, rangee $30, bases $1fe7-$2019 : jeu de l'entree k
// (0 a la porte, $2000 ; k = 1-5 tous les 5 pas) sur les 3 bandes (le fond : en noir a partir de CH_OBSCUR_NOIR). Avec :
// points de couleurs de la zone (bases, rangee de la carte, couleurs en regardant a gauche puis a droite)
// dec : point deplace de dec unites de base (+16 : 32 px vers la droite, -16 : vers la gauche), dans les deux sens de
// marche : le STE montre 16 px de plus de chaque cote que l'original ; une tuile du cote du point (l'echelle rouge de la
// zone 7...) entrait dans la marge d'arrivee dans les couleurs d'avant le point, ou restait dans la marge de depart dans
// celles d'apres ; le point deplace de son cote, elle n'est plus montree que dans les bonnes (signale par le
// proprietaire ; tools-py/marges_chateau.py ; ecart avec l'original et beast-falcon)
struct ch_point_t { s16 base, rang; s8 g[4], d[4]; s8 dec; };
#define CHD { CH_DEF, CH_DEF, CH_DEF, 75 }
static const ch_point_t ch_table5[] = {
	{ 0x2000, 0x28 - CH_R, CHD, { CH_K, CH_C4, CH_K, 30 }, 16 },
	{ 0x2240, 0x28 - CH_R, { CH_K, CH_C4, CH_K, 30 }, CHD, -16 },
	{ 0x2258, 0x21 - CH_R, { CH_E0, CH_E0, CH_K, 0 }, CHD, -16 },
	{ 0x2188, 0x21 - CH_R, CHD, { CH_E0, CH_E0, CH_K, 0 } },
	{ 0x2298, 0x36 - CH_R, { CH_K, CH_D2, CH_K, 50 }, CHD, -16 },
	{ 0x2189, 0x36 - CH_R, CHD, { CH_K, CH_D2, CH_K, 50 }, 16 },
	{ -1, 0, { 0 }, { 0 } } };
static const ch_point_t ch_table6[] = {
	{ 0x1f24, 0x18 - CH_R, { CH_EE, CH_FC, CH_K, 125 }, CHD },
	{ 0x1e10, 0x18 - CH_R, CHD, { CH_EE, CH_FC, CH_K, 125 }, 16 },
	{ 0x1f48, 0x30 - CH_R, { CH_0A, CH_0A, CH_K, 0 }, CHD, -16 },
	{ 0x1e11, 0x30 - CH_R, CHD, { CH_0A, CH_0A, CH_K, 0 }, 16 },
	{ 0x1e19, 0x38 - CH_R, CHD, { CH_18, CH_18, CH_K, 0 }, 16 },
	{ 0x1ff8, 0x38 - CH_R, { CH_18, CH_18, CH_K, 0 }, CHD, -16 },
	{ 0x20c4, 0x18 - CH_R, CHD, { CH_K, CH_26, CH_K, 25 } },
	{ 0x2298, 0x18 - CH_R, { CH_K, CH_26, CH_K, 25 }, CHD, -16 },
	{ 0x2001, 0x3e - CH_R, { CH_K, CH_34, CH_K, 50 }, { CH_K, CH_34, CH_K, 50 } },
	{ 0x2098, 0x3e - CH_R, { CH_K, CH_34, CH_K, 50 }, CHD, -16 },
	{ 0x1ec3, 0x3e - CH_R, CHD, CHD },
	{ -1, 0, { 0 }, { 0 } } };
static const ch_point_t ch_table7[] = {
	{ 0x21a0, 0x3e - CH_R, CHD, { CH_42, CH_42, CH_K, 0 }, 16 },
	{ 0x228d, 0x3e - CH_R, CHD, CHD },
	{ -1, 0, { 0 }, { 0 } } };
#undef CHD

static void chateau_points()
{
	s16 b = arbre_base();
	if (!lumiere)
	{
		if (a_zone != 5 || s_rang != 0x30 - CH_R)
			return;
		static const s16 obscur[][2] = { { 0x2000, 0 }, { 0x1ffb, 1 }, { 0x2005, 1 }, { 0x1ff6, 2 }, { 0x200a, 2 },
			{ 0x1ff1, 3 }, { 0x200f, 3 }, { 0x1fec, 4 }, { 0x2014, 4 }, { 0x1fe7, 5 }, { 0x2019, 5 } };
		for (s16 k = 0; k < (s16)(sizeof(obscur) / sizeof(obscur[0])); k++)
			if (obscur[k][0] == b)
			{
				s8 c[4] = { (s8)obscur[k][1], (s8)obscur[k][1], (s8)obscur[k][1], 0 };
				chateau_couleurs(c);
				ch_noir = obscur[k][1] >= CH_OBSCUR_NOIR;
				return;
			}
		return;
	}
	s16 sens = direction < 0 ? -1 : 1;
	for (const ch_point_t *p = a_zone == 6 ? ch_table6 : a_zone == 7 ? ch_table7 : ch_table5; p->base >= 0; p++)
		if (p->rang == s_rang && p->base + p->dec == b)
		{
			chateau_couleurs(sens < 0 ? p->g : p->d);
			return;
		}
	if (a_zone == 7 && s_rang == 0x3e - CH_R)	// zone 7, rangee $3e : morceau 3 a la base $21dc, 2 a $2174 ($36d0c)
	{
		if (a_musique != 3 && b == 0x21dc)
			musique(3);
		else if (a_musique == 3 && b == 0x2174)
			musique(2);
	}
}
