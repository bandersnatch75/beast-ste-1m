# =============================================================================
#	Shadow of the Beast -> Atari STE, avec AGT (Atari Game Tools, dml)
#	Version 1 Mo, sur disquettes (docs/disquettes.md) : `make` -> emu/hd/BEAST1M.PRG (disque C: de Hatari), ses
#	donnees et les variantes de test ; `make disquettes` -> build/disquettes/BEAST1M1-3.ST
# =============================================================================

# AGT partage entre projets (depot git a part) ; compilateur local au projet
AGTROOT ?= $(HOME)/Projets/agtools
export AGTROOT
CROSS := $(CURDIR)/tools/cross-mint

PROJECT := beast

# debug/testing/release
BUILD_CFG = testing

# une seule "architecture" AGT par compilation : STE
AGLIB=$(AGLIB_STE)
AGLIB_OBJ=$(AGLIB_STE_OBJ)

USE_HATARI_NATFEATS = no
POST_UPX_PACKER = no

COMPILERDEFS += \
		-DAGT_CONFIG_WORLD_XMAJOR \

# sources assemblees, liees a chaque programme
PROJECT_SRC_LIST = \
		src/compo_bench.s \
		src/compo.s \
		src/liste.s \
		src/objets.s \
		src/pcs.s \
		src/son.s \
		src/compo_sout.s \
		src/lzm.s \
		src/clavier.s \
		src/agt_sans_pf.s \
		src/disque.s \
		src/retourne.s \

PROJECT_INC_LIST = \

include $(AGTROOT)/makedefs

# optimisation du C++ : -O2 (AGT : -Ofast, dont l'inlining triple presque la taille du code : 72 Ko de plus pour le jeu
# complet, qui ne tiendrait plus en 4 Mo ; vitesse presque la meme) ; OPT=-Ofast pour comparer
OPT ?= -O2
# en-tetes et .inl locaux : toute modification recompile les objets C++ (avant : joypad.h, commandes.h...
#  absents ; le kit du 2026-10-31 n'avait pas le correctif du joypad)
SRC_H := $(wildcard src/*.h src/*.inl)
CODEOPTFLAGS = $(TARGETFLAGS) $(OPT) -fomit-frame-pointer -fstrict-aliasing

# en-tetes generes (build/data/plaine.h)
CCINCLUDES += -Ibuild/data -Isrc

# compilateur installe dans tools/cross-mint (pas dans /opt/cross-mint)
TOOLCHAIN_INSTALL = $(CROSS)
TOOLCHAIN_PREFIX = $(CROSS)/bin/m68k-atari-mint-

# -----------------------------------------------------------------------------

HD := emu/hd
# images disquette (plus tard)
IMAGES := ./images
PY := $(HOME)/Projets/beast-falcon/tools/venv/bin/python
FALCON_DATA := $(HOME)/Projets/beast-falcon/build/data
# variantes de la plaine seule (src/var/PLAINE*.cpp : mesures, essais ; docs/version-1mo.md)
PLAINE_VAR := PLAINEFD PLAINEFV PLAINEFG PLAINEFS PLAINESJ PLAINEUJ PLAINESK PLAINEUK PLAINEXP PLAINEXM PLAINEXV PLAINEHO \
	PLAINEHP PLAINEHQ PLAINEHH PLAINEHI PLAINEHJ PLAINEHK PLAINEHL PLAINEHM PLAINEHN PLAINEHA PLAINEHB PLAINEHC \
	PLAINEHD PLAINEHE PLAINEHF PLAINEHG PLAINEXO PLAINEUA PLAINEUB PLAINEUC PLAINEUD PLAINEUE PLAINEUF PLAINEUG \
	PLAINEUH PLAINEUI PLAINEUJ PLAINEUK PLAINEUL PLAINEUM PLAINEUN PLAINEUO PLAINEUP PLAINEUQ PLAINESA PLAINESB \
	PLAINESC PLAINESD PLAINESE PLAINESF PLAINESG PLAINESH PLAINESI \
	PLAINE2V PLAINE2A PLAINE2B PLAINE2C PLAINE2D PLAINE2E PLAINE2F PLAINE2G PLAINE2H PLAINE2I
BEAST_VAR := BEAST1DE BEAST1DQ BEAST1DR BEAST1DT BEAST1DJ BEAST1DM BEAST1DP BEAST1ML BEAST1MU BEAST1MR BEAST1MQ BEAST1MG BEAST1MO \
	BEAST1MN BEAST1MZ BEAST1MX BEAST1MY BEAST1MW BEAST1MV BEAST1MS BEAST1MF BEAST1MP BEASTZEG BEASTZUG BEASTZEH \
	BEASTZUH BEASTZEA BEASTZEB BEASTZEC BEASTZED BEASTZEE BEASTZEF BEASTZUA BEASTZUB BEASTZUC BEASTZUD BEASTZUE \
	BEASTZUF BEAST1MD BEAST1MH BEAST1MI BEAST1MC BEAST1MK BEAST1MT BEAST1MA BEAST1MM BEAST1M BEAST1MJ BEAST1PZ \
	BEAST1A
# ecrans de chargement (make_ecrans.py CHARG_ECRANS)
CHARG_BIN := CHMARAIS.BIN CHPUITE.BIN CHPUITC.BIN CHPUITS.BIN CHARBRE.BIN CHARBRS.BIN CHCHATE.BIN CHCHATT.BIN CHCHATS.BIN CHJETS.BIN
INTRO_PCS := PSY.PCS REFL.PCS TITRE.PCS		# (le tableau : TABL16.BIN, 16 couleurs)
PROGS := $(BEAST_VAR:%=$(HD)/%.PRG) $(INTRO_PCS:%=$(HD)/%) $(HD)/CRANE.BIN $(HD)/TITREL.BIN $(CHARG_BIN:%=$(HD)/%) $(HD)/SONINTRO.COR $(HD)/SONFIN.BIN $(HD)/SONFIN.COR $(HD)/PCSCAL.PRG $(HD)/PCSCALM.PRG $(HD)/BENCHC.PRG $(PLAINE_VAR:%=$(HD)/%.PRG) $(HD)/SONTEST.PRG $(HD)/SONTEST6.PRG $(HD)/SONTESTL.PRG $(HD)/SONTESTM.PRG $(HD)/SONTESTX.PRG $(HD)/SONTESTB.PRG $(HD)/SONTESTD.PRG $(HD)/SONTESTE.PRG $(HD)/SONTESTQ.PRG $(HD)/SONTESTS.PRG $(HD)/SONTESTV.PRG $(HD)/SONPLAIN.BIN $(HD)/SONPL1M.BIN $(HD)/SONPU1M.BIN $(HD)/SONCH1M.BIN $(HD)/SONJE1M.BIN $(HD)/SONIN1M.BIN $(HD)/SONPLAIN.COR $(HD)/PLAIN1M.BIN $(HD)/PLAIN1MB.BIN $(HD)/PLAIN2M.BIN $(HD)/PLAIN2MB.BIN $(HD)/PLFIN2M.BIN $(HD)/SOUTER.OVL $(HD)/OBJ1M.BIN $(HD)/OBJ1M4.BIN $(HD)/OBJF1M.BIN $(HD)/OBJF1M4.BIN $(HD)/PLFIN1M.BIN $(HD)/FONDH1M.BIN $(HD)/DISQUE.BIN $(HD)/BEAST1M.D1 $(HD)/BEAST1M.D2 $(HD)/BEAST1M.D3 $(HD)/FELIC.BIN $(HD)/TABL16.BIN \
	$(HD)/SOUTR1M.BIN $(HD)/CHAT1M.BIN $(HD)/JET1M.BIN $(HD)/SOUTR2P.BIN $(HD)/CHAT2P.BIN $(HD)/JET2P.BIN $(HD)/SONPUITS.COR $(HD)/SONCHAT.COR $(HD)/SONJET.COR

all: $(PROGS)

# version 1 Mo (variantes avec PLAINE_1M) : pile de 6 Ko au lieu de 16 (mesure : ~1,4 Ko, chargements et interruptions
# compris ; docs/version-1mo.md) : leur propre objet de demarrage (zeroboot.s d'AGT, AGT_CONFIG_STACK)
PLAINE_1M_VAR := $(basename $(notdir $(shell grep -l '^\#define PLAINE_1M' src/var/*.cpp)))
ZEROBOOT_1M := $(BUILD_DIR)/agtsys/libcxx/rmac/zeroboot6k.o
$(ZEROBOOT_1M): $(AGTROOT)/agtsys/libcxx/rmac/zeroboot.s
	@mkdir -p '$(@D)'
	$(RMAC) $(subst -DAGT_CONFIG_STACK=$(STACKSIZE),-DAGT_CONFIG_STACK=6144,$(COMPILERDEFS)) -o $@ $<
$(PLAINE_1M_VAR:%=$(BUILD_DIR)/src/var/%.tos): $(ZEROBOOT_1M)
$(PLAINE_1M_VAR:%=$(BUILD_DIR)/src/var/%.tos): CRTSEQ_S_OBJ := $(ZEROBOOT_1M) $(filter-out %/zeroboot.o,$(CRTSEQ_S_OBJ))
# (et le mixeur aux tables des seuls volumes pairs, src/son.s VOL_DEMI : -8 Ko)
SON_1M := $(BUILD_DIR)/src/son1m.o
$(SON_1M): src/son.s
	@mkdir -p '$(@D)'
	$(RMAC) $(COMPILERDEFS) -DVOL_DEMI -I$(AGTROOT)/agtsys/m68k -o $@ $<
# (et l'affichage d'AGT sans deux reservations que le jeu n'utilise pas : les 40 lignes noires de la console de
# debogage, rsilence_, et la place du code des modes "nickel" / surbalayage, codegen_space : -11 Ko ; copie modifiee de
# display.s et dispxs.s d'AGT, liee avant la bibliotheque)
DISPLAY_1M := $(BUILD_DIR)/agt1m/display.o
$(BUILD_DIR)/agt1m/ste/display.s: $(AGTROOT)/agtsys/m68k/ste/display.s $(AGTROOT)/agtsys/m68k/ste/dispxs.s
	@mkdir -p '$(@D)'
	sed -e 's/ds\.b\t\t(160\*40)+256/ds.b\t\t16+256/' -e 's#"ste/dispxs.s"#"$(CURDIR)/$(@D)/dispxs.s"#' \
		$(AGTROOT)/agtsys/m68k/ste/display.s > $@
	sed 's/^nickel_codegen_space\t\t=\t2048/nickel_codegen_space\t\t=\t0/' $(AGTROOT)/agtsys/m68k/ste/dispxs.s > $(@D)/dispxs.s
	grep -q 'ds.b\t\t16+256' $@ && grep -q 'agt1m/ste/dispxs.s' $@ && grep -q '^nickel_codegen_space\t\t=\t0' $(@D)/dispxs.s
$(DISPLAY_1M): $(BUILD_DIR)/agt1m/ste/display.s
	$(RMAC) -I$(BUILD_DIR)/agt1m $(COMPILERDEFS) -o $@ $<
$(PLAINE_1M_VAR:%=$(BUILD_DIR)/src/var/%.tos): $(SON_1M) $(DISPLAY_1M)
$(PLAINE_1M_VAR:%=$(BUILD_DIR)/src/var/%.tos): PROJECT_OBJ := $(subst $(BUILD_DIR)/src/son.o,$(SON_1M),$(PROJECT_OBJ)) $(DISPLAY_1M)
.PHONY: all

# jeu complet (src/var/BEAST1M.cpp : ecran du materiel, intro, ecran de titre, la plaine, les souterrains en module,
# fin de partie) et ses variantes de test (src/var/BEAST*.cpp)
$(HD)/BEAST%.PRG: $(BUILD_DIR)/src/var/BEAST%.prg
	cp $< $@
$(BEAST_VAR:%=$(BUILD_DIR)/src/var/%.o): $(SRC_H) src/plaine.cpp src/jeu.inl src/ecrans.inl build/data/plaine.h build/data/objets.h \
	build/data/ecrans.h build/data/titre.h build/data/finale.h src/finale.inl build/data/ovl_etat.h src/fichier.h
# taille de l'etat du module des souterrains (donnees + BSS de SOUTER.OVL), connue du programme sans lire le module
# (version disquettes : il n'est pas sur la disquette du lancement)
build/data/ovl_etat.h: $(HD)/SOUTER.OVL
	@mkdir -p '$(@D)'
	$(PY) -c "import struct,sys; h=open('$<','rb').read(28); print('#define OVL_ETAT_N %d' % (struct.unpack('>I',h[6:10])[0] + struct.unpack('>I',h[10:14])[0]))" > $@

# images PhotoChrome de l'intro (tools-py/make_pcs.py, affichage src/pcs.s)
build/data/intro.fait: tools-py/make_intro.py tools-py/make_pcs.py
	$(PY) tools-py/make_intro.py build/data
	touch $@
$(INTRO_PCS:%=build/data/%): build/data/intro.fait

# police, logo de l'ecran de titre, crane de la fin de partie, ecrans de chargement
build/data/ecrans.fait: tools-py/make_ecrans.py tools-py/make_intro.py
	$(PY) tools-py/make_ecrans.py build/data
	touch $@
build/data/ecrans.h build/data/titre.h build/data/CRANE.BIN build/data/FELIC.BIN build/data/TABL16.BIN build/data/TITREL.BIN build/data/DISQUE.BIN $(CHARG_BIN:%=build/data/%): build/data/ecrans.fait
# version disquettes (docs/disquettes.md) : le message de changement de disquette, les marqueurs des disquettes (vides ;
# dans emu/hd, les trois : jamais de demande depuis le disque dur)
# `make disquettes` : build/disquettes/BEAST1M1.ST - 3.ST (tools-py/disquettes.py), le programme compresse
# (tools-py/compacte_prg.py), BEAST.PRG sur la disquette 1 (chemin court : TOS 1.62, CLAUDE.md)
.PHONY: disquettes
disquettes: build/disquettes/BEAST1M1.ST
build/disquettes/BEAST.PRG: $(HD)/BEAST1M.PRG tools-py/compacte_prg.py src/lzm.s build/lzm
	@mkdir -p '$(@D)'
	$(PY) tools-py/compacte_prg.py $< $@
build/disquettes/BEAST1M1.ST: build/disquettes/BEAST.PRG tools-py/disquettes.py $(PROGS) $(HD)/TITRE1M.BIN $(HD)/PLAIN2P.BIN $(HD)/OBJ2P1M.BIN \
	$(HD)/OBJP0.BIN $(HD)/OBJP4.BIN $(HD)/PLFIN2P.BIN $(HD)/OBJF2P1M.BIN $(HD)/TITRE1M.BIN
	$(PY) tools-py/disquettes.py build/disquettes:$(HD) build/disquettes
$(HD)/DISQUE.BIN: build/data/DISQUE.BIN
	cp $< $@
$(HD)/BEAST1M.D1 $(HD)/BEAST1M.D2 $(HD)/BEAST1M.D3:
	@mkdir -p '$(@D)'
	touch $@

$(HD)/%.PCS: build/data/%.PCS tools-py/compacte.py build/lzm
	$(PY) tools-py/compacte.py brut $< $@

# musiques de l'intro et de la fin de partie (banques de beast-falcon, make_assets.py sound)
$(HD)/SONINTRO.COR: $(FALCON_DATA)/sound_intro_patch.bin
	cp $< $@
$(HD)/SONFIN.BIN: $(FALCON_DATA)/sound_end.bin
	cp $< $@
$(HD)/SONFIN.COR: $(FALCON_DATA)/sound_end_patch.bin
	cp $< $@

# banc de mesure des primitives de composition (docs/plaine-ste.md)
# calibration de l'affichage PhotoChrome (src/pcs.s, tools-py/pcs_calibre.py)
$(HD)/PCSCAL.PRG: $(BUILD_DIR)/src/pcscal.prg
	@mkdir -p $(HD)
	cp $< $@

$(HD)/PCSCALM.PRG: $(BUILD_DIR)/src/var/PCSCALM.prg
	cp $< $@

$(BUILD_DIR)/src/var/PCSCALM.o: $(SRC_H) src/pcscal.cpp

$(HD)/BENCHC.PRG: $(BUILD_DIR)/src/benchc.prg
	@mkdir -p $(HD)
	cp $< $@

$(HD)/PLAINE%.PRG: $(BUILD_DIR)/src/var/PLAINE%.prg
	@mkdir -p $(HD)
	cp $< $@

# donnees (python de beast-falcon : tools-py/make_plaine.py lit ses etats et fichiers extraits)
build/data/PLAINE.BIN build/data/plaine.h: tools-py/make_plaine.py
	$(PY) tools-py/make_plaine.py build/data

# idem, mais dans le ciel (lignes 0-96) tous les trous ; feuillage seul devant les montagnes
build/data/PLAINM%.BIN: tools-py/make_plaine.py
	$(PY) tools-py/make_plaine.py build/data 6 $* 97

# donnees du jeu compressees sur le disque (tools-c/lzm.c ; versions decalees du fond retirees, recalculees au
# chargement : tools-py/compacte.py, src/fichier.h, docs/fichiers-ste.md) ; les fichiers des variantes de test restent
# tels quels (lus de la meme facon)
build/lzm: tools-c/lzm.c
	cc -O2 -o $@ $<
# version 1 Mo : objets sans les images retournees du heros (retournees au dessin), une variante de couleur sauf le heros
$(HD)/OBJ1M.BIN $(HD)/OBJZ0.BIN $(HD)/OBJZ4.BIN &: build/data/OBJETS.BIN tools-py/compacte.py build/lzm
	$(PY) tools-py/compacte.py objets1m $< $(HD)/OBJ1M.BIN
# 1 Mo, toutes les variantes de couleur (plaine.cpp -DQUATRE_VARIANTES : comparaisons a la version 4 Mo)
$(HD)/OBJW0.BIN $(HD)/OBJW4.BIN: $(HD)/OBJ1M4.BIN
$(HD)/OBJ1M4.BIN: build/data/OBJETS.BIN tools-py/compacte.py build/lzm
	$(PY) tools-py/compacte.py objets1m4 $< $@
# 1 Mo, zone 10 : OBJFIN.BIN sans les images retournees, une variante (OBJF1M4 : toutes, comparaisons)
$(HD)/OBJF1M.BIN: build/data/OBJFIN.BIN tools-py/compacte.py build/lzm
	$(PY) tools-py/compacte.py objfin1m $< $@
$(HD)/OBJF1M4.BIN: build/data/OBJFIN.BIN tools-py/compacte.py build/lzm
	$(PY) tools-py/compacte.py objfin1m4 $< $@
# version 1 Mo (plaine.cpp -DPLAINE_1M) : fond en une version (+ l'herbe en 16), sans code compile ; PLFIN1M.BIN : la
# zone 10 (ses tuiles, sa palette)
$(HD)/FONDH1M.BIN: $(HD)/PLAIN1M.BIN
$(HD)/PLFIN1M.BIN: build/data/PLAINM8.BIN tools-py/compacte.py build/lzm
	$(PY) tools-py/compacte.py plfin1m $< $@
$(HD)/PLAIN1M.BIN: build/data/PLAINM8.BIN tools-py/compacte.py build/lzm
	$(PY) tools-py/compacte.py plaine1m $< $@
# essai -DMUR2P=1 : herbe et mur (lignes 175-199) en 2 + 2 plans (docs/version-1mo.md)
build/data/MUR2P.BIN: build/data/PLAINM8.BIN tools-py/make_mur2p.py tools-py/make_plaine.py
	$(PY) tools-py/make_mur2p.py $< $@
$(HD)/PLAIN2M.BIN: build/data/PLAINM8.BIN build/data/MUR2P.BIN tools-py/compacte.py build/lzm
	$(PY) tools-py/compacte.py plaine1m2 $< $@ build/data/MUR2P.BIN
$(HD)/PLAIN2MB.BIN: build/data/PLAINM8.BIN build/data/MUR2P.BIN tools-py/compacte.py build/lzm
	$(PY) tools-py/compacte.py plaine1mb2 $< $@ build/data/MUR2P.BIN
$(HD)/PLFIN2M.BIN: build/data/PLAINM8.BIN build/data/MUR2P.BIN tools-py/compacte.py build/lzm
	$(PY) tools-py/compacte.py plfin1m2 $< $@ build/data/MUR2P.BIN
# jeu (-DPP2P=1) : tous les arbres en 2 + 2 plans, vraie parallaxe (docs/version-1mo.md) : palette et tuiles (make_pp2p.py),
# objets dans cette palette (make_objets.py, PP2P=1 : memes rangs que OBJETS.BIN, verifies par objets2p.h et finale2p.h)
build/data/PP2P.BIN: tools-py/make_pp2p.py tools-py/make_mur2p.py tools-py/make_plaine.py build/data/PLAINM8.BIN
	$(PY) tools-py/make_pp2p.py build/data $@
# (make 3.81 ne connait pas les cibles groupees "&:" : le .h fait avec le .BIN, en meme temps)
build/data/objets2p.h: build/data/OBJ2P.BIN
	touch $@
build/data/finale2p.h: build/data/OBJF2P.BIN
	touch $@
build/data/OBJ2P.BIN: tools-py/make_objets.py tools-py/make_plaine.py build/data/PP2P.BIN build/data/objets.h
	PP2P=1 $(PY) tools-py/make_objets.py build/data
build/data/OBJF2P.BIN: tools-py/make_objets.py tools-py/make_plaine.py build/data/PP2P.BIN build/data/finale.h
	PP2P=1 $(PY) tools-py/make_objets.py --finale build/data
PP2P_VAR := $(basename $(notdir $(shell grep -l '^\#define PP2P 1' src/var/*.cpp)))
arbres2p: $(patsubst %,$(HD)/%.PRG,$(filter PLAINEP%,$(PP2P_VAR)))
all: $(PP2P_VAR:%=$(HD)/%.PRG) $(HD)/PLAIN2P.BIN $(HD)/OBJ2P1M.BIN $(HD)/PLFIN2P.BIN $(HD)/OBJF2P1M.BIN
$(PP2P_VAR:%=$(BUILD_DIR)/src/var/%.o): $(SRC_H) src/plaine.cpp src/jeu.inl build/data/plaine.h build/data/objets.h build/data/objets2p.h build/data/finale2p.h
$(HD)/PLAIN2P.BIN: build/data/PLAINM8.BIN build/data/MUR2P.BIN build/data/PP2P.BIN tools-py/compacte.py build/lzm
	$(PY) tools-py/compacte.py plaine1mp $< $@ build/data/MUR2P.BIN build/data/PP2P.BIN
# ecran de titre anime (src/titre2p.inl)
build/data/TITRE1M.BIN: tools-py/make_titre1m.py tools-py/make_titre2p.py tools-py/make_mur2p.py tools-py/make_ecrans.py build/data/PLAINM8.BIN build/data/TITREL.BIN
	$(PY) tools-py/make_titre1m.py build/data $@
$(HD)/PLFIN2P.BIN: build/data/PLAINM8.BIN build/data/MUR2P.BIN build/data/PP2P.BIN tools-py/compacte.py build/lzm
	$(PY) tools-py/compacte.py plfin1mp $< $@ build/data/MUR2P.BIN build/data/PP2P.BIN
$(HD)/OBJP0.BIN $(HD)/OBJP4.BIN: $(HD)/OBJ2P1M.BIN
$(HD)/OBJ2P1M.BIN: build/data/OBJ2P.BIN build/data/objets.h tools-py/compacte.py build/lzm
	$(PY) tools-py/compacte.py objets1mp $< $(HD)/OBJ2P1M.BIN
$(HD)/OBJF2P1M.BIN: build/data/OBJF2P.BIN build/data/objets.h tools-py/compacte.py build/lzm
	$(PY) tools-py/compacte.py objfin1m4 $< $@
# (variantes sans bandeau, ENNEMIS 0 : le fond avec ses lignes 0-21)
$(HD)/PLAIN1MB.BIN: build/data/PLAINM8.BIN tools-py/compacte.py build/lzm
	$(PY) tools-py/compacte.py plaine1mb $< $@
# version 1 Mo des souterrains (souter.cpp -DSOUTER_1M) : fond en une version, sans code compile
$(HD)/SOUTR1M.BIN: build/data/SOUTERR6.BIN build/data/souter_zones.bin tools-py/compacte.py build/lzm
	$(PY) tools-py/compacte.py souter1m $< $@
# (essai 2 + 2 plans : fond en vraie parallaxe ; aussi SO2PZ0-2.BIN)
$(HD)/SOUTR2P.BIN: build/data/SOUTERR6.BIN build/data/souter_zones.bin tools-py/compacte.py build/lzm
	$(PY) tools-py/compacte.py souter2p $< $@
$(HD)/CHAT2P.BIN: build/data/CHATEAU.BIN build/data/chateau.h tools-py/compacte.py build/lzm
	$(PY) tools-py/compacte.py souter2p $< $@
$(HD)/JET2P.BIN: build/data/JETPACK.BIN build/data/chateau.h build/data/souter.h tools-py/compacte.py build/lzm
	$(PY) tools-py/compacte.py souter2p $< $@
$(HD)/CHAT1M.BIN: build/data/CHATEAU.BIN build/data/chateau.h tools-py/compacte.py build/lzm
	$(PY) tools-py/compacte.py souter1m $< $@
$(HD)/JET1M.BIN: build/data/JETPACK.BIN build/data/chateau.h build/data/souter.h tools-py/compacte.py build/lzm
	$(PY) tools-py/compacte.py souter1m $< $@
# (version disquettes : aussi les ecrans de chargement, le crane et l'ecran de fin du jeu, compresses : lus par
# lire_dans, src/ecrans.inl)
$(HD)/TITREL.BIN $(HD)/TITRE1M.BIN $(HD)/CRANE.BIN $(HD)/FELIC.BIN $(HD)/TABL16.BIN $(CHARG_BIN:%=$(HD)/%): $(HD)/%.BIN: build/data/%.BIN tools-py/compacte.py build/lzm
	$(PY) tools-py/compacte.py brut $< $@

$(HD)/%.BIN: build/data/%.BIN
	cp $< $@

$(PLAINE_VAR:%=$(BUILD_DIR)/src/var/%.o): $(SRC_H) src/plaine.cpp src/jeu.inl build/data/plaine.h build/data/objets.h

# moteur des souterrains en module charge a la demande (src/souter_ovl.h) : SOUTER.OVL (format PRG,
# point d'entree src/ovl_debut.s en tete), les routines sans etat liees avec lui
OVL_OBJ := $(BUILD_DIR)/src/ovl_debut.o $(BUILD_DIR)/src/souter_ovl.o $(BUILD_DIR)/src/compo_sout.o $(BUILD_DIR)/src/objets.o \
	$(BUILD_DIR)/src/lzm.o $(BUILD_DIR)/src/ovl_libc.o
$(BUILD_DIR)/src/souter_ovl.o: $(SRC_H) src/souter_ovl.cpp src/souter_ovl.h src/souter.cpp src/arbre.inl src/chateau.inl src/jetpack.inl \
	src/souter_mod.h build/data/souter.h build/data/chateau.h build/data/souter_tour.h
$(HD)/SOUTER.OVL: $(OVL_OBJ)
	$(LINK) -nostdlib -nostartfiles $(CODEGENFLAGS) -Wl,-Map,$(BUILD_DIR)/src/SOUTER_OVL.map -Wl,-s $(LDOPTS) $(LIBPATHS) \
		$(OVL_OBJ) -lgcc -o $(BUILD_DIR)/src/SOUTER_OVL.tos
	cp $(BUILD_DIR)/src/SOUTER_OVL.tos $@
# modules de test (joystick scripte : src/var/SOUTOVL*.cpp) pour les variantes BEAST1M* (OVL_FICHIER)
OVL_VAR := SOUTOVLA SOUTOVLC SOUTOVLJ SOUTOVLM
all: $(OVL_VAR:%=$(HD)/%.OVL)
OVL_COMMUN := $(filter-out $(BUILD_DIR)/src/souter_ovl.o,$(OVL_OBJ))
$(OVL_VAR:%=$(BUILD_DIR)/src/var/%.o): $(SRC_H) src/souter_ovl.h src/souter.cpp src/arbre.inl src/chateau.inl src/jetpack.inl \
	src/souter_mod.h build/data/souter.h build/data/chateau.h build/data/souter_tour.h
$(HD)/SOUTOVL%.OVL: $(BUILD_DIR)/src/var/SOUTOVL%.o $(OVL_COMMUN)
	$(LINK) -nostdlib -nostartfiles $(CODEGENFLAGS) -Wl,-s $(LDOPTS) $(LIBPATHS) $(OVL_COMMUN) $< -lgcc \
		-o $(BUILD_DIR)/src/var/SOUTOVL$*.tos
	cp $(BUILD_DIR)/src/var/SOUTOVL$*.tos $@


# souterrains seuls (src/var/SOUT1M*.cpp : variantes figees, comparees au pixel pres a celles de la version 4 Mo quand
# elles ont ete faites, scripts/jumelles1m.sh ; mesures, joystick)
SOUT1M_BASE := XO XP XQ XR XM XN XB XC XD XE XF XG XH XI XJ XK XL WH WI WJ WD WE WF WG WA WB WC C9 CA CB CD O1 O2 O3 O4 O5 O6 B9 L8 N1 N2 N3 FR V3 V4 V5 V6 V7 V8 V9 VA VB
SOUT1M_VAR := $(SOUT1M_BASE:%=SOUT1M%) SOUT1MMJ SOUT1MMC SOUT1MMK SOUT1MMO SOUT1MZC SOUT1MZF SOUT1MZG SOUT1MZH SOUT1MZJ SOUT1MZM SOUT1MZR SOUT1MFP
all: $(SOUT1M_VAR:%=$(HD)/%.PRG)
$(HD)/SOUT1M%.PRG: $(BUILD_DIR)/src/var/SOUT1M%.prg
	cp $< $@
$(SOUT1M_VAR:%=$(BUILD_DIR)/src/var/%.o): $(SRC_H) src/souter.cpp src/arbre.inl src/chateau.inl src/jetpack.inl build/data/souter.h \
	build/data/chateau.h build/data/souter_tour.h
# essai 2 + 2 plans des souterrains (souter.cpp -DSOUT2P) : jumelles des memes variantes de la version 4 Mo
SOUT2P_VAR := $(basename $(notdir $(wildcard src/var/SOUT2P*.cpp)))
all: $(SOUT2P_VAR:%=$(HD)/%.PRG) $(HD)/SOUTR2P.BIN $(HD)/CHAT2P.BIN $(HD)/JET2P.BIN
$(HD)/SOUT2P%.PRG: $(BUILD_DIR)/src/var/SOUT2P%.prg
	cp $< $@
SOUTRF_VAR := $(basename $(notdir $(wildcard src/var/SOUTRF*.cpp)))
all: $(SOUTRF_VAR:%=$(HD)/%.PRG)
$(HD)/SOUTRF%.PRG: $(BUILD_DIR)/src/var/SOUTRF%.prg
	cp $< $@
# (le son de la version 1 Mo : tables des volumes pairs, comme le jeu)
$(SOUT2P_VAR:%=$(BUILD_DIR)/src/var/%.tos) $(SOUTRF_VAR:%=$(BUILD_DIR)/src/var/%.tos): $(SON_1M)
$(SOUT2P_VAR:%=$(BUILD_DIR)/src/var/%.tos) $(SOUTRF_VAR:%=$(BUILD_DIR)/src/var/%.tos): PROJECT_OBJ := $(subst $(BUILD_DIR)/src/son.o,$(SON_1M),$(PROJECT_OBJ))
$(SOUT2P_VAR:%=$(BUILD_DIR)/src/var/%.o) $(SOUTRF_VAR:%=$(BUILD_DIR)/src/var/%.o): $(SRC_H) src/souter.cpp src/arbre.inl src/chateau.inl src/jetpack.inl build/data/souter.h \
	build/data/chateau.h build/data/souter_tour.h
build/data/SOUTER.BIN build/data/souter.h build/data/souter_tour.h: tools-py/make_souter.py tools-py/make_plaine.py
	$(PY) tools-py/make_souter.py build/data
# images non recadrees (comparaison du recadrage : SOUTERA1-A6)
# chateau (zones 5-7) : donnees pour le moteur des souterrains
build/data/CHATEAU.BIN build/data/JETPACK.BIN build/data/chateau.h build/data/chateau_zones.bin: tools-py/make_souter.py tools-py/make_plaine.py
	$(PY) tools-py/make_souter.py --chateau build/data
# trous remplis de n pixels au plus (sans le scintillement des trous figes)
build/data/SOUTERR%.BIN: tools-py/make_souter.py tools-py/make_plaine.py
	$(PY) tools-py/make_souter.py build/data R$*

# objets (heros, ennemis, creatures...) : images pour le Blitter et tables (make_objets.py)
build/data/OBJETS.BIN build/data/objets.h: tools-py/make_objets.py tools-py/make_plaine.py
	$(PY) tools-py/make_objets.py build/data
# zone 10, la plaine finale : memes objets dans sa palette, ses ennemis, squelettes (make_objets.py --finale)
build/data/OBJFIN.BIN build/data/finale.h: tools-py/make_objets.py tools-py/make_plaine.py
	$(PY) tools-py/make_objets.py --finale build/data

# essai du son (docs/son-ste.md) ; banque son de la plaine : faite par beast-falcon (make_assets.py sound)
$(HD)/SONTEST.PRG: $(BUILD_DIR)/src/sontest.prg
	cp $< $@

$(BUILD_DIR)/src/var/SONTEST6.o $(BUILD_DIR)/src/var/SONTESTL.o $(BUILD_DIR)/src/var/SONTESTM.o $(BUILD_DIR)/src/var/SONTESTX.o \
	$(BUILD_DIR)/src/var/SONTESTB.o $(BUILD_DIR)/src/var/SONTESTD.o $(BUILD_DIR)/src/var/SONTESTE.o \
	$(BUILD_DIR)/src/var/SONTESTQ.o $(BUILD_DIR)/src/var/SONTESTS.o \
	$(BUILD_DIR)/src/var/SONTESTV.o: src/sontest.cpp

$(HD)/SONTEST%.PRG: $(BUILD_DIR)/src/var/SONTEST%.prg
	cp $< $@

# version 1 Mo : banque de la plaine a mi-frequence (tools-py/son_demi.py ; memes corrections SONPLAIN.COR)
$(HD)/SONPL1M.BIN: $(HD)/SONPLAIN.BIN tools-py/son_demi.py build/lzm
	$(PY) tools-py/son_demi.py $< build/data/SONPL1M.BIN
	build/lzm build/data/SONPL1M.BIN $@ >/dev/null	# (disquette 1 : compresse, ~3 Ko de moins ; lire_fichier)
$(HD)/SONPU1M.BIN: $(FALCON_DATA)/sound_well.bin tools-py/son_demi.py
	$(PY) tools-py/son_demi.py $< $@
$(HD)/SONCH1M.BIN: $(FALCON_DATA)/sound_castle.bin tools-py/son_demi.py
	$(PY) tools-py/son_demi.py $< $@
$(HD)/SONJE1M.BIN: $(FALCON_DATA)/sound_jetpack.bin tools-py/son_demi.py
	$(PY) tools-py/son_demi.py $< $@
$(HD)/SONIN1M.BIN: $(FALCON_DATA)/sound_intro.bin tools-py/son_demi.py build/lzm
	$(PY) tools-py/son_demi.py $< build/data/SONIN1M.BIN --seuls 3,7,8	# (les instruments sans aigus seuls)
	build/lzm build/data/SONIN1M.BIN $@ >/dev/null	# (disquette 1 : compresse, ~3 Ko de moins ; lire_fichier)
$(HD)/SONPLAIN.BIN: $(FALCON_DATA)/sound_plain.bin
	cp $< $@

# banque son des souterrains (beast-falcon : son_puits, morceaux 1-4)

$(HD)/SONPUITS.COR: $(FALCON_DATA)/sound_well_patch.bin
	cp $< $@

# banque son du chateau (beast-falcon : son_chateau, fichier $38698 : morceaux 1-3)

$(HD)/SONCHAT.COR: $(FALCON_DATA)/sound_castle_patch.bin
	cp $< $@

# banque son du jetpack (beast-falcon : son_jetpack, fichier $386f8)

$(HD)/SONJET.COR: $(FALCON_DATA)/sound_jetpack_patch.bin
	cp $< $@

$(HD)/SONPLAIN.COR: $(FALCON_DATA)/sound_plain_patch.bin
	cp $< $@

# sources assembleur du projet (RMAC) ; AGT n'a de regle que pour les siennes
$(OBJ_DIR)/%.o: %.s
	@mkdir -p '$(@D)'
	$(RMAC) $(COMPILERDEFS) -I$(AGTROOT)/agtsys/m68k -o $@ $<

clean-all: clean
	rm -rf $(BUILD_DIR) $(CACHE) $(PROGS)

include $(AGTROOT)/makerules
