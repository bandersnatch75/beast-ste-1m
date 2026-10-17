#!/bin/bash
# Lance un programme sans fenetre ni son, capture l'ecran apres N VBL, puis quitte.
# Usage : scripts/shot.sh [PROG.PRG] [VBL] [sortie.png]
source "$(dirname "$0")/hatari-common.sh"
PRG="${1:-BEAST1M.PRG}"; VBL="${2:-400}"; OUT="${3:-$ROOT/shots/${PRG%.*}.png}"
[ -n "$NOMAKE" ] || make -C "$ROOT" -s || exit 1
mkdir -p "$(dirname "$OUT")"
OUT="$(cd "$(dirname "$OUT")" && pwd)/$(basename "$OUT")"  # absolu : Hatari change de dossier
TMP="$(mktemp -d)"
echo "screenshot $OUT" > "$TMP/shot.ini"
echo "b VBL = $VBL :trace :once :file $TMP/shot.ini" > "$TMP/init.ini"
rm -f "$OUT"
SDL_VIDEODRIVER=dummy SDL_AUDIODRIVER=dummy "$HATARI" "${HATARI_OPTS[@]}" \
  --sound off --fast-forward on --parse "$TMP/init.ini" \
  --run-vbls $((VBL + 5)) --auto "C:\\$PRG" > "$TMP/log.txt" 2>&1
if [ -f "$OUT" ]; then rm -rf "$TMP"; echo "$OUT"
else tail -30 "$TMP/log.txt" >&2; rm -rf "$TMP"; echo "capture echouee" >&2; exit 1; fi
