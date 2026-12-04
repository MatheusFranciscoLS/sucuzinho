#include <vc_core/PresetSwap.h>

namespace vc {

std::string swapTarget(const std::vector<std::string>& recent, const std::string& current,
                       const std::function<bool(const std::string&)>& exists) {
    for (const auto& id : recent)
        if (id != current && exists(id))
            return id;
    return {};
}

} // namespace vc
