#include <vc_dsp/ClipPlayer.h>

#include <algorithm>

namespace vc {

void ClipPlayer::setClip(int slot, std::unique_ptr<Clip> clip) {
    if (slot < 0 || slot >= kSlots)
        return;
    const auto s = static_cast<std::size_t>(slot);
    slots_[s].store(clip.get(), std::memory_order_release);
    if (owned_[s])
        retired_.push_back({std::move(owned_[s]), std::chrono::steady_clock::now()});
    owned_[s] = std::move(clip);
}

bool ClipPlayer::hasClip(int slot) const noexcept {
    return slot >= 0 && slot < kSlots && slots_[static_cast<std::size_t>(slot)].load(std::memory_order_acquire) != nullptr;
}

void ClipPlayer::trigger(int slot) noexcept {
    if (slot >= 0 && slot < kSlots)
        trig_[static_cast<std::size_t>(slot)].fetch_add(1, std::memory_order_release);
}

void ClipPlayer::stopAll() noexcept { stopCount_.fetch_add(1, std::memory_order_release); }

bool ClipPlayer::playing(int slot) const noexcept {
    return slot >= 0 && slot < kSlots && active_[static_cast<std::size_t>(slot)].load(std::memory_order_relaxed);
}

void ClipPlayer::collectGarbage() {
    const auto now = std::chrono::steady_clock::now();
    std::erase_if(retired_, [&](const Retired& r) { return now - r.since > std::chrono::seconds(kRetireSeconds); });
}

void ClipPlayer::mixInto(float* out, int n) noexcept {
    // novos disparos / parar tudo
    if (const auto sc = stopCount_.load(std::memory_order_acquire); sc != seenStop_) {
        seenStop_ = sc;
        for (auto& v : voices_)
            if (v.clip)
                v.stopping = true;
    }
    for (int s = 0; s < kSlots; ++s) {
        const auto si = static_cast<std::size_t>(s);
        const auto t = trig_[si].load(std::memory_order_acquire);
        if (t == seen_[si])
            continue;
        seen_[si] = t;
        const Clip* clip = slots_[si].load(std::memory_order_acquire);
        if (!clip || clip->samples.empty())
            continue;
        // recomeça o mesmo slot; senão usa uma voz livre, senão rouba a mais adiantada
        Voice* target = nullptr;
        for (auto& v : voices_)
            if (v.clip && v.slot == s)
                target = &v;
        if (!target)
            for (auto& v : voices_)
                if (!v.clip) {
                    target = &v;
                    break;
                }
        if (!target)
            target = &*std::max_element(voices_.begin(), voices_.end(),
                                        [](const Voice& a, const Voice& b) { return a.pos < b.pos; });
        *target = Voice{clip, s, 0, 1.0f, false};
    }

    const float master = master_.load(std::memory_order_relaxed);
    std::array<bool, kSlots> any{};
    for (auto& v : voices_) {
        if (!v.clip)
            continue;
        const auto& d = v.clip->samples;
        const float g = v.clip->gain * master;
        int i = 0;
        for (; i < n && v.pos < d.size(); ++i, ++v.pos) {
            if (v.stopping) {
                v.fade -= 1.0f / 256.0f; // ~5 ms
                if (v.fade <= 0.0f) {
                    v.pos = d.size();
                    break;
                }
            }
            out[i] += d[v.pos] * g * v.fade;
        }
        if (v.pos >= d.size())
            v = Voice{};
        else
            any[static_cast<std::size_t>(v.slot)] = true;
    }
    for (int s = 0; s < kSlots; ++s)
        active_[static_cast<std::size_t>(s)].store(any[static_cast<std::size_t>(s)], std::memory_order_relaxed);
}

} // namespace vc
