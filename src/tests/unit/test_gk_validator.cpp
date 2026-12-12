#include <algorithm>
#include <array>
#include <cstddef>
#include <filesystem>
#include <fstream>
#include <initializer_list>
#include <memory>
#include <optional>
#include <sstream>
#include <stdexcept>
#include <string>
#include <string_view>
#include <type_traits>
#include <typeinfo>
#include <unordered_map>
#include <unordered_set>
#include <utility>
#include <vector>

#include <boost/any.hpp>
#include <gtest/gtest.h>
#include <spdlog/sinks/ostream_sink.h>

#include "core/algorithms/gk/evaluation/eval_gk.h"
#include "core/algorithms/gk/gk_validator/gk_validator.h"
#include "core/algorithms/gk/model/equivalence_relation.h"
#include "core/algorithms/gk/model/graph_builder.h"
#include "core/algorithms/gk/model/joint_mapping.h"
#include "core/algorithms/gk/model/key.h"
#include "core/algorithms/gk/optimizations/evaluation.h"
#include "core/algorithms/gk/optimizations/subgraph_reduction.h"
#include "core/algorithms/gk/parser/graph_parser.h"
#include "core/config/exceptions.h"
#include "core/config/names.h"
#include "core/util/logger.h"

namespace {

constexpr std::array kExecutionModes{std::array{false, false, false},
                                     std::array{true, false, false}, std::array{true, true, false},
                                     std::array{true, true, true}};

void ConfigureExecution(algos::Algorithm& algorithm, bool localization, bool pairing,
                        bool reduction) {
    using namespace config::names;
    algorithm.SetOption(kGkUseLocalization, localization);
    if (localization) algorithm.SetOption(kGkUsePairingFilter, pairing);
    if (pairing) algorithm.SetOption(kGkUseSubgraphReduction, reduction);
}

using gk::model::Graph;
using gk::model::GraphKeyDescriptor;
using gk::model::Node;
using gk::model::NodeKind;
using gk::model::Pattern;
using gk::model::PatternTriple;
using gk::model::Triple;
using gk::model::TypeId;
using gk::model::Variable;
using gk::model::VarKind;

Variable EntityVariable(std::string name) {
    return {VarKind::kEntity, std::move(name)};
}

Variable ValueVariable(std::string name) {
    return {VarKind::kValue, std::move(name)};
}

Variable Constant(std::string value) {
    return {VarKind::kConstant, std::move(value)};
}

Variable Wildcard(std::string name) {
    return {VarKind::kWildcard, std::move(name)};
}

Node Entity(std::string id, std::string type) {
    return {NodeKind::kEntity, std::move(id), std::move(type)};
}

Node Value(std::string value) {
    return {NodeKind::kValue, std::move(value), {}};
}

GraphKeyDescriptor MakeKey(Pattern pattern,
                           std::initializer_list<std::pair<Variable, TypeId>> type_entries,
                           Variable root) {
    std::unordered_map<Variable, TypeId> types;
    for (auto const& [variable, type] : type_entries) types.emplace(variable, type);
    return {std::move(pattern), std::move(types), std::move(root)};
}

GraphKeyDescriptor OneEdgeEntityKey() {
    Variable const x = EntityVariable("x");
    Variable const y = EntityVariable("y");
    return MakeKey({{{x, "p", y}}}, {{x, "X"}, {y, "Y"}}, x);
}

GraphKeyDescriptor OneEdgeWildcardKey() {
    Variable const x = EntityVariable("x");
    Variable const y = Wildcard("y");
    return MakeKey({{{x, "p", y}}}, {{x, "X"}, {y, "Y"}}, x);
}

gk::EquivalenceRelation Identity(std::initializer_list<std::string> entities) {
    return gk::EquivalenceRelation{std::vector<std::string>(entities)};
}

bool Evaluate(GraphKeyDescriptor const& key, gk::EquivalenceRelation const& eq,
              Graph const& first_graph, Graph const& second_graph, Node const& first_root,
              Node const& second_root) {
    auto const graph_key = gk::BuildGraphKey(key);
    gk::EvalGK eval(graph_key);
    bool const baseline = eval.Evaluate({first_graph, second_graph, first_root, second_root}, eq);
    auto const radius = gk::GetPatternRadius(gk::BuildGraphKey(key));
    std::array<Node const*, 1> const first_roots{&first_root}, second_roots{&second_root};
    for (auto const [localization, pairing, reduction] : kExecutionModes) {
        gk::Neighborhoods first(first_graph, first_roots, radius),
                second(second_graph, second_roots, radius);
        auto const left = localization ? first[0] : gk::GraphView(first_graph);
        auto const right = localization ? second[0] : gk::GraphView(second_graph);
        EXPECT_EQ(gk::EvaluatePair(eval, graph_key, {left, right, first_root, second_root}, eq,
                                   pairing, reduction),
                  baseline);
    }
    return baseline;
}

std::unique_ptr<algos::GkValidator> CreateValidator(Graph graph, GraphKeyDescriptor key) {
    auto validator = std::make_unique<algos::GkValidator>();
    validator->SetOption(config::names::kGkGraphData, boost::any{std::move(graph)});
    validator->SetOption(config::names::kGkKeyData, boost::any{std::move(key)});
    validator->LoadData();
    return validator;
}

void SetBaselineExecutionOptions(algos::GkValidator& validator) {
    validator.SetOption(config::names::kGkUseLocalization, false);
}

void ExpectInvalidDescriptor(Graph graph, GraphKeyDescriptor key, std::string_view label) {
    SCOPED_TRACE(std::string(label));
    EXPECT_THROW(CreateValidator(std::move(graph), std::move(key)), std::invalid_argument);
}

Graph SharedTargetGraph() {
    Node const target = Entity("shared", "Y");
    return {{Entity("a", "X"), "p", target}, {Entity("b", "X"), "p", target}};
}

Graph ThreeRootViolationsGraph() {
    Node const target = Entity("shared", "Y");
    return {{Entity("a", "X"), "p", target},
            {Entity("b", "X"), "p", target},
            {Entity("c", "X"), "p", target},
            {Entity("foreign", "Z"), "p", target}};
}

std::filesystem::path WriteTempGraph(std::string_view csv, std::string_view file_name) {
    std::filesystem::path const path = std::filesystem::temp_directory_path() / file_name;
    std::ofstream file(path);
    if (!file) throw std::runtime_error("Could not create temporary GK graph file");
    file << csv;
    return path;
}

}  // namespace

TEST(GkValidatorTest, GkValidatorEquivalenceRelationKeepsClosure) {
    gk::EquivalenceRelation eq = Identity({"a", "b", "c"});

    EXPECT_TRUE(eq.IsIdentity());
    EXPECT_FALSE(eq.Merge("a", "a"));
    EXPECT_TRUE(eq.IsIdentity());

    EXPECT_TRUE(eq.AreEquivalent("a", "a"));
    EXPECT_TRUE(eq.AreEquivalent("b", "b"));
    EXPECT_FALSE(eq.AreEquivalent("a", "b"));

    EXPECT_TRUE(eq.Merge("a", "b"));
    EXPECT_FALSE(eq.IsIdentity());
    EXPECT_TRUE(eq.Merge("b", "c"));

    for (std::string const& lhs : {"a", "b", "c"}) {
        for (std::string const& rhs : {"a", "b", "c"}) {
            EXPECT_TRUE(eq.AreEquivalent(lhs, rhs));
        }
    }

    std::size_t const relation_size = eq.GetRelation().size();
    EXPECT_FALSE(eq.Merge("a", "c"));
    eq.AddEntity("d");
    EXPECT_EQ(eq.GetRelation().size(), relation_size + 1);
    EXPECT_TRUE(eq.AreEquivalent("d", "d"));
    EXPECT_FALSE(eq.AreEquivalent("a", "d"));
    eq.AddEntity("d");
    EXPECT_EQ(eq.GetEntityCount(), 4U);
    EXPECT_EQ(eq.GetClassCount(), 2U);
    EXPECT_EQ(eq.GetClasses(), (gk::EquivalenceRelation::Classes{{"a", "b", "c"}, {"d"}}));
    EXPECT_FALSE(eq.AreEquivalent("unknown", "unknown"));
}

TEST(GkValidatorTest, GkValidatorEquivalenceCopiesMovesAndReusesBothStorageModes) {
    static_assert(std::is_nothrow_move_constructible_v<gk::EquivalenceRelation>);
    static_assert(std::is_nothrow_move_assignable_v<gk::EquivalenceRelation>);
    auto expect_empty_and_reuse = [](gk::EquivalenceRelation& eq) {
        EXPECT_EQ(eq.GetEntityCount(), 0U);
        EXPECT_EQ(eq.GetClassCount(), 0U);
        EXPECT_TRUE(eq.IsIdentity());
        EXPECT_TRUE(eq.GetClasses().empty());
        EXPECT_TRUE(eq.GetRelation().empty());
        EXPECT_FALSE(eq.AreEquivalent("a", "a"));
        eq.AddEntity("fresh");
        EXPECT_EQ(eq.GetEntityCount(), 1U);
        EXPECT_EQ(eq.GetClassCount(), 1U);
        EXPECT_TRUE(eq.IsIdentity());
        EXPECT_TRUE(eq.Merge("fresh", "another"));
        EXPECT_EQ(eq.GetEntityCount(), 2U);
        EXPECT_EQ(eq.GetClassCount(), 1U);
        EXPECT_TRUE(eq.AreEquivalent("fresh", "another"));
        EXPECT_EQ(eq.GetRelation().size(), 4U);
    };
    for (bool materialized : {false, true}) {
        for (bool cached : {false, true}) {
            SCOPED_TRACE(::testing::Message()
                         << "materialized=" << materialized << ", cached=" << cached);
            auto source = Identity({"a", "b", "c", "d"});
            if (materialized) source.Merge("a", "b");
            auto const expected = source.GetClasses();
            gk::EquivalenceRelation::Relation relation;
            for (auto const& group : expected)
                for (auto const& first : group)
                    for (auto const& second : group) relation.emplace(first, second);
            if (cached) EXPECT_EQ(source.GetRelation(), relation);

            auto copy = source;
            EXPECT_TRUE(copy.Merge("c", "d"));
            EXPECT_EQ(source.GetClasses(), expected);
            copy = source;
            EXPECT_EQ(copy.GetClasses(), expected);
            EXPECT_EQ(copy.GetRelation(), relation);

            gk::EquivalenceRelation moved(std::move(source));
            EXPECT_EQ(moved.GetClasses(), expected);
            EXPECT_EQ(moved.GetClassCount(), expected.size());
            EXPECT_EQ(moved.GetEntityCount(), 4U);
            EXPECT_EQ(moved.IsIdentity(), !materialized);
            expect_empty_and_reuse(source);
            if (cached) EXPECT_EQ(moved.GetRelation(), relation);

            auto assigned = Identity({"old", "other"});
            assigned.Merge("old", "other");
            assigned.GetRelation();
            assigned = std::move(moved);
            EXPECT_EQ(assigned.GetClasses(), expected);
            EXPECT_EQ(assigned.GetClassCount(), expected.size());
            EXPECT_EQ(assigned.GetEntityCount(), 4U);
            EXPECT_EQ(assigned.IsIdentity(), !materialized);
            EXPECT_EQ(assigned.GetRelation(), relation);
            EXPECT_FALSE(assigned.AreEquivalent("old", "other"));
            expect_empty_and_reuse(moved);

            auto* const self = &assigned;
            assigned = *self;
            assigned = std::move(*self);
            EXPECT_EQ(assigned.GetClasses(), expected);
            EXPECT_EQ(assigned.GetRelation(), relation);
            EXPECT_EQ(assigned.GetClassCount(), expected.size());
        }
    }
}

TEST(GkValidatorTest, GkValidatorEquivalenceMovesEmptyRelations) {
    gk::EquivalenceRelation source;
    EXPECT_TRUE(source.GetRelation().empty());
    gk::EquivalenceRelation moved(std::move(source));
    EXPECT_TRUE(source.IsIdentity());
    EXPECT_EQ(source.GetClassCount(), 0U);
    EXPECT_TRUE(moved.IsIdentity());
    EXPECT_TRUE(moved.GetRelation().empty());

    auto assigned = Identity({"old", "other"});
    assigned.Merge("old", "other");
    assigned.GetRelation();
    assigned = std::move(moved);
    for (auto const* eq : {&source, &moved, &assigned}) {
        EXPECT_EQ(eq->GetEntityCount(), 0U);
        EXPECT_EQ(eq->GetClassCount(), 0U);
        EXPECT_TRUE(eq->IsIdentity());
        EXPECT_TRUE(eq->GetClasses().empty());
        EXPECT_TRUE(eq->GetRelation().empty());
    }
    assigned.AddEntity("fresh");
    EXPECT_EQ(assigned.GetClassCount(), 1U);
    EXPECT_EQ(assigned.GetRelation().size(), 1U);
}

TEST(GkValidatorTest, GkValidatorJointMappingSupportsLifecycleAndInjectivity) {
    gk::JointMapping mapping;
    Variable const x = EntityVariable("x");
    Variable const y = EntityVariable("y");

    EXPECT_TRUE(mapping.All().empty());
    Node const first_x = Entity("first-x", "X");
    Node const second_x = Entity("second-x", "X");
    mapping.Bind(first_x, second_x, x);
    EXPECT_TRUE(mapping.IsBound(x));
    EXPECT_EQ(mapping.Get(x), (gk::JointMapping::Mapping{first_x, second_x}));

    EXPECT_FALSE(mapping.IsInjective(y, first_x, Entity("another", "X")));
    EXPECT_FALSE(mapping.IsInjective(y, Entity("another", "X"), second_x));
    EXPECT_TRUE(mapping.IsInjective(y, Entity("another", "X"), Entity("another", "X")));
    EXPECT_TRUE(mapping.IsInjective(x, first_x, second_x));

    Node const first_y = Entity("first-y", "Y");
    Node const second_y = Entity("second-y", "Y");
    mapping.Bind(first_y, second_y, y);
    EXPECT_EQ(mapping.All().size(), 2U);
    mapping.Unbind(y);
    EXPECT_FALSE(mapping.IsBound(y));

    Node const rebound_first = Entity("rebound-first", "X");
    Node const rebound_second = Entity("rebound-second", "X");
    mapping.Bind(rebound_first, rebound_second, x);
    EXPECT_EQ(mapping.Get(x), (gk::JointMapping::Mapping{rebound_first, rebound_second}));
    EXPECT_EQ(mapping.All().size(), 1U);
}

TEST(GkValidatorTest, GkValidatorBuildsIndependentGraphKeyFromDescriptor) {
    auto descriptor = OneEdgeEntityKey();
    EXPECT_NO_THROW(descriptor.Check());

    gk::GraphKey const key = gk::BuildGraphKey(descriptor);
    EXPECT_EQ(key.traversal_order, (gk::TraversalOrder{0}));
    EXPECT_EQ(key.descriptor.Q.front().predicate, descriptor.Q.front().predicate);
    EXPECT_EQ(key.descriptor.T_Q, descriptor.T_Q);
    EXPECT_EQ(key.descriptor.root_x, descriptor.root_x);

    descriptor.Q.front().predicate.clear();
    EXPECT_FALSE(key.descriptor.Q.front().predicate.empty());
    EXPECT_NO_THROW(key.descriptor.Check());
    EXPECT_THROW(descriptor.Check(), std::invalid_argument);
    EXPECT_THROW(gk::BuildGraphKey(descriptor), std::invalid_argument);
}

TEST(GkValidatorTest, GkValidatorTraversalOrderRejectsEmptyOrDisconnectedPattern) {
    Variable const x = EntityVariable("x");
    Variable const y = EntityVariable("y");
    Variable const z = EntityVariable("z");
    Variable const w = EntityVariable("w");
    EXPECT_THROW(gk::BuildGraphKey(MakeKey({}, {{x, "X"}}, x)), std::invalid_argument);
    EXPECT_THROW(gk::BuildGraphKey(MakeKey({{x, "p", y}, {z, "q", w}},
                                           {{x, "X"}, {y, "Y"}, {z, "Z"}, {w, "W"}}, x)),
                 std::invalid_argument);
}

TEST(GkValidatorTest, GkValidatorTraversalOrderIsDeterministicAndConnected) {
    Variable const x = EntityVariable("x");
    Variable const y = EntityVariable("y");
    Variable const z = EntityVariable("z");
    Variable const w = EntityVariable("w");
    GraphKeyDescriptor const key = MakeKey({{z, "q", w}, {x, "p", y}, {y, "r", z}},
                                           {{x, "X"}, {y, "Y"}, {z, "Z"}, {w, "W"}}, x);
    gk::EvalGK const eval(gk::BuildGraphKey(key));
    gk::TraversalOrder const& order = eval.GetTraversalOrder();

    ASSERT_EQ(order, (gk::TraversalOrder{1, 2, 0}));
    std::unordered_set<std::size_t> used;
    std::vector<Variable> reached{x};
    for (std::size_t const index : order) {
        ASSERT_LT(index, key.Q.size());
        EXPECT_TRUE(used.insert(index).second);
        PatternTriple const& triple = key.Q[index];
        bool const touches_reached =
                std::find(reached.begin(), reached.end(), triple.subject) != reached.end() ||
                std::find(reached.begin(), reached.end(), triple.object) != reached.end();
        EXPECT_TRUE(touches_reached);
        if (std::find(reached.begin(), reached.end(), triple.subject) == reached.end()) {
            reached.push_back(triple.subject);
        }
        if (std::find(reached.begin(), reached.end(), triple.object) == reached.end()) {
            reached.push_back(triple.object);
        }
    }
    EXPECT_EQ(used.size(), key.Q.size());
    EXPECT_EQ(reached.size(), 4U);
}

TEST(GkValidatorTest, GkValidatorEvalGkAcceptsOutgoingAndIncomingEdges) {
    Variable const x = EntityVariable("x");
    Variable const y = EntityVariable("y");
    Graph const outgoing_first = {{Entity("a", "X"), "p", Entity("target", "Y")}};
    Graph const outgoing_second = {{Entity("b", "X"), "p", Entity("target", "Y")}};
    GraphKeyDescriptor const outgoing_key = MakeKey({{{x, "p", y}}}, {{x, "X"}, {y, "Y"}}, x);
    gk::EquivalenceRelation const outgoing_eq = Identity({"a", "b", "target"});
    EXPECT_TRUE(Evaluate(outgoing_key, outgoing_eq, outgoing_first, outgoing_second,
                         Entity("a", "X"), Entity("b", "X")));

    Graph const incoming_first = {{Entity("target", "Y"), "p", Entity("a", "X")}};
    Graph const incoming_second = {{Entity("target", "Y"), "p", Entity("b", "X")}};
    GraphKeyDescriptor const incoming_key = MakeKey({{{y, "p", x}}}, {{x, "X"}, {y, "Y"}}, x);
    gk::EquivalenceRelation const incoming_eq = Identity({"a", "b", "target"});
    EXPECT_TRUE(Evaluate(incoming_key, incoming_eq, incoming_first, incoming_second,
                         Entity("a", "X"), Entity("b", "X")));
}

TEST(GkValidatorTest, GkValidatorEvalGkRejectsMissingAndMismatchedEdges) {
    GraphKeyDescriptor const key = OneEdgeEntityKey();
    gk::EquivalenceRelation const eq = Identity({"a", "b", "target"});
    Graph const first = {{Entity("a", "X"), "p", Entity("target", "Y")}};
    Graph const second = {{Entity("b", "X"), "p", Entity("target", "Y")}};

    EXPECT_FALSE(Evaluate(key, eq, first, Graph{}, Entity("a", "X"), Entity("b", "X")));
    EXPECT_FALSE(Evaluate(key, eq, Graph{}, second, Entity("a", "X"), Entity("b", "X")));
    EXPECT_FALSE(Evaluate(key, eq, first, {{Entity("b", "X"), "q", Entity("target", "Y")}},
                          Entity("a", "X"), Entity("b", "X")));
}

TEST(GkValidatorTest, GkValidatorEvalGkChecksCandidateEntityTypes) {
    GraphKeyDescriptor const key = OneEdgeEntityKey();
    Graph const graph = {{Entity("a", "X"), "p", Entity("target", "Y")}};
    gk::EquivalenceRelation const eq = Identity({"a", "b", "target"});

    EXPECT_FALSE(Evaluate(key, eq, {{Entity("a", "X"), "p", Entity("target", "Z")}},
                          {{Entity("b", "X"), "p", Entity("target", "Z")}}, Entity("a", "X"),
                          Entity("b", "X")));

    GraphKeyDescriptor missing_root_type = key;
    missing_root_type.T_Q.erase(missing_root_type.root_x);
    EXPECT_THROW(gk::BuildGraphKey(missing_root_type), std::invalid_argument);
}

TEST(GkValidatorTest, GkValidatorEvalGkAppliesEquivalenceToEntityVariables) {
    Variable const x = EntityVariable("x");
    Variable const y = EntityVariable("y");
    GraphKeyDescriptor const key = MakeKey({{{x, "p", y}}}, {{x, "X"}, {y, "Y"}}, x);
    Graph const first = {{Entity("a", "X"), "p", Entity("left", "Y")}};
    Graph const second = {{Entity("b", "X"), "p", Entity("right", "Y")}};
    gk::EquivalenceRelation eq = Identity({"a", "b", "left", "right"});
    gk::EvalGK eval(gk::BuildGraphKey(key));

    EXPECT_FALSE(eval.Evaluate({first, second, Entity("a", "X"), Entity("b", "X")}, eq));
    eq.Merge("left", "right");
    EXPECT_TRUE(eval.Evaluate({first, second, Entity("a", "X"), Entity("b", "X")}, eq));
}

TEST(GkValidatorTest, GkValidatorEvalGkHandlesWildcardsValuesAndConstants) {
    Variable const x = EntityVariable("x");
    Variable const wildcard = Wildcard("wildcard");
    Variable const value = ValueVariable("value");
    Variable const constant = Constant("fixed");
    GraphKeyDescriptor const key =
            MakeKey({{{x, "p", wildcard}, {x, "q", value}, {x, "r", constant}}},
                    {{x, "X"}, {wildcard, "Y"}}, x);
    Graph const first = {{Entity("a", "X"), "p", Entity("left-wildcard", "Y")},
                         {Entity("a", "X"), "q", Value("same")},
                         {Entity("a", "X"), "r", Value("fixed")}};
    Graph const second = {{Entity("b", "X"), "p", Entity("right-wildcard", "Y")},
                          {Entity("b", "X"), "q", Value("same")},
                          {Entity("b", "X"), "r", Value("fixed")}};
    gk::EquivalenceRelation const eq = Identity({"a", "b"});

    EXPECT_TRUE(Evaluate(key, eq, first, second, Entity("a", "X"), Entity("b", "X")));
    EXPECT_FALSE(Evaluate(key, eq, first,
                          {{Entity("b", "X"), "p", Entity("right-wildcard", "Y")},
                           {Entity("b", "X"), "q", Value("different")},
                           {Entity("b", "X"), "r", Value("fixed")}},
                          Entity("a", "X"), Entity("b", "X")));
    EXPECT_FALSE(Evaluate(key, eq, first,
                          {{Entity("b", "X"), "p", Entity("right-wildcard", "Y")},
                           {Entity("b", "X"), "q", Value("same")},
                           {Entity("b", "X"), "r", Value("other")}},
                          Entity("a", "X"), Entity("b", "X")));

    EXPECT_FALSE(Evaluate(key, eq,
                          {{Entity("a", "X"), "p", Value("not-an-entity")},
                           {Entity("a", "X"), "q", Value("same")},
                           {Entity("a", "X"), "r", Value("fixed")}},
                          second, Entity("a", "X"), Entity("b", "X")));
    EXPECT_FALSE(Evaluate(key, eq, first,
                          {{Entity("b", "X"), "p", Entity("right-wildcard", "Y")},
                           {Entity("b", "X"), "q", Entity("same", "Y")},
                           {Entity("b", "X"), "r", Value("fixed")}},
                          Entity("a", "X"), Entity("b", "X")));
}

TEST(GkValidatorTest, GkValidatorEvalGkEnforcesInjectivity) {
    Variable const x = EntityVariable("x");
    Variable const y = EntityVariable("y");
    Variable const z = EntityVariable("z");
    GraphKeyDescriptor const entity_key =
            MakeKey({{{x, "p", y}, {x, "q", z}}}, {{x, "X"}, {y, "Y"}, {z, "Y"}}, x);

    Graph const same_target_first = {{Entity("a", "X"), "p", Entity("same", "Y")},
                                     {Entity("a", "X"), "q", Entity("same", "Y")}};
    Graph const same_target_second = {{Entity("b", "X"), "p", Entity("same", "Y")},
                                      {Entity("b", "X"), "q", Entity("same", "Y")}};
    EXPECT_FALSE(Evaluate(entity_key, Identity({"a", "b", "same"}), same_target_first,
                          same_target_second, Entity("a", "X"), Entity("b", "X")));

    Graph const distinct_first = {{Entity("a", "X"), "p", Entity("left", "Y")},
                                  {Entity("a", "X"), "q", Entity("right", "Y")}};
    Graph const same_second = {{Entity("b", "X"), "p", Entity("same", "Y")},
                               {Entity("b", "X"), "q", Entity("same", "Y")}};
    gk::EquivalenceRelation second_projection_eq = Identity({"a", "b", "left", "right", "same"});
    second_projection_eq.Merge("left", "same");
    second_projection_eq.Merge("right", "same");
    EXPECT_FALSE(Evaluate(entity_key, second_projection_eq, distinct_first, same_second,
                          Entity("a", "X"), Entity("b", "X")));

    Variable const value = ValueVariable("value");
    Variable const other_value = ValueVariable("other_value");
    GraphKeyDescriptor const value_key =
            MakeKey({{{x, "p", value}, {x, "q", other_value}}}, {{x, "X"}}, x);
    Graph const duplicate_values_first = {{Entity("a", "X"), "p", Value("same")},
                                          {Entity("a", "X"), "q", Value("same")}};
    Graph const duplicate_values_second = {{Entity("b", "X"), "p", Value("same")},
                                           {Entity("b", "X"), "q", Value("same")}};
    EXPECT_FALSE(Evaluate(value_key, Identity({"a", "b"}), duplicate_values_first,
                          duplicate_values_second, Entity("a", "X"), Entity("b", "X")));

    Variable const fixed = Constant("same");
    GraphKeyDescriptor const value_constant_key =
            MakeKey({{{x, "p", value}, {x, "q", fixed}}}, {{x, "X"}}, x);
    EXPECT_FALSE(Evaluate(value_constant_key, Identity({"a", "b"}), duplicate_values_first,
                          duplicate_values_second, Entity("a", "X"), Entity("b", "X")));
}

TEST(GkValidatorTest, GkValidatorEvalGkBacktracksInBothDirections) {
    Variable const x = EntityVariable("x");
    Variable const y = EntityVariable("y");
    Variable const z = EntityVariable("z");
    gk::EquivalenceRelation const eq = Identity({"a", "b", "bad-y", "good-y", "good-z"});

    GraphKeyDescriptor const forward_key =
            MakeKey({{{x, "p", y}, {y, "q", z}}}, {{x, "X"}, {y, "Y"}, {z, "Z"}}, x);
    Graph const forward_first = {{Entity("a", "X"), "p", Entity("bad-y", "Y")},
                                 {Entity("a", "X"), "p", Entity("good-y", "Y")},
                                 {Entity("good-y", "Y"), "q", Entity("good-z", "Z")}};
    Graph const forward_second = {{Entity("b", "X"), "p", Entity("bad-y", "Y")},
                                  {Entity("b", "X"), "p", Entity("good-y", "Y")},
                                  {Entity("good-y", "Y"), "q", Entity("good-z", "Z")}};
    EXPECT_TRUE(Evaluate(forward_key, eq, forward_first, forward_second, Entity("a", "X"),
                         Entity("b", "X")));

    GraphKeyDescriptor const backward_key =
            MakeKey({{{y, "p", x}, {z, "q", y}}}, {{x, "X"}, {y, "Y"}, {z, "Z"}}, x);
    Graph const backward_first = {{Entity("bad-y", "Y"), "p", Entity("a", "X")},
                                  {Entity("good-y", "Y"), "p", Entity("a", "X")},
                                  {Entity("good-z", "Z"), "q", Entity("good-y", "Y")}};
    Graph const backward_second = {{Entity("bad-y", "Y"), "p", Entity("b", "X")},
                                   {Entity("good-y", "Y"), "p", Entity("b", "X")},
                                   {Entity("good-z", "Z"), "q", Entity("good-y", "Y")}};
    EXPECT_TRUE(Evaluate(backward_key, eq, backward_first, backward_second, Entity("a", "X"),
                         Entity("b", "X")));
}

TEST(GkValidatorTest, GkValidatorEvalGkChecksBoundEdgesAndSelfLoops) {
    Variable const x = EntityVariable("x");
    Variable const y = EntityVariable("y");
    GraphKeyDescriptor const cycle_key =
            MakeKey({{{x, "p", y}, {y, "q", x}}}, {{x, "X"}, {y, "Y"}}, x);
    Graph const cycle_first = {{Entity("a", "X"), "p", Entity("target", "Y")},
                               {Entity("target", "Y"), "q", Entity("a", "X")}};
    Graph const cycle_second = {{Entity("b", "X"), "p", Entity("target", "Y")},
                                {Entity("target", "Y"), "q", Entity("b", "X")}};
    gk::EquivalenceRelation const eq = Identity({"a", "b", "target"});
    EXPECT_TRUE(
            Evaluate(cycle_key, eq, cycle_first, cycle_second, Entity("a", "X"), Entity("b", "X")));
    EXPECT_FALSE(Evaluate(cycle_key, eq, cycle_first,
                          {{Entity("b", "X"), "p", Entity("target", "Y")}}, Entity("a", "X"),
                          Entity("b", "X")));

    GraphKeyDescriptor const self_loop_key = MakeKey({{{x, "p", x}}}, {{x, "X"}}, x);
    Graph const self_loop_first = {{Entity("a", "X"), "p", Entity("a", "X")}};
    Graph const self_loop_second = {{Entity("b", "X"), "p", Entity("b", "X")}};
    EXPECT_TRUE(Evaluate(self_loop_key, eq, self_loop_first, self_loop_second, Entity("a", "X"),
                         Entity("b", "X")));
}

TEST(GkValidatorTest, GkValidatorEvalGkDoesNotLeakMappingBetweenCalls) {
    GraphKeyDescriptor const key = OneEdgeEntityKey();
    Graph const graph = {{Entity("a", "X"), "p", Entity("first-target", "Y")},
                         {Entity("b", "X"), "p", Entity("second-target", "Y")},
                         {Entity("c", "X"), "p", Entity("first-target", "Y")}};
    gk::EquivalenceRelation const eq = Identity({"a", "b", "c", "first-target", "second-target"});
    gk::EvalGK eval(gk::BuildGraphKey(key));

    EXPECT_FALSE(eval.Evaluate({graph, graph, Entity("a", "X"), Entity("b", "X")}, eq));
    EXPECT_TRUE(eval.Evaluate({graph, graph, Entity("a", "X"), Entity("c", "X")}, eq));
}

TEST(GkValidatorTest, GkValidatorRegistersOptionsAndAppliesDefaults) {
    algos::GkValidator validator;
    auto const possible = validator.GetPossibleOptions();
    EXPECT_TRUE(possible.contains(config::names::kGkGraphData));
    EXPECT_TRUE(possible.contains(config::names::kGkGraphPath));
    EXPECT_TRUE(possible.contains(config::names::kGkKeyData));
    EXPECT_TRUE(possible.contains(config::names::kGkUseLocalization));
    EXPECT_TRUE(possible.contains(config::names::kGkUsePairingFilter));
    EXPECT_TRUE(possible.contains(config::names::kGkUseSubgraphReduction));
    EXPECT_EQ(validator.GetTypeIndex(config::names::kGkGraphData), typeid(Graph));
    EXPECT_EQ(validator.GetTypeIndex(config::names::kGkGraphPath), typeid(std::filesystem::path));
    EXPECT_EQ(validator.GetTypeIndex(config::names::kGkKeyData), typeid(GraphKeyDescriptor));

    validator.SetOption(config::names::kGkGraphData, boost::any{SharedTargetGraph()});
    validator.SetOption(config::names::kGkKeyData, boost::any{OneEdgeEntityKey()});
    validator.LoadData();
    validator.SetOption(config::names::kGkUseLocalization);

    auto const values = validator.GetOptValues();
    EXPECT_FALSE(boost::any_cast<bool>(values.at(config::names::kGkUseLocalization).value));
    EXPECT_FALSE(values.contains(config::names::kGkUsePairingFilter));
    EXPECT_FALSE(values.contains(config::names::kGkUseSubgraphReduction));
    validator.SetOption(config::names::kGkUseLocalization, true);
    validator.SetOption(config::names::kGkUsePairingFilter);
    EXPECT_FALSE(boost::any_cast<bool>(
            validator.GetOptValues().at(config::names::kGkUsePairingFilter).value));
    validator.SetOption(config::names::kGkUsePairingFilter, true);
    validator.SetOption(config::names::kGkUseSubgraphReduction);
    EXPECT_FALSE(boost::any_cast<bool>(
            validator.GetOptValues().at(config::names::kGkUseSubgraphReduction).value));
}

TEST(GkValidatorTest, GkValidatorLoadsStringIdsAndAttributesFromCsvPath) {
    std::filesystem::path const path = WriteTempGraph(
            "subject_id,subject_type,predicate,object_kind,object_id_or_value,object_type\n"
            "a,X,name,value,Alice,-\n"
            "b,X,name,value,Bob,-\n"
            "target,Y,name,value,Shared,-\n"
            "a,X,p,entity,target,Y\n"
            "b,X,p,entity,target,Y\n",
            "desbordante_gk_validator_graph.csv");

    Graph const parsed_graph = gk::parser::ReadGraph(path);
    EXPECT_TRUE(std::any_of(parsed_graph.begin(), parsed_graph.end(), [](Triple const& triple) {
        return triple.subject.id_or_val == "a" && triple.predicate == "name" &&
               triple.object == Value("Alice");
    }));

    algos::GkValidator validator;
    validator.SetOption(config::names::kGkGraphPath, boost::any{path});
    validator.SetOption(config::names::kGkKeyData, boost::any{OneEdgeWildcardKey()});
    ASSERT_NO_THROW(validator.LoadData());

    auto const options = validator.GetOptValues();
    EXPECT_EQ(boost::any_cast<std::filesystem::path>(options.at(config::names::kGkGraphPath).value),
              path);

    SetBaselineExecutionOptions(validator);
    validator.Execute();

    EXPECT_FALSE(validator.Holds());
    EXPECT_EQ(validator.GetViolations(), (std::vector<gk::EntityPair>{{"a", "b"}}));
    std::filesystem::remove(path);
}

TEST(GkValidatorTest, GkValidatorRejectsTwoGraphSources) {
    algos::GkValidator validator;
    validator.SetOption(config::names::kGkGraphData, boost::any{SharedTargetGraph()});
    validator.SetOption(config::names::kGkGraphPath,
                        boost::any{std::filesystem::path{"does-not-matter.csv"}});
    validator.SetOption(config::names::kGkKeyData, boost::any{OneEdgeEntityKey()});

    EXPECT_THROW(validator.LoadData(), config::ConfigurationError);
}

TEST(GkValidatorTest, GkValidatorRejectsMalformedGkCsv) {
    std::vector<std::string> const malformed_inputs = {
            "wrong_header\n",
            "subject_id,subject_type,predicate,object_kind,object_id_or_value,object_type\n"
            "a,X,p,entity,target\n",
            "subject_id,subject_type,predicate,object_kind,object_id_or_value,object_type\n"
            "a,X,p,unknown,target,Y\n",
            "subject_id,subject_type,predicate,object_kind,object_id_or_value,object_type\n"
            "a,X,p,value,Alice,Y\n",
            "subject_id,subject_type,predicate,object_kind,object_id_or_value,object_type\n"
            "a,X,p,entity,target,Y\n"
            "target,Z,q,value,value,-\n",
            "subject_id,subject_type,predicate,object_kind,object_id_or_value,object_type\n"
            "a,X,p,value,extra,-,field\n",
            "subject_id,subject_type,predicate,object_kind,object_id_or_value,object_type\n"
            "a,X,p,value,\"unterminated\n",
            "subject_id,subject_type,predicate,object_kind,object_id_or_value,object_type\n"
            "a,X,p,value,\"closed\"suffix,-\n",
            "subject_id,subject_type,predicate,object_kind,object_id_or_value,object_type\n"
            "a,X,p,value,bare\"quote,-\n",
            "subject_id,subject_type,predicate,object_kind,object_id_or_value,object_type\n"
            "a,X,p,value,,-\n",
            "subject_id\tsubject_type\tpredicate\tobject_kind\tobject_id_or_value\tobject_type\n",
            "",
    };

    for (std::string const& input : malformed_inputs) {
        SCOPED_TRACE(input);
        std::istringstream stream(input);
        EXPECT_THROW(gk::parser::ReadGraph(stream), std::runtime_error);
    }
}

TEST(GkValidatorTest, GkValidatorCsvPreservesQuotedFieldsAndLineEndings) {
    std::vector<std::pair<std::string, std::string>> const values = {
            {"\"Alice, \"\"A\"\"\"", "Alice, \"A\""},
            {"\"first\n\nsecond\"", "first\n\nsecond"},
            {"\"first\r\nsecond\"", "first\r\nsecond"},
            {"\" a\t\\n \"", " a\t\\n "},
            {"C:\\tmp", "C:\\tmp"},
            {"Привет", "Привет"},
    };
    for (auto const& [encoded, expected] : values) {
        SCOPED_TRACE(encoded);
        for (std::string const ending : {"\n", "\r\n"}) {
            std::istringstream stream(ending +
                                      "\"subject_id\",subject_type,predicate,object_kind,object_id_"
                                      "or_value,object_type" +
                                      ending + "\"a,one\",X,\"name\"\"quoted\",value," + encoded +
                                      ",-");
            Graph const graph = gk::parser::ReadGraph(stream);
            ASSERT_EQ(graph.size(), 1U);
            EXPECT_EQ(graph[0].subject, Entity("a,one", "X"));
            EXPECT_EQ(graph[0].predicate, "name\"quoted");
            EXPECT_EQ(graph[0].object, Value(expected));
        }
    }
}

TEST(GkValidatorTest, GkValidatorCsvAcceptsHeaderOnlyAndEmptyRecords) {
    std::istringstream stream(
            "\r\nsubject_id,subject_type,predicate,object_kind,object_id_or_value,object_type\r\n"
            "\n\r\n");
    EXPECT_TRUE(gk::parser::ReadGraph(stream).empty());
}

TEST(GkValidatorTest, GkValidatorAcceptsValidDescriptorsAndEmptyGraph) {
    Variable const x = EntityVariable("x");
    Variable const wildcard = Wildcard("wildcard");
    Variable const value = ValueVariable("value");
    Variable const constant = Constant("fixed");
    GraphKeyDescriptor const key =
            MakeKey({{{x, "p", wildcard}, {x, "q", value}, {x, "r", constant}}},
                    {{x, "X"}, {wildcard, "Y"}}, x);
    auto validator = CreateValidator({}, key);
    SetBaselineExecutionOptions(*validator);
    EXPECT_NO_THROW(validator->Execute());
    EXPECT_TRUE(validator->Holds());
    EXPECT_TRUE(validator->GetViolations().empty());
}

TEST(GkValidatorTest, GkValidatorReportsEveryUnorderedRootPair) {
    auto validator = CreateValidator(ThreeRootViolationsGraph(), OneEdgeWildcardKey());
    SetBaselineExecutionOptions(*validator);
    validator->Execute();

    EXPECT_FALSE(validator->Holds());
    EXPECT_EQ(validator->GetViolations(),
              (std::vector<gk::EntityPair>{{"a", "b"}, {"a", "c"}, {"b", "c"}}));
}

TEST(GkValidatorTest, GkValidatorClearsResultBeforeRepeatedExecution) {
    auto validator = CreateValidator(SharedTargetGraph(), OneEdgeWildcardKey());
    SetBaselineExecutionOptions(*validator);
    validator->Execute();
    ASSERT_EQ(validator->GetViolations().size(), 1U);

    SetBaselineExecutionOptions(*validator);
    validator->Execute();
    EXPECT_FALSE(validator->Holds());
    EXPECT_EQ(validator->GetViolations(), (std::vector<gk::EntityPair>{{"a", "b"}}));
}

TEST(GkValidatorTest, GkValidatorGraphBuilderAndViewsPreserveStringFacts) {
    gk::GraphBuilder builder;
    auto const source = SharedTargetGraph();
    for (auto const& triple : source) builder.AddTriple(triple);
    builder.AddTriple(source.front());
    EXPECT_THROW(builder.AddTriple({Entity("a", "Other"), "p", Value("v")}), std::invalid_argument);
    EXPECT_THROW(builder.AddTriple({Entity("bad", "-"), "p", Value("v")}), std::invalid_argument);
    auto const graph = std::move(builder).Build();
    EXPECT_EQ(graph.size(), 3U);
    auto const view = gk::GraphView(graph).WithIndex();
    EXPECT_TRUE(view.HasEdge(source[0].subject, "p", source[0].object));
    EXPECT_FALSE(view.HasEdge(source[0].object, "p", source[0].subject));
    auto edges = gk::GraphView(graph).WithIndex().Outgoing(source[0].subject, "p");
    EXPECT_EQ(std::ranges::distance(edges), 2);
    EXPECT_EQ(std::ranges::distance(view.Incoming(source[0].object, "p")), 3);
    EXPECT_TRUE(std::ranges::empty(view.Outgoing(source[0].subject, "absent")));
    auto const copy = view;
    EXPECT_EQ(&*copy.Outgoing(source[0].subject, "p").begin(), &graph.front());
    auto const unindexed = gk::GraphView(graph);
    EXPECT_EQ(std::ranges::distance(unindexed.Incoming(source[0].object, "p")), 3);
    EXPECT_EQ(&*unindexed.WithIndex().Outgoing(source[0].subject, "p").begin(), &graph.front());
}

TEST(GkValidatorTest, TraversalPrefersReadyConstraintsThenConstantExpansions) {
    auto const x = EntityVariable("x"), w = Wildcard("w"), z = ValueVariable("z");
    auto const c = Constant("v");
    auto const descriptor =
            MakeKey({{x, "p", w}, {w, "q", z}, {x, "c", c}, {x, "loop", x}, {w, "loop", w}},
                    {{x, "X"}, {w, "Y"}}, x);
    EXPECT_EQ(gk::BuildGraphKey(descriptor).traversal_order, (gk::TraversalOrder{3, 2, 0, 4, 1}));
}

TEST(GkValidatorTest, IndexedNeighborhoodsKeepBorrowedFactsAfterMovingTheirOwner) {
    auto const graph = SharedTargetGraph();
    std::array<Node const*, 1> const roots{&graph.front().subject};
    gk::Neighborhoods original(graph, roots, 1);
    gk::Neighborhoods moved(std::move(original));
    EXPECT_TRUE(moved[0].HasEdge(graph.front().subject, "p", graph.front().object));
    // The other root is at distance two and is outside this radius-one graph.
    EXPECT_EQ(std::ranges::distance(moved[0].Incoming(graph.front().object, "p")), 1);
}

TEST(GkValidatorTest, GkValidatorLogsPhaseTimingsOnlyWhenTraceIsEnabled) {
    auto const logger = util::logging::Initialize();

    struct RestoreLogger {
        std::shared_ptr<spdlog::logger> logger;
        std::vector<spdlog::sink_ptr> sinks;
        spdlog::level::level_enum level;

        ~RestoreLogger() {
            logger->sinks() = std::move(sinks);
            logger->set_level(level);
        }
    } restore{logger, logger->sinks(), logger->level()};

    std::ostringstream output;
    logger->sinks() = {std::make_shared<spdlog::sinks::ostream_sink_mt>(output)};
    logger->set_level(spdlog::level::trace);
    auto validator = CreateValidator(SharedTargetGraph(), OneEdgeWildcardKey());
    ConfigureExecution(*validator, true, true, true);
    validator->Execute();
#if SPDLOG_ACTIVE_LEVEL <= SPDLOG_LEVEL_TRACE
    for (auto phase :
         {"load", "localization", "pairing", "reduction", "exact_search", "validation"})
        EXPECT_NE(output.str().find(std::string("phase '") + phase + "':"), std::string::npos);
#else
    EXPECT_EQ(output.str().find("phase '"), std::string::npos);
#endif
    output.str("");
    output.clear();
    logger->set_level(spdlog::level::off);
    ConfigureExecution(*validator, true, true, true);
    validator->Execute();
    EXPECT_TRUE(output.str().empty());
}

TEST(GkValidatorTest, GkValidatorRequiresSuccessfulExecutionBeforeReadingResults) {
    algos::GkValidator unloaded;
    EXPECT_THROW(unloaded.GetResult(), std::logic_error);
    auto validator = CreateValidator(ThreeRootViolationsGraph(), OneEdgeWildcardKey());
    EXPECT_THROW(validator->Holds(), std::logic_error);
    SetBaselineExecutionOptions(*validator);
    validator->Execute();
    EXPECT_FALSE(validator->Holds());
    EXPECT_EQ(validator->GetViolations().size(), 3U);
}

TEST(GkValidatorTest, GkValidatorSwitchesOptimizationsAndPreservesResults) {
    auto graph = SharedTargetGraph();
    graph.push_back({Entity("c", "X"), "other", Value("unrelated")});
    auto validator = CreateValidator(graph, OneEdgeWildcardKey());
    for (auto const [localization, pairing, reduction] : kExecutionModes) {
        ConfigureExecution(*validator, localization, pairing, reduction);
        validator->Execute();
        EXPECT_EQ(validator->GetViolations(), (std::vector<gk::EntityPair>{{"a", "b"}}));
    }
}

TEST(GkValidatorTest, GkValidatorUsesConfigDependenciesAndClearsInactiveStages) {
    using namespace config::names;
    auto validator = CreateValidator(SharedTargetGraph(), OneEdgeWildcardKey());
    EXPECT_EQ(validator->GetNeededOptions(),
              (std::unordered_set<std::string_view>{kGkUseLocalization}));
    EXPECT_THROW(validator->SetOption(kGkUsePairingFilter, true), config::ConfigurationError);
    validator->SetOption(kGkUseLocalization, true);
    EXPECT_EQ(validator->GetNeededOptions(),
              (std::unordered_set<std::string_view>{kGkUsePairingFilter}));
    validator->SetOption(kGkUsePairingFilter, true);
    EXPECT_EQ(validator->GetNeededOptions(),
              (std::unordered_set<std::string_view>{kGkUseSubgraphReduction}));
    validator->SetOption(kGkUseSubgraphReduction, true);
    validator->SetOption(kGkUseLocalization, false);
    EXPECT_TRUE(validator->GetNeededOptions().empty());
    EXPECT_FALSE(validator->OptionIsSet(kGkUsePairingFilter));
    EXPECT_FALSE(validator->OptionIsSet(kGkUseSubgraphReduction));
    EXPECT_THROW(validator->SetOption(kGkUseSubgraphReduction, true), config::ConfigurationError);
    validator->Execute();
    EXPECT_EQ(validator->GetViolations(), (std::vector<gk::EntityPair>{{"a", "b"}}));
    ConfigureExecution(*validator, true, true, true);
    validator->Execute();
    SetBaselineExecutionOptions(*validator);
    validator->Execute();
}

TEST(GkValidatorTest, GkValidatorLocalizesRootNeighborhoodsAndKeepsIndependentStages) {
    auto graph = SharedTargetGraph();
    graph.push_back({Entity("c", "X"), "p", Entity("shared", "Y")});
    graph.push_back({Entity("shared", "Y"), "note", Value("outside")});
    auto validator = CreateValidator(graph, OneEdgeWildcardKey());
    for (auto const [localization, pairing, reduction] : kExecutionModes) {
        ConfigureExecution(*validator, localization, pairing, reduction);
        validator->Execute();
        EXPECT_EQ(validator->GetViolations().size(), 3U);
    }
}

TEST(GkValidatorTest, GkValidatorRejectsExecutionAfterFailedReloadAndCanRecover) {
    std::string const csv =
            "subject_id,subject_type,predicate,object_kind,object_id_or_value,object_type\n"
            "a,X,p,entity,target,Y\nb,X,p,entity,target,Y\n";
    std::string const name = "gk_failed_reload_options.csv";
    auto const path = WriteTempGraph(csv, name);
    algos::GkValidator validator;
    validator.SetOption(config::names::kGkGraphPath, path);
    validator.SetOption(config::names::kGkKeyData, OneEdgeEntityKey());
    validator.LoadData();
    SetBaselineExecutionOptions(validator);
    validator.Execute();
    ASSERT_EQ(validator.GetViolations().size(), 1U);
    WriteTempGraph("invalid CSV\n", name);
    SetBaselineExecutionOptions(validator);
    EXPECT_THROW(validator.LoadData(), std::runtime_error);
    EXPECT_THROW(validator.GetViolations(), std::logic_error);
    EXPECT_THROW(validator.Execute(), std::logic_error);
    EXPECT_THROW(validator.Holds(), std::logic_error);
    WriteTempGraph(csv, name);
    SetBaselineExecutionOptions(validator);
    validator.LoadData();
    SetBaselineExecutionOptions(validator);
    validator.Execute();
    EXPECT_EQ(validator.GetViolations(), (std::vector<gk::EntityPair>{{"a", "b"}}));
    std::filesystem::remove(path);
}

TEST(GkValidatorTest, GkValidatorNeighborhoodsUseUndirectedDistancesAndInducedTriples) {
    auto const a = Entity("a", "X"), c = Entity("c", "X"), d = Entity("d", "X");
    Graph const graph{{a, "p", c}, {c, "p", d},    {d, "p", a},
                      {a, "p", c}, {a, "loop", a}, {c, "extra", Entity("outside", "X")}};
    auto const x = EntityVariable("x"), y = EntityVariable("y"), z = EntityVariable("z");
    auto const key =
            MakeKey({{x, "p", y}, {y, "p", z}, {z, "p", x}}, {{x, "X"}, {y, "X"}, {z, "X"}}, x);
    EXPECT_EQ(gk::GetPatternRadius(gk::BuildGraphKey(key)), 1U);
    std::array<Node const*, 1> const roots{&a};
    gk::Neighborhoods const zero(graph, roots, 0), one(graph, roots, 1);
    EXPECT_EQ(zero[0].Base().size(), 1U);
    ASSERT_EQ(one[0].Base().size(), 5U);
    EXPECT_EQ(std::count_if(one[0].begin(), one[0].end(),
                            [&](auto const& triple) {
                                return triple.subject == c && triple.object == d;
                            }),
              1);
    EXPECT_EQ(std::count_if(one[0].begin(), one[0].end(),
                            [&](auto const& triple) {
                                return triple.subject == a && triple.object == c;
                            }),
              2);
}

TEST(GkValidatorTest, GkValidatorTraversalChecksReadyConstraintsBeforeExpansion) {
    auto const x = EntityVariable("x"), y = Wildcard("y"), z = ValueVariable("z");
    auto const graph_key = gk::BuildGraphKey(
            MakeKey({{x, "p", y}, {y, "name", z}, {y, "back", x}, {x, "loop", x}, {y, "loop", y}},
                    {{x, "X"}, {y, "Y"}}, x));
    std::unordered_set<Variable> reached{x};
    std::unordered_set<std::size_t> used;
    for (auto index : graph_key.traversal_order) {
        auto const& next = graph_key.descriptor.Q[index];
        if (!reached.contains(next.subject) || !reached.contains(next.object)) {
            for (std::size_t other = 0; other < graph_key.descriptor.Q.size(); ++other) {
                auto const& triple = graph_key.descriptor.Q[other];
                EXPECT_FALSE(!used.contains(other) && reached.contains(triple.subject) &&
                             reached.contains(triple.object));
            }
        }
        used.insert(index);
        reached.insert(next.subject);
        reached.insert(next.object);
    }
}

TEST(GkValidatorTest, GkValidatorPairingIsOnlyANecessaryCondition) {
    auto const x = EntityVariable("x");
    auto const y = EntityVariable("y");
    auto const z = EntityVariable("z");
    auto const key = MakeKey({{x, "p", y}, {x, "q", z}}, {{x, "X"}, {y, "Y"}, {z, "Y"}}, x);
    auto graph = SharedTargetGraph();
    graph.push_back({Entity("a", "X"), "q", Entity("shared", "Y")});
    graph.push_back({Entity("b", "X"), "q", Entity("shared", "Y")});
    auto const first = Entity("a", "X");
    auto const second = Entity("b", "X");
    auto const relation = gk::ComputePairing(gk::BuildGraphKey(key), graph, graph);
    EXPECT_TRUE(relation.Contains(key.root_x, first, second));
    // P^Q admits y and z sharing an image; exact search must reject non-injective embeddings.
    EXPECT_FALSE(Evaluate(key, Identity({"a", "b", "shared"}), graph, graph, first, second));
}

TEST(GkValidatorTest, GkValidatorReductionKeepsInducedEdgesAndDuplicateFacts) {
    auto graph = SharedTargetGraph();
    auto const first = Entity("a", "X");
    auto const second = Entity("b", "X");
    graph.push_back({first, "extra", second});
    graph.push_back({first, "noise", Entity("junk", "Z")});
    graph.push_back({Entity("shared", "Y"), "note", Value("ignored")});
    graph.push_back(graph.front());
    auto const key = gk::BuildGraphKey(OneEdgeEntityKey());
    auto const relation = gk::ComputePairing(key, graph, graph);
    ASSERT_TRUE(relation.Contains(key.descriptor.root_x, first, second));
    auto const first_graph = gk::ReduceSubgraph(graph, relation, gk::PairingProjection::kFirst);
    auto const second_graph = gk::ReduceSubgraph(graph, relation, gk::PairingProjection::kSecond);
    EXPECT_EQ(first_graph.size(), 4U);
    EXPECT_EQ(second_graph.size(), 4U);
    for (auto const* part : {&first_graph, &second_graph}) {
        EXPECT_EQ(std::count_if(part->begin(), part->end(),
                                [](auto const& t) { return t.predicate == "extra"; }),
                  1);
        EXPECT_EQ(std::count_if(part->begin(), part->end(),
                                [](auto const& t) { return t.predicate == "p"; }),
                  3);
    }
    EXPECT_TRUE(Evaluate(OneEdgeEntityKey(), Identity({"a", "b", "shared", "junk"}), graph, graph,
                         first, second));
}

TEST(GkValidatorTest, GkValidatorPairingPropagatesMissingSupportToTheRoot) {
    auto const x = EntityVariable("x");
    auto const y = Wildcard("y");
    auto const v = ValueVariable("v");
    auto const key = MakeKey({{x, "p", y}, {y, "code", v}}, {{x, "X"}, {y, "Y"}}, x);
    Graph const first = {{Entity("a", "X"), "p", Entity("c", "Y")},
                         {Entity("c", "Y"), "code", Value("one")}};
    Graph const second = {{Entity("b", "X"), "p", Entity("d", "Y")},
                          {Entity("d", "Y"), "code", Value("two")}};
    gk::EvalGK evaluator(gk::BuildGraphKey(key));
    EXPECT_FALSE(gk::EvaluatePair(evaluator, gk::BuildGraphKey(key),
                                  {first, second, Entity("a", "X"), Entity("b", "X")},
                                  Identity({"a", "b", "c", "d"}), true, true));
}

TEST(GkValidatorTest, GkValidatorRejectsMalformedGraphDescriptors) {
    GraphKeyDescriptor const key = OneEdgeEntityKey();

    ExpectInvalidDescriptor({{Value("subject"), "p", Entity("object", "Y")}}, key, "value subject");
    ExpectInvalidDescriptor({{Entity("subject", "X"), "", Entity("object", "Y")}}, key,
                            "empty predicate");
    // Deliberately exercise rejection of a value outside the named enumerators.
    // NOLINTNEXTLINE(clang-analyzer-optin.core.EnumCastOutOfRange)
    Node const unknown{static_cast<NodeKind>(99), "subject", "X"};
    ExpectInvalidDescriptor({{unknown, "p", Entity("object", "Y")}}, key, "unknown node kind");
    ExpectInvalidDescriptor({{Entity("", "X"), "p", Entity("object", "Y")}}, key,
                            "empty entity identifier");
    ExpectInvalidDescriptor({{Entity("subject", ""), "p", Entity("object", "Y")}}, key,
                            "empty entity type");
    ExpectInvalidDescriptor({{Entity("subject", "-"), "p", Entity("object", "Y")}}, key,
                            "reserved entity type");
    ExpectInvalidDescriptor({{Entity("subject", "X"), "p", Value("")}}, key, "empty data value");
    ExpectInvalidDescriptor({{Entity("subject", "X"), "p", Node{NodeKind::kValue, "value", "Y"}}},
                            key, "typed data value");
    ExpectInvalidDescriptor({{Entity("same", "X"), "p", Entity("object", "Y")},
                             {Entity("same", "Z"), "q", Value("value")}},
                            key, "inconsistent entity types");
}

TEST(GkValidatorTest, GkValidatorRejectsMalformedKeyDescriptors) {
    Variable const x = EntityVariable("x");
    Variable const y = EntityVariable("y");
    GraphKeyDescriptor const base = OneEdgeEntityKey();
    Graph const graph = SharedTargetGraph();

    {
        GraphKeyDescriptor key = base;
        key.Q.clear();
        ExpectInvalidDescriptor(graph, std::move(key), "empty pattern");
    }
    {
        GraphKeyDescriptor key = base;
        key.Q[0].predicate.clear();
        ExpectInvalidDescriptor(graph, std::move(key), "empty predicate");
    }
    {
        GraphKeyDescriptor key = base;
        key.Q[0].object.name.clear();
        ExpectInvalidDescriptor(graph, std::move(key), "empty variable name");
    }
    {
        GraphKeyDescriptor key = base;
        // NOLINTNEXTLINE(clang-analyzer-optin.core.EnumCastOutOfRange)
        key.Q[0].object.kind = static_cast<VarKind>(99);
        ExpectInvalidDescriptor(graph, std::move(key), "unknown variable kind");
    }
    {
        GraphKeyDescriptor key = base;
        key.Q[0].object = ValueVariable("x");
        key.T_Q.erase(y);
        EXPECT_NO_THROW(CreateValidator(graph, std::move(key)));
    }
    {
        GraphKeyDescriptor key = base;
        key.Q[0].subject = ValueVariable("subject");
        ExpectInvalidDescriptor(graph, std::move(key), "value subject");
    }
    {
        GraphKeyDescriptor key = base;
        key.Q[0].subject = Constant("subject");
        ExpectInvalidDescriptor(graph, std::move(key), "constant subject");
    }
    {
        GraphKeyDescriptor key = base;
        key.T_Q.erase(x);
        ExpectInvalidDescriptor(graph, std::move(key), "missing root type");
    }
    {
        GraphKeyDescriptor key = base;
        key.root_x = EntityVariable("");
        ExpectInvalidDescriptor(graph, std::move(key), "empty root name");
    }
    {
        GraphKeyDescriptor key = base;
        key.root_x = EntityVariable("outside");
        ExpectInvalidDescriptor(graph, std::move(key), "root outside pattern");
    }
    {
        GraphKeyDescriptor key = base;
        key.T_Q.erase(y);
        ExpectInvalidDescriptor(graph, std::move(key), "missing non-root type");
    }
    {
        GraphKeyDescriptor key = base;
        key.T_Q[y].clear();
        ExpectInvalidDescriptor(graph, std::move(key), "empty type");
    }
    {
        GraphKeyDescriptor key = base;
        key.T_Q[y] = "-";
        ExpectInvalidDescriptor(graph, std::move(key), "reserved type");
    }
    {
        GraphKeyDescriptor key = base;
        key.root_x = Wildcard("x");
        ExpectInvalidDescriptor(graph, std::move(key), "non-entity root");
    }
    {
        GraphKeyDescriptor key = base;
        Variable const z = EntityVariable("z");
        key.Q.push_back({z, "q", EntityVariable("w")});
        key.T_Q.emplace(z, "Z");
        key.T_Q.emplace(EntityVariable("w"), "W");
        ExpectInvalidDescriptor(graph, std::move(key), "disconnected pattern");
    }
    {
        GraphKeyDescriptor key = base;
        key.T_Q.emplace(EntityVariable("outside"), "Z");
        ExpectInvalidDescriptor(graph, std::move(key), "type outside pattern");
    }
    {
        GraphKeyDescriptor key = base;
        key.T_Q.emplace(ValueVariable("value"), "D");
        ExpectInvalidDescriptor(graph, std::move(key), "type for data variable");
    }
    {
        GraphKeyDescriptor key = base;
        key.Q.push_back(key.Q.front());
        ExpectInvalidDescriptor(graph, std::move(key), "duplicate triple");
    }
}
