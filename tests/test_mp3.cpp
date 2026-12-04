#include <vc_core/Mp3Encoder.h>

#include <catch2/catch_test_macros.hpp>

#include <cmath>
#include <fstream>

using namespace vc;

namespace {
struct Tmp {
    std::filesystem::path p = std::filesystem::temp_directory_path() / ("vc_mp3_" + generateId() + ".mp3");
    ~Tmp() {
        std::error_code ec;
        std::filesystem::remove(p, ec);
    }
};
std::vector<float> tone(double sr, double sec) {
    std::vector<float> v(static_cast<std::size_t>(sr * sec));
    for (std::size_t i = 0; i < v.size(); ++i)
        v[i] = 0.4f * std::sin(2.0f * 3.14159265f * 440.0f * static_cast<float>(i) / static_cast<float>(sr));
    return v;
}
// Procura um quadro MPEG de camada III: 0xFFEx/0xFFFx com bits de camada = 01.
bool hasMpegSync(const std::string& d) {
    for (std::size_t i = 0; i + 4 < d.size(); ++i)
        if (static_cast<unsigned char>(d[i]) == 0xFF && (static_cast<unsigned char>(d[i + 1]) & 0xE6) == 0xE2)
            return true;
    return false;
}
} // namespace

#ifdef _WIN32
TEST_CASE("MP3: codifica um tom (48 kHz e 44,1 kHz) com tamanho coerente com o bitrate") {
    for (double sr : {48000.0, 44100.0}) {
        Tmp f;
        const auto x = tone(sr, 3.0);
        const auto st = encodeMp3(f.p, x.data(), static_cast<std::int64_t>(x.size()), sr, 128);
        INFO(st.message);
        REQUIRE(st);
        const auto data = readFile(f.p, 8u << 20);
        REQUIRE(data.has_value());
        REQUIRE(hasMpegSync(*data));
        // 3 s a 128 kbps = ~48 kB (o codificador pode usar estéreo duplicado, mantendo o mesmo bitrate)
        REQUIRE(data->size() > 40000);
        REQUIRE(data->size() < 62000);
    }
}

TEST_CASE("MP3: taxa fora do comum (22,05 kHz) e entrada vazia") {
    Tmp f;
    const auto x = tone(22050.0, 2.0);
    REQUIRE(encodeMp3(f.p, x.data(), static_cast<std::int64_t>(x.size()), 22050.0, 128));
    REQUIRE(std::filesystem::file_size(f.p) > 20000);
    REQUIRE_FALSE(encodeMp3(f.p, x.data(), 0, 48000.0));
}
#endif
