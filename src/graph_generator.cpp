#include "generators/graph_generator.hpp"

#include <cmath>
#include <limits>
#include <numbers>
#include <random>
#include <stdexcept>
#include <utility>

namespace generators {

double distance(const Point& a, const Point& b) noexcept {
    return std::hypot(a.x - b.x, a.y - b.y);
}

namespace {

using std::size_t;

// divide the unit circle into equal angles, keeping the origin free for a hub
Point circle_point(size_t i, size_t count) {
    const double angle = 2.0 * std::numbers::pi * static_cast<double>(i) / static_cast<double>(count);
    return {std::cos(angle), std::sin(angle)};
}

// keep the graph and weight stream local to one generation. changing the weight
// factor must not change which vertices are connected in a seeded experiment.
struct Builder {
    Graph graph;
    std::mt19937 weight_rng;
    double max_factor;

    explicit Builder(const GeneratorConfig& config)
        : weight_rng(config.seed + 1u), max_factor(config.max_weight_factor) {}
    // use +1, because rng 

    double weight(size_t from, size_t to) {
        const Point& a = graph.get_vertex_value(from)->get();
        const Point& b = graph.get_vertex_value(to)->get();
        // a factor of at least one keeps straight-line distance admissible for a*
        const double factor = max_factor == 1.0 ? 1.0 :
            std::uniform_real_distribution<double>(1.0, max_factor)(weight_rng);
        const double cost = distance(a, b) * factor;
        if (!std::isfinite(cost)) {
            throw std::overflow_error("generated arc weight exceeds double range");
        }
        return cost;
    }

    void connect(size_t a, size_t b) {
        // sample once so the two directions of a road have the same cost
        const double cost = weight(a, b);
        graph.add_arc(a, b, cost);
        graph.add_arc(b, a, cost);
    }

    void add_directed(size_t from, size_t to) {
        graph.add_arc(from, to, weight(from, to));
    }
};

void make_path(Builder& builder, size_t n) {
    for (size_t i = 0; i < n; ++i) {
        builder.graph.add_vertex(i, Point{static_cast<double>(i), 0.0});
        if (i > 0) {
            builder.connect(i - 1, i);
        }
    }
}

void make_cycle(Builder& builder, size_t n) {
    if (n < 3) {
        throw std::invalid_argument("cycle requires at least three vertices");
    }
    for (size_t i = 0; i < n; ++i) {
        builder.graph.add_vertex(i, circle_point(i, n));
    }
    for (size_t i = 0; i < n; ++i) {
        builder.connect(i, (i + 1) % n);  // wrap the last vertex back to zero
    }
}

void make_star(Builder& builder, size_t n) {
    builder.graph.add_vertex(0, Point{0.0, 0.0});
    for (size_t i = 1; i < n; ++i) {
        builder.graph.add_vertex(i, circle_point(i - 1, n - 1));
        builder.connect(0, i);
    }
}

void make_wheel(Builder& builder, size_t n) {
    if (n < 4) {
        throw std::invalid_argument("wheel requires a hub and at least three rim vertices");
    }
    make_star(builder, n);
    // close the rim at vertex one because zero is the hub
    for (size_t i = 1; i < n; ++i) {
        builder.connect(i, i == n - 1 ? 1 : i + 1);
    }
}

void make_complete(Builder& builder, size_t n) {
    for (size_t i = 0; i < n; ++i) {
        builder.graph.add_vertex(i, circle_point(i, n));
        // earlier vertices already exist, so each unordered pair is visited once
        for (size_t j = 0; j < i; ++j) {
            builder.connect(j, i);
        }
    }
}

void make_grid(Builder& builder, size_t width, size_t height) {
    if (width == 0 || height == 0) {
        throw std::invalid_argument("grid dimensions must be positive");
    }
    if (height > std::numeric_limits<size_t>::max() / width) {
        throw std::overflow_error("grid vertex count exceeds size_t range");
    }

    // row-major ids put the left neighbor one step back and the upper one a row back.
    // both already exist, so a single pass creates every road in both directions.
    for (size_t y = 0; y < height; ++y) {
        for (size_t x = 0; x < width; ++x) {
            const size_t id = y * width + x;
            builder.graph.add_vertex(id, Point{static_cast<double>(x), static_cast<double>(y)});
            if (x > 0) {
                builder.connect(id - 1, id);
            }
            if (y > 0) {
                builder.connect(id - width, id);
            }
        }
    }
}

void add_random_points(Graph& graph, size_t n, std::mt19937& rng) {
    std::uniform_real_distribution<double> coordinate(0.0, 1.0);
    for (size_t i = 0; i < n; ++i) {
        graph.add_vertex(i, Point{coordinate(rng), coordinate(rng)});
    }
}

void make_random(Builder& builder, const GeneratorConfig& config) {
    if (!(config.probability >= 0.0 && config.probability <= 1.0)) {
        throw std::invalid_argument("arc probability must be in [0, 1]");
    }
    std::mt19937 rng(config.seed);
    const size_t n = config.vertex_count;
    add_random_points(builder.graph, n, rng);
    std::bernoulli_distribution choose(config.probability);
    // sample the reverse direction independently. some vertices may remain isolated.
    for (size_t from = 0; from < n; ++from) {
        for (size_t to = 0; to < n; ++to) {
            if (from != to && choose(rng)) {
                builder.add_directed(from, to);
            }
        }
    }
}

void make_random_connected(Builder& builder, const GeneratorConfig& config) {
    std::mt19937 rng(config.seed);
    const size_t n = config.vertex_count;
    add_random_points(builder.graph, n, rng);
    if (n == 1) {
        return;
    }
    // a directed cycle alone makes every vertex reachable from every other vertex
    for (size_t i = 0; i < n; ++i) {
        builder.add_directed(i, (i + 1) % n);
    }

    // skip loops and let add_arc reject duplicates. fixed attempts bound the work
    // even when every possible destination is already connected.
    std::uniform_int_distribution<size_t> target(0, n - 1);
    for (size_t from = 0; from < n; ++from) {
        for (size_t attempt = 0; attempt < config.extra_arcs; ++attempt) {
            const size_t to = target(rng);
            if (from != to) {
                builder.add_directed(from, to);
            }
        }
    }
}

}  // namespace

Graph generate(const GeneratorConfig& config) {
    if (!std::isfinite(config.max_weight_factor) || config.max_weight_factor < 1.0) {
        throw std::invalid_argument("maximum weight factor must be finite and at least one");
    }
    const size_t n = config.vertex_count;
    if (config.topology != Topology::Grid && n == 0) {
        throw std::invalid_argument("vertex count must be positive");
    }

    Builder builder(config);
    switch (config.topology) {
        case Topology::Path: make_path(builder, n); break;
        case Topology::Cycle: make_cycle(builder, n); break;
        case Topology::Star: make_star(builder, n); break;
        case Topology::Wheel: make_wheel(builder, n); break;
        case Topology::Complete: make_complete(builder, n); break;
        case Topology::Grid: make_grid(builder, config.width, config.height); break;
        case Topology::Random: make_random(builder, config); break;
        case Topology::RandomConnected: make_random_connected(builder, config); break;
        default: throw std::invalid_argument("unknown graph topology");
    }
    return std::move(builder.graph);
}

}  // namespace generators
