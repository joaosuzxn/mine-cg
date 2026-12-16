#include "jogo.h"
#include "mundo/explosao.h"
#include "mundo/mundo.h"
#include "mundo/mira.h"
#include "mundo/tocha.h"
#include "entidades/jogador.h"
#include "entidades/inimigos.h"
#include "entidades/explosivos.h"
#include "entidades/arqueiros.h"
#include "entidades/batons.h"
#include "sistemas/audio.h"
#include "sistemas/particulas.h"

/* ================================================================== */
/* EXPLOSÃO                                                           */
/*                                                                    */
/* Dois raios com centro no mesmo ponto:                              */
/*   RAIO_EXPLOSAO       os blocos cujo centro está dentro viram ar   */
/*   RAIO_DANO_EXPLOSAO  quem está dentro leva dano e é empurrado     */
/* O dano cai em linha reta, de DANO_EXPLOSAO no centro a 0 na borda  */
/* do raio de dano; o empurrão cai do mesmo jeito.                    */
/*                                                                    */
/* A ordem é obrigatória: blocos, inimigos, fumaça e som, mira e, por */
/* último, o jogador. Se o jogador morre, feriJogador esvazia os      */
/* vetores de inimigos; ferindo-o por último, nenhum laço aqui lê um  */
/* vetor esvaziado. Os inimigos são percorridos de trás para frente   */
/* porque matar um troca-o pelo último do vetor.                      */
/* ------------------------------------------------------------------ */

/* Dano a d blocos do centro: linear, arredondado para o inteiro mais perto */
int danoDaExplosao(float d)
{
    if (d >= RAIO_DANO_EXPLOSAO) return 0;
    return (int)floorf(DANO_EXPLOSAO * (1.0f - d / RAIO_DANO_EXPLOSAO) + 0.5f);
}

/* Água, obsidiana e o fundo do mundo (y = 0) resistem; o resto some */
int celulaExplode(int tipo, int y)
{
    if (y <= 0) return 0;
    return tipo != VAZIO && tipo != AGUA && tipo != OBSIDIANA && tipo != MOEDOR;
}

/* Distância 3D do centro (cx, cy, cz) ao ponto (px, py, pz) e o empurrão
   horizontal (ex, ez): para fora do centro, com o tamanho que a
   explosão dá a essa distância. */
static float distanciaEEmpurrao(float cx, float cy, float cz,
                                float px, float py, float pz, float *ex, float *ez)
{
    float dx = px - cx, dy = py - cy, dz = pz - cz;
    float d = sqrtf(dx * dx + dy * dy + dz * dz);
    float horizontal = sqrtf(dx * dx + dz * dz);
    float forca = RECUO_HORIZONTAL * (1.0f - d / RAIO_DANO_EXPLOSAO);

    if (horizontal < 0.001f || forca <= 0.0f) { *ex = 0.0f; *ez = 0.0f; }
    else { *ex = dx / horizontal * forca;  *ez = dz / horizontal * forca; }
    return d;
}

/* Abre a esfera de blocos, com no máximo MAX_FRAGMENTOS_EXPLOSAO emissões
   de fragmentos (o vetor de partículas é pequeno). */
static void abreEsfera(float cx, float cy, float cz)
{
    int raio = (int)ceilf(RAIO_EXPLOSAO);
    int x0 = (int)floorf(cx), y0 = (int)floorf(cy), z0 = (int)floorf(cz);
    int x, y, z, retirados = 0, emissoes = 0;

    /* Primeiro as tochas que estão dentro da esfera: somem sem item. Se
       ficassem para o laço principal, o bloco de apoio, visitado antes,
       as soltaria como item (soltaTochasSemApoio); assim só solta item a
       tocha de fora, cujo apoio explodiu. */
    for (x = x0 - raio; x <= x0 + raio; x++)
    for (y = y0 - raio; y <= y0 + raio; y++)
    for (z = z0 - raio; z <= z0 + raio; z++) {
        float dx = x + 0.5f - cx, dy = y + 0.5f - cy, dz = z + 0.5f - cz;

        if (dx * dx + dy * dy + dz * dz > RAIO_EXPLOSAO * RAIO_EXPLOSAO) continue;
        if (!dentroDoMundo(x, y, z) || !ehTocha(blocoNoMundo(x, y, z))) continue;
        if (celulaExplode(blocoNoMundo(x, y, z), y)) tiraBloco(x, y, z, 0);
    }

    for (x = x0 - raio; x <= x0 + raio; x++)
    for (y = y0 - raio; y <= y0 + raio; y++)
    for (z = z0 - raio; z <= z0 + raio; z++) {
        float dx = x + 0.5f - cx, dy = y + 0.5f - cy, dz = z + 0.5f - cz;
        int tipo;

        if (dx * dx + dy * dy + dz * dz > RAIO_EXPLOSAO * RAIO_EXPLOSAO) continue;
        if (!dentroDoMundo(x, y, z)) continue;
        tipo = blocoNoMundo(x, y, z);
        if (!celulaExplode(tipo, y)) continue;
        if (!tiraBloco(x, y, z, 0)) continue;  /* registro de alterações cheio: o bloco fica */

        /* um punhado de fragmentos, um a cada três blocos, com a cor do bloco */
        if (retirados++ % 3 == 0 && emissoes < MAX_FRAGMENTOS_EXPLOSAO) {
            float r, g, b;
            corBloco(tipo, &r, &g, &b);
            emitir(S11_FRAGMENTO, x + 0.5f, y + 0.5f, z + 0.5f, 2, r, g, b);
            emissoes++;
        }

        /* (a planta sobre a célula tirada, a fita pendurada e a pétala
           sobre a água somem sozinhos: tiraBloco chama soltaPlantasSemApoio) */
    }
}

int explode(float cx, float cy, float cz)
{
    float ex, ez, d;
    int i, dano, k;

    /* (a) os blocos */
    abreEsfera(cx, cy, cz);

    /* (b) os inimigos, cada vetor de trás para frente */
    for (i = inimigos.num - 1; i >= 0; i--) {
        const Inimigo *e = &inimigos.lista[i];

        d = distanciaEEmpurrao(cx, cy, cz, e->corpo.x, e->corpo.y + e->corpo.altura / 2.0f,
                               e->corpo.z, &ex, &ez);
        dano = danoDaExplosao(d);
        if (dano > 0) fereInimigo(i, dano, ex, ez);
    }
    for (i = explosivos.num - 1; i >= 0; i--) {
        const Inimigo *e = &explosivos.lista[i].base;

        d = distanciaEEmpurrao(cx, cy, cz, e->corpo.x, e->corpo.y + e->corpo.altura / 2.0f,
                               e->corpo.z, &ex, &ez);
        dano = danoDaExplosao(d);
        if (dano > 0) fereExplosivo(i, dano, ex, ez);
    }
    for (i = arqueiros.num - 1; i >= 0; i--) {
        const Inimigo *e = &arqueiros.lista[i].base;

        d = distanciaEEmpurrao(cx, cy, cz, e->corpo.x, e->corpo.y + e->corpo.altura / 2.0f,
                               e->corpo.z, &ex, &ez);
        dano = danoDaExplosao(d);
        if (dano > 0) fereArqueiro(i, dano, ex, ez);
    }
    for (i = batons.num - 1; i >= 0; i--) {
        const Inimigo *e = &batons.lista[i].base;

        d = distanciaEEmpurrao(cx, cy, cz, e->corpo.x, e->corpo.y + e->corpo.altura / 2.0f,
                               e->corpo.z, &ex, &ez);
        dano = danoDaExplosao(d);
        if (dano > 0) fereBatom(i, dano, ex, ez);
    }

    /* (c) fumaça espalhada pela bola de fogo, e o som */
    for (k = 0; k < 6; k++)
        emitir(S11_FUMACA, cx + (s11rand() - 0.5f) * 2.0f * RAIO_EXPLOSAO * 0.5f,
               cy + (s11rand() - 0.5f) * RAIO_EXPLOSAO * 0.5f,
               cz + (s11rand() - 0.5f) * 2.0f * RAIO_EXPLOSAO * 0.5f,
               FUMACA_EXPLOSAO / 6, 0.30f, 0.30f, 0.30f);
    s11_explosao(cx, cy, cz);

    /* (d) o que está sob a mira pode ter mudado */
    atualizaMira();

    /* (e) por último o jogador: se morrer, os vetores já foram esvaziados */
    d = distanciaEEmpurrao(cx, cy, cz, jogador.corpo.x, jogador.corpo.y + ALTURA_JOGADOR / 2.0f,
                           jogador.corpo.z, &ex, &ez);
    dano = danoDaExplosao(d);
    if (dano <= 0) return 0;
    jogador.kx = ex;
    jogador.kz = ez;
    jogador.corpo.vy = RECUO_VERTICAL * (1.0f - d / RAIO_DANO_EXPLOSAO);   /* o empurrão sobe */
    return feriJogador(dano, 1, "Explodiu");
}
