/* Flechas: voo em arco, acerto no jogador pelo segmento percorrido no
   quadro (e não só pela posição final) e flecha cravada no bloco. */
#include "jogo.h"
#include "mundo/mundo.h"
#include "mundo/corpo.h"
#include "entidades/flechas.h"
#include "entidades/jogador.h"
#include "entidades/inimigos.h"
#include "sistemas/particulas.h"
#include "sistemas/audio.h"
#include "render/render.h"

Flechas flechas;

/* Vetor cheio: a flecha a mais é descartada */
void atiraFlecha(float x, float y, float z, float vx, float vy, float vz)
{
    Flecha *f;

    if (flechas.num >= MAX_FLECHAS) return;
    f = &flechas.lista[flechas.num++];
    f->x = x;  f->y = y;  f->z = z;
    f->vx = vx;  f->vy = vy;  f->vz = vz;
    f->tempo = 0.0f;
    f->cravada = 0;
}

/* Velocidade de saída para acertar o alvo a (de o). O tempo de voo é
   a distância sobre a velocidade; nele a gravidade derruba a flecha
   metade de g t^2, então a saída sobe esse tanto (vy += g t / 2). O
   módulo volta a ser VELOCIDADE_FLECHA. O desvio gira o resultado, até
   desvioGraus em yaw e em pitch, e é o erro de pontaria do arqueiro. */
void direcaoDaFlecha(float ox, float oy, float oz, float ax, float ay, float az,
                     float desvioGraus, float saida[3])
{
    float dx = ax - ox, dy = ay - oy, dz = az - oz;
    float dist = sqrtf(dx * dx + dy * dy + dz * dz);
    float v[3], mod;

    if (dist < 0.001f) { dx = 0.0f; dy = 0.0f; dz = -1.0f; dist = 1.0f; }
    v[0] = dx / dist * VELOCIDADE_FLECHA;
    v[1] = dy / dist * VELOCIDADE_FLECHA + 0.5f * GRAVIDADE_FLECHA * (dist / VELOCIDADE_FLECHA);
    v[2] = dz / dist * VELOCIDADE_FLECHA;
    mod = sqrtf(v[0] * v[0] + v[1] * v[1] + v[2] * v[2]);
    saida[0] = v[0] / mod * VELOCIDADE_FLECHA;
    saida[1] = v[1] / mod * VELOCIDADE_FLECHA;
    saida[2] = v[2] / mod * VELOCIDADE_FLECHA;

    if (desvioGraus > 0.0f) {
        float yaw = atan2f(saida[0], -saida[2]);
        float pitch = atan2f(saida[1], sqrtf(saida[0] * saida[0] + saida[2] * saida[2]));
        float rad = desvioGraus * PI / 180.0f;

        yaw   += (2.0f * s11rand() - 1.0f) * rad;
        pitch += (2.0f * s11rand() - 1.0f) * rad;
        saida[0] =  VELOCIDADE_FLECHA * cosf(pitch) * sinf(yaw);
        saida[1] =  VELOCIDADE_FLECHA * sinf(pitch);
        saida[2] = -VELOCIDADE_FLECHA * cosf(pitch) * cosf(yaw);
    }
}

/* Remove por troca com o último; quem chama não avança o índice */
static void removeFlecha(int i)
{
    flechas.lista[i] = flechas.lista[--flechas.num];
}

/* ------------------------------------------------------------------ */
/* A flecha percorre, em cada quadro, o segmento da posição à próxima. */
/* Esse segmento é testado contra a caixa do jogador e contra os      */
/* blocos (percurso em grade), e o menor t vence. Assim um quadro     */
/* lento (passo de vários blocos) não atravessa o jogador nem uma     */
/* parede fina.                                                       */
/* ------------------------------------------------------------------ */

int atualizaFlechas(float dt)
{
    int i = 0;
    float minimo[3], maximo[3];

    minimo[0] = jogador.corpo.x - LARGURA_JOGADOR / 2.0f;
    maximo[0] = jogador.corpo.x + LARGURA_JOGADOR / 2.0f;
    minimo[1] = jogador.corpo.y;
    maximo[1] = jogador.corpo.y + ALTURA_JOGADOR;
    minimo[2] = jogador.corpo.z - LARGURA_JOGADOR / 2.0f;
    maximo[2] = jogador.corpo.z + LARGURA_JOGADOR / 2.0f;

    while (i < flechas.num) {
        Flecha *f = &flechas.lista[i];
        float dx, dy, dz, comp, ux, uy, uz, tJog = 2.0f, tBloco = 2.0f, tb, t;
        int cx, cy, cz;

        f->tempo += dt;
        if (f->cravada) {
            if (f->tempo >= TEMPO_CRAVADA) { removeFlecha(i); continue; }
            if (blocoSolido(f->bx, f->by, f->bz)) { i++; continue; }
            /* o bloco que a segurava sumiu (explosão, quebrar): ela solta e
               volta a voar a partir do repouso, para cair e cravar no que
               houver embaixo, em vez de ficar parada no ar */
            f->cravada = 0;
            f->vx = f->vy = f->vz = 0.0f;
            f->tempo = 0.0f;
        }
        if (f->tempo >= TEMPO_VOO_FLECHA) { removeFlecha(i); continue; }

        f->vy -= GRAVIDADE_FLECHA * dt;
        cx = (int)floorf(f->x);  cy = (int)floorf(f->y);  cz = (int)floorf(f->z);
        if (dentroDoMundo(cx, cy, cz) && blocoNoMundo(cx, cy, cz) == AGUA) {
            float freio = powf(0.5f, dt);       /* a água tira metade da velocidade por segundo */
            f->vx *= freio;  f->vy *= freio;  f->vz *= freio;
        }

        dx = f->vx * dt;  dy = f->vy * dt;  dz = f->vz * dt;
        comp = sqrtf(dx * dx + dy * dy + dz * dz);
        if (comp < 1e-6f) { i++; continue; }
        ux = dx / comp;  uy = dy / comp;  uz = dz / comp;

        if (raioContraCaixa(f->x, f->y, f->z, dx, dy, dz, minimo, maximo, &t) && t <= 1.0f)
            tJog = t;
        if (segmentoContraBlocos(f->x, f->y, f->z, ux, uy, uz, comp, &tb))
            tBloco = tb / comp;

        if (tJog <= tBloco && tJog <= 1.0f) {
            float h = sqrtf(f->vx * f->vx + f->vz * f->vz);

            if (h > 0.001f) {                   /* empurrão pequeno, na direção da flecha */
                jogador.kx += f->vx / h * EMPURRAO_FLECHA;
                jogador.kz += f->vz / h * EMPURRAO_FLECHA;
            }
            removeFlecha(i);
            if (feriJogador(DANO_FLECHA, 0, "Foi flechado por um arqueiro")) return 1;  /* os vetores foram esvaziados */
            continue;
        }
        if (tBloco <= 1.0f) {
            float px = f->x + dx * tBloco, py = f->y + dy * tBloco, pz = f->z + dz * tBloco;

            /* a célula atingida: um passo minúsculo além do ponto de entrada.
               Num acerto raspando uma aresta, o passo pode cair na célula
               vizinha (ar); então tenta passos maiores até achar a sólida */
            static const float passos[3] = { 0.001f, 0.01f, 0.05f };
            int bx = 0, by = 0, bz = 0, k;

            for (k = 0; k < 3; k++) {
                bx = (int)floorf(f->x + dx * (tBloco + passos[k] / comp));
                by = (int)floorf(f->y + dy * (tBloco + passos[k] / comp));
                bz = (int)floorf(f->z + dz * (tBloco + passos[k] / comp));
                if (blocoSolido(bx, by, bz)) break;
            }

            /* só cravada em pedaço gerado; no não gerado (sólido por regra) some */
            if (dentroDoMundo(bx, by, bz)) {
                f->x = px;  f->y = py;  f->z = pz;
                f->cravada = 1;
                f->bx = bx;  f->by = by;  f->bz = bz;
                f->tempo = 0.0f;
                s11_flecha_crava(px, py, pz);
                i++;
            } else {
                removeFlecha(i);
            }
            continue;
        }

        f->x += dx;  f->y += dy;  f->z += dz;
        if (!dentroDoMundo((int)floorf(f->x), (int)floorf(f->y), (int)floorf(f->z))) {
            removeFlecha(i);
            continue;
        }
        i++;
    }
    return 0;
}

/* A flecha é uma haste fina de 0,5 com ponta e penas, desenhada
   apontando para -z do referencial local: gira em yaw (como o
   boneco) e depois em pitch em torno de x. */
void desenhaFlechas(void)
{
    int i;

    for (i = 0; i < flechas.num; i++) {
        const Flecha *f = &flechas.lista[i];
        float h = sqrtf(f->vx * f->vx + f->vz * f->vz);
        float yaw = atan2f(f->vx, -f->vz) * 180.0f / PI;
        float pitch = atan2f(f->vy, h) * 180.0f / PI;

        glPushMatrix();
        glTranslatef(f->x, f->y, f->z);
        glRotatef(-yaw, 0.0f, 1.0f, 0.0f);
        glRotatef(pitch, 1.0f, 0.0f, 0.0f);
        /* o ponto (f->x, f->y, f->z) é a ponta: a haste e as penas ficam atrás dela (+z local) */
        caixa(EXPLOSIVO_CORPO, -0.025f, -0.025f, -0.06f, 0.05f, 0.05f, 0.06f); /* a ponta */
        caixa(CABELO, -0.015f, -0.015f, 0.0f, 0.03f, 0.03f, 0.5f);         /* a haste */
        caixa(OLHO_BRANCO, -0.05f, -0.005f, 0.38f, 0.1f, 0.01f, 0.12f);         /* as penas, em cruz */
        caixa(OLHO_BRANCO, -0.005f, -0.05f, 0.38f, 0.01f, 0.1f, 0.12f);
        glPopMatrix();
    }
}
