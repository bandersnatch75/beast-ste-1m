# Son du STE (2026-10-11)

## Principe (repris de beast-falcon, docs/son.md)
- Le **lecteur de David Whittaker** de l'original (code 68000 : musique, sequences, echantillons)
  tourne tel quel sur le 68000 du STE. Banque de la plaine : `son_plaine.bin` (124 Ko) et ses 32
  corrections `sound_plain_patch.bin`, faites par beast-falcon (`make_assets.py sound`), copiees en
  `SONPLAIN.BIN` / `SONPLAIN.COR`.
- Corrections (`son_corriger`, `src/son.s`) : acces a Paula (`$dff0xx`) -> fausse Paula en memoire
  (`son_paula`), `$bfe001` -> octet factice, DMACON -> `son_dma_*` (une voix part de l'adresse et
  de la longueur de ses registres a cet instant ; a la fin du segment, elle reprend les registres
  actuels : la boucle), attente active -> `rts`.
- **4 voix comme l'Amiga** (un bruitage prend une voix a la musique) : deux fois moins de travail
  que les 8 voix separees du Falcon.
- A chaque VBL (`son_vbl`, appele par le VBL d'AGT) : demandes (`$500` morceau, `$538` bruitage,
  `$51c` arret), tick du lecteur (`$50e`), puis **mixage par le 68000** (le travail de Paula, comme
  la version TT de beast-falcon) : les trames qui manquent jusqu'a 40 ms devant la position de
  lecture du son DMA ; voix 0 et 3 a gauche, 1 et 2 a droite ; pas 16.16 (periode de Paula) ;
  volume par table a demi-echelle (deux voix par cote : somme sans ecretage) ; la premiere voix
  d'un cote ecrit, la seconde ajoute ; tampon de mixage puis copie dans l'anneau (2048 trames).

## Mesures (SONTEST.PRG / SONTEST6.PRG, morceau 2 de la plaine)
**Bug du premier essai** (entendu par le proprietaire : "une ou deux voix au lieu de quatre") :
les voix 2 et 3 etaient muettes. Cause : **RMAC (comme MadMac) evalue les expressions de gauche a
droite, sans priorite des operateurs** : `son_voix+3*VX_TAILLE` valait `(son_voix+3)*VX_TAILLE`.
Trouve par essais voix par voix (`-DSOLO=n`), compteurs de departs, releve des registres.
Les premieres mesures (13.7 % / 23.4 %) ne mixaient donc vraiment que 2 voix.

Part du processeur (boucle de duree connue avec et sans le son, 75 VBL), 4 voix :

| frequence | processeur |
|---|---|
| 12517 Hz | **48.9 %** |
| 6258 Hz | **27.1 %** (0.54 VBL par image a 25 img/s) |
Trop cher : un mixeur plus rapide est necessaire (voir Pistes).

Fidelite (`tools-py/compare_son.py`, contre le rendu de reference de beast-falcon
`son.py musique 2 30` : lecteur dans un emulateur 68000 + Paula en Python), 6258 Hz : energie par
bande identique a 1 dB pres jusqu'a 2 kHz, pas d'aigus au-dela de 3 kHz (moitie de la frequence) ;
enveloppes correlees a 0.75 ; niveau ~2.5 fois plus bas (demi-echelle par voix).
Choix du proprietaire (a l'ecoute) : **6258 Hz** ; frequence a adapter plus tard aux modes ou aux
scenes (plaine / souterrains).

## Mixeur rapide (2026-10-11)
- Un cote a la fois (gauche : voix 0 et 3 ; droite : 1 et 2), **ecrit directement dans l'anneau**
  (plus de tampon intermediaire ni de passe par voix).
- **Boucle deroulee** (saut calcule dans 256 iterations) ; position et pas d'une voix dans un seul
  registre, "fraction en haut, entier en bas" : `add.l pas,pos ; addx.w zero,pos` (12 cycles), la
  partie entiere sert d'index ; pointeur d'echantillon recale a chaque morceau (index 16 bits).
  ~104 cycles par cote et par trame (deux voix).
- **Voix parquees sur le silence** : le lecteur met les voix inactives en boucle sur 64 octets nuls ;
  leur "segment" finissait toutes les 30-40 trames et coupait le mixage en 5,5 morceaux par VBL
  (~1000 cycles chacun). Une voix qui reboucle sur un segment court (64 octets au plus) tout a zero
  est muette jusqu'a sa prochaine note (`VX_MUET`) : 2,2 morceaux par VBL.
- **Boucles a une voix** (l'autre muette, ~54 cycles par trame) **et a zero voix** (des zeros).
- Fidelite inchangee : enveloppes correlees a **0.975** avec la reference (l'ancien mixeur : 0.75),
  energie par bande identique a 1 dB pres jusqu'a 2 kHz.

| etape (6258 Hz, morceau 2) | mixage | son complet |
|---|---|---|
| mixage par voix + tampon | 27.1 % | 27.1 % |
| boucle deroulee par cote, directe | 27.1 % | 26.4 % |
| + voix parquees sur le silence = muettes | 20.2 % | 23.4 % |
| + boucles a une voix / a zero voix | 12.7 % | 16.6 % |
| + ecritures a deplacement fixe `k(a1)` (sans `addq`), pas garde tant que la periode ne change pas | **11.7 %** | **15.7 %** |
A 12517 Hz : 25.0 % (son complet). Lecteur original (tick) : 2.5 %. Mesures `SONTESTX.PRG`
(`-DESSAI` : mixage seul, lecteur seul, morceaux par appel).

- Piege : RMAC (options `+o` d'AGT) raccourcit `0(a1)` en `(a1)` : dans une boucle deroulee a
  saut calcule, toutes les iterations doivent avoir la meme taille : deplacements k = 2, 4...
- Essai abandonne : echantillons pre-divises pour se passer de la table de volume au volume 64 :
  aucune voix active n'est a 64 dans ce morceau (volumes 8, 12, 16, 24, 32 : enveloppes).

## Pistes
- Frequence selon le mode ou la scene (choix du proprietaire : 6258 Hz par defaut).
- Frequence au choix du joueur (Quality / Performance) ; bruitages seuls dans les passages charges.

## Outils
- `scripts/son.sh PROG.PRG [VBL] [sortie.wav]` : enregistrement (AVI de Hatari -> WAV).
- `tools-py/compare_son.py essai.wav reference.wav` : decalage, correlation des enveloppes,
  niveau, energie par bande.

## Souterrains (2026-10-14)
Banque `son_puits` de beast-falcon (`SONPUITS.BIN` / `.COR`), meme lecteur et meme mixeur (6258 Hz). Mesure en jeu
(`-DPROFIL` de `souter.cpp` : `son_vbl` chronometre) : 15 a 17 % du processeur (34 a 40 centiemes de VBL par image a
25 img/s) ; le lecteur ~2 %, le mixage ~13-15 % (`SOUTERE2` sans le lecteur : les voix muettes ne coutent presque
rien ; `SOUTERE3` sans le mixage).
Essai abandonne (a l'ecoute du proprietaire) : une trame sur deux calculee et ecrite deux fois (~3100 Hz effectifs) :
-25 % sur le son seulement (17 -> 13 centiemes par VBL : les ecritures et le lecteur restent), aigus degrades.
