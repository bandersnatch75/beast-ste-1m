*=======================================================*
*	Composition des souterrains (prototype : voir src/souter.cpp et docs/souterrains-ste.md)
*
*	Ruban en 2D : lignes de 21 groupes (168 octets) qui se suivent, la ligne y du monde a la
*	position y mod R d'un anneau de R = 9 rangees de tuiles (225 lignes : une rangee n'est jamais
*	coupee par la fin de l'anneau) ; le groupe w de la ligne a ruban + 168 (y mod R) + 8 w.
*	Fond : [version 16][ligne][groupe 40] (320 octets entre deux lignes).
*	Tuiles compilees (tools-py/make_souter.py, tuile_code) : une routine par tuile, entree a chaque
*	ligne ; vide = copie du fond, melange = (fond & masque) | tuile, plein ou fige = rien (deja dans
*	le ruban : souter_pleins les ecrit quand ils entrent dans la fenetre). Segment = lignes [a, b)
*	d'une rangee de tuiles (lignes en mode A ; celles du mode B montrent le fond, rien a composer) :
*	plan = entree de la ligne a de chacune des 11 tuiles, puis _souter_fin_segment ; si b < 25, un
*	bra.w vers la sortie est ecrit au debut de la ligne b de chaque routine (code automodifie : pas de
*	cache sur le 68000), puis le code est remis (dans l'ordre inverse : une routine peut servir a
*	plusieurs tuiles du segment).
*	Registres des routines : a0 fond, a1 ruban (ligne a de la tuile), a3 / a4 leurs valeurs a
*	l'entree, a2 plan, a5, d0.
*-------------------------------------------------------*

	.globl	_souter_composer
	.globl	_liste_delai
	.globl	_liste_tours
	.globl	_souter_fin_segment

ARGS	=	4+44

; structure passee par souter.cpp (so_compo_t) : w nombre de segments, w (libre), puis par segment (SG_T octets) :
SG_FOND		=	0	; l : fond (ligne a, premier groupe)
SG_RUBAN	=	4	; l : ruban (idem)
SG_PLAN		=	8	; l : plan
SG_NP		=	12	; w : bra.w a ecrire (0 ou 11)
SG_PATCH	=	14	; [11] : l adresse, w deplacement du bra.w
SG_T		=	14+(11*6)

; void souter_composer(const so_compo_t *cfg)
_souter_composer:
	movem.l	d2-d7/a2-a6,-(sp)
	move.l	ARGS(sp),a6
	move.w	(a6),d5
	subq.w	#1,d5
	bmi.s	sc_fin
	addq.l	#4,a6
sc_segment:
	move.w	SG_NP(a6),d6			; bra.w de fin de segment : sauvegarde du code (pile), ecriture
	beq.s	.go
	subq.w	#1,d6
	lea	SG_PATCH(a6),a0
.pa:	move.l	(a0)+,a1
	move.l	(a1),-(sp)
	move.w	#$6000,(a1)
	move.w	(a0)+,2(a1)
	dbra	d6,.pa
.go:	move.l	SG_FOND(a6),a0
	move.l	SG_RUBAN(a6),a1
	move.l	SG_PLAN(a6),a2
	move.l	a0,a3
	move.l	a1,a4
	move.l	(a2)+,a5
	jmp	(a5)

_souter_fin_segment:
	move.w	SG_NP(a6),d6			; code remis, dans l'ordre inverse
	beq.s	.sa
	move.w	d6,d0
	mulu	#6,d0
	lea	SG_PATCH(a6,d0.w),a0
	subq.w	#1,d6
.r:	subq.l	#6,a0
	move.l	(a0),a1
	move.l	(sp)+,(a1)
	dbra	d6,.r
.sa:	lea	SG_T(a6),a6
	dbra	d5,sc_segment
sc_fin:
	movem.l	(sp)+,d2-d7/a2-a6
	rts

; --------------------------------------------------------------
; void souter_pleins(const so_pleins_t *p) : groupes pleins et figes d'une colonne de groupes (lignes [ya, ya + n)
; du monde) ecrits dans le ruban ; fige : (fond & masque) | tuile, avec le fond de cette image. Structure (souter.cpp) :
SP_DST		=	0	; u8* : ruban, ligne ya, groupe w
SP_FIN		=	4	; u8* : ruban + 168 R + 8 w (atteinte : retour au debut de l'anneau)
SP_ANNEAU	=	8	; l : 168 R
SP_COL		=	12	; u8* : carte, colonne de tuiles de w, rangee de ya
SP_TTYPES	=	16	; u8* : types + groupe (w & 1)
SP_TDATA	=	20	; u8* : donnees (16 octets : masque.l, plans 0-1.l, 2-3.l) + 16 (w & 1)
SP_FOND		=	24	; u8* : fond de la ligne ya, groupe w
SP_LY		=	28	; w : ligne de ya dans sa tuile
SP_N		=	30	; w : lignes
SP_PAS		=	32	; w : pas du fond (souter_tous : 320 ; 0 : une ligne relue, le fond noir de la version 1 Mo)
SP_RANG		=	34	; u16* : (souter_tous12) rang de chaque tuile
; --------------------------------------------------------------
	.globl	_souter_pleins
_souter_pleins:
	movem.l	d2-d7/a2-a6,-(sp)
	move.l	ARGS(sp),a6
	move.l	SP_DST(a6),a0
	move.l	SP_FIN(a6),a4
	move.l	SP_ANNEAU(a6),d4
	move.l	SP_COL(a6),a1
	move.l	SP_FOND(a6),a2
	move.w	SP_LY(a6),d1
	move.w	SP_N(a6),d3
	beq	sp_fin
	move.l	SP_TDATA(a6),d6
	move.l	SP_TTYPES(a6),d5
sp_tuile:
	moveq	#0,d0
	move.b	(a1)+,d0			; tuile
	mulu	#50,d0				; (t * 25 + ly) * 2
	move.w	d1,d2
	add.w	d2,d2
	add.w	d2,d0
	move.l	d5,a5
	add.l	d0,a5				; a5 = type
	lsl.l	#4,d0
	move.l	d6,a3
	add.l	d0,a3				; a3 = masque, plans
	moveq	#25,d7				; lignes dans cette tuile : min(25 - ly, n)
	sub.w	d1,d7
	cmp.w	d3,d7
	bls.s	.m
	move.w	d3,d7
.m:	sub.w	d7,d3
	subq.w	#1,d7
.ligne:	move.b	(a5),d0
	cmp.b	#2,d0
	bne.s	.fige
	move.l	4(a3),(a0)			; plein
	move.l	8(a3),4(a0)
	bra.s	.pas
.fige:	cmp.b	#3,d0
	bne.s	.pas
	move.l	(a3),d2				; fige : (fond & masque) | tuile
	move.l	(a2),d0
	and.l	d2,d0
	or.l	4(a3),d0
	move.l	d0,(a0)
	move.l	4(a2),d0
	and.l	d2,d0
	or.l	8(a3),d0
	move.l	d0,4(a0)
.pas:	addq.l	#2,a5
	lea	32(a3),a3
	lea	320(a2),a2
	lea	168(a0),a0
	cmp.l	a4,a0
	blo.s	.dans
	sub.l	d4,a0
.dans:	dbra	d7,.ligne
	moveq	#0,d1
	tst.w	d3
	bne	sp_tuile
sp_fin:
	movem.l	(sp)+,d2-d7/a2-a6
	rts

; --------------------------------------------------------------
; void souter_tous(const so_pleins_t *p) : comme souter_pleins, mais tous les groupes (vides : le fond ; melanges et
; figes : fond masque + tuile ; pleins) : fond colle au decor (souter.cpp, FOND_COLLE), chaque groupe est compose une
; seule fois, quand il entre dans la fenetre du tampon
; --------------------------------------------------------------
	.globl	_souter_tous
_souter_tous:
	movem.l	d2-d7/a2-a6,-(sp)
	move.l	ARGS(sp),a6
	move.l	SP_DST(a6),a0
	move.l	SP_FIN(a6),a4
	move.l	SP_ANNEAU(a6),d4
	move.l	SP_COL(a6),a1
	move.l	SP_FOND(a6),a2
	move.w	SP_LY(a6),d1
	move.w	SP_N(a6),d3
	beq	st_fin
	move.l	SP_TDATA(a6),d6
	move.l	SP_TTYPES(a6),d5
st_tuile:
	moveq	#0,d0
	move.b	(a1)+,d0			; tuile
	mulu	#50,d0				; (t * 25 + ly) * 2
	move.w	d1,d2
	add.w	d2,d2
	add.w	d2,d0
	move.l	d5,a5
	add.l	d0,a5				; a5 = type
	lsl.l	#4,d0
	move.l	d6,a3
	add.l	d0,a3				; a3 = masque, plans
	moveq	#25,d7				; lignes dans cette tuile : min(25 - ly, n)
	sub.w	d1,d7
	cmp.w	d3,d7
	bls.s	.m
	move.w	d3,d7
.m:	sub.w	d7,d3
	subq.w	#1,d7
.ligne:	move.b	(a5),d0
	cmp.b	#2,d0
	bne.s	.fige
	move.l	4(a3),(a0)			; plein
	move.l	8(a3),4(a0)
	bra.s	.pas
.fige:	tst.b	d0
	bne.s	.mel
	move.l	(a2),(a0)			; vide : le fond
	move.l	4(a2),4(a0)
	bra.s	.pas
.mel:	move.l	(a3),d2				; melange, fige : (fond & masque) | tuile
	move.l	(a2),d0
	and.l	d2,d0
	or.l	4(a3),d0
	move.l	d0,(a0)
	move.l	4(a2),d0
	and.l	d2,d0
	or.l	8(a3),d0
	move.l	d0,4(a0)
.pas:	addq.l	#2,a5
	lea	32(a3),a3
	add.w	SP_PAS(a6),a2
	lea	168(a0),a0
	cmp.l	a4,a0
	blo.s	.dans
	sub.l	d4,a0
.dans:	dbra	d7,.ligne
	moveq	#0,d1
	tst.w	d3
	bne	st_tuile
st_fin:
	movem.l	(sp)+,d2-d7/a2-a6
	rts

; --------------------------------------------------------------
; void souter_tous12(const so_pleins_t *p) : (version 1 Mo, compacte.py souter1m) comme souter_tous, les lignes des
; tuiles en 12 octets par groupe (sans le remplissage), par rang (SP_RANG : table de mots, tuile -> rang)
; --------------------------------------------------------------
	.globl	_souter_tous12
_souter_tous12:
	movem.l	d2-d7/a2-a6,-(sp)
	move.l	ARGS(sp),a6
	move.l	SP_DST(a6),a0
	move.l	SP_FIN(a6),a4
	move.l	SP_ANNEAU(a6),d4
	move.l	SP_COL(a6),a1
	move.l	SP_FOND(a6),a2
	move.w	SP_LY(a6),d1
	move.w	SP_N(a6),d3
	beq	st12_fin
	move.l	SP_TDATA(a6),d6
	move.l	SP_TTYPES(a6),d5
st12_tuile:
	moveq	#0,d0
	move.b	(a1)+,d0			; tuile
	mulu	#50,d0				; (t * 25 + ly) * 2
	move.w	d1,d2
	add.w	d2,d2
	add.w	d2,d0
	move.l	d5,a5
	add.l	d0,a5				; a5 = type
	move.l	SP_RANG(a6),a3			; (1 Mo : rang de la tuile, lignes de 12 octets par groupe)
	moveq	#0,d0
	move.b	-1(a1),d0
	add.w	d0,d0
	move.w	(a3,d0.w),d0
	mulu	#600,d0				; (25 lignes x 2 groupes x 12 octets)
	move.w	d1,d2
	mulu	#24,d2
	add.l	d2,d0
	move.l	d6,a3
	add.l	d0,a3				; a3 = masque, plans de la ligne
	moveq	#25,d7				; lignes dans cette tuile : min(25 - ly, n)
	sub.w	d1,d7
	cmp.w	d3,d7
	bls.s	.m
	move.w	d3,d7
.m:	sub.w	d7,d3
	subq.w	#1,d7
.ligne:	move.b	(a5),d0
	cmp.b	#2,d0
	bne.s	.fige
	move.l	4(a3),(a0)			; plein
	move.l	8(a3),4(a0)
	bra.s	.pas
.fige:	tst.b	d0
	bne.s	.mel
	move.l	(a2),(a0)			; vide : le fond
	move.l	4(a2),4(a0)
	bra.s	.pas
.mel:	move.l	(a3),d2				; melange, fige : (fond & masque) | tuile
	move.l	(a2),d0
	and.l	d2,d0
	or.l	4(a3),d0
	move.l	d0,(a0)
	move.l	4(a2),d0
	and.l	d2,d0
	or.l	8(a3),d0
	move.l	d0,4(a0)
.pas:	addq.l	#2,a5
	lea	24(a3),a3
	add.w	SP_PAS(a6),a2
	lea	168(a0),a0
	cmp.l	a4,a0
	blo.s	.dans
	sub.l	d4,a0
.dans:	dbra	d7,.ligne
	moveq	#0,d1
	tst.w	d3
	bne	st12_tuile
st12_fin:
	movem.l	(sp)+,d2-d7/a2-a6
	rts

; --------------------------------------------------------------
; void souter_rangees(const so_rangees_t *p) : tuiles des rangees de la fenetre (11 par rangee : paires, demi-tuile
; au bord) : v * 25 et v * 26 (v = variante * 256 + tuile : indices dans ctab et cdeb), plan des lignes 0-24 (entrees
; de la ligne 0, puis _souter_fin_segment) et masque des lignes avec des tuiles (OU des lmask). Carte de travail
; (souter.cpp) : par case (colonne, rangee) 3 mots : tuile * 25, * 26, * 4. Structure :
SR_CASE		=	0	; u16* : carte de travail, colonne c0, rangee r0
SR_LMASK	=	4	; u32* : lmask
SR_TU25		=	8	; u16* : [rangee][11]
SR_MASQUE	=	12	; u32* : [rangee]
SR_NR		=	16	; w : rangees
SR_IMPAIR	=	18	; w : w0 impair (premiere tuile : groupe 1 seul ; sinon derniere : groupe 0 seul)
SR_TU26		=	20	; u16* : [rangee][11]
SR_CDEB		=	24	; u32* : cdeb
SR_PLAN0	=	28	; u32* : [rangee][12]
SR_FIN		=	32	; l : _souter_fin_segment
CASE_COL	=	59*6
; --------------------------------------------------------------
	.globl	_souter_rangees
_souter_rangees:
	movem.l	d2-d7/a2-a6,-(sp)
	move.l	ARGS(sp),a0
	move.w	SR_NR(a0),d7
	subq.w	#1,d7
	move.l	SR_LMASK(a0),a1
	move.l	SR_TU25(a0),a2
	move.l	SR_PLAN0(a0),a3
	move.l	SR_TU26(a0),a5
	move.l	SR_CDEB(a0),a6
	move.l	SR_MASQUE(a0),-(sp)		; (pile : masques, fin, case de la rangee, impair)
	move.l	SR_FIN(a0),-(sp)
	move.l	SR_CASE(a0),-(sp)
	move.w	SR_IMPAIR(a0),-(sp)
sr_rangee:
	move.l	2(sp),a4			; case de la rangee, colonne c0
	addq.l	#6,2(sp)			; (rangee suivante)
	moveq	#0,d2				; masque
	tst.w	(sp)
	beq.s	.pair
	move.w	#2*6400,d3			; impair : la premiere tuile est le groupe 1 seul
	move.w	#2*6656,d4
	move.w	#2*1024,d5
	bsr.s	sr_tuile
	moveq	#9,d6				; les 10 suivantes : paires
	moveq	#0,d3
	moveq	#0,d4
	moveq	#0,d5
.imp:	bsr.s	sr_tuile
	dbra	d6,.imp
	bra.s	.fin
.pair:	moveq	#9,d6				; pair : 10 paires
	moveq	#0,d3
	moveq	#0,d4
	moveq	#0,d5
.j:	bsr.s	sr_tuile
	dbra	d6,.j
	move.w	#6400,d3			;  puis le groupe 0 seul
	move.w	#6656,d4
	move.w	#1024,d5
	bsr.s	sr_tuile
.fin:	move.l	6(sp),(a3)+			; fin du plan
	move.l	10(sp),a0
	move.l	d2,(a0)+
	move.l	a0,10(sp)
	dbra	d7,sr_rangee
	lea	14(sp),sp
	movem.l	(sp)+,d2-d7/a2-a6
	rts

; une tuile : a4 = case (avance d'une colonne), d3-d5 = decalages de la variante ; d2 |= lmask
sr_tuile:
	move.w	(a4),d0				; v * 25
	add.w	d3,d0
	move.w	d0,(a2)+
	moveq	#0,d1
	move.w	2(a4),d1			; v * 26
	add.w	d4,d1
	move.w	d1,(a5)+
	lsl.l	#2,d1
	move.l	(a6,d1.l),(a3)+			; entree de la ligne 0 = debut du code
	move.w	4(a4),d1			; v * 4
	add.w	d5,d1
	or.l	(a1,d1.w),d2
	lea	CASE_COL(a4),a4
	rts

; --------------------------------------------------------------
; void souter_segments(const so_segs_t *p) : segments de composition (so_compo_t) : lignes de chaque rangee de la
; fenetre hors des segments B ; rangee entiere : son plan (plan0) ; sinon un plan (entrees de la ligne a des 11
; tuiles, fin) et, si b < 25, les bra.w de fin au debut de la ligne b (sauf si c'est la sortie). Structure :
SS_CFG		=	0	; so_compo_t*
SS_NR		=	4	; w : rangees
SS_LY0		=	6	; w : ligne de la premiere rangee en haut de la fenetre
SS_NB		=	8	; w : segments B
SS_RA		=	10	; w : rangee de l'anneau de la premiere rangee
SS_BS		=	12	; s16* : debuts des segments B (lignes d'ecran)
SS_BE		=	16	; s16* : fins
SS_FV		=	20	; u8* : fond de la ligne 0 de la fenetre (version, premier groupe)
SS_RUBAN	=	24	; u8* : ruban + 8 w0
SS_PLAN0	=	28	; u32* : [rangee][12]
SS_TU25		=	32	; u16* : [rangee][11]
SS_TU26		=	36	; u16* : [rangee][11]
SS_CTAB		=	40	; u32* : ctab
SS_CDEB		=	44	; u32* : cdeb
SS_PLANS	=	48	; u32* : [segment][12]
SS_FIN		=	52	; l : _souter_fin_segment
SEGS_MAX	=	40
; --------------------------------------------------------------
	.globl	_souter_segments
_souter_segments:
	movem.l	d2-d7/a2-a6,-(sp)
	move.l	ARGS(sp),a6
	move.l	SS_CFG(a6),a5
	lea	4(a5),a4			; a4 : segment a ecrire
	moveq	#0,d7				; d7 : segments ecrits
	move.l	SS_PLANS(a6),a3			; a3 : plan libre
	moveq	#0,d6				; d6 : rangee k
	moveq	#0,d5				; d5 : segment B courant (ib)
ss_rangee:
	move.w	d6,d0				; L0 - 16 = 25 k - ly0 (ligne de la fenetre de la ligne 0 de la rangee)
	mulu	#25,d0
	sub.w	SS_LY0(a6),d0
	move.w	d0,a2				; a2.w = 25 k - ly0
	moveq	#0,d2				; la
	tst.w	d6
	bne.s	.la
	move.w	SS_LY0(a6),d2
.la:	move.w	#184,d3				; lz = min(25, 184 - (25 k - ly0))
	sub.w	a2,d3
	cmp.w	#25,d3
	ble.s	.lz
	moveq	#25,d3
.lz:	move.w	d2,d4				; a
ss_morceau:
	cmp.w	d3,d4
	bge	ss_rangee_fin
	move.w	a2,d1				; d1 = ligne d'ecran de a = 16 + 25 k - ly0 + a
	add.w	d4,d1
	add.w	#16,d1
	move.w	d3,d0				; z = lz
	move.l	SS_BE(a6),a0
.saute:	cmp.w	SS_NB(a6),d5			; segments B finis avant a
	bge.s	.seg
	move.w	d5,d1
	add.w	d1,d1
	move.w	(a0,d1.w),d1			; b_e[ib]
	move.w	a2,a1
	add.w	d4,a1
	lea	16(a1),a1			; (a1.w = ligne d'ecran de a)
	cmp.w	a1,d1
	bgt.s	.dedans
	addq.w	#1,d5
	bra.s	.saute
.dedans:
	move.l	SS_BS(a6),a0
	move.w	d5,d1
	add.w	d1,d1
	move.w	(a0,d1.w),d1			; b_s[ib]
	cmp.w	a1,d1
	bgt.s	.avant
	move.l	SS_BE(a6),a0			; a dans un segment B : a = b_e - L0
	move.w	d5,d1
	add.w	d1,d1
	move.w	(a0,d1.w),d4
	sub.w	a2,d4
	sub.w	#16,d4
	bra.s	ss_morceau
.avant:	sub.w	a2,d1				; z = min(lz, b_s - L0)
	sub.w	#16,d1
	cmp.w	d0,d1
	bge.s	.seg
	move.w	d1,d0
.seg:	cmp.w	#SEGS_MAX,d7			; segment [a, z)
	bge	.suivant
	addq.w	#1,d7
	move.w	a2,d1				; fond : fv + 320 (25 k - ly0 + a)
	add.w	d4,d1
	muls	#320,d1
	add.l	SS_FV(a6),d1
	move.l	d1,SG_FOND(a4)
	move.w	SS_RA(a6),d1			; ruban : ruban + 4200 ((ra + k) mod 9) + 168 a
	add.w	d6,d1
	cmp.w	#9,d1
	blt.s	.ra
	sub.w	#9,d1
.ra:	mulu	#4200,d1
	move.w	d4,d2
	mulu	#168,d2
	add.l	d2,d1
	add.l	SS_RUBAN(a6),d1
	move.l	d1,SG_RUBAN(a4)
	clr.w	SG_NP(a4)
	tst.w	d4				; rangee entiere : plan0
	bne.s	.plan
	cmp.w	#25,d0
	bne.s	.plan
	move.w	d6,d1
	mulu	#48,d1
	add.l	SS_PLAN0(a6),d1
	move.l	d1,SG_PLAN(a4)
	bra	.fait
.plan:	move.l	a3,SG_PLAN(a4)			; plan : entrees de la ligne a
	movem.l	d0/d3/d5-d7/a2,-(sp)
	move.w	d6,d1
	mulu	#22,d1
	move.l	SS_TU25(a6),a0
	add.l	d1,a0
	move.l	SS_CTAB(a6),a1
	move.w	d4,d2
	ext.l	d2
	lsl.l	#2,d2
	add.l	d2,a1				; ctab + a
	moveq	#10,d2
.e:	moveq	#0,d1
	move.w	(a0)+,d1
	lsl.l	#2,d1
	move.l	(a1,d1.l),(a3)+
	dbra	d2,.e
	move.l	SS_FIN(a6),(a3)+
	cmp.w	#25,d0				; bra.w au debut de la ligne z (si z < 25)
	beq.s	.fp
	move.w	d6,d1
	mulu	#22,d1
	move.l	SS_TU26(a6),a0
	add.l	d1,a0
	move.l	SS_CDEB(a6),a1
	move.w	d0,d2
	ext.l	d2
	lsl.l	#2,d2
	add.l	d2,a1				; cdeb + z
	moveq	#25,d3				; (25 - z) * 4 : de la ligne z a la sortie
	sub.w	d0,d3
	lsl.w	#2,d3
	ext.l	d3
	lea	SG_PATCH(a4),a2
	moveq	#0,d5				; bra.w ecrits
	moveq	#10,d2
.bb:	moveq	#0,d1
	move.w	(a0)+,d1
	lsl.l	#2,d1
	move.l	(a1,d1.l),d6			; debut de la ligne z
	add.l	d3,d1
	move.l	(a1,d1.l),d0			; sortie
	cmp.l	d0,d6
	beq.s	.nb
	move.l	d6,(a2)+
	sub.l	d6,d0
	subq.l	#2,d0
	move.w	d0,(a2)+
	addq.w	#1,d5
.nb:	dbra	d2,.bb
	move.w	d5,SG_NP(a4)
.fp:	movem.l	(sp)+,d0/d3/d5-d7/a2
.fait:	lea	SG_T(a4),a4
.suivant:
	move.w	d0,d4				; a = z
	bra	ss_morceau
ss_rangee_fin:
	addq.w	#1,d6
	cmp.w	SS_NR(a6),d6
	blt	ss_rangee
	move.w	d7,(a5)
	movem.l	(sp)+,d2-d7/a2-a6
	rts

; --------------------------------------------------------------
; void souter_liste(const so_liste_t *p) : code de la liste d'affichage (src/liste.s) depuis les evenements (ordre des
; lignes) ; meme code que entree / fin_entree de plaine.cpp. Structure (souter.cpp) :
SL_L		=	0	; u16* : liste (en-tete de 10 mots, puis le code)
SL_EV		=	4	; ev_t* : y.w, f.b (1 adresse video, 2 bande 1, 4 bande 2, 8 bande 0), libre, adr.l, pas.w, hs.b, lw.b
SL_N		=	8	; w : evenements
SL_PAL1		=	12	; u16* : palette de la bande 1 (places 1-7 ecrites)
SL_PAL2		=	16	; u16* : bande 2
SL_SRC		=	20	; l : adresse de la ligne 0 (bandeau)
SL_PAS		=	24	; w : son pas
SL_RIEN		=	28	; l : _liste_rien (fin de chaine)
SL_PAL0		=	32	; u16* : palette de la bande 0 (8 : a la ligne 16, apres le bandeau)
EV_T		=	12
; --------------------------------------------------------------
	.globl	_souter_liste
_souter_liste:
	movem.l	d2-d7/a2-a6,-(sp)
	move.l	ARGS(sp),a6
	move.l	SL_L(a6),a5
	move.l	SL_EV(a6),a1
	move.w	SL_N(a6),d7
	clr.w	(a5)				; (aucune entree)
	move.l	SL_SRC(a6),8(a5)		; adresse video de la ligne 0
	clr.w	12(a5)				; HSCROLL, LINEWID
	clr.l	16(a5)				; palette : _liste_pal0
	lea	20(a5),a0			; code
	move.l	SL_SRC(a6),d3			; source en cours : adresse, pas, ligne
	moveq	#0,d4
	move.w	SL_PAS(a6),d4
	moveq	#0,d2
	moveq	#0,d6				; entrees ecrites
	moveq	#0,d5				; ligne de l'entree precedente
	sub.l	a2,a2				; immediat tbdr de l'entree k - 1, k - 2 ; vecteur de k - 1
	sub.l	a3,a3
	sub.l	a4,a4
	subq.w	#1,d7
	bmi	sl_fin
sl_ev:
	move.w	(a1),d0				; ligne y
	tst.w	d6
	bne.s	.k1
	move.w	d0,d1				; premiere : declenchee a la ligne y - 1 (par le VBL)
	subq.w	#1,d1
	move.w	d1,(a5)
	clr.w	2(a5)
	move.l	a0,4(a5)
	bra.s	.ch
.k1:	move.w	d0,d1
	sub.w	d5,d1				; ecart depuis l'entree precedente
	cmp.w	#1,d6
	bne.s	.k2
	move.w	d1,2(a5)			; deuxieme : ecrit par le VBL
	bra.s	.vec
.k2:	move.w	d1,(a3)				; sinon par l'entree k - 2
.vec:	move.l	a0,(a4)				; vecteur ecrit par l'entree precedente
.ch:	move.w	d0,d5
	addq.w	#1,d6
	move.w	d0,d1				; attente : debut naturel de la ligne = src + pas (y - y_src)
	sub.w	d2,d1
	mulu	d4,d1
	add.l	d3,d1
	move.l	#$48E7C080,(a0)+		; movem.l d0-d1/a0,-(sp)
	move.l	#$41F88207,(a0)+		; lea $ffff8207.w,a0
	move.w	_liste_tours,(a0)		; moveq #tours,d1 (40)
	or.w	#$7200,(a0)+
	move.l	#$01080000,(a0)+		; .w: movep.w 0(a0),d0
	move.w	#$0C40,(a0)+			; cmp.w #cible,d0
	move.w	d1,(a0)+
	move.l	#$57C9FFF6,(a0)+		; dbeq d1,.w
	move.w	_liste_delai,d1			; Mega STE a 16 MHz (src/liste.s, liste_mste) : attente de plus
	beq.s	.sd
	or.w	#$7200,d1
	move.w	d1,(a0)+			; moveq #delai,d1
	move.l	#$51C9FFFE,(a0)+		; .d: dbra d1,.d
.sd:
	btst	#0,2(a1)
	beq.s	.pal1
	move.l	4(a1),d1			; adresse video (et nouvelle source)
	move.l	d1,d3
	move.w	(a1),d2
	moveq	#0,d4
	move.w	8(a1),d4
	move.w	#$11FC,(a0)+			; move.b #,$ffff8205.w
	move.l	d1,d0
	swap	d0
	and.w	#$ff,d0
	move.w	d0,(a0)+
	move.w	#$8205,(a0)+
	move.w	#$11FC,(a0)+			; $ffff8207
	move.w	d1,d0
	lsr.w	#8,d0
	move.w	d0,(a0)+
	move.w	#$8207,(a0)+
	move.w	#$11FC,(a0)+			; $ffff8209
	moveq	#0,d0
	move.b	d1,d0
	move.w	d0,(a0)+
	move.w	#$8209,(a0)+
	move.w	#$11FC,(a0)+			; HSCROLL
	moveq	#0,d0
	move.b	10(a1),d0
	move.w	d0,(a0)+
	move.w	#$8265,(a0)+
	move.w	#$11FC,(a0)+			; LINEWID
	moveq	#0,d0
	move.b	11(a1),d0
	move.w	d0,(a0)+
	move.w	#$820F,(a0)+
.pal1:	btst	#3,2(a1)
	beq.s	.pal1b
	move.l	a1,-(sp)
	move.l	SL_PAL0(a6),a1
	bsr	sl_couleurs
	move.l	(sp)+,a1
.pal1b:	btst	#1,2(a1)
	beq.s	.pal2
	move.l	a1,-(sp)
	move.l	SL_PAL1(a6),a1
	bsr	sl_couleurs
	move.l	(sp)+,a1
.pal2:	btst	#2,2(a1)
	beq.s	.fin
	move.l	a1,-(sp)
	move.l	SL_PAL2(a6),a1
	bsr	sl_couleurs
	move.l	(sp)+,a1
.fin:	move.w	#$11FC,(a0)+			; move.b #ecart,tbdr (complete plus tard ; 0 : plus rien)
	move.l	a2,a3
	move.l	a0,a2
	clr.w	(a0)+
	move.w	#$FA21,(a0)+
	move.w	#$21FC,(a0)+			; move.l #suivante,$120.w
	move.l	a0,a4
	move.l	SL_RIEN(a6),(a0)+
	move.w	#$0120,(a0)+
	move.l	#$08B80000,(a0)+		; bclr #0,isra
	move.w	#$FA0F,(a0)+
	move.l	#$4CDF0103,(a0)+		; movem.l (sp)+,d0-d1/a0
	move.w	#$4E73,(a0)+			; rte
	lea	EV_T(a1),a1
	dbra	d7,sl_ev
sl_fin:
	movem.l	(sp)+,d2-d7/a2-a6
	rts

; couleurs 1-7 de la palette a1
sl_couleurs:
	move.w	#$21FC,(a0)+
	move.l	2(a1),(a0)+
	move.w	#$8242,(a0)+
	move.w	#$21FC,(a0)+
	move.l	6(a1),(a0)+
	move.w	#$8246,(a0)+
	move.w	#$21FC,(a0)+
	move.l	10(a1),(a0)+
	move.w	#$824A,(a0)+
	move.w	#$31FC,(a0)+
	move.w	14(a1),(a0)+
	move.w	#$824E,(a0)+
	rts
