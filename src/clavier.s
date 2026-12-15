*=======================================================*
*	Interruption du clavier (ACIA, $118), a la place de celle d'AGT (agtsys/m68k/ikbd.s, qui reste
*	installee avant elle et retiree apres) ; decodage de beast-falcon src/ikbd.i.
*	Celle d'AGT lit un octet par interruption, sans l'etat de l'ACIA : un octet perdu (interruptions
*	masquees trop longtemps : disque dur, disquette) laisse la ligne d'interruption de l'ACIA a 0 ; le MFP ne voit
*	que les fronts : plus aucune interruption, clavier et joystick muets jusqu'a la fin. Idem pour un
*	octet MIDI. Ici :
*	- les deux ACIA sont videes (la ligne remonte toujours) ;
*	- octet perdu (bit 5 de l'etat) : le paquet en cours est abandonne, puis les octets jusqu'a un
*	  en-tete (un octet de donnee pris pour une touche la laisserait enfoncee) ; l'etat des joysticks
*	  est redemande ($16 : l'IKBD ne signale que les changements) : _clavier_suivi, a chaque releve.
*	Memes variables qu'AGT : _key_states (octet a $ff : touche enfoncee), _joy0, _joy1.
*	Timers A et B (affichage) servis pendant le decodage : niveau 5, le bit de service du MFP reste
*	pose (pas de reentree) ; le VBL (niveau 4) attend la fin (quelques lignes au plus).
*	Hatari ne perd jamais d'octet : a verifier sur vraie machine (docs/tests-materiel.md).
*-------------------------------------------------------*

	.globl	_clavier_installer
	.globl	_clavier_suivi
	.globl	_clavier_perdu
	.globl	_key_states			; (AGT, ikbd.s)
	.globl	_joy0
	.globl	_joy1

ck_etat		=	$fffffc00		; ACIA du clavier : etat, donnee
ck_donnee	=	$fffffc02
cm_etat		=	$fffffc04		; ACIA MIDI
cm_donnee	=	$fffffc06

	.text

; --------------------------------------------------------------
; void clavier_installer() : apres AGT_InstallInputService (superviseur)
; --------------------------------------------------------------
_clavier_installer:
	move.w	sr,-(sp)
	move.w	#$2700,sr
	clr.b	cl_reste
	clr.b	cl_sauter
	clr.b	_joy0
	clr.b	_joy1
	st	_clavier_perdu			; (etat des joysticks demande au premier releve)
	move.l	#cl_irq,$118.w
.vide:	btst	#0,ck_etat.w			; un octet deja la : son front est passe, l'interruption ne viendrait pas
	beq.s	.f
	tst.b	ck_donnee.w
	bra.s	.vide
.f:	move.w	(sp)+,sr
	rts

; --------------------------------------------------------------
; void clavier_suivi() : a chaque releve des commandes (programme ou VBL) ; n'attend pas
; --------------------------------------------------------------
_clavier_suivi:
	tst.b	_clavier_perdu
	beq.s	.f
	btst	#1,ck_etat.w			; emission possible ? (sinon : au releve suivant)
	beq.s	.f
	sf	_clavier_perdu
	move.b	#$16,ck_donnee.w		; reponse : $fd, joystick 0, joystick 1
.f:	rts

; --------------------------------------------------------------
cl_irq:
	movem.l	d0-d1/a0,-(sp)
	move.w	#$2500,sr			; (Timers A et B : prioritaires dans le MFP)
.encore:
	move.b	ck_etat.w,d0
	btst	#0,d0				; octet recu ?
	beq.s	.midi
	btst	#5,d0				; octet(s) perdu(s)
	beq.s	.lire
	clr.b	cl_reste
	move.b	#2,cl_sauter
	st	_clavier_perdu
.lire:	moveq	#0,d0
	move.b	ck_donnee.w,d0
	bsr.s	cl_octet
	bra.s	.encore
.midi:	btst	#0,cm_etat.w
	beq.s	.fin
	tst.b	cm_donnee.w
	bra.s	.encore
.fin:	move.b	#$bf,$fffffa11.w		; fin d'interruption (ISRB, bit 6)
	movem.l	(sp)+,d0-d1/a0
	rte

; octet d0.w (0-255) de l'IKBD
cl_octet:
	tst.b	cl_sauter
	beq.s	.k
	cmp.w	#$f6,d0
	bcc.s	.h
	subq.b	#1,cl_sauter
	rts
.h:	clr.b	cl_sauter
.k:	tst.b	cl_reste
	bne.s	.paquet
	cmp.w	#$f6,d0
	bcs.s	.touche
	move.b	d0,cl_type			; en-tete : longueur du paquet
	sub.w	#$f6,d0
	lea	cl_longueurs(pc),a0
	move.b	(a0,d0.w),cl_reste
	rts
.paquet:
	subq.b	#1,cl_reste
	move.b	cl_type,d1
	cmp.b	#$ff,d1
	beq.s	.j1
	cmp.b	#$fe,d1
	beq.s	.j0
	cmp.b	#$fd,d1				; reponse a $16 : joystick 0, puis joystick 1
	bne.s	.f
	tst.b	cl_reste
	beq.s	.j1
.j0:	move.b	d0,_joy0
	rts
.j1:	move.b	d0,_joy1
.f:	rts
.touche:
	move.w	d0,d1
	and.w	#$7f,d1
	lea	_key_states,a0
	tst.b	d0
	spl	(a0,d1.w)			; bit 7 : relachee
	rts

; octets apres l'en-tete : $f6 (etat), $f7 (souris absolue), $f8-$fb (souris), $fc (horloge), $fd, $fe, $ff
cl_longueurs:	dc.b	7,5,2,2,2,2,6,2,1,1
	.even

	.bss
cl_reste:	ds.b	1
cl_type:	ds.b	1
cl_sauter:	ds.b	1
_clavier_perdu:	ds.b	1
	.even
	.text
