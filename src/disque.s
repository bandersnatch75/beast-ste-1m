*=======================================================*
*	Version disquettes (docs/disquettes.md) : changement de disquette dans le lecteur A:. Le TOS repere un
*	changement par son VBL (flopvbl, ligne de protection en ecriture), qui ne tourne pas pendant le jeu (le VBL
*	est celui d'AGT) : le GEMDOS garderait le repertoire et la FAT de la disquette precedente. disque_changement
*	lui fait croire a un changement certain (methode de l'Atari Compendium, "forcing a media change") :
*	hdv_mediach repond 2 (change) pour A:, hdv_rw -14 (E_CHNG), hdv_bpb remet les vecteurs et appelle le vrai ;
*	un Dfree sur A: declenche la relecture. A appeler en superviseur.
*-------------------------------------------------------*

	.globl	_disque_changement

hdv_bpb		=	$472
hdv_rw		=	$476
hdv_mediach	=	$47e

	.text

; --------------------------------------------------------------
; void disque_changement() : le GEMDOS relira la disquette du lecteur A: a son prochain acces
; --------------------------------------------------------------
_disque_changement:
	movem.l	d2/a2,-(sp)
	move.l	hdv_bpb.w,ancien_bpb
	move.l	hdv_rw.w,ancien_rw
	move.l	hdv_mediach.w,ancien_mch
	move.l	#nouveau_bpb,hdv_bpb.w
	move.l	#nouveau_rw,hdv_rw.w
	move.l	#nouveau_mch,hdv_mediach.w
	move.w	#1,-(sp)			; Dfree(tampon, lecteur 1 = A:)
	pea	dfree_tampon
	move.w	#$36,-(sp)
	trap	#1
	addq.l	#8,sp
	move.l	ancien_bpb,hdv_bpb.w		; (deja remis par nouveau_bpb si le GEMDOS l'a appele)
	move.l	ancien_rw,hdv_rw.w
	move.l	ancien_mch,hdv_mediach.w
	movem.l	(sp)+,d2/a2
	rts

nouveau_mch:
	tst.w	4(sp)				; lecteur A: ?
	bne.s	.autre
	moveq	#2,d0				; change
	rts
.autre:	move.l	ancien_mch,-(sp)
	rts

nouveau_rw:					; Rwabs(rwflag.w, buf.l, count.w, recno.w, dev.w)
	tst.w	14(sp)
	bne.s	.autre
	moveq	#-14,d0				; E_CHNG
	rts
.autre:	move.l	ancien_rw,-(sp)
	rts

nouveau_bpb:
	move.l	ancien_bpb,hdv_bpb.w
	move.l	ancien_rw,hdv_rw.w
	move.l	ancien_mch,hdv_mediach.w
	move.l	ancien_bpb,-(sp)
	rts

	.bss
ancien_bpb:	ds.l	1
ancien_rw:	ds.l	1
ancien_mch:	ds.l	1
dfree_tampon:	ds.l	4
