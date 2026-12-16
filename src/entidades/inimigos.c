#include "jogo.h"
#include "entidades/inimigos.h"
#include "entidades/explosivos.h"
#include "entidades/arqueiros.h"
#include "entidades/jacares.h"
#include "entidades/flechas.h"
#include "mundo/mundo.h"
#include "mundo/luz.h"
#include "mundo/tocha.h"
#include "mundo/corpo.h"
#include "entidades/jogador.h"
#include "entidades/ferramentas.h"
#include "entidades/itens.h"
#include "mundo/mira.h"
#include "render/bloco.h"
#include "render/render.h"
#include "render/ceu.h"
#include "sistemas/audio.h"
#include "sistemas/objetivo.h"
#include "interface/interface.h"

/* ================================================================== */
/* INIMIGOS                                                           */
/*                                                                    */
/* Os zumbis (caixas articuladas, mesma física do personagem: perse-  */
/* guem, ferem por contato, recuam quando atingidos e, sem vida,      */
/* somem deixando um item) e o coordenador dos quatro tipos (zumbi,  */
/* explosivo, arqueiro e jacaré): surgimento, funções comuns de      */
/* movimento e golpe, alvo da mira e desenho. Zumbi, explosivo e      */
/* arqueiro só surgem à noite; o jacaré surge de dia e de noite,      */
/* na água do pântano (ver jacares.c).                                */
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

/* Estado inicial comum a todos os tipos: no lugar dado, parado, inteiro */
void iniciaInimigo(Inimigo *e, float x, float y, float z, float largura, float altura, int vida)
{
    e->corpo.x = x;  e->corpo.y = y;  e->corpo.z = z;
    e->corpo.vy = 0.0f;  e->kx = 0.0f;  e->kz = 0.0f;
    e->corpo.largura = largura;  e->corpo.altura = altura;
    e->corpo.noChao = 0;
    e->yaw = 0.0f;
    e->fase = 0.0f;  e->amplitude = 0.0f;
    e->ferido = 0.0f;
    e->vida = vida;
}

int criaInimigo(float x, float y, float z)
{
    if (inimigos.num >= MAX_INIMIGOS) return 0;
    iniciaInimigo(&inimigos.lista[inimigos.num++], x, y, z, LARGURA_INIMIGO, ALTURA_INIMIGO, VIDA_INIMIGO);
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

/* O passo comum a todo inimigo: (mx, mz) é a direção desejada no chão
   (unitária, ou zero para ficar parado); velocidade é do tipo. */
void passoDeInimigo(Inimigo *e, float mx, float mz, float velocidade, float dt)
{
    float antesX = e->corpo.x, antesZ = e->corpo.z, andou;
    float vx, vz;
    int b;

    if (corpoNaAgua(&e->corpo)) velocidade *= FATOR_AGUA;   /* só o andar; o recuo do golpe não */
    vx = mx * velocidade + e->kx;
    vz = mz * velocidade + e->kz;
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

void atualizaInimigo(Inimigo *e, float dt)
{
    float dx = jogador.corpo.x - e->corpo.x, dz = jogador.corpo.z - e->corpo.z;
    float distancia = sqrtf(dx * dx + dz * dz);
    float mx = 0.0f, mz = 0.0f;

    if (distancia > 0.001f)
        e->yaw = atan2f(dx, -dz) * 180.0f / PI;
    if (distancia > PARADA_INIMIGO) {
        mx = dx / distancia;                /* direção unitária no chão */
        mz = dz / distancia;
    }
    passoDeInimigo(e, mx, mz, VELOCIDADE_INIMIGO, dt);
}

/* ------------------------------------------------------------------ */
/* Surgimento: sobre um bloco sólido de chão (nem água, nem folha, nem */
/* vidro, nem nuvem) onde a caixa do inimigo caiba, a pelo menos      */
/* DISTANCIA_SPAWN do jogador, para não aparecer diante dele.         */
/* Sorteia colunas do mapa e olha de cima para baixo.                 */
/* ------------------------------------------------------------------ */

/* y dos pés de um inimigo de largura x altura que surja na coluna (x, z), ou -1 */
int chaoParaSurgir(int x, int z, float largura, float altura)
{
    int y;

    for (y = ALTURA_MUNDO - 1; y >= 0; y--) {
        int tipo = blocoNoMundo(x, y, z);

        if (tipo == VAZIO || tipo == NUVEM) continue;
        if (ehPlanta(tipo)) continue;        /* vitória-régia, taboa, flor: o chão é o que está embaixo */
        if (ehTocha(tipo)) return -1;        /* tocha no topo: a coluna é dela */
        if (tipo == AGUA || tipo == FOLHA || tipo == FOLHA_PANTANO || tipo == TRONCO || tipo == VIDRO ||
            tipo == CHAPEU_COGUMELO || tipo == CAULE_COGUMELO || tipo == CERCA)
            return -1;
        /* a luz da tocha espanta: com nível >= LUZ_SEM_ZUMBI no ar acima do
           chão, nada nasce (nivelDeLuz é 0 onde não há tocha por perto) */
        if (nivelDeLuz(x, y + 1, z) >= LUZ_SEM_ZUMBI) return -1;
        return caixaLivre(x + 0.5f, (float)(y + 1), z + 0.5f,
                          largura, altura) ? y + 1 : -1;
    }
    return -1;
}

/* O tipo que surge, dado o sorteio de 0 a 99: 0-49 zumbi, 50-74 explosivo,
   75-99 arqueiro. Se o sorteado está cheio, vale o próximo não cheio na
   ordem zumbi, explosivo, arqueiro, zumbi; todos cheios, -1. O jacaré
   fica de fora: só surge no pântano, por jacares.c (por isso cheio[3]). */
int tipoParaSurgir(int sorteio100, const int cheio[3])
{
    int tipo, k;

    if (sorteio100 < SORTEIO_ATE_ZUMBI)          tipo = INIMIGO_ZUMBI;
    else if (sorteio100 < SORTEIO_ATE_EXPLOSIVO) tipo = INIMIGO_EXPLOSIVO;
    else                                         tipo = INIMIGO_ARQUEIRO;

    for (k = 0; k < NUM_TIPOS_NOTURNOS; k++) {
        int t = (tipo + k) % NUM_TIPOS_NOTURNOS;

        if (!cheio[t]) return t;
    }
    return -1;
}

/* Largura e altura da caixa de cada tipo (as dos outros entram com eles) */
static void caixaDoTipo(int tipo, float *largura, float *altura)
{
    if (tipo == INIMIGO_EXPLOSIVO) {
        *largura = LARGURA_EXPLOSIVO;
        *altura  = ALTURA_EXPLOSIVO;
    } else {
        *largura = LARGURA_INIMIGO;
        *altura  = ALTURA_INIMIGO;
    }
}

/* Cria um inimigo do tipo no lugar dado; 0 se o vetor do tipo está cheio */
static int criaDoTipo(int tipo, float x, float y, float z)
{
    switch (tipo) {
    case INIMIGO_ZUMBI:    return criaInimigo(x, y, z);
    case INIMIGO_EXPLOSIVO: return criaExplosivo(x, y, z);
    case INIMIGO_ARQUEIRO: return criaArqueiro(x, y, z);
    default:               return 0;
    }
}

static void surgeEDesaparece(float dt)
{
    int tentativa, tipo, t;
    int cheio[NUM_TIPOS_NOTURNOS];
    float largura, altura;

    if (!ehNoite()) {
        if (DESAPARECEM_DE_DIA) {
            inimigos.tempoSumir -= dt;               /* um por segundo, sem item */
            if (inimigos.tempoSumir <= 0.0f) {
                for (t = 0; t < NUM_TIPOS_NOTURNOS; t++)    /* o jacaré fica: ele é de dia e de noite */
                    if (numInimigosDoTipo(t) > 0) {
                        if (t == INIMIGO_ZUMBI) removeInimigo(0);
                        else if (t == INIMIGO_EXPLOSIVO) removeExplosivo(0);
                        else if (t == INIMIGO_ARQUEIRO) removeArqueiro(0);
                        break;
                    }
                inimigos.tempoSumir = 1.0f;
            }
        }
        return;
    }

    inimigos.tempoSurgir -= dt;
    if (inimigos.tempoSurgir > 0.0f) return;

    /* com tudo cheio, não se espera: a próxima vaga abre e o próximo
       quadro já tenta. */
    cheio[INIMIGO_ZUMBI]     = inimigos.num >= MAX_INIMIGOS;
    cheio[INIMIGO_EXPLOSIVO] = explosivos.num >= MAX_EXPLOSIVOS;
    cheio[INIMIGO_ARQUEIRO]  = arqueiros.num >= MAX_ARQUEIROS;
    tipo = tipoParaSurgir(rand() % 100, cheio);
    if (tipo < 0) return;
    inimigos.tempoSurgir = INTERVALO_SPAWN;
    caixaDoTipo(tipo, &largura, &altura);

    for (tentativa = 0; tentativa < 20; tentativa++) {
        /* perto do personagem, até 16 colunas para cada lado; o rand()
           serve aqui: o lugar em que o inimigo surge não precisa se repetir */
        int x = (int)floorf(jogador.corpo.x) + rand() % 33 - 16;
        int z = (int)floorf(jogador.corpo.z) + rand() % 33 - 16;
        float dx = x + 0.5f - jogador.corpo.x, dz = z + 0.5f - jogador.corpo.z;
        int y;

        if (dx * dx + dz * dz < DISTANCIA_SPAWN * DISTANCIA_SPAWN) continue;
        y = chaoParaSurgir(x, z, largura, altura);
        if (y < 0) continue;
        criaDoTipo(tipo, x + 0.5f, (float)y, z + 0.5f);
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
            if (feriJogador(DANO_CONTATO, 0, "Foi pego por um zumbi"))
                return;                     /* o vetor foi esvaziado */
        }
    }

    if (atualizaExplosivos(dt)) return;     /* uma explosão matou o jogador */
    atualizaArqueiros(dt);
    if (atualizaJacares(dt)) return;        /* uma mordida matou o jogador */
    if (atualizaFlechas(dt)) return;        /* uma flecha matou o jogador */
}

/* Golpe em qualquer inimigo: som e fragmentos, vida, vermelho e empurrão
   (dirX, dirZ) unitário vezes forca, com um saltinho proporcional (zero
   em dir = sem empurrão). Devolve 1 se a vida acabou; quem chamou remove. */
int golpeiaInimigo(Inimigo *e, int dano, float dirX, float dirZ, float forca)
{
    s11_hit(e->corpo.x, e->corpo.y + 1.0f, e->corpo.z);       /* som e fragmentos (semana 11) */
    e->vida -= dano;
    e->ferido = 0.3f;
    e->kx = dirX * forca;
    e->kz = dirZ * forca;
    e->corpo.vy = RECUO_VERTICAL * forca / RECUO_HORIZONTAL;
    return e->vida <= 0;
}

/* Golpe com empurrão (ex, ez): horizontal, para fora, com a força no
   tamanho (zero = sem empurrão). Devolve 1 se a vida acabou; quem chamou
   deixa o item e remove (de um laço, percorrendo de trás para frente). */
int golpeiaComEmpurrao(Inimigo *e, int dano, float ex, float ez)
{
    float forca = hypotf(ex, ez);
    float dirX = 0.0f, dirZ = 0.0f;

    if (forca > 0.001f) { dirX = ex / forca;  dirZ = ez / forca; }
    else forca = 0.0f;
    return golpeiaInimigo(e, dano, dirX, dirZ, forca);
}

/* Direção unitária horizontal para longe do jogador (a do golpe dele);
   sobreposto a ele, cai para -z */
void direcaoDoGolpeDoJogador(const Inimigo *e, float *dx, float *dz)
{
    float x = e->corpo.x - jogador.corpo.x, z = e->corpo.z - jogador.corpo.z;
    float distancia = sqrtf(x * x + z * z);

    if (distancia < 0.001f) { x = 0.0f; z = -1.0f; distancia = 1.0f; }
    *dx = x / distancia;
    *dz = z / distancia;
}

/* Golpe de dano qualquer (a explosão) no i-ésimo zumbi, empurrado por
   (ex, ez). Sem vida, some deixando o item. */
void fereInimigo(int i, int dano, float ex, float ez)
{
    Inimigo *e = &inimigos.lista[i];

    if (golpeiaComEmpurrao(e, dano, ex, ez)) {
        criaItem(ZUMBI_PELE, e->corpo.x, e->corpo.y, e->corpo.z);
        removeInimigo(i);
        atualizaMira();                     /* o índice mirado mudou */
    }
}

/* Golpe do jogador: empurra o inimigo para longe do jogador, com um
   saltinho. Sem vida, ele sai do vetor e deixa um item. */
void atacaInimigo(int i)
{
    float dx, dz;

    direcaoDoGolpeDoJogador(&inimigos.lista[i], &dx, &dz);
    fereInimigo(i, danoDoGolpe(ferramentaNaMao()), dx * RECUO_HORIZONTAL, dz * RECUO_HORIZONTAL);
}

/* ------------------------------------------------------------------ */
/* Coordenador: o resto do jogo (mira, desenho, reaparecer) fala com  */
/* "os inimigos" por estas funções, que olham cada tipo. O zumbi,    */
/* o explosivo e o arqueiro têm corpo, cada um no seu vetor.          */
/* ------------------------------------------------------------------ */

int numInimigosDoTipo(int tipo)
{
    switch (tipo) {
    case INIMIGO_ZUMBI:     return inimigos.num;
    case INIMIGO_EXPLOSIVO: return explosivos.num;
    case INIMIGO_ARQUEIRO:  return arqueiros.num;
    case INIMIGO_JACARE:    return jacares.num;
    default:                return 0;
    }
}

/* A base do i-ésimo inimigo do tipo, ou NULL */
Inimigo *inimigoDoTipo(int tipo, int i)
{
    if (i < 0 || i >= numInimigosDoTipo(tipo)) return NULL;
    switch (tipo) {
    case INIMIGO_ZUMBI:     return &inimigos.lista[i];
    case INIMIGO_EXPLOSIVO: return &explosivos.lista[i].base;
    case INIMIGO_ARQUEIRO:  return &arqueiros.lista[i].base;
    case INIMIGO_JACARE:    return &jacares.lista[i].base;
    default:                return NULL;
    }
}

/* O inimigo mais perto sobre o raio, mais perto que *melhor (que entra com
   a distância do bloco, ou INFINITO, e sai com a do inimigo achado).
   Sem acerto, indice = -1. */
AlvoInimigo inimigoSobORaio(float ox, float oy, float oz, float dx, float dy, float dz,
                            float inicio, float fim, float *melhor)
{
    AlvoInimigo alvo = { 0, -1 };
    int tipo, i;

    for (tipo = 0; tipo < NUM_TIPOS_INIMIGO; tipo++)
        for (i = 0; i < numInimigosDoTipo(tipo); i++) {
            const Inimigo *e = inimigoDoTipo(tipo, i);
            float meia = e->corpo.largura / 2.0f;
            float minimo[3] = { e->corpo.x - meia, e->corpo.y, e->corpo.z - meia };
            float maximo[3] = { e->corpo.x + meia, e->corpo.y + e->corpo.altura, e->corpo.z + meia };
            float t;

            if (raioContraCaixa(ox, oy, oz, dx, dy, dz, minimo, maximo, &t) &&
                t >= inicio && t <= fim && t < *melhor) {
                *melhor = t;
                alvo.tipo = tipo;
                alvo.indice = i;
            }
        }
    return alvo;
}

/* O clique esquerdo sobre um alvo */
void atacaAlvo(AlvoInimigo a)
{
    int antes = numInimigosDoTipo(a.tipo);

    if (a.indice < 0 || a.indice >= antes) return;
    switch (a.tipo) {
    case INIMIGO_ZUMBI:     atacaInimigo(a.indice);   break;
    case INIMIGO_EXPLOSIVO: atacaExplosivo(a.indice); break;
    case INIMIGO_ARQUEIRO:  atacaArqueiro(a.indice);  break;
    case INIMIGO_JACARE:    atacaJacare(a.indice);    break;
    default: break;
    }
    if (numInimigosDoTipo(a.tipo) < antes) contaInimigoDerrotado(a.tipo);   /* morreu deste golpe */
}

/* 1 se a caixa de algum inimigo deixou de caber (um bloco colocado a prenderia) */
int algumInimigoPreso(void)
{
    int tipo, i;

    for (tipo = 0; tipo < NUM_TIPOS_INIMIGO; tipo++)
        for (i = 0; i < numInimigosDoTipo(tipo); i++) {
            const Inimigo *e = inimigoDoTipo(tipo, i);

            if (!caixaLivre(e->corpo.x, e->corpo.y, e->corpo.z, e->corpo.largura, e->corpo.altura))
                return 1;
        }
    return 0;
}

void desenhaInimigos(void)
{
    int i;

    for (i = 0; i < inimigos.num; i++)
        desenhaInimigo(&inimigos.lista[i]);
    for (i = 0; i < explosivos.num; i++)
        desenhaExplosivo(&explosivos.lista[i]);
    for (i = 0; i < arqueiros.num; i++)
        desenhaArqueiro(&arqueiros.lista[i]);
    for (i = 0; i < jacares.num; i++)
        desenhaJacare(&jacares.lista[i]);
    desenhaFlechas();
}

/* Reaparecer: todos os vetores esvaziam de uma vez */
void esvaziaInimigos(void)
{
    inimigos.num = 0;
    explosivos.num = 0;
    arqueiros.num = 0;
    jacares.num = 0;
    flechas.num = 0;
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
