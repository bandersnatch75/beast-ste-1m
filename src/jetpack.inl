//======================================================================================================================
//	Le niveau du jetpack (zones 8-9), porte de beast-falcon (src/jetpack.i ; analyse : docs/analysis.md de
//	beast-falcon, "Jetpack level: analysis") : moteur du chateau (a_chateau), comme l'original.
//	Entree : le heros touche le jetpack (zone 7, rangee $3e, base $22d9) : son $30e, fondu de la musique et des couleurs
//	du chateau vers le noir ; le jeu complet charge alors JETPACK.BIN (carte de 672 colonnes, fond de la zone 8, a la
//	place de CHATEAU.BIN : SORTIE_JETPACK puis ENTREE_JETPACK), puis fondu vers les couleurs de la zone 8, morceau 1.
//	Vol : x fixe, gauche/droite = la marche (base +/- 1), haut/bas : y -/+ 2 par tick ; pas de saut, d'echelle ni de
//	chute. Zone 9 (base $3329) : mur et porte poses dans la carte, le boss (12 objets du systeme B), la porte (avec la
//	cle de l'arbre-maison : "THE DOOR OPENS", la sortie : la zone 10, SORTIE_FIN).
//	Inclus par arbre.inl (apres chateau.inl).
//======================================================================================================================

static const s16 JET_X0 = 3 * 32;				// a_x a l'arrivee (base $2500)
static const s16 JET_BASE0 = 0x2500 - JET_X0 / 2;
static const s16 JET_GAUCHE = 0x24d6;			// butee a gauche ($2ef2c)
static const s16 JET_DY = 0x91 - SO_HEROS_Y;	// y de l'original ($382cf) - heros_y
static const s16 JET_Y_HAUT = 0x44 - JET_DY, JET_Y_BAS = 0x91 - JET_DY;	// limites du vol
static const s16 JET_LIGNES0 = 0x45 - 0x2c;		// bande 0 : jusqu'au WAIT $45 ($277f4)
static const s16 JET_PALIER = 4, JET_PALIERS = 7;	// fondus : ticks par palier, paliers
static const s16 JET_CREATURE_FIN = 0x32de;		// creature effacee ($3216c)
static const s16 JET9_BASE = 0x3329, JET9_GROUPE = 0x332a, JET9_GAUCHE = 0x32c2, JET9_Y_BAS = 0x97 - JET_DY;
static const s16 JET9_CHATEAU = 0x33e8, JET9_MUR = 0x33e4, JET9_PORTE = 0x3440, JET9_PORTE_Y = 0x81 - JET_DY;
static const s16 BOSS_X = 0x6806, BOSS_VS = 0x81, BOSS_COUPS = 10;
// jeux de couleurs (APAL : CHATEAU_PALETTES de beast-falcon)
enum { CH_NOIR = 17, CH_J150 = 18, CH_JFONDU = 28, CH_J1DC = 35, CH_J1EA = 36 };
// images du vol (banque armee, jamais retournees) : 16 (vers la droite) = H_PBAS ; 17, 10, 11 : CH_VOL ; demi-tour : 7, 8
enum { H_VOL_D0 = H_PBAS, H_VOL_G0 = 100, H_VOL_G1, H_VOL_D1 };
static const s16 JET_ORDRE_VOL[3] = { 0, 1, 2 };	// (H_VOL_G0..D1 -> CH_VOL + : 10, 11, 17)

static s16 j_phase, j_palier, j_cpt;			// fondus : 0, 1 sortie de la zone 7, 2 arrivee dans la zone 8
static s16 j_tour, j_porte;						// demi-tour en vol ($37ca8) ; porte ouverte : ticks avant la sortie
static s16 boss_a, boss_b, boss_fa, boss_fa2, boss_fb, boss_fb2, boss_mort;	// ($382fa-$382ff, $382f9)

static inline s16 ch_heros_image(s16 img)		// rang dans IMG d'une image du heros arme (vol : CH_VOL)
{
	return img >= H_VOL_G0 ? CH_VOL + JET_ORDRE_VOL[img - H_VOL_G0] : CH_HEROS_A + img;
}

static void jet_couleurs(s16 jeu)				// un jeu sur les 3 bandes, limite inchangee
{
	s8 c[4] = { (s8)jeu, (s8)jeu, (s8)jeu, 0 };
	chateau_couleurs(c);
}

// contact avec le jetpack (chateau_passages) : bruit, fondu de la musique, puis le fondu des couleurs
static void jet_debut()
{
	bruit(0x30e);
#if SON
	son_fondu();								// ($312a6 : $554)
#endif
	m_actif = 0;
	heros_img = H_VOL_D0;						// le heros avec le jetpack ($37b2a = $3600)
	anim_cpt = 1;
	j_tour = 0;
	j_phase = 1;
	j_palier = 0;
	j_cpt = 1;
}

// zone 8 (loc_3126e) : position, ennemis effaces (la carte et le fond : JETPACK.BIN, deja charges)
static void jet_zone8()
{
	a_zone = 8;
	m_actif = 0;
	for (s16 k = 0; k < CH_EA_FICHES; k++)
		ea_detruits[k] = 0;
	eb_vider();
	ea_vider();
	a_coldec = 0;
	a_basedec = JET_BASE0 - ARBRE_BASE0;
	a_x = JET_X0;
	s_rang = s_sous = 0;
	BANDES_Y[0] = Y_DECOR + JET_LIGNES0;
}

// un tick des fondus (le jeu est arrete) : un palier tous les JET_PALIER ticks. Phase 1 : vers le noir (jeux k de
// l'entree du chateau, partout ; le fond en noir a partir du palier CH_OBSCUR_NOIR) ; a la fin : SORTIE_JETPACK (le
// jeu complet charge JETPACK.BIN). Phase 2 : vers les couleurs de la zone 8 (le fond en noir jusqu'au palier
// 7 - CH_OBSCUR_NOIR) ; a la fin, le morceau 1
static void jet_fondu()
{
	if (--j_cpt)
		return;
	j_cpt = JET_PALIER;
	s16 d = j_palier;
	if (d == JET_PALIERS)
	{
		j_palier = 0;
		j_cpt = 1;
		if (j_phase == 1)
		{
			j_phase = 2;
			a_sortie = true;					// (arbre_fin : SORTIE_JETPACK)
			return;
		}
		j_phase = 0;
		ch_noir = false;
		musique(1);								// (sub_1ea5c)
		return;
	}
	j_palier++;
	if (j_phase == 1)
	{
		jet_couleurs(d == 6 ? CH_NOIR : d);		// (le 7e jeu, $5b2ae, est a part)
		ch_noir = d >= CH_OBSCUR_NOIR;
	}
	else
	{
		jet_couleurs(CH_JFONDU + d);
		ch_noir = d < JET_PALIERS - CH_OBSCUR_NOIR;
	}
}

// arrivee par JETPACK.BIN (arbre_depart, ENTREE_JETPACK) : zone 8, puis le fondu d'arrivee
static void jet_entree()
{
	jet_zone8();
	jet_couleurs(CH_JFONDU);
	ch_noir = true;
	heros_img = H_VOL_D0;
	direction = 1;
	j_phase = 2;
	j_palier = 0;
	j_cpt = 1;
	j_tour = j_porte = 0;
#ifdef JET_BASE									// (test : -DJET_BASE=n : depart en zone 8 a la base n, couleurs de l'arrivee)
	a_x = 2 * (JET_BASE - JET_BASE0);
	s_fond_p = (s16)((JET_BASE - 0x2500 + 107 + 320 * 20) % 320);
	jet_couleurs(CH_J150);
	j_phase = 0;
	ch_noir = false;
	musique(1);
#endif
#ifdef JET_CLE									// (test : -DJET_CLE=1 : cle de l'arbre-maison prise)
	cle = 1;
#endif
#ifdef JET_Y									// (test : -DJET_Y=y de l'original, $382cf)
	heros_y = JET_Y - JET_DY;
#endif
}

// couleurs, a chaque tick ($36c38) : a la base $2519, $5b150 partout ; sinon, sans objet du systeme B, la bande du
// milieu selon la table $36bd8. Zone 9 ($36c88) : $5b1ea a la base $3329, $5b1dc a $332a, celles du chateau a $33e8 ;
// bruit $304 quand l'objet 7 est en ($6930, $2f) ou l'objet 8 en ($6930, $72) (le boss crache)
static void jet_points()
{
	s16 b = arbre_base();
	if (a_zone == 9)
	{
		// (couleurs du chateau 16 px plus tot que l'original : notre fenetre de 320 px montre la porte de pierre des
		//  la base $33e1, la sienne de 288 px seulement apres $33e8 ; un intervalle : la base avance de plus de 1 par tick ; boss
		//  mort seulement : pendant le combat, la camera reste dans cet intervalle)
		s16 j = b == JET9_BASE ? CH_J1EA : b == JET9_GROUPE ? CH_J1DC : (b == JET9_CHATEAU || (boss_mort && b >= JET9_CHATEAU - 8 && b < JET9_CHATEAU)) ? CH_DEF : -1;
		if (j >= 0)
			jet_couleurs(j);
		else if ((enb[7].x == 0x6930 && enb[7].y == 0x2f) || (enb[8].x == 0x6930 && enb[8].y == 0x72))
			bruit(0x304);
		return;
	}
	if (b == 0x2519)
	{
		jet_couleurs(CH_J150);
		return;
	}
	for (s16 i = 0; i < EB_NB; i++)
		if (enb[i].actif)
			return;
	static const s16 table[][2] = { { 0x25e8, CH_J150 + 1 }, { 0x263f, CH_J150 + 2 }, { 0x26ae, CH_J150 + 2 },
		{ 0x2715, CH_J150 + 3 }, { 0x27e0, CH_J150 + 4 }, { 0x29ff, CH_J150 + 4 }, { 0x2a32, CH_J150 + 5 },
		{ 0x2b43, CH_J150 + 7 }, { 0x2bf3, CH_J150 + 6 }, { 0x2c94, CH_J150 + 8 }, { 0x2e68, CH_J150 + 8 },
		{ 0x2e89, CH_J150 + 4 }, { 0x30b9, CH_J150 + 6 }, { 0x3028, CH_J150 + 4 }, { 0x3160, CH_J150 + 3 },
		{ 0x3222, CH_J150 + 9 } };
	for (const auto &t : table)
		if (t[0] == b)
		{
			s8 c[4] = { CH_K, (s8)t[1], CH_K, 0 };
			chateau_couleurs(c);
			return;
		}
}

// zone 9 (loc_3209e) : la carte modifiee (le mur et la porte : colonnes 223 a 229, rangees 0-7), morceau 3
static void jet_zone9()
{
	a_zone = 9;
	static const u8 jet9_carte[7 * 8] = { 0xd2,0xd2,0xd4,0xd2,0xd5,0xd2,0xd4,0xd2, 0xd4,0xd2,0xd2,0xd2,0xd2,0xd4,0xd2,0xd2,
		0xd2,0xd2,0xd3,0xd5,0xd2,0xd2,0xd3,0xd5, 0xd2,0xd2,0xd2,0xd2,0xd5,0xd2,0xd3,0xd2,
		0xd2,0xd7,0xd4,0xd2,0xd6,0xd7,0xd4,0xd2, 0xd9,0x00,0xd8,0xd9,0x00,0x00,0xd8,0xd2, 0,0,0,0,0,0,0,0 };
	for (s16 c = 0; c < 7; c++)
		for (s16 r = 0; r < 8; r++)
			carte_ecrire((s32)(223 + c) * SO_RANGEES + r, jet9_carte[8 * c + r]);
	zone_tuiles(0);								// (cases deja dans les rubans : a reecrire)
	musique(3);
}

static void jet_boss_vider()					// les 12 emplacements du systeme B vides
{
	eb_vider();
}

static void eb_changer_script(eb_t &e, s16 rang)	// script de rang `rang` (etape et compteur inchanges : $32022 / $3205e)
{
	e.rang = rang;
	const u8 *sc = enb_scripts();
	while (rang--)
		sc += 2 + EB_ETAPE * aw(sc);
	e.script = sc + 2;
}

// explosion du boss ($36596 : decalages de 84 octets par ligne -> x, y, sens)
static const s16 boss_eclats[] = { 32,0,0, 64,8,1, 96,0,0, 128,17,1, 160,3,0, 192,9,1, 224,1,0, 256,16,1,
	160,44,0, 192,52,0, 240,50,1, 128,74,0, 160,81,1, 192,95,0, 224,89,1, 256,80,0,
	160,111,0, 192,124,1, 224,120,0, 256,112,1, 0,154,1, 32,147,0, 64,154,1,
	96,146,0, 128,124,1, 128,154,0, 160,134,1, 192,154,0, 240,153,1 };
static void jet_boss_fin() { musique(2); }		// fin de l'explosion en zone 9 : morceau 2 ($28728)

// boss mort (loc_3524c) : explosion depuis l'objet 11, objets effaces, tete effacee de la carte ($45596 : 68 cases,
// colonne 242 rangee 6 a colonne 251 rangee 1) ; l'original n'efface le premier plan que dans un rectangle autour
// d'elle (ici : pas d'effacement, les eclats seuls)
static void jet_boss_mort()
{
	g_x = enb[11].x & -16;
	g_y = enb[11].y;
	jet_boss_vider();
	boss_mort = 1;
	a_eclair = 0;
	for (s16 d = 242 * 8 + 6; d < 242 * 8 + 6 + 68; d++)
		carte_ecrire((s32)(d >> 3) * SO_RANGEES + (d & 7), 0);
	zone_tuiles(0);
	g_expl = GARDIEN_EXPL;
	g_eclats = boss_eclats;
	g_n = 28;
	g_n2 = -1;
	g_fin = jet_boss_fin;
	jet_couleurs(CH_EXPL);						// (sub_284ee : les 3 bandes)
}

// le boss, a chaque tick en zone 9 : objets arretes quand leur partie est detruite ($31ff6-$3206e : a l'etape 0,
// l'objet 7 ou 8 disparait, l'objet 10 ou 9 prend un autre script), boss mort : plus d'objets a la base $332a ; coups
// des projectiles (loc_35140) : un projectile vers la droite qui atteint x $6806 touche la partie du bas (VSTART >= $81)
// ou du haut ; 10 coups chacune (son $114, eclair des 3 bandes)
static void jet_boss()
{
	if (boss_fa)								// partie du haut detruite : objets 7 et 10
	{
		if (!enb[7].pas)
		{
			enb[7].actif = 0;
			boss_fa = 0;
		}
		if (boss_fa2 && !enb[10].pas)
		{
			eb_changer_script(enb[10], CH_EB_BOSS_A);
			boss_fa2 = 0;
		}
	}
	if (boss_fb)								// partie du bas : objets 8 et 9
	{
		if (!enb[8].pas)
		{
			enb[8].actif = 0;
			boss_fb = 0;
		}
		if (boss_fb2 && !enb[9].pas)
		{
			eb_changer_script(enb[9], CH_EB_BOSS_B);
			boss_fb2 = 0;
		}
	}
	if (boss_mort)
	{
		if (arbre_base() == JET9_GROUPE)
			jet_boss_vider();
		return;
	}
	tir_t *t = 0;								// projectile 0 ou 1 (vers la droite) a x >= $6806
	bool bas = false;
	if (tirs[0].actif && tirs[0].x >= BOSS_X)
	{
		t = &tirs[0];
		bas = t->vs >= BOSS_VS;
	}
	else if (tirs[1].actif && tirs[1].x >= BOSS_X)
	{
		t = &tirs[1];
		bas = t->vs > BOSS_VS;					// (le 2e : > $81 pour le bas)
	}
	if (!t)
		return;
	t->actif = 0;
	s16 &c = bas ? boss_b : boss_a, &autre = bas ? boss_a : boss_b;
	if (c == BOSS_COUPS)
		return;
	c++;
	bruit(0x114);
	a_eclair = 4;
	if (c != BOSS_COUPS)
		return;
	if (autre == BOSS_COUPS)
	{
		jet_boss_mort();
		return;
	}
	if (bas)
		boss_fb = boss_fb2 = 1;
	else
		boss_fa = boss_fa2 = 1;
}

// marche a droite en zone 9 ($2f6aa) : vrai si le heros est arrete (mur tant que le boss vit, porte). A la porte, en
// bas : avec la cle, "THE DOOR OPENS" (icone de la cle effacee, sub_31d3e) et la sortie ; sans, un message
static bool jet_porte()
{
	s16 b = arbre_base();
	if (b == JET9_MUR)
		return !boss_mort;
	if (b != JET9_PORTE)
		return false;
	if (heros_y < JET9_PORTE_Y)
		return true;
	if (cle)
	{
		monstre_apparait(cr_fiches() + CF_TAILLE * CH_CR_J9_OUVRE);
		cle = 0;
		j_porte = 2;
	}
	else if (!m_actif)
		monstre_apparait(cr_fiches() + CF_TAILLE * CH_CR_J9_FERME);
	return true;
}

// un tick de vol (zones 8-9), dans l'ordre de la boucle principale : etape du demi-tour ($3217c), haut/bas ($2ddee,
// $2e3d4), gauche/droite sauf pendant un demi-tour (la marche, sans animation : loc_2ee8c, loc_2f724), puis la flamme
// ($322e2). Demi-tour : image 7 (vers la gauche) ou 8 (vers la droite) pendant 2 ticks, puis l'autre pendant 2 ticks,
// puis le vol ; rien d'autre dans le tick ou il commence. Flamme : tous les 2 ticks, images 16/17 (droite) ou 10/11
static void jet_flamme()
{
	if (--anim_cpt)
		return;
	anim_cpt = 2;
	if (direction > 0)
		heros_img = heros_img == H_VOL_D0 ? H_VOL_D1 : H_VOL_D0;
	else
		heros_img = heros_img == H_VOL_G0 ? H_VOL_G1 : H_VOL_G0;
}

static void jet_tick(u8 j)
{
	if (j_porte)								// porte ouverte : un tick (le message), puis la sortie
	{
		if (!--j_porte)
			a_sortie = true;					// (arbre_fin : SORTIE_FIN)
		return;
	}
	if (a_zone == 8)							// zone 8 : vers la zone 9 (rien d'autre dans ce tick), creature effacee
	{
		s16 b = arbre_base();
		if (b == JET9_BASE)
		{
			jet_zone9();
			jet_flamme();
			return;
		}
		if (b == JET_CREATURE_FIN)
			m_actif = 0;
	}
	if (j_tour && !--anim_cpt)					// ($37ca8)
	{
		anim_cpt = 2;
		if (direction > 0)						// vers la droite : 8, puis 7, puis 16
		{
			if (heros_img == H_POING_A)
			{
				j_tour = 0;
				heros_img = H_VOL_D0;
			}
			else
				heros_img = H_POING_A;
		}
		else if (heros_img == H_POING_B)		// vers la gauche : 7, puis 8, puis 10
		{
			j_tour = 0;
			heros_img = H_VOL_G0;
		}
		else
			heros_img = H_POING_B;
	}
	if (!j_tour)								// feu : l'arme tire (sub_2cb52, hors demi-tour : $3224c)
		chateau_feu(j);
	if (j & J_HAUT)
	{
		if (heros_y > JET_Y_HAUT)
			heros_y -= 2;
	}
	else if (j & J_BAS)
	{
		if (heros_y < (a_zone == 9 ? JET9_Y_BAS : JET_Y_BAS))
			heros_y += 2;
	}
	if (j_tour)									// demi-tour : ni deplacement horizontal ni flamme
		return;
	s16 d = (j & J_DROITE) ? 1 : (j & J_GAUCHE) ? -1 : 0;
	if (d)
	{
		if (d != direction)						// demi-tour
		{
			direction = d;
			heros_img = d < 0 ? H_POING_A : H_POING_B;
			anim_cpt = 2;
			j_tour = 1;
			return;
		}
		s16 b = arbre_base();
		if (d < 0 ? b != JET_GAUCHE && b != JET9_GAUCHE : !(a_zone == 9 && jet_porte()))	// butees a gauche ($2ef2c,
			arbre_marche(d);															//  $2ef42), mur, porte
	}
	jet_flamme();
}

static void jet_ennemis()						// creatures, systemes B et A, projectiles, eclair ; le boss en zone 9
{
	PROF_L(5, creatures_logique());
	PROF_L(4, ennemis_logique());
	obstacles_logique();
	chateau_tirs();
	chateau_eclair();
	if (a_zone == 9)
		jet_boss();
}
