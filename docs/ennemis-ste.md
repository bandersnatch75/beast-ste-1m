# Ennemis et combat de la plaine (STE)

Portage de la logique de beast-falcon (`src/beast.s`, relevee dans l'original : voir
`~/Projets/beast-falcon/docs/analysis.md`, sections "Energy, hits, death" a "Creatures in
sprites 6-7") : heros (demi-tour, saut, accroupi, coup de poing debout et accroupi, coup de pied
saute, coups recus, flash, clignotement, mort), energie, ennemis du systeme B (gobelin, boules,
tentacules, yeux), obstacles du systeme A (cairns, statue, debris, bonus), creatures (rocher,
chauve-souris, panneau IN, lezard, fourmis, monstre de la statue...), pieges (pic, piege au sol),
fosse de l'extremite gauche, message WELCOME, explosion du gobelin, eclair du premier plan.

## Organisation
- `src/jeu.inl` (inclus par `plaine.cpp`) : la logique, un tick de 50 Hz, en C++, fonction par
  fonction comme `beast.s` (memes noms, adresses de l'original en commentaire).
- `tools-py/make_objets.py` -> `OBJETS.BIN` + `objets.h` : images au format du Blitter et tables
  (systemes A/B au format `enb8` de beast-falcon, creatures au format `creatures8`, saut, mort,
  chute des debris, palettes de l'eclair et de l'explosion) ; reprend les fonctions d'extraction de
  `make_assets.py` de beast-falcon. Zone 0 seulement (la zone 4, fin de la plaine, n'est pas portee).
- `src/objets.s` : dessin d'une passe par le Blitter ; `plaine.cpp` ("Objets") : decoupe en passes,
  sauvegarde / restauration, ordre de dessin.

## Dessin des objets : le Blitter, decalage au dessin
Lecon de beast-falcon : la memoire est le facteur limitant. Les versions decalees (16 par image)
de tous les objets ne tiendraient pas en 4 Mo (le heros seul en prenait 349 Ko dans PLAINE.BIN) :
le Blitter du STE decale gratuitement. Images : 4 plans + masque, lignes de w + 2 groupes (groupes
vides avant et apres). Pour une **passe** (lignes consecutives de meme destination et de meme
decalage fin : mode A = ruban, mode B = copie du fond d'une bande ; meme zone de palette) :
1. le masque est decale par le Blitter dans un tampon ;
2. ligne par ligne, par colonne de 3 mots : un transfert de 4 "lignes" (les 4 plans, increment Y
   = 2), le masque decale servant de **masque de fin** (premier, milieu, dernier mot), FXSR (un
   mot lu d'avance : on peut commencer a n'importe quel mot, d'ou la decoupe a la fenetre).
Transferts courts en mode HOG (~160 cycles) : la liste d'affichage (Timer B) n'est pas retardee.
Semantique verifiee dans le source de Hatari (`blitter.c`) : la lecture FXSR avance de l'increment
X ; l'increment Y remplace X apres la derniere lecture de la ligne ; masque 1 au premier mot, 3 au
dernier, 2 entre ; le numero de ligne de la demi-teinte **decroit** si l'increment Y de
destination est negatif (cas de nos transferts de plusieurs mots) ; ecrire BUSY = 0 met en pause
un transfert non HOG (pas utilise).
- Decoupe : le ruban ne doit pas deborder de la fenetre (un groupe hors fenetre est celui d'une
  autre ligne) ; la copie du fond est decoupee a sa fenetre (bande).
- Ce que l'objet recouvre est remis a la prochaine image du tampon, dans l'ordre inverse : lignes
  A depuis une copie faite avant le dessin (copie deroulee, `copie_rect`), lignes B depuis fond0.
- Flash (heros touche) : demi-teinte du Blitter (plans d'une couleur claire de la zone) au lieu de
  la source. Les montagnes n'ont pas de blanc (la plus claire, a98, ne se voyait pas sur les pitons :
  signale par le proprietaire, "seuls les pieds") : la silhouette y prend la place du pagne (8), que
  la liste d'affichage passe au blanc (fff) a la ligne 97 pendant le flash (immediat retouche,
  `flash_imm`). Clignotement : une image sur deux. Mort : images grises (`HEROS_MORT`).
- Heros : meme chemin (images 0-23 de beast-falcon, retournees, et le poing qui depasse). Verifie
  au pixel pres contre le rendu de reference (F1-F5 : 0 pixel different, lignes A et B).
- Ennemis A et B : dessines avec leur masque. Ecart : l'original les copie en rectangle opaque
  dans le premier plan (un arbre derriere est cache dans le rectangle) ; ici les arbres restent
  visibles autour d'eux.

## Couleurs
- **Palette du premier plan selon la position** (comme l'original, `loc_36e0e`, 11 passages de la
  zone 0 : gris au puits, cairns et statue gris, etc.) : les couleurs 9-15 (arbres, objets A et B)
  sont les memes sur les lignes 0-174, seule la palette de la ligne 0 change (en-tete de la liste
  d'affichage, ecrite par `liste_vbl`), sans cout. Eclair (obstacle touche) et explosion du
  gobelin : idem, palettes de l'original. (Signale par le proprietaire : puits et cairns verts.)
- Ennemis A et B : couleurs du premier plan de l'original (1-7 -> places 9-15) ; une variante.
- Heros, creatures, pieges, energie : couleur la plus proche parmi les places **stables** de chaque
  zone (lignes 0-75, 76-96, 97-169, 170-174 ; places des arbres 9-15 exclues : elles changent selon la
  position ; degrade des montagnes exclu) : 4 variantes par image, choisies ligne par ligne au dessin
  (seulement celles des zones ou l'image peut se montrer : heros 76-174, energie 0-75, pieges au sol).
- Les ombres du heros (434, 323) existent dans toutes les zones ou un objet peut se trouver : bas du
  ciel (lignes 76-96, places de ccc et 678 qui n'y servent pas) et herbe haute (434 a la place du
  pagne 348). Signale par le proprietaire : pieds bleus (ombres converties en 348) et haut des
  monstres bleu ciel ou gris clair au-dessus de la ligne 97.
  Pour liberer la place des ombres du heros (434, 323 ; avant : bruns des troncs 442/331, qui
  seraient devenus rouges dans la palette des cairns), fusions dans les montagnes : ba9 -> a98,
  655 -> 766, 778 -> 878 (debut du degrade) (`make_plaine.py`, `FUSIONS_FOND`).
- WELCOME : lignes 70-79, le gris 778 devient 777 et sa place prend le rouge du "IN" du puits
  (a00) : message en rouge et noir (demande du proprietaire ; l'original : degrade de rouges).
- Energie (lignes 0-14) : 777 -> 888 et ccc -> bbb (rares sur ces lignes), 778 n'y sert pas : places
  du contour du cadran (660), de son fond (005, bleu fonce ; avant : noir) et des chiffres. Dans
  l'original les chiffres ont une couleur par ligne (degrade du bleu 335 au brun ba9) : ici deux
  tons, bleu 668 (lignes 0-7) puis brun 876 (8-14), un seul changement de palette. L'aiguille prend
  le bleu-gris du ciel (678). Places reperees par leur couleur (`make_plaine.py`, `PLACES`).
- Ecart : lezard bleu = bleu du pagne du heros (348) ; creatures hautes dans le ciel en gris.

## Images recadrees (2026-10-15)
`make_objets.py` (`Images.ajouter_indices`) recadre chaque image sur ses pixels : entree de 28 octets dans IMG
(`OB_ENTREE` : w, h, masque, 4 variantes, puis dx, dy = coin de la boite d'origine) ; `objet_e` / `objet_fixe` decalent
le dessin et convertissent les lignes l0 a l0 + h (dessin partiel du heros) ; `OBJETS_RECADRE=0` : boites entieres.
L'en-tete des ennemis (ENB) garde les tailles d'origine (logique). Rendu identique au pixel pres (8 images figees avec
ennemis : combat, actions du heros, boules, statue, cairns, zone 4 ; ecran de titre). OBJETS.BIN 954 -> 775 Ko ; en
memoire 55 Ko de moins : marge du jeu complet quand la plaine est chargee 9 -> 64 Ko (souterrains : 97 Ko).

## Porte de l'arbre-maison (2026-10-15)
Comme beast-falcon : en entrant (haut devant la porte, bases $147-$14e), son $389, "IT OPENS" (etat maison1, meme place
et memes couleurs que WELCOME : `OB_OUVRE`, `welcome_img`) et la porte ouverte (`OB_PORTE` : $3aea0 de maison1, 32x46,
couleurs du premier plan dans les places 9-15 ; ligne 129, x 128 + decalage fin du premier plan ; jusqu'au changement
de niveau), sous le heros. L'original montre aussi des fleches rouges "IN" au-dessus et au-dessous de la porte
(etat maison1) ; beast-falcon ne les a pas non plus : a etudier.

## Memoire
OBJETS.BIN : 702 Ko (187 images ; masque non decale). PLAINE.BIN sans le heros pre-decale :
-349 Ko. Memoire libre apres chargement (PLAINEME, avec PLAINE.BIN, le plus gros) : **56 Ko** (reserve de sauvegarde
sous les objets : 16 Ko par tampon) ;
~205 Ko avec PLAINM8.BIN (le jeu).

## Mesures (Hatari, STE au cycle pres)
Un heros (52 lignes, 3 passes, lignes A : 1,2 Ko sauves), en cycles : effacer 11 800, dessiner
42 700 dont ~27 000 de transferts (~390 cycles par ligne : Blitter plus lent que mon estimation)
et ~15 000 de C et de copie. Ancien heros (versions decalees, processeur) : ~34 000 en tout.

| toute la plaine, boucle Quality avec son | a l'heure (2 VBL) | 3 VBL | 4 | 5+ | moyenne |
|---|---|---|---|---|---|
| decor + heros, avant (PLAINEN8, 5d94d81) | 82 % | 10 % | 5 % | 3 % | 2.29 |
| decor + heros par le Blitter (PLAINEN8) | 80.7 % | 10.6 % | 5.1 % | 3.6 % | 2.31 |
| avec ennemis, combat, energie (PLAINEKP, invincible) | **71.7 %** | 20.4 % | 5.2 % | 2.7 % | 2.39 |
Profil PLAINEKP (VBL par image) : objets 0.65, effacer 0.17 (arbres 0.43, mur 0.29).

Pistes : affichage de l'energie (3 objets redessines a chaque image, ~0.1 VBL), boucle par ligne de
`objet_passe` (~170 cycles de processeur par transfert), objets larges (gobelin : 9 groupes x 68
lignes) en 2 passes par plan (masque puis plans, sans travail par ligne), copies sous les objets
par le Blitter.

## Variantes de test (`src/var/`)
- `PLAINEK` (`-DAUTOTEST=3`) : depart reel, droite + feu 10 ticks sur 30 (`FEU_PERIODE`,
  `FEU_DUREE`) : gobelin, panneau IN, creatures. `PLAINEKC` (cairns, camera 4208), `PLAINEKS`
  (statue, 6950 : 5 coups, le monstre en sort).
- `PLAINEKA` (`-DAUTOTEST=5`) : accroupi + poing accroupi, saut + coup de pied, saut en avant.
- `PLAINEKF` (`-DAUTOTEST=4`, camera 120) : gauche en permanence : fosse, mort, nouvelle partie.
- `PLAINEKP` : profil sur toute la plaine avec les ennemis (`-DINVINCIBLE`).
- `PLAINEME` (`-DMEM_ATTENTE`) : memoire libre apres le chargement.
- `-DENNEMIS=0` (defaut des variantes de verification du decor et de mesure : AUTOTEST 1-2, FIGE,
  BENCH) : ni ennemis ni affichage de l'energie (comparaison au rendu de reference).
- `-DENERGIE_DEPART=8` : mort au premier coup. (Touche D, coup recu : retiree en 0.3.3.)
- Verification : `scripts/serie.sh PROG VBL N PAS [dossier]` puis `tools-py/planche.py`.

## Non portes / provisoire
Entree du puits : **provisoire** (2026-10-13, docs/ecrans-ste.md) : le heros se tourne, ecrans de chargement de l'entree
et de la sortie, retour devant le puits ; le puits lui-meme (moteur des souterrains) n'est pas porte. Arbre-maison et
porte du chateau : on y saute encore. (Ecran de fin de partie : fait, jeu complet BEASTSTE.PRG, docs/ecrans-ste.md.)
Arbre mort : **pas porte** (decision du proprietaire, 2026-10-13 : trop couteux). Mode Performance (50 img/s) :
**pas pour le moment** (2 VBL deja difficiles a tenir).
Lune et dirigeables : **pas dans la plaine** (decision du 2026-10-13, budget deja trop juste : estimes
~0.3-0.4 VBL pour la lune, ~0.2 pour les dirigeables, derriere les nuages et les arbres, sans sprites ; et
8 couleurs de plus dans le ciel, deja presque plein). Sur l'ecran de titre : la lune et le gros dirigeable, fixes
(docs/ecrans-ste.md).

Mesures a jour : voir docs/plaine-ste.md ("Correction des mesures", 2026-10-13) : zone 0 seule (PLAINEKZ),
67.5 % d'images a l'heure avec son, ennemis et bandeau ; les chiffres "toute la plaine" plus haut incluent la
zone 4 (tuiles pas portees) et l'au-dela du niveau.

## Zone 4 (2026-10-13)
- Systeme B : les 6 groupes de la zone 4 (etat z4_1, `$3916e` : griffes geantes, dragon et sa bombe, insectes...),
  table choisie selon `zone` (`ennemis_logique`) ; pas de systeme A en zone 4 (sub_2bee6).
- Creatures : les 17 fiches de la zone 4 (serpent, gobelins verts, panneau "IN" de la porte, torche) et "LIGHT!" ;
  mot zone des fiches et des bases d'arret (`creatures_logique`). Torche prise (`monstre_pris`, x `$1c50`) :
  `lumiere`, son `$300`, "LIGHT!", icone dans le bandeau (`OB_BTORCHE`, x 280, couleurs du bandeau).
- "LIGHT!" (800/600/400, lignes 82-92) : en rouge et noir comme WELCOME et le "IN" de la porte (choix du
  proprietaire ; sinon violet 323 illisible sur le mur) : a partir de la camera 14046 (`LIGHT_CAMERA` : le mur du
  chateau couvre toute la largeur des lignes 76-96, pas de nuages visibles), la place de WELCOME garde son rouge
  a00 jusqu'a la ligne 96 (immediat de l'entree de la ligne 80 reecrit a chaque image, comme le flash du heros).
- Memoire : creatures en couleurs seulement dans les zones de palette ou elles passent (lignes simulees,
  `lignes_creature`, marge 4 ; projetees : jusqu'au sol) : OBJETS.BIN 944 -> 827 Ko (avant la zone 4 : 712 Ko).
  Verifie : combats de la zone 0 (PLAINEK, KC, KS) avec et sans cette reduction (`TOUTES_ZONES=1 make_objets.py`) :
  memes couleurs (les seuls ecarts : etat du jeu a un VBL donne, le chargement n'ayant pas la meme duree).
  Memoire libre du jeu : 171 Ko (`PLAINEMJ`). Variantes avec PLAINE.BIN (rendu exact) : ne tiennent plus en 4 Mo,
  `MEMSIZE=8` (outils de verification seulement).
- Variantes : `PLAINEK5` (combat de la zone 4 depuis 10200, invincible), `PLAINEKT` (torche : `AUTOTEST=6`, droite
  jusqu'a `AUTOTEST_CIBLE` puis sauts).

- Torche accrochee au mur (lignes 69-109 ; flamme 600/a00/950/a94 : grise dans les places stables du ciel) : flamme
  en rouge et jaune devant le chateau (demande du proprietaire). Places : rouge = celle de WELCOME (comme LIGHT!), jaune
  a94 = place 2 (gris clair aaa, que le heros n'utilise pas sur ces lignes), ecrite a la ligne 76 (`TORCHE_LIGNE`) a
  partir de `LIGHT_CAMERA` (le mur du chateau cache les nuages). Manche : bruns violaces (434/323, places stables).

## Images sans groupes de bord dans les plans (2026-10-16)
Format des images (OBJETS.BIN, OBJFIN.BIN, IMG des souterrains, grand arbre et menu du titre) : le masque garde ses
lignes de w + 2 mots (mots 0 et w + 1 vides), les plans n'ont plus que les w groupes de l'image. `objet_passe`
dessine les plans a travers le masque decale (masques de fin) : ce que le Blitter lit avant ou apres l'image (le mot
lu d'avance, le debordement d'un groupe quand l'image est decalee : une autre ligne) ne se voit pas. Les lecteurs
(`objet_e`, `objet_fixe`, `dessiner_image`, `image_fixe`) pointent la source un groupe avant (mot lu d'avance).
- Rendu identique au pixel pres : 16 images figees (PLAINEW1/W2, SOUTERO1-O6, SOUTERL8, C9, CA, CD, B9, JB, N2, N3)
  identiques a master ; titre et zone 10 verifies a l'oeil.
- Memoire : OBJETS.BIN 775 -> 448 Ko, OBJFIN.BIN 451 -> 258 Ko, SOUTERR6.BIN 2868 -> 2705 Ko, CHATEAU.BIN 2520 -> 2222 Ko,
  JETPACK.BIN 2554 -> 2256 Ko. Jeu complet (BEASTMM) : marge du tas avec la plaine 75 -> 403 Ko. Les variantes avec
  PLAINE.BIN (PLAINEF4, PLAINEF8...) tiennent de nouveau en 4 Mo.
