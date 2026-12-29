#pragma once

#include <vector>

#include "core/algorithms/gk/evaluation/eval_gk.h"
#include "core/algorithms/gk/model/result_types.h"

namespace gk {

// Check only necessary conditions on incident triples, including root loops.
std::vector<VertexId> SelectRoots(Graph const& graph, GraphKey const& key);

ValidationResult Validate(Graph const& graph, GraphKey const& key);

}  // namespace gk
