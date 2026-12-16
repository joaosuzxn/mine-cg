#include "jogo.h"
#include "render/texturas.h"
#include "mundo/geracao.h"
#include "mundo/mundo.h"
#include "render/render.h"
#include "render/ceu.h"
#include "render/iluminacao.h"

/* ================================================================== */
/* TEXTURAS E SHADERS                                                 */
/*                                                                    */
/* Leitor de PPM, atlas dos blocos, texturas da interface, texturas   */
/* procedurais (tecla X) e os shaders GLSL da água, do fogo e do vento */
/* nas folhas. Sem                                                    */
/* OpenGL 2.0 a água cai para a versão sem ondas.                     */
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
       cabeçalho absurdo; o atlas tem 128 x 128 (8 x 8 células) */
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

    glGenTextures(1, &render.atlas);
    glBindTexture(GL_TEXTURE_2D, render.atlas);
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

TexturaUI carregaUmaTexturaUI(const char *nome)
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

/* ================================================================== */
/* TEXTURAS PROCEDURAIS E SHADERS GLSL                                */
/* ================================================================== */

/* O estado dos recursos procedurais e dos shaders mora na struct Render,  */
/* definida em render.c (declarada em render.h).                           */

int texturaDoBloco(int tipo)
{
    switch (tipo) {
        case GRAMA: case TERRA: case PEDRA: case TRONCO:
        case FOLHA: case AREIA: case NEVE: case NUVEM:
        case MINERIO_DIAMANTE: case TERRACOTA: case OBSIDIANA:
        case CHAPEU_COGUMELO: case CAULE_COGUMELO: case CERCA:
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
        case MINERIO_DIAMANTE: *r=112; *g=116; *b=122; break;
        case TERRACOTA: *r=160; *g=82; *b=45; break;
        case OBSIDIANA: *r=25; *g=18; *b=38; break;
        case CHAPEU_COGUMELO: *r=175; *g=30; *b=30; break;
        case CAULE_COGUMELO: *r=215; *g=205; *b=180; break;
        case CERCA: *r=150; *g=110; *b=60; break;
        default: *r=220; *g=232; *b=240; break;
    }
}

void inicializaTexturas(void)
{
    const int tipos[] = {GRAMA,TERRA,PEDRA,TRONCO,FOLHA,AREIA,NEVE,NUVEM,
                         MINERIO_DIAMANTE,TERRACOTA,OBSIDIANA,CHAPEU_COGUMELO,
                         CAULE_COGUMELO,CERCA};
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
        glGenTextures(1,&render.texturasBlocos[tipo]);
        glBindTexture(GL_TEXTURE_2D,render.texturasBlocos[tipo]);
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

static void inicializaVento(void);

void inicializaShaders(void)
{
    const char *vertAgua=
        "#version 120\n"
        "uniform float uTempo; varying vec2 vUV; varying vec3 vNormal;"
        " varying float vPantano; varying float vNeblina;\n"
        "void main(){ vec4 p=gl_Vertex; float a=p.x*2.2+uTempo*1.5;"
        " float b=p.z*2.8-uTempo*1.1; float o=sin(a)*0.07+cos(b)*0.05;"
        " float dx=0.154*cos(a); float dz=-0.14*sin(b); p.y+=o;"
        " vNormal=normalize(vec3(-dx,1.0,-dz));"
        " vPantano=gl_Color.a;"
        " vNeblina=clamp((gl_Fog.end-length((gl_ModelViewMatrix*p).xyz))*gl_Fog.scale,0.0,1.0);"
        " gl_Position=gl_ModelViewProjectionMatrix*p; vUV=gl_MultiTexCoord0.st; }\n";
    const char *fragAgua=
        "#version 120\n"
        "uniform float uTempo; uniform float uLuz; uniform float uPantano;"
        " varying vec2 vUV; varying vec3 vNormal; varying float vPantano; varying float vNeblina;"
        "void main(){ float b=0.5+0.5*sin(vUV.x*18.0+vUV.y*13.0+uTempo*2.0);"
        " vec3 c=mix(vec3(0.025,0.20,0.48),vec3(0.12,0.62,0.88),b);"
        " vec3 turvo=mix(vec3(0.16,0.20,0.10),vec3(0.28,0.32,0.16),b);"
        " c=mix(c,turvo,vPantano);"
        " float d=0.45+0.55*max(dot(normalize(vNormal),normalize(vec3(0.3,0.8,0.4))),0.0);"
        " c=c*d*uLuz;"
        " float n=mix(1.0,vNeblina,max(vPantano,uPantano));"
        " gl_FragColor=vec4(mix(gl_Fog.color.rgb,c,n),mix(0.62,0.85,vPantano)); }\n";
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
    render.programaAgua=criaPrograma(vertAgua,fragAgua);
    render.programaFogo=criaPrograma(vertFogo,fragFogo);
    if (render.programaAgua && render.programaFogo) {
        render.tempoAguaLoc=glGetUniformLocation(render.programaAgua,"uTempo");
        render.luzAguaLoc=glGetUniformLocation(render.programaAgua,"uLuz");
        render.pantanoAguaLoc=glGetUniformLocation(render.programaAgua,"uPantano");
        render.tempoFogoLoc=glGetUniformLocation(render.programaFogo,"uTempo");
        render.shadersDisponiveis=1;
        printf("Shaders de agua e fogo compilados com sucesso.\n");
    } else fprintf(stderr,"Aviso: nao foi possivel iniciar todos os shaders.\n");
    inicializaVento();
}

/* ------------------------------------------------------------------ */
/* Vento nas folhas e plantas                                         */
/*                                                                    */
/* O shader de vértice desloca cada vértice na horizontal, por uma    */
/* soma de senos do tempo e da POSIÇÃO NO MUNDO. Só da posição: o     */
/* canto que dois blocos de folha dividem recebe o mesmo deslocamento */
/* nos dois, e a copa balança inteira, sem abrir fresta.              */
/*                                                                    */
/* Ligar um shader de vértice desliga a iluminação do pipeline fixo.  */
/* Por isso a conta dela é refeita aqui, com os valores que o OpenGL  */
/* já guarda (gl_LightSource, gl_LightModel, gl_FrontMaterial):       */
/*                                                                    */
/*   cor = emissão + ambiente + difusa x max(N . L, 0)                */
/*   mais a especular, somada depois da textura, e a neblina linear   */
/*                                                                    */
/* O que o vértice leva, nas coordenadas de textura 1 e 2 (que o      */
/* pipeline fixo ignora, por não haver textura nessas unidades, e as  */
/* display lists gravam como qualquer outra):                         */
/*   1: s = peso do vento, em blocos; t = 1 se a cor do vértice é a   */
/*      emissão da luz das tochas (ver ligaLuzDasTochas)              */
/*   2: a origem do bloco, quando o vértice é local                   */
/* Sem o shader, tudo é desenhado como antes, parado.                 */
/* ------------------------------------------------------------------ */

static void inicializaVento(void)
{
    const char *vert=
        "#version 120\n"
        "uniform float uTempo; uniform float uPontual;"
        " varying vec2 vUV; varying vec3 vBrilho; varying float vNeblina;\n"
        "void main(){ vec4 p=gl_Vertex; vec3 m=p.xyz+gl_MultiTexCoord2.xyz;"
        " float peso=gl_MultiTexCoord1.s; float emite=gl_MultiTexCoord1.t;"
        " float f=uTempo*1.7+m.x*0.55+m.z*0.40+m.y*0.25;"
        " float rajada=0.65+0.35*sin(uTempo*0.45+m.x*0.07+m.z*0.05);"
        " p.x+=peso*rajada*(0.75*sin(f)+0.25*sin(f*2.3+1.0));"
        " p.z+=peso*rajada*0.7*sin(f*0.8+2.0);"
        " vec4 olho=gl_ModelViewMatrix*p;"
        " vec3 n=normalize(gl_NormalMatrix*gl_Normal);"
        " vec3 l=gl_LightSource[0].position.xyz; float at=1.0;"
        " if(uPontual>0.5){ l-=olho.xyz; float d=length(l);"
        " at=1.0/(gl_LightSource[0].constantAttenuation+gl_LightSource[0].linearAttenuation*d"
        "+gl_LightSource[0].quadraticAttenuation*d*d); }"
        " l=normalize(l); float nl=max(dot(n,l),0.0);"
        " vec3 mat=mix(gl_Color.rgb,vec3(1.0),emite);"
        " vec3 cor=gl_Color.rgb*emite+mat*(gl_LightModel.ambient.rgb"
        "+at*(gl_LightSource[0].ambient.rgb+gl_LightSource[0].diffuse.rgb*nl));"
        " gl_FrontColor=vec4(clamp(cor,0.0,1.0),1.0); vBrilho=vec3(0.0);"
        " if(nl>0.0){ vec3 h=normalize(l+normalize(-olho.xyz));"
        " vBrilho=at*gl_FrontMaterial.specular.rgb*gl_LightSource[0].specular.rgb"
        "*pow(max(dot(n,h),0.0),gl_FrontMaterial.shininess); }"
        " vNeblina=clamp((gl_Fog.end-abs(olho.z))*gl_Fog.scale,0.0,1.0);"
        " vUV=gl_MultiTexCoord0.st; gl_Position=gl_ProjectionMatrix*olho; }\n";
    const char *frag=
        "#version 120\n"
        "uniform sampler2D uTextura; varying vec2 vUV; varying vec3 vBrilho; varying float vNeblina;\n"
        "void main(){ vec4 t=texture2D(uTextura,vUV);"
        " vec3 c=clamp(t.rgb*gl_Color.rgb+vBrilho,0.0,1.0);"
        " gl_FragColor=vec4(mix(gl_Fog.color.rgb,c,vNeblina),t.a); }\n";

    render.programaFolhas=criaPrograma(vert,frag);
    if (!render.programaFolhas) {
        fprintf(stderr,"Aviso: sem o shader do vento, as folhas ficam paradas.\n");
        return;
    }
    render.tempoFolhasLoc=glGetUniformLocation(render.programaFolhas,"uTempo");
    render.pontualFolhasLoc=glGetUniformLocation(render.programaFolhas,"uPontual");
}

void ligaVento(void)
{
    if (!render.programaFolhas) return;
    glUseProgram(render.programaFolhas);    /* uTextura fica em 0: a unidade do atlas */
    glUniform1f(render.tempoFolhasLoc,glutGet(GLUT_ELAPSED_TIME)/1000.0f);
    glUniform1f(render.pontualFolhasLoc,demo.luzPontual ? 1.0f : 0.0f);
}

void desligaVento(void)
{
    if (render.programaFolhas) glUseProgram(0);
}

/* Só com o shader: sem OpenGL 2.0 pode nem haver as outras unidades de textura */
void pesoDoVento(float peso, int corEmite)
{
    if (render.programaFolhas) glMultiTexCoord2f(GL_TEXTURE1,peso,corEmite ? 1.0f : 0.0f);
}

void origemDoVento(float x, float y, float z)
{
    if (render.programaFolhas) glMultiTexCoord3f(GL_TEXTURE2,x,y,z);
}

void desenhaAgua(void)
{
    int k;
    float tempo=glutGet(GLUT_ELAPSED_TIME)/1000.0f;
    if (!render.shadersDisponiveis || !render.programaAgua) return;
    glUseProgram(render.programaAgua); glUniform1f(render.tempoAguaLoc,tempo);
    glUniform1f(render.luzAguaLoc,ceu.brilho);
    glUniform1f(render.pantanoAguaLoc,ceu.pantano);
    glDisable(GL_LIGHTING); glEnable(GL_BLEND);
    glBlendFunc(GL_SRC_ALPHA,GL_ONE_MINUS_SRC_ALPHA); glDepthMask(GL_FALSE);
    /* só a superfície, em cada pedaço ativo (ver superficieAguaDoPedaco) */
    for(k=0;k<MAX_PEDACOS;k++) if(mundo.pedacos[k].ativo) {
#if USA_LISTAS
        if(mundo.pedacos[k].sujo) gravaListas(&mundo.pedacos[k]);
        glCallList(mundo.pedacos[k].listas + 2);
#else
        superficieAguaDoPedaco(&mundo.pedacos[k]);
#endif
    }
    glDepthMask(GL_TRUE); glDisable(GL_BLEND); glUseProgram(0); glEnable(GL_LIGHTING);
    glColor4f(1.0f,1.0f,1.0f,1.0f);   /* a passada deixa a cor da última coluna */
}

void desenhaFogo(void)
{
    float tempo=glutGet(GLUT_ELAPSED_TIME)/1000.0f;
    float x=10.5f,y=(float)alturaDoTerreno(10,10)+1.0f,z=10.5f;
    int plano;
    if(!render.shadersDisponiveis || !render.programaFogo) return;
    glUseProgram(render.programaFogo); glUniform1f(render.tempoFogoLoc,tempo);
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
