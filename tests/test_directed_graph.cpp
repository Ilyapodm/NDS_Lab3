#include "graph/directed_graph.hpp"

#include <gtest/gtest.h>

#include <memory>
#include <set>
#include <stdexcept>
#include <string>
#include <tuple>
#include <type_traits>
#include <utility>
#include <vector>

namespace {

struct AliasID {
    int group;
    std::string spelling;
};

struct FragileID {
    int value;
    const int* fail_copy_of;

    FragileID(int value, const int& fail_copy_of) : value(value), fail_copy_of(&fail_copy_of) {}

    FragileID(const FragileID& other) : value(other.value), fail_copy_of(other.fail_copy_of) {
        if (value == *fail_copy_of) {
            throw std::runtime_error("id copy failed");
        }
    }

    FragileID(FragileID&& other) : value(other.value), fail_copy_of(other.fail_copy_of) {}
    FragileID& operator=(const FragileID&) = delete;
    FragileID& operator=(FragileID&&) = delete;

    bool operator<(const FragileID& other) const noexcept {
        return value < other.value;
    }
};

struct FragileWeight {
    int value;

    explicit FragileWeight(int value) : value(value) {
        if (value == -1) {
            throw std::runtime_error("weight construction failed");
        }
    }
};

struct CopyFragileWeight {
    int value;
    const bool* fail_copy;

    CopyFragileWeight(int value, const bool& fail_copy)
        : value(value), fail_copy(&fail_copy) {}

    CopyFragileWeight(const CopyFragileWeight& other)
        : value(other.value), fail_copy(other.fail_copy) {
        if (*fail_copy) {
            throw std::runtime_error("weight copy failed");
        }
    }

    CopyFragileWeight(CopyFragileWeight&&) = delete;
};

struct ImmovableValue {
    int value;

    explicit ImmovableValue(int value) : value(value) {}
    ImmovableValue(const ImmovableValue&) = delete;
    ImmovableValue(ImmovableValue&&) = delete;
};

template <typename ID, typename Value, typename Weight>
concept GraphAvailable = requires { typename DirectedGraph<ID, Value, Weight>; };

static_assert(GraphAvailable<int, ImmovableValue, int>);
static_assert(GraphAvailable<int, int, std::unique_ptr<int>>);
static_assert(GraphAvailable<FragileID, int, int>);
static_assert(!GraphAvailable<std::unique_ptr<int>, int, int>);
static_assert(!GraphAvailable<int, const int, int>);
static_assert(!GraphAvailable<int, int, ImmovableValue>);
static_assert(!GraphAvailable<FragileID, int, std::unique_ptr<int>>);

}  // namespace

TEST(DirectedGraph, EmptyAndMissingVertices) {
    DirectedGraph<int, std::string, int> graph;
    EXPECT_TRUE(graph.empty());
    EXPECT_EQ(graph.vertex_count(), 0u);
    EXPECT_EQ(graph.arc_count(), 0u);
    EXPECT_FALSE(graph.contains_vertex(1));
    EXPECT_FALSE(graph.contains_arc(1, 2));
    EXPECT_FALSE(graph.get_vertex_value(1));
    EXPECT_FALSE(std::as_const(graph).get_vertex_value(1));
    EXPECT_FALSE(graph.get_arc_weight(1, 2));
    EXPECT_FALSE(graph.out_degree(1));
    EXPECT_FALSE(graph.in_degree(1));
    EXPECT_FALSE(graph.add_arc(1, 2, 3));
    EXPECT_FALSE(graph.remove_arc(1, 2));
    EXPECT_FALSE(graph.remove_vertex(1));
    EXPECT_FALSE(graph.set_arc_weight(1, 2, 3));
    EXPECT_FALSE(graph.for_each_outgoing_arc(1, [](int, int) { ADD_FAILURE(); }));
    graph.for_each_vertex([](int, const std::string&) { ADD_FAILURE(); });
    graph.for_each_arc([](int, int, int) { ADD_FAILURE(); });
}

TEST(DirectedGraph, VertexValuesAndDuplicateInsertion) {
    DirectedGraph<std::string, std::string, int> graph;
    ASSERT_TRUE(graph.add_vertex("a", "first"));
    ASSERT_TRUE(graph.add_vertex("b", "first"));
    std::string id = "a";
    std::string value = "replacement";
    EXPECT_FALSE(graph.add_vertex(std::move(id), std::move(value)));
    EXPECT_EQ(id, "a");
    EXPECT_EQ(value, "replacement");
    EXPECT_EQ(graph.vertex_count(), 2u);
    EXPECT_EQ(graph.out_degree("a"), 0u);
    EXPECT_EQ(graph.in_degree("a"), 0u);
    EXPECT_TRUE(graph.for_each_outgoing_arc("a", [](const std::string&, int) { ADD_FAILURE(); }));

    auto found = graph.get_vertex_value("a");
    ASSERT_TRUE(found);
    found->get() = "changed";
    EXPECT_EQ(std::as_const(graph).get_vertex_value("a")->get(), "changed");
    EXPECT_EQ(graph.get_vertex_value("b")->get(), "first");
}

TEST(DirectedGraph, DirectedArcsDegreesAndWeightChanges) {
    DirectedGraph<int, int, int> graph;
    graph.add_vertex(1, 10);
    graph.add_vertex(2, 20);
    graph.add_vertex(3, 30);
    EXPECT_FALSE(graph.add_arc(1, 99, 1));
    EXPECT_FALSE(graph.add_arc(99, 1, 1));
    ASSERT_TRUE(graph.add_arc(1, 2, 0));
    EXPECT_FALSE(graph.add_arc(1, 2, 9));
    EXPECT_FALSE(graph.contains_arc(2, 1));
    EXPECT_EQ(graph.get_arc_weight(1, 2)->get(), 0);
    ASSERT_TRUE(graph.add_arc(2, 1, -5));
    ASSERT_TRUE(graph.add_arc(1, 1, 7));
    EXPECT_EQ(graph.arc_count(), 3u);
    EXPECT_EQ(graph.out_degree(1), 2u);
    EXPECT_EQ(graph.in_degree(1), 2u);
    EXPECT_EQ(graph.out_degree(2), 1u);
    EXPECT_EQ(graph.in_degree(2), 1u);
    EXPECT_EQ(graph.in_degree(3), 0u);

    EXPECT_TRUE(graph.set_arc_weight(1, 2, 42));
    EXPECT_EQ(graph.get_arc_weight(1, 2)->get(), 42);
    EXPECT_EQ(graph.get_arc_weight(2, 1)->get(), -5);
    EXPECT_FALSE(graph.set_arc_weight(1, 3, 1));
    EXPECT_EQ(graph.arc_count(), 3u);
}

TEST(DirectedGraph, SwapAndPopKeepsBothIndexesConsistent) {
    DirectedGraph<int, int, int> graph;
    for (int id : {1, 2, 3, 4, 5}) {
        graph.add_vertex(id, id);
    }
    graph.add_arc(1, 2, 12);
    graph.add_arc(1, 3, 13);
    graph.add_arc(1, 4, 14);
    graph.add_arc(5, 3, 53);
    graph.add_arc(3, 1, 31);
    graph.add_arc(1, 1, 11);
    ASSERT_TRUE(graph.remove_arc(1, 3));
    EXPECT_FALSE(graph.remove_arc(1, 3));
    EXPECT_FALSE(graph.contains_arc(1, 3));
    EXPECT_TRUE(graph.contains_arc(3, 1));
    EXPECT_EQ(graph.get_arc_weight(1, 4)->get(), 14);
    EXPECT_EQ(graph.get_arc_weight(1, 1)->get(), 11);
    EXPECT_EQ(graph.get_arc_weight(5, 3)->get(), 53);
    EXPECT_EQ(graph.in_degree(3), 1u);
    EXPECT_EQ(graph.out_degree(1), 3u);
    EXPECT_TRUE(graph.remove_arc(1, 1));
    EXPECT_EQ(graph.in_degree(1), 1u);
    EXPECT_EQ(graph.out_degree(1), 2u);
    EXPECT_EQ(graph.arc_count(), 4u);
    EXPECT_TRUE(graph.add_arc(1, 3, 130));
    EXPECT_EQ(graph.in_degree(3), 2u);
}

TEST(DirectedGraph, RemoveVertexCleansAllIncidentArcsAndAllowsIdReuse) {
    DirectedGraph<int, int, int> graph;
    for (int id : {20, 10, 30, 40, 50}) {
        graph.add_vertex(id, id);
    }
    graph.add_arc(10, 20, 1);
    graph.add_arc(20, 10, 2);
    graph.add_arc(20, 30, 3);
    graph.add_arc(40, 20, 4);
    graph.add_arc(20, 20, 5);
    graph.add_arc(10, 30, 6);
    graph.add_arc(40, 50, 7);

    ASSERT_TRUE(graph.remove_vertex(20));
    EXPECT_FALSE(graph.remove_vertex(20));
    EXPECT_FALSE(graph.contains_vertex(20));
    EXPECT_EQ(graph.vertex_count(), 4u);
    EXPECT_EQ(graph.arc_count(), 2u);
    EXPECT_EQ(graph.out_degree(10), 1u);
    EXPECT_EQ(graph.in_degree(10), 0u);
    EXPECT_EQ(graph.in_degree(30), 1u);
    EXPECT_EQ(graph.out_degree(40), 1u);
    EXPECT_EQ(graph.get_arc_weight(10, 30)->get(), 6);
    EXPECT_EQ(graph.get_arc_weight(40, 50)->get(), 7);

    ASSERT_TRUE(graph.add_vertex(20, 200));
    EXPECT_EQ(graph.in_degree(20), 0u);
    EXPECT_EQ(graph.out_degree(20), 0u);
    EXPECT_FALSE(graph.contains_arc(10, 20));
    EXPECT_FALSE(graph.contains_arc(20, 10));
    EXPECT_TRUE(graph.add_arc(10, 20, 8));
    EXPECT_TRUE(graph.remove_vertex(30));
    EXPECT_TRUE(graph.remove_vertex(50));
    EXPECT_TRUE(graph.remove_vertex(40));
    EXPECT_TRUE(graph.remove_vertex(10));
    EXPECT_TRUE(graph.remove_vertex(20));
    EXPECT_TRUE(graph.empty());
    EXPECT_EQ(graph.arc_count(), 0u);
}

TEST(DirectedGraph, RemoveVertexAcceptsAnIdBorrowedFromAnIncidentArc) {
    DirectedGraph<std::string, int, int> graph;
    const std::string target(100, 'b');
    ASSERT_TRUE(graph.add_vertex("a", 1));
    ASSERT_TRUE(graph.add_vertex(target, 2));
    ASSERT_TRUE(graph.add_arc("a", target, 5));

    const std::string* borrowed_id = nullptr;
    graph.for_each_outgoing_arc("a", [&](const std::string& to, int) {
        borrowed_id = &to;
    });
    ASSERT_NE(borrowed_id, nullptr);
    EXPECT_TRUE(graph.remove_vertex(*borrowed_id));
    EXPECT_FALSE(graph.contains_vertex(target));
    EXPECT_EQ(graph.out_degree("a"), 0u);
    EXPECT_EQ(graph.arc_count(), 0u);
}

TEST(DirectedGraph, TraversalVisitsVerticesAndArcsOnce) {
    DirectedGraph<int, std::string, int> graph;
    for (int id : {3, 1, 2}) {
        graph.add_vertex(id, std::to_string(id));
    }
    graph.add_arc(2, 1, 21);
    graph.add_arc(2, 3, 23);
    graph.add_arc(1, 1, 11);
    std::vector<int> vertices;
    graph.for_each_vertex([&](const int& id, const std::string& value) {
        vertices.push_back(id);
        EXPECT_EQ(value, std::to_string(id));
    });
    EXPECT_EQ(vertices, (std::vector<int>{1, 2, 3}));

    std::set<std::pair<int, int>> outgoing;
    EXPECT_TRUE(graph.for_each_outgoing_arc(2, [&](int to, int weight) { outgoing.emplace(to, weight); }));
    EXPECT_EQ(outgoing, (std::set<std::pair<int, int>>{{1, 21}, {3, 23}}));

    std::multiset<std::tuple<int, int, int>> arcs;
    graph.for_each_arc([&](int from, int to, int weight) { arcs.emplace(from, to, weight); });
    EXPECT_EQ(arcs, (std::multiset<std::tuple<int, int, int>>{{1, 1, 11}, {2, 1, 21}, {2, 3, 23}}));
    EXPECT_THROW(graph.for_each_arc([](int, int, int) { throw std::runtime_error("visitor failed"); }),
                 std::runtime_error);
    EXPECT_EQ(graph.arc_count(), 3u);
}

TEST(DirectedGraph, ComparatorDefinesIdEquivalenceAndCanonicalEndpoints) {
    using Graph = DirectedGraph<AliasID, int, int>;
    static_assert(!std::default_initializable<Graph>);
    Graph graph([](const AliasID& a, const AliasID& b) { return a.group < b.group; });
    const AliasID a{1, "A"};
    const AliasID b{2, "B"};
    const AliasID alias_a{1, "alias-A"};
    const AliasID alias_b{2, "alias-B"};
    ASSERT_TRUE(graph.add_vertex(a, 10));
    ASSERT_TRUE(graph.add_vertex(b, 20));
    EXPECT_FALSE(graph.add_vertex(alias_a, 30));
    ASSERT_TRUE(graph.add_arc(alias_a, alias_b, 7));
    EXPECT_FALSE(graph.add_arc(a, b, 8));
    EXPECT_TRUE(graph.contains_arc(a, alias_b));
    EXPECT_EQ(graph.get_vertex_value(alias_a)->get(), 10);
    EXPECT_EQ(graph.get_arc_weight(alias_a, alias_b)->get(), 7);
    graph.for_each_arc([](const AliasID& from, const AliasID& to, int weight) {
        EXPECT_EQ(from.spelling, "A");
        EXPECT_EQ(to.spelling, "B");
        EXPECT_EQ(weight, 7);
    });
    EXPECT_TRUE(graph.remove_vertex(alias_b));
    EXPECT_EQ(graph.out_degree(a), 0u);
    EXPECT_EQ(graph.arc_count(), 0u);
    EXPECT_FALSE(graph.contains_vertex(b));
}

TEST(DirectedGraph, CopyMoveClearAndReusePreserveCountsAndIndexes) {
    using Graph = DirectedGraph<int, int, int>;
    Graph graph([](int a, int b) { return a > b; });
    graph.add_vertex(1, 10);
    graph.add_vertex(2, 20);
    graph.add_arc(1, 2, 5);

    auto copy = graph;
    ASSERT_TRUE(copy.remove_vertex(2));
    EXPECT_EQ(copy.arc_count(), 0u);
    EXPECT_EQ(graph.arc_count(), 1u);
    EXPECT_EQ(graph.in_degree(2), 1u);
    copy = graph;
    EXPECT_EQ(copy.in_degree(2), 1u);
    EXPECT_EQ(copy.out_degree(1), 1u);

    Graph moved(std::move(copy));
    EXPECT_TRUE(copy.empty());
    EXPECT_EQ(copy.arc_count(), 0u);
    EXPECT_EQ(moved.arc_count(), 1u);
    EXPECT_TRUE(moved.contains_arc(1, 2));
    copy = std::move(moved);
    EXPECT_TRUE(moved.empty());
    EXPECT_EQ(moved.arc_count(), 0u);

    std::vector<int> keys;
    copy.for_each_vertex([&](int id, int) { keys.push_back(id); });
    EXPECT_EQ(keys, (std::vector<int>{2, 1}));
    EXPECT_TRUE(copy.remove_vertex(1));
    EXPECT_EQ(copy.in_degree(2), 0u);
    copy.clear();
    EXPECT_TRUE(copy.empty());
    EXPECT_EQ(copy.arc_count(), 0u);
    EXPECT_TRUE(copy.add_vertex(9, 90));
    EXPECT_TRUE(copy.add_arc(9, 9, 1));
    EXPECT_EQ(copy.in_degree(9), 1u);
    EXPECT_EQ(graph.arc_count(), 1u);
}

TEST(DirectedGraph, SupportsMoveOnlyValuesAndWeights) {
    using Graph = DirectedGraph<int, std::unique_ptr<int>, std::unique_ptr<int>>;
    static_assert(!std::is_copy_constructible_v<Graph>);
    static_assert(std::is_nothrow_move_constructible_v<Graph>);
    Graph graph;
    auto value = std::make_unique<int>(10);
    EXPECT_TRUE(graph.add_vertex(1, std::move(value)));
    EXPECT_FALSE(value);
    value = std::make_unique<int>(20);
    EXPECT_FALSE(graph.add_vertex(1, std::move(value)));
    EXPECT_TRUE(value);
    graph.add_vertex(2, std::move(value));
    graph.add_arc(1, 2, std::make_unique<int>(30));
    EXPECT_EQ(*graph.get_arc_weight(1, 2)->get(), 30);
    graph.set_arc_weight(1, 2, std::make_unique<int>(40));
    EXPECT_EQ(*graph.get_arc_weight(1, 2)->get(), 40);
    EXPECT_TRUE(graph.remove_vertex(2));
    EXPECT_EQ(graph.arc_count(), 0u);
    EXPECT_EQ(*graph.get_vertex_value(1)->get(), 10);
}

TEST(DirectedGraph, ConstructsVertexValueDirectlyInsideTree) {
    DirectedGraph<int, ImmovableValue, int> graph;
    ASSERT_TRUE(graph.add_vertex(1, 10));
    auto* first = &graph.get_vertex_value(1)->get();
    ASSERT_TRUE(graph.add_vertex(2, 20));
    ASSERT_TRUE(graph.add_vertex(3, 30));
    EXPECT_FALSE(graph.add_vertex(1, 100));
    EXPECT_EQ(first, &graph.get_vertex_value(1)->get());
    EXPECT_EQ(first->value, 10);
    EXPECT_TRUE(graph.add_arc(1, 2, 12));
    EXPECT_TRUE(graph.remove_vertex(2));
    EXPECT_EQ(graph.out_degree(1), 0u);

    auto moved = std::move(graph);
    EXPECT_TRUE(graph.empty());
    EXPECT_EQ(first, &moved.get_vertex_value(1)->get());
    EXPECT_EQ(first->value, 10);
}

TEST(DirectedGraph, FailedArcConstructionRollsBackIncomingIndex) {
    DirectedGraph<int, int, FragileWeight> graph;
    graph.add_vertex(1, 10);
    graph.add_vertex(2, 20);
    graph.add_vertex(3, 30);
    graph.add_arc(3, 2, 5);
    EXPECT_THROW(graph.add_arc(1, 2, -1), std::runtime_error);
    EXPECT_EQ(graph.arc_count(), 1u);
    EXPECT_EQ(graph.out_degree(1), 0u);
    EXPECT_EQ(graph.in_degree(2), 1u);
    EXPECT_FALSE(graph.contains_arc(1, 2));
    EXPECT_EQ(graph.get_arc_weight(3, 2)->get().value, 5);
    EXPECT_TRUE(graph.add_arc(1, 2, 12));
    EXPECT_EQ(graph.in_degree(2), 2u);
    EXPECT_TRUE(graph.remove_vertex(2));
    EXPECT_EQ(graph.arc_count(), 0u);
    EXPECT_EQ(graph.out_degree(3), 0u);
}

TEST(DirectedGraph, FailedOutgoingRemovalPreservesIncomingWithNoThrowSwappableIds) {
    bool fail_copy = false;
    DirectedGraph<int, int, CopyFragileWeight> graph;
    for (int id : {1, 2, 3, 4}) {
        graph.add_vertex(id, id);
    }
    const CopyFragileWeight weight(10, fail_copy);
    ASSERT_TRUE(graph.add_arc(1, 2, weight));
    ASSERT_TRUE(graph.add_arc(1, 3, weight));
    ASSERT_TRUE(graph.add_arc(4, 2, weight));

    fail_copy = true;
    EXPECT_THROW(graph.remove_arc(1, 2), std::runtime_error);
    EXPECT_TRUE(graph.contains_arc(1, 2));
    EXPECT_TRUE(graph.contains_arc(1, 3));
    EXPECT_TRUE(graph.contains_arc(4, 2));
    EXPECT_EQ(graph.out_degree(1), 2u);
    EXPECT_EQ(graph.in_degree(2), 2u);
    EXPECT_EQ(graph.arc_count(), 3u);

    fail_copy = false;
    EXPECT_TRUE(graph.remove_arc(1, 2));
    EXPECT_EQ(graph.out_degree(1), 1u);
    EXPECT_EQ(graph.in_degree(2), 1u);
    EXPECT_EQ(graph.arc_count(), 2u);
}

TEST(DirectedGraph, FailedArcRemovalPreservesBothIndexesWithThrowingIds) {
    int fail_copy_of = -1;
    const FragileID a{1, fail_copy_of};
    const FragileID b{2, fail_copy_of};
    const FragileID c{3, fail_copy_of};
    const FragileID d{4, fail_copy_of};
    DirectedGraph<FragileID, int, int> graph;
    for (const auto& id : {a, b, c, d}) {
        graph.add_vertex(id, id.value);
    }
    graph.add_arc(a, b, 12);
    graph.add_arc(a, d, 14);
    graph.add_arc(c, b, 32);

    // first fail while preparing the incoming list, then while rebuilding the outgoing list
    for (int failing_id : {3, 4}) {
        fail_copy_of = failing_id;
        EXPECT_THROW(graph.remove_arc(a, b), std::runtime_error);
        EXPECT_EQ(graph.arc_count(), 3u);
        EXPECT_EQ(graph.in_degree(b), 2u);
        EXPECT_EQ(graph.out_degree(a), 2u);
        EXPECT_TRUE(graph.contains_arc(a, b));
        EXPECT_TRUE(graph.contains_arc(a, d));
        EXPECT_TRUE(graph.contains_arc(c, b));
    }
    fail_copy_of = -1;
    EXPECT_TRUE(graph.remove_arc(a, b));
    EXPECT_EQ(graph.in_degree(b), 1u);
    EXPECT_EQ(graph.out_degree(a), 1u);
    EXPECT_EQ(graph.arc_count(), 2u);
    EXPECT_TRUE(graph.remove_vertex(b));
    EXPECT_EQ(graph.arc_count(), 1u);
    EXPECT_TRUE(graph.contains_arc(a, d));
}

TEST(DirectedGraph, FailedVertexRemovalLeavesAConsistentGraphAndCanBeRetried) {
    int fail_copy_of = -1;
    const FragileID a{1, fail_copy_of};
    const FragileID b{2, fail_copy_of};
    const FragileID c{3, fail_copy_of};
    const FragileID d{4, fail_copy_of};
    DirectedGraph<FragileID, int, int> graph;
    for (const auto& id : {a, b, c, d}) {
        graph.add_vertex(id, id.value);
    }
    graph.add_arc(a, b, 12);
    graph.add_arc(a, d, 14);
    graph.add_arc(b, c, 23);
    graph.add_arc(c, b, 32);

    fail_copy_of = 4;
    EXPECT_THROW(graph.remove_vertex(b), std::runtime_error);
    EXPECT_TRUE(graph.contains_vertex(b));
    EXPECT_EQ(graph.vertex_count(), 4u);
    EXPECT_EQ(graph.arc_count(), 2u);
    EXPECT_EQ(graph.in_degree(b), 1u);
    EXPECT_EQ(graph.out_degree(b), 0u);
    EXPECT_EQ(graph.in_degree(c), 0u);
    EXPECT_EQ(graph.out_degree(c), 0u);
    EXPECT_TRUE(graph.contains_arc(a, b));
    EXPECT_TRUE(graph.contains_arc(a, d));

    fail_copy_of = -1;
    EXPECT_TRUE(graph.remove_vertex(b));
    EXPECT_FALSE(graph.contains_vertex(b));
    EXPECT_EQ(graph.arc_count(), 1u);
    EXPECT_TRUE(graph.contains_arc(a, d));
}
