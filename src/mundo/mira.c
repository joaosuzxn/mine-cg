#include "jogo.h"
#include "mundo/mira.h"
#include "mundo/mundo.h"
#include "mundo/corpo.h"
#include "entidades/jogador.h"
#include "render/camera.h"
#include "entidades/itens.h"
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
/* inimigoMirado é o índice do zumbi sob a mira, ou -1.               */
Mira mira = { {0, 0, 0, 0, 0, 0, 0, 0.0f}, -1 };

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
/* ------------------------------------------------------------------ */

/* A água não é alvo: o raio passa por ela, como no Minecraft */
int blocoSelecionavel(int tipo)
{
    return tipo != VAZIO && tipo != AGUA;
}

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

        if (t >= inicio && dentroDoMundo(x, y, z) &&
            blocoSelecionavel(blocoNoMundo(x, y, z))) {
            resultado->acertou = 1;
            resultado->x = x;  resultado->y = y;  resultado->z = z;
            resultado->ax = ax; resultado->ay = ay; resultado->az = az;
            resultado->distancia = t;
            return 1;
        }
    }
}

/* ------------------------------------------------------------------ */
/* O raio da mira é o que passa pelo centro da tela:                  */
/*   primeira pessoa  sai dos olhos, na direção do olhar              */
/*   terceira pessoa  sai da câmera, na direção do alvo do gluLookAt  */
/*                    (a cabeça, inclinada pelo pitch), para a mira   */
/*                    apontar para onde se vê. O trecho entre a       */
/*                    câmera e o personagem é ignorado (inicio):      */
/*                    o alcance conta a partir da cabeça.             */
/* ------------------------------------------------------------------ */

void raioDaMira(float *ox, float *oy, float *oz, float *dx, float *dy, float *dz,
                float *inicio, float *fim)
{
    posicaoDoOlho(ox, oy, oz);
    direcaoDoOlhar(dx, dy, dz);
    *inicio = 0.0f;

    if (camera.modo == TERCEIRA_PESSOA) {
        float alvoX = jogador.corpo.x;
        float alvoY = jogador.corpo.y + ALTURA_OLHOS + *dy * DISTANCIA_CAMERA;
        float alvoZ = jogador.corpo.z;
        float vx = alvoX - *ox, vy = alvoY - *oy, vz = alvoZ - *oz;
        float comprimento = sqrtf(vx * vx + vy * vy + vz * vz);

        *dx = vx / comprimento;
        *dy = vy / comprimento;
        *dz = vz / comprimento;
        *inicio = comprimento;
    }
    *fim = *inicio + ALCANCE;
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
    int i;

    raioDaMira(&ox, &oy, &oz, &dx, &dy, &dz, &inicio, &fim);
    percursoEmGrade(ox, oy, oz, dx, dy, dz, inicio, fim, &mira.alvo);

    mira.inimigoMirado = -1;
    melhor = mira.alvo.acertou ? mira.alvo.distancia : INFINITO;

    for (i = 0; i < inimigos.num; i++) {
        const Inimigo *e = &inimigos.lista[i];
        float minimo[3] = { e->corpo.x - LARGURA_INIMIGO / 2.0f, e->corpo.y,
                            e->corpo.z - LARGURA_INIMIGO / 2.0f };
        float maximo[3] = { e->corpo.x + LARGURA_INIMIGO / 2.0f, e->corpo.y + ALTURA_INIMIGO,
                            e->corpo.z + LARGURA_INIMIGO / 2.0f };
        float t;

        if (raioContraCaixa(ox, oy, oz, dx, dy, dz, minimo, maximo, &t) &&
            t >= inicio && t <= fim && t < melhor) {
            melhor = t;
            mira.inimigoMirado = i;
        }
    }
}

/* ------------------------------------------------------------------ */
/* Contorno do bloco selecionado: as 12 arestas de um cubo em arame,  */
/* pretas, com textura, iluminação e neblina desligadas. O cubo é     */
/* FOLGA_CONTORNO maior que o bloco em todos os lados: linhas         */
/* exatamente sobre as faces empatariam com elas no buffer de         */
/* profundidade e piscariam. Desenhado depois de toda a cena.         */
/* ------------------------------------------------------------------ */

static const int arestasDoCubo[12][2][3] = {
    { {0,0,0}, {1,0,0} }, { {0,1,0}, {1,1,0} }, { {0,0,1}, {1,0,1} }, { {0,1,1}, {1,1,1} },
    { {0,0,0}, {0,1,0} }, { {1,0,0}, {1,1,0} }, { {0,0,1}, {0,1,1} }, { {1,0,1}, {1,1,1} },
    { {0,0,0}, {0,0,1} }, { {1,0,0}, {1,0,1} }, { {0,1,0}, {0,1,1} }, { {1,1,0}, {1,1,1} },
};

void desenhaContorno(void)
{
    int i;

    if (!mira.alvo.acertou || mira.inimigoMirado >= 0) return;    /* nada a destacar */

    glDisable(GL_TEXTURE_2D);
    glDisable(GL_LIGHTING);
    glDisable(GL_FOG);
    glLineWidth(2.0f);
    glColor3f(0.0f, 0.0f, 0.0f);

    glPushMatrix();
    glTranslatef(mira.alvo.x - FOLGA_CONTORNO, mira.alvo.y - FOLGA_CONTORNO,
                 mira.alvo.z - FOLGA_CONTORNO);
    glScalef(1.0f + 2.0f * FOLGA_CONTORNO, 1.0f + 2.0f * FOLGA_CONTORNO,
             1.0f + 2.0f * FOLGA_CONTORNO);
    glBegin(GL_LINES);
    for (i = 0; i < 12; i++) {
        glVertex3f((float)arestasDoCubo[i][0][0], (float)arestasDoCubo[i][0][1],
                   (float)arestasDoCubo[i][0][2]);
        glVertex3f((float)arestasDoCubo[i][1][0], (float)arestasDoCubo[i][1][1],
                   (float)arestasDoCubo[i][1][2]);
    }
    glEnd();
    glPopMatrix();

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

/* Botão esquerdo: a célula atingida vira ar e um item do mesmo tipo
   aparece no meio dela. Cai se não houver apoio embaixo. */
void quebraBloco(void)
{
    int tipo = blocoNoMundo(mira.alvo.x, mira.alvo.y, mira.alvo.z);

    colocaBloco(VAZIO, mira.alvo.x, mira.alvo.y, mira.alvo.z);
    registraAlteracao(mira.alvo.x, mira.alvo.y, mira.alvo.z, VAZIO);   /* lembrada ao regerar */
    if (tipo != VAZIO)                      /* som e fragmentos (semana 11) */
        s11_break(tipo, (float)mira.alvo.x, (float)mira.alvo.y, (float)mira.alvo.z);
    criaItem(tipo, mira.alvo.x + 0.5f, mira.alvo.y + 0.5f - LADO_ITEM / 2.0f, mira.alvo.z + 0.5f);
    atualizaMira();                         /* há outra coisa sob a mira agora */
}

/* Botão direito: o bloco escolhido vai para a célula anterior, se ela
   estiver livre (ar ou água) e nenhuma caixa ficar presa dentro dele.
   O teste é o da colisão: coloca, pergunta se a caixa do personagem
   (e as dos inimigos) ainda cabe, e desfaz se não couber. */
void colocaBlocoMirado(void)
{
    int tipo = jogador.barra[jogador.itemSelecionado];
    int anterior, ok, i;

    if (!dentroDoMundo(mira.alvo.ax, mira.alvo.ay, mira.alvo.az)) return;
    anterior = blocoNoMundo(mira.alvo.ax, mira.alvo.ay, mira.alvo.az);
    if (anterior != VAZIO && anterior != AGUA) return;
    if (CONSOME_ITENS && jogador.contagem[tipo] <= 0) return;

    colocaBloco(tipo, mira.alvo.ax, mira.alvo.ay, mira.alvo.az);

    ok = posicaoLivre(jogador.corpo.x, jogador.corpo.y, jogador.corpo.z);
    for (i = 0; i < inimigos.num; i++)
        if (!caixaLivre(inimigos.lista[i].corpo.x, inimigos.lista[i].corpo.y, inimigos.lista[i].corpo.z,
                        LARGURA_INIMIGO, ALTURA_INIMIGO))
            ok = 0;
    if (!ok) {                              /* prenderia alguém: desfaz */
        colocaBloco(anterior, mira.alvo.ax, mira.alvo.ay, mira.alvo.az);
        return;
    }
    registraAlteracao(mira.alvo.ax, mira.alvo.ay, mira.alvo.az, tipo);  /* lembrada ao regerar */
    s11_place(tipo, (float)mira.alvo.ax, (float)mira.alvo.ay, (float)mira.alvo.az);  /* som */

    if (CONSOME_ITENS) {
        jogador.contagem[tipo]--;
        ui.tituloSujo = 1;
    }
    atualizaMira();
}

/* Um clique, por evento (glutMouseFunc): o esquerdo ataca o inimigo sob
   a mira, se houver (ele só é alvo se estiver mais perto que o bloco), e
   senão quebra o bloco; o direito coloca. Usa o resultado do quadro. */
void cliqueEdicao(int botao)
{
    if (botao == GLUT_LEFT_BUTTON) {
        if (mira.inimigoMirado >= 0)  atacaInimigo(mira.inimigoMirado);
        else if (mira.alvo.acertou)   quebraBloco();
    } else if (botao == GLUT_RIGHT_BUTTON && mira.alvo.acertou) {
        colocaBlocoMirado();
    }
}
