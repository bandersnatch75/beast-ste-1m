# Le joueur apporte ses disques (BYOD), version 1 Mo

Comme beast-ste (`docs/byod-ste.md` de beast-ste) : les fichiers de donnees du jeu ne sont pas fournis, ils se fabriquent
depuis la copie du joueur. Choix du proprietaire (2026-12-18) : **conversion sur PC/Mac seulement**. Un `INSTALL.PRG` sur
la machine n'est pas fait : celui de beast-ste demande ~3,3 Mo libres, un STE de 1 Mo en a ~900 Ko, et il faudrait
ecrire trois disquettes en jonglant avec les disques Amiga.

Sources acceptees : les 2 IPF (edition US ou europeenne SPS 1357) ou une installation WHDLoad (`Init`, `Disk.1`,
`Disk.2`) ; tout autre disque est refuse (empreinte, `disques.py`, copie de celui de beast-ste).

## Le dossier du convertisseur
`scripts/byod-kit.sh [dossier]` (defaut `build/byod/beast1m-convert`) : `make all` et `make disquettes`, puis
- `tools-py/` : les outils de beast-ste-1m de la chaine et ceux de beast-falcon qu'ils importent (`make_assets.py`,
  `ipf.py`, `planar.py`...), cote a cote ;
- `jeu/` : notre programme, `BEAST.PRG` (compresse, celui de la disquette 1) et `SOUTER.OVL` ;
- `README.TXT` (anglais).
Aucune donnee du jeu d'origine. Le joueur lance, avec numpy, pillow et capstone :

    python3 tools-py/install_1m.py <dossier des disques> <dossier de sortie> [image du tableau]

Sortie : le jeu pour un disque dur (les fichiers de `emu/hd` du Makefile, marqueurs `BEAST1M.D1`-`D3` compris) et
`DISKS/BEAST1M1.ST`-`3.ST`. ~30 s sur un Mac.

| etape | outil |
|---|---|
| disques -> `assets/extracted`, `assets/etat` | `disques.py` (convertisseur de beast-falcon transcrit en Python) |
| donnees non compressees | `make_assets.py sound`, `make_plaine.py` (6 8 97 : PLAINM8), `make_objets.py` (et `--finale`, et `PP2P=1`), `make_ecrans.py`, `make_mur2p.py`, `make_pp2p.py`, `make_titre1m.py`, `make_souter.py` (sans option : `souter.h` ; `R6` ; `--chateau`), `make_intro.py psy refl titre` |
| formats du jeu | `compacte.py` (genres du Makefile), `son_demi.py`, `lzm.py` (au lieu de `build/lzm`, meme resultat) |
| disquettes | `disquettes.py` |

Adaptations des outils (le Makefile fait les memes fichiers, verifie octet pour octet) :
- `BEAST_FALCON` : le dossier des outils et des donnees extraites (`make_plaine.py`, `make_ecrans.py`, `make_intro.py`,
  `son_demi.py` ; defaut `~/Projets/beast-falcon`) ;
- le tableau de l'intro (`make_intro.tableau`, lu aussi par `make_ecrans.tableau16` pour `TABL16.BIN`) : la capture du
  proprietaire (`assets/intro/tableau.png` de beast-falcon) ; chez le joueur son image (`BEAST_TABLEAU`), sinon celle des
  disques (640 x 400 en 16 couleurs, `tableau_disque`, comme beast-ste) ;
- `compacte.py` : `lzm_fichier` (outil C s'il existe, sinon `lzm.py`), `donnee` (`objets.h`, `objets_zones.bin` a cote de
  l'entree, sinon `build/data`).

## Verifie (2026-12-18)
- avec la capture du proprietaire en image : les 50 fichiers identiques a ceux du Makefile (`emu/hd`,
  `build/disquettes/BEAST.PRG`), les trois disquettes au meme contenu (fichier par fichier ; seules les dates du
  repertoire different) ;
- sans image : seul `TABL16.BIN` change (le tableau des disques) ; jeu lance depuis les trois disquettes produites
  (Hatari, TOS 1.62 et 2.06) : intro, tableau, ecran de titre.
- IPF de l'edition US : les memes fichiers que WHDLoad NTSC ;
- IPF de l'edition europeenne (SPS 1357) : les memes sauf `SONPL1M.BIN` et `SONJE1M.BIN` (2 octets en fin
  d'echantillons, comme dans beast-ste et sur Falcon) ; jeu lance depuis ses trois disquettes (TOS 1.62 et 2.06), titre.
Le Makefile refait aussi ses donnees avec ces outils
(`make` apres une modification des outils : memes fichiers, verifie).
