#!/bin/bash
# Essai 2 + 2 plans des souterrains : compare au pixel pres les variantes figees SOUT2Pxx a leurs jumelles SOUTERxx de la
# version 4 Mo (BYOD=dossier, defaut ../beast-ste-byod ; references gardees dans shots/s2p). Ecart attendu : les reflets du fond
# (compacte.py s2p_fond), comptes a part (couleur du fond la plus claire au lieu de 767 ou 348).
# Usage : scripts/compare2p.sh XO C9 ...   (VBL=n : moment de la capture, defaut 3000)
cd "$(dirname "$0")/.."; BYOD="${BYOD:-../beast-ste-byod}"; O=shots/s2p; mkdir -p $O
un() {
  v=$1
  [ -s $O/ref_$v.png ] || MEMSIZE=4 HD="$(cd $BYOD && pwd)/emu/hd" NOMAKE=1 scripts/shot.sh SOUTER$v.PRG ${VBL:-3000} $O/ref_$v.png > /dev/null
  MEMSIZE=${MEMSIZE:-4} NOMAKE=1 scripts/shot.sh SOUT2P$v.PRG ${VBL:-3000} $O/s2p_$v.png > /dev/null
  ../beast-falcon/tools/venv/bin/python - $O/ref_$v.png $O/s2p_$v.png $v <<'P'
import sys, numpy as np
from PIL import Image
a, b = [np.array(Image.open(f).convert("RGB")).astype(int) >> 4 for f in sys.argv[1:3]]
if a.shape != b.shape: print(sys.argv[3], "tailles", a.shape, b.shape); sys.exit()
d = (a != b).any(2); r = d & (b == (5, 4, 4)).all(2)
print(sys.argv[3], "ecarts", int(d.sum()), "dont reflets", int(r.sum()), "" if (d == r).all() else "A VOIR", "(image vide)" if not a.any() else "")
P
}
for v in "$@"; do un $v & while [ $(jobs -r | wc -l) -ge 6 ]; do sleep 0.3; done; done; wait
