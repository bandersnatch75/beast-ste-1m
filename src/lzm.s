*=======================================================*
*	Fichiers compresses (docs/fichiers-ste.md) : decompression lzm et versions decalees du fond
*
*	Format lzm (tools-c/lzm.c, variante en mots de lzb de beast-falcon) : "LZM1", taille decompressee U
*	(paire), ecart D, puis des sequences : jeton (mot : octet haut L, mots litteraux ; octet bas M, copie
*	de M + 2 mots), si 255 : mots ajoutes tant qu'ils valent 65535 ; les L mots ; distance (mot, en mots) ;
*	la copie (peut se recouvrir). Sur place : le flux est lu en destination + D (la sortie ne rattrape
*	jamais la lecture). Tout est en mots, donc aligne (68000) : copies courtes (32 mots au plus) par saut dans
*	une chaine de move.w, longues par mots longs deroules par 8 (entree au milieu : reste d'abord).
*-------------------------------------------------------*

	.globl	_lzm_depack
	.globl	_fond_versions
	.globl	_fond_versions_pas
	.globl	_fond_version_une

	.text

; --------------------------------------------------------------
; void lzm_depack(const u8 *flux, u8 *dest, u32 taille)
; --------------------------------------------------------------
_lzm_depack:
	movem.l	d2-d7/a2-a4,-(sp)
	move.l	40(sp),a0			; a0 = flux
	move.l	44(sp),a1			; a1 = sortie
	move.l	a1,a2
	add.l	48(sp),a2			; a2 = fin de la sortie
	moveq	#0,d2
	moveq	#0,d4
	moveq	#-1,d5				; (65535 : longueur continuee)
.seq:	moveq	#0,d1
	move.b	(a0)+,d1			; jeton : L (mots litteraux)
	moveq	#0,d0
	move.b	(a0)+,d0			; M (copie de M + 2 mots)
	tst.w	d1
	beq.s	.copie
	cmp.w	#32,d1
	bhi	.lgrand
	add.w	d1,d1				; 1-32 mots : dans la chaine de move.w
	neg.w	d1
	jmp	.lch(pc,d1.w)
	move.w	(a0)+,(a1)+
	move.w	(a0)+,(a1)+
	move.w	(a0)+,(a1)+
	move.w	(a0)+,(a1)+
	move.w	(a0)+,(a1)+
	move.w	(a0)+,(a1)+
	move.w	(a0)+,(a1)+
	move.w	(a0)+,(a1)+
	move.w	(a0)+,(a1)+
	move.w	(a0)+,(a1)+
	move.w	(a0)+,(a1)+
	move.w	(a0)+,(a1)+
	move.w	(a0)+,(a1)+
	move.w	(a0)+,(a1)+
	move.w	(a0)+,(a1)+
	move.w	(a0)+,(a1)+
	move.w	(a0)+,(a1)+
	move.w	(a0)+,(a1)+
	move.w	(a0)+,(a1)+
	move.w	(a0)+,(a1)+
	move.w	(a0)+,(a1)+
	move.w	(a0)+,(a1)+
	move.w	(a0)+,(a1)+
	move.w	(a0)+,(a1)+
	move.w	(a0)+,(a1)+
	move.w	(a0)+,(a1)+
	move.w	(a0)+,(a1)+
	move.w	(a0)+,(a1)+
	move.w	(a0)+,(a1)+
	move.w	(a0)+,(a1)+
	move.w	(a0)+,(a1)+
	move.w	(a0)+,(a1)+
.lch:	cmp.l	a2,a1
	bhs	.fin
.copie:	move.w	(a0)+,d2			; distance (mots)
	move.l	a1,a3
	sub.l	d2,a3
	sub.l	d2,a3
	cmp.w	#32,d0
	bhi	.mgrand
	addq.w	#2,d0				; 2-34 mots (recouvrement possible : mot par mot)
	add.w	d0,d0
	neg.w	d0
	jmp	.mch(pc,d0.w)
	move.w	(a3)+,(a1)+
	move.w	(a3)+,(a1)+
	move.w	(a3)+,(a1)+
	move.w	(a3)+,(a1)+
	move.w	(a3)+,(a1)+
	move.w	(a3)+,(a1)+
	move.w	(a3)+,(a1)+
	move.w	(a3)+,(a1)+
	move.w	(a3)+,(a1)+
	move.w	(a3)+,(a1)+
	move.w	(a3)+,(a1)+
	move.w	(a3)+,(a1)+
	move.w	(a3)+,(a1)+
	move.w	(a3)+,(a1)+
	move.w	(a3)+,(a1)+
	move.w	(a3)+,(a1)+
	move.w	(a3)+,(a1)+
	move.w	(a3)+,(a1)+
	move.w	(a3)+,(a1)+
	move.w	(a3)+,(a1)+
	move.w	(a3)+,(a1)+
	move.w	(a3)+,(a1)+
	move.w	(a3)+,(a1)+
	move.w	(a3)+,(a1)+
	move.w	(a3)+,(a1)+
	move.w	(a3)+,(a1)+
	move.w	(a3)+,(a1)+
	move.w	(a3)+,(a1)+
	move.w	(a3)+,(a1)+
	move.w	(a3)+,(a1)+
	move.w	(a3)+,(a1)+
	move.w	(a3)+,(a1)+
	move.w	(a3)+,(a1)+
	move.w	(a3)+,(a1)+
.mch:	cmp.l	a2,a1
	blo	.seq
	bra	.fin
.lgrand:
	cmp.w	#255,d1
	bne.s	.lit
.lext:	move.w	(a0)+,d4			; L = 255 + mots ajoutes
	add.l	d4,d1
	cmp.w	d5,d4
	beq.s	.lext
.lit:	lsr.l	#1,d1				; litteraux : mot impair d'abord, puis mots longs
	bcc.s	.lp
	move.w	(a0)+,(a1)+
.lp:	moveq	#7,d3
	and.w	d1,d3
	lsr.l	#3,d1
	add.w	d3,d3
	neg.w	d3
	jmp	.le(pc,d3.w)
.lb:	move.l	(a0)+,(a1)+
	move.l	(a0)+,(a1)+
	move.l	(a0)+,(a1)+
	move.l	(a0)+,(a1)+
	move.l	(a0)+,(a1)+
	move.l	(a0)+,(a1)+
	move.l	(a0)+,(a1)+
	move.l	(a0)+,(a1)+
.le:	subq.l	#1,d1
	bcc.s	.lb
	cmp.l	a2,a1
	blo	.copie
	bra	.fin
.mgrand:
	move.l	d0,d1
	cmp.w	#255,d1
	bne.s	.m
.mext:	move.w	(a0)+,d4
	add.l	d4,d1
	cmp.w	d5,d4
	beq.s	.mext
.m:	addq.l	#2,d1
	cmp.w	#1,d2
	beq.s	.r1
	lsr.l	#1,d1				; distance >= 2 mots : mots longs
	bcc.s	.mp
	move.w	(a3)+,(a1)+
.mp:	moveq	#7,d3
	and.w	d1,d3
	lsr.l	#3,d1
	add.w	d3,d3
	neg.w	d3
	jmp	.me(pc,d3.w)
.mb:	move.l	(a3)+,(a1)+
	move.l	(a3)+,(a1)+
	move.l	(a3)+,(a1)+
	move.l	(a3)+,(a1)+
	move.l	(a3)+,(a1)+
	move.l	(a3)+,(a1)+
	move.l	(a3)+,(a1)+
	move.l	(a3)+,(a1)+
.me:	subq.l	#1,d1
	bcc.s	.mb
	cmp.l	a2,a1
	blo	.seq
	bra.s	.fin
.r1:	move.w	(a3),d3				; distance 1 mot : le mot precedent, repete
	move.w	d3,d6
	swap	d3
	move.w	d6,d3
	lsr.l	#1,d1
	bcc.s	.rp
	move.w	d3,(a1)+
.rp:	moveq	#7,d6
	and.w	d1,d6
	lsr.l	#3,d1
	add.w	d6,d6
	neg.w	d6
	jmp	.re(pc,d6.w)
.rb:	move.l	d3,(a1)+
	move.l	d3,(a1)+
	move.l	d3,(a1)+
	move.l	d3,(a1)+
	move.l	d3,(a1)+
	move.l	d3,(a1)+
	move.l	d3,(a1)+
	move.l	d3,(a1)+
.re:	subq.l	#1,d1
	bcc.s	.rb
	cmp.l	a2,a1
	blo	.seq
.fin:	movem.l	(sp)+,d2-d7/a2-a4
	rts

; --------------------------------------------------------------
; void fond_versions(u8 *fond, u32 lignes, u32 pas_ligne, u32 pas_version)
; Versions 1-15 du fond a partir de la version 0 (fond : version 0, ligne 0 ; lignes de 40 groupes de
; 4 plans entrelaces, le motif se repete : w[40] = w[0]) : version s, groupe j, plan p =
; (w[j] << s) | (w[j + 1] >> (16 - s)). Groupes 0-38 par le Blitter (decalage 16 - s, lecture
; d'avance : le premier mot ecrit vient de w[0]:w[1]), groupe 39 par le 68000.
; --------------------------------------------------------------
BLT	=	$ffff8a20

; void fond_versions_pas(u8 *fond, u32 lignes, u32 pas_ligne, u32 pas_version, u32 pas) : versions de decalage pas,
; 2 pas, ... < 16 seulement, l'une apres l'autre (pas_version entre deux) : fond reduit (plaine.cpp, FOND_V)
_fond_versions_pas:
	move.w	22(sp),fv_pas
	clr.w	fv_une
	bra.s	fv_debut
; void fond_version_une(u8 *fond, u32 lignes, u32 pas_ligne, u32 ecart, u32 s) : la seule version de decalage s (1-15),
; ecrite a fond + ecart (memes pas de ligne) : fond ancre (plaine.cpp, PLAINE_1M)
_fond_version_une:
	move.w	22(sp),fv_pas
	move.w	#1,fv_une
	bra.s	fv_debut
_fond_versions:
	move.w	#1,fv_pas
	clr.w	fv_une
fv_debut:
	movem.l	d2-d7/a2-a6,-(sp)
	move.l	48(sp),a0			; a0 = version 0
	move.l	52(sp),d5			; d5 = lignes
	move.l	56(sp),d6			; d6 = pas d'une ligne
	move.l	60(sp),d7			; d7 = pas d'une version
	lea	BLT.w,a6
	move.w	#8,(a6)				; $8a20 : pas source (un groupe)
	move.w	d6,d0
	sub.w	#39*8,d0
	move.w	d0,2(a6)			; $8a22 : de w[39] a w[0] de la ligne suivante
	moveq	#-1,d0
	move.w	d0,8(a6)			; $8a28-$8a2c : masques
	move.w	d0,10(a6)
	move.w	d0,12(a6)
	move.w	#8,14(a6)			; $8a2e : pas destination
	move.w	d6,d0
	sub.w	#38*8,d0
	move.w	d0,16(a6)			; $8a30 : de j = 38 a j = 0 de la ligne suivante
	move.w	#$0203,26(a6)			; $8a3a : HOP source, OP source
	move.w	fv_pas,d4			; d4 = s
	move.l	a0,a2
.ver:	add.l	d7,a2				; a2 = version s
	moveq	#0,d3				; d3 = 2 x plan
.plan:	move.w	#39,22(a6)			; $8a36 : mots par ligne
	lea	(a0,d3.w),a3
	move.l	a3,4(a6)			; $8a24 : source
	lea	(a2,d3.w),a3
	move.l	a3,18(a6)			; $8a32 : destination
	moveq	#16,d0
	sub.w	d4,d0
	or.w	#$80,d0				; lecture d'avance (FXSR) + decalage 16 - s
	move.b	d0,29(a6)			; $8a3d
	move.w	d5,d2				; ligne par ligne, bus garde (HOG ; ~320 cycles : les interruptions passent
	subq.w	#1,d2				;  entre deux) ; les adresses continuent. Avant le 2026-12-15 : tout le plan
	lea	24(a6),a4			;  sans HOG, relance par bset : plans decales sur de vrais STE et Mega STE
	moveq	#1,d0
.lig:	move.w	d0,(a4)				; $8a38 : une ligne
	move.b	#$c0,4(a4)			; $8a3c : depart
	nop
	dbra	d2,.lig
	addq.w	#2,d3
	cmp.w	#8,d3
	bne.s	.plan
	move.l	a0,a3				; groupe 39 : (w[39] : w[0]) << s
	move.l	a2,a4
	move.w	d5,d2
	subq.w	#1,d2
.l39:	moveq	#3,d1
	move.l	a3,a1
	move.l	a4,a5
.p39:	move.w	39*8(a1),d0
	swap	d0
	move.w	(a1)+,d0
	lsl.l	d4,d0
	swap	d0
	move.w	d0,39*8(a5)
	addq.l	#2,a5
	dbra	d1,.p39
	add.l	d6,a3
	add.l	d6,a4
	dbra	d2,.l39
	tst.w	fv_une
	bne.s	.fini
	add.w	fv_pas,d4
	cmp.w	#16,d4
	blo	.ver
.fini:
	movem.l	(sp)+,d2-d7/a2-a6
	rts

	.bss
fv_pas:	ds.w	1
fv_une:	ds.w	1
