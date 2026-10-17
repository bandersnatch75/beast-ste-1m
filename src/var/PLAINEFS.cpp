// variante de plaine.cpp : profil de la foret de gauche en 1 Mo (fond ancre), a gauche depuis le depart jusqu'a la camera 400 ; un saut toutes les 40 ticks (comparer a PLAINEFG)
#define AUTOTEST 2
#define AUTOTEST_SAUT 40
#define BENCH_TOUR 1
#define PROFIL 1
#define INVINCIBLE 1
#define CAMERA 3100
#define BENCH_DEBUT 400
#define SANS_ARBRES 3
#define ANCRES { { -32000, 3203, 3203 }, { 13632, 32767, 13632 } }
#define PLAINE_1M
#include "../plaine.cpp"
