#include <vc_dsp/NoiseSuppressor.h>

#include <rnnoise.h>

#include <algorithm>
#include <cmath>
#include <numbers>

namespace vc {
namespace {
constexpr int kFrame = 480;           // quadro do RNNoise a 48 kHz
constexpr double kRate = 48000.0;
constexpr float kScale = 32768.0f;    // o RNNoise espera amostras na faixa de int16
constexpr int kFifoSize = 16384;      // potência de 2
// O RNNoise entrega a saída com 2 quadros (960 amostras, 20 ms) de atraso interno (sobreposição das janelas); medido
// correlacionando fala real com a saída (tests/test_noise_suppressor.cpp "[.medicao_ruido]"). O sinal original usado na
// mistura "intensidade" é atrasado o mesmo tanto, para não haver filtro em pente.
constexpr int kAlgoFrames = 2;

int pow2AtLeast(int n) {
    int p = 1;
    while (p < n)
        p <<= 1;
    return p;
}
} // namespace

void NoiseSuppressor::Deleter::operator()(DenoiseState* s) const noexcept { rnnoise_destroy(s); }

NoiseSuppressor::NoiseSuppressor() = default;
NoiseSuppressor::~NoiseSuppressor() = default;

void NoiseSuppressor::Kernel::build(double cutoff) {
    half = std::max(8, static_cast<int>(std::ceil(16.0 / cutoff)));
    const int taps = 2 * half;
    table.assign(static_cast<std::size_t>(phases + 1) * static_cast<std::size_t>(taps), 0.0f);
    for (int r = 0; r <= phases; ++r) {
        const double frac = static_cast<double>(r) / phases;
        double sum = 0.0;
        std::vector<double> w(static_cast<std::size_t>(taps));
        for (int k = 0; k < taps; ++k) {
            const double x = static_cast<double>(k - half + 1) - frac; // distância da amostra ao ponto de saída
            const double sx = std::numbers::pi * cutoff * x;
            const double sinc = std::abs(sx) < 1e-9 ? 1.0 : std::sin(sx) / sx;
            const double u = x / half; // janela Blackman-Harris em [-1, 1]
            const double win = std::abs(u) >= 1.0 ? 0.0
                                                  : 0.35875 + 0.48829 * std::cos(std::numbers::pi * u) +
                                                        0.14128 * std::cos(2.0 * std::numbers::pi * u) +
                                                        0.01168 * std::cos(3.0 * std::numbers::pi * u);
            w[static_cast<std::size_t>(k)] = cutoff * sinc * win;
            sum += w[static_cast<std::size_t>(k)];
        }
        for (int k = 0; k < taps; ++k) // ganho unitário em DC
            table[static_cast<std::size_t>(r) * static_cast<std::size_t>(taps) + static_cast<std::size_t>(k)] =
                static_cast<float>(w[static_cast<std::size_t>(k)] / sum);
    }
}

float NoiseSuppressor::Kernel::interpolate(const float* ring, int mask, long long base, double frac) const noexcept {
    const int taps = 2 * half;
    const double pos = frac * phases;
    const int r0 = std::min(static_cast<int>(pos), phases - 1);
    const float a = static_cast<float>(pos - r0);
    const float* t0 = table.data() + static_cast<std::size_t>(r0) * static_cast<std::size_t>(taps);
    const float* t1 = t0 + taps;
    float acc = 0.0f;
    const long long first = base - half + 1;
    for (int k = 0; k < taps; ++k)
        acc += (t0[k] + (t1[k] - t0[k]) * a) * ring[static_cast<int>((first + k) & mask)];
    return acc;
}

void NoiseSuppressor::prepare(double sampleRate) {
    const double sr = sampleRate > 0 ? sampleRate : kRate;
    native_ = std::abs(sr - kRate) < 1.0;
    state_.reset(rnnoise_create(nullptr));
    in48_.assign(kFrame, 0.0f);
    tmp48_.assign(kFrame, 0.0f);
    out48_.assign(kFrame, 0.0f);
    dryHist_.assign(static_cast<std::size_t>(kFrame) * (kAlgoFrames + 1), 0.0f);
    fifo_.assign(kFifoSize, 0.0f);
    fifoMask_ = kFifoSize - 1;
    if (native_) {
        latency_ = kFrame * (1 + kAlgoFrames);
    } else {
        const double up = std::min(1.0, kRate / sr) * 0.92;   // corte relativo ao Nyquist de entrada
        const double dn = std::min(1.0, sr / kRate) * 0.92;
        upKernel_.build(std::min(0.95, up));
        downKernel_.build(std::min(0.95, dn));
        hist_.assign(static_cast<std::size_t>(pow2AtLeast(4 * upKernel_.half + 8)), 0.0f);
        histMask_ = static_cast<int>(hist_.size()) - 1;
        stepUp_ = sr / kRate;      // amostras do dispositivo por amostra de 48 kHz
        stepDown_ = kRate / sr;    // amostras de 48 kHz por amostra do dispositivo
        // Atraso (em amostras de 48 kHz) que garante que a leitura nunca alcança o que ainda não foi calculado.
        const double d48 = kFrame * (1 + kAlgoFrames) + 2 + std::ceil(upKernel_.half * stepDown_) + downKernel_.half + 8;
        latency_ = static_cast<int>(std::ceil(d48 / stepDown_)); // atraso inteiro em amostras do dispositivo
        tDownStart_ = -static_cast<double>(latency_) * stepDown_; // ...para a fase do sinal bater exatamente
    }
    reset();
}

void NoiseSuppressor::reset() noexcept {
    if (!state_)
        return;
    rnnoise_init(state_.get(), nullptr);
    std::fill(in48_.begin(), in48_.end(), 0.0f);
    std::fill(dryHist_.begin(), dryHist_.end(), 0.0f);
    frameCount_ = 0;
    std::fill(fifo_.begin(), fifo_.end(), 0.0f);
    std::fill(hist_.begin(), hist_.end(), 0.0f);
    fill_ = 0;
    written_ = 0;
    inTotal_ = 0;
    tUp_ = 0.0;
    tDown_ = tDownStart_;
    rdNative_ = -kFrame;
    vad_.store(0.0f);
}

void NoiseSuppressor::runFrame() noexcept {
    for (int k = 0; k < kFrame; ++k)
        tmp48_[static_cast<std::size_t>(k)] = in48_[static_cast<std::size_t>(k)] * kScale;
    const bool bypass = bypassNetwork_.load(std::memory_order_relaxed);
    if (!bypass)
        vad_.store(rnnoise_process_frame(state_.get(), out48_.data(), tmp48_.data()), std::memory_order_relaxed);
    // guarda o quadro de entrada e pega o de kAlgoFrames quadros atrás (alinhado com a saída da rede)
    constexpr int kSlots = kAlgoFrames + 1;
    std::copy(in48_.begin(), in48_.end(), dryHist_.begin() + static_cast<std::ptrdiff_t>((frameCount_ % kSlots) * kFrame));
    const float* dryOld = dryHist_.data() + static_cast<std::ptrdiff_t>(((frameCount_ + 1) % kSlots) * kFrame);
    const float a = amount_.load(std::memory_order_relaxed);
    for (int k = 0; k < kFrame; ++k) {
        const float dry = dryOld[k]; // nos 2 primeiros quadros ainda é zero (aquecimento)
        const float wet = bypass ? dry : out48_[static_cast<std::size_t>(k)] / kScale;
        fifo_[static_cast<std::size_t>((written_ + k) & fifoMask_)] = dry + (wet - dry) * a;
    }
    ++frameCount_;
    written_ += kFrame;
    fill_ = 0;
}

void NoiseSuppressor::process(float* x, int n) noexcept {
    if (!state_)
        return;
    if (native_) {
        for (int i = 0; i < n; ++i) {
            in48_[static_cast<std::size_t>(fill_++)] = x[i];
            if (fill_ == kFrame)
                runFrame();
            const long long r = rdNative_++;
            x[i] = r < 0 ? 0.0f : fifo_[static_cast<std::size_t>(r & fifoMask_)];
        }
        return;
    }
    for (int i = 0; i < n; ++i) {
        hist_[static_cast<std::size_t>(inTotal_ & histMask_)] = x[i];
        ++inTotal_;
        // gera todas as amostras de 48 kHz que já têm vizinhança suficiente
        while (static_cast<long long>(std::floor(tUp_)) + upKernel_.half < inTotal_) {
            const auto base = static_cast<long long>(std::floor(tUp_));
            in48_[static_cast<std::size_t>(fill_++)] = upKernel_.interpolate(hist_.data(), histMask_, base, tUp_ - static_cast<double>(base));
            tUp_ += stepUp_;
            if (fill_ == kFrame)
                runFrame();
        }
        const auto base = static_cast<long long>(std::floor(tDown_));
        if (written_ > base + downKernel_.half) {
            x[i] = downKernel_.interpolate(fifo_.data(), fifoMask_, base, tDown_ - static_cast<double>(base));
            tDown_ += stepDown_;
        } else {
            x[i] = 0.0f; // não deve acontecer (o atraso inicial cobre); protege contra ler o que ainda não existe
        }
    }
}

} // namespace vc
