#include "jogo.h"
#include "mundo/alteracoes.h"
#include "mundo/mundo.h"

/* ================================================================== */
/* ALTERAÇÕES DO JOGADOR                                              */
/*                                                                    */
/* O terreno, as árvores e as flores voltam iguais ao regerar um      */
/* pedaço, porque saem da semente; o que o jogador quebrou ou         */
/* colocou, não. Por isso só isso é guardado: uma lista de (posição,  */
/* tipo novo), reaplicada no fim de geraPedaco. Guardar só as         */
/* diferenças gasta muito menos memória que guardar os pedaços.       */
/*                                                                    */
/* Achar uma posição na lista percorrendo-a inteira custaria até      */
/* MAX_ALTERACOES comparações por bloco quebrado (uma explosão quebra */
/* uma centena). Uma TABELA DE ESPALHAMENTO resolve: a posição vira   */
/* um número (espalhaPosicao), e esse número diz em que casa da       */
/* tabela procurar. Duas posições podem cair na mesma casa; então se  */
/* olha a próxima, e a seguinte, até achar a posição ou uma casa      */
/* vaga (sondagem linear). Com a tabela sempre pelo menos metade      */
/* vazia, a procura para em poucas casas. Nada é apagado, então a     */
/* sondagem nunca encontra buraco no meio.                            */
/*                                                                    */
/* O limite: com o registro cheio, uma edição nova não teria como ser */
/* lembrada e voltaria sozinha ao regerar o pedaço. Por isso quem     */
/* edita pergunta antes (alteracaoCabe) e, sem lugar, não edita.      */
/* MARGEM_ALTERACOES entradas ficam reservadas para o que cai junto   */
/* de uma edição já aceita (as tochas que perdem o apoio).            */
/* ================================================================== */

Alteracoes alteracoes = { .num = 0, .cheio = 0 };

/* A posição embaralhada num número: multiplicar cada coordenada por um
   primo grande e misturar com ou-exclusivo espalha posições vizinhas
   por casas distantes. Coordenadas negativas viram unsigned sem
   problema (a conta só precisa ser sempre a mesma). */
static unsigned int espalhaPosicao(int x, int y, int z)
{
    return ((unsigned int)x * 73856093u) ^ ((unsigned int)y * 19349663u) ^
           ((unsigned int)z * 83492791u);
}

/* A casa da tabela onde (x, y, z) está ou deveria estar: ou a que
   guarda essa posição, ou a primeira vaga da sondagem. */
static int casaDaPosicao(int x, int y, int z)
{
    int casa = (int)(espalhaPosicao(x, y, z) % TAM_TABELA_ALTERACOES);

    while (alteracoes.tabela[casa] != 0) {
        const Alteracao *a = &alteracoes.lista[alteracoes.tabela[casa] - 1];
        if (a->x == x && a->y == y && a->z == z) break;
        casa = (casa + 1) % TAM_TABELA_ALTERACOES;
    }
    return casa;
}

/* 1 se uma edição em (x, y, z) pode ser lembrada: a posição já está no
   registro (só troca o tipo) ou ainda há lugar além da margem. Na
   primeira recusa, marca o registro como cheio e avisa no terminal. */
int alteracaoCabe(int x, int y, int z)
{
    if (alteracoes.tabela[casaDaPosicao(x, y, z)] != 0) return 1;
    if (alteracoes.num < MAX_ALTERACOES - MARGEM_ALTERACOES) return 1;
    if (!alteracoes.cheio)
        printf("Aviso: limite de %d alteracoes atingido; quebrar e colocar em "
               "lugar novo ficam recusados.\n", MAX_ALTERACOES);
    alteracoes.cheio = 1;
    return 0;
}

/* O mesmo para um conjunto de n posições distintas, de uma vez: cabem se
   as que ainda não estão no registro, somadas às que já há, ficam além da
   margem. Serve a quem tira várias coisas juntas (a corrente de fitas) e
   não pode deixar nenhuma pela metade. Sem lugar, marca cheio e avisa. */
int alteracoesCabem(const int pos[][3], int n)
{
    int i, novas = 0;

    for (i = 0; i < n; i++)
        if (alteracoes.tabela[casaDaPosicao(pos[i][0], pos[i][1], pos[i][2])] == 0) novas++;
    if (alteracoes.num + novas <= MAX_ALTERACOES - MARGEM_ALTERACOES) return 1;
    if (!alteracoes.cheio)
        printf("Aviso: limite de %d alteracoes atingido; quebrar e colocar em "
               "lugar novo ficam recusados.\n", MAX_ALTERACOES);
    alteracoes.cheio = 1;
    return 0;
}

int tipoAlterado(int x, int y, int z)
{
    int indice = alteracoes.tabela[casaDaPosicao(x, y, z)];

    return indice == 0 ? -1 : alteracoes.lista[indice - 1].tipo;
}

/* Registra que (x, y, z) passou a ser tipo; se a posição já foi
   alterada antes, só troca o tipo. Devolve 0 só se não havia lugar
   nem na margem (quem chamou alteracaoCabe antes nunca vê isso). */
int registraAlteracao(int x, int y, int z, int tipo)
{
    int casa = casaDaPosicao(x, y, z);
    Alteracao *a;

    if (alteracoes.tabela[casa] != 0) {
        alteracoes.lista[alteracoes.tabela[casa] - 1].tipo = (unsigned char)tipo;
        return 1;
    }
    if (alteracoes.num >= MAX_ALTERACOES) {
        alteracoes.cheio = 1;
        return 0;
    }
    a = &alteracoes.lista[alteracoes.num];
    a->x = x;  a->y = y;  a->z = z;
    a->tipo = (unsigned char)tipo;
    alteracoes.tabela[casa] = ++alteracoes.num;     /* índice + 1 */
    return 1;
}

/* Passo 5 de geraPedaco: reaplica as alterações que caem no pedaço
   (px, pz), na ordem em que foram feitas. As de outros pedaços são
   puladas aqui mesmo, sem chamar colocaBloco. */
void reaplicaAlteracoes(int px, int pz)
{
    int x0 = px * LADO_PEDACO, z0 = pz * LADO_PEDACO, i;

    for (i = 0; i < alteracoes.num; i++) {
        const Alteracao *a = &alteracoes.lista[i];
        if (a->x < x0 || a->x >= x0 + LADO_PEDACO || a->z < z0 || a->z >= z0 + LADO_PEDACO)
            continue;
        colocaBloco(a->tipo, a->x, a->y, a->z);
    }
}
