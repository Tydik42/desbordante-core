#pragma once

#include <cstddef>
#include <span>
#include <vector>

#include "core/algorithms/gk/evaluation/eval_gk.h"
#include "core/algorithms/gk/model/result_types.h"
#include "core/algorithms/gk/optimizations/neighborhood.h"
#include "core/algorithms/gk/optimizations/pairing_filter.h"
#include "core/algorithms/gk/optimizations/subgraph_reduction.h"

namespace gk {

// Necessary local conditions only: root type, incident predicates, neighbor
// kinds/types, constants and self-loops. Never drops a root
// admitting an injective embedding. No search or neighborhood construction.
std::vector<VertexId> SelectRoots(Graph const& graph, GraphKey const& key);

// Build once per execution and retain the packed selections during all pair checks.
// No edge copies and no repeated BFS inside the pair loop.
Neighborhoods PrepareNeighborhoods(Graph const& input, std::span<VertexId const> roots,
                                   GraphKey const& key);
Neighborhoods PrepareNeighborhoods(Graph const& input, std::span<VertexId const> roots,
                                   std::size_t radius);
Neighborhoods PrepareNeighborhoods(Graph&&, std::span<VertexId const>, GraphKey const&) = delete;
Neighborhoods PrepareNeighborhoods(Graph const&&, std::span<VertexId const>,
                                   GraphKey const&) = delete;
Neighborhoods PrepareNeighborhoods(Graph&&, std::span<VertexId const>, std::size_t) = delete;
Neighborhoods PrepareNeighborhoods(Graph const&&, std::span<VertexId const>, std::size_t) = delete;

// Neighborhood storage must outlive the returned domains. Only enabled pairing
// needs these caches; they are reused across root pairs.
std::vector<PairingDomain> BuildPairingDomains(PairingPlan const& plan,
                                               Neighborhoods const& neighborhoods);
std::vector<PairingDomain> BuildPairingDomains(PairingPlan const&, Neighborhoods&&) = delete;
std::vector<PairingDomain> BuildPairingDomains(PairingPlan const&, Neighborhoods const&&) = delete;

// Prepared path for repeated checks. Domains belong to plan and preserve matches
// for input's roots. Input views are used for exact search: they may be the full
// base graph when the caller has established redundant localization. Reduction
// ALWAYS restricts the domain graphs, never bypasses their selections.
// Filter is reused across sequential pairs.
bool EvaluatePair(EvalGK& evaluator, EvalGKInput const& input, PairingPlan const& plan,
                  PairingFilter& filter, PairingDomain const& first, PairingDomain const& second,
                  SubgraphReduction* reduction = nullptr);

ValidationResult Validate(Graph const& graph, GraphKey const& key, bool use_localization,
                          bool use_pairing_filter, bool use_subgraph_reduction);

}  // namespace gk
