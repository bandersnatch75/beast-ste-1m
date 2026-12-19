#!/usr/bin/env python3
"""Shadow of the Beast, Atari STE 1 MB (3 floppies): makes the game's data files and floppy images from your own copy
of the game. (Conversion on a PC or a Mac; docs/byod-1mo.md. Comments in French, like the rest of the project.)

Usage: install_1m.py <folder of your disks> <output folder> [picture of the painting]

  folder of your disks  two IPF images (DISK1.IPF, DISK2.IPF), or the files of a WHDLoad install (Init, Disk.1, Disk.2);
                        the US (NTSC) and the European (PAL, SPS 1357) releases are recognised
  output folder         gets the game for a hard disk (BEAST.PRG and its files) and, in DISKS, the three floppy
                        images BEAST1M1.ST, BEAST1M2.ST, BEAST1M3.ST (double-sided, 80 tracks, 10 sectors)
  picture               optional: your own picture of the painting of the introduction (PNG, BMP...), instead of the
                        16-colour one of the disks

Needs Python 3 with numpy, pillow and capstone (pip install numpy pillow capstone).

Chaine (la meme que le Makefile, regles $(HD)/... et `make disquettes`) : disques.py -> assets/ (a cote de ce dossier,
retire a la fin), generateurs make_*.py et make_assets.py sound -> donnees/, formats du jeu (compacte.py, lzm.py,
son_demi.py) -> dossier de sortie, puis disquettes.py. Le programme (BEAST.PRG, SOUTER.OVL) est le notre : livre dans
jeu/ du dossier fait par scripts/byod-kit.sh. Ne tourne que dans ce dossier, jamais dans un depot : assets/ y est efface.
"""
import os
import shutil
import subprocess
import sys
import tempfile
import time

ICI = os.path.dirname(os.path.abspath(__file__))
RACINE = os.path.dirname(ICI)
sys.path.insert(0, ICI)

# fichiers du jeu (Makefile) : (sortie, genre de compacte.py, entree, autres entrees) ; genre None : copie
CHARGEMENT = ["CHMARAIS", "CHPUITE", "CHPUITC", "CHPUITS", "CHARBRE", "CHARBRS", "CHCHATE", "CHCHATT", "CHCHATS", "CHJETS"]
COMPACTES = ([(n, "brut", n, ()) for n in ("PSY.PCS", "REFL.PCS", "TITRE.PCS", "TITRE1M.BIN", "CRANE.BIN", "FELIC.BIN",
                                           "TABL16.BIN")]
             + [(n + ".BIN", "brut", n + ".BIN", ()) for n in CHARGEMENT]
             + [("PLAIN2P.BIN", "plaine1mp", "PLAINM8.BIN", ("MUR2P.BIN", "PP2P.BIN")),     # (+ rien)
                ("PLFIN2P.BIN", "plfin1mp", "PLAINM8.BIN", ("MUR2P.BIN", "PP2P.BIN")),
                ("OBJ2P1M.BIN", "objets1mp", "OBJ2P.BIN", ()),                            # (+ OBJP0.BIN, OBJP4.BIN)
                ("OBJF2P1M.BIN", "objfin1m4", "OBJF2P.BIN", ()),
                ("SOUTR2P.BIN", "souter2p", "SOUTERR6.BIN", ()),                         # (+ SO2PZ0-2.BIN)
                ("CHAT2P.BIN", "souter2p", "CHATEAU.BIN", ()),                           # (+ CH2PZ0-2.BIN)
                ("JET2P.BIN", "souter2p", "JETPACK.BIN", ())])
# sons (banques de make_assets.py sound) : a mi-frequence (son_demi.py ; compresse : lzm) ou tels quels
DEMI = [("SONPL1M.BIN", "plain", True), ("SONIN1M.BIN", "intro", True), ("SONPU1M.BIN", "well", False),
        ("SONCH1M.BIN", "castle", False), ("SONJE1M.BIN", "jetpack", False)]
COPIES = [("SONPLAIN.COR", "sound_plain_patch.bin"), ("SONINTRO.COR", "sound_intro_patch.bin"),
          ("SONPUITS.COR", "sound_well_patch.bin"), ("SONCHAT.COR", "sound_castle_patch.bin"),
          ("SONJET.COR", "sound_jetpack_patch.bin"), ("SONFIN.BIN", "sound_end.bin"), ("SONFIN.COR", "sound_end_patch.bin"),
          ("DISQUE.BIN", "DISQUE.BIN")]
PROGRAMME = ["BEAST.PRG", "SOUTER.OVL"]                 # (jeu/ du dossier du convertisseur)
MARQUES = ["BEAST1M.D1", "BEAST1M.D2", "BEAST1M.D3"]    # (disque dur : les trois, jamais de demande de disquette)


def outil(env, *args):
    r = subprocess.run([sys.executable, *args], env=env, capture_output=True, text=True, cwd=RACINE)
    if r.returncode:
        sys.exit(f"Stopped: {os.path.basename(args[0])}\n{r.stdout[-2000:]}{r.stderr[-2000:]}")


def etape(texte):
    print(f"  {texte}...", flush=True)


def main():
    if len(sys.argv) < 3:
        sys.exit(__doc__.split("Chaine")[0])
    if os.path.exists(os.path.join(RACINE, ".git")):
        sys.exit("Stopped: run the copy made by scripts/byod-kit.sh, not the one of a repository")
    t0 = time.time()
    dossier, sortie = os.path.abspath(sys.argv[1]), os.path.abspath(sys.argv[2])
    image = os.path.abspath(sys.argv[3]) if len(sys.argv) > 3 else None
    if image and not os.path.exists(image):
        sys.exit(f"Stopped: {image} not found")
    try:
        from PIL import Image                # noqa: F401
        import capstone                      # noqa: F401
        import numpy                         # noqa: F401
    except ImportError as e:
        sys.exit(f"Stopped: {e.name} is missing (pip install numpy pillow capstone)")
    for n in PROGRAMME:
        if not os.path.exists(os.path.join(RACINE, "jeu", n)):
            sys.exit(f"Stopped: jeu/{n} is missing (use the folder made by scripts/byod-kit.sh)")
    assets = os.path.join(RACINE, "assets")
    shutil.rmtree(assets, ignore_errors=True)
    donnees = tempfile.mkdtemp(prefix="beast")
    env = dict(os.environ, BEAST_FALCON=RACINE, BEAST_OUT=donnees)
    env.pop("BEAST_STATES", None)
    env.pop("BEAST_TABLEAU", None)
    os.environ["BEAST_FALCON"] = RACINE
    try:
        import disques
        etape("Reading the disks")
        try:
            d = disques.lire_source(dossier)
            print(f"  Release: {d.nom}")
            disques.verifier(d)
            disques.ecrire(d, RACINE)
        except disques.DisquesInvalides as e:
            sys.exit(f"Stopped: {e}")
        # (sans image : le tableau des disques ; assets/intro/tableau.png n'existe pas dans ce dossier)
        env["BEAST_TABLEAU"] = image or os.path.join(RACINE, "assets", "intro", "tableau_absent.png")
        o = os.path.join(ICI, "%s")
        etape("Sounds")
        outil(env, o % "make_assets.py", "sound")
        etape("The plains (scenery)")
        outil(env, o % "make_plaine.py", donnees, "6", "8", "97")    # (Makefile : PLAINM8.BIN)
        etape("Hero, enemies and objects")
        outil(env, o % "make_objets.py", donnees)
        outil(env, o % "make_objets.py", "--finale", donnees)
        etape("Screens")
        outil(env, o % "make_ecrans.py", donnees)
        etape("Wall, trees and title screen in 2 + 2 bitplanes")
        outil(env, o % "make_mur2p.py", os.path.join(donnees, "PLAINM8.BIN"), os.path.join(donnees, "MUR2P.BIN"))
        outil(env, o % "make_pp2p.py", donnees, os.path.join(donnees, "PP2P.BIN"))
        outil(dict(env, PP2P="1"), o % "make_objets.py", donnees)
        outil(dict(env, PP2P="1"), o % "make_objets.py", "--finale", donnees)
        outil(env, o % "make_titre1m.py", donnees, os.path.join(donnees, "TITRE1M.BIN"))
        etape("The tree, the well and the caverns")
        outil(env, o % "make_souter.py", donnees)           # (souter.h : constantes lues par compacte.py)
        outil(env, o % "make_souter.py", donnees, "R6")
        etape("The castle and the jetpack")
        outil(env, o % "make_souter.py", "--chateau", donnees)
        etape("Pictures of the introduction")
        outil(env, o % "make_intro.py", donnees, "psy", "refl", "titre")
        ecrire_jeu(env, donnees, sortie)
        print(f"Done in {time.time() - t0:.0f} s.\n"
              f"  Hard disk: copy {sortie} (without DISKS) and run BEAST.PRG.\n"
              f"  Floppies: write DISKS{os.sep}BEAST1M1.ST, 2.ST, 3.ST to three double-sided disks (or a floppy "
              f"emulator) and boot or run BEAST.PRG from disk 1.\n  Your disks' files are no longer needed.")
    finally:
        shutil.rmtree(assets, ignore_errors=True)
        shutil.rmtree(donnees, ignore_errors=True)


def ecrire_jeu(env, donnees, sortie):
    """Fichiers du jeu dans leur format du disque, puis les images disquette : d'abord dans un dossier de travail,
    deplaces a la fin (pas de jeu a moitie installe si la conversion s'arrete)."""
    import compacte
    os.makedirs(sortie, exist_ok=True)
    tmp = tempfile.mkdtemp(prefix="beast", dir=sortie)
    o = os.path.join(ICI, "%s")
    try:
        etape("Packing the files")
        for nom, genre, entree, autres in COMPACTES:
            t = time.time()
            outil(env, o % "compacte.py", genre, os.path.join(donnees, entree), os.path.join(tmp, nom),
                  *[os.path.join(donnees, a) for a in autres])
            print(f"    {nom} ({time.time() - t:.0f} s)", flush=True)
        for nom, banque, lzm_ in DEMI:
            brut = os.path.join(donnees, nom)
            outil(env, o % "son_demi.py", os.path.join(donnees, f"sound_{banque}.bin"), brut,
                  *(["--seuls", "3,7,8"] if banque == "intro" else []))       # (Makefile : SONIN1M.BIN)
            if lzm_:
                open(os.path.join(tmp, nom), "wb").write(compacte.lzm_fichier(open(brut, "rb").read()))
            else:
                shutil.copy(brut, os.path.join(tmp, nom))
        for nom, source in COPIES:
            shutil.copy(os.path.join(donnees, source), os.path.join(tmp, nom))
        for nom in PROGRAMME:
            shutil.copy(os.path.join(RACINE, "jeu", nom), os.path.join(tmp, nom))
        for nom in MARQUES:
            open(os.path.join(tmp, nom), "wb").close()
        etape("Floppy images")
        os.makedirs(os.path.join(tmp, "DISKS"))
        outil(env, o % "disquettes.py", tmp, os.path.join(tmp, "DISKS"))
        os.makedirs(os.path.join(sortie, "DISKS"), exist_ok=True)
        for nom in os.listdir(os.path.join(tmp, "DISKS")):
            os.replace(os.path.join(tmp, "DISKS", nom), os.path.join(sortie, "DISKS", nom))
        os.rmdir(os.path.join(tmp, "DISKS"))
        for nom in os.listdir(tmp):
            os.replace(os.path.join(tmp, nom), os.path.join(sortie, nom))
    finally:
        shutil.rmtree(tmp, ignore_errors=True)


if __name__ == "__main__":
    main()
