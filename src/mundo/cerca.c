/* cerca.c — o formato da cerca, numa fonte única
 *
 * Desenho, colisão e mira da cerca leem as caixas daqui, então o que se vê
 * é o que barra e o que a mira acerta. Visto de cima (o poste fica no miolo
 * e cada vizinho ligado ganha um braço até a borda do bloco):
 *
 *            norte (z - 1)
 *          +------+==+------+
 *          |      |  |      |
 *   oeste  |      |P |      |  leste (x + 1)
 *   (x-1)  |======|  |======|
 *          |      |  |      |
 *          +------+==+------+
 *            sul (z + 1)
 *
 * P = poste (0,375 a 0,625); braço = 0,4375 a 0,5625 de largura no desenho
 * (duas travessas, uma alta e uma baixa) ou o poste todo na colisão.
 */
#include "jogo.h"
#include "mundo/cerca.h"
#include "mundo/mundo.h"
#include "mundo/tocha.h"
#include "render/bloco.h"

/* Lista de exclusão explícita (não depende de blocoOpaco; só de ehPlanta, do render):
   a cerca se liga a tudo que é sólido e a outras cercas (a tocha é palito fino:
   não segura a travessa).
   Os tipos 10 a 16 e 19 a 23 (cores do personagem e do zumbi, maçã) nunca
   existem no mundo (ver jogo.h), por isso não estão na lista de exclusão. */
int cercaLigaCom(int tipo)
{
    if (tipo == CERCA) return 1;
    if (tipo <= VAZIO || tipo >= NUM_TIPOS) return 0;
    if (tipo == AGUA || tipo == VIDRO || tipo == FOLHA || tipo == FOLHA_PANTANO ||
        ehPlanta(tipo) || tipo == NUVEM ||
        ehTocha(tipo)) return 0;
    return 1;
}

/* Máscara de LIGA_* com os quatro vizinhos horizontais da cerca em (x, y, z) */
int ligacoesDaCerca(int x, int y, int z)
{
    int m = 0;
    if (cercaLigaCom(blocoNoMundo(x, y, z - 1))) m |= LIGA_NORTE;
    if (cercaLigaCom(blocoNoMundo(x, y, z + 1))) m |= LIGA_SUL;
    if (cercaLigaCom(blocoNoMundo(x + 1, y, z))) m |= LIGA_LESTE;
    if (cercaLigaCom(blocoNoMundo(x - 1, y, z))) m |= LIGA_OESTE;
    return m;
}

static void poeCaixa(CaixaCerca *c, float x0, float y0, float z0,
                     float x1, float y1, float z1)
{
    c->min[0] = x0; c->min[1] = y0; c->min[2] = z0;
    c->max[0] = x1; c->max[1] = y1; c->max[2] = z1;
}

/* Faixa do braço de um lado, da face do poste até a borda do bloco, na
   horizontal: preenche f = {x0, z0, x1, z1}. [e0, e1] é a espessura, no
   eixo perpendicular ao braço (x para norte e sul, z para leste e oeste) */
static void braco(int lado, float e0, float e1, float f[4])
{
    switch (lado) {
    case LIGA_NORTE: f[0] = e0; f[1] = 0.0f;            f[2] = e1; f[3] = CERCA_POSTE_MIN; break;
    case LIGA_SUL:   f[0] = e0; f[1] = CERCA_POSTE_MAX; f[2] = e1; f[3] = 1.0f;            break;
    case LIGA_LESTE: f[0] = CERCA_POSTE_MAX; f[1] = e0; f[2] = 1.0f;            f[3] = e1; break;
    default:         f[0] = 0.0f;            f[1] = e0; f[2] = CERCA_POSTE_MIN; f[3] = e1; break;
    }
}

static const int ladosDaCerca[4] = { LIGA_NORTE, LIGA_SUL, LIGA_LESTE, LIGA_OESTE };

/* Poste mais, para cada ligação, a travessa de baixo e a de cima (1 + 2 por ligação) */
int caixasDeDesenhoDaCerca(int ligacoes, CaixaCerca caixas[MAX_CAIXAS_CERCA])
{
    int n = 0, i;
    poeCaixa(&caixas[n++], CERCA_POSTE_MIN, 0.0f, CERCA_POSTE_MIN,
             CERCA_POSTE_MAX, 1.0f, CERCA_POSTE_MAX);
    for (i = 0; i < 4; i++) {
        float f[4];
        if (!(ligacoes & ladosDaCerca[i])) continue;
        braco(ladosDaCerca[i], CERCA_TRAVESSA_MIN, CERCA_TRAVESSA_MAX, f);
        poeCaixa(&caixas[n++], f[0], CERCA_BAIXA_Y_MIN, f[1], f[2], CERCA_BAIXA_Y_MAX, f[3]);
        poeCaixa(&caixas[n++], f[0], CERCA_ALTA_Y_MIN,  f[1], f[2], CERCA_ALTA_Y_MAX,  f[3]);
    }
    return n;
}

/* Poste mais um braço inteiro por ligação (1 + 1), de y = 0 até a altura dada */
int caixasDeColisaoDaCerca(int ligacoes, float altura, CaixaCerca caixas[MAX_CAIXAS_CERCA])
{
    int n = 0, i;
    poeCaixa(&caixas[n++], CERCA_POSTE_MIN, 0.0f, CERCA_POSTE_MIN,
             CERCA_POSTE_MAX, altura, CERCA_POSTE_MAX);
    for (i = 0; i < 4; i++) {
        float f[4];
        if (!(ligacoes & ladosDaCerca[i])) continue;
        braco(ladosDaCerca[i], CERCA_POSTE_MIN, CERCA_POSTE_MAX, f);
        poeCaixa(&caixas[n++], f[0], 0.0f, f[1], f[2], altura, f[3]);
    }
    return n;
}
