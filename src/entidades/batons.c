#include "jogo.h"
#include "entidades/batons.h"
#include "entidades/jogador.h"
#include "entidades/ferramentas.h"
#include "entidades/itens.h"
#include "mundo/mundo.h"
#include "mundo/corpo.h"
#include "mundo/geracao.h"
#include "mundo/fabrica.h"
#include "mundo/mira.h"
#include "render/render.h"
#include "sistemas/audio.h"
#include "sistemas/particulas.h"

/* ================================================================== */
/* BATONS                                                             */
/*                                                                    */
/* O guarda do WePinky: um batom gigante que vive no lago de perfume  */
/* e no canal da fábrica. Surge de dia e de noite, e fica na          */
/* ESPREITA: boiando, com só os olhos acima da superfície. Se o       */
/* jogador chega a menos de DISTANCIA_BOTE e está na água ou a        */
/* MARGEM_BOTE da margem, dá o BOTE (rápido na água). Se o jogador    */
/* sai para a terra, ele o segue EM_TERRA por pouco tempo, devagar,   */
/* e desiste: faz o RETORNO para a água e espera a RECARGA_BOTE.      */
/* A decisão de estado é uma função pura (proximoEstadoBatom), para   */
/* testar sem mundo; o resto só coleta os fatos e move o corpo.       */
/* ================================================================== */

Batons batons = { .num = 0, .tempoSurgir = INTERVALO_BATOM };

/* PULO_BATOM (jogo.h): a espreita boia em NIVEL_AGUA + 0,5 e a praia costuma
   ficar uma camada acima da superfície, então o fundo da caixa precisa subir
   1,5 ou mais. O pulo comum (7, altura 1,22) não chega; com 8,5 a altura é 1,8. */

/* y dos pés de quem boia: o topo da caixa rente à superfície (a água
   ocupa até NIVEL_AGUA + 1), para só os olhos ficarem de fora */
#define Y_BOIA (NIVEL_AGUA + 1.0f - ALTURA_BATOM)

/* ------------------------------------------------------------------ */
/* A máquina de estados. Um passo por chamada; quem chama aplica o     */
/* que muda de estado (som, recarga, cronômetro).                      */
/* ------------------------------------------------------------------ */

int proximoEstadoBatom(int estado, const SituacaoBatom *s)
{
    switch (estado) {
    case BATOM_ESPREITA:
        if (s->ferido) return BATOM_BOTE;      /* levou golpe: reage na hora, mesmo sem recarga */
        if (s->recarga <= 0.0f && s->distancia < DISTANCIA_BOTE && s->jogadorPertoDaAgua)
            return BATOM_BOTE;
        return BATOM_ESPREITA;
    case BATOM_BOTE:
        if (!s->jogadorPertoDaAgua) return BATOM_RETORNO;
        if (!s->naAgua) return BATOM_EM_TERRA;
        return BATOM_BOTE;
    case BATOM_EM_TERRA:
        if (!s->jogadorPertoDaAgua || s->tempoEmTerra >= TEMPO_EM_TERRA || !s->aguaPerto)
            return BATOM_RETORNO;
        if (s->naAgua) return BATOM_BOTE;
        return BATOM_EM_TERRA;
    case BATOM_RETORNO:
        if (s->chegou) return BATOM_ESPREITA;
        return BATOM_RETORNO;
    default:
        return BATOM_ESPREITA;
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

/* A coluna de (x, z) tem água na superfície? É o "na água" do batom.  */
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

int criaBatom(float x, float y, float z)
{
    Batom *j;

    if (batons.num >= MAX_BATONS) return 0;
    j = &batons.lista[batons.num++];
    iniciaInimigo(&j->base, x, y, z, LARGURA_BATOM, ALTURA_BATOM, VIDA_BATOM);
    j->estado = BATOM_ESPREITA;
    j->tempoEmTerra = 0.0f;
    j->recarga = 0.0f;
    j->bolhas = BOLHAS_BATOM_MIN + BOLHAS_BATOM_VARIACAO * ((float)rand() / (float)RAND_MAX);
    j->boca = 0.0f;
    j->provocado = 0;
    j->origemX = (int)floorf(x);
    j->origemZ = (int)floorf(z);
    return 1;
}

void removeBatom(int i)
{
    batons.lista[i] = batons.lista[--batons.num];
}

/* ------------------------------------------------------------------ */
/* Surgir e sumir                                                      */
/* ------------------------------------------------------------------ */

/* Sorteia colunas entre 12 e 24 do jogador: serve uma do WePinky com água
   na superfície (o rand() é permitido aqui: onde o bicho surge não precisa
   se repetir). Tocha não impede. */
static void surgeBatons(float dt)
{
    int tentativa;

    batons.tempoSurgir -= dt;
    if (batons.tempoSurgir > 0.0f || batons.num >= MAX_BATONS) return;
    batons.tempoSurgir = INTERVALO_BATOM;

    for (tentativa = 0; tentativa < TENTATIVAS_BATOM; tentativa++) {
        float angulo = 2.0f * PI * ((float)rand() / (float)RAND_MAX);
        float dist = SURGE_BATOM_MIN + (SURGE_BATOM_MAX - SURGE_BATOM_MIN) * ((float)rand() / (float)RAND_MAX);
        int x = (int)floorf(jogador.corpo.x + sinf(angulo) * dist);
        int z = (int)floorf(jogador.corpo.z + cosf(angulo) * dist);

        if (!ehWepinky(x, z) || blocoNoMundo(x, NIVEL_AGUA, z) != AGUA) continue;
        if (!caixaLivre(x + 0.5f, Y_BOIA, z + 0.5f, LARGURA_BATOM, ALTURA_BATOM)) continue;
        criaBatom(x + 0.5f, Y_BOIA, z + 0.5f);
        return;
    }
}

/* Os guardas da fábrica: enquanto o jogador está perto dela, o canal ao lado
   dos moedores recebe batons, um a cada INTERVALO_GUARDA. */
static void surgeGuarda(float dt)
{
    Fabrica f;
    int i, guardas = 0, x, z;
    float dx, dz;

    batons.tempoGuarda -= dt;
    if (batons.tempoGuarda > 0.0f || batons.num >= MAX_BATONS) return;
    if (!naAreaDaFabrica((int)floorf(jogador.corpo.x), (int)floorf(jogador.corpo.z), 0)) return;
    if (!fabricaPerto(jogador.corpo.x, jogador.corpo.z, &f)) return;
    batons.tempoGuarda = INTERVALO_GUARDA;

    for (i = 0; i < batons.num; i++)
        if (naAreaDaFabrica((int)floorf(batons.lista[i].base.corpo.x),
                            (int)floorf(batons.lista[i].base.corpo.z), 0)) guardas++;
    if (guardas >= GUARDAS_NO_CANAL) return;

    /* o meio do canal, na metade do lado do jogador (a ponte separa as duas) */
    x = f.x + X_CANAL + 1;
    z = f.z + (jogador.corpo.z < f.z + LARGURA_FABRICA / 2.0f ? 3 : LARGURA_FABRICA - 4);
    dx = x - jogador.corpo.x;  dz = z + 0.5f - jogador.corpo.z;
    if (dx * dx + dz * dz < DISTANCIA_GUARDA * DISTANCIA_GUARDA) return;
    if (blocoNoMundo(x, NIVEL_AGUA, z) != AGUA) return;
    if (!caixaLivre((float)x, Y_BOIA, z + 0.5f, LARGURA_BATOM, ALTURA_BATOM)) return;
    if (!criaBatom((float)x, Y_BOIA, z + 0.5f)) return;
    batons.lista[batons.num - 1].recarga = AVISO_GUARDA;    /* as bolhas avisam antes do bote */
    emitir(S11_RESPINGO, (float)x, NIVEL_AGUA + 1.05f, z + 0.5f, 18, 1.0f, 0.60f, 0.80f);
    s11_batom_bote((float)x, NIVEL_AGUA + 1.0f, z + 0.5f);
}

/* Some sem item: longe demais, ou sobre uma coluna cujo pedaço não está
   gerado (a mais de 30 blocos a borda do mundo gerado pode estar a 32;
   sem chão ele cairia para sempre ou nadaria no vazio) */
static int deveSumir(const Batom *j)
{
    float dx = jogador.corpo.x - j->base.corpo.x, dz = jogador.corpo.z - j->base.corpo.z;

    if (dx * dx + dz * dz > DISTANCIA_SOME_BATOM * DISTANCIA_SOME_BATOM) return 1;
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
        e->corpo.vy = PULO_BATOM;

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
/* Todos os batons, a cada atualização. Devolve 1 se uma investida     */
/* matou o jogador: feriJogador já esvaziou os vetores, então o   */
/* laço termina ali, sem tocar em índice que não existe mais.          */
/* ------------------------------------------------------------------ */

int atualizaBatons(float dt)
{
    int i;

    surgeBatons(dt);
    surgeGuarda(dt);

    for (i = 0; i < batons.num; i++) {
        Batom *j = &batons.lista[i];
        Corpo *c = &j->base.corpo;
        float dx = jogador.corpo.x - c->x, dz = jogador.corpo.z - c->z;
        float distancia = sqrtf(dx * dx + dz * dz);
        float mx = 0.0f, mz = 0.0f, velocidade = 0.0f, alvoYaw = j->base.yaw, giro = 360.0f;
        int naAgua, boia, anterior;
        SituacaoBatom s;

        if (deveSumir(j)) {
            removeBatom(i);
            i--;                                /* o último ocupou este lugar */
            continue;
        }

        if (j->recarga > 0.0f) j->recarga -= dt;
        naAgua = colunaComAgua(c->x, c->z);

        s.distancia = distancia;
        s.jogadorPertoDaAgua = aguaPerto(jogador.corpo.x, jogador.corpo.z, MARGEM_BOTE);
        s.naAgua = naAgua;
        s.aguaPerto = aguaPerto(c->x, c->z, DISTANCIA_TERRA_BATOM);
        s.ferido = j->provocado;                /* o golpe é um evento: vale uma vez só (o vermelho dura 0,3 s) */
        j->provocado = 0;
        /* chegou = pode boiar aqui: coluna com água e a caixa inteira cabe na altura da boia
           (com metade sobre a margem ele não boiaria e ficaria deitado em cima dela) */
        s.chegou = naAgua && caixaLivre(c->x, Y_BOIA, c->z, c->largura, c->altura);
        s.tempoEmTerra = j->tempoEmTerra;
        s.recarga = j->recarga;

        anterior = j->estado;
        j->estado = proximoEstadoBatom(j->estado, &s);
        if (j->estado != anterior) {
            j->tempoEmTerra = 0.0f;
            if (anterior == BATOM_ESPREITA && j->estado == BATOM_BOTE)
                s11_batom_bote(c->x, c->y + ALTURA_BATOM, c->z);
            if (anterior == BATOM_RETORNO && j->estado == BATOM_ESPREITA)
                j->recarga = RECARGA_BOTE;
        }
        if (j->estado == BATOM_EM_TERRA) j->tempoEmTerra += dt;

        /* o que ele quer fazer neste estado */
        switch (j->estado) {
        case BATOM_ESPREITA:
            if (distancia > 0.001f) { alvoYaw = atan2f(dx, -dz) * 180.0f / PI; giro = 90.0f * dt; }
            break;
        case BATOM_BOTE:
        case BATOM_EM_TERRA:
            if (distancia > 0.001f) alvoYaw = atan2f(dx, -dz) * 180.0f / PI;
            if (distancia > 0.3f) {
                mx = dx / distancia;
                mz = dz / distancia;
                velocidade = naAgua ? VELOCIDADE_BATOM_AGUA : VELOCIDADE_BATOM_TERRA;
            }
            break;
        default: {                              /* RETORNO: para a água mais perto, ou a de origem */
            float ax = j->origemX + 0.5f, az = j->origemZ + 0.5f, rx, rz, d;

            aguaMaisPerto(c->x, c->z, DISTANCIA_TERRA_BATOM + 1, &ax, &az);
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
            float alvoBoca = (j->estado == BATOM_BOTE || j->estado == BATOM_EM_TERRA) ? 1.0f : 0.0f;

            j->boca += (alvoBoca - j->boca) * fminf(1.0f, 8.0f * dt);
        }

        /* boia (sem gravidade) quando está na água, sem pulo em curso e com
           lugar para a caixa na altura da boia; senão, passo de terra */
        boia = naAgua && c->vy <= 0.0f && caixaLivre(c->x, Y_BOIA, c->z, c->largura, c->altura);
        if (boia) passoNaAgua(&j->base, mx, mz, velocidade, dt);
        else      passoDeInimigo(&j->base, mx, mz, velocidade, dt);

        /* bolhas: a única dica de que ele está ali */
        if (j->estado == BATOM_ESPREITA && boia) {
            j->bolhas -= dt;
            if (j->bolhas <= 0.0f) {
                emitir(S11_RESPINGO, c->x, NIVEL_AGUA + 1.02f, c->z, 2, 1.0f, 0.70f, 0.85f);
                j->bolhas = BOLHAS_BATOM_MIN + BOLHAS_BATOM_VARIACAO * ((float)rand() / (float)RAND_MAX);
            }
        }

        /* a investida: contato das caixas, no bote ou em terra */
        if ((j->estado == BATOM_BOTE || j->estado == BATOM_EM_TERRA) &&
            jogador.invulnerabilidade <= 0.0f &&
            fabsf(c->x - jogador.corpo.x) < LARGURA_BATOM / 2.0f + LARGURA_JOGADOR / 2.0f &&
            fabsf(c->z - jogador.corpo.z) < LARGURA_BATOM / 2.0f + LARGURA_JOGADOR / 2.0f &&
            c->y < jogador.corpo.y + ALTURA_JOGADOR && jogador.corpo.y < c->y + ALTURA_BATOM) {
            float ex = jogador.corpo.x - c->x, ez = jogador.corpo.z - c->z;
            float n = sqrtf(ex * ex + ez * ez);

            s11_batom_golpe(c->x, c->y + ALTURA_BATOM, c->z);   /* antes: se morrer, o batom some do vetor */
            if (feriJogador(DANO_INVESTIDA, 0, "Foi atropelado por um batom gigante"))
                return 1;                       /* morreu e reapareceu: os vetores já estão vazios */
            if (n < 0.001f) { ex = 0.0f; ez = -1.0f; n = 1.0f; }
            jogador.kx = ex / n * RECUO_HORIZONTAL;     /* para longe do batom */
            jogador.kz = ez / n * RECUO_HORIZONTAL;
        }
    }
    return 0;
}

/* Golpe com dano e empurrão (ex, ez); sem vida, deixa a cera. Quem chama
   de um laço percorre de trás para frente. Ferido na espreita, ele reage:
   a máquina o põe em BOTE no quadro seguinte. */
void fereBatom(int i, int dano, float ex, float ez)
{
    Batom *j = &batons.lista[i];

    j->provocado = 1;
    if (golpeiaComEmpurrao(&j->base, dano, ex, ez)) {
        criaItem(BATOM_CERA, j->base.corpo.x, j->base.corpo.y, j->base.corpo.z);
        removeBatom(i);
        atualizaMira();                         /* o índice mirado mudou */
    }
}

/* Golpe do jogador: empurra para longe dele, como nos outros */
void atacaBatom(int i)
{
    float dx, dz;

    direcaoDoGolpeDoJogador(&batons.lista[i].base, &dx, &dz);
    fereBatom(i, danoDoGolpe(ferramentaNaMao()), dx * RECUO_HORIZONTAL, dz * RECUO_HORIZONTAL);
}

/* ------------------------------------------------------------------ */
/* Desenho: um batom deitado, levado aos pés (a base da caixa) e      */
/* girado por -yaw; a frente é -z. Na espreita só o alto da cera e os */
/* olhos saem do perfume. A ponta é a boca: abre no bote.             */
/*   z -0.95 a -0.25 cera · -0.25 a 0.05 anel dourado · até 0.95 estojo */
/* Ao andar ele rola de um lado para o outro.                         */
/* ------------------------------------------------------------------ */

void desenhaBatom(const Batom *j)
{
    int ferido = j->base.ferido > 0.0f;
    int cera   = ferido ? ZUMBI_DANO : BATOM_CERA;
    int ouro   = ferido ? ZUMBI_DANO : COR_DOURADA;
    int estojo = ferido ? ZUMBI_DANO : BATOM_ESTOJO;
    int olho   = ferido ? ZUMBI_DANO : BATOM_OLHO;

    glPushMatrix();
    glTranslatef(j->base.corpo.x, j->base.corpo.y, j->base.corpo.z);
    glRotatef(-j->base.yaw, 0.0f, 1.0f, 0.0f);
    glRotatef(10.0f * j->base.amplitude * sinf(j->base.fase), 0.0f, 0.0f, 1.0f);

    caixa(estojo, -0.32f, 0.00f,  0.05f, 0.64f, 0.50f, 0.90f);
    caixa(ouro,   -0.29f, 0.02f, -0.25f, 0.58f, 0.46f, 0.30f);
    caixa(cera,   -0.22f, 0.04f, -0.60f, 0.44f, 0.42f, 0.36f);
    caixa(olho,   -0.20f, 0.46f, -0.50f, 0.13f, EMERSAO_BATOM + 0.04f, 0.13f);  /* os olhos, salientes */
    caixa(olho,    0.07f, 0.46f, -0.50f, 0.13f, EMERSAO_BATOM + 0.04f, 0.13f);
    caixa(FRASCO_PUPILA, -0.16f, 0.50f, -0.51f, 0.05f, 0.07f, 0.02f);
    caixa(FRASCO_PUPILA,  0.11f, 0.50f, -0.51f, 0.05f, 0.07f, 0.02f);

    /* a ponta em duas metades, que abrem até 28 graus cada */
    glPushMatrix();
    glTranslatef(0.0f, 0.25f, -0.58f);
    glRotatef(28.0f * j->boca, 1.0f, 0.0f, 0.0f);
    caixa(cera, -0.20f, 0.00f, -0.37f, 0.40f, 0.18f, 0.39f);
    glPopMatrix();
    glPushMatrix();
    glTranslatef(0.0f, 0.25f, -0.58f);
    glRotatef(-28.0f * j->boca, 1.0f, 0.0f, 0.0f);
    caixa(cera, -0.20f, -0.19f, -0.30f, 0.40f, 0.19f, 0.32f);
    glPopMatrix();

    glPopMatrix();
}
