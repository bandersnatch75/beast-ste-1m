# Options Hatari communes : STE 8 MHz, 4 Mo, moniteur RGB (PAL 50 Hz), Blitter, EmuTOS 1.4 FR
# (256 Ko, taille d'une ROM de STE), le dossier emu/hd vu comme le disque C:.
# Emulation au cycle pres (--compatible, --cpu-exact) : c'est tout l'interet du STE sous Hatari
# (rasters, defilement materiel, Blitter rendus fidelement).
# MEMSIZE=n : memoire en Mo (defaut 1) ; MACHINE=st : ST (sans defilement fin ni Blitter) ;
# HATARI_EXTRA : options de plus ; TOS=162 / 206 / chemin : autre TOS (version 1 Mo : TOS 1.62 comme base).
ROOT="$(cd "$(dirname "$0")/.." && pwd)"
# TOS=162 : TOS 1.62 (STE) ; TOS=206 : TOS 2.06 ; TOS=chemin : une autre image ; defaut : EmuTOS 1.4
case "${TOS:-}" in
  "") TOS_IMG="$ROOT/emu/rom/emutos.img" ;;
  162) TOS_IMG="$HOME/Emu/hatari/TOS v1.62 (1990)(Atari Corp)(STE)(GB)[STE TOS, Rev 2].img" ;;
  206) TOS_IMG="$HOME/Emu/hatari/TOS v2.06 (1991)(Atari Corp)(Mega-STE)(GB).img" ;;
  *) TOS_IMG="$TOS" ;;
esac
HATARI="${HATARI:-/Applications/Hatari.app/Contents/MacOS/Hatari}"
HATARI_OPTS=(
  --machine "${MACHINE:-ste}" --cpulevel 0 --cpuclock 8 --compatible on --cpu-exact on
  --memsize "${MEMSIZE:-1}" --monitor "${MONITOR:-rgb}" --blitter on
  --tos "$TOS_IMG"
  --harddrive "${HD:-$ROOT/emu/hd}" --gemdos-drive C
  --confirm-quit off --statusbar off --drive-led off --crop on --borders off
)
HATARI_OPTS+=(${HATARI_EXTRA})
