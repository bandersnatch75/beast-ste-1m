# Ecarts d'utilisation avec beast-falcon (a aligner)

Ce que le joueur voit ou fait differemment entre `BEASTSTE.PRG` du STE et celui du Falcon (ecrans, touches,
commandes). Le but est d'aligner les deux versions plus tard. **A tenir a jour** a chaque ecart nouveau.
Colonne "Decision" : **STE -> Falcon** = le comportement du STE est retenu, a porter sur le Falcon ;
**Falcon -> STE** = a porter sur le STE ; **propre** = ecart voulu (machine), a garder.

| Sujet | STE | Falcon | Decision |
|---|---|---|---|
| Ecran du materiel au lancement | machine, TOS, ecran, memoire, Blitter ; machine incompatible : "SORRY, THIS GAME NEEDS:" + ce qui manque, une touche, retour au bureau (`ecran_materiel`, `src/ecrans.inl`) | **aligne (V0.3.2)** : texte du TOS (machine, CPU, TOS, moniteur, ST-RAM, memoire rapide, DSP, version complete / 4 Mo), refus : ni Falcon ni TT, monochrome, < 4 Mo (`src/materiel.i`) | fait (2026-10-16) |
| Echap sur l'ecran de chargement | retour a l'ecran de titre (comme Echap en jeu) | **aligne (V0.3.2)** : partie abandonnee, ecran de titre (`chargement.i`, `fin_partie` = 3) | fait (2026-10-16) |
| Menu de l'ecran de titre | un selecteur : DIFFICULTY (gauche/droite, ou 1-3) | deux : GRAPHIC MODE (1-3) et DIFFICULTY (4-6), haut/bas pour choisir le selecteur | propre (pas de mode graphique sur STE) ; touches de la difficulte differentes (1-3 / 4-6) |
| Joypad (STE/Jaguar, port A) | lu (2026-10-17, `src/joypad.h`) : A = feu, B = saut, C = saut + coup de pied ; touches 1-3 au titre | A = feu, B = saut, C = saut + coup de pied ; chiffres du joypad au titre | **Aligne** (porte du Falcon) |
| Touche M en jeu | retiree (V0.3.3) : mur toujours cache dans les forets | sans effet ; mur cache en foret en mode Performance seulement (V0.3.2, memes forets que le STE) | aligne (V0.3.3, choix du proprietaire) |
| Intro : touches | bouton/Espace/Entree : passe au tableau ; Echap : passe l'intro | bouton/Espace : abrege l'ecran en cours ; Echap : passe l'intro | a verifier en detail et aligner (Entree) |
| Ecran de titre : contenu | plaine sans premier plan, grand arbre, lune et gros dirigeable fixes, ciel fige | attract mode complet (ciel qui defile, dirigeables mobiles) | propre (budget du STE) |
| Entree du puits | provisoire : ecrans de chargement de l'entree et de la sortie, retour devant le puits | le puits (descente, souterrain, porte du bas) | Falcon -> STE quand les souterrains seront portes |
| Entrees de l'arbre-maison et du chateau | on y saute | on y entre | Falcon -> STE (niveaux a porter) |
| Griffon de l'arbre (rangee `$26`, base `$6a4`) | bloque la marche a gauche, comme l'original (`$2ee64`) ; base `$1c2f` rangee 0 aussi (`$2ee78`) | **aligne (V0.3.2)** (`arbre_marche`) | fait (2026-10-16) |
| Musique de la rangee `$26` de l'arbre (griffon) | apres le bris de la boule, plus de changement de morceau aux bases `$712` / `$7b4` (`$382e8`) ; bruitage `$301` seulement si `$37eac` = 0 | **aligne (V0.3.2)** (`arbre_points`) | fait (2026-10-16) |
| Couleurs aux points de passage des zones 2-3 | six changements avances de 32 px dans le sens de la marche (`point_t.av`, `arbre.inl`) : l'ecran de 320 px montrait des echelles dans les couleurs d'avant | aux bases de l'original (ecran de 288 px : rien a corriger) | propre (largeur du STE) |
| Numero de version | V0.4 (ecran de titre, ecran du materiel, readme) | V0.4 (ecran de titre, ecran du materiel, readme) | **meme numero** depuis la 0.3.2 (choix du proprietaire, 2026-10-16) |

Comportements deja identiques (pour memoire) : Echap en jeu = abandon et ecran de titre ; Echap sur l'ecran de titre
(relachee depuis l'arrivee) = bureau ; ecran de fin (crane) : bouton/Espace relache d'abord, Echap, ou fin de la
musique ; difficulte Normal / Easy / Story (+0 / +10 / +30 d'energie) ; touche D de test (coup recu) retiree des deux (V0.3.3).

## Porte sur les deux (2026-10-16)
- **Tonneau de la zone 2** (signale par le proprietaire sur le Falcon : salle vide a droite du levier) : le systeme A
  de l'original a une table pour la zone 2 (`sub_2bee6` : `$382e0` = 2 -> `$39282`, base `$1f9b`, rangee 0) : un
  tonneau gris qui bloque la marche et cache une fiole d'energie (+4). Absent des deux portages ; ajoute (donnees :
  `ENNEMIS_A_SOUT` de beast-falcon make_assets.py, partage par make_souter.py ; code du systeme A du chateau
  generalise ; camera de l'original `$382d4` au lieu de 2 x base sous terre). Tests : beast-falcon
  `-DARBRE_SCRIPT=26` ; STE `SOUTERTO` (script 39), `SOUTERTA` (`-DTRACE_EA` : emplacement 0 du systeme A dans la
  trace), `SOUTERTJ` (joystick).

- **Musique de la zone 0** (signale par le proprietaire, etat sauvegarde de l'original) : morceau 4 (l'air rapide) a
  l'apparition du gobelin (base `$727`) ou a `$1342`, morceau 3 en repassant `$6af` vers la gauche (`loc_36e0e` :
  `jmp $500`) ; manquait aux deux portages. Porte (`zones_logique` : `pf_musique` / `morceau`).
- **Jingle de mort et morceau 2 apres l'hydre et le boss de la zone 9** (signale par le proprietaire ; inventaire de
  tous les changements de musique de l'original, beast-falcon docs/analyse-chargement.md) : morceau 0 de la banque en
  cours dans l'ecran de jeu a la fin de l'animation de mort, 175 VBL (`ecran_fin`, `FIN_JINGLE` ; souterrains : avant
  la sortie du module, souter.cpp) ; morceau 2 a la fin de l'explosion (`hydre_fin`, `jet_boss_fin`). Manquaient aux
  deux portages.
- **Creatures qui ne blessaient pas** (signale par le proprietaire sur le Falcon : gargouille, guepe, flamme du
  souterrain du puits) : dans l'original, la priorite d'une creature (devant / derriere le premier plan, `$37b46`) est
  recalculee a chaque tick (`$35522`) : devant tant que son x est entre les bornes `$1a`-`$1c` de sa fiche, sinon la
  valeur `$1e` ; le contact est ignore quand elle est derriere. Les deux portages gardaient la valeur de l'apparition
  (derriere : jamais de contact, toujours derriere le decor). Concerne l'arbre, les zones 2-3 et le chateau (zones 5,
  6, 8). Porte (beast-falcon `monstre_prio` ; STE `m_prio`, fiches de 24 octets). Test : `SOUTERPZ` (zone 2, rangee
  `$14`, a droite).

## Non porte, ni sur Falcon ni sur STE (releve le 2026-10-15)
- **Piege de sprites `sub_2c59a`** (bloc par tick, avant les gouttes `sub_2a0c8`) : table `$2c572` (base min, base
  max, rangee ; puis couleurs et donnees) : arbre, rangee `$16`, bases `$660`-`$6d0` ; souterrain du puits, rangee
  `$c`, bases `$1dc4`-`$1f24`. Il pose un sprite (x `$37b16` selon `$38308`+7, y `$3c`, `$37d30` / `$37d32` = 1),
  derriere le premier plan (`$37b46` = `$23`), et joue le bruitage `$310`. A analyser (quel objet ?) et a porter.
- **Bombe du dragon (zone 4 de la plaine)** : le proprietaire a remarque l'absence de son a l'explosion. Aucun
  bruitage dans le systeme B de l'original (`sub_29544`, ni dans les VBL) : a verifier dans l'original (FS-UAE).

## Chateau (2026-10-15)
- Points de couleurs deplaces de 32 px (13 sur 19) a cause de la largeur de l'ecran STE (`docs/chateau-ste.md`) : propre
  au STE. Les six points avances de l'arbre ont le meme defaut dans l'autre sens (`tools-py/marges_arbre.py`).
- Test de beast-falcon `-DARBRE_SCRIPT=20` (hydre) : partir avant la base `$217f` (rangee `$3e`, `-DCHATEAU_X=1888`),
  sinon le groupe des tetes de l'hydre (systeme B de la zone 7) ne se declenche pas.

## Jetpack, zone 10, fin du jeu (2026-10-15)
- Apres "Congratulations" : l'ecran de titre, sur les deux (verifie le 2026-10-16 : beast-falcon y revenait deja dans le
  jeu complet ; seules ses variantes de test sans intro repartent en partie).
- Puits : vu 16 px plus a droite (`PUITS_DEC`), la colonne 80 hors de l'ecran, au lieu de marges noires (choix du
  proprietaire, 2026-10-16) ; propre au STE (ecran de 320 px).
- Heros de la zone 10 : couleurs propres (places 5-6 en 999 et 656, `PF_HEROS_PLACES`) ; le Falcon a ses propres index
  (`pfheros8`), le STE partage les 16 couleurs avec le fond.
- Le fond du jetpack (zone 8) dans des couleurs provisoires.
