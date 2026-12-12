/* Geração procedural: semente, função de espalhamento, ruído de valor com
   oitavas, altura do terreno, uma coluna de terreno e a vegetação. */
#ifndef GERACAO_H
#define GERACAO_H

extern unsigned int semente;        /* semente do mundo (lida de argv em main) */

float espalha(int x, int z, unsigned int canal);
float suave(float t);               /* 3t^2 - 2t^3; também usada pelo céu */
float ruidoValor(float x, float z);
float ruidoOitavas(float x, float z);
int   alturaDoTerreno(int x, int z);
void  colunaEm(int x, int z);       /* uma coluna do terreno, em coordenadas de MUNDO */
int   vegetacaoEm(int x, int z);

#endif /* GERACAO_H */
