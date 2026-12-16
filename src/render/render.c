#include "jogo.h"
#include "render/render.h"
#include "mundo/geracao.h"
#include "render/bloco.h"
#include "render/texturas.h"
#include "mundo/mundo.h"
#include "mundo/cerca.h"
#include "mundo/tocha.h"
#include "entidades/jogador.h"
#include "render/camera.h"
#include "render/iluminacao.h"
#include "mundo/luz.h"
#include "sistemas/audio.h"
#include "sistemas/particulas.h"

/* Estado do desenho (declarado em render.h): nenhuma textura nem shader   */
/* até carregaAtlas() e inicializaShaders(); uniforms em -1 = inexistentes. */
Render render = {
    .atlas = 0,
    .texturasBlocos = {0},
    .usaTexturasProcedurais = 0,
    .programaAgua = 0, .programaFogo = 0,
    .tempoAguaLoc = -1, .tempoFogoLoc = -1, .luzAguaLoc = -1,
    .shadersDisponiveis = 0,
    .emissaoDemo = 0
};

/* ================================================================== */
/* DESENHO DA CENA                                                    */
/*                                                                    */
/* Como o mundo vai para a tela, na ordem em que acontece:            */
/*   1. itens como imagem (billboard) e plantas de planos cruzados    */
/*   2. desenho de cada pedaço: bloco a bloco ou em display lists     */
/*   3. a cena em três passadas: opacos, recorte e semitransparentes  */
/*   4. a fila ordenada dos semitransparentes (vidro, água, partículas */
/*      e fogueira)                                                   */
/*   5. as peças do boneco, caixa() e membro(), usadas por jogador.c  */
/* O desenho de UM bloco (cores, texturas, faces visíveis) fica em    */
/* bloco.c; aqui está o desenho de muitos, na ordem certa.            */
/* ================================================================== */


/* ------------------------------------------------------------------ */
/* Itens como imagem e plantas. A função desenhaItem() desenha um     */
/* item que não é bloco (a muda e a maçã) como uma imagem que gira    */
/* conforme a direção horizontal da câmera (yaw), criando um          */
/* billboard. A posição e a flutuação ficam por conta de quem chama   */
/* (desenhaItens, em itens.c). O item pode usar uma célula do     */
/* atlas ou uma representação provisória, desenhada com cor sólida.   */
/*                                                                    */
/* A função desenhaPlanta() utiliza a textura da planta (a da folha, na */
/* flor) para construir dois planos diagonais cruzados, formando um   */
/* modelo tridimensional simples (a vitória-régia é um quadrado       */
/* deitado). O descarte de faces traseiras é desativado               */
/* temporariamente para que a planta seja visível de ambos os lados.  */
/* Ao final, os estados gráficos utilizados são restaurados.          */
/* ------------------------------------------------------------------ */

/* Desenha um item como uma imagem que acompanha a direção da câmera.
   Liga o teste de alfa, e quem chama (desenhaItens) o desliga no fim. */
/* Semana 11: a geometria do billboard sai de desenhaItem para ser
   reaproveitada pelas partículas. Um quadrado vertical, girado pelo yaw
   da câmera, de base a topo em y e de -meiaLargura a meiaLargura em x. */
void desenhaBillboard(float meiaLargura, float base, float topo,
                      int texturizado, float s0, float t0, float lado)
{
    glPushMatrix();
    glRotatef(-camera.yaw, 0.0f, 1.0f, 0.0f);      /* acompanha a direção da câmera */
    glBegin(GL_QUADS);
    if (texturizado) glTexCoord2f(s0, t0 + lado);
    glVertex3f(-meiaLargura, base, 0.0f);
    if (texturizado) glTexCoord2f(s0 + lado, t0 + lado);
    glVertex3f(meiaLargura, base, 0.0f);
    if (texturizado) glTexCoord2f(s0 + lado, t0);
    glVertex3f(meiaLargura, topo, 0.0f);
    if (texturizado) glTexCoord2f(s0, t0);
    glVertex3f(-meiaLargura, topo, 0.0f);
    glEnd();
    glPopMatrix();
}

void desenhaItem(int celula)
{
    float s0 = 0, t0 = 0, lado = 0;
    int texturizado = celula != SEM_TEXTURA;

    if (texturizado) {
        coordenadasDaCelula(celula, &s0, &t0, &lado);
        glEnable(GL_TEXTURE_2D);
        glColor3f(1.0f, 1.0f, 1.0f);
    } else {                                /* maçã provisória: vermelha */
        glDisable(GL_TEXTURE_2D);
        glColor3f(0.85f, 0.05f, 0.05f);
    }
    glEnable(GL_ALPHA_TEST);
    glAlphaFunc(GL_GREATER, 0.5f);
    desenhaBillboard(0.45f, 0.0f, 0.7f, texturizado, s0, t0, lado);
    glColor3f(1.0f, 1.0f, 1.0f);
    glEnable(GL_FOG);
    glEnable(GL_LIGHTING);
    glEnable(GL_TEXTURE_2D);
}

/* Planos cruzados de uma planta: dois quadrados verticais pelas diagonais
   da célula, de margem a 1 - margem em x e z e de 0 a alto em y */
/* pe e ponta: quanto o vento desloca a base e o topo (pesoDoVento) */
static void planosCruzados(float margem, float alto, float s0, float t0, float lado,
                           float pe, float ponta)
{
    float a = margem, b = 1.0f - margem;

    glBegin(GL_QUADS);
        pesoDoVento(pe, 0);
        glTexCoord2f(s0,        t0 + lado);  glVertex3f(a, 0.0f, a);
        glTexCoord2f(s0 + lado, t0 + lado);  glVertex3f(b, 0.0f, b);
        pesoDoVento(ponta, 0);
        glTexCoord2f(s0 + lado, t0);         glVertex3f(b, alto, b);
        glTexCoord2f(s0,        t0);         glVertex3f(a, alto, a);
    glEnd();

    /* segundo plano: a outra diagonal, cruzada com o primeiro */
    glBegin(GL_QUADS);
        pesoDoVento(pe, 0);
        glTexCoord2f(s0,        t0 + lado);  glVertex3f(a, 0.0f, b);
        glTexCoord2f(s0 + lado, t0 + lado);  glVertex3f(b, 0.0f, a);
        pesoDoVento(ponta, 0);
        glTexCoord2f(s0 + lado, t0);         glVertex3f(b, alto, a);
        glTexCoord2f(s0,        t0);         glVertex3f(a, alto, b);
    glEnd();
}

/* A flor (PLANTA) usa a célula da folha, como sempre; as outras, a
   delas, em planos cruzados (o cipó vai de 0 a 1 de altura para a corrente
   emendar de uma célula na outra); a vitória-régia é um quadrado deitado de
   0,875 de lado, ALTURA_VITORIA_REGIA acima da base da célula: um pouco mais
   alto que o vértice da água sobe nas ondas do shader, para não afundar. */
void desenhaPlanta(int tipo, int x, int y, int z)
{
    float s0, t0, lado;
    int celula = tipo == PLANTA ? CEL_FOLHA : celulaDaFace(tipo, FACE_TOPO);

    /* Obtém as coordenadas da textura da célula no atlas */
    coordenadasDaCelula(celula, &s0, &t0, &lado);

    /* Desliga o descarte de faces traseiras.
       Assim, a planta aparece dos dois lados. */
    glDisable(GL_CULL_FACE);

    /* Ativa a textura e o teste de transparência */
    glEnable(GL_TEXTURE_2D);
    glEnable(GL_ALPHA_TEST);
    glAlphaFunc(GL_GREATER, 0.5f);

    /* Cor branca para não alterar as cores originais da textura */
    glColor3f(1.0f, 1.0f, 1.0f);

    glPushMatrix();
    glTranslatef((float)x, (float)y, (float)z);
    origemDoVento((float)x, (float)y, (float)z);    /* o vértice é local: o vento precisa do lugar no mundo */

    if (tipo == VITORIA_REGIA) {
        pesoDoVento(0.0f, 0);           /* boia: o vento não a leva */
        glNormal3f(0.0f, 1.0f, 0.0f);   /* deitada: iluminada de cima, sem herdar a normal da face anterior */
        glBegin(GL_QUADS);
            glTexCoord2f(s0,        t0 + lado);  glVertex3f(0.0625f, ALTURA_VITORIA_REGIA, 0.9375f);
            glTexCoord2f(s0 + lado, t0 + lado);  glVertex3f(0.9375f, ALTURA_VITORIA_REGIA, 0.9375f);
            glTexCoord2f(s0 + lado, t0);         glVertex3f(0.9375f, ALTURA_VITORIA_REGIA, 0.0625f);
            glTexCoord2f(s0,        t0);         glVertex3f(0.0625f, ALTURA_VITORIA_REGIA, 0.0625f);
        glEnd();
    } else if (tipo == PLANTA) {
        planosCruzados(0.15f, 0.9f, s0, t0, lado, 0.0f, VENTO_PLANTA);
    } else {
        glNormal3f(0.0f, 1.0f, 0.0f);   /* as outras: mesma luz de cima */
        /* o cipó anda inteiro com a folha que o segura, para a corrente não
           se partir entre uma célula e outra; as outras têm o pé preso */
        if (tipo == CIPO) planosCruzados(0.15f, 1.0f, s0, t0, lado, VENTO_FOLHA, VENTO_FOLHA);
        else              planosCruzados(0.15f, 1.0f, s0, t0, lado, 0.0f, VENTO_PLANTA);
    }

    glPopMatrix();

    /* Restaura o descarte de faces. O teste de alfa continua ligado: a
       planta é desenhada no meio da passada de recorte, e desligá-lo aqui
       deixaria sem os vazados as folhas desenhadas depois dela */
    glEnable(GL_CULL_FACE);
}


/* ------------------------------------------------------------------ */
/* A cena inteira, em três passadas. Percorre a matriz de cada pedaço */
/* ativo, que geraPedaco() já preencheu, e desenha cada bloco na      */
/* passada do seu tipo (passadaDoBloco). A matriz é lida com índices  */
/* locais (0..15), e o bloco é desenhado na posição de MUNDO:         */
/* x = px * LADO_PEDACO + lx (semana 12).                             */
/*                                                                    */
/*                                                                    */
/*   1. opacos            estado normal                               */
/*   2. recorte (folhas)  teste de alfa: o fragmento com alfa até 0,5 */
/*                        é descartado, e o resto é desenhado como    */
/*                        opaco. Sem mistura, a ordem não importa     */
/*   3. semitransparentes vidro e água, com mistura (desenhaTranspa-  */
/*                        rentes), do mais distante ao mais próximo   */
/*                                                                    */
/* A mistura usa a cor que JÁ está no buffer, então tudo o que fica   */
/* atrás do vidro precisa ter sido desenhado antes dele. Por isso os  */
/* opacos vêm primeiro, e o personagem é desenhado entre as passadas  */
/* 2 e 3 (ver desenha). Se o vidro viesse antes, a mistura usaria o   */
/* azul do fundo, e o terreno atrás falharia no teste de profundidade */
/* contra o vidro: desapareceria.                                     */
/* ------------------------------------------------------------------ */

#if !USA_LISTAS
/* desenha os blocos de uma passada que estão no pedaço p, um a um
   (sem listas: o caminho de antes, para comparar o desempenho) */
static void desenhaBlocosDoPedaco(Pedaco *p, int passada)
{
    int lx, y, lz, tipo;
    int x0 = p->px * LADO_PEDACO;           /* canto do pedaço, no mundo */
    int z0 = p->pz * LADO_PEDACO;

    luz.ativa = p->temLuz;                  /* blocoEm liga e desliga a luz por bloco */

    for (lx = 0; lx < LADO_PEDACO; lx++)
        for (y = 0; y < ALTURA_MUNDO; y++)
            for (lz = 0; lz < LADO_PEDACO; lz++) {

#if DEMO_PCG_TRUNCA
                /* no modo do defeito, o desenho também passa pela
                   conversão mundo -> pedaço, para o erro aparecer */
                tipo = blocoNoMundo(x0 + lx, y, z0 + lz);
#else
                tipo = p->blocos[lx][y][lz];
#endif

                if (tipo == VAZIO)
                    continue;

                if (passadaDoBloco(tipo) != passada)
                    continue;

                if (ehPlanta(tipo))
                    desenhaPlanta(tipo, x0 + lx, y, z0 + lz);
                else
                    blocoEm(tipo, x0 + lx, y, z0 + lz);
            }

    luz.ativa = 0;
}
#endif

/* Superfície da água do pedaço p (água sem água em cima), subdividida
   em 4 x 4 para as ondas do shader. Só a geometria: o programa GLSL é
   ligado por desenhaAgua. */
void superficieAguaDoPedaco(Pedaco *p)
{
    int lx, y, lz, i, j;

    for (lx = 0; lx < LADO_PEDACO; lx++)
        for (y = 0; y < ALTURA_MUNDO; y++)
            for (lz = 0; lz < LADO_PEDACO; lz++)
                if (p->blocos[lx][y][lz] == AGUA &&
                    (y + 1 >= ALTURA_MUNDO || p->blocos[lx][y + 1][lz] != AGUA)) {
                    int x = p->px * LADO_PEDACO + lx;   /* local -> mundo */
                    int z = p->pz * LADO_PEDACO + lz;

                    /* o fator do pântano da coluna vai no alfa da cor: o shader
                       turva a água por ele (e o grava na lista) */
                    glColor4f(1.0f, 1.0f, 1.0f, fatorPantano(x, z));
                    glBegin(GL_QUADS);
                    for (i = 0; i < 4; i++)
                        for (j = 0; j < 4; j++) {
                            float xa = x + i / 4.0f, xb = x + (i + 1) / 4.0f;
                            float za = z + j / 4.0f, zb = z + (j + 1) / 4.0f;
                            glTexCoord2f(i / 4.0f, j / 4.0f);             glVertex3f(xa, y + 1, za);
                            glTexCoord2f(i / 4.0f, (j + 1) / 4.0f);       glVertex3f(xa, y + 1, zb);
                            glTexCoord2f((i + 1) / 4.0f, (j + 1) / 4.0f); glVertex3f(xb, y + 1, zb);
                            glTexCoord2f((i + 1) / 4.0f, j / 4.0f);       glVertex3f(xb, y + 1, za);
                        }
                    glEnd();
                }
}

#if USA_LISTAS
/* O mesmo que desenhaBlocosDoPedaco, mas agrupado por TIPO: o material
   e a textura são trocados uma vez por tipo, e todos os blocos daquele
   tipo saem num só glBegin/glEnd, com as coordenadas já deslocadas (em
   vez de glPushMatrix/glTranslatef por bloco). A imagem é a mesma; a
   placa de vídeo só recebe muito menos trocas de estado. */
static void desenhaAgrupadoDoPedaco(Pedaco *p, int passada)
{
    int tipo, lx, y, lz;
    int x0 = p->px * LADO_PEDACO, z0 = p->pz * LADO_PEDACO;

    for (tipo = 1; tipo < NUM_TIPOS; tipo++) {
        int aberto = 0;                     /* já houve glBegin deste tipo? */

        if (passadaDoBloco(tipo) != passada) continue;

        for (lx = 0; lx < LADO_PEDACO; lx++)
            for (y = 0; y < ALTURA_MUNDO; y++)
                for (lz = 0; lz < LADO_PEDACO; lz++) {
                    int x = x0 + lx, z = z0 + lz, faces, forma;
#if DEMO_PCG_TRUNCA
                    if (blocoNoMundo(x, y, z) != tipo) continue;
#else
                    if (p->blocos[lx][y][lz] != tipo) continue;
#endif
                    if (ehPlanta(tipo)) {       /* planos cruzados: à parte */
                        desenhaPlanta(tipo, x, y, z);
                        continue;
                    }
                    /* a cerca e a tocha têm formato próprio: sempre desenhadas, sem faces */
                    forma = (tipo == CERCA || ehTocha(tipo));
                    faces = forma ? 0 : facesVisiveis(x, y, z);
                    if (!forma && faces == 0) continue;   /* enterrado */
                    if (!aberto) {
                        estadoDoBloco(tipo);
                        if (luz.ativa && tipoTexturizado(tipo)) ligaLuzDasTochas();
                        glBegin(GL_QUADS);
                        aberto = 1;
                    }
                    if (tipo == CERCA) {
                        facesDaCerca(ligacoesDaCerca(x, y, z), (float)x, (float)y, (float)z);
                        continue;
                    }
                    if (ehTocha(tipo)) {
                        facesDaTocha(tipo, (float)x, (float)y, (float)z);
                        continue;
                    }
                    facesDoBloco(tipo, (((x + y + z) & 1) == 0) ? 1.0f : 0.92f,
                                 faces, (float)x, (float)y, (float)z);
                }
        if (aberto) {
            glEnd();
            if (luz.ativa && tipoTexturizado(tipo)) desligaLuzDasTochas();
        }
    }
}

/* Grava as três listas do pedaço p: passada opaca, passada de recorte
   e superfície da água. GL_COMPILE só grava, não desenha. */
void gravaListas(Pedaco *p)
{
    if (p->listas == 0) p->listas = glGenLists(3);  /* reaproveitadas */

    luz.ativa = p->temLuz;                  /* só pedaço com tocha por perto usa a luz */
    luz.origem[0] = luz.origem[1] = luz.origem[2] = 0;   /* o agrupado passa a posição do mundo */

    glNewList(p->listas + PASSADA_OPACA, GL_COMPILE);
    desenhaAgrupadoDoPedaco(p, PASSADA_OPACA);
    glEndList();

    glNewList(p->listas + PASSADA_RECORTE, GL_COMPILE);
    desenhaAgrupadoDoPedaco(p, PASSADA_RECORTE);
    glEndList();

    luz.ativa = 0;

    glNewList(p->listas + 2, GL_COMPILE);
    superficieAguaDoPedaco(p);
    glEndList();

    p->sujo = 0;
}
#endif

/* marca o pedaço (px, pz) e os 4 vizinhos para regravar: as faces da
   borda de um dependem dos blocos do outro (facesVisiveis) */
void sujaPedacoEVizinhos(int px, int pz)
{
    int i;

    for (i = 0; i < MAX_PEDACOS; i++)
        if (mundo.pedacos[i].ativo &&
            abs(mundo.pedacos[i].px - px) + abs(mundo.pedacos[i].pz - pz) <= 1)
            mundo.pedacos[i].sujo = 1;
}

void sujaTodosOsPedacos(void)
{
    int i;
    for (i = 0; i < MAX_PEDACOS; i++) mundo.pedacos[i].sujo = 1;
}

/* desenha todos os blocos de uma passada, pedaço por pedaço */
static void desenhaPassada(int passada)
{
    int i;

    for (i = 0; i < MAX_PEDACOS; i++) {
        Pedaco *p = &mundo.pedacos[i];

        if (!p->ativo) continue;
#if USA_LISTAS
        if (p->sujo) gravaListas(p);
        glCallList(p->listas + passada);
#else
        desenhaBlocosDoPedaco(p, passada);
#endif
    }
}
/* passadas 1 e 2 */
void desenhaOpacos(void)
{
    glDisable(GL_BLEND);                    /* o menu deixa a mistura ligada */

    desenhaPassada(PASSADA_OPACA);

    glEnable(GL_ALPHA_TEST);
    glAlphaFunc(GL_GREATER, 0.5f);          /* só passa o que tem alfa > 0,5 */
    ligaVento();                            /* só o recorte balança: folhas e plantas */
    desenhaPassada(PASSADA_RECORTE);
    desligaVento();
    glDisable(GL_ALPHA_TEST);
}

/* ------------------------------------------------------------------ */
/* Ordem dos semitransparentes. Um vidro desenhado antes de outro que */
/* está atrás dele não se mistura com ele, então os blocos de vidro e */
/* água são ordenados do mais distante ao mais próximo do olho, a     */
/* cada quadro (o olho muda). A distância é a do centro do bloco, ao  */
/* quadrado: para comparar, a raiz não faz diferença.                 */
/* ------------------------------------------------------------------ */

static int maisDistantePrimeiro(const void *a, const void *b)
{
    float da = ((const BlocoTransparente *)a)->distancia;
    float db = ((const BlocoTransparente *)b)->distancia;

    return (da < db) - (da > db);           /* maior distância antes */
}

int listaTransparentes(float olhoX, float olhoY, float olhoZ,
                       BlocoTransparente *lista)
{
    int i, lx, y, lz, n = 0;

    for (i = 0; i < MAX_PEDACOS; i++) {
        Pedaco *p = &mundo.pedacos[i];

        if (!p->ativo) continue;
        for (lx = 0; lx < LADO_PEDACO; lx++)
            for (y = 0; y < ALTURA_MUNDO; y++)
                for (lz = 0; lz < LADO_PEDACO; lz++) {
                    int tipo = p->blocos[lx][y][lz];

                    if (passadaDoBloco(tipo) == PASSADA_TRANSLUCIDA &&
                        !(tipo == AGUA && render.shadersDisponiveis && render.programaAgua)) {
                        int x = p->px * LADO_PEDACO + lx;   /* local -> mundo */
                        int z = p->pz * LADO_PEDACO + lz;
                        float dx = x + 0.5f - olhoX;
                        float dy = y + 0.5f - olhoY;
                        float dz = z + 0.5f - olhoZ;

                        lista[n].x = x;
                        lista[n].y = y;
                        lista[n].z = z;
                        lista[n].distancia = dx * dx + dy * dy + dz * dz;
                        n++;
                    }
                }
    }

    qsort(lista, n, sizeof(BlocoTransparente), maisDistantePrimeiro);
    return n;
}

/* ------------------------------------------------------------------ */
/* Passada 3: mistura proporcional ao alfa,                           */
/*                                                                    */
/*   cor = alfa x nova + (1 - alfa) x existente                       */
/*                                                                    */
/* (glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA)). A escrita no  */
/* buffer de profundidade fica desligada (glDepthMask), para um bloco */
/* transparente não esconder o que está atrás dele; o TESTE de        */
/* profundidade continua ligado, para o vidro atrás de uma montanha   */
/* continuar escondido. Ao final, a escrita volta.                    */
/* ------------------------------------------------------------------ */

/* Semana 11: uma fila só para tudo o que é semitransparente e não é a
   superfície da água: blocos (vidro, e a água sem shader), partículas e
   a fogueira, ordenados pela profundidade do centro no espaço da câmera,
   do mais distante ao mais próximo. A superfície da água com shader vem
   antes, pelas listas de cada pedaço (desenhaAgua): ordená-la célula a
   célula, com milhares de células no mundo sem borda, custaria caro.
   Centros são uma aproximação para superfícies que se cruzam. */

typedef struct { float profundidade; int tipo, x, y, z, indice; } ItemTransparente;

static BlocoTransparente transparentes[MAX_TRANSPARENTES];
static ItemTransparente filaTransparente[MAX_TRANSPARENTES + S11_CAPACIDADE + 1];

static int maisFundoPrimeiro(const void *a, const void *b)
{
    float da = ((const ItemTransparente *)a)->profundidade;
    float db = ((const ItemTransparente *)b)->profundidade;
    return (da < db) - (da > db);
}

/* distância à frente da câmera: -z no espaço da câmera */
static float profundidadeNaCamera(const GLfloat *m, float x, float y, float z)
{
    return -(m[2] * x + m[6] * y + m[10] * z + m[14]);
}

void desenhaTransparentes(void)
{
    float olhoX, olhoY, olhoZ, px, py, pz;
    GLfloat m[16];
    int n, i, total = 0;

    glGetFloatv(GL_MODELVIEW_MATRIX, m);
    posicaoDoOlho(&olhoX, &olhoY, &olhoZ);
    n = listaTransparentes(olhoX, olhoY, olhoZ, transparentes);

    for (i = 0; i < n; i++) {
        ItemTransparente *q = &filaTransparente[total++];
        q->tipo = FILA_BLOCO;
        q->x = transparentes[i].x; q->y = transparentes[i].y; q->z = transparentes[i].z;
        q->profundidade = profundidadeNaCamera(m, q->x + .5f, q->y + .5f, q->z + .5f);
    }
    for (i = 0; i < S11_CAPACIDADE; i++)
        if (s11_posicao_transparente(i, &px, &py, &pz)) {
            ItemTransparente *q = &filaTransparente[total++];
            q->tipo = FILA_PARTICULA;
            q->indice = i;
            q->profundidade = profundidadeNaCamera(m, px, py, pz);
        }
    if (render.shadersDisponiveis && render.programaFogo) {
        ItemTransparente *q = &filaTransparente[total++];
        q->tipo = FILA_FOGUEIRA;
        q->profundidade = profundidadeNaCamera(m, 10.5f,
                              (float)alturaDoTerreno(10, 10) + 1.8f, 10.5f);
    }
    qsort(filaTransparente, total, sizeof filaTransparente[0], maisFundoPrimeiro);

    glPushAttrib(GL_ENABLE_BIT | GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT |
                 GL_CURRENT_BIT | GL_TEXTURE_BIT);
    for (i = 0; i < total; i++) {
        ItemTransparente *q = &filaTransparente[i];

        glEnable(GL_BLEND);
        glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
        glDepthMask(GL_FALSE);
        if (q->tipo == FILA_BLOCO)
            blocoEm(blocoNoMundo(q->x, q->y, q->z), q->x, q->y, q->z);
        else if (q->tipo == FILA_PARTICULA)
            s11_draw_transparente(q->indice);
        else
            desenhaFogo();
    }
    glPopAttrib();
}

/* Uma peça do boneco: caixa com o canto mínimo em (x, y, z) do sistema
   local atual e as medidas dadas */
void caixa(int tipo, float x, float y, float z,
           float largura, float altura, float profundidade)
{
    glPushMatrix();
    glTranslatef(x, y, z);
    glScalef(largura, altura, profundidade);
    desenhaBloco(tipo, 1.0f, TODAS_FACES);
    glPopMatrix();
}

/* Braço ou perna pendurado na articulação (x, y), girado 'angulo' graus
   em torno do eixo x (positivo: para a frente). A parte de cima tem a
   cor tipoCima; os últimos alturaBaixo, a cor tipoBaixo. */
void membro(float x, float y, float angulo, float largura,
            int tipoCima, int tipoBaixo, float alturaBaixo)
{
    float meiaLargura = largura / 2.0f;
    float meiaProf = PROFUNDIDADE_CORPO / 2.0f;
    float alturaCima = COMPRIMENTO_MEMBRO - alturaBaixo;

    glPushMatrix();
    glTranslatef(x, y, 0.0f);                   /* 3. até a articulação */
    glRotatef(angulo, 1.0f, 0.0f, 0.0f);        /* 2. gira em torno dela */
    caixa(tipoCima,  -meiaLargura, -alturaCima, -meiaProf,       /* 1. pendurado */
          largura, alturaCima, PROFUNDIDADE_CORPO);
    caixa(tipoBaixo, -meiaLargura, -COMPRIMENTO_MEMBRO, -meiaProf,
          largura, alturaBaixo, PROFUNDIDADE_CORPO);
    glPopMatrix();
}
