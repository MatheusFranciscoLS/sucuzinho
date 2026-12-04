#include <vc_core/Timecode.h>

#include <algorithm>
#include <cstdio>

namespace vc {

const std::vector<FrameRate>& frameRates() {
    static const std::vector<FrameRate> k = {{24000, 1001, false}, {24, 1, false}, {25, 1, false}, {30000, 1001, false},
                                             {30000, 1001, true},  {30, 1, false}, {50, 1, false}, {60000, 1001, false},
                                             {60, 1, false}};
    return k;
}

std::string frameRateLabel(const FrameRate& fr) {
    std::string s;
    if (fr.den == 1)
        s = std::to_string(fr.num);
    else if (fr.num == 24000)
        s = "23,976";
    else if (fr.num == 30000)
        s = "29,97";
    else if (fr.num == 60000)
        s = "59,94";
    else
        s = std::to_string(fr.num) + "/" + std::to_string(fr.den);
    return s + " fps" + (fr.drop ? " DF" : "");
}

int nominalFps(const FrameRate& fr) {
    if (fr.den <= 0)
        return 24;
    return static_cast<int>((static_cast<std::int64_t>(fr.num) + fr.den / 2) / fr.den);
}

std::int64_t samplesToFrames(std::int64_t samples, int sampleRate, const FrameRate& fr) {
    if (sampleRate <= 0 || fr.den <= 0)
        return 0;
    // F = round(S * N / (R * D)) em inteiros de 64 bits (S até ~1e10, N até 6e4: cabe com folga)
    const std::int64_t num = samples * fr.num;
    const std::int64_t den = static_cast<std::int64_t>(sampleRate) * fr.den;
    return (num + den / 2) / den;
}

namespace {
int dropPerMinute(const FrameRate& fr) { return fr.drop ? 2 * (nominalFps(fr) / 30) : 0; }
} // namespace

std::string formatTimecode(std::int64_t frames, const FrameRate& fr) {
    if (frames < 0)
        frames = 0;
    const std::int64_t n = nominalFps(fr);
    std::int64_t f = frames;
    if (fr.drop && n >= 30) {
        const std::int64_t d = dropPerMinute(fr);
        const std::int64_t per10 = n * 600 - 9 * d, perMin = n * 60 - d;
        const std::int64_t tens = f / per10, rest = f % per10;
        f += 9 * d * tens;
        if (rest >= d)
            f += d * ((rest - d) / perMin);
    }
    const std::int64_t ff = f % n, ss = (f / n) % 60, mm = (f / (n * 60)) % 60, hh = f / (n * 3600);
    char buf[48];
    std::snprintf(buf, sizeof buf, "%02lld:%02lld:%02lld%c%02lld", static_cast<long long>(hh), static_cast<long long>(mm),
                  static_cast<long long>(ss), fr.drop ? ';' : ':', static_cast<long long>(ff));
    return buf;
}

bool parseTimecode(const std::string& text, const FrameRate& fr, std::int64_t& frames) {
    int hh = 0, mm = 0, ss = 0, ff = 0;
    char c1 = 0, c2 = 0, c3 = 0;
    int used = 0;
    if (std::sscanf(text.c_str(), " %d%c%d%c%d%c%d %n", &hh, &c1, &mm, &c2, &ss, &c3, &ff, &used) != 7 ||
        static_cast<std::size_t>(used) != text.size())
        return false;
    if (c1 != ':' || c2 != ':' || (c3 != ':' && c3 != ';'))
        return false;
    const int n = nominalFps(fr);
    if (hh < 0 || hh > 99 || mm < 0 || mm > 59 || ss < 0 || ss > 59 || ff < 0 || ff >= n)
        return false;
    std::int64_t total = static_cast<std::int64_t>(n) * 3600 * hh + static_cast<std::int64_t>(n) * 60 * mm +
                         static_cast<std::int64_t>(n) * ss + ff;
    if (fr.drop && n >= 30) {
        const int d = dropPerMinute(fr);
        if (ss == 0 && ff < d && (mm % 10) != 0)
            return false; // esses números de quadro não existem em drop frame
        const int totalMin = 60 * hh + mm;
        total -= static_cast<std::int64_t>(d) * (totalMin - totalMin / 10);
    }
    frames = total;
    return true;
}

} // namespace vc
