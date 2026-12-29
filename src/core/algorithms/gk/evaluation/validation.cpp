#include "core/algorithms/gk/evaluation/validation.h"

#include <algorithm>
#include <utility>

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

ValidationResult Validate(Graph const& graph, GraphKey const& key) {
    auto const roots = SelectRoots(graph, key);
    if (roots.size() < 2) return {};
    EvalGK evaluator(key);
    std::vector<EntityPair> violations;
    for (std::size_t first = 0; first + 1 < roots.size(); ++first) {
        for (std::size_t second = first + 1; second < roots.size(); ++second) {
            if (EvaluateExact(evaluator, {graph, graph, roots[first], roots[second]}))
                violations.emplace_back(graph.GetLabel(roots[first]),
                                        graph.GetLabel(roots[second]));
        }
    }
    return {violations.empty(), std::move(violations)};
}

}  // namespace gk
