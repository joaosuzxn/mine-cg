/* Geração procedural: semente, função de espalhamento, ruído de valor com
   oitavas, altura do terreno, uma coluna de terreno e a vegetação. */
#ifndef GERACAO_H
#define GERACAO_H

float espalha(int x, int z, unsigned int canal);
float suave(float t);               /* 3t^2 - 2t^3; também usada pelo céu */
float ruidoValor(float x, float z, unsigned int canal);
float ruidoOitavas(float x, float z, unsigned int canal, int oitavas);
float umidadeEm(int x, int z);      /* 0..1, o clima da coluna */
float fatorPantano(int x, int z);   /* 0 = mundo de sempre, 1 = pântano pleno */
int   ehPantano(int x, int z);      /* fatorPantano >= FATOR_BIOMA */
int   alturaDoTerreno(int x, int z);
void  colunaEm(int x, int z);       /* uma coluna do terreno, em coordenadas de MUNDO */
int   vegetacaoEm(int x, int z);

#endif /* GERACAO_H */
