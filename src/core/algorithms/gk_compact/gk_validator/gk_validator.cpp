#include "core/algorithms/gk_compact/gk_validator/gk_validator.h"

#include <stdexcept>
#include <utility>

#include "core/algorithms/gk_compact/model/equivalence_relation.h"
#include "core/algorithms/gk_compact/optimizations/evaluation.h"
#include "core/algorithms/gk_compact/parser/graph_parser.h"
#include "core/config/gk/option.h"
#include "core/config/names_and_descriptions.h"
#include "core/util/logger.h"

#if SPDLOG_ACTIVE_LEVEL <= SPDLOG_LEVEL_TRACE
#include <chrono>
#endif

namespace algos {

CompactGkValidator::CompactGkValidator() {
    RegisterOptions();
    MakeOptionsAvailable(
            {config::names::kGkGraphData, config::names::kGkGraphPath, config::names::kGkKeyData});
}

void CompactGkValidator::RegisterOptions() {
    using namespace config::names;
    using namespace config::descriptions;
    RegisterOption(config::Option{&graph_, kGkGraphData, kDGkGraphData}.SetIsRequiredFunc(
            [this] { return !OptionIsSet(kGkGraphPath); }));
    RegisterOption(config::Option{&graph_path_, kGkGraphPath, kDGkGraphPath}.SetIsRequiredFunc(
            [this] { return !OptionIsSet(kGkGraphData); }));
    RegisterOption(config::Option{&source_key_, kGkKeyData, kDGkKeyData});
    RegisterOption(config::kGkUseLocalizationOpt(&use_localization_)
                           .SetConditionalOpts({{[](bool enabled) { return enabled; },
                                                 {kGkUsePairingFilter}}}));
    RegisterOption(config::kGkUsePairingFilterOpt(&use_pairing_filter_)
                           .SetConditionalOpts({{[](bool enabled) { return enabled; },
                                                 {kGkUseSubgraphReduction}}}));
    RegisterOption(config::kGkUseSubgraphReductionOpt(&use_subgraph_reduction_));
}

void CompactGkValidator::MakeExecuteOptsAvailable() {
    MakeOptionsAvailable({config::names::kGkUseLocalization});
}

void CompactGkValidator::LoadDataInternal() {
    UnsetOption(config::names::kGkUseLocalization);
    data_ready_ = false;
    key_.reset();
    result_.reset();
#if SPDLOG_ACTIVE_LEVEL <= SPDLOG_LEVEL_TRACE
    bool const load_trace = util::logging::Initialize()->should_log(spdlog::level::trace);
    auto const load_started =
            load_trace ? std::chrono::steady_clock::now() : std::chrono::steady_clock::time_point{};
#endif
    bool const has_graph = OptionIsSet(config::names::kGkGraphData);
    bool const has_path = OptionIsSet(config::names::kGkGraphPath);
    if (has_graph == has_path)
        throw config::ConfigurationError("Exactly one of gk_graph and gk_graph_path is required");
    if (has_path)
        graph_ = std::make_shared<gk_compact::Graph const>(
                gk_compact::parser::ReadGraph(graph_path_));
    if (!graph_) throw config::ConfigurationError("gk_graph must not be null");
    key_ = gk_compact::BuildGraphKey(source_key_, *graph_);
    data_ready_ = true;
    LOG_DEBUG("Loaded compact GK validation data: {} vertices, {} edges, key prepared={}",
              graph_->GetVertexCount(), graph_->GetEdgeCount(), key_.has_value());
#if SPDLOG_ACTIVE_LEVEL <= SPDLOG_LEVEL_TRACE
    if (load_trace)
        LOG_TRACE("Compact GK phase 'load': {} ns",
                  std::chrono::duration_cast<std::chrono::nanoseconds>(
                          std::chrono::steady_clock::now() - load_started)
                          .count());
#endif
}

void CompactGkValidator::ResetState() {
    if (!OptionIsSet(config::names::kGkUsePairingFilter)) use_pairing_filter_ = false;
    if (!OptionIsSet(config::names::kGkUseSubgraphReduction)) use_subgraph_reduction_ = false;
    result_.reset();
}

void CompactGkValidator::ExecuteInternal() {
    try {
        if (!data_ready_)
            throw std::logic_error("Compact GK validation data has not been loaded successfully");
        config::CheckGkOptimizationDependencies(use_localization_, use_pairing_filter_,
                                                use_subgraph_reduction_);
        LOG_INFO(
                "Starting compact GK validation: localization={}, pairing_filter={}, "
                "subgraph_reduction={}",
                use_localization_, use_pairing_filter_, use_subgraph_reduction_);
#if SPDLOG_ACTIVE_LEVEL <= SPDLOG_LEVEL_TRACE
        bool const validation_trace = util::logging::Initialize()->should_log(spdlog::level::trace);
        auto const validation_started = validation_trace ? std::chrono::steady_clock::now()
                                                         : std::chrono::steady_clock::time_point{};
#endif
        auto const& graph = *graph_;
        std::vector<gk::EntityPair> violations;
        if (key_) {
            auto const roots = gk_compact::SelectRoots(graph, *key_);
            if (roots.size() > 1) {
                bool const pairing = use_pairing_filter_ &&
                                     (use_subgraph_reduction_ || key_->triples.size() > 1);
                if (use_pairing_filter_ && !pairing)
                    LOG_DEBUG("Compact GK validation skips pairing for a single-triple key");
                std::optional<gk_compact::Neighborhoods> neighborhoods;
                bool const bounded_search = key_->SearchStaysInNeighborhood();
                if (use_localization_ && (pairing || !bounded_search))
                    neighborhoods.emplace(gk_compact::PrepareNeighborhoods(graph, roots, *key_));
                if (use_localization_ && bounded_search)
                    LOG_TRACE(
                            "Compact GK localization: exact search already bounded, radius={}, "
                            "expansion_depth={}, neighborhoods_required_for_pairing={}",
                            key_->radius, key_->expansion_depth, pairing);
                std::optional<gk_compact::PairingPlan> pairing_plan;
                std::optional<gk_compact::PairingFilter> pairing_filter;
                std::optional<gk_compact::SubgraphReduction> reduction;
                if (use_subgraph_reduction_) reduction.emplace();
                std::vector<gk_compact::PairingDomain> pairing_domains;
                if (pairing) {
                    pairing_plan.emplace(gk_compact::BuildPairingPlan(*key_));
                    pairing_domains =
                            gk_compact::BuildPairingDomains(*pairing_plan, *neighborhoods);
                    pairing_filter.emplace();
                }
                gk_compact::EquivalenceRelation const eq0(graph.Metadata().GetEntityCount());
                gk_compact::EvalGK evaluator(*key_);
#if SPDLOG_ACTIVE_LEVEL <= SPDLOG_LEVEL_TRACE
                auto const search_started = validation_trace
                                                    ? std::chrono::steady_clock::now()
                                                    : std::chrono::steady_clock::time_point{};
#endif
                for (std::size_t first = 0; first + 1 < roots.size(); ++first) {
                    auto const first_graph = neighborhoods && !bounded_search
                                                     ? (*neighborhoods)[first]
                                                     : gk_compact::GraphView(graph);
                    for (std::size_t second = first + 1; second < roots.size(); ++second) {
                        auto const second_graph = neighborhoods && !bounded_search
                                                          ? (*neighborhoods)[second]
                                                          : gk_compact::GraphView(graph);
                        gk_compact::EvalGKInput const input{first_graph, second_graph, roots[first],
                                                            roots[second]};
                        bool const matches =
                                pairing_filter
                                        ? gk_compact::EvaluatePair(
                                                  evaluator, input, eq0, *pairing_plan,
                                                  *pairing_filter, pairing_domains[first],
                                                  pairing_domains[second],
                                                  reduction ? &*reduction : nullptr)
                                        : gk_compact::EvaluatePair(evaluator, *key_, input, eq0);
                        if (matches)
                            violations.emplace_back(graph.GetLabel(roots[first]),
                                                    graph.GetLabel(roots[second]));
                    }
                }
#if SPDLOG_ACTIVE_LEVEL <= SPDLOG_LEVEL_TRACE
                if (validation_trace)
                    LOG_TRACE(
                            "Compact GK phase 'validation_search': {} ns, roots={}, violations={}",
                            std::chrono::duration_cast<std::chrono::nanoseconds>(
                                    std::chrono::steady_clock::now() - search_started)
                                    .count(),
                            roots.size(), violations.size());
#endif
            }
        }
        bool const holds = violations.empty();
        result_ = gk::ValidationResult{holds, std::move(violations)};
#if SPDLOG_ACTIVE_LEVEL <= SPDLOG_LEVEL_TRACE
        if (validation_trace)
            LOG_TRACE("Compact GK phase 'validation': {} ns",
                      std::chrono::duration_cast<std::chrono::nanoseconds>(
                              std::chrono::steady_clock::now() - validation_started)
                              .count());
#endif
        LOG_INFO("Compact GK validation finished: {} violations", result_->violations.size());
    } catch (...) {
        result_.reset();
        UnsetOption(config::names::kGkUseLocalization);
        throw;
    }
}

gk::ValidationResult const& CompactGkValidator::GetResult() const {
    if (!result_)
        throw std::logic_error("Compact GK validation has no successful execution result");
    return *result_;
}

}  // namespace algos
