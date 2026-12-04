#include <vc_core/Recording.h>

#include <nlohmann/json.hpp>

#include <algorithm>
#include <charconv>
#include <cmath>
#include <cstring>
#include <fstream>

namespace vc {

namespace {
constexpr MarkerCategory kCategories[kMarkerCategoryCount] = {
    {"Water Power", 0x0080E8},
    {"Liquid / Water", 0x00CED1},
    {"Positive Power / Aura / Acid", 0x00AA00},
    {"Light Power", 0xF09C00},
    {"Fire Power / Impacts", 0xE02A00},
    {"Corte / Bainha / Espada", 0xFF40C8},
    {"Void Power / Evil BG", 0x9010FF},
    {"Esquiva / Bloqueio", 0xC0306E},
    {"Soco / Chute / Cinematic", 0xFFA0B8},
    {"Gun Sounds / Tech / Sistema", 0xA090C8},
    {"Ice Power", 0x98E0FF},
    {"Rise", 0x78DC00},
    {"Monsters", 0xDCEC60},
    {"Coisas Quebrando", 0xC09060},
    {"Table Hit / Ground Power / Debris", 0x6C5040},
    {"Queda / Pouso / Outros", 0xF4E8DC},
};
constexpr std::size_t kNone = static_cast<std::size_t>(-1);
} // namespace

const MarkerCategory& markerCategory(int index) {
    if (index < 0 || index >= kMarkerCategoryCount)
        index = kMarkerCategoryCount - 1;
    return kCategories[index];
}

const char* markerShortName(int index) {
    static constexpr const char* k[kMarkerCategoryCount] = {
        "Água",   "Líquido", "Aura",    "Luz",     "Fogo",     "Espada", "Sombrio", "Esquiva",
        "Soco",   "Tecnologia", "Gelo", "Subida",  "Monstros", "Quebra", "Impacto", "Outros"};
    if (index < 0 || index >= kMarkerCategoryCount)
        index = kMarkerCategoryCount - 1;
    return k[index];
}

const char* markerResolveColor(int index) {
    static constexpr const char* k[kMarkerCategoryCount] = {"Blue",    "Cyan",  "Green", "Yellow", "Red",   "Pink",
                                                            "Purple",  "Fuchsia", "Rose", "Lavender", "Sky", "Mint",
                                                            "Lemon",   "Sand",  "Cocoa", "Cream"};
    if (index < 0 || index >= kMarkerCategoryCount)
        index = kMarkerCategoryCount - 1;
    return k[index];
}

// ---------------------------------------------------------------------------------------------------------------
void Recording::reset(std::vector<float> samples, double sampleRate, std::vector<Label> labels) {
    a_ = std::move(samples);
    sr_ = sampleRate;
    labels_ = std::move(labels);
    for (auto& l : labels_) {
        l.start = std::clamp<std::int64_t>(l.start, 0, frames());
        l.end = std::clamp<std::int64_t>(l.end, l.start, frames());
        if (l.category < 0 || l.category >= kMarkerCategoryCount)
            l.category = kMarkerCategoryCount - 1;
    }
    normalizeTakes(); // também ordena
    history_.clear();
    cursor_ = savedCursor_ = 0;
    blocks_.clear();
    validBlocks_ = 0;
}

void Recording::clearHistory() noexcept {
    history_.clear();
    cursor_ = 0;
    savedCursor_ = kNone;
}

void Recording::append(const float* x, std::int64_t n) {
    if (n <= 0)
        return;
    a_.insert(a_.end(), x, x + n);
    savedCursor_ = kNone; // gravação nova: sempre "não salva"
}

void Recording::clampRange(std::int64_t& a, std::int64_t& b) const {
    if (a > b)
        std::swap(a, b);
    a = std::clamp<std::int64_t>(a, 0, frames());
    b = std::clamp<std::int64_t>(b, 0, frames());
}

void Recording::sortLabels() {
    std::stable_sort(labels_.begin(), labels_.end(), [](const Label& x, const Label& y) { return x.start < y.start; });
}

void Recording::invalidatePeaks(std::int64_t fromFrame) const {
    validBlocks_ = std::min<std::size_t>(validBlocks_, static_cast<std::size_t>(std::max<std::int64_t>(0, fromFrame) / kBlock));
}

void Recording::shiftLabels(std::int64_t pos, std::int64_t removedLen, std::int64_t newLen) {
    if (newLen != removedLen) {
        const std::int64_t delta = newLen - removedLen;
        const auto f = [&](std::int64_t p) {
            if (removedLen == 0)
                return p > pos ? p + delta : p;
            if (p >= pos + removedLen)
                return p + delta;
            return p > pos ? pos : p;
        };
        for (auto& l : labels_) {
            l.start = f(l.start);
            l.end = f(l.end);
        }
    }
    for (auto& l : labels_) {
        l.start = std::clamp<std::int64_t>(l.start, 0, frames());
        l.end = std::clamp<std::int64_t>(l.end, l.start, frames());
    }
    sortLabels();
}

void Recording::normalizeTakes() {
    const auto n0 = frames();
    for (auto& l : labels_)
        if (l.take) {
            l.start = std::clamp<std::int64_t>(l.start, 0, n0);
            l.end = std::clamp<std::int64_t>(l.end, l.start, n0);
        }
    sortLabels();
    // takes nunca se sobrepõem (um projeto de fora pode vir malformado): o fim de cada um é cortado no início do próximo
    Label* prev = nullptr;
    for (auto& l : labels_) {
        if (!l.take)
            continue;
        if (prev && prev->end > l.start)
            prev->end = l.start;
        prev = &l;
    }
    std::erase_if(labels_, [](const Label& l) { return l.take && l.end <= l.start; });
    int n = 0, maxId = 0;
    for (const auto& l : labels_)
        if (l.take)
            maxId = std::max(maxId, l.id);
    std::vector<int> seen;
    for (auto& l : labels_)
        if (l.take) {
            l.text = std::to_string(++n);
            if (l.id <= 0 || std::find(seen.begin(), seen.end(), l.id) != seen.end())
                l.id = ++maxId; // sem identificador (ou repetido, de projeto antigo): ganha um novo
            seen.push_back(l.id);
        }
}

void Recording::dropMarkersOfDeletedVoices(const std::vector<std::pair<std::int64_t, std::int64_t>>& zones, const std::vector<Label>& takesBefore) {
    if (zones.empty())
        return;
    const auto inZone = [&](std::int64_t a, std::int64_t b) { // [a,b) inteiro dentro de uma zona apagada
        for (const auto& z : zones)
            if (a >= z.first && b <= z.second)
                return true;
        return false;
    };
    std::erase_if(labels_, [&](const Label& l) {
        if (l.take)
            return false;
        for (const auto& t : takesBefore)
            if (l.start >= t.start && l.start < t.end)
                return inZone(t.start, t.end); // o marcador pertence a uma voz: some só se a voz inteira some
        return false; // marcador de áudio aberto, sem voz: continua colapsando no ponto da emenda
    });
}

bool Recording::apply(std::int64_t pos, std::int64_t removedLen, std::vector<float> with, const LabelMap* map,
                      const std::vector<std::pair<std::int64_t, std::int64_t>>* drop) {
    pos = std::clamp<std::int64_t>(pos, 0, frames());
    removedLen = std::clamp<std::int64_t>(removedLen, 0, frames() - pos);
    if (removedLen == 0 && with.empty())
        return false;
    Step s;
    s.pos = pos;
    s.removed.assign(a_.begin() + pos, a_.begin() + pos + removedLen);
    s.labelsBefore = labels_;
    const std::vector<Label> takesBefore = takes(); // posições antigas, antes de o áudio andar
    if (static_cast<std::int64_t>(with.size()) == removedLen) {
        std::copy(with.begin(), with.end(), a_.begin() + pos);
    } else {
        a_.erase(a_.begin() + pos, a_.begin() + pos + removedLen);
        a_.insert(a_.begin() + pos, with.begin(), with.end());
    }
    invalidatePeaks(pos);
    if (map) {
        for (auto& l : labels_) {
            const bool point = l.end == l.start;
            l.start = (*map)(l.start, false);
            l.end = point ? l.start : std::max((*map)(l.end, true), l.start);
        }
    }
    // Apagar uma voz inteira leva junto os marcadores dela (senão ficariam colados no ponto da emenda).
    if (with.empty() || drop) {
        std::vector<std::pair<std::int64_t, std::int64_t>> zones;
        if (drop)
            zones = *drop;
        else if (!map)
            zones.emplace_back(pos, pos + removedLen);
        dropMarkersOfDeletedVoices(zones, takesBefore);
    }
    shiftLabels(pos, removedLen, map ? removedLen : static_cast<std::int64_t>(with.size())); // com mapa, só ajusta limites e ordena
    normalizeTakes();
    s.inserted = std::move(with);
    s.labelsAfter = labels_;

    history_.resize(cursor_); // refazer some ao editar de novo
    if (savedCursor_ != kNone && savedCursor_ > cursor_)
        savedCursor_ = kNone;
    history_.push_back(std::move(s));
    ++cursor_;
    if (history_.size() > kMaxHistory) {
        history_.erase(history_.begin());
        --cursor_;
        if (savedCursor_ != kNone)
            savedCursor_ = savedCursor_ == 0 ? kNone : savedCursor_ - 1;
    }
    return true;
}

void Recording::pushLabelsOnly(std::vector<Label> before) {
    Step s;
    s.labelsBefore = std::move(before);
    s.labelsAfter = labels_;
    history_.resize(cursor_);
    if (savedCursor_ != kNone && savedCursor_ > cursor_)
        savedCursor_ = kNone;
    history_.push_back(std::move(s));
    ++cursor_;
    if (history_.size() > kMaxHistory) {
        history_.erase(history_.begin());
        --cursor_;
        if (savedCursor_ != kNone)
            savedCursor_ = savedCursor_ == 0 ? kNone : savedCursor_ - 1;
    }
}

// ---- edições --------------------------------------------------------------------------------------------------
bool Recording::deleteRange(std::int64_t a, std::int64_t b) {
    clampRange(a, b);
    return b > a && apply(a, b - a, {});
}

bool Recording::trimTo(std::int64_t a, std::int64_t b) {
    clampRange(a, b);
    if (b <= a || (a == 0 && b == frames()))
        return false;
    std::vector<float> keep(a_.begin() + a, a_.begin() + b);
    return apply(0, frames(), std::move(keep));
}

bool Recording::silenceRange(std::int64_t a, std::int64_t b) {
    clampRange(a, b);
    return b > a && apply(a, b - a, std::vector<float>(static_cast<std::size_t>(b - a), 0.0f));
}

bool Recording::insertSilence(std::int64_t at, std::int64_t n) {
    return n > 0 && apply(at, 0, std::vector<float>(static_cast<std::size_t>(n), 0.0f));
}

bool Recording::paste(std::int64_t at, const std::vector<float>& clip) {
    return !clip.empty() && apply(at, 0, clip);
}

bool Recording::fadeIn(std::int64_t a, std::int64_t b) {
    clampRange(a, b);
    if (b <= a)
        return false;
    auto v = copyRange(a, b);
    const auto n = static_cast<double>(v.size());
    for (std::size_t i = 0; i < v.size(); ++i)
        v[i] *= static_cast<float>(static_cast<double>(i) / n);
    return apply(a, b - a, std::move(v));
}

bool Recording::fadeOut(std::int64_t a, std::int64_t b) {
    clampRange(a, b);
    if (b <= a)
        return false;
    auto v = copyRange(a, b);
    const auto n = static_cast<double>(v.size());
    for (std::size_t i = 0; i < v.size(); ++i)
        v[i] *= static_cast<float>(1.0 - static_cast<double>(i + 1) / n);
    return apply(a, b - a, std::move(v));
}

bool Recording::amplify(std::int64_t a, std::int64_t b, float gainDb) {
    clampRange(a, b);
    if (b <= a || gainDb == 0.0f)
        return false;
    auto v = copyRange(a, b);
    const float g = std::pow(10.0f, gainDb / 20.0f);
    for (auto& s : v)
        s *= g;
    return apply(a, b - a, std::move(v));
}

bool Recording::gainRamp(std::int64_t a, std::int64_t b, float fromDb, float toDb) {
    clampRange(a, b);
    if (b <= a || (fromDb == 0.0f && toDb == 0.0f))
        return false;
    auto v = copyRange(a, b);
    const auto n = static_cast<double>(v.size());
    for (std::size_t i = 0; i < v.size(); ++i) {
        const double t = n > 1.0 ? static_cast<double>(i) / (n - 1.0) : 0.0;
        const double db = static_cast<double>(fromDb) + (static_cast<double>(toDb) - static_cast<double>(fromDb)) * t;
        v[i] *= static_cast<float>(std::pow(10.0, db / 20.0));
    }
    return apply(a, b - a, std::move(v));
}

bool Recording::normalize(std::int64_t a, std::int64_t b, float peakDb) {
    clampRange(a, b);
    if (b <= a)
        return false;
    auto v = copyRange(a, b);
    float peak = 0.0f;
    for (float s : v)
        peak = std::max(peak, std::fabs(s));
    if (peak < 1e-9f)
        return false;
    const float g = std::pow(10.0f, peakDb / 20.0f) / peak;
    if (std::fabs(g - 1.0f) < 1e-6f)
        return false;
    for (auto& s : v)
        s *= g;
    return apply(a, b - a, std::move(v));
}

bool Recording::reverse(std::int64_t a, std::int64_t b) {
    clampRange(a, b);
    if (b - a < 2)
        return false;
    auto v = copyRange(a, b);
    std::reverse(v.begin(), v.end());
    return apply(a, b - a, std::move(v));
}

bool Recording::replaceRange(std::int64_t a, std::int64_t b, std::vector<float> with) {
    clampRange(a, b);
    return apply(a, b - a, std::move(with));
}

std::vector<float> Recording::copyRange(std::int64_t a, std::int64_t b) const {
    clampRange(a, b);
    return std::vector<float>(a_.begin() + a, a_.begin() + b);
}

// ---- marcadores ------------------------------------------------------------------------------------------------
int Recording::addLabel(std::int64_t start, std::int64_t end, int category, std::string text) {
    if (start > end)
        std::swap(start, end);
    Label l;
    l.start = std::clamp<std::int64_t>(start, 0, frames());
    l.end = std::clamp<std::int64_t>(end, l.start, frames());
    l.category = (category < 0 || category >= kMarkerCategoryCount) ? kMarkerCategoryCount - 1 : category;
    l.text = std::move(text);
    auto before = labels_;
    labels_.push_back(l);
    sortLabels();
    pushLabelsOnly(std::move(before));
    for (std::size_t i = 0; i < labels_.size(); ++i)
        if (labels_[i] == l)
            return static_cast<int>(i);
    return 0;
}

int Recording::addLabels(const std::vector<Label>& list) {
    if (list.empty())
        return 0;
    auto before = labels_;
    for (auto l : list) {
        if (l.start > l.end)
            std::swap(l.start, l.end);
        l.start = std::clamp<std::int64_t>(l.start, 0, frames());
        l.end = std::clamp<std::int64_t>(l.end, l.start, frames());
        if (l.category < 0 || l.category >= kMarkerCategoryCount)
            l.category = kMarkerCategoryCount - 1;
        labels_.push_back(std::move(l));
    }
    sortLabels();
    pushLabelsOnly(std::move(before));
    return static_cast<int>(list.size());
}

bool Recording::removeLabel(int index) {
    if (index < 0 || index >= static_cast<int>(labels_.size()))
        return false;
    auto before = labels_;
    labels_.erase(labels_.begin() + index);
    pushLabelsOnly(std::move(before));
    return true;
}

bool Recording::updateLabel(int index, const Label& nl) {
    if (index < 0 || index >= static_cast<int>(labels_.size()))
        return false;
    Label l = nl;
    if (l.start > l.end)
        std::swap(l.start, l.end);
    l.start = std::clamp<std::int64_t>(l.start, 0, frames());
    l.end = std::clamp<std::int64_t>(l.end, l.start, frames());
    if (l.category < 0 || l.category >= kMarkerCategoryCount)
        l.category = kMarkerCategoryCount - 1;
    if (l == labels_[static_cast<std::size_t>(index)])
        return false;
    auto before = labels_;
    labels_[static_cast<std::size_t>(index)] = l;
    sortLabels();
    pushLabelsOnly(std::move(before));
    return true;
}

int Recording::labelAt(std::int64_t frame) const {
    for (int i = 0; i < static_cast<int>(labels_.size()); ++i) {
        const auto& l = labels_[static_cast<std::size_t>(i)];
        if (l.take)
            continue;
        if (l.end > l.start ? (frame >= l.start && frame < l.end) : frame == l.start)
            return i;
    }
    return -1;
}

// ---- takes ----------------------------------------------------------------------------------------------------
int Recording::endTake(std::int64_t start) {
    start = std::clamp<std::int64_t>(start, 0, frames());
    if (frames() <= start)
        return -1;
    auto before = labels_;
    Label t;
    t.start = start;
    t.end = frames();
    t.take = true;
    labels_.push_back(std::move(t));
    normalizeTakes();
    // Gravar entra no desfazer: um passo "acrescentado" que não guarda cópia do áudio (ele já está em a_). Ao desfazer,
    // o trecho passa para o passo, para o refazer poder devolvê-lo.
    Step s;
    s.appended = true;
    s.pos = start;
    s.labelsBefore = std::move(before);
    s.labelsAfter = labels_;
    history_.resize(cursor_);
    history_.push_back(std::move(s));
    ++cursor_;
    if (history_.size() > kMaxHistory) {
        history_.erase(history_.begin());
        --cursor_;
    }
    savedCursor_ = kNone;
    return takeCount() - 1;
}

int Recording::takeCount() const noexcept {
    return static_cast<int>(std::count_if(labels_.begin(), labels_.end(), [](const Label& l) { return l.take; }));
}

std::vector<Label> Recording::takes() const {
    std::vector<Label> out;
    for (const auto& l : labels_)
        if (l.take)
            out.push_back(l);
    return out;
}

std::int64_t Recording::takeStartAt(std::int64_t frame) const {
    std::int64_t found = -1;
    for (const auto& l : labels_) {
        if (!l.take)
            continue;
        if (frame >= l.start && (frame < l.end || (frame == l.end && frame == frames())))
            found = l.start;
    }
    return found;
}

bool Recording::moveTake(int from, int to) {
    const auto tk = takes();
    const int n = static_cast<int>(tk.size());
    if (from < 0 || to < 0 || from >= n || to >= n || from == to)
        return false;
    const std::int64_t xa = tk[static_cast<std::size_t>(from)].start, xb = tk[static_cast<std::size_t>(from)].end;
    const bool earlier = to < from;
    const std::int64_t ya = earlier ? tk[static_cast<std::size_t>(to)].start : xb;
    const std::int64_t yb = earlier ? xa : tk[static_cast<std::size_t>(to)].end;
    const std::int64_t lx = xb - xa, ly = yb - ya;
    if (lx <= 0 || ly < 0 || xa < 0 || ya < 0 || xb > frames() || yb > frames() || (earlier ? yb != xa : ya != xb))
        return false; // takes fora do lugar ou fora do áudio: não mexe
    const std::int64_t base = earlier ? ya : xa; // início da região reescrita
    std::vector<float> merged;
    merged.reserve(static_cast<std::size_t>(lx + ly));
    const auto put = [&](std::int64_t a, std::int64_t b) { merged.insert(merged.end(), a_.begin() + a, a_.begin() + b); };
    if (earlier) {
        put(xa, xb);
        put(ya, yb);
    } else {
        put(ya, yb);
        put(xa, xb);
    }
    const std::int64_t dx = earlier ? -ly : ly;  // quanto o take anda
    const std::int64_t dy = earlier ? lx : -lx;  // quanto o trecho que ele atravessa anda
    const LabelMap map = [=](std::int64_t p, bool isEnd) {
        const bool inX = isEnd ? (p > xa && p <= xb) : (p >= xa && p < xb);
        if (inX)
            return p + dx;
        const bool inY = isEnd ? (p > ya && p <= yb) : (p >= ya && p < yb);
        return inY ? p + dy : p;
    };
    return apply(base, lx + ly, std::move(merged), &map);
}

bool Recording::splitTake(std::int64_t frame) {
    for (std::size_t i = 0; i < labels_.size(); ++i) {
        if (!labels_[i].take || frame <= labels_[i].start || frame >= labels_[i].end)
            continue;
        auto before = labels_;
        Label second;
        second.take = true;
        second.start = frame;
        second.end = labels_[i].end;
        labels_[i].end = frame;
        labels_.push_back(std::move(second));
        normalizeTakes();
        pushLabelsOnly(std::move(before));
        return true;
    }
    return false;
}

int Recording::setTakeMarker(std::int64_t frame, int category) {
    if (category < 0 || category >= kMarkerCategoryCount)
        category = kMarkerCategoryCount - 1;
    std::int64_t at = -1;
    for (const auto& l : labels_)
        if (l.take && frame >= l.start && (frame < l.end || (frame == l.end && l.end == frames()))) {
            at = l.start;
            break;
        }
    if (at < 0)
        return -1;
    auto before = labels_;
    std::string text;
    bool had = false;
    for (const auto& l : labels_)
        if (!l.take && l.start == at && l.end == at) {
            if (l.category == category)
                return -1;
            if (!had)
                text = l.text;
            had = true;
        }
    std::erase_if(labels_, [&](const Label& l) { return !l.take && l.start == at && l.end == at; });
    Label m;
    m.start = m.end = at;
    m.category = category;
    m.text = std::move(text);
    labels_.push_back(std::move(m));
    sortLabels();
    pushLabelsOnly(std::move(before));
    for (std::size_t i = 0; i < labels_.size(); ++i)
        if (!labels_[i].take && labels_[i].start == at && labels_[i].end == at)
            return static_cast<int>(i);
    return -1;
}

bool Recording::renameTake(int index, const std::string& name) {
    int n = -1;
    for (std::size_t i = 0; i < labels_.size(); ++i) {
        if (!labels_[i].take || ++n != index)
            continue;
        if (labels_[i].name == name)
            return false;
        auto before = labels_;
        labels_[i].name = name;
        pushLabelsOnly(std::move(before));
        return true;
    }
    return false;
}

bool Recording::replaceTake(int index, std::vector<float> with) {
    const auto tk = takes();
    if (index < 0 || index >= static_cast<int>(tk.size()) || with.empty())
        return false;
    const std::int64_t a = tk[static_cast<std::size_t>(index)].start, b = tk[static_cast<std::size_t>(index)].end;
    if (a < 0 || b > frames() || b <= a)
        return false;
    const std::int64_t newLen = static_cast<std::int64_t>(with.size()), delta = newLen - (b - a);
    const LabelMap map = [=](std::int64_t p, bool isEnd) {
        (void)isEnd;
        if (p >= b)
            return p + delta;                              // tudo depois anda junto (o fim da própria voz vira a + newLen)
        if (p > a)
            return std::min<std::int64_t>(p, a + newLen);  // dentro da voz: fica, no máximo até o novo fim
        return p;
    };
    return apply(a, b - a, std::move(with), &map);
}

bool Recording::deleteRanges(std::vector<std::pair<std::int64_t, std::int64_t>> ranges) {
    std::erase_if(ranges, [&](auto& r) {
        r.first = std::clamp<std::int64_t>(r.first, 0, frames());
        r.second = std::clamp<std::int64_t>(r.second, 0, frames());
        return r.second <= r.first;
    });
    if (ranges.empty())
        return false;
    std::sort(ranges.begin(), ranges.end());
    // junta trechos que se tocam ou se sobrepõem
    std::vector<std::pair<std::int64_t, std::int64_t>> m;
    for (const auto& r : ranges) {
        if (!m.empty() && r.first <= m.back().second)
            m.back().second = std::max(m.back().second, r.second);
        else
            m.push_back(r);
    }
    const std::int64_t base = m.front().first, end = m.back().second;
    std::vector<float> kept;
    std::int64_t cur = base;
    for (const auto& r : m) {
        kept.insert(kept.end(), a_.begin() + cur, a_.begin() + r.first);
        cur = r.second;
    }
    // quanto foi apagado antes de cada ponto
    const auto removedBefore = [m](std::int64_t p) {
        std::int64_t total = 0;
        for (const auto& r : m) {
            if (p <= r.first)
                break;
            total += std::min(p, r.second) - r.first;
        }
        return total;
    };
    const LabelMap map = [=](std::int64_t p, bool) { return p - removedBefore(p); };
    return apply(base, end - base, std::move(kept), &map, &m);
}

// ---- desfazer / refazer ----------------------------------------------------------------------------------------
namespace {
void swapRegion(std::vector<float>& a, std::int64_t pos, std::size_t oldLen, const std::vector<float>& with) {
    if (with.size() == oldLen) {
        std::copy(with.begin(), with.end(), a.begin() + pos);
    } else {
        a.erase(a.begin() + pos, a.begin() + pos + static_cast<std::int64_t>(oldLen));
        a.insert(a.begin() + pos, with.begin(), with.end());
    }
}
} // namespace

bool Recording::undo() {
    if (cursor_ == 0)
        return false;
    Step& s = history_[cursor_ - 1];
    if (s.appended && s.inserted.empty() && s.pos <= frames())
        s.inserted.assign(a_.begin() + s.pos, a_.end()); // guarda o áudio gravado para o refazer
    swapRegion(a_, s.pos, s.inserted.size(), s.removed);
    invalidatePeaks(s.pos);
    labels_ = s.labelsBefore;
    --cursor_;
    return true;
}

bool Recording::redo() {
    if (cursor_ >= history_.size())
        return false;
    Step& s = history_[cursor_];
    swapRegion(a_, s.pos, s.removed.size(), s.inserted);
    invalidatePeaks(s.pos);
    labels_ = s.labelsAfter;
    if (s.appended)
        s.inserted = {}; // o áudio voltou para a_; a cópia só vale enquanto desfeito
    ++cursor_;
    return true;
}

// ---- forma de onda ---------------------------------------------------------------------------------------------
void Recording::minMax(std::int64_t from, std::int64_t to, float& mn, float& mx) const {
    mn = mx = 0.0f;
    from = std::clamp<std::int64_t>(from, 0, frames());
    to = std::clamp<std::int64_t>(to, 0, frames());
    if (to <= from)
        return;
    const auto scan = [&](std::int64_t i0, std::int64_t i1) {
        for (std::int64_t i = i0; i < i1; ++i) {
            mn = std::min(mn, a_[static_cast<std::size_t>(i)]);
            mx = std::max(mx, a_[static_cast<std::size_t>(i)]);
        }
    };
    const std::int64_t b0 = (from + kBlock - 1) / kBlock, b1 = to / kBlock; // blocos inteiros [b0,b1)
    if (b1 - b0 < 2) {
        scan(from, to);
        return;
    }
    while (validBlocks_ < static_cast<std::size_t>(b1)) {
        if (blocks_.size() <= validBlocks_)
            blocks_.resize(validBlocks_ + 1);
        const auto base = static_cast<std::int64_t>(validBlocks_) * kBlock;
        float lo = 0.0f, hi = 0.0f;
        for (std::int64_t i = base; i < base + kBlock; ++i) {
            lo = std::min(lo, a_[static_cast<std::size_t>(i)]);
            hi = std::max(hi, a_[static_cast<std::size_t>(i)]);
        }
        blocks_[validBlocks_++] = {lo, hi};
    }
    scan(from, b0 * kBlock);
    for (std::int64_t b = b0; b < b1; ++b) {
        mn = std::min(mn, blocks_[static_cast<std::size_t>(b)].first);
        mx = std::max(mx, blocks_[static_cast<std::size_t>(b)].second);
    }
    scan(b1 * kBlock, to);
}

// ---- texto do Audacity -----------------------------------------------------------------------------------------
namespace {
std::string fmtSeconds(std::int64_t frame, double sr) {
    char buf[40];
    const auto r = std::to_chars(buf, buf + sizeof buf, sr > 0 ? static_cast<double>(frame) / sr : 0.0, std::chars_format::fixed, 6);
    return std::string(buf, r.ptr);
}
} // namespace

std::string labelsToAudacityText(const std::vector<Label>& labels, double sampleRate) {
    std::string out;
    for (const auto& l : labels) {
        if (l.take)
            continue;
        std::string t = markerCategory(l.category).name;
        if (!l.text.empty())
            t += ": " + l.text;
        for (auto& c : t)
            if (c == '\t' || c == '\n' || c == '\r')
                c = ' ';
        out += fmtSeconds(l.start, sampleRate) + '\t' + fmtSeconds(l.end, sampleRate) + '\t' + t + '\n';
    }
    return out;
}

std::vector<Label> labelsFromAudacityText(std::string_view text, double sampleRate, std::int64_t maxFrames) {
    std::vector<Label> out;
    std::size_t p = 0;
    while (p <= text.size()) {
        auto e = text.find('\n', p);
        if (e == std::string_view::npos)
            e = text.size();
        std::string_view line = text.substr(p, e - p);
        p = e + 1;
        if (!line.empty() && line.back() == '\r')
            line.remove_suffix(1);
        if (line.empty() || line.front() == '\\')
            continue; // linha vazia ou faixa de frequência do Audacity
        const auto t1 = line.find('\t');
        if (t1 == std::string_view::npos)
            continue;
        const auto t2 = line.find('\t', t1 + 1);
        const std::string_view s1 = line.substr(0, t1);
        const std::string_view s2 = t2 == std::string_view::npos ? s1 : line.substr(t1 + 1, t2 - t1 - 1);
        std::string_view body = t2 == std::string_view::npos ? std::string_view{} : line.substr(t2 + 1);
        double a = 0, b = 0;
        if (std::from_chars(s1.data(), s1.data() + s1.size(), a).ec != std::errc{} ||
            std::from_chars(s2.data(), s2.data() + s2.size(), b).ec != std::errc{})
            continue;
        if (!(a >= 0) || !(b >= 0))
            continue;
        Label l;
        l.start = std::min<std::int64_t>(static_cast<std::int64_t>(std::llround(a * sampleRate)), maxFrames);
        l.end = std::clamp<std::int64_t>(static_cast<std::int64_t>(std::llround(b * sampleRate)), l.start, maxFrames);
        l.category = kMarkerCategoryCount - 1;
        for (int c = 0; c < kMarkerCategoryCount; ++c) {
            const std::string_view n = kCategories[c].name;
            if (body.substr(0, n.size()) == n && (body.size() == n.size() || body.substr(n.size(), 2) == ": ")) {
                l.category = c;
                body.remove_prefix(std::min(body.size(), n.size() + 2));
                break;
            }
        }
        l.text = std::string(body);
        out.push_back(std::move(l));
    }
    return out;
}

// ---- projeto ---------------------------------------------------------------------------------------------------
namespace {
constexpr char kMagic[4] = {'S', 'U', 'C', 'P'};
constexpr std::uint32_t kProjectVersion = 1;
constexpr std::size_t kMaxJsonBytes = 4u << 20;
} // namespace

Status saveProject(const std::filesystem::path& file, const Recording& rec) {
    nlohmann::json j;
    j["app"] = "Sucuzinho";
    j["version"] = kProjectVersion;
    j["sampleRate"] = rec.sampleRate();
    nlohmann::json ls = nlohmann::json::array();
    for (const auto& l : rec.labels())
        ls.push_back({{"start", l.start}, {"end", l.end}, {"category", l.category}, {"text", l.text}, {"take", l.take}, {"id", l.id}, {"name", l.name}});
    j["labels"] = std::move(ls);
    const std::string js = j.dump();

    std::string data;
    data.reserve(js.size() + rec.samples().size() * sizeof(float) + 32);
    data.append(kMagic, 4);
    const std::uint32_t ver = kProjectVersion, jl = static_cast<std::uint32_t>(js.size());
    data.append(reinterpret_cast<const char*>(&ver), 4);
    data.append(reinterpret_cast<const char*>(&jl), 4);
    data += js;
    const std::uint64_t n = rec.samples().size();
    data.append(reinterpret_cast<const char*>(&n), 8);
    data.append(reinterpret_cast<const char*>(rec.samples().data()), rec.samples().size() * sizeof(float));
    return writeFileAtomic(file, data);
}

Status loadProject(const std::filesystem::path& file, Recording& out) {
    std::ifstream in(file, std::ios::binary);
    if (!in)
        return Status::fail("Não foi possível abrir o projeto.");
    char magic[4];
    std::uint32_t ver = 0, jl = 0;
    in.read(magic, 4);
    in.read(reinterpret_cast<char*>(&ver), 4);
    in.read(reinterpret_cast<char*>(&jl), 4);
    if (!in || std::memcmp(magic, kMagic, 4) != 0)
        return Status::fail("Este arquivo não é um projeto do Sucuzinho.");
    if (ver > kProjectVersion)
        return Status::fail("Projeto criado por uma versão mais nova do Sucuzinho.");
    if (jl == 0 || jl > kMaxJsonBytes)
        return Status::fail("Projeto corrompido.");
    std::string js(jl, '\0');
    in.read(js.data(), jl);
    std::uint64_t n = 0;
    in.read(reinterpret_cast<char*>(&n), 8);
    if (!in)
        return Status::fail("Projeto corrompido.");
    std::error_code ec;
    const auto size = std::filesystem::file_size(file, ec);
    const std::uint64_t header = 12 + jl + 8;
    if (ec || n > (size > header ? size - header : 0) / sizeof(float))
        return Status::fail("Projeto incompleto (arquivo cortado).");
    std::vector<float> a(static_cast<std::size_t>(n));
    in.read(reinterpret_cast<char*>(a.data()), static_cast<std::streamsize>(n * sizeof(float)));
    if (!in && n > 0)
        return Status::fail("Projeto incompleto (arquivo cortado).");
    double sr = 48000.0;
    std::vector<Label> labels;
    try {
        const auto j = nlohmann::json::parse(js);
        sr = j.at("sampleRate").get<double>();
        if (!(sr >= 8000.0 && sr <= 384000.0))
            return Status::fail("Projeto com taxa de amostragem inválida.");
        for (const auto& e : j.value("labels", nlohmann::json::array())) {
            Label l;
            l.start = e.value("start", std::int64_t{0});
            l.end = e.value("end", l.start);
            l.category = e.value("category", kMarkerCategoryCount - 1);
            l.text = e.value("text", std::string{});
            l.take = e.value("take", false);
            l.id = e.value("id", 0);
            l.name = e.value("name", std::string{});
            labels.push_back(std::move(l));
        }
    } catch (const std::exception&) {
        return Status::fail("Projeto corrompido.");
    }
    out.reset(std::move(a), sr, std::move(labels));
    return Status::success();
}

std::vector<LabelSlice> labelSlices(const std::vector<Label>& labels) {
    std::vector<LabelSlice> out;
    int n = 0;
    for (const auto& l : labels) {
        if (l.take)
            continue;
        if (l.end <= l.start)
            continue;
        ++n;
        std::string name = (n < 10 ? "0" : "") + std::to_string(n) + " " + markerCategory(l.category).name;
        if (!l.text.empty())
            name += " - " + l.text;
        out.push_back({sanitizeName(name), l.start, l.end});
    }
    return out;
}

std::vector<LabelSlice> takeSlices(const std::vector<Label>& labels) {
    std::vector<LabelSlice> out;
    int count = 0;
    for (const auto& l : labels)
        if (l.take)
            ++count;
    const std::size_t width = std::to_string(count).size() > 1 ? std::to_string(count).size() : (count > 9 ? 2 : 1);
    int n = 0;
    for (const auto& l : labels) {
        if (!l.take || l.end <= l.start)
            continue;
        std::string num = std::to_string(++n);
        if (num.size() < width)
            num.insert(0, width - num.size(), '0');
        out.push_back({l.name.empty() ? num : sanitizeName(num + " " + l.name), l.start, l.end});
    }
    return out;
}

} // namespace vc
