*=======================================================*
*	Composition de la plaine (voir src/plaine.cpp et docs/plaine-ste.md)
*
*	Ruban : lignes de 21 groupes de 16 px (168 octets) qui se suivent ; un groupe du monde w de la
*	ligne y est a ruban + 168 y + 8 w. Fond : lignes de 40 groupes par version decalee (5120 octets
*	entre deux lignes de fond de meme version : 16 versions x 40 groupes x 8 octets).
*	Enregistrement d'une ligne de tuile (28 octets, prepare par plaine.cpp) :
*	  +0 mot : (type0 * 4 + type1) * 4 (table des paires) ; +2 octet : type0 * 4 ; +3 : type1 * 4
*	  +4 groupe 0 : masque.l (1 = fond garde), plans 0-1.l, plans 2-3.l ; +16 groupe 1
*	  types : 0 vide (fond recopie), 1 melange (fond masque + arbre), 2 plein, 3 fige (melange aux
*	  petits trous) : 2 et 3 ne coutent rien, ils sont deja dans le ruban (voir _composer_bord).
*-------------------------------------------------------*

	.globl	_composer_code
	.globl	_code_copie
	.globl	_code_fin_ligne
	.globl	_composer_bord
	.globl	_fond_pas_code
	.globl	_fond_pas_lignes

RUBAN_LIGNE	=	168
NG_FEN		=	21	; groupes de la fenetre d un ruban
FOND_LIGNE	=	16*40*8
REC		=	28		; (enregistrement d'une ligne de tuile, plaine.cpp)
TUILE_H		=	25

; structure passee par plaine.cpp (compo_t)
CF_DST		=	0	; u8* : ruban + 8 w0 (ligne 0)
CF_LIGNES	=	4	; u32* : [ligne 0-174] -> plan de la ligne (_composer_code)
CF_TUILES	=	8	; u32* : [tuile] -> enregistrements de la tuile (ligne 0)
CF_NBANDES	=	12	; w : nombre de bandes (lignes 0-174)
CF_BANDES	=	16	; [bande] : w nombre de lignes, w (libre), l source de la 1re ligne

ARGS	=	4+44

; --------------------------------------------------------------
; void composer_code(const compo_t *cfg) : lignes 0-174 par tuiles compilees (make_plaine.py)
;   CF_LIGNES -> plan de chaque ligne (celui de sa rangee de tuiles, ou un plan vide en mode B) :
;   liste de pointeurs de tables de 25 adresses de code (une par ligne de la tuile) : morceaux de
;   tuile, suite de groupes vides (_code_copie + (21 - n) * 4), fin de ligne (_code_fin_ligne). Chaque morceau enchaine sur le
;   suivant (SUITE) ; registres des morceaux : a0 fond, a1 ruban, a2 plan, a5, d0, d6 = ligne * 4.
; --------------------------------------------------------------
	.macro	suite
	move.l	(a2)+,a5
	move.l	0(a5,d6.w),a5
	jmp	(a5)
	.endm

_composer_code:
	movem.l	d2-d7/a2-a6,-(sp)
	move.l	ARGS(sp),a6
	move.l	CF_DST(a6),a3			; a3 = destination de la ligne
	move.l	CF_LIGNES(a6),d4		; d4 -> plan de la ligne
	moveq	#0,d6				; d6 = ligne dans la tuile * 4
	moveq	#TUILE_H-1,d3
	move.w	CF_NBANDES(a6),d2
	subq.w	#1,d2
	lea	CF_BANDES(a6),a6
cc_bande:
	move.w	(a6),d7
	subq.w	#1,d7
	move.l	4(a6),a4			; a4 = source de la ligne
	addq.l	#8,a6
cc_ligne:
	move.l	a4,a0
	move.l	a3,a1
	move.l	d4,a2
	move.l	(a2),a2
	addq.l	#4,d4
	suite

_code_copie:
	.rept	21
	move.l	(a0)+,(a1)+
	move.l	(a0)+,(a1)+
	.endr
	suite

_code_fin_ligne:
_fond_pas_code:					; (deplacement modifie par plaine.cpp si FOND_V < 16 : fond reduit)
	lea	FOND_LIGNE(a4),a4
	lea	RUBAN_LIGNE(a3),a3
	addq.w	#4,d6
	dbra	d3,.meme_rangee
	moveq	#TUILE_H-1,d3			; rangee suivante
	moveq	#0,d6
.meme_rangee:
	dbra	d7,cc_ligne
	dbra	d2,cc_bande
	movem.l	(sp)+,d2-d7/a2-a6
	rts

; --------------------------------------------------------------
; void composer_lignes(const compo_t *cfg) : lignes 0-174, un plan par ligne (plans du monde, plaine.cpp) :
;   CF_LIGNES -> [ligne] adresse de la premiere entree de son plan : adresses de code, chaque morceau
;   enchaine sur le suivant (SUITE2 : move.l (a2)+,a5 ; jmp (a5)) ; recopie de n groupes : _code_copie2 +
;   (21 - n) * 4 ; fin : _code_fin_ligne2. Registres des morceaux : a0 fond, a1 ruban, a2 plan.
; --------------------------------------------------------------
	.globl	_composer_lignes
	.globl	_code_copie2
	.globl	_code_fin_ligne2

	.macro	suite2
	move.l	(a2)+,a5
	jmp	(a5)
	.endm

_composer_lignes:
	movem.l	d2-d7/a2-a6,-(sp)
	move.l	ARGS(sp),a6
	move.l	CF_DST(a6),a3			; a3 = destination de la ligne
	move.l	CF_LIGNES(a6),d4		; d4 -> plan de la ligne
	move.w	CF_NBANDES(a6),d2
	subq.w	#1,d2
	lea	CF_BANDES(a6),a6
cl_bande:
	move.w	(a6),d7
	subq.w	#1,d7
	move.l	4(a6),a4			; a4 = source de la ligne
	addq.l	#8,a6
cl_ligne:
	move.l	a4,a0
	move.l	a3,a1
	move.l	d4,a2
	move.l	(a2),a2
	addq.l	#4,d4
	suite2

_code_copie2:
	.rept	21
	move.l	(a0)+,(a1)+
	move.l	(a0)+,(a1)+
	.endr
	suite2

_code_fin_ligne2:
_fond_pas_lignes:				; (idem)
	lea	FOND_LIGNE(a4),a4
	lea	RUBAN_LIGNE(a3),a3
	dbra	d7,cl_ligne
	dbra	d2,cl_bande
	movem.l	(sp)+,d2-d7/a2-a6
	rts

; --------------------------------------------------------------
; void composer_bord(u8 *dst, const u16 *carte, const u32 *tuiles, long groupe, const bord_ligne_t *lignes,
;                    long k8, long rangees, long rang0)
;   colonne (groupe w du monde) qui vient d'entrer dans la fenetre de ce ruban : groupes pleins
;   (arbre) et figes (fond masque + arbre, une fois pour toutes) ; dst = ruban + 8 w, carte = carte
;   de rendu + (w >> 1) * 7, groupe = w & 1, k8 = 8 (w - w0) : la colonne dans les sources des
;   bandes ; lignes[y] = (decalage dans sa bande, adresse de la source de la bande dans cfg :
;   plaine.cpp, bord_lignes), lue seulement pour les groupes figes ; une tuile vide est sautee d'un coup
; --------------------------------------------------------------
_composer_bord:
	movem.l	d2-d7/a2-a6,-(sp)
	move.l	ARGS(sp),a1			; a1 = destination (ligne 0)
	move.l	ARGS+4(sp),a2			; a2 = carte (colonne)
	move.l	ARGS+8(sp),a4			; a4 = tuiles
	move.l	ARGS+12(sp),d2
	move.l	ARGS+16(sp),a6			; a6 = fond de chaque ligne (table : decalage, adresse de la source)
	move.l	ARGS+20(sp),d1			; d1 = k8 (colonne dans les sources des bandes)
	moveq	#4,d4				; d4 = offset des donnees du groupe, d5 = de son type
	moveq	#2,d5
	tst.w	d2
	beq.s	.g0
	moveq	#16,d4
	moveq	#3,d5
.g0:	move.l	ARGS+32(sp),d7			; d7 = tous (0 : pleins et figes seulement)
	move.l	ARGS+24(sp),d6			; rangees
	subq.w	#1,d6
	move.l	ARGS+28(sp),d0			; premiere rangee
	beq.s	.rang
	add.w	d0,d0				; carte : mots
	add.w	d0,a2
	move.l	ARGS+28(sp),d0
	mulu	#TUILE_H*RUBAN_LIGNE,d0
	add.l	d0,a1
	move.l	ARGS+28(sp),d0
	mulu	#TUILE_H*8,d0
	add.l	d0,a6
.rang:	move.w	(a2)+,d0			; tuile de rendu (0 = vide)
	beq.s	.rvide
	add.w	d0,d0
	add.w	d0,d0
	move.l	(a4,d0.w),a5			; a5 = enregistrement de la ligne
	moveq	#TUILE_H-1,d3
.bl:	move.b	(a5,d5.w),d0
	cmp.b	#8,d0
	bhi.s	.fige
	beq.s	.plein
	tst.w	d7				; vide, melange : la boucle principale (sauf tous :
	beq.s	.bn				;  plaine.cpp, fond ancre)
	tst.b	d0
	bne.s	.fige				; melange : comme fige
	move.l	4(a6),a0			; vide : le fond
	move.l	(a0),a0
	add.l	(a6),a0
	add.l	d1,a0
	move.l	(a0),(a1)
	move.l	4(a0),4(a1)
	bra.s	.bn
.plein:	move.l	4(a5,d4.w),(a1)			; plein
	move.l	8(a5,d4.w),4(a1)
.bn:	lea	REC(a5),a5
	lea	RUBAN_LIGNE(a1),a1
	addq.l	#8,a6
	dbra	d3,.bl
	dbra	d6,.rang
	bra.s	.bfin
.fige:	move.l	4(a6),a0			; fond de la ligne, a cette colonne : source de la bande
	move.l	(a0),a0				;  + decalage de la ligne + k8
	add.l	(a6),a0
	add.l	d1,a0
	move.l	(a5,d4.w),d2			; masque
	move.l	(a0),d0
	and.l	d2,d0
	or.l	4(a5,d4.w),d0
	move.l	d0,(a1)
	move.l	4(a0),d0
	and.l	d2,d0
	or.l	8(a5,d4.w),d0
	move.l	d0,4(a1)
	bra.s	.bn
.rvide:	tst.w	d7
	bne.s	.rvt
	lea	TUILE_H*RUBAN_LIGNE(a1),a1	; tuile vide : 25 lignes sans rien
	lea	TUILE_H*8(a6),a6
	dbra	d6,.rang
	bra.s	.bfin
.rvt:	moveq	#TUILE_H-1,d3			; (tous : tuile vide, le fond sur ses 25 lignes)
.rvl:	move.l	4(a6),a0
	move.l	(a0),a0
	add.l	(a6),a0
	add.l	d1,a0
	move.l	(a0),(a1)
	move.l	4(a0),4(a1)
	lea	RUBAN_LIGNE(a1),a1
	addq.l	#8,a6
	dbra	d3,.rvl
	dbra	d6,.rang
.bfin:	movem.l	(sp)+,d2-d7/a2-a6
	rts

; --------------------------------------------------------------
; void composer_bord1m(...) : (1 Mo, plaine.cpp PLAINE_1M) comme composer_bord, enregistrements en flux : tuiles =
; [tuile][groupe 2] -> flux du groupe (compacte.py plaine1m) : 25 entrees, +0 octet type x 4, +1 octet taille de
; l'entree, +2 donnees (plein : plans 0-1.l, 2-3.l ; melange, fige : masque.w, puis les plans ; vide : rien)
; --------------------------------------------------------------
	.globl	_composer_bord1m
_composer_bord1m:
	movem.l	d2-d7/a2-a6,-(sp)
	move.l	ARGS(sp),a1			; a1 = destination (ligne 0)
	move.l	ARGS+4(sp),a2			; a2 = carte (colonne)
	move.l	ARGS+8(sp),a4			; a4 = tuiles (+ 4 : le groupe 1)
	move.l	ARGS+12(sp),d2
	beq.s	.v0
	addq.l	#4,a4
.v0:	move.l	ARGS+16(sp),a6			; a6 = fond de chaque ligne (table : decalage, adresse de la source)
	move.l	ARGS+20(sp),d1			; d1 = k8 (colonne dans les sources des bandes)
	moveq	#0,d4				; d4 = taille de l'entree
	move.l	ARGS+32(sp),d7			; d7 = tous (0 : pleins et figes seulement)
	move.l	ARGS+24(sp),d6			; rangees
	subq.w	#1,d6
	move.l	ARGS+28(sp),d0			; premiere rangee
	beq.s	.rang
	add.w	d0,d0				; carte : mots
	add.w	d0,a2
	move.l	ARGS+28(sp),d0
	mulu	#TUILE_H*RUBAN_LIGNE,d0
	add.l	d0,a1
	move.l	ARGS+28(sp),d0
	mulu	#TUILE_H*8,d0
	add.l	d0,a6
.rang:	move.w	(a2)+,d0			; tuile de rendu (0 = vide)
	beq.s	.rvide
	lsl.w	#3,d0
	move.l	(a4,d0.w),a5			; a5 = flux du groupe, ligne 0
	moveq	#TUILE_H-1,d3
.bl:	move.b	(a5),d0
	cmp.b	#8,d0
	bhi.s	.fige
	beq.s	.plein
	tst.w	d7				; vide, melange : la boucle principale (sauf tous :
	beq.s	.bn				;  plaine.cpp, fond ancre)
	tst.b	d0
	bne.s	.fige				; melange : comme fige
	move.l	4(a6),a0			; vide : le fond
	move.l	(a0),a0
	add.l	(a6),a0
	add.l	d1,a0
	move.l	(a0),(a1)
	move.l	4(a0),4(a1)
	bra.s	.bn
.plein:	move.l	2(a5),(a1)			; plein
	move.l	6(a5),4(a1)
.bn:	move.b	1(a5),d4			; entree suivante
	add.w	d4,a5
	lea	RUBAN_LIGNE(a1),a1
	addq.l	#8,a6
	dbra	d3,.bl
	dbra	d6,.rang
	bra.s	.bfin
.fige:	move.l	4(a6),a0			; fond de la ligne, a cette colonne : source de la bande
	move.l	(a0),a0				;  + decalage de la ligne + k8
	add.l	(a6),a0
	add.l	d1,a0
	move.w	2(a5),d2			; masque (un mot : le meme pour les deux mots longs)
	move.w	d2,d0
	swap	d2
	move.w	d0,d2
	move.l	(a0),d0
	and.l	d2,d0
	or.l	4(a5),d0
	move.l	d0,(a1)
	move.l	4(a0),d0
	and.l	d2,d0
	or.l	8(a5),d0
	move.l	d0,4(a1)
	bra.s	.bn
.rvide:	tst.w	d7
	bne.s	.rvt
	lea	TUILE_H*RUBAN_LIGNE(a1),a1	; tuile vide : 25 lignes sans rien
	lea	TUILE_H*8(a6),a6
	dbra	d6,.rang
	bra.s	.bfin
.rvt:	moveq	#TUILE_H-1,d3			; (tous : tuile vide, le fond sur ses 25 lignes)
.rvl:	move.l	4(a6),a0
	move.l	(a0),a0
	add.l	(a6),a0
	add.l	d1,a0
	move.l	(a0),(a1)
	move.l	4(a0),4(a1)
	lea	RUBAN_LIGNE(a1),a1
	addq.l	#8,a6
	dbra	d3,.rvl
	dbra	d6,.rang
.bfin:	movem.l	(sp)+,d2-d7/a2-a6
	rts


; --------------------------------------------------------------
; void composer_mur(const mur_t *m) : (1 Mo, plaine.cpp PLAINE_1M) le ruban du mur sans code compile, ligne par
; ligne, les 21 groupes de la fenetre ; mur_t : +0 l destination (ligne 0, groupe 0 : lignes de 168 octets), +4 w lignes,
; +8 l -> [lignes] fond de la ligne au groupe 0, +12 l -> [21] donnees du groupe a la ligne 0 de sa tuile (masque),
; +16 l -> [21] octet de type du groupe a la ligne 0, ou 0 : trou du mur (le fond) ; lignes de tuile : REC octets ;
; +6 w : 1 = le fond est deja dans la destination (herbe_blit) : vides et trous sautes
; --------------------------------------------------------------
	.globl	_composer_mur
_composer_mur:
	movem.l	d2-d7/a2-a6,-(sp)
	move.l	ARGS(sp),a6
	move.l	(a6),a1				; a1 = destination
	move.w	4(a6),d7
	subq.w	#1,d7
	move.l	8(a6),a4			; a4 -> fond de chaque ligne
	moveq	#0,d6				; d6 = ligne * REC
.ml:	move.l	(a4)+,a0			; a0 = fond de la ligne
	move.l	12(a6),a2
	move.l	16(a6),a3
	moveq	#NG_FEN-1,d5
.mg:	move.l	(a2)+,d0
	move.l	(a3)+,d1
	beq.s	.mv				; trou : le fond
	move.l	d1,a5
	move.b	(a5,d6.w),d2			; type (x 4)
	move.l	d0,a5
	add.w	d6,a5
	cmp.b	#8,d2
	beq.s	.mp
	bhi.s	.mm
	tst.b	d2
	bne.s	.mm
.mv:	tst.w	6(a6)
	bne.s	.ms
	move.l	(a0)+,(a1)+			; vide : le fond
	move.l	(a0)+,(a1)+
	dbra	d5,.mg
	bra.s	.mf
.ms:	addq.l	#8,a0				; (deja la)
	addq.l	#8,a1
	dbra	d5,.mg
	bra.s	.mf
.mp:	move.l	4(a5),(a1)+			; plein
	move.l	8(a5),(a1)+
	addq.l	#8,a0
	dbra	d5,.mg
	bra.s	.mf
.mm:	move.l	(a5),d2				; melange, fige : (fond & masque) | tuile
	move.l	(a0)+,d3
	and.l	d2,d3
	or.l	4(a5),d3
	move.l	d3,(a1)+
	move.l	(a0)+,d3
	and.l	d2,d3
	or.l	8(a5),d3
	move.l	d3,(a1)+
	dbra	d5,.mg
.mf:	add.w	#REC,d6				; (a1 : 21 groupes = une ligne du ruban plus loin)
	dbra	d7,.ml
	movem.l	(sp)+,d2-d7/a2-a6
	rts

; --------------------------------------------------------------
; void herbe_blit(u8 *dst, const u8 *src, long lignes, long s) : (1 Mo, plaine.cpp PLAINE_1M) herbe derriere le mur,
; decalee de s (0-15) par le Blitter : 21 groupes par ligne (ruban du mur : 168 octets) depuis src (lignes de 42 groupes,
; 336 octets : la version 0, le motif repete) ; groupe j = (w[j] << s) | (w[j + 1] >> (16 - s)), comme fond_versions ;
; sans HOG (relance jusqu'a la fin : la liste d'affichage n'est pas retardee). (rmac calcule les expressions de gauche a
; droite, sans priorite : parentheses)
; --------------------------------------------------------------
HB_SRC_PAS	=	42*8
	.globl	_herbe_blit
_herbe_blit:
	movem.l	d2-d7/a2-a6,-(sp)
	move.l	ARGS(sp),a1			; a1 = destination
	move.l	ARGS+4(sp),a0			; a0 = source
	move.l	ARGS+8(sp),d5			; d5 = lignes
	beq	.hfin
	move.l	ARGS+12(sp),d4			; d4 = s
	lea	$ffff8a20.w,a6
	move.w	#8,(a6)				; $8a20 : pas source (un groupe)
	moveq	#-1,d0
	move.w	d0,8(a6)			; $8a28-$8a2c : masques de fin
	move.w	d0,10(a6)
	move.w	d0,12(a6)
	move.w	#8,14(a6)			; $8a2e : pas destination
	move.w	#RUBAN_LIGNE-((NG_FEN-1)*8),16(a6)	; $8a30 : ligne suivante
	move.w	#$0203,26(a6)			; $8a3a : HOP source, OP source
	tst.w	d4
	bne.s	.hd
	move.w	#HB_SRC_PAS-((NG_FEN-1)*8),2(a6)	; s = 0 : 21 lectures par ligne
	moveq	#0,d1
	bra.s	.hg
.hd:	move.w	#HB_SRC_PAS-(NG_FEN*8),2(a6)	; lecture d'avance (FXSR) : 22 lectures
	moveq	#16,d1
	sub.w	d4,d1
	or.w	#$80,d1				; FXSR + decalage 16 - s
.hg:	move.b	d1,29(a6)			; $8a3d : decalage
	move.w	#NG_FEN,22(a6)			; $8a36 : mots par ligne
	lea	4(a6),a4			; $8a24 : source (puis $8a32 : destination, $8a38 : lignes, $8a3c)
	subq.w	#1,d5
.hl:	moveq	#0,d3				; une ligne, les 4 plans : 4 transferts courts en HOG (~200 cycles :
.hp:	lea	(a0,d3.w),a3			;  la liste d'affichage n'est pas retardee, comme les objets)
	move.l	a3,(a4)
	lea	(a1,d3.w),a3
	move.l	a3,18(a6)
	move.w	#1,24(a6)
	move.b	#$c0,28(a6)			; HOG
	addq.w	#2,d3
	cmp.w	#8,d3
	bne.s	.hp
	lea	HB_SRC_PAS(a0),a0
	lea	RUBAN_LIGNE(a1),a1
	dbra	d5,.hl
.hfin:	movem.l	(sp)+,d2-d7/a2-a6
	rts

; --------------------------------------------------------------
; void herbe_2p_blit(u8 *dst, const u8 *src, long lignes, long s) : (MUR2P) comme herbe_blit pour l'herbe en 2 plans :
; source de 2 plans (42 groupes de 4 octets par ligne), plans 0-1 du ruban (plans 2-3, le mur : laisses) ; un plan a la
; fois, HOG une ligne par transfert (les adresses du Blitter avancent seules d'une ligne a l'autre)
; --------------------------------------------------------------
H2_SRC_PAS	=	42*4
	.globl	_herbe_2p_blit
_herbe_2p_blit:
	movem.l	d2-d7/a2-a6,-(sp)
	move.l	ARGS(sp),a1			; a1 = destination
	move.l	ARGS+4(sp),a0			; a0 = source
	move.l	ARGS+8(sp),d5			; d5 = lignes
	beq	h2b_fin
	move.l	ARGS+12(sp),d4			; d4 = s
	lea	$ffff8a20.w,a6
	move.w	#4,(a6)				; pas source (un groupe de 2 plans)
	moveq	#-1,d0
	move.w	d0,8(a6)			; masques de fin
	move.w	d0,10(a6)
	move.w	d0,12(a6)
	move.w	#8,14(a6)			; pas destination
	move.w	#RUBAN_LIGNE-((NG_FEN-1)*8),16(a6)
	move.w	#$0203,26(a6)			; copie
	move.w	#NG_FEN,22(a6)
	tst.w	d4
	bne.s	h2b_dec
	move.w	#H2_SRC_PAS-((NG_FEN-1)*4),2(a6)	; s = 0 : 21 lectures par ligne
	moveq	#0,d1
	bra.s	h2b_go
h2b_dec:
	move.w	#H2_SRC_PAS-(NG_FEN*4),2(a6)	; lecture d'avance (FXSR) : 22 lectures
	moveq	#16,d1
	sub.w	d4,d1
	or.w	#$80,d1
h2b_go:	move.b	d1,29(a6)
	lea	24(a6),a4			; nombre de lignes
	lea	28(a6),a5			; commande
	subq.w	#1,d5
	moveq	#1,d7				; plan 0, puis 1
h2b_plan:
	move.l	a0,4(a6)
	move.l	a1,18(a6)
	move.w	d5,d1
h2b_ligne:
	move.w	#1,(a4)
	move.b	#$c0,(a5)			; HOG
	dbra	d1,h2b_ligne
	addq.l	#2,a0
	addq.l	#2,a1
	dbra	d7,h2b_plan
h2b_fin:
	movem.l	(sp)+,d2-d7/a2-a6
	rts

; --------------------------------------------------------------
; void fond_2p_runs(const run2p_t *r, long n) : (PP2P, essai) comme herbe_2p_blit pour n suites de lignes (run2p_t :
; l destination, l source, w lignes, w decalage 0-15) : plans 0-1 du fond sous les arbres (plans 2-3, laisses)
; --------------------------------------------------------------
	.globl	_fond_2p_runs
_fond_2p_runs:
	movem.l	d2-d7/a2-a6,-(sp)
	move.l	ARGS(sp),a3			; a3 = suites
	move.l	ARGS+4(sp),d6
	subq.w	#1,d6
	bmi	f2r_fin
	lea	$ffff8a20.w,a6
	move.w	#4,(a6)				; pas source (un groupe de 2 plans)
	moveq	#-1,d0
	move.w	d0,8(a6)			; masques de fin
	move.w	d0,10(a6)
	move.w	d0,12(a6)
	move.w	#8,14(a6)			; pas destination
	move.w	#RUBAN_LIGNE-((NG_FEN-1)*8),16(a6)
	move.w	#$0203,26(a6)			; copie
	move.w	#NG_FEN,22(a6)
	lea	24(a6),a4			; nombre de lignes
	lea	28(a6),a5			; commande
	moveq	#1,d2
	move.b	#$c0,d3				; HOG
f2r_suite:
	move.l	(a3)+,a1			; destination
	move.l	(a3)+,a0			; source
	move.w	(a3)+,d5			; lignes
	subq.w	#1,d5
	move.w	(a3)+,d4			; decalage
	bne.s	f2r_dec
	move.w	#H2_SRC_PAS-((NG_FEN-1)*4),2(a6)	; 0 : 21 lectures par ligne
	moveq	#0,d1
	bra.s	f2r_go
f2r_dec:
	move.w	#H2_SRC_PAS-(NG_FEN*4),2(a6)	; lecture d'avance (FXSR) : 22 lectures
	moveq	#16,d1
	sub.w	d4,d1
	or.w	#$80,d1
f2r_go:	move.b	d1,29(a6)
	moveq	#1,d7				; plan 0, puis 1
f2r_plan:
	move.l	a0,4(a6)
	move.l	a1,18(a6)
	move.w	d5,d1
	move.w	d5,d0				; (par paquets de 4 lignes : la moitie du dbra et de ses attentes)
	addq.w	#1,d0
	lsr.w	#2,d0
	beq.s	f2r_reste
	subq.w	#1,d0
f2r_quatre:
	REPT	4
	move.w	d2,(a4)
	move.b	d3,(a5)
	ENDR
	dbra	d0,f2r_quatre
f2r_reste:
	addq.w	#1,d1
	and.w	#3,d1
	beq.s	f2r_fait
	subq.w	#1,d1
f2r_ligne:
	move.w	d2,(a4)
	move.b	d3,(a5)
	dbra	d1,f2r_ligne
f2r_fait:
	addq.l	#2,a0
	addq.l	#2,a1
	dbra	d7,f2r_plan
	dbra	d6,f2r_suite
f2r_fin:
	movem.l	(sp)+,d2-d7/a2-a6
	rts

; void boucle_etalon(long n) : n x dbra (12 cycles par tour sur le bus du ST) : mesure de la part
; du processeur prise par les interruptions (son, liste d'affichage)
	.globl	_boucle_etalon
_boucle_etalon:
	move.l	4(sp),d0
	move.l	d0,d1
	swap	d1
.be:	dbra	d0,.be
	dbra	d1,.be
	rts

; --------------------------------------------------------------
; void retoucher_lignes(long w0, const u8 *mode, ligne_t *lg, u32 *plans, const u16 *code_saut, const u32 *plan_vide,
;                       long n)
;   n lignes : une ligne en mode A (0) a son plan retouche pour la fenetre w0 (groupes w0 a w0 + 20) dans son
;   plan du monde (plaine.cpp, ligne_t, info_t) : mots retouches pour la fenetre precedente remis, curseurs deplaces,
;   entree de gauche et de droite rognees, fin de ligne apres ; plans[ligne] = premiere entree. Ligne B : plan_vide
;   (sa retouche reste en place jusqu'a son prochain usage).
; --------------------------------------------------------------
	.globl	_retoucher_lignes

LG_PSE	=	0			; u32 * : entree de gauche (dans les adresses de code)
LG_PSI	=	4			; info_t * : son info
LG_PEE	=	8			; entree de droite
LG_PEI	=	12
LG_SG	=	16			; w : premier groupe de l'entree de gauche
LG_EG	=	18			; w : premier groupe de l'entree de droite
LG_V	=	20			; 3 longs : mots d'origine (gauche, droite, apres la droite)
LG_CT1	=	32			; u32 * : morceaux des demi-tuiles, variante 1 (groupe 0) de cette ligne
LG_CT2	=	36			; variante 2 (groupe 1)
LG_RET	=	40			; w : retouche en place
LG_TAILLE =	44
; info_t : +0 w groupes, +2 w tuile * 100 (X), +4 octet genre (0 recopie, 1 saut, 2 morceau) ; 8 octets

; adresse d'une suite de d3 groupes (1-21) de genre d1.b (0 recopie, 1 saut) -> d3, par la table d5 (sans
; branchement : ~35 cycles de moins qu'un sous-programme) ; \1 : registre d'adresse libre
	.macro	adr_suite
	lsl.w	#3,d3
	and.w	#1,d1
	add.w	d1,d1
	add.w	d1,d1
	add.w	d1,d3
	move.l	d5,\1
	move.l	(\1,d3.w),d3
	.endm

_retoucher_lignes:
	movem.l	d2-d7/a2-a6,-(sp)
	move.l	ARGS(sp),d7			; d7 = w0
	move.l	ARGS+4(sp),a5			; a5 = modes
	move.l	ARGS+8(sp),a6			; a6 = ligne
	move.l	ARGS+12(sp),a4			; a4 = plans
	move.l	ARGS+16(sp),d5			; d5 = table des suites : [n 0-21][genre 0 recopie, 1 saut] adresses
	moveq	#NG_FEN-1,d6
	add.w	d7,d6				; d6 = dernier groupe de la fenetre
	move.l	ARGS+24(sp),d4
	subq.w	#1,d4
	bmi	.rl_fin
.rl_ligne:
	tst.b	(a5)+
	beq.s	.rl_a
	move.l	ARGS+20(sp),(a4)+		; ligne B : plan vide
	lea	LG_TAILLE(a6),a6
	dbra	d4,.rl_ligne
	bra	.rl_fin
.rl_a:
	movem.l	(a6),a0-a3			; curseurs
	movem.w	LG_SG(a6),d0/d2
.rl_sav:					; gauche : entree qui contient w0 (les curseurs ne lisent que les infos)
	move.w	(a1),d1
	add.w	d0,d1
	cmp.w	d7,d1
	bgt.s	.rl_sar
	move.w	d1,d0
	addq.l	#4,a0
	addq.l	#8,a1
	bra.s	.rl_sav
.rl_sar:
	cmp.w	d7,d0
	ble.s	.rl_eav
	subq.l	#4,a0
	subq.l	#8,a1
	sub.w	(a1),d0
	bra.s	.rl_sar
.rl_eav:					; droite : entree qui contient w0 + 20
	move.w	(a3),d1
	add.w	d2,d1
	cmp.w	d6,d1
	bgt.s	.rl_ear
	move.w	d1,d2
	addq.l	#4,a2
	addq.l	#8,a3
	bra.s	.rl_eav
.rl_ear:
	cmp.w	d6,d2
	ble.s	.rl_eok
	subq.l	#4,a2
	subq.l	#8,a3
	sub.w	(a3),d2
	bra.s	.rl_ear
.rl_eok:
	tst.w	LG_RET(a6)
	beq.s	.rl_neuf
	cmp.l	LG_PSE(a6),a0			; memes entrees qu'avant : seules les valeurs rognees changent
	bne.s	.rl_remet
	cmp.l	LG_PEE(a6),a2
	beq.s	.rl_meme
.rl_remet:					; sinon remettre les mots d'origine des anciennes entrees
	move.l	a5,d1
	move.l	LG_PEE(a6),a5
	move.l	LG_V+8(a6),4(a5)
	move.l	LG_V+4(a6),(a5)
	move.l	LG_PSE(a6),a5
	move.l	LG_V(a6),(a5)
	move.l	d1,a5
.rl_neuf:
	move.l	(a0),LG_V(a6)			; mots d'origine des nouvelles
	move.l	(a2),LG_V+4(a6)
	move.l	4(a2),LG_V+8(a6)
	move.l	#_code_fin_ligne2,4(a2)
	move.w	#1,LG_RET(a6)
	movem.l	a0-a3,(a6)
.rl_meme:
	movem.w	d0/d2,LG_SG(a6)
	neg.w	d0
	add.w	d7,d0				; d0 = groupes rognes a gauche
	add.w	(a3),d2
	subq.w	#1,d2
	sub.w	d6,d2				; d2 = groupes rognes a droite
	cmp.l	a0,a2
	bne.s	.rl_deux
	move.w	(a1),d3				; une seule suite : n - gauche - droite
	sub.w	d0,d3
	sub.w	d2,d3
	move.b	4(a1),d1
	adr_suite	a1
	move.l	d3,(a0)
	bra.s	.rl_bout
.rl_deux:
	move.l	LG_V(a6),d3			; gauche : d'origine, ou rognee
	tst.w	d0
	beq.s	.rl_g
	move.b	4(a1),d1
	cmp.b	#2,d1
	bne.s	.rl_gs
	moveq	#0,d3				; morceau : demi-tuile (groupe 1)
	move.w	2(a1),d3
	move.l	LG_CT2(a6),a1
	move.l	(a1,d3.l),d3
	bra.s	.rl_g
.rl_gs:	move.w	(a1),d3
	sub.w	d0,d3
	adr_suite	a1
.rl_g:	move.l	d3,(a0)
	move.l	LG_V+4(a6),d3			; droite
	tst.w	d2
	beq.s	.rl_d
	move.b	4(a3),d1
	cmp.b	#2,d1
	bne.s	.rl_ds
	moveq	#0,d3				; morceau : demi-tuile (groupe 0)
	move.w	2(a3),d3
	move.l	LG_CT1(a6),a3
	move.l	(a3,d3.l),d3
	bra.s	.rl_d
.rl_ds:	move.w	(a3),d3
	sub.w	d2,d3
	adr_suite	a3
.rl_d:	move.l	d3,(a2)
.rl_bout:
	move.l	a0,(a4)+
	lea	LG_TAILLE(a6),a6
	dbra	d4,.rl_ligne
.rl_fin:
	movem.l	(sp)+,d2-d7/a2-a6
	rts
