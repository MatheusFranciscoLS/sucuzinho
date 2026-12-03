#pragma once
#include <juce_core/juce_core.h>
// Literais do código são UTF-8 (/utf-8); juce::String(const char*) assume ASCII. Use txt("...") com acentos.
inline juce::String txt(const char* utf8) { return juce::String::fromUTF8(utf8); }
