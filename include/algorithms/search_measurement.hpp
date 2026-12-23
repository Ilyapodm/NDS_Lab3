#pragma once

#include "generators/graph_generator.hpp"

#include <chrono>
#include <functional>
#include <utility>

namespace search_measurement {

using generators::Graph;
using std::size_t;

struct Sample {
    Graph::search_result_type result;
    double time_ms;
};

// manual weights can invalidate the geometric lower bound. zero remains admissible.
inline auto search(const Graph& graph, size_t from, size_t to, bool astar, bool geometric,
                   const Graph::expansion_observer& observe = {}) {
    auto heuristic = [&](size_t vertex, size_t goal) {
        if (!geometric) return 0.0;
        return generators::distance(graph.get_vertex_value(vertex)->get(), graph.get_vertex_value(goal)->get());
    };
    return astar ? graph.a_star(from, to, 0.0, std::plus<>{}, heuristic, std::less<>{}, observe)
                 : graph.dijkstra(from, to, 0.0, std::plus<>{}, std::less<>{}, observe);
}

// keep history recording and rendering outside the timed search
inline Sample measure(const Graph& graph, size_t from, size_t to, bool astar, bool geometric = true) {
    using Clock = std::chrono::steady_clock;
    const auto start = Clock::now();
    auto result = search(graph, from, to, astar, geometric);
    const auto elapsed = Clock::now() - start;
    return {std::move(result), std::chrono::duration<double, std::milli>(elapsed).count()};
}

}  // namespace search_measurement
