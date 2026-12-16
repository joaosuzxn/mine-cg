#include "jogo.h"
#include "render/iluminacao.h"
#include "render/render.h"

/* ================================================================== */
/* ILUMINAÇÃO FIXA E DEMONSTRAÇÃO (BLOCOS 3 E 4)                      */
/*                                                                    */
/* Tudo aqui usa a API clássica do OpenGL 1.0: luzes, materiais,      */
/* normais e glShadeModel. A posição da luz do mundo é enviada depois */
/* de gluLookAt, portanto fica fixa no cenário, não na câmera.        */
/* ================================================================== */

/* Estado da demonstração (declarado em iluminacao.h): começa no mundo,  */
/* com as três componentes de luz, sol ou lua direcional e Gouraud.      */
Demonstracao demo = {
    .ativa = 0,
    .componentesLuz = 3,
    .luzPontual = 0,
    .sombreamento = GL_SMOOTH,
    .angulo = 0.0f
};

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
              demo.componentesLuz >= 2 ? difusa : desligada);
    glLightfv(GL_LIGHT0, GL_SPECULAR,
              demo.componentesLuz >= 3 ? especular : desligada);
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
    glShadeModel(demo.sombreamento);
    atualizaComponentesLuz();
}

/* Chamada depois de posicionaCamera()/gluLookAt: a luz pertence ao mundo. */
void defineLuzDoCenario(void)
{
    /* a lâmpada fica acima do relevo mais alto (semana 12) */
    const GLfloat posicao[] = { 8.0f, ALTURA_MUNDO - 6.0f, 8.0f,
                                demo.luzPontual ? 1.0f : 0.0f };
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
    } else if (tipo == COR_METAL || tipo == COR_FERROLHO) {
        especular[0] = especular[1] = especular[2] = 0.60f;
        brilho = 40.0f;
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

/* A luz da tocha entra como EMISSÃO do material: emissão + ambiente + difusa do
   céu, tudo modulado pela textura. Só vale nas listas do terreno e para o que é
   texturizado; nuvem e o resto seguem com a cor em ambiente e difusa.
   A ordem importa, porque glColorMaterial copia a cor corrente para o que
   passa a ser seguido: primeiro a cor preta (a emissão nasce zerada), depois a
   troca, e só então o ambiente e a difusa em branco, que é o que a cor branca
   do vértice dava até aqui. Nunca entre glBegin e glEnd. */
void ligaLuzDasTochas(void)
{
    const GLfloat branco[] = { 1.0f, 1.0f, 1.0f, 1.0f };

    glColor3f(0.0f, 0.0f, 0.0f);
    glColorMaterial(GL_FRONT_AND_BACK, GL_EMISSION);
    glMaterialfv(GL_FRONT_AND_BACK, GL_AMBIENT, branco);
    glMaterialfv(GL_FRONT_AND_BACK, GL_DIFFUSE, branco);
}

/* Desfaz: a cor branca volta a ser ambiente e difusa, e a emissão é zerada
   à mão (o glColorMaterial não a devolve sozinho) */
void desligaLuzDasTochas(void)
{
    const GLfloat semEmissao[] = { 0.0f, 0.0f, 0.0f, 1.0f };

    glColor3f(1.0f, 1.0f, 1.0f);
    glColorMaterial(GL_FRONT_AND_BACK, GL_AMBIENT_AND_DIFFUSE);
    glMaterialfv(GL_FRONT_AND_BACK, GL_EMISSION, semEmissao);
}

/* Coluna de 12 lados. Em GL_SMOOTH, a normal varia em cada vértice;
   em GL_FLAT, cada quadrilátero recebe uma normal constante. */
static void desenhaColunaDemonstracao(float raio, float altura, int lados)
{
    int i;
    if (demo.sombreamento == GL_SMOOTH) {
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
    glShadeModel(demo.sombreamento);

    glMaterialfv(GL_FRONT_AND_BACK, GL_EMISSION, render.emissaoDemo ? emissaoAmarela : semEmissao);
    /* Cubo: normais constantes por face; FLAT e SMOOTH ficam iguais. */
    glPushMatrix();
    glTranslatef(-1.45f, 0.0f, 0.0f);
    glTranslatef(0.0f, 0.5f, 0.0f);
    glRotatef(demo.angulo, 0.6f, 1.0f, 0.3f);
    glTranslatef(0.0f, -0.5f, 0.0f);
    glColor3f(0.85f, 0.38f, 0.20f);
    glutSolidCube(1.0);
    glPopMatrix();
    glMaterialfv(GL_FRONT_AND_BACK, GL_EMISSION, semEmissao);

    /* Coluna: normais por vértice em Gouraud, por face em FLAT. */
    glPushMatrix();
    glTranslatef(1.35f, 0.0f, 0.0f);
    glTranslatef(0.0f, 1.25f, 0.0f);
    glRotatef(demo.angulo, 0.0f, 1.0f, 0.0f);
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
