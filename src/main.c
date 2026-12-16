#include "jogo.h"
#include "mundo/geracao.h"
#include "mundo/mundo.h"
#include "mundo/luz.h"
#include "render/texturas.h"
#include "entidades/jogador.h"
#include "entidades/ferramentas.h"
#include "render/iluminacao.h"
#include "render/camera.h"
#include "render/ceu.h"
#include "render/render.h"
#include "mundo/mira.h"
#include "entidades/itens.h"
#include "entidades/inimigos.h"
#include "entidades/perfuminhos.h"
#include "sistemas/audio.h"
#include "sistemas/particulas.h"
#include "interface/interface.h"
#include "sistemas/entrada.h"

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

/* A contagem de FPS (semana 1) vive em ui.inicioContagem (início, em ms),
   ui.quadros (desenhados desde o início) e ui.fps (último segundo). */

void desenha(void)
{
    glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
    glMatrixMode(GL_MODELVIEW);
    glLoadIdentity();

    if (demo.ativa) {
        /* A demonstração usa uma câmera própria, sem alterar a câmera do jogo. */
        glMatrixMode(GL_PROJECTION);
        glPushMatrix();
        glLoadIdentity();
        gluPerspective(50.0, (double)janela.largura / (double)janela.altura,
                       0.1, 100.0);
        glMatrixMode(GL_MODELVIEW);
        glLoadIdentity();
        gluLookAt(0.0, 2.8, 8.0, 0.0, 1.2, 0.0, 0.0, 1.0, 0.0);
        {
            const GLfloat posicaoDemo[] = { -3.0f, 6.0f, 5.0f,
                                             demo.luzPontual ? 1.0f : 0.0f };
            const GLfloat difusaDemo[] = { 0.90f, 0.90f, 0.90f, 1.0f };
            glLightfv(GL_LIGHT0, GL_POSITION, posicaoDemo);
            if (demo.componentesLuz >= 2)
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
        atualizaLuz();                      /* luz por bloco em dia antes de gravar qualquer lista */
        desenhaDomo();                      /* primeiro, sem profundidade */

        /* opacos antes dos semitransparentes: a mistura precisa do que
           está atrás já no buffer, e isso inclui o personagem */
        desenhaOpacos();
        desenhaItens();
        desenhaInimigos();
        desenhaPerfuminhos();
        if (camera.modo == TERCEIRA_PESSOA)
            desenhaJogador();
        s11_draw_opacas();                  /* fragmentos, antes da transparência */
        desenhaAgua();                      /* superfície da água (listas) */
        desenhaTransparentes();             /* vidro, partículas e fogueira */
        desenhaRachaduras();                /* no bloco que está sendo quebrado */
        desenhaContorno();                  /* depois da cena, por cima */
        if (camera.modo == PRIMEIRA_PESSOA)
            desenhaMaoPrimeiraPessoa();     /* por último: limpa a profundidade */
    }

    /* interface 2D (semana 10): mira, barra e menus, por cima de tudo */
    iniciaInterface();
    desenhaInterface();
    terminaInterface();

    glutSwapBuffers();

    /* conta os quadros e, a cada 1000 ms, guarda o total para o título */
    ui.quadros++;
    int agora = glutGet(GLUT_ELAPSED_TIME);
    if (agora - ui.inicioContagem >= 1000) {
        ui.fps = ui.quadros;
        ui.fpsExibido = ui.quadros;               /* para o texto da interface */
        ui.quadros = 0;
        ui.inicioContagem = agora;
        ui.tituloSujo = 1;
    }
    if (ui.tituloSujo) {
        atualizaTitulo(ui.fps);
        ui.tituloSujo = 0;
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
    if (argc > 1) mundo.semente = (unsigned int)strtoul(argv[1], NULL, 10);
    printf("Semente: %u\n", mundo.semente);

    glutInitDisplayMode(GLUT_DOUBLE | GLUT_RGB | GLUT_DEPTH);
    glutInitWindowSize(janela.largura, janela.altura);
    glutCreateWindow("Minecraft");

#ifdef _WIN32
    /* Maximiza a janela mantendo a moldura e a barra de título, e usa
       o ícone embutido no executável nos dois tamanhos da janela. */
    {
        HWND janelaWin = GetForegroundWindow();
        HINSTANCE modulo = GetModuleHandle(NULL);
        HICON iconeGrande = (HICON)LoadImage(
            modulo, MAKEINTRESOURCE(IDI_MINECRAFT), IMAGE_ICON,
            32, 32, LR_DEFAULTSIZE);
        HICON iconePequeno = (HICON)LoadImage(
            modulo, MAKEINTRESOURCE(IDI_MINECRAFT), IMAGE_ICON,
            16, 16, LR_DEFAULTSIZE);

        if (janelaWin != NULL) {
            if (iconeGrande != NULL)
                SendMessage(janelaWin, WM_SETICON, ICON_BIG, (LPARAM)iconeGrande);
            if (iconePequeno != NULL)
                SendMessage(janelaWin, WM_SETICON, ICON_SMALL, (LPARAM)iconePequeno);
            ShowWindow(janelaWin, SW_MAXIMIZE);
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
    ceu.texSol = carregaAstro("sol.ppm");
    ceu.texLua = carregaAstro("lua.ppm");
    inicializaTexturas();                   /* texturas procedurais em memória */
    inicializaIluminacao();                 /* pipeline fixo do OpenGL 1.0 */
    inicializaShaders();                    /* água, fogo e vento nas folhas em GLSL */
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

    entrada.ultimoTempo = glutGet(GLUT_ELAPSED_TIME);
    ui.inicioContagem = entrada.ultimoTempo;

    s11_init();                             /* áudio e partículas (semana 11) */
    atexit(s11_shutdown);                   /* fecha o áudio ao sair com Q */
    glutMainLoop();                         /* laço principal: só sai com Q no menu */
    return 0;
}