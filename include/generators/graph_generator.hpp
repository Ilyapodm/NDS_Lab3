#pragma once

#include "graph/directed_graph.hpp"

#include <cstddef>
#include <cstdint>

namespace generators {

struct Point {
    double x;
    double y;
};

using Graph = DirectedGraph<std::size_t, Point, double>;

enum class Topology { Path, Cycle, Star, Wheel, Complete, Grid, Random, RandomConnected };
// randomconnected - "сильно связанный граф"
struct GeneratorConfig {
    Topology topology = Topology::Grid;
    std::size_t vertex_count = 100;  // ignored by the grid, which uses width * height
    std::size_t width = 10;
    std::size_t height = 10;
    double probability = 0.1;      // independent chance for each directed pair in random
    std::size_t extra_arcs = 3;    // attempts per vertex after building the directed cycle
    double max_weight_factor = 1.0;  // multiply distance by a factor between one and this limit
    std::uint32_t seed = 42;
};

// the same metric supplies the lower bound for a* and the base cost of each arc
[[nodiscard]] double distance(const Point& a, const Point& b) noexcept;

// the first six topologies use pairs of opposite arcs with equal weights.
// both random models sample directed arcs and exclude self-loops.
[[nodiscard]] Graph generate(const GeneratorConfig& config);

}  // namespace generators
