# Mesure de tous les niveaux (2026-10-15)

Cible : **2 VBL par image** (25 img/s, mode Quality, logique a 50 Hz). Mesure : histogramme de la duree d'affichage
reelle de chaque image (`liste_hist`, compte par le VBL de `src/liste.s`), dans la vraie boucle de jeu, **avec le son,
les ennemis et la logique**, sur des parcours scriptes (Hatari STE 8 MHz au cycle pres, 4 Mo, Blitter). Une image a
3 VBL ou plus est en retard ; la moyenne donne la cadence effective. Variantes : voir CLAUDE.md ("Mesure de tous les
niveaux") ; `NOMAKE=1 scripts/bench.sh PROG.PRG VBL` (souterrains : histogramme imprime avec la trace, `TRACE`).

| Niveau, parcours | Variante | Images | a 2 VBL | 3 VBL | 4+ VBL | VBL / image | img/s |
|---|---|---|---|---|---|---|---|
| Plaine, depart (cam. 640-3600 : grand arbre, foret) | `PLAINEZ1` | 1459 | 53 % | 39 % | 7 % | 2.54 | 19.6 |
| Plaine, foret dense et lac (3600-6600) | `PLAINEZ2` | 1687 | 81 % | 17 % | 3 % | 2.23 | 22.4 |
| Plaine, fin de la zone 0 (6600-10100) | `PLAINEZ3` | 1997 | 78 % | 20 % | 2 % | 2.25 | 22.2 |
| Plaine, zone 4 (10200 au chateau) | `PLAINEZ4` | 2554 | 86 % | 12 % | 2 % | 2.16 | 23.2 |
| **Plaine entiere** (640 au chateau, en combat) | `PLAINEMS` | 7726 | 76 % | 21 % | 3 % | 2.28 | 21.9 |
| Arbre : script 1 (echelle, sortie) | `SOUTERL1` | 396 | 87 % | 13 % | 0 % | 2.14 | 23.4 |
| Arbre : couloir des guerriers | `SOUTERG1` | 532 | 95 % | 5 % | 0 % | 2.06 | 24.3 |
| Arbre : gouttes | `SOUTERD1` | 470 | 69 % | 30 % | 1 % | 2.32 | 21.5 |
| Arbre : boule du griffon (coups, projectiles) | `SOUTERE1` | 362 | 18 % | 62 % | 20 % | 3.03 | 16.5 |
| Arbre : teleporteur | `SOUTERJ1` | 242 | 98 % | 0 % | 1 % | 2.05 | 24.3 |
| Zone 2 : a droite | `SOUTERZ5` | 262 | 74 % | 24 % | 2 % | 2.29 | 21.8 |
| Zone 2 : monstre | `SOUTERM1` | 120 | 69 % | 25 % | 6 % | 2.39 | 20.9 |
| Zone 3 : a droite | `SOUTERX1` | 261 | 73 % | 26 % | 1 % | 2.29 | 21.9 |
| Zone 3 : gardien (20 coups, explosion) | `SOUTERR1` | 494 | 67 % | 4 % | 28 % | 2.72 | 18.4 |
| Zone 3 : porte du bas, puis le bas du puits | `SOUTERU1` | 270 | 20 % | 3 % | 77 % | 3.83 | 13.0 |
| **Puits** : descente, remontee | `SOUTERMP` | 323 | **0 %** | 0 % | **100 %** | **4.38** | **11.4** |
| Chateau zone 5 (torche) | `SOUTERMC` | 458 | 84 % | 16 % | 0 % | 2.16 | 23.1 |
| Chateau zone 6 | `SOUTERCU` | 265 | 77 % | 23 % | 0 % | 2.23 | 22.5 |
| Chateau zone 7 : hydre (16 tirs, explosion) | `SOUTERCY` | 827 | 60 % | 24 % | 15 % | 2.56 | 19.5 |
| Jetpack zone 8 : vol, tirs | `SOUTERJE` | 561 | 58 % | 36 % | 6 % | 2.48 | 20.2 |
| Jetpack zone 9 : boss | `SOUTERJF` | 403 | 45 % | 28 % | 26 % | 2.84 | 17.6 |
| Zone 10 : plaine finale jusqu'au boss | `BEASTPX` | 3685 | 83 % | 16 % | 1 % | 2.19 | 22.8 |

(Images de 7 VBL ou plus exclues : chargement et fin du parcours.)

## Ou l'on diverge de la cible
**Corrige le 2026-10-16** : le puits (et le bas du puits) a **100 % a 2 VBL** (`SOUTERMP` : 645 images a 2 VBL ;
`SOUTERU1` : 477), voir docs/souterrains-ste.md ("Puits"). Analyse d'avant :
1. **Le puits** (et le bas du puits par la porte de la zone 3) : **4,4 VBL** par image, aucune a l'heure. Profil
   (`SOUTERQP`, centiemes de VBL par image) : composition 144, objets 158, pleins 49, effacement 45, son 108 (le son
   coute par VBL : plus l'image est longue, plus il pese). Causes : le puits est en mode A sur toutes ses lignes (fond
   noir : pas de mode B, `nb_b = 0`) et ses deux marges noires de 16 x 200 px (`SO_MARGE`, la fenetre de 288 px de
   l'original) sont dessinees comme des objets a chaque image (sauvegarde, dessin, effacement).
   Pistes : un tampon de mode B noir (les lignes sans tuile ne coutent plus rien) ; marges noires par la liste
   d'affichage ou ecrites une fois dans le ruban (la camera du puits ne bouge pas en x) au lieu de deux objets.
2. **Combats a beaucoup d'objets** : boule du griffon (3,0 : coups + projectiles + la boule), boss de la zone 9 (2,8 :
   12 objets du systeme B ; profil `SOUTERQF` : objets 87, logique 44, composition 68), gardien de la zone 3 (2,7 :
   l'explosion de 15 eclats), hydre (2,6), jetpack zone 8 (2,5 : profil `SOUTERQJ` : logique 56 dont systeme B 16,
   objets 67). Le cout des objets (sauvegarde + dessin + effacement au Blitter) domine.
3. **Depart de la plaine** (cameras 640-3600 : 2,5) : le grand arbre et la foret du depart (arbres 0.51 VBL par
   image en moyenne sur la plaine, `PLAINEMP`), plus les ennemis. Le reste de la plaine et la zone 10 sont a 2,2.

Profil de la plaine entiere (`PLAINEMP`, VBL par image, interruptions et son compris) : arbres 0.51, heros 0.29,
ennemis 0.25, mur (composition) 0.23, effacement des objets 0.15, liste 0.13, bandes 0.07, retouches 0.04, mur
(preparation) 0.04, bord 0.03, plans 0.02 ; 18 entrees de liste par image.

Ailleurs (arbre, zones 2-3 en marche, chateau zones 5-6, zone 10) : 70 a 98 % des images a l'heure, 2,05 a 2,3 VBL.

(Les profils `SOUTERP1` et `SOUTERQY` de cette serie sont incoherents, compteurs debordes ; les histogrammes sont
justes.)

## Apres l'optimisation "camera immobile" (2026-10-16)
Le moteur des souterrains ne recompose plus les lignes deja justes dans le ruban d'un tampon : camera, colonne du fond
et ligne du haut identiques a la derniere image de ce tampon (heros immobile : combats), ou le puits (lignes
nouvelles seulement). Sauf : carte changee (`decor_ver`), teleporteur, explosion ; les rangees des tuiles animees
changees sont composees (`composer_fenetre`, souter.cpp ; `-DSANS_SAUT` : tout recomposer, pour verifier). Rendu
identique au pixel pres (images figees de la boule du griffon, du boss de la zone 9 et du puits, avec et sans).

| Parcours | Avant (a 2 VBL, VBL / image) | Apres |
|---|---|---|
| Boule du griffon (`SOUTERE1`) | 18 %, 3.03 | **93 %, 2.10** |
| Boss de la zone 9 (`SOUTERJF`) | 45 %, 2.86 | **83 %, 2.25** |
| Gouttes (`SOUTERD1`) | 69 %, 2.32 | 84 %, 2.17 |
| Zone 2 a droite (`SOUTERZ5`) | 74 %, 2.29 | 94 %, 2.09 |
| Zone 3 a droite (`SOUTERX1`) | 73 %, 2.29 | 90 %, 2.12 |
| Hydre (`SOUTERCY`) | 60 %, 2.57 | 71 %, 2.34 |
| Couloir des guerriers (`SOUTERG1`) | 94 %, 2.06 | 97 %, 2.03 |
| Gardien de la zone 3 (`SOUTERR1`) | 67 %, 2.72 | 65 %, 2.56 |
| Jetpack zone 8 (`SOUTERJE`) | 57 %, 2.50 | 56 %, 2.50 (la camera avance toujours) |
| Puits (`SOUTERMP`) | 0 %, 4.38 (avant le 2026-10-16) | 100 %, 2.00 |

Profils (`SOUTERQE`, `SOUTERQF`, centiemes de VBL par image) : composition 112 -> 4 (griffon), 69 -> 11 (boss) ; il
reste les objets (~90 : sauvegarde, dessin, effacement) et la logique (~22-34).

## Plaine : meme optimisation (2026-10-16)
`composer` (plaine.cpp) : camera identique a la derniere image du tampon (et ruban, modes et mur inchanges) : ni
lignes en mode A, ni bord, ni mur recomposes (`cam_prec`, `mur_prec` ; `-DSANS_SAUT` pour comparer). Rendu identique
(images figees en combat a 4 endroits, avec et sans ; seul ecart : 1 pixel a la ligne 22, gigue du changement de
palette du bandeau, deja vue entre deux versions du programme). Profil (`PLAINEMP`) : arbres 0.51 -> 0.31, mur 0.23
-> 0.14 VBL par image.

| Parcours (combat) | Avant (a 2 VBL, VBL / image) | Apres |
|---|---|---|
| Plaine, depart (`PLAINEZ1`) | 53 %, 2.54 | **70 %, 2.37** |
| Foret dense et lac (`PLAINEZ2`) | 81 %, 2.23 | 88 %, 2.16 |
| Fin de la zone 0 (`PLAINEZ3`) | 78 %, 2.25 | 85 %, 2.17 |
| Zone 4 (`PLAINEZ4`) | 86 %, 2.16 | 90 %, 2.12 |
| Plaine entiere (`PLAINEMS`) | 76 %, 2.28 | **84 %, 2.20** |
| Zone 10 (`BEASTPX`) | 83 %, 2.19 | 88 %, 2.14 |

(En marche continue, la camera avance a chaque image : pas de gain ; le gain vient des coups et des arrets.)

## Mega STE a 16 MHz (2026-10-16)
AGT (`SYS_Configure`) remet le Mega STE a 8 MHz sans cache : le jeu y allait exactement comme sur un STE. Maintenant
`liste_mste` (src/liste.s, appelee juste apres) le passe a 16 MHz avec le cache (`$ffff8e21` = 3 ; `-DMSTE16=0` : 8 MHz
comme avant). Les changements de couleur et de registres video en cours d'image (entrees de la liste du Timer B,
plaine et souterrains) attendaient le debut de leur ligne sur le compteur d'adresse video, mais a 16 MHz l'attente
finissait trop tot (la moitie droite de la ligne precedente prenait les nouvelles couleurs : traits dans le ciel) :
sur Mega STE, chaque entree attend ensuite 43 tours de `dbra` (`_liste_delai` ; images figees identiques au STE de 36 a
50 tours sous Hatari). L'intro PhotoChrome repasse a 8 MHz (`pcs_ouvrir` / `pcs_fermer`). Images figees (PLAINEW1/W2,
SOUTERN1/N3/O1) identiques au pixel pres a celles du STE ; STE inchange.

| Parcours (Hatari, a 2 VBL, VBL / image) | STE 8 MHz | Mega STE 16 MHz |
|---|---|---|
| Plaine entiere (`PLAINEMS`) | 84 %, 2.20 | **98 %, 2.02** |
| Plaine, depart (`PLAINEZ1`) | 70 %, 2.37 | **97 %, 2.04** |
| Arbre : echelle (`SOUTERL1`) | 84 % | **99 %** |
| Arbre : guerriers (`SOUTERG1`) | 97 % | **100 %** |
| Arbre : gouttes (`SOUTERD1`) | 82 % | **99 %** |
| Arbre : boule du griffon (`SOUTERE1`) | 92 % | **98 %** |

Mesures : `MACHINE=megaste HATARI_EXTRA="--cpuclock 16" scripts/bench.sh PROG.PRG VBL`. A confirmer sur un vrai Mega STE
(fidelite du cache sous Hatari, `docs/tests-materiel.md`).

**2026-10-30 : 8 MHz par defaut** (`MSTE16` = 0, comme beast-ste). Retour d'un beta-testeur de beast-ste (vrai Mega STE,
TOS 2.06, 4 Mo, V0.5) : le jeu tourne, avec le son, mais l'image clignote et saccade au point qu'on ne voit rien ; ecran
de titre et texte de l'ecran de chargement aussi. Suspect principal : l'attente de 43 tours, calee sous Hatari, dont le
cache du Mega STE n'est sans doute pas fidele au cycle pres. Le Mega STE revient donc au rythme du STE (premiere
colonne) ; `-DMSTE16=1` garde la version 16 MHz pour la recaler sur le vrai materiel.

**2026-12-15 : 16 MHz par defaut** (`MSTE16` = 3). Le delai de 43 tours corrigeait un defaut de Hatari (beast-ste, `MSTEST.PRG` sur
le vrai Mega STE). `compteur_faux` (src/liste.s) mesure le compteur video au lancement : juste
(vraie machine), pas de delai ; faux (Hatari a 16 MHz), 43 tours. Images figees du Mega STE identiques a celles du STE.
