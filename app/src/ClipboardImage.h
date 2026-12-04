#pragma once
// Imagem copiada (Ctrl+C) em outro programa: PNG do navegador ou do Recortes, bitmap do Windows (Print Screen, Paint)
// ou arquivo PNG/JPEG copiado no Explorador. Só Windows. Usada para colar a foto de uma voz com Ctrl+V.
#include "Ui.h"

namespace clipboardimage {
juce::Image read();    // imagem inválida se a área de transferência não tem imagem
// Decodifica um bitmap do Windows (DIB de 24 ou 32 bits, sem compressão) já em memória. Imagem inválida se não for suportado.
juce::Image decodeDib(const unsigned char* data, std::size_t size);
bool available();      // há algo que parece imagem
// Recorta o centro em quadrado e reduz para no máximo `side` pixels; grava como PNG em `file`. false se falhar.
bool saveSquarePng(const juce::Image& img, const juce::File& file, int side = 256);
} // namespace clipboardimage
