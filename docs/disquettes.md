# Version disquettes (STE 1 Mo, 3 disquettes de 800 Ko) - 2026-10-17

Decision du proprietaire (2026-10-17) : le Falcon et le STE 4 Mo restent des versions pour disque dur (UltraSatan...,
de la place pour les pilotes) ; la version STE 1 Mo devient la version disquettes, dans son propre depot
(`~/Projets/beast-ste-1m`, separe de `~/Projets/beast-ste`, remote `ste4`). Le jeu marche aussi depuis un disque dur
(tous les fichiers dans le meme dossier : aucune demande).

## Format et images
- `make disquettes` -> `build/disquettes/BEAST1M1.ST`, `BEAST1M2.ST`, `BEAST1M3.ST` (`tools-py/disquettes.py`) :
  80 pistes, 2 faces, 10 secteurs (800 Ko, lu par tous les TOS du STE ; 793 clusters de 1 Ko), FAT12, 112 entrees
  de repertoire, secteur de demarrage non executable, numero de serie (octets 8-10) `B1n`.
- Programme compresse (`tools-py/compacte_prg.py`) : BEAST1M.PRG 163 -> 67 Ko, `BEAST.PRG` sur la disquette 1 (un chemin
  court : `A:\BEAST1M.PRG` debordait un tampon du TOS 1.62 au demarrage automatique de Hatari, CLAUDE.md). Un decompacteur en tete (texte), le
  flux lzm (`_lzm_depack` de src/lzm.s) ; au lancement il se recopie en haut de sa memoire, decompresse le programme
  d'origine a sa place, le reloge, vide son BSS, corrige la page de base et y saute. Memoire libre identique.
- `CRANE.BIN`, `FELIC.BIN` et les ecrans de chargement `CH*.BIN` sont compresses (lzm, lus par `lire_dans`).

## Repartition (tools-py/disquettes.py, DISQUES)
| disquette | contenu | occupe |
|---|---|---|
| 1 | programme, intro (tableau en 16 couleurs), titre, plaine, ecran de la partie (marais), ecrans d'entree (arbre, puits, chateau), crane | 706 Ko |
| 2 | SOUTER.OVL, arbre et puits, ecrans de sortie, jetpack (zones 8-9), ecran de sortie de la zone 9 | 720 Ko |
| 3 | SOUTER.OVL, chateau, ses ecrans de sortie, zone 10 (et le son de la plaine), "Congratulations", crane, musique de fin | 686 Ko |

Un ecran de chargement est lu sur la disquette encore dans le lecteur, avant de demander la suivante : ecrans d'entree
avec la plaine, ecrans de sortie avec le niveau. Chaque disquette a `DISQUE.BIN` (le message) et un marqueur vide
`BEAST1M.Dn`. Mort : le crane sur la 1 et la 3 ; la musique de fin (SONFIN) seulement sur la 3 (ailleurs : le jingle
de mort de la plaine, `ecran_fin`).

## Demande de disquette
- `ouvrir()` (src/fichier.h) remplace Fopen : fichier absent -> `disque_attendre()` (ecrans.inl ; le module des
  souterrains y accede par `ovl_t::disque_attendre`), puis nouvel essai.
- `disque_voulu` (`DISQUE_VOULU(n)`) : 1 intro, titre, plaine ; 2 arbre, puits, jetpack ; 3 chateau, zone 10.
  Si le marqueur `BEAST1M.Dn` est la, le fichier manque vraiment : echec normal.
- Message "Please insert disk one / two / three" (`make_ecrans.py disque` -> DISQUE.BIN : couleur, 3 bandes de 16
  lignes dans la police des ecrans de chargement) : a la place du texte de l'ecran de chargement montre (meme fini :
  le texte reprend, ou est retrace une fois, ensuite), sinon sur un ecran noir (zone de l'ecran en preparation, ou en
  haut du tas).
- Detection sans touche : le secteur de demarrage est lu (XBIOS Floprd) toutes les 25 VBL, jusqu'au bon numero de
  serie. Le VBL du TOS (flopvbl, qui voit les changements) ne tourne pas pendant le jeu : le GEMDOS garderait le
  repertoire de l'ancienne disquette ; `disque_changement()` (src/disque.s) force un changement de support
  (hdv_mediach repond 2, hdv_rw E_CHNG, hdv_bpb remet les vecteurs ; un Dfree declenche la relecture).
- `OVL_ETAT_N` (taille de l'etat du module) vient de `build/data/ovl_etat.h` (genere depuis SOUTER.OVL) : le
  programme ne lit plus SOUTER.OVL au lancement (il n'est pas sur la 1).

## Tests (Hatari, lecteur reel : `--fastfdc off` ; plaine ~2500 VBL a lire)
Variantes a module scripte, sans `OVL_FICHIER` : le module de test est mis sur les disquettes sous le nom SOUTER.OVL
(`compacte_prg.py` du PRG en BEAST.PRG, dossier en tete de la liste de `disquettes.py`), changement de disquette
par le debogueur de Hatari (`setopt --disk-a`, a une VBL donnee) :
- `BEAST1DQ` (+ SOUTOVLA) : arbre (demande de la 2 sur l'ecran d'entree), sortie (demande de la 1).
- `BEAST1DJ` (+ SOUTOVLJ) : chateau (la 3), jetpack (la 2, ecran noir).
- `BEAST1DM` (+ SOUTOVLM, `-DMORT_AUTO=200` dans le module) : mort au chateau : la 1 (ecran noir), crane.
- `BEAST1DP` : depart en zone 10 (la 3), boss, "Congratulations", la 1 pour le titre.
Verifie sous TOS 1.62, 2.06 et EmuTOS (arbre). Marges du tas (MEM_TAS, depuis le disque dur de Hatari, sans pilote) :
TOS 2.06 plaine 11,2 Ko, arbre 52, chateau 27, jetpack 55, zone 10 129 ; TOS 1.62 plaine 36 ; EmuTOS 22.

Corrige en passant : CRANE.BIN et FELIC.BIN compresses ne se lisaient pas (`IMG_MAX` : la decompression sur place
demande un peu plus que l'image, 32048 octets).
Ecran de titre : il commence a la camera 3100, dans l'intervalle ancre de la foret de gauche (jusqu'a 3203) ; les
montagnes y etaient ancrees (8 px par image, comme le sol) pendant ~28 VBL avant la parallaxe (2 px). Le titre n'a
pas de premier plan : plus d'ancrage sur l'ecran de titre (`composer`, `!en_titre`).

## Ecrans noirs apres les ecrans de chargement (2026-10-17, mesures sur disquette, captures toutes les 25 VBL)
Variantes `BEAST1DR` (comme BEAST1DQ, ecrans jusqu'a la fin de leur texte) et `BEAST1DT` (intro, titre, bouton,
marais, partie).
- Entree de l'arbre (et du puits, du chateau) : 575 VBL de noir apres l'ecran. Le paquet de la zone du depart
  (SOUTZn / CHATZn, `paquet_suivre`) n'etait lu qu'au premier dessin (`composer_fenetre`) : 422 VBL sur disquette, 30
  sur disque dur. Lu maintenant avant `attente` (souter.cpp), pendant l'ecran : 25 VBL de noir.
- Titre -> partie : 400 VBL de noir apres l'ecran du marais : les images de la zone 0 (OBJZ0, a la place de celles du
  titre) etaient lues apres (`titre_sortir`). `partie_ecran` (ecrans.inl) les lit pendant l'ecran : 25 VBL.
- Apres le tableau de l'intro : ~1800 VBL de noir (36 s : la plaine pour l'ecran de titre ; l'intro occupe la memoire
  avant). Idee du proprietaire : le tableau en 16 couleurs au lieu de PhotoChrome (`TABL16.BIN`, make_ecrans.py
  tableau16 : meme source, sans tramage, 31 Ko au lieu des 52 de TABLEAU.PCS). `intro_tableau16` (ecrans.inl) :
  affiche sur l'ecran du TOS en basse resolution (hors du tas), fondus par la palette, musique depuis la file VBL du
  TOS, clavier et joystick scrutes (interruption de l'ACIA seule coupee : l'horloge du TOS et le lecteur marchent) ;
  il reste a l'ecran pendant la lecture de la plaine et des donnees du titre (`charger_titre` au lancement,
  `titre_pret` ; `pal_jeu` recopiee a l'entree du titre, apres `plaine_activer`), fondu de sortie (`tableau16_fin`).
  Noir restant : 75 VBL. Ecran de titre et debut de partie identiques au pixel pres (5 VBL plus tot).
- Restent : apres REFL ~550 VBL (TITRE et le tableau, `intro_paire2`) ; avant chaque ecran de chargement 150-225 VBL
  (le fichier de l'ecran lui-meme).
- (2026-12-17 : TITRE1M.BIN, 9,6 Ko, remplace TITREL.BIN et FONDH1M.BIN ; disquette 1 : 703 Ko.)
- Disquette 1 : 5 Ko libres depuis la musique de l'intro presque complete (2026-12-19, SONIN1M.BIN 175 Ko, docs/version-1mo.md).
- Place sur la disquette 1 : aussi FONDH1M.BIN (7 -> 2,4 Ko) et les banques son SONIN1M, SONPL1M (-3 Ko chacune)
  compresses (lus par lire_fichier ; 18 octets de plus en memoire) : 745 Ko sur 793.

## A faire / non verifie
- Sur vraie machine : lecteur et vitesse reels, changement de disquette a la main (`docs/tests-materiel.md`).
- Passage zone 9 -> zone 10 (CHJETS sur la 2, puis demande de la 3 sur cet ecran) : meme mecanisme que l'entree de
  l'arbre, pas teste a part.
- Nettoyage des deux depots (ici : les parties 4 Mo ; dans beast-ste : les parties 1 Mo).
