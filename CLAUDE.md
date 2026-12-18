# Shadow of the Beast -> Atari STE 1 Mo, disquettes (AGT)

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
les versions pour disque dur, celle-ci la version disquettes ; nettoye le 2026-10-17 (V0.5) : plus de code ni de
variante de la version 4 Mo (branches `PLAINE_1M`, `SOUTER_1M`, `INTRO_1M` retirees par `unifdef` : programmes
identiques octet pour octet ; l'historique des prototypes et des mesures 4 Mo : `~/Projets/beast-ste` et ses `docs/`,
copies ici, qui citent des variantes qui n'existent plus dans ce depot). Etude et choix de la version 1 Mo :
`docs/version-1mo.md` ; disquettes : `docs/disquettes.md`.

## Commandes
- `make` : programmes et donnees -> `emu/hd` (disque C: de Hatari) : le jeu `BEAST1M.PRG`, le module des souterrains
  `SOUTER.OVL`, les variantes de test (`src/var/*.cpp` : un `.cpp` qui fixe les `-D` puis inclut `plaine.cpp`,
  `souter.cpp` ou `sontest.cpp` ; listes `BEAST_VAR`, `PLAINE_VAR`, `SOUT1M_VAR`, `OVL_VAR` du Makefile) ; les
  variantes de la plaine definissent toujours `PLAINE_1M`, celles des souterrains `SOUTER_1M` (marqueurs : pile de
  6 Ko, mixeur `VOL_DEMI`, affichage d'AGT allege, `PLAINE_1M_VAR` du Makefile ; `fichier.h` : version disquettes).
- `make disquettes` : `build/disquettes/BEAST1M1.ST`-`3.ST` (3 x 800 Ko, programme compresse `compacte_prg.py`, nomme
  `BEAST.PRG` sur la disquette 1 : `--auto 'A:\BEAST.PRG'`) ;
  repartition, demande de changement de disquette (`ouvrir`, `disque_attendre`, `src/disque.s`), tableau de l'intro
  en 16 couleurs sous la lecture de la plaine, tests : `docs/disquettes.md`. Lancer les disquettes dans Hatari :
  `--disk-a build/disquettes/BEAST1M1.ST --harddrive "" --fastfdc off` (F12, "Floppy disks" : changer de disquette).
- **Jeu complet `BEAST1M.PRG`** (`src/var/BEAST1M.cpp` = `plaine.cpp` avec `-DECRANS=1 -DPLAINE_1M -DPP2P=1` : tous
  les arbres en 2 + 2 plans, vraie parallaxe, docs/version-1mo.md ; ancienne version ancree : `BEAST1A.PRG` ; `src/ecrans.inl`, `docs/ecrans-ste.md`) : ecran du materiel (texte du TOS ; STE /
  Mega STE, 1 Mo, Blitter), intro (images PhotoChrome `src/pcs.s` en 8 paliers de fondu, tableau `TABL16.BIN`),
  ecran de titre, ecrans de chargement (texte en moyenne resolution, lecture pendant le texte), la plaine, les
  souterrains (`src/souter.cpp` en module charge a la demande, `SOUTER.OVL`, `src/souter_ovl.h` : arbre, puits,
  chateau, jetpack), zone 10, fins de partie. Tas a marque (`mem_alloc`) : la plaine liberee sous terre, relue en
  sortant. Variantes `BEAST*` : `BEAST1MA` (sans intro), `BEAST1MD`/`MC`/`MK` (arbre / chateau / jetpack, module a
  joystick scripte `SOUTOVLA`/`C`/`J`, `OVL_FICHIER`), `BEAST1MH`/`MI` (memes departs au joystick), `BEAST1MF`/`MS`
  (zone 10), `BEAST1MP`/`MV`/`MW` (zone 10 en combat, boss), `BEAST1MM`/`MT` (titre, partie, mort), `BEAST1MJ`/`ML`/
  `MN`/`MO`/`MQ`/`MR`/`MU`/`MZ` (memoire, allocations, intro, sauvegardes), `BEAST1MX`/`MY` (mesures de la zone 10),
  `BEASTZE*`/`ZU*` (zone 10 figee, 4 / 1 variantes de couleur) ; disquettes : `BEAST1DQ`, `BEAST1DR`, `BEAST1DJ`,
  `BEAST1DM`, `BEAST1DP`, `BEAST1DT`. Options utiles : `-DINTRO=0`, `-DSANS_TITRE`, `-DCAMERA=n`, `-DDEPART_FINALE`,
  `-DAUTOTEST=n`, `-DFIGE=n`, `-DCHARG_AUTO=n`, `-DTITRE_AUTO=n`, `-DMORT_AUTO=n`, `-DMEM_TAS`, `-DDIFFICULTE=n`.
- **Plaine seule** (`PLAINE*`, sans les ecrans) : `PLAINEXP` (joystick), `PLAINEXO` (son d'origine), `PLAINEXM`
  (memoire), `PLAINEXV` (profil zone 0), `PLAINEFG`/`FS`/`FD` (profil de la foret de gauche : a gauche, avec sauts, a
  droite), `PLAINEFV` (heros retourne compare a la version C), images figees de verification `PLAINEH*`/`U*`
  (heros retourne, passages de zone : 4 / 1 variantes), `PLAINES*` (foret ancree, sauts) ; `scripts/bench.sh` (profil
  `-DPROFIL=1`, `BENCH_TOUR`).
- **Souterrains seuls** (`SOUT1M*`, `souter.cpp -DSOUTER_1M`) : images figees (comparees a la version 4 Mo lors du
  portage), `SOUT1MMC`/`MJ`/`MK` (allocations), `SOUT1MMO` et `SOUT1MZ*` (joystick, zones) ; options comme beast-falcon
  (`-DARBRE_X`, `-DARBRE_RANG`, `-DARBRE_ZONE`, `-DCHATEAU_DEPART`, `-DJET_DEPART`, `-DAUTOTEST=7 -DARBRE_SCRIPT=n`,
  `-DMORT_AUTO=n` : mort au tick n).
- **Donnees** (`docs/fichiers-ste.md`, `docs/version-1mo.md`) : `build/data` (non compresse, depuis les fichiers de
  beast-falcon : `make_plaine.py`, `make_souter.py`, `make_objets.py`, `make_intro.py`, `make_ecrans.py`) ; `emu/hd`
  : versions 1 Mo compressees (`tools-c/lzm.c`, `tools-py/compacte.py plaine1m|plfin1m|objets1m|objfin1m|souter1m|brut`
  ; sons a mi-frequence `tools-py/son_demi.py`) ; `lire_fichier` (`src/fichier.h`) et `lzm_depack` (`src/lzm.s`).
- Son (`docs/son-ste.md`, `src/son.s`) : `SONTEST.PRG`, `SONTEST6`/`B`/`D`/`E`/`L`/`M`/`X`, `SONTESTQ`/`S`/`V` (banques
  1 Mo des souterrains).
- Clavier : `src/clavier.s` (interruption de l'ACIA a nous, installee apres celle d'AGT : octets perdus, `$16` ; repris de
  beast-ste). Le Mega STE n'a pas de ports joypad (`src/joypad.h` : pas lus) ; essai : `BEAST1PZ` (registres lus a 0).
- **Mega STE** : 16 MHz avec le cache par defaut depuis le 2026-12-15 (`MSTE16` = 3 ; `-DMSTE16=0` : 8 MHz ; `liste_mste`, src/liste.s),
  valide sur un vrai Mega STE avec la version 4 Mo ; compteur video faux sous Hatari a 16 MHz : mesure au lancement (`compteur_faux`),
  delai ajoute seulement la : captures identiques au STE ; intro par une
  routine a part (`pc6_timera_mste`) ; `MACHINE=megaste TOS=206`.
- Joypad STE / Jaguar du port A (2026-10-17, comme beast-falcon) : `src/joypad.h` (`pad_lire`, interruptions masquees
  sauf pendant l'intro PhotoChrome ; `pad_dir`, `pad_boutons`, `pad_touches`) ; dans `commandes()` (plaine.cpp,
  souter.cpp : relevees a chaque VBL) : A = feu, B = saut, C = saut puis coup de pied ; titre : touches 1-3 du joypad ;
  ecrans (chargement, crane, fin, intro) : A. `PAD=1 scripts/run.sh` : joypad A emule au clavier (`--joy2 keys`,
  `[Joystick2]` de hatari.cfg : fleches, Ctrl droit = A, B, C ; les fleches vont alors au joypad). Sans joypad : rien lu.
- Version : `V0.6` (2026-12-18 : 2 + 2 plans, titre anime, convertisseur ; `VERSION_STE` de `src/ecrans.inl` : ecran de titre et ecran du materiel ; `readme.txt`) ; 0.3.2-0.4 :
  meme numero que beast-falcon (reste en 0.4), 0.5 : les deux versions STE (2026-10-17). `readme.txt` (en anglais) :
  description, disquettes, commandes, credits.
- `scripts/setup-tools.sh` : reinstalle AGT (`~/Projets/agtools`), le compilateur (`tools/cross-mint`) et EmuTOS
  256 Ko (`emu/rom/emutos.img`).
- `scripts/run.sh [PROG.PRG]` (defaut `BEAST1M.PRG`) : Hatari en fenetre (1 Mo par defaut, `MEMSIZE=n`) ;
  `JOYPAD=1` : joystick 1 au clavier.
- `scripts/shot.sh [PROG.PRG] [VBL] [out.png]` : capture sans fenetre apres N VBL (`shots/`).
  **Toujours l'utiliser pour verifier un changement visuel**, puis lire le PNG. `scripts/serie.sh PROG VBL N PAS
  [dossier]` (captures en un lancement), `tools-py/planche.py sortie.png captures...`.
- `scripts/keytest.sh PROG.PRG CODE [VBL_A] [VBL_B]` : capture A, appui de la touche (code ST decimal), capture B.
  Temoin : une touche sans effet (30 = A).
- `scripts/bench.sh [PROG.PRG] [VBL]` : lignes `BENCH` de la console TOS (Hatari `--conout 2`). `BENCHC.PRG`
  (`src/benchc.cpp`) : cycles des primitives de composition de la plaine.
- Tests sur vraie machine : `docs/tests-materiel.md`.
- Captures : `--drive-led off` (sinon le voyant du disque s'incruste en haut a droite).
- `NOMAKE=1` devant un script : ne pas recompiler (programme deja dans `emu/hd`).
- Piege : `scripts/keytest.sh` n'envoie pas Echap ; captures A et B trop proches : le script reste bloque.
- Piege : sous TOS 1.62, `--auto` de Hatari avec un chemin de plus de 13 caracteres (`C:\BEASTQQQ.PRG`, `A:\BEAST1M.PRG`)
  deborde un tampon du TOS (copie du chemin en `$86b2`, sur une structure de l'AES) : "double bus/address error" au retour
  au bureau. Pas un defaut du jeu (nom court ou lance depuis le bureau : sortie normale ; EmuTOS non touche).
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
- Emulateur : `/Applications/Hatari.app` (2.6.1). `scripts/hatari-common.sh` : STE 8 MHz, 1 Mo,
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
- Analyse de l'original : `~/Projets/beast-falcon/docs/analysis.md` (formats, routines,
  cartes memoire, valeurs du jeu) et les autres `docs/` (sound, plain-prototype...).
- Donnees extraites : `~/Projets/beast-falcon/assets/extracted/` ; outils Python
  `~/Projets/beast-falcon/tools-py/` (extraction, planar, etat, son...), venv `tools/venv`.
- Original dans FS-UAE : `~/Projets/beast-falcon/scripts/amiga.sh`.

## Arborescence
- `src/` : sources du jeu (C++ et RMAC) ; `scripts/` : lancement, captures, outils ;
  `docs/` : decisions (`docs/decisions.md`), mesures ; `emu/hd` : disque C: ;
  `tools/`, `emu/rom/`, `build/`, `cache/`, `shots/` : ignores par git.
- Jamais de donnees de l'original dans le depot.

## Decisions (detail et dates : `docs/decisions.md`)
1. **Machine de reference : STE, 1 Mo**, 8 MHz, RGB PAL 50 Hz, lecteur de disquettes (version 4 Mo : beast-ste).
2. **Moteur : AGT** (C++ + RMAC), garde tel quel dans un depot partage.
3. **Logique a 50 Hz fixe** (un tick par VBL, valeurs de l'original telles quelles, comme
   beast-falcon) ; rendu separe de la logique.
4. Methode de l'atari-port-kit (`~/Projets/atari-port-kit/FRAMEWORK.md`) : prototype mesure du
   pire ecran avant de choisir, verification par capture, le proprietaire teste avant chaque
   commit, tests sur vrai materiel notes au fil de l'eau (`docs/tests-materiel.md`).

## Conventions
- Commentaires du code en francais, sans accents.
- Ecran STE : basse resolution 320x200, 16 couleurs (4 plans entrelaces), palette 12 bits
  (4096 couleurs) ; AGT gere ecrans, defilement materiel (`$ff8265` / `$ff820f`), VBL et clavier.
