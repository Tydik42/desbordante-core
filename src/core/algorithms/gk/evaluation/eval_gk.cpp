#include "core/algorithms/gk/evaluation/eval_gk.h"

#include <utility>

namespace gk {

EvalGK::EvalGK(GraphKey key) : key_(std::move(key)) {}

bool EvalGK::Evaluate(EvalGKInput const& input, EquivalenceRelation const& eq) {
    m_.Reset();
    m_.Bind(input.first_root, input.second_root, key_.descriptor.root_x);
    return SearchStep(0, input, eq);
}

bool EvalGK::SearchStep(std::size_t step, EvalGKInput const& input, EquivalenceRelation const& eq) {
    if (step >= key_.traversal_order.size()) {
        return true;
    }

    auto const& [current_subject, predicate, current_object] =
            key_.descriptor.Q[key_.traversal_order[step]];

    bool const subject_bound = m_.IsBound(current_subject);
    bool const object_bound = m_.IsBound(current_object);

    // Both endpoints are assigned: check the edge before expanding further.
    if (subject_bound && object_bound) {
        auto const& [s1, s2] = m_.Get(current_subject);
        auto const& [o1, o2] = m_.Get(current_object);

        return input.first_graph.HasEdge(s1, predicate, o1) &&
               input.second_graph.HasEdge(s2, predicate, o2) && SearchStep(step + 1, input, eq);
    }

    // The connected traversal leaves exactly one unbound endpoint.
    bool const forward = subject_bound;
    auto const& variable = forward ? current_object : current_subject;
    auto const [first_anchor, second_anchor] = m_.Get(forward ? current_subject : current_object);
    auto try_pair = [&](model::Node const& first, model::Node const& second) {
        if (!IsFeasible(variable, first, second, eq)) return false;
        m_.Bind(first, second, variable);
        if (SearchStep(step + 1, input, eq)) return true;
        m_.Unbind(variable);
        return false;
    };
    if (variable.kind == model::VarKind::kConstant) {
        model::Node const value{model::NodeKind::kValue, variable.name, {}};
        bool const first_present =
                forward ? input.first_graph.HasEdge(first_anchor, predicate, value)
                        : input.first_graph.HasEdge(value, predicate, first_anchor);
        bool const second_present =
                forward ? input.second_graph.HasEdge(second_anchor, predicate, value)
                        : input.second_graph.HasEdge(value, predicate, second_anchor);
        return first_present && second_present && try_pair(value, value);
    }
    auto first_edges = forward ? input.first_graph.Outgoing(first_anchor, predicate)
                               : input.first_graph.Incoming(first_anchor, predicate);
    auto second_edges = forward ? input.second_graph.Outgoing(second_anchor, predicate)
                                : input.second_graph.Incoming(second_anchor, predicate);
    for (auto const& first : first_edges) {
        auto const& v1 = forward ? first.object : first.subject;
        for (auto const& second : second_edges) {
            auto const& v2 = forward ? second.object : second.subject;
            if (try_pair(v1, v2)) return true;
        }
    }

    return false;
}

bool EvalGK::IsFeasible(model::Variable const& u, model::Node const& v1, model::Node const& v2,
                        EquivalenceRelation const& eq) const {
    if (!m_.IsInjective(u, v1, v2)) return false;

    bool const are_entities =
            v1.kind == model::NodeKind::kEntity && v2.kind == model::NodeKind::kEntity;
    bool const are_values =
            v1.kind == model::NodeKind::kValue && v2.kind == model::NodeKind::kValue;

    switch (u.kind) {
        case model::VarKind::kEntity:
        case model::VarKind::kWildcard: {
            if (!are_entities) return false;

            auto const& type = key_.descriptor.T_Q.at(u);
            if (v1.type != type || v2.type != type) return false;

            return u.kind == model::VarKind::kWildcard || u == key_.descriptor.root_x ||
                   eq.AreEquivalent(v1.id_or_val, v2.id_or_val);
        }

        case model::VarKind::kValue:
            return are_values && v1.id_or_val == v2.id_or_val;

        case model::VarKind::kConstant:
            return are_values && v1.id_or_val == u.name && v2.id_or_val == u.name;
    }

    return false;
}
}  // namespace gk
