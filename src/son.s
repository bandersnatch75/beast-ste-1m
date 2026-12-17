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
*	son_prep(fichier) apres son_init : echantillons prepares (SONPREP.BIN, tools-py/make_sonprep.py) ; les notes
*	qui y sont passent par le mixeur prepare (docs/son-ste.md), les autres par le mixeur d'origine.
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
	.globl	_son_attente
	.globl	_son_avance_ms
	.globl	_son_retards
	.globl	_son_prep
	.globl	_son_prep_arret
	.globl	_son_prep_notes
	.globl	_son_cap_arme
	.globl	_son_demi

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
VX_PK		=	30		; mixeur prepare : cle de la note (0 : mixeur d'origine)
VX_PV		=	34		; variante (hauteur de base) en cours (0 : pas encore)
VX_PP		=	38		; position dans ses donnees (trames, multiple de 4)
VX_PPER		=	42		; periode du dernier choix de variante
VX_PFIN		=	44		; donnees finies : muette jusqu'a sa prochaine note
VX_TAILLE	=	46

; SONPREP.BIN (tools-py/make_sonprep.py)
SP_NK		=	4		; nombre de cles, variantes, periodes ; converti (adresses absolues)
SP_NV		=	6
SP_NP		=	8
SP_CONV		=	10
SP_CLES		=	12
CL_DEB		=	0		; cle : debut (depuis l'image), longueur (mots), boucle, longueur, periodes
CL_LDEB		=	4
CL_BOU		=	6
CL_LBOU		=	10
CL_P1		=	12		; (index dans la table directe des periodes, periode minimale, nombre)
CL_PMIN		=	14
CL_PN		=	16
CL_TAILLE	=	18
VA_DON		=	0		; variante : donnees, trames, retour, periode de base
VA_N		=	4
VA_RET		=	8
VA_BASE		=	12
VA_ATT		=	14		; fin de l'attaque (trames) : les registres doivent y etre la boucle de la cle
VA_TAILLE	=	16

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
	clr.w	son_dm
	clr.w	son_align
	tst.w	_son_demi			; mixage a mi-frequence : un calcul pour deux trames (pas double)
	beq.s	.pd
	move.w	#1,son_dm
	move.w	#1,son_align
	move.l	son_k,d1
	add.l	d1,d1
	move.l	d1,son_k
	and.l	#~1,son_ecrit
.pd:	lea	avance_tab(pc),a0
	lsr.w	#1,d0
	move.w	(a0,d0.w),son_avance
	lea	fpt_tab(pc),a0
	move.w	(a0,d0.w),son_fpt
	lea	fpt_frac_tab(pc),a0
	move.w	(a0,d0.w),son_fpt_frac
	clr.w	son_acc
	clr.w	son_dette
	clr.l	son_prep_tab			; (son_prep apres son_init)
	clr.w	son_occupe
	move.w	son_avance,son_avance_max	; avance de plus (temps morts) : _son_avance_ms x frequence / 1000
	move.w	_son_avance_ms,d1
	beq.s	.am
	lea	freq_tab(pc),a0
	mulu.w	(a0,d0.w),d1
	divu.w	#1000,d1
	cmp.w	#ANNEAU/2-300,d1		; (l'anneau : la moitie au plus, un tick de marge)
	bls.s	.am1
	move.w	#ANNEAU/2-300,d1
.am1:	cmp.w	son_avance,d1
	bls.s	.am
	move.w	d1,son_avance_max
.am:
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
fpt_tab:	dc.w	125,250			; trames par tick du lecteur (frequence / 50,0533 Hz) : partie entiere
fpt_frac_tab:	dc.w	267,734			;  et fraction en 1/10000 (125,0267 ; 250,0734)
freq_tab:	dc.w	6258,12517
_son_avance_ms:	dc.w	0			; avance de plus visee dans les temps morts (ms ; 0 : rien de plus, le C la fixe)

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
; Le son est produit tick par tick (son_produire) : demandes et tick du lecteur, puis exactement les trames de ce tick
; (~125 a 6258 Hz : son_fpt, avec le reste en 1/10000 : son_acc). La musique ne depend donc pas du moment du mixage.
; - a chaque VBL (son_vbl, en interruption) : jusqu'a son_avance trames devant la lecture du DMA (40 ms) ;
; - pendant l'attente de la boucle de jeu (son_attente, appele par le C) : un tick de plus si l'avance est sous
;   son_avance_max (_son_avance_ms : 0 = rien de plus) : le mixage se fait dans les temps morts, les images chargees
;   en ont moins a faire ; les demandes (bruitages) partent apres l'avance deja mixee (plus tard d'autant).
; son_occupe : la boucle de jeu produit (la VBL ne produit pas pendant ce temps).
_son_vbl:
	movem.l	d2-d7/a2-a6,-(sp)
	tst.w	son_actif
	beq.s	.f
	tst.w	son_occupe
	bne.s	.f
	move.w	son_avance,d0
	moveq	#-1,d1				; (autant de ticks qu'il faut)
	bsr	son_produire
.f:	movem.l	(sp)+,d2-d7/a2-a6
	rts

; void son_attente() : temps mort de la boucle de jeu : un tick d'avance de plus, si l'avance est sous son_avance_max
_son_attente:
	movem.l	d2-d7/a2-a6,-(sp)
	tst.w	son_actif
	beq.s	.f
	move.w	son_avance_max,d0
	cmp.w	son_avance,d0
	bls.s	.f				; (pas d'avance de plus)
	tas	son_occupe			; (la VBL ne produit pas pendant ce temps)
	bne.s	.f
	moveq	#1,d1				; un tick au plus : la boucle revoit la VBL entre deux
	bsr	son_produire
	clr.b	son_occupe
.f:	movem.l	(sp)+,d2-d7/a2-a6
	rts

; d0.w = avance visee (trames), d1.w = ticks au plus (-1 : sans limite)
son_produire:
	move.w	d0,son_cible
	move.w	d1,son_nticks
.t:	tst.w	son_nticks
	beq	.f
	bsr	son_position			; d2 = avance actuelle (en retard : repartie de la lecture)
	moveq	#0,d3
	move.w	son_cible,d3
	cmp.l	d3,d2
	bhs	.f
	btst	#0,_son_essai+1			; (essai : 1 = sans le lecteur, 2 = sans le mixage)
	bne.s	.sl
	bsr	son_tick
.sl:	moveq	#0,d3				; trames de ce tick : son_fpt, + 1 quand le reste depasse 10000
	move.w	son_fpt,d3
	move.w	son_acc,d0
	add.w	son_fpt_frac,d0
	cmp.w	#10000,d0
	blo.s	.r
	sub.w	#10000,d0
	addq.w	#1,d3
.r:	move.w	d0,son_acc
	move.w	son_align,d1			; mixeur prepare : des trames par 4 (dette de trames : 124 ou 128 par tick) ;
	beq.s	.r4				;  mi-frequence : par 2
	add.w	son_dette,d3
	move.w	d3,d0
	and.w	d1,d0
	move.w	d0,son_dette
	sub.w	d0,d3
.r4:	move.l	son_ecrit,d1
	move.l	d1,mx_debut
	move.l	d3,mx_n
	add.l	d3,d1
	and.l	#ANNEAU-1,d1
	move.l	d1,son_ecrit
	btst	#1,_son_essai+1
	bne.s	.n
	add.l	d3,_son_cycles			; (essai : trames produites)
	addq.l	#1,mx_appels
	bsr	son_mixer_n
	tst.l	son_cap				; (essai : trames produites recopiees, SONTEST -DCAPTURE)
	beq.s	.n
	bsr	son_capturer
.n:	subq.w	#1,son_nticks
	bra	.t
.f:	rts

; (essai) capture : tampon = nombre de ticks.l, octets libres.l, puis 2000 tailles de tick.w, puis les trames
son_capturer:
	move.l	son_cap,a0
	move.l	(a0),d0
	cmp.l	#2000,d0
	bhs.s	.stop
	move.l	mx_n,d1
	add.l	d1,d1
	cmp.l	4(a0),d1
	bhi.s	.stop
	sub.l	d1,4(a0)
	addq.l	#1,(a0)
	add.l	d0,d0
	move.w	mx_n+2,8(a0,d0.l)
	lea	8+4000(a0),a1
	add.l	son_cap_pos,a1
	add.l	d1,son_cap_pos
	move.l	son_anneau,a2
	move.l	mx_debut,d0
	add.l	d0,d0
	move.l	mx_n,d2
	subq.w	#1,d2
.c:	move.w	(a2,d0.l),(a1)+
	addq.l	#2,d0
	and.l	#(2*ANNEAU)-1,d0
	dbra	d2,.c
	rts
.stop:	clr.l	son_cap
	rts

; -> d0.l = trame lue par le DMA, d2.l = avance (ecriture - lecture) ; en retard (la lecture a depasse l'ecriture) :
; l'ecriture repart de la lecture
son_position:
.lit:	moveq	#0,d0				; compteur du DMA lu en 3 octets : relu jusqu'a deux valeurs egales (sinon un
	move.b	$ffff8909.w,d0			;  octet change entre deux lectures : fausse position, faux retard, l'ecriture
	lsl.l	#8,d0				;  repartait de la lecture : un saut dans le son)
	move.b	$ffff890b.w,d0
	lsl.l	#8,d0
	move.b	$ffff890d.w,d0
	moveq	#0,d1
	move.b	$ffff8909.w,d1
	lsl.l	#8,d1
	move.b	$ffff890b.w,d1
	lsl.l	#8,d1
	move.b	$ffff890d.w,d1
	cmp.l	d0,d1
	bne.s	.lit
	sub.l	son_anneau,d0
	lsr.l	#1,d0
	and.l	#ANNEAU-1,d0
	move.l	son_ecrit,d2
	sub.l	d0,d2
	and.l	#ANNEAU-1,d2
	cmp.l	#ANNEAU/2,d2
	bls.s	.ok
	move.w	son_align,d1			; (mixeur prepare : trames par 4 ; mi-frequence : par 2)
	not.w	d1
	and.w	d1,d0
	move.l	d0,son_ecrit
	moveq	#0,d2
	addq.l	#1,_son_retards			; (mesure : la lecture a rattrape l'ecriture)
.ok:	rts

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
	move.l	_son_cap_arme,d1		; (essai : la capture commence avec le morceau)
	beq.s	.ca
	move.l	d1,son_cap
	clr.l	_son_cap_arme
.ca:	clr.w	son_fini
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
ITERD		=	32		; mi-frequence (deux trames par iteration)
ITER1D		=	20
ITER0D		=	8
FIN_DEPD	=	(4*ITER_MAX)+4

; mx_n trames a partir de mx_debut (son_produire)
son_mixer_n:
	moveq	#0,d0				; gauche : voix 0 et 3
	moveq	#3,d1
	moveq	#0,d2
	bsr	cote_mix
	moveq	#1,d0				; droite : voix 1 et 2
	moveq	#2,d1
	moveq	#1,d2
	bra	cote_mix

; d0 = voix A, d1 = voix B, d2 = octet du cote (0 gauche, 1 droite)
cote_mix:
	move.w	d2,mx_cote
	tst.l	son_prep_tab			; mixeur prepare : les deux voix y sont (ou muettes) : son chemin seul
	beq.s	.orig
	movem.w	d0-d1,-(sp)
	lea	pr_a,a0
	bsr	prep_classer
	move.w	2(sp),d0
	lea	pr_b,a0
	bsr	prep_classer
	movem.w	(sp)+,d0-d1
	cmp.w	#PR_ORIG,pr_a+PR_T
	beq.s	.mixte
	cmp.w	#PR_ORIG,pr_b+PR_T
	beq.s	.mixte
	moveq	#0,d7				; (ecrire)
	bra	pm_cote
.mixte:	move.w	mx_cote,d2
	bsr.s	.orig				; mixeur d'origine (la voix preparee y est muette), puis la voix preparee
	cmp.w	#PR_ORIG,pr_a+PR_T		;  ajoutee par dessus
	bne.s	.mb
	clr.w	pr_a+PR_T
.mb:	cmp.w	#PR_ORIG,pr_b+PR_T
	bne.s	.ma
	clr.w	pr_b+PR_T
.ma:	moveq	#1,d7				; (ajouter)
	bra	pm_cote
.orig:	lea	etat_a,a0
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
	move.l	mx_n,d1
	tst.w	son_dm				; mi-frequence : des iterations de deux trames
	beq.s	.o1
	lsr.l	#1,d6
	lsr.l	#1,d1
.o1:	move.l	d6,mx_reste_anneau
	move.l	d1,mx_reste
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
	tst.w	son_dm
	bne	cote_une2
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
	tst.w	son_dm
	bne	cote_zero2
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
	tst.w	son_dm
	bne	cote_deux2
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
	move.l	#ANNEAU,d6
	tst.w	son_dm
	beq.s	.ra
	lsr.l	#1,d6
.ra:	move.l	d6,mx_reste_anneau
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

; Mi-frequence (_son_demi, version 1 Mo) : une iteration = deux trames (meme octet ecrit deux fois, pas double) ;
; d6 = iterations ; a1 recule de 4 x (ITER_MAX - n + 1) (ecritures en k(a1) et k+2(a1), k = 4, 8...)
cote_une2:
	move.l	a0,mx_seule
	move.l	ET_BASE(a0),a2
	move.l	ET_POS(a0),d2
	move.l	ET_PAS(a0),d4
	move.l	ET_VOL(a0),a4
	moveq	#0,d7
	move.w	d6,d1
	mulu	#ITER1D,d1
	lea	boucle1d_fin,a0
	bra.s	cote_saut2
cote_zero2:
	move.w	d6,d1
	mulu	#ITER0D,d1
	lea	boucle0d_fin,a0
	bra.s	cote_saut2
cote_deux2:
	lea	etat_a,a0
	move.l	ET_BASE(a0),a2
	move.l	ET_POS(a0),d2
	move.l	ET_PAS(a0),d4
	move.l	ET_VOL(a0),a4
	lea	etat_b,a0
	move.l	ET_BASE(a0),a3
	move.l	ET_POS(a0),d3
	move.l	ET_PAS(a0),d5
	move.l	ET_VOL(a0),a5
	moveq	#0,d7
	move.w	d6,d1
	mulu	#ITERD,d1
	lea	boucled_fin,a0
cote_saut2:
	move.w	#ITER_MAX+1,d0
	sub.w	d6,d0
	add.w	d0,d0
	add.w	d0,d0
	sub.w	d0,a1
	moveq	#0,d0
	sub.l	d1,a0
	jmp	(a0)

boucled_debut:
k	set	4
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
	move.b	d1,k+2(a1)
k	set	k+4
	.endr
boucled_fin:
	lea	FIN_DEPD(a1),a1
	bra	cote_retour

k	set	4
	.rept	ITER_MAX
	move.b	0(a2,d2.w),d0
	move.b	0(a4,d0.w),d1
	move.b	d1,k(a1)
	move.b	d1,k+2(a1)
	add.l	d4,d2
	addx.w	d7,d2
k	set	k+4
	.endr
boucle1d_fin:
	lea	FIN_DEPD(a1),a1
	move.l	mx_seule,a0
	move.l	d2,ET_POS(a0)
	bsr	voix_avance
	bra	cote_suite

k	set	4
	.rept	ITER_MAX
	clr.b	k(a1)
	clr.b	k+2(a1)
k	set	k+4
	.endr
boucle0d_fin:
	lea	FIN_DEPD(a1),a1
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
	tst.l	VX_PK(a2)			; note du mixeur prepare : muette ici
	bne.s	.muette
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

; --------------------------------------------------------------
; Mixeur prepare (docs/son-ste.md) : chaque note de SONPREP.BIN a ses echantillons deja reechantillonnes a 6258 Hz
; pour sa hauteur de base (le vibrato retire), en octets non signes. Volume en puissance de 2 : decalage d (64 -> 1,
; 32 -> 2... : la table d'origine / 2 arrondie) ; 4 trames par mot long : lsr.l d, masque ($ff >> d) par octet,
; somme des deux voix d'un cote et constante (128 - biais) : pas de retenue d'un octet a l'autre (tout reste sous
; 256), eor $80 : octets signes ; movep.l : les 4 trames d'un cote (un octet sur deux de l'anneau).
; Trames par 4 (son_produire) : notes et anneau alignes.
; --------------------------------------------------------------
PR_T		=	0		; type : 0 muette, 1 jouee, 2 mixeur d'origine, 3 avance seule (volume 0)
PR_VOIX		=	2		; son_voix
PR_D		=	6		; decalage
PR_REG		=	8		; registres de la voix (fausse Paula)
PR_TAILLE	=	12
PR_JOUE		=	1
PR_ORIG		=	2
PR_AVANCE	=	3
ITERP_MAX	=	64		; groupes de 4 trames au plus par morceau
FINP_DEP	=	(8*ITERP_MAX)+8

; void son_prep(u8 *fichier) : apres son_init (adresses des donnees rendues absolues une fois)
_son_prep:
	move.l	4(sp),a0
	cmp.l	#'SPR1',(a0)
	bne.s	.f
	tst.w	SP_CONV(a0)
	bne.s	.ok
	move.w	#1,SP_CONV(a0)
	bsr	prep_tables
	move.l	pv_var,a1
	move.w	SP_NV(a0),d0
	subq.w	#1,d0
.c:	move.l	a0,d1
	add.l	d1,VA_DON(a1)
	lea	VA_TAILLE(a1),a1
	dbra	d0,.c
.ok:	bsr	prep_tables
	tas	son_occupe			; (son en marche : la VBL ne produit pas pendant ce temps)
	clr.w	son_dette
	and.l	#~3,son_ecrit
	move.w	#3,son_align
	move.l	a0,son_prep_tab
	clr.b	son_occupe
.f:	rts

; void son_prep_arret() : le mixeur d'origine seul (le fichier va etre ecrase : ecran de titre) ; les notes preparees en
; cours sont coupees (le mixeur d'origine n'a pas leur debut)
_son_prep_arret:
	tas	son_occupe
	clr.l	son_prep_tab
	move.w	son_dm,son_align		; (mi-frequence : par 2 ; la dette de trames est deja paire)
	lea	son_voix,a0
	moveq	#SON_NV-1,d0
.av:	tst.l	VX_PK(a0)
	beq.s	.as
	clr.l	VX_PK(a0)
	clr.w	VX_ACT(a0)
.as:	lea	VX_TAILLE(a0),a0
	dbra	d0,.av
	clr.b	son_occupe
	rts

; a0 = fichier -> pv_per, pv_var
prep_tables:
	moveq	#0,d0
	move.w	SP_NK(a0),d0
	mulu	#CL_TAILLE,d0
	lea	SP_CLES(a0,d0.l),a1
	move.l	a1,pv_per
	moveq	#0,d0
	move.w	SP_NP(a0),d0
	add.l	d0,d0
	add.l	d0,a1
	move.l	a1,pv_var
	rts

; d0 = voix, a0 = pr : type de la voix pour ce morceau, variante et volume (une nouvelle note : sa cle)
; (registres detruits : d0-d5, a2-a4 ; cote_mix les reprend)
prep_classer:
	move.w	d0,d2
	add.w	d2,d2
	add.w	d2,d2
	lea	voix_adr(pc),a2
	move.l	(a2,d2.w),a2
	move.l	a2,PR_VOIX(a0)
	lea	_son_paula+$a0,a3
	add.w	d2,d2
	add.w	d2,d2
	add.w	d2,a3
	move.l	a3,PR_REG(a0)
	clr.w	PR_T(a0)
	btst	d0,_son_masque+1
	beq	.f
	tst.w	VX_ACT(a2)
	beq	.f
	tst.w	VX_DEP(a2)
	beq.s	.suite
	; nouvelle note : sa cle (debut et longueur pris au DMACON ; la boucle est verifiee a la fin de l'attaque)
	clr.l	VX_PK(a2)
	move.l	son_prep_tab,a4
	move.w	SP_NK(a4),d3
	lea	SP_CLES(a4),a4
	move.l	VX_DEB(a2),d4
	sub.l	son_base,d4
	move.l	VX_LONG(a2),d5
	lsr.l	#1,d5
	subq.w	#1,d3
.k:	cmp.l	CL_DEB(a4),d4
	bne.s	.ks
	cmp.w	CL_LDEB(a4),d5
	beq.s	.kt
.ks:	lea	CL_TAILLE(a4),a4
	dbra	d3,.k
	bra.s	.orig				; (pas preparee : mixeur d'origine, VX_DEP pour lui)
.kt:	clr.w	VX_DEP(a2)
	move.l	a4,VX_PK(a2)
	clr.l	VX_PV(a2)
	clr.l	VX_PP(a2)
	clr.w	VX_PPER(a2)
	clr.w	VX_PFIN(a2)
	addq.l	#1,_son_prep_notes
.suite:	tst.l	VX_PK(a2)
	bne.s	.prep
.orig:	move.w	#PR_ORIG,PR_T(a0)
	bra	.f
.prep:	tst.w	VX_PFIN(a2)
	bne	.f
	moveq	#0,d3				; volume -> decalage (a3 : registres de la voix)
	move.w	8(a3),d3
	cmp.w	#64,d3
	bls.s	.v1
	moveq	#64,d3
.v1:	lea	vol_dec(pc),a4
	move.b	(a4,d3.w),d3
	move.w	d3,PR_D(a0)
	moveq	#0,d3				; periode : nouvelle variante si elle change
	move.w	6(a3),d3
	cmp.w	#SON_PER_MIN,d3
	bhs.s	.p1
	move.w	#SON_PER_MIN,d3
.p1:	cmp.w	VX_PPER(a2),d3
	beq.s	.type
	move.w	d3,VX_PPER(a2)
	move.l	VX_PK(a2),a4			; table directe de la cle : periode bornee a pmin..pmax
	move.w	d3,d2
	sub.w	CL_PMIN(a4),d2
	bpl.s	.pp
	moveq	#0,d2
.pp:	cmp.w	CL_PN(a4),d2
	blo.s	.pa
	move.w	CL_PN(a4),d2
	subq.w	#1,d2
.pa:	add.w	CL_P1(a4),d2
	add.w	d2,d2
	move.l	pv_per,a4
	moveq	#0,d0
	move.w	(a4,d2.w),d0
	mulu	#VA_TAILLE,d0
	move.l	pv_var,a4
	add.l	d0,a4
	move.l	VX_PV(a2),d2
	move.l	a4,VX_PV(a2)
	tst.l	d2
	beq.s	.type				; (premiere variante de la note)
	cmp.l	a4,d2
	beq.s	.type
	move.l	d2,a3				; autre hauteur de base : position x base nouvelle / ancienne
	move.l	VX_PP(a2),d2
	mulu	VA_BASE(a4),d2
	divu	VA_BASE(a3),d2
	bvs.s	.pd
	and.l	#$fffc,d2
	cmp.l	VA_N(a4),d2
	blo.s	.pn
.pd:	move.l	VA_N(a4),d2
	subq.l	#4,d2
.pn:	move.l	d2,VX_PP(a2)
.type:	move.w	#PR_JOUE,PR_T(a0)
	tst.w	PR_D(a0)
	bne.s	.f
	move.w	#PR_AVANCE,PR_T(a0)
.f:	rts

voix_adr:	dc.l	son_voix,son_voix+VX_TAILLE,son_voix+(2*VX_TAILLE),son_voix+(3*VX_TAILLE)

; volume 0-64 -> decalage (1 + log2(64 / volume) arrondi ; 0 : muet)
vol_dec:	dc.b	0,7,6,5,5,5,4,4,4,4,4,4,3,3,3,3,3,3,3,3,3,3,3,2,2,2,2,2,2,2,2,2
		dc.b	2,2,2,2,2,2,2,2,2,2,2,2,2,2,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1
		dc.b	1
		.even
masques:	dc.l	$ffffffff,$7f7f7f7f,$3f3f3f3f,$1f1f1f1f,$0f0f0f0f,$07070707,$03030303,$01010101

; d7 = 0 : ecrire les trames du cote ; 1 : ajouter la voix preparee jouee a ce que le mixeur d'origine a ecrit
pm_cote:
	move.w	d7,pm_mode
	move.l	mx_debut,d0
	move.l	son_anneau,a1
	add.l	d0,a1
	add.l	d0,a1
	add.w	mx_cote,a1
	move.l	#ANNEAU,d6
	sub.l	d0,d6
	move.l	d6,mx_reste_anneau
	move.l	mx_n,mx_reste
pm_morceau:
	move.l	mx_reste,d6
	beq	pm_fini
	cmp.l	mx_reste_anneau,d6
	bls.s	.m1
	move.l	mx_reste_anneau,d6
.m1:	cmp.l	#4*ITERP_MAX,d6
	bls.s	.m2
	move.l	#4*ITERP_MAX,d6
.m2:	lea	pr_a,a0
	bsr	pm_dispo
	lea	pr_b,a0
	bsr	pm_dispo
	move.l	d6,mx_morceau
	addq.l	#1,mx_morceaux
	lsr.w	#2,d6				; groupes de 4 trames
	move.w	#ITERP_MAX+1,d0			; a1 recule de 8 x (ITERP_MAX - g + 1) (ecritures en k(a1), k = 8, 16...)
	sub.w	d6,d0
	lsl.w	#3,d0
	sub.w	d0,a1
	move.l	#$80808080,d5
	btst	#2,_son_essai+1			; (essai : 4 = sans les boucles du mixeur prepare)
	bne	pm_sans
	tst.w	pm_mode
	bne	pm_ajout
	cmp.w	#PR_JOUE,pr_a+PR_T
	bne.s	.a0
	cmp.w	#PR_JOUE,pr_b+PR_T
	beq.s	pm_deux
	lea	pr_a,a0
	bra	pm_une
.a0:	cmp.w	#PR_JOUE,pr_b+PR_T
	bne.s	pm_zero
	lea	pr_b,a0
	bra	pm_une
pm_zero:
	move.w	d6,d1
	lsl.w	#2,d1				; (4 octets par iteration)
	moveq	#0,d0
	lea	bouclep0_fin,a0
	sub.w	d1,a0
	jmp	(a0)
pm_deux:
	lea	pr_a,a0
	bsr	pm_voix				; a2, d6 = decalage, d2 = masque, d4 = biais
	move.l	a2,a3
	move.w	d6,d7
	move.l	d2,d3
	move.l	d4,d1
	lea	pr_b,a0
	bsr	pm_voix
	exg	a2,a3
	exg	d6,d7
	exg	d2,d3
	add.l	d1,d4				; 128 - biais A - biais B, par octet
	neg.l	d4
	add.l	#$80808080,d4
	move.w	mx_morceau+2,d1		; g x 22 = (g x 11) x 2 = ((g x 8 + g x 2 + g)) x 2
	lsr.w	#2,d1
	move.w	d1,d0
	lsl.w	#3,d1
	add.w	d0,d1
	add.w	d0,d1
	add.w	d0,d1
	add.w	d1,d1
	lea	bouclep2_fin,a0
	sub.w	d1,a0
	jmp	(a0)
pm_une:
	bsr	pm_voix
	neg.l	d4
	add.l	#$80808080,d4
	move.w	mx_morceau+2,d1		; g x 14 = (g x 8 - g) x 2
	lsr.w	#2,d1
	move.w	d1,d0
	lsl.w	#3,d1
	sub.w	d0,d1
	add.w	d1,d1
	lea	bouclep1_fin,a0
	sub.w	d1,a0
	jmp	(a0)
pm_sans:
	lea	FINP_DEP(a1),a1
	bra	pm_retour
pm_ajout:
	cmp.w	#PR_JOUE,pr_a+PR_T
	bne.s	.pb
	lea	pr_a,a0
	bra.s	.j
.pb:	cmp.w	#PR_JOUE,pr_b+PR_T
	beq.s	.jb
	lea	FINP_DEP(a1),a1			; rien a ajouter : a1 avance
	bra	pm_retour
.jb:	lea	pr_b,a0
.j:	bsr	pm_voix
	move.w	mx_morceau+2,d1		; g x 22
	lsr.w	#2,d1
	move.w	d1,d0
	lsl.w	#3,d1
	add.w	d0,d1
	add.w	d0,d1
	add.w	d0,d1
	add.w	d1,d1
	lea	bouclepa_fin,a0
	sub.w	d1,a0
	jmp	(a0)

; a0 = pr (jouee) -> a2 = donnees a la position, d6 = decalage, d2 = masque, d4 = biais (128 >> d par octet)
pm_voix:
	move.l	PR_VOIX(a0),a2
	move.l	VX_PV(a2),a4
	move.l	VX_PP(a2),d0
	move.l	VA_DON(a4),a2
	add.l	d0,a2
	move.w	PR_D(a0),d6
	move.w	d6,d0
	add.w	d0,d0
	add.w	d0,d0
	lea	masques(pc),a4
	move.l	(a4,d0.w),d2
	move.l	#$80808080,d4
	lsr.l	d6,d4
	and.l	d2,d4
	rts

; a0 = pr : d6 = trames du morceau, au plus jusqu'a la fin des donnees de la voix (jouee ou avancee)
pm_dispo:
	cmp.w	#PR_JOUE,PR_T(a0)
	beq.s	.v
	cmp.w	#PR_AVANCE,PR_T(a0)
	bne.s	.f
.v:	move.l	PR_VOIX(a0),a2
	move.l	VX_PV(a2),a4
	move.l	VA_N(a4),d0
	moveq	#0,d1				; avant la fin de l'attaque : jusqu'a elle (la boucle y est verifiee)
	move.w	VA_ATT(a4),d1
	cmp.l	VX_PP(a2),d1
	bls.s	.n
	move.l	d1,d0
.n:	sub.l	VX_PP(a2),d0
	cmp.l	d0,d6
	bls.s	.f
	move.l	d0,d6
.f:	rts

; a0 = pr : position + mx_morceau ; fin des donnees : retour en arriere, ou la note s'arrete
pm_avance:
	cmp.w	#PR_JOUE,PR_T(a0)
	beq.s	.v
	cmp.w	#PR_AVANCE,PR_T(a0)
	bne.s	.f
.v:	move.l	PR_VOIX(a0),a2
	move.l	VX_PV(a2),a4
	move.l	VX_PP(a2),d0
	moveq	#0,d1
	move.w	VA_ATT(a4),d1
	cmp.l	d0,d1
	bls.s	.ap				; (attaque deja passee)
	add.l	mx_morceau,d0
	cmp.l	d0,d1
	bne.s	.bp				; (pas encore a la fin de l'attaque)
	move.l	PR_REG(a0),a3			; fin de l'attaque : les registres (la boucle que Paula prendrait) doivent etre
	move.l	(a3),d1				;  la boucle preparee de la cle, sinon la note s'arrete
	sub.l	son_base,d1
	move.l	VX_PK(a2),a3
	cmp.l	CL_BOU(a3),d1
	bne.s	.fin
	move.l	PR_REG(a0),a3
	move.w	4(a3),d1
	move.l	VX_PK(a2),a3
	cmp.w	CL_LBOU(a3),d1
	bne.s	.fin
	bra.s	.bp
.ap:	add.l	mx_morceau,d0
.bp:	cmp.l	VA_N(a4),d0
	blo.s	.st
	move.l	VA_RET(a4),d1
	beq.s	.fin
	sub.l	d1,d0
.st:	move.l	d0,VX_PP(a2)
	rts
.fin:	move.w	#1,VX_PFIN(a2)
	clr.w	PR_T(a0)
.f:	rts

pm_retour:
	lea	pr_a,a0
	bsr	pm_avance
	lea	pr_b,a0
	bsr	pm_avance
	move.l	mx_morceau,d6
	sub.l	d6,mx_reste
	sub.l	d6,mx_reste_anneau
	bne	pm_morceau
	move.l	son_anneau,a1			; fin de l'anneau : la suite au debut
	add.w	mx_cote,a1
	move.l	#ANNEAU,mx_reste_anneau
	bra	pm_morceau
pm_fini:
	rts

; deux voix : d2/d3 masques, d6/d7 decalages, d4 constante, d5 $80808080
k	set	8
	.rept	ITERP_MAX
	move.l	(a2)+,d0
	lsr.l	d6,d0
	and.l	d2,d0
	move.l	(a3)+,d1
	lsr.l	d7,d1
	and.l	d3,d1
	add.l	d1,d0
	add.l	d4,d0
	eor.l	d5,d0
	movep.l	d0,k(a1)
k	set	k+8
	.endr
bouclep2_fin:
	lea	FINP_DEP(a1),a1
	bra	pm_retour

; une voix
k	set	8
	.rept	ITERP_MAX
	move.l	(a2)+,d0
	lsr.l	d6,d0
	and.l	d2,d0
	add.l	d4,d0
	eor.l	d5,d0
	movep.l	d0,k(a1)
k	set	k+8
	.endr
bouclep1_fin:
	lea	FINP_DEP(a1),a1
	bra	pm_retour

; aucune voix
k	set	8
	.rept	ITERP_MAX
	movep.l	d0,k(a1)
k	set	k+8
	.endr
bouclep0_fin:
	lea	FINP_DEP(a1),a1
	bra	pm_retour

; ajout d'une voix a ce qu'a ecrit le mixeur d'origine (une voix, signee, |v| <= 64) : v + 128 - biais >= 0,
; + la voix (< 2 x biais) : < 256
k	set	8
	.rept	ITERP_MAX
	movep.l	k(a1),d0
	eor.l	d5,d0
	sub.l	d4,d0
	move.l	(a2)+,d1
	lsr.l	d6,d1
	and.l	d2,d1
	add.l	d1,d0
	eor.l	d5,d0
	movep.l	d0,k(a1)
k	set	k+8
	.endr
bouclepa_fin:
	lea	FINP_DEP(a1),a1
	bra	pm_retour

	.data
_son_masque:	dc.w	$f			; voix mixees (essai : une seule, SONTEST -DSOLO=n)
	.if	^^defined VOL_DEMI		; (version 1 Mo : mi-frequence, choix du proprietaire, 2026-12-17)
_son_demi:	dc.w	1			; 1 : mixage a mi-frequence (un calcul pour deux trames), pris par son_init
	.else
_son_demi:	dc.w	0
	.endif
_son_essai:	dc.w	0			; essai : 1 sans le lecteur, 2 sans le mixage

	.bss
son_base:	ds.l	1			; image du lecteur
son_anneau:	ds.l	1			; anneau DMA
son_vol:	ds.l	1			; tables de volume
son_k:		ds.l	1
son_dm:		ds.w	1			; mixage a mi-frequence (pris de _son_demi par son_init)
son_align:	ds.w	1			; trames par 2 (mi-frequence) ou 4 (mixeur prepare) : masque 1 ou 3
son_ecrit:	ds.l	1			; prochaine trame a ecrire dans l'anneau
_son_cycles:	ds.l	1
_son_retards:	ds.l	1			; (mesure : retards de l'ecriture, repartie de la lecture)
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
son_prep_tab:	ds.l	1			; SONPREP.BIN (0 : mixeur d'origine seul)
pv_per:		ds.l	1			; ses periodes, ses variantes
pv_var:		ds.l	1
_son_prep_notes: ds.l	1
son_cap:	ds.l	1			; (essai : capture en cours)
_son_cap_arme:	ds.l	1			; (essai : tampon de capture, pris au prochain morceau)
son_cap_pos:	ds.l	1			; (mesure : notes jouees par le mixeur prepare)
pr_a:		ds.b	PR_TAILLE
pr_b:		ds.b	PR_TAILLE
pm_mode:	ds.w	1
son_dette:	ds.w	1			; trames dues (mixeur prepare : trames par 4)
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
son_avance_max:	ds.w	1
son_fpt:	ds.w	1
son_fpt_frac:	ds.w	1
son_acc:	ds.w	1
son_cible:	ds.w	1
son_nticks:	ds.w	1
son_occupe:	ds.w	1			; (tas : octet de poids fort)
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
