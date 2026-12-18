#!/bin/bash
# Dossier du convertisseur pour le joueur (docs/byod-1mo.md) : les outils de beast-ste-1m et ceux de beast-falcon qu'ils
# utilisent, cote a cote, le programme (jeu/ : BEAST.PRG compresse, SOUTER.OVL) et le mode d'emploi. Aucune donnee du
# jeu d'origine : le joueur les fait depuis ses disques (tools-py/install_1m.py).
# Usage : scripts/byod-kit.sh [dossier]   (defaut build/byod/beast1m-convert ; et son zip, a cote : <dossier>.zip)
set -e
ROOT="$(cd "$(dirname "$0")/.." && pwd)"
F="${BEAST_FALCON:-$HOME/Projets/beast-falcon}"
D="${1:-$ROOT/build/byod/beast1m-convert}"
( cd "$ROOT" && make -s all && make -s disquettes ) > /dev/null
rm -rf "$D"; mkdir -p "$D/tools-py" "$D/jeu"
for f in make_assets sound_ref recipe_engine amiga_screen copper planar tiles hero_img ipf memimage rdisasm; do
  cp "$F/tools-py/$f.py" "$D/tools-py/"
done
cp "$F/tools-py/state_loads.json" "$F/tools-py/pal_map.json" "$D/tools-py/"
for f in install_1m disques lzm compacte make_plaine make_objets make_souter make_ecrans make_intro make_pcs make_mur2p \
  make_titre2p make_titre1m make_pp2p son_demi disquettes; do
  cp "$ROOT/tools-py/$f.py" "$D/tools-py/"
done
cp "$ROOT/build/disquettes/BEAST.PRG" "$ROOT/emu/hd/SOUTER.OVL" "$D/jeu/"
cat > "$D/README.TXT" <<'FIN'
Shadow of the Beast for the Atari STE with 1 MB: converter for your own copy of the game

This folder holds no data of the original game: it makes the game's files from your own disks of
Shadow of the Beast (Amiga, Psygnosis / Reflections, 1989).

Needs Python 3 with numpy, pillow and capstone:  pip install numpy pillow capstone

  python3 tools-py/install_1m.py <folder of your disks> <output folder> [picture]

  folder of your disks  the two IPF images (DISK1.IPF, DISK2.IPF), or the files of a WHDLoad install
                        (Init, Disk.1, Disk.2); US (NTSC) or European (PAL, SPS 1357) release
  output folder         gets the game for a hard disk or memory card (BEAST.PRG and its files) and,
                        in DISKS, the three floppy images BEAST1M1.ST, BEAST1M2.ST, BEAST1M3.ST
  picture               optional: your own picture of the painting of the introduction (PNG, BMP...),
                        instead of the 16-colour one of the disks

Floppies: write the three images to double-sided disks (80 tracks, 10 sectors) or use them in a floppy
emulator; insert disk 1 and run BEAST.PRG. Hard disk: copy the output folder without DISKS and run
BEAST.PRG. A conversion takes a few minutes.
FIN
# zip a donner au joueur (le dossier a sa racine)
Z="$D.zip"; rm -f "$Z"
( cd "$(dirname "$D")" && zip -qrX "$Z" "$(basename "$D")" -x '*/__pycache__/*' '*.DS_Store' )
echo "$D"
echo "$Z"
