#include <vc_core/Mp3Encoder.h>

#ifdef _WIN32
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>

#include <mfapi.h>
#include <mferror.h>
#include <mfidl.h>
#include <mfreadwrite.h>
#include <wrl/client.h>

#include <algorithm>
#include <cmath>
#include <vector>

#pragma comment(lib, "mfplat.lib")
#pragma comment(lib, "mfreadwrite.lib")
#pragma comment(lib, "mfuuid.lib")
#pragma comment(lib, "ole32.lib")

using Microsoft::WRL::ComPtr;

namespace vc {

namespace {
// Liga o Media Foundation durante a vida do objeto.
struct MfSession {
    HRESULT hr = MFStartup(MF_VERSION, MFSTARTUP_LITE);
    ~MfSession() {
        if (SUCCEEDED(hr))
            MFShutdown();
    }
};

std::vector<float> resampleLinear(const float* x, std::int64_t n, double from, double to) {
    const auto outN = static_cast<std::int64_t>(std::llround(static_cast<double>(n) * to / from));
    std::vector<float> out(static_cast<std::size_t>(std::max<std::int64_t>(outN, 0)));
    for (std::int64_t i = 0; i < outN; ++i) {
        const double p = static_cast<double>(i) * from / to;
        const auto i0 = static_cast<std::int64_t>(p);
        const auto i1 = std::min(i0 + 1, n - 1);
        const float f = static_cast<float>(p - static_cast<double>(i0));
        out[static_cast<std::size_t>(i)] = x[i0] + (x[i1] - x[i0]) * f;
    }
    return out;
}

Status tryEncode(const std::filesystem::path& file, const float* x, std::int64_t n, UINT32 rate, UINT32 channels, UINT32 kbps) {
    ComPtr<IMFSinkWriter> writer;
    if (FAILED(MFCreateSinkWriterFromURL(file.c_str(), nullptr, nullptr, &writer)))
        return Status::fail("Não foi possível criar o arquivo MP3 (a pasta existe e dá para gravar nela?).");

    ComPtr<IMFMediaType> out;
    MFCreateMediaType(&out);
    out->SetGUID(MF_MT_MAJOR_TYPE, MFMediaType_Audio);
    out->SetGUID(MF_MT_SUBTYPE, MFAudioFormat_MP3);
    out->SetUINT32(MF_MT_AUDIO_SAMPLES_PER_SECOND, rate);
    out->SetUINT32(MF_MT_AUDIO_NUM_CHANNELS, channels);
    out->SetUINT32(MF_MT_AUDIO_AVG_BYTES_PER_SECOND, kbps * 125);
    out->SetUINT32(MF_MT_AUDIO_BLOCK_ALIGNMENT, 1);
    DWORD stream = 0;
    if (FAILED(writer->AddStream(out.Get(), &stream)))
        return Status::fail("Este Windows não tem codificador MP3 para esse formato.");

    ComPtr<IMFMediaType> in;
    MFCreateMediaType(&in);
    in->SetGUID(MF_MT_MAJOR_TYPE, MFMediaType_Audio);
    in->SetGUID(MF_MT_SUBTYPE, MFAudioFormat_PCM);
    in->SetUINT32(MF_MT_AUDIO_BITS_PER_SAMPLE, 16);
    in->SetUINT32(MF_MT_AUDIO_SAMPLES_PER_SECOND, rate);
    in->SetUINT32(MF_MT_AUDIO_NUM_CHANNELS, channels);
    in->SetUINT32(MF_MT_AUDIO_BLOCK_ALIGNMENT, channels * 2);
    in->SetUINT32(MF_MT_AUDIO_AVG_BYTES_PER_SECOND, rate * channels * 2);
    if (FAILED(writer->SetInputMediaType(stream, in.Get(), nullptr)))
        return Status::fail("O codificador MP3 do Windows recusou o formato de entrada.");
    if (FAILED(writer->BeginWriting()))
        return Status::fail("Não foi possível começar a gravar o MP3.");

    const std::int64_t chunk = rate; // 1 s por vez
    LONGLONG time = 0;
    for (std::int64_t pos = 0; pos < n; pos += chunk) {
        const auto m = std::min(chunk, n - pos);
        const DWORD bytes = static_cast<DWORD>(m * channels * 2);
        ComPtr<IMFMediaBuffer> buf;
        if (FAILED(MFCreateMemoryBuffer(bytes, &buf)))
            return Status::fail("Memória insuficiente para exportar.");
        BYTE* dst = nullptr;
        buf->Lock(&dst, nullptr, nullptr);
        auto* s16 = reinterpret_cast<std::int16_t*>(dst);
        for (std::int64_t i = 0; i < m; ++i) {
            const float v = std::clamp(x[pos + i], -1.0f, 1.0f);
            const auto q = static_cast<std::int16_t>(std::lround(v * 32767.0f));
            for (UINT32 c = 0; c < channels; ++c)
                *s16++ = q;
        }
        buf->Unlock();
        buf->SetCurrentLength(bytes);
        ComPtr<IMFSample> sample;
        MFCreateSample(&sample);
        sample->AddBuffer(buf.Get());
        const LONGLONG dur = static_cast<LONGLONG>(m) * 10000000LL / rate;
        sample->SetSampleTime(time);
        sample->SetSampleDuration(dur);
        time += dur;
        if (FAILED(writer->WriteSample(stream, sample.Get())))
            return Status::fail("Falha ao codificar o MP3.");
    }
    if (FAILED(writer->Finalize()))
        return Status::fail("Falha ao finalizar o MP3.");
    return Status::success();
}
} // namespace

Status encodeMp3(const std::filesystem::path& file, const float* mono, std::int64_t frames, double sampleRate, int kbps) {
    if (frames <= 0 || sampleRate <= 0)
        return Status::fail("Não há áudio para exportar.");
    static constexpr int kRates[] = {32000, 44100, 48000};
    if (std::find(std::begin(kRates), std::end(kRates), static_cast<int>(std::lround(sampleRate))) == std::end(kRates)) {
        const auto r = resampleLinear(mono, frames, sampleRate, 48000.0);
        return encodeMp3(file, r.data(), static_cast<std::int64_t>(r.size()), 48000.0, kbps);
    }
    MfSession mf;
    if (FAILED(mf.hr))
        return Status::fail("O Media Foundation do Windows não está disponível.");
    std::error_code ec;
    std::filesystem::remove(file, ec);
    const auto rate = static_cast<UINT32>(std::lround(sampleRate));
    auto st = tryEncode(file, mono, frames, rate, 1, static_cast<UINT32>(kbps));
    if (!st) { // alguns Windows só aceitam estéreo no codificador MP3
        std::filesystem::remove(file, ec);
        auto st2 = tryEncode(file, mono, frames, rate, 2, static_cast<UINT32>(kbps));
        if (st2)
            return st2;
        std::filesystem::remove(file, ec);
        return st;
    }
    return st;
}

} // namespace vc
#else
namespace vc {
Status encodeMp3(const std::filesystem::path&, const float*, std::int64_t, double, int) {
    return Status::fail("Exportar MP3 só funciona no Windows.");
}
} // namespace vc
#endif
