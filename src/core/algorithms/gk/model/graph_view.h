#pragma once

#include <algorithm>
#include <memory>
#include <ranges>
#include <span>
#include <unordered_map>

#include "core/algorithms/gk/model/graph.h"

namespace gk {

// Borrows an immutable string graph. Construction/copying are O(1). WithIndex
// optionally builds shared adjacency in expected O(|E|) time and O(|V| + |E|)
// storage, without copying triples. Prepare it outside pair/search loops.
// Ranges retain the index, but still borrow the graph: do not move or modify it.
class GraphView {
    using Triples = std::vector<model::Triple const*>;
    using Adjacency = std::unordered_map<model::PredicateId, Triples>;

    struct Neighbors {
        Adjacency outgoing;
        Adjacency incoming;
    };

    using Index = std::unordered_map<model::Node, Neighbors>;

    auto Adjacent(model::Node const& vertex, model::PredicateId const& predicate,
                  bool outgoing) const {
        std::span<model::Triple const* const> triples;
        if (index_) {
            if (auto const found = index_->find(vertex); found != index_->end()) {
                auto const& adjacency = outgoing ? found->second.outgoing : found->second.incoming;
                if (auto const edges = adjacency.find(predicate); edges != adjacency.end())
                    triples = edges->second;
            }
        }
        auto const count = index_ ? triples.size() : graph_->size();
        return std::views::iota(std::size_t{0}, count) |
               std::views::transform([owner = index_, graph = graph_,
                                      triples](std::size_t row) -> model::Triple const& {
                   return owner ? *triples[row] : (*graph)[row];
               }) |
               std::views::filter([indexed = bool(index_), vertex, predicate,
                                   outgoing](model::Triple const& triple) {
                   return indexed || (triple.predicate == predicate &&
                                      (outgoing ? triple.subject : triple.object) == vertex);
               });
    }

public:
    GraphView(model::Graph const& graph) : graph_(&graph) {}

    GraphView(model::Graph&&) = delete;
    GraphView(model::Graph const&&) = delete;

    GraphView WithIndex() const {
        auto result = *this;
        if (!result.index_) result.index_ = BuildIndex(*graph_);
        return result;
    }

    model::Graph const& Base() const noexcept {
        return *graph_;
    }

    auto begin() const {
        return graph_->begin();
    }

    auto end() const {
        return graph_->end();
    }

    auto Outgoing(model::Node const& vertex, model::PredicateId const& predicate) const {
        return Adjacent(vertex, predicate, true);
    }

    auto Incoming(model::Node const& vertex, model::PredicateId const& predicate) const {
        return Adjacent(vertex, predicate, false);
    }

    bool HasEdge(model::Node const& subject, model::PredicateId const& predicate,
                 model::Node const& object) const {
        return std::ranges::any_of(Outgoing(subject, predicate),
                                   [&](auto const& triple) { return triple.object == object; });
    }

private:
    model::Graph const* graph_;
    std::shared_ptr<Index const> index_;

    static std::shared_ptr<Index const> BuildIndex(model::Graph const& graph) {
        auto index = std::make_shared<Index>();
        for (auto const& triple : graph) {
            (*index)[triple.subject].outgoing[triple.predicate].push_back(&triple);
            (*index)[triple.object].incoming[triple.predicate].push_back(&triple);
        }
        return index;
    }
};

}  // namespace gk
