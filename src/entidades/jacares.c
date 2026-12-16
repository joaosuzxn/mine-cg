#include "jogo.h"
#include "entidades/jacares.h"
#include "entidades/jogador.h"
#include "entidades/ferramentas.h"
#include "entidades/itens.h"
#include "mundo/mundo.h"
#include "mundo/corpo.h"
#include "mundo/geracao.h"
#include "mundo/mira.h"
#include "render/render.h"
#include "sistemas/audio.h"
#include "sistemas/particulas.h"

/* ================================================================== */
/* JACARÉS                                                            */
/*                                                                    */
/* O bicho do pântano. Surge na água, de dia e de noite, e fica na    */
/* ESPREITA: boiando, com só os olhos acima da superfície. Se o       */
/* jogador chega a menos de DISTANCIA_BOTE e está na água ou a        */
/* MARGEM_BOTE da margem, dá o BOTE (rápido na água). Se o jogador    */
/* sai para a terra, ele o segue EM_TERRA por pouco tempo, devagar,   */
/* e desiste: faz o RETORNO para a água e espera a RECARGA_BOTE.      */
/* A decisão de estado é uma função pura (proximoEstadoJacare), para  */
/* testar sem mundo; o resto só coleta os fatos e move o corpo.       */
/* ================================================================== */

Jacares jacares = { .num = 0, .tempoSurgir = INTERVALO_JACARE };

/* PULO_JACARE (jogo.h): a espreita boia em NIVEL_AGUA + 0,5 e a praia costuma
   ficar uma camada acima da superfície, então o fundo da caixa precisa subir
   1,5 ou mais. O pulo comum (7, altura 1,22) não chega; com 8,5 a altura é 1,8. */

/* y dos pés de quem boia: o topo da caixa rente à superfície (a água
   ocupa até NIVEL_AGUA + 1), para só os olhos ficarem de fora */
#define Y_BOIA (NIVEL_AGUA + 1.0f - ALTURA_JACARE)

/* ------------------------------------------------------------------ */
/* A máquina de estados. Um passo por chamada; quem chama aplica o     */
/* que muda de estado (som, recarga, cronômetro).                      */
/* ------------------------------------------------------------------ */

int proximoEstadoJacare(int estado, const SituacaoJacare *s)
{
    switch (estado) {
    case JACARE_ESPREITA:
        if (s->ferido) return JACARE_BOTE;      /* levou golpe: reage na hora, mesmo sem recarga */
        if (s->recarga <= 0.0f && s->distancia < DISTANCIA_BOTE && s->jogadorPertoDaAgua)
            return JACARE_BOTE;
        return JACARE_ESPREITA;
    case JACARE_BOTE:
        if (!s->jogadorPertoDaAgua) return JACARE_RETORNO;
        if (!s->naAgua) return JACARE_EM_TERRA;
        return JACARE_BOTE;
    case JACARE_EM_TERRA:
        if (!s->jogadorPertoDaAgua || s->tempoEmTerra >= TEMPO_EM_TERRA || !s->aguaPerto)
            return JACARE_RETORNO;
        if (s->naAgua) return JACARE_BOTE;
        return JACARE_EM_TERRA;
    case JACARE_RETORNO:
        if (s->chegou) return JACARE_ESPREITA;
        return JACARE_RETORNO;
    default:
        return JACARE_ESPREITA;
    }
}

/* 1 se alguma coluna a até "raio" (quadrado) de (x, z) tem água na superfície */
int aguaPerto(float x, float z, int raio)
{
    int cx = (int)floorf(x), cz = (int)floorf(z), dx, dz;

    for (dx = -raio; dx <= raio; dx++)
        for (dz = -raio; dz <= raio; dz++)
            if (blocoNoMundo(cx + dx, NIVEL_AGUA, cz + dz) == AGUA) return 1;
    return 0;
}

/* A coluna de (x, z) tem água na superfície? É o "na água" do jacaré. */
static int colunaComAgua(float x, float z)
{
    return blocoNoMundo((int)floorf(x), NIVEL_AGUA, (int)floorf(z)) == AGUA;
}

/* O centro da coluna de água mais perto de (x, z) dentro de "raio"; 0 se não há */
static int aguaMaisPerto(float x, float z, int raio, float *ax, float *az)
{
    int cx = (int)floorf(x), cz = (int)floorf(z), dx, dz;
    float melhor = 1.0e9f;
    int achou = 0;

    for (dx = -raio; dx <= raio; dx++)
        for (dz = -raio; dz <= raio; dz++) {
            float px = cx + dx + 0.5f, pz = cz + dz + 0.5f;
            float d = (px - x) * (px - x) + (pz - z) * (pz - z);

            if (blocoNoMundo(cx + dx, NIVEL_AGUA, cz + dz) == AGUA && d < melhor) {
                melhor = d;  *ax = px;  *az = pz;  achou = 1;
            }
        }
    return achou;
}

/* ------------------------------------------------------------------ */
/* Criação e remoção (a remoção troca pelo último, como nos outros)    */
/* ------------------------------------------------------------------ */

int criaJacare(float x, float y, float z)
{
    Jacare *j;

    if (jacares.num >= MAX_JACARES) return 0;
    j = &jacares.lista[jacares.num++];
    iniciaInimigo(&j->base, x, y, z, LARGURA_JACARE, ALTURA_JACARE, VIDA_JACARE);
    j->estado = JACARE_ESPREITA;
    j->tempoEmTerra = 0.0f;
    j->recarga = 0.0f;
    j->bolhas = BOLHAS_JACARE_MIN + BOLHAS_JACARE_VARIACAO * ((float)rand() / (float)RAND_MAX);
    j->boca = 0.0f;
    j->provocado = 0;
    j->origemX = (int)floorf(x);
    j->origemZ = (int)floorf(z);
    return 1;
}

void removeJacare(int i)
{
    jacares.lista[i] = jacares.lista[--jacares.num];
}

/* ------------------------------------------------------------------ */
/* Surgir e sumir                                                      */
/* ------------------------------------------------------------------ */

/* Sorteia colunas entre 12 e 24 do jogador: serve uma do pântano com água
   na superfície (o rand() é permitido aqui: onde o bicho surge não precisa
   se repetir). Tocha não impede. */
static void surgeJacares(float dt)
{
    int tentativa;

    jacares.tempoSurgir -= dt;
    if (jacares.tempoSurgir > 0.0f || jacares.num >= MAX_JACARES) return;
    jacares.tempoSurgir = INTERVALO_JACARE;

    for (tentativa = 0; tentativa < TENTATIVAS_JACARE; tentativa++) {
        float angulo = 2.0f * PI * ((float)rand() / (float)RAND_MAX);
        float dist = SURGE_JACARE_MIN + (SURGE_JACARE_MAX - SURGE_JACARE_MIN) * ((float)rand() / (float)RAND_MAX);
        int x = (int)floorf(jogador.corpo.x + sinf(angulo) * dist);
        int z = (int)floorf(jogador.corpo.z + cosf(angulo) * dist);

        if (!ehPantano(x, z) || blocoNoMundo(x, NIVEL_AGUA, z) != AGUA) continue;
        if (!caixaLivre(x + 0.5f, Y_BOIA, z + 0.5f, LARGURA_JACARE, ALTURA_JACARE)) continue;
        criaJacare(x + 0.5f, Y_BOIA, z + 0.5f);
        return;
    }
}

/* Some sem item: longe demais, ou sobre uma coluna cujo pedaço não está
   gerado (a mais de 30 blocos a borda do mundo gerado pode estar a 32;
   sem chão ele cairia para sempre ou nadaria no vazio) */
static int deveSumir(const Jacare *j)
{
    float dx = jogador.corpo.x - j->base.corpo.x, dz = jogador.corpo.z - j->base.corpo.z;

    if (dx * dx + dz * dz > DISTANCIA_SOME_JACARE * DISTANCIA_SOME_JACARE) return 1;
    return pedacoEm(pedacoDe((int)floorf(j->base.corpo.x)),
                    pedacoDe((int)floorf(j->base.corpo.z))) == NULL;
}

/* ------------------------------------------------------------------ */
/* Movimento                                                           */
/* ------------------------------------------------------------------ */

/* O passo de quem boia: sem gravidade, preso à altura da espreita, e só
   horizontal por moveCorpo. Barrado por uma margem enquanto quer andar, ele
   dá um pulo (vy > 0): o quadro seguinte já vai para o passo de terra, que
   tem gravidade e o leva para cima da margem. A animação é a de
   passoDeInimigo. */
static void passoNaAgua(Inimigo *e, float mx, float mz, float velocidade, float dt)
{
    float antesX = e->corpo.x, antesZ = e->corpo.z, andou;
    float vx = mx * velocidade + e->kx, vz = mz * velocidade + e->kz;
    int b;

    e->kx -= e->kx * fminf(1.0f, 8.0f * dt);
    e->kz -= e->kz * fminf(1.0f, 8.0f * dt);
    e->corpo.y = Y_BOIA;
    e->corpo.vy = 0.0f;
    b = moveCorpo(&e->corpo, vx * dt, 0.0f, vz * dt);
    if ((b & (BLOQ_X | BLOQ_Z)) && (mx != 0.0f || mz != 0.0f))
        e->corpo.vy = PULO_JACARE;

    andou = sqrtf((e->corpo.x - antesX) * (e->corpo.x - antesX) +
                  (e->corpo.z - antesZ) * (e->corpo.z - antesZ));
    e->fase += andou * FASE_POR_BLOCO;
    if (andou > 0.0f) e->amplitude += VELOCIDADE_AMPLITUDE * dt;
    else              e->amplitude -= VELOCIDADE_AMPLITUDE * dt;
    if (e->amplitude > 1.0f) e->amplitude = 1.0f;
    if (e->amplitude < 0.0f) e->amplitude = 0.0f;
    if (e->ferido > 0.0f) e->ferido -= dt;
}

/* Gira o yaw em direção a alvo (graus) no máximo "maximo" graus */
static float giraAte(float yaw, float alvo, float maximo)
{
    float d = fmodf(alvo - yaw, 360.0f);

    if (d > 180.0f)  d -= 360.0f;
    if (d < -180.0f) d += 360.0f;
    if (d > maximo)  d = maximo;
    if (d < -maximo) d = -maximo;
    return yaw + d;
}

/* ------------------------------------------------------------------ */
/* Todos os jacarés, a cada atualização. Devolve 1 se uma mordida      */
/* matou o jogador: feriJogador já esvaziou os vetores, então o   */
/* laço termina ali, sem tocar em índice que não existe mais.          */
/* ------------------------------------------------------------------ */

int atualizaJacares(float dt)
{
    int i;

    surgeJacares(dt);

    for (i = 0; i < jacares.num; i++) {
        Jacare *j = &jacares.lista[i];
        Corpo *c = &j->base.corpo;
        float dx = jogador.corpo.x - c->x, dz = jogador.corpo.z - c->z;
        float distancia = sqrtf(dx * dx + dz * dz);
        float mx = 0.0f, mz = 0.0f, velocidade = 0.0f, alvoYaw = j->base.yaw, giro = 360.0f;
        int naAgua, boia, anterior;
        SituacaoJacare s;

        if (deveSumir(j)) {
            removeJacare(i);
            i--;                                /* o último ocupou este lugar */
            continue;
        }

        if (j->recarga > 0.0f) j->recarga -= dt;
        naAgua = colunaComAgua(c->x, c->z);

        s.distancia = distancia;
        s.jogadorPertoDaAgua = aguaPerto(jogador.corpo.x, jogador.corpo.z, MARGEM_BOTE);
        s.naAgua = naAgua;
        s.aguaPerto = aguaPerto(c->x, c->z, DISTANCIA_TERRA_JACARE);
        s.ferido = j->provocado;                /* o golpe é um evento: vale uma vez só (o vermelho dura 0,3 s) */
        j->provocado = 0;
        /* chegou = pode boiar aqui: coluna com água e a caixa inteira cabe na altura da boia
           (com metade sobre a margem ele não boiaria e ficaria deitado em cima dela) */
        s.chegou = naAgua && caixaLivre(c->x, Y_BOIA, c->z, c->largura, c->altura);
        s.tempoEmTerra = j->tempoEmTerra;
        s.recarga = j->recarga;

        anterior = j->estado;
        j->estado = proximoEstadoJacare(j->estado, &s);
        if (j->estado != anterior) {
            j->tempoEmTerra = 0.0f;
            if (anterior == JACARE_ESPREITA && j->estado == JACARE_BOTE)
                s11_jacare_bote(c->x, c->y + ALTURA_JACARE, c->z);
            if (anterior == JACARE_RETORNO && j->estado == JACARE_ESPREITA)
                j->recarga = RECARGA_BOTE;
        }
        if (j->estado == JACARE_EM_TERRA) j->tempoEmTerra += dt;

        /* o que ele quer fazer neste estado */
        switch (j->estado) {
        case JACARE_ESPREITA:
            if (distancia > 0.001f) { alvoYaw = atan2f(dx, -dz) * 180.0f / PI; giro = 90.0f * dt; }
            break;
        case JACARE_BOTE:
        case JACARE_EM_TERRA:
            if (distancia > 0.001f) alvoYaw = atan2f(dx, -dz) * 180.0f / PI;
            if (distancia > 0.3f) {
                mx = dx / distancia;
                mz = dz / distancia;
                velocidade = naAgua ? VELOCIDADE_JACARE_AGUA : VELOCIDADE_JACARE_TERRA;
            }
            break;
        default: {                              /* RETORNO: para a água mais perto, ou a de origem */
            float ax = j->origemX + 0.5f, az = j->origemZ + 0.5f, rx, rz, d;

            aguaMaisPerto(c->x, c->z, DISTANCIA_TERRA_JACARE + 1, &ax, &az);
            rx = ax - c->x;  rz = az - c->z;
            d = sqrtf(rx * rx + rz * rz);
            if (d > 0.05f) {
                mx = rx / d;  mz = rz / d;
                alvoYaw = atan2f(rx, -rz) * 180.0f / PI;
                velocidade = VELOCIDADE_RETORNO;
            }
            break;
        }
        }
        j->base.yaw = giraAte(j->base.yaw, alvoYaw, giro);

        /* a boca abre no bote e fecha nos outros estados */
        {
            float alvoBoca = (j->estado == JACARE_BOTE || j->estado == JACARE_EM_TERRA) ? 1.0f : 0.0f;

            j->boca += (alvoBoca - j->boca) * fminf(1.0f, 8.0f * dt);
        }

        /* boia (sem gravidade) quando está na água, sem pulo em curso e com
           lugar para a caixa na altura da boia; senão, passo de terra */
        boia = naAgua && c->vy <= 0.0f && caixaLivre(c->x, Y_BOIA, c->z, c->largura, c->altura);
        if (boia) passoNaAgua(&j->base, mx, mz, velocidade, dt);
        else      passoDeInimigo(&j->base, mx, mz, velocidade, dt);

        /* bolhas: a única dica de que ele está ali */
        if (j->estado == JACARE_ESPREITA && boia) {
            j->bolhas -= dt;
            if (j->bolhas <= 0.0f) {
                emitir(S11_RESPINGO, c->x, NIVEL_AGUA + 1.02f, c->z, 2, 0.70f, 0.85f, 0.70f);
                j->bolhas = BOLHAS_JACARE_MIN + BOLHAS_JACARE_VARIACAO * ((float)rand() / (float)RAND_MAX);
            }
        }

        /* a mordida: contato das caixas, no bote ou em terra */
        if ((j->estado == JACARE_BOTE || j->estado == JACARE_EM_TERRA) &&
            jogador.invulnerabilidade <= 0.0f &&
            fabsf(c->x - jogador.corpo.x) < LARGURA_JACARE / 2.0f + LARGURA_JOGADOR / 2.0f &&
            fabsf(c->z - jogador.corpo.z) < LARGURA_JACARE / 2.0f + LARGURA_JOGADOR / 2.0f &&
            c->y < jogador.corpo.y + ALTURA_JOGADOR && jogador.corpo.y < c->y + ALTURA_JACARE) {
            float ex = jogador.corpo.x - c->x, ez = jogador.corpo.z - c->z;
            float n = sqrtf(ex * ex + ez * ez);

            s11_jacare_mordida(c->x, c->y + ALTURA_JACARE, c->z);   /* antes: se morrer, o jacaré some do vetor */
            if (feriJogador(DANO_MORDIDA, 0, "Foi devorado por um jacaré"))
                return 1;                       /* morreu e reapareceu: os vetores já estão vazios */
            if (n < 0.001f) { ex = 0.0f; ez = -1.0f; n = 1.0f; }
            jogador.kx = ex / n * RECUO_HORIZONTAL;     /* para longe do jacaré */
            jogador.kz = ez / n * RECUO_HORIZONTAL;
        }
    }
    return 0;
}

/* Golpe com dano e empurrão (ex, ez); sem vida, deixa o couro. Quem chama
   de um laço percorre de trás para frente. Ferido na espreita, ele reage:
   a máquina o põe em BOTE no quadro seguinte. */
void fereJacare(int i, int dano, float ex, float ez)
{
    Jacare *j = &jacares.lista[i];

    j->provocado = 1;
    if (golpeiaComEmpurrao(&j->base, dano, ex, ez)) {
        criaItem(JACARE_COURO, j->base.corpo.x, j->base.corpo.y, j->base.corpo.z);
        removeJacare(i);
        atualizaMira();                         /* o índice mirado mudou */
    }
}

/* Golpe do jogador: empurra para longe dele, como nos outros */
void atacaJacare(int i)
{
    float dx, dz;

    direcaoDoGolpeDoJogador(&jacares.lista[i].base, &dx, &dz);
    fereJacare(i, danoDoGolpe(ferramentaNaMao()), dx * RECUO_HORIZONTAL, dz * RECUO_HORIZONTAL);
}

/* ------------------------------------------------------------------ */
/* Desenho: levado aos pés (a base da caixa) e girado por -yaw; a      */
/* frente é -z. Tudo baixo e comprido, cerca de 2,3 blocos com a cauda: */
/*   y 0.5   topo da caixa; os olhos saem 0.1 acima (EMERSAO_JACARE)   */
/*   z -0.95 ponta do focinho · -0.3 a 0.5 corpo · cauda até 1.35      */
/* A mandíbula gira em torno da dobradiça (z -0.55) com a boca; a      */
/* cauda balança em dois segmentos, cada um girando no fim do anterior. */
/* ------------------------------------------------------------------ */

void desenhaJacare(const Jacare *j)
{
    int ferido = j->base.ferido > 0.0f;
    int couro   = ferido ? ZUMBI_DANO : JACARE_COURO;
    int barriga = ferido ? ZUMBI_DANO : JACARE_BARRIGA;
    int olho    = ferido ? ZUMBI_DANO : JACARE_OLHO;
    float balanco = 6.0f + 20.0f * j->base.amplitude;
    float passo = 0.08f * j->base.amplitude * sinf(j->base.fase);   /* as patas vão e vêm em z */

    glPushMatrix();
    glTranslatef(j->base.corpo.x, j->base.corpo.y, j->base.corpo.z);
    glRotatef(-j->base.yaw, 0.0f, 1.0f, 0.0f);

    caixa(couro,   -0.40f, 0.10f, -0.30f, 0.80f, 0.38f, 0.80f);   /* o corpo */
    caixa(barriga, -0.36f, 0.00f, -0.28f, 0.72f, 0.10f, 0.76f);   /* a barriga, mais clara */
    caixa(couro,   -0.25f, 0.20f, -0.60f, 0.50f, 0.30f, 0.30f);   /* a cabeça */
    caixa(couro,   -0.15f, 0.25f, -0.95f, 0.30f, 0.15f, 0.37f);   /* o focinho */
    caixa(olho,    -0.24f, 0.50f, -0.52f, 0.12f, EMERSAO_JACARE, 0.14f);   /* os olhos, salientes */
    caixa(olho,     0.12f, 0.50f, -0.52f, 0.12f, EMERSAO_JACARE, 0.14f);

    /* a mandíbula de baixo abre até 25 graus em torno da dobradiça */
    glPushMatrix();
    glTranslatef(0.0f, 0.22f, -0.55f);
    glRotatef(-25.0f * j->boca, 1.0f, 0.0f, 0.0f);
    caixa(barriga, -0.13f, -0.06f, -0.40f, 0.26f, 0.07f, 0.40f);
    glPopMatrix();

    /* quatro patas curtas, uma diagonal para cada lado */
    caixa(couro, -0.58f, 0.00f, -0.25f + passo, 0.20f, 0.20f, 0.20f);
    caixa(couro,  0.38f, 0.00f, -0.25f - passo, 0.20f, 0.20f, 0.20f);
    caixa(couro, -0.58f, 0.00f,  0.30f - passo, 0.20f, 0.20f, 0.20f);
    caixa(couro,  0.38f, 0.00f,  0.30f + passo, 0.20f, 0.20f, 0.20f);

    /* cauda em dois segmentos */
    glPushMatrix();
    glTranslatef(0.0f, 0.0f, 0.50f);
    glRotatef(balanco * sinf(j->base.fase), 0.0f, 1.0f, 0.0f);
    caixa(couro, -0.22f, 0.12f, 0.00f, 0.44f, 0.26f, 0.50f);
    glTranslatef(0.0f, 0.0f, 0.50f);
    glRotatef(1.5f * balanco * sinf(j->base.fase - 0.8f), 0.0f, 1.0f, 0.0f);
    caixa(couro, -0.14f, 0.14f, 0.00f, 0.28f, 0.20f, 0.35f);
    glPopMatrix();

    glPopMatrix();
}
