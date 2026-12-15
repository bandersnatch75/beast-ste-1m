*=======================================================*
*	Liste d'affichage par Timer B et triple tampon (plaine : voir docs/plaine-ste.md)
*
*	Le VBL d'AGT (mode STLow200) appelle VBServiceVec ($a0) : _liste_vbl
*	- choisit l'image a montrer : celle en attente (_liste_attente), si l'image affichee l'est
*	  depuis _liste_rythme VBL au moins (Quality : 2) ; sinon la meme ;
*	- ecrit la palette et les registres video de la ligne 0 de cette image (en-tete de sa liste ;
*	  ecrase ce qu'AGT vient d'ecrire : sa file ne connait que deux tampons), compteur video et
*	  adresse de base (2026-11-01 : a-coup de l'ecran de chargement sur vrai STE) ;
*	- arme le Timer B (comptage des fins de ligne affichees) sur la premiere entree.
*	Chaque entree est un morceau de code genere par plaine.cpp, declenche une ligne plus tot (fin
*	de la ligne y - 2) : il attend que le compteur d'adresse video atteigne le debut de la ligne y
*	(fin de la ligne y - 1, bordure ; le retard d'une interruption est absorbe), puis ecritures
*	immediates (la bordure ne laisse que ~192 cycles) : registres video (adresse, HSCROLL,
*	LINEWID), couleurs ; ecart suivant dans le registre de donnees du Timer B (comptage jamais
*	arrete : le MFP recharge le compteur a chaque interruption), vecteur $120 sur l'entree
*	suivante, fin d'interruption.
*	Mesure (Hatari, STE) : AER bit 3 = 0 (fin de la partie affichee de la ligne) ; arme sur n
*	depuis le VBL, l'interruption suit la ligne n - 1 ; avec n dans le registre de donnees, la
*	suivante tombe n fins de ligne plus loin. Entrees espacees de 2 lignes au moins, rien a la
*	ligne 1 (declenchement une ligne avant l'entree).
*
*	Liste (mots) : +0 ligne de declenchement de la premiere entree (ligne de l'entree - 1, 0 =
*	aucune) ; +2 ecart vers la deuxieme ; +4 long adresse du code de la premiere ; +8 long
*	adresse video de la ligne 0 ; +12 octet HSCROLL, +13 octet LINEWID ; +16 long palette de la
*	ligne 0 (16 mots ; 0 : _liste_pal0) ; +20 le code.
*-------------------------------------------------------*

	.globl	_liste_vbl
	.globl	_liste_active
	.globl	_liste_armee
	.globl	_liste_attente
	.globl	_liste_rythme
	.globl	_liste_arret
	.globl	_liste_rien
	.globl	_liste_hist
	.globl	_liste_pal0
	.globl	_vbl_suite
	.globl	_vbl_texte
	.globl	_vbl_cmd
	.globl	_liste_delai
	.globl	_liste_tours
	.globl	_mste_vitesse
	.globl	_liste_mste
	.globl	_bMegaSTE			; (AGT, sys.s : cookie _MCH = $00010010)

tbcr	=	$fffffa1b
tbdr	=	$fffffa21
iera	=	$fffffa07
imra	=	$fffffa13
aer	=	$fffffa03

	.text

; appelee par le VBL d'AGT (registres sauves par lui)
_liste_vbl:
	clr.b	tbcr.w				; Timer B : arret
	addq.w	#1,depuis			; VBL depuis le dernier changement d'image
	move.l	_liste_attente,d0
	beq.s	.meme
	move.w	depuis,d1
	cmp.w	_liste_rythme,d1
	blo.s	.meme
	move.l	d0,_liste_active		; image suivante
	clr.l	_liste_attente
	cmp.w	#7,d1				; mesure : duree d'affichage de l'image precedente (VBL)
	bls.s	.h
	moveq	#7,d1
.h:	add.w	d1,d1
	add.w	d1,d1
	lea	_liste_hist,a0
	addq.l	#1,(a0,d1.w)
	clr.w	depuis
.meme:	move.l	_liste_active,d0
	move.l	d0,_liste_armee			; (plaine.cpp ne reecrit pas une liste armee)
	beq.s	.rien
	move.l	d0,a0
	move.l	16(a0),d1			; palette de la ligne 0 (la file d'AGT n'est pas utilisee)
	bne.s	.pl
	move.l	_liste_pal0,d1
	beq.s	.pal
.pl:	move.l	d1,a1
	movem.l	(a1),d1-d7/a2
	movem.l	d1-d7/a2,$ffff8240.w
.pal:	move.b	9(a0),$ffff8205.w		; ligne 0
	move.b	10(a0),$ffff8207.w
	move.b	11(a0),$ffff8209.w
	move.b	9(a0),$ffff8201.w		; et l'adresse de base : une VBL sautee ou en retard (lecture
	move.b	10(a0),$ffff8203.w		;  du disque dur par AHDI, vrai STE) reaffiche cette image et pas
	move.b	11(a0),$ffff820d.w		;  le tampon d'AGT ($ff820d en dernier : remis a 0 par les autres)
	move.b	12(a0),$ffff8265.w
	move.b	13(a0),$ffff820f.w
	move.w	(a0),d0				; ligne de la premiere entree
	beq.s	.rien
	move.l	4(a0),$120.w
	bclr	#3,aer.w			; fins de ligne
	move.b	d0,tbdr.w
	move.b	#8,tbcr.w			; comptage d'evenements
	move.b	3(a0),tbdr.w			; ecart vers la deuxieme entree (recharge a la premiere)
	bset	#0,iera.w
	bset	#0,imra.w
.rien:	move.l	_vbl_texte,d0			; texte de l'ecran de chargement (ecrans.inl, charg_vbl)
	beq.s	.sans_texte
	move.l	d0,a0
	jsr	(a0)
.sans_texte:
	move.l	_vbl_cmd,d0			; releve des commandes de cette VBL (src/commandes.h, fonction C)
	beq.s	.sans_cmd
	move.l	d0,a0
	jsr	(a0)
.sans_cmd:
	move.l	_vbl_suite,d0			; puis le reste du VBL (son), apres le Timer B
	beq.s	.sans_suite
	move.l	d0,a0
	jmp	(a0)
.sans_suite:
	rts

; fin de chaine (vecteur de la derniere entree)
_liste_rien:
	bclr	#0,$fffffa0f.w
	rte

; Mega STE (appelee apres SYS_Configure d'AGT, qui le met a 8 MHz) : 16 MHz et cache (_mste_vitesse ; bit 1 : 16 MHz,
; bit 0 : cache, mesure par MSTEST.PRG sur la vraie machine). L'attente des entrees de liste lit le compteur video :
; elle ne depend pas de la vitesse ; seulement plus de tours au plus (ils passent plus vite). Hatari (2.6.1), a 16 MHz,
; lit la position dans la ligne en cycles a 16 MHz sans la convertir (video.c, Video_CalculateAddress) : fin de ligne
; vue a la moitie de la ligne. compteur_faux le mesure (part des lectures egales a la precedente, en haut de l'image :
; 38 % en vrai, ~68 % sous Hatari) et chaque entree attend alors LISTE_DELAI_HATARI tours de plus (36 a 50 justes).
LISTE_DELAI_HATARI	=	43
_liste_mste:
	tst.b	_bMegaSTE
	beq.s	.f
	move.b	_mste_vitesse,$ffff8e21.w
	move.w	#80,_liste_tours
	movem.l	d2-d4,-(sp)
	bsr.s	compteur_faux
	movem.l	(sp)+,d2-d4
	beq.s	.f
	move.w	#LISTE_DELAI_HATARI,_liste_delai
.f:	rts

; Z = 0 : compteur faux. 300 lectures (~14 lignes) des le debut de l'affichage, interruptions coupees
compteur_faux:
	move.w	sr,-(sp)
	or.w	#$0700,sr
	lea	$ffff8207.w,a0
	moveq	#8,d4				; essais
.essai:	moveq	#0,d2				; 1. compteur immobile 60 lectures de suite (hors de l'affichage)
	move.w	#20000,d3
.fixe:	movep.w	0(a0),d0
	cmp.w	d1,d0
	beq.s	.egal
	move.w	d0,d1
	moveq	#0,d2
.egal:	addq.w	#1,d2
	cmp.w	#60,d2
	dbcc	d3,.fixe
	move.w	#40000,d3			; 2. puis il bouge
.bouge:	movep.w	0(a0),d0
	cmp.w	d1,d0
	dbne	d3,.bouge
	move.w	d0,d1
	moveq	#0,d2				; 3. lectures egales a la precedente
	move.w	#299,d3
.lire:	movep.w	0(a0),d0
	cmp.w	d1,d0
	bne.s	.autre
	addq.w	#1,d2
.autre:	move.w	d0,d1
	dbra	d3,.lire
	cmp.w	#260,d2				; (recharge du compteur a la VBL, pas l'affichage : encore)
	bcs.s	.ok
	dbra	d4,.essai
	moveq	#0,d2				; (jamais vu : compteur suppose juste)
.ok:	move.w	(sp)+,sr
	cmp.w	#165,d2				; plus de 55 % : faux
	scc	d0
	tst.b	d0
	rts

; arret (avant de rendre la machine)
_liste_arret:
	clr.b	tbcr.w
	bclr	#0,iera.w
	bclr	#0,imra.w
	rts

	.data
_mste_vitesse:	dc.b	3,0
_liste_tours:	dc.w	40			; attente d'une entree : tours au plus (moveq : 127 au plus)
_liste_rythme:	dc.w	2			; VBL au moins par image (Quality : 2)

	.bss
_liste_active:	ds.l	1			; image montree (choisie au VBL)
_liste_armee:	ds.l	1			; liste en cours d'affichage (armee a la derniere VBL)
_liste_attente:	ds.l	1			; image terminee, a montrer (ecrit par plaine.cpp)
_liste_pal0:	ds.l	1			; palette de la ligne 0 (16 mots)
_vbl_suite:	ds.l	1			; appelee apres liste_vbl (son_vbl)
_vbl_texte:	ds.l	1			; appelee avant (fonction C : registres sauves par AGT)
_vbl_cmd:	ds.l	1			; puis celle-ci (fonction C : releve des commandes)
depuis:		ds.w	1
_liste_delai:	ds.w	1			; tours d'attente apres celle du compteur video (Mega STE a 16 MHz)
_liste_hist:	ds.l	8			; mesure : images par duree d'affichage (VBL, 7 = 7 ou plus)

	.text
; --------------------------------------------------------------
; Profil (plaine.cpp, -DPROFIL) : Timer A en compteur libre (prediviseur 200 : 651 cycles par tic),
; une interruption par tour de 256 tics compte les tours ; _prof_temps() = tics depuis le debut.
; --------------------------------------------------------------
	.globl	_prof_demarrer
	.globl	_prof_temps
_prof_demarrer:
	clr.b	$fffffa19.w			; arret
	clr.l	prof_tours
	move.l	#prof_tour,$134.w
	clr.b	$fffffa1f.w			; 256
	bset	#5,$fffffa07.w			; interruption autorisee (IERA bit 5)
	bset	#5,$fffffa13.w			; et non masquee (IMRA bit 5)
	move.b	#7,$fffffa19.w			; prediviseur 200
	rts
prof_tour:
	addq.l	#1,prof_tours
	bclr	#5,$fffffa0f.w			; fin d'interruption (ISRA bit 5)
	rte
_prof_temps:
.pt:	move.l	prof_tours,d1
	moveq	#0,d0
	move.b	$fffffa1f.w,d0
	cmp.l	prof_tours,d1			; un tour pendant la lecture : recommencer
	bne.s	.pt
	neg.b	d0				; tics ecoules dans le tour : 256 - compteur (0 si 256)
	lsl.l	#8,d1
	add.l	d1,d0
	rts
	.bss
prof_tours:	ds.l	1
	.text
