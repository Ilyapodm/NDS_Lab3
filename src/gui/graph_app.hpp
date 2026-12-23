#pragma once

#include "algorithms/search_measurement.hpp"
#include "dictionaries/avl_dict.hpp"

#include <imgui.h>
#include <string>
#include <optional>

class GraphApp {
public:
    GraphApp();
    void draw(ImFont& heading);

private:
    using ID = std::size_t;
    using Point = generators::Point;

    struct Run {
        search_measurement::Sample sample;
        DynamicArray<ID> history;
        // a first-step lookup makes backward scrubbing independent of playback order
        AvlDict<ID, int> first_step;
    };

    generators::Graph graph;
    generators::GeneratorConfig config{.width = 17, .height = 11, .max_weight_factor = 1.7};
    int topology = static_cast<int>(config.topology);
    int count = 30, width = 17, height = 11, attempts = 3;
    float probability = 0.1f, factor = 1.7f;
    int vertex = 0, from = 0, to = 1;
    Point point{};
    double weight = 1;
    bool both = false, geometric = true;
    std::string message;

    int start = 0, goal = 1;
    std::optional<Run> runs[2];  // dijkstra and a* keep independent results
    int active = 0, step = 0;
    bool playing = false;
    float speed = 25, elapsed = 0;

    // cache world coordinates after edits instead of searching the tree for each arc every frame
    struct Road {
        Point a, b;
        double cost;
        bool symmetric, offset, loop;
    };
    DynamicArray<Road> roads;
    Point center{};
    double span_x = 0, span_y = 0;
    ImVec2 pan{};
    float zoom = 1;
    bool ids = true, weights = false, explored = true, arrows = true;

    void generate();
    void changed(bool fit);
    void reset_search();
    void run(int algorithm);
    void select(int algorithm);
    void draw_generator();
    void draw_editor();
    void draw_search();
    void draw_canvas();
    void draw_playback();
    void draw_results();
};
