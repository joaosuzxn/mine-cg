#include "jogo.h"
#include "mundo/fabrica.h"
#include "mundo/geracao.h"
#include "mundo/mundo.h"
#include "mundo/alteracoes.h"

/* ================================================================== */
/* FÁBRICA                                                            */
/*                                                                    */
/* Uma construção num mundo sem fim tem o mesmo problema do terreno:  */
/* não dá para guardar onde cada uma está. A saída é a mesma: uma     */
/* função da semente. O mundo é dividido em regiões de LADO_REGIAO    */
/* colunas, e cada região tem no máximo uma fábrica, num ponto        */
/* sorteado entre os que caem em WePinky pleno. Qualquer pedaço       */
/* pergunta à sua região se há fábrica e constrói só a parte dele.    */
/* A fábrica nunca cruza a divisa da região, então basta perguntar a  */
/* uma. Vista de cima (x para a direita, z para baixo):               */
/*                                                                    */
/*      0 1 2 3 . . . . . . . 11 12 13 14 15 16                       */
/*    0 D # # # # # # # # # # #  #  #  #  #  D                        */
/*    1 #                              _  _  #    _ degrau do canal   */
/*    3 #   S e e e e e e e e e  M     ~  ~  #    ~ canal de perfume  */
/*    5                                           (portas em x = 0    */
/*    6     S e e e e e e e e e  M                 e em x = 16, com   */
/*    7                                            ponte no canal)    */
/*    9 #   S e e e e e e e e e  M     ~  ~  #    S saída, e esteira, */
/*   11 #                              _  _  #    M moedor            */
/*   12 D # # # # # # # # # # #  #  #  #  #  D                        */
/* ================================================================== */

#define PASSO_CANDIDATO 6           /* colunas entre dois pontos candidatos */
#define CANDIDATOS_X    7
#define CANDIDATOS_Z    8
#define NUM_CANDIDATOS  (CANDIDATOS_X * CANDIDATOS_Z)
#define TAM_CACHE       64

static int regiaoDe(int c)          /* divisão que arredonda para baixo, como pedacoDe */
{
    return c >= 0 ? c / LADO_REGIAO : (c + 1) / LADO_REGIAO - 1;
}

/* O lugar serve se o centro e os quatro cantos (com a calçada) são pleno
   WePinky: ali o relevo é quase plano e rente à água */
static int lugarServe(int x, int z)
{
    int x1 = x + COMPRIMENTO_FABRICA + CALCADA_FABRICA, z1 = z + LARGURA_FABRICA + CALCADA_FABRICA;

    return fatorWepinky(x + COMPRIMENTO_FABRICA / 2, z + LARGURA_FABRICA / 2) >= 0.98f &&
           fatorWepinky(x - CALCADA_FABRICA, z - CALCADA_FABRICA) >= 0.98f &&
           fatorWepinky(x1, z - CALCADA_FABRICA) >= 0.98f &&
           fatorWepinky(x - CALCADA_FABRICA, z1) >= 0.98f &&
           fatorWepinky(x1, z1) >= 0.98f;
}

/* Percorre os candidatos a partir de um sorteado; o primeiro que serve é o
   lugar. A resposta de cada região fica numa tabela pequena: a vegetação
   pergunta a cada coluna, e refazer o ruído seria caro. */
int fabricaDaRegiao(int rx, int rz, Fabrica *f)
{
    static struct { int usada, rx, rz, tem; unsigned int semente; Fabrica f; } cache[TAM_CACHE];
    int casa = ((rx & 7) << 3) | (rz & 7);

    if (!cache[casa].usada || cache[casa].rx != rx || cache[casa].rz != rz ||
        cache[casa].semente != mundo.semente) {
        int primeiro = (int)(espalha(rx, rz, CANAL_FABRICA) * NUM_CANDIDATOS), k;

        cache[casa].usada = 1;
        cache[casa].rx = rx;  cache[casa].rz = rz;
        cache[casa].semente = mundo.semente;
        cache[casa].tem = 0;
        for (k = 0; k < NUM_CANDIDATOS && !cache[casa].tem; k++) {
            int c = (primeiro + k * 5) % NUM_CANDIDATOS;    /* 5 e 56 sem fator comum: passa por todos */
            int x = rx * LADO_REGIAO + MARGEM_FABRICA + PASSO_CANDIDATO * (c % CANDIDATOS_X);
            int z = rz * LADO_REGIAO + MARGEM_FABRICA + PASSO_CANDIDATO * (c / CANDIDATOS_X);

            if (!lugarServe(x, z)) continue;
            cache[casa].tem = 1;
            cache[casa].f.x = x;  cache[casa].f.z = z;
        }
    }
    if (cache[casa].tem) *f = cache[casa].f;
    return cache[casa].tem;
}

int naAreaDaFabrica(int x, int z, int margem)
{
    Fabrica f;

    if (!fabricaDaRegiao(regiaoDe(x), regiaoDe(z), &f)) return 0;
    return x >= f.x - margem && x < f.x + COMPRIMENTO_FABRICA + margem &&
           z >= f.z - margem && z < f.z + LARGURA_FABRICA + margem;
}

/* distância ao quadrado de (x, z) ao centro da fábrica */
static float distanciaAFabrica(const Fabrica *f, float x, float z)
{
    float dx = f->x + COMPRIMENTO_FABRICA / 2.0f - x, dz = f->z + LARGURA_FABRICA / 2.0f - z;

    return dx * dx + dz * dz;
}

/* A mais próxima nas regiões a até raio da de (x, z); comMoedor pede uma em
   que ainda reste moedor. Com raio >= 1 olha anéis e para um anel depois do
   primeiro achado (no anel seguinte ainda pode haver uma mais perto). */
static int buscaFabrica(float x, float z, int raio, int comMoedor, Fabrica *melhorF)
{
    int rx = regiaoDe((int)floorf(x)), rz = regiaoDe((int)floorf(z)), r, i, j, limite = raio;
    float melhor = INFINITO;

    for (r = 0; r <= limite; r++)
        for (i = -r; i <= r; i++)
            for (j = -r; j <= r; j++) {
                Fabrica f;
                float d;

                if (abs(i) != r && abs(j) != r) continue;       /* só a borda do quadrado */
                if (!fabricaDaRegiao(rx + i, rz + j, &f)) continue;
                d = distanciaAFabrica(&f, x, z);
                if (d >= melhor) continue;
                if (comMoedor && !moedorInteiro(&f, 0) && !moedorInteiro(&f, 1) && !moedorInteiro(&f, 2)) continue;
                if (melhor == INFINITO && r + 1 < limite) limite = r + 1;
                melhor = d;
                *melhorF = f;
            }
    return melhor < INFINITO;
}

int fabricaPerto(float x, float z, Fabrica *f)   { return buscaFabrica(x, z, 1, 0, f); }
int procuraFabrica(float x, float z, Fabrica *f) { return buscaFabrica(x, z, RAIO_BUSSOLA, 1, f); }

/* ------------------------------------------------------------------ */
/* Moedores: um no fim de cada linha. Quebrado é o que o registro de  */
/* alterações diz, e não o bloco no mundo: assim a bússola sabe de    */
/* uma fábrica cujo pedaço já foi descartado.                         */
/* ------------------------------------------------------------------ */

void moedorDaLinha(const Fabrica *f, int linha, int *x, int *y, int *z)
{
    *x = f->x + X_MOEDOR;
    *y = PISO_FABRICA + 1;
    *z = f->z + 3 + 3 * linha;
}

int moedorInteiro(const Fabrica *f, int linha)
{
    int x, y, z, tipo;

    moedorDaLinha(f, linha, &x, &y, &z);
    tipo = tipoAlterado(x, y, z);
    return tipo < 0 || tipo == MOEDOR;
}

void consertaMoedores(void)
{
    int i, linha, x, y, z;

    for (i = 0; i < alteracoes.num; i++) {
        const Alteracao *a = &alteracoes.lista[i];
        Fabrica f;

        if (a->tipo == MOEDOR || !fabricaDaRegiao(regiaoDe(a->x), regiaoDe(a->z), &f)) continue;
        for (linha = 0; linha < NUM_LINHAS; linha++) {
            moedorDaLinha(&f, linha, &x, &y, &z);
            if (a->x != x || a->y != y || a->z != z) continue;
            registraAlteracao(x, y, z, MOEDOR);
            colocaBloco(MOEDOR, x, y, z);
        }
    }
}

/* ------------------------------------------------------------------ */
/* Construção: coluna a coluna, no pedaço (px, pz) em geração. O chão */
/* fica um bloco acima do lago; em volta, uma calçada no nível dele.  */
/* Tudo sai da posição dentro da fábrica (dx, dz), nada lê o mundo.   */
/* ------------------------------------------------------------------ */

static void colunaDaFabrica(const Fabrica *f, int dx, int dz)
{
    int x = f->x + dx, z = f->z + dz, y, linha;
    int dentro = dx >= 0 && dx < COMPRIMENTO_FABRICA && dz >= 0 && dz < LARGURA_FABRICA;
    int ladoX = dx == 0 || dx == COMPRIMENTO_FABRICA - 1, ladoZ = dz == 0 || dz == LARGURA_FABRICA - 1;
    int canal = (dx == X_CANAL || dx == X_CANAL + 1) && !ladoZ && (dz < 5 || dz > 7);
    int teto = PISO_FABRICA + PE_DIREITO_FABRICA + 1;

    /* o terreno completado até o nível do lago, e o ar limpo por cima */
    for (y = alturaDoTerreno(x, z) + 1; y < NIVEL_AGUA; y++) colocaBloco(TERRA, x, y, z);
    colocaBloco(dentro ? PLASTICO_ROSA : AREIA_ROSA, x, NIVEL_AGUA, z);
    for (y = NIVEL_AGUA + 1; y <= teto; y++) colocaBloco(VAZIO, x, y, z);
    if (!dentro) return;

    colocaBloco(PLASTICO_ROSA, x, teto, z);
    if (canal) {                            /* o perfume, com um degrau em cada ponta para sair dele */
        colocaBloco(PLASTICO_ROSA, x, NIVEL_AGUA - 1, z);
        colocaBloco(dz == 1 || dz == LARGURA_FABRICA - 2 ? AREIA_ROSA : AGUA, x, NIVEL_AGUA, z);
        return;
    }
    colocaBloco(PLASTICO_ROSA, x, PISO_FABRICA, z);

    if (ladoX || ladoZ) {                   /* as paredes */
        int porta  = ladoX && dz >= 5 && dz <= 7;
        int janela = ladoZ && dx % 4 == 2;

        for (y = PISO_FABRICA + 1; y < teto; y++) {
            int andar = y - PISO_FABRICA;

            if (porta && andar <= 3) continue;
            colocaBloco(ladoX && ladoZ ? DOURADO : janela && andar >= 2 && andar <= 3 ? VIDRO : PLASTICO_ROSA, x, y, z);
        }
        return;
    }

    for (linha = 0; linha < NUM_LINHAS; linha++) {
        if (dz != 3 + 3 * linha) continue;
        if (dx == X_ESTEIRA - 1) {          /* a máquina de onde os perfuminhos saem */
            colocaBloco(DOURADO, x, PISO_FABRICA + 1, z);
            colocaBloco(PLASTICO_ROSA, x, PISO_FABRICA + 2, z);
        }
        if (dx >= X_ESTEIRA && dx < X_MOEDOR) {
            colocaBloco(ESTEIRA, x, PISO_FABRICA + 1, z);
            colocaBloco(VIDRO, x, teto, z);     /* claraboia sobre a linha */
        }
        if (dx == X_MOEDOR) colocaBloco(MOEDOR, x, PISO_FABRICA + 1, z);
    }
    if ((dx == 4 || dx == 12) && dz == 1)                   colocaBloco(TOCHA_SUL,   x, PISO_FABRICA + 3, z);
    if ((dx == 4 || dx == 12) && dz == LARGURA_FABRICA - 2) colocaBloco(TOCHA_NORTE, x, PISO_FABRICA + 3, z);
}

void constroiFabrica(int px, int pz)
{
    int x0 = px * LADO_PEDACO, z0 = pz * LADO_PEDACO, x, z;
    Fabrica f;

    if (!fabricaDaRegiao(regiaoDe(x0), regiaoDe(z0), &f)) return;
    for (x = x0; x < x0 + LADO_PEDACO; x++)
        for (z = z0; z < z0 + LADO_PEDACO; z++)
            if (naAreaDaFabrica(x, z, CALCADA_FABRICA)) colunaDaFabrica(&f, x - f.x, z - f.z);

    /* o letreiro: um batom no telhado, visto de longe */
    batomGiganteEm(f.x + COMPRIMENTO_FABRICA / 2, f.z + LARGURA_FABRICA / 2,
                   PISO_FABRICA + PE_DIREITO_FABRICA + 1);
}
