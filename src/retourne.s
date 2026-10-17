*=======================================================*
*	(1 Mo) image retournee du heros, fabriquee au dessin (plaine.cpp heros_retourne) : les deux boucles, en
*	assembleur (en C : ~1 VBL par changement d'image en marchant a gauche, PLAINEFG). Un mot retourne = ses deux
*	octets echanges, chacun retourne par la table rev8 (256 octets) : lus a l'envers octet par octet, ecrits a
*	l'endroit.
*-------------------------------------------------------*

	.globl	_retourner_masque
	.globl	_retourner_plans

	.text

; --------------------------------------------------------------
; void retourner_masque(const u16 *ms, u16 *md, u32 w, u32 h, const u8 *rev8)
; lignes de w + 2 mots : md[0] = md[w + 1] = 0, md[1 + i] = mot retourne de ms[w - i]
; --------------------------------------------------------------
_retourner_masque:
	movem.l	d2-d4/a2-a3,-(sp)
	movem.l	24(sp),a0/a1			; ms, md
	movem.l	32(sp),d2/d3			; w, h
	move.l	40(sp),a2			; rev8
	moveq	#0,d1				; (index : octet bas seul)
	move.w	d2,d4
	add.w	d4,d4				; octets du milieu de la ligne
	subq.w	#1,d3
	bmi.s	.fin
.ligne:	clr.w	(a1)+
	lea	2(a0,d4.w),a3			; apres le dernier mot du milieu
	move.w	d4,d0
	subq.w	#1,d0
.o:	move.b	-(a3),d1
	move.b	(a2,d1.w),(a1)+
	dbra	d0,.o
	clr.w	(a1)+
	lea	4(a0,d4.w),a0			; ligne suivante
	dbra	d3,.ligne
.fin:	movem.l	(sp)+,d2-d4/a2-a3
	rts

; --------------------------------------------------------------
; void retourner_plans(const u16 *ps, u16 *pd, u32 w, u32 h, const u8 *rev8)
; lignes de w groupes de 4 mots (plans) : groupe i = groupe w - 1 - i de la source, chaque mot retourne
; --------------------------------------------------------------
_retourner_plans:
	movem.l	d2-d4/a2-a3,-(sp)
	movem.l	24(sp),a0/a1			; ps, pd
	movem.l	32(sp),d2/d3			; w, h
	move.l	40(sp),a2			; rev8
	moveq	#0,d1
	move.w	d2,d4
	lsl.w	#3,d4				; octets par ligne
	subq.w	#1,d3
	bmi.s	.fin
	subq.w	#1,d2
.ligne:	lea	-8(a0,d4.w),a3			; dernier groupe de la ligne
	move.w	d2,d0
.groupe:	move.b	1(a3),d1			; plan 0 : octet bas puis haut
	move.b	(a2,d1.w),(a1)+
	move.b	(a3),d1
	move.b	(a2,d1.w),(a1)+
	move.b	3(a3),d1			; plan 1
	move.b	(a2,d1.w),(a1)+
	move.b	2(a3),d1
	move.b	(a2,d1.w),(a1)+
	move.b	5(a3),d1			; plan 2
	move.b	(a2,d1.w),(a1)+
	move.b	4(a3),d1
	move.b	(a2,d1.w),(a1)+
	move.b	7(a3),d1			; plan 3
	move.b	(a2,d1.w),(a1)+
	move.b	6(a3),d1
	move.b	(a2,d1.w),(a1)+
	subq.l	#8,a3
	dbra	d0,.groupe
	adda.w	d4,a0
	dbra	d3,.ligne
.fin:	movem.l	(sp)+,d2-d4/a2-a3
	rts
