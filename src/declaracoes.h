/* Provisório: o bloco de declarações antecipadas do mine.c original, copiado
   sem alteração. Cada módulo novo leva as suas declarações para o próprio .h
   e este arquivo some quando o último módulo sair do mine.c. Contém `static`
   de propósito, por isso o check-cabecalhos o dispensa enquanto existir. */
#ifndef DECLARACOES_H
#define DECLARACOES_H

/* ================================================================== */
/* Declarações antecipadas                                            */
/* Funções e variáveis usadas antes do ponto do arquivo em que        */
/* são definidas. Servem também de índice do que cada parte faz.      */
/* ================================================================== */

/*
 * Texturas e transparência: o atlas, a célula de cada face, as faces
 * ocultas, a casinha de vidro e o desenho em três passadas. Tudo
 * definido na seção TEXTURAS E TRANSPARÊNCIA.
 */
/* 1. atlas: leitura do arquivo e envio à placa de vídeo */
extern GLuint atlas;                /* objeto de textura do atlas */
unsigned char *lerPPM(const char *nome, int *l, int *a);
unsigned char *converteRGBA(const unsigned char *rgb, int l, int a);
void carregaAtlas(void);
void carregaTexturasUI(void);

/* 2. célula do atlas de cada face */
int  celulaDaFace(int tipo, int face);
void coordenadasDaCelula(int celula, float *s0, float *t0, float *lado);

/* 3. passada de cada tipo e faces que um vizinho esconde */
int  passadaDoBloco(int tipo);
int  blocoOpaco(int tipo);
int  faceVisivel(int tipo, int vizinho);
int  facesVisiveis(int x, int y, int z);    /* soma de bits FACE_ */

/* 4. casinha de vidro */
void casinhaEm(int x, int z);

/* 5. desenho da cena, em três passadas (ver desenhaOpacos) */
typedef struct {
    int x, y, z;                    /* posição do bloco na matriz */
    float distancia;                /* ao olho, ao quadrado */
} BlocoTransparente;
#define MAX_TRANSPARENTES (MAX_PEDACOS * LADO_PEDACO * ALTURA_MUNDO * LADO_PEDACO)

void desenhaOpacos(void);           /* passadas 1 (opacos) e 2 (recorte) */
int  listaTransparentes(float olhoX, float olhoY, float olhoZ,
                        BlocoTransparente *lista);
void desenhaTransparentes(void);    /* passada 3 (vidro e água) */

/* 6. posição do olho da câmera */
void posicaoDoOlho(float *x, float *y, float *z);

/*
 * O cenário: a geração procedural (semente, ruído e oitavas), os
 * pedaços do mundo, cada um com a sua matriz 3D, e o desenho dos blocos.
 */
/* Um pedaço do mundo (semana 12): LADO_PEDACO x LADO_PEDACO colunas.
   A coluna x do mundo vai de px * LADO_PEDACO a px * LADO_PEDACO + 15. */
typedef struct {
    int ativo;                  /* 1 se esta entrada da tabela está em uso */
    int px, pz;                 /* índice do pedaço */
    unsigned char blocos[LADO_PEDACO][ALTURA_MUNDO][LADO_PEDACO];  /* [x][y][z] locais */
    GLuint listas;              /* 3 display lists: opacos, recorte e a  */
    int sujo;                   /* superfície da água; sujo = regravar   */
} Pedaco;

void sujaPedacoEVizinhos(int px, int pz);   /* regravar na próxima vez */
void sujaTodosOsPedacos(void);
extern Pedaco pedacos[MAX_PEDACOS]; /* a tabela dos pedaços ativos (ver MUNDO) */
extern unsigned int semente;        /* semente do mundo (lida de argv em main) */

/* Barra de itens da Semana 10. Os nove tipos são os blocos que o botão
   direito coloca; o número de cada espaço é quantos itens daquele tipo
   foram recolhidos (contagem[], da semana 9). */
#define NUM_ITENS 9
extern const int tiposItens[NUM_ITENS];
extern int itemSelecionado;

/* desenho de um bloco */
void corDaFace(int tipo, float brilho, float tom);
void desenhaBloco(int tipo, float tom, int faces);  /* cubo de lado 1 na origem */
static void estadoDoBloco(int tipo);                /* material e textura */
static void facesDoBloco(int tipo, float tom, int faces,
                         float ox, float oy, float oz);  /* só vértices */
void blocoEm(int tipo, int x, int y, int z);

/* Iluminação fixa (OpenGL 1.0) e demonstração isolada do Bloco 3. */
void inicializaIluminacao(void);
void atualizaComponentesLuz(void);
void defineLuzDoCenario(void);
void aplicaMaterial(int tipo);
void desenhaDemonstracao(void);
extern int modoDemonstracao, modoComponentesLuz, modoSombreamento;
extern float anguloDemonstracao;

/* Recursos acrescentados: texturas procedurais e shaders de agua/fogo. */
static GLuint texturasBlocos[18] = {0};
static int usaTexturasProcedurais = 0;  /* tecla X; 0: atlas */
extern float brilhoDoCeu;
static GLuint programaAgua = 0, programaFogo = 0;
static GLint tempoAguaLoc = -1, tempoFogoLoc = -1, luzAguaLoc = -1;
static int shadersDisponiveis = 0;
static int emissaoDemo = 0;
static int texturaDoBloco(int tipo);
static void inicializaTexturas(void);
static void inicializaShaders(void);
static void desenhaAgua(void);
static void desenhaFogo(void);

/* Semana 11: áudio e partículas (ver ÁUDIO E PARTÍCULAS) */
#define S11_CAPACIDADE 768          /* partículas vivas ao mesmo tempo */
int  s11_init(void);
void s11_shutdown(void);
void s11_audio_pause(void);
void s11_update(float dt, float x, float y, float z,
                float cx, float cy, float cz,
                float dx, float dy, float dz, int blocoPes,
                int noChao, float noiteMix, float gravidade,
                float fx, float fy, float fz,
                float ax, float ay, float az);
void s11_draw_opacas(void);
int  s11_posicao_transparente(int i, float *x, float *y, float *z);
void s11_draw_transparente(int i);
void s11_break(int tipo, float x, float y, float z);
void s11_place(int tipo, float x, float y, float z);
void s11_jump(float x, float y, float z);
void s11_collect(float x, float y, float z);
void s11_hit(float x, float y, float z);
void s11_dano_jogador(int fatal);
void s11_splash(float x, float y, float z);
void s11_land(float x, float y, float z, int blocoPes);
/* billboard: geometria dos itens da semana 8, também usada pelas partículas */
void desenhaBillboard(float meiaLargura, float base, float topo,
                      int texturizado, float s0, float t0, float lado);

/* geração procedural (semana 12) */
static float suave(float t);        /* 3t^2 - 2t^3, definida em CÂMERA */
float espalha(int x, int z, unsigned int canal);
float ruidoValor(float x, float z);
float ruidoOitavas(float x, float z);
int   alturaDoTerreno(int x, int z);
int   vegetacaoEm(int x, int z);

/* pedaços e acesso à matriz, sempre em coordenadas de MUNDO */
int  pedacoDe(int c);               /* índice do pedaço da coluna c */
int  localDe(int c);                /* posição de c dentro do pedaço, 0..15 */
Pedaco *pedacoEm(int px, int pz);   /* NULL se não está gerado */
int  dentroDoMundo(int x, int y, int z);
void colocaBloco(int tipo, int x, int y, int z);
int  blocoNoMundo(int x, int y, int z);

/* construção de cada pedaço e do mundo em volta do personagem */
void colunaEm(int x, int z);
void arvoreEm(int x, int z);
void nuvemEm(int x, int z, int largura, int fundo);
void geraPedaco(Pedaco *p, int px, int pz);
void atualizaPedacos(void);
void iniciaMundo(void);
void registraAlteracao(int x, int y, int z, int tipo);
int  topoDaColuna(int x, int z);    /* y do bloco mais alto, ou -1 */
void posicaoInicial(void);          /* põe o personagem no início, no chão */
void saltoDemonstracao(void);       /* tecla K: 4 pedaços à frente */

/*
 * A posição do personagem e a colisão dele com o mundo.
 */
/* posição do personagem; jogadorY é a altura dos PÉS (ver COLISÃO) */
extern float jogadorX, jogadorY, jogadorZ;

extern float velocidadeY;           /* velocidade vertical, blocos/s */
extern int   jogadorNoChao;         /* 1 se está apoiado em um bloco */

/* resultado de moveCaixa: eixos em que o movimento foi barrado */
#define BLOQ_X     1
#define BLOQ_Z     2
#define BLOQ_BAIXO 4                /* desceu e achou chão */
#define BLOQ_CIMA  8                /* subiu e bateu a cabeça */

int  blocoSolido(int x, int y, int z);
int  caixaLivre(float x, float y, float z, float largura, float altura);
int  posicaoLivre(float x, float y, float z);
int  moveCaixa(float *x, float *y, float *z, float largura, float altura,
               float dx, float dy, float dz);
void moveJogador(float dx, float dy, float dz);

/*
 * Orientação do olhar, lente (projeção), posição da câmera em primeira
 * e terceira pessoa e desenho do personagem.
 */
extern float yaw, pitch;            /* orientação do olhar, em graus */
extern int   modoCamera;            /* PRIMEIRA_PESSOA ou TERCEIRA_PESSOA */

extern int   larguraJanela, alturaJanela;
extern int   projecaoOrtogonal;     /* 0 perspectiva, 1 ortográfica */
extern float campoDeVisao;          /* graus */

void aplicaProjecao(void);
void redimensiona(int largura, int altura);
void direcaoDoOlhar(float *dx, float *dy, float *dz);
void desenhaJogador(void);
void posicionaCamera(void);

/*
 * Semana 9. Seleção do bloco sob a mira: percurso em grade, contorno e
 * a edição do mundo (quebrar e colocar).
 */
typedef struct {
    int   acertou;                  /* 1 se há bloco dentro do alcance */
    int   x, y, z;                  /* célula sólida atingida (quebrar) */
    int   ax, ay, az;               /* célula vazia anterior (colocar) */
    float distancia;                /* do início do raio até a célula, em blocos */
} Alvo;

extern Alvo alvo;                   /* resultado do quadro corrente */
extern int  inimigoMirado;          /* índice do inimigo sob a mira, ou -1 */

int  blocoSelecionavel(int tipo);
int  percursoEmGrade(float ox, float oy, float oz, float dx, float dy, float dz,
                     float inicio, float fim, Alvo *resultado);
void raioDaMira(float *ox, float *oy, float *oz, float *dx, float *dy, float *dz,
                float *inicio, float *fim);
void atualizaMira(void);
void desenhaContorno(void);
void quebraBloco(void);
void colocaBlocoMirado(void);
void cliqueEdicao(int botao);

/*
 * Semana 9. Itens soltos e a contagem recolhida de cada tipo.
 */
typedef struct {
    float x, y, z;                  /* y é a base do cubo */
    float vy;                       /* velocidade vertical */
    float idade;                    /* s desde que apareceu */
    int   tipo;
} Item;

extern Item itens[MAX_ITENS];
extern int  numItens;
extern int  contagem[NUM_TIPOS];    /* itens recolhidos, por tipo */

void criaItem(int tipo, float x, float y, float z);
void atualizaItens(float dt);
void desenhaItens(void);

/*
 * Semana 9. Inimigos: estrutura, atualização, desenho e combate.
 */
typedef struct {
    float x, y, z;                  /* pés, centro da caixa */
    float vy;                       /* velocidade vertical */
    float kx, kz;                   /* velocidade do recuo, decai sozinha */
    float yaw;                      /* orientação, como a da câmera */
    float fase, amplitude;          /* animação das pernas */
    float ferido;                   /* s restantes de vermelho */
    int   vida;
} Inimigo;

extern Inimigo inimigos[MAX_INIMIGOS];
extern int     numInimigos;
extern int     vidaJogador;
extern float   invulnerabilidade;   /* s restantes sem levar dano */

int  raioContraCaixa(float ox, float oy, float oz, float dx, float dy, float dz,
                     const float minimo[3], const float maximo[3], float *entrada);
int  criaInimigo(float x, float y, float z);
void atualizaInimigo(Inimigo *e, float dt);
void atualizaInimigos(float dt);
void desenhaInimigo(const Inimigo *e);
void atacaInimigo(int i);
void reapareceJogador(void);

/*
 * Dia e noite: o relógio é o ângulo do sol (semana 8).
 */
extern float anguloSol;             /* graus: 0 nasce, 90 meio-dia, 270 meia-noite */
int  ehNoite(void);

/*
 * Teclado, mouse e roda, e a atualização do movimento a cada quadro.
 * As funções de callback são registradas na GLUT por main().
 */
extern int ultimoTempo;             /* tempo da atualização anterior, em ms */

/* animação de caminhada, atualizada em atualiza() e usada pelo desenho
   do personagem */
extern float faseCaminhada;         /* radianos; avança com a distância */
extern float amplitudeCaminhada;    /* 0 parado, 1 andando */

/* teclado */
void teclado(unsigned char tecla, int x, int y);
void tecladoSolto(unsigned char tecla, int x, int y);
void especial(int tecla, int x, int y);
void especialSolto(int tecla, int x, int y);

/* mouse */
void movimentoMouse(int x, int y);
void capturaCursor(void);
void liberaCursor(void);
void alternaCaptura(void);
void cliqueMouse(int botao, int estado, int x, int y);
void entradaJanela(int estado);
void mudaZoom(int direcao);
void rodaMouse(int roda, int direcao, int x, int y);

/* atualização */
void atualiza(void);

/* Interface e estados do jogo. */
typedef enum {
    ESTADO_MENU_PRINCIPAL,
    ESTADO_JOGANDO,
    ESTADO_PAUSADO,
    ESTADO_INSTRUCOES
} EstadoJogo;

extern EstadoJogo estadoJogo;
extern int botaoSelecionado;

void iniciaInterface(void);
void terminaInterface(void);
void abreMenu(void);
void fechaMenu(void);
void alternaMenu(void);
void desenhaInterface(void);
void movimentoInterface(int x, int y);
static int numeroBotoesTela(void);
static void acionaBotaoTela(int indice);
static int pontoNoBotao(int x, int y, int indice);

/*
 * Mira no centro da tela e informações provisórias no título da janela
 * (a interface completa fica para a semana 10).
 */
extern int tituloSujo;              /* 1: refazer o título no próximo quadro */

void desenhaMira(void);
void atualizaTitulo(int fps);
const char *nomeDoTipo(int tipo);

#endif /* DECLARACOES_H */
