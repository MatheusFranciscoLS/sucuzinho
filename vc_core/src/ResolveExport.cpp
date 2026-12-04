#include <vc_core/ResolveExport.h>

#include <algorithm>
#include <cmath>
#include <cstdio>

namespace vc {

namespace {
const char* kTokens[kMarkerCategoryCount] = {"Blue",    "Cyan", "Green", "Yellow", "Red",  "Pink",  "Purple", "Fuchsia",
                                             "Rose",    "Lavender", "Sky", "Mint",  "Lemon", "Sand", "Cocoa",  "Cream"};

// um caractere UTF-8 -> sequência ASCII
std::string foldOne(std::uint32_t cp) {
    struct M { std::uint32_t cp; const char* to; };
    static const M table[] = {
        {0xC0, "A"}, {0xC1, "A"}, {0xC2, "A"}, {0xC3, "A"}, {0xC4, "A"}, {0xC7, "C"}, {0xC8, "E"}, {0xC9, "E"}, {0xCA, "E"},
        {0xCB, "E"}, {0xCC, "I"}, {0xCD, "I"}, {0xCE, "I"}, {0xCF, "I"}, {0xD1, "N"}, {0xD2, "O"}, {0xD3, "O"}, {0xD4, "O"},
        {0xD5, "O"}, {0xD6, "O"}, {0xD9, "U"}, {0xDA, "U"}, {0xDB, "U"}, {0xDC, "U"}, {0xDD, "Y"}, {0xE0, "a"}, {0xE1, "a"},
        {0xE2, "a"}, {0xE3, "a"}, {0xE4, "a"}, {0xE7, "c"}, {0xE8, "e"}, {0xE9, "e"}, {0xEA, "e"}, {0xEB, "e"}, {0xEC, "i"},
        {0xED, "i"}, {0xEE, "i"}, {0xEF, "i"}, {0xF1, "n"}, {0xF2, "o"}, {0xF3, "o"}, {0xF4, "o"}, {0xF5, "o"}, {0xF6, "o"},
        {0xF9, "u"}, {0xFA, "u"}, {0xFB, "u"}, {0xFC, "u"}, {0xFD, "y"}, {0xFF, "y"}, {0x2013, "-"}, {0x2014, "-"},
        {0x2018, "'"}, {0x2019, "'"}, {0x201C, "\""}, {0x201D, "\""}, {0x2026, "..."}};
    for (const auto& m : table)
        if (m.cp == cp)
            return m.to;
    return "?";
}

std::string frameRateTag(const FrameRate& fr, int indent) {
    const bool ntsc = fr.den != 1;
    const std::string pad(static_cast<std::size_t>(indent), ' ');
    return pad + "<rate>\n" + pad + "  <timebase>" + std::to_string(nominalFps(fr)) + "</timebase>\n" + pad + "  <ntsc>" +
           (ntsc ? "TRUE" : "FALSE") + "</ntsc>\n" + pad + "</rate>\n";
}

std::string clean(std::string s, bool ascii) {
    if (ascii)
        s = asciiFold(s);
    std::string out;
    for (char c : s) {
        if (c == '\r' || c == '\n' || c == '\t')
            c = ' ';
        if (c == '|')
            c = '/'; // a barra vertical separa os campos do comentário do EDL
        out += c;
    }
    // aparar
    const auto b = out.find_first_not_of(' ');
    if (b == std::string::npos)
        return {};
    return out.substr(b, out.find_last_not_of(' ') - b + 1);
}

// número do take que contém o ponto (1-based), 0 se nenhum
int takeNumberAt(const std::vector<Label>& labels, std::int64_t pos) {
    int n = 0;
    for (const auto& l : labels) {
        if (!l.take)
            continue;
        ++n;
        if (pos >= l.start && pos < l.end)
            return n;
    }
    // ponto exatamente no fim do último take
    if (n > 0)
        for (auto it = labels.rbegin(); it != labels.rend(); ++it)
            if (it->take && pos == it->end)
                return n;
    return 0;
}

std::int64_t startFrames(const ResolveOptions& o) {
    std::int64_t f = 0;
    if (!parseTimecode(o.startTimecode, o.fps, f))
        f = 0;
    return f;
}
} // namespace

std::string asciiFold(const std::string& s) {
    std::string out;
    for (std::size_t i = 0; i < s.size();) {
        const auto c = static_cast<unsigned char>(s[i]);
        if (c < 0x80) {
            out += static_cast<char>(c);
            ++i;
            continue;
        }
        std::uint32_t cp = 0;
        int len = 1;
        if ((c & 0xE0) == 0xC0) { cp = c & 0x1F; len = 2; }
        else if ((c & 0xF0) == 0xE0) { cp = c & 0x0F; len = 3; }
        else if ((c & 0xF8) == 0xF0) { cp = c & 0x07; len = 4; }
        else { out += '?'; ++i; continue; }
        if (i + static_cast<std::size_t>(len) > s.size()) { out += '?'; break; }
        for (int k = 1; k < len; ++k)
            cp = (cp << 6) | (static_cast<unsigned char>(s[i + static_cast<std::size_t>(k)]) & 0x3F);
        out += foldOne(cp);
        i += static_cast<std::size_t>(len);
    }
    return out;
}

std::string xmlEscape(const std::string& s) {
    std::string out;
    for (char c : s) {
        switch (c) {
        case '&': out += "&amp;"; break;
        case '<': out += "&lt;"; break;
        case '>': out += "&gt;"; break;
        case '"': out += "&quot;"; break;
        case '\'': out += "&apos;"; break;
        default:
            if (static_cast<unsigned char>(c) >= 0x20 || c == '\t')
                out += c; // controles (exceto tab) não são permitidos em XML 1.0
            break;
        }
    }
    return out;
}

std::string fileUrl(const std::string& p) {
    std::string path = p;
    std::replace(path.begin(), path.end(), '\\', '/');
    std::string out = "file:///";
    if (!path.empty() && path[0] == '/')
        path.erase(0, 1);
    static const char* hex = "0123456789ABCDEF";
    for (unsigned char c : path) {
        const bool safe = (c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z') || (c >= '0' && c <= '9') || c == '-' || c == '.' ||
                          c == '_' || c == '~' || c == '/' || c == ':';
        if (safe)
            out += static_cast<char>(c);
        else {
            out += '%';
            out += hex[c >> 4];
            out += hex[c & 15];
        }
    }
    return out;
}

std::string resolveColorToken(int category) {
    if (category < 0 || category >= kMarkerCategoryCount)
        category = kMarkerCategoryCount - 1;
    return std::string("ResolveColor") + kTokens[category];
}

std::int64_t toOutSamples(std::int64_t pos, double srcRate, int outRate) {
    if (srcRate <= 0.0)
        return pos;
    return static_cast<std::int64_t>(std::llround(static_cast<double>(pos) * static_cast<double>(outRate) / srcRate));
}

std::string buildMarkerEdl(const std::vector<Label>& labels, double srcRate, const ResolveOptions& o) {
    const auto base = startFrames(o);
    std::string out = "TITLE: " + clean(o.title, true) + "_MARCADORES\r\n";
    out += o.fps.drop ? "FCM: DROP FRAME\r\n" : "FCM: NON-DROP FRAME\r\n";
    int n = 0;
    std::vector<const Label*> ms;
    for (const auto& l : labels)
        if (!l.take)
            ms.push_back(&l);
    std::stable_sort(ms.begin(), ms.end(), [](const Label* a, const Label* b) { return a->start < b->start; });
    for (const auto* l : ms) {
        const auto f0 = base + samplesToFrames(toOutSamples(l->start, srcRate, o.outRate), o.outRate, o.fps);
        const auto f1raw = base + samplesToFrames(toOutSamples(l->end, srcRate, o.outRate), o.outRate, o.fps);
        const auto dur = std::max<std::int64_t>(1, f1raw - f0);
        std::string name;
        if (const int t = takeNumberAt(labels, l->start); t > 0)
            name = "V" + std::to_string(t) + " ";
        name += markerCategory(l->category).name;
        if (!l->text.empty())
            name += ": " + l->text;
        name = clean(name, o.asciiNames);
        char head[160];
        const auto tc = [&](std::int64_t f) { return formatTimecode(f, o.fps); };
        std::snprintf(head, sizeof head, "\r\n%03d  001      V     C        ", ++n);
        out += head;
        const auto a = tc(f0), b = tc(f0 + dur);
        out += a + " " + b + " " + a + " " + b + "\r\n";
        out += " |C:" + resolveColorToken(l->category) + " |M:" + name + " |D:" + std::to_string(dur) + "\r\n";
    }
    return out;
}

std::string buildFcp7Xml(const std::vector<Label>& labels, std::int64_t totalSamples, double srcRate, const ResolveOptions& o) {
    const auto total = toOutSamples(totalSamples, srcRate, o.outRate);
    const auto totalFrames = std::max<std::int64_t>(1, samplesToFrames(total, o.outRate, o.fps));
    const auto base = startFrames(o);
    const std::string path = o.wavAbsolutePath.empty() ? o.wavFileName : o.wavAbsolutePath;

    struct Clip { std::string name; std::int64_t a, b; };
    std::vector<Clip> clips;
    int n = 0;
    for (const auto& l : labels) {
        if (!l.take)
            continue;
        ++n;
        const auto a = samplesToFrames(toOutSamples(l.start, srcRate, o.outRate), o.outRate, o.fps);
        const auto b = samplesToFrames(toOutSamples(l.end, srcRate, o.outRate), o.outRate, o.fps);
        if (b <= a)
            continue;
        std::string name = "Voz " + std::to_string(n);
        if (!l.name.empty())
            name += " " + l.name;
        clips.push_back({clean(name, o.asciiNames), a, b});
    }
    if (clips.empty())
        clips.push_back({clean(o.title, o.asciiNames), 0, totalFrames});

    const std::string rate1 = frameRateTag(o.fps, 6), rate2 = frameRateTag(o.fps, 10), rate3 = frameRateTag(o.fps, 12);
    std::string x = "<?xml version=\"1.0\" encoding=\"UTF-8\"?>\n<!DOCTYPE xmeml>\n<xmeml version=\"4\">\n  <sequence id=\"sequence-1\">\n";
    x += "    <name>" + xmlEscape(clean(o.title, o.asciiNames)) + "</name>\n";
    x += "    <duration>" + std::to_string(totalFrames) + "</duration>\n";
    x += frameRateTag(o.fps, 4);
    x += "    <timecode>\n" + rate1 + "      <string>" + xmlEscape(formatTimecode(base, o.fps)) + "</string>\n      <frame>" +
         std::to_string(base) + "</frame>\n      <displayformat>" + (o.fps.drop ? "DF" : "NDF") + "</displayformat>\n    </timecode>\n";
    x += "    <media>\n      <audio>\n        <numOutputChannels>1</numOutputChannels>\n        <format>\n          <samplecharacteristics>\n"
         "            <depth>24</depth>\n            <samplerate>" + std::to_string(o.outRate) + "</samplerate>\n          </samplecharacteristics>\n        </format>\n";
    x += "        <track>\n";
    bool first = true;
    int id = 0;
    for (const auto& c : clips) {
        ++id;
        x += "          <clipitem id=\"clipitem-" + std::to_string(id) + "\">\n";
        x += "            <name>" + xmlEscape(c.name) + "</name>\n";
        x += "            <enabled>TRUE</enabled>\n";
        x += "            <duration>" + std::to_string(totalFrames) + "</duration>\n";
        x += rate2;
        x += "            <start>" + std::to_string(c.a) + "</start>\n            <end>" + std::to_string(c.b) + "</end>\n";
        x += "            <in>" + std::to_string(c.a) + "</in>\n            <out>" + std::to_string(c.b) + "</out>\n";
        if (first) {
            x += "            <file id=\"file-1\">\n              <name>" + xmlEscape(clean(o.wavFileName, false)) + "</name>\n";
            x += "              <pathurl>" + xmlEscape(fileUrl(path)) + "</pathurl>\n" + rate3;
            x += "              <duration>" + std::to_string(totalFrames) + "</duration>\n";
            x += "              <media>\n                <audio>\n                  <samplecharacteristics>\n                    <depth>24</depth>\n"
                 "                    <samplerate>" + std::to_string(o.outRate) + "</samplerate>\n                  </samplecharacteristics>\n"
                 "                  <channelcount>1</channelcount>\n                </audio>\n              </media>\n            </file>\n";
            first = false;
        } else {
            x += "            <file id=\"file-1\"/>\n";
        }
        x += "            <sourcetrack>\n              <mediatype>audio</mediatype>\n              <trackindex>1</trackindex>\n            </sourcetrack>\n";
        x += "          </clipitem>\n";
    }
    x += "        </track>\n      </audio>\n    </media>\n  </sequence>\n</xmeml>\n";
    return x;
}

std::string buildDeliveryInfo(const std::vector<Label>& labels, std::int64_t totalSamples, double srcRate, const ResolveOptions& o,
                              const std::string& appVersion) {
    const auto base = startFrames(o);
    const double seconds = srcRate > 0 ? static_cast<double>(totalSamples) / srcRate : 0.0;
    std::string t = "SUCUZINHO - ENTREGA PARA O DAVINCI RESOLVE\r\n";
    t += "Gerado pelo Sucuzinho " + appVersion + "\r\n\r\n";
    t += "AUDIO\r\n";
    t += "  Arquivo: " + o.wavFileName + "\r\n";
    t += "  Formato: WAV mono, " + std::to_string(o.outRate) + " Hz, 24 bits\r\n";
    char dur[64];
    std::snprintf(dur, sizeof dur, "%d:%05.2f", static_cast<int>(seconds / 60.0), std::fmod(seconds, 60.0));
    t += std::string("  Duracao: ") + dur + "\r\n\r\n";
    t += "LINHA DO TEMPO\r\n";
    t += "  Taxa de quadros: " + frameRateLabel(o.fps) + "\r\n";
    t += "  Inicio da gravacao: " + formatTimecode(base, o.fps) + "\r\n\r\n";
    t += "VOZES\r\n";
    int n = 0;
    for (const auto& l : labels) {
        if (!l.take)
            continue;
        ++n;
        const auto a = base + samplesToFrames(toOutSamples(l.start, srcRate, o.outRate), o.outRate, o.fps);
        const auto b = base + samplesToFrames(toOutSamples(l.end, srcRate, o.outRate), o.outRate, o.fps);
        t += "  Voz " + std::to_string(n) + (l.name.empty() ? "" : " " + clean(l.name, o.asciiNames)) + ": " + formatTimecode(a, o.fps) + " a " +
             formatTimecode(b, o.fps) + "\r\n";
    }
    if (n == 0)
        t += "  (a gravacao inteira entra como um clipe so)\r\n";
    int markers = 0;
    for (const auto& l : labels)
        markers += l.take ? 0 : 1;
    t += "\r\nMARCADORES: " + std::to_string(markers) + " (cores iguais as dos marcadores do Resolve)\r\n";
    for (int c = 0; c < kMarkerCategoryCount; ++c) {
        int count = 0;
        for (const auto& l : labels)
            count += (!l.take && l.category == c) ? 1 : 0;
        if (count > 0)
            t += "  " + std::string(kTokens[c]) + " = " + clean(markerCategory(c).name, true) + ": " + std::to_string(count) + "\r\n";
    }
    t += "\r\nCOMO IMPORTAR NO RESOLVE\r\n";
    t += "  1. Marcadores: na linha do tempo do video, Timelines > Import > Timeline Markers from EDL, e escolha o arquivo .edl.\r\n";
    t += "  2. Vozes: File > Import > Timeline, e escolha o arquivo .xml. Se pedir, aponte a pasta onde esta o WAV.\r\n";
    t += "  3. Mesma taxa de quadros: o projeto do Resolve precisa estar em " + frameRateLabel(o.fps) + ", senao as posicoes saem erradas.\r\n";
    t += "  4. Sincronismo: o inicio da gravacao fica em " + formatTimecode(base, o.fps) +
         ". Alinhe pelo som de um sinal combinado (uma palma, por exemplo) que apareca no audio do video e no WAV.\r\n";
    t += "\r\nNota: os arquivos seguem convencoes publicas de EDL e XML. Se uma cor, um nome ou uma posicao nao bater no Resolve, avise para ajustarmos.\r\n";
    return t;
}

} // namespace vc
