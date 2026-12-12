#include "jogo.h"


/* Semana 11: áudio pela miniaudio, biblioteca de um arquivo só (domínio
   público ou MIT-0, https://github.com/mackron/miniaudio). Com
   -DS11_SEM_AUDIO o jogo compila sem ela: as funções abaixo só fingem
   que não há dispositivo de som, e as partículas continuam. */
#ifdef S11_SEM_AUDIO
#define MA_SUCCESS 0
#define MA_TRUE 1
#define MA_FALSE 0
typedef int ma_result;
typedef struct { int sem_audio; } ma_engine;
typedef struct { int sem_audio; } ma_sound;
static ma_result ma_engine_init(void *o, ma_engine *m) { (void)o; (void)m; return -1; }
static void ma_engine_uninit(ma_engine *m) { (void)m; }
static ma_result ma_engine_play_sound(ma_engine *m, const char *f, void *x) { (void)m; (void)f; (void)x; return -1; }
static ma_result ma_sound_init_from_file(ma_engine *m, const char *f, unsigned a, void *b, void *c, ma_sound *s) { (void)m; (void)f; (void)a; (void)b; (void)c; (void)s; return -1; }
static void ma_sound_set_looping(ma_sound *m, int b) { (void)m; (void)b; }
static void ma_sound_set_volume(ma_sound *m, float b) { (void)m; (void)b; }
static void ma_sound_set_spatialization_enabled(ma_sound *m, int b) { (void)m; (void)b; }
static void ma_sound_set_min_distance(ma_sound *m, float v) { (void)m; (void)v; }
static void ma_sound_set_max_distance(ma_sound *m, float v) { (void)m; (void)v; }
static void ma_sound_set_rolloff(ma_sound *m, float v) { (void)m; (void)v; }
static void ma_sound_set_position(ma_sound *m, float x, float y, float z) { (void)m; (void)x; (void)y; (void)z; }
static void ma_engine_listener_set_position(ma_engine *m, int i, float x, float y, float z) { (void)m; (void)i; (void)x; (void)y; (void)z; }
static void ma_engine_listener_set_direction(ma_engine *m, int i, float x, float y, float z) { (void)m; (void)i; (void)x; (void)y; (void)z; }
static ma_result ma_sound_start(ma_sound *m) { (void)m; return -1; }
static void ma_sound_uninit(ma_sound *m) { (void)m; }
#else
#include "miniaudio.h"
#endif

#include "declaracoes.h"


/* ================================================================== */
/* TEXTURAS E TRANSPARÊNCIA                                           */
/*                                                                    */
/* Tudo o que entrou com a aula de texturas e transparência, reunido  */
/* num lugar só, na ordem em que acontece:                            */
/*   1. atlas: leitura do PPM, canal alfa, envio à placa e filtro     */
/*   2. célula do atlas de cada face e suas coordenadas (s, t)        */
/*   3. passada de cada tipo de bloco e faces que um vizinho esconde  */
/*   4. casinha de vidro                                              */
/*   5. desenho da cena em três passadas                              */
/*   6. posição do olho, para ordenar os semitransparentes            */
/* desenhaBloco(), na seção MUNDO, usa as funções daqui para pôr a    */
/* textura em cada face.                                              */
/* ================================================================== */


/* ------------------------------------------------------------------ */
/* Leitura do atlas: PPM binário                                      */
/* Nenhuma das bibliotecas da disciplina lê arquivos de imagem. O PPM */
/* resolve com poucas linhas: um cabeçalho em texto seguido dos bytes */
/* de cor, R, G, B de cada pixel, linha por linha, de cima para baixo:*/
/*                                                                    */
/*   P6                                                               */
/*   64 64          largura e altura                                  */
/*   255            valor máximo de cada componente                   */
/*   RGB RGB RGB ...                                                  */
/*                                                                    */
/* O leitor assume um cabeçalho sem linhas de comentário (#), como o  */
/* do atlas.ppm. Devolve NULL se o arquivo não abrir ou               */
/* não for um P6 completo, com no máximo 4096 pixels de lado.        */
/* ------------------------------------------------------------------ */

unsigned char *lerPPM(const char *nome, int *l, int *a)
{
    FILE *f = fopen(nome, "rb");
    int max;

    if (f == NULL) return NULL;
    /* o teto nas medidas impede que a conta do malloc estoure com um
       cabeçalho absurdo; o atlas tem 64 x 64 */
    if (fscanf(f, "P6 %d %d %d", l, a, &max) != 3 || max != 255 ||
        *l <= 0 || *a <= 0 || *l > 4096 || *a > 4096) {
        fclose(f);
        return NULL;
    }
    fgetc(f);                               /* o espaço após o cabeçalho */

    unsigned char *rgb = malloc(3 * *l * *a);
    if (rgb != NULL && fread(rgb, 3, *l * *a, f) != (size_t)(*l * *a)) {
        free(rgb);                          /* arquivo cortado */
        rgb = NULL;
    }
    fclose(f);
    return rgb;
}

/* ------------------------------------------------------------------ */
/* RGB para RGBA: o canal alfa (a quarta componente da cor, presente  */
/* desde a semana 1) diz a opacidade de cada texel. O PPM não tem     */
/* alfa, então ele é decidido aqui:                                   */
/*   magenta (255, 0, 255)  alfa 0: a cor-chave, os vazados da folha  */
/*   células de vidro/água  alfa parcial (ALFA_VIDRO, ALFA_AGUA)      */
/*   o resto                alfa 255, opaco                           */
/* O texel transparente também recebe o verde da folha no lugar do    */
/* magenta: com GL_NEAREST não faz diferença, mas um filtro que faça  */
/* média com os vizinhos deixaria uma franja rosa nas bordas.         */
/* ------------------------------------------------------------------ */

unsigned char *converteRGBA(const unsigned char *rgb, int l, int a)
{
    unsigned char *rgba = malloc(4 * l * a);
    int i;

    for (i = 0; i < l * a; i++) {
        unsigned char r = rgb[3*i], g = rgb[3*i+1], b = rgb[3*i+2];
        int x = i % l, y = i / l;           /* coluna e linha do texel */
        int celula = (y / TAMANHO_CELULA) * CELULAS_POR_LADO + x / TAMANHO_CELULA;

        rgba[4*i]   = r;
        rgba[4*i+1] = g;
        rgba[4*i+2] = b;
        rgba[4*i+3] = 255;

        if (r == 255 && g == 0 && b == 255) {
            rgba[4*i] = 59; rgba[4*i+1] = 122; rgba[4*i+2] = 33;   /* verde da folha */
            rgba[4*i+3] = 0;
        }
        else if (celula == CEL_VIDRO) rgba[4*i+3] = ALFA_VIDRO;
        else if (celula == CEL_AGUA)  rgba[4*i+3] = ALFA_AGUA;

    }
    return rgba;
}

/* ------------------------------------------------------------------ */
/* Da imagem lida à textura ativa, uma vez só, na inicialização:      */
/*   glGenTextures   reserva um identificador de textura              */
/*   glBindTexture   torna essa textura parte do estado corrente,     */
/*                   como a cor corrente (semana 1)                   */
/*   glTexImage2D    copia os pixels RGBA para a placa de vídeo       */
/*   GL_NEAREST      o texel mais próximo: o visual pixelado; e sem   */
/*                   misturar células vizinhas do atlas nas arestas   */
/*   GL_MODULATE     cor final = textura x cor do vértice, para o     */
/*                   iluminação calculada pelo pipeline fixo           */
/* Como só existe essa textura, ela fica ativa o tempo todo: nenhum   */
/* bloco exige troca de textura entre um desenho e outro.             */
/* ------------------------------------------------------------------ */

GLuint atlas;

typedef struct {
    GLuint id;
    int largura;
    int altura;
} TexturaUI;

TexturaUI texturaLogo;
TexturaUI texturaSubtitulo;
TexturaUI texturaVersao;

void carregaAtlas(void)
{
    int l, a;
    unsigned char *rgb = lerPPM(ARQUIVO_ATLAS, &l, &a);

    if (rgb == NULL || l != CELULAS_POR_LADO * TAMANHO_CELULA ||
                       a != CELULAS_POR_LADO * TAMANHO_CELULA) {
        printf("Erro: não consegui ler %s (rode o jogo de dentro da pasta do projeto)\n",
               ARQUIVO_ATLAS);
        exit(1);
    }
    unsigned char *rgba = converteRGBA(rgb, l, a);

    glGenTextures(1, &atlas);
    glBindTexture(GL_TEXTURE_2D, atlas);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, l, a, 0, GL_RGBA, GL_UNSIGNED_BYTE, rgba);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
    glTexEnvi(GL_TEXTURE_ENV, GL_TEXTURE_ENV_MODE, GL_MODULATE);
    glEnable(GL_TEXTURE_2D);

    free(rgb);                              /* a placa de vídeo já tem a cópia */
    free(rgba);
}

/* ------------------------------------------------------------------ */
/* Texturas da interface                                              */
/* As imagens do menu ficam fora do atlas: são faixas largas, não     */
/* células 16 x 16 de blocos. O mesmo leitor PPM é reutilizado, mas   */
/* os pixels transparentes vêm como magenta e viram alfa zero; o      */
/* preto real das bordas permanece opaco.                              */
/* ------------------------------------------------------------------ */

static unsigned char *converteUIRGBA(const unsigned char *rgb, int l, int a)
{
    unsigned char *rgba = malloc(4 * l * a);
    int i;

    if (rgba == NULL) return NULL;
    for (i = 0; i < l * a; i++) {
        unsigned char r = rgb[3*i], g = rgb[3*i+1], b = rgb[3*i+2];
        rgba[4*i] = r;
        rgba[4*i+1] = g;
        rgba[4*i+2] = b;
        rgba[4*i+3] = (r == 255 && g == 0 && b == 255) ? 0 : 255;
    }
    return rgba;
}

static TexturaUI carregaUmaTexturaUI(const char *nome)
{
    TexturaUI resultado = { 0, 0, 0 };
    unsigned char *rgb, *rgba;

    rgb = lerPPM(nome, &resultado.largura, &resultado.altura);
    if (rgb == NULL) {
        printf("Erro: não consegui ler %s\n", nome);
        exit(1);
    }
    rgba = converteUIRGBA(rgb, resultado.largura, resultado.altura);
    free(rgb);
    if (rgba == NULL) {
        printf("Erro: memória insuficiente para %s\n", nome);
        exit(1);
    }

    glGenTextures(1, &resultado.id);
    glBindTexture(GL_TEXTURE_2D, resultado.id);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA,
                 resultado.largura, resultado.altura, 0,
                 GL_RGBA, GL_UNSIGNED_BYTE, rgba);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
    glTexEnvi(GL_TEXTURE_ENV, GL_TEXTURE_ENV_MODE, GL_MODULATE);
    free(rgba);
    return resultado;
}

void carregaTexturasUI(void)
{
    texturaLogo = carregaUmaTexturaUI("assets/ui/ui_logo.ppm");
    texturaSubtitulo = carregaUmaTexturaUI("assets/ui/ui_subtitulo.ppm");
    texturaVersao = carregaUmaTexturaUI("assets/ui/ui_versao.ppm");
}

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
        case TERRA: return CEL_TERRA;
        case PEDRA: return CEL_PEDRA;
        case FOLHA: return CEL_FOLHA;
        case AGUA:  return CEL_AGUA;
        case VIDRO: return CEL_VIDRO;
        case AREIA: return CEL_AREIA;
        case NEVE:  return CEL_NEVE;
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
/* Transparência: dois casos distintos                                */
/*   recorte            folhas: cada texel é totalmente opaco ou      */
/*                      totalmente transparente (os vazados)          */
/*   semitransparência  vidro e água: a cor do bloco é misturada à    */
/*                      cor do que está atrás, na proporção do alfa   */
/* O resto é opaco. Cada caso é desenhado numa passada própria.       */
/* ------------------------------------------------------------------ */

int passadaDoBloco(int tipo)
{
    if (tipo == FOLHA || tipo == PLANTA)
        return PASSADA_RECORTE;

    if (tipo == VIDRO || tipo == AGUA)
        return PASSADA_TRANSLUCIDA;

    return PASSADA_OPACA;
}

/* 1 se o bloco esconde por completo o que está atrás dele */
int blocoOpaco(int tipo)
{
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
/*                  folha                                             */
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
/* Casinha de vidro, oca, com 4 x 4 blocos de base e o canto em       */
/* (x, z). Serve para mostrar a semitransparência: de fora, vê-se o   */
/* terreno através dela; de dentro, o mundo em volta. Vista de cima,  */
/* em cada andar das paredes (V vidro, . vazio, P porta):             */
/*                                                                    */
/*   z           V  V  V  V                                           */
/*   z+1         V  .  .  V                                           */
/*   z+2         V  .  .  V                                           */
/*   z+3         V  P  V  V      parede virada para +z, para o        */
/*               x        x+3    personagem, que começa mais à frente */
/*                                                                    */
/* As paredes vão de chao+1 a chao+3 e o telhado, inteiro, fica em    */
/* chao+4. A porta tem 1 bloco de largura e 2 de altura, para o       */
/* personagem (1.8 de altura) passar.                                 */
/*                                                                    */
/* Semana 12: o terreno agora vem do ruído e não é plano. O chão da   */
/* casinha é a coluna mais alta da base 4 x 4; as mais baixas são     */
/* completadas com terra até ele, e o espaço de dentro é esvaziado    */
/* (uma flor ou folha gerada ali ficaria presa no vidro).             */
/* ------------------------------------------------------------------ */

void casinhaEm(int x, int z)
{
    int chao = 0;
    int y, dx, dz;

    for (dx = 0; dx < 4; dx++)              /* chão = a coluna mais alta */
        for (dz = 0; dz < 4; dz++) {
            int h = alturaDoTerreno(x + dx, z + dz);
            if (h > chao) chao = h;
        }
    if (chao < NIVEL_AGUA) chao = NIVEL_AGUA;   /* nunca debaixo d'água */

    for (dx = 0; dx < 4; dx++)
        for (dz = 0; dz < 4; dz++) {
            for (y = alturaDoTerreno(x + dx, z + dz) + 1; y < chao; y++)
                colocaBloco(TERRA, x + dx, y, z + dz);  /* completa o desnível */
            colocaBloco(GRAMA, x + dx, chao, z + dz);
            for (y = chao + 1; y <= chao + 4; y++)
                colocaBloco(VAZIO, x + dx, y, z + dz);  /* esvazia por dentro */
        }

    for (y = chao + 1; y <= chao + 3; y++)
        for (dx = 0; dx < 4; dx++)
            for (dz = 0; dz < 4; dz++)
                if (dx == 0 || dx == 3 || dz == 0 || dz == 3)   /* só o perímetro */
                    colocaBloco(VIDRO, x + dx, y, z + dz);

    for (dx = 0; dx < 4; dx++)              /* telhado */
        for (dz = 0; dz < 4; dz++)
            colocaBloco(VIDRO, x + dx, chao + 4, z + dz);

    colocaBloco(VAZIO, x + 1, chao + 1, z + 3);     /* porta */
    colocaBloco(VAZIO, x + 1, chao + 2, z + 3);
}

/* ------------------------------------------------------------------ */
/* Itens como imagem e plantas. A função desenhaItem() desenha um     */
/* item que não é bloco (a muda e a maçã) como uma imagem que gira    */
/* conforme a direção horizontal da câmera (yaw), criando um          */
/* billboard. A posição e a flutuação ficam por conta de quem chama   */
/* (desenhaItens, na seção ITENS). O item pode usar uma célula do     */
/* atlas ou uma representação provisória, desenhada com cor sólida.   */
/*                                                                    */
/* A função desenhaPlanta() utiliza a textura de uma folha para        */
/* construir dois planos diagonais cruzados, formando um modelo       */
/* tridimensional simples. O descarte de faces traseiras é desativado */
/* temporariamente para que a planta seja visível de ambos os lados.  */
/* Ao final, os estados gráficos utilizados são restaurados.           */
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
    glRotatef(-yaw, 0.0f, 1.0f, 0.0f);      /* acompanha a direção da câmera */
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

void desenhaPlanta(int x, int y, int z)
{
    float s0, t0, lado;

    /* Obtém as coordenadas da textura da folha no atlas */
    coordenadasDaCelula(CEL_FOLHA, &s0, &t0, &lado);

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

    /* Primeiro plano: diagonal de um canto ao outro */
    glBegin(GL_QUADS);

        glTexCoord2f(s0,       t0 + lado);
        glVertex3f(0.15f, 0.0f, 0.15f);

        glTexCoord2f(s0 + lado, t0 + lado);
        glVertex3f(0.85f, 0.0f, 0.85f);

        glTexCoord2f(s0 + lado, t0);
        glVertex3f(0.85f, 0.9f, 0.85f);

        glTexCoord2f(s0,       t0);
        glVertex3f(0.15f, 0.9f, 0.15f);

    glEnd();

    /* Segundo plano: diagonal cruzada com o primeiro */
    glBegin(GL_QUADS);

        glTexCoord2f(s0,       t0 + lado);
        glVertex3f(0.15f, 0.0f, 0.85f);

        glTexCoord2f(s0 + lado, t0 + lado);
        glVertex3f(0.85f, 0.0f, 0.15f);

        glTexCoord2f(s0 + lado, t0);
        glVertex3f(0.85f, 0.9f, 0.15f);

        glTexCoord2f(s0,       t0);
        glVertex3f(0.15f, 0.9f, 0.85f);

    glEnd();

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

                if (tipo == PLANTA)
                    desenhaPlanta(x0 + lx, y, z0 + lz);
                else
                    blocoEm(tipo, x0 + lx, y, z0 + lz);
            }
}
#endif

/* Superfície da água do pedaço p (água sem água em cima), subdividida
   em 4 x 4 para as ondas do shader. Só a geometria: o programa GLSL é
   ligado por desenhaAgua. */
static void superficieAguaDoPedaco(Pedaco *p)
{
    int lx, y, lz, i, j;

    for (lx = 0; lx < LADO_PEDACO; lx++)
        for (y = 0; y < ALTURA_MUNDO; y++)
            for (lz = 0; lz < LADO_PEDACO; lz++)
                if (p->blocos[lx][y][lz] == AGUA &&
                    (y + 1 >= ALTURA_MUNDO || p->blocos[lx][y + 1][lz] != AGUA)) {
                    int x = p->px * LADO_PEDACO + lx;   /* local -> mundo */
                    int z = p->pz * LADO_PEDACO + lz;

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
                    int x = x0 + lx, z = z0 + lz, faces;
#if DEMO_PCG_TRUNCA
                    if (blocoNoMundo(x, y, z) != tipo) continue;
#else
                    if (p->blocos[lx][y][lz] != tipo) continue;
#endif
                    if (tipo == PLANTA) {       /* planos cruzados: à parte */
                        desenhaPlanta(x, y, z);
                        continue;
                    }
                    faces = facesVisiveis(x, y, z);
                    if (faces == 0) continue;   /* enterrado */
                    if (!aberto) {
                        estadoDoBloco(tipo);
                        glBegin(GL_QUADS);
                        aberto = 1;
                    }
                    facesDoBloco(tipo, (((x + y + z) & 1) == 0) ? 1.0f : 0.92f,
                                 faces, (float)x, (float)y, (float)z);
                }
        if (aberto) glEnd();
    }
}

/* Grava as três listas do pedaço p: passada opaca, passada de recorte
   e superfície da água. GL_COMPILE só grava, não desenha. */
static void gravaListas(Pedaco *p)
{
    if (p->listas == 0) p->listas = glGenLists(3);  /* reaproveitadas */

    glNewList(p->listas + PASSADA_OPACA, GL_COMPILE);
    desenhaAgrupadoDoPedaco(p, PASSADA_OPACA);
    glEndList();

    glNewList(p->listas + PASSADA_RECORTE, GL_COMPILE);
    desenhaAgrupadoDoPedaco(p, PASSADA_RECORTE);
    glEndList();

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
        if (pedacos[i].ativo &&
            abs(pedacos[i].px - px) + abs(pedacos[i].pz - pz) <= 1)
            pedacos[i].sujo = 1;
}

void sujaTodosOsPedacos(void)
{
    int i;
    for (i = 0; i < MAX_PEDACOS; i++) pedacos[i].sujo = 1;
}

/* desenha todos os blocos de uma passada, pedaço por pedaço */
static void desenhaPassada(int passada)
{
    int i;

    for (i = 0; i < MAX_PEDACOS; i++) {
        Pedaco *p = &pedacos[i];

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
    desenhaPassada(PASSADA_RECORTE);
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
        Pedaco *p = &pedacos[i];

        if (!p->ativo) continue;
        for (lx = 0; lx < LADO_PEDACO; lx++)
            for (y = 0; y < ALTURA_MUNDO; y++)
                for (lz = 0; lz < LADO_PEDACO; lz++) {
                    int tipo = p->blocos[lx][y][lz];

                    if (passadaDoBloco(tipo) == PASSADA_TRANSLUCIDA &&
                        !(tipo == AGUA && shadersDisponiveis && programaAgua)) {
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

#define FILA_BLOCO     0
#define FILA_PARTICULA 1
#define FILA_FOGUEIRA  2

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
    if (shadersDisponiveis && programaFogo) {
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

/* ------------------------------------------------------------------ */
/* Onde está o olho da câmera (ver CÂMERA): na altura dos olhos em    */
/* primeira pessoa; atrás e acima do personagem em terceira. Usada    */
/* pelo gluLookAt e para ordenar os semitransparentes do mais         */
/* distante ao mais próximo.                                          */
/* ------------------------------------------------------------------ */

void posicaoDoOlho(float *x, float *y, float *z)
{
    *x = jogadorX;                                      /* olhos do personagem */
    *y = jogadorY + ALTURA_OLHOS;
    *z = jogadorZ;

    if (modoCamera == TERCEIRA_PESSOA) {
        float ry = yaw * PI / 180.0f;
        float frenteX = sinf(ry), frenteZ = -cosf(ry);  /* só o plano do chão */

        *x -= frenteX * DISTANCIA_CAMERA;               /* atrás */
        *y += ELEVACAO_CAMERA;                          /* acima, altura fixa */
        *z -= frenteZ * DISTANCIA_CAMERA;
    }
}


/* ================================================================== */
/* ILUMINAÇÃO FIXA E DEMONSTRAÇÃO (BLOCOS 3 E 4)                      */
/*                                                                    */
/* Tudo aqui usa a API clássica do OpenGL 1.0: luzes, materiais,      */
/* normais e glShadeModel. A posição da luz do mundo é enviada depois */
/* de gluLookAt, portanto fica fixa no cenário, não na câmera.        */
/* ================================================================== */

int modoDemonstracao = 0;          /* 0: mundo; 1: cubo e coluna isolados */
int modoComponentesLuz = 3;        /* 1: ambiente; 2: ambiente+difusa; 3: todas */
int modoLuzPontual = 0;             /* 1: lâmpada pontual sobre o mapa; 0: sol ou lua (direcional) */
int modoSombreamento = GL_SMOOTH;  /* GL_FLAT ou GL_SMOOTH */
float anguloDemonstracao = 0.0f;

void atualizaComponentesLuz(void)
{
    /* a luz ambiente vem do modelo de iluminação, que o ciclo de dia e
       noite muda a cada quadro (atualizaCeuELuz); a da LIGHT0 fica zerada
       para a noite não ficar clara */
    const GLfloat ambiente[] = { 0.0f, 0.0f, 0.0f, 1.0f };
    const GLfloat difusa[]   = { 0.90f, 0.90f, 0.90f, 1.0f };
    const GLfloat especular[] = { 0.85f, 0.85f, 0.85f, 1.0f };
    const GLfloat desligada[] = { 0.0f, 0.0f, 0.0f, 1.0f };

    glLightfv(GL_LIGHT0, GL_AMBIENT, ambiente);
    glLightfv(GL_LIGHT0, GL_DIFFUSE,
              modoComponentesLuz >= 2 ? difusa : desligada);
    glLightfv(GL_LIGHT0, GL_SPECULAR,
              modoComponentesLuz >= 3 ? especular : desligada);
}

void inicializaIluminacao(void)
{
    const GLfloat ambienteGlobal[] = { 0.12f, 0.12f, 0.12f, 1.0f };
    const GLfloat especularLuz[] = { 0.85f, 0.85f, 0.85f, 1.0f };
    const GLfloat atenuacao[] = { 1.0f, 0.015f, 0.002f };

    glEnable(GL_LIGHTING);
    glEnable(GL_LIGHT0);
    glEnable(GL_NORMALIZE);
    glEnable(GL_COLOR_MATERIAL);
    glColorMaterial(GL_FRONT_AND_BACK, GL_AMBIENT_AND_DIFFUSE);
    glLightModelfv(GL_LIGHT_MODEL_AMBIENT, ambienteGlobal);
    glLightModeli(GL_LIGHT_MODEL_LOCAL_VIEWER, GL_TRUE);
#ifdef GL_LIGHT_MODEL_COLOR_CONTROL
    /* Mantem o brilho especular separado da modulacao da textura. */
    glLightModeli(GL_LIGHT_MODEL_COLOR_CONTROL, GL_SEPARATE_SPECULAR_COLOR);
#else
    fprintf(stderr, "Aviso: GL_SEPARATE_SPECULAR_COLOR nao esta disponivel nos headers.\n");
#endif
    glLightfv(GL_LIGHT0, GL_SPECULAR, especularLuz);
    glLightf(GL_LIGHT0, GL_CONSTANT_ATTENUATION, atenuacao[0]);
    glLightf(GL_LIGHT0, GL_LINEAR_ATTENUATION, atenuacao[1]);
    glLightf(GL_LIGHT0, GL_QUADRATIC_ATTENUATION, atenuacao[2]);
    glShadeModel(modoSombreamento);
    atualizaComponentesLuz();
}

/* Chamada depois de posicionaCamera()/gluLookAt: a luz pertence ao mundo. */
void defineLuzDoCenario(void)
{
    /* a lâmpada fica acima do relevo mais alto (semana 12) */
    const GLfloat posicao[] = { 8.0f, ALTURA_MUNDO - 6.0f, 8.0f,
                                modoLuzPontual ? 1.0f : 0.0f };
    glLightfv(GL_LIGHT0, GL_POSITION, posicao);
}

/* Material branco difuso preserva as cores do atlas com GL_MODULATE.
   Água e vidro recebem uma componente especular mais forte; no OpenGL
   1.0 ela continua sendo modulada pela textura, sem separação posterior. */
void aplicaMaterial(int tipo)
{
    const GLfloat ambiente[] = { 0.28f, 0.28f, 0.28f, 1.0f };
    const GLfloat difusa[] = { 1.0f, 1.0f, 1.0f, 1.0f };
    GLfloat especular[] = { 0.12f, 0.12f, 0.12f, 1.0f };
    GLfloat brilho = 12.0f;

    if (tipo == VIDRO) {
        especular[0] = especular[1] = especular[2] = 0.75f;
        brilho = 72.0f;
    } else if (tipo == AGUA) {
        especular[0] = 0.65f; especular[1] = 0.75f; especular[2] = 0.85f;
        brilho = 64.0f;
    } else if (tipo == PEDRA) {
        especular[0] = especular[1] = especular[2] = 0.22f;
        brilho = 18.0f;
    } else if (tipo == NUVEM) {
        especular[0] = especular[1] = especular[2] = 0.18f;
        brilho = 18.0f;
    }

    glMaterialfv(GL_FRONT_AND_BACK, GL_AMBIENT, ambiente);
    glMaterialfv(GL_FRONT_AND_BACK, GL_DIFFUSE, difusa);
    glMaterialfv(GL_FRONT_AND_BACK, GL_SPECULAR, especular);
    glMaterialf(GL_FRONT_AND_BACK, GL_SHININESS, brilho);
}

/* Coluna de 12 lados. Em GL_SMOOTH, a normal varia em cada vértice;
   em GL_FLAT, cada quadrilátero recebe uma normal constante. */
static void desenhaColunaDemonstracao(float raio, float altura, int lados)
{
    int i;
    if (modoSombreamento == GL_SMOOTH) {
        glBegin(GL_QUAD_STRIP);
        for (i = 0; i <= lados; i++) {
            float a = 2.0f * PI * (float)i / (float)lados;
            float nx = cosf(a), nz = sinf(a);
            glNormal3f(nx, 0.0f, nz);
            glVertex3f(raio * nx, 0.0f, raio * nz);
            glVertex3f(raio * nx, altura, raio * nz);
        }
        glEnd();
    } else {
        for (i = 0; i < lados; i++) {
            float a0 = 2.0f * PI * (float)i / (float)lados;
            float a1 = 2.0f * PI * (float)(i + 1) / (float)lados;
            float am = (a0 + a1) * 0.5f;
            glNormal3f(cosf(am), 0.0f, sinf(am));
            glBegin(GL_QUADS);
            glVertex3f(raio * cosf(a0), 0.0f, raio * sinf(a0));
            glVertex3f(raio * cosf(a0), altura, raio * sinf(a0));
            glVertex3f(raio * cosf(a1), altura, raio * sinf(a1));
            glVertex3f(raio * cosf(a1), 0.0f, raio * sinf(a1));
            glEnd();
        }
    }
}

void desenhaDemonstracao(void)
{
    const GLfloat especularColuna[] = { 0.90f, 0.90f, 0.90f, 1.0f };
    const GLfloat materialAmbiente[] = { 0.22f, 0.22f, 0.22f, 1.0f };
    const GLfloat materialDifuso[] = { 1.0f, 1.0f, 1.0f, 1.0f };

    const GLfloat emissaoAmarela[] = {0.75f,0.48f,0.08f,1.0f};
    const GLfloat semEmissao[] = {0,0,0,1};
    glDisable(GL_TEXTURE_2D);
    glEnable(GL_LIGHTING);
    glShadeModel(modoSombreamento);

    glMaterialfv(GL_FRONT_AND_BACK, GL_EMISSION, emissaoDemo ? emissaoAmarela : semEmissao);
    /* Cubo: normais constantes por face; FLAT e SMOOTH ficam iguais. */
    glPushMatrix();
    glTranslatef(-1.45f, 0.0f, 0.0f);
    glTranslatef(0.0f, 0.5f, 0.0f);
    glRotatef(anguloDemonstracao, 0.6f, 1.0f, 0.3f);
    glTranslatef(0.0f, -0.5f, 0.0f);
    glColor3f(0.85f, 0.38f, 0.20f);
    glutSolidCube(1.0);
    glPopMatrix();
    glMaterialfv(GL_FRONT_AND_BACK, GL_EMISSION, semEmissao);

    /* Coluna: normais por vértice em Gouraud, por face em FLAT. */
    glPushMatrix();
    glTranslatef(1.35f, 0.0f, 0.0f);
    glTranslatef(0.0f, 1.25f, 0.0f);
    glRotatef(anguloDemonstracao, 0.0f, 1.0f, 0.0f);
    glTranslatef(0.0f, -1.25f, 0.0f);
    glMaterialfv(GL_FRONT_AND_BACK, GL_AMBIENT, materialAmbiente);
    glMaterialfv(GL_FRONT_AND_BACK, GL_DIFFUSE, materialDifuso);
    glMaterialfv(GL_FRONT_AND_BACK, GL_SPECULAR, especularColuna);
    glMaterialf(GL_FRONT_AND_BACK, GL_SHININESS, 72.0f);
    glColor3f(0.20f, 0.68f, 0.82f);
    desenhaColunaDemonstracao(0.62f, 2.5f, 12);
    glPopMatrix();

    glEnable(GL_TEXTURE_2D);
}


/* ================================================================== */
/* TEXTURAS PROCEDURAIS E SHADERS GLSL                                */
/* ================================================================== */

static int texturaDoBloco(int tipo)
{
    switch (tipo) {
        case GRAMA: case TERRA: case PEDRA: case TRONCO:
        case FOLHA: case AREIA: case NEVE: case NUVEM:
            return tipo;
        default: return -1;
    }
}

static void corBaseTextura(int tipo, int *r, int *g, int *b)
{
    switch (tipo) {
        case GRAMA: *r=75; *g=145; *b=48; break;
        case TERRA: *r=125; *g=78; *b=43; break;
        case PEDRA: *r=112; *g=116; *b=122; break;
        case TRONCO: *r=112; *g=72; *b=35; break;
        case FOLHA: *r=45; *g=112; *b=38; break;
        case AREIA: *r=218; *g=199; *b=135; break;
        case NEVE: *r=225; *g=238; *b=248; break;
        default: *r=220; *g=232; *b=240; break;
    }
}

static void inicializaTexturas(void)
{
    const int tipos[] = {GRAMA,TERRA,PEDRA,TRONCO,FOLHA,AREIA,NEVE,NUVEM};
    unsigned char pixels[16*16*4];
    int t,x,y,k;
    for (t=0; t<(int)(sizeof(tipos)/sizeof(tipos[0])); ++t) {
        int tipo=tipos[t], br,bg,bb;
        corBaseTextura(tipo,&br,&bg,&bb);
        for (y=0; y<16; ++y) for (x=0; x<16; ++x) {
            int variacao=((x*17+y*29+tipo*13)%23)-11;
            if (tipo==TRONCO) variacao += ((x%4)==0 ? 18 : -3);
            if (tipo==GRAMA && y<4) variacao += 12;
            if (tipo==FOLHA && ((x+y)%5)==0) variacao -= 22;
            if (tipo==PEDRA && ((x*3+y*5)%11)==0) variacao -= 18;
            if (tipo==AREIA) variacao /= 2;
            if (tipo==NEVE || tipo==NUVEM) variacao /= 3;
            k=(y*16+x)*4;
            pixels[k]=(unsigned char)fmaxf(0,fminf(255,br+variacao));
            pixels[k+1]=(unsigned char)fmaxf(0,fminf(255,bg+variacao));
            pixels[k+2]=(unsigned char)fmaxf(0,fminf(255,bb+variacao));
            /* Mascara alfa irregular para os vazados da folhagem. */
            pixels[k+3]=(unsigned char)(tipo==FOLHA &&
                (((x*7+y*11+tipo*3)%9)==0 || ((x+y*2)%13)==0) ? 0 : 255);
        }
        glGenTextures(1,&texturasBlocos[tipo]);
        glBindTexture(GL_TEXTURE_2D,texturasBlocos[tipo]);
        glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MIN_FILTER,GL_NEAREST);
        glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MAG_FILTER,GL_NEAREST);
        glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_WRAP_S,GL_REPEAT);
        glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_WRAP_T,GL_REPEAT);
        glTexImage2D(GL_TEXTURE_2D,0,GL_RGBA,16,16,0,GL_RGBA,GL_UNSIGNED_BYTE,pixels);
    }
    glBindTexture(GL_TEXTURE_2D,0);
}

static GLuint compilaShader(GLenum tipo, const char *fonte)
{
    GLuint shader=glCreateShader(tipo);
    GLint sucesso=GL_FALSE, tamanhoLog=0;
    GLchar log[2048];
    glShaderSource(shader,1,&fonte,NULL);
    glCompileShader(shader);
    glGetShaderiv(shader,GL_COMPILE_STATUS,&sucesso);
    if (!sucesso) {
        glGetShaderInfoLog(shader,sizeof(log),&tamanhoLog,log);
        fprintf(stderr,"Erro ao compilar shader: %s\n",log);
        glDeleteShader(shader); return 0;
    }
    return shader;
}

static GLuint criaPrograma(const char *vert,const char *frag)
{
    GLuint vs=compilaShader(GL_VERTEX_SHADER,vert);
    GLuint fs=compilaShader(GL_FRAGMENT_SHADER,frag);
    GLuint programa; GLint sucesso=GL_FALSE, tamanhoLog=0; GLchar log[2048];
    if (!vs || !fs) { if(vs)glDeleteShader(vs); if(fs)glDeleteShader(fs); return 0; }
    programa=glCreateProgram(); glAttachShader(programa,vs); glAttachShader(programa,fs);
    glLinkProgram(programa); glGetProgramiv(programa,GL_LINK_STATUS,&sucesso);
    if (!sucesso) {
        glGetProgramInfoLog(programa,sizeof(log),&tamanhoLog,log);
        fprintf(stderr,"Erro ao vincular programa: %s\n",log);
        glDeleteProgram(programa); programa=0;
    }
    glDeleteShader(vs); glDeleteShader(fs); return programa;
}

static void inicializaShaders(void)
{
    const char *vertAgua=
        "#version 120\n"
        "uniform float uTempo; varying vec2 vUV; varying vec3 vNormal;\n"
        "void main(){ vec4 p=gl_Vertex; float a=p.x*2.2+uTempo*1.5;"
        " float b=p.z*2.8-uTempo*1.1; float o=sin(a)*0.07+cos(b)*0.05;"
        " float dx=0.154*cos(a); float dz=-0.14*sin(b); p.y+=o;"
        " vNormal=normalize(vec3(-dx,1.0,-dz));"
        " gl_Position=gl_ModelViewProjectionMatrix*p; vUV=gl_MultiTexCoord0.st; }\n";
    const char *fragAgua=
        "#version 120\n"
        "uniform float uTempo; uniform float uLuz; varying vec2 vUV; varying vec3 vNormal;"
        "void main(){ float b=0.5+0.5*sin(vUV.x*18.0+vUV.y*13.0+uTempo*2.0);"
        " vec3 c=mix(vec3(0.025,0.20,0.48),vec3(0.12,0.62,0.88),b);"
        " float d=0.45+0.55*max(dot(normalize(vNormal),normalize(vec3(0.3,0.8,0.4))),0.0);"
        " gl_FragColor=vec4(c*d*uLuz,0.62); }\n";
    const char *vertFogo=
        "#version 120\n varying vec2 vUV; void main(){"
        " gl_Position=gl_ModelViewProjectionMatrix*gl_Vertex; vUV=gl_MultiTexCoord0.st; }\n";
    const char *fragFogo=
        "#version 120\n uniform float uTempo; varying vec2 vUV; void main(){"
        " float s=0.08*sin(uTempo*5.0+vUV.y*8.0);"
        " float w=(0.48*(1.0-vUV.y)+0.04)*(1.0+s);"
        " float f=1.0-smoothstep(w*0.55,w,abs(vUV.x-0.5));"
        " float p=0.82+0.18*sin(uTempo*8.0+vUV.y*12.0);"
        " float a=f*(1.0-vUV.y)*p;"
        " vec3 c=mix(vec3(1.0,0.08,0.01),vec3(1.0,0.88,0.12),1.0-vUV.y);"
        " gl_FragColor=vec4(c,a); }\n";
    programaAgua=criaPrograma(vertAgua,fragAgua);
    programaFogo=criaPrograma(vertFogo,fragFogo);
    if (programaAgua && programaFogo) {
        tempoAguaLoc=glGetUniformLocation(programaAgua,"uTempo");
        luzAguaLoc=glGetUniformLocation(programaAgua,"uLuz");
        tempoFogoLoc=glGetUniformLocation(programaFogo,"uTempo");
        shadersDisponiveis=1;
        printf("Shaders de agua e fogo compilados com sucesso.\n");
    } else fprintf(stderr,"Aviso: nao foi possivel iniciar todos os shaders.\n");
}

static void desenhaAgua(void)
{
    int k;
    float tempo=glutGet(GLUT_ELAPSED_TIME)/1000.0f;
    if (!shadersDisponiveis || !programaAgua) return;
    glUseProgram(programaAgua); glUniform1f(tempoAguaLoc,tempo);
    glUniform1f(luzAguaLoc,brilhoDoCeu);
    glDisable(GL_LIGHTING); glEnable(GL_BLEND);
    glBlendFunc(GL_SRC_ALPHA,GL_ONE_MINUS_SRC_ALPHA); glDepthMask(GL_FALSE);
    /* só a superfície, em cada pedaço ativo (ver superficieAguaDoPedaco) */
    for(k=0;k<MAX_PEDACOS;k++) if(pedacos[k].ativo) {
#if USA_LISTAS
        if(pedacos[k].sujo) gravaListas(&pedacos[k]);
        glCallList(pedacos[k].listas + 2);
#else
        superficieAguaDoPedaco(&pedacos[k]);
#endif
    }
    glDepthMask(GL_TRUE); glDisable(GL_BLEND); glUseProgram(0); glEnable(GL_LIGHTING);
}

static void desenhaFogo(void)
{
    float tempo=glutGet(GLUT_ELAPSED_TIME)/1000.0f;
    float x=10.5f,y=(float)alturaDoTerreno(10,10)+1.0f,z=10.5f;
    int plano;
    if(!shadersDisponiveis || !programaFogo) return;
    glUseProgram(programaFogo); glUniform1f(tempoFogoLoc,tempo);
    glDisable(GL_LIGHTING); glEnable(GL_BLEND); glBlendFunc(GL_SRC_ALPHA,GL_ONE);
    glDisable(GL_CULL_FACE); glDepthMask(GL_FALSE); glColor4f(1,1,1,1);
    glPushMatrix(); glTranslatef(x,y,z);
    for(plano=0;plano<2;plano++) {
        glPushMatrix(); glRotatef(plano*90.0f,0,1,0); glBegin(GL_QUADS);
        glTexCoord2f(0,0); glVertex3f(-0.42f,0,0);
        glTexCoord2f(1,0); glVertex3f(0.42f,0,0);
        glTexCoord2f(1,1); glVertex3f(0.42f,1.65f,0);
        glTexCoord2f(0,1); glVertex3f(-0.42f,1.65f,0);
        glEnd(); glPopMatrix();
    }
    glPopMatrix(); glDepthMask(GL_TRUE); glDisable(GL_BLEND);
    glEnable(GL_CULL_FACE); glUseProgram(0); glEnable(GL_LIGHTING);
}

/* ================================================================== */
/* MUNDO                                                              */
/*                                                                    */
/* O cenário: cores e desenho dos blocos, o mapa de alturas, a matriz */
/* 3D do mundo e a construção do terreno, da árvore e das nuvens. A   */
/* casinha de vidro e o desenho da cena em três passadas ficam em     */
/* TEXTURAS E TRANSPARÊNCIA.                                          */
/* ================================================================== */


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

/* Estado de um tipo de bloco: material e textura. Separado das faces
   para que o desenho de um pedaço (gravaListas) troque de estado uma
   vez por TIPO, e não uma vez por bloco. */
static void estadoDoBloco(int tipo)
{
    int tipoProcedural = usaTexturasProcedurais ? texturaDoBloco(tipo) : -1;
    int texturizado = (tipoProcedural >= 0) ||
                      (celulaDaFace(tipo, FACE_TOPO) != SEM_TEXTURA);

    aplicaMaterial(tipo);
    if (tipoProcedural >= 0) {
        glEnable(GL_TEXTURE_2D);
        glBindTexture(GL_TEXTURE_2D, texturasBlocos[tipoProcedural]);
    } else if (texturizado) {
        glEnable(GL_TEXTURE_2D);
        glBindTexture(GL_TEXTURE_2D, atlas);
    } else glDisable(GL_TEXTURE_2D);
}

/* As faces pedidas do cubo, deslocado de (ox, oy, oz). Só vértices:
   precisa estar entre glBegin(GL_QUADS) e glEnd. */
static void facesDoBloco(int tipo, float tom, int faces,
                         float ox, float oy, float oz)
{
    int tipoProcedural = usaTexturasProcedurais ? texturaDoBloco(tipo) : -1;
    int texturizado = (tipoProcedural >= 0) ||
                      (celulaDaFace(tipo, FACE_TOPO) != SEM_TEXTURA);
    int f, v;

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
            glColor3f(1.0f, 1.0f, 1.0f);
            for (v = 0; v < 4; v++) {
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

void desenhaBloco(int tipo, float tom, int faces)
{
    estadoDoBloco(tipo);

    glBegin(GL_QUADS);
    facesDoBloco(tipo, tom, faces, 0.0f, 0.0f, 0.0f);   /* a normal é estado
                                                           corrente: vale para
                                                           os 4 vértices */
    glEnd();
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
    int faces = facesVisiveis(x, y, z);     /* sem as que um vizinho esconde */

    if (faces == 0) return;                 /* bloco enterrado: nada a desenhar */

    glPushMatrix();
    glTranslatef((float)x, (float)y, (float)z);
    desenhaBloco(tipo, tom, faces);
    glPopMatrix();
}

/* ================================================================== */
/* GERAÇÃO PROCEDURAL (semana 12)                                     */
/*                                                                    */
/* O terreno não é mais uma tabela escrita à mão: a altura de cada    */
/* coluna é calculada por uma função, altura = f(x, z), a partir de   */
/* uma SEMENTE. O mundo não fica guardado em lugar nenhum; cada       */
/* região é recalculada quando é preciso, e sai igual porque a        */
/* função é determinística: mesma semente, mesmo mundo.               */
/*                                                                    */
/*   semente -> espalha -> ruidoValor -> ruidoOitavas                 */
/*           -> alturaDoTerreno -> colunaEm                           */
/*                                                                    */
/* Por que não rand(): o valor do rand() depende de quantas vezes ele */
/* já foi chamado. Gerando as regiões A e B na ordem A, B, a região B */
/* recebe outros números que na ordem B, A; com pedaços gerados       */
/* conforme o jogador anda, o mundo mudaria a cada partida. A função  */
/* de espalhamento (hash) depende só da posição e da semente.         */
/*                                                                    */
/* Sozinho, o hash ainda é ruído branco (espetos): resolve a ORDEM,   */
/* não a SUAVIDADE. A suavidade vem do ruído de valor, e o detalhe    */
/* das oitavas.                                                       */
/* ================================================================== */

unsigned int semente = SEMENTE_PADRAO;  /* lida de argv em main */

/* ------------------------------------------------------------------ */
/* Função de espalhamento: um número "com cara de aleatório" em       */
/* [0, 1) para a coluna (x, z) e a semente.                           */
/*                                                                    */
/*   - determinística: a mesma entrada dá sempre a mesma saída, em    */
/*     qualquer ordem, ao contrário do rand();                        */
/*   - colunas vizinhas dão saídas sem relação entre si;              */
/*   - não guarda estado.                                             */
/*                                                                    */
/* Multiplica as coordenadas por constantes ímpares grandes e         */
/* embaralha os bits com deslocamentos e XOR. O canal separa usos     */
/* independentes: CANAL_TERRENO e CANAL_VEGETACAO dão sorteios        */
/* diferentes na mesma coluna, e a árvore não fica presa ao relevo.   */
/* ------------------------------------------------------------------ */

float espalha(int x, int z, unsigned int canal)
{
    unsigned int h = (unsigned int)x * 374761393u
                   + (unsigned int)z * 668265263u
                   + (semente + canal * 1013904223u) * 2246822519u;

    h = (h ^ (h >> 13)) * 1274126177u;
    h ^= h >> 16;
    return (h & 0xFFFFFF) / 16777216.0f;    /* 24 bits -> [0, 1) */
}

/* ------------------------------------------------------------------ */
/* Ruído de valor 2D: contínuo, sem espetos.                          */
/* Cada vértice inteiro da grade recebe um valor do espalhamento. Um  */
/* ponto dentro de uma célula usa os 4 vértices em volta:             */
/*                                                                    */
/*      v01 ---------- v11      (z0 + 1)                              */
/*       |      .p      |       interpola em x embaixo (v00 -> v10)   */
/*       |              |       e em cima (v01 -> v11); depois        */
/*      v00 ---------- v10      (z0)  interpola os dois em z          */
/*     (x0)         (x0 + 1)                                          */
/*                                                                    */
/* É a interpolação bilinear da rasterização (semana 2). O parâmetro  */
/* passa antes pela curva de suavização suave(t) = 3t^2 - 2t^3, a     */
/* mesma que o céu já usava: inclinação zero nas pontas, sem quinas   */
/* nos vértices. floorf, e não (int), acha a célula: (int)(-0.5) dá   */
/* 0, floorf dá -1. O ruído de Perlin trocaria só esta função.        */
/* ------------------------------------------------------------------ */

float ruidoValor(float x, float z)
{
    float fx = floorf(x), fz = floorf(z);
    int   x0 = (int)fx, z0 = (int)fz;
    float tx = suave(x - fx), tz = suave(z - fz);

    float v00 = espalha(x0,     z0,     CANAL_TERRENO);
    float v10 = espalha(x0 + 1, z0,     CANAL_TERRENO);
    float v01 = espalha(x0,     z0 + 1, CANAL_TERRENO);
    float v11 = espalha(x0 + 1, z0 + 1, CANAL_TERRENO);

    float baixo = v00 + tx * (v10 - v00);
    float cima  = v01 + tx * (v11 - v01);
    return baixo + tz * (cima - baixo);
}

/* ------------------------------------------------------------------ */
/* Oitavas: soma de OITAVAS camadas de ruído de valor. Cada camada    */
/* multiplica a frequência por LACUNARIDADE e a amplitude por         */
/* PERSISTENCIA. As primeiras fazem montanhas e vales; as últimas,    */
/* as irregularidades. Com os valores padrão:                         */
/*                                                                    */
/*   oitava   frequência   amplitude                                  */
/*     1          1          1                                        */
/*     2          2          0,5                                      */
/*     3          4          0,25                                     */
/*     4          8          0,125      soma das amplitudes: 1,875    */
/*                                                                    */
/* O total é dividido pela soma das amplitudes para voltar a [0, 1].  */
/* Cada oitava é deslocada um pouco, para que os vértices das grades  */
/* não coincidam na origem.                                           */
/* ------------------------------------------------------------------ */

float ruidoOitavas(float x, float z)
{
    float total = 0.0f, soma = 0.0f;
    float frequencia = 1.0f, amplitude = 1.0f;
    int o;

    for (o = 0; o < OITAVAS; o++) {
        total += amplitude * ruidoValor(x * frequencia + o * 31.7f,
                                        z * frequencia + o * 47.3f);
        soma  += amplitude;
        frequencia *= LACUNARIDADE;
        amplitude  *= PERSISTENCIA;
    }
    return total / soma;
}

/* ------------------------------------------------------------------ */
/* Mapa de altura: a altura da coluna (x, z), em coordenadas de MUNDO.*/
/*                                                                    */
/*   altura = ALTURA_BASE + AMPLITUDE * ruido(x * FREQ, z * FREQ)     */
/*                                                                    */
/* com o ruído levado de [0, 1] para [-1, 1]. FREQUENCIA pequena      */
/* "estica" o ruído: com 0,03, uma célula da grade vira cerca de 33   */
/* blocos. O resultado é limitado para caber a árvore mais alta.      */
/* ------------------------------------------------------------------ */

int alturaDoTerreno(int x, int z)
{
    float r;
    int h;

#if DEMO_PCG_LOCAL
    /* DEFEITO: o ruído recebe a posição DENTRO do pedaço (0..15), e
       todos os pedaços saem iguais. O certo é usar sempre a de mundo. */
    x = localDe(x);
    z = localDe(z);
#endif

    /* (float): -DFREQUENCIA=0.06 chega como double; a conta fica em
       float, como no valor padrão. */
    r = ruidoOitavas(x * (float)(FREQUENCIA),
                     z * (float)(FREQUENCIA));                 /* 0..1 */
    h = ALTURA_BASE + (int)floorf(AMPLITUDE * (r - 0.5f) * 2.0f + 0.5f);

    if (h < 1) h = 1;
    if (h > ALTURA_MUNDO - 10) h = ALTURA_MUNDO - 10;   /* cabe a árvore */
    return h;
}

/* ------------------------------------------------------------------ */
/* Uma coluna do terreno na posição (x, z) do mundo.                  */
/* Calcula a altura h e coloca blocos de y = 0 até o topo. Para cada  */
/* andar y, a sequência de if escolhe o tipo comparando y com h:      */
/*                                                                    */
/*   y > h, até NIVEL_AGUA            AGUA   lagos e mar: onde o      */
/*                                           terreno fica abaixo do   */
/*                                           nível do mar             */
/*   h <= NIVEL_AGUA + FAIXA_AREIA                                    */
/*   e y >= h - 2                     AREIA  margens e fundo          */
/*   y == h e h >= NIVEL_NEVE         NEVE   picos                    */
/*   y == h                           GRAMA  o topo das demais        */
/*   y >= h - 3                       TERRA  algumas camadas          */
/*   o resto, mais embaixo            PEDRA                           */
/*                                                                    */
/* A ordem dos if importa: o primeiro que for verdadeiro decide. Por  */
/* isso a NEVE vem antes da GRAMA; se viesse depois, nunca seria      */
/* escolhida, porque o topo já teria virado grama.                    */
/* ------------------------------------------------------------------ */

void colunaEm(int x, int z)
{
#if DEMO_PCG_RAND
    /* DEFEITO: cada coluna sorteada sozinha, com rand(). Ruído branco:
       espetos; e, como depende da ordem das chamadas, o terreno muda
       quando o pedaço é descartado e gerado de novo. */
    int h = ALTURA_BASE - (int)AMPLITUDE / 2 + rand() % (int)AMPLITUDE;
#else
    int h = alturaDoTerreno(x, z);
#endif
    int y;

    /* sobe até o topo da coluna, ou até o nível da água se ela for mais
       baixa, para preencher lagos e mar */
    for (y = 0; y <= h || y <= NIVEL_AGUA; y++) {
        if (y > h)                                colocaBloco(AGUA,  x, y, z);
        else if (h <= NIVEL_AGUA + FAIXA_AREIA &&
                 y >= h - 2)                      colocaBloco(AREIA, x, y, z);
        else if (y == h && h >= NIVEL_NEVE)       colocaBloco(NEVE,  x, y, z);
        else if (y == h)                          colocaBloco(GRAMA, x, y, z);
        else if (y >= h - 3)                      colocaBloco(TERRA, x, y, z);
        else                                      colocaBloco(PEDRA, x, y, z);
    }
}

/* ------------------------------------------------------------------ */
/* Vegetação: decide, só pela posição e pela semente, o que nasce na  */
/* coluna (x, z). Só na grama: nem na areia, nem na neve. Usa o canal */
/* da vegetação, independente do relevo.                              */
/*                                                                    */
/*   r < PROB_ARVORE                  TRONCO  uma árvore (arvoreEm)   */
/*   r < PROB_ARVORE + PROB_FLOR      PLANTA  uma flor, em planos     */
/*                                            cruzados (semana 8)     */
/*   o resto                          VAZIO   nada                    */
/* ------------------------------------------------------------------ */

int vegetacaoEm(int x, int z)
{
    int h = alturaDoTerreno(x, z);
    float r;

    if (h <= NIVEL_AGUA + FAIXA_AREIA || h >= NIVEL_NEVE) return VAZIO;
    if (abs(x - (int)INICIO_X) <= RAIO_CLAREIRA &&
        abs(z - (int)INICIO_Z) <= RAIO_CLAREIRA)
        return VAZIO;   /* clareira no início: nada tapa a câmera de trás */
    r = espalha(x, z, CANAL_VEGETACAO);
    if (r < PROB_ARVORE)             return TRONCO;
    if (r < PROB_ARVORE + PROB_FLOR) return PLANTA;
    return VAZIO;
}


/* ================================================================== */
/* PEDAÇOS DO MUNDO (semana 12)                                       */
/*                                                                    */
/* Uma matriz infinita não existe. O mundo é dividido em pedaços de   */
/* LADO_PEDACO x LADO_PEDACO colunas, cada um com a sua matriz        */
/* [x][y][z]. Só os pedaços em volta do personagem existem na         */
/* memória, numa tabela; a cada quadro, os que saíram do raio são     */
/* descartados e os que entraram são gerados. Vista de cima, com      */
/* RAIO_PEDACOS = 2 (J é o pedaço do personagem):                     */
/*                                                                    */
/*      .  .  .  .  .                                                 */
/*      .  .  .  .  .       25 pedaços ativos; ao andar para a        */
/*      .  .  J  .  .       direita, a coluna da esquerda sai e uma   */
/*      .  .  .  .  .       nova entra pela direita                   */
/*      .  .  .  .  .                                                 */
/*                                                                    */
/* Um pedaço descartado volta idêntico porque é recalculado pela      */
/* semente. Só o que o jogador MUDOU (blocos quebrados e colocados)   */
/* precisa ser guardado à parte: as alterações.                       */
/* ================================================================== */

Pedaco pedacos[MAX_PEDACOS];            /* a tabela dos pedaços ativos */
static Pedaco *pedacoGerando = NULL;    /* durante geraPedaco: onde gravar */

/* ------------------------------------------------------------------ */
/* Conversão mundo -> pedaço. O índice do pedaço é a divisão por 16   */
/* arredondada PARA BAIXO; a posição local é o que sobra, 0..15.      */
/*                                                                    */
/*   coluna c     -17   -16    -1     0    15    16                   */
/*   pedaço        -2    -1    -1     0     0     1                   */
/*   local         15     0    15     0    15     0                   */
/*                                                                    */
/* Em C, a divisão inteira arredonda RUMO A ZERO: -1 / 16 dá 0, e as  */
/* colunas -1 e 0 cairiam no mesmo pedaço (coluna duplicada perto da  */
/* origem). Por isso as negativas são tratadas à parte.               */
/* ------------------------------------------------------------------ */

int pedacoDe(int c)
{
#if DEMO_PCG_TRUNCA
    return c / LADO_PEDACO;     /* DEFEITO: trunca rumo a zero */
#else
    return c >= 0 ? c / LADO_PEDACO : (c + 1) / LADO_PEDACO - 1;
#endif
}

int localDe(int c)
{
    int r = c % LADO_PEDACO;    /* em C, -1 % 16 dá -1 */
    return r < 0 ? r + LADO_PEDACO : r;     /* sempre 0..15 */
}

/* Busca o pedaço (px, pz) na tabela; NULL se não está gerado. A busca
   é linear (são poucos); guarda o último achado, que quase sempre é o
   da próxima consulta (blocos vizinhos). */
Pedaco *pedacoEm(int px, int pz)
{
    static int ultimo = 0;
    int i;

    if (pedacos[ultimo].ativo &&
        pedacos[ultimo].px == px && pedacos[ultimo].pz == pz)
        return &pedacos[ultimo];

    for (i = 0; i < MAX_PEDACOS; i++)
        if (pedacos[i].ativo && pedacos[i].px == px && pedacos[i].pz == pz) {
            ultimo = i;
            return &pedacos[i];
        }
    return NULL;
}

/* ------------------------------------------------------------------ */
/* Acesso à matriz, sempre em coordenadas de MUNDO. As três funções   */
/* mantêm o nome e a assinatura de antes da semana 12; só passam a    */
/* converter mundo -> pedaço. Assim o resto do jogo (faces ocultas,   */
/* colisão, mira, edição) não precisou mudar.                         */
/* ------------------------------------------------------------------ */

/* 1 se (x, y, z) está num pedaço gerado e dentro da altura */
int dentroDoMundo(int x, int y, int z)
{
    return y >= 0 && y < ALTURA_MUNDO &&
           pedacoEm(pedacoDe(x), pedacoDe(z)) != NULL;
}

/* Grava um bloco. Durante a geração, grava SÓ no pedaço em geração e
   ignora o que cai fora dele: é o que recorta a copa de uma árvore
   plantada perto da borda (a outra parte aparece quando o vizinho for
   gerado, igual, porque a decisão é determinística). */
void colocaBloco(int tipo, int x, int y, int z)
{
    Pedaco *p;

    if (y < 0 || y >= ALTURA_MUNDO) return;

    if (pedacoGerando) {
        p = pedacoGerando;
        if (x <  p->px * LADO_PEDACO || x >= (p->px + 1) * LADO_PEDACO ||
            z <  p->pz * LADO_PEDACO || z >= (p->pz + 1) * LADO_PEDACO)
            return;                         /* fora do pedaço em geração */
    } else {
        p = pedacoEm(pedacoDe(x), pedacoDe(z));
        if (!p) return;                     /* pedaço não gerado */
        sujaPedacoEVizinhos(p->px, p->pz);  /* edição: regravar o desenho */
    }
    p->blocos[localDe(x)][y][localDe(z)] = (unsigned char)tipo;
}

/* Lê um bloco; fora do mundo gerado não há bloco */
int blocoNoMundo(int x, int y, int z)
{
    Pedaco *p;

    if (y < 0 || y >= ALTURA_MUNDO) return VAZIO;
    p = pedacoEm(pedacoDe(x), pedacoDe(z));
    if (!p) return VAZIO;
    return p->blocos[localDe(x)][y][localDe(z)];
}

/* y do bloco mais alto da coluna (sem contar nuvens e plantas), ou -1
   se a coluna está vazia ou o pedaço não está gerado */
int topoDaColuna(int x, int z)
{
    int y;

    for (y = ALTURA_MUNDO - 1; y >= 0; y--) {
        int tipo = blocoNoMundo(x, y, z);
        if (tipo != VAZIO && tipo != NUVEM && tipo != PLANTA) return y;
    }
    return -1;
}

/* ------------------------------------------------------------------ */
/* Árvore no formato do Minecraft, plantada no quadrado (x, z).       */
/* Primeiro descobre a altura do chão ali, para a árvore nascer em    */
/* cima da grama. Depois empilha, a partir do chão:                   */
/*                                                                    */
/*   chao+7          F            1 folha no topo                     */
/*   chao+6       F  F  F         camada 3 x 3                        */
/*   chao+5    F  F  T  F  F      camada 5 x 5, tronco no meio        */
/*   chao+4    F  F  T  F  F      camada 5 x 5, tronco no meio        */
/*   chao+3          T                                                */
/*   chao+2          T                                                */
/*   chao+1          T            tronco: 5 blocos                    */
/*   chao      (grama do mapa)                                        */
/*                                                                    */
/* dx e dz são deslocamentos em relação ao tronco: dx = -2 é dois     */
/* blocos à esquerda, dx = 2 é dois à direita, e assim por diante.    */
/* ------------------------------------------------------------------ */

void arvoreEm(int x, int z)
{
    int chao = alturaDoTerreno(x, z);
    int y, dx, dz;

    /* tronco: mesma posição (x, z), subindo 5 andares */
    for (y = chao + 1; y <= chao + 5; y++)
        colocaBloco(TRONCO, x, y, z);

    /* duas camadas largas de folhas, de 2 para cada lado do tronco */
    for (y = chao + 4; y <= chao + 5; y++)
        for (dx = -2; dx <= 2; dx++)
            for (dz = -2; dz <= 2; dz++)
                if (dx != 0 || dz != 0)     /* pula o centro: ali está o tronco */
                    colocaBloco(FOLHA, x + dx, y, z + dz);

    /* camada menor, de 1 para cada lado; o tronco já acabou, então o
       centro também recebe folha */
    for (dx = -1; dx <= 1; dx++)
        for (dz = -1; dz <= 1; dz++)
            colocaBloco(FOLHA, x + dx, chao + 6, z + dz);

    /* folha do topo, bem em cima do tronco */
    colocaBloco(FOLHA, x, chao + 7, z);
}

/* ------------------------------------------------------------------ */
/* Nuvem: uma placa retangular de blocos brancos, sempre na altura    */
/* y = ALTURA_NUVEM, como as nuvens achatadas do Minecraft.           */
/*   (x, z)    canto da nuvem no mapa                                 */
/*   largura   quantos blocos ela ocupa em x                          */
/*   fundo     quantos blocos ela ocupa em z                          */
/* Exemplo: nuvemEm(1, 2, 5, 3) ocupa x de 1 a 5 e z de 2 a 4.        */
/* ------------------------------------------------------------------ */

void nuvemEm(int x, int z, int largura, int fundo)
{
    int dx, dz;

    for (dx = 0; dx < largura; dx++)
        for (dz = 0; dz < fundo; dz++)
            colocaBloco(NUVEM, x + dx, ALTURA_NUVEM, z + dz);
}

/* ------------------------------------------------------------------ */
/* Alterações do jogador, guardadas à parte. O terreno, as árvores e  */
/* as flores voltam iguais ao regerar um pedaço; o que o jogador      */
/* quebrou ou colocou, não. Por isso só isso é guardado: uma lista de */
/* (posição, tipo novo), reaplicada no fim de geraPedaco. Guardar só  */
/* as diferenças gasta muito menos memória que guardar os pedaços.    */
/* ------------------------------------------------------------------ */

#define MAX_ALTERACOES 4096

typedef struct {
    int x, y, z;                /* posição no mundo */
    unsigned char tipo;         /* o que ficou ali (VAZIO se quebrou) */
} Alteracao;

static Alteracao alteracoes[MAX_ALTERACOES];
static int numAlteracoes = 0;

/* Registra que (x, y, z) passou a ser tipo; se a posição já foi
   alterada antes, só troca o tipo */
void registraAlteracao(int x, int y, int z, int tipo)
{
    int i;

    for (i = 0; i < numAlteracoes; i++)
        if (alteracoes[i].x == x && alteracoes[i].y == y && alteracoes[i].z == z) {
            alteracoes[i].tipo = (unsigned char)tipo;
            return;
        }

    if (numAlteracoes >= MAX_ALTERACOES) {
        printf("Aviso: limite de alteracoes atingido; esta nao sera lembrada.\n");
        return;
    }
    alteracoes[numAlteracoes].x = x;
    alteracoes[numAlteracoes].y = y;
    alteracoes[numAlteracoes].z = z;
    alteracoes[numAlteracoes].tipo = (unsigned char)tipo;
    numAlteracoes++;
}

/* ------------------------------------------------------------------ */
/* O cenário fixo de antes da semana 12, perto do ponto inicial: a    */
/* casinha de vidro, a fogueira e as duas nuvens. É chamado na        */
/* geração de TODO pedaço, mas colocaBloco recorta o que cai fora do  */
/* pedaço em geração, então cada parte aparece só no pedaço dela.     */
/* ------------------------------------------------------------------ */

static void cenarioFixo(void)
{
    int y, h = alturaDoTerreno(10, 10);

    casinhaEm(4, 7);                        /* à esquerda de onde o personagem começa */

    for (y = h + 1; y <= h + 8; y++)        /* lugar livre para a fogueira */
        colocaBloco(VAZIO, 10, y, 10);      /* (desenhaFogo), sem árvore ou flor */

    nuvemEm(1, 2, 5, 3);                    /* duas nuvens perto do início */
    nuvemEm(10, 0, 4, 2);
}

/* ------------------------------------------------------------------ */
/* Gera o pedaço (px, pz) na entrada p da tabela:                     */
/*                                                                    */
/*   1. zera a matriz e marca p como o pedaço em geração;             */
/*   2. as 16 x 16 colunas do terreno, com coordenadas de MUNDO       */
/*      (px * 16 + lx). Com as locais (lx, 0..15), todos os pedaços   */
/*      sairiam iguais;                                               */
/*   3. a vegetação, olhando também 2 colunas ALÉM da borda: a copa   */
/*      tem raio 2, e uma árvore plantada no vizinho pode ter folhas  */
/*      dentro deste pedaço. colocaBloco grava só o que cai dentro;   */
/*   4. o cenário fixo perto do início;                               */
/*   5. as alterações do jogador que caem neste pedaço.               */
/* ------------------------------------------------------------------ */

#define MARGEM_COPA 2               /* raio da copa da árvore (arvoreEm) */

void geraPedaco(Pedaco *p, int px, int pz)
{
    int x0 = px * LADO_PEDACO, z0 = pz * LADO_PEDACO;
    int lx, y, lz, i;

    for (lx = 0; lx < LADO_PEDACO; lx++)                    /* 1 */
        for (y = 0; y < ALTURA_MUNDO; y++)
            for (lz = 0; lz < LADO_PEDACO; lz++)
                p->blocos[lx][y][lz] = VAZIO;
    p->px = px;
    p->pz = pz;
    pedacoGerando = p;

    for (lx = 0; lx < LADO_PEDACO; lx++)                    /* 2 */
        for (lz = 0; lz < LADO_PEDACO; lz++)
            colunaEm(x0 + lx, z0 + lz);

#if !DEMO_PCG_RAND      /* com rand() o relevo não bate com alturaDoTerreno */
    int x, z;
    for (x = x0 - MARGEM_COPA; x < x0 + LADO_PEDACO + MARGEM_COPA; x++)   /* 3 */
        for (z = z0 - MARGEM_COPA; z < z0 + LADO_PEDACO + MARGEM_COPA; z++) {
            int v = vegetacaoEm(x, z);
            if (v == TRONCO)      arvoreEm(x, z);
            else if (v == PLANTA) colocaBloco(PLANTA, x, alturaDoTerreno(x, z) + 1, z);
        }
#endif

    cenarioFixo();                                          /* 4 */

    for (i = 0; i < numAlteracoes; i++)                     /* 5 */
        colocaBloco(alteracoes[i].tipo,
                    alteracoes[i].x, alteracoes[i].y, alteracoes[i].z);

    pedacoGerando = NULL;
    p->ativo = 1;
    sujaPedacoEVizinhos(px, pz);    /* o novo e as bordas dos vizinhos */
}

/* ------------------------------------------------------------------ */
/* A cada quadro: descarta os pedaços que saíram do raio em volta do  */
/* personagem e gera os que entraram. A neblina esconde a borda do    */
/* mundo gerado (ver main).                                           */
/* ------------------------------------------------------------------ */

void atualizaPedacos(void)
{
    int jx = pedacoDe((int)floorf(jogadorX));   /* pedaço do personagem */
    int jz = pedacoDe((int)floorf(jogadorZ));
    int i, px, pz;

    for (i = 0; i < MAX_PEDACOS; i++)           /* descarta */
        if (pedacos[i].ativo &&
            (abs(pedacos[i].px - jx) > RAIO_PEDACOS ||
             abs(pedacos[i].pz - jz) > RAIO_PEDACOS))
            pedacos[i].ativo = 0;

    for (px = jx - RAIO_PEDACOS; px <= jx + RAIO_PEDACOS; px++)     /* gera */
        for (pz = jz - RAIO_PEDACOS; pz <= jz + RAIO_PEDACOS; pz++)
            if (!pedacoEm(px, pz))
                for (i = 0; i < MAX_PEDACOS; i++)
                    if (!pedacos[i].ativo) {
                        geraPedaco(&pedacos[i], px, pz);
                        break;
                    }
}

/* ------------------------------------------------------------------ */
/* Põe o personagem no início, de pé sobre o chão. A altura vem do    */
/* terreno gerado. Se a coluna inicial for água, árvore ou vidro,     */
/* procura em anéis em volta a primeira coluna de terra firme.        */
/* ------------------------------------------------------------------ */

void posicaoInicial(void)
{
    int cx = (int)floorf(INICIO_X), cz = (int)floorf(INICIO_Z);
    int r, dx, dz;

    jogadorX = INICIO_X;
    jogadorZ = INICIO_Z;
    jogadorY = ALTURA_MUNDO - 2.0f;         /* se nada servir, cai do alto */
    velocidadeY = 0.0f;
    atualizaPedacos();                      /* garante o chão gerado */

#if DEMO_PCG_RAND
    /* nos espetos, começa no topo do mais alto por perto, para ver o
       defeito de cima (no chão, a câmera ficaria presa num poço) */
    {
        int melhor = -1;
        for (dx = -6; dx <= 6; dx++)
            for (dz = -6; dz <= 6; dz++) {
                int y = topoDaColuna(cx + dx, cz + dz);
                if (y > melhor) {
                    melhor = y;
                    jogadorX = cx + dx + 0.5f;
                    jogadorY = (float)(y + 1);
                    jogadorZ = cz + dz + 0.5f;
                }
            }
        return;
    }
#endif

    for (r = 0; r <= 6; r++)
        for (dx = -r; dx <= r; dx++)
            for (dz = -r; dz <= r; dz++) {
                int x = cx + dx, z = cz + dz, y, tipo;

                if (abs(dx) != r && abs(dz) != r) continue;     /* só o anel */
                y = topoDaColuna(x, z);
                if (y < 0) continue;
                tipo = blocoNoMundo(x, y, z);
                if (tipo == AGUA || tipo == FOLHA || tipo == TRONCO || tipo == VIDRO)
                    continue;
                if (blocoSolido(x, y + 1, z) || blocoSolido(x, y + 2, z))
                    continue;
                jogadorX = x + 0.5f;
                jogadorY = (float)(y + 1);
                jogadorZ = z + 0.5f;
                return;
            }
}

/* ------------------------------------------------------------------ */
/* Atalho para as demonstrações da aula (tecla K): leva o personagem  */
/* 4 pedaços (64 blocos) à frente, na direção do olhar, de pé sobre o */
/* chão. Os pedaços de antes saem do raio e são descartados. Com H    */
/* (posicaoInicial) ele volta ao início: o mundo volta igual, porque  */
/* é recalculado pela semente, e as alterações do jogador continuam   */
/* lá. No modo DEMO_PCG_RAND, volta diferente.                        */
/* ------------------------------------------------------------------ */

void saltoDemonstracao(void)
{
    float dx, dy, dz, n;
    int y;

    direcaoDoOlhar(&dx, &dy, &dz);
    n = sqrtf(dx * dx + dz * dz);           /* só a direção horizontal */
    if (n < 0.01f) return;                  /* olhando reto para cima ou baixo */

    jogadorX += dx / n * 4 * LADO_PEDACO;
    jogadorZ += dz / n * 4 * LADO_PEDACO;
    atualizaPedacos();                      /* gera o chão de destino */

    y = topoDaColuna((int)floorf(jogadorX), (int)floorf(jogadorZ));
    jogadorY = y < 0 ? ALTURA_MUNDO - 2.0f : (float)(y + 1);
    velocidadeY = 0.0f;
}

/* ------------------------------------------------------------------ */
/* Começo do jogo: gera os pedaços em volta do início, põe o          */
/* personagem no chão e solta os itens iniciais para recolher.        */
/* ------------------------------------------------------------------ */

void iniciaMundo(void)
{
    posicaoInicial();

    /* itens soltos perto do início (semana 8); caem até o chão */
    criaItem(PLANTA, 11.5f, topoDaColuna(11, 10) + 1.05f, 10.5f);  /* muda */
    criaItem(TERRA,  12.5f, topoDaColuna(12, 10) + 1.05f, 10.5f);
    criaItem(MACA,   13.5f, topoDaColuna(13, 10) + 1.05f, 10.5f);
}

const int tiposItens[NUM_ITENS] = {
    GRAMA, TERRA, PEDRA, TRONCO, FOLHA, AREIA, AGUA, NEVE, VIDRO
};
int itemSelecionado = 0;


/* ================================================================== */
/* COLISÃO                                                            */
/*                                                                    */
/* A posição do personagem e a colisão com o mundo: que blocos são    */
/* sólidos, se a caixa do personagem cabe numa posição e como aplicar */
/* um deslocamento sem atravessar paredes.                            */
/* ================================================================== */


/* ------------------------------------------------------------------ */
/* Posição do personagem                                              */
/* jogadorY é a altura dos PÉS; os olhos ficam ALTURA_OLHOS acima.    */
/* Só moveJogador() a altera, sempre depois de testar a colisão.      */
/* ------------------------------------------------------------------ */

float jogadorX = INICIO_X;  /* começa perto da casinha de vidro; a */
float jogadorY = 0.0f;      /* altura vem do terreno gerado        */
float jogadorZ = INICIO_Z;  /* (posicaoInicial, chamada em main)   */

/* Física vertical (semana 9). A altura deixa de ser controlada por
   teclas: velocidadeY (blocos/s) muda com a gravidade e jogadorNoChao
   diz se há um bloco sob os pés. Ambos são atualizados em moveJogador()
   e lidos em atualiza(). */
float velocidadeY = 0.0f;
int   jogadorNoChao = 0;

/* ------------------------------------------------------------------ */
/* Uma célula impede a passagem? Abaixo do fundo e em pedaço ainda    */
/* não gerado conta como sólido, para ninguém cair por um buraco que  */
/* ainda não existe; acima do teto deixa passar. Dentro, VAZIO, AGUA  */
/* e PLANTA deixam passar.                                            */
/* ------------------------------------------------------------------ */

int blocoSolido(int x, int y, int z)
{
    int tipo;

    if (y < 0) return 1;                    /* abaixo do fundo: piso */
    if (y >= ALTURA_MUNDO) return 0;        /* acima do teto: ar */
    if (!pedacoEm(pedacoDe(x), pedacoDe(z))) return 1;  /* não gerado */

    tipo = blocoNoMundo(x, y, z);
    return tipo != VAZIO && tipo != AGUA && tipo != PLANTA;
}

/* ------------------------------------------------------------------ */
/* Detecção de colisão: a caixa do personagem (AABB, alinhada aos     */
/* eixos, sem girar) com os pés em (x, y, z) toca algum bloco sólido? */
/* Em cada eixo a caixa cobre as células de floor(min) a floor(max),  */
/* e basta consultar essas células na matriz (no máximo 12).          */
/*                                                                    */
/* floorf, e não (int), porque o cast erra para coordenadas           */
/* negativas. FOLGA para que encostar numa face não conte como        */
/* sobrepor.                                                          */
/* ------------------------------------------------------------------ */

#define FOLGA 0.001f    /* encostar não é sobrepor */

/* Caixa qualquer, de largura x altura x largura, com os pés em
   (x, y, z). Serve ao personagem, aos inimigos e aos itens. */
int caixaLivre(float x, float y, float z, float largura, float altura)
{
    float meia = largura / 2.0f;
    int x0 = (int)floorf(x - meia), x1 = (int)floorf(x + meia - FOLGA);
    int y0 = (int)floorf(y),        y1 = (int)floorf(y + altura - FOLGA);
    int z0 = (int)floorf(z - meia), z1 = (int)floorf(z + meia - FOLGA);
    int cx, cy, cz;

    for (cx = x0; cx <= x1; cx++)
        for (cy = y0; cy <= y1; cy++)
            for (cz = z0; cz <= z1; cz++)
                if (blocoSolido(cx, cy, cz))
                    return 0;               /* a caixa toca um bloco sólido */
    return 1;
}

/* A caixa do personagem */
int posicaoLivre(float x, float y, float z)
{
    return caixaLivre(x, y, z, LARGURA_JOGADOR, ALTURA_JOGADOR);
}

/* ------------------------------------------------------------------ */
/* Resposta à colisão: o movimento é testado antes de ser aplicado,   */
/* um eixo por vez (x, z, y). Se um eixo bloqueia, os outros          */
/* continuam, e a caixa desliza rente à parede em vez de travar       */
/* na diagonal.                                                       */
/*                                                                    */
/* Deslocamentos maiores que PASSO_MAXIMO são divididos em pedaços,   */
/* para nenhum teste saltar por cima de uma parede (tunelamento).     */
/*                                                                    */
/* No eixo vertical (semana 9) o teste é o mesmo, mas a resposta diz  */
/* mais: descendo e bloqueado, há chão sob os pés, e a caixa é        */
/* apoiada no topo do bloco; subindo e bloqueado, a cabeça bateu no   */
/* teto. moveCaixa devolve os eixos bloqueados (BLOQ_), e quem chama  */
/* zera a velocidade vertical.                                        */
/* ------------------------------------------------------------------ */

/* Aplica um pedaço do deslocamento, já pequeno o bastante para não
   atravessar paredes */
static int movePedaco(float *x, float *y, float *z, float largura, float altura,
                      float dx, float dy, float dz)
{
    int bloqueios = 0;

    if (caixaLivre(*x + dx, *y, *z, largura, altura)) *x += dx;
    else if (dx != 0.0f) bloqueios |= BLOQ_X;

    if (caixaLivre(*x, *y, *z + dz, largura, altura)) *z += dz;
    else if (dz != 0.0f) bloqueios |= BLOQ_Z;

    if (caixaLivre(*x, *y + dy, *z, largura, altura)) {
        *y += dy;
    } else if (dy < 0.0f) {
        /* o passo é menor que 1 bloco, então os pés entraram só na célula
           de y = floor(y + dy): o topo dela é o novo chão */
        *y = floorf(*y + dy) + 1.0f;
        bloqueios |= BLOQ_BAIXO;
    } else if (dy > 0.0f) {
        bloqueios |= BLOQ_CIMA;
    }
    return bloqueios;
}

int moveCaixa(float *x, float *y, float *z, float largura, float altura,
              float dx, float dy, float dz)
{
    float comprimento = sqrtf(dx * dx + dy * dy + dz * dz);
    int pedacos = (int)ceilf(comprimento / PASSO_MAXIMO);
    int bloqueios = 0, i;

    if (pedacos < 1) pedacos = 1;           /* parado: um pedaço nulo */

    for (i = 0; i < pedacos; i++)
        bloqueios |= movePedaco(x, y, z, largura, altura,
                                dx / pedacos, dy / pedacos, dz / pedacos);
    return bloqueios;
}

void moveJogador(float dx, float dy, float dz)
{
    int b = moveCaixa(&jogadorX, &jogadorY, &jogadorZ,
                      LARGURA_JOGADOR, ALTURA_JOGADOR, dx, dy, dz);

    jogadorNoChao = (b & BLOQ_BAIXO) != 0;
    if (b & (BLOQ_BAIXO | BLOQ_CIMA))
        velocidadeY = 0.0f;                 /* pisou ou bateu a cabeça */
}

/* ================================================================== */
/* CÂMERA                                                             */
/*                                                                    */
/* Tudo o que decide COMO a cena é vista: a lente (projeção), a       */
/* direção do olhar a partir de yaw e pitch, a posição da câmera em   */
/* primeira e terceira pessoa e o desenho do personagem, que só aparece */
/* em terceira pessoa.                                                */
/* ================================================================== */


/* ------------------------------------------------------------------ */
/* Orientação e modo de câmera                                        */
/* yaw é o giro em torno do eixo vertical (0 olha para -z) e pitch a  */
/* inclinação (0 olha na horizontal, positivo para cima). O teclado   */
/* e o mouse os alteram; posicionaCamera() os usa a cada quadro.      */
/* ------------------------------------------------------------------ */

float yaw   = 0.0f;
float pitch = 0.0f;
int modoCamera = TERCEIRA_PESSOA;    /* começa vendo o personagem */

/* ------------------------------------------------------------------ */
/* Janela e projeção                                                  */
/* ------------------------------------------------------------------ */

int larguraJanela = 1024;       /* atualizados em redimensiona() */
int alturaJanela  = 768;
int projecaoOrtogonal = 0;      /* 0 perspectiva, 1 ortográfica (tecla P) */
float campoDeVisao = 60.0f;     /* graus; alterado pela roda do mouse */

/* ------------------------------------------------------------------ */
/* Projeção: monta a "lente" da câmera na matriz GL_PROJECTION.       */
/* Perspectiva (gluPerspective): campo de visão, proporção da janela, */
/* plano próximo e distante; o que está longe fica menor. Ortográfica */
/* (glOrtho): uma caixa, em que o tamanho não depende da distância. A */
/* proporção evita a imagem esticada. O plano próximo é 0.1 nos dois  */
/* modos: positivo, senão blocos atrás do olho entrariam na imagem.   */
/* Chamada ao redimensionar, na tecla P e no zoom.                    */
/* ------------------------------------------------------------------ */

void aplicaProjecao(void)
{
    double aspecto = (double)larguraJanela / alturaJanela;

    glMatrixMode(GL_PROJECTION);            /* as próximas operações mexem na lente */
    glLoadIdentity();

    if (projecaoOrtogonal)
        glOrtho(-10.0 * aspecto, 10.0 * aspecto, -10.0, 10.0, 0.1, 200.0);
    else
        gluPerspective(campoDeVisao, aspecto, 0.1, 200.0);

    glMatrixMode(GL_MODELVIEW);             /* volta para a matriz dos objetos */
}

/* ------------------------------------------------------------------ */
/* Redimensionamento (semana 4)                                       */
/* A GLUT chama esta função ao abrir a janela e sempre que ela muda   */
/* de tamanho. Guarda o tamanho (a projeção e o centro do mouse       */
/* dependem dele), ajusta a área de desenho e refaz a lente.          */
/* ------------------------------------------------------------------ */

void redimensiona(int largura, int altura)
{
    if (altura == 0) altura = 1;            /* evita divisão por zero */

    larguraJanela = largura;
    alturaJanela  = altura;

    glViewport(0, 0, largura, altura);      /* desenha na janela inteira */
    aplicaProjecao();
}

/* ------------------------------------------------------------------ */
/* Direção do olhar a partir de yaw e pitch (coordenadas esféricas).  */
/* O pitch divide o vetor unitário entre vertical, sen(pitch), e      */
/* horizontal, cos(pitch); o yaw distribui a parte horizontal entre x */
/* e z, com yaw 0 olhando para -z. Quem chama soma o vetor ao olho    */
/* para obter o alvo do gluLookAt.                                    */
/* ------------------------------------------------------------------ */

void direcaoDoOlhar(float *dx, float *dy, float *dz)
{
    float ry = yaw   * PI / 180.0f;
    float rp = pitch * PI / 180.0f;

    *dx =  sinf(ry) * cosf(rp);
    *dy =  sinf(rp);
    *dz = -cosf(ry) * cosf(rp);
}

/* ------------------------------------------------------------------ */
/* Personagem, desenhado só em terceira pessoa, como modelo           */
/* hierárquico. O corpo é levado aos pés do jogador e girado por      */
/* -yaw, para a frente local (-z) coincidir com a do olhar. Cada      */
/* braço e perna é desenhado pendurado abaixo da origem, girado ali e */
/* só então levado à articulação, para girar em torno do ombro ou do  */
/* quadril.                                                           */
/*                                                                    */
/* O balanço é BALANCO_MAXIMO x amplitude x sen(fase); a fase avança  */
/* com a distância andada (ver atualiza). Tudo fica a menos de 0.3 do */
/* eixo vertical, dentro da caixa de colisão em qualquer giro.        */
/* ------------------------------------------------------------------ */

/* Uma peça do boneco: caixa com o canto mínimo em (x, y, z) do sistema
   local atual e as medidas dadas */
static void caixa(int tipo, float x, float y, float z,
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
static void membro(float x, float y, float angulo, float largura,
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

void desenhaJogador(void)
{
    float quadril = COMPRIMENTO_MEMBRO;                 /* altura das articulações */
    float ombro   = 2.0f * COMPRIMENTO_MEMBRO;
    float meiaProf = PROFUNDIDADE_CORPO / 2.0f;
    float meiaCabeca = LADO_CABECA / 2.0f;
    float xPerna = LARGURA_PERNA / 2.0f;                /* centro de cada perna */
    float xBraco = (LARGURA_TRONCO + LARGURA_BRACO) / 2.0f;
    float angulo = BALANCO_MAXIMO * amplitudeCaminhada * sinf(faseCaminhada);

    glPushMatrix();
    glTranslatef(jogadorX, jogadorY, jogadorZ);         /* pés, centro da caixa */
    glRotatef(-yaw, 0.0f, 1.0f, 0.0f);                  /* frente do boneco = -z local */

    /* pernas (x negativo é a esquerda, x positivo a direita) */
    membro(-xPerna, quadril,  angulo, LARGURA_PERNA, CALCA, SAPATO, 0.1f);
    membro( xPerna, quadril, -angulo, LARGURA_PERNA, CALCA, SAPATO, 0.1f);

    /* tronco */
    caixa(CAMISA, -LARGURA_TRONCO / 2.0f, quadril, -meiaProf,
          LARGURA_TRONCO, COMPRIMENTO_MEMBRO, PROFUNDIDADE_CORPO);

    /* braços: manga curta e mão, em sentido oposto à perna do mesmo lado */
    membro(-xBraco, ombro, -angulo, LARGURA_BRACO, CAMISA, PELE, 0.45f);
    membro( xBraco, ombro,  angulo, LARGURA_BRACO, CAMISA, PELE, 0.45f);

    /* cabeça, de ombro até ombro + LADO_CABECA (perto de ALTURA_JOGADOR) */
    caixa(PELE, -meiaCabeca, ombro, -meiaCabeca,
          LADO_CABECA, LADO_CABECA, LADO_CABECA);

    /* cabelo: casca 0.01 maior dos lados, em cima e atrás, da altura dos
       olhos para cima; a frente dela fica dentro da cabeça, atrás do rosto */
    caixa(CABELO, -meiaCabeca - 0.01f, ombro + 0.15f, -meiaCabeca + 0.01f,
          LADO_CABECA + 0.02f, LADO_CABECA - 0.14f, LADO_CABECA);

    /* franja: faixa de cabelo no alto da testa */
    caixa(CABELO, -meiaCabeca, ombro + LADO_CABECA - 0.05f, -meiaCabeca - 0.01f,
          LADO_CABECA, 0.05f, 0.01f);

    /* olhos, na altura ALTURA_OLHOS: branco por fora, íris por dentro */
    caixa(OLHO_BRANCO, -0.14f, ALTURA_OLHOS - 0.03f, -meiaCabeca - 0.01f,
          0.1f, 0.05f, 0.01f);
    caixa(OLHO_BRANCO,  0.04f, ALTURA_OLHOS - 0.03f, -meiaCabeca - 0.01f,
          0.1f, 0.05f, 0.01f);
    caixa(OLHO, -0.09f, ALTURA_OLHOS - 0.03f, -meiaCabeca - 0.015f,
          0.05f, 0.05f, 0.01f);
    caixa(OLHO,  0.04f, ALTURA_OLHOS - 0.03f, -meiaCabeca - 0.015f,
          0.05f, 0.05f, 0.01f);

    glPopMatrix();
}

/* ------------------------------------------------------------------ */
/* Câmera: gluLookAt(olho, alvo, cima) com os mesmos dados nos dois   */
/* modos. Primeira pessoa: olho na altura dos olhos, alvo logo à      */
/* frente na direção do olhar. Terceira pessoa: olho DISTANCIA_CAMERA */
/* atrás, só no plano do chão, e ELEVACAO_CAMERA acima, para a câmera */
/* nunca entrar no chão; o alvo é a cabeça, deslocada na vertical     */
/* pelo pitch.                                                        */
/* ------------------------------------------------------------------ */

void posicionaCamera(void)
{
    float dx, dy, dz, olhoX, olhoY, olhoZ;
    float cabecaX = jogadorX;
    float cabecaY = jogadorY + ALTURA_OLHOS;
    float cabecaZ = jogadorZ;

    direcaoDoOlhar(&dx, &dy, &dz);
    posicaoDoOlho(&olhoX, &olhoY, &olhoZ);

    if (modoCamera == PRIMEIRA_PESSOA) {
        gluLookAt(olhoX, olhoY, olhoZ,
                  olhoX + dx, olhoY + dy, olhoZ + dz,
                  0.0, 1.0, 0.0);
    } else {
        gluLookAt(olhoX, olhoY, olhoZ,
                  cabecaX,                               /* olha o personagem, */
                  cabecaY + dy * DISTANCIA_CAMERA,       /* inclinado pelo pitch */
                  cabecaZ,
                  0.0, 1.0, 0.0);
    }
}

/* ------------------------------------------------------------------ */
/* Configuração do ciclo de dia e noite: define a estrutura Cor,       */
/* utilizada para representar cores RGB, e a função lerp(), que      */
/* realiza a interpolação entre duas cores. Também são definidos     */
/* o ângulo e a inclinação do percurso solar, a duração do ciclo e    */
/* as cores utilizadas para representar o céu e a iluminação durante */
/* o dia e a noite. Essas variáveis são atualizadas conforme a        */
/* passagem do tempo, permitindo a transição gradual entre os períodos.*/
/* ------------------------------------------------------------------ */

typedef struct { float r, g, b; } Cor;

static Cor lerp(Cor a, Cor b, float t)
{
Cor c = { a.r + (b.r - a.r) * t,
            a.g + (b.g - a.g) * t,
              a.b + (b.b - a.b) * t };
    return c;
}

#define INCLINACAO_SOL (25.0f * PI / 180.0f)    /* o caminho do sol é inclinado, para as faces +z e -z também receberem luz */

float brilhoDoCeu = 1.0f;       /* 0,25 noite a 1 dia; escurece a água */
float anguloSol = 60.0f;        /* graus: 0 nasce, 90 meio-dia, 180 se põe, 270 meia-noite */
float duracaoCiclo = 180.0f;    /* segundos por volta; a tecla T alterna com 20 */

Cor corHorizonte = { 0.53f, 0.81f, 0.92f };     /* a cada quadro, essas cores são atualizadas */
Cor corZenite    = { 0.25f, 0.50f, 0.90f };

static const Cor zenDia   = { 0.25f, 0.50f, 0.90f }, zenNoite = { 0.01f, 0.01f, 0.06f };
static const Cor horDia   = { 0.53f, 0.81f, 0.92f }, horNoite = { 0.04f, 0.05f, 0.12f };
static const Cor luzDia   = { 1.00f, 0.96f, 0.88f }, luzNoite = { 0.10f, 0.12f, 0.25f };
static const Cor ambDia   = { 0.35f, 0.35f, 0.40f }, ambNoite = { 0.07f, 0.07f, 0.14f };

/* ------------------------------------------------------------------ */
/* Carregamento dos astros: a função carregaAstro() lê as imagens do   */
/* sol e da lua no formato PPM e converte seus dados para RGBA.        */
/* Uma cor específica (magenta) é utilizada como transparência,       */
/* permitindo que apenas o desenho dos astros seja exibido, sem       */
/* o fundo da imagem. As texturas são enviadas para a GPU e utilizam   */
/* filtragem NEAREST para preservar a aparência pixelada do jogo.     */
/* ------------------------------------------------------------------ */

GLuint texSol, texLua;

static GLuint carregaAstro(const char *nome)
{
    int l, a, i;
    unsigned char *rgb = lerPPM(nome, &l, &a);
    unsigned char *rgba;
    GLuint tex;

    if (rgb == NULL) { printf("Erro: não consegui ler %s\n", nome); exit(1); }

    rgba = (unsigned char *)malloc(4 * l * a);
    for (i = 0; i < l * a; i++) {
        rgba[4*i]   = rgb[3*i];
        rgba[4*i+1] = rgb[3*i+1];
        rgba[4*i+2] = rgb[3*i+2];
        rgba[4*i+3] = (rgb[3*i] == 255 && rgb[3*i+1] == 0 && rgb[3*i+2] == 255) ? 0 : 255;
    }

    glGenTextures(1, &tex);
    glBindTexture(GL_TEXTURE_2D, tex);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, l, a, 0, GL_RGBA, GL_UNSIGNED_BYTE, rgba);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);   /* pixelado, como o resto */
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
    glBindTexture(GL_TEXTURE_2D, atlas);

    free(rgb);
    free(rgba);
    return tex;
}

/* ------------------------------------------------------------------ */
/* Cálculo da posição solar e atualização da iluminação: a função    */
/* direcaoDoSol() determina a direção da luz conforme o ângulo do sol, */
/* considerando a inclinação do seu percurso. A função suave()       */
/* suaviza as transições entre os valores, evitando mudanças bruscas. */
/* Já atualizaCeuELuz() utiliza a altura do sol para interpolar as     */
/* cores do céu, da luz ambiente e da iluminação direta. Também       */
/* atualiza a posição da fonte de luz, a cor da neblina e a cor usada  */
/* para limpar a tela, fazendo o ambiente acompanhar o ciclo.         */
/* ------------------------------------------------------------------ */

static void direcaoDoSol(float a, float *x, float *y, float *z)
{
    *x = cosf(a);
    *y = sinf(a) * cosf(INCLINACAO_SOL);
    *z = sinf(a) * sinf(INCLINACAO_SOL);
}

static float suave(float t)                     /* 0..1 com transição suave */
{
    if (t < 0.0f) t = 0.0f;
    if (t > 1.0f) t = 1.0f;
    return t * t * (3.0f - 2.0f * t);
}

void atualizaCeuELuz(void)
{
    float a = anguloSol * PI / 180.0f;
    float altura = sinf(a);                             /* +1 meio-dia, -1 meia-noite */
    float t = suave((altura + 0.15f) / 0.35f);          /* 0 noite, 1 dia */
    float forca = suave(fabsf(altura) / 0.25f);         /* a luz direta some perto do horizonte */
    float sx, sy, sz, sinal = (altura >= 0.0f) ? 1.0f : -1.0f;
    Cor luz, amb;
    GLfloat pos[4], dif[4], esp[4], am4[4], neb[4];

    direcaoDoSol(a, &sx, &sy, &sz);

    corZenite    = lerp(zenNoite, zenDia, t);
    corHorizonte = lerp(horNoite, horDia, t);
    luz = lerp(luzNoite, luzDia, t);
    amb = lerp(ambNoite, ambDia, t);

    /* de dia a luz vem do sol; de noite, da lua (lado oposto) */
    pos[0] = sinal * sx; pos[1] = sinal * sy; pos[2] = sinal * sz; pos[3] = 0.0f;
    dif[0] = luz.r * forca; dif[1] = luz.g * forca; dif[2] = luz.b * forca; dif[3] = 1.0f;
    am4[0] = amb.r; am4[1] = amb.g; am4[2] = amb.b; am4[3] = 1.0f;
    neb[0] = corHorizonte.r; neb[1] = corHorizonte.g; neb[2] = corHorizonte.b; neb[3] = 1.0f;

    if (modoLuzPontual) {                               /* tecla O: a lâmpada */
        defineLuzDoCenario();
        dif[0] = dif[1] = dif[2] = 0.9f;
    } else {
        glLightfv(GL_LIGHT0, GL_POSITION, pos);         /* depois do gluLookAt! */
    }
    /* teclas 1, 2 e 3 na demonstração: só ambiente, + difusa, + especular */
    esp[0] = dif[0] * 0.85f; esp[1] = dif[1] * 0.85f; esp[2] = dif[2] * 0.85f; esp[3] = 1.0f;
    if (modoComponentesLuz < 3) esp[0] = esp[1] = esp[2] = 0.0f;
    if (modoComponentesLuz < 2) dif[0] = dif[1] = dif[2] = 0.0f;
    glLightfv(GL_LIGHT0, GL_DIFFUSE, dif);
    glLightfv(GL_LIGHT0, GL_SPECULAR, esp);
    brilhoDoCeu = 0.25f + 0.75f * t;                    /* para o shader da água */
    glLightModelfv(GL_LIGHT_MODEL_AMBIENT, am4);
    glFogfv(GL_FOG_COLOR, neb);                         /* neblina = cor do horizonte */
    glClearColor(neb[0], neb[1], neb[2], 1.0f);
}

/* ------------------------------------------------------------------ */
/* Representação dos astros: a função astro() desenha o sol ou a lua  */
/* utilizando uma textura aplicada sobre um quadrilátero. O tamanho e */
/* a distância do objeto são definidos pelos parâmetros da função.   */
/* O quadrilátero é desenhado em um plano perpendicular ao eixo X,    */
/* permitindo representar os astros no domo celeste.                 */
/* ------------------------------------------------------------------ */

static void astro(GLuint tex, float tam, float dist)
{
    glBindTexture(GL_TEXTURE_2D, tex);
    glBegin(GL_QUADS);                  /* quadrado no plano x = dist, de frente para a origem */
    glTexCoord2f(0, 1); glVertex3f(dist, -tam, -tam);
    glTexCoord2f(1, 1); glVertex3f(dist, -tam,  tam);
    glTexCoord2f(1, 0); glVertex3f(dist,  tam,  tam);
    glTexCoord2f(0, 0); glVertex3f(dist,  tam, -tam);
    glEnd();
}

/* ------------------------------------------------------------------ */
/* Renderização do domo celeste: a função desenhaDomo() constrói uma  */
/* esfera celeste simplificada utilizando faixas e fatias de          */
/* quadriláteros, com interpolação de cores entre o horizonte e o      */
/* zênite. O domo acompanha a posição da câmera, dando a impressão de  */
/* que o céu envolve o jogador.                                        */
/*                                                                    */
/* Também são desenhados o sol e a lua, posicionados conforme o       */
/* ângulo do ciclo. A lua aparece no lado oposto ao sol, e ambos       */
/* desaparecem parcialmente abaixo do horizonte. Para a renderização, */
/* são ajustados temporariamente os estados de profundidade,          */
/* iluminação, neblina, texturas e transparência.                     */
/* ------------------------------------------------------------------ */

void desenhaDomo(void)
{
    const int FAIXAS = 12, FATIAS = 24;
    const float ELEV_MIN = -PI / 8.0f;      /* um pouco abaixo do horizonte */
    float ox, oy, oz;
    int i, j, k;

    if (projecaoOrtogonal) return;          /* o domo não faz sentido na ortográfica */

    posicaoDoOlho(&ox, &oy, &oz);

    glPushMatrix();
    glTranslatef(ox, oy, oz);               /* regra 1: preso à câmera */

    glDepthMask(GL_FALSE);                  /* regra 2: sem profundidade */
    glDisable(GL_LIGHTING);
    glDisable(GL_FOG);
    glDisable(GL_TEXTURE_2D);
    glDisable(GL_CULL_FACE);

    for (i = 0; i < FAIXAS; i++) {          /* uma faixa por anel de altura */
        float e0 = ELEV_MIN + (PI / 2 - ELEV_MIN) * i / FAIXAS;
        float e1 = ELEV_MIN + (PI / 2 - ELEV_MIN) * (i + 1) / FAIXAS;
        float e[2];
        e[0] = e0; e[1] = e1;

        glBegin(GL_QUAD_STRIP);
        for (j = 0; j <= FATIAS; j++) {
            float az = 2.0f * PI * j / FATIAS;
            for (k = 0; k < 2; k++) {
                float u = sinf(e[k]);       /* 0 no horizonte, 1 no zênite */
                Cor c;
                if (u < 0.0f) u = 0.0f;
                u = powf(u, 0.6f);          /* faixa do horizonte mais larga */
                c = lerp(corHorizonte, corZenite, u);
                glColor3f(c.r, c.g, c.b);
                glVertex3f(cosf(e[k]) * cosf(az),
                           sinf(e[k]),
                           cosf(e[k]) * sinf(az));
            }
        }
        glEnd();
    }

    /* --- sol e lua: presos ao céu, não são billboards --- */
    glEnable(GL_TEXTURE_2D);
    glEnable(GL_BLEND);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
    glColor3f(1.0f, 1.0f, 1.0f);

    if (sinf(anguloSol * PI / 180.0f) > -0.2f) {        /* some abaixo do horizonte */
        glPushMatrix();
        glRotatef(25.0f, 1, 0, 0);                      /* a mesma inclinação da luz */
        glRotatef(anguloSol, 0, 0, 1);                  /* o ângulo que gira a luz */
        astro(texSol, 0.08f, 0.9f);
        glPopMatrix();
    }
    if (sinf(anguloSol * PI / 180.0f) < 0.2f) {
        glPushMatrix();
        glRotatef(25.0f, 1, 0, 0);
        glRotatef(anguloSol + 180.0f, 0, 0, 1);         /* lua: lado oposto ao sol */
        astro(texLua, 0.06f, 0.9f);
        glPopMatrix();
    }

    glDisable(GL_BLEND);
    glBindTexture(GL_TEXTURE_2D, atlas);

    glDepthMask(GL_TRUE);                   /* devolve o estado */
    glEnable(GL_CULL_FACE);
    glEnable(GL_TEXTURE_2D);
    glEnable(GL_FOG);
    glEnable(GL_LIGHTING);
    glPopMatrix();
}

/* ================================================================== */
/* SELEÇÃO DE BLOCOS                                                  */
/*                                                                    */
/* Como o jogo sabe qual bloco o jogador quer quebrar: um raio parte  */
/* da câmera na direção do olhar, e a primeira célula sólida da       */
/* matriz ao longo dele, dentro do alcance, é a escolhida. A mira é o */
/* centro da tela.                                                    */
/* ================================================================== */


Alvo alvo;                          /* calculado a cada quadro, em atualiza() */
int  inimigoMirado = -1;

/* ------------------------------------------------------------------ */
/* Percurso em grade (Amanatides e Woo)                               */
/* O raio é origem + t x direção, com a direção de comprimento 1, então */
/* t é a distância em blocos. Em cada eixo o algoritmo guarda:        */
/*   tX   o t em que o raio cruza a PRÓXIMA fronteira de célula em x  */
/*   dX   quanto t cresce para cruzar uma célula inteira em x (1/|dx|) */
/* (idem em y e z). A cada passo, cruza-se a fronteira mais próxima,  */
/* a de menor t, e só aquele eixo avança: soma de dX em tX e uma      */
/* célula a mais em x. O laço usa apenas somas e comparações, e visita */
/* exatamente as células atravessadas, em ordem, cada uma uma vez.    */
/*                                                                    */
/* Devolve 1 se achou um bloco selecionável (blocoSelecionavel) com   */
/* entrada em t entre inicio e fim. resultado recebe a célula         */
/* atingida (a que se quebra) e a célula visitada logo antes dela, vazia */
/* e encostada na face atingida (onde se coloca): sem calcular qual   */
/* face foi atingida. Células fora da matriz são só atravessadas.     */
/* ------------------------------------------------------------------ */

/* A água não é alvo: o raio passa por ela, como no Minecraft */
int blocoSelecionavel(int tipo)
{
    return tipo != VAZIO && tipo != AGUA;
}

int percursoEmGrade(float ox, float oy, float oz, float dx, float dy, float dz,
                    float inicio, float fim, Alvo *resultado)
{
    int x = (int)floorf(ox), y = (int)floorf(oy), z = (int)floorf(oz);
    int passoX = dx > 0.0f ? 1 : -1;
    int passoY = dy > 0.0f ? 1 : -1;
    int passoZ = dz > 0.0f ? 1 : -1;
    float deltaX = dx != 0.0f ? fabsf(1.0f / dx) : INFINITO;
    float deltaY = dy != 0.0f ? fabsf(1.0f / dy) : INFINITO;
    float deltaZ = dz != 0.0f ? fabsf(1.0f / dz) : INFINITO;
    /* t até a primeira fronteira: distância até a face da célula, na
       direção em que o raio anda, dividida pela velocidade nesse eixo */
    float tX = dx > 0.0f ? (x + 1 - ox) / dx : dx < 0.0f ? (ox - x) / -dx : INFINITO;
    float tY = dy > 0.0f ? (y + 1 - oy) / dy : dy < 0.0f ? (oy - y) / -dy : INFINITO;
    float tZ = dz > 0.0f ? (z + 1 - oz) / dz : dz < 0.0f ? (oz - z) / -dz : INFINITO;
    float t;

    resultado->acertou = 0;

    for (;;) {
        int ax = x, ay = y, az = z;         /* a célula de onde estamos saindo */

        if (tX < tY && tX < tZ)  { t = tX; x += passoX; tX += deltaX; }
        else if (tY < tZ)        { t = tY; y += passoY; tY += deltaY; }
        else                     { t = tZ; z += passoZ; tZ += deltaZ; }

        if (t > fim) return 0;              /* passou do alcance */

        if (t >= inicio && dentroDoMundo(x, y, z) &&
            blocoSelecionavel(blocoNoMundo(x, y, z))) {
            resultado->acertou = 1;
            resultado->x = x;  resultado->y = y;  resultado->z = z;
            resultado->ax = ax; resultado->ay = ay; resultado->az = az;
            resultado->distancia = t;
            return 1;
        }
    }
}

/* ------------------------------------------------------------------ */
/* O raio da mira é o que passa pelo centro da tela:                  */
/*   primeira pessoa  sai dos olhos, na direção do olhar              */
/*   terceira pessoa  sai da câmera, na direção do alvo do gluLookAt  */
/*                    (a cabeça, inclinada pelo pitch), para a mira   */
/*                    apontar para onde se vê. O trecho entre a       */
/*                    câmera e o personagem é ignorado (inicio):      */
/*                    o alcance conta a partir da cabeça.             */
/* ------------------------------------------------------------------ */

void raioDaMira(float *ox, float *oy, float *oz, float *dx, float *dy, float *dz,
                float *inicio, float *fim)
{
    posicaoDoOlho(ox, oy, oz);
    direcaoDoOlhar(dx, dy, dz);
    *inicio = 0.0f;

    if (modoCamera == TERCEIRA_PESSOA) {
        float alvoX = jogadorX;
        float alvoY = jogadorY + ALTURA_OLHOS + *dy * DISTANCIA_CAMERA;
        float alvoZ = jogadorZ;
        float vx = alvoX - *ox, vy = alvoY - *oy, vz = alvoZ - *oz;
        float comprimento = sqrtf(vx * vx + vy * vy + vz * vz);

        *dx = vx / comprimento;
        *dy = vy / comprimento;
        *dz = vz / comprimento;
        *inicio = comprimento;
    }
    *fim = *inicio + ALCANCE;
}

/* ------------------------------------------------------------------ */
/* Seleção do quadro: o bloco sob a mira e o inimigo sob a mira. Se o */
/* inimigo está mais perto que o bloco, é ele o alvo (ver Bloco 5).   */
/* Chamada a cada quadro, depois que a câmera e os inimigos se        */
/* moveram, e depois de cada edição do mundo.                         */
/* ------------------------------------------------------------------ */

void atualizaMira(void)
{
    float ox, oy, oz, dx, dy, dz, inicio, fim;
    float melhor;
    int i;

    raioDaMira(&ox, &oy, &oz, &dx, &dy, &dz, &inicio, &fim);
    percursoEmGrade(ox, oy, oz, dx, dy, dz, inicio, fim, &alvo);

    inimigoMirado = -1;
    melhor = alvo.acertou ? alvo.distancia : INFINITO;

    for (i = 0; i < numInimigos; i++) {
        const Inimigo *e = &inimigos[i];
        float minimo[3] = { e->x - LARGURA_INIMIGO / 2.0f, e->y,
                            e->z - LARGURA_INIMIGO / 2.0f };
        float maximo[3] = { e->x + LARGURA_INIMIGO / 2.0f, e->y + ALTURA_INIMIGO,
                            e->z + LARGURA_INIMIGO / 2.0f };
        float t;

        if (raioContraCaixa(ox, oy, oz, dx, dy, dz, minimo, maximo, &t) &&
            t >= inicio && t <= fim && t < melhor) {
            melhor = t;
            inimigoMirado = i;
        }
    }
}

/* ------------------------------------------------------------------ */
/* Contorno do bloco selecionado: as 12 arestas de um cubo em arame,  */
/* pretas, com textura, iluminação e neblina desligadas. O cubo é     */
/* FOLGA_CONTORNO maior que o bloco em todos os lados: linhas         */
/* exatamente sobre as faces empatariam com elas no buffer de         */
/* profundidade e piscariam. Desenhado depois de toda a cena.         */
/* ------------------------------------------------------------------ */

static const int arestasDoCubo[12][2][3] = {
    { {0,0,0}, {1,0,0} }, { {0,1,0}, {1,1,0} }, { {0,0,1}, {1,0,1} }, { {0,1,1}, {1,1,1} },
    { {0,0,0}, {0,1,0} }, { {1,0,0}, {1,1,0} }, { {0,0,1}, {0,1,1} }, { {1,0,1}, {1,1,1} },
    { {0,0,0}, {0,0,1} }, { {1,0,0}, {1,0,1} }, { {0,1,0}, {0,1,1} }, { {1,1,0}, {1,1,1} },
};

void desenhaContorno(void)
{
    int i;

    if (!alvo.acertou || inimigoMirado >= 0) return;    /* nada a destacar */

    glDisable(GL_TEXTURE_2D);
    glDisable(GL_LIGHTING);
    glDisable(GL_FOG);
    glLineWidth(2.0f);
    glColor3f(0.0f, 0.0f, 0.0f);

    glPushMatrix();
    glTranslatef(alvo.x - FOLGA_CONTORNO, alvo.y - FOLGA_CONTORNO,
                 alvo.z - FOLGA_CONTORNO);
    glScalef(1.0f + 2.0f * FOLGA_CONTORNO, 1.0f + 2.0f * FOLGA_CONTORNO,
             1.0f + 2.0f * FOLGA_CONTORNO);
    glBegin(GL_LINES);
    for (i = 0; i < 12; i++) {
        glVertex3f((float)arestasDoCubo[i][0][0], (float)arestasDoCubo[i][0][1],
                   (float)arestasDoCubo[i][0][2]);
        glVertex3f((float)arestasDoCubo[i][1][0], (float)arestasDoCubo[i][1][1],
                   (float)arestasDoCubo[i][1][2]);
    }
    glEnd();
    glPopMatrix();

    glEnable(GL_TEXTURE_2D);
}


/* ================================================================== */
/* EDIÇÃO DO MUNDO                                                    */
/*                                                                    */
/* Editar o mundo é só alterar a matriz: quebrar grava VAZIO na célula */
/* atingida, e colocar grava o tipo escolhido na célula anterior. O   */
/* desenho, a colisão e a remoção de faces ocultas já consultam a     */
/* matriz a cada quadro (nada é guardado antes), então refletem a     */
/* mudança sem código extra; não há faces calculadas para refazer.    */
/* ================================================================== */


/* O tipo colocado é o do espaço escolhido na barra de itens da
   semana 10 (teclas 1 a 9 ou roda do mouse): tiposItens[itemSelecionado]. */

/* Botão esquerdo: a célula atingida vira ar e um item do mesmo tipo
   aparece no meio dela. Cai se não houver apoio embaixo. */
void quebraBloco(void)
{
    int tipo = blocoNoMundo(alvo.x, alvo.y, alvo.z);

    colocaBloco(VAZIO, alvo.x, alvo.y, alvo.z);
    registraAlteracao(alvo.x, alvo.y, alvo.z, VAZIO);   /* lembrada ao regerar */
    if (tipo != VAZIO)                      /* som e fragmentos (semana 11) */
        s11_break(tipo, (float)alvo.x, (float)alvo.y, (float)alvo.z);
    criaItem(tipo, alvo.x + 0.5f, alvo.y + 0.5f - LADO_ITEM / 2.0f, alvo.z + 0.5f);
    atualizaMira();                         /* há outra coisa sob a mira agora */
}

/* Botão direito: o bloco escolhido vai para a célula anterior, se ela
   estiver livre (ar ou água) e nenhuma caixa ficar presa dentro dele.
   O teste é o da colisão: coloca, pergunta se a caixa do personagem
   (e as dos inimigos) ainda cabe, e desfaz se não couber. */
void colocaBlocoMirado(void)
{
    int tipo = tiposItens[itemSelecionado];
    int anterior, ok, i;

    if (!dentroDoMundo(alvo.ax, alvo.ay, alvo.az)) return;
    anterior = blocoNoMundo(alvo.ax, alvo.ay, alvo.az);
    if (anterior != VAZIO && anterior != AGUA) return;
    if (CONSOME_ITENS && contagem[tipo] <= 0) return;

    colocaBloco(tipo, alvo.ax, alvo.ay, alvo.az);

    ok = posicaoLivre(jogadorX, jogadorY, jogadorZ);
    for (i = 0; i < numInimigos; i++)
        if (!caixaLivre(inimigos[i].x, inimigos[i].y, inimigos[i].z,
                        LARGURA_INIMIGO, ALTURA_INIMIGO))
            ok = 0;
    if (!ok) {                              /* prenderia alguém: desfaz */
        colocaBloco(anterior, alvo.ax, alvo.ay, alvo.az);
        return;
    }
    registraAlteracao(alvo.ax, alvo.ay, alvo.az, tipo);  /* lembrada ao regerar */
    s11_place(tipo, (float)alvo.ax, (float)alvo.ay, (float)alvo.az);  /* som */

    if (CONSOME_ITENS) {
        contagem[tipo]--;
        tituloSujo = 1;
    }
    atualizaMira();
}

/* Um clique, por evento (glutMouseFunc): o esquerdo ataca o inimigo sob
   a mira, se houver (ele só é alvo se estiver mais perto que o bloco), e
   senão quebra o bloco; o direito coloca. Usa o resultado do quadro. */
void cliqueEdicao(int botao)
{
    if (botao == GLUT_LEFT_BUTTON) {
        if (inimigoMirado >= 0)  atacaInimigo(inimigoMirado);
        else if (alvo.acertou)   quebraBloco();
    } else if (botao == GLUT_RIGHT_BUTTON && alvo.acertou) {
        colocaBlocoMirado();
    }
}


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
int  contagem[NUM_TIPOS];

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


/* ================================================================== */
/* INIMIGOS                                                           */
/*                                                                    */
/* Caixas articuladas (tronco, cabeça, braços e pernas), com a mesma  */
/* física do personagem. Perseguem o jogador, ferem por contato,      */
/* recuam quando atingidos e, sem vida, somem deixando um item. Só    */
/* surgem à noite.                                                    */
/* ================================================================== */


Inimigo inimigos[MAX_INIMIGOS];
int     numInimigos = 0;
int     vidaJogador = VIDA_JOGADOR;
float   invulnerabilidade = 0.0f;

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

    if (numInimigos >= MAX_INIMIGOS) return 0;
    e = &inimigos[numInimigos++];
    e->x = x;  e->y = y;  e->z = z;
    e->vy = 0.0f;  e->kx = 0.0f;  e->kz = 0.0f;
    e->yaw = 0.0f;
    e->fase = 0.0f;  e->amplitude = 0.0f;
    e->ferido = 0.0f;
    e->vida = VIDA_INIMIGO;
    return 1;
}

static void removeInimigo(int i)
{
    inimigos[i] = inimigos[--numInimigos];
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
    float dx = jogadorX - e->x, dz = jogadorZ - e->z;
    float distancia = sqrtf(dx * dx + dz * dz);
    float mx = 0.0f, mz = 0.0f;
    float antesX = e->x, antesZ = e->z, andou;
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

    e->vy -= GRAVIDADE * dt;
    if (e->vy < -VELOCIDADE_QUEDA_MAXIMA) e->vy = -VELOCIDADE_QUEDA_MAXIMA;

    b = moveCaixa(&e->x, &e->y, &e->z, LARGURA_INIMIGO, ALTURA_INIMIGO,
                  vx * dt, e->vy * dt, vz * dt);
    if (b & (BLOQ_BAIXO | BLOQ_CIMA)) e->vy = 0.0f;
    if ((b & BLOQ_BAIXO) && (b & (BLOQ_X | BLOQ_Z)) && (mx != 0.0f || mz != 0.0f))
        e->vy = VELOCIDADE_PULO;            /* um bloco na frente: pula */

    andou = sqrtf((e->x - antesX) * (e->x - antesX) +
                  (e->z - antesZ) * (e->z - antesZ));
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
        if (tipo == AGUA || tipo == FOLHA || tipo == TRONCO || tipo == VIDRO)
            return -1;
        return caixaLivre(x + 0.5f, (float)(y + 1), z + 0.5f,
                          LARGURA_INIMIGO, ALTURA_INIMIGO) ? y + 1 : -1;
    }
    return -1;
}

static float tempoSurgir = INTERVALO_SPAWN;
static float tempoSumir  = 1.0f;

static void surgeEDesaparece(float dt)
{
    int tentativa;

    if (!ehNoite()) {
        if (DESAPARECEM_DE_DIA && numInimigos > 0) {
            tempoSumir -= dt;               /* um por segundo, sem item */
            if (tempoSumir <= 0.0f) {
                removeInimigo(0);
                tempoSumir = 1.0f;
            }
        }
        return;
    }

    tempoSurgir -= dt;
    if (tempoSurgir > 0.0f || numInimigos >= MAX_INIMIGOS) return;
    tempoSurgir = INTERVALO_SPAWN;

    for (tentativa = 0; tentativa < 20; tentativa++) {
        /* perto do personagem, até 16 colunas para cada lado; o rand()
           serve aqui: o lugar em que o zumbi surge não precisa se repetir */
        int x = (int)floorf(jogadorX) + rand() % 33 - 16;
        int z = (int)floorf(jogadorZ) + rand() % 33 - 16;
        float dx = x + 0.5f - jogadorX, dz = z + 0.5f - jogadorZ;
        int y;

        if (dx * dx + dz * dz < DISTANCIA_SPAWN * DISTANCIA_SPAWN) continue;
        y = chaoParaSurgir(x, z);
        if (y < 0) continue;
        criaInimigo(x + 0.5f, (float)y, z + 0.5f);
        return;
    }
}

/* O personagem volta ao início com a vida cheia, e os inimigos somem */
void reapareceJogador(void)
{
    posicaoInicial();                       /* gera o início e põe no chão */
    vidaJogador = VIDA_JOGADOR;
    invulnerabilidade = 2.0f;
    numInimigos = 0;
    tituloSujo = 1;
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
    if (invulnerabilidade > 0.0f) invulnerabilidade -= dt;

    for (i = 0; i < numInimigos; i++) {
        Inimigo *e = &inimigos[i];

        atualizaInimigo(e, dt);

        if (invulnerabilidade <= 0.0f &&
            fabsf(e->x - jogadorX) < LARGURA_INIMIGO / 2.0f + LARGURA_JOGADOR / 2.0f &&
            fabsf(e->z - jogadorZ) < LARGURA_INIMIGO / 2.0f + LARGURA_JOGADOR / 2.0f &&
            e->y < jogadorY + ALTURA_JOGADOR && jogadorY < e->y + ALTURA_INIMIGO) {
            vidaJogador -= DANO_CONTATO;
            invulnerabilidade = INVULNERAVEL_TEMPO;
            tituloSujo = 1;
            s11_dano_jogador(vidaJogador <= 0); /* um som por dano efetivo */
            if (vidaJogador <= 0) {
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
    Inimigo *e = &inimigos[i];
    float dx = e->x - jogadorX, dz = e->z - jogadorZ;
    float distancia = sqrtf(dx * dx + dz * dz);

    if (distancia < 0.001f) { dx = 0.0f; dz = -1.0f; distancia = 1.0f; }

    s11_hit(e->x, e->y + 1.0f, e->z);       /* som e fragmentos (semana 11) */
    e->vida -= DANO_ATAQUE;
    e->ferido = 0.3f;
    e->kx = dx / distancia * RECUO_HORIZONTAL;
    e->kz = dz / distancia * RECUO_HORIZONTAL;
    e->vy = RECUO_VERTICAL;

    if (e->vida <= 0) {
        criaItem(ZUMBI_PELE, e->x, e->y, e->z);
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
    glTranslatef(e->x, e->y, e->z);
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


/* ================================================================== */
/* DIA E NOITE                                                        */
/*                                                                    */
/* O relógio é o ângulo do sol da semana 8 (anguloSol, atualizado em  */
/* atualiza()). A altura do sol é sen(ângulo): positiva de dia,       */
/* negativa à noite. Os inimigos usam isto para saber quando surgir.  */
/* ================================================================== */


int ehNoite(void)
{
    return sinf(anguloSol * PI / 180.0f) < -0.15f;
}


/* ================================================================== */
/* ÁUDIO E PARTÍCULAS (semana 11)                                     */
/*                                                                    */
/* Sons dos eventos do jogo (quebrar, colocar, pular, recolher,       */
/* atingir, levar dano), passos conforme o material sob os pés, sons  */
/* contínuos de fogo e água que vêm da posição deles (áudio           */
/* posicional) e ambiente de dia e de noite. O áudio usa a miniaudio  */
/* (miniaudio.h, biblioteca de um arquivo só, domínio público ou      */
/* MIT-0, https://github.com/mackron/miniaudio). Os WAV ficam em      */
/* sons/; origem e créditos em ORIGEM_E_LICENCAS.md e                 */
/* FONTES_DOS_SONS.md.                                                */
/*                                                                    */
/* Partículas: fragmentos de bloco, fumaça e faíscas da fogueira,     */
/* respingos na água e poeira ao aterrissar, num vetor fixo de        */
/* S11_CAPACIDADE posições, desenhadas como billboards (a mesma       */
/* geometria dos itens da semana 8, desenhaBillboard).                */
/*                                                                    */
/* Os sons são tocados nos eventos e em atualiza(), nunca no desenho. */
/* ================================================================== */


#define S11_FRAGMENTO 0
#define S11_FUMACA    1
#define S11_FAISCA    2
#define S11_RESPINGO  3
#define S11_POEIRA    4

typedef struct {
    float x, y, z, vx, vy, vz, vida, total, tamanho, r, g, b, alpha;
    int tipo, vivo;
} S11Particula;

static S11Particula particulas[S11_CAPACIDADE];
static ma_engine motorAudio;
static ma_sound somFogo, somAgua, somDia, somNoite;
static int audioOK = 0, loopsOK = 0;
static float passoAntigoX = 0, passoAntigoZ = 0, passosAcumulados = 0;
static int primeiroPasso = 1, estavaNaAgua = 0;
static float acumuladorFogo = 0;
static uint32_t s11_rng = 0xA11CE11u;       /* sorteio das partículas */
static uint32_t audio_rng = 0x71A0D11u;     /* sorteio das variantes de som */
static int ultimaVariante = -1;

static float s11rand(void)
{
    s11_rng ^= s11_rng << 13; s11_rng ^= s11_rng >> 17; s11_rng ^= s11_rng << 5;
    return (float)(s11_rng & 0xFFFFFFu) / 16777216.0f;
}
static float s11entre(float a, float b) { return a + (b - a) * s11rand(); }

static void tocar(const char *arq)
{
    if (audioOK) {
        ma_result r = ma_engine_play_sound(&motorAudio, arq, NULL);
        if (r != MA_SUCCESS) fprintf(stderr, "[Semana11] WAV indisponivel: %s\n", arq);
    }
}

/* Três variantes de cada som curto (sons/x.wav, x_2.wav, x_3.wav),
   sem repetir a anterior; sorteio próprio, que não mexe nas partículas */
static void tocarVar(const char *prefixo)
{
    char caminho[96];
    int v;

    audio_rng = 1664525u * audio_rng + 1013904223u;
    v = (int)((audio_rng >> 16) % 3u);
    if (v == ultimaVariante) v = (v + 1) % 3;
    ultimaVariante = v;
    if (v == 0) snprintf(caminho, sizeof caminho, "sons/%s.wav", prefixo);
    else        snprintf(caminho, sizeof caminho, "sons/%s_%d.wav", prefixo, v + 1);
    tocar(caminho);
}

static const char *materialSom(int tipo)
{
    switch (tipo) {
        case PEDRA:  return "pedra";
        case TRONCO: return "madeira";
        case AREIA:  return "areia";
        case NEVE:   return "neve";
        case VIDRO:  return "vidro";
        default:     return "grama";    /* terra, folhas e plantas: solo e vegetação */
    }
}

/* acao: "passo", "quebrar" ou "colocar". Os sons de grama de quebrar e
   colocar não têm o material no nome (sons/quebrar.wav) */
static void tocarMaterial(const char *acao, int tipo)
{
    char prefixo[48];
    const char *m = materialSom(tipo);

    if (strcmp(acao, "passo") != 0 && strcmp(m, "grama") == 0)
        snprintf(prefixo, sizeof prefixo, "%s", acao);
    else
        snprintf(prefixo, sizeof prefixo, "%s_%s", acao, m);
    tocarVar(prefixo);
}

/* fora do jogo (menu, pausa, demonstração): silencia os sons contínuos */
void s11_audio_pause(void)
{
    if (!audioOK) return;
    if (loopsOK & 1) ma_sound_set_volume(&somFogo, 0);
    if (loopsOK & 2) ma_sound_set_volume(&somAgua, 0);
    if (loopsOK & 4) ma_sound_set_volume(&somDia, 0);
    if (loopsOK & 8) ma_sound_set_volume(&somNoite, 0);
    primeiroPasso = 1;
    passosAcumulados = 0;
}

static int iniciaLoop(ma_sound *som, const char *arq, int posicional)
{
    if (ma_sound_init_from_file(&motorAudio, arq, 0, NULL, NULL, som) != MA_SUCCESS) return 0;
    ma_sound_set_looping(som, MA_TRUE);
    ma_sound_set_volume(som, 0.0f);
    ma_sound_set_spatialization_enabled(som, posicional ? MA_TRUE : MA_FALSE);
    if (posicional) {                       /* volume cai com a distância */
        ma_sound_set_min_distance(som, 2.5f);
        ma_sound_set_max_distance(som, 25.0f);
        ma_sound_set_rolloff(som, 0.85f);
    }
    ma_sound_start(som);
    return 1;
}

int s11_init(void)
{
#ifdef S11_SEM_AUDIO
    fprintf(stderr, "[Semana11] Modo de teste SEM AUDIO: particulas visuais ativas.\n");
#endif
    s11_rng = 0xA11CE11u; audio_rng = 0x71A0D11u; ultimaVariante = -1;
    audioOK = 0; loopsOK = 0;
    primeiroPasso = 1; passosAcumulados = 0; estavaNaAgua = 0; acumuladorFogo = 0;
    memset(particulas, 0, sizeof particulas);
    if (ma_engine_init(NULL, &motorAudio) != MA_SUCCESS) {
        fprintf(stderr, "[Semana11] Sem dispositivo de audio; particulas continuam ativas.\n");
        return 0;
    }
    audioOK = 1;
    if (iniciaLoop(&somFogo,  "sons/fogo.wav",  1)) loopsOK |= 1;
    if (iniciaLoop(&somAgua,  "sons/agua.wav",  1)) loopsOK |= 2;
    if (iniciaLoop(&somDia,   "sons/dia.wav",   0)) loopsOK |= 4;
    if (iniciaLoop(&somNoite, "sons/noite.wav", 0)) loopsOK |= 8;
    return 1;
}

void s11_shutdown(void)
{
    if (!audioOK) return;
    if (loopsOK & 1) ma_sound_uninit(&somFogo);
    if (loopsOK & 2) ma_sound_uninit(&somAgua);
    if (loopsOK & 4) ma_sound_uninit(&somDia);
    if (loopsOK & 8) ma_sound_uninit(&somNoite);
    ma_engine_uninit(&motorAudio);
    audioOK = 0; loopsOK = 0;
}

static S11Particula *novaParticula(void)
{
    int i;
    for (i = 0; i < S11_CAPACIDADE; i++)
        if (!particulas[i].vivo) { particulas[i].vivo = 1; return &particulas[i]; }
    return NULL;                            /* vetor cheio: a partícula se perde */
}

static void emitir(int tipo, float x, float y, float z, int n, float r, float g, float b)
{
    int i;
    for (i = 0; i < n; i++) {
        S11Particula *q = novaParticula();
        if (!q) break;
        q->tipo = tipo;
        q->x = x + s11entre(-0.24f, 0.24f); q->y = y + s11entre(-0.1f, 0.2f);
        q->z = z + s11entre(-0.24f, 0.24f);
        q->r = r; q->g = g; q->b = b; q->alpha = 1.0f;
        q->total = q->vida = s11entre(.45f, 1.25f); q->tamanho = s11entre(.045f, .16f);
        q->vx = s11entre(-1.5f, 1.5f); q->vy = s11entre(1.0f, 3.0f); q->vz = s11entre(-1.5f, 1.5f);
        if (tipo == S11_FUMACA)   { q->total = q->vida = s11entre(1.3f, 2.8f); q->tamanho = s11entre(.15f, .28f);
                                    q->vx *= .12f; q->vz *= .12f; q->vy = s11entre(.25f, .65f); q->alpha = .54f; }
        if (tipo == S11_FAISCA)   { q->total = q->vida = s11entre(.2f, .62f); q->tamanho = .04f;
                                    q->vx *= .28f; q->vz *= .28f; q->vy = s11entre(.9f, 2.0f); q->g = .88f; q->b = .04f; }
        if (tipo == S11_RESPINGO) { q->total = q->vida = s11entre(.35f, .85f); q->tamanho = .045f;
                                    q->vy = s11entre(1.7f, 3.5f); q->alpha = .8f; }
        if (tipo == S11_POEIRA)   { q->total = q->vida = s11entre(.3f, .7f); q->tamanho = .075f;
                                    q->vy = s11entre(.15f, .5f); q->alpha = .8f; q->vx *= .75f; q->vz *= .75f; }
    }
}

/* cor dos fragmentos e da poeira de cada material */
static void corBloco(int t, float *r, float *g, float *b)
{
    switch (t) {
        case GRAMA:  *r = .38f; *g = .68f; *b = .27f; break;
        case PEDRA:  *r = .56f; *g = .57f; *b = .60f; break;
        case TRONCO: *r = .53f; *g = .35f; *b = .21f; break;
        case AREIA:  *r = .85f; *g = .75f; *b = .46f; break;
        case FOLHA:  *r = .20f; *g = .53f; *b = .18f; break;
        case NEVE:   *r = .88f; *g = .94f; *b = .98f; break;
        case VIDRO:  *r = .62f; *g = .84f; *b = .91f; break;
        default:     *r = .53f; *g = .37f; *b = .25f;  /* terra */
    }
}

void s11_break(int tipo, float x, float y, float z)
{
    float r, g, b;
    corBloco(tipo, &r, &g, &b);
    tocarMaterial("quebrar", tipo);
    emitir(S11_FRAGMENTO, x + .5f, y + .5f, z + .5f, 19, r, g, b);
}
void s11_place(int tipo, float x, float y, float z)
{
    (void)x; (void)y; (void)z;
    tocarMaterial("colocar", tipo);
}
void s11_jump(float x, float y, float z)    { (void)x; (void)y; (void)z; tocarVar("pular"); }
void s11_collect(float x, float y, float z) { (void)x; (void)y; (void)z; tocarVar("coletar"); }
void s11_hit(float x, float y, float z)
{
    tocarVar("atingir");
    emitir(S11_FRAGMENTO, x, y, z, 9, .53f, .82f, .48f);
}
/* dano recebido: no golpe fatal, só o som de morte */
void s11_dano_jogador(int fatal)
{
    tocar(fatal ? "sons/morte_steve.wav" : "sons/dano_steve.wav");
}
void s11_splash(float x, float y, float z)
{
    tocarVar("respingo");
    emitir(S11_RESPINGO, x, y, z, 24, .35f, .75f, 1.f);
}
void s11_land(float x, float y, float z, int t)
{
    float r, g, b;
    if (t != AGUA) tocarMaterial("passo", t);
    corBloco(t, &r, &g, &b);
    emitir(S11_POEIRA, x, y + .08f, z, 14, r, g, b);
}

/* ------------------------------------------------------------------ */
/* A cada atualização: posição e direção do ouvinte (a câmera), volume */
/* e posição dos sons contínuos, passos a cada 0,8 bloco andado,      */
/* respingo ao entrar na água, fumaça e faíscas da fogueira e a       */
/* física das partículas (gravidade nos fragmentos e respingos).      */
/* ------------------------------------------------------------------ */

void s11_update(float dt, float x, float y, float z, float cx, float cy, float cz,
                float dx, float dy, float dz,
                int blocoPes, int noChao, float noiteMix, float gravidade,
                float fx, float fy, float fz, float ax, float ay, float az)
{
    int i;
    float plano;

    if (dt < 0) dt = 0;
    if (dt > .1f) dt = .1f;
    if (audioOK) {
        ma_engine_listener_set_position(&motorAudio, 0, cx, cy, cz);
        ma_engine_listener_set_direction(&motorAudio, 0, dx, dy, dz);
        if (loopsOK & 1) { ma_sound_set_position(&somFogo, fx, fy, fz); ma_sound_set_volume(&somFogo, .40f); }
        if (loopsOK & 2) {
            /* NAN quando não há água por perto (fonteDeAgua) */
            if (isfinite(ax) && isfinite(ay) && isfinite(az)) {
                ma_sound_set_position(&somAgua, ax, ay, az); ma_sound_set_volume(&somAgua, .64f);
            } else ma_sound_set_volume(&somAgua, 0.0f);
        }
        if (loopsOK & 4) ma_sound_set_volume(&somDia,   .20f * (1.0f - noiteMix));
        if (loopsOK & 8) ma_sound_set_volume(&somNoite, .20f * noiteMix);
    }

    plano = sqrtf((x - passoAntigoX) * (x - passoAntigoX) + (z - passoAntigoZ) * (z - passoAntigoZ));
    if (primeiroPasso) { plano = 0; primeiroPasso = 0; }
    if (noChao && blocoPes != VAZIO && plano > .002f && plano < 1.7f) {
        passosAcumulados += plano;
        while (passosAcumulados >= .8f) {
            if (blocoPes == AGUA) tocarVar("respingo");
            else                  tocarMaterial("passo", blocoPes);
            passosAcumulados -= .8f;
        }
    }
    if (!noChao) passosAcumulados = 0;
    passoAntigoX = x; passoAntigoZ = z;
    if (blocoPes == AGUA && !estavaNaAgua) { s11_splash(x, y + .08f, z); estavaNaAgua = 1; }
    if (blocoPes != AGUA) estavaNaAgua = 0;

    acumuladorFogo += dt;
    while (acumuladorFogo > .12f) {
        acumuladorFogo -= .12f;
        emitir(S11_FUMACA, fx, fy + .45f, fz, 1, .44f, .45f, .47f);
        if (s11rand() > .48f) emitir(S11_FAISCA, fx, fy + .4f, fz, 1, 1.f, .57f, .12f);
    }

    for (i = 0; i < S11_CAPACIDADE; i++) if (particulas[i].vivo) {
        S11Particula *q = &particulas[i];
        float restante;

        q->vida -= dt;
        if (q->vida <= 0) { q->vivo = 0; continue; }
        if (q->tipo == S11_FRAGMENTO || q->tipo == S11_RESPINGO) q->vy -= gravidade * dt;
        if (q->tipo == S11_POEIRA) q->vy -= .9f * dt;
        q->x += q->vx * dt; q->y += q->vy * dt; q->z += q->vz * dt;
        if (q->tipo == S11_FUMACA) q->tamanho += .13f * dt;
        restante = q->vida / q->total;
        if (q->tipo == S11_FRAGMENTO)    q->alpha = 1.0f;
        else if (q->tipo == S11_FUMACA)  q->alpha = .54f * restante;
        else if (q->tipo == S11_FAISCA) { q->r = 1.f; q->g = .12f + .76f * restante; q->b = .04f; q->alpha = restante; }
        else                              q->alpha = .8f * restante;
    }
}

int s11_count(void)
{
    int i, n = 0;
    for (i = 0; i < S11_CAPACIDADE; i++) n += particulas[i].vivo;
    return n;
}

static void desenhaParticula(S11Particula *q)
{
    float c = q->tamanho;
    glColor4f(q->r, q->g, q->b, q->alpha);
    glPushMatrix();
    glTranslatef(q->x, q->y, q->z);
    desenhaBillboard(c, -c, c, 0, 0, 0, 0);
    glPopMatrix();
}

/* Os fragmentos são opacos: desenhados antes dos semitransparentes,
   escrevendo profundidade. As outras partículas entram na fila de
   transparência da cena (desenhaTransparentes). */
void s11_draw_opacas(void)
{
    int i;
    glPushAttrib(GL_ENABLE_BIT | GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT | GL_CURRENT_BIT | GL_TEXTURE_BIT);
    glDisable(GL_LIGHTING); glDisable(GL_TEXTURE_2D); glDisable(GL_CULL_FACE);
    glDisable(GL_ALPHA_TEST); glEnable(GL_DEPTH_TEST);
    glDisable(GL_BLEND); glDepthMask(GL_TRUE);
    for (i = 0; i < S11_CAPACIDADE; i++)
        if (particulas[i].vivo && particulas[i].tipo == S11_FRAGMENTO)
            desenhaParticula(&particulas[i]);
    glPopAttrib();
}

/* posição de uma partícula semitransparente, para a fila; 0 se não é */
int s11_posicao_transparente(int i, float *x, float *y, float *z)
{
    if (i < 0 || i >= S11_CAPACIDADE || !particulas[i].vivo ||
        particulas[i].tipo == S11_FRAGMENTO) return 0;
    *x = particulas[i].x; *y = particulas[i].y; *z = particulas[i].z;
    return 1;
}

/* faíscas somam luz (mistura aditiva); fumaça, respingo e poeira misturam */
void s11_draw_transparente(int i)
{
    float x, y, z;
    if (!s11_posicao_transparente(i, &x, &y, &z)) return;
    glPushAttrib(GL_ENABLE_BIT | GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT | GL_CURRENT_BIT | GL_TEXTURE_BIT);
    glDisable(GL_LIGHTING); glDisable(GL_TEXTURE_2D); glDisable(GL_CULL_FACE); glDisable(GL_ALPHA_TEST);
    glEnable(GL_DEPTH_TEST); glEnable(GL_BLEND); glDepthMask(GL_FALSE);
    glBlendFunc(GL_SRC_ALPHA, particulas[i].tipo == S11_FAISCA ? GL_ONE : GL_ONE_MINUS_SRC_ALPHA);
    desenhaParticula(&particulas[i]);
    glPopAttrib();
}

/* Fonte do som da água: a superfície de água mais próxima do ouvinte,
   procurada a cada 250 ms num cubo de RAIO_SOM_AGUA colunas em volta
   (semana 12: o mundo não tem borda, então a busca é local). NAN se
   não houver água por perto. */
#define RAIO_SOM_AGUA 12

static void fonteDeAgua(float px, float py, float pz, float *ax, float *ay, float *az)
{
    static float ultima[3] = { NAN, NAN, NAN };
    static int proximaBusca = 0;
    int agora = glutGet(GLUT_ELAPSED_TIME);

    if (agora >= proximaBusca) {
        int cx = (int)floorf(px), cz = (int)floorf(pz), x, y, z;
        float dMelhor = 1e20f;

        proximaBusca = agora + 250;
        ultima[0] = ultima[1] = ultima[2] = NAN;
        for (x = cx - RAIO_SOM_AGUA; x <= cx + RAIO_SOM_AGUA; x++)
            for (z = cz - RAIO_SOM_AGUA; z <= cz + RAIO_SOM_AGUA; z++)
                for (y = 0; y < ALTURA_MUNDO; y++) {
                    float dx, dy, dz, d;
                    if (blocoNoMundo(x, y, z) != AGUA) continue;
                    if (blocoNoMundo(x, y + 1, z) == AGUA) continue;    /* só a superfície */
                    dx = x + .5f - px; dy = y + 1.0f - py; dz = z + .5f - pz;
                    d = dx * dx + dy * dy + dz * dz;
                    if (d < dMelhor) { dMelhor = d; ultima[0] = x + .5f; ultima[1] = y + 1.f; ultima[2] = z + .5f; }
                }
    }
    *ax = ultima[0]; *ay = ultima[1]; *az = ultima[2];
}

/* Material sob os pés: o centro primeiro, depois as células da caixa */
static int materialDeApoio(void)
{
    int y = (int)floorf(jogadorY - .09f), x = (int)floorf(jogadorX), z = (int)floorf(jogadorZ);
    int t = blocoNoMundo(x, y, z), a, b;
    float meia = LARGURA_JOGADOR * .5f;

    if (t != VAZIO && t != AGUA && t != PLANTA) return t;
    for (a = (int)floorf(jogadorX - meia); a <= (int)floorf(jogadorX + meia - .001f); a++)
        for (b = (int)floorf(jogadorZ - meia); b <= (int)floorf(jogadorZ + meia - .001f); b++) {
            t = blocoNoMundo(a, y, b);
            if (t != VAZIO && t != AGUA && t != PLANTA) return t;
        }
    return VAZIO;
}


/* ================================================================== */
/* ENTRADA                                                            */
/*                                                                    */
/* Teclado (por evento e por estado), mouse (giro do olhar e captura do */
/* cursor), roda e teclas + e - (zoom), e a atualização do movimento a */
/* cada quadro, escalada pelo tempo de quadro.                        */
/* ================================================================== */


/* ------------------------------------------------------------------ */
/* Teclado. A GLUT só avisa eventos (pressionar e soltar); o estado é */
/* construído aqui: teclas[] fica em 1 do pressionar ao soltar e é    */
/* lido a cada quadro em atualiza(). Por isso a repetição automática  */
/* do sistema está desligada (glutIgnoreKeyRepeat em main).           */
/*                                                                    */
/* As ações discretas (menu, cursor, projeção, câmera, zoom)          */
/* continuam por evento, uma vez por toque. tolower nos dois lados    */
/* evita tecla presa quando o Shift muda entre pressionar e soltar.   */
/* As setas usam o mesmo esquema em especiais[].                      */
/* ------------------------------------------------------------------ */

int teclas[256];        /* teclas de caractere: 1 pressionada, 0 solta */
int especiais[256];     /* teclas especiais (setas, F5): idem */
void teclado(unsigned char tecla, int x, int y)
{
    (void)x; (void)y;                       /* posição do mouse: não usada */

    teclas[tolower(tecla)] = 1;             /* estado: para as ações contínuas */

    if (estadoJogo == ESTADO_MENU_PRINCIPAL) {
        if (tecla == 27 || tolower(tecla) == 'q') exit(0);
        if (tecla == 9) {
            botaoSelecionado = (botaoSelecionado + 1) % 2;
        } else if (tecla == 13 || tecla == ' ') {
            if (botaoSelecionado == 0) fechaMenu();
            else exit(0);
        }
        glutPostRedisplay();
        return;
    }

    if (estadoJogo == ESTADO_PAUSADO) {
        if (tecla == 27) fechaMenu();
        else if (tolower(tecla) == 'q') exit(0);
        else if (tecla == 9) botaoSelecionado = (botaoSelecionado + 1) % 3;
        else if (tecla == 13 || tecla == ' ') {
            if (botaoSelecionado == 0) fechaMenu();
            else if (botaoSelecionado == 1) estadoJogo = ESTADO_INSTRUCOES;
            else exit(0);
        }
        glutPostRedisplay();
        return;
    }

    if (estadoJogo == ESTADO_INSTRUCOES) {
        if (tecla == 27 || tecla == 13 || tecla == ' ') {
            estadoJogo = ESTADO_PAUSADO;
            botaoSelecionado = 0;
        } else if (tolower(tecla) == 'q') {
            exit(0);
        }
        glutPostRedisplay();
        return;
    }

    switch (tolower(tecla)) {               /* evento: para as ações discretas */
        case 27:  abreMenu(); break;        /* ESC: menu de pausa */
        case '1': case '2': case '3': case '4': case '5':
        case '6': case '7': case '8': case '9':
            if (modoDemonstracao && tecla <= '3') {  /* na demonstração: luz */
                modoComponentesLuz = tecla - '0';
                atualizaComponentesLuz();
                break;
            }
            itemSelecionado = tecla - '1';  /* espaço da barra = bloco colocado */
            tituloSujo = 1;
            break;
        case 9:   alternaCaptura(); break;  /* 9 é o código da tecla Tab */
        case 'p':
            projecaoOrtogonal = !projecaoOrtogonal;
            aplicaProjecao();
            break;
        case 'i':
            modoDemonstracao = !modoDemonstracao;
            break;
        case 'o':
            modoLuzPontual = !modoLuzPontual;
            break;
        case 'e':
            emissaoDemo = !emissaoDemo;
            break;
        case 'f':
            modoSombreamento = GL_FLAT;
            glShadeModel(modoSombreamento);
            break;
        case 'g':
            modoSombreamento = GL_SMOOTH;
            glShadeModel(modoSombreamento);
            break;
        case 'v':
            modoCamera = (modoCamera == PRIMEIRA_PESSOA) ? TERCEIRA_PESSOA
                                                         : PRIMEIRA_PESSOA;
            break;
        case '+': case '=': mudaZoom(+1); break;    /* '=' é o + sem Shift */
        case '-': case '_': mudaZoom(-1); break;
        case 't':                           /* ciclo de dia e noite rápido */
            duracaoCiclo = (duracaoCiclo > 60.0f) ? 20.0f : 180.0f;
            break;
        case 'n':                           /* pula para a noite ou para o dia */
            anguloSol = ehNoite() ? 18.0f : 216.0f;
            break;
        case 'x':                           /* atlas / texturas procedurais */
            usaTexturasProcedurais = !usaTexturasProcedurais;
            sujaTodosOsPedacos();           /* as listas gravaram a textura */
            break;
        case 'k':                           /* semana 12: 4 pedaços à frente */
            saltoDemonstracao();
            break;
        case 'h':                           /* semana 12: volta ao início */
            posicaoInicial();
            break;
    }
}

void tecladoSolto(unsigned char tecla, int x, int y)
{
    (void)x; (void)y;
    teclas[tolower(tecla)] = 0;
}

void especial(int tecla, int x, int y)
{
    (void)x; (void)y;

    if (tecla >= 0 && tecla < 256) especiais[tecla] = 1;

    if (tecla == GLUT_KEY_F5 && estadoJogo == ESTADO_JOGANDO)
        modoCamera = (modoCamera == PRIMEIRA_PESSOA) ? TERCEIRA_PESSOA
                                                     : PRIMEIRA_PESSOA;
}

void especialSolto(int tecla, int x, int y)
{
    (void)x; (void)y;
    if (tecla >= 0 && tecla < 256) especiais[tecla] = 0;
}

/* ------------------------------------------------------------------ */
/* Mouse: o olhar gira pelo deslocamento em relação ao centro da      */
/* janela. Em coordenadas de tela y cresce para baixo, por isso -dy   */
/* no pitch. Com o cursor capturado, ele volta ao centro a cada       */
/* movimento (glutWarpPointer); o evento desse reposicionamento chega */
/* com deslocamento zero e é ignorado. Registrada com e sem botão     */
/* pressionado.                                                       */
/*                                                                    */
/* No macOS o cursor não é reposicionado: depois de cada              */
/* glutWarpPointer o sistema ignora o mouse por cerca de 0,25 s, e a  */
/* câmera andaria aos trancos. Lá, capturaCursor() desacopla o cursor */
/* do mouse (CGAssociateMouseAndMouseCursorPosition): ele fica parado */
/* e oculto, e o deslocamento de cada movimento é lido direto do      */
/* sistema (CGGetLastMouseDelta).                                     */
/* ------------------------------------------------------------------ */

/* ------------------------------------------------------------------ */
/* O pitch fica entre -LIMITE_PITCH e LIMITE_PITCH (89 graus). Em 90, */
/* a direção do olhar fica paralela ao "cima" do gluLookAt, o produto */
/* vetorial que monta os eixos da câmera se anula e a imagem inverte. */
/* ------------------------------------------------------------------ */

int cursorCapturado = 0;    /* 1 enquanto o mouse controla o olhar */
int recentrar = 0;          /* 1: o próximo evento só leva o cursor ao centro */

void movimentoMouse(int x, int y)
{
    int cx = larguraJanela / 2, cy = alturaJanela / 2;
    int dx = x - cx, dy = y - cy;

    if (estadoJogo != ESTADO_JOGANDO) {
        movimentoInterface(x, y);
        return;
    }

    if (!cursorCapturado) return;

    if (recentrar) {                        /* cursor fora do centro: só */
        recentrar = 0;                      /* reposiciona, sem girar    */
#ifndef __APPLE__
        glutWarpPointer(cx, cy);
#endif
        return;
    }

#ifdef __APPLE__
    {
        int32_t mx, my;                     /* deslocamento deste movimento */
        CGGetLastMouseDelta(&mx, &my);
        dx = mx;
        dy = my;
    }
#endif

    if (dx == 0 && dy == 0) return;         /* eco do glutWarpPointer */

    yaw   += dx * SENSIBILIDADE;
    pitch -= dy * SENSIBILIDADE;            /* y de tela cresce para baixo */

    if (pitch >  LIMITE_PITCH) pitch =  LIMITE_PITCH;
    if (pitch < -LIMITE_PITCH) pitch = -LIMITE_PITCH;

#ifndef __APPLE__
    glutWarpPointer(cx, cy);                /* devolve o cursor ao centro */
#endif
}

/* Captura e liberação do cursor. O jogo começa com o cursor capturado;
   Tab alterna, e um clique na janela captura de novo. Sem uma forma de
   liberar, o usuário não conseguiria sair da janela.
   capturaCursor() não move o cursor na hora: só o oculta e pede que o
   próximo movimento o leve ao centro. Assim funciona também no início,
   quando a janela talvez ainda nem esteja na tela, e o cursor já está
   oculto quando é reposicionado (em algumas sessões Wayland o
   reposicionamento só funciona com o cursor oculto). */
void capturaCursor(void)
{
    cursorCapturado = 1;
    recentrar = 1;
    glutSetCursor(GLUT_CURSOR_NONE);
#ifdef __APPLE__
    CGAssociateMouseAndMouseCursorPosition(false);  /* cursor parado */
#endif
}

void liberaCursor(void)
{
    cursorCapturado = 0;
    glutSetCursor(GLUT_CURSOR_INHERIT);
#ifdef __APPLE__
    CGAssociateMouseAndMouseCursorPosition(true);   /* cursor volta a andar */
#endif
}

void alternaCaptura(void)
{
    if (cursorCapturado) liberaCursor();
    else                 capturaCursor();
}

/* Clique, por evento: é uma ação discreta, uma vez por toque (semana 5).
   Com o cursor liberado, o clique só captura de novo; com ele capturado,
   quebra, ataca ou coloca (ver cliqueEdicao). */
void cliqueMouse(int botao, int estado, int x, int y)
{
    if (estado != GLUT_DOWN) return;

    if (estadoJogo == ESTADO_MENU_PRINCIPAL ||
        estadoJogo == ESTADO_PAUSADO ||
        estadoJogo == ESTADO_INSTRUCOES) {
        if (botao == GLUT_LEFT_BUTTON) {
            int i;

            for (i = 0; i < numeroBotoesTela(); i++) {
                if (pontoNoBotao(x, y, i)) {
                    botaoSelecionado = i;
                    acionaBotaoTela(i);
                    return;
                }
            }
        }
        return;
    }

    /* jogando: com o cursor liberado, o clique só captura de novo; com
       ele capturado, quebra, ataca ou coloca (ver cliqueEdicao) */
    if (!cursorCapturado) capturaCursor();
    else                  cliqueEdicao(botao);
}

/* O cursor entrou na janela (por exemplo, depois de trocar de janela
   com Alt+Tab): ele chega pela borda, então o próximo movimento só o
   leva ao centro, sem girar o olhar */
void entradaJanela(int estado)
{
    if (estado == GLUT_ENTERED) recentrar = 1;
}

/* ------------------------------------------------------------------ */
/* Zoom: a roda e as teclas + e - mudam o campo de visão (trocam a    */
/* lente), sem mover a câmera. Passos de 5 graus, entre FOV_MIN e     */
/* FOV_MAX. glutMouseWheelFunc é extensão da freeglut, por isso       */
/* GL/freeglut.h.                                                     */
/* ------------------------------------------------------------------ */

/* +1 aproxima, -1 afasta; usada pela roda e pelas teclas + e - */
void mudaZoom(int direcao)
{
    campoDeVisao -= direcao * 5.0f;         /* fov menor = mais perto */
    if (campoDeVisao < FOV_MIN) campoDeVisao = FOV_MIN;
    if (campoDeVisao > FOV_MAX) campoDeVisao = FOV_MAX;

    aplicaProjecao();
}

void rodaMouse(int roda, int direcao, int x, int y)
{
    (void)roda; (void)x; (void)y;
    if (estadoJogo == ESTADO_JOGANDO)
        itemSelecionado = (itemSelecionado + (direcao > 0 ? 1 : NUM_ITENS - 1)) % NUM_ITENS;
    glutPostRedisplay();
}

/* ------------------------------------------------------------------ */
/* Atualização, a cada quadro (glutIdleFunc). dt é o tempo desde o    */
/* quadro anterior, limitado a DT_MAXIMO; posição += velocidade x dt  */
/* deixa a velocidade igual em qualquer taxa de quadros.              */
/*                                                                    */
/* A frente e a direita saem só do yaw, então o avanço fica no plano  */
/* do chão. A direção das teclas é normalizada (a diagonal não fica   */
/* mais rápida), R multiplica o passo e moveJogador() aplica a        */
/* colisão. No fim, a animação de caminhada avança com a distância    */
/* realmente andada.                                                  */
/* ------------------------------------------------------------------ */

int ultimoTempo = 0;    /* tempo da atualização anterior, em ms */

float faseCaminhada = 0.0f;      /* radianos; avança com a distância andada */
float amplitudeCaminhada = 0.0f; /* 0 parado, 1 andando; suaviza o balanço */

static float dtDoQuadro = 0.0f;     /* o dt da última atualizaJogo, para o áudio */

static void atualizaJogo(void)
{
    int agora = glutGet(GLUT_ELAPSED_TIME);
#if DEMO_UI_PAUSE_CLOCK
    /* No modo didático, o relógio fica congelado enquanto o jogo está
       pausado. Ao retornar, dt inclui toda a duração da pausa. */
    if (estadoJogo != ESTADO_JOGANDO) {
        glutPostRedisplay();
        return;
    }

    float dt = (agora - ultimoTempo) / 1000.0f;
    ultimoTempo = agora;
#else
    float dt = (agora - ultimoTempo) / 1000.0f;
    ultimoTempo = agora;
    if (dt > DT_MAXIMO) dt = DT_MAXIMO;

    if (estadoJogo != ESTADO_JOGANDO) {
        glutPostRedisplay();
        return;
    }
#endif

    if (modoDemonstracao) {
        anguloDemonstracao += 35.0f * dt;
        if (anguloDemonstracao >= 360.0f) anguloDemonstracao -= 360.0f;
        glutPostRedisplay();
        return;
    }

    if (dt <= 0.0f) return;                 /* sem tempo, nada a simular */
    dtDoQuadro = dt;
    anguloSol += (360.0f / duracaoCiclo) * dt;
    if (anguloSol >= 360.0f) anguloSol -= 360.0f;

    float passo = VELOCIDADE * dt;
    float giro  = VELOCIDADE_GIRO * dt;
    if (teclas['r']) passo *= FATOR_CORRIDA;    /* correr */

    if (especiais[GLUT_KEY_LEFT])  yaw -= giro;
    if (especiais[GLUT_KEY_RIGHT]) yaw += giro;

    float rad = yaw * PI / 180.0f;
    float frenteX  =  sinf(rad), frenteZ  = -cosf(rad);
    float direitaX =  cosf(rad), direitaZ =  sinf(rad);

    /* direção desejada no chão: cada tecla vale 1 (pressionada) ou 0 */
    float frente = (float)(teclas['w'] - teclas['s']);
    float lado   = (float)(teclas['d'] - teclas['a']);
    float mx = frenteX * frente + direitaX * lado;
    float mz = frenteZ * frente + direitaZ * lado;

    float comprimento = sqrtf(mx * mx + mz * mz);
    if (comprimento > 0.0f) {               /* normaliza: na diagonal o */
        mx /= comprimento;                  /* comprimento seria 1.41   */
        mz /= comprimento;
    }

    /* Física (semana 9): a altura não é mais controlada por teclas. O
       espaço, lido por estado, só dá a velocidade inicial do pulo, e só
       com o personagem apoiado. A cada atualização, a velocidade recebe
       a gravidade vezes dt e a posição recebe a velocidade vezes dt (uma
       integração numérica). A velocidade de queda é limitada. */
    if (teclas[' '] && jogadorNoChao) {
        velocidadeY = VELOCIDADE_PULO;
        s11_jump(jogadorX, jogadorY, jogadorZ);
    }
    velocidadeY -= GRAVIDADE * dt;
    if (velocidadeY < -VELOCIDADE_QUEDA_MAXIMA)
        velocidadeY = -VELOCIDADE_QUEDA_MAXIMA;

    float antesX = jogadorX, antesZ = jogadorZ;
    /* o impacto é lido ANTES de moveJogador zerar a velocidade vertical */
    int estavaNoChao = jogadorNoChao;
    float velocidadeImpacto = velocidadeY;
    moveJogador(mx * passo, velocidadeY * dt, mz * passo);
    if (!estavaNoChao && jogadorNoChao && velocidadeImpacto < -2.0f) {
        int solo = materialDeApoio();       /* poeira e passo ao aterrissar */
        if (solo != AGUA && solo != VAZIO) s11_land(jogadorX, jogadorY, jogadorZ, solo);
    }
    atualizaPedacos();      /* semana 12: gera e descarta pedaços em volta */

    /* animação: quanto o personagem realmente andou no chão (a colisão
       pode ter recusado parte do movimento) */
    float andou = sqrtf((jogadorX - antesX) * (jogadorX - antesX) +
                        (jogadorZ - antesZ) * (jogadorZ - antesZ));
    faseCaminhada += andou * FASE_POR_BLOCO;
    if (andou > 0.0f) amplitudeCaminhada += VELOCIDADE_AMPLITUDE * dt;
    else              amplitudeCaminhada -= VELOCIDADE_AMPLITUDE * dt;
    if (amplitudeCaminhada > 1.0f) amplitudeCaminhada = 1.0f;
    if (amplitudeCaminhada < 0.0f) amplitudeCaminhada = 0.0f;

    /* o resto do mundo, depois do movimento do personagem; a mira vem por
       último, com a câmera, os inimigos e os blocos já atualizados */
    atualizaInimigos(dt);
    atualizaItens(dt);
    atualizaMira();

    glutPostRedisplay();
}

/* A atualização de cada quadro (glutIdleFunc): o jogo e, depois, o
   áudio e as partículas da semana 11. Fora do jogo (menus, pausa,
   demonstração de iluminação), os sons contínuos ficam em silêncio. */
void atualiza(void)
{
    float dx, dy, dz, cx, cy, cz, ax, ay, az;
    int tipo, naAgua;

    dtDoQuadro = 0.0f;
    atualizaJogo();
    if (estadoJogo != ESTADO_JOGANDO || modoDemonstracao) {
        s11_audio_pause();
        return;
    }

    direcaoDoOlhar(&dx, &dy, &dz);
    tipo = materialDeApoio();
    naAgua = blocoNoMundo((int)floorf(jogadorX), (int)floorf(jogadorY + .1f),
                          (int)floorf(jogadorZ)) == AGUA ||
             blocoNoMundo((int)floorf(jogadorX), (int)floorf(jogadorY - .15f),
                          (int)floorf(jogadorZ)) == AGUA;

    /* o ouvinte fica na câmera de verdade, também em terceira pessoa */
    posicaoDoOlho(&cx, &cy, &cz);
    if (modoCamera == TERCEIRA_PESSOA) {
        float vy = (jogadorY + ALTURA_OLHOS + dy * DISTANCIA_CAMERA) - cy;
        float vx = jogadorX - cx, vz = jogadorZ - cz;
        float len = sqrtf(vx * vx + vy * vy + vz * vz);
        if (len > 0.0001f) { dx = vx / len; dy = vy / len; dz = vz / len; }
    }
    fonteDeAgua(cx, cy, cz, &ax, &ay, &az);
    s11_update(dtDoQuadro, jogadorX, jogadorY, jogadorZ, cx, cy, cz, dx, dy, dz,
               naAgua ? AGUA : tipo, jogadorNoChao,
               1.0f - suave((sinf(anguloSol * PI / 180.0f) + .15f) / .35f), GRAVIDADE,
               10.5f, (float)alturaDoTerreno(10, 10) + 1.0f, 10.5f,
               ax, ay, az);
}


/* ================================================================== */
/* MENU                                                               */
/*                                                                    */
/* Menu de pausa, como o do Minecraft: ESC abre e fecha, o jogo para de */
/* se mover, o cursor fica livre e a tela mostra as instruções de     */
/* movimentação por cima da cena escurecida. Com o menu aberto, Q sai do */
/* jogo.                                                              */
/* ================================================================== */


EstadoJogo estadoJogo = ESTADO_MENU_PRINCIPAL;
int botaoSelecionado = 0;
int fpsExibido = 0;

void abreMenu(void)
{
    if (estadoJogo == ESTADO_JOGANDO) {
        estadoJogo = ESTADO_PAUSADO;
        botaoSelecionado = 0;
        liberaCursor();
    }
}

void fechaMenu(void)
{
    EstadoJogo estadoAnterior = estadoJogo;
    estadoJogo = ESTADO_JOGANDO;
    capturaCursor();
#if DEMO_UI_PAUSE_CLOCK
    /* O menu principal não deve gerar um arremesso ao iniciar. O defeito
       demonstrado vale somente para o retorno de uma pausa. */
    if (estadoAnterior != ESTADO_PAUSADO)
        ultimoTempo = glutGet(GLUT_ELAPSED_TIME);
#else
    (void)estadoAnterior;
    ultimoTempo = glutGet(GLUT_ELAPSED_TIME);
#endif
}

void alternaMenu(void)
{
    if (estadoJogo == ESTADO_JOGANDO) abreMenu();
    else if (estadoJogo == ESTADO_PAUSADO) fechaMenu();
}

/* ------------------------------------------------------------------ */
/* Texto                                                              */
/* As fontes da GLUT (glutBitmapCharacter) usam a codificação         */
/* Latin-1: um byte por letra, e as letras acentuadas do português    */
/* têm códigos de 192 a 255. Este arquivo, como o resto do código,    */
/* está em UTF-8, em que essas mesmas letras ocupam DOIS bytes (por   */
/* exemplo, "ç" é 0xC3 0xA7). Enviados direto para a GLUT, os dois    */
/* bytes virariam dois símbolos estranhos.                            */
/* proximoCaractere() lê um caractere UTF-8 e devolve o código        */
/* Latin-1 dele. Nos dois bytes 110xxxxx 10yyyyyy, os bits xxxxx e    */
/* yyyyyy juntos formam o código: (b1 & 0x1F) << 6 | (b2 & 0x3F).     */
/* Caracteres fora do Latin-1 (como as setas) viram '?', por isso o   */
/* menu escreve "seta para cima" em vez do símbolo.                   */
/* ------------------------------------------------------------------ */

#define FONTE       GLUT_BITMAP_HELVETICA_18
#define FONTE_TITULO GLUT_BITMAP_TIMES_ROMAN_24

static int proximoCaractere(const char **texto)
{
    unsigned char b1 = (unsigned char)**texto;
    (*texto)++;

    if (b1 < 0x80) return b1;                       /* ASCII: 1 byte */

    if ((b1 & 0xE0) == 0xC0 && **texto) {           /* 2 bytes */
        unsigned char b2 = (unsigned char)**texto;
        int codigo = ((b1 & 0x1F) << 6) | (b2 & 0x3F);
        (*texto)++;
        return codigo <= 0xFF ? codigo : '?';
    }

    while ((**texto & 0xC0) == 0x80) (*texto)++;    /* pula o resto */
    return '?';
}

/* largura do texto na tela, em pixels */
static int larguraTexto(void *fonte, const char *texto)
{
    int largura = 0;
    while (*texto)
        largura += glutBitmapWidth(fonte, proximoCaractere(&texto));
    return largura;
}

/* escreve com o início da linha de base em (x, y), em pixels */
static void escreve(void *fonte, float x, float y, const char *texto)
{
    glRasterPos2f(x, y);
    while (*texto)
        glutBitmapCharacter(fonte, proximoCaractere(&texto));
}

/* um retângulo preenchido, em pixels */
static void retangulo(float x0, float y0, float x1, float y1)
{
    glBegin(GL_QUADS);
    glVertex2f(x0, y0); glVertex2f(x1, y0);
    glVertex2f(x1, y1); glVertex2f(x0, y1);
    glEnd();
}

/* ------------------------------------------------------------------ */
/* Interface 2D: esta e a unica passada que usa coordenadas em pixels. */
/* As duas matrizes sao guardadas para a camera 3D nao deslocar a UI.  */
/* ------------------------------------------------------------------ */

void iniciaInterface(void)
{
    glMatrixMode(GL_PROJECTION);
    glPushMatrix();
    glLoadIdentity();
    /* Mantem uma unidade em x/y igual a um pixel, mas deixa profundidade
       suficiente para os mini-cubos da barra usarem o Z-buffer. */
    glOrtho(0, larguraJanela, 0, alturaJanela, -200.0, 200.0);
    glMatrixMode(GL_MODELVIEW);
#if DEMO_UI_MATRIX_ONLY
    /* Defeito intencional para a demonstração: a matriz de modelo e visão
       continua contendo o gluLookAt da câmera. */
#else
    glPushMatrix();
    glLoadIdentity();
#endif

    glDisable(GL_DEPTH_TEST);
    glDisable(GL_CULL_FACE);
    glDisable(GL_LIGHTING);
    glDisable(GL_FOG);
    glDisable(GL_TEXTURE_2D);
}

void terminaInterface(void)
{
    glDisable(GL_BLEND);
    glDepthMask(GL_TRUE);
    glEnable(GL_TEXTURE_2D);
    /* Os elementos da UI usam texturas próprias. A cena 3D do próximo
       quadro deve voltar a encontrar o atlas ligado ao estado corrente. */
    glBindTexture(GL_TEXTURE_2D, atlas);
    glEnable(GL_CULL_FACE);
    glEnable(GL_DEPTH_TEST);
    glEnable(GL_LIGHTING);                  /* a cena 3D usa luz e neblina */
    glEnable(GL_FOG);
#if DEMO_UI_MATRIX_ONLY
    /* A matriz MODELVIEW não foi empilhada neste modo didático. */
#else
    glPopMatrix();
#endif
    glMatrixMode(GL_PROJECTION);
    glPopMatrix();
    glMatrixMode(GL_MODELVIEW);
}

static void desenhaTextoCentralizado(void *fonte, float x, float y,
                                     const char *texto)
{
    escreve(fonte, x - larguraTexto(fonte, texto) / 2.0f, y, texto);
}

static void desenhaImagemUI(const TexturaUI *imagem,
                            float x, float y, float largura, float altura)
{
    glEnable(GL_TEXTURE_2D);
    glBindTexture(GL_TEXTURE_2D, imagem->id);
    glEnable(GL_BLEND);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
    glColor4f(1.0f, 1.0f, 1.0f, 1.0f);

    glBegin(GL_QUADS);
    /* O PPM é lido de cima para baixo; as coordenadas verticais são
       invertidas para a imagem aparecer na orientação original. */
    glTexCoord2f(0.0f, 1.0f); glVertex2f(x, y);
    glTexCoord2f(1.0f, 1.0f); glVertex2f(x + largura, y);
    glTexCoord2f(1.0f, 0.0f); glVertex2f(x + largura, y + altura);
    glTexCoord2f(0.0f, 0.0f); glVertex2f(x, y + altura);
    glEnd();

    glDisable(GL_BLEND);
    glDisable(GL_TEXTURE_2D);
}

static float larguraLimitada(float larguraOriginal, float larguraMaxima,
                             float margem)
{
    float disponivel = larguraJanela - 2.0f * margem;
    if (disponivel < 1.0f) disponivel = 1.0f;
    return larguraOriginal < larguraMaxima
        ? (larguraOriginal < disponivel ? larguraOriginal : disponivel)
        : (larguraMaxima < disponivel ? larguraMaxima : disponivel);
}

static void desenhaIdentidadeMenuPrincipal(void)
{
    float larguraLogo = larguraLimitada((float)texturaLogo.largura,
                                         760.0f, 40.0f);
    float alturaLogo = larguraLogo * texturaLogo.altura / texturaLogo.largura;
    float xLogo = (larguraJanela - larguraLogo) / 2.0f;
    float yLogo = alturaJanela - 28.0f - alturaLogo;

    float larguraSubtitulo = larguraLimitada((float)texturaSubtitulo.largura,
                                              380.0f, 40.0f);
    float alturaSubtitulo = larguraSubtitulo * texturaSubtitulo.altura /
                            texturaSubtitulo.largura;
    float xSubtitulo = (larguraJanela - larguraSubtitulo) / 2.0f;
    float ySubtitulo = yLogo - alturaSubtitulo + 8.0f;

    float larguraVersao = larguraLimitada((float)texturaVersao.largura,
                                           150.0f, 20.0f);
    float alturaVersao = larguraVersao * texturaVersao.altura /
                         texturaVersao.largura;

    desenhaImagemUI(&texturaLogo, xLogo, yLogo, larguraLogo, alturaLogo);
    desenhaImagemUI(&texturaSubtitulo, xSubtitulo, ySubtitulo,
                    larguraSubtitulo, alturaSubtitulo);
    desenhaImagemUI(&texturaVersao, 20.0f, 20.0f,
                    larguraVersao, alturaVersao);
}

static int numeroBotoesTela(void)
{
    if (estadoJogo == ESTADO_MENU_PRINCIPAL) return 2;
    if (estadoJogo == ESTADO_PAUSADO) return 3;
    return 0; /* instrucoes: retorno pelo teclado */
}

static void acionaBotaoTela(int indice)
{
    if (estadoJogo == ESTADO_MENU_PRINCIPAL) {
        if (indice == 0) fechaMenu();
        else exit(0);
    } else if (estadoJogo == ESTADO_PAUSADO) {
        if (indice == 0) fechaMenu();
        else if (indice == 1) {
            estadoJogo = ESTADO_INSTRUCOES;
            botaoSelecionado = 0;
        } else exit(0);
    } else if (estadoJogo == ESTADO_INSTRUCOES) {
        estadoJogo = ESTADO_PAUSADO;
        botaoSelecionado = 0;
    }
}

static void limitesBotao(int indice, float *x0, float *y0,
                         float *x1, float *y1)
{
    float centroY;

    if (numeroBotoesTela() == 3)
        centroY = alturaJanela * (indice == 0 ? 0.42f :
                                  indice == 1 ? 0.29f : 0.16f);
    else if (numeroBotoesTela() == 1)
        centroY = alturaJanela * 0.16f;
    else
        centroY = alturaJanela * (indice == 0 ? 0.38f : 0.25f);

    *x0 = (larguraJanela - 300.0f) / 2.0f;
    *x1 = *x0 + 300.0f;
    *y0 = centroY - 36.0f;
    *y1 = centroY + 36.0f;
}

static int pontoNoBotao(int x, int y, int indice)
{
    float x0, y0, x1, y1;
    limitesBotao(indice, &x0, &y0, &x1, &y1);
#if !DEMO_UI_RAW_MOUSE_Y
    y = alturaJanela - y;
#endif
    return x >= x0 && x <= x1 && y >= y0 && y <= y1;
}

static void desenhaBotao(int indice, const char *texto)
{
    float x0, y0, x1, y1;
    limitesBotao(indice, &x0, &y0, &x1, &y1);

    glEnable(GL_BLEND);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
    glColor4f(indice == botaoSelecionado ? 0.10f : 0.06f,
              indice == botaoSelecionado ? 0.65f : 0.18f,
              indice == botaoSelecionado ? 0.95f : 0.25f, 0.95f);
    retangulo(x0, y0, x1, y1);
    glDisable(GL_BLEND);

    glColor3f(1.0f, 1.0f, 1.0f);
    desenhaTextoCentralizado(FONTE_TITULO, (x0 + x1) / 2.0f, y0 + 23.0f, texto);
}

/* Desenha um bloco real, reduzido e girado, dentro de um slot 2D. O
   centro e a posicao continuam em pixels; apenas a aparencia do item
   usa a geometria 3D ja existente. */
static void desenhaIconeBloco3D(int tipo, float x, float y, float lado)
{
    float tamanho = lado * 0.429f; /* aumento de 10% sobre a escala atual */

    glPushMatrix();
    glTranslatef(x + lado / 2.0f, y + lado / 2.0f, 0.0f);
    glRotatef(28.0f, 1.0f, 0.0f, 0.0f);
    glRotatef(-42.0f, 0.0f, 1.0f, 0.0f);
    glScalef(tamanho, tamanho, tamanho);
    glTranslatef(-0.5f, -0.5f, -0.5f);

    glEnable(GL_TEXTURE_2D);
    glBindTexture(GL_TEXTURE_2D, atlas);
    glEnable(GL_CULL_FACE);
    glEnable(GL_DEPTH_TEST);
    glDepthMask(GL_TRUE);
    glEnable(GL_BLEND);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
    glColor4f(1.0f, 1.0f, 1.0f, 1.0f);
    desenhaBloco(tipo, 1.0f, TODAS_FACES);
    glDisable(GL_BLEND);
    glDepthMask(GL_TRUE);
    glDisable(GL_DEPTH_TEST);
    glDisable(GL_CULL_FACE);
    glPopMatrix();
}

#define LADO_ESPACO_BARRA 58.0f     /* lado de cada espaço da barra, em pixels */

/* Canto inferior esquerdo e tamanho do painel da barra de itens. Os
   corações da vida usam a mesma conta, para ficarem logo acima dela. */
static void limitesBarraItens(float *x0, float *y0, float *largura, float *altura)
{
    float espaco = 6.0f;
    *largura = NUM_ITENS * LADO_ESPACO_BARRA + (NUM_ITENS - 1) * espaco + 24.0f;
    *altura  = LADO_ESPACO_BARRA + 24.0f;
#if DEMO_UI_FIXED_BAR
    /* Defeito intencional: a barra fica presa à posição da janela inicial. */
    *x0 = DEMO_UI_FIXED_BAR_X;
#else
    *x0 = (larguraJanela - *largura) / 2.0f;
#endif
    *y0 = 18.0f;
}

static void desenhaBarraItens(void)
{
    float lado = LADO_ESPACO_BARRA, espaco = 6.0f;
    float largura, alturaPainel, x0, y0;
    int i;

    limitesBarraItens(&x0, &y0, &largura, &alturaPainel);

    glDisable(GL_TEXTURE_2D);
    glEnable(GL_BLEND);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
    glColor4f(0.02f, 0.02f, 0.03f, 0.80f);
    retangulo(x0, y0, x0 + largura, y0 + alturaPainel);
    glDisable(GL_BLEND);

    /* Limpa somente a profundidade para os cubos da interface nao serem
       escondidos pela cena 3D ja desenhada. */
    glClear(GL_DEPTH_BUFFER_BIT);

    for (i = 0; i < NUM_ITENS; i++) {
        float x = x0 + 12.0f + i * (lado + espaco);
        glColor3f(i == itemSelecionado ? 1.0f : 0.35f,
                  i == itemSelecionado ? 0.85f : 0.35f,
                  i == itemSelecionado ? 0.20f : 0.35f);
        retangulo(x - 2.0f, y0 + 10.0f, x + lado + 2.0f, y0 + lado + 14.0f);
        desenhaIconeBloco3D(tiposItens[i], x, y0 + 12.0f, lado);
        glDisable(GL_TEXTURE_2D);
        { char quantidade[16];
          sprintf(quantidade, "%d", contagem[tiposItens[i]]);
          float textoX = x + lado - larguraTexto(FONTE, quantidade) - 3.0f;
          float textoY = y0 + 15.0f;
          /* sombra preta deslocada para destacar o numero */
          glColor3f(0.0f, 0.0f, 0.0f);
          escreve(FONTE, textoX + 1.0f, textoY - 1.0f, quantidade);
          glColor3f(1.0f, 1.0f, 1.0f);
          escreve(FONTE, textoX, textoY, quantidade); }
    }
}

/* ------------------------------------------------------------------ */
/* Corações da vida, como no Minecraft: dez corações logo acima da    */
/* barra, à esquerda, cada um valendo 2 pontos de VIDA_JOGADOR (20).  */
/* Com vida ímpar, o último aparece pela metade. Cada coração é um    */
/* desenho de 9 x 8 pixels, feito de quadradinhos (retangulo), com    */
/* contorno, preenchimento e um brilho:                               */
/*   K contorno   R vermelho   W brilho   . transparente              */
/* A linha 0 é a de cima. Logo depois de um dano (invulnerabilidade), */
/* o contorno pisca em branco.                                        */
/* ------------------------------------------------------------------ */

static const char *desenhoCoracao[8] = {
    ".KK...KK.",
    "KRRK.KRRK",
    "KRWRKRRRK",
    "KRRRRRRRK",
    ".KRRRRRK.",
    "..KRRRK..",
    "...KRK...",
    "....K....",
};

#define PIXEL_CORACAO 2.5f          /* tamanho de cada quadradinho, em pixels */

/* cheio: 2, meio: 1, vazio: 0; (x, y) é o canto inferior esquerdo */
static void desenhaCoracao(float x, float y, int cheio, int pisca)
{
    int linha, coluna;

    for (linha = 0; linha < 8; linha++)
        for (coluna = 0; coluna < 9; coluna++) {
            char c = desenhoCoracao[linha][coluna];
            float px = x + coluna * PIXEL_CORACAO;
            float py = y + (7 - linha) * PIXEL_CORACAO;   /* linha 0 fica em cima */
            int preenchido = cheio == 2 || (cheio == 1 && coluna <= 4);

            if (c == '.') continue;
            if (c == 'K') {
                if (pisca) glColor3f(1.0f, 1.0f, 1.0f);
                else       glColor3f(0.0f, 0.0f, 0.0f);
            } else if (!preenchido) {
                glColor3f(0.22f, 0.22f, 0.22f);           /* parte vazia */
            } else if (c == 'W') {
                glColor3f(1.0f, 0.75f, 0.75f);            /* brilho */
            } else {
                glColor3f(0.85f, 0.08f, 0.08f);
            }
            retangulo(px, py, px + PIXEL_CORACAO, py + PIXEL_CORACAO);
        }
}

static void desenhaCoracoes(void)
{
    float x0, y0, largura, altura;
    int pisca = invulnerabilidade > 0.0f && (int)(invulnerabilidade * 8.0f) % 2 == 0;
    int i;

    limitesBarraItens(&x0, &y0, &largura, &altura);
    glDisable(GL_TEXTURE_2D);

    for (i = 0; i < VIDA_JOGADOR / 2; i++) {
        int resto = vidaJogador - 2 * i;              /* vida que sobra para este */
        int cheio = resto >= 2 ? 2 : (resto == 1 ? 1 : 0);
        desenhaCoracao(x0 + 4.0f + i * 10.0f * PIXEL_CORACAO,
                       y0 + altura + 6.0f, cheio, pisca);
    }
}

static void desenhaInstrucoes(void)
{
    static const char *linhas[][2] = {
        { "W / A / S / D",          "andar" },
        { "R (segurando)",          "correr" },
        { "Espaco",                 "pular" },
        { "Mouse / setas",          "olhar ao redor" },
        { "Botao esquerdo",         "quebrar bloco / atacar" },
        { "Botao direito",          "colocar o bloco da barra" },
        { "1 a 9 / roda",           "escolher o espaco da barra" },
        { "Tab",                    "liberar ou capturar o cursor" },
        { "V ou F5",                "alternar primeira/terceira pessoa" },
        { "P",                      "alternar perspectiva/ortografica" },
        { "+ / -",                  "aproximar ou afastar" },
        { "N / T",                  "dia ou noite / ciclo rapido" },
        { "O",                      "sol ou lampada pontual" },
        { "X",                      "atlas ou texturas procedurais" },
        { "I",                      "demonstracao de iluminacao" },
        { "  1 2 3 / F G / E",      "  luz / sombreamento / emissao" },
        { "K / H",                  "4 pedacos a frente / voltar ao inicio" },
        { "ESC",                    "abrir pausa ou voltar" },
        { "Q (menu)",               "sair do jogo" }
    };
    int i;
    float painelY = 78.0f;
    float painelW = larguraJanela < 868 ? larguraJanela - 48.0f : 820.0f;
    float painelX = (larguraJanela - painelW) / 2.0f;
    float painelH = alturaJanela - 120.0f;

    glEnable(GL_BLEND);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
    glColor4f(0.03f, 0.05f, 0.08f, 0.94f);
    retangulo(painelX, painelY, painelX + painelW, painelY + painelH);
    glDisable(GL_BLEND);

    glColor3f(1.0f, 0.86f, 0.30f);
    desenhaTextoCentralizado(FONTE_TITULO, larguraJanela / 2.0f,
                             painelY + painelH - 42.0f, "INSTRUÇÕES");

    for (i = 0; i < (int)(sizeof(linhas) / sizeof(linhas[0])); i++) {
        float y = painelY + painelH - 88.0f - i * 26.0f;
        glColor3f(1.0f, 0.86f, 0.30f);
        escreve(FONTE, painelX + 28.0f, y, linhas[i][0]);
        glColor3f(0.92f, 0.92f, 0.92f);
        escreve(FONTE, painelX + 220.0f, y, linhas[i][1]);
    }

}

static void desenhaInformacoes(void)
{
    char texto[192];
    /* semana 12: a semente e o pedaço do personagem, para acompanhar a
       conversão mundo -> pedaço nas demonstrações */
    sprintf(texto, "FPS: %d   Vida: %d   %s   Posicao: (%.2f, %.2f, %.2f)"
                   "   Pedaco: (%d, %d)   Semente: %u",
            fpsExibido, vidaJogador, ehNoite() ? "Noite" : "Dia",
            jogadorX, jogadorY, jogadorZ,
            pedacoDe((int)floorf(jogadorX)), pedacoDe((int)floorf(jogadorZ)),
            semente);
    glDisable(GL_TEXTURE_2D);
    glColor3f(1.0f, 1.0f, 1.0f);
    escreve(FONTE, 14.0f, alturaJanela - 28.0f, texto);
}

void movimentoInterface(int x, int y)
{
    if (estadoJogo == ESTADO_MENU_PRINCIPAL ||
        estadoJogo == ESTADO_PAUSADO ||
        estadoJogo == ESTADO_INSTRUCOES) {
        int i;
        for (i = 0; i < numeroBotoesTela(); i++)
            if (pontoNoBotao(x, y, i)) {
                botaoSelecionado = i;
                glutPostRedisplay();
                return;
            }
    }
}

void desenhaInterface(void)
{
    if (estadoJogo == ESTADO_JOGANDO) {
        desenhaMira();
        desenhaBarraItens();
        desenhaCoracoes();
        desenhaInformacoes();
        return;
    }

    glEnable(GL_BLEND);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
    glColor4f(0.0f, 0.0f, 0.0f,
              estadoJogo == ESTADO_MENU_PRINCIPAL ? 0.58f : 0.50f);
    retangulo(0, 0, larguraJanela, alturaJanela);
    glDisable(GL_BLEND);

    if (estadoJogo == ESTADO_INSTRUCOES) {
        desenhaInstrucoes();
        return;
    }

    if (estadoJogo == ESTADO_MENU_PRINCIPAL) {
        desenhaIdentidadeMenuPrincipal();
    } else {
        glColor3f(1.0f, 0.86f, 0.30f);
        desenhaTextoCentralizado(FONTE_TITULO, larguraJanela / 2.0f,
                                 alturaJanela * 0.72f, "PAUSADO");
    }
    desenhaBotao(0, estadoJogo == ESTADO_MENU_PRINCIPAL ? "JOGAR" : "CONTINUAR");
    if (estadoJogo == ESTADO_MENU_PRINCIPAL) {
        desenhaBotao(1, "SAIR");
    } else {
        desenhaBotao(1, "INSTRUÇÕES");
        desenhaBotao(2, "SAIR");
    }

    glColor3f(0.82f, 0.82f, 0.86f);
    if (estadoJogo == ESTADO_PAUSADO)
        desenhaTextoCentralizado(FONTE, larguraJanela / 2.0f,
                                 alturaJanela * 0.035f,
                                 "ESC ou CONTINUAR volta ao jogo");
}


/* ================================================================== */
/* MIRA E TÍTULO                                                      */
/*                                                                    */
/* Provisórios, até a interface da semana 10: uma cruz no centro da   */
/* tela e, no título da janela, FPS, vida, bloco escolhido, itens     */
/* recolhidos e dia ou noite.                                         */
/* ================================================================== */


/* Mira: uma cruz branca com borda preta, para aparecer em qualquer
   fundo. Desenhada por desenhaInterface(), já na projeção 2D em pixels,
   sem profundidade e sem luz (iniciaInterface). */
void desenhaMira(void)
{
    float cx = larguraJanela / 2.0f, cy = alturaJanela / 2.0f;

    glDisable(GL_TEXTURE_2D);
    glColor3f(0.0f, 0.0f, 0.0f);
    retangulo(cx - 11, cy - 3, cx + 11, cy + 3);
    retangulo(cx - 3, cy - 11, cx + 3, cy + 11);
    glColor3f(1.0f, 1.0f, 1.0f);
    retangulo(cx - 9, cy - 1, cx + 9, cy + 1);
    retangulo(cx - 1, cy - 9, cx + 1, cy + 9);
}

const char *nomeDoTipo(int tipo)
{
    switch (tipo) {
        case GRAMA:  return "Grama";
        case TERRA:  return "Terra";
        case PEDRA:  return "Pedra";
        case TRONCO: return "Tronco";
        case FOLHA:  return "Folha";
        case AREIA:  return "Areia";
        case NEVE:   return "Neve";
        case VIDRO:  return "Vidro";
        case NUVEM:  return "Nuvem";
        case ZUMBI_PELE: return "Carne";
        case PLANTA: return "Muda";
        case MACA:   return "Maca";
        default:     return "?";
    }
}

int tituloSujo = 1;

/* O título só é refeito a cada segundo (junto com o FPS) ou quando algo
   que ele mostra muda (tituloSujo): ASCII puro, porque a janela do
   sistema não usa a codificação do código-fonte */
void atualizaTitulo(int fps)
{
    char titulo[256];
    int n, tipo, algum = 0;

    n = snprintf(titulo, sizeof titulo,
                 "Minecraft | %d FPS | Vida %d | Bloco: %s | %s | Itens:",
                 fps, vidaJogador, nomeDoTipo(tiposItens[itemSelecionado]),
                 ehNoite() ? "noite" : "dia");

    for (tipo = 0; tipo < NUM_TIPOS; tipo++)
        if (contagem[tipo] > 0 && n < (int)sizeof titulo - 24) {
            n += snprintf(titulo + n, sizeof titulo - n, " %s %d",
                          nomeDoTipo(tipo), contagem[tipo]);
            algum = 1;
        }
    if (!algum)
        snprintf(titulo + n, sizeof titulo - n, " nenhum");

    glutSetWindowTitle(titulo);
}


/* ================================================================== */
/* QUADRO E PROGRAMA PRINCIPAL                                        */
/* ================================================================== */


/* ------------------------------------------------------------------ */
/* Quadro: a GLUT chama esta função sempre que a janela precisa ser   */
/* redesenhada. A cada chamada:                                       */
/*   1. apaga a imagem anterior (cor e profundidade)                  */
/*   2. posiciona a câmera (primeira ou terceira pessoa)              */
/*   3. desenha a cena e, em terceira pessoa, o personagem            */
/*   4. mostra o resultado na tela                                    */
/*   5. atualiza a contagem de FPS                                    */
/* ------------------------------------------------------------------ */

int inicioContagem = 0;   /* início da contagem de FPS (semana 1), em ms */
int quadros = 0;          /* quadros desenhados desde inicioContagem */
int fps = 0;              /* quadros no último segundo, para o título */

void desenha(void)
{
    glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
    glMatrixMode(GL_MODELVIEW);
    glLoadIdentity();

    if (modoDemonstracao) {
        /* A demonstração usa uma câmera própria, sem alterar a câmera do jogo. */
        glMatrixMode(GL_PROJECTION);
        glPushMatrix();
        glLoadIdentity();
        gluPerspective(50.0, (double)larguraJanela / (double)alturaJanela,
                       0.1, 100.0);
        glMatrixMode(GL_MODELVIEW);
        glLoadIdentity();
        gluLookAt(0.0, 2.8, 8.0, 0.0, 1.2, 0.0, 0.0, 1.0, 0.0);
        {
            const GLfloat posicaoDemo[] = { -3.0f, 6.0f, 5.0f,
                                             modoLuzPontual ? 1.0f : 0.0f };
            const GLfloat difusaDemo[] = { 0.90f, 0.90f, 0.90f, 1.0f };
            glLightfv(GL_LIGHT0, GL_POSITION, posicaoDemo);
            if (modoComponentesLuz >= 2)
                glLightfv(GL_LIGHT0, GL_DIFFUSE, difusaDemo);
        }
        glDisable(GL_FOG);                  /* a neblina é só do mundo */
        desenhaDemonstracao();
        glEnable(GL_FOG);
        glMatrixMode(GL_PROJECTION);
        glPopMatrix();
        glMatrixMode(GL_MODELVIEW);
    } else {
        posicionaCamera();
        atualizaCeuELuz();                  /* luz e cores, depois do gluLookAt */
        desenhaDomo();                      /* primeiro, sem profundidade */

        /* opacos antes dos semitransparentes: a mistura precisa do que
           está atrás já no buffer, e isso inclui o personagem */
        desenhaOpacos();
        desenhaItens();
        for (int i = 0; i < numInimigos; i++)
            desenhaInimigo(&inimigos[i]);
        if (modoCamera == TERCEIRA_PESSOA)
            desenhaJogador();
        s11_draw_opacas();                  /* fragmentos, antes da transparência */
        desenhaAgua();                      /* superfície da água (listas) */
        desenhaTransparentes();             /* vidro, partículas e fogueira */
        desenhaContorno();                  /* depois da cena, por cima */
    }

    /* interface 2D (semana 10): mira, barra e menus, por cima de tudo */
    iniciaInterface();
    desenhaInterface();
    terminaInterface();

    glutSwapBuffers();

    /* conta os quadros e, a cada 1000 ms, guarda o total para o título */
    quadros++;
    int agora = glutGet(GLUT_ELAPSED_TIME);
    if (agora - inicioContagem >= 1000) {
        fps = quadros;
        fpsExibido = quadros;               /* para o texto da interface */
        quadros = 0;
        inicioContagem = agora;
        tituloSujo = 1;
    }
    if (tituloSujo) {
        atualizaTitulo(fps);
        tituloSujo = 0;
    }
}

/* ------------------------------------------------------------------ */
/* Programa principal                                                 */
/* Cria a janela, registra as funções que a GLUT vai chamar em cada   */
/* situação (callbacks), liga os testes do OpenGL, constrói o mundo e */
/* entra no laço principal, de onde não sai mais.                     */
/* ------------------------------------------------------------------ */

int main(int argc, char **argv)
{
    /* janela com buffer duplo (GLUT_DOUBLE), cores RGB e buffer de
       profundidade (GLUT_DEPTH) */
    glutInit(&argc, argv);      /* tira de argv as opções da GLUT */

    /* semana 12: a semente do mundo é o primeiro argumento. Mesma
       semente, mesmo mundo; outra semente, outro mundo. */
    if (argc > 1) semente = (unsigned int)strtoul(argv[1], NULL, 10);
    printf("Semente: %u\n", semente);

    glutInitDisplayMode(GLUT_DOUBLE | GLUT_RGB | GLUT_DEPTH);
    glutInitWindowSize(larguraJanela, alturaJanela);
    glutCreateWindow("Minecraft");

#ifdef _WIN32
    /* Maximiza a janela mantendo a moldura e a barra de título, e usa
       o ícone embutido no executável nos dois tamanhos da janela. */
    {
        HWND janela = GetForegroundWindow();
        HINSTANCE modulo = GetModuleHandle(NULL);
        HICON iconeGrande = (HICON)LoadImage(
            modulo, MAKEINTRESOURCE(IDI_MINECRAFT), IMAGE_ICON,
            32, 32, LR_DEFAULTSIZE);
        HICON iconePequeno = (HICON)LoadImage(
            modulo, MAKEINTRESOURCE(IDI_MINECRAFT), IMAGE_ICON,
            16, 16, LR_DEFAULTSIZE);

        if (janela != NULL) {
            if (iconeGrande != NULL)
                SendMessage(janela, WM_SETICON, ICON_BIG, (LPARAM)iconeGrande);
            if (iconePequeno != NULL)
                SendMessage(janela, WM_SETICON, ICON_SMALL, (LPARAM)iconePequeno);
            ShowWindow(janela, SW_MAXIMIZE);
        }
    }
#endif

#ifndef __APPLE__
    /* a GLEW só pode ser iniciada depois que a janela existe */
    GLenum err = glewInit();
    if (err != GLEW_OK) {
        printf("Erro GLEW: %s\n", glewGetErrorString(err));
        return 1;
    }
#endif

    printf("OpenGL %s | %s\n", glGetString(GL_VERSION), glGetString(GL_RENDERER));

    carregaAtlas();                         /* lê o atlas e liga a textura */
    texSol = carregaAstro("sol.ppm");
    texLua = carregaAstro("lua.ppm");
    inicializaTexturas();                   /* texturas procedurais em memória */
    inicializaIluminacao();                 /* pipeline fixo do OpenGL 1.0 */
    inicializaShaders();                    /* água e fogo animados em GLSL */
    carregaTexturasUI();                    /* lê os elementos gráficos do menu */

    /* as teclas são lidas por estado: a repetição automática do sistema
       operacional não acrescenta nada e é desligada */
    glutIgnoreKeyRepeat(1);

    /* callbacks: a GLUT chama cada função quando o evento acontece */
    glutReshapeFunc(redimensiona);          /* janela abriu ou mudou de tamanho */
    glutDisplayFunc(desenha);               /* hora de desenhar */
    glutKeyboardFunc(teclado);              /* tecla comum pressionada */
    glutKeyboardUpFunc(tecladoSolto);       /* tecla comum solta */
    glutSpecialFunc(especial);              /* tecla especial pressionada */
    glutSpecialUpFunc(especialSolto);       /* tecla especial solta */
    glutPassiveMotionFunc(movimentoMouse);  /* mouse movido sem botão */
    glutMotionFunc(movimentoMouse);         /* mouse movido com botão */
#ifndef __APPLE__
    glutMouseWheelFunc(rodaMouse);          /* roda do mouse (freeglut) */
#endif
    glutMouseFunc(cliqueMouse);             /* clique: captura o cursor */
    glutEntryFunc(entradaJanela);           /* cursor entrou na janela */

    glutIdleFunc(atualiza);                 /* nada acontecendo: atualiza */

    glEnable(GL_DEPTH_TEST);                /* o mais próximo cobre o mais distante,
                                               não importa a ordem de desenho */
    glEnable(GL_CULL_FACE);                 /* não desenha faces de costas */
    glEnable(GL_LIGHTING);
    glEnable(GL_LIGHT0);
    glEnable(GL_COLOR_MATERIAL);
    glColorMaterial(GL_FRONT_AND_BACK, GL_AMBIENT_AND_DIFFUSE);
    glEnable(GL_NORMALIZE);

    GLfloat corNeblina[4] = { 0.53f, 0.81f, 0.92f, 1.0f };  /* azul do horizonte de dia */

    glEnable(GL_FOG);
    glFogi(GL_FOG_MODE, GL_LINEAR);
    /* semana 12: a neblina esconde a borda dos pedaços ainda não
       gerados; ela fica completa a RAIO_PEDACOS pedaços do personagem,
       a menor distância até a borda do mundo gerado */
    glFogf(GL_FOG_START, 12.0f);
    glFogf(GL_FOG_END, RAIO_PEDACOS > 0 ? RAIO_PEDACOS * (float)LADO_PEDACO : 16.0f);
    glFogfv(GL_FOG_COLOR, corNeblina);

    glClearColor(0.53f, 0.81f, 0.92f, 1.0f);   /* cor de fundo: azul do céu */

    srand((unsigned)time(NULL));            /* onde os inimigos surgem */
    iniciaMundo();                          /* gera os pedaços em volta do início */
    liberaCursor();                         /* menu inicial: cursor visivel */

    ultimoTempo = glutGet(GLUT_ELAPSED_TIME);
    inicioContagem = ultimoTempo;

    s11_init();                             /* áudio e partículas (semana 11) */
    atexit(s11_shutdown);                   /* fecha o áudio ao sair com Q */
    glutMainLoop();                         /* laço principal: só sai com Q no menu */
    return 0;
}