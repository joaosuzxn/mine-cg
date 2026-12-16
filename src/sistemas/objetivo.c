#include "jogo.h"
#include "sistemas/objetivo.h"
#include "sistemas/particulas.h"
#include "sistemas/audio.h"
#include "mundo/fabrica.h"
#include "entidades/perfuminhos.h"
#include "entidades/jogador.h"
#include "interface/interface.h"

/* ================================================================== */
/* OBJETIVO                                                           */
/*                                                                    */
/* Salvar META_RESGATES perfuminhos da fábrica do WePinky, quebrando  */
/* os moedores das linhas (entidades/perfuminhos avisa cada um). O    */
/* bioma nunca fica perto do início; por isso a tela mostra uma seta  */
/* e a distância até a fábrica mais próxima que ainda tenha moedor.   */
/* Ao cumprir há TEMPO_FESTA segundos de confete, e então a tela de   */
/* vitória. Morrer não zera a contagem; NOVA PARTIDA zera e conserta  */
/* os moedores.                                                       */
/* ================================================================== */

Objetivo objetivo = { .resgates = 0 };

int objetivoCumprido(int resgates)
{
    return resgates >= META_RESGATES;
}

void contaResgate(void)
{
    objetivo.proximaBusca = 0.0f;           /* a fábrica pode ter ficado sem moedor */
    if (objetivo.cumprido) return;
    objetivo.resgates++;
    if (objetivoCumprido(objetivo.resgates)) {
        objetivo.cumprido = 1;
        objetivo.festa = TEMPO_FESTA;
        s11_vitoria();
    }
}

void contaPerda(void)
{
    if (!objetivo.cumprido) objetivo.perdidos++;
}

void reiniciaObjetivo(void)
{
    memset(&objetivo, 0, sizeof objetivo);
    esvaziaPerfuminhos();
    consertaMoedores();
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
    Fabrica f;

    objetivo.proximaBusca -= dt;
    if (objetivo.proximaBusca <= 0.0f) {
        objetivo.proximaBusca = INTERVALO_BUSSOLA;
        objetivo.naFabrica = naAreaDaFabrica((int)floorf(jogador.corpo.x), (int)floorf(jogador.corpo.z), 0);
        objetivo.achouFabrica = procuraFabrica(jogador.corpo.x, jogador.corpo.z, &f);
        if (objetivo.achouFabrica) {        /* a porta do lado das máquinas */
            objetivo.alvoX = f.x - 1.0f;
            objetivo.alvoZ = f.z + LARGURA_FABRICA / 2.0f;
        }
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
