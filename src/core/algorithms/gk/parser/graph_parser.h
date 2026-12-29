#pragma once

#include <filesystem>
#include <istream>

#include "core/algorithms/gk/model/graph.h"

namespace gk::parser {

// Stream six-column CSV records directly into the CSR builder.
Graph ReadGraph(std::istream& stream);
Graph ReadGraph(std::filesystem::path const& path);

}  // namespace gk::parser
