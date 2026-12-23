#include "algorithms/search_measurement.hpp"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <filesystem>
#include <fstream>
#include <functional>
#include <iomanip>
#include <iostream>
#include <stdexcept>
#include <string_view>
#include <utility>

namespace {

using namespace generators;
using std::size_t;
constexpr int repeats = 5;

using search_measurement::Sample;
using search_measurement::measure;

void run(std::ostream& csv, std::string_view experiment, std::string_view topology,
         const GeneratorConfig& config, size_t from, size_t to) {
    // generate once so every run uses the exact same vertices, arcs and weights
    const Graph graph = generate(config);
    const size_t n = graph.vertex_count();
    const double density = static_cast<double>(graph.arc_count()) / (double(n) * (n - 1));
    std::cout << experiment << " / " << topology << " / " << n << " vertices\n";

    for (int trial = 0; trial <= repeats; ++trial) {
        // warm up both algorithms on trial zero, then alternate which runs first
        const bool astar_first = trial % 2 == 1;
        const Sample first = measure(graph, from, to, astar_first);
        const Sample second = measure(graph, from, to, !astar_first);
        const auto& a = first.result.route;
        const auto& b = second.result.route;
        // equal costs can correspond to different optimal paths
        if (a.has_value() != b.has_value() ||
            (a && std::abs(a->cost - b->cost) > 1e-9 * std::max(1.0, a->cost))) {
            throw std::runtime_error("search results disagree");
        }
        if (trial == 0) continue;

        auto write = [&](const Sample& sample, bool astar) {
            const auto& stats = sample.result.statistics;
            const auto& route = sample.result.route;
            const bool grid = config.topology == Topology::Grid;
            csv << experiment << ',' << topology << ',' << n << ',' << graph.arc_count() << ','
                << density << ',' << (grid ? config.width : 0) << ',' << (grid ? config.height : 0)
                << ',' << config.seed << ',' << config.max_weight_factor << ','
                << (config.topology == Topology::Random ? config.probability : 0) << ','
                << (config.topology == Topology::RandomConnected ? config.extra_arcs : 0) << ','
                << from << ',' << to << ',' << trial << ',' << (astar ? "A*" : "Dijkstra")
                << ',' << sample.time_ms << ',' << route.has_value() << ',';
            if (route) csv << route->cost;
            csv << ',' << (route ? route->path.size() : 0) << ',' << stats.expanded_vertices
                << ',' << stats.examined_arcs << ',' << stats.successful_relaxations
                << ',' << stats.queue_pushes << ',' << stats.queue_pops << ',' << stats.stale_pops << '\n';
        };
        write(first, astar_first);
        write(second, !astar_first);
    }
}

}  // namespace

int main(int argc, char** argv) try {
    const std::filesystem::path output = argc > 1 ? argv[1] : "benchmarks/results/search.csv";
    if (output.has_parent_path()) std::filesystem::create_directories(output.parent_path());
    std::ofstream csv;
    csv.exceptions(std::ios::badbit | std::ios::failbit);
    csv.open(output);
    csv << std::setprecision(17)
        << "experiment,topology,vertices,arcs,density,width,height,seed,max_weight_factor,probability,"
           "extra_arcs,from,to,trial,algorithm,time_ms,reachable,cost,path_vertices,expanded_vertices,"
           "examined_arcs,successful_relaxations,queue_pushes,queue_pops,stale_pops\n";

    // cross the middle row to show how a straight-line heuristic guides the search
    for (size_t side : {10, 25, 50, 100, 150, 200}) {
        const size_t start = (side / 2) * side;
        run(csv, "size", "Grid", {.width = side, .height = side}, start, start + side - 1);
    }

    for (double p : {0.01, 0.05, 0.10, 0.20, 0.40, 0.80}) {
        run(csv, "density", "Random", {.topology = Topology::Random, .vertex_count = 500,
                                       .probability = p}, 0, 499);
    }

    // use two noncentral vertices so the star also requires a trip through the hub
    for (auto [type, name] : {std::pair{Topology::Path, "Path"}, {Topology::Cycle, "Cycle"},
                              {Topology::Star, "Star"}, {Topology::Wheel, "Wheel"},
                              {Topology::Complete, "Complete"}, {Topology::Grid, "Grid"},
                              {Topology::Random, "Random"}, {Topology::RandomConnected, "RandomConnected"}}) {
        run(csv, "topology", name, {.topology = type, .vertex_count = 400,
                                   .width = 20, .height = 20}, 1, 201);
    }

    // use opposite corners for a second grid scenario and sparse directed graphs at the same sizes
    for (auto [w, h] : {std::pair<size_t, size_t>{40, 25}, {100, 100}, {250, 200},
                        {400, 250}, {500, 500}}) {
        run(csv, "large", "Grid", {.width = w, .height = h}, 0, w * h - 1);
        run(csv, "large", "RandomConnected", {.topology = Topology::RandomConnected,
                                              .vertex_count = w * h}, 0, w * h - 1);
    }
    csv.close();
    std::cout << "saved " << output << '\n';
} catch (const std::exception& error) {
    std::cerr << "benchmark failed: " << error.what() << '\n';
    return 1;
}
