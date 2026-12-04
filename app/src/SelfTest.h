#pragma once
// Autoteste de exportação (uso de desenvolvimento): "Sucuzinho.exe --autoteste-exportar <pasta>" grava um tom de 2 s em
// todos os formatos, lê cada arquivo de volta e escreve o resultado em <pasta>\resultado.txt. Não abre janela.
#include <juce_core/juce_core.h>

void runExportSelfTest(const juce::File& dir);
