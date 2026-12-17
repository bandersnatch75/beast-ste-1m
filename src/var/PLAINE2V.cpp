// PLAINEXV avec l'herbe et le mur en 2 + 2 plans (essai MUR2P, docs/version-1mo.md) ; PLAINEXV :
// variante de plaine.cpp : profil zone 0 de la plaine 1 Mo (comme PLAINEXZ, avec PLAINE_1M)
#define SANS_ARBRES 3
#define ANCRES { { -32000, 3203, 3203 }, { 13632, 32767, 13632 } }
#define AUTOTEST 3
#define BENCH_TOUR 1
#define PROFIL 1
#define INVINCIBLE 1
#define CAMERA 640
#define BENCH_FIN 10100
#define PLAINE_1M
#define MUR2P 1
#include "../plaine.cpp"
