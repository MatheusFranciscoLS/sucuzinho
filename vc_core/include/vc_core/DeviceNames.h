#pragma once
// Regras de escolha de dispositivo, sem JUCE (testáveis).
#include <string>
#include <string_view>
#include <vector>

namespace vc {

inline constexpr std::string_view kCableInputPrefix = "CABLE Input";   // saída do app -> entrada do cabo
inline constexpr std::string_view kCableOutputPrefix = "CABLE Output"; // o que Discord/OBS usam como microfone

// Índice do primeiro nome que começa com prefix (sem diferenciar maiúsculas), ou -1.
int findDevice(const std::vector<std::string>& names, std::string_view prefix);

// Microfone: o salvo, se ainda existir; senão o primeiro que não seja o próprio cabo; senão -1.
int pickInputDevice(const std::vector<std::string>& names, std::string_view saved);

} // namespace vc
