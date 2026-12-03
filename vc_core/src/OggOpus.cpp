#include "vc_core/OggOpus.h"

#include <opus.h>

#include <algorithm>
#include <cmath>
#include <cstring>
#include <memory>

namespace vc {
namespace {

constexpr int kOpusRate = 48000;
constexpr int kMaxFrame = 5760; // 120 ms a 48 kHz: maior quadro possível do Opus

std::uint32_t le32(const std::uint8_t* p) {
    return static_cast<std::uint32_t>(p[0]) | (static_cast<std::uint32_t>(p[1]) << 8) |
           (static_cast<std::uint32_t>(p[2]) << 16) | (static_cast<std::uint32_t>(p[3]) << 24);
}

std::int64_t le64(const std::uint8_t* p) {
    return static_cast<std::int64_t>(static_cast<std::uint64_t>(le32(p)) | (static_cast<std::uint64_t>(le32(p + 4)) << 32));
}

struct DecoderDeleter {
    void operator()(OpusDecoder* d) const { opus_decoder_destroy(d); }
};

} // namespace

bool looksLikeOggOpus(const std::uint8_t* data, std::size_t size) {
    if (size < 64 || std::memcmp(data, "OggS", 4) != 0)
        return false;
    const std::size_t limit = std::min<std::size_t>(size, 200) - 8;
    for (std::size_t i = 27; i <= limit; ++i)
        if (std::memcmp(data + i, "OpusHead", 8) == 0)
            return true;
    return false;
}

bool decodeOggOpus(const std::uint8_t* data, std::size_t size, double maxSeconds, DecodedAudio& out,
                   std::string& error) {
    out.mono.clear();
    out.sampleRate = kOpusRate;
    if (!looksLikeOggOpus(data, size)) {
        error = "Não é um arquivo OGG Opus.";
        return false;
    }
    const std::size_t maxSamples = static_cast<std::size_t>(maxSeconds * kOpusRate);

    std::unique_ptr<OpusDecoder, DecoderDeleter> dec;
    int channels = 0;
    int preSkip = 0;
    float gain = 1.0f;
    std::int64_t lastGranule = -1;
    std::uint32_t serial = 0;
    bool haveSerial = false, eos = false;
    int packetIndex = 0; // 0 = OpusHead, 1 = OpusTags, depois áudio
    std::vector<std::uint8_t> packet;
    std::vector<float> pcm(static_cast<std::size_t>(kMaxFrame) * 2);
    std::vector<float> interleaved; // tudo decodificado, intercalado

    std::size_t pos = 0;
    while (pos + 27 <= size && !eos) {
        if (std::memcmp(data + pos, "OggS", 4) != 0) {
            error = "Arquivo OGG corrompido.";
            return false;
        }
        const std::uint8_t headerType = data[pos + 5];
        const std::int64_t granule = le64(data + pos + 6);
        const std::uint32_t pageSerial = le32(data + pos + 14);
        const int nSeg = data[pos + 26];
        if (pos + 27 + static_cast<std::size_t>(nSeg) > size) {
            error = "Arquivo OGG cortado no meio.";
            return false;
        }
        const std::uint8_t* seg = data + pos + 27;
        std::size_t payload = 0;
        for (int i = 0; i < nSeg; ++i)
            payload += seg[i];
        const std::size_t bodyStart = pos + 27 + static_cast<std::size_t>(nSeg);
        if (bodyStart + payload > size) {
            error = "Arquivo OGG cortado no meio.";
            return false;
        }
        pos = bodyStart + payload;

        if (!haveSerial) {
            serial = pageSerial;
            haveSerial = true;
        } else if (pageSerial != serial) {
            continue; // outro fluxo lógico (ex.: capa): ignora
        }
        if ((headerType & 0x01) == 0)
            packet.clear(); // página que não continua o pacote anterior
        if (granule >= 0)
            lastGranule = granule;
        eos = (headerType & 0x04) != 0;

        std::size_t off = bodyStart;
        for (int i = 0; i < nSeg; ++i) {
            packet.insert(packet.end(), data + off, data + off + seg[i]);
            off += seg[i];
            if (seg[i] == 255)
                continue; // pacote continua no próximo segmento
            // pacote completo
            if (packetIndex == 0) {
                if (packet.size() < 19 || std::memcmp(packet.data(), "OpusHead", 8) != 0) {
                    error = "Cabeçalho Opus inválido.";
                    return false;
                }
                channels = packet[9];
                preSkip = packet[10] | (packet[11] << 8);
                const int gainQ8 = static_cast<std::int16_t>(packet[16] | (packet[17] << 8));
                gain = std::pow(10.0f, static_cast<float>(gainQ8) / (20.0f * 256.0f));
                const int family = packet[18];
                if (family != 0 || (channels != 1 && channels != 2)) {
                    error = "Só áudio Opus mono ou estéreo é suportado.";
                    return false;
                }
                int err = 0;
                dec.reset(opus_decoder_create(kOpusRate, channels, &err));
                if (!dec || err != OPUS_OK) {
                    error = "Não consegui iniciar o decodificador Opus.";
                    return false;
                }
            } else if (packetIndex >= 2 && dec) {
                const int n = opus_decode_float(dec.get(), packet.data(), static_cast<opus_int32>(packet.size()),
                                                pcm.data(), kMaxFrame, 0);
                if (n < 0) {
                    error = "Falha ao decodificar o áudio Opus.";
                    return false;
                }
                if ((interleaved.size() / static_cast<std::size_t>(channels)) + static_cast<std::size_t>(n) >
                    maxSamples + static_cast<std::size_t>(preSkip) + kMaxFrame) {
                    error = "O som é longo demais (máximo " + std::to_string(static_cast<int>(maxSeconds)) + " s).";
                    return false;
                }
                interleaved.insert(interleaved.end(), pcm.begin(), pcm.begin() + static_cast<std::ptrdiff_t>(n) * channels);
            }
            ++packetIndex;
            packet.clear();
        }
    }
    if (!dec || interleaved.empty()) {
        error = "O arquivo Opus não tem áudio.";
        return false;
    }

    const std::size_t frames = interleaved.size() / static_cast<std::size_t>(channels);
    std::size_t begin = std::min<std::size_t>(static_cast<std::size_t>(preSkip), frames);
    std::size_t end = frames;
    if (lastGranule > 0) // o último "granule" diz quantas amostras valem de verdade (corta o enchimento do final)
        end = std::min<std::size_t>(end, static_cast<std::size_t>(lastGranule));
    if (end <= begin) {
        error = "O arquivo Opus não tem áudio.";
        return false;
    }
    if (end - begin > maxSamples) {
        error = "O som é longo demais (máximo " + std::to_string(static_cast<int>(maxSeconds)) + " s).";
        return false;
    }
    out.mono.resize(end - begin);
    for (std::size_t i = begin; i < end; ++i) {
        float v = 0.0f;
        for (int c = 0; c < channels; ++c)
            v += interleaved[i * static_cast<std::size_t>(channels) + static_cast<std::size_t>(c)];
        out.mono[i - begin] = v / static_cast<float>(channels) * gain;
    }
    return true;
}

} // namespace vc
