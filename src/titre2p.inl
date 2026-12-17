// Ecran de titre anime en 2 + 2 plans, version 1 Mo (inclus par src/ecrans.inl, PP2P ; donnees TITRE1M.BIN,
// tools-py/make_titre1m.py ; d'apres la version 4 Mo, beast-ste src/ecrans.inl TITRE2P).
// - Bandeau (lignes 0 a t2_h - 1), un par tampon d'image : nuages dans les plans 0-1, recopies a chaque image par le
//   Blitter au decalage de leur bande (ciel_2p), logo dans les plans 2-3, ecrit une fois. Le gros dirigeable (plans
//   2-3, devant les nuages, derriere le logo) avance de 1 px tous les 3 ticks (dirigeable_2p).
// - Dessous : le decor du jeu, deja dans les plans 0-1 de fond0 ; le grand arbre a sa taille d'origine dans les plans
//   2-3 des copies fond0b (plans23 : Blitter, sans masque ni sauvegarde). La version 4 Mo a pour cela un decor a part
//   (ARBRE2P.BIN) ; ici fond0 est la seule copie du fond en memoire : rien a y ecrire ni a y remettre.
// - Le ciel suit sa propre horloge (t2_ciel_base, modulo sa periode) : pas de saut au retour de la camera du titre.
// Tout est dans la region des images de zone (charger_titre), relu a chaque entree sur l'ecran de titre.
struct ciel2_bande_t { const u8 *src; u8 *dst; s16 n, s; };
struct ciel2_t { s16 nb, libre; ciel2_bande_t b[8]; };
struct dirig_t { u8 *dst; const u32 *logo; const u32 *src; s16 h, n, dsaut, lsaut, ssaut; };
struct plans23_t { const u8 *src; u8 *dst; s16 n, mots, s, spas, op; };
extern "C" void ciel_2p(const ciel2_t *c);
extern "C" void dirigeable_2p(const dirig_t *p);
extern "C" void plans23(const plans23_t *p);
extern "C" void menu_2p(u8 *dst, const u16 *src, long h, long n);
extern "C" void menu_effacer(u8 *dst, const u8 *src, long h, long n);

struct titre1m_t								// en-tete de TITRE1M.BIN
{
	s16 lh, ng, h, x, y;						// lignes du bandeau ; logo
	s16 tw, th, ty;								// arbre : groupes, lignes, ligne du haut
	s16 menu_y;
	s16 gy, gh, gn;								// gros dirigeable : ligne, lignes, groupes
	s16 libre[2];
	u16 coul[4];								// couleurs de l'arbre
};
static const titre1m_t *t2;
static const u16 *t2_pal;						// [lh][16]
static const u8 *t2_ciel;						// [lh][40 groupes][plans 0, 1]
static const u32 *t2_logo;						// [h][ng] plans 2-3
static const u8 *t2_arbre;						// [th][tw + 2] plans 2-3
static u8 *t2_bande[NB_TAMPONS];
static u32 *t2_fixe;							// plans 2-3 du logo seul : [lh][20 groupes]
static u32 *t2_gros_dec;						// dirigeable decale : [16 decalages][gh][gn + 1] plans 2-3
static u32 *t2_haut_dec;						// haut de l'arbre (lignes ty a lh - 1) : [16][lh - ty][tw + 1]
static u16 t2_per;								// periode du ciel (en base)
static s16 t2_gros_x, t2_gros_t;				// dirigeable : x (de -64 a 447), ticks depuis le dernier pas
static s16 t2_gros_prec[NB_TAMPONS][2], t2_haut_prec[NB_TAMPONS][2];	// rectangles ecrits : premier groupe, groupes
static s16 t2_arbre_prec[NB_TAMPONS][16][2];	// idem, par bande du decor
// menu : chaque texte decale d'avance de 0 a 15 pixels (objet_e, masque, 4 plans et sauvegarde : 0,24 VBL par image ;
// menu_2p : la moitie) ; ses lignes sont dans une seule bande du decor (les montagnes)
static u16 *t2_menu[2];							// [16 decalages][MENU_H][menu_n] : masque (2 mots), plan 2
static s16 t2_menu_n[2];
static u16 t2_menu_prec[NB_TAMPONS][2];			// decalage dans la copie du fond (0 : rien d'ecrit)
static s16 t2_menu_np[NB_TAMPONS][2];

// image a 2 plans (h lignes de n groupes, pas mots longs par ligne), les 16 decalages vers la droite (n + 1 groupes)
static void t2_decaler(u32 *o, const u32 *s, s16 h, s16 n, s16 pas)
{
	for (s16 dec = 0; dec < 16; dec++)
	{
		const u16 *l = (const u16 *)s;
		for (s16 y = 0; y < h; y++, l += 2 * pas)
		{
			u16 p0 = 0, p1 = 0;
			for (s16 k = 0; k <= n; k++)
			{
				u16 a0 = k < n ? l[2 * k] : 0, a1 = k < n ? l[2 * k + 1] : 0;
				u16 v0 = (u16)((((u32)p0 << 16) | a0) >> dec), v1 = (u16)((((u32)p1 << 16) | a1) >> dec);
				*o++ = ((u32)v0 << 16) | v1;
				p0 = a0;
				p1 = a1;
			}
		}
	}
}

static bool charger_titre()
{
	long t;
	DISQUE_VOULU(1);
	region_pos = region_deb;
	zone_objets = -1;							// (images de zone a relire en sortant : titre_sortir)
	u8 *d = lire_fichier("TITRE1M.BIN", &t);
	bool bon = d != 0;
	if (bon)
	{
		t2 = (const titre1m_t *)d;
		t2_pal = (const u16 *)(t2 + 1);
		t2_ciel = (const u8 *)(t2_pal + 16 * t2->lh);
		t2_logo = (const u32 *)(t2_ciel + 160L * t2->lh);
		t2_gros_dec = (u32 *)alloc(4L * 16 * t2->gh * (t2->gn + 1));
		t2_fixe = (u32 *)alloc(80L * t2->lh);
		t2_haut_dec = (u32 *)alloc(4L * 16 * (t2->lh - t2->ty) * (t2->tw + 1));
		bon = t2_gros_dec && t2_fixe && t2_haut_dec;
	}
	for (s16 b = 0; b < NB_TAMPONS && bon; b++)
		bon = (t2_bande[b] = (u8 *)alloc((long)t2->lh * BANDEAU_LIGNE)) != 0;
	for (s16 i = 0; i < 2 && bon; i++)
		bon = (t2_menu[i] = (u16 *)alloc(6L * 16 * MENU_H * (i ? 6 : 11))) != 0;	// (6 px par lettre : 22 et 6 lettres)
	if (bon)
		bon = (pal_jeu = (u16 *)alloc(2L * 16 * AP_H)) != 0
			&& (menu_pix = (u8 (*)[16 * MENU_W])alloc((long)MENU_H * 16 * MENU_W)) != 0;
#ifdef MEM_TAS
	printf("BENCH titre : region %ld, pris %ld\r\n", (long)(region_fin - region_deb), (long)(region_pos - region_deb));
#endif
	region_pos = 0;
	if (!bon)
		return false;
	for (s16 k = 0; k < 16 * AP_H; k++)
		pal_jeu[k] = pal[k];
	menu_y = t2->menu_y;
	titre_periode();
	s32 per = 1;								// periode du ciel (comme titre_periode, lignes 0 a TITRE_BANDE - 1)
	for (s16 y = 0; y < TITRE_BANDE; y++)
	{
		const u16 *p = &phases[3 * y];
		s32 q = 320L * p[2] / pgcd(p[0], 320L * p[2]);
		per = per / pgcd(per, q) * q;
	}
	t2_per = (u16)per;
	const u32 *g = t2_logo + (long)t2->ng * t2->h;
	t2_arbre = (const u8 *)(g + (long)t2->gh * t2->gn);
	t2_decaler(t2_gros_dec, g, t2->gh, t2->gn, t2->gn);
	t2_decaler(t2_haut_dec, (const u32 *)t2_arbre + 1, t2->lh - t2->ty, t2->tw, t2->tw + 2);
	return true;
}

// bandeaux : plans 0-1 a zero (les nuages : a chaque image), plans 2-3 : le logo ; rien d'autre de dessine
static void titre_bandeau()
{
	for (s16 k = 0; k < 20 * t2->lh; k++)
		t2_fixe[k] = 0;
	const u32 *s = t2_logo;
	for (s16 y = 0; y < t2->h; y++)
	{
		u32 *l = t2_fixe + 20 * (t2->y + y) + (t2->x >> 4);
		for (s16 g = 0; g < t2->ng; g++)
			*l++ = *s++;
	}
	for (s16 b = 0; b < NB_TAMPONS; b++)
	{
		u32 *d = (u32 *)t2_bande[b];
		const u32 *l = t2_fixe;
		for (s16 k = 0; k < 20 * t2->lh; k++)
		{
			*d++ = 0;
			*d++ = *l++;
		}
		bandeau[b] = t2_bande[b];
		t2_gros_prec[b][1] = t2_haut_prec[b][1] = 0;
		for (s16 k = 0; k < 16; k++)
			t2_arbre_prec[b][k][1] = 0;
		t2_menu_prec[b][0] = t2_menu_prec[b][1] = 0;
	}
	// place du dirigeable : une autre a chaque affichage (choix du proprietaire), jamais deux fois la meme de suite ;
	// hasard : compteurs de temps (lecture des disquettes, attente du joueur) et position du balayage
	static s16 gx_prec = -1;
	u16 r = (u16)(g_vbl ^ (u16)*(volatile u32 *)0x4ba ^ (*(volatile u8 *)0xffff8209 << 5));
	r ^= (u16)(r >> 7);
	r ^= (u16)(r << 3);
	s16 npos = (s16)(21 - t2->gn), gx = (s16)(r % (u16)npos);
	if (gx == gx_prec)
		gx = (s16)((gx + 1) % npos);
	gx_prec = gx;
	t2_gros_x = (s16)(16 * gx);
	t2_gros_t = 0;
}

// plans 2-3 du bandeau b, lignes y0 a y0 + n - 1 : le logo seul dans le rectangle precedent pr (premier groupe, groupes)
// hors des groupes a a a + ng - 1, que l'appelant ecrit tous ; pr = ce nouveau rectangle
static void t2_effacer(s16 b, s16 y0, s16 n, s16 *pr, s16 a, s16 ng)
{
	for (s16 g = pr[0]; g < pr[0] + pr[1]; g++)
		if (g < a || g >= a + ng)
		{
			u32 *d = (u32 *)(t2_bande[b] + (long)BANDEAU_LIGNE * y0 + 8 * g + 4);
			const u32 *s = t2_fixe + 20 * y0 + g;
			for (s16 y = n; y; y--, d += 40, s += 20)
				*d = *s;
		}
	pr[0] = a;
	pr[1] = ng;
}

static void t2_nuages(s16 b, const s16 *p0)
{
	static ciel2_t c;
	c.nb = 0;
	for (s16 k = 0; k < nb_bandes; k++)
	{
		s16 y0 = bandes_y0[k], y1 = bandes_y0[k + 1];
		if (y0 >= t2->lh)
			break;
		if (y1 > t2->lh)
			y1 = t2->lh;
		ciel2_bande_t &e = c.b[c.nb++];
		e.src = t2_ciel + 160L * y0 + 4 * (p0[k] >> 4);
		e.dst = t2_bande[b] + (long)BANDEAU_LIGNE * y0;
		e.n = y1 - y0;
		e.s = p0[k] & 15;
	}
	ciel_2p(&c);
}

// objet a 2 plans dans le bandeau b, derriere le logo, devant les nuages (dec : ses 16 decalages ; x : ecran ; lignes y
// a y + h - 1 ; gn groupes avant decalage ; pr : rectangle precedent)
static void t2_objet(s16 b, const u32 *dec, s16 x, s16 y, s16 h, s16 gn, s16 *pr)
{
	s16 gx = (s16)(x >> 4), lo = gx < 0 ? 0 : gx, hi = gx + gn > 19 ? 19 : gx + gn;
	if (lo > hi)
		hi = (s16)(lo - 1);
	t2_effacer(b, y, h, pr, lo, (s16)(hi - lo + 1));
	if (lo > hi)
		return;
	static dirig_t p;
	p.dst = t2_bande[b] + (long)BANDEAU_LIGNE * y + 8 * lo;
	p.logo = t2_fixe + 20 * y + lo;
	p.src = dec + (long)(x & 15) * h * (gn + 1) + (lo - gx);
	p.h = h;
	p.n = (s16)(hi - lo + 1);
	p.dsaut = (s16)(BANDEAU_LIGNE - 8 * p.n);
	p.lsaut = (s16)(4 * (20 - p.n));
	p.ssaut = (s16)(4 * (gn + 1 - p.n));
	dirigeable_2p(&p);
}

// l'arbre sous le bandeau, dans la copie du fond du tampon b (x : ecran ; p0 : premier pixel affiche de chaque bande)
static void t2_arbre_bas(s16 b, const s16 *p0, s16 x)
{
	s16 tw = t2->tw, ty = t2->ty, haut = ty > t2->lh ? ty : t2->lh, bas = ty + t2->th;
	static plans23_t p;
	for (s16 k = 0; k < nb_bandes; k++)
	{
		s16 l0 = bandes_y0[k], l1 = bandes_y0[k + 1];
		if (l0 < haut)
			l0 = haut;
		if (l1 > bas)
			l1 = bas;
		if (l0 >= l1)
			continue;
		u8 *ligne = fond0b[b] + off_fond0[l0] + 4;	// (plan 2)
		s16 *pr = t2_arbre_prec[b][k];
		s16 X = p0[k] + x, dg = X >> 4, n = tw + 1, c = 0, wg0 = p0[k] >> 4;
		if (x <= -16 * tw || x >= 320)
			n = 0;
		if (dg < wg0)
		{
			c = wg0 - dg;
			n -= c;
			dg = wg0;
		}
		if (dg + n > wg0 + 21)
			n = wg0 + 21 - dg;
		if (n < 0)
			n = 0;
		p.n = l1 - l0;
		if (pr[1] > 0)							// rectangle precedent a zero, sauf ce que la nouvelle copie recouvre
		{										//  (elle ecrit tous ses groupes, transparents compris)
			s16 a = pr[0], z = pr[0] + pr[1];
			s16 m[2][2] = { { a, n ? (dg < z ? dg : z) : z }, { n ? (s16)(dg + n > a ? dg + n : a) : z, z } };
			for (s16 i = 0; i < 2; i++)
				if (m[i][1] > m[i][0])
				{
					p.dst = ligne + 8 * m[i][0];
					p.mots = m[i][1] - m[i][0];
					p.s = p.spas = p.op = 0;
					plans23(&p);
				}
			pr[1] = 0;
		}
		if (n <= 0)
			continue;
		p.src = t2_arbre + ((s32)(l0 - ty) * (tw + 2) + c) * 4;
		p.dst = ligne + 8 * dg;
		p.mots = n;
		p.s = X & 15;
		p.spas = (s16)(4 * (tw + 2));
		p.op = 3;
		plans23(&p);
		pr[0] = dg;
		pr[1] = n;
	}
}

// texte i du menu (titre_menu : pix, 0xff transparent, 0 le bord, sinon la lettre ; w groupes), les 16 decalages
static void t2_menu_texte(s16 i, u8 (*pix)[16 * MENU_W], s16 w)
{
	u16 *o = t2_menu[i];
	s16 n = t2_menu_n[i] = (s16)(w + 1);
	for (s16 y = 0; y < MENU_H; y++)
	{
		u16 m0 = 0, p0 = 0;						// (pixels opaques, lettres)
		for (s16 g = 0; g < n; g++)
		{
			u16 m = 0, p = 0;
			if (g < w)
				for (s16 k = 0; k < 16; k++)
				{
					u8 c = pix[y][16 * g + k];
					m = (u16)(m + m + (c != 0xff));
					p = (u16)(p + p + (c != 0xff && c));
				}
			u32 mm = ((u32)m0 << 16) | m, pp = ((u32)p0 << 16) | p;
			u16 *d = o;
			for (s16 dec = 0; dec < 16; dec++, d += 3 * n * MENU_H)
			{
				d[0] = d[1] = (u16)~(u16)mm;
				d[2] = (u16)pp;
				mm >>= 1;
				pp >>= 1;
			}
			o += 3;
			m0 = m;
			p0 = p;
		}
	}
}

static void t2_menu_effacer(s16 b)				// (avant l'arbre, qui reecrit tout son rectangle)
{
	for (s16 i = 0; i < 2; i++)
		if (t2_menu_prec[b][i])
		{
			u16 o = t2_menu_prec[b][i];
			menu_effacer(fond0b[b] + o, fond0 + o, MENU_H, t2_menu_np[b][i]);
			t2_menu_prec[b][i] = 0;
		}
}

static void t2_menu_dessiner(s16 b, const s16 *p0)
{
	for (s16 i = 0; i < 2; i++)
	{
		s16 y = (s16)(menu_y - 1 + 10 * i), X = (s16)(p0[bande_de[y]] + menu_x[i]), n = t2_menu_n[i];
		u16 o = (u16)(off_fond0[y] + 8 * (X >> 4));
		menu_2p(fond0b[b] + o, t2_menu[i] + 3L * n * MENU_H * (X & 15), MENU_H, n);
		t2_menu_prec[b][i] = o;
		t2_menu_np[b][i] = n;
	}
}

// une image du titre (dessiner_objets) : nuages, dirigeable, grand arbre, menu
static void titre_dessiner()
{
	s16 x = (s16)(2 * arbre_h - 128);
	t2_menu_effacer(d_b);
	t2_nuages(d_b, d_p0);
	t2_objet(d_b, t2_gros_dec, t2_gros_x, t2->gy, t2->gh, t2->gn, t2_gros_prec[d_b]);
	t2_arbre_bas(d_b, d_p0, x);
	if (t2->lh > t2->ty)						// (places 4, 8, 12 du bandeau : ses couleurs)
		t2_objet(d_b, t2_haut_dec, x, t2->ty, t2->lh - t2->ty, t2->tw, t2_haut_prec[d_b]);
	t2_menu_dessiner(d_b, d_p0);
}

// palette : bandeau de TITRE1M.BIN (sur les lignes du haut de l'arbre, places 4, 8, 12 = ses couleurs : nuages 0,
// jamais affichees par eux) ; dessous, places 0-3 du jeu (decor), 4 w + g l'arbre, sauf 4 (decor 0) : le menu
static void titre_palette()
{
	u16 *pw = (u16 *)pal;
	for (s16 y = 0; y < AP_H; y++)
		for (s16 k = 0; k < 16; k++)
		{
			u16 v = y < t2->lh ? t2_pal[16 * y + k] : k < 4 ? pal_jeu[16 * y + k] : k == MENU_PLACE ? MENU_GRIS
				: t2->coul[(k >> 2) - 1];
			if (y < t2->lh && y >= t2->ty && k >= 4 && !(k & 3))
				v = t2->coul[(k >> 2) - 1];
			*pw++ = v;
		}
	for (s16 k = 0; k < 16; k++)
		pal0_titre[k] = pal[k];
	preparer_palette();
}

static void t2_tick()							// ciel et dirigeable (titre_tick)
{
	if (++t2_ciel_base >= t2_per)
		t2_ciel_base = 0;
	if (++t2_gros_t >= 3)						// (sub_2cad8 de l'original : +1 px tous les 3 ticks, boucle de 512)
	{
		t2_gros_t = 0;
		if (++t2_gros_x >= 448)
			t2_gros_x -= 512;
	}
}
