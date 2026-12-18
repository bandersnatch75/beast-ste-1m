//======================================================================================================================
//	Version 1 Mo : le moteur des souterrains en module charge a la demande (SOUTER.OVL : souter.cpp compile avec
//	-DSOUTER_MODULE -DSOUTER_OVL, docs/version-1mo.md). Le jeu le lit dans son tas en entrant sous terre (la plaine y est
//	liberee), le reloge (table de relocation du format PRG), puis appelle son point d'entree avec la table ovl_t : ce
//	que le module prend au jeu (son, liste d'affichage, clavier, allocation : un seul etat, celui du jeu). Les routines
//	sans etat (objets.s, lzm.s, compo_sout.s) sont dans le module. Entre deux visites, le jeu garde les donnees et le
//	BSS du module (l'etat des souterrains : objets pris, levier...) et les remet avant l'appel.
//======================================================================================================================
#pragma once

struct passe_t;
struct souter_param_t;

struct ovl_t									// fourni par le jeu
{
	void *(*mem_alloc)(long n);
	void (*mem_rendre)(void *p);				// (le tas repris a partir de p : la fin de la derniere allocation)
	void (*son_init)(u8 *image, const u8 *corrections, long nb, u8 *tampons, long frequence);
	void (*son_vbl)();
	void (*son_musique)(long n);
	void (*son_bruitage)(long code);
	void (*son_fin)();
	void (*son_fondu)();
	void (*liste_vbl)();
	void (*liste_arret)();
	void (*liste_rien)();
	void (*liste_mste)();
	void (*boucle_etalon)(long n);
	u32 (*prof_temps)();
	void (*prof_demarrer)();
	u8 **liste_active;
	u8 *volatile *liste_attente;
	u16 *liste_rythme;
	const u16 **liste_pal0;
	u8 *volatile *liste_armee;
	u32 *liste_hist;
	void **vbl_suite;
	volatile s16 *g_vbl;
	volatile u8 *joy1;
	u8 *key_states;
	u16 *liste_delai;							// (constante en jeu : recopiee dans le module, lue par compo_sout.s)
	u8 *son_tampons;							// (anneau DMA et tables de volume du jeu : src/son.s)
	void **vbl_cmd;								// (releve des commandes a chaque VBL : src/commandes.h)
	bool (*disque_attendre)();					// (version disquettes : src/fichier.h)
	void (*clavier_suivi)();					// (src/clavier.s)
	const u8 *mega_ste;							// (pas de ports joypad : src/joypad.h)
	u16 *liste_tours;							// (comme liste_delai)
	void (*son_attente)();						// (src/son.s : son d'avance dans les temps morts)
	u16 *son_avance_ms;
	void (*son_prep)(u8 *fichier);				// (mixeur prepare)
	void (*son_prep_arret)();
	bool (*disque_lu)();						// (version disquettes : src/fichier.h)
};

struct ovl_exports_t							// fourni par le module
{
	bool (*souterrain)(souter_param_t &p);
	void (*nouvelle_partie)(short bonus);
	bool (*cle2)();
};

#ifdef SOUTER_OVL								// (dans le module : les noms du jeu passent par la table)
extern ovl_t *ovl;
#define mem_alloc (ovl->mem_alloc)
#define mem_rendre (ovl->mem_rendre)
#define son_init (ovl->son_init)
#define son_vbl (ovl->son_vbl)
#define son_musique (ovl->son_musique)
#define son_bruitage (ovl->son_bruitage)
#define son_fin (ovl->son_fin)
#define son_fondu (ovl->son_fondu)
#define son_attente (ovl->son_attente)
#define son_avance_ms (*ovl->son_avance_ms)
#define son_prep (ovl->son_prep)
#define son_prep_arret (ovl->son_prep_arret)
#define disque_lu (ovl->disque_lu)
#define liste_vbl (ovl->liste_vbl)
#define liste_arret (ovl->liste_arret)
#define liste_rien (ovl->liste_rien)
#define liste_mste (ovl->liste_mste)
#define boucle_etalon (ovl->boucle_etalon)
#define prof_temps (ovl->prof_temps)
#define prof_demarrer (ovl->prof_demarrer)
#define liste_active (*ovl->liste_active)
#define liste_attente (*ovl->liste_attente)
#define liste_rythme (*ovl->liste_rythme)
#define liste_pal0 (*ovl->liste_pal0)
#define liste_armee (*ovl->liste_armee)
#define liste_hist (ovl->liste_hist)
#define vbl_suite (*ovl->vbl_suite)
#define vbl_cmd (*ovl->vbl_cmd)
#define disque_attendre (ovl->disque_attendre)
#define g_vbl (*ovl->g_vbl)
#define joy1 (*ovl->joy1)
#define key_states (ovl->key_states)
#define clavier_suivi (ovl->clavier_suivi)
#define bMegaSTE (*ovl->mega_ste)
#endif
