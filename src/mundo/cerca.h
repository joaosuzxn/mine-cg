/* cerca.h — formato da cerca: com quem ela se liga e as caixas que a compõem */
#ifndef CERCA_H
#define CERCA_H

#include "jogo.h"

#define LIGA_NORTE 1   /* vizinho em z - 1 */
#define LIGA_SUL   2   /* z + 1 */
#define LIGA_LESTE 4   /* x + 1 */
#define LIGA_OESTE 8   /* x - 1 */

/* Caixa alinhada aos eixos, em coordenadas relativas ao canto do bloco (0 a 1) */
typedef struct { float min[3], max[3]; } CaixaCerca;

int cercaLigaCom(int tipo);
int ligacoesDaCerca(int x, int y, int z);
int caixasDeDesenhoDaCerca(int ligacoes, CaixaCerca caixas[MAX_CAIXAS_CERCA]);
int caixasDeColisaoDaCerca(int ligacoes, float altura, CaixaCerca caixas[MAX_CAIXAS_CERCA]);

#endif
