#include <vc_core/Util.h>

#include <algorithm>
#include <chrono>
#include <cstdint>
#include <ctime>
#include <fstream>
#include <random>
#include <set>

namespace fs = std::filesystem;

namespace vc {

fs::path pathFromUtf8(std::string_view s) {
    return fs::path(std::u8string(reinterpret_cast<const char8_t*>(s.data()), s.size()));
}

std::string pathToUtf8(const fs::path& p) {
    const auto u = p.generic_u8string();
    return std::string(reinterpret_cast<const char*>(u.data()), u.size());
}

std::string foldForSearch(std::string_view in) {
    static constexpr std::string_view kLow = "aaaaaaaceeeeiiiidnooooo*ouuuuyts"; // U+00C0..U+00DF
    static constexpr std::string_view kLow2 = "aaaaaaaceeeeiiiidnooooo/ouuuuyty"; // U+00E0..U+00FF
    std::string out;
    out.reserve(in.size());
    for (std::size_t i = 0; i < in.size();) {
        const auto c = static_cast<unsigned char>(in[i]);
        if (c < 0x80) {
            out.push_back(static_cast<char>(std::tolower(c)));
            ++i;
        } else if ((c & 0xE0) == 0xC0 && i + 1 < in.size()) {
            const unsigned cp = ((c & 0x1Fu) << 6) | (static_cast<unsigned char>(in[i + 1]) & 0x3Fu);
            if (cp >= 0xC0 && cp <= 0xDF)
                out.push_back(kLow[cp - 0xC0]);
            else if (cp >= 0xE0 && cp <= 0xFF)
                out.push_back(kLow2[cp - 0xE0]);
            else
                out.append(in.substr(i, 2));
            i += 2;
        } else {
            out.push_back(in[i]);
            ++i;
        }
    }
    return out;
}

std::string sanitizeName(std::string_view name) {
    std::string s;
    for (char ch : name) {
        const auto c = static_cast<unsigned char>(ch);
        const bool bad = c < 0x20 || ch == '<' || ch == '>' || ch == ':' || ch == '"' || ch == '/' || ch == '\\' ||
                         ch == '|' || ch == '?' || ch == '*';
        s.push_back(bad ? '_' : ch);
    }
    while (!s.empty() && (s.back() == ' ' || s.back() == '.'))
        s.pop_back();
    std::size_t start = 0;
    while (start < s.size() && s[start] == ' ')
        ++start;
    s = s.substr(start);
    if (s.size() > 100) {
        std::size_t cut = 100;
        while (cut > 0 && (static_cast<unsigned char>(s[cut]) & 0xC0) == 0x80)
            --cut; // não corta no meio de um caractere UTF-8
        s.resize(cut);
        while (!s.empty() && (s.back() == ' ' || s.back() == '.'))
            s.pop_back();
    }
    if (s.empty())
        return "_";
    std::string base = s.substr(0, s.find('.'));
    std::transform(base.begin(), base.end(), base.begin(), [](unsigned char c) { return static_cast<char>(std::toupper(c)); });
    static const std::set<std::string> reserved = {"CON", "PRN", "AUX", "NUL", "COM1", "COM2", "COM3", "COM4", "COM5",
                                                   "COM6", "COM7", "COM8", "COM9", "LPT1", "LPT2", "LPT3", "LPT4",
                                                   "LPT5", "LPT6", "LPT7", "LPT8", "LPT9"};
    if (reserved.count(base))
        s.insert(s.begin(), '_');
    return s;
}

bool isValidFolderName(std::string_view name) {
    if (name.empty() || name.front() == '.' || name.front() == ' ')
        return false;
    if (sanitizeName(name) != name)
        return false;
    const auto f = foldForSearch(name);
    return f != "icons";
}

bool isSafeRelativePath(std::string_view rel) {
    if (rel.empty() || rel.size() > 400 || rel.front() == '/')
        return false;
    std::size_t pos = 0;
    while (pos <= rel.size()) {
        const auto next = rel.find('/', pos);
        const auto seg = rel.substr(pos, next == std::string_view::npos ? std::string_view::npos : next - pos);
        if (seg.empty() || seg == "." || seg == "..")
            return false;
        for (char ch : seg)
            if (static_cast<unsigned char>(ch) < 0x20 || ch == '\\' || ch == ':' || ch == '*' || ch == '?' ||
                ch == '"' || ch == '<' || ch == '>' || ch == '|')
                return false;
        if (seg.back() == ' ' || seg.back() == '.')
            return false;
        if (next == std::string_view::npos)
            break;
        pos = next + 1;
    }
    return true;
}

namespace {
std::tm utcTm(std::time_t t) {
    std::tm tm{};
#ifdef _WIN32
    gmtime_s(&tm, &t);
#else
    gmtime_r(&t, &tm);
#endif
    return tm;
}
} // namespace

std::string nowIsoUtc() {
    const auto tm = utcTm(std::chrono::system_clock::to_time_t(std::chrono::system_clock::now()));
    char buf[32];
    std::strftime(buf, sizeof buf, "%Y-%m-%dT%H:%M:%SZ", &tm);
    return buf;
}

std::string compactStamp() {
    const auto now = std::chrono::system_clock::now();
    const auto tm = utcTm(std::chrono::system_clock::to_time_t(now));
    const auto ms = std::chrono::duration_cast<std::chrono::milliseconds>(now.time_since_epoch()).count() % 1000;
    char buf[40];
    std::strftime(buf, sizeof buf, "%Y%m%d-%H%M%S", &tm);
    char out[48];
    std::snprintf(out, sizeof out, "%s-%03d", buf, static_cast<int>(ms));
    return out;
}

std::string generateId() {
    static thread_local std::mt19937_64 rng{std::random_device{}()};
    std::uint64_t a = rng(), b = rng();
    a = (a & 0xFFFFFFFFFFFF0FFFull) | 0x0000000000004000ull; // versão 4
    b = (b & 0x3FFFFFFFFFFFFFFFull) | 0x8000000000000000ull; // variante RFC 4122
    char buf[40];
    std::snprintf(buf, sizeof buf, "%08x-%04x-%04x-%04x-%012llx", static_cast<unsigned>(a >> 32),
                  static_cast<unsigned>((a >> 16) & 0xFFFF), static_cast<unsigned>(a & 0xFFFF),
                  static_cast<unsigned>(b >> 48), static_cast<unsigned long long>(b & 0xFFFFFFFFFFFFull));
    return buf;
}

std::optional<std::string> readFile(const fs::path& p, std::size_t maxBytes) {
    std::error_code ec;
    const auto size = fs::file_size(p, ec);
    if (ec || size > maxBytes)
        return std::nullopt;
    std::ifstream f(p, std::ios::binary);
    if (!f)
        return std::nullopt;
    std::string data(static_cast<std::size_t>(size), '\0');
    f.read(data.data(), static_cast<std::streamsize>(size));
    if (!f && !f.eof())
        return std::nullopt;
    return data;
}

Status writeFileAtomic(const fs::path& p, std::string_view data) {
    std::error_code ec;
    fs::create_directories(p.parent_path(), ec);
    auto tmp = p;
    tmp += ".tmp";
    {
        std::ofstream f(tmp, std::ios::binary | std::ios::trunc);
        if (!f)
            return Status::fail("Não foi possível gravar o arquivo (pasta sem permissão ou disco cheio).");
        f.write(data.data(), static_cast<std::streamsize>(data.size()));
        f.flush();
        if (!f)
            return Status::fail("Falha ao gravar o arquivo (disco cheio?).");
    }
    fs::rename(tmp, p, ec);
    if (ec) {
        fs::remove(tmp, ec);
        return Status::fail("Não foi possível substituir o arquivo.");
    }
    return Status::success();
}

std::string contentHash(std::string_view data) {
    std::uint64_t h = 1469598103934665603ull;
    for (unsigned char c : data) {
        h ^= c;
        h *= 1099511628211ull;
    }
    char buf[20];
    std::snprintf(buf, sizeof buf, "%016llx", static_cast<unsigned long long>(h));
    return buf;
}

} // namespace vc
