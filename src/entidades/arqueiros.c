#include "jogo.h"
#include "entidades/arqueiros.h"
#include "entidades/flechas.h"
#include "entidades/jogador.h"
#include "entidades/ferramentas.h"
#include "entidades/itens.h"
#include "mundo/corpo.h"
#include "mundo/mira.h"
#include "render/render.h"
#include "sistemas/audio.h"

/* ================================================================== */
/* ARQUEIROS                                                          */
/*                                                                    */
/* Um esqueleto com arco. Fica sempre de frente para o jogador: se    */
/* ele está além de ALCANCE_ARQUEIRO, se aproxima; se está mais perto */
/* que DISTANCIA_RECUO_ARQUEIRO, recua (de frente); no meio, para.    */
/* A cada OLHAR_ARQUEIRO segundos testa a linha de visada do arco ao  */
/* peito do jogador; sem bloco no caminho, atira, e só de novo depois */
/* de RECARGA_ARCO. Ao passar a enxergar o jogador, a recarga recomeça */
/* inteira: ele não atira no instante em que sai de trás da parede.   */
/* ================================================================== */

Arqueiros arqueiros = { .num = 0 };

#define ALTURA_ARCO   1.4f          /* de onde sai a flecha */
#define ALTURA_PEITO  1.2f          /* aonde ela vai, no jogador */

int criaArqueiro(float x, float y, float z)
{
    Arqueiro *a;

    if (arqueiros.num >= MAX_ARQUEIROS) return 0;
    a = &arqueiros.lista[arqueiros.num++];
    iniciaInimigo(&a->base, x, y, z, LARGURA_INIMIGO, ALTURA_INIMIGO, VIDA_ARQUEIRO);
    a->recarga = RECARGA_ARCO;
    a->olhar = 0.0f;                /* testa a visada já no primeiro quadro */
    a->veJogador = 0;
    return 1;
}

/* Tira o i-ésimo (troca pelo último); também usada ao sumirem de dia */
void removeArqueiro(int i)
{
    arqueiros.lista[i] = arqueiros.lista[--arqueiros.num];
}

/* Para onde o arqueiro anda, dado a que distância (horizontal) está do
   jogador: +1 em direção a ele, -1 para longe, 0 parado. Nos limites
   (12 e 7) ele fica parado. */
int movimentoDoArqueiro(float distancia)
{
    if (distancia > ALCANCE_ARQUEIRO) return 1;
    if (distancia < DISTANCIA_RECUO_ARQUEIRO) return -1;
    return 0;
}

/* 1 se nenhum bloco sólido separa (ox,oy,oz) de (ax,ay,az); planta e
   tocha não bloqueiam (é a regra de segmentoContraBlocos) */
static int temVisada(float ox, float oy, float oz, float ax, float ay, float az)
{
    float dx = ax - ox, dy = ay - oy, dz = az - oz;
    float dist = sqrtf(dx * dx + dy * dy + dz * dz), t;

    if (dist < 0.001f) return 1;
    return !segmentoContraBlocos(ox, oy, oz, dx / dist, dy / dist, dz / dist, dist, &t);
}

/* Todos os arqueiros, a cada atualização. Quem fere o jogador são as
   flechas, que têm seu próprio laço; aqui nada devolve. */
void atualizaArqueiros(float dt)
{
    int i;

    for (i = 0; i < arqueiros.num; i++) {
        Arqueiro *a = &arqueiros.lista[i];
        Corpo *c = &a->base.corpo;
        float dx = jogador.corpo.x - c->x, dz = jogador.corpo.z - c->z;
        float distancia = sqrtf(dx * dx + dz * dz);
        float mx = 0.0f, mz = 0.0f;

        if (distancia > 0.001f) {
            int mov = movimentoDoArqueiro(distancia);

            a->base.yaw = atan2f(dx, -dz) * 180.0f / PI;     /* sempre de frente */
            mx = dx / distancia * mov;                       /* recuando, de costas para onde anda */
            mz = dz / distancia * mov;
        }
        passoDeInimigo(&a->base, mx, mz, VELOCIDADE_INIMIGO, dt);

        a->olhar -= dt;
        if (a->olhar <= 0.0f) {
            int via = temVisada(c->x, c->y + ALTURA_ARCO, c->z,
                                jogador.corpo.x, jogador.corpo.y + ALTURA_PEITO, jogador.corpo.z);

            if (via && !a->veJogador) a->recarga = RECARGA_ARCO;
            a->veJogador = via;
            a->olhar = OLHAR_ARQUEIRO;
        }

        if (a->recarga > 0.0f) a->recarga -= dt;
        /* só atira entre 7 e 12 blocos e recuando; aproximando-se, não */
        if (a->veJogador && a->recarga <= 0.0f && distancia <= ALCANCE_ARQUEIRO) {
            float v[3];

            /* o desvio (s11rand em direcaoDaFlecha) é o aceito: pontaria não precisa se repetir */
            direcaoDaFlecha(c->x, c->y + ALTURA_ARCO, c->z,
                            jogador.corpo.x, jogador.corpo.y + ALTURA_PEITO, jogador.corpo.z,
                            DESVIO_FLECHA, v);
            atiraFlecha(c->x, c->y + ALTURA_ARCO, c->z, v[0], v[1], v[2]);
            s11_arco(c->x, c->y + ALTURA_ARCO, c->z);
            a->recarga = RECARGA_ARCO;
        }
    }
}

/* Golpe com dano, empurrão (ex, ez) e, sem vida, o item "osso". Quem
   chama de um laço percorre o vetor de trás para frente. */
void fereArqueiro(int i, int dano, float ex, float ez)
{
    Arqueiro *e = &arqueiros.lista[i];

    if (golpeiaComEmpurrao(&e->base, dano, ex, ez)) {
        criaItem(ARQUEIRO_OSSO, e->base.corpo.x, e->base.corpo.y, e->base.corpo.z);
        removeArqueiro(i);
        atualizaMira();                     /* o índice mirado mudou */
    }
}

/* Golpe do jogador: empurra para longe dele, como no zumbi */
void atacaArqueiro(int i)
{
    float dx, dz;

    direcaoDoGolpeDoJogador(&arqueiros.lista[i].base, &dx, &dz);
    fereArqueiro(i, danoDoGolpe(ferramentaNaMao()), dx * RECUO_HORIZONTAL, dz * RECUO_HORIZONTAL);
}

/* ------------------------------------------------------------------ */
/* Desenho: esqueleto levado aos pés e girado por -yaw (frente = -z).  */
/*   y 1.8  cabeça (0,4) com as órbitas escuras                        */
/*   y 1.4  ombro: tronco fino e braços de 0,1                         */
/*   y 0.7  quadril: pernas finas, em fases opostas                    */
/* O braço esquerdo segura o arco (três caixas marrons finas) e sobe a */
/* 90 graus quando a recarga chega a 0,5 s; logo depois do tiro ele    */
/* está baixo e vai subindo. Sem ver o jogador, fica baixo.            */
/* ------------------------------------------------------------------ */

void desenhaArqueiro(const Arqueiro *a)
{
    int osso = a->base.ferido > 0.0f ? ZUMBI_DANO : ARQUEIRO_OSSO;
    float quadril = COMPRIMENTO_MEMBRO;
    float ombro   = 2.0f * COMPRIMENTO_MEMBRO;
    float angulo  = BALANCO_MAXIMO * a->base.amplitude * sinf(a->base.fase);
    float anguloArco = 20.0f;       /* ângulo do braço do arco */

    if (a->veJogador) {
        float f = (a->recarga - 0.5f) / (RECARGA_ARCO - 0.5f);   /* 0 = pronto, 1 = acabou de atirar */

        if (f < 0.0f) f = 0.0f;
        if (f > 1.0f) f = 1.0f;
        anguloArco = 90.0f - 70.0f * f;
    }

    glPushMatrix();
    glTranslatef(a->base.corpo.x, a->base.corpo.y, a->base.corpo.z);
    glRotatef(-a->base.yaw, 0.0f, 1.0f, 0.0f);

    membro(-0.1f, quadril,  angulo, 0.1f, osso, osso, 0.3f);       /* pernas finas */
    membro( 0.1f, quadril, -angulo, 0.1f, osso, osso, 0.3f);

    caixa(osso, -0.15f, quadril, -0.07f, 0.3f, COMPRIMENTO_MEMBRO, 0.14f);   /* tronco fino */

    membro(-0.25f, ombro, anguloArco, 0.1f, osso, osso, 0.3f);           /* esquerdo: o do arco */
    membro( 0.25f, ombro, 90.0f - 0.3f * anguloArco + 0.3f * angulo, 0.1f, osso, osso, 0.3f);

    caixa(osso, -0.2f, ombro, -0.2f, 0.4f, 0.4f, 0.4f);            /* cabeça */
    caixa(ZUMBI_CALCA, -0.15f, ombro + 0.2f, -0.205f, 0.1f, 0.1f, 0.01f);   /* órbitas escuras */
    caixa(ZUMBI_CALCA,  0.05f, ombro + 0.2f, -0.205f, 0.1f, 0.1f, 0.01f);

    /* o arco, na mão esquerda: gira junto com o braço (a mão fica a 0,7 do
       ombro, em -y local). Com o braço a 90 graus, +z local é para baixo:
       o arco fica de pé, com as pontas curvadas para o ombro */
    glPushMatrix();
    glTranslatef(-0.25f, ombro, 0.0f);
    glRotatef(anguloArco, 1.0f, 0.0f, 0.0f);
    caixa(TRONCO, -0.03f, -0.74f, -0.08f, 0.06f, 0.1f, 0.16f);        /* o punho */
    caixa(TRONCO, -0.03f, -0.68f, -0.40f, 0.06f, 0.1f, 0.34f);        /* a ponta de cima */
    caixa(TRONCO, -0.03f, -0.68f,  0.06f, 0.06f, 0.1f, 0.34f);        /* a de baixo */
    glPopMatrix();

    glPopMatrix();
}
