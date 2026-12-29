#include "core/algorithms/gk/evaluation/validation.h"

#include <algorithm>
#include <optional>
#include <utility>

#include "core/config/gk/option.h"
#include "core/util/logger.h"

#if SPDLOG_ACTIVE_LEVEL <= SPDLOG_LEVEL_TRACE
#include <chrono>
#endif

namespace gk {
namespace {

bool HasRootSupport(Graph const& graph, GraphKey const& key, VertexId root,
                    PatternTriple const& triple) {
    if (triple.subject == key.root && triple.object == key.root)
        return graph.HasEdge(root, triple.predicate, root);
    bool const outgoing = triple.subject == key.root;
    auto const node = outgoing ? triple.object : triple.subject;
    auto const& spec = key.nodes[node];
    using model::VarKind;
    if (spec.kind == VarKind::kConstant)
        return outgoing ? graph.HasEdge(root, triple.predicate, *spec.constant)
                        : graph.HasEdge(*spec.constant, triple.predicate, root);
    auto const edges = outgoing ? graph.Outgoing(root, triple.predicate)
                                : graph.Incoming(root, triple.predicate);
    return std::ranges::any_of(edges, [&](Edge const& edge) {
        if (spec.kind == VarKind::kValue) return !graph.IsEntity(edge.neighbor);
        return edge.neighbor != root && graph.GetType(edge.neighbor) == spec.type;
    });
}

bool EvaluateExact(EvalGK& evaluator, EvalGKInput const& input) {
#if SPDLOG_ACTIVE_LEVEL <= SPDLOG_LEVEL_TRACE
    bool const search_trace = util::logging::Initialize()->should_log(spdlog::level::trace);
    auto const search_started = search_trace ? std::chrono::steady_clock::now()
                                             : std::chrono::steady_clock::time_point{};
#endif
    bool const result = evaluator.Evaluate(input);
#if SPDLOG_ACTIVE_LEVEL <= SPDLOG_LEVEL_TRACE
    if (search_trace)
        LOG_TRACE(
                "GK phase 'exact_search': {} ns, roots=({}, {}), matched={}, "
                "full_inputs=({}, {})",
                std::chrono::duration_cast<std::chrono::nanoseconds>(
                        std::chrono::steady_clock::now() - search_started)
                        .count(),
                input.first_root, input.second_root, result, input.first_graph.IsFull(),
                input.second_graph.IsFull());
#endif
    return result;
}

}  // namespace

std::vector<VertexId> SelectRoots(Graph const& graph, GraphKey const& key) {
#if SPDLOG_ACTIVE_LEVEL <= SPDLOG_LEVEL_TRACE
    bool const roots_trace = util::logging::Initialize()->should_log(spdlog::level::trace);
    auto const roots_started = roots_trace ? std::chrono::steady_clock::now()
                                           : std::chrono::steady_clock::time_point{};
#endif
    std::vector<std::size_t> incident;
    for (std::size_t index = 0; index < key.triples.size(); ++index) {
        auto const& triple = key.triples[index];
        if (triple.subject == key.root || triple.object == key.root) incident.push_back(index);
    }
    std::vector<VertexId> roots;
    for (auto entity : graph.EntityIds()) {
        if (graph.GetType(entity) != key.nodes[key.root].type) continue;
        if (std::ranges::all_of(incident, [&](std::size_t index) {
                return HasRootSupport(graph, key, entity, key.triples[index]);
            }))
            roots.push_back(entity);
    }
#if SPDLOG_ACTIVE_LEVEL <= SPDLOG_LEVEL_TRACE
    if (roots_trace)
        LOG_TRACE("GK phase 'root_selection': {} ns, {} candidates",
                  std::chrono::duration_cast<std::chrono::nanoseconds>(
                          std::chrono::steady_clock::now() - roots_started)
                          .count(),
                  roots.size());
#endif
    return roots;
}

Neighborhoods PrepareNeighborhoods(Graph const& input, std::span<VertexId const> roots,
                                   GraphKey const& key) {
    return PrepareNeighborhoods(input, roots, GetPatternRadius(key));
}

Neighborhoods PrepareNeighborhoods(Graph const& input, std::span<VertexId const> roots,
                                   std::size_t radius) {
#if SPDLOG_ACTIVE_LEVEL <= SPDLOG_LEVEL_TRACE
    bool const localization_trace = util::logging::Initialize()->should_log(spdlog::level::trace);
    auto const localization_started = localization_trace ? std::chrono::steady_clock::now()
                                                         : std::chrono::steady_clock::time_point{};
#endif
    Neighborhoods result(input, roots, radius);
#if SPDLOG_ACTIVE_LEVEL <= SPDLOG_LEVEL_TRACE
    if (localization_trace)
        LOG_TRACE("GK phase 'localization': {} ns, roots={}, radius={}",
                  std::chrono::duration_cast<std::chrono::nanoseconds>(
                          std::chrono::steady_clock::now() - localization_started)
                          .count(),
                  roots.size(), radius);
#endif
    return result;
}

std::vector<PairingDomain> BuildPairingDomains(PairingPlan const& plan,
                                               Neighborhoods const& neighborhoods) {
#if SPDLOG_ACTIVE_LEVEL <= SPDLOG_LEVEL_TRACE
    bool const domains_trace = util::logging::Initialize()->should_log(spdlog::level::trace);
    auto const domains_started = domains_trace ? std::chrono::steady_clock::now()
                                               : std::chrono::steady_clock::time_point{};
#endif
    std::vector<PairingDomain> domains;
    domains.reserve(neighborhoods.size());
    for (std::size_t index = 0; index < neighborhoods.size(); ++index)
        domains.push_back(BuildPairingDomain(plan, neighborhoods[index]));
#if SPDLOG_ACTIVE_LEVEL <= SPDLOG_LEVEL_TRACE
    if (domains_trace)
        LOG_TRACE("GK phase 'pairing_domains': {} ns",
                  std::chrono::duration_cast<std::chrono::nanoseconds>(
                          std::chrono::steady_clock::now() - domains_started)
                          .count());
#endif
    return domains;
}

bool EvaluatePair(EvalGK& evaluator, EvalGKInput const& input, PairingPlan const& plan,
                  PairingFilter& filter, PairingDomain const& first, PairingDomain const& second,
                  SubgraphReduction* reduction) {
    auto first_graph = input.first_graph;
    auto second_graph = input.second_graph;
    auto const& pairing = filter.Compute(plan, first, second);
    if (!pairing.Contains(plan.key.root, input.first_root, input.second_root)) {
        LOG_TRACE("GK pairing rejected roots ({}, {})", input.first_root, input.second_root);
        return false;
    }
    if (reduction) {
        // Pairing domains own the actual optimization inputs. Exact search may
        // use their base CSR when its expansion tree already guarantees locality.
        // Reduction must still restrict the original neighborhood domains.
        reduction->Compute(first.graph, second.graph, pairing);
        first_graph = GraphView(first.graph.Base(), reduction->First());
        second_graph = GraphView(second.graph.Base(), reduction->Second());
    }
    return EvaluateExact(evaluator,
                         {first_graph, second_graph, input.first_root, input.second_root});
}

ValidationResult Validate(Graph const& graph, GraphKey const& key, bool use_localization,
                          bool use_pairing_filter, bool use_subgraph_reduction) {
    config::CheckGkOptimizationDependencies(use_localization, use_pairing_filter,
                                            use_subgraph_reduction);
    auto const roots = SelectRoots(graph, key);
    if (roots.size() < 2) return {};
    std::vector<EntityPair> violations;
    bool const pairing = use_pairing_filter && (use_subgraph_reduction || key.triples.size() > 1);
    if (use_pairing_filter && !pairing)
        LOG_DEBUG("GK validation skips pairing for a single-triple key");
    std::optional<Neighborhoods> neighborhoods;
    bool const bounded_search = key.SearchStaysInNeighborhood();
    if (use_localization && (pairing || !bounded_search))
        neighborhoods.emplace(PrepareNeighborhoods(graph, roots, key));
    if (use_localization && bounded_search)
        LOG_TRACE(
                "GK localization: exact search already bounded, radius={}, "
                "expansion_depth={}, neighborhoods_required_for_pairing={}",
                key.radius, key.expansion_depth, pairing);
    std::optional<PairingPlan> pairing_plan;
    std::optional<PairingFilter> pairing_filter;
    std::optional<SubgraphReduction> reduction;
    if (use_subgraph_reduction) reduction.emplace();
    std::vector<PairingDomain> pairing_domains;
    if (pairing) {
        pairing_plan.emplace(BuildPairingPlan(key));
        pairing_domains = BuildPairingDomains(*pairing_plan, *neighborhoods);
        pairing_filter.emplace();
    }
    EvalGK evaluator(key);
#if SPDLOG_ACTIVE_LEVEL <= SPDLOG_LEVEL_TRACE
    bool const validation_trace = util::logging::Initialize()->should_log(spdlog::level::trace);
    auto const search_started = validation_trace ? std::chrono::steady_clock::now()
                                                 : std::chrono::steady_clock::time_point{};
#endif
    for (std::size_t first = 0; first + 1 < roots.size(); ++first) {
        auto const first_graph =
                neighborhoods && !bounded_search ? (*neighborhoods)[first] : GraphView(graph);
        for (std::size_t second = first + 1; second < roots.size(); ++second) {
            auto const second_graph =
                    neighborhoods && !bounded_search ? (*neighborhoods)[second] : GraphView(graph);
            EvalGKInput const input{first_graph, second_graph, roots[first], roots[second]};
            bool const matches =
                    pairing_filter ? EvaluatePair(evaluator, input, *pairing_plan, *pairing_filter,
                                                  pairing_domains[first], pairing_domains[second],
                                                  reduction ? &*reduction : nullptr)
                                   : EvaluateExact(evaluator, input);
            if (matches)
                violations.emplace_back(graph.GetLabel(roots[first]),
                                        graph.GetLabel(roots[second]));
        }
    }
#if SPDLOG_ACTIVE_LEVEL <= SPDLOG_LEVEL_TRACE
    if (validation_trace)
        LOG_TRACE("GK phase 'validation_search': {} ns, roots={}, violations={}",
                  std::chrono::duration_cast<std::chrono::nanoseconds>(
                          std::chrono::steady_clock::now() - search_started)
                          .count(),
                  roots.size(), violations.size());
#endif
    return {violations.empty(), std::move(violations)};
}

}  // namespace gk
