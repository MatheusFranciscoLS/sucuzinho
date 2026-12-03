#pragma once
/* O tarball do RNNoise 0.2 não traz este cabeçalho (vem do Opus); o caminho em C puro só precisa de OPUS_CLEAR. */
#include <string.h>
#define OPUS_CLEAR(dst, n) memset((dst), 0, (size_t)(n) * sizeof(*(dst)))
