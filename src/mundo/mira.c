#include "jogo.h"
#include "mundo/mira.h"
#include "mundo/mundo.h"
#include "mundo/alteracoes.h"
#include "mundo/corpo.h"
#include "mundo/cerca.h"
#include "mundo/tocha.h"
#include "entidades/jogador.h"
#include "entidades/ferramentas.h"
#include "render/camera.h"
#include "render/bloco.h"
#include "entidades/itens.h"
#include "entidades/perfuminhos.h"
#include "entidades/inimigos.h"
#include "sistemas/audio.h"
#include "interface/interface.h"

/* ================================================================== */
/* SELEÇÃO DE BLOCOS                                                  */
/*                                                                    */
/* Como o jogo sabe qual bloco o jogador quer quebrar: um raio parte  */
/* da câmera na direção do olhar, e a primeira célula sólida da       */
/* matriz ao longo dele, dentro do alcance, é a escolhida. A mira é o */
/* centro da tela.                                                    */
/* ================================================================== */

/* Estado da mira: o alvo é calculado a cada quadro, em atualiza();   */
/* inimigoMirado é o tipo e o índice do inimigo sob a mira (-1: nenhum). */
Mira mira = { .inimigoMirado = { 0, -1 } };

/* ------------------------------------------------------------------ */
/* Percurso em grade (Amanatides e Woo)                               */
/* O raio é origem + t x direção, com a direção de comprimento 1, então */
/* t é a distância em blocos. Em cada eixo o algoritmo guarda:        */
/*   tX   o t em que o raio cruza a PRÓXIMA fronteira de célula em x  */
/*   dX   quanto t cresce para cruzar uma célula inteira em x (1/|dx|) */
/* (idem em y e z). A cada passo, cruza-se a fronteira mais próxima,  */
/* a de menor t, e só aquele eixo avança: soma de dX em tX e uma      */
/* célula a mais em x. O laço usa apenas somas e comparações, e visita */
/* exatamente as células atravessadas, em ordem, cada uma uma vez.    */
/*                                                                    */
/* Devolve 1 se achou um bloco selecionável (blocoSelecionavel) com   */
/* entrada em t entre inicio e fim. resultado recebe a célula         */
/* atingida (a que se quebra) e a célula visitada logo antes dela, vazia */
/* e encostada na face atingida (onde se coloca): sem calcular qual   */
/* face foi atingida. Células fora da matriz são só atravessadas.     */
/*                                                                    */
/* A cerca é a exceção: a célula dela não é um cubo cheio. Ao entrar  */
/* numa célula de cerca, o raio é testado contra as caixas do formato */
/* (poste e travessas, com 1 bloco de altura, mesmo que a colisão     */
/* barre em 1,5). Se passa pelo vão, a célula é só atravessada e o    */
/* laço segue; "a célula visitada antes" continua sendo a da cerca.   */
/* ------------------------------------------------------------------ */

/* A água não é alvo: o raio passa por ela, como no Minecraft */
int blocoSelecionavel(int tipo)
{
    return tipo != VAZIO && tipo != AGUA;
}

/* Testa o raio contra as caixas da cerca da célula (x, y, z). Devolve 1
   e o menor t de entrada, dentro de [inicio, fim], se alguma for atingida.
   Sem alocação: no máximo MAX_CAIXAS_CERCA caixas, em vetor fixo. */
static int raioAcertaCerca(int x, int y, int z, float ox, float oy, float oz,
                           float dx, float dy, float dz, float inicio, float fim,
                           float *entrada)
{
    CaixaCerca caixas[MAX_CAIXAS_CERCA];
    int n = caixasDeColisaoDaCerca(ligacoesDaCerca(x, y, z), 1.0f, caixas);
    int i, achou = 0;

    for (i = 0; i < n; i++) {
        float minimo[3], maximo[3], t;

        minimo[0] = x + caixas[i].min[0];  maximo[0] = x + caixas[i].max[0];
        minimo[1] = y + caixas[i].min[1];  maximo[1] = y + caixas[i].max[1];
        minimo[2] = z + caixas[i].min[2];  maximo[2] = z + caixas[i].max[2];
        if (raioContraCaixa(ox, oy, oz, dx, dy, dz, minimo, maximo, &t) &&
            t >= inicio && t <= fim && (!achou || t < *entrada)) {
            *entrada = t;
            achou = 1;
        }
    }
    return achou;
}

/* Igual à da cerca, para a caixa única da tocha (chão ou parede). */
static int raioAcertaTocha(int tipo, int x, int y, int z, float ox, float oy, float oz,
                           float dx, float dy, float dz, float inicio, float fim,
                           float *entrada)
{
    CaixaCerca c;
    float minimo[3], maximo[3], t;

    caixaDaTocha(tipo, &c);
    minimo[0] = x + c.min[0];  maximo[0] = x + c.max[0];
    minimo[1] = y + c.min[1];  maximo[1] = y + c.max[1];
    minimo[2] = z + c.min[2];  maximo[2] = z + c.max[2];
    if (raioContraCaixa(ox, oy, oz, dx, dy, dz, minimo, maximo, &t) && t >= inicio && t <= fim) {
        *entrada = t;
        return 1;
    }
    return 0;
}

/* A célula de onde o raio parte nunca é testada (como já era para os cubos):
   uma cerca na própria célula do olho não é selecionável. A tocha segue o
   mesmo caminho da cerca, com a caixa do palito (caixaDaTocha). */
int percursoEmGrade(float ox, float oy, float oz, float dx, float dy, float dz,
                    float inicio, float fim, Alvo *resultado)
{
    int x = (int)floorf(ox), y = (int)floorf(oy), z = (int)floorf(oz);
    int passoX = dx > 0.0f ? 1 : -1;
    int passoY = dy > 0.0f ? 1 : -1;
    int passoZ = dz > 0.0f ? 1 : -1;
    float deltaX = dx != 0.0f ? fabsf(1.0f / dx) : INFINITO;
    float deltaY = dy != 0.0f ? fabsf(1.0f / dy) : INFINITO;
    float deltaZ = dz != 0.0f ? fabsf(1.0f / dz) : INFINITO;
    /* t até a primeira fronteira: distância até a face da célula, na
       direção em que o raio anda, dividida pela velocidade nesse eixo */
    float tX = dx > 0.0f ? (x + 1 - ox) / dx : dx < 0.0f ? (ox - x) / -dx : INFINITO;
    float tY = dy > 0.0f ? (y + 1 - oy) / dy : dy < 0.0f ? (oy - y) / -dy : INFINITO;
    float tZ = dz > 0.0f ? (z + 1 - oz) / dz : dz < 0.0f ? (oz - z) / -dz : INFINITO;
    float t;

    resultado->acertou = 0;

    for (;;) {
        int ax = x, ay = y, az = z;         /* a célula de onde estamos saindo */

        if (tX < tY && tX < tZ)  { t = tX; x += passoX; tX += deltaX; }
        else if (tY < tZ)        { t = tY; y += passoY; tY += deltaY; }
        else                     { t = tZ; z += passoZ; tZ += deltaZ; }

        if (t > fim) return 0;              /* passou do alcance */

        if (dentroDoMundo(x, y, z) && blocoSelecionavel(blocoNoMundo(x, y, z))) {
            float entrada = t;              /* cubo cheio: entra na fronteira */

            if (blocoNoMundo(x, y, z) == CERCA) {
                if (!raioAcertaCerca(x, y, z, ox, oy, oz, dx, dy, dz, inicio, fim, &entrada))
                    continue;               /* passou pelo vão */
            } else if (ehTocha(blocoNoMundo(x, y, z))) {
                if (!raioAcertaTocha(blocoNoMundo(x, y, z), x, y, z, ox, oy, oz, dx, dy, dz,
                                     inicio, fim, &entrada))
                    continue;               /* passou pelo ar em volta do palito */
            } else if (t < inicio) {
                continue;
            }
            resultado->acertou = 1;
            resultado->x = x;  resultado->y = y;  resultado->z = z;
            resultado->ax = ax; resultado->ay = ay; resultado->az = az;
            resultado->distancia = entrada;
            return 1;
        }
    }
}

/* ------------------------------------------------------------------ */
/* O raio da mira é o que passa pelo centro da tela. Nos dois modos   */
/* ele sai dos olhos do personagem, na direção do olhar: em terceira  */
/* pessoa a câmera fica nessa mesma reta, atrás da cabeça (ver        */
/* posicaoDoOlho), então o trecho câmera-cabeça não conta e o alcance */
/* vale a partir da cabeça, como em primeira pessoa.                  */
/* ------------------------------------------------------------------ */

void raioDaMira(float *ox, float *oy, float *oz, float *dx, float *dy, float *dz,
                float *inicio, float *fim)
{
    *ox = jogador.corpo.x;
    *oy = jogador.corpo.y + ALTURA_OLHOS;
    *oz = jogador.corpo.z;
    direcaoDoOlhar(dx, dy, dz);
    *inicio = 0.0f;
    *fim = ALCANCE;
}

/* ------------------------------------------------------------------ */
/* Seleção do quadro: o bloco sob a mira e o inimigo sob a mira. Se o */
/* inimigo está mais perto que o bloco, é ele o alvo (ver Bloco 5).   */
/* Chamada a cada quadro, depois que a câmera e os inimigos se        */
/* moveram, e depois de cada edição do mundo.                         */
/* ------------------------------------------------------------------ */

void atualizaMira(void)
{
    float ox, oy, oz, dx, dy, dz, inicio, fim;
    float melhor;

    raioDaMira(&ox, &oy, &oz, &dx, &dy, &dz, &inicio, &fim);
    percursoEmGrade(ox, oy, oz, dx, dy, dz, inicio, fim, &mira.alvo);

    melhor = mira.alvo.acertou ? mira.alvo.distancia : INFINITO;
    mira.inimigoMirado = inimigoSobORaio(ox, oy, oz, dx, dy, dz, inicio, fim, &melhor);
}

/* ------------------------------------------------------------------ */
/* Contorno do bloco selecionado: as 12 arestas de um cubo em arame,  */
/* pretas, com textura, iluminação e neblina desligadas. O cubo é     */
/* FOLGA_CONTORNO maior que o bloco em todos os lados: linhas         */
/* exatamente sobre as faces empatariam com elas no buffer de         */
/* profundidade e piscariam. Desenhado depois de toda a cena.         */
/* Na cerca o contorno acompanha o formato: as 12 arestas de cada     */
/* caixa de mira (as mesmas da seleção), com a mesma folga.           */
/* ------------------------------------------------------------------ */

static const int arestasDoCubo[12][2][3] = {
    { {0,0,0}, {1,0,0} }, { {0,1,0}, {1,1,0} }, { {0,0,1}, {1,0,1} }, { {0,1,1}, {1,1,1} },
    { {0,0,0}, {0,1,0} }, { {1,0,0}, {1,1,0} }, { {0,0,1}, {0,1,1} }, { {1,0,1}, {1,1,1} },
    { {0,0,0}, {0,0,1} }, { {1,0,0}, {1,0,1} }, { {0,1,0}, {0,1,1} }, { {1,1,0}, {1,1,1} },
};

/* Arestas de uma caixa de (minimo) a (maximo), em coordenadas do mundo,
   já engordada pela folga. Chamada dentro de glBegin(GL_LINES). */
static void arestasDaCaixa(const float minimo[3], const float maximo[3])
{
    int i, k;

    for (i = 0; i < 12; i++)
        for (k = 0; k < 2; k++) {
            const int *c = arestasDoCubo[i][k];
            glVertex3f(c[0] ? maximo[0] + FOLGA_CONTORNO : minimo[0] - FOLGA_CONTORNO,
                       c[1] ? maximo[1] + FOLGA_CONTORNO : minimo[1] - FOLGA_CONTORNO,
                       c[2] ? maximo[2] + FOLGA_CONTORNO : minimo[2] - FOLGA_CONTORNO);
        }
}

void desenhaContorno(void)
{
    if (!mira.alvo.acertou || mira.inimigoMirado.indice >= 0) return;    /* nada a destacar */

    glDisable(GL_TEXTURE_2D);
    glDisable(GL_LIGHTING);
    glDisable(GL_FOG);
    glLineWidth(2.0f);
    glColor3f(0.0f, 0.0f, 0.0f);

    glBegin(GL_LINES);
    if (ehTocha(blocoNoMundo(mira.alvo.x, mira.alvo.y, mira.alvo.z))) {
        CaixaCerca c;
        float minimo[3], maximo[3];

        caixaDaTocha(blocoNoMundo(mira.alvo.x, mira.alvo.y, mira.alvo.z), &c);
        minimo[0] = mira.alvo.x + c.min[0];  maximo[0] = mira.alvo.x + c.max[0];
        minimo[1] = mira.alvo.y + c.min[1];  maximo[1] = mira.alvo.y + c.max[1];
        minimo[2] = mira.alvo.z + c.min[2];  maximo[2] = mira.alvo.z + c.max[2];
        arestasDaCaixa(minimo, maximo);
    } else if (blocoNoMundo(mira.alvo.x, mira.alvo.y, mira.alvo.z) == CERCA) {
        CaixaCerca caixas[MAX_CAIXAS_CERCA];
        int n = caixasDeColisaoDaCerca(ligacoesDaCerca(mira.alvo.x, mira.alvo.y, mira.alvo.z),
                                       1.0f, caixas);
        int i;

        for (i = 0; i < n; i++) {
            float minimo[3] = { mira.alvo.x + caixas[i].min[0], mira.alvo.y + caixas[i].min[1],
                                mira.alvo.z + caixas[i].min[2] };
            float maximo[3] = { mira.alvo.x + caixas[i].max[0], mira.alvo.y + caixas[i].max[1],
                                mira.alvo.z + caixas[i].max[2] };

            arestasDaCaixa(minimo, maximo);
        }
    } else {
        float minimo[3] = { (float)mira.alvo.x, (float)mira.alvo.y, (float)mira.alvo.z };
        float maximo[3] = { mira.alvo.x + 1.0f, mira.alvo.y + 1.0f, mira.alvo.z + 1.0f };

        arestasDaCaixa(minimo, maximo);
    }
    glEnd();

    glEnable(GL_TEXTURE_2D);
}


/* ================================================================== */
/* EDIÇÃO DO MUNDO                                                    */
/*                                                                    */
/* Editar o mundo é só alterar a matriz: quebrar grava VAZIO na célula */
/* atingida, e colocar grava o tipo escolhido na célula anterior. O   */
/* desenho, a colisão e a remoção de faces ocultas já consultam a     */
/* matriz a cada quadro (nada é guardado antes), então refletem a     */
/* mudança sem código extra; não há faces calculadas para refazer.    */
/* ================================================================== */


/* O tipo colocado é o do espaço escolhido na barra de itens da
   semana 10 (teclas 1 a 9 ou roda do mouse): jogador.barra[jogador.itemSelecionado]. */

/* Depois de mudar a célula (x, y, z), as tochas que a usavam de apoio
   (a de cima e as quatro laterais) podem ter ficado no ar: toda tocha
   cujo apoio deixou de aceitá-la vira ar e solta o item TOCHA. Só o
   quebrar precisa chamar: colocar nunca troca um apoio (o destino é ar
   ou água). */
void soltaTochasSemApoio(int x, int y, int z)
{
    static const int vizinhas[5][3] = { {0,1,0}, {1,0,0}, {-1,0,0}, {0,0,1}, {0,0,-1} };
    int i;

    for (i = 0; i < 5; i++) {
        int vx = x + vizinhas[i][0], vy = y + vizinhas[i][1], vz = z + vizinhas[i][2];
        int tipo, ax, ay, az;

        if (!dentroDoMundo(vx, vy, vz)) continue;
        tipo = blocoNoMundo(vx, vy, vz);
        if (!ehTocha(tipo)) continue;
        apoioDaTocha(tipo, vx, vy, vz, &ax, &ay, &az);
        if (ax != x || ay != y || az != z) continue;      /* esta tocha usa outro apoio */
        if (apoioAceitaTocha(blocoNoMundo(x, y, z), tipo)) continue;

        colocaBloco(VAZIO, vx, vy, vz);
        registraAlteracao(vx, vy, vz, VAZIO);
        s11_break(TOCHA, (float)vx, (float)vy, (float)vz);
        criaItem(TOCHA, vx + 0.5f, vy + 0.5f - LADO_ITEM / 2.0f, vz + 0.5f);
    }
}

/* A planta de tipo `tipo` poderia estar em (x, y, z), olhando o mundo como
   está agora? A flor e o pincel pedem bloco sólido embaixo; a pétala,
   água; a fita, folha (comum ou do WePinky) ou outra fita em cima. Serve ao
   colocar (que recusa o que não tem apoio) e ao soltar (que tira o que
   perdeu o apoio), para as duas regras nunca divergirem. */
static int plantaTemApoio(int tipo, int x, int y, int z)
{
    int embaixo = dentroDoMundo(x, y - 1, z) ? blocoNoMundo(x, y - 1, z) : VAZIO;
    int emCima  = dentroDoMundo(x, y + 1, z) ? blocoNoMundo(x, y + 1, z) : VAZIO;

    switch (tipo) {
        case PETALAS: return embaixo == AGUA;
        case FITA:          return emCima == FOLHA || emCima == FOLHA_ROSA || emCima == FITA;
        default:            return y > 0 && blocoSolido(x, y - 1, z);   /* flores, capim e pincel */
    }
}

/* Depois de mudar a célula (x, y, z) (tirada, ou ocupada por outro bloco),
   as plantas que se apoiavam nela ficam no ar e somem, sem item: a flor ou
   o pincel em cima de um bloco que deixou de ser sólido, a pétala em
   cima de água que sumiu e a corrente de fitas pendurada (de y - 1 para
   baixo) de uma folha ou fita que sumiu. Cada uma fica lembrada ao regerar.
   Tudo ou nada: primeiro junta TODAS as células que sairiam e pergunta
   alteracoesCabem para o conjunto; sem lugar no registro, nada some (uma
   corrente inteira flutuando é melhor que uma cortada ao meio, ou que
   plantas que reaparecem sozinhas ao regerar). */
void soltaPlantasSemApoio(int x, int y, int z)
{
    int sai[ALTURA_MUNDO + 1][3], n = 0, i, tipo, topo, baixo;

    if (dentroDoMundo(x, y + 1, z)) {
        tipo = blocoNoMundo(x, y + 1, z);
        if (ehPlanta(tipo) && tipo != FITA &&
            !plantaTemApoio(tipo, x, y + 1, z)) {
            sai[n][0] = x;  sai[n][1] = y + 1;  sai[n][2] = z;  n++;
        }
    }

    topo = y - 1;
    if (dentroDoMundo(x, topo, z) && blocoNoMundo(x, topo, z) == FITA &&
        !plantaTemApoio(FITA, x, topo, z))
        for (baixo = topo; dentroDoMundo(x, baixo, z) && blocoNoMundo(x, baixo, z) == FITA; baixo--) {
            sai[n][0] = x;  sai[n][1] = baixo;  sai[n][2] = z;  n++;
        }

    if (n == 0 || !alteracoesCabem(sai, n)) return;
    for (i = 0; i < n; i++) {
        colocaBloco(VAZIO, sai[i][0], sai[i][1], sai[i][2]);
        registraAlteracao(sai[i][0], sai[i][1], sai[i][2], VAZIO);
    }
}

/* A célula (x, y, z) vira ar, lembrada ao regerar o pedaço, e as tochas
   e plantas que se apoiavam nela caem. Com soltaItem, há som, fragmentos e um item
   do mesmo tipo no meio da célula (o quebrar do jogador); sem ele, a
   remoção é calada (a explosão faz o seu próprio som e fragmentos).
   Qualquer variante de tocha solta o item TOCHA. Quem chama atualiza a
   mira depois. Com o registro de alterações cheio, não tira nada e
   devolve 0: o buraco voltaria sozinho ao regerar o pedaço. */
int tiraBloco(int x, int y, int z, int soltaItem)
{
    int tipo = blocoNoMundo(x, y, z);

    if (!alteracaoCabe(x, y, z)) return 0;
    if (ehTocha(tipo)) tipo = TOCHA;
    colocaBloco(VAZIO, x, y, z);
    registraAlteracao(x, y, z, VAZIO);      /* lembrada ao regerar */
    if (soltaItem && tipo != VAZIO) {       /* som e fragmentos (semana 11) */
        s11_break(tipo, (float)x, (float)y, (float)z);
        if (tipo != MOEDOR)                 /* o moedor vira sucata, não item */
            criaItem(tipo, x + 0.5f, y + 0.5f - LADO_ITEM / 2.0f, z + 0.5f);
    }
    /* as tochas que caem junto já estão no registro (toda tocha nasce de
       colocaBlocoMirado, que a registra): só trocam o tipo, sem gastar
       lugar; a MARGEM_ALTERACOES é a folga caso isso um dia mude */
    soltaTochasSemApoio(x, y, z);
    soltaPlantasSemApoio(x, y, z);
    if (tipo == MOEDOR) moedorQuebrado(x, y, z);    /* solta o perfuminho da linha */
    return 1;
}

/* Fim da quebra: a célula atingida vira ar e um item do mesmo tipo
   aparece no meio dela. Cai se não houver apoio embaixo. */
void quebraBloco(void)
{
    tiraBloco(mira.alvo.x, mira.alvo.y, mira.alvo.z, 1);
    atualizaMira();                         /* há outra coisa sob a mira agora */
}

/* ------------------------------------------------------------------ */
/* Quebrar leva tempo (tempoDeQuebra): com o botão apertado, cada     */
/* quadro soma dt / tempo ao progresso, e em 1 o bloco quebra. Trocar */
/* de alvo, soltar o botão ou ter um inimigo na frente zera a conta.  */
/* Enquanto dura, o braço balança e saem lascas da face mirada.       */
/* ------------------------------------------------------------------ */

void atualizaQuebra(float dt)
{
    const Alvo *a = &mira.alvo;
    int tipo;
    float tempo;

    if (mira.pausa > 0.0f) mira.pausa -= dt;
    /* trocar para a glock com o botão apertado também para a quebra */
    if (!mira.quebrando || ferramentaNaMao() == PISTOLA || !a->acertou || mira.inimigoMirado.indice >= 0) {
        mira.progresso = 0.0f;
        return;
    }
    if (mira.pausa > 0.0f) return;
    if (a->x != mira.qx || a->y != mira.qy || a->z != mira.qz || mira.progresso <= 0.0f) {
        mira.qx = a->x;  mira.qy = a->y;  mira.qz = a->z;
        mira.progresso = 0.0f;
        mira.proximaLasca = 0.0f;
    }

    tipo = blocoNoMundo(a->x, a->y, a->z);
    tempo = tempoDeQuebra(tipo, ferramentaNaMao());
    mira.progresso = tempo > 0.0f ? mira.progresso + dt / tempo : 1.0f;
    if (jogador.golpe <= 0.0f) iniciaGolpe();

    if (mira.progresso >= 1.0f) {
        quebraBloco();
        mira.progresso = 0.0f;
        mira.pausa = PAUSA_QUEBRA;
        return;
    }
    mira.proximaLasca -= dt;
    if (mira.proximaLasca <= 0.0f) {
        mira.proximaLasca = INTERVALO_LASCA;
        /* do centro do bloco, pouco além da face por onde o raio entrou */
        s11_lasca(tipo, ferramentaNaMao() == PICARETA && ehDePedra(tipo),
                  a->x + 0.5f + 0.6f * (a->ax - a->x), a->y + 0.5f + 0.6f * (a->ay - a->y),
                  a->z + 0.5f + 0.6f * (a->az - a->z));
    }
}

/* ------------------------------------------------------------------ */
/* Rachaduras: uma grade de 16 x 16 (um texel do bloco cada) com o     */
/* momento em que cada ponto escurece, de 1 a ETAPAS_RACHADURA. As     */
/* fendas saem do centro da face e andam ao acaso para fora, então com */
/* o progresso elas crescem do meio para as bordas. A grade é feita    */
/* uma vez, com sorteio próprio de semente fixa. Só nos blocos de cubo */
/* cheio; nos outros formatos, a barra sob a mira mostra o progresso.  */
/* ------------------------------------------------------------------ */

#define LADO_RACHADURA   16
#define ETAPAS_RACHADURA 8
#define FOLGA_RACHADURA  0.002f     /* à frente da face, atrás do contorno */

static unsigned char etapaDaRachadura[LADO_RACHADURA][LADO_RACHADURA];   /* 0: nunca racha */

static void preparaRachaduras(void)
{
    unsigned int s = 20261216u;
    int fenda, passo;

    for (fenda = 0; fenda < 7; fenda++) {
        float angulo = 2.0f * PI * fenda / 7.0f, u = 8.0f, v = 8.0f;

        for (passo = 0; passo < 12; passo++) {
            int iu = (int)u, iv = (int)v;
            int etapa = 1 + passo * ETAPAS_RACHADURA / 12;

            if (iu < 0 || iv < 0 || iu >= LADO_RACHADURA || iv >= LADO_RACHADURA) break;
            if (etapaDaRachadura[iu][iv] == 0 || etapa < etapaDaRachadura[iu][iv])
                etapaDaRachadura[iu][iv] = (unsigned char)etapa;
            s = 1664525u * s + 1013904223u;
            angulo += ((float)((s >> 16) & 0xFFu) / 255.0f - 0.5f) * 1.6f;
            u += cosf(angulo);
            v += sinf(angulo);
        }
    }
}

void desenhaRachaduras(void)
{
    static int pronta = 0;
    int etapa, tipo, eixo, lado, i, j, k;

    if (mira.progresso <= 0.0f) return;
    tipo = blocoNoMundo(mira.qx, mira.qy, mira.qz);
    if (tipo == VAZIO || tipo == CERCA || ehTocha(tipo) || ehPlanta(tipo)) return;
    if (!pronta) { preparaRachaduras(); pronta = 1; }
    etapa = 1 + (int)(mira.progresso * ETAPAS_RACHADURA);

    glDisable(GL_TEXTURE_2D);
    glDisable(GL_LIGHTING);
    glDisable(GL_CULL_FACE);
    glEnable(GL_BLEND);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
    glColor4f(0.0f, 0.0f, 0.0f, 0.6f);
    glPushMatrix();
    glTranslatef((float)mira.qx, (float)mira.qy, (float)mira.qz);
    glBegin(GL_QUADS);
    for (eixo = 0; eixo < 3; eixo++)
        for (lado = 0; lado < 2; lado++)
            for (i = 0; i < LADO_RACHADURA; i++)
                for (j = 0; j < LADO_RACHADURA; j++) {
                    static const int canto[4][2] = { {0,0}, {1,0}, {1,1}, {0,1} };

                    if (etapaDaRachadura[i][j] == 0 || etapaDaRachadura[i][j] > etapa) continue;
                    for (k = 0; k < 4; k++) {
                        float p[3];
                        p[eixo] = lado ? 1.0f + FOLGA_RACHADURA : -FOLGA_RACHADURA;
                        p[(eixo + 1) % 3] = (i + canto[k][0]) / (float)LADO_RACHADURA;
                        p[(eixo + 2) % 3] = (j + canto[k][1]) / (float)LADO_RACHADURA;
                        glVertex3fv(p);
                    }
                }
    glEnd();
    glPopMatrix();
    glDisable(GL_BLEND);
    glEnable(GL_CULL_FACE);
    glEnable(GL_LIGHTING);
    glEnable(GL_TEXTURE_2D);
    glColor3f(1.0f, 1.0f, 1.0f);
}

/* Botão direito: o bloco escolhido vai para a célula anterior, se ela
   estiver livre (ar ou água) e nenhuma caixa ficar presa dentro dele.
   O teste é o da colisão: coloca, pergunta se a caixa do personagem
   (e as dos inimigos) ainda cabe, e desfaz se não couber. */
void colocaBlocoMirado(void)
{
    int item = jogador.barra[jogador.itemSelecionado];  /* o que a barra e a contagem veem */
    int tipo = item;                                    /* o que vai para a célula */
    int anterior, ok;

    if (ehFerramenta(item)) return;         /* ferramenta não é bloco */
    if (!dentroDoMundo(mira.alvo.ax, mira.alvo.ay, mira.alvo.az)) return;
    anterior = blocoNoMundo(mira.alvo.ax, mira.alvo.ay, mira.alvo.az);
    if (anterior != VAZIO && anterior != AGUA) return;
    if (CONSOME_ITENS && jogador.contagem[item] <= 0) return;

    /* A tocha escolhe a variante pela face atingida e precisa de apoio que
       a aceite; fora da água, e sem o teste de "prender alguém", porque o
       palito não é sólido. */
    if (item == TOCHA) {
        if (anterior != VAZIO) return;
        tipo = tochaDaFace(mira.alvo.ax - mira.alvo.x, mira.alvo.ay - mira.alvo.y,
                           mira.alvo.az - mira.alvo.z);
        if (tipo == VAZIO) return;
        if (!apoioAceitaTocha(blocoNoMundo(mira.alvo.x, mira.alvo.y, mira.alvo.z), tipo)) return;
        {   /* o pedaço guarda um número fixo de tochas */
            Pedaco *dest = pedacoEm(pedacoDe(mira.alvo.ax), pedacoDe(mira.alvo.az));
            if (!dest || dest->numTochas >= MAX_TOCHAS_PEDACO) return;
        }
    }
    /* pétala só sobre a água, fita só sob folha ou fita, as outras só sobre
       bloco sólido: fora disso, recusa em silêncio (a muda segue como era) */
    if (ehPlanta(item) && item != PLANTA) {
        if (anterior != VAZIO) return;
        if (!plantaTemApoio(item, mira.alvo.ax, mira.alvo.ay, mira.alvo.az)) return;
    }
    /* registro de alterações cheio: o bloco sumiria ao regerar o pedaço */
    if (!alteracaoCabe(mira.alvo.ax, mira.alvo.ay, mira.alvo.az)) return;

    colocaBloco(tipo, mira.alvo.ax, mira.alvo.ay, mira.alvo.az);

    ok = 1;
    if (!ehTocha(tipo)) {
        ok = posicaoLivre(jogador.corpo.x, jogador.corpo.y, jogador.corpo.z);
        if (algumInimigoPreso()) ok = 0;
    }
    if (!ok) {                              /* prenderia alguém: desfaz */
        colocaBloco(anterior, mira.alvo.ax, mira.alvo.ay, mira.alvo.az);
        return;
    }
    registraAlteracao(mira.alvo.ax, mira.alvo.ay, mira.alvo.az, tipo);  /* lembrada ao regerar */
    soltaPlantasSemApoio(mira.alvo.ax, mira.alvo.ay, mira.alvo.az);  /* água ocupada: a pétala em cima some */
    s11_place(item, (float)mira.alvo.ax, (float)mira.alvo.ay, (float)mira.alvo.az);  /* som */

    if (CONSOME_ITENS) {
        jogador.contagem[item]--;
        ui.tituloSujo = 1;
    }
    atualizaMira();
}

/* Um clique, por evento (glutMouseFunc): com a glock, o esquerdo atira; sem ela, ataca o inimigo sob
   a mira, se houver (ele só é alvo se estiver mais perto que o bloco), e
   senão começa a quebrar o bloco, o que atualizaQuebra continua enquanto o
   botão estiver apertado; o direito coloca. Usa o resultado do quadro. O que
   quebra na hora (planta e tocha) sai já aqui: um toque curto pode soltar o
   botão antes do próximo quadro. */
void cliqueEdicao(int botao)
{
    if (botao == GLUT_LEFT_BUTTON) {
        if (ferramentaNaMao() == PISTOLA) {     /* a glock atira, não quebra nem golpeia */
            atira();
            return;
        }
        iniciaGolpe();
        if (mira.inimigoMirado.indice >= 0) {
            atacaAlvo(mira.inimigoMirado);
            return;
        }
        mira.quebrando = 1;
        mira.progresso = 0.0f;
        if (mira.alvo.acertou && tempoDeQuebra(blocoNoMundo(mira.alvo.x, mira.alvo.y, mira.alvo.z),
                                               ferramentaNaMao()) <= 0.0f) {
            quebraBloco();
            mira.pausa = PAUSA_QUEBRA;
        }
    } else if (botao == GLUT_RIGHT_BUTTON && mira.alvo.acertou) {
        colocaBlocoMirado();
    }
}
