#include "core/algorithms/gk/gk_validator/gk_validator.h"

#include <stdexcept>
#include <utility>

#include "core/algorithms/gk/evaluation/validation.h"
#include "core/algorithms/gk/parser/graph_parser.h"
#include "core/config/names_and_descriptions.h"
#include "core/util/logger.h"

#if SPDLOG_ACTIVE_LEVEL <= SPDLOG_LEVEL_TRACE
#include <chrono>
#endif

namespace algos {

GkValidator::GkValidator() {
    RegisterOptions();
    MakeOptionsAvailable(
            {config::names::kGkGraphData, config::names::kGkGraphPath, config::names::kGkKeyData});
}

void GkValidator::RegisterOptions() {
    using namespace config::names;
    using namespace config::descriptions;
    RegisterOption(config::Option{&graph_, kGkGraphData, kDGkGraphData}.SetIsRequiredFunc(
            [this] { return !OptionIsSet(kGkGraphPath); }));
    RegisterOption(config::Option{&graph_path_, kGkGraphPath, kDGkGraphPath}.SetIsRequiredFunc(
            [this] { return !OptionIsSet(kGkGraphData); }));
    RegisterOption(config::Option{&source_key_, kGkKeyData, kDGkKeyData});
}

void GkValidator::LoadDataInternal() {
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
    if (has_path) graph_ = std::make_shared<gk::Graph const>(gk::parser::ReadGraph(graph_path_));
    if (!graph_) throw config::ConfigurationError("gk_graph must not be null");
    key_ = gk::BuildGraphKey(source_key_, *graph_);
    data_ready_ = true;
    LOG_DEBUG("Loaded GK validation data: {} vertices, {} edges, key prepared={}",
              graph_->GetVertexCount(), graph_->GetEdgeCount(), key_.has_value());
#if SPDLOG_ACTIVE_LEVEL <= SPDLOG_LEVEL_TRACE
    if (load_trace)
        LOG_TRACE("GK phase 'load': {} ns", std::chrono::duration_cast<std::chrono::nanoseconds>(
                                                    std::chrono::steady_clock::now() - load_started)
                                                    .count());
#endif
}

void GkValidator::ResetState() {
    result_.reset();
}

void GkValidator::ExecuteInternal() {
    if (!data_ready_) throw std::logic_error("GK validation data has not been loaded successfully");
#if SPDLOG_ACTIVE_LEVEL <= SPDLOG_LEVEL_TRACE
    bool const validation_trace = util::logging::Initialize()->should_log(spdlog::level::trace);
    auto const validation_started = validation_trace ? std::chrono::steady_clock::now()
                                                     : std::chrono::steady_clock::time_point{};
#endif
    result_ = key_ ? gk::Validate(*graph_, *key_) : gk::ValidationResult{};
#if SPDLOG_ACTIVE_LEVEL <= SPDLOG_LEVEL_TRACE
    if (validation_trace)
        LOG_TRACE("GK phase 'validation': {} ns",
                  std::chrono::duration_cast<std::chrono::nanoseconds>(
                          std::chrono::steady_clock::now() - validation_started)
                          .count());
#endif
    LOG_INFO("GK validation finished: {} violations", result_->violations.size());
}

gk::ValidationResult const& GkValidator::GetResult() const {
    if (!result_) throw std::logic_error("GK validation has no successful execution result");
    return *result_;
}

}  // namespace algos
