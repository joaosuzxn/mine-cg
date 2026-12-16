#include "jogo.h"
#include "mundo/geracao.h"
#include "mundo/fabrica.h"
#include "mundo/mundo.h"
#include "mundo/alteracoes.h"
#include "mundo/luz.h"
#include "mundo/tocha.h"
#include "render/render.h"
#include "render/bloco.h"
#include "entidades/itens.h"
#include "render/camera.h"
#include "mundo/corpo.h"
#include "entidades/jogador.h"

/* ================================================================== */
/* MUNDO                                                              */
/*                                                                    */
/* O cenário: os pedaços e a matriz 3D do mundo, o acesso a ela em    */
/* coordenadas de mundo (que reaplica as alterações do jogador, de   */
/* mundo/alteracoes, a cada pedaço gerado) e a construção da          */
/* árvore, das nuvens e da casinha de vidro. Quem sorteia o terreno é */
/* geracao.c; quem desenha a cena é render.c.                         */
/* ================================================================== */


/* ================================================================== */
/* PEDAÇOS DO MUNDO (semana 12)                                       */
/*                                                                    */
/* Uma matriz infinita não existe. O mundo é dividido em pedaços de   */
/* LADO_PEDACO x LADO_PEDACO colunas, cada um com a sua matriz        */
/* [x][y][z]. Só os pedaços em volta do personagem existem na         */
/* memória, numa tabela; a cada quadro, os que saíram do raio são     */
/* descartados e os que entraram são gerados. Vista de cima, com      */
/* RAIO_PEDACOS = 2 (J é o pedaço do personagem):                     */
/*                                                                    */
/*      .  .  .  .  .                                                 */
/*      .  .  .  .  .       25 pedaços ativos; ao andar para a        */
/*      .  .  J  .  .       direita, a coluna da esquerda sai e uma   */
/*      .  .  .  .  .       nova entra pela direita                   */
/*      .  .  .  .  .                                                 */
/*                                                                    */
/* Um pedaço descartado volta idêntico porque é recalculado pela      */
/* semente. Só o que o jogador MUDOU (blocos quebrados e colocados)   */
/* precisa ser guardado à parte: as alterações (mundo/alteracoes).    */
/* ================================================================== */

/* Tudo o que é estado do mundo mora numa instância só: a tabela dos
   pedaços ativos, o pedaço em geração (onde colocaBloco grava durante
   geraPedaco) e a semente (sobrescrita por argv em main). */
Mundo mundo = {
    .gerando = NULL,
    .semente = SEMENTE_PADRAO
};

/* ------------------------------------------------------------------ */
/* Conversão mundo -> pedaço. O índice do pedaço é a divisão por 16   */
/* arredondada PARA BAIXO; a posição local é o que sobra, 0..15.      */
/*                                                                    */
/*   coluna c     -17   -16    -1     0    15    16                   */
/*   pedaço        -2    -1    -1     0     0     1                   */
/*   local         15     0    15     0    15     0                   */
/*                                                                    */
/* Em C, a divisão inteira arredonda RUMO A ZERO: -1 / 16 dá 0, e as  */
/* colunas -1 e 0 cairiam no mesmo pedaço (coluna duplicada perto da  */
/* origem). Por isso as negativas são tratadas à parte.               */
/* ------------------------------------------------------------------ */

int pedacoDe(int c)
{
#if DEMO_PCG_TRUNCA
    return c / LADO_PEDACO;     /* DEFEITO: trunca rumo a zero */
#else
    return c >= 0 ? c / LADO_PEDACO : (c + 1) / LADO_PEDACO - 1;
#endif
}

int localDe(int c)
{
    int r = c % LADO_PEDACO;    /* em C, -1 % 16 dá -1 */
    return r < 0 ? r + LADO_PEDACO : r;     /* sempre 0..15 */
}

/* Busca o pedaço (px, pz) na tabela; NULL se não está gerado. A busca
   é linear (são poucos); guarda o último achado, que quase sempre é o
   da próxima consulta (blocos vizinhos). */
Pedaco *pedacoEm(int px, int pz)
{
    static int ultimo = 0;
    int i;

    if (mundo.pedacos[ultimo].ativo &&
        mundo.pedacos[ultimo].px == px && mundo.pedacos[ultimo].pz == pz)
        return &mundo.pedacos[ultimo];

    for (i = 0; i < MAX_PEDACOS; i++)
        if (mundo.pedacos[i].ativo && mundo.pedacos[i].px == px && mundo.pedacos[i].pz == pz) {
            ultimo = i;
            return &mundo.pedacos[i];
        }
    return NULL;
}

/* ------------------------------------------------------------------ */
/* Acesso à matriz, sempre em coordenadas de MUNDO. As três funções   */
/* mantêm o nome e a assinatura de antes da semana 12; só passam a    */
/* converter mundo -> pedaço. Assim o resto do jogo (faces ocultas,   */
/* colisão, mira, edição) não precisou mudar.                         */
/* ------------------------------------------------------------------ */

/* 1 se (x, y, z) está num pedaço gerado e dentro da altura */
int dentroDoMundo(int x, int y, int z)
{
    return y >= 0 && y < ALTURA_MUNDO &&
           pedacoEm(pedacoDe(x), pedacoDe(z)) != NULL;
}

/* Grava um bloco. Durante a geração, grava SÓ no pedaço em geração e
   ignora o que cai fora dele: é o que recorta a copa de uma árvore
   plantada perto da borda (a outra parte aparece quando o vizinho for
   gerado, igual, porque a decisão é determinística). */
void colocaBloco(int tipo, int x, int y, int z)
{
    Pedaco *p;

    if (y < 0 || y >= ALTURA_MUNDO) return;

    if (mundo.gerando) {
        p = mundo.gerando;
        if (x <  p->px * LADO_PEDACO || x >= (p->px + 1) * LADO_PEDACO ||
            z <  p->pz * LADO_PEDACO || z >= (p->pz + 1) * LADO_PEDACO)
            return;                         /* fora do pedaço em geração */
    } else {
        p = pedacoEm(pedacoDe(x), pedacoDe(z));
        if (!p) return;                     /* pedaço não gerado */
        sujaPedacoEVizinhos(p->px, p->pz);  /* edição: regravar o desenho */
        sujaLuzEmVolta(p->px, p->pz);       /* e a luz, que alcança 14 blocos */
    }
    {
        int lx = localDe(x), lz = localDe(z), i;
        if (ehTocha(p->blocos[lx][y][lz])) {    /* tirou tocha: sai da lista (troca pelo último) */
            for (i = 0; i < p->numTochas; i++)
                if (p->tochas[i][0] == lx && p->tochas[i][1] == y && p->tochas[i][2] == lz) {
                    p->numTochas--;
                    p->tochas[i][0] = p->tochas[p->numTochas][0];
                    p->tochas[i][1] = p->tochas[p->numTochas][1];
                    p->tochas[i][2] = p->tochas[p->numTochas][2];
                    break;
                }
        }
        if (ehTocha(tipo) && p->numTochas < MAX_TOCHAS_PEDACO) {
            p->tochas[p->numTochas][0] = (unsigned char)lx;
            p->tochas[p->numTochas][1] = (unsigned char)y;
            p->tochas[p->numTochas][2] = (unsigned char)lz;
            p->numTochas++;
        }
        p->blocos[lx][y][lz] = (unsigned char)tipo;
    }
}

/* Lê um bloco; fora do mundo gerado não há bloco */
int blocoNoMundo(int x, int y, int z)
{
    Pedaco *p;

    if (y < 0 || y >= ALTURA_MUNDO) return VAZIO;
    p = pedacoEm(pedacoDe(x), pedacoDe(z));
    if (!p) return VAZIO;
    return p->blocos[localDe(x)][y][localDe(z)];
}

/* y do bloco mais alto da coluna (sem contar nuvens e plantas), ou -1
   se a coluna está vazia ou o pedaço não está gerado */
int topoDaColuna(int x, int z)
{
    int y;

    for (y = ALTURA_MUNDO - 1; y >= 0; y--) {
        int tipo = blocoNoMundo(x, y, z);
        if (tipo != VAZIO && tipo != NUVEM && !ehPlanta(tipo) &&
            !ehTocha(tipo)) return y;
    }
    return -1;
}

/* ------------------------------------------------------------------ */
/* Árvore no formato do Minecraft, plantada no quadrado (x, z).       */
/* Primeiro descobre a altura do chão ali, para a árvore nascer em    */
/* cima da grama. Depois empilha, a partir do chão:                   */
/*                                                                    */
/*   chao+7          F            1 folha no topo                     */
/*   chao+6       F  F  F         camada 3 x 3                        */
/*   chao+5    F  F  T  F  F      camada 5 x 5, tronco no meio        */
/*   chao+4    F  F  T  F  F      camada 5 x 5, tronco no meio        */
/*   chao+3          T                                                */
/*   chao+2          T                                                */
/*   chao+1          T            tronco: 5 blocos                    */
/*   chao      (grama do mapa)                                        */
/*                                                                    */
/* dx e dz são deslocamentos em relação ao tronco: dx = -2 é dois     */
/* blocos à esquerda, dx = 2 é dois à direita, e assim por diante.    */
/* ------------------------------------------------------------------ */

void arvoreEm(int x, int z)
{
    int chao = alturaDoTerreno(x, z);
    int y, dx, dz;

    /* tronco: mesma posição (x, z), subindo 5 andares */
    for (y = chao + 1; y <= chao + 5; y++)
        colocaBloco(TRONCO, x, y, z);

    /* duas camadas largas de folhas, de 2 para cada lado do tronco */
    for (y = chao + 4; y <= chao + 5; y++)
        for (dx = -2; dx <= 2; dx++)
            for (dz = -2; dz <= 2; dz++)
                if (dx != 0 || dz != 0)     /* pula o centro: ali está o tronco */
                    colocaBloco(FOLHA, x + dx, y, z + dz);

    /* camada menor, de 1 para cada lado; o tronco já acabou, então o
       centro também recebe folha */
    for (dx = -1; dx <= 1; dx++)
        for (dz = -1; dz <= 1; dz++)
            colocaBloco(FOLHA, x + dx, chao + 6, z + dz);

    /* folha do topo, bem em cima do tronco */
    colocaBloco(FOLHA, x, chao + 7, z);
}

/* ------------------------------------------------------------------ */
/* Árvore do WePinky, plantada na coluna (x, z): tronco mais alto que a  */
/* comum, copa larga de FOLHA_ROSA e fitas penduradas sob a borda.      */
/*                                                                      */
/*   topo+1        F F F          3 x 3                                 */
/*   topo       F F F F F         5 x 5, o tronco no meio               */
/*   topo-1  c  F F T F F  c     5 x 5; sob as folhas da borda, os      */
/*           c               c   fitas (c), de 1 a 3 de comprimento     */
/*   h+1..      T                tronco, de h + 1 a topo                */
/*                                                                      */
/* topo = max(h, NIVEL_AGUA) + 4 ou + 5 (sorteado no CANAL_FITA). Em   */
/* água de 1 de fundo (h = NIVEL_AGUA - 1) o tronco sai do fundo e      */
/* atravessa a água. A copa tem raio 2 como a da árvore comum: cabe na  */
/* MARGEM_COPA que geraPedaco já olha além da borda do pedaço, e os     */
/* fitas, que descem da borda dela, também.                             */
/*                                                                      */
/* Vizinho sem estar gerado: tudo aqui sai de alturaDoTerreno e espalha  */
/* (a fita de uma folha da borda decide sozinha, pela posição dela,    */
/* até onde desce); nada lê blocoNoMundo. Assim o pedaço vizinho,      */
/* gerado depois, completa a árvore igual, vindo de qualquer lado.      */
/* ------------------------------------------------------------------ */

void arvoreRosaEm(int x, int z)
{
    int h = alturaDoTerreno(x, z);
    int base = h > NIVEL_AGUA ? h : NIVEL_AGUA;
    int topo = base + 4 + (espalha(x, z, CANAL_FITA) < 0.5f ? 0 : 1);
    int y, dx, dz;

    for (y = h + 1; y <= topo; y++)
        colocaBloco(TRONCO, x, y, z);

    for (y = topo - 1; y <= topo; y++)                  /* duas camadas largas */
        for (dx = -2; dx <= 2; dx++)
            for (dz = -2; dz <= 2; dz++)
                if (dx != 0 || dz != 0)
                    colocaBloco(FOLHA_ROSA, x + dx, y, z + dz);

    for (dx = -1; dx <= 1; dx++)                        /* e a menor, por cima */
        for (dz = -1; dz <= 1; dz++)
            colocaBloco(FOLHA_ROSA, x + dx, topo + 1, z + dz);

    /* fitas sob as folhas da borda da camada de baixo */
    for (dx = -2; dx <= 2; dx++)
        for (dz = -2; dz <= 2; dz++) {
            int xf = x + dx, zf = z + dz, chao, comprimento, k;
            float r;

            if (abs(dx) != 2 && abs(dz) != 2) continue;  /* só a borda */
            r = espalha(xf, zf, CANAL_FITA);
            if (r >= PROB_FITA) continue;
            comprimento = 1 + (int)(r / PROB_FITA * 3.0f);   /* 1 a 3 */
            if (comprimento > 3) comprimento = 3;
            chao = alturaDoTerreno(xf, zf);
            if (chao < NIVEL_AGUA) chao = NIVEL_AGUA;
            for (k = 1; k <= comprimento; k++) {
                if (topo - 1 - k <= chao + 1) break;    /* nem na água nem no chão: sobra uma célula livre */
                colocaBloco(FITA, xf, topo - 1 - k, zf);
            }
        }
}

/* ------------------------------------------------------------------ */
/* Árvore de cogumelo: caule de 5 blocos e chapéu em guarda-chuva,    */
/* plantada na coluna (x, z) do mundo. Vista de lado (C = chapéu,     */
/* | = caule):                                                        */
/*                                                                    */
/*   chao+7           C C C           3 x 3                           */
/*   chao+6        C C C C C C        5 x 5 sem os 4 cantos           */
/*   chao+5        C   |||   C        caule e, nas bordas, chapéu     */
/*   chao+1..+4        |||            (anel externo: 12 blocos que    */
/*                                    fazem a borda descer um andar)  */
/*                                                                    */
/* O raio do chapéu é 2, igual ao da copa: cabe na MARGEM_COPA que o  */
/* passo 3 de geraPedaco já olha além da borda do pedaço.             */
/* ------------------------------------------------------------------ */

void cogumeloEm(int x, int z)
{
    int chao = alturaDoTerreno(x, z);
    int y, dx, dz;

    for (y = chao + 1; y <= chao + 5; y++)
        colocaBloco(CAULE_COGUMELO, x, y, z);

    for (dx = -2; dx <= 2; dx++)
        for (dz = -2; dz <= 2; dz++) {
            int canto = abs(dx) == 2 && abs(dz) == 2;
            int anel  = abs(dx) == 2 || abs(dz) == 2;

            if (canto) continue;                            /* sem os cantos */
            colocaBloco(CHAPEU_COGUMELO, x + dx, chao + 6, z + dz);
            if (anel)                                       /* borda desce */
                colocaBloco(CHAPEU_COGUMELO, x + dx, chao + 5, z + dz);
        }

    for (dx = -1; dx <= 1; dx++)
        for (dz = -1; dz <= 1; dz++)
            colocaBloco(CHAPEU_COGUMELO, x + dx, chao + 7, z + dz);
}

/* ------------------------------------------------------------------ */
/* Os gigantes do WePinky, de raio 1, sobre o centro (x, z):          */
/*                                                                    */
/*   batom:   +7    v          frasco:  +7   p p p    tampa           */
/*            +6    v v                 +6     o      gargalo         */
/*            +5  v v v                 +5   p p p                    */
/*            +4  o o o                 +4   V ~ V    vidro com       */
/*            +3  o o o                 +3   V ~ V    perfume dentro  */
/*            +2  p p p                 +2   V ~ V                    */
/*            +1  p p p                 +1   p p p                    */
/*                                                                    */
/* (v bastão de cera, cortado em bisel; o dourado; p plástico rosa).  */
/* O pé de cada coluna desce até o terreno dela, que pode ser mais    */
/* baixo que o do centro.                                             */
/* ------------------------------------------------------------------ */

void batomGiganteEm(int x, int z, int chao)
{
    int dx, dz, y;

    for (dx = -1; dx <= 1; dx++)
        for (dz = -1; dz <= 1; dz++) {
            for (y = alturaDoTerreno(x + dx, z + dz) + 1; y <= chao && chao < NIVEL_AGUA + 3; y++)
                colocaBloco(PLASTICO_ROSA, x + dx, y, z + dz);
            for (y = 1; y <= 2; y++) colocaBloco(PLASTICO_ROSA, x + dx, chao + y, z + dz);
            for (y = 3; y <= 4; y++) colocaBloco(DOURADO, x + dx, chao + y, z + dz);
            for (y = 5; y <= 6 - dx; y++)               /* o bisel: um lado mais alto que o outro */
                if (dx == 0 || dz == 0) colocaBloco(BASTAO, x + dx, chao + y, z + dz);
        }
}

void frascoGiganteEm(int x, int z)
{
    int chao = alturaDoTerreno(x, z), dx, dz, y;

    for (dx = -1; dx <= 1; dx++)
        for (dz = -1; dz <= 1; dz++) {
            for (y = alturaDoTerreno(x + dx, z + dz) + 1; y <= chao + 1; y++)
                colocaBloco(PLASTICO_ROSA, x + dx, y, z + dz);
            for (y = chao + 2; y <= chao + 4; y++)
                colocaBloco(dx == 0 && dz == 0 ? AGUA : VIDRO, x + dx, y, z + dz);
            colocaBloco(PLASTICO_ROSA, x + dx, chao + 5, z + dz);
            colocaBloco(PLASTICO_ROSA, x + dx, chao + 7, z + dz);
        }
    colocaBloco(DOURADO, x, chao + 6, z);
}

/* ------------------------------------------------------------------ */
/* Nuvem: uma placa retangular de blocos brancos, sempre na altura    */
/* y = ALTURA_NUVEM, como as nuvens achatadas do Minecraft.           */
/*   (x, z)    canto da nuvem no mapa                                 */
/*   largura   quantos blocos ela ocupa em x                          */
/*   fundo     quantos blocos ela ocupa em z                          */
/* Exemplo: nuvemEm(1, 2, 5, 3) ocupa x de 1 a 5 e z de 2 a 4.        */
/* ------------------------------------------------------------------ */

void nuvemEm(int x, int z, int largura, int fundo)
{
    int dx, dz;

    for (dx = 0; dx < largura; dx++)
        for (dz = 0; dz < fundo; dz++)
            colocaBloco(NUVEM, x + dx, ALTURA_NUVEM, z + dz);
}

/* ------------------------------------------------------------------ */
/* Casinha de vidro, oca, com 4 x 4 blocos de base e o canto em       */
/* (x, z). Serve para mostrar a semitransparência: de fora, vê-se o   */
/* terreno através dela; de dentro, o mundo em volta. Vista de cima,  */
/* em cada andar das paredes (V vidro, . vazio, P porta):             */
/*                                                                    */
/*   z           V  V  V  V                                           */
/*   z+1         V  .  .  V                                           */
/*   z+2         V  .  .  V                                           */
/*   z+3         V  P  V  V      parede virada para +z, para o        */
/*               x        x+3    personagem, que começa mais à frente */
/*                                                                    */
/* As paredes vão de chao+1 a chao+3 e o telhado, inteiro, fica em    */
/* chao+4. A porta tem 1 bloco de largura e 2 de altura, para o       */
/* personagem (1.8 de altura) passar.                                 */
/*                                                                    */
/* Semana 12: o terreno agora vem do ruído e não é plano. O chão da   */
/* casinha é a coluna mais alta da base 4 x 4; as mais baixas são     */
/* completadas com terra até ele, e o espaço de dentro é esvaziado    */
/* (uma flor ou folha gerada ali ficaria presa no vidro).             */
/* ------------------------------------------------------------------ */

void casinhaEm(int x, int z)
{
    int chao = 0;
    int y, dx, dz;

    for (dx = 0; dx < 4; dx++)              /* chão = a coluna mais alta */
        for (dz = 0; dz < 4; dz++) {
            int h = alturaDoTerreno(x + dx, z + dz);
            if (h > chao) chao = h;
        }
    if (chao < NIVEL_AGUA) chao = NIVEL_AGUA;   /* nunca debaixo d'água */

    for (dx = 0; dx < 4; dx++)
        for (dz = 0; dz < 4; dz++) {
            for (y = alturaDoTerreno(x + dx, z + dz) + 1; y < chao; y++)
                colocaBloco(TERRA, x + dx, y, z + dz);  /* completa o desnível */
            colocaBloco(GRAMA, x + dx, chao, z + dz);
            for (y = chao + 1; y <= chao + 4; y++)
                colocaBloco(VAZIO, x + dx, y, z + dz);  /* esvazia por dentro */
        }

    for (y = chao + 1; y <= chao + 3; y++)
        for (dx = 0; dx < 4; dx++)
            for (dz = 0; dz < 4; dz++)
                if (dx == 0 || dx == 3 || dz == 0 || dz == 3)   /* só o perímetro */
                    colocaBloco(VIDRO, x + dx, y, z + dz);

    for (dx = 0; dx < 4; dx++)              /* telhado */
        for (dz = 0; dz < 4; dz++)
            colocaBloco(VIDRO, x + dx, chao + 4, z + dz);

    colocaBloco(VAZIO, x + 1, chao + 1, z + 3);     /* porta */
    colocaBloco(VAZIO, x + 1, chao + 2, z + 3);
}

/* ------------------------------------------------------------------ */
/* O cenário fixo de antes da semana 12, perto do ponto inicial: a    */
/* casinha de vidro, a fogueira e as duas nuvens. É chamado na        */
/* geração de TODO pedaço, mas colocaBloco recorta o que cai fora do  */
/* pedaço em geração, então cada parte aparece só no pedaço dela.     */
/* ------------------------------------------------------------------ */

static void cenarioFixo(void)
{
    int y, h = alturaDoTerreno(10, 10);

    casinhaEm(4, 7);                        /* à esquerda de onde o personagem começa */

    for (y = h + 1; y <= h + 8; y++)        /* lugar livre para a fogueira */
        colocaBloco(VAZIO, 10, y, 10);      /* (desenhaFogo), sem árvore ou flor */

    nuvemEm(1, 2, 5, 3);                    /* duas nuvens perto do início */
    nuvemEm(10, 0, 4, 2);
}

/* ------------------------------------------------------------------ */
/* Gera o pedaço (px, pz) na entrada p da tabela:                     */
/*                                                                    */
/*   1. zera a matriz e marca p como o pedaço em geração;             */
/*   2. as 16 x 16 colunas do terreno, com coordenadas de MUNDO       */
/*      (px * 16 + lx). Com as locais (lx, 0..15), todos os pedaços   */
/*      sairiam iguais;                                               */
/*   3. a vegetação (árvores, cogumelos, flores), olhando também 2   */
/*      colunas ALÉM da borda: a copa e o chapéu têm raio 2, e uma    */
/*      árvore plantada no vizinho pode ter folhas dentro deste       */
/*      pedaço. colocaBloco grava só o que cai dentro;                */
/*   4. a fábrica da região, se passar por aqui, e o cenário fixo     */
/*      perto do início;                                              */
/*   5. as alterações do jogador que caem neste pedaço.               */
/* ------------------------------------------------------------------ */

#define MARGEM_COPA 2               /* raio da copa da árvore (arvoreEm e arvoreRosaEm) */

void geraPedaco(Pedaco *p, int px, int pz)
{
    int x0 = px * LADO_PEDACO, z0 = pz * LADO_PEDACO;
    int lx, y, lz;

    for (lx = 0; lx < LADO_PEDACO; lx++)                    /* 1 */
        for (y = 0; y < ALTURA_MUNDO; y++)
            for (lz = 0; lz < LADO_PEDACO; lz++)
                p->blocos[lx][y][lz] = VAZIO;
    p->px = px;
    p->pz = pz;
    p->numTochas = 0;                   /* a lista é refeita por colocaBloco */
    memset(p->luz, 0, sizeof p->luz);   /* o slot pode ter sido de um pedaço iluminado */
    p->temLuz = 0;
    mundo.gerando = p;

    for (lx = 0; lx < LADO_PEDACO; lx++)                    /* 2 */
        for (lz = 0; lz < LADO_PEDACO; lz++)
            colunaEm(x0 + lx, z0 + lz);

#if !DEMO_PCG_RAND      /* com rand() o relevo não bate com alturaDoTerreno */
    int x, z;
    for (x = x0 - MARGEM_COPA; x < x0 + LADO_PEDACO + MARGEM_COPA; x++)   /* 3 */
        for (z = z0 - MARGEM_COPA; z < z0 + LADO_PEDACO + MARGEM_COPA; z++) {
            int v = vegetacaoEm(x, z);
            if (v == TRONCO)              arvoreEm(x, z);
            else if (v == CAULE_COGUMELO) cogumeloEm(x, z);
            else if (v == FOLHA_ROSA)  arvoreRosaEm(x, z);
            else if (v == VIDRO)          frascoGiganteEm(x, z);
            else if (v == BASTAO)         batomGiganteEm(x, z, alturaDoTerreno(x, z));
            else if (v == PETALAS)  colocaBloco(PETALAS, x, NIVEL_AGUA + 1, z);
            else if (v != VAZIO)          colocaBloco(v, x, alturaDoTerreno(x, z) + 1, z);   /* flores, capim e pincel */
        }
#endif

    constroiFabrica(px, pz);                                /* 4 */
    cenarioFixo();

    reaplicaAlteracoes(px, pz);                                    /* 5 */

    mundo.gerando = NULL;
    p->ativo = 1;
    sujaPedacoEVizinhos(px, pz);    /* o novo e as bordas dos vizinhos */
    sujaLuzEmVolta(px, pz);         /* a luz de tochas alteradas entra nos vizinhos */
}

/* ------------------------------------------------------------------ */
/* A cada quadro: descarta os pedaços que saíram do raio em volta do  */
/* personagem e gera os que entraram. A neblina esconde a borda do    */
/* mundo gerado (ver main).                                           */
/* ------------------------------------------------------------------ */

void atualizaPedacos(void)
{
    int jx = pedacoDe((int)floorf(jogador.corpo.x));   /* pedaço do personagem */
    int jz = pedacoDe((int)floorf(jogador.corpo.z));
    int i, px, pz;

    for (i = 0; i < MAX_PEDACOS; i++)           /* descarta */
        if (mundo.pedacos[i].ativo &&
            (abs(mundo.pedacos[i].px - jx) > RAIO_PEDACOS ||
             abs(mundo.pedacos[i].pz - jz) > RAIO_PEDACOS))
            mundo.pedacos[i].ativo = 0;

    for (px = jx - RAIO_PEDACOS; px <= jx + RAIO_PEDACOS; px++)     /* gera */
        for (pz = jz - RAIO_PEDACOS; pz <= jz + RAIO_PEDACOS; pz++)
            if (!pedacoEm(px, pz))
                for (i = 0; i < MAX_PEDACOS; i++)
                    if (!mundo.pedacos[i].ativo) {
                        geraPedaco(&mundo.pedacos[i], px, pz);
                        break;
                    }
}

/* ------------------------------------------------------------------ */
/* Põe o personagem no início, de pé sobre o chão. A altura vem do    */
/* terreno gerado. Se a coluna inicial for água, árvore ou vidro,     */
/* procura em anéis em volta a primeira coluna de terra firme.        */
/* ------------------------------------------------------------------ */

void posicaoInicial(void)
{
    int cx = (int)floorf(INICIO_X), cz = (int)floorf(INICIO_Z);
    int r, dx, dz;

    jogador.corpo.x = INICIO_X;
    jogador.corpo.z = INICIO_Z;
    jogador.corpo.y = ALTURA_MUNDO - 2.0f;         /* se nada servir, cai do alto */
    jogador.corpo.vy = 0.0f;
    jogador.quedaProtegida = 1;             /* se cair do alto, não se machuca */
    atualizaPedacos();                      /* garante o chão gerado */

#if DEMO_PCG_RAND
    /* nos espetos, começa no topo do mais alto por perto, para ver o
       defeito de cima (no chão, a câmera ficaria presa num poço) */
    {
        int melhor = -1;
        for (dx = -6; dx <= 6; dx++)
            for (dz = -6; dz <= 6; dz++) {
                int y = topoDaColuna(cx + dx, cz + dz);
                if (y > melhor) {
                    melhor = y;
                    jogador.corpo.x = cx + dx + 0.5f;
                    jogador.corpo.y = (float)(y + 1);
                    jogador.corpo.z = cz + dz + 0.5f;
                }
            }
        return;
    }
#endif

    for (r = 0; r <= 6; r++)
        for (dx = -r; dx <= r; dx++)
            for (dz = -r; dz <= r; dz++) {
                int x = cx + dx, z = cz + dz, y, tipo;

                if (abs(dx) != r && abs(dz) != r) continue;     /* só o anel */
                y = topoDaColuna(x, z);
                if (y < 0) continue;
                tipo = blocoNoMundo(x, y, z);
                if (tipo == AGUA || tipo == FOLHA || tipo == FOLHA_ROSA || tipo == TRONCO || tipo == VIDRO ||
                    tipo == CHAPEU_COGUMELO || tipo == CAULE_COGUMELO || tipo == CERCA)
                    continue;
                if (blocoSolido(x, y + 1, z) || blocoSolido(x, y + 2, z))
                    continue;
                jogador.corpo.x = x + 0.5f;
                jogador.corpo.y = (float)(y + 1);
                jogador.corpo.z = z + 0.5f;
                return;
            }
}

/* ------------------------------------------------------------------ */
/* Atalho para as demonstrações da aula (tecla K): leva o personagem  */
/* 4 pedaços (64 blocos) à frente, na direção do olhar, de pé sobre o */
/* chão. Os pedaços de antes saem do raio e são descartados. Com H    */
/* (posicaoInicial) ele volta ao início: o mundo volta igual, porque  */
/* é recalculado pela semente, e as alterações do jogador continuam   */
/* lá. No modo DEMO_PCG_RAND, volta diferente.                        */
/* ------------------------------------------------------------------ */

void saltoDemonstracao(void)
{
    float dx, dy, dz, n;
    int y;

    direcaoDoOlhar(&dx, &dy, &dz);
    n = sqrtf(dx * dx + dz * dz);           /* só a direção horizontal */
    if (n < 0.01f) return;                  /* olhando reto para cima ou baixo */

    jogador.corpo.x += dx / n * 4 * LADO_PEDACO;
    jogador.corpo.z += dz / n * 4 * LADO_PEDACO;
    atualizaPedacos();                      /* gera o chão de destino */

    y = topoDaColuna((int)floorf(jogador.corpo.x), (int)floorf(jogador.corpo.z));
    jogador.corpo.y = y < 0 ? ALTURA_MUNDO - 2.0f : (float)(y + 1);
    jogador.corpo.vy = 0.0f;
    jogador.quedaProtegida = 1;
}

/* ------------------------------------------------------------------ */
/* Começo do jogo: gera os pedaços em volta do início, põe o          */
/* personagem no chão e solta os itens iniciais para recolher.        */
/* ------------------------------------------------------------------ */

void iniciaMundo(void)
{
    posicaoInicial();

    /* itens soltos perto do início (semana 8); caem até o chão */
    criaItem(PLANTA, 11.5f, topoDaColuna(11, 10) + 1.05f, 10.5f);  /* muda */
    criaItem(TERRA,  12.5f, topoDaColuna(12, 10) + 1.05f, 10.5f);
    criaItem(MACA,   13.5f, topoDaColuna(13, 10) + 1.05f, 10.5f);
}
