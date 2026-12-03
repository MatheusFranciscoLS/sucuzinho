#pragma once
// Toca trechos de áudio já carregados (efeitos sonoros do "soundboard") somando-os ao sinal de saída.
// Thread de áudio: mixInto(), sem alocação nem lock. Outras threads: setClip(), trigger(), stopAll().
// Segurança de memória: um trecho trocado/removido só é liberado depois de kRetireSeconds (a thread de áudio pode
// ainda estar tocando-o); a limpeza (collectGarbage) roda na thread da interface.
#include <array>
#include <atomic>
#include <chrono>
#include <cstdint>
#include <memory>
#include <vector>

namespace vc {

struct Clip {
    std::vector<float> samples; // mono, já na taxa do motor
    float gain = 1.0f;          // linear
};

class ClipPlayer {
public:
    static constexpr int kSlots = 24;
    static constexpr int kVoices = 8;
    static constexpr double kMaxSeconds = 30.0;
    static constexpr int kRetireSeconds = 60;

    // Interface (uma thread): troca o trecho de um slot (nullptr remove).
    void setClip(int slot, std::unique_ptr<Clip> clip);
    bool hasClip(int slot) const noexcept;
    // Qualquer thread
    void trigger(int slot) noexcept;
    void stopAll() noexcept;
    bool playing(int slot) const noexcept; // aproximado, para a interface
    void setMasterGain(float linear) noexcept { master_.store(linear, std::memory_order_relaxed); }
    // Interface: libera trechos aposentados há mais de kRetireSeconds.
    void collectGarbage();

    // Thread de áudio: soma os trechos em `out` (n amostras, mono).
    void mixInto(float* out, int n) noexcept;

private:
    struct Voice {
        const Clip* clip = nullptr;
        int slot = -1;
        std::size_t pos = 0;
        float fade = 1.0f;   // 1 = normal; cai a 0 ao parar
        bool stopping = false;
    };
    struct Retired {
        std::unique_ptr<Clip> clip;
        std::chrono::steady_clock::time_point since;
    };

    std::array<std::atomic<const Clip*>, kSlots> slots_{};
    std::array<std::atomic<uint32_t>, kSlots> trig_{};
    std::array<std::atomic<bool>, kSlots> active_{};
    std::atomic<uint32_t> stopCount_{0};
    std::atomic<float> master_{1.0f};

    // só a thread de áudio
    std::array<Voice, kVoices> voices_{};
    std::array<uint32_t, kSlots> seen_{};
    uint32_t seenStop_ = 0;

    // só a thread da interface
    std::array<std::unique_ptr<Clip>, kSlots> owned_;
    std::vector<Retired> retired_;
};

} // namespace vc
