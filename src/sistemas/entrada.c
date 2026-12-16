#include "jogo.h"
#include "mundo/geracao.h"
#include "render/texturas.h"
#include "entidades/jogador.h"
#include "entidades/ferramentas.h"
#include "render/iluminacao.h"
#include "render/camera.h"
#include "render/ceu.h"
#include "render/render.h"
#include "render/bloco.h"
#include "mundo/mira.h"
#include "mundo/tocha.h"
#include "entidades/itens.h"
#include "entidades/inimigos.h"
#include "sistemas/audio.h"
#include "sistemas/objetivo.h"
#include "interface/interface.h"
#include "sistemas/entrada.h"
#include "entidades/perfuminhos.h"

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
    int y = (int)floorf(jogador.corpo.y - .09f), x = (int)floorf(jogador.corpo.x), z = (int)floorf(jogador.corpo.z);
    int t = blocoNoMundo(x, y, z), a, b;
    float meia = LARGURA_JOGADOR * .5f;

    if (t != VAZIO && t != AGUA && !ehPlanta(t) && !ehTocha(t)) return t;
    for (a = (int)floorf(jogador.corpo.x - meia); a <= (int)floorf(jogador.corpo.x + meia - .001f); a++)
        for (b = (int)floorf(jogador.corpo.z - meia); b <= (int)floorf(jogador.corpo.z + meia - .001f); b++) {
            t = blocoNoMundo(a, y, b);
            if (t != VAZIO && t != AGUA && !ehPlanta(t) && !ehTocha(t)) return t;
        }
    /* a cerca tem 1,5 de altura: os pés podem estar sobre ela, meia célula
       acima do topo da célula de baixo */
    if (y > 0 && blocoNoMundo(x, y - 1, z) == CERCA) return CERCA;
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
/* construído aqui: entrada.teclas[] fica em 1 do pressionar ao     */
/* soltar e é lido a cada quadro em atualiza(). Por isso a repetição  */
/* automática do sistema está desligada (glutIgnoreKeyRepeat em main).*/
/*                                                                    */
/* As ações discretas (menu, cursor, projeção, câmera, zoom)          */
/* continuam por evento, uma vez por toque. tolower nos dois lados    */
/* evita tecla presa quando o Shift muda entre pressionar e soltar.   */
/* As setas usam o mesmo esquema em entrada.especiais[].             */
/* ------------------------------------------------------------------ */

/* Estado do teclado e do relógio da atualização (declarado em entrada.h) */
Entrada entrada = {0};

void teclado(unsigned char tecla, int x, int y)
{
    (void)x; (void)y;                       /* posição do mouse: não usada */

    entrada.teclas[tolower(tecla)] = 1;             /* estado: para as ações contínuas */

    if (ui.estado == ESTADO_MENU_PRINCIPAL) {
        if (tecla == 27 || tolower(tecla) == 'q') exit(0);
        if (tecla == 9) {
            ui.botaoSelecionado = (ui.botaoSelecionado + 1) % 2;
        } else if (tecla == 13 || tecla == ' ') {
            if (ui.botaoSelecionado == 0) fechaMenu();
            else exit(0);
        }
        glutPostRedisplay();
        return;
    }

    if (ui.estado == ESTADO_PAUSADO) {
        if (tecla == 27) fechaMenu();
        else if (tolower(tecla) == 'q') exit(0);
        else if (tecla == 9) ui.botaoSelecionado = (ui.botaoSelecionado + 1) % 3;
        else if (tecla == 13 || tecla == ' ') {
            if (ui.botaoSelecionado == 0) fechaMenu();
            else if (ui.botaoSelecionado == 1) ui.estado = ESTADO_INSTRUCOES;
            else exit(0);
        }
        glutPostRedisplay();
        return;
    }

    /* morte e vitória: Enter aciona, e o espaço não, porque quem morre pulando
       renasceria sem ver a tela */
    if (ui.estado == ESTADO_MORTO || ui.estado == ESTADO_VITORIA) {
        if (tolower(tecla) == 'q') exit(0);
        else if (tecla == 9) ui.botaoSelecionado = (ui.botaoSelecionado + 1) % numeroBotoesTela();
        else if (tecla == 13) acionaBotaoTela(ui.botaoSelecionado);
        glutPostRedisplay();
        return;
    }

    if (ui.estado == ESTADO_INSTRUCOES) {
        if (tecla == 27 || tecla == 13 || tecla == ' ') {
            ui.estado = ESTADO_PAUSADO;
            ui.botaoSelecionado = 0;
        } else if (tolower(tecla) == 'q') {
            exit(0);
        }
        glutPostRedisplay();
        return;
    }

    if (ui.estado == ESTADO_CATALOGO) {
        /* o catálogo congela o mundo como a pausa: atualiza() não simula
           fora de ESTADO_JOGANDO, e as teclas soltas continuam sendo
           lidas por tecladoSolto, então nada fica "preso" ao fechar */
        if (tecla == 27 || tolower(tecla) == 'c') fechaMenu();
        else if (tecla >= '1' && tecla <= '9') {
            jogador.itemSelecionado = tecla - '1';
            ui.tituloSujo = 1;
        }
        glutPostRedisplay();
        return;
    }

    switch (tolower(tecla)) {               /* evento: para as ações discretas */
        case 27:  abreMenu(); break;        /* ESC: menu de pausa */
        case 'c': abreCatalogo(); break;    /* semana 10: catálogo de blocos */
        case '1': case '2': case '3': case '4': case '5':
        case '6': case '7': case '8': case '9':
            if (demo.ativa && tecla <= '3') {  /* na demonstração: luz */
                demo.componentesLuz = tecla - '0';
                atualizaComponentesLuz();
                break;
            }
            jogador.itemSelecionado = tecla - '1';  /* espaço da barra = bloco colocado */
            ui.tituloSujo = 1;
            break;
        case 9:   alternaCaptura(); break;  /* 9 é o código da tecla Tab */
        case 'p':
            camera.ortografica = !camera.ortografica;
            aplicaProjecao();
            break;
        case 'i':
            demo.ativa = !demo.ativa;
            break;
        case 'o':
            demo.luzPontual = !demo.luzPontual;
            break;
        case 'e':
            render.emissaoDemo = !render.emissaoDemo;
            break;
        case 'f':
            demo.sombreamento = GL_FLAT;
            glShadeModel(demo.sombreamento);
            break;
        case 'g':
            demo.sombreamento = GL_SMOOTH;
            glShadeModel(demo.sombreamento);
            break;
        case 'v':
            camera.modo = (camera.modo == PRIMEIRA_PESSOA) ? TERCEIRA_PESSOA
                                                         : PRIMEIRA_PESSOA;
            break;
        case '+': case '=': mudaZoom(+1); break;    /* '=' é o + sem Shift */
        case '-': case '_': mudaZoom(-1); break;
        case 't':                           /* ciclo de dia e noite rápido */
            ceu.duracaoCiclo = (ceu.duracaoCiclo > 60.0f) ? 20.0f : 180.0f;
            break;
        case 'n':                           /* pula para a noite ou para o dia */
            ceu.anguloSol = ehNoite() ? 18.0f : 216.0f;
            break;
        case 'x':                           /* atlas / texturas procedurais */
            render.usaTexturasProcedurais = !render.usaTexturasProcedurais;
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
    entrada.teclas[tolower(tecla)] = 0;
}

void especial(int tecla, int x, int y)
{
    (void)x; (void)y;

    if (tecla >= 0 && tecla < 256) entrada.especiais[tecla] = 1;

    if (tecla == GLUT_KEY_F5 && ui.estado == ESTADO_JOGANDO)
        camera.modo = (camera.modo == PRIMEIRA_PESSOA) ? TERCEIRA_PESSOA
                                                     : PRIMEIRA_PESSOA;
}

void especialSolto(int tecla, int x, int y)
{
    (void)x; (void)y;
    if (tecla >= 0 && tecla < 256) entrada.especiais[tecla] = 0;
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

void movimentoMouse(int x, int y)
{
    int cx = janela.largura / 2, cy = janela.altura / 2;
    int dx = x - cx, dy = y - cy;

    if (ui.estado != ESTADO_JOGANDO) {
        movimentoInterface(x, y);
        return;
    }

    if (!janela.cursorCapturado) return;

    if (janela.recentrar) {                        /* cursor fora do centro: só */
        janela.recentrar = 0;                      /* reposiciona, sem girar    */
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

    camera.yaw   += dx * SENSIBILIDADE;
    camera.pitch -= dy * SENSIBILIDADE;            /* y de tela cresce para baixo */

    if (camera.pitch >  LIMITE_PITCH) camera.pitch =  LIMITE_PITCH;
    if (camera.pitch < -LIMITE_PITCH) camera.pitch = -LIMITE_PITCH;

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
    janela.cursorCapturado = 1;
    janela.recentrar = 1;
    glutSetCursor(GLUT_CURSOR_NONE);
#ifdef __APPLE__
    CGAssociateMouseAndMouseCursorPosition(false);  /* cursor parado */
#endif
}

void liberaCursor(void)
{
    janela.cursorCapturado = 0;
    glutSetCursor(GLUT_CURSOR_INHERIT);
#ifdef __APPLE__
    CGAssociateMouseAndMouseCursorPosition(true);   /* cursor volta a andar */
#endif
}

void alternaCaptura(void)
{
    if (janela.cursorCapturado) liberaCursor();
    else                 capturaCursor();
}

/* Clique, por evento: é uma ação discreta, uma vez por toque (semana 5).
   Com o cursor liberado, o clique só captura de novo; com ele capturado,
   quebra, ataca ou coloca (ver cliqueEdicao). */
void cliqueMouse(int botao, int estado, int x, int y)
{
    if (botao == GLUT_LEFT_BUTTON && estado == GLUT_UP) mira.quebrando = 0;   /* em qualquer tela */
    if (estado != GLUT_DOWN) return;

    if (ui.estado == ESTADO_MENU_PRINCIPAL ||
        ui.estado == ESTADO_PAUSADO ||
        ui.estado == ESTADO_MORTO ||
        ui.estado == ESTADO_VITORIA ||
        ui.estado == ESTADO_INSTRUCOES) {
        if (botao == GLUT_LEFT_BUTTON) {
            int i;

            for (i = 0; i < numeroBotoesTela(); i++) {
                if (pontoNoBotao(x, y, i)) {
                    ui.botaoSelecionado = i;
                    acionaBotaoTela(i);
                    return;
                }
            }
        }
        return;
    }

    if (ui.estado == ESTADO_CATALOGO) {
        if (botao == GLUT_LEFT_BUTTON) cliqueCatalogo(x, y);
        glutPostRedisplay();
        return;
    }

    /* jogando: com o cursor liberado, o clique só captura de novo; com
       ele capturado, quebra, ataca ou coloca (ver cliqueEdicao) */
    if (!janela.cursorCapturado) capturaCursor();
    else                  cliqueEdicao(botao);
}

/* O cursor entrou na janela (por exemplo, depois de trocar de janela
   com Alt+Tab): ele chega pela borda, então o próximo movimento só o
   leva ao centro, sem girar o olhar */
void entradaJanela(int estado)
{
    if (estado == GLUT_ENTERED) janela.recentrar = 1;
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
    camera.campoDeVisao -= direcao * 5.0f;         /* fov menor = mais perto */
    if (camera.campoDeVisao < FOV_MIN) camera.campoDeVisao = FOV_MIN;
    if (camera.campoDeVisao > FOV_MAX) camera.campoDeVisao = FOV_MAX;

    aplicaProjecao();
}

void rodaMouse(int roda, int direcao, int x, int y)
{
    (void)roda; (void)x; (void)y;
    if (ui.estado == ESTADO_JOGANDO || ui.estado == ESTADO_CATALOGO)
        jogador.itemSelecionado = (jogador.itemSelecionado + (direcao > 0 ? 1 : NUM_ITENS - 1)) % NUM_ITENS;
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

static void atualizaJogo(void)
{
    int agora = glutGet(GLUT_ELAPSED_TIME);
#if DEMO_UI_PAUSE_CLOCK
    /* No modo didático, o relógio fica congelado enquanto o jogo está
       pausado. Ao retornar, dt inclui toda a duração da pausa. */
    if (ui.estado != ESTADO_JOGANDO) {
        glutPostRedisplay();
        return;
    }

    float dt = (agora - entrada.ultimoTempo) / 1000.0f;
    entrada.ultimoTempo = agora;
#else
    float dt = (agora - entrada.ultimoTempo) / 1000.0f;
    entrada.ultimoTempo = agora;
    if (dt > DT_MAXIMO) dt = DT_MAXIMO;

    if (ui.estado != ESTADO_JOGANDO) {
        glutPostRedisplay();
        return;
    }
#endif

    if (demo.ativa) {
        demo.angulo += 35.0f * dt;
        if (demo.angulo >= 360.0f) demo.angulo -= 360.0f;
        glutPostRedisplay();
        return;
    }

    if (dt <= 0.0f) return;                 /* sem tempo, nada a simular */
    entrada.dtDoQuadro = dt;
    /* o ar do WePinky chega aos poucos: o alvo é o fator da coluna do jogador */
    ceu.wepinky = aproximaWepinky(ceu.wepinky,
                                  fatorWepinky((int)floorf(jogador.corpo.x), (int)floorf(jogador.corpo.z)), dt);
    s11_wepinky(ceu.wepinky);               /* a caixinha de música acompanha o ar do WePinky */
    ceu.anguloSol += (360.0f / ceu.duracaoCiclo) * dt;
    if (ceu.anguloSol >= 360.0f) ceu.anguloSol -= 360.0f;

    float passo = VELOCIDADE * dt;
    float giro  = VELOCIDADE_GIRO * dt;
    if (entrada.teclas['r']) passo *= FATOR_CORRIDA;    /* correr */
    if (corpoNaAgua(&jogador.corpo)) passo *= FATOR_AGUA;   /* a água segura: só o andar, o pulo não muda */

    if (entrada.especiais[GLUT_KEY_LEFT])  camera.yaw -= giro;
    if (entrada.especiais[GLUT_KEY_RIGHT]) camera.yaw += giro;

    float rad = camera.yaw * PI / 180.0f;
    float frenteX  =  sinf(rad), frenteZ  = -cosf(rad);
    float direitaX =  cosf(rad), direitaZ =  sinf(rad);

    /* direção desejada no chão: cada tecla vale 1 (pressionada) ou 0 */
    float frente = (float)(entrada.teclas['w'] - entrada.teclas['s']);
    float lado   = (float)(entrada.teclas['d'] - entrada.teclas['a']);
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
    if (entrada.teclas[' '] && jogador.corpo.noChao) {
        jogador.corpo.vy = VELOCIDADE_PULO;
        s11_jump(jogador.corpo.x, jogador.corpo.y, jogador.corpo.z);
    }
    jogador.corpo.vy -= GRAVIDADE * dt;
    if (jogador.corpo.vy < -VELOCIDADE_QUEDA_MAXIMA)
        jogador.corpo.vy = -VELOCIDADE_QUEDA_MAXIMA;

    float antesX = jogador.corpo.x, antesZ = jogador.corpo.z;
    /* o impacto é lido ANTES de moveJogador zerar a velocidade vertical */
    int estavaNoChao = jogador.corpo.noChao;
    float velocidadeImpacto = jogador.corpo.vy;
    /* o empurrão (de explosão ou flecha) soma ao passo e decai como o dos inimigos */
    moveJogador(mx * passo + jogador.kx * dt, jogador.corpo.vy * dt, mz * passo + jogador.kz * dt);
    jogador.kx -= jogador.kx * fminf(1.0f, 8.0f * dt);
    jogador.kz -= jogador.kz * fminf(1.0f, 8.0f * dt);
    if (!estavaNoChao && jogador.corpo.noChao && velocidadeImpacto < -2.0f) {
        int solo = materialDeApoio();       /* poeira e passo ao aterrissar */
        if (solo != AGUA && solo != VAZIO) s11_land(jogador.corpo.x, jogador.corpo.y, jogador.corpo.z, solo);
    }
    atualizaPedacos();      /* semana 12: gera e descarta pedaços em volta */
    if (atualizaQueda(estavaNoChao)) {      /* a queda matou: a tela de morte abriu */
        glutPostRedisplay();
        return;
    }

    /* animação: quanto o personagem realmente andou no chão (a colisão
       pode ter recusado parte do movimento) */
    float andou = sqrtf((jogador.corpo.x - antesX) * (jogador.corpo.x - antesX) +
                        (jogador.corpo.z - antesZ) * (jogador.corpo.z - antesZ));
    jogador.faseCaminhada += andou * FASE_POR_BLOCO;
    if (andou > 0.0f) jogador.amplitudeCaminhada += VELOCIDADE_AMPLITUDE * dt;
    else              jogador.amplitudeCaminhada -= VELOCIDADE_AMPLITUDE * dt;
    if (jogador.amplitudeCaminhada > 1.0f) jogador.amplitudeCaminhada = 1.0f;
    if (jogador.amplitudeCaminhada < 0.0f) jogador.amplitudeCaminhada = 0.0f;

    /* o resto do mundo, depois do movimento do personagem; a mira vem por
       último, com a câmera, os inimigos e os blocos já atualizados */
    atualizaInimigos(dt);
    if (ui.estado == ESTADO_JOGANDO) atualizaPerfuminhos(dt);
    atualizaItens(dt);
    atualizaMira();
    avancaGolpe(dt);
    avancaPistola(dt);
    if (ui.estado == ESTADO_JOGANDO) {      /* um inimigo pode ter matado agora há pouco */
        atualizaQuebra(dt);
        atualizaObjetivo(dt);
    }

    glutPostRedisplay();
}

/* A atualização de cada quadro (glutIdleFunc): o jogo e, depois, o
   áudio e as partículas da semana 11. Fora do jogo (menus, pausa,
   demonstração de iluminação), os sons contínuos ficam em silêncio. */
void atualiza(void)
{
    float dx, dy, dz, cx, cy, cz, ax, ay, az;
    int tipo, naAgua;

    entrada.dtDoQuadro = 0.0f;
    atualizaJogo();
    if (ui.estado != ESTADO_JOGANDO || demo.ativa) {
        s11_audio_pause();
        return;
    }

    direcaoDoOlhar(&dx, &dy, &dz);
    tipo = materialDeApoio();
    naAgua = blocoNoMundo((int)floorf(jogador.corpo.x), (int)floorf(jogador.corpo.y + .1f),
                          (int)floorf(jogador.corpo.z)) == AGUA ||
             blocoNoMundo((int)floorf(jogador.corpo.x), (int)floorf(jogador.corpo.y - .15f),
                          (int)floorf(jogador.corpo.z)) == AGUA;

    /* o ouvinte fica na câmera de verdade, também em terceira pessoa;
       ela olha na direção do olhar nos dois modos (ver posicaoDoOlho) */
    posicaoDoOlho(&cx, &cy, &cz);
    fonteDeAgua(cx, cy, cz, &ax, &ay, &az);
    s11_update(entrada.dtDoQuadro, jogador.corpo.x, jogador.corpo.y, jogador.corpo.z, cx, cy, cz, dx, dy, dz,
               naAgua ? AGUA : tipo, jogador.corpo.noChao,
               1.0f - suave((sinf(ceu.anguloSol * PI / 180.0f) + .15f) / .35f), GRAVIDADE,
               10.5f, (float)alturaDoTerreno(10, 10) + 1.0f, 10.5f,
               ax, ay, az);
}

