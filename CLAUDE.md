# Shadow of the Beast -> Atari STE (AGT)

Portage personnel (non distribue) de Shadow of the Beast (Amiga, Psygnosis/Reflections 1989)
vers l'Atari STE, avec AGT (Atari Game Tools, dml), teste sous Hatari sur macOS. Projet frere de
`~/Projets/beast-falcon` (Falcon030, assembleur) : on y reprend la connaissance du jeu (analyse,
donnees, outils Python), pas le moteur. Le proprietaire apprend Claude Code a travers ces
projets : expliquer les choix, en francais.

Pourquoi le STE : machine moins puissante, mais emulee au cycle pres par Hatari (rasters,
defilement materiel, Blitter, son DMA) : les astuces de programmation se verifient par capture,
ce qui etait impossible avec le Videl du Falcon.

## Ce depot : la version STE 1 Mo, sur disquettes
Separe de `~/Projets/beast-ste` (STE 4 Mo, disque dur ; remote `ste4`) le 2026-10-17 : le Falcon et le STE 4 Mo sont
les versions pour disque dur, celle-ci la version disquettes. Programme `BEAST1M.PRG` (`src/var/BEAST1M.cpp`,
`-DPLAINE_1M`, souterrains en module `SOUTER.OVL`) ; etude et choix de la version 1 Mo : `docs/version-1mo.md`.
- `make disquettes` : `build/disquettes/BEAST1M1.ST`-`3.ST` (3 x 800 Ko, programme compresse) ; repartition,
  demande de changement de disquette (`ouvrir`, `disque_attendre`, `src/disque.s`), tests : `docs/disquettes.md`.
  Variantes de test sur disquettes : `BEAST1DQ`, `BEAST1DR`, `BEAST1DJ`, `BEAST1DM`, `BEAST1DP`, `BEAST1DT`.

## Commandes
- `make` : compile `src/beast.cpp` (+ `PROJECT_SRC_LIST`) avec AGT -> `build/src/beast.prg`,
  copie dans `emu/hd/BEASTSTE.PRG` (`emu/hd` = disque C: de Hatari).
- **Jeu complet `BEASTSTE.PRG`** (`src/beast.cpp` = `plaine.cpp` avec `-DECRANS=1`, `src/ecrans.inl`,
  `docs/ecrans-ste.md`) : ecran du materiel (texte du TOS, comme beast-falcon ; processeur et sa frequence : STE 8, Mega STE 16 MHz ; STF, monochrome, < 4 Mo : message et retour au bureau), intro
  en images PhotoChrome (`src/pcs.s`, d'apres le module de dml ; `tools-py/make_pcs.py` sur une table
  mesuree : `PCSCAL.PRG`, `PCSCALM.PRG`), ecran de titre (plaine qui defile, bandeau fixe avec logo et menu
  de la difficulte), ecran de chargement (marais, texte en moyenne resolution : `CHMARAIS.BIN`), partie, crane de fin, retour au titre. Variantes `src/var/BEAST*.cpp` (`BEAST_VAR`) :
  `BEASTA` (sans intro), `BEASTL` (chargement : bouton au titre), `BEASTPU` (entree du puits), `BEASTPM` / `BEASTAM` / `BEASTCM` (puits / porte de l'arbre / porte du chateau : entree, sortie par un module a joystick scripte `src/var/SOUTMODP.cpp` / `SOUTMODA.cpp` / `SOUTMODC.cpp`, retour ; mesures du tas en `$210`, `MEM_TAS`), `BEASTM` (boucle titre/chargement/partie/mort
  automatique ; `-DCHARG_AUTO=n`), `BEASTS0`, `BEASTMJ` (memoire),
  `BEASTQ` (sortie). Captures de l'intro (overscan) : `HATARI_EXTRA="--borders on --crop off"`.
  Donnees : `tools-py/make_intro.py` (`*.PCS`), `tools-py/make_ecrans.py` (police, logo `TITREL.BIN`,
  `CRANE.BIN`), musiques `SONINTRO`/`SONFIN` de beast-falcon. Tests sur vraie machine : `docs/tests-materiel.md`.
- **Souterrains dans le jeu complet** : `src/souter.cpp` compile en module (`src/souter_mod.cpp`, `-DSOUTER_MODULE`,
  interface `src/souter_mod.h`), lie aux seuls programmes BEAST ; memoire : tas a marque (`mem_alloc`, plaine.cpp) :
  la plaine est liberee en entrant (arbre, puits), le souterrain prend sa place, puis la plaine est relue
  (`niveau_souterrain`, `plaine_charger`, `plaine_activer`). C++ compile en `-O2` (`OPT`, Makefile) : le `-Ofast`
  d'AGT triple presque la taille du code et le jeu ne tiendrait plus en 4 Mo.
- **Fichiers compresses, chargement pendant les ecrans** (`docs/fichiers-ste.md`) : jeu 11,8 -> 3,4 Mo. Les gros
  `.BIN` et les `.PCS` de `emu/hd` sont compresses (`tools-c/lzm.c` -> `build/lzm`, lzb en mots ; `tools-py/compacte.py
  plaine|souter|brut` retire d'abord les versions decalees 1-15 du fond) ; `lire_fichier` (`src/fichier.h`) lit les
  deux formats, `lzm_depack` et `fond_versions` (Blitter) dans `src/lzm.s` ; `build/data` garde les fichiers non
  compresses. Les donnees du niveau suivant sont lues pendant l'ecran de chargement : texte par l'interruption VBL
  (`charg_vbl`, `vbl_texte` de liste.s), `charg_debut` / `charg_fin` (ecrans.inl) ; entree d'un souterrain : ecran en
  haut du tas (`tas_limite`, `CHARG_ZONE`), le module appelle `souter_param_t::attente` quand ses donnees sont lues ;
  sortie : `plaine_charger(ecran)` (ecran dans `fond0b_bloc`, alloue d'abord). Mesures : `PLAINELZ`, `SOUTERLZ`,
  `SOUTERLC` (`-DCHRONO_LECTURE`, `scripts/bench.sh`) ; `-DVERIF_LECTURE` : sommes des donnees lues.
- **Chateau** (`docs/chateau-ste.md`, `src/chateau.inl`, `CHATEAU.BIN` : `make_souter.py --chateau`, rendu de
  reference `--ref-chateau CAMERA Y0 png`) : moteur des souterrains, `-DCHATEAU_DEPART` (commence au chateau ;
  `-DCH_LUMIERE=1` : torche prise), `CHATEAU_X`, `CHATEAU_RANG`, `CHATEAU_ZONE`, `CHATEAU_DIR` comme beast-falcon.
  Variantes : `SOUTERCH` (torche, joystick), `SOUTERCO` (sans, obscurite), `SOUTERCT` / `SOUTERCU` (traces des
  scripts 29 / 30), `SOUTERCR` / `SOUTERCY` (traces : obstacle de l'arme, hydre), `SOUTERCJ` / `SOUTERCZ` (memes
  departs au joystick), `SOUTERN1`-`N3` (decor fige contre la reference) ; `-DCH_ARME=1`, `-DCH_HYDRE=1`. Couleurs : `tools-py/apercu_chateau.py`.
- **Jetpack** (zones 8-9, `docs/jetpack-finale-ste.md`, `src/jetpack.inl`, `JETPACK.BIN`) : moteur du chateau ;
  `-DJET_DEPART` (commence en zone 8), `-DJET_BASE=n`, `-DJET_CLE=1`, `-DJET_Y=y` ; `-DJET_MODULE` (module du jeu
  complet : le jetpack quelle que soit l'entree). Variantes : `SOUTERJA`-`JD` (joystick), `SOUTERJE` / `SOUTERJF`
  (traces des scripts 35 / 36 : vol, boss de la zone 9), `BEASTJM` (chateau -> jetpack), `BEASTFM` (jusqu'a la zone 10).
- **Zone 10, plaine finale, et fin du jeu** (`docs/jetpack-finale-ste.md`, `src/finale.inl`, `OBJFIN.BIN` :
  `make_objets.py --finale`, palette `PALPF` de `make_plaine.py`, `FELIC.BIN` : `make_ecrans.py`) : moteur de la plaine,
  carte decalee (`PF_CARTE_DEC`) ; squelettes = guerriers de l'arbre (`src/guerriers.inl`, commun aux deux moteurs) ;
  boss, ecran "Congratulations" (`ecran_felicitations`), puis la plaine de la zone 0 relue (`finale_quitter`).
  `-DDEPART_FINALE` (commence en zone 10), `-DPF_BASE=n`, `-DPF_COUPS=n`, `-DFIN_AUTO=n`. Variantes : `BEASTPF`
  (joystick), `BEASTPB` (devant le boss), `BEASTPT` (toute la zone en combat, fin, titre), `BEASTPS` (musique 4),
  `BEASTPX` (mesure). Apercu des couleurs : `tools-py/apercu_finale.py BASE sortie.png [etat]`.
- **Mesure de tous les niveaux** (2026-10-15, `docs/mesures-niveaux.md`) : histogramme de la duree d'affichage des
  images (son, ennemis, logique compris) : `PLAINEMS` / `PLAINEMP` (plaine en combat, profil), `BEASTPX` (zone 10),
  souterrains `SOUTERL1`, `G1`, `D1`, `E1`, `J1`, `Z5`, `M1`, `X1`, `R1`, `U1`, `SOUTERMP` (puits : `-DPUITS_DEPART` ; au joystick : `SOUTERPB`,
  script 38), `SOUTERMC` (chateau zone 5), `CU`, `CY`, `JE`, `JF` ; profils `SOUTERP1`/`P3`/`P5`/`P7`, `SOUTERQC`,
  `QY`, `QJ`, `QF`, `QP`, `QE` (`-DPROFIL`). Composition sautee quand la camera ne bouge pas (et dans le puits) :
  `-DSANS_SAUT` pour tout recomposer (verification au pixel : images figees `-DFIGE=n`, avec et sans).
- Tonneau de la zone 2 (systeme A des souterrains, `SO_EA_NB`, fiches apres celles du chateau) : `SOUTERTO` (script 39),
  `SOUTERTA` (`-DTRACE_EA`), `SOUTERTJ` (joystick) ; voir `docs/ecarts-falcon.md`.
- **Mega STE** : intro PhotoChrome par une routine a part (`pc6_timera_mste`, src/pcs.s, a 8 MHz) ; le jeu passe le
  Mega STE a 16 MHz avec le cache (`liste_mste`, src/liste.s ; AGT le mettait a 8 MHz) et les entrees de liste attendent
  `LISTE_DELAI_MSTE` tours de plus (`-DMSTE16=0` : 8 MHz) ; tests : `MACHINE=megaste HATARI_EXTRA="--cpuclock 16"`
  (docs/mesures-niveaux.md).
- Version : `V0.4` (`VERSION_STE` de `src/ecrans.inl` : ecran de titre et ecran du materiel ; `readme.txt`), meme
  numero que beast-falcon. `readme.txt` (en anglais) : description, configuration, commandes, credits (AGT).
- `scripts/setup-tools.sh` : reinstalle AGT (`~/Projets/agtools`), le compilateur
  (`tools/cross-mint`) et EmuTOS 256 Ko (`emu/rom/emutos.img`).
- `scripts/run.sh [PROG.PRG]` : Hatari en fenetre ; `JOYPAD=1` : joystick 1 au clavier.
- `scripts/shot.sh [PROG.PRG] [VBL] [out.png]` : capture sans fenetre apres N VBL (`shots/`).
  **Toujours l'utiliser pour verifier un changement visuel**, puis lire le PNG. EmuTOS demarre
  en ~200 VBL ; un programme AGT qui charge des donnees peut demander bien plus (demo parallax :
  ~4000 VBL, emulation au cycle pres).
- `scripts/keytest.sh PROG.PRG CODE [VBL_A] [VBL_B]` : capture A, puis (des que A existe, donc
  synchronise sur le temps emule) appui de la touche (code ST decimal : 57 Espace, 77 droite,
  75 gauche ; `DUREE=s`, vide = tenue), capture B. Temoin : une touche sans effet (30 = A).
- `scripts/bench.sh [PROG.PRG] [VBL]` : lance sans fenetre et affiche les lignes `BENCH` ecrites
  sur la console TOS (Hatari `--conout 2`). `BENCHC.PRG` (`src/benchc.cpp`, `src/compo_bench.s`) :
  cycles par groupe de 16 px des primitives de composition de la plaine.
- Analyse de la plaine (`docs/plaine-ste.md`), avec le Python de beast-falcon
  (`~/Projets/beast-falcon/tools/venv/bin/python`) : `tools-py/couleurs_plaine.py` (couleurs par
  bande), `tools-py/groupes_plaine.py` (groupes vides/melanges/pleins sur la carte ; `PAR_LIGNE=1`,
  `HYBRIDE=1` : variantes), `tools-py/trous_plaine.py` (cout selon le seuil des trous figes).
- Prototype de la plaine (`docs/plaine-ste.md`) : `PLAINE.PRG` (fleches, Echap ; donnees `PLAINM8.BIN`,
  trous remplis ; `PLAINE.BIN` = rendu exact, utilise par les variantes de verification) ;
  donnees : `make_plaine.py sortie seuil remplir Y` -> `PLAINE<seuil>`, `PLAINF<n>` (tout rempli),
  `PLAINV<n>` / `PLAINM<n>` (feuillage seul a partir de la ligne 1 / 97) ; variantes de jeu
  `PLAINER6/8`, `PLAINEV8/12`, `PLAINEM8`, mesures `PLAINEG6/8`, `PLAINEH8/12`, `PLAINEN8` ; variantes dans
  `src/var/` (un `.cpp` qui fixe les `-D` puis inclut `plaine.cpp`, liste `PLAINE_VAR` du
  Makefile) : `PLAINET` (marche a droite), `PLAINEB1/2/3` (mesure : plaine 3136, foret 576, pire
  14720, `scripts/bench.sh`), `PLAINE4`/`PLAINE6` (trous figes de 4 / 6 px :
  `PLAINE4.BIN`, `PLAINE6.BIN`), `PLAINEC1-3` / `PLAINED1-3` (mesures avec ces seuils),
  `PLAINEF1`-`F6` (images figees, a comparer au rendu de reference :
  `make_plaine.py --ref CAMERA ref.png` puis `compare_ref.py capture.png ref.png` ; F1 3136, F2
  576, F3 3210, F4 666, F5 3054 ; F6 = F4 avec PLAINE6.BIN : seuls les trous figes different).
  `PLAINET0`/`PLAINET6` : mesure sur toute la plaine (histogramme des images par duree) ;
  `PLAINEQ0`/`PLAINEQ6` : idem dans la vraie boucle Quality, avec la duree reelle a l'ecran de
  chaque image (`liste_hist` ; 2 VBL = a l'heure). Triple tampon (`NB_TAMPONS`, `liste_attente`).
  `tools-py/verif_marche.py capture.png cam_min cam_max` : capture prise pendant la marche
  (`PLAINET`) comparee au rendu de reference de sa camera.
  Contenu : fond, arbres, mur (ruban du mur), heros (fleches : marche, course, demi-tour
  immediat), musique (`SON=0` : muet, `SON_FREQ`). `PLAINEE0`/`PLAINEE1` : part du processeur
  prise par les interruptions sans / avec son (`ETALON_PLAINE`) ; `PLAINEN9` : PLAINEN8 sans son ;
  `PLAINEP` : profil par poste (`-DPROFIL=1`, Timer A ; `NOMAKE=1 scripts/bench.sh PLAINEP.PRG 40000`),
  `PLAINEP0` : idem sans son (sans le biais du mixage de la VBL). `PLAINETG` : marche a gauche
  depuis 4600 (`verif_marche.py`). Mur cache en foret : `-DMUR_FORET=0` (touche M retiree en 0.3.3),
  `PLAINENM` (PLAINEN8 ainsi), `PLAINEFM` (F2 ainsi). Les captures F1-F5 : a 900 VBL (chargement
  plus long). `make_plaine.py --ref CAMERA png remplir Y image_heros` : reference avec le heros.
  Options : `FICHIER` (donnees), `MODE_B=0` (toutes les lignes composees), `LISTE_TEST=n`
  (essai du Timer B : la couleur n change a des lignes connues), `LISTE_DUMP` (releve des
  entrees), `BENCH_TOUR`, `CAMERA`, `AUTOTEST` (1 droite, 2 gauche), `BENCH=n`,
  `FIGE=n`, `BENCH_PARTIE` (1 : lignes 0-174 en double, 5 : bord en double, 7 : heros 20 fois de plus,
  9 : sans composition).
  Piege : une variante d'essai hors de `PLAINE_VAR` n'a pas la dependance sur `plaine.cpp` :
  effacer son `.o` avant de recompiler.
- **Ennemis et combat** (`docs/ennemis-ste.md`) : logique `src/jeu.inl` (portee de beast-falcon),
  objets dessines par le Blitter (`src/objets.s`, decalage au dessin), donnees `OBJETS.BIN`
  (`tools-py/make_objets.py`). Commandes : fleches ou joystick, Espace/feu = coup, haut = saut, bas =
  accroupi (touche D de test, coup recu : retiree en 0.3.3 ; `-DMORT_AUTO=n`). Variantes : `PLAINEK` (combat au depart), `PLAINEKC` (cairns),
  `PLAINEKS` (statue), `PLAINEKA` (actions du heros), `PLAINEKF` (fosse), `PLAINEKL` (gauche depuis le depart : transition du mur), `PLAINEKZ` (profil de la zone 0, cameras 640-10100 : la reference), `PLAINEK4` (profil de la zone 4, 10200 au chateau), `PLAINEKH` (devant le chateau : le heros s'arrete contre la tour), `PLAINETZ` (marche de 10000 au chateau et retour, `verif_marche.py`), `PLAINEF7`/`PLAINEF8` (images figees en zone 4 : 12544, 14560), `PLAINEJ4` (jeu depuis 10000, juste avant la zone 4), `PLAINEK5` (combat de la zone 4), `PLAINEKT` (torche : `-DAUTOTEST=6`, droite jusqu'a `AUTOTEST_CIBLE` puis sauts), `PLAINEP4` (profil des piliers et ruines, 13100-14100), `PLAINEMJ` (memoire libre du jeu), `PLAINEW1`/`PLAINEW2` (images figees avec les donnees du jeu : foret de gauche, piliers ; comparer avant/apres une optimisation) ; **variantes avec PLAINE.BIN (rendu exact) : `MEMSIZE=8`** (ne tiennent plus en 4 Mo), `PLAINEPL` (profil de la foret de gauche), `PLAINEKP` (profil avec
  ennemis, `-DINVINCIBLE`), `PLAINEME` (memoire libre) ; `-DENNEMIS=0` (defaut des variantes de
  verification et de mesure du decor), `-DENERGIE_DEPART=n`, `-DBANDEAU=22` (bandeau noir fixe des lignes 0-21 avec le compteur, defaut du jeu ; 0 : ciel), `-DCOMPTEUR_ANIME=1`, `-DMUR_FORET=1` (mur visible en foret). `scripts/serie.sh PROG VBL N PAS
  [dossier]` (captures en un lancement) puis `tools-py/planche.py sortie.png captures...`.
- Son (`docs/son-ste.md`, `src/son.s`) : `SONTEST.PRG` (12517 Hz), `SONTEST6.PRG` (6258 Hz) :
  musique de la plaine, part du processeur (`BENCH`) ; `SONTESTL`/`SONTESTM` : 1700 VBL pour
  l'enregistrement (`scripts/son.sh`, `tools-py/compare_son.py` contre `son.py` de beast-falcon).
  Options : `FREQ`, `MORCEAU`, `BRUITAGE`, `DUREE`, `SOLO=n` (la voix n seule), `ESSAI` (mixage
  seul / lecteur seul, morceaux par appel : `SONTESTX.PRG`).
- **Souterrains** (`docs/souterrains-ste.md`) : prototype `SOUTER.PRG` (`src/souter.cpp`, `src/compo_sout.s`, donnees
  `tools-py/make_souter.py` -> `SOUTER.BIN` : arbre-maison ; fleches = deplacement libre). Rendu de reference :
  `make_souter.py --ref CAMERA Y0 png` puis `compare_ref.py`. Variantes `SOUTER_VAR` : `SOUTERF1-5` (images figees :
  arrivee, marche en diagonale 150 images -> camera 748 y 150, fin de l'anneau aux lignes 92 / 91 / 17), `SOUTERB1-7`
  (mesures : marche depuis l'arrivee, depuis la pire fenetre, echelle, immobile au pire, sans / avec composition en
  double), `SOUTERT` (composition sur 64 fenetres de la carte, `tools-py/modele_souter.py mesure.txt` : modele de
  cout). Options : `CAMERA`, `Y0`, `AUTOTEST` (1 diagonale, 3 bas, 9 immobile), `BENCH`, `FIGE`, `COMPO_FOIS`.
  `SOUTERR6.BIN` (trous de 6 px remplis, defaut : choix du proprietaire), `SOUTER.BIN` (exact : `-DFICHIER`,
  `SOUTERX` = jeu avec), `SOUTER6.BIN` (trous figes : scintillent avec le triple tampon ; `make_souter.py --figes CAM Y0
  6 capture ref`, `SOUTERF7`) ; reference des trous remplis : `--ref CAM Y0 png 6` (`SOUTERFR`) ; mode hybride (`MODE_B`, lignes sans tuile en mode B) :
  `SOUTERF8-A` (segments B), `SOUTERB8` (mesure), `SOUTERT7` (tour sans mode B), `SOUTERC*` (mesures avec SOUTER6) ;
  `-DETALON` (BENCH : boucle etalon, part des interruptions). Logique de l'arbre (`src/arbre.inl`, defaut de
  `SOUTER.PRG` : `LOGIQUE=1` ; les variantes de mesure et de verification gardent la camera libre) : `SOUTERL1` /
  `SOUTERL2` (scripts 1 et 2 de beast-falcon ; `SOUTERL3` / `SOUTERL4` : fosse aux piques, `-DARBRE_X -DARBRE_RANG` ; `SOUTERH1-4` : test au hasard, `-DAUTOTEST=8 -DALEA=n -DTOUR_SAUTS=1
  -DDEBUG_MEM` (position en $200 ; Hatari `--parse` avec `b VBL = n :trace :once :file m.ini`, m.ini : `m $200-$210`), `-DAUTOTEST=7 -DARBRE_SCRIPT=n -DTRACE=ticks` : positions de chaque tick
  et durees d'affichage sur la console, a comparer a beast-falcon `-DDEBUG_MEM`) ; `SOUTERL6` (coups), `SOUTERL7` (mort dans
  la fosse), `SOUTERL8` (image figee pendant un coup de poing), `SOUTERC7` / `SOUTERC8` (cle, potion : scripts 5 et 6 de
  beast-falcon, `-DARBRE_X=240 -DARBRE_RANG=46`), `SOUTERC9` (image figee apres la cle), `SOUTERCA`/`SOUTERCB` (cle au
  sol, creature verte), `SOUTERCC` (chenille et coup accroupi, script 8 de beast-falcon ; `-DTRACE_CHEN` : la chenille
  A dans la trace), `SOUTERCD` (image figee), `SOUTERG1-4` (guerriers : rangee `$1e` depuis la droite, script 11 ;
  rangee `$26` depuis la gauche, script 12 ; `-DTRACE_GUER=1-4` : le guerrier A, B, A ou B de gauche dans la trace),
  `SOUTERH4` / `SOUTERH5` (au hasard depuis le couloir des guerriers / la rangee `$26`), `SOUTERD1` (gouttes, script 13, `-DTRACE_GOUT`), `SOUTERE1`
  (boule du griffon jusqu'au bris puis projectiles, script 14, `-DTRACE_BOULE`), `SOUTERJ1` (teleporteur, script 15) ;
  `-DARBRE_ARME1` : objet 1 en main, `SOUTERZ1`-`Z3` (rendu exact de la zone 2, `-DZONE_DEPART=2` ; reference :
  `make_souter.py --ref CAM Y0 png 0 0 2`), `SOUTERZ4`/`Z5`/`Z6` (zone 2 : scripts 17, 18, comparees a beast-falcon
  `-DSANS_MONSTRE`), `SOUTERH6` (au hasard depuis la zone 2) ; `-DARBRE_ZONE=2|3` : depart en zone 2 ou 3,
  `SOUTERM1`-`M3` (monstre de la zone 2 : scripts 19, 20 ; explosion avec `-DMON_COUPS=18`), `SOUTERW1`/`W2` (zone 2
  rangee 0, 2e cle ; W2 : ecart attendu a la base `$1c2f`), `SOUTERV1`/`V2` (levier, script 24), `SOUTERX1`/`I1`
  (bulle et objet de la zone 3), `SOUTERY1`/`Y2` (zone 2 rangee `$14`), `SOUTERR1` (gardien, script 26,
  `-DARBRE_ARME`), `SOUTERU1` (porte du bas et puits, script 25, `-DARBRE_CLE2`), `SOUTERH7`/`H8` (au hasard : porte du
  bas, monstre), `SOUTERS0` (sans le son), `SOUTERQ1`/`Q2` (mesures sans le son), `SOUTERPR` (creature derriere le premier plan),
  `SOUTERK2`-`KB` (couleurs des bandes comparees a beast-falcon, `-DTRACE_BANDES`), `SOUTERKC` (point avance de la
  zone 3), `-DPROFIL` / `SOUTERP1`-`P8` (profil en jeu, son_vbl compris), `SOUTERE2`/`E3` (son sans le lecteur / sans le mixage), `SOUTERO1`-`O6` / `SOUTERA1`-`A6` (images figees de parties :
  images recadrees contre `SOUTNR6.BIN`, fait par `SOUTER_RECADRE=0 make_souter.py dossier R6`), `SOUTERJZ`/`JR`/`JU`/`JV` (joystick : avant le monstre avec l'objet 1, devant le gardien avec
  l'objet de la zone 3, pres de la porte du bas avec la 2e cle, a droite du levier) ; `-DSANS_MONSTRE`, `-DARBRE_LEVIER`, `-DTRACE_MON`, `-DTRACE_EB1` ; son :
  `SONPUITS.BIN`/`.COR` (banque de beast-falcon), `-DSON=0`, `-DCOMPTEUR_ANIME=1` (coeur anime ; defaut : fixe), `-DSON_FREQ=1` (12517 Hz), `SOUTERK1` (griffon : la marche a gauche s'arrete devant lui) ; `-DDIFFICULTE=n`
  (0 Normal, 1 Easy, 2 Story : energie + 0, 10, 30) : Story par defaut dans `SOUTER.PRG`, Normal dans les variantes de
  test (comparees a beast-falcon), `SOUTERB9` (systeme B), `SOUTERLA` (un tick par image : cadence). En jeu : Espace = coup, bas = accroupi. Etude : `tools-py/groupes_souterrains.py`.
- Captures : `--drive-led off` (sinon le voyant du disque s'incruste en haut a droite).
- `NOMAKE=1` devant un script : ne pas recompiler (programme deja dans `emu/hd`).
- Piege : `scripts/keytest.sh` n'envoie pas Echap ; captures A et B trop proches : le script reste bloque.
- Piege : noms de fichiers du TOS en 8.3 : une variante de plus de 8 caracteres (`PLAINEH12.PRG`) est lancee
  comme `PLAINEH1.PRG` par Hatari (GEMDOS) : garder les noms des variantes a 8 caracteres au plus.

## Outils
- AGT : `~/Projets/agtools` (depot bitbucket.org/d_m_l/agtools, partage, ne pas y modifier de
  fichiers : contourner dans notre Makefile). Wiki : bitbucket.org/d_m_l/agtools/wiki.
  Exemples utiles : `examples/parallax` (plaine facon Beast !), `map16x16x2layer`, `sprtest`,
  `demos/` ; tutoriel `tutorials/tutor1`. Outils hote dans `bin/Darwin/x86_64` (rmac, agtcut,
  pcs...) : x86_64, sous Rosetta 2.
- Compilateur : gcc 4.6.4 + binutils 2.30 m68k-atari-mint (paquets macOS de Thorsten Otto,
  tho-otto.de/crossmint.php), en-tetes MiNTLib + fdlibm ; edition de liens minimale d'AGT
  (`LINK_MINIMAL`, sans MiNTLib). Le Makefile force `TOOLCHAIN_PREFIX` en chemin absolu (GNU
  Make 3.81 de macOS ne suit pas un `PATH` exporte pour les commandes simples).
- Assembleur : RMAC (fourni par AGT) pour les `.s` (regle du projet dans le Makefile : AGT n'en a
  que pour ses sources ; syntaxe `.macro`/`.endm`, `.rept`/`.endr`, `x set n` ; pas d'etiquette
  locale `.l`/`.w`/`.s`/`.b`/`.q`/`.p`, prises pour des suffixes de taille ; **expressions evaluees
  de gauche a droite, sans priorite des operateurs** : `a+3*b` = `(a+3)*b`, mettre des parentheses) ; C++ (`-std=c++0x`, sans exceptions ni RTTI).
- Emulateur : `/Applications/Hatari.app` (2.6.1). `scripts/hatari-common.sh` : STE 8 MHz, 4 Mo,
  RGB PAL 50 Hz, Blitter, `--compatible on --cpu-exact on`, EmuTOS 1.4 FR 256 Ko ;
  `MEMSIZE=n`, `MACHINE=st`, `HATARI_EXTRA`.
- Liste d'affichage (plaine) : `src/liste.s`, code genere par entree (Timer B, AER bit 3 = 0,
  voir docs/plaine-ste.md) ; AGT en `STLow200`, `VBServiceVec` ($a0).
- Pieges AGT : `g_vbl` decroit a chaque VBL ; Nickel (plus utilise par la plaine) : evenements espaces d'au moins 4 lignes,
  premiere ligne de l'ecran a 28 au plus (au-dela l'affichage ne commence qu'a la zone standard),
  arret a 228 (229 ouvre la bordure basse) ; palette a ecrire apres `shift.init()`.
- Piege AGT : les scripts de donnees (`assets_*.sh`) testent mal `AGTROOT` vide : l'exporter
  (le Makefile le fait).

## Reprise de beast-falcon (lecture seule)
- **Ecarts d'utilisation avec le Falcon** (ecrans, touches, commandes) : `docs/ecarts-falcon.md`, a completer a
  chaque ecart nouveau ; on alignera les deux versions plus tard (certains comportements du STE sont a porter sur le
  Falcon : Echap sur l'ecran de chargement, ecran du materiel).
- Analyse de l'original : `~/Projets/beast-falcon/docs/analyse-chargement.md` (formats, routines,
  cartes memoire, valeurs du jeu) et les autres `docs/` (son, prototype-plaine...).
- Donnees extraites : `~/Projets/beast-falcon/assets/extracted/` ; outils Python
  `~/Projets/beast-falcon/tools-py/` (extraction, planar, etat, son...), venv `tools/venv`.
- Original dans FS-UAE : `~/Projets/beast-falcon/scripts/amiga.sh`.

## Arborescence
- `src/` : sources du jeu (C++ et RMAC) ; `scripts/` : lancement, captures, outils ;
  `docs/` : decisions (`docs/decisions.md`), mesures ; `emu/hd` : disque C: ;
  `tools/`, `emu/rom/`, `build/`, `cache/`, `shots/` : ignores par git.
- Jamais de donnees de l'original dans le depot.

## Decisions (detail et dates : `docs/decisions.md`)
1. **Machine de reference : STE, 4 Mo**, 8 MHz, RGB PAL 50 Hz.
2. **Moteur : AGT** (C++ + RMAC), garde tel quel dans un depot partage.
3. **Logique a 50 Hz fixe** (un tick par VBL, valeurs de l'original telles quelles, comme
   beast-falcon) ; rendu separe de la logique.
4. Methode de l'atari-port-kit (`~/Projets/atari-port-kit/FRAMEWORK.md`) : prototype mesure du
   pire ecran avant de choisir, verification par capture, le proprietaire teste avant chaque
   commit, tests sur vrai materiel notes au fil de l'eau (`docs/tests-materiel.md`, a creer).

## Conventions
- Commentaires du code en francais, sans accents.
- Ecran STE : basse resolution 320x200, 16 couleurs (4 plans entrelaces), palette 12 bits
  (4096 couleurs) ; AGT gere ecrans, defilement materiel (`$ff8265` / `$ff820f`), VBL et clavier.
