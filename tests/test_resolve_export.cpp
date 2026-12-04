#include <catch2/catch_test_macros.hpp>

#include <vc_core/ResolveExport.h>

#include <algorithm>
#include <set>
#include <sstream>

using namespace vc;

namespace {
std::vector<Label> sample() {
    std::vector<Label> ls;
    Label t1; t1.take = true; t1.start = 0; t1.end = 96000;  t1.text = "1";                        // 0 a 2 s
    Label t2; t2.take = true; t2.start = 96000; t2.end = 240000; t2.text = "2"; t2.name = "Demônio"; // 2 a 5 s
    ls.push_back(t1);
    ls.push_back(t2);
    Label m1; m1.start = m1.end = 96000; m1.category = 0; m1.text = "";                            // início da voz 2, azul
    Label m2; m2.start = m2.end = 120000; m2.category = 12; m2.text = "ação | forte\nlinha";       // limão, com lixo
    ls.push_back(m1);
    ls.push_back(m2);
    return ls;
}
std::vector<std::string> lines(const std::string& s) {
    std::vector<std::string> v;
    std::stringstream ss(s);
    std::string l;
    while (std::getline(ss, l)) {
        if (!l.empty() && l.back() == '\r')
            l.pop_back();
        v.push_back(l);
    }
    return v;
}
} // namespace

TEST_CASE("Resolve: tokens de cor das 16 categorias, na ordem", "[resolve]") {
    std::set<std::string> uniq;
    for (int i = 0; i < kMarkerCategoryCount; ++i) {
        const auto t = resolveColorToken(i);
        CHECK(t.rfind("ResolveColor", 0) == 0);
        CHECK(t == std::string("ResolveColor") + markerResolveColor(i));
        uniq.insert(t);
    }
    CHECK(uniq.size() == 16);
    CHECK(resolveColorToken(0) == "ResolveColorBlue");
    CHECK(resolveColorToken(12) == "ResolveColorLemon");
    CHECK(resolveColorToken(15) == "ResolveColorCream");
}

TEST_CASE("Resolve: acentos, XML e endereço de arquivo", "[resolve]") {
    CHECK(asciiFold("Água Vermelha ação não é") == "Agua Vermelha acao nao e");
    CHECK(asciiFold("Corte / Bainha") == "Corte / Bainha");
    CHECK(asciiFold("x\xE2\x82\xAC") == "x?"); // euro: sem equivalente
    CHECK(xmlEscape("a<b>&\"c'") == "a&lt;b&gt;&amp;&quot;c&apos;");
    CHECK(fileUrl("C:\\Entrega Final\\Mestre áudio.wav") == "file:///C:/Entrega%20Final/Mestre%20%C3%A1udio.wav");
}

TEST_CASE("Resolve: EDL de marcadores tem cabeçalho, cor, nome e posições certas", "[resolve]") {
    ResolveOptions o;
    o.fps = {24, 1, false};
    const auto edl = buildMarkerEdl(sample(), 48000.0, o);
    const auto L = lines(edl);
    REQUIRE(L.size() >= 8);
    CHECK(L[0] == "TITLE: Sucuzinho_MARCADORES");
    CHECK(L[1] == "FCM: NON-DROP FRAME");
    // marcador 1: 2 s = 48 quadros = 01:00:02:00, um quadro de duração
    CHECK(L[3] == "001  001      V     C        01:00:02:00 01:00:02:01 01:00:02:00 01:00:02:01");
    CHECK(L[4] == " |C:ResolveColorBlue |M:V2 Water Power |D:1");
    // marcador 2: 2,5 s = 60 quadros = 01:00:02:12
    CHECK(L[6].rfind("002  001      V     C        01:00:02:12 01:00:02:13", 0) == 0);
    CHECK(L[7].rfind(" |C:ResolveColorLemon |M:V2 Monsters: acao / forte linha", 0) == 0);
    CHECK(L[7].find("\n") == std::string::npos);
    // a barra vertical do texto do usuário não pode quebrar os campos: só 3 separadores " |"
    CHECK(std::count(L[7].begin(), L[7].end(), '|') == 3);
    CHECK(edl.find("\r\n") != std::string::npos);
}

TEST_CASE("Resolve: EDL em 29,97 drop frame usa FCM e ponto e vírgula", "[resolve]") {
    ResolveOptions o;
    o.fps = {30000, 1001, true};
    o.startTimecode = "01:00:00;00";
    const auto edl = buildMarkerEdl(sample(), 48000.0, o);
    CHECK(edl.find("FCM: DROP FRAME") != std::string::npos);
    CHECK(edl.find("01:00:02;00") != std::string::npos);
}

TEST_CASE("Resolve: taxa da sessão diferente de 48 kHz é convertida nas posições", "[resolve]") {
    ResolveOptions o;
    o.fps = {25, 1, false};
    std::vector<Label> ls;
    Label m; m.start = m.end = 44100 * 2; m.category = 3; // 2 s a 44,1 kHz
    ls.push_back(m);
    const auto edl = buildMarkerEdl(ls, 44100.0, o);
    CHECK(edl.find("01:00:02:00") != std::string::npos);
}

TEST_CASE("Resolve: marcador de região tem duração em quadros", "[resolve]") {
    ResolveOptions o;
    std::vector<Label> ls;
    Label m; m.start = 48000; m.end = 48000 * 3; m.category = 1; // 1 s a 3 s
    ls.push_back(m);
    const auto edl = buildMarkerEdl(ls, 48000.0, o);
    CHECK(edl.find("|D:48") != std::string::npos);
    CHECK(edl.find("01:00:01:00 01:00:03:00") != std::string::npos);
}

TEST_CASE("Resolve: XML tem um clipe por voz, posições em quadros e um só arquivo", "[resolve]") {
    ResolveOptions o;
    o.fps = {24, 1, false};
    o.wavFileName = "Mestre.wav";
    o.wavAbsolutePath = "C:\\Entrega\\Mestre.wav";
    const auto xml = buildFcp7Xml(sample(), 240000, 48000.0, o);
    CHECK(xml.rfind("<?xml version=\"1.0\" encoding=\"UTF-8\"?>", 0) == 0);
    CHECK(xml.find("<xmeml version=\"4\">") != std::string::npos);
    CHECK(xml.find("<timebase>24</timebase>") != std::string::npos);
    CHECK(xml.find("<ntsc>FALSE</ntsc>") != std::string::npos);
    CHECK(xml.find("<string>01:00:00:00</string>") != std::string::npos);
    CHECK(xml.find("<frame>86400</frame>") != std::string::npos);
    CHECK(xml.find("<samplerate>48000</samplerate>") != std::string::npos);
    CHECK(xml.find("<depth>24</depth>") != std::string::npos);
    CHECK(xml.find("<channelcount>1</channelcount>") != std::string::npos);
    // duas vozes = dois clipitem; o arquivo é descrito uma vez e depois só referenciado
    std::size_t clips = 0, pos = 0;
    while ((pos = xml.find("<clipitem ", pos)) != std::string::npos) { ++clips; ++pos; }
    CHECK(clips == 2);
    CHECK(xml.find("<file id=\"file-1\">") != std::string::npos);
    CHECK(xml.find("<file id=\"file-1\"/>") != std::string::npos);
    CHECK(xml.find("<pathurl>file:///C:/Entrega/Mestre.wav</pathurl>") != std::string::npos);
    // voz 1: 0 a 2 s = 0..48; voz 2: 2 a 5 s = 48..120
    CHECK(xml.find("<start>0</start>") != std::string::npos);
    CHECK(xml.find("<end>48</end>") != std::string::npos);
    CHECK(xml.find("<start>48</start>") != std::string::npos);
    CHECK(xml.find("<end>120</end>") != std::string::npos);
    CHECK(xml.find("<name>Voz 2 Demonio</name>") != std::string::npos);
    CHECK(xml.find("<duration>120</duration>") != std::string::npos);
}

TEST_CASE("Resolve: XML bem formado (tags abrem e fecham na ordem)", "[resolve]") {
    ResolveOptions o;
    const auto xml = buildFcp7Xml(sample(), 240000, 48000.0, o);
    std::vector<std::string> stack;
    for (std::size_t i = 0; i < xml.size(); ++i) {
        if (xml[i] != '<')
            continue;
        const auto e = xml.find('>', i);
        REQUIRE(e != std::string::npos);
        auto tag = xml.substr(i + 1, e - i - 1);
        i = e;
        if (tag.empty() || tag[0] == '?' || tag[0] == '!')
            continue;
        const bool selfClose = tag.back() == '/';
        if (tag[0] == '/') {
            REQUIRE_FALSE(stack.empty());
            CHECK(stack.back() == tag.substr(1));
            stack.pop_back();
        } else if (!selfClose) {
            stack.push_back(tag.substr(0, tag.find(' ')));
        }
    }
    CHECK(stack.empty());
}

TEST_CASE("Resolve: sem vozes, a gravação inteira vira um clipe", "[resolve]") {
    ResolveOptions o;
    o.fps = {25, 1, false};
    const auto xml = buildFcp7Xml({}, 48000 * 10, 48000.0, o);
    std::size_t clips = 0, pos = 0;
    while ((pos = xml.find("<clipitem ", pos)) != std::string::npos) { ++clips; ++pos; }
    CHECK(clips == 1);
    CHECK(xml.find("<end>250</end>") != std::string::npos);
}

TEST_CASE("Resolve: 23,976 liga ntsc e soma as vozes sem deriva", "[resolve]") {
    ResolveOptions o;
    o.fps = {24000, 1001, false};
    std::vector<Label> ls;
    // 1000 vozes de 7 s: o fim de cada uma é calculado da amostra absoluta, não somando durações arredondadas
    for (int i = 0; i < 1000; ++i) {
        Label t; t.take = true; t.start = static_cast<std::int64_t>(i) * 336000; t.end = t.start + 336000; ls.push_back(t);
    }
    const auto xml = buildFcp7Xml(ls, 336000LL * 1000, 48000.0, o);
    CHECK(xml.find("<ntsc>TRUE</ntsc>") != std::string::npos);
    // 336000000 amostras = 7000 s = 167832 quadros a 23,976 (7000 * 24000 / 1001 = 167832,16)
    CHECK(xml.find("<end>167832</end>") != std::string::npos);
}

TEST_CASE("Resolve: texto de informações lista taxa, vozes, cores e passos", "[resolve]") {
    ResolveOptions o;
    o.fps = {24000, 1001, false};
    const auto t = buildDeliveryInfo(sample(), 240000, 48000.0, o, "1.2.0");
    CHECK(t.find("Sucuzinho 1.2.0") != std::string::npos);
    CHECK(t.find("23,976 fps") != std::string::npos);
    CHECK(t.find("01:00:00:00") != std::string::npos);
    CHECK(t.find("Voz 2 Demonio") != std::string::npos);
    CHECK(t.find("Blue = Water Power: 1") != std::string::npos);
    CHECK(t.find("Lemon = Monsters: 1") != std::string::npos);
    CHECK(t.find("Timeline Markers from EDL") != std::string::npos);
}
