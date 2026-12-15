#include "jogo.h"
#include "entidades/itens.h"
#include "render/bloco.h"
#include "render/render.h"
#include "mundo/corpo.h"
#include "entidades/jogador.h"
#include "sistemas/audio.h"
#include "interface/interface.h"
#include "mundo/mundo.h"

/* ================================================================== */
/* ITENS                                                              */
/*                                                                    */
/* Quebrar um bloco solta um item: um cubo pequeno e giratório, do    */
/* mesmo tipo, guardado em itens.lista[]. Ele cai com a mesma física  */
/* do personagem (sem pulo) e é recolhido quando o personagem chega   */
/* perto: sai do vetor e o contador do tipo aumenta.                  */
/* ================================================================== */


/* Os itens soltos e quantos há; vetor cheio descarta o novo (criaItem). */
Itens itens = { .num = 0 };

/* x e z são o centro; y, a base do cubo */
void criaItem(int tipo, float x, float y, float z)
{
    Item *it;

    if (itens.num >= MAX_ITENS) return;      /* vetor cheio: o item se perde */
    it = &itens.lista[itens.num++];
    it->corpo.x = x;  it->corpo.y = y;  it->corpo.z = z;
    it->corpo.vy = 0.0f;
    it->corpo.largura = LADO_ITEM;  it->corpo.altura = LADO_ITEM;
    it->corpo.noChao = 0;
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

    while (i < itens.num) {
        Item *it = &itens.lista[i];
        int b, tentativas = 0;
        float dx, dy, dz;

        it->idade += dt;

        /* um bloco colocado sobre o item o enterraria: sobe até sair */
        while (!caixaLivre(it->corpo.x, it->corpo.y, it->corpo.z, LADO_ITEM, LADO_ITEM) &&
               tentativas++ < ALTURA_MUNDO)
            it->corpo.y += 1.0f;

        it->corpo.vy -= GRAVIDADE * dt;
        if (it->corpo.vy < -VELOCIDADE_QUEDA_MAXIMA) it->corpo.vy = -VELOCIDADE_QUEDA_MAXIMA;
        b = moveCorpo(&it->corpo, 0.0f, it->corpo.vy * dt, 0.0f);
        if (b & (BLOQ_BAIXO | BLOQ_CIMA)) it->corpo.vy = 0.0f;

        /* distância entre o centro do item e o do personagem */
        dx = it->corpo.x - jogador.corpo.x;
        dy = (it->corpo.y + LADO_ITEM / 2.0f) - (jogador.corpo.y + ALTURA_JOGADOR / 2.0f);
        dz = it->corpo.z - jogador.corpo.z;

        if (it->idade >= ATRASO_COLETA &&
            dx * dx + dy * dy + dz * dz < RAIO_COLETA * RAIO_COLETA) {
            s11_collect(it->corpo.x, it->corpo.y, it->corpo.z);
            jogador.contagem[it->tipo]++;
            ui.tituloSujo = 1;
            itens.lista[i] = itens.lista[--itens.num];   /* sai do vetor; não avança i */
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

    for (i = 0; i < itens.num; i++) {
        const Item *it = &itens.lista[i];
        float flutua = 0.1f + 0.05f * sinf(3.0f * it->idade);

        if (ehPlanta(it->tipo) || it->tipo == MACA) {   /* imagem (semana 8) */
            glPushMatrix();
            glTranslatef(it->corpo.x, it->corpo.y + flutua, it->corpo.z);
            glScalef(0.6f, 0.6f, 0.6f);
            glDisable(GL_CULL_FACE);
            desenhaItem(it->tipo == PLANTA ? CEL_FOLHA :
                        it->tipo == MACA ? SEM_TEXTURA : celulaDaFace(it->tipo, FACE_TOPO));
            glEnable(GL_CULL_FACE);
            glPopMatrix();
            continue;
        }

        glPushMatrix();
        glTranslatef(it->corpo.x, it->corpo.y + LADO_ITEM / 2.0f + flutua, it->corpo.z);
        glRotatef(90.0f * it->idade, 0.0f, 1.0f, 0.0f);
        glScalef(LADO_ITEM, LADO_ITEM, LADO_ITEM);
        glTranslatef(-0.5f, -0.5f, -0.5f);  /* o cubo vai de 0 a 1: centra */
        desenhaBloco(it->tipo, 1.0f, TODAS_FACES);
        glPopMatrix();
    }

    glDisable(GL_ALPHA_TEST);
}
