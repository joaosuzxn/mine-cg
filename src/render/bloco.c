#include "jogo.h"
#include "render/bloco.h"
#include "render/texturas.h"
#include "mundo/mundo.h"
#include "mundo/geracao.h"
#include "mundo/cerca.h"
#include "mundo/tocha.h"
#include "render/render.h"
#include "render/iluminacao.h"
#include "mundo/luz.h"
#include <math.h>

/* ================================================================== */
/* BLOCO                                                              */
/*                                                                    */
/* Como cada tipo de bloco aparece: a cor e a célula do atlas de cada */
/* face, quais faces ficam ocultas por um vizinho opaco e o desenho   */
/* do cubo. É a base de tudo que o render desenha.                    */
/* ================================================================== */

/* ------------------------------------------------------------------ */
/* Células por face (atlas)                                           */
/* Cada face de bloco tem a aparência de uma célula do atlas. A       */
/* maioria dos blocos usa a mesma célula nas 6 faces; a grama e o     */
/* tronco usam uma no topo, outra nas laterais e outra na base:       */
/*                                                                    */
/*   bloco    topo         laterais        base                       */
/*   GRAMA    grama topo   grama lateral   terra                      */
/*   TRONCO   anéis        casca           anéis                      */
/*                                                                    */
/* face é um dos bits FACE_ (ver desenhaBloco). Nuvem e personagem    */
/* não têm célula: devolvem SEM_TEXTURA e ficam com cor sólida.       */
/* ------------------------------------------------------------------ */

int celulaDaFace(int tipo, int face)
{
    switch (tipo) {
        case GRAMA:
            if (face == FACE_TOPO) return CEL_GRAMA_TOPO;
            if (face == FACE_BASE) return CEL_TERRA;
            return CEL_GRAMA_LADO;
        case TRONCO:
            if (face == FACE_TOPO || face == FACE_BASE) return CEL_ANEIS;
            return CEL_CASCA;
        case GRAMA_ROSA:
            if (face == FACE_TOPO) return CEL_GRAMA_ROSA_TOPO;
            if (face == FACE_BASE) return CEL_TERRA;
            return CEL_GRAMA_ROSA_LADO;
        case FOLHA_ROSA: return CEL_FOLHA_ROSA;
        case AREIA_ROSA: return CEL_AREIA_ROSA;
        case PETALAS: return CEL_PETALAS;
        case FITA:   return CEL_FITA;
        case PINCEL:  return CEL_PINCEL;
        case PLASTICO_ROSA: return CEL_PLASTICO;
        case DOURADO:       return CEL_DOURADO;
        case BASTAO:        return CEL_BASTAO;
        case MOEDOR:        return face == FACE_TOPO ? CEL_MOEDOR_TOPO : CEL_MOEDOR_LADO;
        case ESTEIRA:       return CEL_ESTEIRA;
        case PAPOULA:   return CEL_PAPOULA;
        case MARGARIDA: return CEL_MARGARIDA;
        case CAPIM:     return CEL_CAPIM;
        case TERRA: return CEL_TERRA;
        case PEDRA: return CEL_PEDRA;
        case FOLHA: return CEL_FOLHA;
        case AGUA:  return CEL_AGUA;
        case VIDRO: return CEL_VIDRO;
        case AREIA: return CEL_AREIA;
        case NEVE:  return CEL_NEVE;
        case MINERIO_DIAMANTE: return CEL_DIAMANTE;
        case TERRACOTA:        return CEL_TERRACOTA;
        case OBSIDIANA:        return CEL_OBSIDIANA;
        case CHAPEU_COGUMELO:  return CEL_CHAPEU;
        case CAULE_COGUMELO:   return CEL_CAULE;
        case CERCA:            return CEL_CERCA;
        case TOCHA: case TOCHA_NORTE: case TOCHA_SUL:
        case TOCHA_LESTE: case TOCHA_OESTE: return CEL_TOCHA;
        default:    return SEM_TEXTURA;
    }
}

/* ------------------------------------------------------------------ */
/* Do índice da célula às coordenadas de textura (s, t).              */
/* Em um atlas de N x N células, a célula i fica na coluna i % N e na */
/* linha i / N (divisão inteira), começa em (s0, t0) e mede 1/N em    */
/* cada direção:                                                      */
/*                                                                    */
/*   s0 = coluna / N      t0 = linha / N      lado = 1 / N            */
/*                                                                    */
/* Exemplo, folha (i = 6, N = 4): coluna 2, linha 1, s de 0,50 a      */
/* 0,75 e t de 0,25 a 0,50.                                           */
/* ------------------------------------------------------------------ */

void coordenadasDaCelula(int celula, float *s0, float *t0, float *lado)
{
    *lado = 1.0f / CELULAS_POR_LADO;
    *s0 = (celula % CELULAS_POR_LADO) * *lado;
    *t0 = (celula / CELULAS_POR_LADO) * *lado;
}

/* ------------------------------------------------------------------ */
/* Planta: o que é desenhado em planos (ou deitado, a pétala),        */
/* atravessável, sem face de cubo e sem esconder nada. É tudo que     */
/* antes se dizia "== PLANTA": a flor, as três do WePinky e as três da */
/* grama (papoula, margarida e capim).                                */
/* ------------------------------------------------------------------ */

int ehPlanta(int tipo)
{
    return tipo == PLANTA || tipo == PETALAS || tipo == FITA || tipo == PINCEL ||
           tipo == PAPOULA || tipo == MARGARIDA || tipo == CAPIM;
}

/* ------------------------------------------------------------------ */
/* Transparência: dois casos distintos                                */
/*   recorte            só as folhas e as plantas: cada texel é       */
/*                      totalmente opaco ou totalmente transparente   */
/*   semitransparência  vidro e água: a cor do bloco é misturada à    */
/*                      cor do que está atrás, na proporção do alfa   */
/* O resto é opaco. Cada caso é desenhado numa passada própria.       */
/* ------------------------------------------------------------------ */

int passadaDoBloco(int tipo)
{
    if (tipo == FOLHA || tipo == FOLHA_ROSA || ehPlanta(tipo))
        return PASSADA_RECORTE;

    if (tipo == VIDRO || tipo == AGUA)
        return PASSADA_TRANSLUCIDA;

    return PASSADA_OPACA;
}

/* 1 se o bloco esconde por completo o que está atrás dele. A cerca é
   desenhada na passada opaca (madeira cheia), mas é a exceção: poste e
   travessas deixam vãos, então ela não esconde a face do vizinho.
   A tocha é um palito: também não esconde nada e deixa a luz passar. */
int blocoOpaco(int tipo)
{
    if (tipo == CERCA || ehTocha(tipo)) return 0;
    return tipo != VAZIO && passadaDoBloco(tipo) == PASSADA_OPACA;
}

/* ------------------------------------------------------------------ */
/* Faces ocultas: uma face encostada num bloco opaco nunca aparece,   */
/* então nem é desenhada. Através do vidro, da água e das folhas, a   */
/* face do vizinho fica à mostra e precisa ser desenhada:             */
/*                                                                    */
/*   face de...     encostada em...          desenhar?                */
/*   qualquer       bloco opaco              não, continua oculta     */
/*   qualquer       vazio, vidro, água,      sim                      */
/*                  folha, cerca (a cerca deixa vãos)                 */
/*   água           água                     não (exceção)            */
/*   vidro          vidro                    não (exceção)            */
/*                                                                    */
/* As exceções evitam as paredes internas de um mar ou de uma janela  */
/* feitos de vários blocos. Entre folhas a face continua: pelos       */
/* vazados se vê o interior da copa. Fora do mundo conta como vazio   */
/* (blocoNoMundo), para as bordas do terreno aparecerem.              */
/* ------------------------------------------------------------------ */

int faceVisivel(int tipo, int vizinho)
{
    if (blocoOpaco(vizinho)) return 0;
    if (vizinho == tipo && (tipo == AGUA || tipo == VIDRO)) return 0;
    return 1;
}

/* As faces do bloco em (x, y, z) que precisam ser desenhadas, como
   soma de bits FACE_, olhando o vizinho de cada lado */
int facesVisiveis(int x, int y, int z)
{
    int tipo = blocoNoMundo(x, y, z);
    int faces = 0;

    if (faceVisivel(tipo, blocoNoMundo(x, y, z + 1))) faces |= FACE_FRENTE;
    if (faceVisivel(tipo, blocoNoMundo(x, y, z - 1))) faces |= FACE_TRAS;
    if (faceVisivel(tipo, blocoNoMundo(x + 1, y, z))) faces |= FACE_DIREITA;
    if (faceVisivel(tipo, blocoNoMundo(x - 1, y, z))) faces |= FACE_ESQUERDA;
    if (faceVisivel(tipo, blocoNoMundo(x, y + 1, z))) faces |= FACE_TOPO;
    if (faceVisivel(tipo, blocoNoMundo(x, y - 1, z))) faces |= FACE_BASE;
    return faces;
}

/* ------------------------------------------------------------------ */
/* Cores sólidas: só para o que não tem textura (nuvem e as partes do */
/* personagem). Escolhe a cor de UMA face a partir de:                */
/*   tipo    qual peça é, define a cor base                           */
/*   brilho  parâmetro mantido por compatibilidade com a função antiga */
/*   tom     pequena variação entre blocos vizinhos (xadrez), para    */
/*           dar para enxergar os blocos de uma nuvem                 */
/* A iluminação real substitui o antigo brilho manual por face.       */
/* ------------------------------------------------------------------ */

void corDaFace(int tipo, float brilho, float tom)
{
    float r, g, b;                          /* vermelho, verde, azul, de 0 a 1 */

    switch (tipo) {
        case NUVEM:   r = 1.00f; g = 1.00f; b = 1.00f; break;
        case PELE:    r = 0.80f; g = 0.60f; b = 0.47f; break;   /* personagem: */
        case CABELO:  r = 0.30f; g = 0.20f; b = 0.12f; break;
        case CAMISA:  r = 0.00f; g = 0.62f; b = 0.66f; break;
        case CALCA:   r = 0.22f; g = 0.22f; b = 0.55f; break;
        case SAPATO:  r = 0.35f; g = 0.35f; b = 0.35f; break;
        case OLHO_BRANCO: r = 0.95f; g = 0.95f; b = 0.95f; break;
        case OLHO:    r = 0.30f; g = 0.25f; b = 0.65f; break;
        case ZUMBI_PELE:   r = 0.30f; g = 0.55f; b = 0.25f; break;  /* inimigo: */
        case ZUMBI_CAMISA: r = 0.15f; g = 0.35f; b = 0.45f; break;
        case ZUMBI_CALCA:  r = 0.25f; g = 0.20f; b = 0.45f; break;
        case ZUMBI_DANO:   r = 0.90f; g = 0.15f; b = 0.15f; break;
        case EXPLOSIVO_CORPO: r = 0.28f; g = 0.29f; b = 0.32f; break;  /* explosivo: cinza-chumbo */
        case EXPLOSIVO_FAIXA: r = 0.70f; g = 0.12f; b = 0.12f; break;  /* e faixa vermelha */
        case ARQUEIRO_OSSO:   r = 0.88f; g = 0.86f; b = 0.78f; break;  /* arqueiro: branco-osso */
        case BATOM_CERA:      r = 0.86f; g = 0.08f; b = 0.24f; break;  /* batom: cera vermelha */
        case BATOM_ESTOJO:    r = 0.16f; g = 0.10f; b = 0.14f; break;  /* estojo quase preto */
        case BATOM_OLHO:     r = 0.95f; g = 0.82f; b = 0.12f; break;  /* olho amarelo */
        case FRASCO_ROSA:     r = 1.00f; g = 0.55f; b = 0.76f; break;  /* perfuminho */
        case FRASCO_ESCURO:   r = 0.72f; g = 0.14f; b = 0.42f; break;
        case FRASCO_PUPILA:   r = 0.12f; g = 0.05f; b = 0.10f; break;
        case COR_DOURADA:     r = 0.93f; g = 0.73f; b = 0.28f; break;
        case COR_METAL:       r = 0.74f; g = 0.78f; b = 0.83f; break;  /* ferramentas: aço */
        case COR_FERROLHO:    r = 0.11f; g = 0.11f; b = 0.13f; break;  /* glock */
        case COR_POLIMERO:    r = 0.22f; g = 0.22f; b = 0.24f; break;
        case COR_CABO:        r = 0.45f; g = 0.30f; b = 0.16f; break;  /* e madeira */
        default:     r = 1.00f; g = 0.00f; b = 1.00f; break;   /* rosa = tipo desconhecido */
    }

    (void)brilho; /* a iluminação real substitui o brilho manual por face */
    glColor3f(r * tom, g * tom, b * tom);
}

/* ------------------------------------------------------------------ */
/* Um bloco: cubo de lado 1, do canto (0,0,0) ao canto (1,1,1).       */
/* São 6 faces, cada uma um GL_QUADS de 4 vértices, descritas na      */
/* tabela abaixo. Os vértices de cada face estão em sentido           */
/* anti-horário quando vistos de fora do cubo, começando pelo canto   */
/* de baixo à esquerda. É assim que o OpenGL sabe qual lado da face é */
/* a frente, e o GL_CULL_FACE pode pular as faces viradas de costas   */
/* para a câmera (semanas 2 e 3).                                     */
/*                                                                    */
/* faces diz quais faces desenhar (soma de bits FACE_): blocoEm()     */
/* pula as que um vizinho esconde; o personagem pede TODAS_FACES.     */
/*                                                                    */
/* Iluminação: cada face informa sua normal geométrica. O pipeline    */
/* fixo calcula a intensidade a partir da normal e da fonte de luz.   */
/*                                                                    */
/* Textura: antes de cada glVertex3f vai um glTexCoord2f, com o canto */
/* correspondente da célula da face. A coordenada de textura é estado */
/* corrente aplicado ao próximo vértice, como a cor. Com GL_MODULATE, */
/* cor final = texel x cor iluminada do vértice. O vértice recebe    */
/* branco para preservar a cor original do atlas sob a iluminação.   */
/* A primeira linha do arquivo de imagem corresponde a t = 0, então o */
/* alto da célula é t0 e o pé é t0 + lado: invertido em relação ao y  */
/* da face (t' = 1 - t). Sem isso a grama ficaria embaixo da lateral. */
/* ------------------------------------------------------------------ */

static const int bitDaFace[6] = {
    FACE_FRENTE, FACE_TRAS, FACE_DIREITA, FACE_ESQUERDA, FACE_TOPO, FACE_BASE
};

static const float normaisDaFace[6][3] = {
    { 0.0f, 0.0f, 1.0f },   /* frente */
    { 0.0f, 0.0f,-1.0f },   /* trás */
    { 1.0f, 0.0f, 0.0f },   /* direita */
    {-1.0f, 0.0f, 0.0f },   /* esquerda */
    { 0.0f, 1.0f, 0.0f },   /* topo */
    { 0.0f,-1.0f, 0.0f }    /* base */
};

static const float verticesDaFace[6][4][3] = {
    { {0,0,1}, {1,0,1}, {1,1,1}, {0,1,1} },     /* frente (z = 1) */
    { {1,0,0}, {0,0,0}, {0,1,0}, {1,1,0} },     /* trás (z = 0) */
    { {1,0,1}, {1,0,0}, {1,1,0}, {1,1,1} },     /* direita (x = 1) */
    { {0,0,0}, {0,0,1}, {0,1,1}, {0,1,0} },     /* esquerda (x = 0) */
    { {0,1,1}, {1,1,1}, {1,1,0}, {0,1,0} },     /* topo (y = 1) */
    { {0,0,0}, {1,0,0}, {1,0,1}, {0,0,1} },     /* base (y = 0) */
};

/* Água sem shader (ou sem listas): no WePinky a cor do bloco puxa para o rosa
   do perfume, pelo fator da coluna. Com GL_MODULATE o alfa final é o do
   texel (ALFA_AGUA) vezes o do vértice, então ele não passa de 0,6.
   Fora do WePinky, branco e alfa 1, como antes. */
static void corDaAguaTurva(int x, int z)
{
    float f = fatorWepinky(x, z);

    glColor4f(1.0f, 1.0f - 0.55f * f, 1.0f - 0.35f * f, 1.0f);
}

/* O tipo se desenha com textura (e não com cor sólida)? É o que decide se ele
   entra no modo de luz das tochas, que só serve a quem tem textura. */
int tipoTexturizado(int tipo)
{
    int tipoProcedural = render.usaTexturasProcedurais ? texturaDoBloco(tipo) : -1;
    return (tipoProcedural >= 0) || (celulaDaFace(tipo, FACE_TOPO) != SEM_TEXTURA);
}

/* Estado de um tipo de bloco: material e textura. Separado das faces
   para que o desenho de um pedaço (gravaListas) troque de estado uma
   vez por TIPO, e não uma vez por bloco. */
void estadoDoBloco(int tipo)
{
    int tipoProcedural = render.usaTexturasProcedurais ? texturaDoBloco(tipo) : -1;
    int texturizado = tipoTexturizado(tipo);

    aplicaMaterial(tipo);
    if (tipoProcedural >= 0) {
        glEnable(GL_TEXTURE_2D);
        glBindTexture(GL_TEXTURE_2D, render.texturasBlocos[tipoProcedural]);
    } else if (texturizado) {
        glEnable(GL_TEXTURE_2D);
        glBindTexture(GL_TEXTURE_2D, render.atlas);
    } else glDisable(GL_TEXTURE_2D);
}

/* Cor da luz num vértice de face (só com luz.ativa). A face olha para a célula
   de fora; o canto (c = 0 ou 1 em cada eixo) tem duas laterais nessa célula
   de fora e uma diagonal, e mediaDoCanto faz a média das quatro. A célula de
   quem se desenha é luz.origem + floorf(o): no agrupado o é a posição no
   mundo, em blocoEm o fica 0 e a origem é o próprio bloco. */
static void corDoVertice(int f, const float *c, float ox, float oy, float oz, float rgb[3])
{
    int cel[3] = { luz.origem[0] + (int)floorf(ox), luz.origem[1] + (int)floorf(oy),
                   luz.origem[2] + (int)floorf(oz) };
    int n[3] = { (int)normaisDaFace[f][0], (int)normaisDaFace[f][1], (int)normaisDaFace[f][2] };
    int eixo = n[0] ? 0 : (n[1] ? 1 : 2);
    int t1 = (eixo + 1) % 3, t2 = (eixo + 2) % 3;
    int s1 = c[t1] > 0.5f ? 1 : -1, s2 = c[t2] > 0.5f ? 1 : -1;
    int fx = cel[0] + n[0], fy = cel[1] + n[1], fz = cel[2] + n[2];   /* fora da face */
    int p[3], q[3], d[3];
    int a, b, cc, dd;

    p[0] = fx; p[1] = fy; p[2] = fz; p[t1] += s1;
    q[0] = fx; q[1] = fy; q[2] = fz; q[t2] += s2;
    d[0] = fx; d[1] = fy; d[2] = fz; d[t1] += s1; d[t2] += s2;
    a  = nivelBrutoDeLuz(fx, fy, fz);
    b  = nivelBrutoDeLuz(p[0], p[1], p[2]);
    cc = nivelBrutoDeLuz(q[0], q[1], q[2]);
    dd = nivelBrutoDeLuz(d[0], d[1], d[2]);
    corDaLuz(mediaDoCanto(a, b, cc, dd), rgb);
}

/* Cor única de uma célula (cerca e tocha, que não têm faces de cubo) */
static void corDaCelula(float ox, float oy, float oz, float rgb[3])
{
    corDaLuz((float)nivelDeLuz(luz.origem[0] + (int)floorf(ox), luz.origem[1] + (int)floorf(oy),
                               luz.origem[2] + (int)floorf(oz)), rgb);
}

/* As faces pedidas do cubo, deslocado de (ox, oy, oz). Só vértices:
   precisa estar entre glBegin(GL_QUADS) e glEnd. */
void facesDoBloco(int tipo, float tom, int faces,
                  float ox, float oy, float oz)
{
    int tipoProcedural = render.usaTexturasProcedurais ? texturaDoBloco(tipo) : -1;
    int texturizado = tipoTexturizado(tipo);
    int f, v;

    if (tipo == FOLHA || tipo == FOLHA_ROSA) {   /* para o shader do vento */
        pesoDoVento(VENTO_FOLHA, luz.ativa);
        origemDoVento((float)luz.origem[0], (float)luz.origem[1], (float)luz.origem[2]);
    }
    for (f = 0; f < 6; f++) {
        if (!(faces & bitDaFace[f])) continue;
        glNormal3f(normaisDaFace[f][0], normaisDaFace[f][1],
                   normaisDaFace[f][2]);

        if (texturizado) {
            float s[4], t[4];
            if (tipoProcedural >= 0) {
                s[0]=0; s[1]=1; s[2]=1; s[3]=0;
                t[0]=1; t[1]=1; t[2]=0; t[3]=0;
            } else {
                float s0, t0, lado;
                coordenadasDaCelula(celulaDaFace(tipo, bitDaFace[f]), &s0, &t0, &lado);
                s[0]=s0; s[1]=s0+lado; s[2]=s0+lado; s[3]=s0;
                t[0]=t0+lado; t[1]=t0+lado; t[2]=t0; t[3]=t0;
            }
            if (!luz.ativa) {
                if (tipo == AGUA) corDaAguaTurva(luz.origem[0] + (int)floorf(ox),
                                                 luz.origem[2] + (int)floorf(oz));
                else glColor3f(1.0f, 1.0f, 1.0f);
            }
            for (v = 0; v < 4; v++) {
                if (luz.ativa) {            /* a cor é a emissão: luz por vértice */
                    float rgb[3];
                    corDoVertice(f, verticesDaFace[f][v], ox, oy, oz, rgb);
                    glColor3f(rgb[0], rgb[1], rgb[2]);
                }
                glTexCoord2f(s[v], t[v]);
                glVertex3f(ox + verticesDaFace[f][v][0], oy + verticesDaFace[f][v][1],
                           oz + verticesDaFace[f][v][2]);
            }
        } else {
            corDaFace(tipo, 1.0f, tom);
            for (v = 0; v < 4; v++)
                glVertex3f(ox + verticesDaFace[f][v][0], oy + verticesDaFace[f][v][1],
                           oz + verticesDaFace[f][v][2]);
        }
    }
}

/* ------------------------------------------------------------------ */
/* A cerca: não é um cubo, é um poste e, para cada vizinho ligado, duas */
/* travessas (as caixas de caixasDeDesenhoDaCerca). Cada caixa tem as   */
/* 6 faces do cubo, ajustadas ao tamanho dela, com os mesmos vértices   */
/* em sentido anti-horário. A textura vem da POSIÇÃO no bloco: o par    */
/* (u, v) de cada vértice, de 0 a 1 no plano da face, escolhe o ponto   */
/* da célula. Assim o poste e as travessas mostram o pedaço certo da    */
/* tábua em vez de uma célula esticada em cada caixa.                   */
/* Só vértices, como facesDoBloco: entre glBegin(GL_QUADS) e glEnd.     */
/* ------------------------------------------------------------------ */

void facesDaCerca(int ligacoes, float ox, float oy, float oz)
{
    CaixaCerca caixas[MAX_CAIXAS_CERCA];
    int n = caixasDeDesenhoDaCerca(ligacoes, caixas);
    int tipoProcedural = render.usaTexturasProcedurais ? texturaDoBloco(CERCA) : -1;
    float s0 = 0.0f, t0 = 0.0f, lado = 1.0f;   /* 0, 0, 1: modo procedural, a textura toda */
    int i, f, v;

    if (tipoProcedural < 0)
        coordenadasDaCelula(CEL_CERCA, &s0, &t0, &lado);   /* atlas: só a célula da cerca */

    if (luz.ativa) {                        /* uma cor só: a luz da própria célula */
        float rgb[3];
        corDaCelula(ox, oy, oz, rgb);
        glColor3f(rgb[0], rgb[1], rgb[2]);
    } else glColor3f(1.0f, 1.0f, 1.0f);
    for (i = 0; i < n; i++) {
        const CaixaCerca *c = &caixas[i];

        for (f = 0; f < 6; f++) {
            /* a face da travessa encostada no poste fica dentro dele. O poste é
               sempre a caixa 0 de caixasDeDesenhoDaCerca, e o == é exato: a caixa
               guarda as mesmas constantes CERCA_POSTE_*, sem conta no meio */
            if (i > 0) {
                if (f == 3 && c->min[0] == CERCA_POSTE_MAX) continue;   /* esquerda */
                if (f == 2 && c->max[0] == CERCA_POSTE_MIN) continue;   /* direita */
                if (f == 1 && c->min[2] == CERCA_POSTE_MAX) continue;   /* trás */
                if (f == 0 && c->max[2] == CERCA_POSTE_MIN) continue;   /* frente */
            }
            glNormal3f(normaisDaFace[f][0], normaisDaFace[f][1], normaisDaFace[f][2]);
            for (v = 0; v < 4; v++) {
                float p[3], u, w;
                int e;
                for (e = 0; e < 3; e++)             /* canto 0 ou 1 -> min ou max */
                    p[e] = verticesDaFace[f][v][e] ? c->max[e] : c->min[e];
                if (f < 2)       { u = p[0]; w = p[1]; }    /* frente e trás: x e y */
                else if (f < 4)  { u = p[2]; w = p[1]; }    /* laterais: z e y */
                else             { u = p[0]; w = p[2]; }    /* topo e base: x e z */
                glTexCoord2f(s0 + u * lado, t0 + (1.0f - w) * lado);
                glVertex3f(ox + p[0], oy + p[1], oz + p[2]);
            }
        }
    }
}

/* ------------------------------------------------------------------ */
/* A tocha: um palito (caixa de TOCHA_MEIO_LADO * 2 de lado) feito das  */
/* mesmas 6 faces do cubo. Em pé, no meio da célula; na parede, sai do  */
/* apoio inclinado para fora. Como vive dentro do glBegin do pedaço,    */
/* não há glRotatef: cada vértice e cada normal são girados na mão:     */
/*   1. a inclinação, no plano (x, y), escrita para a tocha de LESTE    */
/*      (apoio em x = 0, inclinada para +x);                            */
/*   2. uma volta em torno do eixo y pelo centro da célula, que leva a  */
/*      tocha de LESTE para as outras três paredes (a volta mantém o    */
/*      sentido anti-horário das faces; um espelho o inverteria).       */
/* A textura vem da posição no palito, como na cerca: largura -> s,     */
/* altura -> t. A ponta do palito (chama) é o alto da célula.           */
/* ------------------------------------------------------------------ */

void facesDaTocha(int tipo, float ox, float oy, float oz)
{
    int parede = (tipo != TOCHA);
    float seno = parede ? TOCHA_SEN : 0.0f, cosseno = parede ? TOCHA_COS : 1.0f;
    /* centro da base do palito, antes da volta: na parede, o canto de baixo
       do lado do apoio toca x = 0 */
    float bx = parede ? TOCHA_MEIO_LADO * cosseno : 0.5f;
    float by = parede ? TOCHA_BASE_PAREDE : 0.0f;
    float w = TOCHA_MEIO_LADO;
    float s0, t0, lado;
    int f, v;

    coordenadasDaCelula(CEL_TOCHA, &s0, &t0, &lado);
    if (luz.ativa) {                        /* a tocha fica em 14 e brilha de noite */
        float rgb[3];
        corDaCelula(ox, oy, oz, rgb);
        glColor3f(rgb[0], rgb[1], rgb[2]);
    } else glColor3f(1.0f, 1.0f, 1.0f);
    for (f = 0; f < 6; f++) {
        float n[3], nx, ny;
        int e;
        for (e = 0; e < 3; e++) n[e] = normaisDaFace[f][e];
        nx = n[0] * cosseno + n[1] * seno;     /* 1. inclina a normal */
        ny = n[1] * cosseno - n[0] * seno;
        n[0] = nx; n[1] = ny;
        switch (tipo) {                             /* 2. volta em torno de y */
            case TOCHA_SUL:   nx = -n[2]; n[2] =  n[0]; n[0] = nx; break;
            case TOCHA_NORTE: nx =  n[2]; n[2] = -n[0]; n[0] = nx; break;
            case TOCHA_OESTE: n[0] = -n[0]; n[2] = -n[2]; break;
            default: break;
        }
        glNormal3f(n[0], n[1], n[2]);
        for (v = 0; v < 4; v++) {
            const float *c = verticesDaFace[f][v];
            float a = c[0] ? w : -w;                /* largura (x local) */
            float h = c[1] ? TOCHA_ALTURA : 0.0f;   /* altura ao longo do palito */
            float lz = c[2] ? 0.5f + w : 0.5f - w;
            float px = bx + h * seno + a * cosseno;
            float py = by + h * cosseno - a * seno;
            float pz = lz, dx, dz, u, t;

            if (f == 4)      { u = 0.5f + a; t = TOCHA_ALTURA - 0.03125f; }   /* topo: a chama */
            else if (f == 5) { u = 0.5f + a; t = 0.03125f; }                 /* base: o cabo */
            else             { u = 0.5f + (f < 2 ? a : lz - 0.5f); t = h; }
            glTexCoord2f(s0 + u * lado, t0 + (1.0f - t) * lado);

            dx = px - 0.5f; dz = pz - 0.5f;
            switch (tipo) {
                case TOCHA_SUL:   px = 0.5f - dz; pz = 0.5f + dx; break;
                case TOCHA_NORTE: px = 0.5f + dz; pz = 0.5f - dx; break;
                case TOCHA_OESTE: px = 0.5f - dx; pz = 0.5f - dz; break;
                default: break;
            }
            glVertex3f(ox + px, oy + py, oz + pz);
        }
    }
}

void desenhaBloco(int tipo, float tom, int faces)
{
    int comLuz;

    estadoDoBloco(tipo);
    comLuz = luz.ativa && tipoTexturizado(tipo);    /* só no desenho do terreno sem listas */
    if (comLuz) ligaLuzDasTochas();

    glBegin(GL_QUADS);
    if (ehTocha(tipo)) {                    /* fora do mundo: a tocha em pé  */
        facesDaTocha(TOCHA, 0.0f, 0.0f, 0.0f);   /* (barra, catálogo, item solto) */
    } else if (tipo == CERCA) {             /* fora do mundo: sem vizinhos,   */
        facesDaCerca(LIGA_LESTE | LIGA_OESTE, 0.0f, 0.0f, 0.0f);   /* um trecho reto */
    } else {
        facesDoBloco(tipo, tom, faces, 0.0f, 0.0f, 0.0f);   /* a normal é estado
                                                               corrente: vale para
                                                               os 4 vértices */
    }
    glEnd();
    if (comLuz) desligaLuzDasTochas();
}


/* ------------------------------------------------------------------ */
/* Instância (semana 3): desenha um bloco do tipo pedido na posição   */
/* (x, y, z) do mundo. Todos os blocos da cena acabam aqui.           */
/*                                                                    */
/*   glPushMatrix   guarda a transformação atual                      */
/*   glTranslatef   desloca a origem para (x, y, z)                   */
/*   desenhaBloco   desenha o cubo de sempre, agora na nova origem    */
/*   glPopMatrix    desfaz o deslocamento, para o próximo bloco       */
/*                  partir do mesmo ponto                             */
/*                                                                    */
/* Como o cubo tem lado 1 e as posições são inteiras, cada bloco      */
/* termina exatamente onde o vizinho começa: eles se encaixam numa    */
/* grade, sem buracos.                                                */
/* ------------------------------------------------------------------ */

void blocoEm(int tipo, int x, int y, int z)
{
    /* soma par: tom normal; soma ímpar: um pouco mais escuro (xadrez).
       Só vale para o que tem cor sólida: a textura já mostra onde cada
       bloco termina */
    float tom = (((x + y + z) & 1) == 0) ? 1.0f : 0.92f;   /* & 1: vale também
                                                              para negativos */
    int faces;

    if (tipo == CERCA) {                    /* a cerca tem formato próprio e é */
        estadoDoBloco(tipo);                /* sempre desenhada, sem faces     */
        if (luz.ativa) ligaLuzDasTochas();  /* escondidas por vizinho          */
        glBegin(GL_QUADS);
        facesDaCerca(ligacoesDaCerca(x, y, z), (float)x, (float)y, (float)z);
        glEnd();
        if (luz.ativa) desligaLuzDasTochas();
        return;
    }

    if (ehTocha(tipo)) {                    /* como a cerca: formato próprio, */
        estadoDoBloco(tipo);                /* sempre desenhada               */
        if (luz.ativa) ligaLuzDasTochas();
        glBegin(GL_QUADS);
        facesDaTocha(tipo, (float)x, (float)y, (float)z);
        glEnd();
        if (luz.ativa) desligaLuzDasTochas();
        return;
    }

    faces = facesVisiveis(x, y, z);         /* sem as que um vizinho esconde */
    if (faces == 0) return;                 /* bloco enterrado: nada a desenhar */

    glPushMatrix();
    glTranslatef((float)x, (float)y, (float)z);
    luz.origem[0] = x; luz.origem[1] = y; luz.origem[2] = z;   /* a posição do vértice é 0 + origem */
    desenhaBloco(tipo, tom, faces);
    luz.origem[0] = luz.origem[1] = luz.origem[2] = 0;
    glPopMatrix();
}
