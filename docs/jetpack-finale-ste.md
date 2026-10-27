# Le jetpack (zones 8-9), la plaine finale (zone 10) et la fin du jeu, sur STE

Reference : beast-falcon `src/jetpack.i`, `src/final.i` ; analyse : beast-falcon `docs/analysis.md`
("Jetpack level: analysis", "Zone 10: the final plain"). Comme l'original : le jetpack tourne dans le moteur du
chateau (donc des souterrains), la zone 10 dans celui de la plaine.

## Jetpack (zones 8-9) : `src/jetpack.inl`, `JETPACK.BIN`
- **Entree** : le heros touche le jetpack (zone 7, rangee `$3e`, base `$22d9`) : son `$30e`, fondu de la musique et
  des couleurs du chateau vers le noir ; le module des souterrains sort (`SO_SORTIE_JETPACK`), la plaine
  (`niveau_souterrain`) le relance aussitot avec `SO_ENTREE_JETPACK` : `JETPACK.BIN` a la place de `CHATEAU.BIN`
  (sans ecran de chargement, comme l'original), fondu vers les couleurs de la zone 8, morceau 1 (banque `SONJET`).
- **Donnees** (`make_souter.py --chateau` : `CHATEAU.BIN` et `JETPACK.BIN`) : tuiles du chateau, carte du jetpack
  (672 colonnes, completee a 59 rangees ; largeur lue dans la taille du bloc CARTE : `so_cols`), fond de la zone 8 dans
  des places provisoires du chateau (`JET_FOND_PLACES` : gris neutres, a revoir), creatures et systeme B des zones 8-9
  (scripts du boss : `CH_EB_BOSS_A/B`), images du vol (`CH_VOL`, banque armee, jamais retournees).
- **Vol** : x fixe, gauche/droite = la marche, haut/bas : y -/+ 2 par tick ; pas de saut, d'echelle ni de chute ; tirs
  de l'arme du chateau. Coup recu en zones 8-9 : son `$180`/`$181`.
- **Zone 9** (base `$3329`) : mur et porte poses dans la carte, le boss (12 objets du systeme B, 10 coups ; tirs testes
  sur les emplacements 0-8 seulement), sa mort (eclats, carte videe), puis la porte : avec la cle de l'arbre-maison,
  "THE DOOR OPENS" et la sortie (`SO_SORTIE_FIN`) ; sans, "THE DOOR IS LOCKED".
- **Traces identiques a beast-falcon** : `SOUTERJE` (script 35 = 23 de beast-falcon : vol a droite en tirant, 265
  ticks), `SOUTERJF` (36 = 24 : boss de la zone 9 abattu au meme tick, 903, porte, sortie).
- Variantes : `SOUTERJA`-`JD` (departs au joystick), `SOUTERJE`/`JF`/`JG` (traces), `BEASTJM` (jeu complet : porte du
  chateau, module `SOUTMODJ` : zone 7, contact, JETPACK.BIN, vol).

## Plaine finale (zone 10) : `src/finale.inl`, `OBJFIN.BIN`, palette `PALPF`
- **Entree** : apres la porte de la zone 9 (`SO_SORTIE_FIN`) : ecran de chargement "The castle door slams shut behind
  you..." (`CHJETS.BIN`), puis la plaine relue avec `OBJFIN.BIN` a la place de `OBJETS.BIN` et la palette `PALPF`
  (`finale = true`, `plaine_charger`), base `$64`, morceau 2. Le tas a marque est le meme que pour les souterrains :
  la zone 10 prend 320 Ko de moins que la zone 0 (`OBJFIN.BIN` : 451 Ko contre 775).
- **Carte** : celle de la plaine, decalee de 461 colonnes + 20 px (`PF_CARTE_DEC`) : `composer` prend la camera du
  premier plan (ruban, registres, liste d'affichage), les objets gardent celle du jeu ; ces colonnes sont deja dans
  les tuiles de la zone 4 (comme l'original). Fond et mur a la base de la zone 0 qui correspond (`PF_FOND_DEC`) ; mur
  partout (pas de forets : `mur_toujours`). Verifie sur les etats pf1 et pf8 de beast-falcon (montagnes, la bete).
- **Couleurs** (`make_plaine.py palettes_pf`, bloc `PALPF` de `PLAINM8.BIN`) : chaque couleur du fond de la zone 0 a
  sa couleur de la zone 10 (etat pf1) ; une place est convertie sur toute la suite de lignes ou sa couleur ne change
  pas (convertie seulement sur les lignes qui s'en servent, elle alternait : 60 lignes de changements au lieu de 15,
  la liste d'affichage decrochait une image sur deux). Premier plan : palettes de la zone 10 par passages, seulement
  sans objet du systeme B actif (`passages_pp`). Heros : en zone 0 ses tons clairs sont ceux du fond des montagnes
  (a98, 766), rouge sombre en zone 10 : ses places 5-6 y prennent 999 et 656 (`PF_HEROS_PLACES` ; avant : heros bleu).
  Ligne 175 (mur) : couleurs 9-15 toujours ecrites (en zone 10, une couleur du mur egalait celle du depart du premier
  plan : la barriere prenait la couleur du premier plan en cours).
- **Objets** (`make_objets.py --finale` : `OBJFIN.BIN`, `build/data/finale.h`) : memes rangs que `OBJETS.BIN` pour le
  heros, l'energie, les messages (verifies a la compilation : `static_assert`), images dans la palette de la zone 10 ;
  systeme A (4 groupes de pierres tombales), systeme B (dragons verts, poisson volant, pics, l'oeuf tenu par la griffe),
  creatures (30 fiches) de la zone 10 ; flash du heros dans ses couleurs (`FIN_FLASH_Z`).
- **Logique** (`finale.inl`, branchements dans `jeu.inl` sur `zone == 10`) : butees `$4c` et `$cdc` ; ni entrees, ni
  pieges, ni fosse, ni pic ; musique 4 a la base `$c27`, 3 a `$bc4` ; bruit `$387` de l'oeuf (etapes 1, 19, 37, 55,
  73 de son script, a partir de la base `$c61`) ; squelettes : le moteur des guerriers de l'arbre, mis en commun
  (`src/guerriers.inl`, inclus par `arbre.inl` et `jeu.inl`), tables `$3249a`/`$32572`, dessines 24 lignes plus bas
  que sous terre, memes coups, ils bloquent la marche ; contact du systeme B seulement au-dela de la base `$620`
  (meme regle que la zone 0 dans l'original).
- **Boss** : a partir de la base `$cd9`, coup de poing debout vers la droite (apres creature et squelettes, a la place
  des systemes B et A) : son `$385`, eclair, premier plan `$3b0ec` (`FIN_PP_FLASH`) ; au 40e : systemes A et B vides,
  premier plan efface (colonnes de la carte videes, rubans refaits : `effacer_premier_plan`), explosion de 6 eclats
  (`pf_eclats`, l'explosion du gobelin generalisee : `expl_table`, `expl_n`) pendant laquelle le jeu est arrete, 4
  ticks heros debout, puis `fin_partie = 2`.
- **Fin du jeu** (`ecran_felicitations`, `ecrans.inl`) : fondu de la musique, "Congratulations" (`FELIC.BIN`,
  `make_ecrans.py felic` : fichier `$386a8`, couleurs 0-7, palette `$3769a`), fondus comme l'ecran de fin de partie ;
  l'original s'arrete la : ici bouton (relache puis appuye) ou Echap, puis l'ecran de titre.
- **Sortie de la zone 10** (mort, boss abattu, Echap) : `finale_quitter` (appele par `titre_entrer`) relit la plaine
  avec les donnees de la zone 0 (ecran noir pendant la lecture). Les traces d'effacement des objets sont remises a zero
  par `plaine_activer` (adresses de l'ancien tas : avec un autre fichier d'objets, elles ecrivaient au hasard ; vu :
  une ligne parasite sur l'ecran de titre).
- Variantes : `BEASTPF` (depart en zone 10, joystick, `-DDEPART_FINALE`), `BEASTPB` (devant le boss, base `$cc0`),
  `BEASTPT` (toute la zone en combat jusqu'au boss, "Congratulations" 200 VBL : `FIN_AUTO`, titre), `BEASTPS` (base
  `$bf0` : musique 4), `BEASTPX` (mesure), `BEASTFM` (jeu complet : porte du chateau, module `SOUTMODF` : jetpack, boss
  de la zone 9, porte ; chargement ; zone 10). Tests : `-DPF_BASE=n`, `-DPF_COUPS=n`, `-DFIN_AUTO=n`.

## Ecarts et a faire
- Pas encore compare tick par tick a beast-falcon (ses traces de la zone 10 ne sont pas encore extraites) : verifie
  par captures (series `scripts/serie.sh` de BEASTPT : pierres, squelettes, mur de rochers, dragons, poisson, pics,
  oeuf, la bete, explosion, ecran de fin).
- Le fond du jetpack (zone 8) dans des couleurs provisoires.
- Morceaux 3 et 4 de la zone 10 : la musique joue (enregistrement de BEASTPS), a ecouter.
