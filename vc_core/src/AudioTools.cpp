#include <vc_core/AudioTools.h>

#include <vc_dsp/NoiseSuppressor.h>

#include <algorithm>
#include <array>
#include <cctype>
#include <cmath>
#include <cstdlib>
#include <string>
#include <numbers>

namespace vc {

namespace {
constexpr double kPi = std::numbers::pi;

struct Biquad {
    double b0 = 1, b1 = 0, b2 = 0, a1 = 0, a2 = 0, z1 = 0, z2 = 0;
    double process(double x) {
        const double y = b0 * x + z1;
        z1 = b1 * x - a1 * y + z2;
        z2 = b2 * x - a2 * y;
        return y;
    }
};

// Filtro K da BS.1770: prateleira de agudos + passa-altas (coeficientes para qualquer taxa pela transformada bilinear).
void kWeighting(double fs, Biquad& shelf, Biquad& hp) {
    {
        const double f0 = 1681.974450955533, G = 3.999843853973347, Q = 0.7071752369554196;
        const double K = std::tan(kPi * f0 / fs), Vh = std::pow(10.0, G / 20.0), Vb = std::pow(Vh, 0.4996667741545416);
        const double a0 = 1.0 + K / Q + K * K;
        shelf.b0 = (Vh + Vb * K / Q + K * K) / a0;
        shelf.b1 = 2.0 * (K * K - Vh) / a0;
        shelf.b2 = (Vh - Vb * K / Q + K * K) / a0;
        shelf.a1 = 2.0 * (K * K - 1.0) / a0;
        shelf.a2 = (1.0 - K / Q + K * K) / a0;
    }
    {
        const double f0 = 38.13547087602444, Q = 0.5003270373238773;
        const double K = std::tan(kPi * f0 / fs);
        const double a0 = 1.0 + K / Q + K * K;
        hp.b0 = 1.0;
        hp.b1 = -2.0;
        hp.b2 = 1.0;
        hp.a1 = 2.0 * (K * K - 1.0) / a0;
        hp.a2 = (1.0 - K / Q + K * K) / a0;
    }
}

double toDb(double lin) { return 20.0 * std::log10(std::max(lin, 1.0e-6)); }

// pico verdadeiro: 4x de sobreamostragem por sinc com janela (estimativa; a norma usa um FIR de 48 pontos)
double truePeak(const float* x, std::size_t n) {
    constexpr int kHalf = 8;
    static const auto taps = [] {
        std::array<std::array<double, 2 * kHalf>, 3> t{};
        for (int ph = 1; ph <= 3; ++ph)
            for (int k = -kHalf + 1; k <= kHalf; ++k) {
                const double d = k - ph / 4.0; // distância da amostra k à posição interpolada (em amostras)
                const double s = std::abs(d) < 1e-12 ? 1.0 : std::sin(kPi * d) / (kPi * d);
                const double w = 0.5 * (1.0 + std::cos(kPi * d / kHalf)); // Hann
                t[static_cast<std::size_t>(ph - 1)][static_cast<std::size_t>(k + kHalf - 1)] = s * w;
            }
        return t;
    }();
    double peak = 0.0;
    for (std::size_t i = 0; i < n; ++i) {
        peak = std::max(peak, static_cast<double>(std::abs(x[i])));
        for (std::size_t ph = 0; ph < 3; ++ph) {
            double acc = 0.0;
            for (int k = -kHalf + 1; k <= kHalf; ++k) {
                const auto j = static_cast<std::int64_t>(i) + k;
                if (j >= 0 && j < static_cast<std::int64_t>(n))
                    acc += x[j] * taps[ph][static_cast<std::size_t>(k + kHalf - 1)];
            }
            peak = std::max(peak, std::abs(acc));
        }
    }
    return peak;
}
} // namespace

LoudnessResult measureLoudness(const float* x, std::size_t n, double fs) {
    LoudnessResult r;
    if (n == 0 || fs <= 0)
        return r;
    float sp = 0.0f;
    for (std::size_t i = 0; i < n; ++i)
        sp = std::max(sp, std::abs(x[i]));
    r.samplePeakDb = toDb(sp);
    r.truePeakDb = toDb(truePeak(x, n));

    Biquad shelf, hp;
    kWeighting(fs, shelf, hp);
    std::vector<double> sq(n);
    for (std::size_t i = 0; i < n; ++i) {
        const double y = hp.process(shelf.process(x[i]));
        sq[i] = y * y;
    }
    // soma acumulada para médias de bloco em tempo constante
    std::vector<double> cum(n + 1, 0.0);
    for (std::size_t i = 0; i < n; ++i)
        cum[i + 1] = cum[i] + sq[i];
    const auto block = static_cast<std::size_t>(std::llround(0.4 * fs)), step = static_cast<std::size_t>(std::llround(0.1 * fs));
    if (n < block || step == 0)
        return r;
    std::vector<double> z;
    for (std::size_t s = 0; s + block <= n; s += step)
        z.push_back((cum[s + block] - cum[s]) / static_cast<double>(block));
    const auto lufs = [](double ms) { return -0.691 + 10.0 * std::log10(std::max(ms, 1.0e-12)); };
    double sum = 0.0;
    std::size_t cnt = 0;
    for (double v : z)
        if (lufs(v) > -70.0) {
            sum += v;
            ++cnt;
        }
    if (cnt == 0)
        return r;
    const double gate = lufs(sum / static_cast<double>(cnt)) - 10.0;
    double sum2 = 0.0;
    std::size_t cnt2 = 0;
    for (double v : z)
        if (lufs(v) > -70.0 && lufs(v) > gate) {
            sum2 += v;
            ++cnt2;
        }
    if (cnt2 == 0)
        return r;
    r.integratedLufs = lufs(sum2 / static_cast<double>(cnt2));
    r.valid = true;
    return r;
}

double loudnessGainDb(const LoudnessResult& m, double targetLufs, double ceilingDb, bool& limited) {
    limited = false;
    if (!m.valid)
        return 0.0;
    double g = targetLufs - m.integratedLufs;
    if (m.truePeakDb + g > ceilingDb) {
        g = ceilingDb - m.truePeakDb;
        limited = true;
    }
    return g;
}

// ---- reamostragem ---------------------------------------------------------------------------------------------------
std::vector<float> resample(const std::vector<float>& in, double srcRate, double dstRate) {
    if (in.empty() || !(srcRate > 0.0) || !(dstRate > 0.0) || std::abs(srcRate - dstRate) < 1e-9)
        return in;
    constexpr int kHalf = 24;        // cruzamentos por zero de cada lado
    constexpr int kRes = 1024;       // pontos da tabela por unidade
    static const auto table = [] {
        std::vector<float> t(static_cast<std::size_t>(kHalf * kRes + 2), 0.0f);
        for (std::size_t i = 0; i < t.size(); ++i) {
            const double u = static_cast<double>(i) / kRes; // 0..kHalf
            const double s = u < 1e-12 ? 1.0 : std::sin(kPi * u) / (kPi * u);
            const double p = std::min(1.0, u / kHalf); // Blackman-Harris de 4 termos, de 0 a 1 = centro à borda
            const double w = 0.35875 + 0.48829 * std::cos(kPi * p) + 0.14128 * std::cos(2.0 * kPi * p) + 0.01168 * std::cos(3.0 * kPi * p);
            t[i] = static_cast<float>(s * w);
        }
        return t;
    }();
    const double ratio = dstRate / srcRate;
    const double scale = std::min(1.0, ratio) * 0.985; // abaixa um pouco o corte: folga contra aliasing
    const double reach = kHalf / scale;                 // alcance do filtro em amostras de entrada
    const auto outLen = static_cast<std::size_t>(std::llround(static_cast<double>(in.size()) * ratio));
    std::vector<float> out(outLen);
    const auto nIn = static_cast<std::int64_t>(in.size());
    for (std::size_t o = 0; o < outLen; ++o) {
        const double t = static_cast<double>(o) / ratio; // posição na entrada
        const auto lo = static_cast<std::int64_t>(std::ceil(t - reach)), hi = static_cast<std::int64_t>(std::floor(t + reach));
        double acc = 0.0;
        for (std::int64_t j = std::max<std::int64_t>(lo, 0); j <= std::min<std::int64_t>(hi, nIn - 1); ++j) {
            const double u = std::abs((static_cast<double>(j) - t) * scale) * kRes;
            const auto idx = static_cast<std::size_t>(u);
            const double f = u - static_cast<double>(idx);
            const double w = table[idx] + (table[idx + 1] - table[idx]) * f;
            acc += static_cast<double>(in[static_cast<std::size_t>(j)]) * w;
        }
        out[o] = static_cast<float>(acc * scale);
    }
    return out;
}

// ---- silêncios ------------------------------------------------------------------------------------------------------
std::vector<std::pair<std::int64_t, std::int64_t>> findSilences(const float* x, std::size_t n, double sr, const SilenceOptions& o) {
    std::vector<std::pair<std::int64_t, std::int64_t>> out;
    const auto win = static_cast<std::size_t>(std::max(1.0, std::round(0.010 * sr)));
    if (n < win || sr <= 0)
        return out;
    const double thr = std::pow(10.0, o.thresholdDb / 20.0);
    const auto minLen = static_cast<std::int64_t>(o.minSeconds * sr), keep = static_cast<std::int64_t>(o.keepSeconds * sr);
    std::int64_t runStart = -1;
    const auto total = static_cast<std::int64_t>(n);
    const auto closeRun = [&](std::int64_t end) {
        if (runStart < 0)
            return;
        const bool atStart = runStart == 0;
        if (end - runStart >= minLen && !(atStart && o.protectStart)) {
            const std::int64_t from = runStart + (atStart ? 0 : keep);
            const std::int64_t to = end == total ? end : end - keep; // o fim da gravação não precisa de folga
            if (to > from)
                out.emplace_back(from, to);
        }
        runStart = -1;
    };
    std::size_t pos = 0;
    for (; pos + win <= n; pos += win) {
        double s = 0.0;
        for (std::size_t i = 0; i < win; ++i)
            s += static_cast<double>(x[pos + i]) * x[pos + i];
        const bool silent = std::sqrt(s / static_cast<double>(win)) < thr;
        if (silent) {
            if (runStart < 0)
                runStart = static_cast<std::int64_t>(pos);
        } else {
            closeRun(static_cast<std::int64_t>(pos));
        }
    }
    closeRun(static_cast<std::int64_t>(n)); // o resto final entra no silêncio, se houver
    return out;
}

// ---- redução de ruído --------------------------------------------------------------------------------------------------
std::vector<float> denoise(const std::vector<float>& in, double sr, float amount) {
    if (in.empty())
        return in;
    NoiseSuppressor ns;
    ns.prepare(sr);
    ns.setAmount(amount);
    ns.reset();
    const int latency = ns.latencySamples();
    std::vector<float> buf(in.size() + static_cast<std::size_t>(latency) + 4800, 0.0f);
    std::copy(in.begin(), in.end(), buf.begin());
    constexpr int kBlock = 480;
    for (std::size_t pos = 0; pos < buf.size(); pos += kBlock)
        ns.process(buf.data() + pos, static_cast<int>(std::min<std::size_t>(kBlock, buf.size() - pos)));
    return std::vector<float>(buf.begin() + latency, buf.begin() + latency + static_cast<std::ptrdiff_t>(in.size()));
}

// ---- remover cliques ------------------------------------------------------------------------------------------------
std::vector<float> declick(const std::vector<float>& in, double sr, float sensitivity, int* clicksFound) {
    if (clicksFound)
        *clicksFound = 0;
    const std::size_t n = in.size();
    if (n < 32 || !(sr > 0.0))
        return in;
    const float sens = std::clamp(sensitivity, 0.25f, 4.0f);
    // segunda diferença: um estalo vira um pico enorme; som suave quase não aparece nela
    std::vector<float> d(n, 0.0f);
    for (std::size_t i = 2; i < n; ++i)
        d[i] = std::abs(in[i] - 2.0f * in[i - 1] + in[i - 2]);
    constexpr std::size_t kBlock = 1024;
    std::vector<float> thr((n + kBlock - 1) / kBlock);
    {
        std::vector<float> tmp;
        for (std::size_t b = 0; b < thr.size(); ++b) {
            const std::size_t lo = b * kBlock, hi = std::min(n, lo + kBlock);
            tmp.assign(d.begin() + static_cast<std::ptrdiff_t>(lo), d.begin() + static_cast<std::ptrdiff_t>(hi));
            std::nth_element(tmp.begin(), tmp.begin() + static_cast<std::ptrdiff_t>(tmp.size() / 2), tmp.end());
            const float median = tmp[tmp.size() / 2];
            thr[b] = std::max(0.05f / sens, median * (10.0f / sens)); // piso fixo: estalos fracos demais se confundem com o som da fala
        }
    }
    const auto maxLen = static_cast<std::int64_t>(std::llround(0.003 * sr));
    const auto around = static_cast<std::int64_t>(std::llround(0.025 * sr)); // vizinhança onde o estalo precisa se destacar
    std::vector<float> out = in;
    int count = 0;
    const auto flagged = [&](std::size_t i) { return d[i] > thr[i / kBlock]; };
    std::size_t i = 2;
    while (i < n) {
        if (!flagged(i)) {
            ++i;
            continue;
        }
        // junta marcas próximas (a mesma rajada)
        const std::size_t f = i;
        std::size_t l = i;
        std::size_t j = i + 1;
        while (j < n && j <= l + 8) {
            if (flagged(j))
                l = j;
            ++j;
        }
        i = l + 1;
        // um estalo em x[k] marca d[k], d[k+1] e d[k+2]: as amostras estragadas vão de f até l-2 (mais uma de folga de cada lado)
        const std::int64_t start = static_cast<std::int64_t>(f) - 1;
        const std::int64_t end = std::max<std::int64_t>(static_cast<std::int64_t>(l) - 2, static_cast<std::int64_t>(f)) + 1;
        if (end - start + 1 > maxLen || start < 2 || end + 2 >= static_cast<std::int64_t>(n))
            continue;
        {   // um estalo se destaca: o pico precisa ser bem maior que qualquer outro pico por perto (os pulsos da voz se repetem e são parecidos)
            float peak = 0.0f, others = 0.0f;
            for (std::size_t q = f; q <= l; ++q)
                peak = std::max(peak, d[q]);
            const auto lo = static_cast<std::size_t>(std::max<std::int64_t>(2, static_cast<std::int64_t>(f) - around));
            const auto hi = static_cast<std::size_t>(std::min<std::int64_t>(static_cast<std::int64_t>(n), static_cast<std::int64_t>(l) + around));
            for (std::size_t q = lo; q < hi; ++q)
                if (q + 16 < f || q > l + 16)
                    others = std::max(others, d[q]);
            if (peak < 4.0f * others)
                continue;
        }
        const auto idx = [&](std::int64_t k) { return static_cast<std::size_t>(k); };
        const double p0 = in[idx(start - 1)], p1 = in[idx(end + 1)];
        const double gap = static_cast<double>(end - start + 2);
        const double m0 = (in[idx(start - 1)] - in[idx(start - 2)]) * gap, m1 = (in[idx(end + 2)] - in[idx(end + 1)]) * gap;
        for (std::int64_t k = start; k <= end; ++k) {
            const double t = static_cast<double>(k - start + 1) / gap;
            const double t2 = t * t, t3 = t2 * t;
            out[idx(k)] = static_cast<float>((2 * t3 - 3 * t2 + 1) * p0 + (t3 - 2 * t2 + t) * m0 + (-2 * t3 + 3 * t2) * p1 + (t3 - t2) * m1);
        }
        ++count;
    }
    if (clicksFound)
        *clicksFound = count;
    return out;
}

// ---- emenda de regravação ----------------------------------------------------------------------------------------
void crossfadeEdges(std::vector<float>& fresh, const std::vector<float>& old, std::size_t n, bool blendEnd) {
    n = std::min({n, fresh.size() / 2, old.size() / 2});
    for (std::size_t i = 0; i < n; ++i) {
        const float t = static_cast<float>(i + 1) / static_cast<float>(n + 1);
        fresh[i] = fresh[i] * t + old[i] * (1.0f - t);
    }
    if (!blendEnd)
        return;
    for (std::size_t j = 0; j < n; ++j) {
        const float t = static_cast<float>(j + 1) / static_cast<float>(n + 1);
        fresh[fresh.size() - 1 - j] = fresh[fresh.size() - 1 - j] * t + old[old.size() - 1 - j] * (1.0f - t);
    }
}

// ---- tempo digitado -----------------------------------------------------------------------------------------------
bool parseTimeText(std::string_view text, double& seconds) {
    while (!text.empty() && std::isspace(static_cast<unsigned char>(text.front())))
        text.remove_prefix(1);
    while (!text.empty() && std::isspace(static_cast<unsigned char>(text.back())))
        text.remove_suffix(1);
    if (text.empty())
        return false;
    std::vector<std::string> parts;
    std::string cur;
    for (char c : text) {
        if (c == ':') {
            parts.push_back(cur);
            cur.clear();
        } else {
            cur.push_back(c == ',' ? '.' : c);
        }
    }
    parts.push_back(cur);
    if (parts.size() > 3)
        return false;
    std::array<double, 3> v{};
    for (std::size_t k = 0; k < parts.size(); ++k) {
        const auto& p = parts[k];
        const bool last = k + 1 == parts.size();
        if (p.empty())
            return false;
        int dots = 0;
        for (char c : p) {
            if (c == '.')
                ++dots;
            else if (!std::isdigit(static_cast<unsigned char>(c)))
                return false;
        }
        if (dots > 1 || (dots == 1 && !last) || p == ".")
            return false;
        v[k] = std::strtod(p.c_str(), nullptr);
    }
    double total = 0.0;
    for (std::size_t k = 0; k < parts.size(); ++k) {
        const bool last = k + 1 == parts.size();
        if (parts.size() > 1 && !(k == 0) && v[k] >= 60.0)
            return false; // minutos e segundos até 59
        (void)last;
        total = total * (k == 0 ? 1.0 : 60.0) + v[k];
    }
    seconds = total;
    return true;
}

bool parseTimeRange(std::string_view text, double& start, double& end) {
    std::vector<std::string> tok;
    std::string cur;
    for (char c : text) {
        if (std::isspace(static_cast<unsigned char>(c)) || c == ';' || c == '-') {
            if (!cur.empty())
                tok.push_back(cur);
            cur.clear();
        } else {
            cur.push_back(c);
        }
    }
    if (!cur.empty())
        tok.push_back(cur);
    if (tok.empty() || tok.size() > 2)
        return false;
    double a = 0, b = -1;
    if (!parseTimeText(tok[0], a))
        return false;
    if (tok.size() == 2) {
        if (!parseTimeText(tok[1], b))
            return false;
        if (b < a)
            std::swap(a, b);
    }
    start = a;
    end = b;
    return true;
}

} // namespace vc
