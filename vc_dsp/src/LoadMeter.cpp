#include <vc_dsp/LoadMeter.h>

namespace vc {

namespace {
void storeMax(std::atomic<double>& target, double value) noexcept {
    double cur = target.load(std::memory_order_relaxed);
    while (value > cur && !target.compare_exchange_weak(cur, value, std::memory_order_relaxed)) {
    }
}
void add(std::atomic<double>& target, double value) noexcept {
    double cur = target.load(std::memory_order_relaxed);
    while (!target.compare_exchange_weak(cur, cur + value, std::memory_order_relaxed)) {
    }
}
} // namespace

void LoadMeter::record(double elapsedSeconds, int numSamples, double sampleRate) noexcept {
    if (numSamples <= 0 || sampleRate <= 0.0)
        return;
    const double blockSeconds = numSamples / sampleRate;
    const double load = elapsedSeconds / blockSeconds;
    storeMax(maxLoad_, load);
    storeMax(maxMs_, elapsedSeconds * 1000.0);
    add(sumLoad_, load);
    // release: quem ler blocks_ vê as somas acima (a leitura é só para exibir; um bloco de diferença não importa).
    blocks_.fetch_add(1, std::memory_order_release);
}

LoadStats LoadMeter::read() noexcept {
    const int n = blocks_.exchange(0, std::memory_order_acquire);
    LoadStats s;
    s.blocks = n;
    s.maxLoad = maxLoad_.exchange(0.0, std::memory_order_relaxed);
    s.maxProcessMs = maxMs_.exchange(0.0, std::memory_order_relaxed);
    const double sum = sumLoad_.exchange(0.0, std::memory_order_relaxed);
    s.avgLoad = n > 0 ? sum / n : 0.0;
    return s;
}

} // namespace vc
