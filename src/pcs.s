*=======================================================*
*	Affichage PhotoChrome (PCS v6, STE, 416 px de large) : d'apres le module de dml dans AGT
*	(agtsys/m68k/ste/dispv6.s et ste/b416c52.s, non modifies), adapte au jeu :
*	- N lignes (au plus PCS_LIGNES_MAX : pas d'ouverture de la bordure basse) ; il reste ~80
*	  lignes de temps libre par trame (bordure du haut avant le Timer A, bas de l'ecran) ;
*	- la VBL appelle _pcs_suite (le son : son_vbl), interrompue par le Timer A qui fait
*	  l'affichage (le VBL est au niveau 4, le MFP au niveau 6) ;
*	- image, palettes et nombre de lignes changes a la VBL suivante (_pcs_montrer) ; sans image :
*	  ecran noir (pas de Timer A) ;
*	- clavier et joystick lus par scrutation de l'ACIA (_pcs_entree) : son interruption est coupee
*	  pendant l'affichage (elle retarderait le Timer A : image cassee).
*	Par ligne : 3 palettes de 14 couleurs (0-13) copiees par le Blitter (mode HOG) pendant la
*	ligne, et 10 couleurs (6-15) ecrites par le 68000 a la fin de la ligne precedente.
*	Donnees (tools-py/make_pcs.py) : image = 160 octets, puis 224 octets par ligne (416 px :
*	26 groupes de 16 px, puis 16 octets caches) ; palettes Blitter : 42 mots par ligne ;
*	palettes 68000 : 10 mots (avant la ligne 0), puis 10 mots par ligne.
*	Appels C : pcs_ouvrir() ; pcs_montrer(image, bch, cch, lignes) ; pcs_entree() ;
*	pcs_fermer(). Le programme tourne en superviseur (la routine d'affichage se sert de l'USP).
*-------------------------------------------------------*

	.globl	_pcs_ouvrir
	.globl	_pcs_fermer
	.globl	_pcs_montrer
	.globl	_pcs_entree
	.globl	_pcs_vbls
	.globl	_pcs_suite
	.globl	_pcs_sauts
	.globl	_bMegaSTE			; (AGT, sys.s : cookie _MCH = $00010010, lu par SYS_Configure)

	include	"tburn.s"			; (AGT : macros d'attente au cycle pres)

HAUT_OUVERT	=	0			; 1 : bordure haute ouverte (dispv6.s : 226 lignes de plus haut,
					;  invisibles dans une fenetre sans bordures et sur bien des
					;  televiseurs) ; 0 : la zone normale (lignes 63-262 de la trame)
	.if	HAUT_OUVERT
PCS_LIGNES_MAX	=	226			; lignes avant la bordure basse (227 dans dispv6.s)
PCS_TA		=	97			; Timer A : juste avant la ligne de la bordure haute
	.else
PCS_LIGNES_MAX	=	199			; ligne 63 : celle de la synchronisation (160 octets, noire),
PCS_TA		=	120			;  puis 199 lignes ; Timer A avant la ligne 63 (mesure), la synchronisation
	.endif					;  attend le debut de l'affichage

	.text

; --------------------------------------------------------------
; void pcs_ouvrir() : sauve l'etat de la machine, installe VBL, HBL et Timer A ; ecran noir
; --------------------------------------------------------------
_pcs_ouvrir:
	movem.l	d2-d7/a2-a6,-(sp)
	clr.l	pc6_suivante
	clr.l	pc6_image
	clr.l	pc6_actif
	clr.w	pc6_son_occupe
	clr.w	pc6_retard
	move	#$2700,sr
	lea	pc6_etat,a0
	move.l	usp,a1
	move.l	a1,(a0)+
	move.l	$68.w,(a0)+
	move.l	$70.w,(a0)+
	move.l	$134.w,(a0)+
	move.b	$ffff820a.w,(a0)+
	move.b	$ffff8260.w,(a0)+
	move.b	$ffff820d.w,(a0)+
	move.b	$ffff8201.w,(a0)+
	move.b	$ffff8203.w,(a0)+
	move.b	$ffff8265.w,(a0)+
	move.b	$ffff820f.w,(a0)+
	clr.b	(a0)+
	movem.l	$ffff8240.w,d0-d7
	movem.l	d0-d7,(a0)
	lea	32(a0),a0
	move.w	$ffff8a20.w,(a0)+		; Blitter
	move.w	$ffff8a22.w,(a0)+
	move.w	$ffff8a28.w,(a0)+
	move.w	$ffff8a2a.w,(a0)+
	move.w	$ffff8a2c.w,(a0)+
	move.w	$ffff8a2e.w,(a0)+
	move.w	$ffff8a30.w,(a0)+
	move.w	$ffff8a36.w,(a0)+
	move.b	$ffff8a3a.w,(a0)+
	move.b	$ffff8a3b.w,(a0)+
	move.b	$ffff8a3d.w,(a0)+
	clr.b	(a0)+
	move.b	$fffffa07.w,(a0)+		; MFP
	move.b	$fffffa09.w,(a0)+
	move.b	$fffffa13.w,(a0)+
	move.b	$fffffa15.w,(a0)+
	move.b	$fffffa19.w,(a0)+
	move.b	$fffffa1b.w,(a0)+

	moveq	#0,d0				; ecran noir
	lea	$ffff8240.w,a0
	moveq	#7,d1
.n:	move.l	d0,(a0)+
	dbra	d1,.n
	move.b	#2,$ffff820a.w			; 50 Hz
	clr.b	$ffff8260.w			; basse resolution
	clr.b	$ffff8265.w
	clr.b	$ffff820f.w
	move.w	#2,$ffff8a20.w			; Blitter : 14 mots par "ligne" vers les couleurs 0-13
	move.w	#2,$ffff8a22.w
	move.w	#-1,$ffff8a28.w
	move.w	#-1,$ffff8a2a.w
	move.w	#-1,$ffff8a2c.w
	move.w	#2,$ffff8a2e.w
	move.w	#-26,$ffff8a30.w
	move.w	#14,$ffff8a36.w
	move.b	#2,$ffff8a3a.w
	move.b	#3,$ffff8a3b.w
	clr.b	$ffff8a3d.w
	move.l	#$ffff8240,$ffff8a32.w
	clr.b	$fffffa1b.w			; Timer B arrete
	clr.b	$fffffa19.w			; Timer A arrete
	clr.b	$fffffa07.w			; seul le Timer A (ni ACIA, ni Timer B, C...)
	clr.b	$fffffa09.w
	move.l	#pc6_hbl,$68.w
	move.l	#pc6_vbl,$70.w
	move.l	#pc6_timera,$134.w		; Timer A : la routine du STE, ou celle du Mega STE
	tst.b	_bMegaSTE
	beq.s	.ste
	move.l	#pc6_timera_mste,$134.w
	move.b	$ffff8e21.w,pc6_vitesse		; affichage au cycle pres : Mega STE a 8 MHz, sans cache
	clr.b	$ffff8e21.w			;  (le jeu le met a 16 MHz, liste_mste ; remis par pcs_fermer)
.ste:
	bset	#5,$fffffa07.w
	bset	#5,$fffffa13.w
	clr.w	pc6_cle_prec
	move.w	#$2300,sr
	movem.l	(sp)+,d2-d7/a2-a6
	rts

; --------------------------------------------------------------
; void pcs_fermer() : remet l'etat sauve (palette noire : la suite la reecrit)
; --------------------------------------------------------------
_pcs_fermer:
	movem.l	d2-d7/a2-a6,-(sp)
	move	#$2700,sr
	tst.b	_bMegaSTE
	beq.s	.ste
	move.b	pc6_vitesse,$ffff8e21.w		; vitesse du Mega STE d'avant pcs_ouvrir
.ste:
	clr.b	$fffffa19.w
	bclr	#5,$fffffa0f.w
	lea	pc6_etat,a0
	move.l	(a0)+,a1
	move.l	a1,usp
	move.l	(a0)+,$68.w
	move.l	(a0)+,$70.w
	move.l	(a0)+,$134.w
	move.b	(a0)+,$ffff820a.w
	move.b	(a0)+,$ffff8260.w
	move.b	(a0)+,$ffff820d.w
	move.b	(a0)+,$ffff8201.w
	move.b	(a0)+,$ffff8203.w
	move.b	(a0)+,$ffff8265.w
	move.b	(a0)+,$ffff820f.w
	addq.l	#1,a0
	moveq	#0,d0				; palette noire
	lea	$ffff8240.w,a1
	moveq	#7,d1
.n:	move.l	d0,(a1)+
	dbra	d1,.n
	lea	32(a0),a0
	move.w	(a0)+,$ffff8a20.w
	move.w	(a0)+,$ffff8a22.w
	move.w	(a0)+,$ffff8a28.w
	move.w	(a0)+,$ffff8a2a.w
	move.w	(a0)+,$ffff8a2c.w
	move.w	(a0)+,$ffff8a2e.w
	move.w	(a0)+,$ffff8a30.w
	move.w	(a0)+,$ffff8a36.w
	move.b	(a0)+,$ffff8a3a.w
	move.b	(a0)+,$ffff8a3b.w
	move.b	(a0)+,$ffff8a3d.w
	addq.l	#1,a0
	move.b	(a0)+,$fffffa07.w
	move.b	(a0)+,$fffffa09.w
	move.b	(a0)+,$fffffa13.w
	move.b	(a0)+,$fffffa15.w
	move.b	(a0)+,$fffffa19.w
	move.b	(a0)+,$fffffa1b.w
.vide:	btst	#0,$fffffc00.w			; octets de l'ACIA en attente : jetes
	beq.s	.fin
	move.b	$fffffc02.w,d0
	bra.s	.vide
.fin:	move.w	#$2300,sr
	movem.l	(sp)+,d2-d7/a2-a6
	rts

; --------------------------------------------------------------
; void pcs_montrer(const u8 *image, const u16 *bch, const u16 *cch, long lignes) : a la VBL
;   suivante (image = 0 : ecran noir)
; --------------------------------------------------------------
_pcs_montrer:
	lea	pc6_suite_demande,a0
	move	sr,-(sp)
	move	#$2700,sr
	move.l	4+2(sp),(a0)+
	move.l	8+2(sp),(a0)+
	move.l	12+2(sp),(a0)+
	move.l	16+2(sp),d0
	cmp.l	#PCS_LIGNES_MAX,d0
	bls.s	.lm
	move.l	#PCS_LIGNES_MAX,d0
.lm:	cmp.l	#2,d0
	bhs.s	.lm2
	moveq	#2,d0
.lm2:	move.l	d0,(a0)+
	move.l	#1,pc6_suivante
	move	(sp)+,sr
	rts

; --------------------------------------------------------------
; long pcs_entree() : octets recus de l'ACIA depuis le dernier appel ; bit 0 : Espace, Entree
;   ou bouton du joystick 1 enfonce ; bit 1 : Echap ; bit 2 : autre touche enfoncee
; --------------------------------------------------------------
_pcs_entree:
	moveq	#0,d0
.o:	btst	#0,$fffffc00.w
	beq.s	.fin
	move.b	$fffffc02.w,d1
	tst.w	pc6_cle_prec			; octet apres l'en-tete d'un paquet du joystick 1 ($ff)
	beq.s	.pasjoy
	clr.w	pc6_cle_prec
	tst.b	d1				; bit 7 : bouton
	bpl.s	.o
	bset	#0,d0
	bra.s	.o
.pasjoy:
	cmp.b	#$ff,d1
	bne.s	.pas_ff
	move.w	#1,pc6_cle_prec
	bra.s	.o
.pas_ff:
	cmp.b	#$f6,d1				; autres paquets (souris, joystick 0...) : ignores
	bhs.s	.o
	tst.b	d1				; touche relachee
	bmi.s	.o
	cmp.b	#$39,d1				; Espace
	beq.s	.feu
	cmp.b	#$1c,d1				; Entree
	beq.s	.feu
	cmp.b	#$72,d1				; Entree du pave
	beq.s	.feu
	cmp.b	#$01,d1				; Echap
	bne.s	.autre
	bset	#1,d0
	bra.s	.o
.autre:	bset	#2,d0
	bra.s	.o
.feu:	bset	#0,d0
	bra.s	.o
.fin:	rts

; --------------------------------------------------------------
; VBL : image demandee, adresse video et palettes de la trame, Timer A (debut de l'affichage),
;   puis la suite (son), interrompue par le Timer A
; --------------------------------------------------------------
pc6_vbl:
	tst.l	pc6_actif			; Timer A d'abord (son retard decalerait la bordure haute)
	beq.s	.pasta
	clr.b	$fffffa19.w
	move.b	#PCS_TA,$fffffa1f.w
	move.b	#4,$fffffa19.w
.pasta:	movem.l	d0-d7/a0-a6,-(sp)
	addq.l	#1,_pcs_vbls
	addq.l	#1,$462.w			; (_vbclock)
	tst.l	pc6_suivante
	beq.s	.meme
	clr.l	pc6_suivante
	lea	pc6_suite_demande,a0
	lea	pc6_image,a1
	move.l	(a0)+,(a1)+
	move.l	(a0)+,(a1)+
	move.l	(a0)+,(a1)+
	move.l	(a0)+,(a1)+
.meme:	move.l	pc6_image,d0
	move.l	d0,pc6_actif			; (trame suivante)
	beq.s	.noir
	tst.b	$fffffa19.w			; image apparue a cette VBL : Timer A pas encore lance
	bne.s	.lance
	move.b	#PCS_TA,$fffffa1f.w
	move.b	#4,$fffffa19.w
.lance:	move.l	pc6_bch,$ffff8a24.w		; source du Blitter
	move.l	pc6_cch,pc6_palette
	move.l	pc6_lignes,d1
	subq.w	#2,d1
	move.w	d1,pc6_boucle
	ror.w	#8,d0
	move.l	d0,$ffff8200.w			; adresse video (movep : $ff8201, $ff8203)
	ror.w	#8,d0
	move.b	d0,$ffff820d.w
	clr.w	$ffff8240.w
	movem.l	(sp)+,d0-d7/a0-a6		; (le son : apres l'affichage, fin du Timer A)
	rte
.noir:	clr.b	$fffffa19.w
	moveq	#0,d0
	lea	$ffff8240.w,a0
	moveq	#7,d1
.nn:	move.l	d0,(a0)+
	dbra	d1,.nn
	bsr	pc6_son
	movem.l	(sp)+,d0-d7/a0-a6
	rte

; le son (_pcs_suite), interruptible (VBL, Timer A), jamais deux fois a la fois ; s'il n'a pas fini a temps
; (musique lourde, ~100 lignes libres par trame), le tick manque est rattrape a l'appel suivant (tempo garde ;
; le mixage rattrape seul : 40 ms d'avance dans l'anneau)
pc6_son:
	tst.w	pc6_son_occupe
	bne.s	.saute
	move.l	_pcs_suite,d0
	beq.s	.f
	move.w	#1,pc6_son_occupe
	move.w	sr,-(sp)
	move.w	#$2300,sr
.encore:
	move.l	_pcs_suite,a0
	jsr	(a0)
	tst.w	pc6_retard
	beq.s	.fini
	subq.w	#1,pc6_retard
	bra.s	.encore
.fini:	move.w	(sp)+,sr
	clr.w	pc6_son_occupe
.f:	rts
.saute:	addq.l	#1,_pcs_sauts			; (mesure)
	cmp.w	#4,pc6_retard
	bhs.s	.f
	addq.w	#1,pc6_retard
	rts

pc6_hbl:
	rte

; --------------------------------------------------------------
; Timer A : l'affichage (dispv6.s : pcsv6_timera_ste / pcsv6_timera_mste et b416c52.s, sans la bordure basse).
;   Mega STE (mste = 1) : un nop de moins entre la longueur et le depart du Blitter (configure_mste de b416c52.s ;
;   AGT prepare cette variante mais installe toujours celle du STE) ; sinon l'image est brouillee.
; --------------------------------------------------------------
	.macro	pc6_affichage	mste
	movem.l	d0-a6,-(sp)
	bclr.b	#5,$fffffa0f.w
	lea	$ffff8240.w,a6			; premiere ligne invisible
	moveq	#0,d0
	move.l	d0,(a6)+
	move.l	d0,(a6)+
	move.l	d0,(a6)+
	move.l	d0,(a6)+
	move.l	d0,(a6)+
	move.l	d0,(a6)+
	move.l	d0,(a6)+
	move.l	d0,(a6)+
	lea	$ffff820a.w,a2
	lea	$ffff8260.w,a3
	lea	$ffff8a38.w,a4
	lea	$ffff8a3c.w,a5
	move.l	pc6_palette(pc),a0		; couleurs 6-15 du 68000
	lea	$ffff824c.w,a6
	move.w	pc6_boucle(pc),d4		; (lignes - 2)
	moveq	#-64,d7
	moveq	#3,d6
	moveq	#0,d0
	moveq	#2,d1
	move.w	#$2100,sr			; attente de la HBL
	stop	#$2100
	move.w	#$2700,sr
	clr.b	$fffffa19.w
	move.l	a7,usp
	lea	$ffff824c.w,a7
	.if	HAUT_OUVERT
	tburnrr	86,d2,d3			; bordure haute
	clr.b	$ffff820a.w
	tburnrr	9,d2,d3
	move.b	#2,$ffff820a.w
	.endif
	lea	$ffff8209.w,a1			; synchronisation sur le compteur video
	move.b	(a1),d2
.hsync\~:	cmp.b	(a1),d2
	beq.s	.hsync\~
	sub.b	(a1),d2
	lsr.l	d2,d2
	move.l	a6,a1				; (b416c52.s)
	moveq	#1,d2
	tburnrr	((73)-(28+2)),d5,d3
	move.w	d4,d5				; (b416c52.s : move.w #lignes-2,d5, 2 nops)
	nop
	tburnrr	2,d3,d2
	move.l	(a0)+,(a7)+			; couleurs 6-15 de la premiere ligne
	move.l	(a0)+,(a7)+
	move.l	(a0)+,(a7)+
	move.l	(a0)+,(a7)+
	move.l	(a0)+,(a7)
.lignes\~:
	move.l	a6,a7
	move.b	d1,(a3)				; + bordure gauche
	move.b	d0,(a3)				; - bordure gauche
	move.w	d6,(a4)				; Blitter : 3 palettes
	.if	\mste=0
	nop					; (Mega STE : sans ce nop)
	.endif
	move.b	d7,(a5)				; Blitter : depart (HOG)
	move.b	d0,(a2)				; + bordure droite
	move.l	(a0)+,(a7)+			; 68000 : couleurs 6-15 de la ligne suivante
	move.b	d1,(a2)				; - bordure droite
	move.l	(a0)+,(a7)+
	move.l	(a0)+,(a7)+
	move.l	(a0)+,(a7)+
	move.l	(a0)+,(a7)+
	dbra	d5,.lignes\~
	move.b	d1,(a3)				; derniere ligne (-1 nop : sortie du dbra)
	move.b	d0,(a3)
	move.w	d6,(a4)
	.if	\mste=0
	nop
	.endif
	move.b	d7,(a5)
	move.b	d0,(a2)
	move.l	(a0)+,(a1)+
	move.b	d1,(a2)
	move.l	(a0)+,(a1)+
	move.l	(a0)+,(a1)+
	move.l	(a0)+,(a1)+
	move.l	(a0)+,(a1)+
	moveq	#0,d2				; palette noire apres la derniere ligne
	lea	$ffff8240.w,a1
	move.l	d2,(a1)+
	move.l	d2,(a1)+
	move.l	d2,(a1)+
	move.l	d2,(a1)+
	move.l	d2,(a1)+
	move.l	d2,(a1)+
	move.l	d2,(a1)+
	move.l	d2,(a1)+
	move.l	usp,a7
	bsr	pc6_son				; le son, dans le temps libre du bas de l'ecran
	movem.l	(sp)+,d0-a6
	rte
	.endm

pc6_timera:
	pc6_affichage	0
pc6_timera_mste:
	pc6_affichage	1

pc6_palette:	dc.l	0
pc6_boucle:	dc.w	0

	.bss
_pcs_vbls:	ds.l	1			; VBL depuis le lancement (compte par notre VBL)
_pcs_suite:	ds.l	1
_pcs_sauts:	ds.l	1			; trames ou le son precedent n'etait pas fini (mesure)			; appelee a chaque VBL (son) ; 0 : rien
pc6_suivante:	ds.l	1			; image demandee a prendre a la VBL
pc6_suite_demande:
		ds.l	4			; image, bch, cch, lignes demandes
pc6_image:	ds.l	1			; image, bch, cch, lignes de la trame
pc6_bch:	ds.l	1
pc6_cch:	ds.l	1
pc6_lignes:	ds.l	1
pc6_cle_prec:	ds.w	1
pc6_son_occupe:	ds.w	1
pc6_retard:	ds.w	1			; ticks du son a rattraper
pc6_actif:	ds.l	1			; image de la trame en cours : Timer A a lancer a la VBL			; octet suivant = etat du joystick 1
pc6_etat:	ds.b	128
pc6_vitesse:	ds.b	1			; Mega STE : $ffff8e21 avant pcs_ouvrir
	.even
	.text

; --------------------------------------------------------------
; void pcs_fondu(const u16 *src, u16 *dst, long mots, const u16 *table) : dst = table[src] (couleurs du STE,
;   12 bits : table de 4096 mots, un palier de fondu)
; --------------------------------------------------------------
	.globl	_pcs_fondu
_pcs_fondu:
	movem.l	d2/a2,-(sp)
	move.l	12(sp),a0
	move.l	16(sp),a1
	move.l	20(sp),d1
	move.l	24(sp),a2
	subq.l	#1,d1
	bmi.s	.fin
	moveq	#0,d0
.mm:	move.w	(a0)+,d0
	add.w	d0,d0
	move.w	(a2,d0.w),(a1)+
	subq.l	#1,d1
	bpl.s	.mm
.fin:	movem.l	(sp)+,d2/a2
	rts

; --------------------------------------------------------------
; void pcs_table(u16 *table, const u16 *niveaux) : table du fondu (4096 mots) d'apres niveaux[16] (composante STE
;   -> composante du palier)
; --------------------------------------------------------------
	.globl	_pcs_table
_pcs_table:
	movem.l	d2-d5/a2,-(sp)
	move.l	24(sp),a0			; table
	move.l	28(sp),a1			; niveaux
	moveq	#0,d2				; rouge
.rr:	move.w	(a1,d2.w),d3
	lsl.w	#8,d3
	moveq	#0,d4				; vert
.vv:	move.w	(a1,d4.w),d5
	lsl.w	#4,d5
	or.w	d3,d5
	moveq	#0,d1				; bleu
.bb:	move.w	(a1,d1.w),d0
	or.w	d5,d0
	move.w	d0,(a0)+
	addq.w	#2,d1
	cmp.w	#32,d1
	bne.s	.bb
	addq.w	#2,d4
	cmp.w	#32,d4
	bne.s	.vv
	addq.w	#2,d2
	cmp.w	#32,d2
	bne.s	.rr
	movem.l	(sp)+,d2-d5/a2
	rts
