#include "core/algorithms/gk/optimizations/pairing_filter.h"

#include <algorithm>
#include <functional>
#include <unordered_map>
#include <unordered_set>
#include <utility>

namespace gk {
namespace {

using namespace model;

struct PairHash {
    std::size_t operator()(VertexPair const& pair) const {
        auto const hash = std::hash<Node>{}(pair.first);
        return hash ^ (std::hash<Node>{}(pair.second) + (hash << 6U) + (hash >> 2U));
    }
};

using NodeSet = std::unordered_set<Node>;
using Relation = std::unordered_set<VertexPair, PairHash>;

NodeSet CollectNodes(GraphView const& graph) {
    NodeSet nodes;
    for (auto const& triple : graph) {
        nodes.insert(triple.subject);
        nodes.insert(triple.object);
    }
    return nodes;
}

bool Compatible(Variable const& variable, Node const& first, Node const& second,
                GraphKeyDescriptor const& key) {
    switch (variable.kind) {
        case VarKind::kEntity:
        case VarKind::kWildcard:
            return first.kind == NodeKind::kEntity && second.kind == NodeKind::kEntity &&
                   first.type == key.T_Q.at(variable) && second.type == first.type;
        case VarKind::kValue:
            return first.kind == NodeKind::kValue && second.kind == NodeKind::kValue &&
                   first == second;
        case VarKind::kConstant:
            return first.kind == NodeKind::kValue && second.kind == NodeKind::kValue &&
                   first.id_or_val == variable.name && second.id_or_val == variable.name;
    }
    return false;
}

bool HasSupport(VertexPair const& pair, PredicateId const& predicate, GraphView const& first,
                GraphView const& second, Relation const& neighbors, bool outgoing) {
    auto left = outgoing ? first.Outgoing(pair.first, predicate)
                         : first.Incoming(pair.first, predicate);
    auto right = outgoing ? second.Outgoing(pair.second, predicate)
                          : second.Incoming(pair.second, predicate);
    for (auto const& first_edge : left) {
        for (auto const& second_edge : right) {
            auto const& first_neighbor = outgoing ? first_edge.object : first_edge.subject;
            auto const& second_neighbor = outgoing ? second_edge.object : second_edge.subject;
            if (neighbors.contains({first_neighbor, second_neighbor})) return true;
        }
    }
    return false;
}

}  // namespace

PairingRelation ComputePairing(GraphKey const& graph_key, GraphView first_graph,
                               GraphView second_graph) {
    first_graph = first_graph.WithIndex();
    second_graph = second_graph.WithIndex();
    auto const& key = graph_key.descriptor;
    std::vector<Variable> variables;
    std::vector<std::pair<std::size_t, std::size_t>> endpoints;
    auto index_of = [&](Variable const& variable) {
        auto const found = std::ranges::find(variables, variable);
        if (found != variables.end()) return static_cast<std::size_t>(found - variables.begin());
        variables.push_back(variable);
        return variables.size() - 1;
    };
    for (auto const& triple : key.Q) {
        auto const subject = index_of(triple.subject);
        auto const object = index_of(triple.object);
        endpoints.emplace_back(subject, object);
    }
    auto const first = CollectNodes(first_graph);
    auto const second = CollectNodes(second_graph);
    std::vector<Relation> relation(variables.size());
    for (std::size_t u = 0; u < variables.size(); ++u)
        for (auto const& left : first)
            for (auto const& right : second)
                if (Compatible(variables[u], left, right, key)) relation[u].insert({left, right});
    bool changed;
    do {
        changed = false;
        for (std::size_t u = 0; u < variables.size(); ++u) {
            for (auto it = relation[u].begin(); it != relation[u].end();) {
                bool supported = true;
                for (std::size_t t = 0; t < endpoints.size() && supported; ++t) {
                    auto const [subject, object] = endpoints[t];
                    auto const& predicate = key.Q[t].predicate;
                    if (subject == u)
                        supported = HasSupport(*it, predicate, first_graph, second_graph,
                                               relation[object], true);
                    if (supported && object == u)
                        supported = HasSupport(*it, predicate, first_graph, second_graph,
                                               relation[subject], false);
                }
                if (supported)
                    ++it;
                else {
                    it = relation[u].erase(it);
                    changed = true;
                }
            }
        }
    } while (changed);
    PairingRelation result;
    for (std::size_t u = 0; u < variables.size(); ++u)
        result.pairs.emplace(variables[u],
                             std::vector<VertexPair>(relation[u].begin(), relation[u].end()));
    return result;
}

}  // namespace gk
