*=======================================================*
*	Son du STE (docs/son-ste.md) : le lecteur de David Whittaker de l'original (code 68000,
*	musique et echantillons : banque son_plaine de beast-falcon) tourne tel quel ; ses ecritures
*	dans Paula (la puce son de l'Amiga) vont dans une fausse Paula en memoire (table de
*	corrections, comme beast-falcon), et a chaque VBL le 68000 fait le travail de Paula : il
*	reechantillonne les 4 voix et les mixe dans un anneau que le son DMA du STE lit en boucle
*	(8 bits signes, stereo ; voix 0 et 3 a gauche, 1 et 2 a droite, comme l'Amiga).
*	Comme l'Amiga : 4 voix, un bruitage prend une voix a la musique.
*
*	Appels C : son_init(image, corrections, nombre, tampons, frequence) ; son_vbl() a chaque VBL
*	(apres liste_vbl) ; son_musique(n), son_bruitage(code), son_arret(), son_fondu() ; son_fin().
*	son_fini : 1 a la fin du morceau (ou du fondu). Une banque deja corrigee (son_init deja appele
*	avec elle) : nombre = 0.
*	tampons : SON_TAMPONS octets (anneau DMA : 2 x ANNEAU, puis 65 tables de volume de 256 octets).
*-------------------------------------------------------*

	.globl	_son_init
	.globl	_son_vbl
	.globl	_son_musique
	.globl	_son_bruitage
	.globl	_son_arret
	.globl	_son_fondu
	.globl	_son_fini
	.globl	_son_fin
	.globl	_son_paula
	.globl	_son_cycles
	.globl	_son_masque
	.globl	_son_essai

SON_NV		=	4		; voix (comme l'Amiga)
SON_PER_MIN	=	124		; periode minimale de Paula
SON_FILE	=	16		; demandes en attente (puissance de 2)
ANNEAU		=	2048		; trames de l'anneau DMA (2 octets : gauche, droite)
FIN_MAX		=	8192		; segment plus long : pas de fin pendant un appel

; voix
VX_ACT		=	0		; DMA de la voix actif
VX_DEP		=	2		; (re)depart depuis le dernier mixage
VX_DEB		=	4		; debut et longueur (octets) pris au depart (comme Paula)
VX_LONG		=	8
VX_POS		=	12		; octet courant, octets avant la fin du segment, position fine
VX_REM		=	16
VX_FRAC		=	20
VX_MUET		=	22		; boucle sur un segment court tout a zero (silence du lecteur)
VX_PER		=	24		; periode du dernier pas calcule, et ce pas (fraction en haut)
VX_PAS		=	26
VX_TAILLE	=	30

; corrections (make_assets.py sound de beast-falcon)
SONP_ABS	=	1
SONP_ABS_BR	=	2
SONP_DMA_D1	=	3
SONP_DMA_D2	=	4
SONP_DMA_TOUT	=	5
SONP_DMA_FIN	=	6
SONP_RTS	=	7

DMA_CTRL	=	$ffff8901	; bit 0 lecture, bit 1 en boucle
DMA_MODE	=	$ffff8921	; bits 0-1 : frequence ; bit 7 = 0 : stereo

ARGS		=	4+44

	.text

; --------------------------------------------------------------
; void son_init(u8 *image, const u8 *corrections, long nb, u8 *tampons, long frequence)
;   frequence : 0 = 6258 Hz, 1 = 12517 Hz
; --------------------------------------------------------------
_son_init:
	movem.l	d2-d7/a2-a6,-(sp)
	move.l	ARGS(sp),a1			; image du lecteur
	move.l	a1,son_base
	move.l	ARGS+4(sp),a0			; corrections
	move.l	ARGS+8(sp),d7
	subq.w	#1,d7
	bmi.s	.deja				; (banque deja corrigee)
	bsr	son_corriger
.deja:
	move.l	ARGS+12(sp),d0			; tampons
	move.l	d0,son_anneau
	add.l	#2*ANNEAU,d0
	move.l	d0,son_vol			; 65 volumes x 256 octets (VOL_DEMI : 33, volumes pairs)
	move.l	ARGS+16(sp),d0
	move.w	d0,son_freq
	lea	k_tab(pc),a0
	add.w	d0,d0
	add.w	d0,d0
	move.l	(a0,d0.w),son_k
	lea	avance_tab(pc),a0
	lsr.w	#1,d0
	move.w	(a0,d0.w),son_avance
	; volumes : echantillon signe x volume / 64 / 2 (deux voix par cote : pas d'ecretage)
	move.l	son_vol,a0
	moveq	#0,d2
.v:	moveq	#0,d1
.o:	move.b	d1,d0
	ext.w	d0
	muls.w	d2,d0
	asr.w	#7,d0
	move.b	d0,(a0)+
	addq.w	#1,d1
	cmp.w	#256,d1
	bne.s	.o
	.if	^^defined VOL_DEMI		; (version 1 Mo : tables des volumes pairs, 33 x 256 octets)
	addq.w	#2,d2
	cmp.w	#66,d2
	.else
	addq.w	#1,d2
	cmp.w	#65,d2
	.endif
	bne.s	.v
	; anneau a zero, voix et demandes a zero, lecteur arrete
	move.l	son_anneau,a0
	move.w	#2*ANNEAU/4-1,d0
.z:	clr.l	(a0)+
	dbra	d0,.z
	lea	son_voix,a0
	move.w	#SON_NV*VX_TAILLE/2-1,d0
.zv:	clr.w	(a0)+
	dbra	d0,.zv
	clr.w	son_q_lec
	clr.w	son_q_ecr
	clr.l	son_ecrit
	move.l	son_base,a0
	jsr	$1c(a0)				; lecteur : tout arreter ($51c)
	; son DMA : debut et fin de l'anneau, frequence, lecture en boucle
	clr.b	DMA_CTRL.w
	move.l	son_anneau,d0
	swap	d0
	move.b	d0,$ffff8903.w
	rol.l	#8,d0
	move.b	d0,$ffff8905.w
	rol.l	#8,d0
	move.b	d0,$ffff8907.w
	add.l	#2*ANNEAU,d0
	swap	d0
	move.b	d0,$ffff890f.w
	rol.l	#8,d0
	move.b	d0,$ffff8911.w
	rol.l	#8,d0
	move.b	d0,$ffff8913.w
	move.b	son_freq+1,DMA_MODE.w		; stereo
	move.b	#3,DMA_CTRL.w			; lecture en boucle
	move.w	#1,son_actif
	movem.l	(sp)+,d2-d7/a2-a6
	rts

k_tab:		dc.l	37141378,18570689	; pas 16.16 = K / periode (3546895 x 65536 / frequence)
avance_tab:	dc.w	250,500			; trames d'avance visees sur la lecture (40 ms)

_son_fin:
	clr.w	son_actif
	clr.b	DMA_CTRL.w
	rts

; a1 = image du lecteur, a0 = corrections (offset.l, type.w), d7 = nombre - 1
son_corriger:
.pp:	move.l	(a0)+,d0
	move.w	(a0)+,d1
	lea	(a1,d0.l),a2
	cmp.w	#SONP_ABS_BR,d1
	bhi.s	.dma
	move.l	(a2),d0				; adresse absolue
	cmp.l	#$bfe001,d0
	bne.s	.paula
	move.l	#son_cia,(a2)
	bra.s	.sv
.paula:	and.l	#$fff,d0
	add.l	#_son_paula,d0
	move.l	d0,(a2)
	bra.s	.sv
.dma:	cmp.w	#SONP_RTS,d1
	beq.s	.rts
	bhi.s	.sv				; (voix separees du Falcon : pas ici)
	lea	son_dma_d1,a3
	cmp.w	#SONP_DMA_D1,d1
	beq.s	.jsr
	lea	son_dma_d2,a3
	cmp.w	#SONP_DMA_D2,d1
	beq.s	.jsr
	move.w	#$4e71,6(a2)			; (move.w #$f,abs.l : 8 octets)
	lea	son_dma_tout,a3
	cmp.w	#SONP_DMA_TOUT,d1
	beq.s	.jsr
	lea	son_dma_fin,a3
.jsr:	move.w	#$4eb9,(a2)
	move.l	a3,2(a2)
	bra.s	.sv
.rts:	move.w	#$4e75,(a2)
.sv:	dbra	d7,.pp
	rts

; DMACON du lecteur : d0.w (bit 15 = mise en marche, bits 0-3 = voix)
son_dma_d1:
	move.l	d0,-(sp)
	move.w	d1,d0
	bra.s	son_dma
son_dma_d2:
	move.l	d0,-(sp)
	move.w	d2,d0
	bra.s	son_dma
son_dma_tout:
	move.l	d0,-(sp)
	move.w	#$ff,d0
	bra.s	son_dma
son_dma_fin:
	move.w	#1,son_fini			; fin du morceau
	move.l	d0,-(sp)
	moveq	#$f,d0
son_dma:
	movem.l	d1-d2/a0-a1,-(sp)
	lea	son_voix,a0
	lea	_son_paula+$a0,a1
	moveq	#0,d1
.v:	btst	d1,d0
	beq.s	.sv
	btst	#15,d0
	beq.s	.off
	tst.w	VX_ACT(a0)
	bne.s	.sv
	move.w	#1,VX_ACT(a0)			; comme Paula : part de l'adresse et de la longueur
	move.w	#1,VX_DEP(a0)			;  de ses registres a cet instant
	clr.w	VX_MUET(a0)
	move.l	(a1),VX_DEB(a0)
	moveq	#0,d2
	move.w	4(a1),d2
	add.l	d2,d2
	move.l	d2,VX_LONG(a0)
	bra.s	.sv
.off:	clr.w	VX_ACT(a0)
.sv:	lea	VX_TAILLE(a0),a0
	lea	16(a1),a1
	addq.w	#1,d1
	cmp.w	#SON_NV,d1
	bne	.v
	movem.l	(sp)+,d1-d2/a0-a1
	move.l	(sp)+,d0
	rts

; --------------------------------------------------------------
; demandes (traitees au tick suivant, comme $500, $538, $51c de l'original)
; --------------------------------------------------------------
_son_musique:
	move.l	4(sp),d0
	or.w	#$8000,d0
	bra.s	son_demande
_son_bruitage:
	move.l	4(sp),d0
	and.w	#$1fff,d0
	bra.s	son_demande
_son_fondu:
	move.w	#$2000,d0
	bra.s	son_demande
_son_arret:
	move.w	#$4000,d0
son_demande:
	move.l	a0,-(sp)
	lea	son_q,a0
	move.w	son_q_ecr,d1
	add.w	d1,d1
	move.w	d0,(a0,d1.w)
	lsr.w	#1,d1
	addq.w	#1,d1
	and.w	#SON_FILE-1,d1
	cmp.w	son_q_lec,d1			; file pleine : demande perdue
	beq.s	.f
	move.w	d1,son_q_ecr
.f:	move.l	(sp)+,a0
	rts

; --------------------------------------------------------------
; void son_vbl() : un tick du lecteur (50 Hz), puis le mixage. Registres : tous detruits sauf
;   ceux sauves (appelee depuis le VBL d'AGT, qui sauve tout) ; preserve d2-d7/a2-a6 pour le C.
; --------------------------------------------------------------
_son_vbl:
	movem.l	d2-d7/a2-a6,-(sp)
	tst.w	son_actif
	beq.s	.f
	btst	#0,_son_essai+1			; (essai : 1 = sans le lecteur, 2 = sans le mixage)
	bne.s	.sl
	bsr	son_tick
.sl:	btst	#1,_son_essai+1
	bne.s	.f
	bsr	son_mixer
.f:	movem.l	(sp)+,d2-d7/a2-a6
	rts

son_tick:
.qq:	move.w	son_q_lec,d0
	cmp.w	son_q_ecr,d0
	beq.s	.lecteur
	lea	son_q,a0
	add.w	d0,d0
	move.w	(a0,d0.w),d1
	lsr.w	#1,d0
	addq.w	#1,d0
	and.w	#SON_FILE-1,d0
	move.w	d0,son_q_lec
	move.l	son_base,a0
	move.w	d1,d0
	bclr	#15,d0
	beq.s	.bb
	clr.w	son_fini
	jsr	(a0)				; morceau ($500)
	bra.s	.qq
.bb:	bclr	#14,d0
	beq.s	.bf
	jsr	$1c(a0)				; tout arreter ($51c)
	bra.s	.qq
.bf:	bclr	#13,d0
	beq.s	.b2
	clr.w	son_fini
	jsr	$54(a0)				; fondu de la musique ($554 ; son_fini a la fin)
	bra.s	.qq
.b2:	jsr	$38(a0)				; bruitage ($538)
	bra.s	.qq
.lecteur:
	move.l	son_base,a0
	jmp	$e(a0)				; tick du lecteur ($50e)

; --------------------------------------------------------------
; Mixage : les trames qui manquent jusqu'a son_avance devant la position de lecture du DMA, ecrites
; directement dans l'anneau, un cote a la fois (gauche : voix 0 et 3 ; droite : voix 1 et 2).
; Boucle deroulee (saut calcule), deux voix par passe : position et pas au format "fraction en
; haut, entier en bas" (add.l pas,pos ; addx.w zero,pos : la partie entiere est l'index), pointeur
; d'echantillon recale a chaque morceau (index sur 16 bits). Morceau = jusqu'a la fin de l'anneau,
; ou la fin de segment la plus proche des deux voix (a 1/16 de pas pres : un depassement de 1-2
; octets est rattrape a la boucle, comme Paula).
; --------------------------------------------------------------
; etat d'une voix pendant le mixage
ET_BASE		=	0		; octet courant (recale a chaque morceau)
ET_POS		=	4		; fraction en haut, octets avances dans le morceau en bas
ET_PAS		=	8		; fraction en haut, partie entiere en bas
ET_VOL		=	12		; table de volume
ET_REM		=	16		; octets avant la fin du segment
ET_ACT		=	20		; voix active
ET_VOIX		=	22		; voix (son_voix)
ET_REG		=	26		; ses registres (fausse Paula)
ET_TAILLE	=	30
ITER		=	28		; octets d'une iteration de la boucle deroulee (deux voix)
ITER1		=	14		; une voix (l'autre muette)
ITER0		=	4		; aucune voix : des zeros
; (ecriture a deplacement fixe k(a1), k = 2 x rang de l'iteration dans le bloc : a1 recule de
; 2 x (ITER_MAX - n) avant le saut, puis avance de 2 n apres)
ITER_MAX	=	256		; trames au plus par morceau
FIN_DEP		=	(2*ITER_MAX)+2	; a1 apres un bloc (ecritures en k(a1), k = 2, 4...)

son_mixer:
	moveq	#0,d0				; d0 = trame lue par le DMA
	move.b	$ffff8909.w,d0
	lsl.l	#8,d0
	move.b	$ffff890b.w,d0
	lsl.l	#8,d0
	move.b	$ffff890d.w,d0
	sub.l	son_anneau,d0
	lsr.l	#1,d0
	and.l	#ANNEAU-1,d0
	move.l	son_ecrit,d1
	move.l	d1,d2				; avance actuelle (ecriture - lecture)
	sub.l	d0,d2
	and.l	#ANNEAU-1,d2
	moveq	#0,d3
	move.w	son_avance,d3
	cmp.l	d3,d2
	bls.s	.ok
	move.l	d0,d1				; en retard : repartir devant la lecture
	moveq	#0,d2
.ok:	sub.l	d2,d3				; d3 = N trames a produire
	ble	.f
	move.l	d1,mx_debut
	move.l	d3,mx_n
	add.l	d3,_son_cycles			; (essai : trames produites)
	addq.l	#1,mx_appels
	add.l	d3,d1
	and.l	#ANNEAU-1,d1
	move.l	d1,son_ecrit
	moveq	#0,d0				; gauche : voix 0 et 3
	moveq	#3,d1
	moveq	#0,d2
	bsr	cote_mix
	moveq	#1,d0				; droite : voix 1 et 2
	moveq	#2,d1
	moveq	#1,d2
	bsr	cote_mix
.f:	rts

; d0 = voix A, d1 = voix B, d2 = octet du cote (0 gauche, 1 droite)
cote_mix:
	move.w	d2,mx_cote
	lea	etat_a,a0
	bsr	voix_prep
	move.w	d1,d0
	lea	etat_b,a0
	bsr	voix_prep
	move.l	mx_debut,d0
	move.l	son_anneau,a1
	add.l	d0,a1
	add.l	d0,a1
	add.w	mx_cote,a1			; a1 = premiere trame, octet du cote
	move.l	#ANNEAU,d6
	sub.l	d0,d6
	move.l	d6,mx_reste_anneau
	move.l	mx_n,mx_reste
cote_morceau:
	move.l	mx_reste,d6			; n = min(reste, fin de l'anneau, fins de segment, ITER_MAX)
	beq	cote_fini
	cmp.l	mx_reste_anneau,d6
	bls.s	.m1
	move.l	mx_reste_anneau,d6
.m1:	cmp.l	#ITER_MAX,d6
	bls.s	.m2
	move.l	#ITER_MAX,d6
.m2:	lea	etat_a,a0
	bsr	jusqua_fin
	lea	etat_b,a0
	bsr	jusqua_fin
	move.l	d6,mx_morceau
	addq.l	#1,mx_morceaux			; (essai)
	tst.w	etat_a+ET_ACT			; voix muettes : boucles plus courtes
	bne.s	.aa
	tst.w	etat_b+ET_ACT
	beq	cote_zero
	lea	etat_b,a0			; seule B joue : boucle a une voix sur B
	bra.s	cote_une
.aa:	tst.w	etat_b+ET_ACT
	bne.s	cote_deux
	lea	etat_a,a0			; seule A joue
cote_une:
	move.l	a0,mx_seule
	move.l	ET_BASE(a0),a2
	move.l	ET_POS(a0),d2
	move.l	ET_PAS(a0),d4
	move.l	ET_VOL(a0),a4
	moveq	#0,d0
	moveq	#0,d7
	move.w	d6,d1
	mulu	#ITER1,d1
	move.w	#ITER_MAX+1,d0			; a1 recule de 2 x (ITER_MAX - n + 1) (ecritures en k(a1),
	sub.w	d6,d0				;  k = 2, 4... : jamais 0(a1), que RMAC raccourcirait)
	add.w	d0,d0
	sub.w	d0,a1
	moveq	#0,d0
	lea	boucle1_fin,a0
	sub.l	d1,a0
	jmp	(a0)
cote_zero:
	move.w	d6,d1
	mulu	#ITER0,d1
	move.w	#ITER_MAX+1,d0			; a1 recule de 2 x (ITER_MAX - n + 1) (ecritures en k(a1),
	sub.w	d6,d0				;  k = 2, 4... : jamais 0(a1), que RMAC raccourcirait)
	add.w	d0,d0
	sub.w	d0,a1
	moveq	#0,d0
	lea	boucle0_fin,a0
	sub.l	d1,a0
	jmp	(a0)
cote_deux:
	lea	etat_a,a0			; registres de la boucle
	move.l	ET_BASE(a0),a2
	move.l	ET_POS(a0),d2
	move.l	ET_PAS(a0),d4
	move.l	ET_VOL(a0),a4
	lea	etat_b,a0
	move.l	ET_BASE(a0),a3
	move.l	ET_POS(a0),d3
	move.l	ET_PAS(a0),d5
	move.l	ET_VOL(a0),a5
	moveq	#0,d0
	moveq	#0,d7
	move.w	d6,d1				; saut dans la boucle deroulee : n iterations avant la fin
	mulu	#ITER,d1
	move.w	#ITER_MAX+1,d0			; a1 recule de 2 x (ITER_MAX - n + 1) (ecritures en k(a1),
	sub.w	d6,d0				;  k = 2, 4... : jamais 0(a1), que RMAC raccourcirait)
	add.w	d0,d0
	sub.w	d0,a1
	moveq	#0,d0
	lea	boucle_fin,a0
	sub.l	d1,a0
	jmp	(a0)
cote_retour:
	lea	etat_a,a0			; avance des voix (partie entiere des positions)
	move.l	d2,ET_POS(a0)
	bsr	voix_avance
	lea	etat_b,a0
	move.l	d3,ET_POS(a0)
	bsr	voix_avance
cote_suite:
	move.l	mx_morceau,d6
	sub.l	d6,mx_reste
	sub.l	d6,mx_reste_anneau
	bne	cote_morceau
	move.l	son_anneau,a1			; fin de l'anneau : la suite au debut
	add.w	mx_cote,a1
	move.l	#ANNEAU,mx_reste_anneau
	bra	cote_morceau
cote_fini:
	lea	etat_a,a0
	bsr	voix_fin
	lea	etat_b,a0
	bra	voix_fin

; La boucle deroulee : une trame d'un cote (deux voix)
boucle_debut:
k	set	2
	.rept	ITER_MAX
	move.b	0(a2,d2.w),d0
	move.b	0(a4,d0.w),d1
	add.l	d4,d2
	addx.w	d7,d2
	move.b	0(a3,d3.w),d0
	add.b	0(a5,d0.w),d1
	add.l	d5,d3
	addx.w	d7,d3
	move.b	d1,k(a1)
k	set	k+2
	.endr
boucle_fin:
	lea	FIN_DEP(a1),a1
	bra	cote_retour

; une voix (l'autre muette)
k	set	2
	.rept	ITER_MAX
	move.b	0(a2,d2.w),d0
	move.b	0(a4,d0.w),k(a1)
	add.l	d4,d2
	addx.w	d7,d2
k	set	k+2
	.endr
boucle1_fin:
	lea	FIN_DEP(a1),a1
	move.l	mx_seule,a0
	move.l	d2,ET_POS(a0)
	bsr	voix_avance
	bra	cote_suite

; aucune voix
k	set	2
	.rept	ITER_MAX
	clr.b	k(a1)
k	set	k+2
	.endr
boucle0_fin:
	lea	FIN_DEP(a1),a1
	bra	cote_suite

; d0 = numero de voix, a0 = etat : depart, pas, volume ; voix muette : silence (pas nul)
voix_prep:
	move.w	d0,d2
	mulu	#VX_TAILLE,d2
	lea	son_voix,a2
	add.l	d2,a2
	move.l	a2,ET_VOIX(a0)
	move.w	d0,d2
	lsl.w	#4,d2
	lea	_son_paula+$a0,a3
	add.w	d2,a3
	move.l	a3,ET_REG(a0)
	clr.w	ET_ACT(a0)
	btst	d0,_son_masque+1		; (essai : voix coupee)
	beq.s	.muette
	tst.w	VX_ACT(a2)
	beq.s	.muette
	tst.w	VX_MUET(a2)			; parquee sur le silence du lecteur : rien a mixer
	beq.s	.act
.muette:
	move.l	#silence,ET_BASE(a0)
	clr.l	ET_POS(a0)
	clr.l	ET_PAS(a0)
	move.l	son_vol,ET_VOL(a0)
	move.l	#$7fffffff,ET_REM(a0)
	rts
.act:	move.w	#1,ET_ACT(a0)
	tst.w	VX_DEP(a2)			; depart : du debut (adresse et longueur prises au DMACON)
	beq.s	.pas
	clr.w	VX_DEP(a2)
	move.l	VX_DEB(a2),VX_POS(a2)
	move.l	VX_LONG(a2),VX_REM(a2)
	clr.w	VX_FRAC(a2)
.pas:	move.l	VX_POS(a2),ET_BASE(a0)
	move.l	VX_REM(a2),ET_REM(a0)
	moveq	#0,d2
	move.w	VX_FRAC(a2),d2
	swap	d2				; fraction en haut, 0 octet avance
	move.l	d2,ET_POS(a0)
	moveq	#0,d3				; pas = K / periode (division en deux fois : quotient > 16 bits)
	move.w	6(a3),d3
	cmp.w	#SON_PER_MIN,d3
	bhs.s	.per
	move.w	#SON_PER_MIN,d3
.per:	cmp.w	VX_PER(a2),d3			; meme periode qu'au mixage precedent : meme pas
	bne.s	.calc
	move.l	VX_PAS(a2),ET_PAS(a0)
	bra.s	.vpas
.calc:	move.w	d3,VX_PER(a2)
	move.l	son_k,d4
	clr.w	d4
	swap	d4
	divu.w	d3,d4				; partie entiere (reste en haut)
	move.w	d4,d5				; d5.w = partie entiere
	move.w	son_k+2,d4
	divu.w	d3,d4				; d4.w = fraction
	swap	d4
	move.w	d5,d4				; fraction en haut, partie entiere en bas
	move.l	d4,ET_PAS(a0)
	move.l	d4,VX_PAS(a2)
.vpas:	moveq	#0,d2				; volume (0-64) -> table de 256 octets
	move.w	8(a3),d2
	cmp.w	#64,d2
	bls.s	.vol
	moveq	#64,d2
.vol:
	.if	^^defined VOL_DEMI		; (version 1 Mo : le volume pair inferieur)
	and.w	#$fffe,d2
	lsl.w	#7,d2
	.else
	lsl.w	#8,d2
	.endif
	add.l	son_vol,d2
	move.l	d2,ET_VOL(a0)
	rts

; a0 = etat, d6 = trames du morceau : limite a la fin du segment de la voix (au moins 1)
jusqua_fin:
	tst.w	ET_ACT(a0)
	beq.s	.f
	move.l	ET_REM(a0),d0
	cmp.l	#FIN_MAX,d0
	bhs.s	.f
	lsl.l	#8,d0
	lsl.l	#4,d0				; REM x 4096
	move.w	ET_POS(a0),d1			; fraction / 16
	lsr.w	#4,d1
	sub.l	d1,d0
	move.l	ET_PAS(a0),d1			; pas / 16 (pas = entier.fraction)
	swap	d1
	lsr.l	#4,d1
	and.l	#$0fffffff,d1
	beq.s	.f
	add.l	d1,d0
	subq.l	#1,d0
	bmi.s	.un
	divu.w	d1,d0
	bvs.s	.f
	and.l	#$ffff,d0
	bne.s	.n
.un:	moveq	#1,d0
.n:	cmp.l	d0,d6
	bls.s	.f
	move.l	d0,d6
.f:	rts

; a0 = etat : octets avances (mot bas de ET_POS) -> base, reste du segment ; fin : la boucle
voix_avance:
	move.w	ET_POS+2(a0),d0
	ext.l	d0
	clr.w	ET_POS+2(a0)
	tst.w	ET_ACT(a0)
	beq.s	.f
	add.l	d0,ET_BASE(a0)
	move.l	ET_REM(a0),d1
	sub.l	d0,d1
	move.l	d1,ET_REM(a0)
	bgt.s	.f
	move.l	ET_REG(a0),a3			; fin du segment : la boucle (registres actuels), avec ce
.r:	neg.l	d1				;  qui a ete lu au-dela
	move.l	(a3),a2
	moveq	#0,d0
	move.w	4(a3),d0
	add.l	d0,d0
	bne.s	.lg
	moveq	#2,d0
.lg:	add.l	d1,a2
	sub.l	d1,d0
	move.l	d0,d1
	ble.s	.r
	move.l	a2,ET_BASE(a0)
	move.l	d1,ET_REM(a0)
	moveq	#0,d0				; boucle courte (au plus 64 octets) toute a zero : le silence
	move.w	4(a3),d0			;  du lecteur ; la voix ne compte plus jusqu'a sa prochaine
	cmp.w	#32,d0				;  note (des morceaux plus longs, moins de calculs)
	bhi.s	.f
	move.l	(a3),a2
	add.w	d0,d0
	subq.w	#1,d0
	bmi.s	.f
.z:	tst.b	(a2)+
	bne.s	.f
	dbra	d0,.z
	move.l	ET_VOIX(a0),a2
	move.w	#1,VX_MUET(a2)
	clr.w	ET_ACT(a0)			; (fin de ce mixage : position telle quelle)
	move.l	#silence,ET_BASE(a0)
	clr.l	ET_PAS(a0)
	move.l	#$7fffffff,ET_REM(a0)
.f:	rts

; a0 = etat : sauver la voix
voix_fin:
	tst.w	ET_ACT(a0)
	beq.s	.f
	move.l	ET_VOIX(a0),a2
	move.l	ET_BASE(a0),VX_POS(a2)
	move.l	ET_REM(a0),VX_REM(a2)
	move.w	ET_POS(a0),VX_FRAC(a2)
.f:	rts

	.data
_son_masque:	dc.w	$f			; voix mixees (essai : une seule, SONTEST -DSOLO=n)
_son_essai:	dc.w	0			; essai : 1 sans le lecteur, 2 sans le mixage

	.bss
son_base:	ds.l	1			; image du lecteur
son_anneau:	ds.l	1			; anneau DMA
son_vol:	ds.l	1			; tables de volume
son_k:		ds.l	1
son_ecrit:	ds.l	1			; prochaine trame a ecrire dans l'anneau
_son_cycles:	ds.l	1
etat_a:		ds.b	ET_TAILLE
etat_b:		ds.b	ET_TAILLE
	.even
mx_debut:	ds.l	1
mx_n:		ds.l	1
mx_reste:	ds.l	1
mx_reste_anneau: ds.l	1
mx_morceau:	ds.l	1
mx_cote:	ds.w	1
mx_seule:	ds.l	1			; etat de la seule voix jouee (boucle a une voix)
	.even
	.globl	_mx_appels
	.globl	_mx_morceaux
_mx_appels:
mx_appels:	ds.l	1
_mx_morceaux:
mx_morceaux:	ds.l	1
silence:	ds.w	1			; octet nul des voix muettes
son_freq:	ds.w	1
son_avance:	ds.w	1
son_actif:	ds.w	1
_son_fini:
son_fini:	ds.w	1
son_q_lec:	ds.w	1
son_q_ecr:	ds.w	1
son_q:		ds.w	SON_FILE
son_voix:	ds.b	SON_NV*VX_TAILLE
	.even
_son_paula:	ds.b	$a0+(16*SON_NV)		; fausse Paula : registres AUDx en +$a0 (RMAC : pas de priorite des operateurs)
son_cia:	ds.w	1			; octet factice ($bfe001 : filtre / voyant)
