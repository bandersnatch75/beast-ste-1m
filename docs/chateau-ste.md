# Le chateau sur STE (zones 5-7)

Reference : beast-falcon `src/chateau.i` (moteur des souterrains, `a_chateau`, comme l'original : meme copperlist,
meme format de carte), `docs/analysis.md` ("The castle"). Apres : le jetpack (zones 8-9, `jetpack.i`), puis
la plaine finale (zone 10, `finale.i`).

## Plan
1. Donnees et rendu (fait) : `CHATEAU.BIN` (`make_souter.py --chateau`), memes blocs dans le meme ordre que
   SOUTER (ceux du 2e jeu de tuiles vides : le moteur les saute) ; rendu du decor exact (`SOUTERN1`-`N3` contre
   `make_souter.py --ref-chateau CAMERA Y0 png`, seule la zone du heros differe : il n'est pas dans la reference).
2. Logique de base (fait, 2026-10-15) : `src/chateau.inl` (inclus par arbre.inl, `a_chateau`) : arrivee, zones 5-7
   (passages), murs, haut sans effet, porte de sortie, couleurs (points de passage avec la torche, obscurite sans),
   chute sans degats en zone 6 ; entree depuis la plaine (porte de la zone 4, bases $1bb9-$1bc6, son $389) et
   ecrans de chargement (`CHCHATE`, sortie `CHCHATT` avec la torche, `CHCHATS` sans) ; musique (banque `SONCHAT` de
   beast-falcon, morceaux 1-3 ; zone 7, rangee $3e : 3 a la base $21dc, 2 a $2174). Au retour dans la plaine : torche
   gardee (`retour_plaine`), morceau 2, sens du regard du chateau. Traces identiques a beast-falcon (position,
   images, sens ; bandes) sur ses scripts 18 (`SOUTERCT` : droite, gauche, porte, sans la torche) et 40 de la copie
   (`SOUTERCU` = script 30 : a gauche avec la torche, zone 6, points de couleurs), sauf l'energie (ennemis : etape 3)
   et la creature de l'arrivee (panneau "OUT"). Pas encore : colonne -1 de chaque zone au bord gauche (l'original y
   lit la fin du fichier d'ennemis de la zone).
3. Ennemis (fait, 2026-10-15) : CHATEAU.BIN a ses propres blocs CREA et ENB (`make_souter.py` : `creatures_bloc(...,
   chateau=True)`, `enb_bloc_chateau` ; constantes `build/data/chateau.h`) : creatures des zones 5-7 (63 fiches, sans
   bases d'arret ; l'arme), dont le panneau "OUT" lance a l'arrivee ; sans la torche, creatures noires (pas dessinees)
   sauf le panneau ; systeme B des zones 5-7 (le meme moteur que l'arbre) ; systeme A (`chateau.inl` : jarres, bonus,
   l'obstacle de la zone 6 qui libere l'arme ; remis a zero a chaque changement de zone, comme beast-falcon) ; arme
   (heros arme `CH_HEROS_A`, fichier $386d0 ; tirs `CH_TIR` : touchent creature, systeme B sauf en zone 7, systeme A,
   hydre) ; objet de la zone 6 (pris, puis utilise accroupi a droite aux bases $20dc-$20e8 : ouvre le passage $20f4) ;
   hydre (16 tirs : tuiles effacees de la carte, rubans recomposes : `zone_tuiles`, explosion comme le gardien,
   passage $226e ouvert) ; icones du bandeau : torche, ou l'objet de la zone 6 (a la place de la 2e cle). Traces
   identiques a beast-falcon : `SOUTERCT` (18), `SOUTERCU` (40 de la copie), `SOUTERCR` (19 : obstacle de l'arme),
   `SOUTERCY` (20 : hydre, jusqu'au jetpack : zone 8 pas encore). Index des creatures et du systeme B : zones 1-7,
   reconstruits a chaque entree (les donnees changent dans le jeu complet).
4. Musique du chateau.

## Donnees
Carte `$38680` (91 x 59, comme l'arbre), 256 tuiles `$38688` (300 octets, trous de 6 px au plus remplis comme
`SOUTERR6.BIN`), fond `$38678` (320x184 x 3 plans), jeux de couleurs du premier plan : `CHATEAU_PALETTES` de
beast-falcon (etat welcome, bloc APAL, rangs `CH_*` de chateau.i). CHATEAU.BIN : 2,16 Mo (souterrains 2,83 Mo : un
seul jeu de tuiles). Images (bloc IMG) : memes rangs que SOUTER, converties dans les places du chateau
(`chateau_blocs` : profil `CH_PLACES`).

## Couleurs (choix du proprietaire, 2026-10-15 : option B de `tools-py/apercu_chateau.py`)
Places 1-7 : le premier plan (jeux de 7 couleurs par bande, comme l'arbre). Places 8-15 partagees par le fond et le
heros : 8 creature (dynamique) ; 9-11 gris neutres 444 333 222 (les bruns du fond 443 332 221 et les gris du heros
545 434 323) ; 12 767, 13 a00, 15 348 (heros) ; 14 abd (couleur claire de l'arme, reflets ddd du heros). Fond :
021 (1 800 pixels) et 232 -> 222, 610 -> a00, 555 -> 444. Sans la place claire, l'arme disparaissait.

## Obscurite sans la torche (choix du proprietaire, 2026-10-15)
L'original assombrit le fond en 5 paliers autour de la porte (zone 5, rangee $30, bases $1fe7-$2019), puis tout
reste noir sauf le heros. Ici le fond partage ses places avec le heros : paliers 1-2 : premier plan et couleurs
propres au fond assombris comme l'original, places partagees inchangees ; a partir du palier 3 : fond dessine en noir
(une version noire, ~60 Ko), le heros garde ses couleurs.

## Ecarts et limites
- **Points de couleurs deplaces de 32 px** (13 points sur 19, du cote de la tuile en cause, dans les deux sens de
  marche ; signale par le proprietaire : echelle rouge au bord gauche en zone 7) : le STE montre 16 px de plus de
  chaque cote que l'original ; une tuile pres du point entrait dans la marge d'arrivee dans les couleurs d'avant, ou
  restait dans la marge de depart dans celles d'apres. Premier essai (avancer le changement dans le seul sens de la
  marche, comme les six points de l'arbre) : le defaut restait dans l'autre sens. `tools-py/marges_chateau.py` :
  pour chaque point et chaque sens, pixels de tuiles de la marge de la mauvaise couleur, devant (8 pas avant) et
  derriere (8 pas apres), deplacement conseille, et ce qui reste avec le deplacement de `ch_point_t.dec` (rien).
- Sans la torche, une creature "attachee" (16 couleurs, en partie celles du heros) n'est pas dessinee du tout ;
  l'original ne noircit que ses couleurs 29-31 ($2a04c).
- Colonne -1 de chaque zone au bord gauche : pas encore (l'original y lit la fin du fichier d'ennemis de la zone).
- Le jetpack (zone 8, base $22d9 de la zone 7, rangee $3e) : pas encore.
