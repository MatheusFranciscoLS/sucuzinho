#pragma once
// Relatório de diagnóstico em texto: versão, Windows, dispositivos, estado do áudio, contadores e últimos eventos.
// Não contém áudio, gravações nem caminhos de pastas do usuário; serve para colar num pedido de ajuda.
#include <juce_core/juce_core.h>

class AppState;

juce::String buildDiagnosticReport(AppState& state);
