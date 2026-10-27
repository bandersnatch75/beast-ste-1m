// finale.inl - la zone 10 de l'original : la plaine finale (loc_29020 ; beast-falcon src/finale.i, analyse :
// beast-falcon docs/analysis.md, "Zone 10: the final plain"). Elle tourne dans le moteur de la plaine, comme
// dans l'original. Inclus par jeu.inl.
// Entree : apres la porte de la zone 9 (SO_SORTIE_FIN des souterrains) : ecran de chargement ("The castle door slams
// shut behind you..."), la plaine relue avec OBJFIN.BIN a la place de OBJETS.BIN (memes objets dans la palette de la
// zone 10, ses ennemis, les squelettes) et la palette PALPF (plaine.cpp), puis la plaine a la base PF_BASE0, morceau 2.
// Carte : celle de la plaine, decalee de 461 colonnes (+ 20 px : PF_CARTE_DEC, plaine.cpp composer) ; ses colonnes
// sont dans la zone 4 (tuiles de la zone 4, comme l'original). Fond (et mur) : comme la zone 0 a sa base de depart
// (base + PF_FOND_DEC). Butees : base $4c a gauche, $cdc a droite (le boss : jeu.inl obstacle_bloque). Ni entrees, ni
// pieges, ni fosse. Premier plan : palettes par passages, sans objet du systeme B actif (jeu.inl passages_pp).
// Musique ($3241e) : morceau 4 a la base $c27 (s'il n'y est pas), 3 a la base $bc4 (si c'est le 4).
// Squelettes : le moteur des guerriers de l'arbre (src/guerriers.inl), tables $3249a et $32572 (rangee 0), dessines
// 24 lignes plus bas que sous terre ($2b620).
// Boss (base >= $cd9) : coups de poing debout vers la droite (40) ; mort : explosion, premier plan efface, puis l'ecran
// "Congratulations" (plaine.cpp ecran_felicitations), puis l'ecran de titre.

static const s16 PF_BASE0 = 0x64;				// base a l'arrivee ($291b6 ; camera $c8)
static const s16 PF_VUE = 16;					// vue 16 px plus a gauche (camera de rendu ; heros et squelettes dessines d'autant plus
												//  a droite) : le STE montre 320 px, l'original 288 (x 16-303) ; sans, une bande de
												//  fond a droite du boss, au bout de la zone (comme le puits, PUITS_DEC des souterrains)
static const s32 PF_CARTE_DEC = 461 * 32 + 20;	// decalage de la carte (pixels) par rapport a la zone 0
static const s16 PF_FOND_DEC = 0x60e - PF_BASE0;	// fond : comme la zone 0 a son depart ($1eb2a, $5b442)
static const s16 PF_MUSIQUE4 = 0xc27, PF_MUSIQUE3 = 0xbc4;	// ($32426, $32430)
static const s16 PF_BOSS_BASE = 0xcd9;			// boss : coups comptes a partir de cette base ($2cefc)
static const s16 PF_BOSS_COUPS = 40;			// ($38302 = $28 : loc_3626e)
static const s16 PF_OEUF_BASE = 0xc61;			// bruit de l'oeuf a partir de cette base (loc_37022)
static const s16 PF_EXPL_X = 177 + 2 * PF_DROITE + 255;	// explosion : x fenetre 177 a la base $cdc, ligne 106 (pf8)
static const s16 PF_EXPL_Y = 106;
static const s16 PF_GUER_Y = GUER_Y + 24;		// squelettes : lignes ($2b620)
static s16 pf_musique;							// morceau en cours ($382ae)
static s16 pf_coups;							// coups recus par le boss ($38302)
static s16 pf_cpt;
static s16 pf_pas;								// etape de l'objet 0 du systeme B au tick precedent
static const s16 pf_oeuf_etapes[] = { 1, 19, 37, 55, 73, -1 };
// eclats de l'explosion du boss ($3642c : decalages dans le playfield 1 -> dx, dy, sens des images)
static const s16 pf_eclats[] = { 0,10,0, 32,0,1, 64,4,0, 96,11,1, 16,40,0, 48,30,1 };
// tables des squelettes (format des guerriers : rangee, bases min et max, x limite, distances d'attaque et de coup)
static const s16 pf_guerriers[6] = { 0, 0x220, 0x3c0, 0x48c, 0x30, 0x30 };	// ($3249a)
static const s16 pf_guerriersg[6] = { 0, 0x260, 0x400, 0x7d0, 0x38, 0x38 };	// ($32572)

#if ECRANS
// arrivee dans la zone 10 (OBJFIN.BIN lu) : la plaine, a la base PF_BASE0, vers la droite
static void finale_depart()
{
	s16 b = PF_BASE0;
#ifdef PF_BASE
	b = PF_BASE;								// (test : -DPF_BASE=n : depart a la base n ; palette du premier plan de la
#endif											//  position : pp_depart)
	retour_plaine(b, 1);						// (musique 2)
	zone = 10;
	lumiere = 0;
	pf_musique = 2;
	pf_coups = 0;
#ifdef PF_COUPS
	pf_coups = PF_COUPS;						// (test : coups deja recus par le boss)
#endif
	pf_fin = ap_efface = 0;
	pf_pas = -1;
}
#endif

// Boss (la bete au bout de la zone 10) : coup de poing debout vers la droite, quand ni squelette ni creature n'est
// touche, a partir de la base PF_BOSS_BASE ($2cefc ; les systemes A et B ne sont alors pas testes) : un coup ($38302),
// eclair blanc puis premier plan $3b0ec (loc_3626e). Au 40e : le boss est abattu (loc_362b0) : objets des systemes B et
// A effaces, premier plan efface (sub_36448), explosion de 6 eclats ($3642c) pendant laquelle le jeu est arrete, puis
// l'ecran "Congratulations". Vrai si le coup est pour le boss.
static bool pf_boss_coup()
{
	if (zone != 10 || coup_zone != 6 || direction < 0 || poing_bas || base_monde() < PF_BOSS_BASE)
		return false;
	bruit(0x385);								// (loc_2d5f0)
	if (++pf_coups != PF_BOSS_COUPS)
	{
		eclair = ECLAIR_TICKS;					// blanc, puis $3b0ec
		pp_courante = FIN_PP_FLASH;
		return true;
	}
	pf_fin = 1;
	ap_efface = 1;
	memset(enb, 0, sizeof(enb));				// plus d'objets des systemes B et A
	memset(ena, 0, sizeof(ena));
	eclair = 0;
	expl_x = PF_EXPL_X;
	expl_y = PF_EXPL_Y;
	expl_table = pf_eclats;
	expl_n = 6;
	en_explosion = 1;
	expl_img = 0;
	expl_cpt = EXPL_TICKS;
	return true;
}

// boss abattu : le jeu est arrete pendant l'explosion ; a sa fin, encore quelques ticks, heros debout ($36328-$36346),
// puis l'ecran de fin du jeu (plaine.cpp : fin_partie = 2)
static void pf_fin_logique()
{
	if (en_explosion)
		return;
	if (pf_fin == 1)
	{
		pf_fin = 2;
		pf_cpt = 4;
		heros_img = 0;
	}
	if (!--pf_cpt)
		fin_partie = 2;
}

// squelettes, a chaque tick (loc_3241e -> loc_323b2, loc_324b0) : a la base min - $50 ou max + $50, les deux
// disparaissent ; entre les deux, les deux squelettes de la table
static void pf_guerriers_paire(guer_t &a, guer_t &b, const s16 *t, bool gauche)
{
	a.d = b.d = -1;
	s16 base = base_monde();
	if (base < t[1] - 0x50 || base > t[2] + 0x50)
		return;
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
}

static void pf_guerriers_logique()
{
	if (zone != 10)
		return;
	pf_guerriers_paire(ens_a, ens_b, pf_guerriers, false);
	pf_guerriers_paire(ensg_a, ensg_b, pf_guerriersg, true);
}

// contre un squelette (marche, sens d) : vers la droite ($2f620), un des deux premiers a x - camera <= $16 ; vers la
// gauche ($2ee20), un de ceux venant de la gauche a camera - x <= $1c
static bool pf_guerrier_bloque(s16 d)
{
	return guerrier_bloque(d);
}

// Musique de la zone 10, a chaque tick ($3241e) ; bruit de l'oeuf (loc_37022 : a partir de la base $c61, $387 quand
// l'objet 0 du systeme B commence l'etape 1, 19, 37, 55 ou 73 de son script)
static void finale_logique()
{
	s16 base = base_monde();
	if (base >= PF_OEUF_BASE)
	{
		s16 p = enb[0].actif ? enb[0].pas : -1;
		if (p >= 0 && p != pf_pas)
			for (const s16 *e = pf_oeuf_etapes; *e >= 0; e++)
				if (*e == p)
					bruit(0x387);
		pf_pas = p;
	}
	if (base == PF_MUSIQUE4)
	{
		if (pf_musique != 4)
			pf_musique = musique = 4;
	}
	else if (base == PF_MUSIQUE3 && pf_musique == 4)
		pf_musique = musique = 3;
}
