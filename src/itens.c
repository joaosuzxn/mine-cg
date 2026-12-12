#include "jogo.h"
#include "itens.h"
#include "bloco.h"
#include "render.h"
#include "corpo.h"
#include "jogador.h"
#include "audio.h"
#include "interface.h"
#include "mundo.h"

/* ================================================================== */
/* ITENS                                                              */
/*                                                                    */
/* Quebrar um bloco solta um item: um cubo pequeno e giratório, do    */
/* mesmo tipo, guardado no vetor itens[]. Ele cai com a mesma física  */
/* do personagem (sem pulo) e é recolhido quando o personagem chega   */
/* perto: sai do vetor e o contador do tipo aumenta.                  */
/* ================================================================== */


Item itens[MAX_ITENS];
int  numItens = 0;

/* x e z são o centro; y, a base do cubo */
void criaItem(int tipo, float x, float y, float z)
{
    Item *it;

    if (numItens >= MAX_ITENS) return;      /* vetor cheio: o item se perde */
    it = &itens[numItens++];
    it->x = x;  it->y = y;  it->z = z;
    it->vy = 0.0f;
    it->idade = 0.0f;
    it->tipo = tipo;
}

/* Física e coleta, a cada atualização. A queda é a do Bloco 4: v recebe
   g x dt, a posição recebe v x dt, e a colisão vertical apoia o item no
   topo do bloco. A remoção troca o item recolhido pelo último do vetor,
   sem deixar buraco; por isso o índice só avança quando nada é removido. */
void atualizaItens(float dt)
{
    int i = 0;

    while (i < numItens) {
        Item *it = &itens[i];
        int b, tentativas = 0;
        float dx, dy, dz;

        it->idade += dt;

        /* um bloco colocado sobre o item o enterraria: sobe até sair */
        while (!caixaLivre(it->x, it->y, it->z, LADO_ITEM, LADO_ITEM) &&
               tentativas++ < ALTURA_MUNDO)
            it->y += 1.0f;

        it->vy -= GRAVIDADE * dt;
        if (it->vy < -VELOCIDADE_QUEDA_MAXIMA) it->vy = -VELOCIDADE_QUEDA_MAXIMA;
        b = moveCaixa(&it->x, &it->y, &it->z, LADO_ITEM, LADO_ITEM,
                      0.0f, it->vy * dt, 0.0f);
        if (b & (BLOQ_BAIXO | BLOQ_CIMA)) it->vy = 0.0f;

        /* distância entre o centro do item e o do personagem */
        dx = it->x - jogadorX;
        dy = (it->y + LADO_ITEM / 2.0f) - (jogadorY + ALTURA_JOGADOR / 2.0f);
        dz = it->z - jogadorZ;

        if (it->idade >= ATRASO_COLETA &&
            dx * dx + dy * dy + dz * dz < RAIO_COLETA * RAIO_COLETA) {
            s11_collect(it->x, it->y, it->z);
            contagem[it->tipo]++;
            tituloSujo = 1;
            itens[i] = itens[--numItens];   /* sai do vetor; não avança i */
        } else {
            i++;
        }
    }
}

/* Cada item é o cubo de sempre (desenhaBloco), reduzido por glScalef e
   centrado na origem, girando em torno do eixo vertical e subindo e
   descendo de leve. O teste de alfa só descarta o vazado das folhas. */
void desenhaItens(void)
{
    int i;

    glEnable(GL_ALPHA_TEST);
    glAlphaFunc(GL_GREATER, 0.1f);

    for (i = 0; i < numItens; i++) {
        const Item *it = &itens[i];
        float flutua = 0.1f + 0.05f * sinf(3.0f * it->idade);

        if (it->tipo == PLANTA || it->tipo == MACA) {   /* imagem (semana 8) */
            glPushMatrix();
            glTranslatef(it->x, it->y + flutua, it->z);
            glScalef(0.6f, 0.6f, 0.6f);
            glDisable(GL_CULL_FACE);
            desenhaItem(it->tipo == PLANTA ? CEL_FOLHA : SEM_TEXTURA);
            glEnable(GL_CULL_FACE);
            glPopMatrix();
            continue;
        }

        glPushMatrix();
        glTranslatef(it->x, it->y + LADO_ITEM / 2.0f + flutua, it->z);
        glRotatef(90.0f * it->idade, 0.0f, 1.0f, 0.0f);
        glScalef(LADO_ITEM, LADO_ITEM, LADO_ITEM);
        glTranslatef(-0.5f, -0.5f, -0.5f);  /* o cubo vai de 0 a 1: centra */
        desenhaBloco(it->tipo, 1.0f, TODAS_FACES);
        glPopMatrix();
    }

    glDisable(GL_ALPHA_TEST);
}
