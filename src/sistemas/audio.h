/* Áudio e partículas (semana 11): a fachada s11_* que o resto do jogo usa.
   Motor, sons, passos e loops ficam escondidos em audio.c; as partículas, em particulas.c. */
#ifndef AUDIO_H
#define AUDIO_H

#include "jogo.h"

int  s11_init(void);
void s11_shutdown(void);
void s11_audio_pause(void);
void s11_update(float dt, float x, float y, float z,
                float cx, float cy, float cz,
                float dx, float dy, float dz, int blocoPes,
                int noChao, float noiteMix, float gravidade,
                float fx, float fy, float fz,
                float ax, float ay, float az);
void s11_break(int tipo, float x, float y, float z);
void s11_place(int tipo, float x, float y, float z);
void s11_lasca(int tipo, int metal, float x, float y, float z);   /* golpe num bloco que ainda não quebrou */
void s11_tiro(void);
void s11_recarga(void);
void s11_queda(void);                        /* pouso que machuca */
void s11_vitoria(void);
void s11_jump(float x, float y, float z);
void s11_collect(float x, float y, float z);
void s11_hit(float x, float y, float z);
void s11_dano_jogador(int fatal);
void s11_splash(float x, float y, float z);
void s11_land(float x, float y, float z, int blocoPes);
/* sons dos inimigos noturnos; volume pela distância do ponto ao jogador (0 aos 48 blocos) */
void s11_explosao(float x, float y, float z);
void s11_pavio(float x, float y, float z);
void s11_arco(float x, float y, float z);
void s11_flecha_crava(float x, float y, float z);
/* WePinky: sons do batom e a intensidade (0 a 1) do laço do bioma  */
void s11_batom_bote(float x, float y, float z);
void s11_batom_golpe(float x, float y, float z);
void s11_moedor(float x, float y, float z);      /* triturou um perfuminho */
void s11_perfuminho(float x, float y, float z);  /* um perfuminho salvo, contente */
void s11_wepinky(float intensidade);

#endif /* AUDIO_H */
