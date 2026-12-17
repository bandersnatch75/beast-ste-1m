// ancienne version (jusqu'a V0.5.1), gardee pour comparer : fond ancre, arbres de la foret de gauche et du chateau seuls.
// jeu complet, version 1 Mo (docs/version-1mo.md) : plaine sans premier plan sauf la foret de gauche et le chateau, puits en
// objet, fond ancre, et toutes les reductions de memoire de PLAINE_1M
#define ECRANS 1
#define SANS_ARBRES 3
#define ANCRES { { -32000, 3203, 3203 }, { 13632, 32767, 13632 } }
#define PLAINE_1M
#include "../plaine.cpp"
