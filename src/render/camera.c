#include "jogo.h"
#include "render/camera.h"
#include "entidades/jogador.h"
#include "mundo/corpo.h"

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
/* Recuo da câmera em terceira pessoa: quanto ela pode se afastar da  */
/* cabeça, para trás do olhar, sem entrar num bloco. Anda do centro   */
/* da cabeça para fora, de PASSO_CAMERA em PASSO_CAMERA, levando uma  */
/* caixinha de lado 2 x FOLGA_CAMERA; o primeiro ponto em que ela     */
/* encosta num bloco sólido encerra o recuo. A folga é maior que o    */
/* plano próximo (0.1), para a parede nunca ser cortada por ele. A    */
/* cabeça cabe dentro da caixa do personagem, que está sempre livre,  */
/* então o recuo nunca é negativo.                                    */
/* ------------------------------------------------------------------ */

static float recuoDaCamera(float cx, float cy, float cz, float dx, float dy, float dz)
{
    float t, livre = 0.0f;

    for (t = PASSO_CAMERA; t <= DISTANCIA_CAMERA + 0.0001f; t += PASSO_CAMERA) {
        float x = cx - dx * t, y = cy - dy * t, z = cz - dz * t;

        if (!caixaLivre(x, y - FOLGA_CAMERA, z, 2.0f * FOLGA_CAMERA, 2.0f * FOLGA_CAMERA))
            break;                          /* a caixinha encostou num bloco */
        livre = t;
    }
    return livre;
}

/* ------------------------------------------------------------------ */
/* Onde está o olho da câmera. Primeira pessoa: nos olhos do          */
/* personagem. Terceira pessoa: numa esfera em volta da cabeça, do    */
/* lado oposto ao olhar (coordenadas esféricas de novo, com o mesmo   */
/* yaw e pitch): olho = cabeça - direção x recuo. Assim o mouse gira  */
/* a câmera em volta do personagem nos dois eixos, e o centro da tela */
/* é sempre a cabeça. Usada pelo gluLookAt, pela mira, pelo ouvinte   */
/* do áudio e para ordenar os semitransparentes do mais distante ao   */
/* mais próximo.                                                      */
/* ------------------------------------------------------------------ */

void posicaoDoOlho(float *x, float *y, float *z)
{
    *x = jogador.corpo.x;                      /* olhos do personagem */
    *y = jogador.corpo.y + ALTURA_OLHOS;
    *z = jogador.corpo.z;

    if (camera.modo == TERCEIRA_PESSOA) {
        float dx, dy, dz, recuo;

        direcaoDoOlhar(&dx, &dy, &dz);
        recuo = recuoDaCamera(*x, *y, *z, dx, dy, dz);
        *x -= dx * recuo;                      /* para trás do olhar */
        *y -= dy * recuo;
        *z -= dz * recuo;
    }
}


void alternaCamera(void)
{
    camera.modo = camera.modo == PRIMEIRA_PESSOA ? TERCEIRA_PESSOA : PRIMEIRA_PESSOA;
}

/* ------------------------------------------------------------------ */
/* Câmera: gluLookAt(olho, alvo, cima) com a mesma conta nos dois     */
/* modos: o alvo fica logo à frente do olho, na direção do olhar. Em  */
/* terceira pessoa o olho está nessa mesma reta, atrás da cabeça, e   */
/* por isso o alvo aponta para ela. Usar olho + direção, e não a      */
/* própria cabeça, evita olho = alvo (gluLookAt sem direção) quando a */
/* parede encosta a câmera na cabeça.                                 */
/* ------------------------------------------------------------------ */

void posicionaCamera(void)
{
    float dx, dy, dz, olhoX, olhoY, olhoZ;

    direcaoDoOlhar(&dx, &dy, &dz);
    posicaoDoOlho(&olhoX, &olhoY, &olhoZ);

    gluLookAt(olhoX, olhoY, olhoZ,
              olhoX + dx, olhoY + dy, olhoZ + dz,
              0.0, 1.0, 0.0);
}
