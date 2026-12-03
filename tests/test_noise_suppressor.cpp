#include "dsp_test_utils.h"

#include <catch2/catch_approx.hpp>
#include <vc_dsp/NoiseSuppressor.h>

#include <algorithm>

using namespace tu;

namespace {
std::vector<float> run(vc::NoiseSuppressor& ns, std::vector<float> x, int block) {
    for (std::size_t pos = 0; pos < x.size(); pos += static_cast<std::size_t>(block)) {
        const int n = static_cast<int>(std::min<std::size_t>(static_cast<std::size_t>(block), x.size() - pos));
        ns.process(x.data() + pos, n);
    }
    return x;
}
} // namespace

TEST_CASE("RNNoise: caminho de quadros/reamostragem sem a rede devolve o mesmo sinal atrasado (48, 44,1 e 96 kHz)") {
    for (const double sr : {48000.0, 44100.0, 96000.0}) {
        for (const double freq : {300.0, 1000.0, 4000.0}) {
            vc::NoiseSuppressor ns;
            ns.prepare(sr);
            ns.setNetworkBypass(true);
            const int n = static_cast<int>(sr * 1.0);
            const auto in = sine(0.5f, freq, n, sr);
            const auto out = run(ns, in, 256);
            const int d = ns.latencySamples();
            INFO("sr " << sr << " freq " << freq << " atraso " << d);
            REQUIRE(d > 0);
            REQUIRE(d < static_cast<int>(sr * 0.034)); // menos de 34 ms
            // compara com o seno atrasado (mesma fase), longe do inicio
            double err = 0, ref = 0;
            for (int i = static_cast<int>(sr * 0.3); i < n; ++i) {
                const double want = 0.5 * std::sin(2.0 * std::numbers::pi * freq * (i - d) / sr);
                err += (out[static_cast<std::size_t>(i)] - want) * (out[static_cast<std::size_t>(i)] - want);
                ref += want * want;
            }
            REQUIRE(10.0 * std::log10(err / ref + 1e-30) < -35.0); // erro 35 dB abaixo do sinal
        }
    }
}

TEST_CASE("RNNoise: intensidade 0 devolve exatamente o original atrasado") {
    vc::NoiseSuppressor ns;
    ns.prepare(48000.0);
    ns.setAmount(0.0f);
    const auto in = noise(0.3f, 48000);
    const auto out = run(ns, in, 128);
    const int d = ns.latencySamples();
    REQUIRE(d == 1440);
    for (int i = d; i < 48000; ++i)
        REQUIRE(out[static_cast<std::size_t>(i)] == Catch::Approx(in[static_cast<std::size_t>(i - d)]).margin(1e-6));
}

TEST_CASE("RNNoise: o resultado nao depende do tamanho do bloco (48 kHz e 44,1 kHz)") {
    for (const double sr : {48000.0, 44100.0}) {
        const auto in = noise(0.2f, static_cast<int>(sr), 99);
        vc::NoiseSuppressor a, b;
        a.prepare(sr);
        b.prepare(sr);
        const auto oa = run(a, in, 480);
        const auto ob = run(b, in, 77);
        REQUIRE(oa.size() == ob.size());
        for (std::size_t i = 0; i < oa.size(); ++i)
            REQUIRE(oa[i] == ob[i]);
    }
}

TEST_CASE("RNNoise: ruido de fundo continuo e muito reduzido (rede neural de verdade)") {
    for (const double sr : {48000.0, 44100.0}) {
        vc::NoiseSuppressor ns;
        ns.prepare(sr);
        const int n = static_cast<int>(sr * 3);
        const auto in = noise(0.05f, n, 7);
        const auto out = run(ns, in, 480);
        const int from = static_cast<int>(sr * 2);
        const double before = rms(in.data() + from, n - from), after = rms(out.data() + from, n - from);
        const double reductionDb = 20.0 * std::log10(before / std::max(after, 1e-9));
        INFO("taxa " << sr << " reducao " << reductionDb << " dB");
        REQUIRE(reductionDb > 12.0);
        REQUIRE(allFinite(out, 1.0f));
    }
}

// Medicao manual: VC_OPUS_FILE=fala.ogg vc_tests "[.medicao_ruido]". Mistura a fala real com ruido e mede o ganho de SNR
// (contra a fala limpa, ja alinhada pelo atraso) e o tempo de CPU por segundo de audio.
#include <vc_core/OggOpus.h>
#include <chrono>
#include <cstdio>
#include <cstdlib>
TEST_CASE("RNNoise: medicao com fala real e ruido", "[.medicao_ruido]") {
    const char* path = std::getenv("VC_OPUS_FILE");
    REQUIRE(path != nullptr);
    std::FILE* f = std::fopen(path, "rb");
    REQUIRE(f != nullptr);
    std::vector<std::uint8_t> bytes;
    std::uint8_t tmp[4096];
    for (std::size_t n; (n = std::fread(tmp, 1, sizeof tmp, f)) > 0;)
        bytes.insert(bytes.end(), tmp, tmp + n);
    std::fclose(f);
    vc::DecodedAudio speech;
    std::string error;
    REQUIRE(vc::decodeOggOpus(bytes.data(), bytes.size(), 30.0, speech, error));
    auto clean = speech.mono;
    clean.insert(clean.begin(), 48000, 0.0f); // 1 s de ruido sozinho antes da fala (a rede precisa "aprender" o fundo)
    clean.resize(clean.size() + 24000, 0.0f);
    for (const double snr : {20.0, 10.0, 5.0, 0.0}) {
        double ps = 0;
        for (float v : clean)
            ps += static_cast<double>(v) * v;
        ps /= static_cast<double>(clean.size());
        const double target = std::sqrt(ps / std::pow(10.0, snr / 10.0));
        const auto nz = noise(1.0f, static_cast<int>(clean.size()), 4242);
        const double nr = rms(nz.data(), static_cast<int>(nz.size()));
        std::vector<float> mix(clean.size());
        for (std::size_t i = 0; i < mix.size(); ++i)
            mix[i] = clean[i] + nz[i] * static_cast<float>(target / nr);
        vc::NoiseSuppressor ns;
        ns.prepare(48000.0);
        const auto t0 = std::chrono::steady_clock::now();
        const auto out = run(ns, mix, 480);
        const double secs = std::chrono::duration<double>(std::chrono::steady_clock::now() - t0).count();
        int d = ns.latencySamples();
        { // atraso real = onde a correlacao com a fala limpa e maxima (o RNNoise tem a propria sobreposicao interna)
            double best = -1e30; int bestLag = d;
            for (int lag = 0; lag < 2000; ++lag) {
                double s = 0;
                for (std::size_t i = 60000; i < 100000 && i < clean.size(); ++i) s += static_cast<double>(out[i + static_cast<std::size_t>(lag)]) * clean[i];
                if (s > best) { best = s; bestLag = lag; }
            }
            std::printf("  atraso declarado %d, atraso medido %d\n", d, bestLag);
            d = bestLag;
        }
        double eBefore = 0, eAfter = 0, eClean = 0;
        for (std::size_t i = 48000 + static_cast<std::size_t>(d); i < clean.size(); ++i) {
            const double c = clean[i - static_cast<std::size_t>(d)];
            const double n0 = mix[i - static_cast<std::size_t>(d)] - c;
            const double n1 = out[i] - c;
            eClean += c * c;
            eBefore += n0 * n0;
            eAfter += n1 * n1;
        }
        // so o trecho de ruido sozinho (1 s inicial, depois de 0,5 s de adaptacao)
        const double gapBefore = rms(mix.data() + 24000, 24000), gapAfter = rms(out.data() + 24000 + d, 24000 - d);
        std::printf("RUIDO snr_entrada=%4.0f dB  snr_saida=%5.1f dB  ganho=%+5.1f dB | so ruido: %+5.1f dB | CPU %.2f%% (%.1f ms por s)\n",
                    snr, 10 * std::log10(eClean / eAfter), 10 * std::log10(eBefore / eAfter), 20 * std::log10(gapAfter / gapBefore),
                    100.0 * secs / (static_cast<double>(clean.size()) / 48000.0), 1000.0 * secs / (static_cast<double>(clean.size()) / 48000.0));
    }
}
