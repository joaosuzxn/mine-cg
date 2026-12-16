/*
 * Projeto Minecraft
 *
 * Reúne o que foi visto nas semanas 1 a 12, na aula de texturas e
 * transparência e na de iluminação:
 *   Semana 1: janela, laço principal, tempo de quadro, FPS, ESC
 *   Semana 2: primitivas (GL_QUADS) e cor por face
 *   Semana 3: cubo 3D, buffer de profundidade, descarte de faces,
 *             transformações e instâncias com glPushMatrix/glPopMatrix
 *   Semana 4: perspectiva, correção de proporção, câmera com gluLookAt
 *             e navegação pelo teclado
 *   Semana 5: teclado lido por estado, movimento escalado pelo tempo de
 *             quadro, mouse com yaw e pitch e captura do cursor, colisão
 *             por caixa alinhada aos eixos, câmera em primeira e
 *             terceira pessoa e aproximação pelo campo de visão
 *   Texturas e transparência: atlas de texturas lido de um PPM,
 *             coordenadas por face, filtro GL_NEAREST, GL_MODULATE com a
 *             iluminação, canal alfa com cor-chave, recorte (teste de
 *             alfa) nas folhas, mistura no vidro e na água, desenho em
 *             três passadas e remoção das faces que um vizinho opaco
 *             esconde
 *   Iluminação: luz ambiente, difusa e especular, materiais, normais
 *             por face, normalização, sombreamento plano e Gouraud, luz
 *             pontual e direcional, demonstração isolada (tecla I),
 *             texturas procedurais e água e fogo em shaders GLSL
 *   Semana 8: plantas em planos cruzados, itens como imagem que acompanha
 *             a câmera, céu em domo com sol e lua, neblina e ciclo de dia
 *             e noite, que move a luz direcional
 *   Semana 9: gameplay. Raio da mira com percurso em grade (Amanatides e
 *             Woo) e contorno do bloco selecionado; quebrar e colocar
 *             blocos pelo mouse (glutMouseFunc); itens soltos que caem e
 *             são recolhidos; gravidade, pulo e colisão vertical; inimigos
 *             articulados que surgem à noite, perseguem, atacam e são
 *             atacados (raio contra caixa)
 *   Semana 10: interface 2D sobre a cena: menu principal, pausa e
 *             instruções como estados do jogo, botões com o mouse, mira,
 *             barra de nove itens com miniaturas 3D e informações em tela
 *   Semana 11: áudio digital e partículas. Sons dos eventos com
 *             variantes, passos por material, sons contínuos de fogo e
 *             água posicionais (miniaudio.h), ambiente de dia e noite;
 *             fragmentos, fumaça, faíscas, respingos e poeira como
 *             billboards, na mesma fila ordenada do vidro e da fogueira
 *   Semana 12: geração procedural. Terreno por ruído de valor com
 *             oitavas a partir de uma semente; água até o nível do mar e
 *             areia nas margens; árvores e flores espalhadas por hash; o
 *             mundo dividido em pedaços de 16 x 16 colunas, gerados e
 *             descartados conforme o personagem anda, com as alterações
 *             do jogador guardadas à parte
 *   Tocha e luz por bloco: tocha no chão e na parede; níveis de luz
 *             por bloco, espalhados por inundação em largura numa grade
 *             e gravados na cor dos vértices como emissão
 *
 * Cenário: um mundo sem borda, gerado a partir de uma semente, com
 * colinas, picos nevados, lagos, praias, árvores e flores. Perto do ponto
 * inicial ficam uma casinha de vidro, uma fogueira, itens soltos e duas
 * nuvens. Os blocos são feitos com um único cubo de lado 1, desenhado
 * várias vezes em posições diferentes.
 *
 * Arquivos lidos da pasta atual (o jogo precisa ser rodado da pasta do
 * projeto): atlas.ppm (texturas dos blocos), sol.ppm e lua.ppm (astros)
 * as imagens .ppm de assets/ui (logotipo, subtítulo e versão do menu) e
 * os sons .wav de sons/.
 *
 * Eixos do mundo:
 *   x  esquerda para a direita, sem limite (também negativo)
 *   y  altura: 0 é o fundo, cresce para cima até ALTURA_MUNDO - 1
 *   z  fundo para a frente, sem limite (também negativo)
 *
 * Controles (no jogo; o menu principal usa o mouse, Tab e Enter):
 *   W / S        andar para frente / para trás
 *   A / D        andar para a esquerda / para a direita
 *   R            correr (segurando, junto com W, A, S, D)
 *   Setas < >    girar o olhar
 *   Espaço       pular (só apoiado no chão)
 *   Mouse        direção do olhar
 *   Botão esq.   segurar quebra o bloco sob a mira; num inimigo, ataca;
 *                com a glock, atira
 *   Botão dir.   colocar o bloco da barra, encostado na face mirada
 *   1 a 9, roda  escolher o espaço da barra de itens
 *   + -          aproximar / afastar (campo de visão)
 *   Tab          liberar / capturar o cursor; clique também captura
 *   F5 ou V      alternar terceira (início) / primeira pessoa
 *   P            alternar perspectiva / ortográfica
 *   N / T        pular para a noite ou o dia / ciclo de dia e noite rápido
 *   O            alternar sol (direcional) / lâmpada (pontual)
 *   X            alternar atlas / texturas procedurais
 *   K / H        ir 4 pedaços à frente / voltar ao início (demonstração
 *                da geração e do descarte de pedaços, semana 12)
 *   I            abrir / fechar a demonstração de iluminação; nela,
 *                1 / 2 / 3 escolhem as componentes da luz, F / G o
 *                sombreamento plano / Gouraud e E a emissão do cubo
 *   ESC          abrir / fechar a pausa, ou voltar das instruções
 *   Q            sair (em um menu)
 *
 * Organização do código: um .c/.h por assunto, em pastas de src/ por domínio, na ordem de leitura
 *   bloco, texturas, render, iluminação, geração, mundo, corpo, jogador,
 *   câmera, céu, mira, itens, inimigos, áudio, partículas, entrada,
 *   interface e main (tabela no README.md)
 *
 * Compilar e rodar (qualquer sistema, com o make da pasta do projeto):
 *   make                 compila para build/mine (build/mine.exe no Windows)
 *   build/mine [semente] roda, sempre da pasta do projeto
 *   make clean           apaga a pasta build
 * O Makefile escolhe as bibliotecas de cada sistema (macOS: GLUT da Apple,
 * sem roda do mouse; Linux e Windows: freeglut e GLEW; no Windows o
 * windres embute o ícone). Sem áudio (sem a miniaudio): make DEFS=-DS11_SEM_AUDIO.
 *
 * Os mesmos comandos de uma linha, sem o make (da raiz do projeto):
 *   Linux:   gcc <os .c de src e de suas subpastas> -Isrc -I. -o mine -lGLEW -lGL -lGLU -lglut -lm -lpthread -ldl
 *   Windows: windres mine.rc -O coff -o mine.res.o
 *            gcc <os .c de src e de suas subpastas> -Isrc -I. mine.res.o -o mine.exe -lglew32 -lfreeglut \
 *                -lopengl32 -lglu32 -lwinmm -lole32 -luuid -lm
 *   macOS:   clang <os .c de src e de suas subpastas> -Isrc -I. -o mine -framework OpenGL -framework GLUT \
 *                -framework ApplicationServices -lpthread -lm
 *
 * A semente do mundo é o primeiro argumento (sem ele, SEMENTE_PADRAO):
 *   build/mine 42
 */

#ifndef JOGO_H
#define JOGO_H

#ifdef _WIN32
#include <windows.h>
#include "resource.h"
#endif

#ifdef __APPLE__
/* macOS: usa a GLUT e o OpenGL nativos da Apple, sem GLEW; essa GLUT
   não tem a roda do mouse nem o Shift como tecla especial */
#define GL_SILENCE_DEPRECATION
#include <GLUT/glut.h>
#include <OpenGL/glu.h>
#include <ApplicationServices/ApplicationServices.h>   /* mouse no macOS,
                                                          ver movimentoMouse */
#else
#include <GL/glew.h>            /* carrega as funções do OpenGL */
#include <GL/freeglut.h>        /* janela, teclado, mouse e laço principal;
                                   a versão freeglut traz a roda do mouse */
#include <GL/glu.h>             /* gluPerspective e gluLookAt */
#endif

#include <stdio.h>              /* printf, sprintf */
#include <stdlib.h>             /* exit */
#include <math.h>               /* sinf, cosf, floorf, sqrtf, ceilf */
#include <ctype.h>              /* tolower */
#include <time.h>               /* time, para a semente do rand */
#include <string.h>             /* strcmp, memset */
#include <stdint.h>             /* uint32_t */

/* Display lists por pedaço. O desenho de um pedaço só muda quando ele
   (ou um vizinho) é gerado ou editado, então é gravado uma vez numa
   lista e repetido com glCallList, em vez de refazer milhares de
   glBegin/glEnd por quadro. -DUSA_LISTAS=0 volta ao desenho direto,
   bloco a bloco (para comparar o FPS na semana de desempenho). */
#ifndef USA_LISTAS
#define USA_LISTAS 1
#endif

#define PI 3.14159265f
#define INFINITO 1e30f          /* "nunca": distância de um eixo paralelo ao raio */

/* Modos didáticos opcionais para a demonstração da Semana 10.
   Sem nenhuma flag, o projeto mantém o comportamento original. */
#ifndef DEMO_UI_MATRIX_ONLY   //Simula uma interface de usuário mínima, só com a matriz de blocos
#define DEMO_UI_MATRIX_ONLY 0 //Guarda apenas a matriz de projeção
#endif

#ifndef DEMO_UI_FIXED_BAR   //Simula uma interface de usuário mínima, só com a barra fixa de itens
#define DEMO_UI_FIXED_BAR 0 //A barra sai do centro ao redimensionar a janela
#endif

#ifndef DEMO_UI_RAW_MOUSE_Y   //Simula a necessidade de considerar o espelhamento do mouse
#define DEMO_UI_RAW_MOUSE_Y 0 //A GLUT fornece a posição do mouse com origem no canto superior esquerdo
#endif                        //A interface OpenGL foi configurada com origem no canto inferior esquerdo

#ifndef DEMO_UI_PAUSE_CLOCK   //Simula o arremesso do personagem na pausa segurando botão de movimento
#define DEMO_UI_PAUSE_CLOCK 0 //O relógio do jogo continua contando mesmo pausado, precisa reiniciar
#endif

#define DEMO_UI_FIXED_BAR_X 215.0f

/* Modos didáticos da Semana 12 (geração procedural). Cada um reproduz
   um defeito que a aula mostra antes da regra que o corrige. Sem
   nenhuma flag, o mundo é gerado do jeito certo. Ver
   demonstracao/semana12/README.md. */
#ifndef DEMO_PCG_RAND     /* 1: altura de cada coluna sorteada com rand(): */
#define DEMO_PCG_RAND 0   /*    espetos, e o terreno muda ao voltar        */
#endif

#ifndef DEMO_PCG_LOCAL    /* 1: o ruído recebe a posição DENTRO do pedaço: */
#define DEMO_PCG_LOCAL 0  /*    o mesmo pedaço repetido em toda direção    */
#endif

#ifndef DEMO_PCG_TRUNCA   /* 1: índice do pedaço com divisão que trunca    */
#define DEMO_PCG_TRUNCA 0 /*    rumo a zero: faixa duplicada perto da      */
#endif                    /*    origem, nas coordenadas negativas          */

/* ------------------------------------------------------------------ */
/* Tipos de bloco                                                     */
/* Cada tipo é só um número com nome. O número não muda a forma do    */
/* bloco (todos são o mesmo cubo); ele só escolhe a aparência: a      */
/* célula do atlas de cada face, em celulaDaFace(), ou a cor sólida,  */
/* em corDaFace(). Para criar um tipo novo: um #define aqui e um case */
/* em uma das duas.                                                   */
/* VAZIO marca uma posição sem bloco na matriz do mundo. Os tipos de  */
/* PELE a OLHO não aparecem no mundo: são as cores do personagem.     */
/* ------------------------------------------------------------------ */

#define VAZIO   0
#define GRAMA   1
#define TERRA   2
#define PEDRA   3
#define TRONCO  4
#define FOLHA   5
#define AREIA   6
#define AGUA    7
#define NUVEM   8
#define NEVE    9
#define PELE    10
#define CABELO  11
#define CAMISA  12
#define CALCA   13
#define SAPATO  14
#define OLHO_BRANCO 15
#define OLHO    16
#define VIDRO   17      /* semitransparente, da casinha de vidro */
#define PLANTA  18      /* planta em plano cruzado (semana 8) */
#define ZUMBI_PELE   19 /* cores do inimigo; ZUMBI_PELE também é o item */
#define ZUMBI_CAMISA 20 /* que ele deixa ao morrer ("carne")            */
#define ZUMBI_CALCA  21
#define ZUMBI_DANO   22 /* o inimigo todo fica vermelho ao ser atingido */
#define MACA         23 /* item: maçã, só aparece solta no chão          */
#define MINERIO_DIAMANTE 24 /* pedra com cristais, aparece nos andares baixos */
#define TERRACOTA        25
#define OBSIDIANA        26
#define CHAPEU_COGUMELO  27
#define CAULE_COGUMELO   28
#define CERCA            29 /* opaca, madeira cheia; formato em mundo/cerca (poste + travessas) */
/* Tocha (mundo/tocha): TOCHA está no chão; as quatro de parede apontam
   para o lado oposto ao bloco que as segura (NORTE aponta para z - 1). */
#define TOCHA        30 /* em pé, sobre o bloco de baixo */
#define TOCHA_NORTE  31 /* aponta para z - 1, presa ao bloco de z + 1 */
#define TOCHA_SUL    32 /* aponta para z + 1 */
#define TOCHA_LESTE  33 /* aponta para x + 1 */
#define TOCHA_OESTE  34 /* aponta para x - 1 */
/* Cores do explosivo (como as do zumbi, não aparecem no mundo); EXPLOSIVO_CORPO
   também é o item que ele deixa ao morrer ("polvora") */
#define EXPLOSIVO_CORPO 35 /* o barril cinza-chumbo */
#define EXPLOSIVO_FAIXA 36 /* a faixa vermelha do barril */
#define ARQUEIRO_OSSO 37 /* o branco-osso do esqueleto; também o item "osso" */
/* WePinky (o bioma rosa): três blocos cúbicos comuns */
#define GRAMA_ROSA    38 /* opaca; topo rosa, lados e base como a grama */
#define FOLHA_ROSA    39 /* recorte, como a FOLHA */
#define AREIA_ROSA    40 /* opaca, rosa-clara com brilhos */
/* Plantas do WePinky, todas em recorte e atravessáveis como a PLANTA (render/bloco: ehPlanta) */
#define PETALAS       41 /* pétalas que boiam no lago de perfume */
#define FITA          42 /* fitas de cetim penduradas sob a folha rosa */
#define PINCEL        43 /* pincel de maquiagem espetado na margem */
/* Cores do batom (não aparecem no mundo); BATOM_CERA também é o item "cera de batom" que ele deixa */
#define BATOM_CERA   44 /* a ponta vermelha */
#define BATOM_ESTOJO 45 /* o estojo preto */
#define BATOM_OLHO    46 /* os olhos amarelos, salientes */
/* Plantas da grama, em planos cruzados como a PLANTA (render/bloco: ehPlanta) */
#define PAPOULA        47
#define MARGARIDA      48
#define CAPIM          49
/* Ferramentas (entidades/ferramentas): ficam na barra, mas não se colocam no mundo */
#define PICARETA       50
#define PISTOLA        51 /* a glock */
#define COR_METAL      52 /* as cores delas, como as do personagem */
#define COR_CABO       53
#define COR_FERROLHO   54 /* a glock: o ferrolho, quase preto... */
#define COR_POLIMERO   55 /* ...e o corpo, grafite */
/* A fábrica (mundo/fabrica) e os frascos e batons gigantes */
#define PLASTICO_ROSA  56
#define DOURADO        57
#define BASTAO         58 /* a cera vermelha do batom gigante */
#define MOEDOR         59 /* quebrá-lo solta um perfuminho; não vira item nem entra na barra */
#define ESTEIRA        60
#define FRASCO_ROSA    61 /* as cores do perfuminho: vidro, tampa e pernas, pupila */
#define FRASCO_ESCURO  62
#define FRASCO_PUPILA  63
#define COR_DOURADA    64
#define NUM_TIPOS    65 /* tamanho dos vetores indexados pelo tipo */

/* Luz: nível 0 a 14 por célula; a tocha emite LUZ_TOCHA. Com nível
   LUZ_SEM_ZUMBI ou mais, não nasce zumbi; LUZ_OPACO marca o bloco que barra a luz. */
#define LUZ_TOCHA         14
#define LUZ_SEM_ZUMBI     8
#define LUZ_OPACO         255
#define MAX_TOCHAS_PEDACO 64
/* A curva da luz da tocha: cada nível a menos fica com QUEDA_LUZ do anterior
   (como na referência) e a cor é quente, laranja amarelada */
#define QUEDA_LUZ         0.8f
#define COR_TOCHA_R       1.0f
#define COR_TOCHA_G       0.78f
#define COR_TOCHA_B       0.45f
/* Vento nas folhas e plantas (shader de render/texturas): quanto cada uma se
   desloca, em blocos. A folha e a fita andam inteiras; a planta, só a ponta */
#define VENTO_FOLHA       0.05f
#define VENTO_PLANTA      0.11f
/* Fumaça das tochas: só as que estão a até RAIO_FUMACA_TOCHA do jogador, e
   cada uma solta em média TAXA_FUMACA_TOCHA fumaças por segundo (uma a cada
   0,5 s); FAISCA_TOCHA é a chance de vir uma faísca junto */
#define RAIO_FUMACA_TOCHA 16.0f
#define TAXA_FUMACA_TOCHA 2.0f
#define FAISCA_TOCHA      0.35f

/* Formato da cerca (ver mundo/cerca.c), em fração do bloco: o poste
   ocupa o miolo, as travessas são mais finas e saem dele até a borda. */
#define CERCA_POSTE_MIN     0.375f
#define CERCA_POSTE_MAX     0.625f
#define CERCA_TRAVESSA_MIN  0.4375f   /* espessura da travessa, na horizontal */
#define CERCA_TRAVESSA_MAX  0.5625f
#define CERCA_BAIXA_Y_MIN   0.375f    /* travessa de baixo */
#define CERCA_BAIXA_Y_MAX   0.5625f
#define CERCA_ALTA_Y_MIN    0.75f     /* travessa de cima */
#define CERCA_ALTA_Y_MAX    0.9375f
#define ALTURA_COLISAO_CERCA 1.5f     /* a cerca barra como um bloco e meio */
#define MAX_CAIXAS_CERCA    9         /* poste + 2 travessas em cada um dos 4 lados */

/* Formato da tocha (desenho em render/bloco, caixa de mira em mundo/tocha):
   um palito de 2/16 de lado e 10/16 de altura. Na parede ele sai inclinado
   para longe do apoio, com a base a 3/16 de altura; SEN e COS são do ângulo
   (22 graus), escritos já calculados para a caixa e o desenho usarem os mesmos números. */
#define TOCHA_MEIO_LADO      0.0625f
#define TOCHA_ALTURA         0.625f
#define TOCHA_MEIO_CAIXA     0.125f /* meia largura da caixa de chão (4/16), mais larga que o palito */
#define TOCHA_BASE_PAREDE    0.1875f
#define TOCHA_SEN            0.3746f
#define TOCHA_COS            0.9272f

/* Em que passada de desenho cada tipo entra (ver desenhaOpacos):
   opacos primeiro, depois o recorte (folhas, com vazados) e por último
   os semitransparentes (vidro e água) */
#define PASSADA_OPACA       0
#define PASSADA_RECORTE     1
#define PASSADA_TRANSLUCIDA 2

/* ------------------------------------------------------------------ */
/* Tamanho do mundo e dos pedaços (semana 12)                         */
/* O mundo não tem borda: é dividido em pedaços (chunks) de           */
/* LADO_PEDACO x LADO_PEDACO colunas e altura total ALTURA_MUNDO.     */
/* Só os pedaços a até RAIO_PEDACOS do pedaço do personagem existem   */
/* na memória: (2 * RAIO_PEDACOS + 1)^2 deles.                        */
/* ------------------------------------------------------------------ */

#define LADO_PEDACO   16  /* colunas de cada pedaço, em x e em z */
#define ALTURA_MUNDO  32  /* andares em y, de 0 a 31 */
#ifndef RAIO_PEDACOS
#define RAIO_PEDACOS   2  /* pedaços gerados em volta do jogador: 5 x 5 */
#endif
#define MAX_PEDACOS   ((2 * RAIO_PEDACOS + 1) * (2 * RAIO_PEDACOS + 1))

/* Alterações do jogador (mundo/alteracoes): quantas posições o mundo
   lembra e a folga reservada para o que cai junto de uma edição (as
   tochas sem apoio em volta). Cheio, quebrar, colocar e explodir são
   recusados, em vez de mudar algo que voltaria ao regerar o pedaço.
   -DMAX_ALTERACOES=64 enche o registro rápido, para ver o limite. */
#ifndef MAX_ALTERACOES
#define MAX_ALTERACOES     65536
#endif
#define MARGEM_ALTERACOES  8
#define TAM_TABELA_ALTERACOES (2 * MAX_ALTERACOES)  /* metade vazia: sondagem curta */

/* ------------------------------------------------------------------ */
/* Terreno por ruído (semana 12). Efeito ao aumentar cada um:         */
/*                                                                    */
/*   FREQUENCIA    colinas mais estreitas e próximas                  */
/*   AMPLITUDE     diferença maior entre vales e picos                */
/*   OITAVAS       mais detalhe fino, mais cálculo por coluna         */
/*   PERSISTENCIA  detalhes mais fortes em relação à forma geral      */
/*   NIVEL_AGUA    mais área coberta por água                         */
/* ------------------------------------------------------------------ */

#define SEMENTE_PADRAO  35u   /* início em terra firme, com lago e picos à vista */
#define ALTURA_BASE     10
#define AMPLITUDE       16.0f
#ifndef FREQUENCIA
#define FREQUENCIA      0.03f /* -DFREQUENCIA=0.06 deixa as colinas mais juntas */
#endif
#ifndef OITAVAS
#define OITAVAS         4     /* -DOITAVAS=1 mostra uma camada só */
#endif
#define PERSISTENCIA    0.5f  /* razão entre amplitudes */
#define LACUNARIDADE    2.0f  /* razão entre frequências */
#define NIVEL_AGUA      7     /* nível do mar: abaixo disso, água */
#define FAIXA_AREIA     1     /* colunas até NIVEL_AGUA + isto viram areia */
#define NIVEL_NEVE      16    /* colunas a partir desta altura têm neve
                                 no topo em vez de grama */
#define ALTURA_NUVEM    28    /* altura (y) das nuvens, acima da neve */
#define PROB_ARVORE     0.015f
#define PROB_FLOR       0.04f
/* sorteadas depois das de cima, na sobra: árvores e flores antigas não mudam de lugar */
#define PROB_CAPIM     0.08f
#define PROB_PAPOULA   0.015f
#define PROB_MARGARIDA 0.015f
#define PROB_COGUMELO  0.004f  /* árvore de cogumelo: mais rara que a árvore */
/* WePinky: chances por coluna do canal CANAL_VEG_WEPINKY (somam em vegetacaoEm) */
#define PROB_ARVORE_WEPINKY    0.02f
#define PROB_FRASCO_WEPINKY    0.005f  /* frasco de perfume gigante */
#define PROB_BATOM_WEPINKY     0.005f  /* batom gigante */
#define PROB_PETALAS     0.25f  /* só em coluna com água */
#define PROB_PINCEL             0.15f  /* só em coluna seca com água ao lado */
#define PROB_FITA              0.35f  /* por folha da borda de baixo da copa */
#define ALTURA_PETALAS   0.13f  /* acima da base da célula: sobre as ondas do shader (até ≈ 0,12) */
#define RAIO_CLAREIRA   7     /* sem árvores nem flores perto do início */

/* canais do espalhamento: usos independentes do mesmo hash */
#define CANAL_TERRENO   0u
#define CANAL_VEGETACAO 1u
#define CANAL_UMIDADE   2u    /* clima do WePinky: independente do relevo */
#define CANAL_POCAS     3u    /* relevo miúdo do WePinky (poças e ilhotas) */
#define CANAL_VEG_WEPINKY 4u  /* árvores, pincel e pétala do WePinky */
#define CANAL_FITA      5u    /* altura do tronco e fitas da árvore do WePinky */
#define CANAL_FABRICA   6u    /* por REGIÃO, e não por coluna: onde a fábrica começa a procurar lugar */
#define CANAL_DIAMANTE  16u   /* + y: cada andar sorteia sozinho; longe dos canais 0 e 1 */

/* WePinky: um segundo ruído, o da UMIDADE, decide onde ele fica; o relevo
   e o clima são independentes. Do início ao WePinky pleno há uma rampa. */
#define FREQ_UMIDADE      0.008f /* campo grande: manchas de uns 125 blocos */
#define OITAVAS_UMIDADE   2
#define UMIDADE_INICIO    0.58f  /* abaixo disso, fator 0 (mundo de sempre) */
#define UMIDADE_PLENO     0.66f  /* daqui para cima, fator 1 */
#define FREQ_POCAS        0.12f  /* poças pequenas: uma célula = uns 8 blocos */
#define FATOR_BIOMA       0.5f   /* a partir daqui a coluna é WePinky de verdade */
#define FATOR_SEM_AREIA   0.25f  /* a partir daqui a margem não vira areia */
#define RAIO_SEM_WEPINKY  40.0f  /* em volta do início não há WePinky... */
#define FAIXA_SEM_WEPINKY 24.0f  /* ...e ele surge em rampa nesta faixa */

/* o ar do WePinky: o céu, a neblina e a luz mudam aos poucos conforme o jogador entra */
#define TEMPO_NEBLINA_WEPINKY  2.0f   /* constante de tempo da transição, em s */
#define NEBLINA_WEPINKY_INICIO 8.0f   /* a neblina começa a esta distância... */
#define NEBLINA_WEPINKY_FIM    28.0f  /* ...e fecha por completo nesta (no pleno) */
#define LUZ_WEPINKY            0.95f  /* a luz difusa e a ambiente caem a este fator */

/* minério de diamante: blocos isolados no lugar da pedra, só nos andares de baixo */
#define ALTURA_DIAMANTE 4     /* y de 1 até aqui */
#define PROB_DIAMANTE   0.03f /* chance por bloco de pedra */

/* ------------------------------------------------------------------ */
/* Atlas de texturas                                                  */
/* Uma única imagem com a aparência de todas as faces, dividida em    */
/* CELULAS_POR_LADO x CELULAS_POR_LADO células de mesmo tamanho. Cada */
/* CEL_ é o índice de uma célula, contado da esquerda para a direita  */
/* e de cima para baixo. O atlas é gerado por                         */
/* tools/atlas/gera-atlas.py.                                         */
/* ------------------------------------------------------------------ */

#define ARQUIVO_ATLAS    "atlas.ppm"
#define CELULAS_POR_LADO 8      /* N: o atlas tem N x N células */
#define TAMANHO_CELULA   16     /* pixels de lado de cada célula */

#define CEL_GRAMA_TOPO  0
#define CEL_GRAMA_LADO  1       /* terra com faixa de grama no alto */
#define CEL_TERRA       2
#define CEL_PEDRA       3
#define CEL_ANEIS       4       /* topo e base do tronco */
#define CEL_CASCA       5       /* laterais do tronco */
#define CEL_FOLHA       6       /* com vazados em magenta (cor-chave) */
#define CEL_VIDRO       7
#define CEL_AGUA        8
#define CEL_AREIA       9
#define CEL_NEVE        10
#define CEL_DIAMANTE    11      /* pedra com cristais ciano */
#define CEL_TERRACOTA   12
#define CEL_OBSIDIANA   13
#define CEL_CHAPEU      14      /* topo e lados do cogumelo: vermelho com pintas */
#define CEL_CAULE       15
#define CEL_CERCA       16      /* tábuas de madeira cheia (sem magenta); o formato vem da geometria */
#define CEL_TOCHA       17      /* palito de madeira com a ponta acesa */
#define CEL_GRAMA_ROSA_TOPO 18  /* rosa com manchas */
#define CEL_GRAMA_ROSA_LADO 19  /* terra com faixa dessa grama no alto */
#define CEL_FOLHA_ROSA      20  /* rosa-clara com vazados em magenta */
#define CEL_AREIA_ROSA             21  /* rosa-clara com pontos de brilho */
#define CEL_PETALAS      22  /* quatro pétalas soltas, magenta em volta */
#define CEL_FITA               23  /* fitas pendentes, magenta entre elas */
#define CEL_PINCEL              24  /* pincel de pé, cerdas no alto */
#define CEL_PAPOULA            25  /* as três plantas da grama, magenta em volta */
#define CEL_MARGARIDA          26
#define CEL_CAPIM              27
#define CEL_PLASTICO           28  /* a fábrica e os gigantes */
#define CEL_DOURADO            29
#define CEL_BASTAO             30
#define CEL_MOEDOR_LADO        31  /* aço com faixa de perigo */
#define CEL_MOEDOR_TOPO        32  /* a boca escura */
#define CEL_ESTEIRA            33
#define SEM_TEXTURA     (-1)    /* nuvem e personagem: cor sólida */
/* As 6 faces de um bloco, uma por bit, para dizer quais desenhar:
   FACE_TOPO | FACE_BASE são só o topo e a base */
#define FACE_FRENTE   1         /* z = 1 */
#define FACE_TRAS     2         /* z = 0 */
#define FACE_DIREITA  4         /* x = 1 */
#define FACE_ESQUERDA 8         /* x = 0 */
#define FACE_TOPO     16        /* y = 1 */
#define FACE_BASE     32        /* y = 0 */
#define TODAS_FACES   63

/* opacidade (alfa, de 0 a 255) dada às células semitransparentes no
   carregamento: o PPM não tem canal alfa */
#define ALFA_VIDRO 102          /* 0,4 */
#define ALFA_AGUA  153          /* 0,6 */

/* ------------------------------------------------------------------ */
/* Personagem                                                         */
/* Para a colisão, o personagem é uma caixa de LARGURA_JOGADOR x      */
/* ALTURA_JOGADOR x LARGURA_JOGADOR, centrada em x e z e apoiada nos  */
/* pés. Os olhos ficam ALTURA_OLHOS acima dos pés.                    */
/* ------------------------------------------------------------------ */

#define LARGURA_JOGADOR 0.6f    /* lado da caixa em x e z */
#define ALTURA_JOGADOR  1.8f    /* dos pés ao topo da cabeça */
#define ALTURA_OLHOS    1.6f    /* dos pés aos olhos */

#define VELOCIDADE       5.0f   /* blocos por segundo */
#define VELOCIDADE_GIRO  90.0f  /* graus por segundo (setas) */
#define DT_MAXIMO        0.1f   /* maior tempo de quadro aceito, em s */
#define FATOR_CORRIDA    2.0f   /* segurando R, a velocidade dobra */
#define FATOR_AGUA       0.5f   /* na água (WePinky ou lago), anda-se na metade da velocidade */
#define PASSO_MAXIMO     0.5f   /* maior deslocamento testado de uma vez */

#define SENSIBILIDADE 0.1f      /* graus de giro por pixel de mouse */
#define LIMITE_PITCH  89.0f     /* inclinação máxima, para cima e para baixo */

/* ------------------------------------------------------------------ */
/* Câmera                                                             */
/* ------------------------------------------------------------------ */

#define PRIMEIRA_PESSOA 0
#define TERCEIRA_PESSOA 1

#define DISTANCIA_CAMERA 4.0f   /* recuo da câmera em terceira pessoa, sem parede no caminho */
#define FOLGA_CAMERA     0.2f   /* meia largura da caixinha que impede a câmera de entrar em bloco */
#define PASSO_CAMERA     0.1f   /* de quanto em quanto o recuo é testado */

/* ------------------------------------------------------------------ */
/* Boneco (desenho do personagem em terceira pessoa)                  */
/* Medidas em blocos, no estilo do Minecraft: pernas, tronco e cabeça */
/* empilhados até ALTURA_JOGADOR, braços dos lados do tronco. Tudo    */
/* cabe num círculo de raio 0.3 em volta do eixo vertical, para o     */
/* boneco girado não sair da caixa de colisão (ver desenhaJogador).   */
/* ------------------------------------------------------------------ */

#define COMPRIMENTO_MEMBRO 0.7f /* braços e pernas */
#define PROFUNDIDADE_CORPO 0.2f /* espessura (z) de tronco e membros */
#define LARGURA_PERNA      0.15f
#define LARGURA_TRONCO     0.3f
#define LARGURA_BRACO      0.1f
#define LADO_CABECA        0.38f
#define BALANCO_MAXIMO     30.0f    /* graus de balanço de braços e pernas */
#define FASE_POR_BLOCO     3.9f     /* radianos de balanço por bloco andado */
#define VELOCIDADE_AMPLITUDE 6.0f   /* quão rápido o balanço começa e para */

#define FOV_MIN 20.0f
#define FOV_MAX 90.0f

/* ------------------------------------------------------------------ */
/* Semana 9: seleção, edição, física, itens, inimigos e dia e noite   */
/* ------------------------------------------------------------------ */

/* seleção e edição de blocos */
#define ALCANCE        5.0f     /* até onde a mira alcança, em blocos */
#define FOLGA_CONTORNO 0.003f   /* o contorno é maior que o bloco por isso,
                                   para as linhas não brigarem com as faces
                                   no buffer de profundidade (semana 4) */
#define CONSOME_ITENS  0        /* 1: colocar gasta um item do tipo (precisa
                                   tê-lo recolhido); 0: blocos ilimitados */

/* início do personagem (também usado ao reaparecer). A altura não é
   constante: depende do terreno gerado pela semente (posicaoInicial). */
#define INICIO_X 8.5f
#define INICIO_Z 10.5f

/* física: blocos e segundos */
#define GRAVIDADE        20.0f  /* aceleração para baixo, blocos/s^2 */
#define VELOCIDADE_PULO   7.0f  /* altura do pulo = v^2 / 2g = 1,22 bloco */
#define VELOCIDADE_QUEDA_MAXIMA 30.0f   /* limite da queda, blocos/s */
#define VIDA_JOGADOR     20
#define DANO_CONTATO      2     /* vida perdida a cada contato com um inimigo */
#define INVULNERAVEL_TEMPO 1.0f /* s sem perder vida depois de um contato */

/* ferramentas e quebra: quebrar leva tempo, segurando o botão (tempoDeQuebra) */
#define FATOR_PICARETA    5.0f  /* a picareta quebra pedra tantas vezes mais rápido */
#define DANO_PISTOLA      4     /* por tiro; a mão e a picareta tiram DANO_ATAQUE */
#define ALCANCE_PISTOLA   40.0f /* blocos; a mão alcança ALCANCE */
#define BALAS_PENTE       17
#define CADENCIA_PISTOLA  0.18f /* s no mínimo entre dois tiros */
#define TEMPO_RECARGA     1.3f  /* s para trocar o pente vazio */
#define TEMPO_CLARAO      0.05f /* s de clarão na boca do cano */
#define ANGULO_RECUO      16.0f /* graus que a arma sobe no tiro */
#define ANGULO_BRACO_FERRAMENTA 45.0f /* o braço do boneco erguido com a picareta */
#define ABERTURA_BRACO    32.0f /* e aberto para o lado: senão o tronco esconde a mão de quem olha de trás */
#define TEMPO_GOLPE       0.3f  /* s de um balanço do braço */
#define ANGULO_GOLPE      70.0f /* graus que o braço do boneco sobe no golpe */
#define INTERVALO_LASCA   0.25f /* s entre os sons e lascas de um bloco sendo quebrado */
#define PAUSA_QUEBRA      0.15f /* s entre um bloco quebrado e o começo do próximo */

/* queda: até QUEDA_LIVRE blocos não machuca; daí em diante, 1 de vida por bloco */
#define QUEDA_LIVRE       3.0f

/* objetivo (sistemas/objetivo): salvar os perfuminhos da fábrica do WePinky */
#define META_RESGATES     3
#define TEMPO_FESTA       4.0f  /* s de confete antes da tela de vitória */
#define INTERVALO_BUSSOLA 1.0f  /* s entre duas buscas da fábrica mais próxima */
#define RAIO_BUSSOLA      8     /* em regiões: até uns 500 blocos */

/* fábrica (mundo/fabrica): medidas em blocos; x e z a partir do canto dela */
#define LADO_REGIAO          64  /* no máximo uma fábrica por região; múltiplo de LADO_PEDACO */
#define MARGEM_FABRICA       4   /* da divisa da região: cabe a calçada e a folga das copas */
#define COMPRIMENTO_FABRICA  17
#define LARGURA_FABRICA      13
#define CALCADA_FABRICA      2
#define PISO_FABRICA         (NIVEL_AGUA + 1)
#define PE_DIREITO_FABRICA   5
#define NUM_LINHAS           3
#define X_ESTEIRA            3   /* a esteira vai daqui até o moedor */
#define X_MOEDOR             12
#define X_CANAL              14  /* o canal de perfume tem 2 de largura */

/* perfuminhos (entidades/perfuminhos) */
#define VELOCIDADE_ESTEIRA    0.8f  /* blocos/s: uns 12 s da máquina ao moedor */
#define ESPERA_ESTEIRA        1.5f  /* s entre um perfuminho e o próximo */
#define MAX_LIVRES            6
#define LARGURA_PERFUMINHO    0.4f
#define ALTURA_PERFUMINHO     0.65f
#define VELOCIDADE_PERFUMINHO 3.5f
#define DISTANCIA_SEGUE       2.5f  /* mais perto que isto do jogador, para e festeja */
#define DISTANCIA_VE_PERDA    24.0f /* só conta (e só se ouve) o perdido com o jogador por perto */
#define DISTANCIA_SOME_PERFUMINHO 30.0f

/* bolhas: s entre duas com a cabeça debaixo d'água */
#define INTERVALO_BOLHA   0.18f

/* itens soltos */
#define MAX_ITENS     128
#define LADO_ITEM     0.25f     /* o item é um cubo pequeno */
#define RAIO_COLETA   1.5f      /* distância para recolher, em blocos */
#define ATRASO_COLETA 0.5f      /* s antes de poder recolher o item solto */

/* inimigos */
#define MAX_INIMIGOS       5
#define LARGURA_INIMIGO    0.6f     /* a caixa é igual à do personagem */
#define ALTURA_INIMIGO     1.8f
#define VELOCIDADE_INIMIGO 2.5f     /* blocos por segundo */
#define PARADA_INIMIGO     0.55f    /* distância mínima até o jogador */
#define VIDA_INIMIGO       6
#define DANO_ATAQUE        2        /* vida tirada por golpe do jogador */
#define RECUO_HORIZONTAL   7.0f     /* velocidade do empurrão, blocos/s */
#define RECUO_VERTICAL     4.5f
#define INTERVALO_SPAWN    3.0f     /* s entre tentativas de surgir */
#define DISTANCIA_SPAWN    6.0f     /* surgem a pelo menos isto do jogador */
#define DESAPARECEM_DE_DIA 1        /* 1: somem ao amanhecer, sem deixar item */

/* os tipos de inimigo: cada um tem seu vetor e seu módulo; o número
   serve de índice nas tabelas do coordenador (inimigos.c) */
#define INIMIGO_ZUMBI      0
#define INIMIGO_EXPLOSIVO  1
#define INIMIGO_ARQUEIRO   2
#define INIMIGO_BATOM     3
#define NUM_TIPOS_INIMIGO  4
#define NUM_TIPOS_NOTURNOS 3        /* os três primeiros: só eles surgem à noite e somem de dia; o batom é do WePinky */
/* sorteio do tipo que surge, em 0..99: zumbi 50 %, explosivo 25 %, arqueiro 25 % */
#define SORTEIO_ATE_ZUMBI     50
#define SORTEIO_ATE_EXPLOSIVO 75

/* explosivo: persegue, acende o pavio perto do jogador e explode */
#define MAX_EXPLOSIVOS       3
#define LARGURA_EXPLOSIVO    0.7f
#define ALTURA_EXPLOSIVO     1.2f
#define VIDA_EXPLOSIVO       4
#define VELOCIDADE_EXPLOSIVO 2.0f   /* blocos por segundo */
#define DISTANCIA_PAVIO      2.0f   /* a esta distância o pavio acende */
#define DISTANCIA_APAGA      5.0f   /* além desta, o pavio se apaga aos poucos */
#define TEMPO_PAVIO          1.5f   /* s de pavio aceso até explodir */
#define INCHACO_EXPLOSIVO    0.15f  /* o barril incha até +15 % */

/* arqueiro: mantém distância, recua se o jogador chega perto e atira com linha de visada */
#define MAX_ARQUEIROS        3
#define VIDA_ARQUEIRO        4
#define ALCANCE_ARQUEIRO     12.0f  /* além disto ele se aproxima */
#define DISTANCIA_RECUO_ARQUEIRO 7.0f /* mais perto que isto ele recua */
#define RECARGA_ARCO         2.0f   /* s entre duas flechas */
#define OLHAR_ARQUEIRO       0.25f  /* s entre dois testes de linha de visada */

/* batom gigante: embosca no lago de perfume e no canal da fábrica, de dia e de noite; dá o bote perto da margem e desiste em terra */
#define MAX_BATONS              4
#define LARGURA_BATOM           0.9f
#define ALTURA_BATOM            0.5f
#define VIDA_BATOM              10
#define DANO_INVESTIDA             5
#define DISTANCIA_BOTE           6.0f   /* o bote começa a menos disto do jogador */
#define MARGEM_BOTE              2      /* e com o jogador na água ou a até isto (colunas) dela */
#define VELOCIDADE_BATOM_AGUA   6.0f   /* blocos por segundo */
#define VELOCIDADE_BATOM_TERRA  1.5f
#define VELOCIDADE_RETORNO       3.0f
#define TEMPO_EM_TERRA           2.0f   /* s fora da água, no máximo, antes de voltar */
#define DISTANCIA_TERRA_BATOM   3      /* mais longe que isto (colunas) da água, ele volta */
#define RECARGA_BOTE             3.0f   /* s sem bote depois de voltar à espreita */
#define INTERVALO_BATOM         4.0f   /* s entre tentativas de surgir um */
#define DISTANCIA_SOME_BATOM    30.0f  /* mais longe que isto do jogador, some sem item */
#define EMERSAO_BATOM           0.1f   /* quanto os olhos saem acima da caixa */
#define PULO_BATOM              8.5f   /* velocidade do pulo para sair da água (altura 1,8) */
#define SURGE_BATOM_MIN         12.0f  /* o batom surge entre estas duas distâncias do jogador */
#define SURGE_BATOM_MAX         24.0f
#define TENTATIVAS_BATOM        20     /* colunas sorteadas por tentativa de surgir */
#define INTERVALO_GUARDA         7.0f   /* s entre guardas no canal da fábrica */
#define GUARDAS_NO_CANAL         2      /* quantos ao mesmo tempo */
#define DISTANCIA_GUARDA         1.5f   /* não surge mais perto que isto do jogador */
#define AVISO_GUARDA             1.5f   /* s de bolhas antes do primeiro bote do guarda */
#define BOLHAS_BATOM_MIN        3.0f   /* s entre as bolhas da espreita: 3 a 6 */
#define BOLHAS_BATOM_VARIACAO   3.0f

/* a explosão: abre uma esfera no terreno e fere em um raio maior */
#define RAIO_EXPLOSAO        3.0f   /* blocos removidos */
#define RAIO_DANO_EXPLOSAO   5.0f   /* quem está até aqui leva dano */
#define DANO_EXPLOSAO        10     /* dano no centro; cai linear até 0 no raio */
#define MAX_FRAGMENTOS_EXPLOSAO 40  /* emissões de fragmentos por explosão */
#define FUMACA_EXPLOSAO      60

/* flechas do arqueiro */
#define MAX_FLECHAS          32
#define VELOCIDADE_FLECHA    18.0f  /* blocos por segundo na saída do arco */
#define GRAVIDADE_FLECHA     10.0f  /* a flecha cai menos que o corpo (GRAVIDADE) */
#define DESVIO_FLECHA        3.0f   /* graus de erro de pontaria, em yaw e pitch */
#define DANO_FLECHA          3
#define TEMPO_CRAVADA        3.0f   /* s que a flecha fica espetada no bloco */
#define TEMPO_VOO_FLECHA     5.0f   /* s de voo antes de sumir */
#define EMPURRAO_FLECHA      2.0f   /* blocos/s dados ao jogador atingido */

#endif /* JOGO_H */
