#pragma once

#include <filesystem>
#include <memory>
#include <optional>
#include <vector>

#include "core/algorithms/algorithm.h"
#include "core/algorithms/gk/model/graph.h"
#include "core/algorithms/gk/model/key.h"
#include "core/algorithms/gk/model/result_types.h"

namespace algos {

class GkValidator : public Algorithm {
public:
    GkValidator();

    bool Holds() const {
        return GetResult().holds;
    }

    std::vector<gk::EntityPair> const& GetViolations() const {
        return GetResult().violations;
    }

    gk::ValidationResult const& GetResult() const;

private:
    std::shared_ptr<gk::Graph const> graph_;
    std::filesystem::path graph_path_;
    gk::model::GraphKeyDescriptor source_key_;
    std::optional<gk::GraphKey> key_;
    std::optional<gk::ValidationResult> result_;
    // An absent key also represents a valid load with no embeddings.
    bool data_ready_ = false;

    void RegisterOptions();
    void LoadDataInternal() final;
    void ExecuteInternal() final;
    void ResetState() final;
};

}  // namespace algos
