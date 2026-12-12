#include "jogo.h"
#include "render/camera.h"
#include "entidades/jogador.h"

/* ================================================================== */
/* CÂMERA                                                             */
/*                                                                    */
/* Tudo o que decide COMO a cena é vista: a lente (projeção), a       */
/* direção do olhar a partir de yaw e pitch, a posição da câmera em   */
/* primeira e terceira pessoa. O personagem, que só aparece em        */
/* terceira pessoa, é desenhado em jogador.c.                         */
/* ================================================================== */


/* ------------------------------------------------------------------ */
/* Orientação e modo de câmera                                        */
/* yaw é o giro em torno do eixo vertical (0 olha para -z) e pitch a  */
/* inclinação (0 olha na horizontal, positivo para cima). O teclado   */
/* e o mouse os alteram; posicionaCamera() os usa a cada quadro.      */
/* ------------------------------------------------------------------ */

Camera camera = {
    .yaw = 0.0f,
    .pitch = 0.0f,
    .modo = TERCEIRA_PESSOA,        /* começa vendo o personagem */
    .ortografica = 0,               /* 0 perspectiva, 1 ortográfica (tecla P) */
    .campoDeVisao = 60.0f           /* graus; alterado pela roda do mouse */
};

/* ------------------------------------------------------------------ */
/* Janela e projeção                                                  */
/* ------------------------------------------------------------------ */

Janela janela = {
    .largura = 1024,                /* atualizados em redimensiona() */
    .altura = 768,
    .cursorCapturado = 0,           /* 1 enquanto o mouse controla o olhar */
    .recentrar = 0                  /* 1: o próximo evento só leva o cursor ao centro */
};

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
    double aspecto = (double)janela.largura / janela.altura;

    glMatrixMode(GL_PROJECTION);            /* as próximas operações mexem na lente */
    glLoadIdentity();

    if (camera.ortografica)
        glOrtho(-10.0 * aspecto, 10.0 * aspecto, -10.0, 10.0, 0.1, 200.0);
    else
        gluPerspective(camera.campoDeVisao, aspecto, 0.1, 200.0);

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

    janela.largura = largura;
    janela.altura  = altura;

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
    float ry = camera.yaw   * PI / 180.0f;
    float rp = camera.pitch * PI / 180.0f;

    *dx =  sinf(ry) * cosf(rp);
    *dy =  sinf(rp);
    *dz = -cosf(ry) * cosf(rp);
}

/* ------------------------------------------------------------------ */
/* Onde está o olho da câmera: na altura dos olhos em                */
/* primeira pessoa; atrás e acima do personagem em terceira. Usada    */
/* pelo gluLookAt e para ordenar os semitransparentes do mais         */
/* distante ao mais próximo.                                          */
/* ------------------------------------------------------------------ */

void posicaoDoOlho(float *x, float *y, float *z)
{
    *x = jogador.corpo.x;                      /* olhos do personagem */
    *y = jogador.corpo.y + ALTURA_OLHOS;
    *z = jogador.corpo.z;

    if (camera.modo == TERCEIRA_PESSOA) {
        float ry = camera.yaw * PI / 180.0f;
        float frenteX = sinf(ry), frenteZ = -cosf(ry);  /* só o plano do chão */

        *x -= frenteX * DISTANCIA_CAMERA;               /* atrás */
        *y += ELEVACAO_CAMERA;                          /* acima, altura fixa */
        *z -= frenteZ * DISTANCIA_CAMERA;
    }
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
    float cabecaX = jogador.corpo.x;
    float cabecaY = jogador.corpo.y + ALTURA_OLHOS;
    float cabecaZ = jogador.corpo.z;

    direcaoDoOlhar(&dx, &dy, &dz);
    posicaoDoOlho(&olhoX, &olhoY, &olhoZ);

    if (camera.modo == PRIMEIRA_PESSOA) {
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
