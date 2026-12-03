#include <vc_core/DeviceNames.h>

#include <algorithm>
#include <cctype>

namespace vc {

namespace {
bool startsWithNoCase(std::string_view s, std::string_view prefix) {
    if (s.size() < prefix.size())
        return false;
    return std::equal(prefix.begin(), prefix.end(), s.begin(), [](char a, char b) {
        return std::tolower(static_cast<unsigned char>(a)) == std::tolower(static_cast<unsigned char>(b));
    });
}
} // namespace

int findDevice(const std::vector<std::string>& names, std::string_view prefix) {
    for (size_t i = 0; i < names.size(); ++i)
        if (startsWithNoCase(names[i], prefix))
            return static_cast<int>(i);
    return -1;
}

int pickInputDevice(const std::vector<std::string>& names, std::string_view saved) {
    if (!saved.empty())
        for (size_t i = 0; i < names.size(); ++i)
            if (names[i] == saved)
                return static_cast<int>(i);
    for (size_t i = 0; i < names.size(); ++i)
        if (!startsWithNoCase(names[i], kCableOutputPrefix))
            return static_cast<int>(i);
    return -1;
}

} // namespace vc
