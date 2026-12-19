# Etude d'une version 1 Mo (2026-10-16, branche `fond-reduit`)

Idee du proprietaire : plus de chargements par niveau (comme l'original). Essais et chiffres ; rien n'est decide.

## Budget
Memoire libre sur un STE 1 Mo apres le chargement d'un programme (mesure, `PLAINEX6`, 245 668 octets avec la page de
base) : TOS 1.62 694 246, TOS 2.06 668 906, EmuTOS 680 300 -> le systeme prend 109 a 134 Ko. Avec le programme du jeu
actuel (327 Ko : texte 165, bss 155) : **~590 Ko de tas** (TOS 1.62 ; ~565 avec le 2.06).

## Plaine (details : docs/plaine-ste.md, dernieres sections)
- Aujourd'hui 3,6 Mo en memoire (fond decale 1 Mo, tuiles ~0,8 Mo, objets 0,9 Mo, tampons 0,35 Mo).
- Fond reduit a 4 versions (`PLAINEY*`) : -768 Ko, refuse (saccades desynchronisees) ; montagnes seules : refuse.
- Fond par segment : inutile en foret (un arbre couvre toutes les lignes).
- **Sans premier plan** (`PLAINEX*`, `-DSANS_ARBRES`) : "potentiellement viable" (proprietaire) si le puits et
  l'arbre-maison reviennent (objets au Blitter : ~0,4 et ~0,8-1,2 VBL quand ils sont a l'ecran) ; zone 0 2.04 VBL
  (90 % a l'heure) ; ~750 Ko estimes avec les objets en une seule variante de couleurs (places 9-15 liberees). Le
  chateau (porte du niveau suivant) reste a resoudre.

## Souterrains, chateau, jetpack
En memoire (fichiers non compresses) : SOUTERR6 2,87 Mo, CHATEAU 2,52, JETPACK 2,55 :
| bloc | arbre + puits | chateau / jetpack |
|---|---|---|
| fond (16 versions, 184 lignes) | 935 Ko | 935 Ko |
| tuiles compilees (CODE, CTAB, CDEB) | 442 + 218 + 306 Ko (2 jeux) | 345 + 153 Ko |
| tuiles (TDATA) | 2 x 200 Ko | 200 Ko |
| images | 427 Ko (heros 95, creatures 229, chenilles 20, guerriers 28, monstre 17...) | 756 Ko (communes 120, creatures 529, heros a l'arme / au jetpack 106) |

Pistes chiffrees :
- **Fond colle au decor** (il defile avec les murs dans les deux sens, plus de parallaxe) : une seule version
  (20 groupes x 184 lignes : 29 Ko ; noir dans le puits) ; plus rien a recomposer a chaque image, seulement les colonnes
  et lignes qui entrent : decor ~0,05-0,1 VBL au lieu de 0,7-1,7 ; tuiles non compilees (plus besoin du code
  compile) : 3 plans + masque, ~100 Ko par jeu. Defaut : l'image du fond ne se raccorde pas verticalement (71 % de
  pixels differents entre la ligne 183 et la ligne 0 dans l'arbre, 91 % au chateau) : couture toutes les 184 lignes,
  sauf fond retouche ou en miroir.
- Variante plus fidele : fond colle horizontalement, fixe verticalement (comme l'original) : gratuit en marchant,
  tout a recomposer sur les echelles et les chutes, sans code compile (~1,4 fois plus lent qu'aujourd'hui).
- Estimation par niveau (fond colle, un jeu de tuiles et les creatures d'une zone a la fois, double tampon) :
  arbre/puits ~750 Ko, chateau ~800 Ko, pour ~590 disponibles. Il resterait ~150-250 Ko a trouver : son (banques de
  124 Ko par niveau), programme (bss 155 Ko : slab_precalcs d'AGT 32 Ko, listes 24 Ko...), heros retourne au dessin,
  moins d'images d'animation, pauses de chargement aux passages entre zones.

## Essai : fond colle au decor dans l'arbre (`-DFOND_COLLE=1`, src/souter.cpp)
Le fond suit le decor dans les deux sens (version 0 seule, recopiee a la place des versions 1-3 pour se repeter
verticalement ; colonne du fond = camera mod 320) ; lignes deja justes gardees tant que la fenetre reste sur le meme
groupe de 16 px (comme le puits) ; pas de mode B (le fond y serait a decaler verticalement). Variantes : `SOUTERFC`
(joystick), `SOUTERFM` (script 1, captures), `SOUTERFP` / `SOUTERFG` (profils, a comparer a `SOUTERP1` / `SOUTERP3`).
Rendu par defaut inchange (serie de SOUTERL1 identique a master).

| profil (centiemes de VBL par image) | composition | objets | images a 2 / 3 / 4+ VBL |
|---|---|---|---|
| script 1, reference (SOUTERP1) | 60 | 29 | 308 / 72 / 5 |
| script 1, fond colle (SOUTERFP) | 41 | 30 | 298 / 80 / 4 |
| guerriers, reference (SOUTERP3) | 17 | 55 | 505 / 27 / 3 |
| guerriers, fond colle (SOUTERFG) | 22 | 87 | 337 / 111 / 23 |
Gain faible : la fenetre change de groupe une image sur deux en marchant (tout est recompose), et sans mode B les
objets coutent plus (guerriers). Le gain attendu demanderait de ne composer que la colonne qui entre et de garder le
mode B (fond decale verticalement dans les lignes B).

### Miroir et "fond qui saute" devant le monstre (2026-10-16)
- `-DFOND_COLLE=2` : le fond se repete en miroir vertical (periode 368 lignes, marges de 25 lignes remplies) : plus de
  cassure, des chevrons symetriques ; prefere par le proprietaire (`SOUTERMI`, `SOUTERMJ` devant le monstre ;
  `SOUTERFJ` : couture simple au meme endroit).
- `fond_suivre` : decalage du fond garde continu si la camera saute (changement de zone, teleporteur). Le passage de la
  zone 1 a la zone 2 ne fait en fait pas sauter la camera (series `SOUTERMV` avec et sans : identiques).
- Le "saut" a l'apparition du monstre (`SOUTERMW`, reference `SOUTERMR`, script 19) : des images de 6-7 VBL (contre
  5 au plus avec le fond normal) : le monstre (160 x 150) coute plus cher sans le mode B et avec la recomposition
  complete a chaque groupe ; le fond (colle aux murs) avance alors d'un coup. A regler avec la version rapide
  (composition de la seule colonne qui entre, mode B garde).
- Pas encore traite : l'explosion du monstre (lignes 0-149 en mode B, fond du tampon B sans le decalage vertical ni
  le miroir).

### Version rapide du fond colle (2026-10-16)
- Chaque groupe (vide, melange, plein) est compose une seule fois, quand il entre dans la fenetre du tampon :
  `souter_tous` (src/compo_sout.s, variante de `souter_pleins`), appele par `pleins_rect` ; plus aucune composition par
  image (toutes les lignes "deja justes"). Redessin complet seulement au depart, a un changement de jeu de tuiles
  (`zone_tuiles`) ou de fond (decalage `fond_suivre`, fond noir) : alors `souter_pleins` + composition par le code
  compile (plus rapides sur tout l'ecran), lignes B recopiees du fond. Cases changees par `carte_ecrire` : redessinees
  seules dans chaque tampon (`sale_*`).
- Mode B garde : le tampon du fond de chaque tampon (`fondb`, rangee dans la place des versions 4-15) repete le motif
  (`FOND_PERIODE` + 184 lignes) ; une ligne d'ecran montre la rangee `fondb_rangee` ; les objets y sont dessines a
  partir du debut de leur segment B (comme la liste : un segment ne revient pas en haut du motif). Explosion du monstre
  (lignes 0-149 en B) correcte.
- **Exactitude** : 11 images figees (`SOUTERV3`-`V9`, `VA`, `VB`, `VD` : scripts 1, 19, 16, 20 avec explosion) identiques au
  pixel pres a la reference lente sans mode B (`SOUTERQ*` : `-DFC_LENT -DMODE_B=0`, tout recompose dans le ruban).
  Rendu par defaut inchange (serie SOUTERL1 identique a master).

| profil (centiemes de VBL par image ; images a 2 / 3 / 4 / 5+ VBL) | composition | objets | images |
|---|---|---|---|
| arbre, script 1 : reference `SOUTERP1` | 60 | 29 | 308 / 72 / 2 / 2 |
| arbre, script 1 : fond colle rapide `SOUTERFP` | **0** | 34 | **420 / 0 / 0** / 2 |
| guerriers : reference `SOUTERP3` | 17 | 55 | 505 / 27 / 0 / 2 |
| guerriers : fond colle rapide `SOUTERFG` | **0** | 60 | **527 / 12 / 0** / 2 |
| monstre zone 2 : reference `SOUTERNM` | 0 | 93 | 76 / 28 / 8 / 5 |
| monstre zone 2 : fond colle rapide `SOUTERNF` | 0 | 95 | 72 / 30 / 9 / 5 |
(les 2 dernieres images de chaque ligne : le depart.) Devant le monstre, l'image est faite des objets (le monstre de
160 x 150) : pas de gain. Reste : au passage dans la zone 2 (`zone_tuiles`), 3 images de ~6 VBL contre ~4,7 avec le
fond normal (redessin complet des 3 tampons ; diagnostic `-DFC_DIAG`, `SOUTERDF` / `SOUTERDN`).

## Chateau de la plaine sans premier plan : fond ancre (2026-10-16)
Le chateau (groupes 872-947 de la carte, x 13952-15167, toutes les lignes, plein a 88 %) entre dans l'ecran a la camera
13632 et couvre tout l'ecran apres ~14000 : ses groupes pleins ne coutent alors rien. Pendant son entree, les lignes
melangent le fond en parallaxe et le chateau : il faudrait les 16 versions du fond. `-DANCRE_CAMERA=13632` : a partir de
cette camera, les bandes des lignes 0-174 avancent avec le premier plan, a leur position par rapport a lui a cette
camera (pas de saut, une seule version decalee par bande, ~56 Ko) ; la parallaxe reprend en revenant a gauche.
`-DSANS_ARBRES=2` : plus de premier plan sauf le chateau (colonnes 436-473 : escalier, boules, tours, porte).
Variantes : `PLAINEXC` (joystick, depart 13000), `PLAINEXS` / `PLAINEXN` (marche a droite depuis 13300, avec / sans
ancrage : captures). Prototype visuel : le fond reste en 16 versions en memoire.

## Foret de gauche ancree, puits en objet (2026-10-16)
- Le feuillage de l'arbre-maison fait partie du plafond continu de la foret de gauche (groupes 0-199, x 0-3199) : un
  arbre isole serait coupe net. `-DSANS_ARBRES=3` garde toute cette foret (et le chateau) ; le fond y est ancre
  (`ANCRES` : intervalles de cameras { a, b, r }, position par rapport au premier plan prise a la camera r ; la foret :
  { -32000, 3203, 3203 }, ancree jusqu'a sa sortie, sans ecart ensuite ; le chateau : { 13632, 32767, 13632 }).
  `ANCRE_CAMERA` = un intervalle de cette camera a la fin.
- Le puits (groupes 218-223, lignes 89-172) : objet construit au chargement depuis ses tuiles (`puits_construire`, format
  de OBJETS.BIN, ~6 Ko), dessine avant les ennemis et le heros (`objet_e`).
- Variantes : `PLAINEXP` (joystick, depart normal), `PLAINEXQ` / `PLAINEXG` (marche a droite / a gauche : captures),
  `PLAINEXZ` (profil zone 0 : moyenne 2.19 VBL, 83.5 % d'images a 2 VBL ; avec tous les arbres 2.24 / 68 %, sans premier
  plan 2.04 / 90 %). La foret coute encore sa composition par image (piste : comme les souterrains, ne composer que ce
  qui entre, le fond y etant ancre).

### Foret ancree : ne composer que ce qui entre (2026-10-16)
Dans un intervalle ancre, le fond ne bouge pas par rapport au premier plan : le ruban d'un tampon reste juste. Une image
dans le meme intervalle que la derniere de son tampon ne compose que les colonnes qui entrent dans sa fenetre, tous les
groupes (`composer_bord`, 9e argument `tous` : vides = le fond, melanges = comme les figes, tuiles vides = le fond sur
25 lignes) ; la premiere image de l'intervalle compose toute la fenetre de meme ; plus de `composer_lignes`.
- Exact : 9 images figees (`PLAINESA`-`SI` : foret, puits, entree du chateau) identiques a la composition complete
  (`PLAINERA`-`RI`, `-DANCRE_LENT`). Jeu par defaut inchange (PLAINEW1/W2 = master).
- Foret de gauche (cameras 640-3200, `PLAINEXF` / `PLAINEXL`) : **2.47 -> 2.03 VBL** en moyenne, images a 2 VBL
  63 % -> **98 %**. Zone 0 (`PLAINEXZ`) : 2.19 -> **2.08**, 92 % a 2 VBL (plaine actuelle avec tous les arbres :
  2.24 / 68 %).

## Gains de memoire sans changement d'image (2026-10-16, `-DPLAINE_1M`)
Mesure : `PLAINEXM` (plaine 1 Mo : sans premier plan sauf la foret de gauche et le chateau, puits en objet, fond ancre ;
`MEM_ATTENTE`), memoire prise par la plaine. Exactitude : images figees `PLAINESA`-`SI` (avec `PLAINE_1M`) = `PLAINERA`-`RI`.
| etape | memoire de la plaine | |
|---|---|---|
| depart (fichier + copies du fond 1 822 Ko, images et son 597, preparations 462, tampons 340) | 3 222 Ko | |
| `MUR_FENETRE` : le ruban du mur ne tient que la fenetre (recompose en entier, sans objets) | **3 090 Ko** | -131 Ko, identique |
| `DOUBLE_TAMPON` : 2 tampons au lieu de 3 | (2 944 Ko) | -146 Ko, mais le rendu differe (images figees, et deja dans la plaine normale : `PLAINEW1` en double tampon) : cause non trouvee, pas retenu |
| plans par ligne (`preparer_lignes`, `retoucher_lignes`) sautes : `composer_lignes` ne sert plus (tuiles seulement dans les intervalles ancres) | 2 964 Ko | -126 Ko, identique |
| enregistrements des seules tuiles de la carte et du mur | 2 908 Ko | -56 Ko, identique |
| mur compose par `composer_bord` (groupe par groupe, trous = tuile vide : l'herbe), sans code compile | 2 908 Ko | identique |
| fichier `PLAIN1M.BIN` (`compacte.py plaine1m`) : FOND en une version (fond0 = le fichier), herbe (lignes 175-199) en 16 versions dans un bloc de plus, ni CODE ni CTAB ; fond ancre calcule par le Blitter a l'entree de chaque intervalle (`fond_version_une`, tampon de 56 Ko : chaque bande a la version de son decalage) | **1 700 Ko** | -1 208 Ko, identique |
| enregistrements des tuiles gardees (295 sur 354 : foret, chateau, puits, mur, tuile vide) prepares dans le fichier (`compacte.py plaine1m` : a la place de TTYPES, l'index tuile -> rang ; de TDATA, les enregistrements) : plus de TDATA ni de calcul au chargement | **1 485 Ko** | -215 Ko, identique ; vitesse inchangee |
| herbe derriere le mur decalee a chaque image par le Blitter (`herbe_blit`, src/compo.s, transferts courts en HOG) dans le ruban du mur, les pierres posees par-dessus (`composer_mur`, vides sautes) : le fichier n'a plus que la version 0 de l'herbe (42 groupes par ligne, 8 Ko au lieu de 128) | 1 368 Ko | -117 Ko, identique ; mais le mur passe de 0.33 a 0.43 VBL par image : zone 0 2.21 VBL, 81 % a 2 VBL (avant 2.14, 87 %) |
| enregistrements de 28 octets au lieu de 32 (aussi dans la version 4 Mo, identique) | **1 339 Ko** | -29 Ko, identique |
| double tampon (`DOUBLE_TAMPON`) apres correction d'une course dans `tampon_libre` (voir dessous) | **1 208 Ko** | -131 Ko, identique ; zone 0 2.30 VBL, 73 % a 2 VBL (81 % en triple tampon) |
| heros et extensions retournes au dessin (`heros_retourne` : depuis l'image normale, groupes dans l'ordre inverse, bits retournes ; `OBJ1M.BIN` = `compacte.py objets1m` : les 27 images retournees gardent leur entree, plus leurs donnees ; tampons de 3 Ko et 640 octets) | **1 147 Ko** | -61 Ko (programme +5 Ko), identique : scripts 7 et 8 (gauche + coups, actions vers la gauche), 7 paires `PLAINEH*` = `PLAINEO*` ; vitesse inchangee |
| creatures et ennemis par zone : `make_objets.py` note la zone de chaque image (`objets_zones.bin` ; l'explosion des ennemis, rangee avec la zone 0, sert partout : commune) ; `OBJ1M.BIN` = images communes puis une region (celles de la zone 0) ; `OBJZ0.BIN` / `OBJZ4.BIN` la remplissent au passage de zone (`objets_zone_suivre`, seulement quand plus rien de l'ancienne zone n'est actif) | **1 040 Ko** | -107 Ko, identique : 10 paires `PLAINEHH`-`HQ` = `PLAINEOH`-`OQ` (passages vers la droite et vers la gauche, ennemis et creatures a l'ecran) ; vitesse inchangee. Fichiers de zone compresses (lzm, decompresses sur place dans la region : +16 octets) : zone 0 169 -> 66 Ko, zone 4 110 -> 47 Ko a lire au passage |
Defaut deja present (aussi dans la reference, selon l'instant) : les 4 premiers pixels de la ligne 22 (sous le bandeau) gardent
parfois la palette du bandeau : le changement de palette de cette ligne arrive un peu tard (VBL longue : le son ?).
Le double tampon se bloquait : `tampon_libre` lisait `liste_armee` puis `liste_attente` ; si le VBL armait l'image en
attente entre les deux lectures, ce tampon passait pour libre : dessin dans le tampon affiche, puis `preparer_liste`
bloque (attente qu'il ne soit plus affiche). En triple tampon `tampon_libre` n'attend presque jamais (course rarissime,
mais possible : blocage du jeu) ; en double, a chaque image. Corrige en lisant l'attente d'abord (trouve par le
debogueur de Hatari : pile de la VBL, `objdump`). A reporter dans master (jeu 4 Mo).
Piege : rmac (l'assembleur d'AGT) calcule les expressions de gauche a droite, sans priorite (`A-(B-1)*8` = `(A-(B-1))*8`) :
parentheser.
Detail a 1 700 Ko : fichier (version 0 64 Ko, herbe 128, TDATA + TTYPES 230, cartes et palettes 30) et copies du fond (3 x 64)
650 Ko ; images et son 597 ; enregistrements des tuiles et fond ancre 282 ; tampons 211.
Vitesse (`PLAINEXV` : profil de la zone 0 avec `PLAINE_1M`) : le mur sans code compile coutait 0.49 VBL par image avec
`composer_bord` (2.29 VBL, 76 % a 2 VBL) ; `composer_mur` (src/compo.s : ligne par ligne, les 21 groupes) : 0.33 VBL
(code compile : 0.15) ; zone 0 **2.14 VBL, 87 % a 2 VBL** (avant le fichier 1 Mo : 2.08, 92 %).
Suite possible : enregistrements des tuiles calcules a l'avance dans le fichier (sans TDATA/TTYPES : ~-230 Ko), double tampon
(~-145 Ko, a corriger), images (une variante : ~-200 Ko), son (124 Ko).

## Bilan sur un STE de 1 Mo (2026-10-17, `PLAINEXM`, `MEMSIZE=1`)
Libre apres le programme (PLAINEXM, sans les ecrans) : **692 Ko** ; la plaine 1 Mo en prend **1 065** : il manque ~375 Ko
(plus pour le jeu complet : BEASTSTE.PRG fait 329 Ko au lieu de 233, et les ecrans de titre et de fin).
| poste | Ko | detail |
|---|---|---|
| fichier PLAIN1M.BIN decompresse | 303 | enregistrements des tuiles 206 (295 tuiles x 25 lignes x 28), FOND 64, CARTER 11, HERBE 8, PAL 6, PALPF 6 (zone 10 : inutile ici), CARTE 5 |
| copies du fond par tampon (`fond0b_bloc`, lignes de mode B) | 128 | 2 x 200 x 320 |
| objets (OBJ1M.BIN) | 276 | communs 83 (dont 38 de 2e-4e variantes de couleur), region de zone 169 (zone 0 : dont 76 de variantes ; zone 4 : 19) |
| son (SONPLAIN.BIN) | 124 | lecteur et echantillons |
| fond ancre (`anc_buf`) | 56 | 175 x 320 |
| tampons par image (x 2) | 140 | ruban 46 (dont 12 pour la largeur de toute la carte : defilement materiel), sauvegardes sous les objets 16, mur 4, bandeau 4 |
| programme PLAINEXM | 233 | texte 111, BSS 122 ; AGT : pflib 29 + spritelib 4 (texte) et 33 (BSS), jamais utilises : tires seulement par `SYS_MapModInit` (machine::configure) |
Enregistrements des tuiles : groupes vides 1 545, melanges 3 007, pleins 10 070, figes 128 ; 257 tuiles distinctes sur 295.
Leviers sans changement d'image : pflib/spritelib hors de l'edition de liens (~67 Ko, toutes versions) ; enregistrements
de taille variable (pleins sans masque, vides sans donnees : ~141 Ko au lieu de 206) et tuiles en double partagees
(~-25 Ko) : ~-90 Ko ; ruban en anneau (~-24 Ko) ; sauvegardes a la taille mesuree ; PALPF (-6 Ko). Total ~-200 Ko.
Avec changement : une variante de couleur par image (~-113 Ko), son (124 Ko), copies du fond de mode B (128 Ko, a etudier).
2026-10-17 : pflib/spritelib d'AGT retires de l'edition de liens (master 7b1dbc7, `src/agt_sans_pf.s`) : libre avant la
plaine sur 1 Mo 692 -> **759 Ko** ; il manque ~308 Ko.
2026-10-17 : tuiles en flux (`compacte.py plaine1m`, `composer_bord1m` de src/compo.s) : chaque tuile gardee en deux flux,
un par groupe (composer_bord ne compose qu'une colonne de groupes, ligne apres ligne) : 25 entrees, un mot (type x 4,
taille) puis les seules donnees utiles (vide : rien ; plein : les plans, 8 octets ; melange, fige : masque.l et plans) ;
flux identiques partages (483 sur 568) ; index [tuile][groupe] -> decalage ; les 10 tuiles du mur gardent le format fixe
(composer_mur, a chaque image : `murrec`, 7 Ko). Enregistrements 206 -> 135 Ko (flux 125, mur 7, index 3) ; fichier
decompresse 310 -> 237 Ko ; libre apres le chargement de la plaine sur 1 Mo : 316 -> **385 Ko** (programme +3 Ko).
Identique : 9 paires `PLAINESA`-`SI` / `PLAINERA`-`RI`, 10 paires `PLAINEHH`-`HQ` / `PLAINEOH`-`OQ` ; vitesse (`PLAINEXV`)
inchangee : 2.31 VBL. Il manque ~240 Ko.

### Copies du fond de mode B (`fond0b`, 2 x 64 Ko) : etude (2026-10-17)
Lignes de mode B (sans premier plan : en 1 Mo presque tout l'ecran hors des intervalles ancres) : le Shifter lit le fond
directement (40 groupes, 2 motifs de 320 px, fenetre de 21 groupes et HSCROLL : toutes les positions servent). Une copie
par tampon parce que les objets y sont dessines (`objet_e`) puis effaces depuis `fond0` (`objets_effacer`).
- Les objets ne descendent jamais sous AP_H (`bas`) ni ne montent dans le bandeau (`bandeau_h` >= BANDEAU = 22 ; titre
  97) : les lignes 0-21 et 175-199 des copies ne servent pas (175 commence toujours une bande : une entree de la liste,
  qui peut pointer dans `fond0`). Mesure (`PLAINEXV`, tour de la zone 0) : des objets jusqu'a la ligne 22 (camera
  9206) : le ciel en recoit, rien d'autre a retirer. Gain : 47 lignes x 320 x 2 = **30 Ko**, sans changement d'image.
- Contrainte : l'ecran de mort (`ecran_fin`) emprunte `fond0b_bloc` : crane 32 000 + SONFIN 78 232 + corrections
  (~112 Ko) ; le bloc reduit (98 Ko) ne le tient plus : crane ailleurs (un ruban, 46 Ko, ou `anc_buf`, 56 Ko) et ce
  tampon recompose ensuite. Ecrans de chargement : une image de 32 Ko, tient.
- Plus loin (non retenu) : ne copier par tampon que les lignes ou il y a des objets, les autres lues dans `fond0`
  (jusqu'a ~-90 Ko) : des entrees de liste en haut et en bas de chaque objet a chaque image (ecart de 2 lignes,
  palettes), et ~320 octets recopies par ligne d'objet et par image : complexe et plus lent.
2026-10-17 : copies du fond reduites (`FOND0B_REDUIT`, avec `PLAINE_1M`) : lignes `BANDEAU`-174 seulement (`FB_Y0`,
`FB_Y1` ; `fond0b[b]` decale comme si la copie commencait a la ligne 0), les lignes 175-199 de mode B lues dans `fond0`
(une bande commence a AP_H : son entree de liste pointe dans `fond0`). Ecran de mort : la musique de fin dans
`fond0b_bloc`, le crane dans le ruban 0 (recompose ensuite : `fenetre_prec`). 2 x 64 -> 2 x 48 Ko ; libre apres la
plaine sur 1 Mo : 385 -> **415 Ko** ; vitesse inchangee (2.31). Identique : 19 paires S/R et H/O ; `BEASTMR` (jeu complet,
mort, crane, titre, avec `FOND0B_REDUIT`) = `BEASTM` au pixel pres, en avance de 7 a 24 VBL (recopies plus courtes),
sauf le texte d'un ecran de chargement (il suit la duree des lectures). Il manque ~205 Ko.

## Une variante de couleur par image, sauf le heros (2026-10-17)
Les images en couleurs ont une variante par zone de palette (`OB_ZONES_Y0` : 0, 76, 97, 170), choisie ligne par ligne
au dessin. `compacte.py objets1m` ne garde que celle de la zone 2 (lignes 97-169, les montagnes) dans les 4 decalages,
sauf pour le heros et ses extensions : avec une seule variante, sa tete s'eclaircit au saut (zone 1). Essai d'abord sur
tout (-114 Ko : `variantes` a juger), retenu sans le heros (ses variantes : 34 Ko). Donnees des objets 253 -> 175 Ko
(region des zones 169 -> 93 Ko). Ecarts restants (`PLAINEUA`-`UQ` : rendu par defaut ; `PLAINEHA`-`HQ` avec
`-DQUATRE_VARIANTES`, OBJ1M4.BIN / OBJW0.BIN / OBJW4.BIN de `compacte.py objets1m4`, toujours identiques a la version
4 Mo) : 3 images sur 17, 47 a 65 pixels, des creatures dans l'herbe haute (lignes 170-173 : leur base noire devient
violette) ou dans la zone 1 (a peine visible) ; les yeux volants du ciel ne changent pas. Sur 1 Mo, les objets tiennent :
libre apres les preparations 11 Ko ; les tampons d'image (141 Ko) manquent encore : **~129 Ko**.

## Ruban en anneau (2026-10-17, `RUBAN_ANNEAU`, avec `PLAINE_1M`)
Le groupe du monde w de la ligne y est a `ruban + 168 y + 8 w` : le tampon tenait toute la largeur de la carte (12 Ko de
plus que l'ecran, par tampon). Ici `ruban[b]` est une adresse virtuelle, `ruban_phys[b] - 8 ruban_base[b]`, et le tampon
ne tient que `RUBAN_ANNEAU` = 224 groupes de defilement ; base changee = ruban neuf (`fenetre_prec`, recomposition
complete). Recentrer des que la fenetre sort de la marge (essai, 64 groupes) : identique, mais en pleine foret la
recomposition coute 7 VBL et plus (11 images au lieu de 1 dans `PLAINEXV`) ; d'ou : pres d'un intervalle ancre, base
fixe (son debut - 8 groupes), prise avant d'y entrer et gardee 16 groupes apres (la foret de gauche, groupes 0-200, et
le chateau, 852-912, tiennent dans la marge) ; ailleurs (pas d'arbres : recomposition presque gratuite), recentree.
Tampons d'image 141 -> 120 Ko ; vitesse inchangee (2.31 VBL, 1 image a 7 VBL comme avant). Identique : 7 images
figees de la marche dans la foret (temporaires, avant / apres), 9 paires S/R, `PLAINEUA`-`UQ`, `PLAINEHA`-`HQ`.
Sur 1 Mo : il manque **~108 Ko** (libre apres les preparations 11 Ko, tampons 120 Ko).

## Son de la plaine (SONPLAIN.BIN, 124 Ko) : etude (2026-10-17)
Image `$500`-`$1e988` du lecteur de David Whittaker (beast-falcon `make_assets.py sound`) :
| partie | octets |
|---|---|
| code du lecteur, variables, tables (`$500`-`$1d6c`) | 6 252 |
| 8 instruments de la musique, table a `$1d6c` (longueur.l, frequence.w, donnees) : 19 900 Hz (un a 10 000) ; puis 64 octets de silence | 77 956 |
| sequences de la musique (`$14df0`-`$15cac`) | 3 772 |
| 10 bruitages, table a `$1d6c + $13f40` (meme format) : 23 700, 23 700, 19 900, 9 000, 10 000, 5 400, 7 900, 8 200, 10 800, 4 000 Hz | 36 056 |
Le lecteur parcourt la table des instruments (adresses calculees : `adda.l d2,a0`), periode de base = 3579545 /
frequence ; les bruitages par l'ecart `adda.l #$13f40,a0` (seule constante a corriger) ; les sequences : adresse non
retrouvee dans le code (des pointeurs dans les tables ?) : a laisser en place.
Le STE mixe a **6258 Hz** (choix du proprietaire) : rien au-dela de 3,1 kHz. Echantillons a 19 900 Hz : la moitie de
leurs donnees ne s'entend pas.
- **Instruments a mi-frequence** (filtre puis un octet sur deux, longueur et frequence de l'en-tete divisees par 2 : le
  lecteur double la periode, meme hauteur) : 78 -> 39 Ko. Perte : seulement pour les notes jouees nettement plus grave
  que la frequence de l'echantillon (contenu au-dela de 4,9 kHz de l'echantillon, ramene sous 3,1 kHz) ; a 12517 Hz
  (`SON_FREQ 1`) on perdrait des aigus.
- **Bruitages** : ceux a 19 900-23 700 Hz (0-2, 8,5 Ko) a mi-frequence (-4 Ko) ; tous places dans le trou laisse par les
  instruments (`$13f40` corrige) : l'image s'arrete apres les sequences (`$15cac`).
- Bilan : **124 -> 88,5 Ko (-35,5 Ko)**, sans toucher au code du lecteur ni au mixeur (seulement les donnees et une
  constante). Plus loin : instruments au tiers (6633 Hz) et sequences deplacees (leurs pointeurs a trouver, par trace
  du lecteur dans `son.py`) : ~68 Ko (-56 Ko).
- Verification : rendu de reference `son.py musique 2/3` et bruitages, contre l'image modifiee, filtres a 3,1 kHz
  (`compare_son.py` : enveloppes, energie par bande) ; puis a l'ecoute (Hatari).

### Son a mi-frequence : fait (2026-10-17, `tools-py/son_demi.py`, SONPL1M.BIN, avec `PLAINE_1M` ; `-DSON_COMPLET` : l'original)
- La zone `$14df0`-`$15cac` n'est pas faite de sequences seules : elle est lue relativement a la fin des instruments
  (`$16e4(a3)` = fin + 64 ; le bruitage `$300` y lit a + `$280`) : elle suit les instruments, puis les bruitages
  (ecart `$13f40` corrige) : l'ordre de l'original, resserre.
- Boucles : table des instruments du lecteur (`$c9a`, 12 octets : +4 decalage de la boucle en octets, -1 sans) ;
  l'instrument 0 boucle sur sa seconde moitie (7418 -> 3708). Bruitages : sans boucle.
- Un octet sur deux, **sans filtre** : le mixeur du STE prend l'echantillon le plus proche a 6258 Hz, sans filtre ; filtre,
  le son s'eloignait du STE actuel (la cymbale, instrument 5, presque tout en aigus replies, deux fois plus faible). Les
  echantillons faits surtout d'aigus restent entiers (la cymbale, 1,5 Ko : un octet sur deux changeait son repli,
  -6,5 dB entre 62 et 125 Hz dans la musique 2). Hauteur : periode de base exactement double (frequence de l'en-tete
  choisie pour) ; le vibrato garde son pas (+-1-2) : moitie moins profond.
- 124 040 -> **83 200 octets (-41 Ko)** ; sur 1 Mo, libre apres les preparations 11 -> 52 Ko : il manque **~68 Ko**.
- Verifie : lecteur original dans `son.py` (beast-falcon), rendu comme le mixeur du STE (6258 Hz, plus proche) :
  musiques 2, 3, 0 : enveloppes 0,985-0,997, energie par bande a 0,5 dB pres sauf 2-3,1 kHz (jusqu'a +3,6 dB : un peu
  plus de repli) ; bruitages `$30x` identiques (les `$38x` restent muets dans `son.py`) ; enregistrements du STE (Hatari,
  `scripts/son.sh`) : `SONTEST6` / `SONTESTE` (musique 2) enveloppes 0,964, bandes a 0,5 dB ; `SONTESTB` / `SONTESTD`
  (8 bruitages du jeu, `-DBRUITAGES`) 0,999 ; jeu (`PLAINEXO` / `PLAINEXP`, 30 s) : memes niveaux.

## Tampons et programme : mesures (2026-10-17, instrumentation temporaire, `PLAINEXV` zone 0 et un tour de la zone 4)
| poste | reserve | maximum mesure | proposition | gain |
|---|---|---|---|---|
| sauvegardes sous les objets (lignes de mode A : foret, chateau), par tampon | 16 000 | 2 592 (zone 4 : 0) | 6 000 (au-dela : l'objet n'est pas dessine) | 2 x 10 Ko |
| pile (AGT_CONFIG_STACK, zeroboot : interruptions comprises) | 16 Ko | ~1,4 Ko | 4 Ko | 12 Ko |
| liste d'affichage (`LISTE_MOTS`), par tampon | 4 096 mots | 809 | 2 048 | 2 x 4 Ko |
| `masque_tampon` | 6 000 octets | 1 170 ; la plus grande image : 1 700 (rang 257, 9 x 85) | 1 800 (exact) | 4 Ko |
| traces par tampon (14 octets) | 200 | 27 | 64 | 3,7 Ko |
Total ~48 Ko. Puis, sans changement d'image, dans PLAIN1M.BIN : lignes 0-21 du fond (sous le bandeau, jamais lues ;
les versions ancrees en derivent ?) ~7 Ko, PALPF (zone 10) 6 Ko, masques des groupes melanges en mots ~6 Ko : ~19 Ko.
AGT `display.o` (tire par `shifter_ste`) : `rsilence_` 6,6 Ko, `codegen_space` 4,6 Ko, a voir.

Fait (2026-10-17, avec `PLAINE_1M`) : sauvegardes 6 000 octets par tampon, `TRACES` 64, `LISTE_MOTS` 2048,
`masque_tampon` 900 mots, pile de **6 Ko** (plutot que 4 : sur une vraie machine, les appels au TOS pendant les lectures
peuvent prendre plus de pile que sous EmuTOS) : objet de demarrage a part pour les variantes avec `PLAINE_1M`
(`ZEROBOOT_1M` du Makefile : zeroboot.s d'AGT avec `AGT_CONFIG_STACK` = 6144, variable `CRTSEQ_S_OBJ` propre a ces
cibles ; le bloc est apres `all:` : place avant, sa regle devenait la cible par defaut). Identique (9 paires S/R,
`PLAINEUA`-`UQ`, `PLAINEHA`-`HQ`) ; vitesse inchangee (2.31). Sur 1 Mo : libre apres les preparations 52 -> **78 Ko** ;
tampons d'image 99,6 Ko : il manque **~21 Ko**.

## Donnees de la plaine sans changement d'image (2026-10-17)
PLAIN1M.BIN : sans PALPF (palette de la zone 10), sans les lignes 0-21 du fond (sous le bandeau : `fond` virtuel,
`FOND_Y0` = BANDEAU ; les variantes sans bandeau, ENNEMIS 0, lisent PLAIN1MB.BIN, `compacte.py plaine1mb`, avec ces
lignes), masques des groupes melanges et figes en un mot (`composer_bord1m` le double ; flux 125 -> 119 Ko). Identique :
9 paires S/R, `PLAINEUA`-`UQ`, `PLAINEHA`-`HQ`, 7 images figees de la marche dans la foret avec le bandeau (avant /
apres) ; vitesse 2.32 (2.31). Sur 1 Mo : libre apres les preparations 78 -> **98 Ko** ; tampons d'image 99,6 Ko :
il manque **1,6 Ko**.

## La plaine tient dans un STE de 1 Mo (2026-10-17)
Sauvegardes a 4 000 octets par tampon (2 592 mesures au plus) : sur un STE de 1 Mo (`MEMSIZE=1`), `PLAINEXM` charge tout,
tampons d'image compris : **2,4 Ko de libre**. `PLAINEXV` (tour de la zone 0) tourne sur 1 Mo a la meme vitesse
(2.31 VBL) ; passages zone 0 -> 4 -> 0 (`PLAINEUH`, `UK`, `UO`, `UQ`) : images de 1 Mo = images de 4 Mo. Identique :
9 paires S/R, `PLAINEUH`/`UL`/`UO`. Jouer : `MEMSIZE=1 scripts/run.sh PLAINEXP.PRG`.
Reste pour un jeu complet en 1 Mo : ecran de titre, ecrans de chargement, fin de partie, souterrains, chateau, et la
marge (TOS reel, accessoires) : 2,4 Ko ne suffiront pas.

# Jeu complet en 1 Mo (a partir du 2026-10-17)
Base : **TOS 1.62** (`TOS=162` des scripts ; `TOS=206`, EmuTOS : a voir ensuite). Plaine seule (`PLAINEXM`) sur 1 Mo :
marge 16,4 Ko sous TOS 1.62, 2,4 sous EmuTOS, -9 sous TOS 2.06.
Variantes : `BEAST1M` (jeu), `BEAST1MJ` (memoire, BENCH), `BEAST1MA` (titre), `BEAST1MM` (titre, mort, fin, titre),
`BEAST1MT` (titre puis a droite en frappant).
Etat de depart (`BEAST1MJ`, 4 Mo) : programme 226 Ko (souterrains : 46 Ko de code + 16 de BSS), tas de la plaine 818 Ko
(plaine seule : 780) ; sur 1 Mo, TOS 1.62 : 689 Ko libres au lancement ; l'intro demande 1,7 Mo.

## Ecran de titre dans la region des images de zone
(Depuis le 2026-12-17 : autre contenu, voir "Ecran de titre anime" a la fin ; la region sert toujours.)
Pas d'ennemis ni de creatures sur l'ecran de titre : ses donnees (TITREL.BIN, bandeau, menu, lune, dirigeable, palettes
du titre et du jeu) sont chargees en y entrant (`charger_titre`, depuis `titre_entrer`) dans la region des images de
zone (`region_deb`-`region_fin`, decalage en tete de OBJZ0.BIN ; `alloc` y prend quand `region_pos` est mis) ; en
sortant, la palette du jeu est restauree puis les images de la zone 0 relues (`objets_zone_suivre`). Palette
d'origine = celle du jeu sauf les lignes du bandeau (`pal_bandeau0`, 704 octets, pris au chargement de la plaine).
Tas de la plaine (jeu complet) **818 -> 755 Ko**. `BEAST1MM` : memes images qu'avant (decalees dans le temps : le titre
se charge a un autre moment) ; `BEAST1MT` : ennemis et creatures intacts apres le titre.

## Souterrains en module charge a la demande (SOUTER.OVL, src/souter_ovl.h)
Le programme du jeu complet emportait le moteur des souterrains (50 Ko de code, 16 de BSS) meme dans la plaine. En 1 Mo
(`SOUTER_OVERLAY` : ECRANS et PLAINE_1M) : souter.cpp compile avec `-DSOUTER_OVL` (src/souter_ovl.cpp) et lie a part
avec les routines sans etat (compo_sout.s, objets.s, lzm.s, src/ovl_libc.c), point d'entree src/ovl_debut.s
(constructeurs statiques, puis `ovl_entree(table)`) ; ce qu'il prend au jeu (son, liste d'affichage, clavier, joystick,
VBL, allocation) passe par la table `ovl_t` (macros dans le module) ; `liste_delai` (lu par compo_sout.s) y est
recopie. Le jeu (plaine.cpp, `souterrain`) le lit a la marque du tas en entrant sous terre (la plaine y est liberee),
saute ses symboles, applique la table de relocation du format PRG, remet son etat (donnees et BSS gardes dans
`ovl_etat`, pris sous la marque au lancement ; les tampons de travail - traces, index, composition, evenements de la
liste - sont alloues a l'entree, hors de l'etat : 5,8 Ko gardes au lieu de 16) ; nouvelle partie : appliquee au
prochain chargement ; 2e cle : lue a la sortie. Chateau -> jetpack : le module est relu (sans ecran). Variante de test :
`BEAST1MD` (comme BEASTAM), module a joystick scripte `SOUTOVLA.OVL` (`OVL_FICHIER`). Programme 226 -> 166 Ko.
Au retour d'un souterrain, le fond ancre etait faux : `anc_calc` remis a -1 au chargement de la plaine.

## La partie plaine du jeu complet tient sur 1 Mo (TOS 1.62)
Ecran du materiel : 1 Mo de ST-RAM demande en 1 Mo. `anc_buf` sans les lignes du bandeau (-7 Ko), brouillon du menu du
titre dans la region des zones (-2,9 Ko), tampons du son : l'allocation reservait 8 Ko pour un anneau DMA de 4 Ko
(corrige partout : -4 Ko), et en 1 Mo 33 tables de volume (volumes pairs : `VOL_DEMI`, son1m.o, -8 Ko ; un ecart
d'au plus 1/64 de volume). `BEAST1MJ` sur 1 Mo, TOS 1.62 : tas 760 006, plaine 753 292 : **marge 6,7 Ko** ; `BEAST1MT`
(titre, partie, ennemis) tourne ; l'entree dans l'arbre (`BEAST1MD`) : souterrain trop gros, retour devant l'arbre.
Restent : souterrains, chateau, jetpack, zone 10 et fin en 1 Mo ; intro (1,7 Mo aujourd'hui : passee sur 1 Mo,
"INTRO FILES MISSING").

## Souterrains en 1 Mo : inventaire et plan (2026-10-17)
Budget : tas apres la marge (~754 Ko) moins le module (~56 Ko) : **~698 Ko** ; pendant la lecture, l'ecran de chargement
prend 54,5 Ko en haut du tas : ~644 Ko pour ce qui est lu pendant l'ecran.
Aujourd'hui (SOUTER.PRG, SOUTERR6.BIN, allocations tracees) : 3,42 Mo :
| poste | octets |
|---|---|
| SOUTERR6.BIN decompresse : FOND 958 080 (16 versions), CODE 595 236 + 414 668, CDEB 2 x 79 872, CTAB 2 x 76 800, TDATA 2 x 204 800, IMG 279 764, cartes, types... | 2 704 948 |
| cases des deux jeux de tuiles (z.cases) | 2 x 39 294 |
| son : SONPUITS.BIN, corrections, tampons | 124 040 + 192 + 20 752 |
| rubans (x 3) | 3 x 40 528 |
| fond noir (puits) | 74 880 |
| fond du mode B de chaque tampon (x 3) | 3 x 58 880 |
| bandeau (x 3), sauvegardes 30 Ko et listes (x 3) | 3 x (2 816 + 30 720 + 6 400) |
| masque, lignes noires | 7 728 + 15 472 |
Plan (du plus sur au plus delicat ; chaque etape verifiee) : double tampon (-139 Ko) ; son a mi-frequence et tampons du
son du jeu (-61 Ko) ; fond colle en miroir (`FOND_COLLE=2`, accepte) en une version, sans le fond noir a part
(~-800 Ko ; le mode B demanderait par tampon le motif repete, 177 Ko : toutes les lignes depuis le ruban, a mesurer) ;
tuiles sans code compile, en flux, le jeu de la zone seul (~-1,4 Mo) ; images : heros retourne, une variante, creatures
par zone.
- 2026-10-17 : double tampon (`SOUTER_1M`) : -139 Ko. Verification : `scripts/jumelles1m.sh` fait les jumelles
  `SOUT1Mxx` (= `SOUTERxx` + `SOUTER_1M`) de 37 variantes figees (`SOUT1M_BASE` du Makefile : cle, creatures, chenille,
  scripts 11-20, systeme B, chateau, jetpack, diagonales, fond colle lent `Q*` et rapide `V*`), `scripts/compare1m.sh`
  les compare au pixel pres : 36 identiques ; `JA` (jetpack, image 1) : 1 pixel, le premier de la ligne 16 aux couleurs
  du bandeau dans la reference (le defaut des 4 pixels de la ligne 22 de la plaine, ici a la ligne 16 : a corriger aussi).
- 2026-10-17 : son a mi-frequence des souterrains, du chateau et du jetpack (`son_demi.py` generalise : adresses
  retrouvees dans le code du lecteur ; SONPU1M 124 -> 88,5 Ko, SONCH1M 124 -> 78, SONJE1M 119 -> 79 ; bruitages sans
  boucle ; boucles des instruments par la table `$c9a`) ; enregistrements du STE (`SONTESTP`-`V`, morceau 1) : enveloppes
  0,972 / 0,992 / 0,996, bandes a 0,4 dB. Le module des souterrains prend les tampons du son du jeu (`ovl_t.son_tampons`,
  -20 Ko).
- 2026-10-17 : `SOUTER_1M` impose le fond colle en miroir (`FOND_COLLE 2`, version rapide) sans mode B (`MODE_B 0`).
  References : `SOUTFCxx` (= `SOUTERxx` + fond colle en miroir recompose en entier a chaque image, sans mode B :
  `FC_LENT`), faites par `scripts/jumelles1m.sh` ; `scripts/compare1m.sh` compare `SOUT1Mxx` a `SOUTFCxx`
  (`REFPRG=SOUTER` : aux originales) : 37 identiques (sauf le pixel de la ligne 16 de `JA`). A arbitrer a la fin : le
  chateau et le jetpack prennent aussi le fond colle (accepte pour l'arbre et le puits).
- 2026-10-17 : sans code compile (`compacte.py souter1m` : SOUTR1M.BIN, CHAT1M.BIN, JET1M.BIN ; fond en une version,
  blocs CODE, CTAB, LMASK, CDEB vides) : tout par `souter_tous`, redessins complets compris (plus lents, rares :
  depart, changement de jeu de tuiles, saut du fond) ; ni carte de travail (`cases`), ni rangees, ni segments ; fond en
  miroir reconstruit au chargement sur 3 FH lignes (ce que la fenetre lit) au lieu de 4 ; explosion : les lignes 0-149
  recoivent le fond (copie) au lieu du mode B, tout est recompose ensuite. Fichiers : SOUTERR6 2,70 Mo -> 0,81 Mo
  decompresse. Les variantes `Q*` (`FC_LENT` : tout recomposer par le code compile, reference 4 Mo) sortent de la
  liste (et `FC_LENT` est refuse avec `SOUTER_1M`), F2 / FA (SOUTER.BIN) remplacees par FR (SOUTERR6) : 27 jumelles
  identiques (sauf le pixel de `JA`).
- 2026-10-17 : fond noir (puits, chateau sans la torche) : une ligne nulle relue (`so_pleins_t.pas` = 0, lu par
  `souter_tous`) au lieu de 75 Ko. Nouvelles variantes figees : `SOUTERWA` / `WB` (puits, descente), `WC` (chateau
  sans la torche), dans `SOUT1M_BASE` : identiques. Mesure (`SOUT1MMJ`, `MEM_ALLOCS`) : 1,36 -> **1,29 Mo** (arbre).
- 2026-10-17 : le bloc FOND (version 0, le dernier du fichier : `compacte.py souter1m`) rendu au tas apres sa copie
  dans le miroir (alloue avant le fichier) : `ovl_t.mem_rendre` dans le jeu, `Mshrink` seul : -59 Ko. Identique.
- 2026-10-17 : lignes des tuiles en 12 octets par groupe (sans le remplissage de 4), tuiles gardees seules (celles de
  la carte et celles que la logique y ecrit : animees `$4d`-`$4f`, `$58`-`$5a`, statue `$80`-`$89`, boss du jetpack
  `$d2`-`$d9`), par rang (table a la place de LMASK ; une tuile absente -> la tuile 0) : `souter_tous12`
  (src/compo_sout.s) et l'objet derriere le premier plan. TDATA 205 -> 126 et 115 Ko (arbre), 111 (chateau), 72
  (jetpack). SOUTR1M 810 -> 642 Ko decompresse. Identique.
- 2026-10-17 : le fond n'a plus que ses 184 lignes (59 Ko au lieu de 185) : le motif en miroir est lu par bandes
  (`fond_bande`), a l'envers dans la seconde moitie (`so_pleins_t.pas` = -320, `souter_tous12` ; l'explosion :
  `copie_rect` au pas negatif). Identique.
- Bilan (arbre et puits, 2026-10-17) : 3,42 Mo -> ~0,97 Mo dans le jeu (module compris), pour ~0,70 Mo avant la fin
  de l'ecran de chargement (0,75 apres). Suite prevue : paquets de zone (zone 1 : jeu de tuiles 0, creatures,
  systeme B, chenilles, guerriers ; zones 2-3 : jeu 1, creatures, systeme B, monstre ; ~220 Ko chacun, relus aux
  passages : -217 Ko) ; heros retourne au dessin (-34 Ko) ; tampons d'image alloues apres l'ecran de chargement (+54 Ko
  de place) ; sauvegardes a la taille mesuree. Puis le chateau (images 477 Ko), le jetpack, la zone 10, l'intro.
- 2026-10-17 : module (1 Mo) : tampons d'image alloues apres la fin de l'ecran de chargement (`tampons_allouer`), le
  haut du tas rendu : +54 Ko de place pendant la lecture. `BEAST1MD` : entree, souterrain, sortie.
- 2026-10-17 : images retournees du heros (24), des extensions (3) et des objets en main (8 + 10) fabriquees au dessin
  (`img_entree` : deux tampons de 4 Ko, corps et extension ; entree du fichier : plans `$ffffffff`, masque = rang de
  l'image normale ; `compacte.py souter1m`) : -29,6 Ko par fichier. Identique.
- 2026-10-17 : paquets de zone de l'arbre et du puits (`make_souter.py` : zone de chaque image, souter_zones.bin ;
  `compacte.py souter1m` / `paquets_zone`) : 0 la zone 1 (jeu de tuiles 0, creatures, systeme B, chenilles,
  guerriers : 198 Ko), 1 la zone 2 (jeu 1, creatures, systeme B, monstre : 179 Ko), 2 la zone 3 (jeu 1, creatures,
  systeme B : 213 Ko), SOUTZ0-2.BIN (lzm) dans une region a la fin du bloc IMG (213 Ko) ; bloc CODE : decalage, taille,
  nombre ; relu au dessin suivant un changement de zone (`paquet_suivre` : zone 1 -> 0, zone 3 -> 2, sinon 1), les
  objets de l'ancienne zone retires. SOUTR1M 613 -> 365 Ko decompresse (dont la region). Identique : 37 jumelles (dont
  nouvelles : `WD`-`WG` zone 1, `WH`-`WJ` zone 3 : gardien, levier, porte du bas ; passage zone 1 -> 2 : script 19).
- Defaut trouve par une variante qui se termine (`TRACE`) : en 1 Mo, `tuiles_animees` ecrivait dans `cases` (nul) :
  la memoire basse du systeme ecrasee (plantage a la sortie du programme) ; corrige. Aussi : la trace ecrivait avant
  son tableau au tick 0.
- **L'arbre tourne dans le jeu complet sur un STE de 1 Mo (TOS 1.62)** (`BEAST1MD` : entree, souterrain, sortie).
  Vitesse (`SOUT1MFP`, profil du script 1, a comparer a `SOUTERFP`) : 416 images a 2 VBL, 4 a 3 (4 Mo, fond colle :
  420 a 2 VBL).

## Chateau et jetpack en 1 Mo (2026-10-17)
Avant : CHAT1M 686 Ko decompresse (images 457 Ko : tout le chateau, le jetpack, et les images de l'arbre gardees pour
des rangs constants), JET1M 682 Ko ; dans le jeu, 1 028 et 1 044 Ko (l'arbre : 717).
- Zone de chaque image du chateau (`make_souter.py` : creatures et systemes A et B par zone, l'explosion commune ;
  `build/data/chateau_zones.bin`). Goutte, boule et projectile de l'objet 1 (l'arbre) : au chateau, a d'autres rangs que
  ceux de souter.h, jamais dessines : marques comme l'arbre.
- `compacte.py souter1m` : `paquets_zone` generalise (une image : dans un paquet, commune, ou retiree : son entree
  garde w, h, dx, dy) ; bloc CODE : region, taille, nombre, tuiles dans les paquets (0/1). CHAT1M : paquets des zones 5
  (79 Ko), 6 (94 Ko), 7 (21 Ko), `CHATZ0-2.BIN` (sans tuiles : un seul jeu), relus au changement de zone comme dans
  l'original (souter.cpp `paquet_suivre` : `a_zone - 5` ; debris et bonus du systeme A retires aussi) ; sans les
  images de l'arbre ni du jetpack. JET1M : pas de paquets (zones 8-9 communes), sans les images de l'arbre ni du
  chateau, ni le heros sans arme, ses extensions et objets en main (rangs avant `SO_COEUR` : en vol, seulement
  `CH_HEROS_A` et `CH_VOL`).
- Heros arme (`CH_HEROS_A`) : ses 24 images retournees fabriquees au dessin, comme celles du heros (`img_entree` : le
  tampon du corps).
- Lignes noires du teleporteur (15 Ko) : allouees seulement pour l'arbre.
- CHAT1M 686 -> 416 Ko (dont la region 94 Ko), JET1M 682 -> 367 Ko. Dans le jeu (`BEAST1MC` : entree au chateau,
  a gauche ; `BEAST1MK` : chateau, jetpack ; modules a joystick scripte `SOUTOVLC`, `SOUTOVLJ`) sur un STE de 1 Mo,
  TOS 1.62 : **le chateau et le jetpack tournent** ; plus haut du tas (`MEM_TAS` : `m $230` du debogueur) : chateau
  746 732, jetpack 717 712, arbre 720 948, pour 759 442 : marges 12,7 / 41,7 / 38,5 Ko.
- Verification : 13 nouvelles variantes figees (`SOUTERXB`-`XN` : passage de la zone 5 a la 6, obstacle de l'arme,
  hydre, heros arme vers la gauche, jetpack, boss) et leurs jumelles : 48 identiques. `JA`/`JB` (vue du fichier du
  jetpack, sans sa logique : le heros a pied) retirees des jumelles : JET1M n'a plus ses images.

## Zone 10 (la plaine finale) en 1 Mo (2026-10-17)
La zone 10 relit la plaine avec ses objets (OBJFIN.BIN) et sa palette (PALPF, retiree de PLAIN1M.BIN). Sa carte est
celle de la plaine a partir de la colonne 461 : le chateau du depart, un rocher, et le boss (colonnes 673-676) sont du
premier plan, que `SANS_ARBRES 3` retirait (le boss aurait ete invisible).
- `PLFIN1M.BIN` (`compacte.py plfin1m`) : la plaine 1 Mo avec les tuiles des colonnes 461 et suivantes (92 tuiles, flux
  30 Ko au lieu de 119) et PALPF a la place de PAL ; plaine.cpp le lit pour la zone 10 (`FICHIER_FIN`) ; la carte y
  garde les colonnes 461 et suivantes (aussi dans les references sans PLAINE_1M).
- `OBJF1M.BIN` (`compacte.py objfin1m`) : OBJFIN.BIN comme OBJ1M (heros et extensions retournes au dessin, une variante
  de couleur ; sans region de zone) ; `OBJF1M4.BIN` : toutes les variantes (comparaisons). Images retournees refaites
  apres chaque lecture des objets (`ret_heros_img`).
- Fond ancre (`ANCRES`) aussi en zone 10 : en 1 Mo le premier plan lit le fond ancre (`anc_buf`), qui n'etait pas
  calcule en zone 10 (blocs faux sur le chateau du depart). Intervalles propres a la zone 10 (`ANCRES_FIN`, cameras du
  premier plan) : le chateau du depart (colonnes 461-473, reference : le depart), le rocher (560-575) et le boss
  (673-676), references a leur entree ; entre eux, la parallaxe (demande du proprietaire). Reference du fond d'un
  intervalle : la base du fond de la zone 10 (`PF_FOND_DEC`).
- Verification : 8 cas figes du jeu complet (`BEASTZRx` reference, `BEASTZEx` 1 Mo toutes variantes, `BEASTZUx` 1 Mo :
  depart, combat, squelettes, creature, a gauche, boss, boss abattu) : identiques (les trois).
- Sur un STE de 1 Mo (TOS 1.62, `BEAST1MP` : a droite en frappant, boss abattu, "Congratulations", ecran de titre) :
  tout s'enchaine ; zone 10 : 638 812 octets au plus pour 760 098 (marge 121 Ko). `BEAST1MF` : zone 10 au joystick.
- Retours du proprietaire (2026-10-17) : (1) bande de fond a droite du boss, au bout de la zone (aussi en 4 Mo : le STE
  montre 320 px, l'original 288) : zone 10 vue 16 px plus a gauche (`PF_VUE`, finale.inl ; heros et squelettes
  dessines d'autant plus a droite), comme le puits ; (2) sursaut aux passages parallaxe / ancre (rocher, boss : tout le
  ciel changeait de vitesse) : seules les bandes du fond qui depassent la premiere ligne du premier plan de
  l'intervalle sont ancrees (`ANCRES_FIN_Y0` : chateau 0, rocher 75, boss 100) ; (3) chauves-souris et oiseaux bruns
  sur le fond brun et rouge (aussi en 4 Mo), puis le demon aile (bleu-violet) et la goule (verte) : en gris clair, mauve et
  brun sombre (`FIN_BRUNS` -> `FIN_GRIS`,
  make_objets.py). 8 cas figes toujours identiques (reference, 1 Mo).
- Couleurs (suite, choix du proprietaire) : chauves-souris et oiseaux en gris clair et mauve, demon aile et goule en
  rouge (999 / a00 / 211) : `FIN_RECOLORE` (make_objets.py).
- A-coup a la premiere entree dans le rocher et le boss (une "perte de synchronisation") : mesure (`BEAST1MX`,
  `BENCH_TOUR` : images de 4 VBL et plus, avec la camera ; `BEAST1MY` : sans la preparation) : 12 + 8 VBL a l'entree du
  rocher, 11 + 7 au boss (4 Mo : 5-6). (1) Le fond ancre (`anc_buf`, ~150 lignes au Blitter) est prepare par tranches de
  24 lignes par image a l'approche de l'intervalle (`anc_preparer`, a moins de 640 px) ; (2) en zone 10, le ruban d'un
  intervalle n'est compose qu'a partir de la rangee au-dessus de son premier plan (rocher : rangees 2-6, boss : 3-6).
  Apres : 6 + 7 VBL au rocher, 5 + 6 au boss. Identique.
- Memoire : la plaine 1 Mo n'avait plus de marge (158 octets dans `BEAST1MD`) ; sauvegardes sous les objets 4 000 ->
  3 400 octets par tampon (mesure en zone 10 : 2 624 au plus, `-DSAUVE_MESURE` : m $240 ; plaine : 2 592) : marge 898
  octets.

## Intro en 1 Mo (2026-10-17)
Avant : 1,74 Mo (4 images PhotoChrome de 66 Ko, chacune avec 14 paliers de fondu precalcules de 20,7 Ko : 290 Ko ;
musique 200 Ko ; tables de fondu 115 Ko) : sautee sur 1 Mo ("INTRO FILES MISSING"). Choix du proprietaire : fondus
en 8 paliers. `INTRO_1M` (ecrans.inl, avec PLAINE_1M) :
- fondus en 8 paliers : seuls les paliers pairs sont calcules (`PAS_PALIER` 2 ; un palier impair est celui d'au-dessus,
  un cran plus sombre : meme duree, 10 VBL par palier) ; tables de fondu 57 Ko ;
- musique a mi-frequence (`SONIN1M.BIN`, son_demi.py : banque sans bruitages ; memes corrections) : 201 680 -> 109 720 ;
- images par deux : PSY et REFL au lancement ; TITRE et le tableau pendant le noir qui suit REFL (`intro_paire2` :
  l'affichage PhotoChrome referme, la musique dans la file VBL du TOS, le temps passe ajoute a `pcs_vbls`).
Sur un STE de 1 Mo (TOS 1.62) : 589 Ko au plus (172 Ko libres), toute l'intro puis l'ecran de titre. Instants des
etapes (`INTRO_ETAPES` : m $250, `BEAST1MN` et `BEASTN4`) : identiques a la version 4 Mo sauf le debut de TITRE
(+61 VBL : la lecture ; la suite retombe aux instants de l'original) ; trames ou le son n'etait pas fini : 15 (4 Mo :
22). A verifier sur vraie machine (docs/tests-materiel.md).
- Retours du proprietaire (2026-10-17, suite) : (1) ecran de titre : ses lignes 0-21 (le ciel en haut) etaient lues
  avant le fond de PLAIN1M.BIN (qui ne les a plus) : `FONDH1M.BIN` (compacte.py plaine1m : ces 22 lignes, 7 Ko), lu
  avec le titre dans la region des images de zone (`titre_fondh`). (2) Heros invisible a l'ouverture de la porte de
  l'arbre, arrive par la droite : la porte, "IT OPENS" et le heros en foret demandent 4 328 octets de sauvegardes
  (variantes `BEAST1MG` / `BEAST4G` : vers la gauche jusqu'a la porte, `AUTOTEST_GAUCHE` ; mesure `BEAST1MQ`,
  `-DSAUVE_MESURE` : m $240) : sauvegardes 4 800 octets par tampon ; liste d'affichage 2 048 -> 1 280 mots (848 au plus :
  tour de la plaine en combat `BEAST1MR` ; titre 686, porte 614, zone 10 761 ; m $244) : marge de la plaine 986 octets.
  (3) Projectile de l'objet 1 contre le monstre de la zone 2 : variantes figees `SOUTERXO`-`XR` (scripts 20, 21) :
  1 Mo identique a la reference (logique comme beast-falcon : disparait a x $dc).
- Commandes perdues quand le rendu ralentit (retour du proprietaire : trop peu de projectiles atteignent le monstre de la
  zone 2, "comme si la trajectoire dependait de la performance du jeu") : la logique rattrape jusqu'a 4 ticks par
  image et chaque tick lisait les commandes du moment : un appui bref (enfonce puis relache entre deux images) etait
  perdu, d'autant plus que les images prenaient de VBL. `src/commandes.h` : l'interruption VBL releve les commandes a
  chaque VBL (`vbl_cmd`, src/liste.s) dans un anneau de 8 ; chaque tick prend celles de sa VBL (`cmd_image`,
  `cmd_tick`) ; plaine (jeu et titre), souterrains (module : `ovl_t.vbl_cmd`, remis a 0 en sortant). Aussi en 4 Mo.
  (Le projectile lui-meme avance bien a chaque tick, comme l'original dans son interruption VBL : de x $8c a $dc.)
  Variante `SOUT1MMO` : avant le passage vers le monstre, objet 1 en main, joystick. Marge de la plaine : 810 octets.
- Projectile de l'objet 1 (proprietaire, apres comparaison avec l'original dans FS-UAE : il y touche plus souvent, a la
  meme position) : l'original le fait avancer dans son interruption VBL, le reste dans la boucle principale (qui
  ralentit quand l'image est lourde) ; ici tout est a 50 Hz : `PROJ_PAS` = 2 pas par tick (arbre.inl ; aussi en 4 Mo).
  (Les etats sauvegardes ne mesurent pas la cadence de l'original : le TOD du CIA y est fige.)

## Memoire pour TOS 2.06 et EmuTOS (2026-10-17)
Memoire libre au lancement (1 Mo, programme charge, `BEAST1MJ`) : TOS 1.62 765 338, EmuTOS 751 392 (-13,9 Ko), TOS 2.06
739 998 (-25,3 Ko). Marge de la plaine sous 1.62 : 0,8 Ko ; du chateau : 12,7 Ko. Inventaire du tas de la plaine
(`BEAST1ML`, `-DMEM_ALLOCS` : chaque allocation) : PLAIN1M 217 860, OBJ1M 198 364, copies du fond `fond0b` 97 920, son
83 396, `anc_buf` 48 960, rubans 2 x 35 816, mur, bandeau, sauvegardes 2 x 12 780, divers 16 556.
- AGT `display.o` : 11,4 Ko non initialises dont les 40 lignes noires de la console de debogage (`rsilence_`, 6,6 Ko)
  et la place du code des modes "nickel" / surbalayage (`codegen_space`, 2 x 2 304) : ni l'une ni l'autre ne servent au
  jeu (mode STLow200, liste d'affichage a lui). Variantes 1 Mo : copie modifiee de display.s et dispxs.s
  (`build/agt1m`, Makefile `DISPLAY_1M`), liee avant la bibliotheque : 928 octets ; +10,5 Ko libres (1.62 : 775 818).
- Heros en deux variantes de couleur (choix du proprietaire) : zones 1 (sa tete au sommet d'un saut) et 2 ; la zone 3
  (ses pieds, lignes 170-174) prend celle de la zone 2 (`compacte.py objets1m`, aussi OBJF1M) ; une seule variante
  rendait sa tete blanchatre au sommet des sauts (variantes `PLAINESJ`/`SK` toutes les variantes, `PLAINEUJ`/`UK` :
  identiques au saut). OBJ1M 174 824 -> 156 936 ; tampon du heros retourne 3 072 -> 2 176 octets.
- Souterrains : sauvegardes sous les objets 30 -> 20 Ko par tampon (mesures `SOUT1MZ*`, `-DSAUVE_MESURE` : m $248 ;
  boss du jetpack 16 752 au plus, explosion du monstre 15 216, gardien 12 880, hydre 12 120). Jumelles identiques
  (sauf `XL` : le defaut connu de la ligne 16).
- **Le jeu complet tient sous TOS 1.62, EmuTOS et TOS 2.06 sur 1 Mo** (marges, `MEM_TAS` : m $230) :
  | | 1.62 | EmuTOS | 2.06 |
  |---|---|---|---|
  | plaine | 30,1 Ko | 16,1 Ko | 4,7 Ko |
  | chateau | 45,9 Ko | 31,9 Ko | 20,5 Ko |
  | jetpack | 74,9 Ko | 61,0 Ko | 49,6 Ko |
  | zone 10 | 150,6 Ko | 136,7 Ko | 125,3 Ko |
  Intro, titre, chateau verifies a l'image sous 2.06 et EmuTOS (scripts : `TOS=206`, `TOS=` pour EmuTOS).
- Marges par partie du jeu (`MEM_TAS` : plus haut du tas par partie, m $260-$277, taille du tas $278 ; 4 Mo :
  `BEASTAM`, `BEASTCM`, `BEASTJM`, `BEASTZM` ; 1 Mo : `BEAST1MD`, `BEAST1MC`, `BEAST1MK`, `BEAST1MP`), en Ko :
  | | 1 Mo 1.62 | 1 Mo EmuTOS | 1 Mo 2.06 | 4 Mo 1.62 | 4 Mo EmuTOS | 4 Mo 2.06 |
  |---|---|---|---|---|---|---|
  | plaine | 29,3 | 15,7 | 4,5 | 507,5 | 493,8 | 482,7 |
  | arbre | 69,9 | 56,3 | 45,2 | 343,8 | 330,2 | 319,1 |
  | chateau | 44,7 | 31,1 | 20,0 | 854,2 | 840,6 | 829,5 |
  | jetpack | 73,1 | 59,5 | 48,4 | 596,7 | 583,0 | 571,9 |
  | zone 10 | 147,0 | 133,4 | 122,3 | 702,6 | 689,0 | 677,8 |

## Heros retourne : assembleur et variantes a la demande (2026-10-17)
Remarque du proprietaire : dans la foret, le jeu est plus fluide quand le heros saute. Mesure (`PLAINEFG` : foret de
gauche, a gauche de la camera 3100 a 400, profil par poste ; `PLAINEFS` : idem avec un saut toutes les 40 ticks,
`-DAUTOTEST_SAUT=40` ; `PLAINEFD` : a droite de 400 a 3100) : poste "heros" 1,35 VBL par image a gauche, 0,59 avec
les sauts, 0,33 a droite. En 1 Mo l'image retournee du heros est fabriquee au dessin (`heros_retourne`) a chaque
changement d'image de l'animation ; en saut l'image ne change pas (deja faite). Le cout : le retournement en C (~2 Ko,
deux variantes de couleurs).
- boucles en assembleur (`src/retourne.s` : `retourner_masque`, `retourner_plans` ; octets lus a l'envers, table rev8) ;
- plans d'une variante de couleurs retournes seulement quand une ligne de sa zone est dessinee (`zones_objet`, memes
  calculs qu'objet_e ; `ret_heros_z`, `ret_ext_z`).
Verification : `PLAINEFV` (`-DRETOURNE_VERIF` : chaque image comparee a la version C, et les zones dessinees par
objet_e a celles retournees) : 13 780 lignes, 0 difference, 0 dessin avec une variante pas faite.
| PLAINEFG (a gauche) | heros | image | images a 2 VBL (affichage) |
|---|---|---|---|
| C | 1,35 VBL | 2,96 VBL | 176 / 459 |
| assembleur | 0,74 | 2,30 | 417 / 583 |
| + variantes a la demande | 0,62 | 2,18 | 502 / 613 |
| + bord droit par un OU des colonnes du masque (au lieu de chaque ligne bit a bit) | 0,53 | 2,10 | 573 / 638 |
| (a droite, PLAINEFD) | 0,33 | 2,05 | 618 / 653 |
Reste ~0,2 VBL par changement d'image : le retournement lui-meme (~30 cycles par octet, table de 256 octets) ; aller
plus loin demanderait de la memoire (table de 128 Ko, ou un second tampon pour preparer l'image suivante).

## Essai : herbe et mur en 2 + 2 plans (2026-12-17, `-DMUR2P=1`, defaut 0)
Repris de beast-ste (`MUR2P`, docs/plaine-ste.md) : herbe dans les plans 0-1, mur dans les plans 2-3 (3 couleurs tramees
au lieu de 7), priorite par la palette. Les arbres : essai suivant.
- Donnees `PLAIN2M.BIN` / `PLFIN2M.BIN` (`compacte.py plaine1m2` / `plfin1m2`, depuis `MUR2P.BIN` de `make_mur2p.py`) : herbe,
  mur et palettes deja convertis : rien a calculer au chargement ; plus de tuiles du mur (7 Ko), herbe en 2 plans (-4 Ko).
- Mur : seules les colonnes qui entrent sont ecrites (`mur2p_colonnes`) ; le ruban du mur defile sur `MUR_ANNEAU` = 84 groupes
  puis est recentre (meme taille qu'avant : la version 4 Mo garde toute la largeur de la carte, ~43 Ko par tampon).
- Herbe : decalee par le Blitter depuis sa seule version (`herbe_2p_blit` : 2 plans, un plan a la fois).

| images a l'heure (son, combat, STE 8 MHz, Hatari) | 4 plans | 2 + 2 plans |
|---|---|---|
| zone 0 (`PLAINEXV` / `PLAINE2V`) | 68,5 % (2,37 VBL) | **91,2 %** (2,08) |
| images de 4 VBL et plus | 274 sur 5 048 | 12 sur 5 722 |
| mur (composition) ; image ou la fenetre avance | 0,36 ; 0,79 VBL | 0,04 ; 0,10 |
| zone 10 jusqu'au boss (`BEAST1MX` / `BEAST12X`) | 50,9 % (2,60) | **83,4 %** (2,18) |
| marge memoire de la plaine : TOS 1.62 / EmuTOS / 2.06 (`BEAST1MJ` / `BEAST12J`) | 32,7 / 18,8 / 7,4 Ko | 42,7 / 28,7 / 17,4 Ko |

Verifie : 9 paires figees (`PLAINESA`-`SI` / `PLAINE2A`-`2I`, a gauche et a droite) : seules les lignes 175-199 changent, chaque
pixel reste herbe ou mur ; titre, zone 0, zone 10 jusqu'au boss, arbre aller-retour (`BEAST12R`, `12F`, `12D`). Jeu complet
au joystick : `BEAST12P`. Non fait : disquettes (`disquettes.py` prend toujours PLAIN1M / PLFIN1M), vraie machine.

Compteur d'energie absent au retour d'un souterrain (trouve pendant cet essai, aussi dans la 0.5.1 et dans beast-ste) :
`dessiner_bandeau` croyait le compteur deja dessine (energie inchangee) alors que le bandeau venait d'etre realloue ;
`bandeau_sig` remis a -1 a chaque chargement de la plaine.

## Essai : tous les arbres en 2 + 2 plans, vraie parallaxe (2026-12-17, `-DPP2P=1`) : le jeu depuis le 2026-12-17
Repris de BEAST2P (beast-ste, `PP2P`) : fond dans les plans 0-1 (3 couleurs par zone, tramees), arbres dans les plans 2-3
(3 couleurs), priorite par la palette. Plus de fond ancre ni de colonnes enlevees (`ANCRES`, `SANS_ARBRES` non definis) : les
decors de la plaine (foret de gauche, puits, forets 6176-7008 et 10144-10464, piliers, chateau) sont dans la carte.
Donnees faites ici (`tools-py/make_pp2p.py`, repris de beast-ste, et `PP2P=1 make_objets.py`), dans `make` ; `make arbres2p` : les seules
variantes de la plaine `PLAINEP*`.
- Donnees `PLAIN2P.BIN` (`compacte.py plaine1mp`) : demi-tuiles partagees (506, 51 Ko, contre 119 Ko de flux pour la seule
  foret de gauche et le chateau) ; `OBJ2P1M.BIN`, `OBJP0/4.BIN` (`objets1mp`) : toutes les variantes de couleur ; sans les
  images riches de BEAST2P (places liberees en terrain degage : 69 Ko de plus).
- Affichage : `pp2p_colonnes` n'ecrit que les colonnes qui entrent (plans 2-3) ; `fond_2p_runs` (compo.s) recopie a chaque image
  les plans 0-1 sous les lignes qui ont un arbre, decales par le Blitter depuis une seule version (la version 4 Mo en a 16) ;
  les autres lignes restent lues directement par le Shifter. Ruban en anneau recentre du cote d'ou l'on vient.
- En plus : image retournee du heros refaite par lignes utiles de chaque variante ; lignes a entree de la liste d'affichage
  cherchees une fois par disposition (comme beast-ste ; aussi dans le jeu actuel, rendu identique).

| images a l'heure (son, STE 8 MHz, Hatari) | aujourd'hui (+ liste) | 2 + 2 plans, tous les arbres |
|---|---|---|
| foret de gauche, vers la droite (`PLAINEFD` / `PD`) | 95 % | **99 %** |
| foret de gauche, vers la gauche (`PLAINEFG` / `PG`) | 86 % | 84 % |
| deuxieme foret, combat (`PF`) | (pas d'arbres) | 96 % |
| zone 0, combat (`PLAINEXV` 4 plans, `2V` mur 2 + 2 / `PV`) | 68,5 %, 91 % | **92 %** |
| zone 4 jusqu'au chateau, combat (`PZ`) | (non mesure) | 92 % |
| plus grand bloc libre, plaine seule : TOS 1.62 / EmuTOS / 2.06 (`XM` / `PM`) | 69 / 55 / 44 Ko | **131 / 117 / 105 Ko** |

Verifie : 13 images figees identiques au pixel a BEAST2P (`PLAINEP1`-`P9`, `PA`, `PB`, `PC`, `PE` ; gauche, droite, recentrage du ruban, trio
du chateau, ennemis). Sauvegardes sous les objets : 3 176 octets au plus (`PLAINEPS`). Au joystick : `PLAINEPP`.

### Jeu complet (2026-12-17, demande du proprietaire)
`BEAST1M.PRG` et ses variantes (`BEAST1*`, `BEASTZU*`) sont en `PP2P` ; l'ancienne version (fond ancre, foret de gauche et chateau
seuls) reste dans `BEAST1A.PRG`, pour comparer (et `BEASTZE*`).
- Zone 10 : `PLFIN2P.BIN` (`compacte.py plfin1mp` : colonnes 461 et suivantes, palette de la zone 10), `OBJF2P1M.BIN`
  (`objfin1m4` de OBJF2P.BIN), couleurs du flash `finale2p.h`.
- Couleurs de remplacement (`ob_reps`, bloc LIBRE reduit a 74 octets) : sans arbre a l'ecran, les places 4 w + 1 prennent les
  couleurs choisies pour les ennemis A et B : cairns et statue gris (sinon dans le rouge du premier plan). Comme beast-ste.
- Creatures a trois tons (`make_objets.py` `tons_creatures`, `TONS`) : les boules (images 115-118, 555 444 333), les debris et quelques
  autres tombaient toutes dans la place 4 : une seule couleur. Leurs tons vont maintenant a trois places distinctes de la zone
  (boules, lignes 97-169 : 766 du fond, 545, noir). Le meme defaut est dans BEAST2P (beast-ste), pas corrige la-bas.
- make_plaine.py : trait gris de l'horizon (lignes 76-79) dans le bleu du ciel, comme beast-ste.

| | V0.5.1 | 2 + 2 plans |
|---|---|---|
| zone 10, images a l'heure (`BEAST1MX`) | 51 % | **87 %** |
| marge du tas, jeu complet, TOS 1.62 / EmuTOS / 2.06 (`BEAST1MJ`) | (mur 2 + 2 seul : 42,7 / 28,7 / 17,4 Ko) | **70,6 / 56,6 / 45,2 Ko** |
| disquette 1, occupe | 745 Ko | 706 Ko |

Verifie sous Hatari : zone 10, 8 images figees identiques au pixel a la version 4 Mo en 2 + 2 ; arbre (plusieurs allers-retours), chateau,
jetpack, zone 10 jusqu'au boss, "Congratulations", titre, mort et nouvelle partie ; disquettes sous TOS 1.62 (`BEAST1DQ`, `DJ`, `DP`,
changements de disquette). Non verifie : sortie de la zone 9 vers la zone 10 d'un seul tenant, vraie machine.

### Ecran de titre anime (2026-12-17, demande du proprietaire)
Celui de la version 4 Mo (beast-ste, docs/ecrans-ste.md) : nuages qui defilent sous le logo, gros dirigeable mobile, grand arbre a sa
taille d'origine (il passe derriere le logo), plus de lune ; logo en 3 couleurs. `TITRE2P` (= ECRANS et PP2P ; `BEAST1A` garde l'ancien),
`src/titre2p.inl`, donnees `TITRE1M.BIN` (`tools-py/make_titre1m.py` : 37 Ko, 9,6 Ko sur le disque, a la place de TITREL.BIN et
FONDH1M.BIN). Differences avec la version 4 Mo :
- Pas de copie du decor (ARBRE2P.BIN, 29 Ko) : celui du jeu est deja dans les plans 0-1 ; seule sa palette change (places 4-15).
- Deux tampons d'image au lieu de trois : une image en retard se voit tout de suite, il a donc fallu gagner sur les pointes.

| ecran de titre (2000 ticks, son, STE 8 MHz, Hatari) | a 2 VBL | 3 VBL |
|---|---|---|
| ancien titre, mur en 4 plans (V0.5.1) | 67 % | 286 |
| ancien titre, mur en 2 + 2 plans | 100 % | 0 |
| anime, code de la version 4 Mo | 87 % | 124 |
| + menu sans systeme d'objets (`menu_2p`, decalages faits d'avance), effacements partiels | 98,3 % | 17 |
| + haut de l'arbre par `dirigeable_2p` (decalages faits d'avance) | **100 %** (997 / 997) | 0 |
| idem + 10 000 / 20 000 cycles par image (`-DTITRE_CHARGE=n`) | 99,7 % / 95 % | |
| idem, 20 000 ticks : TOS 1.62 / 2.06 | 99,8 % / 99,7 % | 21 / 26 |

Memoire : 100 Ko des 133 de la region des images de zone ; marge du tas inchangee (70,5 / 45,2 Ko, TOS 1.62 / 2.06). Liste d'affichage :
780 mots sur 1 280. Disquette 1 : 703 Ko. Place du dirigeable : tiree des compteurs de temps a chaque affichage (pas de BEAST.RND).
Corrige au passage, comme beast-ste : Echap sur l'ecran du marais laissait ensuite le mur visible en foret.
Verifie sous Hatari : titre, marais, partie, mort, titre (`BEAST1MM`) ; Echap au marais (`BEAST1TE`) ; fin du jeu (`BEAST1MP`) ; difficulte au
clavier ; disquette sous TOS 1.62 ; Mega STE sous TOS 2.06. Mesures : `BEAST1TM`, `TP` (profil), `TL` (liste). Non verifie : vraie machine.

## Essai : souterrains en 2 + 2 plans, vraie parallaxe (2026-12-17, prototype de l'arbre et du puits)
Le fond collé (une seule version du fond, qui défile avec les murs) a supprimé la parallaxe. Le fond n'a que 4 couleurs
(noir et les 3 bruns partagés avec le héros, places 0 et 9-11) : il tient dans 2 plans. `-DSOUT2P` (src/souter.cpp) :
- Places réordonnées (`S2P_PLACES` de compacte.py, `s2p_pl`) : fond en 0-3 (plans 0-1), tout le reste là où les plans 2-3
  ne sont pas nuls ; **aucune couleur perdue** (sauf les 98 pixels de reflets `888` du fond, mis au brun clair). Bits bas
  des couleurs 1-7 des murs choisis pour le moins de passes du Blitter (1 : 01, 2-4 : 11, 5-7 : 10 ; 3,0 passes par groupe
  mélangé au lieu de 4) et pour que la liste les écrive en 4 instructions, comme avant (places 15, 11 d'abord : sinon les
  premiers pixels des lignes 16 et 166 gardaient l'ancienne couleur).
- Fond : une version, 2 plans, 42 groupes par ligne (31 Ko au lieu de 59). À chaque image (`fond2_dessiner`,
  `souter_fond2` de src/compo_sout.s) : le Blitter copie le fond au décalage fin dans les suites de groupes non pleins,
  puis remet les pixels opaques des groupes mélangés dans les plans 0-1 (par plan : ET masque, OU non masque, ou les
  deux) ; rien si la caméra n'a pas bougé. Liste par rangée de tuiles gardée tant que la fenêtre reste sur les mêmes
  tuiles (`souter_f2_rangee`, table `s2p_types` dans les paquets `SO2PZ0-2.BIN`).
- Lignes sans tuile (lignes 0-149) : montrées depuis un ruban du fond seul par tampon (`fondb`, 150 lignes de 168 octets,
  défilement matériel ; une colonne écrite tous les 16 px du fond) : -15 % sur la copie dans l'arbre.
- Mémoire de l'arbre (`SOUT2PMJ` / `SOUT1MMJ`, TOS 1.62, 1 Mo) : 675 497 octets alloués contre 677 993 (le fichier perd
  26 Ko, les deux rubans du fond seul en prennent 51).
- Exact : 25 variantes figées (`SOUT2Pxx`, jumelles des `SOUTERxx` du 4 Mo, qui ont la vraie parallaxe) identiques au pixel
  près hors des reflets (`scripts/compare2p.sh`).

| parcours (images à 2 VBL, VBL par image) | fond collé (`SOUTRFxx`) | 2 + 2 (`SOUT2Pxx`) |
|---|---|---|
| arbre : échelle, sortie (L1) | 98 %, 2.03 | 65 %, 2.41 |
| couloir des guerriers (G1) | 83 %, 2.17 | 49 %, 2.55 |
| zone 2 à droite (Z5) | 75 %, 2.30 | 61 %, 2.45 |
| monstre de la zone 2 (M1) | 54 %, 2.83 | 52 %, 2.89 |
| gouttes (D1) | 70 %, 2.31 | 57 %, 2.56 |
| boule du griffon (E1) | 57 %, 2.54 | 51 %, 2.78 |
| gardien de la zone 3 (R1) | 59 %, 2.74 | 48 %, 2.93 |
| zone 3 à droite (X1) | 99 %, 2.02 | 85 %, 2.19 |
| téléporteur (J1) | 99 %, 2.06 | 95 %, 2.10 |
| porte du bas, puits (U1) | 98 %, 2.08 | 98 %, 2.08 |
Coût : ~0,45 VBL par image en marche (la copie de 2 plans sur ~70 % de l'écran : proche du minimum du Blitter). Le 4 Mo
fait mieux surtout grâce au mixeur préparé (247 Ko, impossible ici ; le son prend 16 % du temps en 1 Mo). Joystick :
`SOUT2PJO.PRG`. Château, jetpack et jeu complet : plus bas (« Tous les souterrains en 2 + 2 »).

### Son des souterrains : trois pistes mesurées (2026-12-17, demande du propriétaire)
`src/son.s` reprend celui du 4 Mo (production tick par tick, avance dans les temps morts, mixeur préparé), avec les tables
des volumes pairs (`VOL_DEMI`). Les variantes de test des souterrains (`SOUT2P*`, `SOUTRF*`) sont liées avec ce son 1 Mo.
Parcours P1 (Hatari, 1 Mo), images à 2 VBL sur 351 ; son en centièmes de VBL par VBL (mixage : ~12, lecteur : ~2) :

| | images à 2 VBL | son |
|---|---|---|
| son actuel (`SOUT2PP0`, `-DSON_AVANCE=0`) | 216 | 17 |
| 1. avance de 100 ms dans les temps morts (`SOUT2PP1`, défaut `SON_AVANCE`) | 220 | 14 |
| 2. + mixage à mi-fréquence (`SOUT2PPD`, `-DSON_DEMI=1`) | 243 | 10 |
| 3. mixeur préparé, morceau 1, 18 Ko (`SOUT2PQA`) | 207 | 15 |
| 3. mixeur préparé, morceau 1, 75 Ko (`SOUT2PQB`) | 214 | 14 |
| 3. mixeur préparé, morceau 1 entier, 260 Ko (`SOUT2PQT`, `MEMSIZE=4`) | 264 | 8 |
| (sans mixage du tout, `SOUT2PPX` : la limite) | 321 | 2 |

1. Avance : le travail ne fait que changer de moment ; les souterrains en 2 + 2 ont peu de temps morts (attente : 0,1 VBL
   par image). Gain faible, sans coût. Branché aussi dans le module du jeu complet (table `ovl_t` : `son_attente`,
   `son_avance_ms`, `son_prep`, `son_prep_arret`).
2. Mi-fréquence (`_son_demi`, pris par `son_init` ; `son_k` doublé, donc les pas aussi) : une itération des boucles déroulées
   calcule une trame et l'écrit deux fois (boucles `boucled`, `boucle1d`, `boucle0d` ; trames par 2 : `son_align`). Le
   son est celui d'un mixage à 3129 Hz (rien au-dessus de 1,5 kHz, plus de repli) : à écouter
   (`shots/son_p1_sans.wav`, `shots/son_p1_demi.wav`, `scripts/son.sh`). Pas compatible avec le mixeur préparé (`son_prep`
   n'est pas appelé en mi-fréquence).
3. Mixeur préparé dans un budget (`tools-py/make_sonprep.py --seul ADR` : seules ces notes préparées, `SP1M1A/B.BIN`,
   `-DSON_PREP_F`, `-DSON_PREP_M`) : dès qu'une voix d'un côté reste au mixeur d'origine, le chemin mixte (mixeur
   d'origine à une voix + la voix préparée ajoutée, trames par 4) coûte autant que les deux voix à l'ancienne. Il faudrait
   tout le morceau (248 Ko de données). Écarté.

Les dix parcours, % des images à 2 VBL et VBL par image (son avec avance) :

| parcours | collé | collé + mi-fréq. | 2 + 2 | 2 + 2 + mi-fréq. |
|---|---|---|---|---|
| L1 | 97,6 %, 2,02 | 99,5 %, 2,00 | 64,4 %, 2,41 | 67,2 %, 2,35 |
| G1 | 82,3 %, 2,18 | 90,6 %, 2,09 | 46,7 %, 2,57 | 57,7 %, 2,44 |
| Z5 | 74,0 %, 2,27 | 81,0 %, 2,19 | 60,2 %, 2,41 | 73,7 %, 2,26 |
| M1 | 53,9 %, 2,74 | 58,5 %, 2,61 | 53,5 %, 2,78 | 55,8 %, 2,65 |
| D1 | 69,3 %, 2,32 | 78,1 %, 2,22 | 58,6 %, 2,55 | 63,8 %, 2,45 |
| E1 | 57,4 %, 2,54 | 61,0 %, 2,40 | 52,5 %, 2,77 | 57,4 %, 2,56 |
| R1 | 59,1 %, 2,67 | 63,9 %, 2,53 | 45,2 %, 2,96 | 52,7 %, 2,76 |
| X1 | 99,7 %, 2,00 | 99,7 %, 2,00 | 85,4 %, 2,17 | 85,9 %, 2,15 |
| J1 | 100 %, 2,00 | 100 %, 2,00 | 97,1 %, 2,03 | 97,1 %, 2,03 |
| U1 | 99,6 %, 2,00 | 99,8 %, 2,00 | 99,4 %, 2,01 | 99,4 %, 2,01 |

(variantes `SOUTRFD?` et `SOUT2PD?` : `-DSON_DEMI=1`, lettre du parcours.) Le 2 + 2 avec la mi-fréquence rejoint à peu près
le moteur collé actuel sans elle.

**Choix du propriétaire (2026-12-17, après écoute) : mi-fréquence dans tout le jeu 1 Mo** (`_son_demi` vaut 1 dès que
`son.s` est assemblé avec `VOL_DEMI` : intro, plaine, souterrains, fin). `-DSON_DEMI=0` (plaine.cpp, souter.cpp) : l'ancien
mixage, pour mesurer ; les variantes des tableaux ci-dessus l'ont gardé (`SOUT2PP0/P1/PX/QA/QB/QT`, parcours `SOUT2P??` et
`SOUTRF??`). Plaine, deuxième forêt (`PLAINEPF` contre `PLAINEPH` à 6258 Hz) : 2,03 VBL par image au lieu de 2,06.

### Tous les souterrains en 2 + 2, dans le jeu complet (2026-12-18, demande du propriétaire)
`SOUT2P` est défini dans le module du jeu complet (`souter_ovl.cpp`, `SOUTOVLA/C/J/M`) : arbre, puits, château et jetpack.
Fichiers : `SOUTR2P.BIN` + `SO2PZ0-2.BIN` (disquette 2), `CHAT2P.BIN` + `CH2PZ0-2.BIN` (3), `JET2P.BIN` (2) ;
les anciens (`SOUTR1M`, `SOUTZn`, `CHAT1M`, `CHATZn`, `JET1M`) restent pour les variantes sans `SOUT2P`.
- Fond du château et du jetpack : déjà les places 0, 9, 10, 11 (gris), plus quelques pixels d'autres couleurs, ramenés à
  la plus proche des quatre (`compacte.py s2p_fond`) : château 48 px (13 -> 2), jetpack 1 716 px (12 -> 1, 13 -> 2) ; arbre
  196 px (12 -> 1). Les couleurs qui changent au château (éclairs, obscurité, fondus du jetpack) ne touchent pas le fond.
- Table `s2p_types` : pour le château et le jetpack (sans paquets de tuiles), à la place du bloc CTAB vidé.
- Corrigé : sans la torche (`ch_noir`) le fond restait (le passage au noir ne forçait plus la recomposition) ; variantes sans
  `LOGIQUE` : fond de 2 plans lu comme 4.
- **Pas de mode B au château ni au jetpack** : il y gagne peu (parcours K0-K4, images à 2 VBL sur ~400 : de -21 au jetpack à +10) et ses deux rubans (51 Ko) ne tenaient pas dans le tas. L'explosion des gardiens (hydre, boss du jetpack), qui
  montre le fond seul au-dessus du sol (lignes 0-149), se fait alors dans le ruban : lignes effacées (`fond_noir`) puis fond
  par la liste `lis_vide` (une suite de 21 groupes, aucun mélange), recomposition entière ensuite (`prec_w = -1000`).
  Identique au pixel à l'explosion avec les rubans (`-DFB_PARTOUT=1`, 5 images figées pendant l'explosion du boss).
- **Arbre et puits : mode B seulement s'il tient** (`tampons_allouer`, module du jeu complet) : un essai d'allocation des deux
  rubans (+ `FB_RESERVE`, 0 : les rubans sont la dernière allocation de l'arbre, rien ne vient après), rendu aussitôt
  (`mem_rendre`) ; si l'essai échoue, tout passe par le ruban (même image). Sous TOS 2.06 il tient de 0,8 Ko : un
  accessoire ou un programme AUTO de plus et l'arbre passe sans lui, au lieu d'échouer. Essai forcé (`FB_RESERVE`
  100 000) : l'arbre entre et sort, pic 51 Ko plus bas.

Mode B dans l'arbre (parcours `SOUT2PDx`, avec / sans : `SOUT2PHx`, `-DMODE_B2=0`), images à 2 VBL, VBL par image :

| | L1 | G1 | Z5 | M1 | D1 | E1 | R1 |
|---|---|---|---|---|---|---|---|
| avec | 67 %, 2,36 | **57 %, 2,46** | **73 %, 2,32** | 54 %, 2,78 | 63 %, 2,47 | 57 %, 2,57 | 52 %, 2,79 |
| sans | 70 %, 2,33 | 40 %, 2,67 | 65 %, 2,40 | 56 %, 2,76 | 64 %, 2,46 | 56 %, 2,55 | 58 %, 2,72 |

Château et jetpack (parcours des variantes figées `SOUT1MXB/XD/XF/XH/XJ` ; `SOUTRFKn` collé, `SOUT2PKn` 2 + 2) :

| parcours | collé | 2 + 2 |
|---|---|---|
| K0 (XB) | 81 %, 2,25 | 62 %, 2,64 |
| K1 (XD) | 97 %, 2,03 | 90 %, 2,10 |
| K2 (XF, hydre) | 72 %, 2,28 | 53 %, 2,56 |
| **K3 (XH, jetpack)** | 72 %, 2,34 | **6 %, 3,99** |
| K4 (XJ) | 76 %, 2,24 | 59 %, 2,52 |

Le jetpack est le gros recul : la fenêtre est recomposée à chaque image, quand le moteur collé n'avait aucune composition
(profils `SOUT2PF3` / `SOUTRFF3`).

Essai d'accélération du jetpack (2026-12-18, demande du propriétaire). Décompte (`-DF2_COMPTE`, `SOUT2PC3`, m $3c0) sur
258 images du parcours K3 : la caméra avance à chaque image, sans jamais changer de hauteur ; le fond se décale par
rapport au décor à chaque image (la parallaxe) : recopie entière obligatoire. Fenêtre : 94 % des groupes-lignes laissent
voir le fond (3 350 par image, 6 700 mots copiés), 40 groupes mélangés par image (676 groupes-lignes, 3,5 passes par
groupe). Coût (centièmes de VBL par image, son compris) : copie 53, groupes mélangés 46 ; les deux sont limités par les
accès mémoire du Blitter (8 cycles par mot copié, 12 par mot combiné), pas par ses relances. Essayés, sans gain :
- Groupes mélangés en 2 passes sur les deux plans à la fois (masque double, plans 0-1 côte à côte ; 1 passe pour les
  codes 0 et 4) : jetpack 3,97 VBL par image (inchangé), arbre un peu moins bien (G1 54 % au lieu de 57 %) : retiré.
- Fond du jetpack noir à 23 % seulement, en morceaux : effacer au lieu de copier ne rapporterait presque rien.
- Tirs du jetpack sans bruitage (`JET_TIR_MUET`, 1 par défaut, comme beast-ste, choix du propriétaire ; `SOUT2PT3` : avec) :
  3,97 VBL par image au lieu de 3,99 (ici, c'est le dessin qui limite, pas le son).
Conclusion : la parallaxe vraie coûte ~1 VBL par image au jetpack, au rendu identique.

**Choix du propriétaire (2026-12-18) : fond collé au jetpack seulement** (`JET_COLLE`, 1 par défaut ; le fichier `J`,
`f2_colle`). Le fond suit le décor (`fond_col` : caméra modulo 320, colonne du groupe w0 multiple de 16, sans décalage
fin) ; il reste fixe en hauteur à l'écran (la caméra du jetpack ne change pas de hauteur sur les parcours mesurés ; si
elle change, tout est recomposé). Le ruban garde ce qui y est déjà : seules les colonnes entrées (`pleins` les note :
`pl_col`, `pl_a`, `pl_z`) reçoivent le fond, par des listes faites pour elles seules (`f2_colonnes`, dans les tampons de
la composition entière, dont les listes sont alors rendues invalides). Tout recomposer : départ, autre hauteur, carte
changée (`decor_ver`), explosion du boss. Vérifié : identique au pixel à la recomposition entière à chaque image
(`-DF2_INCR=0`, variantes `SOUT2PYH`-`YK` contre `SOUT2PXH`-`XK`).

| jetpack (images à 2 VBL, VBL par image) | moteur collé (ancien) | 2 + 2, parallaxe | 2 + 2, fond collé |
|---|---|---|---|
| K3 (XH) | 72 %, 2,34 | 6 %, 3,99 | **61 %, 2,50** |
| K4 (XJ) | 76 %, 2,24 | 59 %, 2,52 | **69 %, 2,43** |

Profil (`SOUT2PF3`) : composition 14 centièmes de VBL par image au lieu de 129 ; reste l'écart des objets (92) et de la
logique (plus de ticks par image).

Corrigé (2026-12-18, aussi dans beast-ste) : à l'arrivée de la porte de pierre de la zone 9, un bloc aux couleurs
fausses (blanc, rouge, vert) au bord droit, en bas. Ce sont les couleurs : l'original passe à celles du château à la
base `$33e8`, quand la porte est encore juste hors de sa fenêtre de 288 px (x 305) ; notre écran de 320 px la montre dès
`$33e1`, encore aux couleurs du boss. `jet_points` met celles du château 8 bases (16 px) plus tôt, boss mort seulement
(pendant le combat la caméra reste dans cet intervalle), et sur un intervalle (la base avance de plus de 1 par tick).
Images figées : seule la zone du bloc change.

Exact (`scripts/compare2p.sh`, jumelles 4 Mo) : château XB-XN 0 à 96 px (le repli des couleurs du fond), XH-XK 1 600 à
3 400 px (repli du gris clair 767 -> 444 du jetpack et des reflets), sans torche (WC) 0, sans logique (N1-N3) 0 à 96.

Mémoire du jeu complet (`MEM_TAS`, pic par partie, octets) :

| | pic | marge TOS 1.62 | marge TOS 2.06 |
|---|---|---|---|
| arbre, avec mode B (`BEAST1MD`) | 722 640 | 25,6 Ko | 0,8 Ko |
| arbre, sans (essai forcé) | 669 984 | 77,0 Ko | 52,2 Ko |
| château (`BEAST1MC`, `BEAST1MK`) | 716 372 | 31,7 Ko | 6,9 Ko |
| jetpack (`BEAST1MK`) | 687 256 | 60,1 Ko | 35,4 Ko |
| château, moteur collé (commit 2a03b01) | 729 220 | 19,1 Ko | **-5,6 Ko** |

Le château collé ne tenait plus sous TOS 2.06 (Hatari : retour à la plaine après l'écran de chargement ; vu à la
comparaison) ; en 2 + 2 il tient. Disquettes : 713 / 727 / 691 Ko. Vérifié sous Hatari : `BEAST1MC`, `BEAST1MK`,
`BEAST1MD` (TOS 1.62 et 2.06), disquettes de `BEAST1DJ` sous TOS 1.62 (château sur la 3, jetpack sur la 2). Non vérifié :
vraie machine, explosion de l'hydre dans le jeu complet.
Corrigé (2026-12-18) : une autre disquette insérée pendant une lecture faisait planter le jeu (au lancement, ou
plus tard : erreur de bus, ou adresse impaire au titre). Le VBL du TOS ne tourne pas pendant le jeu : le GEMDOS ne voit
pas le changement et lit les secteurs de l'autre disquette avec le répertoire de la première ; les données fausses,
décompressées, écrasaient la mémoire. Maintenant (`src/fichier.h`, lancé depuis le lecteur A seulement) : après chaque
fichier lu et avant de s'en servir, `disque_lu` relit le secteur de démarrage ; une autre disquette : la bonne est
demandée (`disque_demander`, au lancement par une ligne de texte TOS « PLEASE INSERT DISK n »), le fichier relu, ses
allocations rendues (`tas_point`, `tas_reprendre`) ; les en-têtes qui placent des données dans une région (objets de
zone, paquets des souterrains) sont bornés avant la lecture ; le module des souterrains relu avant d'être relogé
(`disque_lu` passé par sa table). Coût : ~2 s de plus au lancement (titre à 7 200 VBL au lieu de 7 100, TOS 2.06).
Mémoire : le programme a grossi de ~0,9 Ko ; regagnés dans le module (`lis_vide` réduite à 144 octets) : le mode B de
l'arbre tient encore sous TOS 2.06 dans `BEAST1MD` (158 octets de marge). Le vrai jeu (`BEAST1M`, avec l'intro) a
~0,7 Ko de code en plus que `BEAST1MD` : sous TOS 2.06 son mode B de l'arbre ne tenait probablement déjà plus avant
(abandonné seul : même image, plus lent). Vérifié sous Hatari (TOS 1.62 et 2.06) : disquette 3 insérée à 700, 1 800 ou
2 600 VBL, la 1 remise ensuite : pas d'erreur, le titre arrive ; sans échange : comme avant.

## Musique de l'intro presque comme en 4 Mo (2026-12-19, demande du proprietaire : "tres degradee")
Enregistrements de l'intro (`scripts/son.sh`, TOS 1.62) compares a la version 4 Mo de beast-ste (rapport signal / erreur
sur 20 s, apres alignement) : V0.6 1,4 dB ; mixage de chaque trame seul 1,4 dB (8,6 dB d'ecart avec la V0.6 : peu) ;
echantillons complets et mixage de chaque trame 23,7 dB. La perte venait des echantillons a mi-frequence.
- `INTRO_DEMI` (ecrans.inl, defaut 0) : l'intro mixe chaque trame (`_son_demi` mis a 0 pour son `son_init`, puis remis :
  le jeu reste a mi-frequence) ; aucun trou ni craquement (le mixage tient dans le temps libre de PhotoChrome).
- `SONIN1M.BIN` : `son_demi.py --seuls 3,7,8` : seuls les instruments sans aigus et sans boucle sont divises (au plus 2 %
  d'ecart dans le mixeur ; les autres 21-32 %). L'instrument 6, sans aigus mais en boucle, eloignait toute la musique
  (1,5 dB) : garde entier. Resultat : 23,0 dB ; 175 Ko compresse au lieu de 106.
- Disquette 1 : 788 Ko sur 793 (5 Ko libres). Memoire : intro complete sous TOS 1.62 et 2.06 (echantillons complets
  essayes aussi : 201 Ko, ils tiennent). Le titre arrive ~10 s plus tard depuis les disquettes (lecture de la banque).
