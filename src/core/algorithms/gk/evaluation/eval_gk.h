#pragma once

#include <cstddef>

#include "core/algorithms/gk/model/graph_view.h"
#include "core/algorithms/gk/model/joint_mapping.h"
#include "core/algorithms/gk/model/key.h"

namespace gk {

struct EvalGKInput {
    // Graphs sharing one metadata domain, both containing their root.
    GraphView first_graph;
    GraphView second_graph;
    VertexId first_root;
    VertexId second_root;
};

class EvalGK {
public:
    // Takes an already prepared key, including its constraint-first traversal. No input
    // validation, localization, filtering, reduction or instrumentation here.
    explicit EvalGK(GraphKey key);

    // Both graphs use the same metadata's entity numbering. Each call
    // resets the owned mapping without reallocating it. Full/selected inputs
    // are dispatched once, so full graphs use plain CSR spans throughout the
    // recursion. Roots have the key's root type and belong to their inputs.
    // Concurrent searches require separate evaluator instances.
    bool Evaluate(EvalGKInput const& input);

    TraversalOrder const& GetTraversalOrder() const& noexcept {
        return key_.traversal_order;
    }

    TraversalOrder const& GetTraversalOrder() const&& = delete;

private:
    template <typename FirstGraph, typename SecondGraph>
    bool SearchStep(std::size_t step, FirstGraph const& first_graph,
                    SecondGraph const& second_graph);
    // Candidate generation already enforces equality for ordinary entity variables.
    bool IsFeasible(PatternNodeId variable, VertexId first, VertexId second,
                    Graph const& graph) const;

    GraphKey key_;
    JointMapping m_;
};

}  // namespace gk
