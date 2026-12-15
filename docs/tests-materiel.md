# Tests sur vrai materiel (a faire ; Hatari ne garantit pas tout)

## Mega STE (retour du 2026-12-15 sur la version 4 Mo, meme code ici ; corrections portees de beast-ste)
- **Retour au bureau** (2026-12-15) : Mega STE au bureau a 16 MHz et cache, jouer, quitter : le bureau doit rester a 16 MHz (AGT le laissait a 8) ; souris, couleurs, resolution comme avant.
- **Rouges des messages** (2026-12-15) : "IN" devant la porte de l'arbre et le puits tout rouge (haut des lettres violet avant) ; WELCOME et IT OPENS en degrade de rouges, sans noir, comme l'original ; pas de ligne qui tremble autour du message.
- **Titre bloque** ("STORY", Espace sans effet) : le Mega STE n'a pas de ports joypad, lus appuyes ; plus lus (src/joypad.h ;
  essai sous Hatari : `BEAST1PZ`). **A verifier** : titre sur NORMAL, fleches, 1-3, Espace, puis la partie et les souterrains.
- **Clavier** : src/clavier.s remplace l'interruption d'AGT (muette apres un octet perdu, ex. pendant une lecture de
  disquette). **A verifier** : taper et bouger le joystick pendant les chargements ; rien ne reste enfonce ni bloque.
- **Intro** : colonne de points a gauche de l'image Psygnosis ; images insensibles a la position des changements de palette
  (make_pcs.py repris de beast-ste, couleurs exactes). **A verifier**.
- **Fond de la foret de gauche et de la droite** (versions decalees calculees en jeu par le Blitter, `fond_version_une`) : le bus
  partage decalait les plans sur de vraies machines (4 Mo, 2026-12-15) ; bus garde (HOG), ligne par ligne. **A verifier** :
  FVTEST.PRG du kit 4 Mo (passes "HOG" : 0), puis la foret.

## Ecrans du jeu complet (BEASTSTE.PRG, docs/ecrans-ste.md)
- **PhotoChrome (intro)** : bordures haute, gauche et droite ouvertes (module de dml, code au cycle pres),
  sur STE et Mega STE (routine a part pour le Mega STE : un nop de moins avant le depart du Blitter, `pc6_timera_mste` ;
  sous Hatari, sans elle, l'intro du Mega STE etait brouillee). Image stable, pas de lignes decalees, y compris pendant
  les fondus et avec la musique.
- **Positions des changements de couleur** : table mesuree sous Hatari (x = 5 + 8c...). Sur vraie machine,
  une difference d'un cycle se verrait en fines colonnes de mauvaise couleur au bord des segments :
  photographier l'ecran ; sinon refaire la table avec PCSCAL.PRG (capture ou photo).
- Bord gauche (x < 8) : la couleur 0 y est noire ; verifier qu'il n'y a pas de parasites.
- Clavier et joystick pendant l'intro (scrutation de l'ACIA) : bouton, Espace, Entree, Echap.
- **Lecture des fichiers a la mort** (CRANE.BIN, SONFIN.BIN/.COR, sous AGT) : sur disquette et disque dur.
- Ecran du materiel : TOS 1.62 / 2.06 (version, annee), Mega STE, STF (message), moniteur monochrome
  (message en haute resolution, texte du TOS : brouille sous Hatari, a voir sur vraie machine), 1 / 2 Mo (message),
  retour au bureau dans la bonne resolution ; bureau en basse resolution (40 colonnes : bloc de 38).
- **Retour au bureau** (2026-10-28, repris de beast-ste : `bureau_noter` / `bureau_rendre`, src/ecrans.inl) : le mode du
  bureau (ecran, resolution, palettes ST et Falcon, VsetMode) est note avant AGT, qui passe en moyenne resolution, et
  remis en fin de jeu (Echap sur l'ecran de titre), apres un echec au chargement et quand le materiel est refuse. Avant :
  bureau en moyenne resolution dans la geometrie de la basse, deux couleurs (vu sous Hatari, EmuTOS et TOS 1.62,
  corrige : `BEAST1DE.PRG`) ; sur Falcon refuse, 2 bombes (beast-ste, vrai Falcon). A verifier : STE et Mega STE, bureau
  en basse resolution dans ses couleurs, sans bombe ; Falcon refuse, bureau intact.
- **Ecran de chargement** (`BEASTL.PRG`, ou BEASTSTE.PRG : bouton sur l'ecran de titre) : passage en moyenne
  resolution a la ligne 175 et retour en basse a la ligne 192 (sous Hatari, effet des la ligne precedente ; sur vrai
  STE, a confirmer : la queue des f, g, y doit etre entiere sur la ligne 190) (ecriture de `$ff8260` par la liste, dans la bordure
  droite, des que le compteur d'adresse video atteint la ligne) : texte net, sans ligne decalee ni parasite au bord
  gauche, image du dessus intacte ; partie qui suit en basse resolution partout ; STE et Mega STE.
- **Chargements pendant les ecrans** (`docs/fichiers-ste.md`) : texte de l'ecran de chargement qui defile pendant la
  lecture du disque (interruption VBL pendant les Fread du GEMDOS : disque dur ACSI / carte SD, disquette ; pas
  d'a-coup ni de lecture ratee) ; duree de l'entree dans l'arbre (CHARBRE, puis SOUTERR6.BIN : 565 Ko lus, 3,4 s de
  decompression + 0,65 s de fond sous Hatari) en passant l'ecran tout de suite (bouton) : temps sur l'image figee ;
  chateau -> jetpack (sans ecran : noir de ~7,4 s sous Hatari) ; premier chargement apres l'intro. Fond recalcule au
  Blitter (`fond_versions`) : decor des souterrains et de la plaine sans colonnes fausses (Mega STE : cache 16 MHz).
- **Mega STE, retour du 2026-10-30** (beta-testeur de beast-ste, vrai Mega STE, TOS 2.06, 4 Mo, V0.5 a 16 MHz) : intro
  PhotoChrome brouillee (lignes verticales de pixels aleatoires, images decalees) ; ecran de titre qui ne fait que
  descendre ; texte de l'ecran de chargement qui clignote ; partie avec le son, jouable, mais image illisible
  (clignote, saccade). (Le bandeau fixe du haut de l'ecran de titre est voulu.) Selon le testeur, le Blitter du
  Mega STE prend un cycle de plus par blit (4 au lieu de 3) : notre `nop` de moins, cale sous Hatari, ne compense sans
  doute pas un retard qui s'accumule sur les 3 palettes de 14 mots de chaque ligne. Fait : partie a 8 MHz par defaut
  (`MSTE16` = 0, comme beast-ste). A faire : verifier la partie a 8 MHz sur le Mega STE, puis recaler l'intro.
- **Mega STE a 16 MHz** (par defaut depuis le 2026-12-15 ; essaye avec succes sur le vrai Mega STE avec la version 4 Mo, pas
  encore avec celle-ci) : ni traits ni lignes coupees aux changements de couleur (ciel, mur, herbe ; souterrains ; texte des
  ecrans de chargement), son, lecture des disquettes pendant le jeu. Retour a 8 MHz : `-DMSTE16=0`.
- **Echap ou mort dans un souterrain** (corrige le 2026-12-15) : plantait au retour (la liste noire affichee etait dans le module
  des souterrains, recouvert par la plaine) ; juste sous Hatari (STE et Mega STE), a essayer depuis les disquettes.
- **Memoire libre** (`BEASTMJ.PRG`, message a l'ecran, une touche pour continuer) : taille du tas (toute la memoire
  libre) et marge quand la plaine est chargee. Sous Hatari (EmuTOS 256 Ko, 4 Mo) : tas 3 698 120, marge 64 Ko ; les
  souterrains prennent ~32 Ko de moins que la plaine. A relever sur un STE de 4 Mo avec TOS 1.62 / 2.06, avec et sans
  accessoires et pilote de disque dur : marge negative = la plaine ne se recharge pas en sortant d'un souterrain
  (message "memoire insuffisante"). Decide de la passe d'optimisation de la memoire (apres le chateau).
- **Version 1 Mo (essai, branche fond-reduit) : pile de 6 Ko** au lieu de 16 (`ZEROBOOT_1M`, variantes avec `PLAINE_1M`) :
  ~1,4 Ko utilises sous Hatari + EmuTOS, lectures de fichiers et interruptions comprises. Sur un STE avec TOS 1.62 /
  2.06 et un pilote de disque dur, les appels au GEMDOS peuvent en prendre plus : `PLAINEXP.PRG` doit charger la
  plaine, la parcourir et passer d'une zone a l'autre (lecture de OBJZ0 / OBJZ4) sans plantage ; sinon remonter
  `AGT_CONFIG_STACK` (Makefile, 6144).
- **Version 1 Mo : intro (branche fond-reduit)** : TITRE.PCS et TABLEAU.PCS sont lus pendant le noir qui suit REFL,
  l'affichage PhotoChrome referme (il coupe les interruptions du MFP), la musique jouee depuis la file VBL du TOS
  (`intro_paire2`, ecrans.inl). A verifier sur un STE de 1 Mo (disquette et disque dur) : la musique continue sans
  coupure pendant la lecture, l'image du titre arrive (sous Hatari : 1,2 s apres l'instant de l'original ; plus sur
  disquette), pas de plantage au retour de l'affichage.
- **Version disquettes (docs/disquettes.md)** : copier `BEAST1M1.ST`-`3.ST` sur trois disquettes double face (800 Ko,
  10 secteurs ; ex. Floppy Shop, HxC, Gotek), demarrer sur la 1, lancer BEAST.PRG. A verifier : le programme
  compresse demarre (TOS 1.62 / 2.06), le message "Please insert disk ..." a chaque changement (ecran de chargement ou
  ecran noir), la disquette reconnue sans touche (lecture du secteur de demarrage toutes les 0,5 s : pas de bruit
  ou d'usure genants ? le moteur reste allume ?), le GEMDOS relit bien la nouvelle (`disque_changement`, src/disque.s),
  aucun "Data on disk may be damaged" ; une disquette ejectee pendant une lecture ; un lecteur externe (B:) n'est pas
  gere. Durees de chargement reelles (sous Hatari, lecteur emule : ~50 s pour la plaine).
- **A-coup de l'ecran de chargement (retour du 2026-11-01)** : vrai STE (disque dur, AHDI 6.06) : l'image saute une fois
  au milieu du chargement, et a l'entree d'un souterrain. Hypothese : pendant la lecture, notre VBL arrive en retard ou
  saute ; le materiel recharge alors le compteur video depuis l'adresse de base, qui restait celle d'AGT (autre tampon).
  `liste_vbl` (src/liste.s) ecrit desormais aussi l'adresse de base ($ff8201/03/0d) ; images identiques sous Hatari.
  A verifier : plus d'a-coup ; la musique a-t-elle un accroc au meme moment (VBL bloquee par le pilote) ?
- **Joypad, bouton A (retour du 2026-10-31)** : beta-testeur sur vrai STE (4 Mo, TOS 1.62, AHDI 6.06, V0.5) : intro
  PhotoChrome correcte, mais le bouton A du joypad Jaguar sans effet. Meme defaut que sur le vrai Falcon (2026-10-24) :
  la ligne 0 lisait les directions avant les boutons ($ff9200) ; desormais les boutons d'abord, comme les lignes 1-3
  (`pad_lire`, src/joypad.h). Hatari ne montrait pas le defaut : a verifier sur le vrai STE (A = feu en partie, A au titre).
- **Joypad STE / Jaguar (port A)** (2026-10-17, `src/joypad.h`) : sur un STE / Mega STE avec un joypad Jaguar (ou
  STE) dans le port A : directions, A = feu (coups de poing, ecrans), B = saut, C = saut puis coup de pied, touches
  1-3 au titre ; sans joypad branche : aucune commande fantome ; pas de trait de couleur pendant l'intro PhotoChrome
  (le joypad y est lu sans masquer les interruptions).
