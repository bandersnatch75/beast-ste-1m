#!/bin/bash
# Lance Hatari en fenetre (usage interactif). Usage : scripts/run.sh [PROG.PRG]
# JOYPAD=1 : joystick du port 1 emule au clavier (fleches, Ctrl droit = feu).
source "$(dirname "$0")/hatari-common.sh"
PRG="${1:-BEAST1M.PRG}"
[ -n "$NOMAKE" ] || make -C "$ROOT" -s || exit 1
[ -n "$JOYPAD" ] && HATARI_OPTS+=(--joy1 keys)
exec "$HATARI" "${HATARI_OPTS[@]}" --auto "C:\\$PRG"
