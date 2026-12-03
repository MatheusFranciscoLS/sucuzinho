#include "dsp_test_utils.h"

#include <catch2/catch_approx.hpp>
#include <opus.h>
#include <vc_core/OggOpus.h>

#include <cstdio>
#include <cstdlib>
#include <cstring>

using namespace tu;

namespace {
void put32(std::vector<std::uint8_t>& v, std::uint32_t x) {
    for (int i = 0; i < 4; ++i)
        v.push_back(static_cast<std::uint8_t>(x >> (8 * i)));
}

// Escreve uma página OGG com um único pacote (CRC zerado: o decodificador do app não confere).
void page(std::vector<std::uint8_t>& out, const std::vector<std::uint8_t>& pkt, std::int64_t granule, std::uint8_t type,
          std::uint32_t seq) {
    out.insert(out.end(), {'O', 'g', 'g', 'S', 0, type});
    put32(out, static_cast<std::uint32_t>(granule & 0xffffffff));
    put32(out, static_cast<std::uint32_t>(granule >> 32));
    put32(out, 1234);
    put32(out, seq);
    put32(out, 0);
    std::vector<std::uint8_t> segs;
    std::size_t left = pkt.size();
    while (left >= 255) {
        segs.push_back(255);
        left -= 255;
    }
    segs.push_back(static_cast<std::uint8_t>(left));
    out.push_back(static_cast<std::uint8_t>(segs.size()));
    out.insert(out.end(), segs.begin(), segs.end());
    out.insert(out.end(), pkt.begin(), pkt.end());
}

// Codifica `seconds` de um seno de 440 Hz (amplitude 0,5) em OGG Opus mono.
std::vector<std::uint8_t> makeOggOpus(double seconds) {
    int err = 0;
    OpusEncoder* enc = opus_encoder_create(48000, 1, OPUS_APPLICATION_AUDIO, &err);
    REQUIRE(err == OPUS_OK);
    opus_int32 preSkip = 0;
    opus_encoder_ctl(enc, OPUS_GET_LOOKAHEAD(&preSkip));

    std::vector<std::uint8_t> out;
    std::vector<std::uint8_t> head = {'O', 'p', 'u', 's', 'H', 'e', 'a', 'd', 1, 1};
    head.push_back(static_cast<std::uint8_t>(preSkip & 0xff));
    head.push_back(static_cast<std::uint8_t>(preSkip >> 8));
    for (int i = 0; i < 4; ++i)
        head.push_back(static_cast<std::uint8_t>((48000 >> (8 * i)) & 0xff));
    head.insert(head.end(), {0, 0, 0});
    page(out, head, 0, 0x02, 0);
    page(out, {'O', 'p', 'u', 's', 'T', 'a', 'g', 's', 0, 0, 0, 0, 0, 0, 0, 0}, 0, 0, 1);

    const int total = static_cast<int>(seconds * 48000);
    const int frame = 960; // 20 ms
    std::vector<float> in(static_cast<std::size_t>(frame));
    std::vector<std::uint8_t> buf(4000);
    std::int64_t sent = 0;
    std::uint32_t seq = 2;
    const int encodeUntil = total + preSkip; // o codec atrasa 'preSkip' amostras: manda silêncio extra para sair tudo
    for (int pos = 0; pos < encodeUntil; pos += frame) {
        for (int i = 0; i < frame; ++i) {
            const int n = pos + i;
            in[static_cast<std::size_t>(i)] =
                n < total ? 0.5f * static_cast<float>(std::sin(2.0 * std::numbers::pi * 440.0 * n / 48000.0)) : 0.0f;
        }
        const int len = opus_encode_float(enc, in.data(), frame, buf.data(), static_cast<opus_int32>(buf.size()));
        REQUIRE(len > 0);
        sent += frame;
        const bool last = pos + frame >= encodeUntil;
        page(out, std::vector<std::uint8_t>(buf.begin(), buf.begin() + len),
             last ? static_cast<std::int64_t>(total) + preSkip : sent, last ? 0x04 : 0, seq++);
    }
    opus_encoder_destroy(enc);
    return out;
}
} // namespace

TEST_CASE("OggOpus: decodifica um arquivo Opus real (codificado com libopus) com duracao e nivel certos") {
    const auto file = makeOggOpus(1.0);
    REQUIRE(vc::looksLikeOggOpus(file.data(), file.size()));
    vc::DecodedAudio audio;
    std::string error;
    REQUIRE(vc::decodeOggOpus(file.data(), file.size(), 30.0, audio, error));
    REQUIRE(audio.sampleRate == 48000.0);
    REQUIRE(std::abs(static_cast<int>(audio.mono.size()) - 48000) <= 1);
    // seno de amplitude 0,5 => rms ~0,354 (o codec perde pouco); olha o meio, longe das pontas
    const double level = rms(audio.mono.data() + 12000, 24000);
    INFO("rms " << level);
    REQUIRE(level == Catch::Approx(0.354).margin(0.03));
}

TEST_CASE("OggOpus: arquivos invalidos sao recusados sem travar") {
    vc::DecodedAudio audio;
    std::string error;
    const std::vector<std::uint8_t> junk(200, 0x41);
    REQUIRE_FALSE(vc::looksLikeOggOpus(junk.data(), junk.size()));
    REQUIRE_FALSE(vc::decodeOggOpus(junk.data(), junk.size(), 30.0, audio, error));
    REQUIRE_FALSE(error.empty());

    auto file = makeOggOpus(0.5);
    file.resize(file.size() / 2); // cortado no meio
    REQUIRE_FALSE(vc::decodeOggOpus(file.data(), file.size(), 30.0, audio, error));

    const auto ok = makeOggOpus(2.0);
    REQUIRE_FALSE(vc::decodeOggOpus(ok.data(), ok.size(), 1.0, audio, error)); // passa do limite de duracao
    REQUIRE(error.find("longo demais") != std::string::npos);
}

// Manual (nao roda por padrao): VC_OPUS_FILE=caminho vc_tests "[.arquivo]" mostra duracao e nivel de um arquivo real.
TEST_CASE("OggOpus: arquivo real informado em VC_OPUS_FILE", "[.arquivo]") {
    const char* path = std::getenv("VC_OPUS_FILE");
    REQUIRE(path != nullptr);
    std::FILE* f = std::fopen(path, "rb");
    REQUIRE(f != nullptr);
    std::vector<std::uint8_t> bytes;
    std::uint8_t tmp[4096];
    for (std::size_t n; (n = std::fread(tmp, 1, sizeof tmp, f)) > 0;)
        bytes.insert(bytes.end(), tmp, tmp + n);
    std::fclose(f);
    vc::DecodedAudio audio;
    std::string error;
    const bool ok = vc::decodeOggOpus(bytes.data(), bytes.size(), 30.0, audio, error);
    std::printf("ARQUIVO ok=%d erro=[%s] amostras=%zu duracao=%.3f s rms=%.4f\n", ok, error.c_str(), audio.mono.size(),
                audio.mono.size() / audio.sampleRate, audio.mono.empty() ? 0.0 : rms(audio.mono.data(), static_cast<int>(audio.mono.size())));
    REQUIRE(ok);
}

// ---- Medicao manual de inteligibilidade (nao roda por padrao) ----
// VC_OPUS_FILE=fala.ogg [VC_PRESETS=id1,id2] vc_tests "[.inteligibilidade]"
// Nota 0..1 parecida com STOI simplificado: correlacao entre os envelopes de 5 faixas de frequencia (200 Hz-7 kHz) da fala
// original e do resultado do preset (alinhados pelo atraso). Perto de 1 = o ritmo/silabas de cada faixa se preservam.
// NAO substitui ouvir: so compara presets entre si com a mesma fala.
#include <vc_core/FactoryPresets.h>
#include <vc_core/PresetApply.h>
#include <vc_dsp/EffectChain.h>
#include <sstream>

namespace {
struct Bq {
    double b0, b1, b2, a1, a2, z1 = 0, z2 = 0;
    Bq(double f, double q) {
        const double w = 2 * std::numbers::pi * f / 48000.0, al = std::sin(w) / (2 * q), a0 = 1 + al;
        b0 = al / a0; b1 = 0; b2 = -al / a0; a1 = -2 * std::cos(w) / a0; a2 = (1 - al) / a0;
    }
    double run(double x) { const double y = b0 * x + z1; z1 = b1 * x - a1 * y + z2; z2 = b2 * x - a2 * y; return y; }
};
std::vector<std::vector<double>> bandEnvelopes(const std::vector<float>& x) {
    const double lo[] = {200, 500, 1000, 2000, 4000}, hi[] = {500, 1000, 2000, 4000, 7000};
    std::vector<std::vector<double>> out;
    for (int b = 0; b < 5; ++b) {
        const double fc = std::sqrt(lo[b] * hi[b]), q = fc / (hi[b] - lo[b]);
        Bq f1(fc, q), f2(fc, q);
        std::vector<double> env;
        double lp = 0;
        const double k = 1.0 - std::exp(-2 * std::numbers::pi * 30.0 / 48000.0);
        for (std::size_t i = 0; i < x.size(); ++i) {
            lp += k * (std::abs(f2.run(f1.run(x[i]))) - lp);
            if (i % 48 == 0) env.push_back(lp);
        }
        out.push_back(std::move(env));
    }
    return out;
}
double corr(const std::vector<double>& a, const std::vector<double>& b, int lag, std::size_t from, std::size_t to) {
    double sa = 0, sb = 0, saa = 0, sbb = 0, sab = 0; int n = 0;
    for (std::size_t i = from; i < to; ++i) {
        const long j = static_cast<long>(i) + lag;
        if (j < 0 || j >= static_cast<long>(b.size())) continue;
        const double x = a[i], y = b[static_cast<std::size_t>(j)];
        sa += x; sb += y; saa += x * x; sbb += y * y; sab += x * y; ++n;
    }
    const double cov = sab - sa * sb / n, va = saa - sa * sa / n, vb = sbb - sb * sb / n;
    return cov / std::sqrt(va * vb + 1e-30);
}
}

TEST_CASE("Inteligibilidade: nota por preset com a fala de VC_OPUS_FILE", "[.inteligibilidade]") {
    const char* path = std::getenv("VC_OPUS_FILE");
    REQUIRE(path != nullptr);
    std::FILE* f = std::fopen(path, "rb");
    REQUIRE(f != nullptr);
    std::vector<std::uint8_t> bytes; std::uint8_t tmp[4096];
    for (std::size_t n; (n = std::fread(tmp, 1, sizeof tmp, f)) > 0;) bytes.insert(bytes.end(), tmp, tmp + n);
    std::fclose(f);
    vc::DecodedAudio speech; std::string error;
    REQUIRE(vc::decodeOggOpus(bytes.data(), bytes.size(), 30.0, speech, error));
    auto in = speech.mono;
    in.resize(in.size() + 48000, 0.0f); // cauda de silencio para pegar o atraso/eco
    const auto envIn = bandEnvelopes(in);
    std::string want = std::getenv("VC_PRESETS") ? std::getenv("VC_PRESETS") : "";
    for (const auto& p : vc::factoryPresets()) {
        if (!want.empty() && want.find(p.id) == std::string::npos) continue;
        vc::EffectChain chain; chain.prepare({tu::kSr, 480, 1}); vc::applyPreset(p, chain);
        auto x = in;
        for (std::size_t pos = 0; pos < x.size(); pos += 480) {
            const int n = static_cast<int>(std::min<std::size_t>(480, x.size() - pos));
            float* ch[1] = {x.data() + pos}; chain.process(ch, 1, n);
        }
        const auto envOut = bandEnvelopes(x);
        double best = -2; int bestLag = 0;
        for (int lag = 0; lag <= 150; ++lag) { // em ms (1 ponto = 1 ms)
            double s = 0; for (int b = 0; b < 5; ++b) s += corr(envIn[static_cast<std::size_t>(b)], envOut[static_cast<std::size_t>(b)], lag, 100, 2400);
            if (s / 5 > best) { best = s / 5; bestLag = lag; }
        }
        std::printf("INTEL %-34s nota %.3f (atraso %d ms)  %s | faixas dB vs original:", p.id.c_str(), best, bestLag, p.name.c_str());
        for (int b = 0; b < 5; ++b) {
            double ei = 0, eo = 0;
            for (double v : envIn[static_cast<std::size_t>(b)]) ei += v * v;
            for (double v : envOut[static_cast<std::size_t>(b)]) eo += v * v;
            std::printf(" %+.1f", 10 * std::log10((eo + 1e-12) / (ei + 1e-12)));
        }
        std::printf("\n");
    }
}
