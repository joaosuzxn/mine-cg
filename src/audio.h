/* Áudio e partículas (semana 11): a fachada s11_* que o resto do jogo usa.
   Motor, sons, passos, loops e partículas ficam escondidos em audio.c. */
#ifndef AUDIO_H
#define AUDIO_H

#include "jogo.h"

#define S11_CAPACIDADE 768          /* partículas vivas ao mesmo tempo */

int  s11_init(void);
void s11_shutdown(void);
void s11_audio_pause(void);
void s11_update(float dt, float x, float y, float z,
                float cx, float cy, float cz,
                float dx, float dy, float dz, int blocoPes,
                int noChao, float noiteMix, float gravidade,
                float fx, float fy, float fz,
                float ax, float ay, float az);
int  s11_count(void);
void s11_draw_opacas(void);
int  s11_posicao_transparente(int i, float *x, float *y, float *z);
void s11_draw_transparente(int i);
void s11_break(int tipo, float x, float y, float z);
void s11_place(int tipo, float x, float y, float z);
void s11_jump(float x, float y, float z);
void s11_collect(float x, float y, float z);
void s11_hit(float x, float y, float z);
void s11_dano_jogador(int fatal);
void s11_splash(float x, float y, float z);
void s11_land(float x, float y, float z, int blocoPes);

#endif /* AUDIO_H */
