#include <vc_dsp/PitchFormant.h>

#include <signalsmith-stretch/signalsmith-stretch.h>

#include <algorithm>

namespace vc {

namespace {
constexpr ParamInfo kParams[] = {
    {"pitch", "Tom", "st", -12.0f, 12.0f, 0.0f},
    {"formant", "Formant (timbre)", "st", -12.0f, 12.0f, 0.0f},
    {"keep", "Manter timbre ao mudar o tom", "", 0.0f, 1.0f, 1.0f, false},
};
} // namespace

struct PitchFormant::Impl {
    signalsmith::stretch::SignalsmithStretch<float> stretch;
    std::array<std::vector<float>, kMaxChannels> in;
    int channels = 1;
};

PitchFormant::PitchFormant() : Effect("pitch", "Tom e formant", kParams) {}
PitchFormant::~PitchFormant() = default;

void PitchFormant::onPrepare(const ProcessSpec& s) {
    impl_ = std::make_unique<Impl>();
    impl_->channels = s.numChannels;
    for (auto& v : impl_->in)
        v.assign(static_cast<size_t>(std::max(1, s.maxBlockSize)), 0.0f);
    impl_->stretch.presetDefault(s.numChannels, static_cast<float>(s.sampleRate));
    // Janela de 50 ms (o padrão da biblioteca é 120 ms): metade do atraso do tom. Medido com a fala de teste: mesmo som
    // (distância espectral 0,1 dB do Clownfish, nota do reconhecedor igual); com 40 ms já piora (0,5 dB).
    impl_->stretch.configure(s.numChannels, static_cast<int>(0.05 * s.sampleRate), static_cast<int>(0.0125 * s.sampleRate));
    impl_->stretch.reset();
    latency_ = impl_->stretch.inputLatency() + impl_->stretch.outputLatency();
}

void PitchFormant::onReset() noexcept {
    if (impl_)
        impl_->stretch.reset();
}

void PitchFormant::process(float* const* ch, int numCh, int n) noexcept {
    if (!impl_)
        return;
    beginBlock(n);
    auto& st = impl_->stretch;
    st.setTransposeSemitones(cur(0));
    // keep = 1: o formant é absoluto (0 = timbre original, mesmo com o tom mudado).
    // keep = 0: o timbre acompanha o tom (efeito "esquilo"/"gigante") e o formant soma por cima.
    st.setFormantSemitones(cur(1), cur(2) >= 0.5f);

    const int maxBlock = static_cast<int>(impl_->in[0].size());
    for (int done = 0; done < n; done += maxBlock) {
        const int m = std::min(maxBlock, n - done);
        std::array<const float*, kMaxChannels> inPtr{};
        std::array<float*, kMaxChannels> outPtr{};
        for (int c = 0; c < impl_->channels && c < numCh; ++c) {
            std::copy_n(ch[c] + done, m, impl_->in[static_cast<size_t>(c)].data());
            inPtr[static_cast<size_t>(c)] = impl_->in[static_cast<size_t>(c)].data();
            outPtr[static_cast<size_t>(c)] = ch[c] + done;
        }
        st.process(inPtr, m, outPtr, m);
    }
}

} // namespace vc
