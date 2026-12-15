//======================================================================================================================
//	Joypad STE / Jaguar du port A (ports etendus du STE et du Mega STE ; comme beast-falcon src/ikbd.i lire_pad) :
//	quatre lignes, choisies par un bit a 0 dans $ff9202 (bits 0-3) ; on lit alors $ff9202 (bits 8-11) et $ff9200 (bits
//	0-1), actifs a 0 :
//	  ligne 0 : haut, bas, gauche, droite ; Pause (bit 0), A (bit 1)
//	  ligne 1 : *, 7, 4, 1 ; B        ligne 2 : 0, 8, 5, 2 ; C       ligne 3 : #, 9, 6, 3 ; Option
//	Sans joypad (ou Hatari sans --joy2), tout se lit a 1 : rien d'appuye. Commandes du jeu (commandes(), plaine.cpp et
//	souter.cpp, comme le Falcon) : directions, A = feu, B = saut (haut), C = saut puis coup de pied (feu une fois en
//	l'air : au sol, le feu donnerait un coup de poing a la place du saut) ; ecran de titre : touches 1-3 du joypad =
//	difficulte. pad_lire : appele par la VBL (commandes()) et par le programme : interruptions masquees pendant la
//	lecture du port (la ligne choisie ne doit pas changer entre l'ecriture et la lecture).
//	Le Mega STE n'a pas ces ports (2026-12-15, vrai Mega STE : tout se lisait appuye ; "3" : difficulte Story, A tenu :
//	Espace et Entree sans effet au titre) : pas lus. Par securite, deux directions opposees ensemble (impossible sur
//	un joypad) : rien d'appuye. Test : PAD_ZERO = 1 (les registres se lisent a 0), 2 (idem, sans ces deux gardes).
//======================================================================================================================
#pragma once

#ifndef SOUTER_OVL								// (module des souterrains : par la table du jeu, src/souter_ovl.h)
extern "C" { void clavier_installer(); void clavier_suivi(); extern volatile u8 clavier_perdu; }	// (src/clavier.s)
#endif

#ifndef PAD_ZERO
#define PAD_ZERO 0
#endif

enum { PAD_A = 1, PAD_B = 2, PAD_C = 4, PAD_OPTION = 8, PAD_PAUSE = 16 };
static volatile u8 pad_dir;						// format de joy1 : directions (bits 0-3), A = feu (bit 7)
static volatile u8 pad_boutons;					// PAD_A ... PAD_PAUSE
static volatile u16 pad_touches;				// bit n : touche n du clavier du joypad (10 = *, 11 = #)

static void pad_lire(bool masquer = true)		// (masquer = false : intro PhotoChrome, son affichage ne doit pas
{											//  attendre ; rien d'autre n'y lit le port)
	if (bMegaSTE && PAD_ZERO != 2)				// (0 : pad_dir, pad_boutons, pad_touches, jamais ecrits)
		return;
	volatile u16 *lignes = (volatile u16 *)0xffff9202, *boutons = (volatile u16 *)0xffff9200;
	volatile u8 *attente = (volatile u8 *)0xfffffa01;	// (GPIP du MFP, sans effet de bord : le temps que les lignes
	static const u8 cles[12] = { 10, 7, 4, 1, 0, 8, 5, 2, 11, 9, 6, 3 };	//  se stabilisent)
	u16 sr = 0;
	if (masquer)
		__asm__ volatile ("move.w %%sr,%0\n\tor.w #0x0700,%%sr" : "=d"(sr) : : "memory");
	*lignes = 0xfffe;
	(void)*attente;
	(void)*attente;
	u16 b = PAD_ZERO ? 0 : *boutons;							// boutons d'abord, comme les lignes 1-3 (vrai Falcon, 2026-10-24 :
	u8 d = PAD_ZERO ? 15 : (u8)((u16)~*lignes >> 8) & 15;		//  lu apres les directions, A n'etait jamais vu ; vrai STE,
	u8 bt = 0;									//  2026-10-31 : A sans effet, comme sur le Falcon)
	if (!(b & 2))
	{
		d |= 0x80;								// A = feu
		bt |= PAD_A;
	}
	if (!(b & 1))
		bt |= PAD_PAUSE;
	u16 t = 0;
	for (s16 l = 1; l < 4; l++)					// lignes 1-3 : B, C, Option et les touches
	{
		*lignes = (u16)~(1 << l);
		(void)*attente;
		(void)*attente;
		if (PAD_ZERO || !(*boutons & 2))
			bt |= (u8)(1 << l);
		u16 v = PAD_ZERO ? 0 : (u16)(*lignes >> 8);
		for (s16 k = 0; k < 4; k++, v >>= 1)
			if (!(v & 1))
				t |= (u16)(1 << cles[(l - 1) * 4 + k]);
	}
	*lignes = 0xffff;							// plus de ligne choisie
	if (masquer)
		__asm__ volatile ("move.w %0,%%sr" : : "d"(sr) : "memory");
	if (((d & 3) == 3 || (d & 12) == 12) && PAD_ZERO != 2)
		d = bt = t = 0;
	pad_dir = d;
	pad_boutons = bt;
	pad_touches = t;
}

static bool __attribute__((unused)) pad_feu(bool masquer = true)	// A appuye
{
	pad_lire(masquer);
	return (pad_dir & 0x80) != 0;
}
