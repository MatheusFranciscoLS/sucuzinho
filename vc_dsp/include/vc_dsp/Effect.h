#pragma once
// Base de todo efeito: parâmetros atômicos (a UI escreve, a thread de áudio lê) com suavização para não estalar.
#include <vc_dsp/IVoiceProcessor.h>

#include <algorithm>
#include <array>
#include <atomic>
#include <cmath>
#include <span>

namespace vc {

inline constexpr int kMaxChannels = 2;
inline constexpr int kMaxParams = 8;

struct ParamInfo {
    const char* id;   // estável, vai para o JSON dos presets
    const char* name; // texto da UI
    const char* unit; // "dB", "ms", "Hz", "st", "%" ou ""
    float min, max, def;
    bool smooth = true; // false para opções discretas (modo)
};

class Effect : public IVoiceProcessor {
public:
    const char* id() const noexcept { return id_; }
    const char* name() const noexcept { return name_; }
    int numParams() const noexcept { return static_cast<int>(infos_.size()); }
    const ParamInfo& paramInfo(int i) const noexcept { return infos_[static_cast<size_t>(i)]; }
    int findParam(const char* paramId) const noexcept;

    // Qualquer thread. Valor fora da faixa é limitado.
    void setParam(int i, float v) noexcept;
    float getParam(int i) const noexcept { return target_[static_cast<size_t>(i)].load(std::memory_order_relaxed); }
    void resetParams() noexcept;

    void prepare(const ProcessSpec& spec) final;
    void reset() noexcept final;

protected:
    Effect(const char* id, const char* name, std::span<const ParamInfo> params);

    virtual void onPrepare(const ProcessSpec&) {}
    virtual void onReset() noexcept {}

    // Chamar no começo de process(): avança a suavização (constante de tempo ~25 ms).
    void beginBlock(int numSamples) noexcept;
    float cur(int i) const noexcept { return cur_[static_cast<size_t>(i)]; }   // valor ao fim do bloco
    float prev(int i) const noexcept { return prev_[static_cast<size_t>(i)]; } // valor ao fim do bloco anterior

    ProcessSpec spec_;

private:
    void snap() noexcept;

    const char* id_;
    const char* name_;
    std::span<const ParamInfo> infos_;
    std::array<std::atomic<float>, kMaxParams> target_;
    std::array<float, kMaxParams> cur_{}, prev_{};
};

inline float dbToGain(float db) noexcept { return std::pow(10.0f, db * 0.05f); }

} // namespace vc
