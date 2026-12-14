#include "jogo.h"
#include "entidades/inimigos.h"
#include "mundo/mundo.h"
#include "mundo/luz.h"
#include "mundo/tocha.h"
#include "mundo/corpo.h"
#include "entidades/jogador.h"
#include "entidades/itens.h"
#include "mundo/mira.h"
#include "render/render.h"
#include "render/ceu.h"
#include "sistemas/audio.h"
#include "interface/interface.h"

/* ================================================================== */
/* INIMIGOS                                                           */
/*                                                                    */
/* Caixas articuladas (tronco, cabeça, braços e pernas), com a mesma  */
/* física do personagem. Perseguem o jogador, ferem por contato,      */
/* recuam quando atingidos e, sem vida, somem deixando um item. Só    */
/* surgem à noite.                                                    */
/* ================================================================== */


/* Os zumbis vivos, quantos são e os dois temporizadores de surgir e sumir. */
Inimigos inimigos = { .num = 0, .tempoSurgir = INTERVALO_SPAWN, .tempoSumir = 1.0f };

/* ------------------------------------------------------------------ */
/* Raio contra caixa alinhada aos eixos, pelo método das placas. Em   */
/* cada eixo, o par de planos da caixa define o trecho do raio entre  */
/* eles, de t1 a t2. O raio acerta a caixa quando os trechos dos três */
/* eixos se sobrepõem: o maior dos começos é menor que o menor dos    */
/* fins. Um eixo paralelo ao raio não tem trecho: ou o raio está      */
/* dentro das duas placas (e o eixo não restringe nada), ou fora (e   */
/* erra). entrada recebe o t em que o raio entra na caixa.            */
/* ------------------------------------------------------------------ */

int raioContraCaixa(float ox, float oy, float oz, float dx, float dy, float dz,
                    const float minimo[3], const float maximo[3], float *entrada)
{
    const float origem[3]  = { ox, oy, oz };
    const float direcao[3] = { dx, dy, dz };
    float maiorInicio = 0.0f, menorFim = INFINITO;
    int eixo;

    for (eixo = 0; eixo < 3; eixo++) {
        float t1, t2;

        if (fabsf(direcao[eixo]) < 1e-8f) {
            if (origem[eixo] < minimo[eixo] || origem[eixo] > maximo[eixo])
                return 0;
            continue;
        }
        t1 = (minimo[eixo] - origem[eixo]) / direcao[eixo];
        t2 = (maximo[eixo] - origem[eixo]) / direcao[eixo];
        if (t1 > t2) { float troca = t1; t1 = t2; t2 = troca; }

        if (t1 > maiorInicio) maiorInicio = t1;
        if (t2 < menorFim)    menorFim = t2;
        if (maiorInicio > menorFim) return 0;       /* os trechos não se tocam */
    }
    *entrada = maiorInicio;
    return 1;
}

/* ------------------------------------------------------------------ */
/* Criação e remoção. A remoção troca o inimigo pelo último do vetor. */
/* ------------------------------------------------------------------ */

int criaInimigo(float x, float y, float z)
{
    Inimigo *e;

    if (inimigos.num >= MAX_INIMIGOS) return 0;
    e = &inimigos.lista[inimigos.num++];
    e->corpo.x = x;  e->corpo.y = y;  e->corpo.z = z;
    e->corpo.vy = 0.0f;  e->kx = 0.0f;  e->kz = 0.0f;
    e->corpo.largura = LARGURA_INIMIGO;  e->corpo.altura = ALTURA_INIMIGO;
    e->corpo.noChao = 0;
    e->yaw = 0.0f;
    e->fase = 0.0f;  e->amplitude = 0.0f;
    e->ferido = 0.0f;
    e->vida = VIDA_INIMIGO;
    return 1;
}

static void removeInimigo(int i)
{
    inimigos.lista[i] = inimigos.lista[--inimigos.num];
}

/* ------------------------------------------------------------------ */
/* Atualização de um inimigo, com o tempo de quadro dt:               */
/*   perseguição  vetor horizontal até o jogador, normalizado, vezes  */
/*                velocidade e dt; para a PARADA_INIMIGO do jogador   */
/*   orientação   yaw = atan2(dx, -dz): o inverso de direcaoDoOlhar,  */
/*                que dá (sen yaw, -cos yaw) para o yaw da câmera     */
/*   física       gravidade e colisão eixo a eixo, como o personagem; */
/*                bloqueado na horizontal e apoiado, ele pula (sobe   */
/*                degraus)                                            */
/*   recuo        velocidade extra horizontal que decai rápido        */
/*   animação     como a do personagem: a fase avança com a distância */
/*                andada e a amplitude cai a zero quando ele para     */
/* ------------------------------------------------------------------ */

void atualizaInimigo(Inimigo *e, float dt)
{
    float dx = jogador.corpo.x - e->corpo.x, dz = jogador.corpo.z - e->corpo.z;
    float distancia = sqrtf(dx * dx + dz * dz);
    float mx = 0.0f, mz = 0.0f;
    float antesX = e->corpo.x, antesZ = e->corpo.z, andou;
    float vx, vz;
    int b;

    if (distancia > 0.001f)
        e->yaw = atan2f(dx, -dz) * 180.0f / PI;
    if (distancia > PARADA_INIMIGO) {
        mx = dx / distancia;                /* direção unitária no chão */
        mz = dz / distancia;
    }

    vx = mx * VELOCIDADE_INIMIGO + e->kx;
    vz = mz * VELOCIDADE_INIMIGO + e->kz;
    e->kx -= e->kx * fminf(1.0f, 8.0f * dt);    /* o recuo se esgota */
    e->kz -= e->kz * fminf(1.0f, 8.0f * dt);

    e->corpo.vy -= GRAVIDADE * dt;
    if (e->corpo.vy < -VELOCIDADE_QUEDA_MAXIMA) e->corpo.vy = -VELOCIDADE_QUEDA_MAXIMA;

    b = moveCorpo(&e->corpo, vx * dt, e->corpo.vy * dt, vz * dt);
    if (b & (BLOQ_BAIXO | BLOQ_CIMA)) e->corpo.vy = 0.0f;
    if ((b & BLOQ_BAIXO) && (b & (BLOQ_X | BLOQ_Z)) && (mx != 0.0f || mz != 0.0f))
        e->corpo.vy = VELOCIDADE_PULO;            /* um bloco na frente: pula */

    andou = sqrtf((e->corpo.x - antesX) * (e->corpo.x - antesX) +
                  (e->corpo.z - antesZ) * (e->corpo.z - antesZ));
    e->fase += andou * FASE_POR_BLOCO;
    if (andou > 0.0f) e->amplitude += VELOCIDADE_AMPLITUDE * dt;
    else              e->amplitude -= VELOCIDADE_AMPLITUDE * dt;
    if (e->amplitude > 1.0f) e->amplitude = 1.0f;
    if (e->amplitude < 0.0f) e->amplitude = 0.0f;

    if (e->ferido > 0.0f) e->ferido -= dt;
}

/* ------------------------------------------------------------------ */
/* Surgimento: sobre um bloco sólido de chão (nem água, nem folha, nem */
/* vidro, nem nuvem) onde a caixa do inimigo caiba, a pelo menos      */
/* DISTANCIA_SPAWN do jogador, para não aparecer diante dele.         */
/* Sorteia colunas do mapa e olha de cima para baixo.                 */
/* ------------------------------------------------------------------ */

/* y dos pés de um inimigo que surja na coluna (x, z), ou -1 */
static int chaoParaSurgir(int x, int z)
{
    int y;

    for (y = ALTURA_MUNDO - 1; y >= 0; y--) {
        int tipo = blocoNoMundo(x, y, z);

        if (tipo == VAZIO || tipo == NUVEM) continue;
        if (ehTocha(tipo)) return -1;        /* tocha no topo: a coluna é dela */
        if (tipo == AGUA || tipo == FOLHA || tipo == TRONCO || tipo == VIDRO ||
            tipo == CHAPEU_COGUMELO || tipo == CAULE_COGUMELO || tipo == CERCA)
            return -1;
        /* a luz da tocha espanta: com nível >= LUZ_SEM_ZUMBI no ar acima do
           chão, nada nasce (nivelDeLuz é 0 onde não há tocha por perto) */
        if (nivelDeLuz(x, y + 1, z) >= LUZ_SEM_ZUMBI) return -1;
        return caixaLivre(x + 0.5f, (float)(y + 1), z + 0.5f,
                          LARGURA_INIMIGO, ALTURA_INIMIGO) ? y + 1 : -1;
    }
    return -1;
}

static void surgeEDesaparece(float dt)
{
    int tentativa;

    if (!ehNoite()) {
        if (DESAPARECEM_DE_DIA && inimigos.num > 0) {
            inimigos.tempoSumir -= dt;               /* um por segundo, sem item */
            if (inimigos.tempoSumir <= 0.0f) {
                removeInimigo(0);
                inimigos.tempoSumir = 1.0f;
            }
        }
        return;
    }

    inimigos.tempoSurgir -= dt;
    if (inimigos.tempoSurgir > 0.0f || inimigos.num >= MAX_INIMIGOS) return;
    inimigos.tempoSurgir = INTERVALO_SPAWN;

    for (tentativa = 0; tentativa < 20; tentativa++) {
        /* perto do personagem, até 16 colunas para cada lado; o rand()
           serve aqui: o lugar em que o zumbi surge não precisa se repetir */
        int x = (int)floorf(jogador.corpo.x) + rand() % 33 - 16;
        int z = (int)floorf(jogador.corpo.z) + rand() % 33 - 16;
        float dx = x + 0.5f - jogador.corpo.x, dz = z + 0.5f - jogador.corpo.z;
        int y;

        if (dx * dx + dz * dz < DISTANCIA_SPAWN * DISTANCIA_SPAWN) continue;
        y = chaoParaSurgir(x, z);
        if (y < 0) continue;
        criaInimigo(x + 0.5f, (float)y, z + 0.5f);
        return;
    }
}

/* ------------------------------------------------------------------ */
/* Todos os inimigos, a cada atualização. O contato é a sobreposição  */
/* da caixa do inimigo com a do personagem (o teste da semana 5, nos  */
/* três eixos). Cada contato tira vida e liga uma invulnerabilidade   */
/* curta, para a vida não cair em todos os quadros seguidos.          */
/* ------------------------------------------------------------------ */

void atualizaInimigos(float dt)
{
    int i;

    surgeEDesaparece(dt);
    if (jogador.invulnerabilidade > 0.0f) jogador.invulnerabilidade -= dt;

    for (i = 0; i < inimigos.num; i++) {
        Inimigo *e = &inimigos.lista[i];

        atualizaInimigo(e, dt);

        if (jogador.invulnerabilidade <= 0.0f &&
            fabsf(e->corpo.x - jogador.corpo.x) < LARGURA_INIMIGO / 2.0f + LARGURA_JOGADOR / 2.0f &&
            fabsf(e->corpo.z - jogador.corpo.z) < LARGURA_INIMIGO / 2.0f + LARGURA_JOGADOR / 2.0f &&
            e->corpo.y < jogador.corpo.y + ALTURA_JOGADOR && jogador.corpo.y < e->corpo.y + ALTURA_INIMIGO) {
            jogador.vida -= DANO_CONTATO;
            jogador.invulnerabilidade = INVULNERAVEL_TEMPO;
            ui.tituloSujo = 1;
            s11_dano_jogador(jogador.vida <= 0); /* um som por dano efetivo */
            if (jogador.vida <= 0) {
                reapareceJogador();
                return;                     /* o vetor foi esvaziado */
            }
        }
    }
}

/* Golpe do jogador: tira vida e empurra o inimigo para longe do jogador,
   com um saltinho. Sem vida, ele sai do vetor e deixa um item. */
void atacaInimigo(int i)
{
    Inimigo *e = &inimigos.lista[i];
    float dx = e->corpo.x - jogador.corpo.x, dz = e->corpo.z - jogador.corpo.z;
    float distancia = sqrtf(dx * dx + dz * dz);

    if (distancia < 0.001f) { dx = 0.0f; dz = -1.0f; distancia = 1.0f; }

    s11_hit(e->corpo.x, e->corpo.y + 1.0f, e->corpo.z);       /* som e fragmentos (semana 11) */
    e->vida -= DANO_ATAQUE;
    e->ferido = 0.3f;
    e->kx = dx / distancia * RECUO_HORIZONTAL;
    e->kz = dz / distancia * RECUO_HORIZONTAL;
    e->corpo.vy = RECUO_VERTICAL;

    if (e->vida <= 0) {
        criaItem(ZUMBI_PELE, e->corpo.x, e->corpo.y, e->corpo.z);
        removeInimigo(i);
        atualizaMira();                     /* o índice mirado mudou */
    }
}

/* ------------------------------------------------------------------ */
/* Desenho hierárquico. O inimigo inteiro é levado aos pés e girado   */
/* por -yaw, como o personagem; cada peça é posicionada em relação a  */
/* isso, então mover o tronco move tudo. As pernas e os braços são    */
/* desenhados por membro(): pendurados abaixo da origem, girados e    */
/* só então levados à articulação, para girarem em torno do quadril   */
/* e do ombro, e não do próprio centro (a ordem das transformações    */
/* não comuta: ver membro()).                                         */
/*                                                                    */
/*   y 1.8   cabeça                                                   */
/*   y 1.4   ombro: tronco e braços (estendidos para a frente)        */
/*   y 0.7   quadril: pernas, em fases opostas                        */
/*   y 0     pés                                                      */
/* ------------------------------------------------------------------ */

void desenhaInimigo(const Inimigo *e)
{
    int pele   = e->ferido > 0.0f ? ZUMBI_DANO : ZUMBI_PELE;
    int camisa = e->ferido > 0.0f ? ZUMBI_DANO : ZUMBI_CAMISA;
    int calca  = e->ferido > 0.0f ? ZUMBI_DANO : ZUMBI_CALCA;
    float quadril = COMPRIMENTO_MEMBRO;
    float ombro   = 2.0f * COMPRIMENTO_MEMBRO;
    float angulo  = BALANCO_MAXIMO * e->amplitude * sinf(e->fase);

    glPushMatrix();
    glTranslatef(e->corpo.x, e->corpo.y, e->corpo.z);
    glRotatef(-e->yaw, 0.0f, 1.0f, 0.0f);   /* frente do inimigo = -z local */

    membro(-0.1f, quadril,  angulo, 0.18f, calca, calca, 0.1f);
    membro( 0.1f, quadril, -angulo, 0.18f, calca, calca, 0.1f);

    caixa(camisa, -0.2f, quadril, -0.1f, 0.4f, COMPRIMENTO_MEMBRO, 0.2f);

    /* braços para a frente (90 graus), balançando um pouco */
    membro(-0.26f, ombro, 90.0f + 0.3f * angulo, 0.12f, camisa, pele, 0.3f);
    membro( 0.26f, ombro, 90.0f - 0.3f * angulo, 0.12f, camisa, pele, 0.3f);

    caixa(pele, -0.2f, ombro, -0.2f, 0.4f, 0.4f, 0.4f);
    caixa(OLHO, -0.13f, ombro + 0.2f, -0.205f, 0.1f, 0.06f, 0.01f);
    caixa(OLHO,  0.03f, ombro + 0.2f, -0.205f, 0.1f, 0.06f, 0.01f);

    glPopMatrix();
}
