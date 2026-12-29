#pragma once

#include <string>
#include <utility>
#include <vector>

namespace gk {

using EntityPair = std::pair<std::string, std::string>;

struct ValidationResult {
    bool holds = true;
    std::vector<EntityPair> violations;
};

}  // namespace gk
