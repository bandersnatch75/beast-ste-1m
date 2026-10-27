# Les souterrains sur STE : etude du moteur (2026-10-13)

Souterrains = arbre-maison (zone 1), souterrain du puits (zones 2-3) et le puits lui-meme, chateau
(zones 5-7) ; le jetpack (zone 8) a la meme structure sur une carte de 8 rangees. Sur le Falcon :
`src/souterrain.i`, `src/arbre.i`, `src/puits.i`, `src/chateau.i` (un seul moteur). Etat sur STE :
entree du puits provisoire (ecrans de chargement puis retour), on saute encore l'arbre et le chateau.

## Ce que fait l'original (docs/analysis.md de beast-falcon)
- **Premier plan** (playfield 1) : carte de 91 colonnes x 59 rangees de tuiles 32x25 en 3 plans
  (7 couleurs + transparent), 256 tuiles (192 pour le puits). Defilement horizontal de 2 px par pas,
  vertical sur les echelles (1 ligne par tick, une rangee en 25 ticks).
- **Fond** (playfield 2) : image 320x184 en 3 plans, 7 couleurs (`654 543 432 321 888 555 333` dans
  l'arbre), qui se repete ; defilement horizontal a mi-vitesse (1 px par pas), **jamais vertical**.
  Noir dans le puits.
- Fenetre de **184 lignes** ; 3 jeux de couleurs du premier plan par bandes (lignes 0-74, 75-149,
  150-183 ; 0-29 en zone 3 a un endroit), changes selon la position (tables de 7 couleurs).
- Objets dans le premier plan (colles par le blitter) : chenilles 80x45, guerriers 32-64x57, monstre de
  la zone 2 (160x150 !), porte, statue ; sprites : heros, creatures du systeme B, gouttes, projectile.

## Le probleme sur STE
Comme dans la plaine : 4 plans seulement, pas de dual playfield. Premier plan 7 couleurs + fond 7
couleurs + noir = **15 couleurs** : ca tient dans 16, mais il faut **composer** fond et tuiles par
logiciel (le fond ne defile pas a la meme vitesse, ni verticalement).

## Architecture proposee : celle de la plaine, en deux dimensions
- **Ecran a defilement materiel qui suit le premier plan** ; les groupes de 16 px **pleins** (tuile
  opaque : la roche, 34 % de la carte) ne coutent rien, le fond est recompose dans les groupes vides
  (copie) et melanges (masque). Mode B par ligne possible (la ligne montre le tampon du fond, tuiles
  dessinees dessus) quand il coute moins.
- **Ruban en 2D** : la largeur de ligne du STE (`$ff820f`, 255 mots au plus : 670 octets) ne permet
  pas un ecran virtuel de la largeur de la carte (2912 px = 1456 octets par ligne). Mais le ruban de
  la plaine se generalise : lignes de 168 octets (21 groupes) qui se suivent, groupe w de la ligne y
  du monde a `168 * (y mod R) + 8 w`. Deux cellules visibles en meme temps n'ont jamais la meme
  adresse (il faudrait 21 groupes d'ecart sur la meme ligne) ; un groupe plein reste valable s'il
  etait deja dans la fenetre precedente de ce tampon (comme la plaine, mais en rectangle).
  **Anneau vertical** de R lignes (R >= 184 + marge, ~200) : quand la fenetre passe la fin de
  l'anneau, **un changement d'adresse video en cours de trame** (un evenement de plus dans la liste
  du Timer B, `src/liste.s`). Memoire : ~35 Ko par tampon (au lieu de 2 Mo pour toute la carte).
- **Echelles** : 1 ligne par tick = 2 lignes nouvelles par image (tous les groupes, pleins compris :
  42 groupes, negligeable).
- **Fond** : decale au dessin (16 versions precalculees : 184 x 20 groupes x 3 plans = ~350 Ko), ou le
  Blitter avec decalage (`skew`) qui remplit d'abord tous les groupes non pleins, puis le 68000 pose les
  tuiles melangees par-dessus (a mesurer : pas de versions decalees en memoire).
- **Couleurs** : 3 bandes de premier plan par la liste du Timer B (lignes 75, 150 ; 30 en zone 3),
  couleurs du fond fixes. **Energie dans un bandeau fixe de 16 lignes en haut** (lignes 0-15, decor
  en 16-199), avec sa propre palette, comme le bandeau de la plaine : l'original et le Falcon la
  dessinent par-dessus le haut du decor, mais sur STE elle y prendrait des couleurs du decor (il n'en
  reste qu'une) et serait a redessiner a chaque image.
- Objets : heros et creatures par le Blitter, decales au dessin (`src/objets.s`, comme la plaine).
  Les objets colles dans le premier plan (chenille, guerriers, monstre) salissent des groupes pleins :
  a refaire a l'image suivante (cout a mesurer, surtout le monstre de 160x150).
- Logique : celle de beast-falcon (`arbre.i` et suivants) en C++, comme `src/jeu.inl` pour la plaine.

## Cout de la composition (tools-py/groupes_souterrains.py)
Toutes les fenetres ou le heros est dans un passage (tuile sous ses pieds pas pleine) ; couts de la
plaine mesures par `BENCHC.PRG` (vide 41 cycles, melange 111 ; mode B : 114 + 32 de restauration).
En VBL de 20 ms (budget a 25 img/s : 2 VBL pour tout).

| souterrain | mode A : moyenne / 90 % / pire | > 1 VBL | hybride A/B : moyenne / 90 % / pire | > 1 VBL |
|---|---|---|---|---|
| arbre (zone 1) | 0.92 / 1.13 / 1.47 | 26 % | 0.48 / 0.95 / 1.36 | 7 % |
| souterrain du puits (2-3) | 0.80 / 0.99 / 1.46 | 7 % | 0.28 / 0.68 / 1.31 | 4 % |
| chateau (5-7) | 0.79 / 0.99 / 1.21 | 5 % | 0.20 / 0.62 / 1.14 | 1 % |

Pour comparer : tout recomposer (sans defilement materiel) coute 0.99 VBL en copie seule, 2.68 en
melange : impossible a 25 img/s. Avec le ruban, c'est du meme ordre que la zone 0 de la plaine
(qui tient 67 % d'images a l'heure) ; le pire (arbre, fenetre des colonnes 42-52, rangees 45-52 ; le puits lui-meme,
colonne 80) reste sous 1.5 VBL de decor. Il reste a ajouter le heros, les objets, 2 ticks de logique
et le son : l'arbre sera juste dans ses pires endroits, le chateau a l'aise.

## Couleurs du heros (le point dur)
15 couleurs prises par le decor, une seule libre. Le heros de l'original a 12 couleurs (gris clairs
`ddd bbb 999 888`, rouge `a00`, bleu `348`...). En prenant la plus proche parmi les couleurs du decor
(comme les objets de la plaine), dans l'arbre : les 4 gris clairs deviennent `888`, le rouge devient
un brun (`532`), le bleu `555`. Pistes :
1. La couleur libre pour le rouge (ou un gris clair), le reste au plus proche (le plus simple).
2. Fusionner des couleurs du fond (4 bruns + 3 gris, proches des bruns `643 532 421 311` du premier plan)
   pour liberer 2-3 places pour le heros : le fond change un peu de teinte, partout.
3. Couleurs du heros changees en cours de trame sur ses lignes seulement : impossible (decor et heros
   sur les memes lignes).
A juger a l'oeil par le proprietaire sur un prototype.

## Memoire (4 Mo)
La plaine (`PLAINM8.BIN`, 1,6 Mo) est dechargee sous terre et relue a la sortie (comme le Falcon).
Estimation : tampons 3 x 35 Ko, fond decale 350 Ko (ou 60 Ko au Blitter), tuiles de l'arbre et du puits
(3 plans + masque : ~180 Ko), images des creatures, chenilles, guerriers, monstre (a chiffrer),
musique des souterrains. Tient largement dans la place de la plaine.

## Prototype SOUTER.PRG (2026-10-13)
`src/souter.cpp` + `src/compo_sout.s`, donnees `tools-py/make_souter.py` -> `SOUTER.BIN` (1,5 Mo : carte et tuiles
de l'arbre de l'etat `maison3`, fond en 16 versions decalees). Fleches : gauche/droite 2 px par tick, haut/bas 1
ligne par tick (deplacement libre, sans heros). Bandeau noir en lignes 0-15, souterrain en 16-199.
- **Ruban 2D et anneau vertical** : comme prevu (lignes de 168 octets, anneau de R lignes) ; la liste du Timer B
  change l'adresse video a la fin de l'anneau. Les 2 premieres lignes de l'anneau sont recopiees apres sa fin : le
  changement peut etre retarde de 1 ou 2 lignes quand il tombe a une ligne d'un changement de couleurs (entrees
  espacees de 2 lignes au moins).
- **Verifie au pixel pres** contre le rendu de reference (`make_souter.py --ref CAMERA Y0 png`, `compare_ref.py`) :
  image figee a l'arrivee (`SOUTERF1`), marche en diagonale de 150 images (`SOUTERF2` : groupes pleins qui entrent,
  passage de la fin de l'anneau), fin de l'anneau a 1 ligne d'une bande, sur la bande, en haut (`SOUTERF3-5`) :
  0 pixel different.

### Mesures (BENCH : 50 images de 2 ticks sans attente ; decor seul, sans heros ni son)
| | marche depuis l'arrivee (B1) | marche, pire fenetre (B2) | echelle (B4) | immobile, pire (B5) |
|---|---|---|---|---|
| 1er essai (tuiles compilees par ligne, comme la plaine) | 3.10 | 3.62 | 3.04 | 3.32 |
| tuiles compilees entieres, groupes pleins en assembleur | **1.60** | **2.00** | **1.70** | **2.00** |
| dont composition | 1.27 | 1.67 | 1.24 | 1.76 |
Ce qui a change (chaque etape identique au pixel pres) :
1. Les groupes pleins qui entrent : bandes et colonnes nouvelles seulement, en assembleur (`souter_pleins`) ; la
   liste : ses 3-4 entrees seulement (le C++ parcourait les 184 lignes : 0.26 VBL).
2. **Aiguillage** : avec une routine par ligne de tuile (plaine), 11 sauts par ligne coutaient 0.84 VBL fixes par
   image (modele cale sur 64 fenetres de toute la carte, `SOUTERT` + `tools-py/modele_souter.py` : 731 cycles par
   ligne quel que soit le decor). Une routine par **tuile entiere** (25 lignes, `tuile_code`) : 4 cycles par tuile
   et par rangee. Pour que les rangees ne soient jamais coupees par la fin de l'anneau, **R = 225 lignes (9
   rangees)** ; on compose des rangees entieres (lignes hors de la fenetre comprises, jamais montrees).
Modele actuel (cale a 1.5 % pres) : 49 cycles par groupe vide, 123 par melange, ~0 par plein. Composition sur
l'echantillon de la carte : moyenne 1.17 VBL, pire 1.69.

### Trous figes (2026-10-13)
Comme la plaine : un groupe melange d'au plus 6 pixels transparents (35 % des melanges de l'arbre) est traite comme
plein : compose une seule fois, quand il entre dans la fenetre (`souter_pleins`, avec le fond du moment) ; ses trous
gardent ce fond-la (ecart visible seulement en mouvement). `SOUTER6.BIN` (defaut de `SOUTER.PRG`) ; `SOUTER.BIN` =
rendu exact (variantes de verification). Verifie : image figee identique (`SOUTERF6`), en marche les seuls ecarts
sont dans les trous figes (`SOUTERF7`, `make_souter.py --figes`). Composition sur la carte : moyenne 1.17 -> 1.03,
pire 1.69 -> 1.56.

### Trous remplis plutot que figes (2026-10-13, choix du proprietaire)
Essai dans Hatari : les trous figes **scintillent** aux bords des tuiles. Chacun des 3 tampons fige ses trous quand
le groupe entre dans *sa* fenetre, a 1-2 images d'ecart : le fond y differe d'un tampon a l'autre. Verifie par le
temoin `SOUTERX` (rendu exact) : plus de scintillement. Retenu : **trous remplis** (comme le ciel de la plaine,
`PLAINM8`) : dans un groupe d'au plus 6 pixels transparents, chaque trou prend la couleur du pixel opaque le plus
proche de sa ligne ; le groupe devient plein. Meme gain que les trous figes (composition + decoupage : moyenne 0.66,
pire 1.54), pas de scintillement ; quelques interstices bouches (racines). `SOUTERR6.BIN` (defaut de `SOUTER.PRG`,
`make_souter.py build/data R6`), verifie au pixel pres contre sa reference (`SOUTERFR` : `--ref 748 150 png 6`).

### Mode hybride (2026-10-13)
Le pire est fait de groupes melanges (1453 sur la pire fenetre : 1.11 VBL sur 1.67) : ils coutent autant en mode B
(tuile dessinee au Blitter sur le fond) qu'en mode A. Le mode B ne gagne que sur les groupes vides : il baisse la
moyenne, pas le pire. Premiere etape faite : **mode B pour les lignes sans aucune tuile** dans la fenetre (35 % des
lignes en moyenne) : la ligne montre le fond (version 0, defilement materiel a la colonne camera / 2), rien a
composer ni a effacer.
- Il faut sauter des lignes dans la composition : routines de tuile avec **entree a chaque ligne** (relais lea, lea,
  bra.w quand la position attendue n'est pas le debut de la ligne) et **sortie avant la ligne b** par un bra.w ecrit
  au debut de la ligne b de chaque routine du segment puis remis (code automodifie : pas de cache sur le 68000 ;
  remis dans l'ordre inverse, une routine peut servir a plusieurs tuiles du segment). Une rangee entiere ne coute
  rien de plus qu'avant ; les lignes hors de la fenetre ne sont plus composees.
- Liste : un segment B = 2 entrees (debut, fin) ; chaque entree coute ~800 cycles par VBL (elle attend sa ligne) et
  la generation ; contraintes : pas a une ligne d'une autre entree (ligne 16, bandes de couleurs, fin de l'anneau
  dans un segment A : 0 a 2 lignes plus tard). Un segment B coute ~9000 cycles par image (2 entrees, 2 segments A
  de plus) : au moins **8 lignes** (`B_MIN`).
- La comptabilite en C++ etait trop lente sur le 68000 (0.2-0.4 VBL : divisions 32 bits, champs de structure ecrits
  octet par octet) : en assembleur (`souter_rangees` : tuiles et masques des rangees depuis une carte de travail
  tuile * 25 / 26 / 4, gardee tant que colonne et rangee ne changent pas ; `souter_segments` ; `souter_liste`).
  Decoupage restant : 0.08-0.12 VBL (0.25 sur une fenetre a 10 segments B).
- Verifie au pixel pres : 10 segments B (`SOUTERF8`), tout en B (`SOUTERF9`), marche a travers (`SOUTERFA`), et les
  verifications precedentes.

| composition + decoupage (64 fenetres, SOUTERT6 / SOUTERT7) | moyenne | 90 % | pire |
|---|---|---|---|
| avant l'hybride (tuiles entieres, trous figes) | 1.03 | 1.30 | 1.56 |
| nouveau code, tout en A (`MODE_B=0`) | 1.04 | 1.28 | 1.52 |
| **hybride** (avec le cout des entrees de liste) | **0.66** | 1.26 | 1.54 |
Mesures d'images (rendu exact, BENCH) : marche depuis l'arrivee 1.60 -> 1.36, echelle 1.70 -> 1.40, pire fenetre
2.00 -> 2.04 a 2.12 (decoupage), fenetre a 10 segments B 1.10.
Etape suivante possible : tuiles au Blitter dans les lignes B qui en ont peu (le modele : moyenne encore en baisse,
pire inchange).

### Heros (2026-10-13)
Couleurs (choix du proprietaire, option 2 de `tools-py/apercu_heros_souter.py`, planche `shots/heros_couleurs.png`) :
places 8-15 fixes = 654, 544, 433, 322 (les bruns du fond rapproches d'un cran de bleu, partages avec les gris du
heros 545 434 323), puis 767, a00, ddd, 348 (heros) ; couleurs rares du fond fusionnees (555 -> 654, 333 -> 433,
888 -> 767). Le fond est plus gris qu'avant (visible en plein ecran).
Images (`make_souter.py heros_bloc`) : debout, course 1-6 et leurs retournees, echelle 26-30 ; animation provisoire
(pas encore la logique du jeu : `heros_tick`). Dessin par le Blitter (`objet_passe` de `src/objets.s`) apres la
composition, a x 140, ligne 101 de la fenetre (comme beast-falcon) : une passe par suite de lignes de meme mode ;
lignes A : dans le ruban (coupee a la fin de l'anneau), ce qui est recouvert est sauve puis remis avant la
composition suivante du tampon ; lignes B : dans une copie du fond par tampon (`fondb`, 59 Ko chacune), remise
depuis le fond. Les lignes 0-1 de l'anneau sont recopiees apres le heros. Verifie au pixel pres (images figees et
en marche, lignes A et B : `--ref CAM Y0 png REMPLIR HEROS`).
Cout : 0.23-0.27 VBL. Images completes (rendu exact) : marche depuis l'arrivee 1.60, echelle 1.66, fenetre a 10
segments B 1.40, pire fenetre 2.26.

### Logique de l'arbre (2026-10-14)
`src/arbre.inl` : portage en C++ de beast-falcon (`src/arbre.i`, `src/souterrain.i`) : marche contre les murs,
demi-tour, saut (table `$2dc8a`, lue dans le jeu : SAUT), echelles (approche, montee, descente, fin de montee
automatique, sortie), chute (hauteur en rangees, tables `$2c7fa` / `$2c813`, degats), points de passage (table
`$366f2` : couleurs des 3 bandes selon la position et le regard ; jeux V S C R D E : APAL), fond a mi-vitesse
(`s_fond_p`). Pas encore : coups, accroupi, creatures, ennemis, objets, passages de zone, teleporteur, musique,
priorite du heros (derriere le premier plan), sortie (ici : retour au depart).
- Positions : camera STE = `a_x - 1` (le pixel 0 de l'ecran de beast-falcon ; verifie : decor de l'original a +16 px,
  le centrage, heros a sa place) ; ligne du haut = 25 rangee + `s_sous` ; colonne du fond a l'ecran x 0 =
  `s_fond_p - 16`.
- **Verifie tick par tick contre beast-falcon** : ses scripts de test 1 et 2 (`ARBRE_SCRIPT`, BEASTM) rejoues
  (`SOUTERL1`, `SOUTERL2` : `-DTRACE=n`, positions de chaque tick sur la console), compares a une copie de
  beast-falcon construite a part avec `-DDEBUG_MEM` (tick, `a_x`, rangee, `s_sous`, image, sens ; `memtrace.sh`) :
  script 1 (marche, tronc, demi-tour, echelle, saut, sortie) identique sur les 85 ticks compares ; script 2 (chute de
  3 rangees) : positions identiques, images differentes seulement quand l'original s'accroupit (pas encore porte).
- Fluidite (`SOUTERL1`, tout le parcours) : 420 images sur 422 a 2 VBL (25 img/s).
- Plantage trouve par le proprietaire (chute dans la fosse aux piques, colonnes 2-7, rangees 44-45) : au fond, le
  heros va a gauche jusqu'au mur de la colonne 1, teste 4 colonnes devant le pointeur de carte : la fenetre commence
  avant la colonne 0 (`a_x` negatif) et les tuiles etaient lues avant la carte (adresse impaire). L'original y lit
  d'autres donnees ; ici la carte est bordee de 4 colonnes de roche (`$18`, comme les colonnes 0-1) a gauche et de 3
  vides a droite (l'original : des zeros apres la carte), le ruban a 256 octets de marge avant. Test : `SOUTERL3`
  (chute, gauche, droite, saut ; trace), `SOUTERL4` (image figee, fenetre avant la colonne 0). Pas encore : la mort
  (au fond de la fosse, l'energie tombe a 7 : l'original fait mourir le heros).
- Deuxieme plantage (meme instruction, ailleurs) trouve par un **test au hasard** (`SOUTERH1-3` : `-DAUTOTEST=8`,
  joystick aleatoire, graine `ALEA`, replace toutes les 1000 ticks sur une des 64 positions de `souter_tour.h` :
  `TOUR_SAUTS`; position en `$200` a chaque tick, `-DDEBUG_MEM` : le TOS ecrit son rapport de plantage en
  $380-$3ff) : en bas a droite, la colonne 87 n'a pas de mur ; le heros sort de la carte (l'original lirait apres
  elle). Lectures de la carte (`arbre_tuile`) et fenetre affichee bornees a la carte et a ses bordures (8 colonnes de
  roche a gauche, 12 vides a droite). Trois tests de 40 000 ticks : plus aucune erreur.

### Coups, energie, mort (2026-10-14)
Logique de la plaine (`src/jeu.inl`) reprise dans `src/arbre.inl`, dans l'ordre de l'arbre de beast-falcon : coup
de poing debout et accroupi, accroupi, coup de pied saute, coup recu (touche D pour essayer : flash puis clignotement
pendant l'invulnerabilite), mort (10 etapes : table MORT), coeur du compteur. Les coups ne touchent encore rien.
Images (bloc IMG, repertoire generique) : celles de la plaine aux memes rangs (mort en gris), echelle en 24-28 (comme
beast-falcon), leurs retournees, les 3 extensions (poing ou pied tendu : 16 px a cote), le coeur et les chiffres.
Compteur dans le bandeau (lignes 0-15, un par tampon, redessine s'il change) : cadran et coeur dans les places 1-7
(BANDEAU_PAL de la plaine), chiffres en degrade dans les places fixes 8-15 (bruns, 767, ddd) ; la ligne 16 remet les
couleurs 1-7 de la bande 0 (la meme entree que l'adresse video).
Verifie tick par tick contre beast-falcon (scripts ajoutes a une copie : 30 coups, 31 chute et mort dans la fosse) :
coups (`SOUTERL6`, 159 ticks), mort (`SOUTERL7`, 90 ticks), accroupi (script 2, `SOUTERL2`, 100 ticks) : identiques.

### Creatures de l'arbre (2026-10-14)
Systeme des creatures de la plaine (`jeu.inl` : fiches, etapes, contact, projetee par un coup) repris dans
`arbre.inl` avec les branches des souterrains de beast-falcon : apparition seulement au bord d'une rangee, sous-zone
= rangee, objets pris (cle, potions) qui ne reapparaissent plus, prise (cle : message "FIND THE DOOR IT OPENS" et icone
dans le bandeau ; potion : "FULL STRENGTH", energie au maximum), y qui suit le defilement vertical, evenement de la
base `$63a`. Donnees (`make_souter.py creatures_bloc`, bloc CREA, format de la plaine) : les 8 fiches de la zone 1
(etat `maison3`) et les 2 messages ; couleurs : la plus proche parmi les places fixes (0, 8-15).
Verifie tick par tick contre beast-falcon (trace etendue : creature active, x, y, energie) : scripts 1 et 2
(212 et 250 ticks), cle (`SOUTERC7`, script 5 de beast-falcon, 75 ticks), cle puis potion (`SOUTERC8`, script 6,
125 ticks) : identiques. Image figee apres la prise de la cle : `SOUTERC9`.
Pas encore : les creatures derriere le premier plan (fiches 2-4, rangee `$33`) sont dessinees devant.
Plantage trouve par le proprietaire (coup sur la guepe) : deux defauts du dessin des images. (1) pas de decoupe
horizontale : une image au bord ecrivait hors des 21 groupes de la ligne (dans les lignes B : avant le fond du
tampon) ; decoupee comme la plaine (mot lu d'avance au bord gauche : `debut`). (2) la zone de sauvegarde sous les
images (heros, extension, creature) debordait : agrandie, avec une garde. Le test au hasard (`SOUTERH1-3`) a maintenant
aussi les coups : 3 x 40 000 ticks sans erreur.

### Systeme B de l'arbre (2026-10-14)
Logique de la plaine (`jeu.inl`) reprise avec les branches des souterrains de beast-falcon : groupes reperes par
zone, base et rangee (3 groupes dans l'arbre : bases `$639` et `$677` rangee 0, `$707` rangee `$26`), camera du
souterrain (`a_x + 468`), sol en ligne 150, rangee 0 jusqu'a la base `$620` sans contact, coups `$15` lignes plus haut
que dans la plaine ; dessin dans les couleurs du premier plan (places 1-7), a x ecran = x - camera - 239, a la
derniere position visible a ce tick ou au precedent (`eb_visible`). Donnees : bloc ENB (`make_souter.py enb_bloc`).
Verifie tick par tick contre beast-falcon (trace avec l'emplacement 0 : actif, x, y, etape) : scripts 1 et 2 (212 et
250 ticks) identiques ; la logique ne depend pas de la cadence (`SOUTERLA` : un tick par image, 850 ticks identiques
a `SOUTERL1`). Image figee avec l'objet de la base `$677` a l'ecran : `SOUTERB9` (comme beast-falcon au meme tick :
il se confond avec la rampe de l'escalier).

### Couleurs des creatures (2026-10-14, choix du proprietaire)
Dans les places fixes, la cle (brune sur fond brun) et les creatures vertes etaient peu visibles. Une seule creature
est active a la fois : les places 8 et 14 recoivent a chaque image ses 2 couleurs principales (bloc CREA, apres les
rangs des images : 2 mots par fiche ; palette de la ligne 0 par tampon) ; ses autres couleurs : la plus proche parmi
les places fixes et ces 2. Pour les liberer : le brun clair du fond (654) fusionne dans 544, les reflets du heros
(ddd) dans 767 (planche `shots/creatures_couleurs.png`, `tools-py/apercu_creatures_souter.py`). Chiffres du compteur et
icone de la cle : sans ces 2 places. Captures : `SOUTERCA` (cle au sol), `SOUTERCB` (creature verte).
Flash du heros touche (silhouette dans la place 14) : la place 14 devient blanche pendant le flash (5 ticks ; sinon le
heros prenait la couleur de la creature, signale par le proprietaire) ; la 2e couleur de la creature aussi, ces ticks-la.

### Chenilles (2026-10-14)
`arbre_chenilles` de beast-falcon (sub_2ae5a) : deux emplacements, rangee `$d` (apparition aux bases `$655` puis
`$6a0`-`$6ff`), marche a gauche l'une derriere l'autre, attaque au contact, blocage de la marche a droite (d <= 8),
coup de poing accroupi vers la droite qui les enfonce (table `$2ae40`) ; images (etat `maison7`, 7 de 80x45) dans les
couleurs du premier plan, x ecran 145 + d, lignes 105-149. Ecart : l'original colle le rectangle de l'image dans le
premier plan (zeros compris : les tuiles du rectangle disparaissent) ; ici elle est dessinee par-dessus (meme rendu
hors des tuiles : le rectangle est au-dessus du sol du couloir).
Verifie tick par tick contre beast-falcon (son script 8, `SOUTERCC`, trace avec la chenille A : actif, x, image,
hauteur) : 224 ticks identiques. Image figee : `SOUTERCD`. Corrige au passage : pendant le clignotement du heros
(invulnerabilite), les objets dessines avec lui (creature, systeme B) l'etaient une image sur deux aussi.

### Guerriers (2026-10-14)
`arbre_guerriers` / `arbre_guerriersg` de beast-falcon (sub_2b2fc, sub_2b7ec) : deux guerriers venant de droite
(rangees `$1e`, `$2e`, `$c`) et deux venant de gauche (rangees `$26`, `$2e`, `$c`, 6), apparition au hasard derriere le
bord de l'ecran, marche vers le heros jusqu'a une limite, attaque (son `$388`, coup a la poussee), repos de `$32` ticks ;
blocage de la marche (d <= `$16` a droite, `$1c` a gauche) ; coups de poing : debout vers la droite (d <= `$1c`), vers
la gauche debout ou accroupi (d <= `$24`), accroupi vers la droite apres les chenilles (A a `$1c`, B a `$26`) ; touches,
ils s'enfoncent (table `$2b2b8`). Images (etat `maison3`, 6 par sens, 57 lignes) dans des boites de 64 px, couleurs du
premier plan, lignes 93-149, x ecran 113 + d (a droite), 144 - d (a gauche). Meme ecart que les chenilles : dessines
par-dessus au lieu d'etre colles dans le premier plan.
Generateur pseudo-aleatoire `hasard` de beast-falcon (graine 0 au depart du test) ; pour rester synchrone avec ses
traces, le tirage de la tuile animee `$4f` (griffe, tous les 6 ticks en zone 1) est fait aussi, sans le rendu (tuiles
animees : pas encore). Les gouttes (rangee `$2e`, bases `$730`-`$815`) en tirent aussi : pas encore faites, donc les
guerriers de la rangee `$2e` ne sont pas comparables a beast-falcon pour l'instant.
Verifie tick par tick contre beast-falcon (scripts 32 et 33 de sa copie de travail, `-DTRACE_GUER` : actif, x, image,
hauteur de chacun des 4) : `SOUTERG1`/`SOUTERG2` (couloir des guerriers, rangee `$1e`, guerriers A et B, 549 ticks
identiques, coups recus et enfoncements compris), `SOUTERG3`/`SOUTERG4` (rangee `$26`, venant de gauche, 497 ticks
identiques). Test au hasard depuis le couloir : `SOUTERH4`.

### Gouttes, boule du griffon, tuiles animees, teleporteur (2026-10-14)
Portes de beast-falcon (`arbre_gouttes`, `arbre_boule`, `boule_coup`, `arme_logique`, `proj_lance`, `arbre_proj`,
`arbre_tuiles_anim`, `arbre_tele`), meme ordre dans le tick.
- **Gouttes** (rangee `$2e`, bases `$730`-`$815`) : deux gouttes, avec les effets croises de l'original (attente de
  l'une dans le mot de l'autre, octets qui debordent) ; tant qu'elles sont la, la creature n'avance ni ne s'affiche.
  Image 16x31 (etat `boule`), couleurs 69b 368 146 : places 8 et 14 (les 2 plus frequentes), 146 -> 348.
- **Boule du griffon** (base `$707`, rangee `$26`, regard a gauche) : rebond, 7 chocs puis le bris (couleurs du feu),
  puis l'**objet 1 en main** : poing anime (4 images de 6 ticks, extension `SO_ARME1`), et a chaque coup de poing un
  **projectile** (32x45) qui enfonce les guerriers venant de la gauche (vers la droite : le monstre de la zone 2, pas
  encore). Pas de son a l'elan avec l'objet, pas de coup tant qu'un projectile vole. Musique 2 au bris : pas encore.
- **Couleurs dynamiques** (places 8 et 14) : gouttes, sinon creature, sinon boule (bleue ou en feu), sinon projectile
  (`SO_DYN` : 2 couleurs par jeu, les autres au plus proche parmi les places fixes). Un projectile en meme temps qu'une
  creature prend ses couleurs (rare : arriere de la boule).
- **Tuiles animees** : flammes `$58` (4 exemplaires, rangee `$1e` : `$58`-`$5a`, 8 ticks chacune) et griffe `$4f`
  (rangee `$26` : `$4d`, `$4e`, `$4f`, `$4e` au hasard tous les 6 ticks). Elles sont pleines : composees seulement en
  entrant dans la fenetre ; a chaque changement d'image, l'octet de la carte change (entrees suivantes) et les
  exemplaires visibles sont redessines dans chaque tampon (`tuiles_animees`, bit par tampon).
- **Teleporteur** (base `$856`, rangee `$26`) : jeu arrete, l'ecran se referme de 4 lignes par tick en haut et en bas
  (23 ticks), l'image descendant avec lui, puis rouvre a la base `$85e` rangee `$11` (24 ticks). Sur STE, par la liste
  du Timer B (`preparer_liste`) : lignes noires (adresse video sur un tampon de zeros), image et bandes de couleurs
  decalees de `t_bord` lignes, sans mode B pendant l'effet.
- **Griffon** : il bloque la marche a gauche (original `$2ee64` : sous terre, base `$6a4` rangee `$26`), test absent de
  beast-falcon (le heros y traversait le griffon jusqu'au mur de lave) : corrige ici, a porter sur le Falcon
  (`docs/ecarts-falcon.md`). `SOUTERK1` : a gauche depuis la droite du griffon (arret a a_x 332).
- Les gouttes (et le heros, `heros_derriere`) sont derriere le premier plan, comme l'original (priorite faite ensuite :
  voir la revue du proprietaire).
Verifie tick par tick contre beast-falcon (copie de travail, scripts 34, 15 (le sien), 35) : `SOUTERD1` (gouttes,
depart de BEASTS, 549 ticks dont 117 avec des gouttes, `-DTRACE_GOUT`), `SOUTERE1` (boule : chocs, bris, projectiles,
547 ticks, `-DTRACE_BOULE`), `SOUTERJ1` (teleporteur, 224 ticks) ; les traces precedentes restent identiques (le
tirage de la griffe est le meme). Rendu exact inchange (`SOUTERF1/F2/F8/FR/FA`). Fluidite (images a 2 / 3 VBL) :
script 1 398 / 15, guerriers 545 / 0, gouttes (rangee `$2e`, 4 guerriers en plus) 362 / 122, boule 498 / 32.

### Zone 2 : carte du puits et passages (2026-10-14)
- **Donnees** : deuxieme jeu de blocs dans SOUTER.BIN (`CARTE2`, `TTYPES2`, `TDATA2`, `CODE2`, `CTAB2`, `LMASK2`,
  `CDEB2`) : carte de l'etat `puits3`, 192 tuiles de l'etat `passage1` (completees a 256 vides), trous remplis comme
  l'arbre ; tuiles compilees : 224 Ko (fichier : 2,69 Mo, + 608 Ko). Couleurs : APAL passe a 28 jeux (rangs des
  constantes `A_*` de beast-falcon : zone 2, zone 3, eclair, apres le gardien). Meme fond que l'arbre.
- **Rendu** : `zone_tuiles(k)` met les pointeurs de la composition sur le jeu k et fait tout recomposer ; camera =
  `a_x - 1 - 32 * a_coldec` (zone 2 : la carte du puits commence 38 colonnes plus loin). Tuiles animees par jeu.
- **Logique** (beast-falcon `arbre_zone1-3`, `arbre_vers_zone2/1`) : passage en zone 2 en passant la base `$8ce` rangee
  `$c` (retour a la base `$1be6`), zone 3 en rangee `$1c` (bases `$1fd6` / `$1fb6`) ; base + `$1388`, camera + 10000
  en zones 2-3 ; statue (tuiles `$80`-`$89`, colonnes 5-6, rangees 13-17) posee a la premiere entree (`carte_ecrire`),
  retiree au depart d'une nouvelle partie ; la statue arrete la marche a gauche ; points de passage des zones 2 et 3
  (`arbre_table2/3`), dont la limite des bandes 0-1 a la ligne 30 (`BANDES_Y[0]`). Les guerriers des tables (rangee
  `$c` et 6 de la zone 2) y apparaissent. Base `$1c2f` rangee 0 : la marche a gauche s'arrete aussi (original
  `$2ee78`, absent de beast-falcon, comme le griffon). Retraits de l'arbre (objet en main perdu a 3 endroits).
- Corrige au passage : le tirage de la griffe (`$4f`) ne se fait qu'en zone 1 (comme beast-falcon).
- Pas encore : monstre de la zone 2 (et l'eclair, les projectiles sur lui), creatures et systeme B des zones 2-3,
  levier, porte du bas, cle 2, gardien et objet de la zone 3, musique, le puits.
Verifie : rendu exact de la zone 2 (`SOUTERZ1`-`Z3` : 2 vues figees, 150 images en mouvement, `-DZONE_DEPART=2`,
`make_souter.py --ref ... 7e argument 2`) ; logique identique a beast-falcon sans le monstre (copie de travail
`-DSANS_MONSTRE`) : `SOUTERZ4` (script 7 : passage en zone 2 et retour) et `SOUTERZ5` (a droite en zone 2 : guerriers
de la rangee `$c`, coups recus), 299 ticks chacune ; traces de l'arbre inchangees ; tests au hasard H1-H6 sans
plantage (`SOUTERH6` : depart en zone 2, `-DARBRE_ZONE=2`).

### Zones 2-3 completes, le puits, le son (2026-10-14)
Porte de beast-falcon (`arbre.i`, `puits.i`), meme ordre dans le tick ; verifie tick par tick (copie de travail de
beast-falcon, `-DDEBUG_MEM` etendu).
- **Monstre de la zone 2** (`arbre_monstre`) : pose a la premiere entree (x `$2f54`), vitesse par phases, rattrape :
  energie 0 ; couleurs des bandes 0-1 a l'entree (`$3beba`) : les siennes (d'ou le couloir rouge et gris sans lui) ;
  image 160x150 dans les couleurs du premier plan, **dessinee masquee** (l'original la colle en bloc, zeros compris :
  les tuiles du rectangle disparaissent ; ecart, comme les chenilles). Coups (`monstre2_coup`) : poing debout a `$26`,
  accroupi a `$1c`, pied a `$2a` : eclair (bandes 0-1 blanches 2 ticks) ; seuls les projectiles de l'objet 1 comptent
  (`$46`-`$50`, hors eclair) ; au 19e : **explosion** (jeu arrete 30 ticks ; lignes 0-149 en mode B = le fond seul,
  eclats du systeme B : 20 sur le monstre, 6 sur la statue), puis monstre, statue et objet en main disparaissent,
  couleurs `$5af9e` / `$3bf0e`. Pas de chenilles ni de guerriers tant qu'il existe. Cout : ~15 % d'images a 3 VBL
  pendant qu'il est a l'ecran (image de 11 groupes x 150 lignes : sauvee, dessinee, effacee a chaque image).
  Test : `-DMON_COUPS=n` (projectiles deja recus).
- **Creatures** des zones 1-3 (48 fiches + 5 messages : cle, potion, potion de la zone 3, objet de la zone 3), choisies
  par la zone ; objets deja pris par base et sous-zone (table `objets_pris` de beast-falcon) ; prises : 2e cle (icone
  dans le bandeau, x 280, effacee a l'ouverture de la porte), potion de la zone 3, objet de la zone 3 (en main :
  "power punch", 5 images de 3 ticks, `SO_ARME2`) ; retraits de la zone 3.
- **Systeme B** des zones 1-3 (22 groupes, 23 scripts, 60 images dont les 7 de l'explosion), groupes choisis par la
  zone ; pas de contact en rangee 6 jusqu'a la base `$1dbc` (levier).
- **Levier** (zone 2, rangee 6) : coup de poing debout vers la gauche (base <= `$1dbc`) ; baisse : la bulle de l'objet
  de la zone 3 disparait (base `$1c50` rangee `$24`), l'objet descend.
- **Gardien** (zone 3, rangee `$33`, dragon rouge) : seul le dragon est touche ; 20 coups avec l'objet de la zone 3 :
  explosion (15 eclats), barriere ouverte (colonne 81, rangees 53-56 effacees ; remise a la partie suivante).
- **Porte du bas** (rangee `$33`, base `$2107`) : avec la 2e cle, ouverte, elle mene en bas du **puits** : mode a part
  (`puits_tick` : l'echelle seule, x fixe sur la colonne 81, fond noir, couleurs `$5afac`, pas de mode B) ; en bas,
  gauche : retour en zone 3 ; en haut : sortie (vers la plaine ; ici, retour au depart). Marche a droite arretee a la
  porte et a la barriere (tant que le gardien vit). Sol `$aa` et trous `$32`-`$35` : zone 1 seulement (beast-falcon).
- **Son** : banque des souterrains de beast-falcon (`son_puits.bin` -> `SONPUITS.BIN` / `.COR`), lecteur original et
  mixeur de la plaine (6258 Hz) ; morceaux : 1 au depart, 3 rangee `$26` (base `$712`) et a l'entree de la zone 2, 2
  (base `$7b4`, boule brisee, monstre et gardien abattus, retour du puits), 4 le puits ; bruitages (`bruit`). Cout :
  sur le script 1 de l'arbre, 277 images a 2 VBL / 93 a 3 (sans le son : 398 / 15) ; `SOUTERS0` : sans le son.
Verifie (traces identiques a beast-falcon) : `SOUTERM1`/`M2` (monstre : scripts 13 et 16, coups, eclair, projectiles,
mort du heros ; 290 ticks), `SOUTERM3` (explosion, `-DMON_COUPS=18`), `SOUTERW1` (zone 2 rangee 0, 2e cle),
`SOUTERV1` (levier), `SOUTERX1`/`I1` (zone 3 rangee `$24`, bulle et objet, levier leve / baisse), `SOUTERY1`/`Y2`
(zone 2 rangee `$14`), `SOUTERR1` (gardien), `SOUTERU1` (porte du bas, puits ; trace ajoutee a `puits_tick` de la copie
de travail). Ecart attendu : `SOUTERW2` (a gauche en rangee 0 : arret a la base `$1c2f`, absent de beast-falcon).
Toutes les traces precedentes restent identiques ; rendu exact inchange (`SOUTERF1/F2/F8/FR/FA`, `SOUTERZ1-Z3`) ; tests
au hasard H1-H8 sans plantage (H7 : jusque dans le puits ; H8 : le monstre). Memoire : SOUTERR6.BIN fait 2,83 Mo ;
il reste 187 Ko libres sur 4 Mo au lancement de SOUTER.PRG (dans le jeu complet, la plaine est dechargee sous terre).

### Revue du proprietaire (2026-10-14) : corrections
- **Priorite derriere le premier plan** (faite) : `image_derriere` / `pp_par_dessus` : apres le dessin de l'objet, les
  pixels opaques des tuiles (masque et plans de TDATA) sont recopies par-dessus dans son rectangle, lignes 0-149 de la
  fenetre (et au-dessous pour les creatures dont le bit 1 est mis), hors des lignes en mode B. Pour le heros, son
  extension, les gouttes, la boule et le projectile quand `heros_derriere` (points `A_DERRIERE` de l'arbre), et les
  creatures derriere le premier plan (fiches 2-4 de l'arbre : les serpents verts de la rangee `$33`, ou le heros
  derriere). Ces serpents ne blessent pas le heros dans l'original non plus (`$3568a` : ni coup ni prise derriere le
  premier plan) ; dessines devant, ils semblaient le traverser. Cout faible (sans le son, couloir des guerriers : 490 /
  37 images a 2 / 3 VBL, contre 545 / 0 avant).
- **Le heros disparaissait pendant l'explosion du monstre** : 26 eclats + le heros depassaient les 24 traces par image
  (le heros, dessine en dernier, n'avait plus de place) : `TRACES` = 64.
- **Puits** : le STE montre 320 px, l'original 288 ; avec la camera fixe du puits, la marge de gauche montrait la
  colonne 80 de la carte (un mur absent de l'original, etat `puits4`). D'abord des marges noires dessinees comme objets
  (`SO_MARGE`) ; depuis le 2026-10-16 (choix du proprietaire), le puits est vu 16 px plus a droite (`PUITS_DEC`, heros
  dessine d'autant plus a gauche) et les marges ont disparu. **Defilement du puits** (2026-10-16) : fond noir et fixe,
  pas de tuiles animees : seules les lignes absentes de la fenetre precedente du tampon sont composees (une ligne de
  l'anneau garde le decor de sa ligne du monde tant qu'elle reste visible ; `composer_fenetre`, sautees comme un
  segment B) : composition 1.44 -> 0.05 VBL ; puits 4.4 -> 2.0 VBL par image (100 % a l'heure, ~1.1 VBL de travail).
- **Couleurs des echelles** (signalees a deux endroits) : les jeux de couleurs des bandes sont identiques a beast-falcon
  (`-DTRACE_BANDES`, `SOUTERK2`-`KB`) ; la cause est la largeur : le STE montre 16 px de plus de chaque cote que
  l'original, qui change les couleurs avant que ses bords ne montrent les tuiles concernees. Six points de passage ont
  une echelle dans cette marge du cote ou l'on arrive (zone 2 : `$1f26`, `$1ee6`, `$1fe6`, `$1f9d` vers la droite ;
  zone 3 : `$1d96` vers la droite, `$1c46` vers la gauche) : leur changement est avance de 32 px (16 unites de base)
  dans le sens de la marche (`point_t.av`, choix du proprietaire). Verifie : `SOUTERKC` (zone 3, base `$1d96` :
  changement a `$1d86`, l'echelle entre a droite dans ses couleurs).
- Son : le cout reste le principal (couloir des guerriers : 198 / 226 images a 2 / 3 VBL avec le son, 490 / 37 sans ;
  gouttes : 228 / 86 / 93 a 4 VBL, 314 / 154 sans). `SOUTERQ1` / `Q2` : ces mesures sans le son.

### Compteur fixe (2026-10-14, choix du proprietaire)
Comme la plaine : coeur fixe (image 4, `COMPTEUR_IMAGE` ; `-DCOMPTEUR_ANIME=1` : anime) ; le bandeau n'est plus
redessine qu'au changement d'energie ou des cles (avant : a chaque image du coeur, dans chacun des 3 tampons). Gain
(images a 2 / 3 / 4 VBL, avec le son) : script 1 de l'arbre 275 / 93 -> 344 / 51 ; couloir des guerriers 198 / 226 ->
347 / 131 ; gouttes 228 / 86 / 93 -> 246 / 125 / 56.

### Profil en jeu et optimisations (2026-10-14)
`-DPROFIL` (avec `AUTOTEST=7` et `TRACE`) : temps par poste pendant une partie scriptee, logique et son compris
(centiemes de VBL par image ; budget a 25 img/s : 200) ; `SOUTERP1`-`P8` : script 1 de l'arbre, couloir des guerriers,
gouttes, monstre, avec et sans le son. Avant : objets (dessin + effacement) 77-130, logique 25-40, composition 35-55,
le son ~+15 % partout.
- **Essai abandonne** : ne plus sauver le decor sous les objets (ne remettre que les groupes pleins du rectangle,
  `pleins_rect` ; la composition refait les autres) : aucun gain, la sauvegarde ne coute presque rien et la remise par
  `pleins_rect` un peu plus que la copie.
- **Images recadrees** (`make_souter.py` : lignes et colonnes transparentes des bords enlevees, coin dx, dy dans le
  repertoire, entrees de 16 octets ; `recadrer`) : guerriers (boites de 64 px pour 32), creatures, eclats... ; rendu
  identique (images figees de 6 parties : `SOUTERO1`-`O6` contre `SOUTERA1`-`A6`, donnees sans recadrage
  `SOUTNR6.BIN` = `SOUTER_RECADRE=0`) ; donnees : 86 Ko de moins. Gain (images a 2 / 3 / 4 VBL) : guerriers avec le son
  294 / 162 -> 463 / 55, sans 527 / 12 -> 545 / 0 ; gouttes avec le son 237 / 108 / 70 -> 292 / 150 / 14, sans 314 / 154
  -> 488 / 38 ; monstre : peu de gain (une image de 160x150 pleine).

### Logique (2026-10-14)
Profil detaille (`-DPROFIL` : postes de `arbre_tick`) : le heros ne coute que 2 (centiemes de VBL par image) ; le
systeme B (6-7) et les creatures (5) parcouraient a chaque tick toutes leurs tables (22 groupes, 48 fiches, 28 bases
d'arret). **Index par zone et rangee** (`index_construire`, au depart ; ordre des tables garde) : systeme B 6 -> 2,
creatures 5 -> 0-1, logique 26 -> 17 (guerriers), 28 -> 19 (gouttes), 23 -> 14 (monstre). Le reste : guerriers 4-5,
fonctions de fin de tick negligeables (le chronometre lui-meme coute ~0.3 par point de mesure et par image).
Aussi : `script_joystick` (tests) lit le script de proche en proche (il le reparcourait depuis le debut a chaque tick,
ce qui gonflait la logique mesuree). Traces toutes identiques a beast-falcon. Affichage avec le son (images a 2 / 3 /
4 VBL) : guerriers 463 / 55 -> 518 / 18 ; gouttes 292 / 150 / 14 -> 340 / 134 / 2 ; script 1 344 / 51 -> 355 / 44.

### Dans le jeu complet (2026-10-15)
Un seul programme (`BEASTSTE.PRG`) : `src/souter.cpp` compile en module (`src/souter_mod.cpp`, `-DSOUTER_MODULE` : sans
programme principal ni reglage de la machine ; `souterrain(souter_param_t &)` : entree arbre / puits, energie ; retour :
sortie arbre / puits / mort / Echap, energie). Comme l'original, la plaine et les souterrains ne cohabitent pas : tas a
marque (`mem_alloc`, `src/plaine.cpp`), la plaine est liberee en entrant, le souterrain s'installe a sa place, puis la
plaine est relue du disque (`niveau_souterrain` : ecrans de chargement de l'entree et de la sortie, liste noire et son
arrete avant de reutiliser le tas). Etat des souterrains garde d'un passage a l'autre (cles, levier, objets pris...) et
remis a zero a chaque partie (`souterrain_nouvelle_partie`).
- **Memoire** (4 Mo, Hatari, EmuTOS) : tas 3 698 244 octets ; plaine jusqu'a 3 688 924 (marge 9 Ko), souterrains
  jusqu'a 3 601 028 (97 Ko). Le code du module (~35 Ko + 13 Ko de variables) reste en memoire : en `-Ofast` (reglage
  d'AGT) le code du jeu faisait 98 + 47 Ko et la plaine ne se rechargeait plus ; en `-O2` 38 + 35 Ko, vitesse presque la
  meme (plaine, tour PLAINEN8 : 2.26 -> 2.27 VBL par image ; souterrains, images a 3 VBL : 46 -> 50, 19 -> 28, 133 ->
  140 sur ~400-530). **A faire** : plus de marge pour la plaine (vraie machine : accessoires, pilote de disque dur) ;
  piste : recadrer les images de OBJETS.BIN comme celles des souterrains (~59 Ko).
- Au retour, rubans de la plaine neufs : `plaine_activer` remet `fenetre_prec` (groupes pleins et figes a reecrire ;
  sans cela, rectangles noirs sur le toit du puits) et `plans_deja`.
- Tests : `BEASTPM` (puits), `BEASTAM` (porte de l'arbre) : sans intro ni titre, entree, sortie par un joystick scripte
  (`ARBRE_SCRIPT` 27 : haut ; 28 : gauche), retour devant l'entree, en boucle. La console TOS ne sort plus rien pendant
  la partie : mesures du tas en `$210` (`MEM_TAS`), lues par le debogueur de Hatari (`m $210-$21c`).
- Pas encore : le message "IT OPENS" et l'image de la porte ouverte a l'entree de l'arbre.

### Debordement du masque des objets (corrige le 2026-10-15)
`masque_tampon` (masque decale d'une passe, src/objets.s : mots x lignes) faisait 3 x 52 mots, la taille du heros ;
le gardien de la zone 3 (et toute passe de plus de 156 mots) debordait sur les tableaux suivants, puis, apres la
reorganisation de la memoire du module, sur `liste_attente` : plantage au depart de `SOUTERR1` / `SOUTERK8`
(adresse impaire dans `liste_vbl`), qui pouvait aussi toucher le jeu complet pres du gardien. Maintenant 21 x 184 mots,
alloue au depart (pas dans la memoire permanente : marge de la plaine) ; `traces` borne aussi (TRACES). Traces de
nouveau identiques (R1, K8). A noter : la paire `SOUTERO2` / `SOUTERA2` (meme partie avec les images recadrees ou
non) differe deja avant (la partie diverge avec `SOUTNR6.BIN`) ; les vraies donnees (recadrees) restent identiques a
beast-falcon (`SOUTERD1`, script 13 : 549 ticks).

### A verifier plus tard : la guepe qui reapparait dans le sol
Signale par le proprietaire : en descendant l'echelle, la guepe se retrouve en bas, dans le sol. Cause : le y des
creatures tient sur un octet dans l'original (`$37c2b`, `sub_2e58c` : `sub.b` du defilement vertical) ; la guepe
monte, le defilement la fait encore monter, l'octet repasse de 0 a 255 et elle revient par le bas. Beast-falcon fait de
meme (sa trace : y 203 au tick 528 du script 1), le STE aussi (identique tick par tick). A confirmer dans l'original
(FS-UAE) ; puis decider : fidele, ou ecart (une creature sortie par le haut disparait).

### Ou on en est par rapport au budget
A 25 img/s : 2 VBL par image pour tout. Le decor seul en prend 1.6 a 2.0 dans l'arbre : avec le heros (~0.15), les
ennemis, 2 ticks de logique et le son, l'arbre serait a ~15-20 img/s en marche. Pistes, estimees avec le modele
(composition seule ; moyenne / pire sur les fenetres du heros) :
| piste | moyenne | pire | travail |
|---|---|---|---|
| actuel (rangees entieres) | 1.21 | 1.96 | - |
| rangees partielles (seulement les 184 lignes visibles) | 1.08 | 1.68 | moyen (points d'entree par ligne dans les tuiles) |
| hybride A/B par ligne (B : la ligne montre le fond, tuiles par le Blitter, 60-140 cycles par groupe) | 0.47-0.63 | 1.19-1.49 | gros (tampon du fond, tuiles decalees au Blitter, restauration) |
Immobile, rien ne bouge par rapport au ruban : la composition pourrait etre sautee (gain au repos seulement, pas
sur les pics). Couleurs du heros (fusions dans le fond) : pas encore faites.

## Questions ouvertes
- Bandeau de l'energie en haut (lignes 0-15) : decor 16 lignes plus bas que sur le Falcon (qui le met en 0-183, bas noir).
- Cadence : 25 img/s comme la plaine (Quality) ; rien ne s'oppose a garder cette cible.
- Le jetpack (zone 8, defilement horizontal seul, fond qui defile) : meme moteur, a etudier avec le chateau.
