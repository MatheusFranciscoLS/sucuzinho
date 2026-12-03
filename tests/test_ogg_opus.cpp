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
