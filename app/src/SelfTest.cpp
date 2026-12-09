#include "SelfTest.h"
#include "AudioExport.h"
#include "ClipboardImage.h"
#include "DefaultMic.h"
#include "WaveformView.h"

#include <vc_core/Recording.h>

#include <cmath>
#include <cstring>
#include <vector>

void runExportSelfTest(const juce::File& dir) {
    dir.createDirectory();
    juce::String report;
    constexpr double sr = 48000.0;
    std::vector<float> tone(static_cast<std::size_t>(sr * 2.0));
    for (std::size_t i = 0; i < tone.size(); ++i)
        tone[i] = 0.5f * std::sin(2.0f * 3.14159265f * 440.0f * static_cast<float>(i) / static_cast<float>(sr));

    juce::AudioFormatManager fm;
    fm.registerBasicFormats();
    for (const auto& f : audioexport::formats()) {
        const auto file = dir.getChildFile(juce::String("autoteste_") + juce::String(static_cast<int>(f.format)) + "." + f.ext);
        const auto st = audioexport::write(file, tone.data(), static_cast<std::int64_t>(tone.size()), sr, f.format);
        report << f.label << ": ";
        if (!st) {
            report << "ERRO ao gravar: " << juce::String::fromUTF8(st.message.c_str()) << "\n";
            continue;
        }
        std::unique_ptr<juce::AudioFormatReader> r(fm.createReaderFor(file));
        if (!r) {
            report << "gravou " << file.getSize() << " bytes, mas NAO conseguiu ler de volta\n";
            continue;
        }
        // pico do trecho central para provar que ha audio de verdade
        juce::AudioBuffer<float> b(static_cast<int>(std::max(1u, r->numChannels)), 4800);
        r->read(&b, 0, 4800, static_cast<juce::int64>(r->lengthInSamples / 2), true, true);
        report << file.getSize() << " bytes, " << juce::String(static_cast<double>(r->lengthInSamples) / r->sampleRate, 3) << " s, "
               << juce::String(r->sampleRate, 0) << " Hz, " << static_cast<int>(r->numChannels) << " canal(is), pico "
               << juce::String(b.getMagnitude(0, 4800), 3) << "\n";
    }
    dir.getChildFile("resultado.txt").replaceWithText(report);
}

void runDefaultMicSelfTest(const juce::File& dir) {
    dir.createDirectory();
    juce::String report;
    int fails = 0;
    const auto check = [&](bool ok, const juce::String& what) {
        report << (ok ? "OK    " : "FALHA ") << what << "\n";
        fails += ok ? 0 : 1;
    };
    const auto before = defaultmic::current();
    check(!before.empty(), "leu os padroes de captura: " + before.toString());
    const auto cable = defaultmic::findCableOutputId();
    check(cable.isNotEmpty(), "achou o CABLE Output ativo: " + defaultmic::friendlyName(cable));
    if (!before.empty() && cable.isNotEmpty()) {
        const bool set = defaultmic::setAll({cable, cable, cable});
        const auto during = defaultmic::current();
        check(set, "setAll(cabo) devolveu sucesso");
        check(during.console == cable && during.multimedia == cable && during.communications == cable, "os tres padroes viraram o CABLE Output");
        const bool back = defaultmic::setAll(before); // sempre devolve, mesmo se a conferencia acima falhou
        const auto after = defaultmic::current();
        check(back, "setAll(original) devolveu sucesso");
        check(after.console == before.console && after.multimedia == before.multimedia && after.communications == before.communications,
              "os tres padroes voltaram ao original: " + defaultmic::friendlyName(after.console));
    }
    report << "\nResultado: " << (fails == 0 ? "tudo certo" : juce::String(fails) + " falha(s)") << "\n";
    dir.getChildFile("resultado_padrao.txt").replaceWithText(report);
}

void runDefaultMicRead(const juce::File& dir) {
    dir.createDirectory();
    const auto s = defaultmic::current();
    dir.getChildFile("padrao_atual.txt").replaceWithText("console: " + defaultmic::friendlyName(s.console) + "\nmultimedia: " + defaultmic::friendlyName(s.multimedia) +
                                                         "\ncomunicacao: " + defaultmic::friendlyName(s.communications) + "\n");
}

void runDefaultMicSet(const juce::String& namePrefix) {
    // Um nome para os três papéis, ou três nomes separados por "|" (console|multimídia|comunicação).
    const auto parts = juce::StringArray::fromTokens(namePrefix, "|", "");
    const auto id = [&](int i) { return defaultmic::findCaptureId(parts[juce::jmin(i, parts.size() - 1)]); };
    if (!parts.isEmpty())
        defaultmic::setAll({id(0), id(1), id(2)});
}

void runPasteSelfTest(const juce::File& dir) {
    dir.createDirectory();
    juce::String report;
    int fails = 0;
    const auto check = [&](bool ok, const juce::String& what) {
        report << (ok ? "OK    " : "FALHA ") << what << "\n";
        fails += ok ? 0 : 1;
    };
    // DIB 3x2 (largura 3, altura 2): 3 pixels por linha. Cores (R,G,B): linha de cima vermelho, verde, azul; linha de baixo branco, preto, cinza.
    const auto build = [](int bpp, bool topDown) {
        const int w = 3, h = 2, stride = ((w * bpp + 31) / 32) * 4;
        std::vector<unsigned char> d(40 + static_cast<std::size_t>(stride * h), 0);
        const auto put32 = [&](std::size_t at, std::int32_t v) { std::memcpy(d.data() + at, &v, 4); };
        put32(0, 40);
        put32(4, w);
        put32(8, topDown ? -h : h);
        d[12] = 1;
        d[14] = static_cast<unsigned char>(bpp);
        const unsigned char rows[2][3][3] = {{{255, 0, 0}, {0, 255, 0}, {0, 0, 255}}, {{255, 255, 255}, {0, 0, 0}, {128, 128, 128}}};
        for (int y = 0; y < h; ++y)
            for (int x = 0; x < w; ++x) {
                const int storedRow = topDown ? y : h - 1 - y;
                unsigned char* px = d.data() + 40 + static_cast<std::size_t>(storedRow * stride + x * (bpp / 8));
                px[0] = rows[y][x][2];
                px[1] = rows[y][x][1];
                px[2] = rows[y][x][0];
            }
        return d;
    };
    for (const int bpp : {24, 32})
        for (const bool top : {false, true}) {
            const auto d = build(bpp, top);
            const auto img = clipboardimage::decodeDib(d.data(), d.size());
            const juce::String name = juce::String(bpp) + " bits, " + (top ? "de cima para baixo" : "de baixo para cima");
            check(img.isValid() && img.getWidth() == 3 && img.getHeight() == 2, "bitmap " + name + ": tamanho 3x2");
            if (img.isValid() && img.getWidth() == 3 && img.getHeight() == 2)
                check(img.getPixelAt(0, 0) == juce::Colour(255, 0, 0) && img.getPixelAt(1, 0) == juce::Colour(0, 255, 0) &&
                          img.getPixelAt(2, 0) == juce::Colour(0, 0, 255) && img.getPixelAt(0, 1) == juce::Colour(255, 255, 255) &&
                          img.getPixelAt(1, 1) == juce::Colour(0, 0, 0) && img.getPixelAt(2, 1) == juce::Colour(128, 128, 128),
                      "bitmap " + name + ": cores certas e linhas na ordem certa");
        }
    auto bad = build(24, false);
    bad.resize(bad.size() - 4); // truncado: não pode ler fora do buffer
    check(!clipboardimage::decodeDib(bad.data(), bad.size()).isValid(), "bitmap truncado é recusado");
    check(!clipboardimage::decodeDib(bad.data(), 10).isValid(), "buffer menor que o cabeçalho é recusado");
    // PNG quadrado: imagem larga 600x300 vira 256x256 (recorte central), dentro do limite de 2 MB da biblioteca
    juce::Image wide(juce::Image::RGB, 600, 300, true);
    {
        juce::Graphics g(wide);
        g.fillAll(juce::Colours::red);
        g.setColour(juce::Colours::blue);
        g.fillRect(150, 0, 300, 300);
    }
    const auto png = dir.getChildFile("colada.png");
    check(clipboardimage::saveSquarePng(wide, png), "grava o PNG quadrado");
    const auto back = juce::ImageFileFormat::loadFrom(png);
    check(back.isValid() && back.getWidth() == 256 && back.getHeight() == 256, "PNG lido de volta tem 256x256");
    check(back.isValid() && back.getPixelAt(128, 128) == juce::Colours::blue && png.getSize() < 2 * 1024 * 1024, "recorte pegou o centro (azul) e o arquivo cabe em 2 MB");
    report << (fails == 0 ? "\nTUDO OK\n" : "\nHA FALHAS: " + juce::String(fails) + "\n");
    dir.getChildFile("resultado_colar.txt").replaceWithText(report);
}

namespace {
juce::MouseEvent synthEvent(juce::Component& c, juce::Point<float> p, bool right, bool dragged = false, juce::Point<float> downPos = {-1.0f, -1.0f}) {
    if (downPos.x < 0)
        downPos = p;
    const auto mods = juce::ModifierKeys(right ? juce::ModifierKeys::rightButtonModifier : juce::ModifierKeys::leftButtonModifier);
    return juce::MouseEvent(juce::Desktop::getInstance().getMainMouseSource(), p, mods, 1.0f, 0.0f, 0.0f, 0.0f, 0.0f, &c, &c, juce::Time::getCurrentTime(), downPos,
                            juce::Time::getCurrentTime(), 1, dragged);
}
} // namespace

void runWaveSelfTest(const juce::File& dir) {
    dir.createDirectory();
    juce::String report;
    int fails = 0;
    const auto check = [&](bool ok, const juce::String& what) {
        report << (ok ? "OK    " : "FALHA ") << what << "\n";
        fails += ok ? 0 : 1;
    };
    vc::Recording rec(48000.0);
    for (int k = 0; k < 3; ++k) {
        const auto s = rec.beginTake();
        std::vector<float> v(48000, 0.2f);
        rec.append(v.data(), 48000);
        rec.endTake(s);
    }
    rec.clearHistory();
    WaveformView view(rec);
    OverviewStrip strip(rec, view);
    view.setBounds(0, 0, 1000, 420);
    strip.setBounds(0, 430, 1000, 48);
    view.modelChanged();
    view.zoomAll();

    int clickedVoice = -1;
    view.onVoiceClicked = [&](int i) { clickedVoice = i; };
    std::int64_t menuFrame = -1;
    view.onWaveMenu = [&](std::int64_t f, juce::Point<int>) { menuFrame = f; };
    struct HandleHit { HandleKind k = HandleKind::None; int voice = -1; double value = 0; int count = 0; } hit;
    view.onHandleEdit = [&](HandleKind k, int v, double val) { hit = {k, v, val, hit.count + 1}; };
    const auto click = [&](juce::Point<float> p, bool right = false) {
        view.mouseDown(synthEvent(view, p, right));
        view.mouseUp(synthEvent(view, p, right));
    };
    const auto drag = [&](juce::Point<float> a, juce::Point<float> b) {
        view.mouseDown(synthEvent(view, a, false));
        view.mouseDrag(synthEvent(view, b, false, true, a));
        view.mouseUp(synthEvent(view, b, false, true, a));
    };

    click({500.0f, 250.0f});
    const auto takes = rec.takes();
    check(clickedVoice == 1, "clique no meio da onda escolhe a voz 2 (índice " + juce::String(clickedVoice) + ")");
    check(view.hasSelection() && view.selStart() == takes[1].start && view.selEnd() == takes[1].end, "a seleção é exatamente a voz 2");
    check(view.cursor() > takes[1].start && view.cursor() < takes[1].end, "o cursor fica onde se clicou, dentro da voz");

    menuFrame = -1;
    click({500.0f, 250.0f}, true);
    check(menuFrame >= takes[1].start && menuFrame < takes[1].end, "botão direito avisa uma amostra dentro da voz 2");
    check(view.selStart() == takes[1].start && view.selEnd() == takes[1].end, "botão direito não mexe na seleção");

    // alças: acha cada uma varrendo a faixa de cima (fades) e a altura (volume); mouseDown na alça + arrasto devolve o valor
    const auto find = [&](HandleKind want, bool vertical, float fixed, float from, float to, float dx, float dy) {
        hit = {};
        for (float v = from; v < to; v += 2.0f) {
            click({500.0f, 250.0f}); // reseleciona a voz 2
            const juce::Point<float> a = vertical ? juce::Point<float>(fixed, v) : juce::Point<float>(v, fixed);
            hit = {};
            drag(a, {a.x + dx, a.y + dy});
            if (hit.k == want)
                return true;
        }
        return false;
    };
    check(find(HandleKind::FadeIn, false, 64.0f, 330.0f, 420.0f, 40.0f, 0.0f), "alça de fade in encontrada e arrastada");
    check(hit.voice == 1 && hit.value > 0, "fade in devolve a voz 2 e um comprimento maior que zero (" + juce::String(hit.value, 0) + " amostras)");
    check(find(HandleKind::FadeOut, false, 64.0f, 580.0f, 680.0f, -40.0f, 0.0f), "alça de fade out encontrada e arrastada");
    check(hit.voice == 1 && hit.value > 0, "fade out devolve a voz 2 e um comprimento maior que zero (" + juce::String(hit.value, 0) + " amostras)");
    check(find(HandleKind::Gain, true, 500.0f, 80.0f, 200.0f, 0.0f, -30.0f), "alça de volume encontrada e arrastada");
    check(hit.voice == 1 && std::abs(hit.value - 10.0) < 0.6, "arrastar 30 px para cima soma cerca de 10 dB (" + juce::String(hit.value, 2) + ")");

    // visão geral: clique no fim leva a janela; arrasto fora da janela seleciona
    view.zoomBy(4.0, 0);
    const auto before = view.viewStart();
    strip.mouseDown(synthEvent(strip, {900.0f, 24.0f}, false));
    strip.mouseUp(synthEvent(strip, {900.0f, 24.0f}, false));
    check(view.viewStart() > before, "clique na visão geral leva a onda para perto do fim");
    view.clearSelection();
    strip.mouseDown(synthEvent(strip, {100.0f, 24.0f}, false));
    strip.mouseDrag(synthEvent(strip, {250.0f, 24.0f}, false, true, {100.0f, 24.0f}));
    strip.mouseUp(synthEvent(strip, {250.0f, 24.0f}, false, true, {100.0f, 24.0f}));
    check(view.hasSelection() && view.selEnd() > view.selStart(), "arrastar fora da janela da visão geral cria uma seleção");

    report << (fails == 0 ? "\nTUDO OK\n" : "\nHA FALHAS: " + juce::String(fails) + "\n");
    dir.getChildFile("resultado_onda.txt").replaceWithText(report);
}

// ---- gravação longa -------------------------------------------------------------------------------------------------
#include "AudioEngine.h"

#define NOMINMAX
#include <windows.h>
#include <psapi.h>

namespace {
std::size_t workingSetBytes() {
    PROCESS_MEMORY_COUNTERS pmc{};
    pmc.cb = sizeof(pmc);
    return GetProcessMemoryInfo(GetCurrentProcess(), &pmc, sizeof(pmc)) ? pmc.WorkingSetSize : 0;
}
} // namespace

LongRecordingSelfTest::LongRecordingSelfTest(AudioEngine& engine, double minutes, const juce::File& report, std::function<void()> done)
    : e_(engine), seconds_(minutes * 60.0), report_(report), done_(std::move(done)) {
    report_.replaceWithText(juce::String::fromUTF8("Autoteste de gravação longa: ") + juce::String(minutes, 1) + " min\nInício: " + juce::Time::getCurrentTime().toString(true, true) + "\n");
    tStart_ = juce::Time::getMillisecondCounterHiRes() / 1000.0;
    startTimer(50);
}

LongRecordingSelfTest::~LongRecordingSelfTest() { stopTimer(); }

void LongRecordingSelfTest::drain() {
    std::vector<float> tmp(16384);
    for (;;) {
        const auto n = e_.recordBuffer().read(tmp.data(), tmp.size(), &lost_);
        if (n == 0)
            break;
        for (std::size_t i = 0; i < n; ++i)
            peak_ = std::max(peak_, std::abs(tmp[i]));
        all_.insert(all_.end(), tmp.begin(), tmp.begin() + static_cast<std::ptrdiff_t>(n));
        if (raw_)
            raw_->write(tmp.data(), n * sizeof(float));
        frames_ += n;
    }
    if (raw_)
        raw_->flush();
    peakMem_ = std::max(peakMem_, workingSetBytes());
}

void LongRecordingSelfTest::finish(const juce::String& verdict) {
    stopTimer();
    e_.stopLongRecording();
    drain();
    const double wall = juce::Time::getMillisecondCounterHiRes() / 1000.0 - t0_;
    const double got = rate_ > 0 ? static_cast<double>(frames_) / rate_ : 0.0;
    juce::String r = report_.loadFileAsString();
    r << "Fim: " << juce::Time::getCurrentTime().toString(true, true) << "\n"
      << "Veredito: " << verdict << "\n"
      << "Taxa: " << juce::String(rate_, 0) << " Hz\n"
      << "Tempo real medido: " << juce::String(wall, 2) << " s\n"
      << "Áudio recebido: " << juce::String(got, 2) << " s (" << juce::String(static_cast<juce::int64>(frames_)) << " amostras)\n"
      << "Diferença (áudio - relógio): " << juce::String(got - wall, 3) << " s\n"
      << "Amostras perdidas pela fila: " << juce::String(static_cast<juce::int64>(lost_)) << "\n"
      << "Pico do sinal: " << juce::String(juce::Decibels::gainToDecibels(std::max(peak_, 1.0e-5f)), 1) << " dBFS\n"
      << "Memória máxima do processo: " << juce::String(static_cast<double>(peakMem_) / 1048576.0, 0) << " MB\n"
      << "Arquivo de recuperação: " << juce::File::descriptionOfSizeInBytes(rawFile_.getSize()) << "\n";
    report_.replaceWithText(r);
    raw_.reset();
    rawFile_.deleteFile();
    if (done_)
        done_();
}

void LongRecordingSelfTest::timerCallback() {
    const double now = juce::Time::getMillisecondCounterHiRes() / 1000.0;
    if (phase_ == 0) { // espera o áudio abrir
        if (e_.status().running && e_.startLongRecording(AudioEngine::kRecOutput)) {
            rate_ = e_.sampleRate();
            rawFile_ = juce::File::getSpecialLocation(juce::File::tempDirectory).getChildFile("sucuzinho_autoteste_longa.f32");
            raw_ = std::make_unique<juce::FileOutputStream>(rawFile_);
            if (raw_->openedOk())
                raw_->setPosition(0), raw_->truncate();
            all_.reserve(static_cast<std::size_t>(seconds_ * rate_ * 1.02) + 1024);
            t0_ = now;
            phase_ = 1;
        } else if (now - tStart_ > 60.0) {
            finish("FALHOU: o áudio não abriu em 60 s");
        }
        return;
    }
    drain();
    if (std::abs(e_.sampleRate() - rate_) > 0.5) {
        finish("INTERROMPIDO: a taxa do dispositivo mudou");
        return;
    }
    const double el = now - t0_;
    if (el >= nextLog_) {
        report_.appendText("  " + juce::String(static_cast<int>(el / 60.0)) + " min: recebido " +
                           juce::String(static_cast<double>(frames_) / rate_, 1) + " s, perdidas " + juce::String(static_cast<juce::int64>(lost_)) +
                           ", memória " + juce::String(static_cast<double>(workingSetBytes()) / 1048576.0, 0) + " MB\n");
        nextLog_ += 300.0;
    }
    if (el >= seconds_)
        finish(lost_ == 0 ? "OK: nenhuma amostra perdida" : "ATENÇÃO: houve perdas");
}
