// Ferramenta manual (nao roda por padrao): processa uma fala com TODOS os presets de fabrica e grava WAVs para analise.
//   VC_IN=fala.wav (PCM16 mono 48 kHz) ou fala.ogg (Opus)   VC_OUT=pasta   [VC_PRESETS=id1,id2]
//   vc_tests "[.renderizar]"
// O resultado passa pelo mesmo limitador de saida do app (-1 dBFS). Serve para medir inteligibilidade com um reconhecedor
// de fala (docs/testes.md); NAO substitui ouvir.
#include "dsp_test_utils.h"

#include <vc_core/FactoryPresets.h>
#include <vc_core/OggOpus.h>
#include <vc_core/PresetApply.h>
#include <vc_dsp/EffectChain.h>
#include <vc_dsp/Limiter.h>

#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <string>

namespace {
std::vector<std::uint8_t> readAll(const std::string& path) {
    std::vector<std::uint8_t> b;
    if (std::FILE* f = std::fopen(path.c_str(), "rb")) {
        std::uint8_t tmp[4096];
        for (std::size_t n; (n = std::fread(tmp, 1, sizeof tmp, f)) > 0;)
            b.insert(b.end(), tmp, tmp + n);
        std::fclose(f);
    }
    return b;
}
std::uint32_t u32(const std::uint8_t* p) { return p[0] | (p[1] << 8) | (p[2] << 16) | (static_cast<std::uint32_t>(p[3]) << 24); }

std::vector<float> loadWav16(const std::vector<std::uint8_t>& b) {
    std::vector<float> out;
    std::size_t pos = 12;
    while (pos + 8 <= b.size()) {
        const auto size = u32(&b[pos + 4]);
        if (std::memcmp(&b[pos], "data", 4) == 0) {
            const std::size_t n = std::min<std::size_t>(size, b.size() - pos - 8) / 2;
            for (std::size_t i = 0; i < n; ++i)
                out.push_back(static_cast<std::int16_t>(b[pos + 8 + 2 * i] | (b[pos + 9 + 2 * i] << 8)) / 32768.0f);
            break;
        }
        pos += 8 + size + (size & 1);
    }
    return out;
}

void saveWav16(const std::string& path, const std::vector<float>& x) {
    std::vector<std::uint8_t> h(44);
    const std::uint32_t dataBytes = static_cast<std::uint32_t>(x.size() * 2);
    const auto put = [&](int off, std::uint32_t v, int n) { for (int i = 0; i < n; ++i) h[static_cast<std::size_t>(off + i)] = static_cast<std::uint8_t>(v >> (8 * i)); };
    std::memcpy(&h[0], "RIFF", 4); put(4, 36 + dataBytes, 4); std::memcpy(&h[8], "WAVEfmt ", 8); put(16, 16, 4); put(20, 1, 2);
    put(22, 1, 2); put(24, 48000, 4); put(28, 96000, 4); put(32, 2, 2); put(34, 16, 2); std::memcpy(&h[36], "data", 4); put(40, dataBytes, 4);
    if (std::FILE* f = std::fopen(path.c_str(), "wb")) {
        std::fwrite(h.data(), 1, h.size(), f);
        for (float v : x) {
            const auto s = static_cast<std::int16_t>(std::lround(std::clamp(v, -1.0f, 1.0f) * 32767.0f));
            std::fwrite(&s, 2, 1, f);
        }
        std::fclose(f);
    }
}
} // namespace

TEST_CASE("Renderizar: todos os presets sobre VC_IN para VC_OUT", "[.renderizar]") {
    const char* inPath = std::getenv("VC_IN");
    const char* outDir = std::getenv("VC_OUT");
    REQUIRE(inPath != nullptr);
    REQUIRE(outDir != nullptr);
    std::filesystem::create_directories(outDir);
    const auto bytes = readAll(inPath);
    REQUIRE_FALSE(bytes.empty());
    std::vector<float> in;
    const std::string ip = inPath;
    if (ip.size() > 4 && (ip.substr(ip.size() - 4) == ".ogg" || ip.substr(ip.size() - 5) == ".opus")) {
        vc::DecodedAudio a;
        std::string err;
        REQUIRE(vc::decodeOggOpus(bytes.data(), bytes.size(), 60.0, a, err));
        in = a.mono;
        const double r = tu::rms(in.data(), static_cast<int>(in.size()));
        for (auto& v : in) v *= static_cast<float>(0.08 / r); // nivel de fala de microfone
        in.insert(in.begin(), 24000, 0.0f);
        in.resize(in.size() + 48000, 0.0f);
    } else {
        in = loadWav16(bytes);
    }
    REQUIRE_FALSE(in.empty());
    const std::string want = std::getenv("VC_PRESETS") ? std::getenv("VC_PRESETS") : "";
    saveWav16((std::filesystem::path(outDir) / "_original.wav").string(), in);
    // Variantes (busca de parametros): VC_VARIANTS=arquivo com linhas "nome|id_do_preset|efeito.param=valor;efeito.param=valor".
    std::vector<std::pair<std::string, vc::Preset>> jobs;
    if (const char* vf = std::getenv("VC_VARIANTS")) {
        const auto raw = readAll(vf);
        std::string text(raw.begin(), raw.end());
        std::size_t start = 0;
        while (start < text.size()) {
            auto end = text.find('\n', start);
            if (end == std::string::npos) end = text.size();
            std::string line = text.substr(start, end - start);
            start = end + 1;
            if (!line.empty() && line.back() == '\r') line.pop_back();
            const auto b1 = line.find('|'), b2 = line.find('|', b1 + 1);
            if (b1 == std::string::npos || b2 == std::string::npos) continue;
            const std::string name = line.substr(0, b1), id = line.substr(b1 + 1, b2 - b1 - 1), edits = line.substr(b2 + 1);
            const vc::Preset* base = nullptr;
            for (const auto& p : vc::factoryPresets()) if (p.id == id) base = &p;
            REQUIRE(base != nullptr);
            vc::Preset v = *base;
            std::size_t s2 = 0;
            while (s2 < edits.size()) {
                auto e2 = edits.find(';', s2);
                if (e2 == std::string::npos) e2 = edits.size();
                const std::string one = edits.substr(s2, e2 - s2);
                s2 = e2 + 1;
                if (one == "!clear") { v.effects.clear(); continue; }                  // esvazia a cadeia
                if (!one.empty() && one[0] == '+') { v.effects.push_back({one.substr(1), true, {}}); continue; } // acrescenta efeito (padroes)
                const auto dot = one.find('.'), eq = one.find('=');
                if (dot == std::string::npos || eq == std::string::npos) continue;
                const std::string eff = one.substr(0, dot), par = one.substr(dot + 1, eq - dot - 1);
                const float val = std::stof(one.substr(eq + 1));
                bool done = false;
                for (auto& fx : v.effects) {
                    if (fx.effect != eff) continue;
                    for (auto& kv : fx.params)
                        if (kv.first == par) { kv.second = val; done = true; }
                    if (!done) { fx.params.emplace_back(par, val); done = true; }
                }
                REQUIRE(done);
            }
            jobs.emplace_back(name, std::move(v));
        }
    } else {
        for (const auto& p : vc::factoryPresets())
            if (want.empty() || want.find(p.id) != std::string::npos)
                jobs.emplace_back(p.id, p);
    }
    for (const auto& [jobName, p] : jobs) {
        vc::EffectChain chain;
        chain.prepare({tu::kSr, 480, 1});
        vc::applyPreset(p, chain);
        vc::Limiter lim;
        lim.prepare(tu::kSr);
        lim.setCeilingDb(-1.0f);
        auto x = in;
        x.resize(x.size() + 48000, 0.0f); // cauda para caudas de eco/reverb e atraso do pitch
        for (std::size_t pos = 0; pos < x.size(); pos += 480) {
            const int n = static_cast<int>(std::min<std::size_t>(480, x.size() - pos));
            float* ch[1] = {x.data() + pos};
            chain.process(ch, 1, n);
            lim.process(x.data() + pos, n);
        }
        saveWav16((std::filesystem::path(outDir) / (jobName + ".wav")).string(), x);
    }
}

// Demonstracao da reducao de ruido (manual): VC_IN=fala.wav VC_OUT=arquivo.wav vc_tests "[.demo_ruido]"
// Grava: fala com ruido de ventilador (SNR 8 dB) | 1 s de pausa | tratada a 100 % | pausa | tratada a 60 %.
#include <vc_dsp/NoiseSuppressor.h>
TEST_CASE("Demo: reducao de ruido sobre VC_IN", "[.demo_ruido]") {
    const char* inPath = std::getenv("VC_IN");
    const char* outPath = std::getenv("VC_OUT");
    REQUIRE(inPath != nullptr);
    REQUIRE(outPath != nullptr);
    const auto in = loadWav16(readAll(inPath));
    REQUIRE_FALSE(in.empty());
    // ruido de "ventilador": branco passado por um filtro de um polo (mais grave) e normalizado para 8 dB abaixo da fala
    auto nz = tu::noise(1.0f, static_cast<int>(in.size()), 99);
    float lp = 0.0f;
    for (auto& v : nz) { lp += 0.15f * (v - lp); v = lp; }
    double sp = 0; int cnt = 0;
    for (float v : in) if (std::abs(v) > 0.01f) { sp += static_cast<double>(v) * v; ++cnt; }
    const double speechRms = std::sqrt(sp / std::max(1, cnt));
    const double nr = tu::rms(nz.data(), static_cast<int>(nz.size()));
    std::vector<float> noisy(in.size());
    for (std::size_t i = 0; i < in.size(); ++i)
        noisy[i] = in[i] + nz[i] * static_cast<float>(speechRms / std::pow(10.0, 8.0 / 20.0) / nr);
    const auto run = [&](float amount) {
        vc::NoiseSuppressor ns;
        ns.prepare(48000.0);
        ns.setAmount(amount);
        auto x = noisy;
        for (std::size_t pos = 0; pos < x.size(); pos += 480)
            ns.process(x.data() + pos, static_cast<int>(std::min<std::size_t>(480, x.size() - pos)));
        x.erase(x.begin(), x.begin() + ns.latencySamples()); // alinha com o original
        x.resize(noisy.size(), 0.0f);
        return x;
    };
    std::vector<float> all = noisy;
    const std::vector<float> gap(48000, 0.0f);
    for (float amount : {1.0f, 0.6f}) {
        all.insert(all.end(), gap.begin(), gap.end());
        const auto d = run(amount);
        all.insert(all.end(), d.begin(), d.end());
    }
    saveWav16(outPath, all);
}
