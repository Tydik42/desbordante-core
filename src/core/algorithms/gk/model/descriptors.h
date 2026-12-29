#pragma once

#include <cstddef>
#include <functional>
#include <string>
#include <unordered_map>
#include <vector>

namespace gk::model {

// Labels are accepted at the API boundary. Only numeric IDs reach the search.
enum class NodeKind { kEntity, kValue };

struct Node {
    NodeKind kind;
    std::string id_or_val;
    std::string type;

    bool operator==(Node const& other) const {
        return kind == other.kind && id_or_val == other.id_or_val &&
               (kind == NodeKind::kValue || type == other.type);
    }
};

struct Triple {
    Node subject;
    std::string predicate;
    Node object;
};

enum class VarKind { kEntity, kValue, kConstant, kWildcard };

struct Variable {
    VarKind kind;
    std::string name;
    bool operator==(Variable const&) const = default;
};

}  // namespace gk::model

template <>
struct std::hash<gk::model::Variable> {
    std::size_t operator()(gk::model::Variable const& variable) const {
        auto const name = std::hash<std::string>{}(variable.name);
        auto const kind = std::hash<int>{}(static_cast<int>(variable.kind));
        return name ^ (kind + static_cast<std::size_t>(0x9e3779b9) + (name << 6U) + (name >> 2U));
    }
};

namespace gk::model {

struct PatternTriple {
    Variable subject;
    std::string predicate;
    Variable object;
};

using Pattern = std::vector<PatternTriple>;

struct GraphKeyDescriptor {
    Pattern Q;
    std::unordered_map<Variable, std::string> T_Q;
    Variable root_x;

    // Check the descriptor shape and types, not whether the key holds in a graph.
    void Check() const;
};

}  // namespace gk::model
