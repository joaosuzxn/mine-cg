#include "jogo.h"
#include "sistemas/objetivo.h"
#include "sistemas/particulas.h"
#include "sistemas/audio.h"
#include "mundo/geracao.h"
#include "entidades/jogador.h"
#include "interface/interface.h"

/* ================================================================== */
/* OBJETIVO                                                           */
/*                                                                    */
/* A caça no pântano: derrotar META_JACARES jacarés a golpes. Eles só */
/* vivem na água do pântano, que nunca fica perto do início; por isso  */
/* a tela mostra uma seta e a distância até o mais próximo. Ao cumprir */
/* há TEMPO_FESTA segundos de confete, e então a tela de vitória.     */
/* Morrer não zera a contagem; NOVA PARTIDA zera.                     */
/* ================================================================== */

Objetivo objetivo = { .jacares = 0 };

int objetivoCumprido(int jacares)
{
    return jacares >= META_JACARES;
}

void contaInimigoDerrotado(int tipo)
{
    if (tipo != INIMIGO_JACARE || objetivo.cumprido) return;
    objetivo.jacares++;
    if (objetivoCumprido(objetivo.jacares)) {
        objetivo.cumprido = 1;
        objetivo.festa = TEMPO_FESTA;
        s11_vitoria();
    }
}

void reiniciaObjetivo(void)
{
    memset(&objetivo, 0, sizeof objetivo);
}

/* ------------------------------------------------------------------ */
/* O pântano mais próximo de (x, z). Não é preciso ter o pedaço        */
/* gerado: fatorPantano é uma função pura da posição e da semente,     */
/* então dá para perguntar a qualquer distância. Olha quadrados cada   */
/* vez maiores, de PASSO_BUSSOLA em PASSO_BUSSOLA colunas, e guarda a  */
/* coluna de pântano mais próxima do primeiro quadrado que tiver uma.  */
/* ------------------------------------------------------------------ */

int procuraPantano(float x, float z, float *px, float *pz)
{
    int cx = (int)floorf(x), cz = (int)floorf(z), r, i, j;

    for (r = 0; r <= RAIO_BUSSOLA; r++) {
        float melhor = INFINITO;

        for (i = -r; i <= r; i++)
            for (j = -r; j <= r; j++) {
                float dx = (float)(i * PASSO_BUSSOLA), dz = (float)(j * PASSO_BUSSOLA);

                if (abs(i) != r && abs(j) != r) continue;       /* só a borda do quadrado */
                if (dx * dx + dz * dz >= melhor) continue;
                /* pleno, e não só a divisa: é onde há água e jacaré */
                if (fatorPantano(cx + i * PASSO_BUSSOLA, cz + j * PASSO_BUSSOLA) < 0.95f) continue;
                melhor = dx * dx + dz * dz;
                *px = cx + dx;
                *pz = cz + dz;
            }
        if (melhor < INFINITO) return 1;
    }
    return 0;
}

/* Para que lado fica o deslocamento (dx, dz), visto por quem olha com esse
   yaw: 0 em frente, 90 à direita, 180 atrás, -90 à esquerda. atan2(dx, -dz)
   é o yaw que olharia direto para lá (o inverso de direcaoDoOlhar). */
float rumoDoAlvo(float dx, float dz, float yaw)
{
    float r = fmodf(atan2f(dx, -dz) * 180.0f / PI - yaw, 360.0f);

    if (r > 180.0f)   r -= 360.0f;
    if (r <= -180.0f) r += 360.0f;
    return r;
}

void atualizaObjetivo(float dt)
{
    objetivo.proximaBusca -= dt;
    if (objetivo.proximaBusca <= 0.0f) {
        objetivo.proximaBusca = INTERVALO_BUSSOLA;
        objetivo.noPantano = ehPantano((int)floorf(jogador.corpo.x), (int)floorf(jogador.corpo.z));
        objetivo.achouPantano = procuraPantano(jogador.corpo.x, jogador.corpo.z,
                                               &objetivo.alvoX, &objetivo.alvoZ);
    }

    if (!objetivo.cumprido) {
        objetivo.tempo += dt;
        return;
    }
    if (objetivo.festa <= 0.0f) return;     /* a tela de vitória já foi mostrada */
    objetivo.acumuladorConfete += dt;
    while (objetivo.acumuladorConfete > 0.05f) {    /* chove em volta, cada punhado de uma cor */
        static const float cores[6][3] = { {1.0f,0.25f,0.25f}, {1.0f,0.80f,0.15f}, {0.25f,0.85f,0.35f},
                                           {0.25f,0.60f,1.0f}, {0.85f,0.35f,0.95f}, {1.0f,1.0f,1.0f} };
        int c = (int)(s11rand() * 6.0f);
        float a = s11rand() * 2.0f * PI, d = 1.5f + 3.5f * s11rand();

        objetivo.acumuladorConfete -= 0.05f;
        emitir(S11_CONFETE, jogador.corpo.x + d * cosf(a), jogador.corpo.y + 3.5f,
               jogador.corpo.z + d * sinf(a), 4, cores[c][0], cores[c][1], cores[c][2]);
    }
    objetivo.festa -= dt;
    if (objetivo.festa <= 0.0f) mostraTela(ESTADO_VITORIA);
}
