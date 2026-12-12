/* A implementação da miniaudio fica num arquivo só dela: é grande, de
   terceiros, e compilá-la à parte evita recompilar tudo a cada mudança no jogo.
   Os demais arquivos incluem só o cabeçalho (sem MINIAUDIO_IMPLEMENTATION). */
#include "jogo.h"

#ifndef S11_SEM_AUDIO
#define MINIAUDIO_IMPLEMENTATION
#include "miniaudio.h"
#else
/* Sem áudio não há o que implementar; a declaração evita arquivo vazio. */
typedef int miniaudio_desligado;
#endif
