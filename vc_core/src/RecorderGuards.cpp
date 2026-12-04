#include <vc_core/RecorderGuards.h>

namespace vc {

DiskLevel diskLevel(std::uint64_t freeBytes) noexcept {
    if (freeBytes < kDiskStopBytes)
        return DiskLevel::Stop;
    if (freeBytes < kDiskCriticalBytes)
        return DiskLevel::Critical;
    if (freeBytes < kDiskLowBytes)
        return DiskLevel::Low;
    return DiskLevel::Ok;
}

double minutesOfRecordingLeft(std::uint64_t freeBytes, double sampleRate) noexcept {
    if (!(sampleRate > 0.0))
        return 0.0;
    return static_cast<double>(freeBytes) / (sampleRate * 4.0 * 60.0);
}

bool darkTextOn(std::uint32_t rgb) noexcept {
    const double r = static_cast<double>((rgb >> 16) & 0xFF), g = static_cast<double>((rgb >> 8) & 0xFF),
                 b = static_cast<double>(rgb & 0xFF);
    // brilho percebido (pesos de luminância); acima de ~60% o texto preto lê melhor
    return (0.299 * r + 0.587 * g + 0.114 * b) / 255.0 > 0.6;
}

} // namespace vc
