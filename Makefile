# =============================================================================
#	Shadow of the Beast -> Atari STE, avec AGT (Atari Game Tools, dml)
#	`make` : build/src/beast.prg -> emu/hd/BEASTSTE.PRG (disque C: de Hatari)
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

# sources du jeu autres que le programme principal (src/beast.cpp)
PROJECT_SRC_LIST = \
		src/compo_bench.s \
		src/compo.s \
		src/liste.s \
		src/objets.s \
		src/pcs.s \
		src/son.s \
		src/compo_sout.s \
		src/lzm.s \
		src/agt_sans_pf.s \
		src/disque.s \
		src/retourne.s \

PROJECT_INC_LIST = \

include $(AGTROOT)/makedefs

# optimisation du C++ : -O2 (AGT : -Ofast, dont l'inlining triple presque la taille du code : 72 Ko de plus pour le jeu
# complet, qui ne tiendrait plus en 4 Mo ; vitesse presque la meme) ; OPT=-Ofast pour comparer
OPT ?= -O2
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
# prototype de la plaine (docs/plaine-ste.md) et ses variantes (src/var/)
PLAINE_VAR := PLAINEFD PLAINEFV PLAINEFG PLAINEFS PLAINESJ PLAINEUJ PLAINESK PLAINEUK PLAINEZ1 PLAINEZ2 PLAINEZ3 PLAINEZ4 PLAINEMP PLAINEMS PLAINET PLAINEWD PLAINEW1 PLAINEW2 PLAINEKT PLAINEK5 PLAINEMJ PLAINEP4 PLAINETZ PLAINEKH PLAINEK4 PLAINEJ4 PLAINEB1 PLAINEB2 PLAINEB3 PLAINEF1 PLAINEF2 PLAINEF3 PLAINEF4 PLAINEF5 PLAINEF6 PLAINEF7 PLAINEF8 \
	PLAINE4 PLAINEC1 PLAINEC2 PLAINEC3 PLAINE6 PLAINED1 PLAINED2 PLAINED3 PLAINET0 PLAINET6 PLAINEQ0 PLAINEQ6 PLAINETF PLAINER6 PLAINER8 PLAINEG6 PLAINEG8 PLAINEFR PLAINEV8 PLAINEV12 PLAINEH8 PLAINEH12 PLAINEM8 PLAINEN8 PLAINEN9 PLAINEE0 PLAINEE1 PLAINEP PLAINEP0 PLAINETG PLAINENM PLAINEFM PLAINEK PLAINEKC PLAINEKS PLAINEKP PLAINEKF PLAINEKA PLAINEKB PLAINEPF PLAINEPG PLAINEKL PLAINEPL PLAINEKZ PLAINEME PLAINELZ \
	PLAINEY1 PLAINEY2 PLAINEY3 PLAINEY4 PLAINEY5 PLAINEY6 PLAINEY7 PLAINEY8 PLAINEY9 \
	PLAINEX0 PLAINEX1 PLAINEX2 PLAINEX3 PLAINEX4 PLAINEX5 PLAINEX6 PLAINEX7 PLAINEXC PLAINEXS PLAINEXN PLAINEXP PLAINEXQ PLAINEXG PLAINEXZ PLAINEXM PLAINEXV PLAINEHO PLAINEOO PLAINEHP PLAINEOP PLAINEHQ PLAINEOQ PLAINEHH PLAINEOH PLAINEHI PLAINEOI PLAINEHJ PLAINEOJ PLAINEHK PLAINEOK PLAINEHL PLAINEOL PLAINEHM PLAINEOM PLAINEHN PLAINEON PLAINEHA PLAINEOA PLAINEHB PLAINEOB PLAINEHC PLAINEOC PLAINEHD PLAINEOD PLAINEHE PLAINEOE PLAINEHF PLAINEOF PLAINEHG PLAINEOG PLAINEQW PLAINEXF PLAINEXL PLAINEXO PLAINEUA PLAINEUB PLAINEUC PLAINEUD PLAINEUE PLAINEUF PLAINEUG PLAINEUH PLAINEUI PLAINEUJ PLAINEUK PLAINEUL PLAINEUM PLAINEUN PLAINEUO PLAINEUP PLAINEUQ \
	PLAINESA PLAINERA PLAINESB PLAINERB PLAINESC PLAINERC PLAINESD PLAINERD PLAINESE PLAINERE PLAINESF PLAINERF PLAINESG PLAINERG PLAINESH PLAINERH PLAINESI PLAINERI
# prototype des souterrains (docs/souterrains-ste.md) et ses variantes (src/var/SOUTER*.cpp)
SOUTER_VAR := SOUTERXO SOUTERXP SOUTERXQ SOUTERXR SOUTERXM SOUTERXN SOUTERXB SOUTERXC SOUTERXD SOUTERXE SOUTERXF SOUTERXG SOUTERXH SOUTERXI SOUTERXJ SOUTERXK SOUTERXL SOUTERWH SOUTERWI SOUTERWJ SOUTERWD SOUTERWE SOUTERWF SOUTERWG SOUTERWA SOUTERWB SOUTERWC SOUTERDF SOUTERDN SOUTERNM SOUTERNF SOUTERXA SOUTERVA SOUTERQA SOUTERVB SOUTERQB SOUTERVD SOUTERQD SOUTERV3 SOUTERQ3 SOUTERV4 SOUTERQ4 SOUTERV5 SOUTERQ5 SOUTERV6 SOUTERQ6 SOUTERV7 SOUTERQ7 SOUTERV8 SOUTERQ8 SOUTERV9 SOUTERQ9 SOUTERMR SOUTERMW SOUTERMV SOUTERFJ SOUTERMJ SOUTERMI SOUTERMS SOUTERFC SOUTERFP SOUTERFG SOUTERFM SOUTERLZ SOUTERLC SOUTERPZ SOUTERTA SOUTERTO SOUTERTJ SOUTERQE SOUTERPB SOUTERQC SOUTERQY SOUTERQJ SOUTERQF SOUTERQP SOUTERMP SOUTERMC SOUTERJG SOUTERJC SOUTERJD SOUTERJE SOUTERJF SOUTERJA SOUTERJB SOUTERCJ SOUTERCZ SOUTERCY SOUTERCR SOUTERGD SOUTERCU SOUTERCT SOUTERCH SOUTERCO SOUTERN1 SOUTERN2 SOUTERN3 SOUTERF1 SOUTERF2 SOUTERF3 SOUTERF4 SOUTERF5 SOUTERB1 SOUTERB2 SOUTERB3 SOUTERB4 SOUTERB5 SOUTERB6 SOUTERB7 SOUTERT SOUTERC1 SOUTERC2 SOUTERC4 SOUTERC5 SOUTERT6 SOUTERT7 SOUTERF6 SOUTERF7 SOUTERF8 SOUTERF9 SOUTERFA SOUTERB8 SOUTERX SOUTERL1 SOUTERL2 SOUTERL3 SOUTERL4 SOUTERL5 SOUTERL6 SOUTERL7 SOUTERL8 SOUTERC7 SOUTERC8 SOUTERC9 SOUTERB9 SOUTERCA SOUTERCB SOUTERCC SOUTERCD SOUTERLA SOUTERH1 SOUTERH2 SOUTERH3 SOUTERH4 SOUTERH5 SOUTERH6 SOUTERH7 SOUTERH8 SOUTERFR SOUTERT8 SOUTERG1 SOUTERG2 SOUTERG3 SOUTERG4 SOUTERD1 SOUTERE1 SOUTERJ1 SOUTERK1 SOUTERZ1 SOUTERZ2 SOUTERZ3 SOUTERZ4 SOUTERZ5 SOUTERZ6 SOUTERM1 SOUTERM2 SOUTERS0 SOUTERE2 SOUTERE3 SOUTERA6 SOUTERO6 SOUTERA5 SOUTERO5 SOUTERA4 SOUTERO4 SOUTERA3 SOUTERO3 SOUTERA2 SOUTERO2 SOUTERA1 SOUTERO1 SOUTERP8 SOUTERP7 SOUTERP6 SOUTERP5 SOUTERP4 SOUTERP3 SOUTERP2 SOUTERP1 SOUTERPR SOUTERQ1 SOUTERQ2 SOUTERV2 SOUTERJZ SOUTERJR SOUTERJU SOUTERJV SOUTERM3 SOUTERKB SOUTERKC SOUTERKA SOUTERK9 SOUTERK8 SOUTERK7 SOUTERK6 SOUTERK5 SOUTERK4 SOUTERK3 SOUTERK2 SOUTERR1 SOUTERU1 SOUTERY2 SOUTERY1 SOUTERI1 SOUTERX1 SOUTERV1 SOUTERW2 SOUTERW1
BEAST_VAR := BEASTL BEAST1DQ BEAST1DR BEAST1DT BEAST1DJ BEAST1DM BEAST1DP BEASTZM BEAST1ML BEAST1MU BEAST1MR BEAST1MQ BEAST1MG BEAST4G BEAST1MO BEASTN4 BEAST1MN BEAST1MZ BEAST1MX BEAST1MY BEAST1MW BEAST1MV BEASTZRI BEAST1MS BEAST1MF BEAST1MP BEASTZRG BEASTZEG BEASTZUG BEASTZRH BEASTZEH BEASTZUH BEASTZEA BEASTZEB BEASTZEC BEASTZED BEASTZEE BEASTZEF BEASTZRA BEASTZRB BEASTZRC BEASTZRD BEASTZRE BEASTZRF BEASTZUA BEASTZUB BEASTZUC BEASTZUD BEASTZUE BEASTZUF BEAST1MD BEAST1MH BEAST1MI BEAST1MC BEAST1MK BEAST1MT BEAST1MA BEAST1MM BEAST1M BEAST1MJ BEASTMR BEASTPM BEASTAM BEASTCM BEASTJM BEASTFM BEASTPF BEASTPT BEASTPB BEASTPS BEASTPX BEASTMM BEASTPU BEASTT BEASTTE BEASTC1 BEASTC2 BEASTC3 BEASTT2 BEASTTP BEASTT0 BEASTI BEASTWL BEASTX BEASTS0 BEASTM BEASTA BEASTMJ BEASTQ BEASTW
# ecrans de chargement (make_ecrans.py CHARG_ECRANS)
CHARG_BIN := CHMARAIS.BIN CHPUITE.BIN CHPUITC.BIN CHPUITS.BIN CHARBRE.BIN CHARBRS.BIN CHCHATE.BIN CHCHATT.BIN CHCHATS.BIN CHJETS.BIN
INTRO_PCS := PSY.PCS REFL.PCS TITRE.PCS TABLEAU.PCS
PROGS := $(HD)/BEASTSTE.PRG $(BEAST_VAR:%=$(HD)/%.PRG) $(INTRO_PCS:%=$(HD)/%) $(HD)/CRANE.BIN $(HD)/TITREL.BIN $(CHARG_BIN:%=$(HD)/%) $(HD)/SONINTRO.BIN $(HD)/SONINTRO.COR $(HD)/SONFIN.BIN $(HD)/SONFIN.COR $(HD)/PCSCAL.PRG $(HD)/PCSCALM.PRG $(HD)/BENCHC.PRG $(HD)/PLAINE.PRG $(PLAINE_VAR:%=$(HD)/%.PRG) $(HD)/PLAINE.BIN $(HD)/PLAINE4.BIN $(HD)/PLAINE6.BIN $(HD)/PLAINF6.BIN $(HD)/PLAINF8.BIN $(HD)/SONTEST.PRG $(HD)/SONTEST6.PRG $(HD)/SONTESTL.PRG $(HD)/SONTESTM.PRG $(HD)/SONTESTX.PRG $(HD)/SONTESTB.PRG $(HD)/SONTESTD.PRG $(HD)/SONTESTE.PRG $(HD)/SONTESTP.PRG $(HD)/SONTESTQ.PRG $(HD)/SONTESTR.PRG $(HD)/SONTESTS.PRG $(HD)/SONTESTU.PRG $(HD)/SONTESTV.PRG $(HD)/SONPLAIN.BIN $(HD)/SONPL1M.BIN $(HD)/SONPU1M.BIN $(HD)/SONCH1M.BIN $(HD)/SONJE1M.BIN $(HD)/SONIN1M.BIN $(HD)/SONPLAIN.COR $(HD)/PLAINV8.BIN $(HD)/PLAINV12.BIN $(HD)/PLAINM8.BIN $(HD)/PLAINQ8.BIN $(HD)/PLAIN1M.BIN $(HD)/PLAIN1MB.BIN $(HD)/SOUTER.OVL $(HD)/OBJ1M.BIN $(HD)/OBJ1M4.BIN $(HD)/OBJF1M.BIN $(HD)/OBJF1M4.BIN $(HD)/PLFIN1M.BIN $(HD)/FONDH1M.BIN $(HD)/DISQUE.BIN $(HD)/BEAST1M.D1 $(HD)/BEAST1M.D2 $(HD)/BEAST1M.D3 $(HD)/OBJETS.BIN $(HD)/OBJFIN.BIN $(HD)/FELIC.BIN $(HD)/TABL16.BIN \
	$(HD)/SOUTER.PRG $(SOUTER_VAR:%=$(HD)/%.PRG) $(HD)/SOUTER.BIN $(HD)/SOUTER6.BIN $(HD)/SOUTERR6.BIN $(HD)/CHATEAU.BIN $(HD)/JETPACK.BIN $(HD)/SOUTR1M.BIN $(HD)/CHAT1M.BIN $(HD)/JET1M.BIN $(HD)/SOUTNR6.BIN $(HD)/SONPUITS.BIN $(HD)/SONPUITS.COR $(HD)/SONCHAT.BIN $(HD)/SONCHAT.COR $(HD)/SONJET.BIN $(HD)/SONJET.COR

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

$(HD)/BEASTSTE.PRG: $(BUILD_DIR)/src/beast.prg
	@mkdir -p $(HD)
	cp $< $@

# jeu complet (src/beast.cpp = plaine.cpp + src/ecrans.inl) : ecran du materiel, intro, ecran de titre, fin de partie
$(BUILD_DIR)/src/beast.o: src/plaine.cpp src/jeu.inl src/ecrans.inl build/data/plaine.h build/data/objets.h \
	build/data/ecrans.h build/data/titre.h build/data/finale.h src/finale.inl

# variantes du jeu complet (src/var/BEAST*.cpp)
$(HD)/BEAST%.PRG: $(BUILD_DIR)/src/var/BEAST%.prg
	cp $< $@
$(BEAST_VAR:%=$(BUILD_DIR)/src/var/%.o): src/plaine.cpp src/jeu.inl src/ecrans.inl build/data/plaine.h build/data/objets.h \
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
# (tools-py/compacte_prg.py)
.PHONY: disquettes
disquettes: build/disquettes/BEAST1M1.ST
build/disquettes/BEAST1M.PRG: $(HD)/BEAST1M.PRG tools-py/compacte_prg.py src/lzm.s build/lzm
	@mkdir -p '$(@D)'
	$(PY) tools-py/compacte_prg.py $< $@
build/disquettes/BEAST1M1.ST: build/disquettes/BEAST1M.PRG tools-py/disquettes.py $(PROGS)
	$(PY) tools-py/disquettes.py build/disquettes:$(HD) build/disquettes
$(HD)/DISQUE.BIN: build/data/DISQUE.BIN
	cp $< $@
$(HD)/BEAST1M.D1 $(HD)/BEAST1M.D2 $(HD)/BEAST1M.D3:
	@mkdir -p '$(@D)'
	touch $@

$(HD)/%.PCS: build/data/%.PCS tools-py/compacte.py build/lzm
	$(PY) tools-py/compacte.py brut $< $@

# musiques de l'intro et de la fin de partie (banques de beast-falcon, make_assets.py son)
$(HD)/SONINTRO.BIN: $(FALCON_DATA)/son_intro.bin
	cp $< $@
$(HD)/SONINTRO.COR: $(FALCON_DATA)/son_intro_patch.bin
	cp $< $@
$(HD)/SONFIN.BIN: $(FALCON_DATA)/son_fin.bin
	cp $< $@
$(HD)/SONFIN.COR: $(FALCON_DATA)/son_fin_patch.bin
	cp $< $@

# banc de mesure des primitives de composition (docs/plaine-ste.md)
# calibration de l'affichage PhotoChrome (src/pcs.s, tools-py/pcs_calibre.py)
$(HD)/PCSCAL.PRG: $(BUILD_DIR)/src/pcscal.prg
	@mkdir -p $(HD)
	cp $< $@

$(HD)/PCSCALM.PRG: $(BUILD_DIR)/src/var/PCSCALM.prg
	cp $< $@

$(BUILD_DIR)/src/var/PCSCALM.o: src/pcscal.cpp

$(HD)/BENCHC.PRG: $(BUILD_DIR)/src/benchc.prg
	@mkdir -p $(HD)
	cp $< $@

$(HD)/PLAINE.PRG: $(BUILD_DIR)/src/plaine.prg
	@mkdir -p $(HD)
	cp $< $@

$(HD)/PLAINE%.PRG: $(BUILD_DIR)/src/var/PLAINE%.prg
	@mkdir -p $(HD)
	cp $< $@

# donnees (python de beast-falcon : tools-py/make_plaine.py lit ses etats et fichiers extraits)
build/data/PLAINE.BIN build/data/plaine.h: tools-py/make_plaine.py
	$(PY) tools-py/make_plaine.py build/data

# trous figes de n pixels au plus (docs/plaine-ste.md)
build/data/PLAINE%.BIN: tools-py/make_plaine.py
	$(PY) tools-py/make_plaine.py build/data $* 0

# trous remplis (couleur du fond la plus frequente de la ligne) dans les groupes d'au plus n trous
build/data/PLAINF%.BIN: tools-py/make_plaine.py
	$(PY) tools-py/make_plaine.py build/data 0 $*

# idem, seulement dans le feuillage (bords de tronc composes ; trous isoles figes, seuil 6)
build/data/PLAINV%.BIN: tools-py/make_plaine.py
	$(PY) tools-py/make_plaine.py build/data 6 $* 1

# idem, mais dans le ciel (lignes 0-96) tous les trous ; feuillage seul devant les montagnes
build/data/PLAINM%.BIN: tools-py/make_plaine.py
	$(PY) tools-py/make_plaine.py build/data 6 $* 97

# donnees du jeu compressees sur le disque (tools-c/lzm.c ; versions decalees du fond retirees, recalculees au
# chargement : tools-py/compacte.py, src/fichier.h, docs/fichiers-ste.md) ; les fichiers des variantes de test restent
# tels quels (lus de la meme facon)
build/lzm: tools-c/lzm.c
	cc -O2 -o $@ $<
$(HD)/PLAINM8.BIN: build/data/PLAINM8.BIN tools-py/compacte.py build/lzm
	$(PY) tools-py/compacte.py plaine $< $@
# essai de la version 1 Mo : fond reduit a 4 versions (plaine.cpp -DFOND_V=4, variantes PLAINEY*)
$(HD)/PLAINQ8.BIN: build/data/PLAINM8.BIN tools-py/compacte.py build/lzm
	$(PY) tools-py/compacte.py plaine4 $< $@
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
# (variantes sans bandeau, ENNEMIS 0 : le fond avec ses lignes 0-21)
$(HD)/PLAIN1MB.BIN: build/data/PLAINM8.BIN tools-py/compacte.py build/lzm
	$(PY) tools-py/compacte.py plaine1mb $< $@
$(HD)/SOUTERR6.BIN $(HD)/CHATEAU.BIN $(HD)/JETPACK.BIN: $(HD)/%.BIN: build/data/%.BIN tools-py/compacte.py build/lzm
	$(PY) tools-py/compacte.py souter $< $@
# version 1 Mo des souterrains (souter.cpp -DSOUTER_1M) : fond en une version, sans code compile
$(HD)/SOUTR1M.BIN: build/data/SOUTERR6.BIN build/data/souter_zones.bin tools-py/compacte.py build/lzm
	$(PY) tools-py/compacte.py souter1m $< $@
$(HD)/CHAT1M.BIN: build/data/CHATEAU.BIN build/data/chateau.h tools-py/compacte.py build/lzm
	$(PY) tools-py/compacte.py souter1m $< $@
$(HD)/JET1M.BIN: build/data/JETPACK.BIN build/data/chateau.h build/data/souter.h tools-py/compacte.py build/lzm
	$(PY) tools-py/compacte.py souter1m $< $@
# (version disquettes : aussi les ecrans de chargement, le crane et l'ecran de fin du jeu, compresses : lus par
# lire_dans, src/ecrans.inl)
$(HD)/OBJETS.BIN $(HD)/OBJFIN.BIN $(HD)/TITREL.BIN $(HD)/CRANE.BIN $(HD)/FELIC.BIN $(HD)/TABL16.BIN $(CHARG_BIN:%=$(HD)/%): $(HD)/%.BIN: build/data/%.BIN tools-py/compacte.py build/lzm
	$(PY) tools-py/compacte.py brut $< $@

$(HD)/%.BIN: build/data/%.BIN
	cp $< $@

$(BUILD_DIR)/src/plaine.o $(PLAINE_VAR:%=$(BUILD_DIR)/src/var/%.o): src/plaine.cpp src/jeu.inl build/data/plaine.h build/data/objets.h

# moteur des souterrains dans le jeu complet : src/souter.cpp sans programme principal (src/souter_mod.h), lie aux seuls
# programmes BEAST
# version 1 Mo : moteur des souterrains en module charge a la demande (src/souter_ovl.h) : SOUTER.OVL (format PRG,
# point d'entree src/ovl_debut.s en tete), les routines sans etat liees avec lui
OVL_OBJ := $(BUILD_DIR)/src/ovl_debut.o $(BUILD_DIR)/src/souter_ovl.o $(BUILD_DIR)/src/compo_sout.o $(BUILD_DIR)/src/objets.o \
	$(BUILD_DIR)/src/lzm.o $(BUILD_DIR)/src/ovl_libc.o
$(BUILD_DIR)/src/souter_ovl.o: src/souter_ovl.cpp src/souter_ovl.h src/souter.cpp src/arbre.inl src/chateau.inl src/jetpack.inl \
	src/souter_mod.h build/data/souter.h build/data/chateau.h build/data/souter_tour.h
$(HD)/SOUTER.OVL: $(OVL_OBJ)
	$(LINK) -nostdlib -nostartfiles $(CODEGENFLAGS) -Wl,-Map,$(BUILD_DIR)/src/SOUTER_OVL.map -Wl,-s $(LDOPTS) $(LIBPATHS) \
		$(OVL_OBJ) -lgcc -o $(BUILD_DIR)/src/SOUTER_OVL.tos	# (pas SOUTER.tos : souter.tos de SOUTER.PRG, disque insensible a la casse)
	cp $(BUILD_DIR)/src/SOUTER_OVL.tos $@
# modules de test (joystick scripte : src/var/SOUTOVL*.cpp) pour les variantes BEAST1M* (OVL_FICHIER)
OVL_VAR := SOUTOVLA SOUTOVLC SOUTOVLJ SOUTOVLM
all: $(OVL_VAR:%=$(HD)/%.OVL)
OVL_COMMUN := $(filter-out $(BUILD_DIR)/src/souter_ovl.o,$(OVL_OBJ))
$(OVL_VAR:%=$(BUILD_DIR)/src/var/%.o): src/souter_ovl.h src/souter.cpp src/arbre.inl src/chateau.inl src/jetpack.inl \
	src/souter_mod.h build/data/souter.h build/data/chateau.h build/data/souter_tour.h
$(HD)/SOUTOVL%.OVL: $(BUILD_DIR)/src/var/SOUTOVL%.o $(OVL_COMMUN)
	$(LINK) -nostdlib -nostartfiles $(CODEGENFLAGS) -Wl,-s $(LDOPTS) $(LIBPATHS) $(OVL_COMMUN) $< -lgcc \
		-o $(BUILD_DIR)/src/var/SOUTOVL$*.tos
	cp $(BUILD_DIR)/src/var/SOUTOVL$*.tos $@

$(BUILD_DIR)/src/souter_mod.o: src/souter_mod.cpp src/souter.cpp src/arbre.inl src/chateau.inl src/jetpack.inl src/souter_mod.h build/data/souter.h build/data/chateau.h build/data/souter_tour.h
# (BEASTPM, BEASTAM, BEASTCM : module a joystick scripte, src/var/SOUTMODP.cpp, SOUTMODA.cpp, SOUTMODC.cpp)
BEAST_MOD := $(filter-out BEASTPM BEASTAM BEASTCM BEASTJM BEASTFM $(PLAINE_1M_VAR),$(BEAST_VAR))	# (1 Mo : SOUTER.OVL)
$(BUILD_DIR)/src/beast.tos $(BEAST_MOD:%=$(BUILD_DIR)/src/var/%.tos): $(BUILD_DIR)/src/souter_mod.o
$(BUILD_DIR)/src/beast.tos $(BEAST_MOD:%=$(BUILD_DIR)/src/var/%.tos): PROJECT_OBJ += $(BUILD_DIR)/src/souter_mod.o
$(BUILD_DIR)/src/var/SOUTMODP.o $(BUILD_DIR)/src/var/SOUTMODA.o $(BUILD_DIR)/src/var/SOUTMODC.o $(BUILD_DIR)/src/var/SOUTMODJ.o $(BUILD_DIR)/src/var/SOUTMODF.o: src/souter.cpp src/arbre.inl src/chateau.inl src/jetpack.inl src/souter_mod.h build/data/souter.h build/data/chateau.h build/data/souter_tour.h
$(BUILD_DIR)/src/var/BEASTPM.tos: $(BUILD_DIR)/src/var/SOUTMODP.o
$(BUILD_DIR)/src/var/BEASTPM.tos: PROJECT_OBJ += $(BUILD_DIR)/src/var/SOUTMODP.o
$(BUILD_DIR)/src/var/BEASTAM.tos: $(BUILD_DIR)/src/var/SOUTMODA.o
$(BUILD_DIR)/src/var/BEASTAM.tos: PROJECT_OBJ += $(BUILD_DIR)/src/var/SOUTMODA.o
$(BUILD_DIR)/src/var/BEASTCM.tos: $(BUILD_DIR)/src/var/SOUTMODC.o
$(BUILD_DIR)/src/var/BEASTCM.tos: PROJECT_OBJ += $(BUILD_DIR)/src/var/SOUTMODC.o
$(BUILD_DIR)/src/var/BEASTJM.tos: $(BUILD_DIR)/src/var/SOUTMODJ.o
$(BUILD_DIR)/src/var/BEASTJM.tos: PROJECT_OBJ += $(BUILD_DIR)/src/var/SOUTMODJ.o
$(BUILD_DIR)/src/var/BEASTFM.tos: $(BUILD_DIR)/src/var/SOUTMODF.o
$(BUILD_DIR)/src/var/BEASTFM.tos: PROJECT_OBJ += $(BUILD_DIR)/src/var/SOUTMODF.o

# prototype des souterrains
$(HD)/SOUTER.PRG: $(BUILD_DIR)/src/souter.prg
	@mkdir -p $(HD)
	cp $< $@
$(HD)/SOUTER%.PRG: $(BUILD_DIR)/src/var/SOUTER%.prg
	cp $< $@
# version 1 Mo des souterrains : jumelles des variantes figees (SOUTER_1M, scripts/jumelles1m.sh), comparees au pixel
# pres aux originales
SOUT1M_BASE := XO XP XQ XR XM XN XB XC XD XE XF XG XH XI XJ XK XL WH WI WJ WD WE WF WG WA WB WC C9 CA CB CD O1 O2 O3 O4 O5 O6 B9 L8 N1 N2 N3 FR V3 V4 V5 V6 V7 V8 V9 VA VB
SOUT1M_VAR := $(SOUT1M_BASE:%=SOUT1M%) $(SOUT1M_BASE:%=SOUTFC%) SOUT1MMJ SOUT1MMC SOUT1MMK SOUT1MMO SOUT1MZC SOUT1MZF SOUT1MZG SOUT1MZH SOUT1MZJ SOUT1MZM SOUT1MZR SOUT1MFP
all: $(SOUT1M_VAR:%=$(HD)/%.PRG)
$(HD)/SOUT1M%.PRG: $(BUILD_DIR)/src/var/SOUT1M%.prg
	cp $< $@
$(HD)/SOUTFC%.PRG: $(BUILD_DIR)/src/var/SOUTFC%.prg
	cp $< $@
$(SOUT1M_VAR:%=$(BUILD_DIR)/src/var/%.o): src/souter.cpp src/arbre.inl src/chateau.inl src/jetpack.inl build/data/souter.h \
	build/data/chateau.h build/data/souter_tour.h
build/data/SOUTER.BIN build/data/souter.h build/data/souter_tour.h: tools-py/make_souter.py tools-py/make_plaine.py
	$(PY) tools-py/make_souter.py build/data
# images non recadrees (comparaison du recadrage : SOUTERA1-A6)
# chateau (zones 5-7) : donnees pour le moteur des souterrains
build/data/CHATEAU.BIN build/data/JETPACK.BIN build/data/chateau.h build/data/chateau_zones.bin: tools-py/make_souter.py tools-py/make_plaine.py
	$(PY) tools-py/make_souter.py --chateau build/data
build/data/nr/SOUTERR6.BIN: tools-py/make_souter.py tools-py/make_plaine.py
	SOUTER_RECADRE=0 $(PY) tools-py/make_souter.py build/data/nr R6
$(HD)/SOUTNR6.BIN: build/data/nr/SOUTERR6.BIN
	cp $< $@
# trous remplis de n pixels au plus (sans le scintillement des trous figes)
build/data/SOUTERR%.BIN: tools-py/make_souter.py tools-py/make_plaine.py
	$(PY) tools-py/make_souter.py build/data R$*
# trous figes de n pixels au plus
build/data/SOUTER%.BIN: tools-py/make_souter.py tools-py/make_plaine.py
	$(PY) tools-py/make_souter.py build/data $*
$(BUILD_DIR)/src/souter.o $(SOUTER_VAR:%=$(BUILD_DIR)/src/var/%.o): src/souter.cpp src/arbre.inl src/chateau.inl src/jetpack.inl build/data/souter.h build/data/chateau.h build/data/souter_tour.h

# objets (heros, ennemis, creatures...) : images pour le Blitter et tables (make_objets.py)
build/data/OBJETS.BIN build/data/objets.h: tools-py/make_objets.py tools-py/make_plaine.py
	$(PY) tools-py/make_objets.py build/data
# zone 10, la plaine finale : memes objets dans sa palette, ses ennemis, squelettes (make_objets.py --finale)
build/data/OBJFIN.BIN build/data/finale.h: tools-py/make_objets.py tools-py/make_plaine.py
	$(PY) tools-py/make_objets.py --finale build/data

# essai du son (docs/son-ste.md) ; banque son de la plaine : faite par beast-falcon (make_assets.py son)
$(HD)/SONTEST.PRG: $(BUILD_DIR)/src/sontest.prg
	cp $< $@

$(BUILD_DIR)/src/var/SONTEST6.o $(BUILD_DIR)/src/var/SONTESTL.o $(BUILD_DIR)/src/var/SONTESTM.o $(BUILD_DIR)/src/var/SONTESTX.o \
	$(BUILD_DIR)/src/var/SONTESTB.o $(BUILD_DIR)/src/var/SONTESTD.o $(BUILD_DIR)/src/var/SONTESTE.o \
	$(BUILD_DIR)/src/var/SONTESTP.o $(BUILD_DIR)/src/var/SONTESTQ.o $(BUILD_DIR)/src/var/SONTESTR.o $(BUILD_DIR)/src/var/SONTESTS.o \
	$(BUILD_DIR)/src/var/SONTESTU.o $(BUILD_DIR)/src/var/SONTESTV.o: src/sontest.cpp

$(HD)/SONTEST%.PRG: $(BUILD_DIR)/src/var/SONTEST%.prg
	cp $< $@

# version 1 Mo : banque de la plaine a mi-frequence (tools-py/son_demi.py ; memes corrections SONPLAIN.COR)
$(HD)/SONPL1M.BIN: $(HD)/SONPLAIN.BIN tools-py/son_demi.py build/lzm
	$(PY) tools-py/son_demi.py $< build/data/SONPL1M.BIN
	build/lzm build/data/SONPL1M.BIN $@ >/dev/null	# (disquette 1 : compresse, ~3 Ko de moins ; lire_fichier)
$(HD)/SONPU1M.BIN: $(HD)/SONPUITS.BIN tools-py/son_demi.py
	$(PY) tools-py/son_demi.py $< $@
$(HD)/SONCH1M.BIN: $(HD)/SONCHAT.BIN tools-py/son_demi.py
	$(PY) tools-py/son_demi.py $< $@
$(HD)/SONJE1M.BIN: $(HD)/SONJET.BIN tools-py/son_demi.py
	$(PY) tools-py/son_demi.py $< $@
$(HD)/SONIN1M.BIN: $(HD)/SONINTRO.BIN tools-py/son_demi.py build/lzm
	$(PY) tools-py/son_demi.py $< build/data/SONIN1M.BIN
	build/lzm build/data/SONIN1M.BIN $@ >/dev/null	# (disquette 1 : compresse, ~3 Ko de moins ; lire_fichier)
$(HD)/SONPLAIN.BIN: $(FALCON_DATA)/son_plaine.bin
	cp $< $@

# banque son des souterrains (beast-falcon : son_puits, morceaux 1-4)
$(HD)/SONPUITS.BIN: $(FALCON_DATA)/son_puits.bin
	cp $< $@

$(HD)/SONPUITS.COR: $(FALCON_DATA)/son_puits_patch.bin
	cp $< $@

# banque son du chateau (beast-falcon : son_chateau, fichier $38698 : morceaux 1-3)
$(HD)/SONCHAT.BIN: $(FALCON_DATA)/son_chateau.bin
	cp $< $@

$(HD)/SONCHAT.COR: $(FALCON_DATA)/son_chateau_patch.bin
	cp $< $@

# banque son du jetpack (beast-falcon : son_jetpack, fichier $386f8)
$(HD)/SONJET.BIN: $(FALCON_DATA)/son_jetpack.bin
	cp $< $@

$(HD)/SONJET.COR: $(FALCON_DATA)/son_jetpack_patch.bin
	cp $< $@

$(HD)/SONPLAIN.COR: $(FALCON_DATA)/son_plaine_patch.bin
	cp $< $@

# sources assembleur du projet (RMAC) ; AGT n'a de regle que pour les siennes
$(OBJ_DIR)/%.o: %.s
	@mkdir -p '$(@D)'
	$(RMAC) $(COMPILERDEFS) -I$(AGTROOT)/agtsys/m68k -o $@ $<

clean-all: clean
	rm -rf $(BUILD_DIR) $(CACHE) $(PROGS)

include $(AGTROOT)/makerules
