# Ecrans du jeu complet (BEASTSTE.PRG, 2026-10-13)

`src/beast.cpp` = `plaine.cpp` avec `-DECRANS=1` : ecran du materiel, intro, ecran de titre, partie,
fin de partie, retour a l'ecran de titre (comme beast-falcon). Code : `src/ecrans.inl` ; affichage
PhotoChrome : `src/pcs.s` ; donnees : `tools-py/make_intro.py` (+ `make_pcs.py`), `tools-py/make_ecrans.py`.

## Enchainement
1. **Ecran du materiel** (ajout du portage, avant qu'AGT ne prenne la machine) : en **texte du TOS** sur l'ecran
   du bureau (`Cconws`, sequences VT52, colonnes par la Line-A ; meme disposition que beast-falcon
   `src/materiel.i`, sans changement video : toutes les resolutions du bureau) : machine (cookie `_MCH`),
   processeur (`_CPU`), TOS (en-tete `_sysbase` : version, annee ; EmuTOS : `ETOS` + `OSXH`), moniteur
   (monochrome : `Getrez`, GPIP 7 du MFP ; 50/60 Hz : `$ff820a`), ST-RAM (`phystop`), Blitter (`Blitmode`).
   (Avant la 0.3.2 : dessine dans un ecran a lui, police 5 x 7 du menu.) Sous Hatari STE en monochrome, tout texte
   du TOS sort brouille (un simple `printf` aussi) : Hatari, pas le programme (beast-falcon en monochrome : juste). **Incompatible** (pas STE / Mega STE, monochrome, moins de 4 Mo, pas
   de Blitter) : "SORRY, THIS GAME NEEDS:" + ce qui manque, une touche, retour au bureau (ecran du TOS
   intact). Sinon "LOADING..." : intro chargee et fondus calcules (~5 s sous Hatari), 3 s au moins (une
   touche abrege).
2. **Intro** (beast-falcon `src/intro.i`, instants de l'original depuis le debut de la musique) :
   Psygnosis, Reflections, noir, titre "Beast", puis le tableau ; fondus de 16 paliers de 5 VBL ;
   bouton/Espace/Entree : passe au tableau ; Echap : passe l'intro ; tableau : 10 s sans appui, fondu de
   la musique (`$554` du lecteur : `son_fondu`, `son_fini`). Musique de l'intro (SONINTRO, morceau 0).
3. Chargement de la plaine (ecran noir), puis **ecran de titre**.
4. **Ecran de titre** (beast-falcon `src/attract.i`, attract mode de l'original) : la plaine **sans premier
   plan** (ni arbres ni puits, comme l'original : lignes en mode B, defilement materiel ; mur toujours visible) qui
   defile (camera + 2 par tick, comme une marche a droite ; retour au depart avant la zone 4), le **grand arbre** de
   l'attract mode (sprites `$33ae8`, etat `titre2`, 128 x 105, 3 couleurs dans les places 9-11 ; de droite a gauche,
   2 px par tick, pause de 125 ticks hors de l'ecran, 400 au depart ; son haut passe derriere le bandeau), musique de
   la plaine morceau 1. Bandeau fixe en haut (lignes 0-96 : tout le ciel, `TITRE_BANDE`) : le ciel fige (`fond0`), la **lune**
   (beast-falcon `SPRITES_CIEL`, fixe : dessinee une fois, derriere les nuages : seulement sur le bleu du ciel ;
   couleurs : places 1-8 les plus proches), le **gros dirigeable**, fixe a gauche (meme principe) et le logo BEAST. Menu **place comme sur beast-falcon** : le selecteur au
   centre ligne 150, sur les montagnes, la version a droite 10 lignes plus bas (beast-falcon : en bas a droite, sur
   l'herbe, ou nos objets ne vont pas) : deux objets dessines a chaque image, en gris 999 comme beast-falcon (place
   12, libre sous le bandeau : pas de premier plan ; meme couleur sur toutes les lignes, pas d'entree de liste ;
   avant le 2026-10-15 : la plus claire des places des montagnes, aa9988, plus ocre ; places 13-15 encore libres) : **difficulte** (Normal / Easy / Story = energie + 0 / 10 / 30, comme beast-falcon ; gauche/droite
   ou 1-3) ; pas de mode graphique. Bouton/Espace : fondu de la musique puis la partie ; Echap (relachee depuis
   l'arrivee) : bureau.
5. **Ecran de chargement** (beast-falcon `src/chargement.i`, voir plus bas) : le marais et le texte qui defile ;
   bouton/Espace (relache depuis l'arrivee) ou 360 VBL apres la fin du texte (~32 s en tout) : la partie ; Echap : retour
   a l'ecran de titre.
6. **Partie** ; Echap : abandon, ecran de titre. **Mort** : animation, puis **ecran de fin** (crane du
   Beast, musique de fin SONFIN, fondus de 16 paliers de 4 VBL ; bouton (relache d'abord), Echap, ou fin
   de la musique), puis l'ecran de titre.

## Images PhotoChrome (intro)
- Affichage : module PCS v6 de dml dans AGT (`agtsys/m68k/ste/dispv6.s`, `b416c52.s`), recopie et adapte
  dans `src/pcs.s` (AGT reste intact) : 416 px de large (bordures gauche/droite ouvertes), **zone normale de
  l'ecran** : ligne 63 (synchronisation, noire) puis 199 lignes (`HAUT_OUVERT = 0` ; avec la bordure haute
  ouverte comme dispv6.s, 226 lignes, mais les ~29 du haut sont invisibles dans une fenetre sans bordures et
  sur bien des televiseurs : images coupees en haut, signale par le proprietaire) ; Timer A (120) avant la
  ligne 63, la synchronisation attend le debut de l'affichage ; par ligne, 3 palettes de 14 couleurs (0-13)
  copiees par le Blitter (HOG) et 10 couleurs (6-15) par le 68000 : ~52 couleurs par ligne.
- **Mega STE** (2026-10-16) : un nop de moins entre la longueur et le depart du Blitter a chaque ligne
  (`configure_mste` de `b416c52.s` : dml a prepare cette variante, `pcsv6_timera_mste`, mais AGT installe toujours
  celle du STE) ; sans elle, intro brouillee sous Hatari (Mega STE a 8 et 16 MHz, TOS 2.06 et EmuTOS). `src/pcs.s` :
  la routine est une macro (`pc6_affichage mste`) assemblee deux fois, `pcs_ouvrir` installe `pc6_timera_mste` si
  `bMegaSTE` (AGT : cookie `_MCH` = `$00010010`). Images du Mega STE identiques au pixel pres a celles du STE ; STE
  inchange. (AGT remet le Mega STE a 8 MHz, cache coupe, au lancement : le jeu y tourne comme sur un STE.)
- **Pas de table de conversion pour 416 px dans l'outil `pcs` d'AGT** (il ne connait que 320 x 200 ; son
  format de profil CSV n'est pas documente). D'ou notre convertisseur `tools-py/make_pcs.py`, sur une table
  **mesuree sous Hatari** (`PCSCAL.PRG` : chaque ligne d'une seule couleur, une teinte par palette ;
  `PCSCALM.PRG` : groupes alternes, alignement) : couleur c, palette 0/1/2 du Blitter a x = 5 + 8c (+112,
  +224) ; avant : palette 2 de la ligne precedente (c < 6) ou valeur du 68000 (c >= 6) ; le 68000 ecrit la
  ligne suivante en fin de ligne (couleurs 6-11 visibles des x = 357-409) ; pixel 0 de l'image a x = 8
  (408 px utiles). Conversion : k-moyennes contraintes ligne par ligne + diffusion d'erreur ; couleur 0
  noire la ou elle deborde a gauche (x < 8). Rendu simule (`make_pcs.rendu`) identique a la capture.
- Images calees sur la fenetre normale 320 x 200 (pixel 40 de l'image = x 48 de l'ecran avec bordures,
  mesure : capture identique au pixel pres au rendu simule) : images de l'Amiga a l'identique (sauf leur
  ligne 0 : celle de la synchronisation) ; tableau reduit a 320 x 240, coupe a 199 lignes.
- **Son pendant l'affichage** : la routine d'affichage occupe le 68000 sur ~210 lignes. Le son
  (`son_vbl`) tourne a la fin de l'affichage (fin du Timer A), interruptible et jamais deux fois a la
  fois ; le Timer A est lance en toute premiere instruction de la VBL. La musique de l'intro est plus lourde
  que celle de la plaine : le son n'avait pas fini a temps sur 7 a 14 % des trames des images (tick du
  lecteur perdu : tempo irregulier) ; desormais le tick manque est rattrape a l'appel suivant (20 trames en
  retard sur toute l'intro, aucun tick perdu ; mesure `BEASTI.PRG`). **6258 Hz** : 12517 Hz (aigus) ne tient
  pas (68000 sature : la boucle principale ne tournait plus qu'une VBL sur deux). Musique de l'intro
  pre-calculee (rendu hors ligne, 12517 Hz, joue par le DMA seul : ~1 Mo mono pour ~81 s, 2 Mo en stereo ;
  place en memoire pendant l'intro) : ecartee par le proprietaire (1 Mo de disque de trop ; la musique lui
  convient une fois le retard du son corrige). (Premier essai, son dans la VBL et
  Timer A lance apres la recopie des pointeurs : bordure haute ratee une image sur 5, presque toutes avec
  le son ; mesure image par image.)
- **Fondus** : 16 paliers comme l'original (composante - k). Pendant l'affichage il ne reste au 68000 que
  ~35 lignes par trame : les palettes des 14 paliers intermediaires sont calculees au chargement (table de
  4096 couleurs par palier, `pcs_table`/`pcs_fondu`, ~30 cycles par couleur ; en C : ~20 s, en assembleur :
  ~4 s), 1,3 Mo liberes apres l'intro.
- Clavier et joystick pendant l'affichage : interruption de l'ACIA coupee (elle retarderait le Timer A),
  octets lus par scrutation (`pcs_entree`).
- Pendant l'affichage : pas d'interruption du TOS (Timer C coupe) : ne rien charger.

## Ecran de titre : bandeau et palette
- Le bandeau du jeu (lignes 0-21, mode de ligne H) a une hauteur variable (`bandeau_h`) : 86 lignes au titre, un
  tampon commun aux 3 tampons d'image (`titre_bande`). Sous le bandeau, `titre_ciel` : lignes en mode B jusqu'a
  174 (pas de premier plan).
- Palette du bandeau (lignes 0-96) : places 0-7 du ciel (noir, bleu 678, gris 777-ccc) ; la place 8 (778, quasi
  777) fusionnee avec 777 sur les lignes du gros dirigeable seulement (20-46 ; vers l'horizon, 778 est le bleu du
  ciel : fusionnee partout, le bas du ciel devenait gris ; choisie ligne par ligne selon la couleur dominante, elle
  changeait sur des lignes consecutives : entrees de la liste trop proches, bas de l'image decale d'une VBL de temps
  en temps) ; places 8-10 : les bleus du gros dirigeable (345, 456, 567) ; 11-15 : les
  couleurs 3-7 du logo (couleurs de la copperlist `$27a58`, fixes sur ses lignes). Les couleurs 1 (aaa) et 2 (le
  degrade de la copperlist) du logo, 24 et 36 pixels sur ~8900, prennent le gris aaa du ciel et la plus proche des
  autres : le logo n'a plus de changement de couleur par ligne (avant : jusqu'a une entree de liste toutes les 3 puis
  6 lignes, couteuse). Sous le bandeau, les places 9-11 : les 3 couleurs du grand arbre (palette des lignes 0-174
  sauvee et remise : `pal_origine`, `pal_jeu`). Logo reduit a 70 % (224 x 84). Lune et dirigeable : couleurs les plus
  proches parmi les places 1-10 (sans le bleu du ciel : ils y disparaissaient).
- Objets du titre (`titre_dessiner`) : le grand arbre et le menu par le systeme d'objets (`objet_e` : image hors
  d'OBJETS.BIN, effacee et redessinee a chaque image dans les copies du fond).
- **Gros dirigeable fixe** (`TITRE_GROS_X`, defaut 0 : a gauche, lignes 20-46 ; -1 : sans) : dessine une fois dans
  le bandeau comme la lune, sans cout par image, dans ses bleus d'origine (places 8-10).
- **Dirigeables mobiles : pas pour l'instant.** Ils sont dans le bandeau fixe (lignes 20-68) et derriere les nuages : les
  redessiner a chaque pas (copie propre du ciel, dirigeable sur le bleu seulement, logo par-dessus) coutait 270 000
  cycles (petit) et 630 000 (gros) en C ; en assembleur, ~40 000 estimes pour le gros, qui avance d'un pixel toutes
  les 1,5 image, pour une marge de moins de 20 000 cycles par image (`TITRE_CHARGE`). Pas de temps libre a
  l'attente de la VBL : une image du titre demande toujours plus d'une VBL. Pistes : un pas toutes les 4 images
  (saccade), ou assembleur et un pas toutes les 2 images.
- **Essai abandonne : ciel qui defile sous le logo** (logo en objet redessine sur le ciel en mode B, seulement la
  ou la bande de nuages a bouge) : les bandes bougent presque a chaque image (et le triple tampon compare a 3 images
  plus tot) ; effacer + redessiner le logo coute plus d'une VBL (limite par la memoire : ~32 acces par groupe de
  16 px) : 0 % des images a l'heure avec le logo a 70 %, 31 % a 55 % sans arbres. Choix du proprietaire : ciel fige.
- **25 img/s tenues a 100 %** (`BEASTT2.PRG`, 2000 ticks, `scripts/bench.sh BEASTT2.PRG 5000` : 998 images sur
  998 a 2 VBL ; profil : `BEASTTP`). Etapes : arbre 128 x 105 : 86 % a l'heure (images en retard = son passage,
  clignotement signale par le proprietaire) ; arbre a 80 % : 94 % ; plus de composition du ruban au titre (aucune
  ligne en mode A ; recompose en entier au debut de la partie : `fenetre_prec`) : 97,4 % ; plus de modes ni de
  retouches des lignes quand la fenetre avance (une image sur 4) : 98,8 % ; entrees du bandeau fixe plus
  retouchees a chaque image ; couleurs du logo changees au plus toutes les 6 lignes (`TITRE_ECART`, chaque entree
  de la liste attend le debut de sa ligne) et arbre a 70 % : 100 %. Le menu : deux objets a la largeur des textes.
- **Rebouclage sans saut** : la camera du titre recule avant la zone 4 (sinon, montagnes qui sautaient a une autre
  position toutes les ~60 s, signale par le proprietaire) d'un multiple de la periode du decor visible sous le
  bandeau (`titre_periode` : decalage d'une bande (base num + P) / den mod 320, periode 320 den / pgcd(num,
  320 den) ; mur : 320 ; ppcm : 640 en base). D'ou le bandeau sur tout le ciel : la bande de nuages des lignes
  86-96 (vitesses 1/4, 1/5) portait la periode a 6400, plus que le parcours disponible (~3100).
- Changement de mode (titre / partie) : modes des lignes refaits meme si la fenetre n'a pas bouge
  (`plans_deja`) : sinon, apres une mort pres du depart, quelques images du titre gardaient la disposition du
  jeu (flash signale par le proprietaire). Apres le crane, la palette reste noire (`liste_pal0`) jusqu'a la
  premiere image du titre.
- Palette de la ligne 0 : une copie par mode (`pal0_jeu`, `pal0_titre`) : sinon une image prete de
  l'autre mode s'affichait une fois avec les mauvaises couleurs au changement.

## Ecran de chargement (avant la partie)
- Original (`loc_2a74e`-`$2aa16`, beast-falcon `docs/analysis.md`) : image du marais 224 x 117 en 32 couleurs,
  et sous elle le texte ("As the mist clears...") en **haute resolution** (lignes 175-190, 1 plan, couleur `$754`), qui
  recule de 2 px par VBL ; l'original charge la plaine pendant ce temps (sur le STE elle est deja en memoire : ecran de
  titre).
- STE : image en basse resolution (x 48, y 20 : centree) ; le texte en **moyenne resolution** (640 px) : la liste
  d'affichage (deux entrees generees comme celles de la plaine) ecrit `$ff8260` = 1 et la couleur 1 du texte a la ligne
  175, `$ff8260` = 0 a la ligne 192 ; la VBL remet la palette de l'image. Sous Hatari, la resolution ecrite par une
  entree (dans la bordure droite de la ligne y - 1) vaut deja pour la ligne y - 1 : avec le retour a la ligne 191, la
  derniere ligne du texte (190) etait en basse resolution (queues des f, g, y en traits decales ; vu par le
  proprietaire). Les lignes 174 et 191 sont vides : le resultat est le meme quelle que soit la ligne qui change. La memoire video a 160 octets par ligne dans
  les deux resolutions ; en moyenne resolution, 2 plans entrelaces : le texte dans le plan 0. Verifie sous Hatari
  (cycle pres) du premier coup ; a confirmer sur vrai STE (`docs/tests-materiel.md`).
- Texte : bande precalculee (`make_ecrans.py chargement`, meme calcul que beast-falcon), 16 lignes de 1 bit par pixel ;
  a la VBL t, les bits 2t + 2 a 2t + 577 recopies par le 68000 aux pixels 32-607 (36 mots par ligne, decalage par un
  `lsr.l` sur deux mots) juste apres la VBL : fini bien avant la ligne 175, un seul ecran suffit.
- Couleurs : l'image en a 20 (jusqu'a 19 sur une meme ligne, autour de la creature : une palette par ligne ne suffisait
  pas). 4 fusions (calcul glouton : pixels x distance au carre, en gardant deux rouges pour l'oeil) : f00 -> a00 (1
  pixel), 700 -> 500 (8), 321 -> 311 (135), b88 -> a77 (66).
- Memoire : fichier `CHMARAIS.BIN` (20 Ko : palette, couleur du texte, largeur de la bande, derniere VBL, image, bande)
  lu a chaque fois dans les copies du fond (`fond0b_bloc`, comme le crane), recopiees ensuite : rien de plus en
  permanence. Les autres ecrans de chargement (puits, arbre, chateau : `CHARG_ECRANS` de `make_ecrans.py`) viendront
  avec leurs niveaux.

## Entree du puits (provisoire)
- Original (`sub_2dccc`, `loc_28b5a`, beast-falcon `docs/analysis.md` "Entrances" et "The well") : haut devant le
  puits du depart (bases `$68e`-`$6a3`) : au lieu du saut, le heros se tourne (image 3/4) pendant 5 ticks, puis de face ;
  une derniere image, puis fondu de la musique et ecran de chargement du puits ("Peering over the edge...", fichier
  `$38650`).
- STE (`entree_test`, `entree_logique`, `retour_plaine` dans `src/jeu.inl` ; `puits_provisoire` dans `src/ecrans.inl`) :
  meme entree ; le souterrain n'etant pas porte, l'ecran de l'entree est suivi directement de celui de la sortie sans la
  cle ("Perhaps a key would have helped ?", `loc_1ebc6`), puis retour a la plaine devant le puits (base `$69e`, regard a
  droite, energie gardee, sans ennemis ni message, musique 2 ; palette grise du puits par la position). Echap sur l'un
  des ecrans : ecran de titre. Fichiers `CHPUITE.BIN`, `CHPUITC.BIN` (image du puits : 16 couleurs, aucune fusion).
- Sans les ecrans (`PLAINE*.PRG`) : le heros se tourne puis reste dans la plaine.
- Arbre-maison (`$147`-`$14e`) et porte du chateau (`$1bb9`-`$1bc6`) : pas encore, on y saute.

## Fin de partie
Crane : 21 couleurs ramenees a 16 (`make_ecrans.py`, sans tramage, l'oeil rouge garde), affiche par la
liste d'affichage (liste sans entree ; palette par `liste_pal0` : le pointeur de palette de l'en-tete
n'etait pas pris, a revoir). **Crane et musique de fin lus a la mort**, dans les trois copies du fond
(`fond0b`, desormais d'un seul bloc de 192 Ko, inutilisees pendant cet ecran, recopiees de `fond0` ensuite) :
ecran noir, lecture (GEMDOS sous AGT), fondu. La banque de fin est neuve a chaque fois (corrigee par
`son_init`) ; la banque de la plaine, deja corrigee, est reprise avec 0 correction (`son.s`).

## Memoire
Plaine seule (`PLAINEMJ`) : 165 Ko libres. Jeu complet (`BEASTMJ`, `scripts/bench.sh BEASTMJ.PRG 1500`) :
**109 Ko libres** (en plus : logo 12 Ko, bandeau du titre 15,5 Ko, palettes 6 Ko, code des ecrans et de
PhotoChrome). Premier essai (crane, musique de fin et ecran du materiel gardes en memoire) : il ne restait
rien (`memoire insuffisante` des que le code grossissait). L'ecran du bureau est rendu au TOS
apres l'intro (ecran du bureau, palette noire jusqu'a la sortie). L'intro (1,9 Mo avec les fondus) est
liberee avant le chargement de la plaine.

## Variantes (`src/var/BEAST*.cpp`)
`BEASTA` (sans intro), `BEASTL` (sans intro, bouton au titre au tick 100 : ecran de chargement), `BEASTPU` (sans intro
ni titre, devant le puits : droite puis haut, entree du puits, ecrans de 150 VBL, retour, et de nouveau), `BEASTM` (sans intro,
bouton au titre au tick 100, chargement de 100 VBL, coup recu au tick 150, mort au 1er coup : titre -> chargement ->
partie -> crane -> titre, en boucle), `BEASTS0` (intro sans son), `BEASTMJ` (memoire
libre, `scripts/bench.sh BEASTMJ.PRG 1500`), `BEASTQ` (Echap simule au titre : retour au bureau). Options :
`-DINTRO=0`, `-DINTRO_AUTO=n`, `-DTITRE_AUTO=n`, `-DMORT_AUTO=n`, `-DECHAP_AUTO=n`, `-DCHARG_AUTO=n` (chargement quitte apres n VBL), `-DMATERIEL_VBL=n`. Mesures du titre : `BEASTT` / `BEASTT2` (1000 / 2000
ticks, `-DTITRE_MESURE` : histogramme des durees d'images), `BEASTTP` (profil par poste), `BEASTT0` (sans le grand
arbre, `-DTITRE_SANS_ARBRE`).
Calibration PhotoChrome : `PCSCAL.PRG`, `PCSCALM.PRG`.
Piege : `scripts/keytest.sh` n'arrive pas a envoyer Echap (code 1 : sans effet, meme dans la plaine) ; si
VBL_A et VBL_B sont trop proches, Hatari (accelere) finit avant l'envoi de la touche et le script reste
bloque sur la FIFO : ecarter les captures (ex. 900 et 3500). Captures de l'intro avec `HATARI_EXTRA="--borders on --crop off"`
(overscan). Incompatibles : `MACHINE=st`, `MEMSIZE=2`, `MONITOR=mono`.
