#include "jogo.h"
#include "entidades/explosivos.h"
#include "entidades/jogador.h"
#include "entidades/itens.h"
#include "mundo/explosao.h"
#include "mundo/mira.h"
#include "render/render.h"
#include "sistemas/audio.h"
#include "sistemas/particulas.h"

/* ================================================================== */
/* EXPLOSIVOS                                                         */
/*                                                                    */
/* Um barril cinza-chumbo com pernas curtas e pavio no alto. Anda até */
/* o jogador, mais devagar que o zumbi. A DISTANCIA_PAVIO ele para e  */
/* acende o pavio; se o jogador fica a menos de DISTANCIA_APAGA por  */
/* TEMPO_PAVIO segundos, explode. Afastando-se além disso, o pavio    */
/* se apaga aos poucos e ele volta a perseguir. Pode ser morto antes  */
/* (o golpe empurra e deixa o item "polvora").                        */
/* ================================================================== */

Explosivos explosivos = { .num = 0 };

int criaExplosivo(float x, float y, float z)
{
    Explosivo *e;

    if (explosivos.num >= MAX_EXPLOSIVOS) return 0;
    e = &explosivos.lista[explosivos.num++];
    e->base.corpo.x = x;  e->base.corpo.y = y;  e->base.corpo.z = z;
    e->base.corpo.vy = 0.0f;  e->base.kx = 0.0f;  e->base.kz = 0.0f;
    e->base.corpo.largura = LARGURA_EXPLOSIVO;  e->base.corpo.altura = ALTURA_EXPLOSIVO;
    e->base.corpo.noChao = 0;
    e->base.yaw = 0.0f;
    e->base.fase = 0.0f;  e->base.amplitude = 0.0f;
    e->base.ferido = 0.0f;
    e->base.vida = VIDA_EXPLOSIVO;
    e->pavio = 0.0f;
    e->aceso = 0;
    return 1;
}

/* Tira o i-ésimo (troca pelo último); também usada ao sumirem de dia */
void removeExplosivo(int i)
{
    explosivos.lista[i] = explosivos.lista[--explosivos.num];
}

/* O pavio de um explosivo a "distancia" blocos do jogador, depois de dt.
   Apagado, fica em 0 e só acende a DISTANCIA_PAVIO ou menos. Aceso, sobe
   dt por segundo enquanto o jogador está a DISTANCIA_APAGA ou menos e
   desce (até 0) quando ele passa disso; chegando a 0 longe, apaga. */
float avancaPavio(float pavio, int *aceso, float distancia, float dt)
{
    if (!*aceso && distancia <= DISTANCIA_PAVIO) *aceso = 1;
    if (!*aceso) return 0.0f;

    if (distancia <= DISTANCIA_APAGA) pavio += dt;
    else                              pavio -= dt;
    if (pavio <= 0.0f) {
        pavio = 0.0f;
        if (distancia > DISTANCIA_APAGA) *aceso = 0;
    }
    return pavio;
}

/* Todos os explosivos, a cada atualização. Devolve 1 se uma explosão
   matou o jogador. Uma explosão por quadro: ela mexe nos vetores, então
   o laço termina ali. */
int atualizaExplosivos(float dt)
{
    int i;

    for (i = 0; i < explosivos.num; i++) {
        Explosivo *e = &explosivos.lista[i];
        float dx = jogador.corpo.x - e->base.corpo.x, dz = jogador.corpo.z - e->base.corpo.z;
        float distancia = sqrtf(dx * dx + dz * dz);
        float mx = 0.0f, mz = 0.0f;
        int estavaAceso = e->aceso;

        if (distancia > 0.001f)
            e->base.yaw = atan2f(dx, -dz) * 180.0f / PI;

        e->pavio = avancaPavio(e->pavio, &e->aceso, distancia, dt);
        if (e->aceso && !estavaAceso)
            s11_pavio(e->base.corpo.x, e->base.corpo.y + ALTURA_EXPLOSIVO, e->base.corpo.z);

        if (!e->aceso && distancia > PARADA_INIMIGO) {      /* aceso, ele não anda */
            mx = dx / distancia;
            mz = dz / distancia;
        }
        passoDeInimigo(&e->base, mx, mz, VELOCIDADE_EXPLOSIVO, dt);

        if (e->aceso && s11rand() < dt * 40.0f)             /* faísca na ponta do pavio */
            emitir(S11_FAISCA, e->base.corpo.x, e->base.corpo.y + 1.45f, e->base.corpo.z,
                   1, 1.0f, 0.6f, 0.1f);

        if (e->pavio >= TEMPO_PAVIO) {
            float cx = e->base.corpo.x;
            float cy = e->base.corpo.y + ALTURA_EXPLOSIVO / 2.0f;
            float cz = e->base.corpo.z;

            removeExplosivo(i);
            return explode(cx, cy, cz);
        }
    }
    return 0;
}

/* Golpe com dano, empurrão (ex, ez) (horizontal, para fora; o tamanho é a
   força) e, sem vida, o item "polvora" no chão. Quem chama de um laço
   percorre o vetor de trás para frente: a remoção troca pelo último. */
void fereExplosivo(int i, int dano, float ex, float ez)
{
    Explosivo *e = &explosivos.lista[i];
    float forca = hypotf(ex, ez);
    float dirX = 0.0f, dirZ = 0.0f;

    if (forca > 0.001f) { dirX = ex / forca;  dirZ = ez / forca; }
    else forca = 0.0f;

    if (golpeiaInimigo(&e->base, dano, dirX, dirZ, forca)) {
        criaItem(EXPLOSIVO_CORPO, e->base.corpo.x, e->base.corpo.y, e->base.corpo.z);
        removeExplosivo(i);
        atualizaMira();                     /* o índice mirado mudou */
    }
}

/* Golpe do jogador: empurra para longe dele, como no zumbi */
void atacaExplosivo(int i)
{
    const Inimigo *e = &explosivos.lista[i].base;
    float dx = e->corpo.x - jogador.corpo.x, dz = e->corpo.z - jogador.corpo.z;
    float distancia = sqrtf(dx * dx + dz * dz);

    if (distancia < 0.001f) { dx = 0.0f; dz = -1.0f; distancia = 1.0f; }
    fereExplosivo(i, DANO_ATAQUE, dx / distancia * RECUO_HORIZONTAL, dz / distancia * RECUO_HORIZONTAL);
}

/* ------------------------------------------------------------------ */
/* Desenho: levado aos pés e girado por -yaw (frente = -z local).      */
/*   y 1.2  topo do barril; o pavio sobe até 1.45                      */
/*   y 0.3  base do barril e quadril das pernas curtas                 */
/* Aceso, o barril incha até +INCHACO_EXPLOSIVO (proporcional ao      */
/* pavio) e pisca com o branco, cada vez mais rápido.                 */
/* ------------------------------------------------------------------ */

void desenhaExplosivo(const Explosivo *e)
{
    float tempo = e->pavio / TEMPO_PAVIO;               /* 0 a 1 */
    float angulo = BALANCO_MAXIMO * e->base.amplitude * sinf(e->base.fase);
    int ferido = e->base.ferido > 0.0f;
    int pisca = e->aceso && ((int)floorf(e->pavio * (6.0f + 12.0f * tempo)) & 1);   /* mais rápido a cada instante */
    int corpo = ferido ? ZUMBI_DANO : (pisca ? OLHO_BRANCO : EXPLOSIVO_CORPO);
    int faixa = ferido ? ZUMBI_DANO : (pisca ? OLHO_BRANCO : EXPLOSIVO_FAIXA);
    int perna = ferido ? ZUMBI_DANO : EXPLOSIVO_CORPO;
    float incha = e->aceso ? 1.0f + INCHACO_EXPLOSIVO * tempo : 1.0f;
    float escalaPerna = 0.3f / COMPRIMENTO_MEMBRO;       /* a perna é a do boneco, encurtada */

    glPushMatrix();
    glTranslatef(e->base.corpo.x, e->base.corpo.y, e->base.corpo.z);
    glRotatef(-e->base.yaw, 0.0f, 1.0f, 0.0f);
    glScalef(incha, incha, incha);

    /* pernas: membro() pendura 0,7; a escala em y as deixa com 0,3 */
    glPushMatrix();
    glTranslatef(0.0f, 0.3f, 0.0f);
    glScalef(1.0f, escalaPerna, 1.0f);
    membro(-0.17f, 0.0f,  angulo, 0.2f, perna, perna, 0.3f);
    membro( 0.17f, 0.0f, -angulo, 0.2f, perna, perna, 0.3f);
    glPopMatrix();

    caixa(corpo, -0.35f, 0.3f, -0.35f, 0.7f, 0.9f, 0.7f);                 /* o barril */
    caixa(faixa, -0.36f, 0.6f, -0.36f, 0.72f, 0.15f, 0.72f);              /* a faixa */

    caixa(OLHO, -0.2f, 0.85f, -0.355f, 0.12f, 0.1f, 0.01f);               /* os olhos */
    caixa(OLHO,  0.08f, 0.85f, -0.355f, 0.12f, 0.1f, 0.01f);

    caixa(ZUMBI_CALCA, -0.03f, 1.2f, -0.03f, 0.06f, 0.2f, 0.06f);         /* o pavio, fino e escuro */
    caixa(e->aceso ? OLHO_BRANCO : ZUMBI_CALCA,
          -0.04f, 1.4f, -0.04f, 0.08f, 0.06f, 0.08f);                     /* a ponta */

    glPopMatrix();
}
