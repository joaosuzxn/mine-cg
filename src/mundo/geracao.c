#include "jogo.h"
#include "mundo/geracao.h"
#include "mundo/mundo.h"
#include "mundo/fabrica.h"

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
                   + (mundo.semente + canal * 1013904223u) * 2246822519u;

    h = (h ^ (h >> 13)) * 1274126177u;
    h ^= h >> 16;
    return (h & 0xFFFFFF) / 16777216.0f;    /* 24 bits -> [0, 1) */
}

/* ------------------------------------------------------------------ */
/* Curva de suavização: 0..1 com transição suave, 3t^2 - 2t^3. Nasceu   */
/* no céu (dia e noite) e o ruído de valor a reaproveita; por isso mora */
/* aqui e o céu a chama de fora.                                        */
/* ------------------------------------------------------------------ */

float suave(float t)                     /* 0..1 com transição suave */
{
    if (t < 0.0f) t = 0.0f;
    if (t > 1.0f) t = 1.0f;
    return t * t * (3.0f - 2.0f * t);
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

float ruidoValor(float x, float z, unsigned int canal)
{
    float fx = floorf(x), fz = floorf(z);
    int   x0 = (int)fx, z0 = (int)fz;
    float tx = suave(x - fx), tz = suave(z - fz);

    float v00 = espalha(x0,     z0,     canal);
    float v10 = espalha(x0 + 1, z0,     canal);
    float v01 = espalha(x0,     z0 + 1, canal);
    float v11 = espalha(x0 + 1, z0 + 1, canal);

    float baixo = v00 + tx * (v10 - v00);
    float cima  = v01 + tx * (v11 - v01);
    return baixo + tz * (cima - baixo);
}

/* ------------------------------------------------------------------ */
/* Oitavas: soma de `oitavas` camadas de ruído de valor. Cada camada  */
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
/* não coincidam na origem. O canal escolhe o sorteio: relevo e clima */
/* usam canais diferentes e não se correlacionam.                     */
/* ------------------------------------------------------------------ */

float ruidoOitavas(float x, float z, unsigned int canal, int oitavas)
{
    float total = 0.0f, soma = 0.0f;
    float frequencia = 1.0f, amplitude = 1.0f;
    int o;

    for (o = 0; o < oitavas; o++) {
        total += amplitude * ruidoValor(x * frequencia + o * 31.7f,
                                        z * frequencia + o * 47.3f, canal);
        soma  += amplitude;
        frequencia *= LACUNARIDADE;
        amplitude  *= PERSISTENCIA;
    }
    return total / soma;
}

/* ------------------------------------------------------------------ */
/* WePinky: dois ruídos independentes. O RELEVO diz a altura; o CLIMA */
/* (umidade, canal próprio, frequência baixa) diz onde há WePinky.    */
/*                                                                    */
/*   fator = suave(rampa da umidade) * suave(rampa da distância)      */
/*                                                                    */
/* A rampa (de UMIDADE_INICIO a UMIDADE_PLENO) existe para o relevo   */
/* mudar aos poucos: o terreno vira a mistura                         */
/*   h = h_normal + fator * (h_poças - h_normal)                      */
/* e, sem rampa, haveria um degrau de vários blocos na divisa. A      */
/* segunda rampa deixa o início de fora: em volta de INICIO_X/Z       */
/* (RAIO_SEM_WEPINKY) o fator é 0 e a casinha e a clareira ficam como */
/* sempre foram. Só vale o fator 0 exato fora do bioma, assim o mundo */
/* antigo sai idêntico, bloco a bloco.                                */
/* ------------------------------------------------------------------ */

float umidadeEm(int x, int z)
{
    return ruidoOitavas(x * (float)(FREQ_UMIDADE), z * (float)(FREQ_UMIDADE),
                        CANAL_UMIDADE, OITAVAS_UMIDADE);
}

float fatorWepinky(int x, int z)
{
#if DEMO_PCG_RAND || DEMO_PCG_LOCAL
    /* As demonstrações de erro mostram o relevo defeituoso; o WePinky
       em cima delas só atrapalharia (e, com a posição local, o clima
       seria o mesmo em todo pedaço). Sem bioma, o defeito fica à vista. */
    (void)x; (void)z;
    return 0.0f;
#else
    float dx, dz, d, clima;

    dx = x + 0.5f - INICIO_X;
    dz = z + 0.5f - INICIO_Z;
    d  = sqrtf(dx * dx + dz * dz);
    if (d <= RAIO_SEM_WEPINKY) return 0.0f;      /* barato: sem ruído */
    clima = suave((umidadeEm(x, z) - UMIDADE_INICIO) / (UMIDADE_PLENO - UMIDADE_INICIO));
    return clima * suave((d - RAIO_SEM_WEPINKY) / FAIXA_SEM_WEPINKY);
#endif
}

int ehWepinky(int x, int z)
{
    return fatorWepinky(x, z) >= FATOR_BIOMA;
}

/* ------------------------------------------------------------------ */
/* Mapa de altura: a altura da coluna (x, z), em coordenadas de MUNDO.*/
/*                                                                    */
/*   altura = ALTURA_BASE + AMPLITUDE * ruido(x * FREQ, z * FREQ)     */
/*                                                                    */
/* com o ruído levado de [0, 1] para [-1, 1]. FREQUENCIA pequena      */
/* "estica" o ruído: com 0,03, uma célula da grade vira cerca de 33   */
/* blocos. O resultado é limitado para caber a árvore mais alta.      */
/* No WePinky a altura é misturada com a das poças: um relevo rente   */
/* à água, de NIVEL_AGUA - 2 a NIVEL_AGUA + 1, onde cada poça vira    */
/* lagoa e cada ilhota, chão.                                         */
/* ------------------------------------------------------------------ */

int alturaDoTerreno(int x, int z)
{
    float r, f;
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
                     z * (float)(FREQUENCIA), CANAL_TERRENO, OITAVAS);   /* 0..1 */
    h = ALTURA_BASE + (int)floorf(AMPLITUDE * (r - 0.5f) * 2.0f + 0.5f);

    f = fatorWepinky(x, z);
    if (f > 0.0f) {
        int hp = NIVEL_AGUA - 2 +
                 (int)floorf(ruidoValor(x * (float)(FREQ_POCAS),
                                        z * (float)(FREQ_POCAS), CANAL_POCAS) * 4.0f);
        h = (int)floorf(h + f * (hp - h) + 0.5f);
    }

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
/*   o resto, mais embaixo            PEDRA  e, nos andares 1 a       */
/*                                           ALTURA_DIAMANTE, em      */
/*                                           PROB_DIAMANTE das vezes, */
/*                                           MINERIO_DIAMANTE         */
/*                                                                    */
/* No WePinky (fatorWepinky >= FATOR_BIOMA) o topo é GRAMA_ROSA se    */
/* h >= NIVEL_AGUA e AREIA_ROSA debaixo d'água, com TERRA por baixo; sem */
/* areia. Na faixa de transição (FATOR_SEM_AREIA <= f < FATOR_BIOMA)  */
/* não há areia: grama em terra, terra no fundo.                      */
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
    float f = fatorWepinky(x, z);
    int wepinky = f >= FATOR_BIOMA;

    /* sobe até o topo da coluna, ou até o nível da água se ela for mais
       baixa, para preencher lagos e mar */
    for (y = 0; y <= h || y <= NIVEL_AGUA; y++) {
        if (y > h)                                colocaBloco(AGUA,  x, y, z);
        else if (wepinky && y == h)               colocaBloco(h >= NIVEL_AGUA ? GRAMA_ROSA : AREIA_ROSA, x, y, z);
        else if (wepinky && y >= h - 3)           colocaBloco(TERRA, x, y, z);
        else if (f < FATOR_SEM_AREIA &&
                 h <= NIVEL_AGUA + FAIXA_AREIA &&
                 y >= h - 2)                      colocaBloco(AREIA, x, y, z);
        else if (y == h && h >= NIVEL_NEVE)       colocaBloco(NEVE,  x, y, z);
        else if (y == h && h < NIVEL_AGUA &&
                 f >= FATOR_SEM_AREIA)            colocaBloco(TERRA, x, y, z);   /* transição: fundo de terra, nunca grama sob a água */
        else if (y == h)                          colocaBloco(GRAMA, x, y, z);
        else if (y >= h - 3)                      colocaBloco(TERRA, x, y, z);
        else if (y >= 1 && y <= ALTURA_DIAMANTE &&
                 espalha(x, z, CANAL_DIAMANTE + y) < PROB_DIAMANTE)
                                                  colocaBloco(MINERIO_DIAMANTE, x, y, z);
        else                                      colocaBloco(PEDRA, x, y, z);
    }
}

/* ------------------------------------------------------------------ */
/* Vegetação: decide, só pela posição e pela semente, o que nasce na  */
/* coluna (x, z). Usa o canal da vegetação, independente do relevo.   */
/*                                                                    */
/* Fora do WePinky, só na grama (nem areia, nem neve):                */
/*   r < PROB_ARVORE                  TRONCO  uma árvore (arvoreEm)   */
/*   r < PROB_ARVORE + PROB_FLOR      PLANTA  uma flor, em planos     */
/*                                            cruzados (semana 8)     */
/*   r < ... + PROB_COGUMELO          CAULE_COGUMELO  uma árvore de   */
/*                                            cogumelo (cogumeloEm)   */
/*   r < ... + PROB_CAPIM, depois     CAPIM, PAPOULA, MARGARIDA       */
/*   PROB_PAPOULA e PROB_MARGARIDA            em planos cruzados      */
/*   o resto                          VAZIO   nada                    */
/*                                                                    */
/* No WePinky (ehWepinky, fora da clareira), com r do                 */
/* CANAL_VEG_WEPINKY, decidido ANTES da conta por altura (a lagoa     */
/* está abaixo da faixa de areia):                                    */
/*   coluna com água (h < NIVEL_AGUA):                                */
/*     r < PROB_ARVORE_WEPINKY, fundo de 1   FOLHA_ROSA  a árvore     */
/*                                      do WePinky (arvoreRosaEm);    */
/*                                      em fundo de 2 ou mais, nada   */
/*     r < ... + PROB_PETALAS     PETALAS  sobre a água               */
/*   coluna seca:                                                     */
/*     r < PROB_ARVORE_WEPINKY          FOLHA_ROSA  a árvore          */
/*     r < ... + PROB_FRASCO_WEPINKY    VIDRO   um frasco gigante     */
/*     r < ... + PROB_BATOM_WEPINKY     BASTAO  um batom gigante      */
/*     r < ... + PROB_PINCEL e água num dos 4 vizinhos   PINCEL       */
/* A árvore do WePinky é marcada por FOLHA_ROSA (e não TRONCO) para    */
/* geraPedaco chamar arvoreRosaEm, não arvoreEm.                      */
/* ------------------------------------------------------------------ */

int vegetacaoEm(int x, int z)
{
    int h = alturaDoTerreno(x, z);
    float r;

    if (abs(x - (int)INICIO_X) <= RAIO_CLAREIRA &&
        abs(z - (int)INICIO_Z) <= RAIO_CLAREIRA)
        return VAZIO;   /* clareira no início: nada tapa a câmera de trás */

    if (ehWepinky(x, z)) {
        if (naAreaDaFabrica(x, z, MARGEM_FABRICA)) return VAZIO;    /* nenhuma copa entra na fábrica */
        r = espalha(x, z, CANAL_VEG_WEPINKY);
        if (h < NIVEL_AGUA) {
            if (r < PROB_ARVORE_WEPINKY)
                return h == NIVEL_AGUA - 1 ? FOLHA_ROSA : VAZIO;
            if (r < PROB_ARVORE_WEPINKY + PROB_PETALAS) return PETALAS;
            return VAZIO;
        }
        if (r < PROB_ARVORE_WEPINKY) return FOLHA_ROSA;
        r -= PROB_ARVORE_WEPINKY;
        if (r < PROB_FRASCO_WEPINKY) return VIDRO;
        r -= PROB_FRASCO_WEPINKY;
        if (r < PROB_BATOM_WEPINKY) return BASTAO;
        r -= PROB_BATOM_WEPINKY;
        if (r < PROB_PINCEL &&
            (alturaDoTerreno(x + 1, z) < NIVEL_AGUA || alturaDoTerreno(x - 1, z) < NIVEL_AGUA ||
             alturaDoTerreno(x, z + 1) < NIVEL_AGUA || alturaDoTerreno(x, z - 1) < NIVEL_AGUA))
            return PINCEL;
        return VAZIO;
    }

    if (h <= NIVEL_AGUA + FAIXA_AREIA || h >= NIVEL_NEVE) return VAZIO;
    r = espalha(x, z, CANAL_VEGETACAO);
    if (r < PROB_ARVORE)             return TRONCO;
    if (r < PROB_ARVORE + PROB_FLOR) return PLANTA;
    if (r < PROB_ARVORE + PROB_FLOR + PROB_COGUMELO) return CAULE_COGUMELO;
    r -= PROB_ARVORE + PROB_FLOR + PROB_COGUMELO;       /* as faixas novas vêm depois das antigas */
    if (r < PROB_CAPIM)                                 return CAPIM;
    if (r < PROB_CAPIM + PROB_PAPOULA)                  return PAPOULA;
    if (r < PROB_CAPIM + PROB_PAPOULA + PROB_MARGARIDA) return MARGARIDA;
    return VAZIO;
}
