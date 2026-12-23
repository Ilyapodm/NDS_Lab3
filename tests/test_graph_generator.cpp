#include "generators/graph_generator.hpp"
#include "algorithms/search_measurement.hpp"

#include <gtest/gtest.h>

#include <cmath>
#include <functional>
#include <limits>
#include <stdexcept>

namespace {

using namespace generators;
using std::size_t;

constexpr Topology topologies[] = {
    Topology::Path, Topology::Cycle, Topology::Star, Topology::Wheel,
    Topology::Complete, Topology::Grid, Topology::Random, Topology::RandomConnected
};

// check missing arcs as well as present ones, including row boundaries and self-loops
template <typename Expected>
void check_arcs(const Graph& graph, size_t n, Expected expected) {
    ASSERT_EQ(graph.vertex_count(), n);
    size_t count = 0;
    for (size_t i = 0; i < n; ++i) {
        ASSERT_TRUE(graph.contains_vertex(i));
        size_t incoming = 0;
        size_t outgoing = 0;
        for (size_t j = 0; j < n; ++j) {
            EXPECT_EQ(graph.contains_arc(i, j), expected(i, j)) << i << " -> " << j;
            outgoing += expected(i, j);
            incoming += expected(j, i);
        }
        EXPECT_EQ(graph.out_degree(i), outgoing);
        EXPECT_EQ(graph.in_degree(i), incoming);
        count += outgoing;
    }
    EXPECT_EQ(graph.arc_count(), count);
}

TEST(Generators, PathHasUnitSegments) {
    const Graph graph = generate({.topology = Topology::Path, .vertex_count = 6});
    check_arcs(graph, 6, [](size_t i, size_t j) { return i + 1 == j || j + 1 == i; });
    graph.for_each_vertex([](size_t i, const Point& p) {
        EXPECT_EQ(p.x, i);
        EXPECT_EQ(p.y, 0);
    });
    graph.for_each_arc([](size_t, size_t, double weight) { EXPECT_EQ(weight, 1.0); });
}

TEST(Generators, CycleClosesOnUnitCircle) {
    const Graph graph = generate({.topology = Topology::Cycle, .vertex_count = 6});
    check_arcs(graph, 6, [](size_t i, size_t j) { return (i + 1) % 6 == j || (j + 1) % 6 == i; });
    graph.for_each_vertex([](size_t, const Point& p) {
        EXPECT_NEAR(std::hypot(p.x, p.y), 1.0, 1e-12);
    });
}

TEST(Generators, StarHasOnlySpokes) {
    const Graph graph = generate({.topology = Topology::Star, .vertex_count = 7});
    check_arcs(graph, 7, [](size_t i, size_t j) { return (i == 0) != (j == 0); });
    EXPECT_EQ(graph.get_vertex_value(0)->get().x, 0.0);
    EXPECT_EQ(graph.get_vertex_value(0)->get().y, 0.0);
}

TEST(Generators, WheelClosesRimWithoutExtraSpokes) {
    const Graph graph = generate({.topology = Topology::Wheel, .vertex_count = 7});
    check_arcs(graph, 7, [](size_t i, size_t j) {
        if (i == j) return false;
        return i == 0 || j == 0 || i + 1 == j || j + 1 == i ||
               (i == 1 && j == 6) || (i == 6 && j == 1);
    });
}

TEST(Generators, CompleteHasEveryOrderedPairExceptLoops) {
    const Graph graph = generate({.topology = Topology::Complete, .vertex_count = 8});
    check_arcs(graph, 8, [](size_t i, size_t j) { return i != j; });
}

TEST(Generators, RectangularGridUsesRowMajorIdsAndNoWraparound) {
    const Graph graph = generate({.vertex_count = 0, .width = 4, .height = 3});
    check_arcs(graph, 12, [](int i, int j) {
        return std::abs(i % 4 - j % 4) + std::abs(i / 4 - j / 4) == 1;
    });
    graph.for_each_vertex([](size_t i, const Point& p) {
        EXPECT_EQ(p.x, i % 4);
        EXPECT_EQ(p.y, i / 4);
    });
    EXPECT_EQ(generate({.width = 1, .height = 5}).arc_count(), 8);
    EXPECT_EQ(generate({.width = 5, .height = 1}).arc_count(), 8);
}

TEST(Generators, ProbabilityEndpointsGiveEmptyAndFullArcSets) {
    GeneratorConfig config{.topology = Topology::Random, .vertex_count = 8, .probability = 0};
    check_arcs(generate(config), 8, [](size_t, size_t) { return false; });
    config.probability = 1;
    check_arcs(generate(config), 8, [](size_t i, size_t j) { return i != j; });
}

TEST(Generators, DirectedCycleGuaranteesReachabilityWithBoundedAttempts) {
    GeneratorConfig config{.topology = Topology::RandomConnected, .vertex_count = 9, .extra_arcs = 0};
    check_arcs(generate(config), 9, [](size_t i, size_t j) { return j == (i + 1) % 9; });
    config.extra_arcs = 3;
    const Graph graph = generate(config);
    for (size_t i = 0; i < 9; ++i) {
        EXPECT_TRUE(graph.contains_arc(i, (i + 1) % 9));
        EXPECT_FALSE(graph.contains_arc(i, i));
        EXPECT_LE(graph.out_degree(i).value(), 4);
    }
    config.vertex_count = 2;
    config.extra_arcs = 100;
    EXPECT_EQ(generate(config).arc_count(), 2);
}

TEST(Generators, SingletonsHaveNoLoops) {
    for (Topology topology : topologies) {
        if (topology == Topology::Cycle || topology == Topology::Wheel) continue;
        const Graph graph = generate({.topology = topology, .vertex_count = 1, .width = 1, .height = 1});
        EXPECT_EQ(graph.vertex_count(), 1);
        EXPECT_EQ(graph.arc_count(), 0);
    }
}

TEST(Generators, RejectsInvalidSizesAndParameters) {
    EXPECT_THROW(static_cast<void>(generate({.topology = Topology::Path, .vertex_count = 0})), std::invalid_argument);
    EXPECT_THROW(static_cast<void>(generate({.topology = Topology::Cycle, .vertex_count = 2})), std::invalid_argument);
    EXPECT_THROW(static_cast<void>(generate({.topology = Topology::Wheel, .vertex_count = 3})), std::invalid_argument);
    EXPECT_THROW(static_cast<void>(generate({.width = 0})), std::invalid_argument);
    EXPECT_THROW(static_cast<void>(generate({.height = 0})), std::invalid_argument);
    EXPECT_THROW(static_cast<void>(generate({.width = std::numeric_limits<size_t>::max(), .height = 2})), std::overflow_error);
    for (double p : {-0.1, 1.1, std::numeric_limits<double>::quiet_NaN()}) {
        EXPECT_THROW(static_cast<void>(generate({.topology = Topology::Random, .probability = p})), std::invalid_argument);
    }
    for (double factor : {0.9, std::numeric_limits<double>::infinity(), std::numeric_limits<double>::quiet_NaN()}) {
        EXPECT_THROW(static_cast<void>(generate({.max_weight_factor = factor})), std::invalid_argument);
    }
}

TEST(Generators, SeedReplaysGeometryArcsAndWeights) {
    for (Topology topology : {Topology::Random, Topology::RandomConnected}) {
        GeneratorConfig config{.topology = topology, .vertex_count = 30, .max_weight_factor = 3, .seed = 123};
        const Graph first = generate(config);
        const Graph replay = generate(config);
        config.max_weight_factor = 1;
        const Graph unscaled = generate(config);
        EXPECT_EQ(first.arc_count(), replay.arc_count());
        EXPECT_EQ(first.arc_count(), unscaled.arc_count());
        first.for_each_vertex([&](size_t i, const Point& p) {
            EXPECT_EQ(p.x, replay.get_vertex_value(i)->get().x);
            EXPECT_EQ(p.y, replay.get_vertex_value(i)->get().y);
        });
        first.for_each_arc([&](size_t i, size_t j, double weight) {
            ASSERT_TRUE(replay.contains_arc(i, j));
            EXPECT_EQ(weight, replay.get_arc_weight(i, j)->get());
            EXPECT_TRUE(unscaled.contains_arc(i, j));
        });
        config.seed++;
        const Graph other = generate(config);
        EXPECT_NE(first.get_vertex_value(0)->get().x, other.get_vertex_value(0)->get().x);
    }
}

TEST(Generators, WeightsRespectGeometryAndSymmetricRoads) {
    for (Topology topology : topologies) {
        const Graph graph = generate({.topology = topology, .vertex_count = 20, .max_weight_factor = 3});
        graph.for_each_arc([&](size_t i, size_t j, double w) {
            const double d = distance(graph.get_vertex_value(i)->get(), graph.get_vertex_value(j)->get());
            EXPECT_GE(w, d);
            EXPECT_LE(w, 3 * d);
            if (topology != Topology::Random && topology != Topology::RandomConnected) {
                ASSERT_TRUE(graph.contains_arc(j, i));
                EXPECT_EQ(w, graph.get_arc_weight(j, i)->get());
            }
        });
    }
}

TEST(Generators, EuclideanAStarMatchesDijkstraOnAllTopologies) {
    for (Topology topology : topologies) {
        const Graph graph = generate({.topology = topology, .vertex_count = 12, .width = 4, .height = 3,
                                      .probability = 0.25, .max_weight_factor = 2});
        auto heuristic = [&](size_t i, size_t j) {
            return distance(graph.get_vertex_value(i)->get(), graph.get_vertex_value(j)->get());
        };
        for (size_t goal = 0; goal < 12; ++goal) {
            const auto d = graph.dijkstra(0, goal, 0.0, std::plus<>{});
            const auto a = graph.a_star(0, goal, 0.0, std::plus<>{}, heuristic);
            ASSERT_EQ(d.route.has_value(), a.route.has_value());
            if (topology != Topology::Random) EXPECT_TRUE(a.route);
            if (a.route) EXPECT_NEAR(a.route->cost, d.route->cost, 1e-10);
        }
    }
}

}  // namespace

TEST(SearchMeasurement, ManualShortcutWorksWithZeroHeuristic) {
    generators::Graph graph;
    graph.add_vertex(0, generators::Point{0, 0});
    graph.add_vertex(1, generators::Point{100, 0});
    graph.add_vertex(2, generators::Point{5, 0});
    graph.add_arc(0, 2, 5.0);
    graph.add_arc(0, 1, 1.0);
    graph.add_arc(1, 2, 1.0);
    const auto timed = search_measurement::measure(graph, 0, 2, true, false);
    DynamicArray<std::size_t> history;
    const auto replay = search_measurement::search(graph, 0, 2, true, false,
        [&](std::size_t id) { history.push_back(id); });
    ASSERT_TRUE(timed.result.route);
    ASSERT_TRUE(replay.route);
    EXPECT_EQ(timed.result.route->cost, 2.0);
    EXPECT_EQ(replay.route->cost, timed.result.route->cost);
    EXPECT_EQ(history.size(), timed.result.statistics.expanded_vertices);
}
