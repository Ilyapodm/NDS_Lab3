#include "graph/directed_graph.hpp"

#include <gtest/gtest.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <functional>
#include <limits>
#include <memory>
#include <random>
#include <stdexcept>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>

namespace {

struct Point {
    double x;
    double y;
};

struct CopyOnlyID {
    int key;
    std::string name;

    CopyOnlyID(int key, std::string name) : key(key), name(std::move(name)) {}
    CopyOnlyID(const CopyOnlyID&) = default;
    CopyOnlyID(CopyOnlyID&&) = delete;
    CopyOnlyID& operator=(const CopyOnlyID&) = delete;
    CopyOnlyID& operator=(CopyOnlyID&&) = delete;
};

struct CopyOnlyWeight {
    int value;

    explicit CopyOnlyWeight(int value) : value(value) {}
    explicit CopyOnlyWeight(const CopyOnlyWeight&) = default;
    CopyOnlyWeight(CopyOnlyWeight&&) = delete;
    CopyOnlyWeight& operator=(const CopyOnlyWeight&) = delete;
    CopyOnlyWeight& operator=(CopyOnlyWeight&&) = delete;

    friend void swap(CopyOnlyWeight& a, CopyOnlyWeight& b) noexcept {
        std::ranges::swap(a.value, b.value);
    }
};

struct WrongCombinedWeight {
    double operator()(int a, int b) const { return a + b; }
};

struct ThrowingWeightCompare {
    bool operator()(int a, int b) const { return a < b; }
};

struct WrongHeuristic {
    double operator()(int, int) const { return 0; }
};

template <typename Graph, typename Combine, typename Compare>
concept CanDijkstra = requires(const Graph& graph, const typename Graph::id_type& id,
                               const typename Graph::weight_type& zero, Combine&& combine, Compare compare) {
    graph.dijkstra(id, id, zero, std::forward<Combine>(combine), std::move(compare));
};

template <typename Graph, typename Heuristic>
concept CanAStar = requires(const Graph& graph, const typename Graph::id_type& id,
                            const typename Graph::weight_type& zero, Heuristic&& heuristic) {
    graph.a_star(id, id, zero, std::plus<>{}, std::forward<Heuristic>(heuristic));
};

using IntGraph = DirectedGraph<int, int, int>;
static_assert(CanDijkstra<IntGraph, std::plus<>, std::less<>>);
static_assert(!CanDijkstra<IntGraph, WrongCombinedWeight, std::less<>>);
static_assert(!CanDijkstra<IntGraph, std::plus<>, ThrowingWeightCompare>);
static_assert(!CanDijkstra<DirectedGraph<int, int, std::unique_ptr<int>>, std::plus<>, std::less<>>);
static_assert(!CanAStar<IntGraph, WrongHeuristic>);

int zero_heuristic(int, int) noexcept { return 0; }
static_assert(CanAStar<IntGraph, decltype(&zero_heuristic)>);

// dynamic arrays intentionally have no iterator interface
std::vector<int> path_ids(const DynamicArray<int>& path) {
    std::vector<int> ids;
    for (std::size_t i = 0; i < path.size(); ++i) {
        ids.push_back(path[i]);
    }
    return ids;
}

}  // namespace

TEST(ShortestPath, DijkstraRelaxesImprovedPathsAndSkipsStaleEntries) {
    IntGraph graph;
    for (int id : {1, 2, 3, 4}) {
        graph.add_vertex(id, id);
    }
    graph.add_arc(1, 2, 9);
    graph.add_arc(1, 3, 2);
    graph.add_arc(3, 2, 1);
    graph.add_arc(2, 4, 10);

    const auto result = graph.dijkstra(1, 4, 0, std::plus<>{});
    ASSERT_TRUE(result.route);
    EXPECT_EQ(result.route->cost, 13);
    EXPECT_EQ(path_ids(result.route->path), (std::vector<int>{1, 3, 2, 4}));
    EXPECT_EQ(result.statistics.expanded_vertices, 3u);
    EXPECT_EQ(result.statistics.examined_arcs, 4u);
    EXPECT_EQ(result.statistics.successful_relaxations, 4u);
    EXPECT_EQ(result.statistics.queue_pushes, 5u);
    EXPECT_EQ(result.statistics.queue_pops, 5u);
    EXPECT_EQ(result.statistics.stale_pops, 1u);
    EXPECT_EQ(graph.arc_count(), 4u);

    const auto same = graph.a_star(1, 4, 0, std::plus<>{}, zero_heuristic);
    ASSERT_TRUE(same.route);
    EXPECT_EQ(same.route->cost, result.route->cost);
    EXPECT_EQ(path_ids(same.route->path), path_ids(result.route->path));
    EXPECT_EQ(same.statistics.stale_pops, result.statistics.stale_pops);
}

TEST(ShortestPath, AStarUsesGeographicHeuristicToAvoidUnpromisingVertices) {
    DirectedGraph<int, Point, double> graph;
    graph.add_vertex(1, Point{0, 0});
    graph.add_vertex(2, Point{2, 0});
    graph.add_vertex(3, Point{4, 0});
    graph.add_vertex(4, Point{0, 1});
    graph.add_arc(1, 2, 2.0);
    graph.add_arc(2, 3, 2.0);
    graph.add_arc(1, 4, 1.0);
    graph.add_arc(4, 3, 100.0);

    auto euclidean = [&](const int& id, const int& goal) {
        const Point& a = graph.get_vertex_value(id)->get();
        const Point& b = graph.get_vertex_value(goal)->get();
        return std::hypot(a.x - b.x, a.y - b.y);
    };
    const auto dijkstra = graph.dijkstra(1, 3, 0.0, std::plus<>{});
    const auto a_star = graph.a_star(1, 3, 0.0, std::plus<>{}, euclidean);
    ASSERT_TRUE(dijkstra.route);
    ASSERT_TRUE(a_star.route);
    EXPECT_DOUBLE_EQ(dijkstra.route->cost, 4.0);
    EXPECT_DOUBLE_EQ(a_star.route->cost, dijkstra.route->cost);
    EXPECT_EQ(path_ids(a_star.route->path), (std::vector<int>{1, 2, 3}));
    EXPECT_EQ(a_star.statistics.expanded_vertices, 2u);
    EXPECT_EQ(dijkstra.statistics.expanded_vertices, 3u);
    EXPECT_LT(a_star.statistics.examined_arcs, dijkstra.statistics.examined_arcs);
}

TEST(ShortestPath, AStarReopensVerticesWithAdmissibleInconsistentHeuristic) {
    IntGraph graph;
    for (int id : {1, 2, 3, 4}) {
        graph.add_vertex(id, id);
    }
    graph.add_arc(1, 2, 3);
    graph.add_arc(1, 3, 1);
    graph.add_arc(3, 2, 1);
    graph.add_arc(2, 4, 3);

    // vertex 3 estimates the true remaining cost 4 while vertex 2 estimates 0
    // the arc 3 -> 2 violates consistency, so vertex 2 must be expanded again
    auto heuristic = [](int id, int) { return id == 3 ? 4 : 0; };
    std::vector<int> history;
    const auto result = graph.a_star(1, 4, 0, std::plus<>{}, heuristic, std::less<>{},
                                     [&](int id) { history.push_back(id); });
    EXPECT_EQ(history, (std::vector<int>{1, 2, 3, 2}));
    ASSERT_TRUE(result.route);
    EXPECT_EQ(result.route->cost, 5);
    EXPECT_EQ(path_ids(result.route->path), (std::vector<int>{1, 3, 2, 4}));
    EXPECT_EQ(result.statistics.expanded_vertices, 4u);
    EXPECT_EQ(result.statistics.successful_relaxations, 5u);
    EXPECT_EQ(result.statistics.queue_pushes, 6u);
}

TEST(ShortestPath, ReconstructedPathOwnsItsExactAggregatedWeightAfterReopening) {
    struct TaggedWeight {
        int bottleneck;
        std::string trace;
    };
    DirectedGraph<int, int, TaggedWeight> graph;
    for (int id : {1, 2, 3, 4}) {
        graph.add_vertex(id, id);
    }
    graph.add_arc(1, 2, TaggedWeight{3, "a"});
    graph.add_arc(1, 3, TaggedWeight{1, "b"});
    graph.add_arc(3, 2, TaggedWeight{1, "c"});
    graph.add_arc(2, 4, TaggedWeight{5, "d"});

    auto combine = [](const TaggedWeight& a, const TaggedWeight& b) {
        return TaggedWeight{std::max(a.bottleneck, b.bottleneck), a.trace + b.trace};
    };
    auto compare = [](const TaggedWeight& a, const TaggedWeight& b) noexcept {
        return a.bottleneck < b.bottleneck;
    };
    auto heuristic = [](int id, int) { return TaggedWeight{id == 3 ? 4 : 0, {}}; };

    // the first path to the goal costs 5 with trace "ad"; reopening vertex 2 changes
    // its predecessor, while the last arc still yields an equivalent bottleneck of 5
    const auto result = graph.a_star(1, 4, TaggedWeight{0, {}}, combine, heuristic, compare);
    ASSERT_TRUE(result.route);
    EXPECT_EQ(path_ids(result.route->path), (std::vector<int>{1, 3, 2, 4}));
    EXPECT_EQ(result.route->cost.bottleneck, 5);
    EXPECT_EQ(result.route->cost.trace, "bcd");
}

TEST(ShortestPath, GoalIsAcceptedOnExtractionRatherThanDiscovery) {
    IntGraph graph;
    graph.add_vertex(1, 1);
    graph.add_vertex(2, 2);
    graph.add_vertex(3, 3);
    graph.add_arc(1, 3, 20);
    graph.add_arc(1, 2, 1);
    graph.add_arc(2, 3, 2);

    const auto result = graph.dijkstra(1, 3, 0, std::plus<>{});
    ASSERT_TRUE(result.route);
    EXPECT_EQ(result.route->cost, 3);
    EXPECT_EQ(path_ids(result.route->path), (std::vector<int>{1, 2, 3}));
}

TEST(ShortestPath, MissingEndpointsUnreachableGoalsAndSameVertex) {
    IntGraph graph;
    EXPECT_THROW((void)graph.dijkstra(1, 2, 0, std::plus<>{}), std::out_of_range);
    graph.add_vertex(1, 1);
    graph.add_vertex(2, 2);
    graph.add_vertex(3, 3);
    graph.add_arc(1, 2, 7);
    EXPECT_THROW((void)graph.dijkstra(1, 99, 0, std::plus<>{}), std::out_of_range);
    EXPECT_THROW((void)graph.a_star(99, 1, 0, std::plus<>{}, zero_heuristic), std::out_of_range);

    const auto disconnected = graph.dijkstra(1, 3, 0, std::plus<>{});
    EXPECT_FALSE(disconnected.route);
    EXPECT_EQ(disconnected.statistics.expanded_vertices, 2u);
    EXPECT_EQ(disconnected.statistics.queue_pushes, 2u);
    EXPECT_EQ(disconnected.statistics.queue_pops, 2u);
    const auto reverse = graph.a_star(2, 1, 0, std::plus<>{}, zero_heuristic);
    EXPECT_FALSE(reverse.route);

    const auto same = graph.a_star(1, 1, 0, std::plus<>{}, zero_heuristic);
    ASSERT_TRUE(same.route);
    EXPECT_EQ(same.route->cost, 0);
    EXPECT_EQ(path_ids(same.route->path), (std::vector<int>{1}));
    EXPECT_EQ(same.statistics.expanded_vertices, 0u);
    EXPECT_EQ(same.statistics.examined_arcs, 0u);
    EXPECT_EQ(same.statistics.queue_pushes, 1u);
    EXPECT_EQ(same.statistics.queue_pops, 1u);
}

TEST(ShortestPath, ZeroCostCyclesAndSelfLoopsDoNotRequeueEquivalentCosts) {
    IntGraph graph;
    for (int id : {1, 2, 3}) {
        graph.add_vertex(id, id);
    }
    graph.add_arc(1, 1, 0);
    graph.add_arc(1, 2, 0);
    graph.add_arc(2, 1, 0);
    graph.add_arc(2, 2, 0);
    graph.add_arc(2, 3, 1);

    const auto result = graph.dijkstra(1, 3, 0, std::plus<>{});
    ASSERT_TRUE(result.route);
    EXPECT_EQ(result.route->cost, 1);
    EXPECT_EQ(path_ids(result.route->path), (std::vector<int>{1, 2, 3}));
    EXPECT_EQ(result.statistics.queue_pushes, 3u);
    EXPECT_EQ(result.statistics.stale_pops, 0u);
}

TEST(ShortestPath, StringWeightsUseCustomAggregationAndComparison) {
    DirectedGraph<int, int, std::string> graph;
    for (int id : {1, 2, 3, 4}) {
        graph.add_vertex(id, id);
    }
    graph.add_arc(1, 2, "aaaa");
    graph.add_arc(1, 3, "z");
    graph.add_arc(3, 2, "x");
    graph.add_arc(2, 4, "y");
    graph.add_arc(3, 4, "zzzz");

    auto by_length = [](const std::string& a, const std::string& b) noexcept {
        return a.size() < b.size();
    };
    auto estimate_length = [](int id, int goal) {
        if (id == goal) {
            return std::string{};
        }
        return std::string(id == 2 ? 1u : 2u, '?');
    };
    const auto dijkstra = graph.dijkstra(1, 4, std::string{}, std::plus<>{}, by_length);
    const auto a_star = graph.a_star(1, 4, std::string{}, std::plus<>{}, estimate_length, by_length);
    ASSERT_TRUE(dijkstra.route);
    ASSERT_TRUE(a_star.route);
    EXPECT_EQ(dijkstra.route->cost, "zxy");
    EXPECT_EQ(a_star.route->cost, "zxy");
    EXPECT_EQ(path_ids(dijkstra.route->path), (std::vector<int>{1, 3, 2, 4}));
    EXPECT_EQ(path_ids(a_star.route->path), path_ids(dijkstra.route->path));
}

TEST(ShortestPath, SupportsWidestPathWithMoveOnlyComparatorAndCustomNeutralValue) {
    IntGraph graph;
    for (int id : {1, 2, 3, 4}) {
        graph.add_vertex(id, id);
    }
    graph.add_arc(1, 2, 6);
    graph.add_arc(2, 4, 2);
    graph.add_arc(1, 3, 4);
    graph.add_arc(3, 4, 4);

    const int neutral = std::numeric_limits<int>::max();
    auto bottleneck = [](int a, int b) { return std::min(a, b); };
    auto compare = [prefer_larger = std::make_unique<bool>(true)](int a, int b) noexcept {
        return *prefer_larger ? a > b : a < b;
    };
    const auto result = graph.dijkstra(1, 4, neutral, bottleneck, std::move(compare));
    ASSERT_TRUE(result.route);
    EXPECT_EQ(result.route->cost, 4);
    EXPECT_EQ(path_ids(result.route->path), (std::vector<int>{1, 3, 4}));
    const auto same = graph.dijkstra(1, 1, neutral, bottleneck, std::greater<>{});
    ASSERT_TRUE(same.route);
    EXPECT_EQ(same.route->cost, neutral);
}

TEST(ShortestPath, UsesCanonicalCopyOnlyIdsAndReturnsAnOwningPath) {
    auto compare_id = [](const CopyOnlyID& a, const CopyOnlyID& b) { return a.key < b.key; };
    DirectedGraph<CopyOnlyID, int, int> graph(compare_id);
    const CopyOnlyID a(1, "A");
    const CopyOnlyID b(2, "B");
    const CopyOnlyID c(3, "C");
    const CopyOnlyID alias_a(1, "alias-a");
    const CopyOnlyID alias_c(3, "alias-c");
    graph.add_vertex(a, 1);
    graph.add_vertex(b, 2);
    graph.add_vertex(c, 3);
    graph.add_arc(alias_a, b, 1);
    graph.add_arc(b, alias_c, 2);

    auto result = graph.a_star(alias_a, alias_c, 0, std::plus<>{},
        [](const CopyOnlyID& from, const CopyOnlyID& goal) {
            EXPECT_NE(from.name, "alias-a");
            EXPECT_EQ(goal.name, "C");
            return 0;
        });
    ASSERT_TRUE(result.route);
    EXPECT_EQ(result.route->cost, 3);
    ASSERT_EQ(result.route->path.size(), 3u);
    graph.clear();
    EXPECT_EQ(result.route->path[0].name, "A");
    EXPECT_EQ(result.route->path[1].name, "B");
    EXPECT_EQ(result.route->path[2].name, "C");
}

TEST(ShortestPath, SupportsCopyOnlyNonAssignableWeightsWithCustomSwap) {
    DirectedGraph<int, int, CopyOnlyWeight> graph;
    for (int id : {1, 2, 3, 4}) {
        graph.add_vertex(id, id);
    }
    graph.add_arc(1, 2, 9);
    graph.add_arc(1, 3, 1);
    graph.add_arc(3, 2, 2);
    graph.add_arc(2, 4, 10);

    const CopyOnlyWeight zero(0);
    auto combine = [](const CopyOnlyWeight& a, const CopyOnlyWeight& b) {
        return CopyOnlyWeight(a.value + b.value);
    };
    auto compare = [](const CopyOnlyWeight& a, const CopyOnlyWeight& b) noexcept {
        return a.value < b.value;
    };
    const auto result = graph.dijkstra(1, 4, zero, combine, compare);
    ASSERT_TRUE(result.route);
    EXPECT_EQ(result.route->cost.value, 13);
    EXPECT_EQ(path_ids(result.route->path), (std::vector<int>{1, 3, 2, 4}));
    EXPECT_EQ(result.statistics.stale_pops, 1u);
    const auto a_star = graph.a_star(1, 4, zero, combine,
                                   [](int, int) { return CopyOnlyWeight(0); }, compare);
    ASSERT_TRUE(a_star.route);
    EXPECT_EQ(a_star.route->cost.value, 13);
}

TEST(ShortestPath, UserCallableExceptionsPreserveGraphAndAllowAnotherSearch) {
    IntGraph graph;
    graph.add_vertex(1, 1);
    graph.add_vertex(2, 2);
    graph.add_arc(1, 2, 3);

    auto failing_combine = [](int, int) -> int {
        throw std::overflow_error("user cost overflow");
    };
    EXPECT_THROW((void)graph.dijkstra(1, 2, 0, failing_combine), std::overflow_error);
    auto failing_heuristic = [](int, int) -> int { throw std::runtime_error("estimate failed"); };
    EXPECT_THROW((void)graph.a_star(1, 2, 0, std::plus<>{}, failing_heuristic), std::runtime_error);
    EXPECT_EQ(graph.vertex_count(), 2u);
    EXPECT_EQ(graph.arc_count(), 1u);
    EXPECT_EQ(graph.get_arc_weight(1, 2)->get(), 3);
    const auto result = graph.dijkstra(1, 2, 0, std::plus<>{});
    ASSERT_TRUE(result.route);
    EXPECT_EQ(result.route->cost, 3);
}

TEST(ShortestPath, RejectsNullFunctionPointersBeforeInvocation) {
    IntGraph graph;
    graph.add_vertex(1, 1);
    graph.add_vertex(2, 2);
    graph.add_arc(1, 2, 3);
    using Compare = bool (*)(int, int) noexcept;
    using Combine = int (*)(int, int);
    using Heuristic = int (*)(int, int);
    EXPECT_THROW((void)graph.dijkstra(1, 2, 0, std::plus<>{}, Compare{}), std::invalid_argument);
    EXPECT_THROW((void)graph.dijkstra(1, 2, 0, Combine{}), std::invalid_argument);
    EXPECT_THROW((void)graph.a_star(1, 2, 0, std::plus<>{}, Heuristic{}), std::invalid_argument);
}

TEST(ShortestPath, MatchesReferenceDistancesOnSmallSeededGraphs) {
    constexpr int vertices = 7;
    constexpr int unreachable = 1000000;
    std::mt19937 random(42);
    std::bernoulli_distribution connected(0.35);
    std::uniform_int_distribution<int> weight(0, 15);

    for (int trial = 0; trial < 8; ++trial) {
        IntGraph graph;
        std::array<std::array<int, vertices>, vertices> distances;
        for (int id = 0; id < vertices; ++id) {
            graph.add_vertex(id, id);
            distances[id].fill(unreachable);
            distances[id][id] = 0;
        }
        for (int from = 0; from < vertices; ++from) {
            for (int to = 0; to < vertices; ++to) {
                if (connected(random)) {
                    const int cost = weight(random);
                    graph.add_arc(from, to, cost);
                    distances[from][to] = std::min(distances[from][to], cost);
                }
            }
        }

        // use floyd-warshall only as an independent reference for the small test graphs
        for (int through = 0; through < vertices; ++through) {
            for (int from = 0; from < vertices; ++from) {
                for (int to = 0; to < vertices; ++to) {
                    distances[from][to] = std::min(distances[from][to],
                                                   distances[from][through] + distances[through][to]);
                }
            }
        }

        for (int goal = 0; goal < vertices; ++goal) {
            std::array<int, vertices> estimates;
            for (int id = 0; id < vertices; ++id) {
                // generate admissible estimates that need not be consistent
                estimates[id] = distances[id][goal] == unreachable ? 0 :
                    std::uniform_int_distribution<int>(0, distances[id][goal])(random);
            }
            for (int from = 0; from < vertices; ++from) {
                SCOPED_TRACE(::testing::Message() << "trial " << trial << ", from " << from << ", goal " << goal);
                const auto dijkstra = graph.dijkstra(from, goal, 0, std::plus<>{});
                const auto a_star = graph.a_star(from, goal, 0, std::plus<>{},
                                                [&](int id, int) { return estimates[id]; });
                if (distances[from][goal] == unreachable) {
                    EXPECT_FALSE(dijkstra.route);
                    EXPECT_FALSE(a_star.route);
                } else {
                    ASSERT_TRUE(dijkstra.route);
                    ASSERT_TRUE(a_star.route);
                    EXPECT_EQ(dijkstra.route->cost, distances[from][goal]);
                    EXPECT_EQ(a_star.route->cost, distances[from][goal]);
                    const auto& path = a_star.route->path;
                    ASSERT_FALSE(path.empty());
                    EXPECT_EQ(path[0], from);
                    EXPECT_EQ(path[path.size() - 1], goal);
                }
            }
        }
    }
}

TEST(ShortestPath, ObserverSkipsStaleEntriesAndGoal) {
    DirectedGraph<int, int, int> graph;
    for (int i = 0; i < 4; ++i) graph.add_vertex(i, i);
    graph.add_arc(0, 1, 10);
    graph.add_arc(0, 2, 2);
    graph.add_arc(2, 1, 3);
    graph.add_arc(1, 3, 20);
    std::vector<int> history;
    auto record = [&](int id) { history.push_back(id); };
    const auto result = graph.dijkstra(0, 3, 0, std::plus<>{}, std::less<>{}, record);
    EXPECT_EQ(history, (std::vector<int>{0, 2, 1}));
    EXPECT_EQ(history.size(), result.statistics.expanded_vertices);
    EXPECT_EQ(result.statistics.stale_pops, 1);
    history.clear();
    const auto same = graph.a_star(0, 0, 0, std::plus<>{}, [](int, int) { return 0; },
                                   std::less<>{}, record);
    EXPECT_TRUE(history.empty());
    EXPECT_TRUE(same.route);
}
