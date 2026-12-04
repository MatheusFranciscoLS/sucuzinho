#pragma once
// Entrega para o DaVinci Resolve (sem JUCE): EDL de marcadores com as 16 cores, XML de linha do tempo (FCP7 xmeml)
// com cada voz como clipe de áudio e um texto de informações. Os formatos seguem convenções públicas; a compatibilidade
// real com o Resolve só pode ser confirmada abrindo os arquivos nele (ver docs/testes.md).
#include <vc_core/Recording.h>
#include <vc_core/Timecode.h>

#include <cstdint>
#include <string>
#include <vector>

namespace vc {

struct ResolveOptions {
    FrameRate fps{24, 1, false};
    std::string startTimecode = "01:00:00:00"; // onde a gravação começa na linha do tempo do editor
    int outRate = 48000;                       // taxa do WAV entregue
    std::string title = "Sucuzinho";
    std::string wavFileName = "Master.wav";    // nome do arquivo de áudio na pasta de entrega
    std::string wavAbsolutePath;               // caminho completo (UTF-8) usado no XML; vazio = só o nome
    bool asciiNames = true;                    // tira acentos dos nomes no EDL e no XML (mais seguro entre programas)
};

// Utilidades expostas para teste
std::string asciiFold(const std::string& utf8);       // "Água" -> "Agua"; o que não tem equivalente vira "?"
std::string xmlEscape(const std::string& s);
std::string fileUrl(const std::string& absolutePathUtf8); // "C:\a b\x.wav" -> "file:///C:/a%20b/x.wav"
std::string resolveColorToken(int category);               // "ResolveColorBlue"...

// Posição em amostras na taxa de saída (as posições da gravação estão na taxa da sessão).
std::int64_t toOutSamples(std::int64_t pos, double srcRate, int outRate);

// Cada marcador (não os takes) vira um evento com |C:cor |M:nome |D:duração. Devolve texto UTF-8 com quebras CRLF.
std::string buildMarkerEdl(const std::vector<Label>& labels, double srcRate, const ResolveOptions& o);

// Linha do tempo com uma faixa de áudio mono: um clipe por voz (take) apontando para o WAV único. Sem takes, um clipe só.
std::string buildFcp7Xml(const std::vector<Label>& labels, std::int64_t totalSamples, double srcRate, const ResolveOptions& o);

// Texto de informações da entrega (português).
std::string buildDeliveryInfo(const std::vector<Label>& labels, std::int64_t totalSamples, double srcRate, const ResolveOptions& o,
                              const std::string& appVersion);

} // namespace vc
