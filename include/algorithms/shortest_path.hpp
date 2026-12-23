#pragma once

#include "containers/dynamic_array.hpp"
#include "containers/priority_queue.hpp"

#include <concepts>
#include <cstddef>
#include <functional>
#include <optional>
#include <type_traits>
#include <utility>

struct SearchStatistics {
    std::size_t expanded_vertices = 0;  // counts expansions, including reopened vertices
    std::size_t examined_arcs = 0;
    std::size_t successful_relaxations = 0;
    std::size_t queue_pushes = 0;
    std::size_t queue_pops = 0;
    std::size_t stale_pops = 0;  // 'Количество пропущенных устаревших записей'
};

template <typename ID, typename Weight>
struct PathResult {
    DynamicArray<ID> path;
    Weight cost;

    // own the path and its cost so the result outlives the search and graph
    PathResult(DynamicArray<ID>&& path, const Weight& cost)
        requires std::is_copy_constructible_v<Weight>
        : path(std::move(path)), cost(cost) {}
};

template <typename ID, typename Weight>
struct SearchResult {
    std::optional<PathResult<ID, Weight>> route;
    SearchStatistics statistics;  // retain search effort even when the goal is unreachable
};

namespace graph_search_detail {

// the queue stores costs by value; search needs copy construction and nonthrowing exchange
// keep these requirements on the search methods so graph storage supports other weights too
template <typename Weight>
concept SearchWeight = priority_queue_detail::QueueElement<Weight>;

// aggregation and estimation must return the same weight type without implicit narrowing
template <typename Combine, typename Weight>
concept PathAggregator = requires(Combine& combine, const Weight& a, const Weight& b) {
    { std::invoke(combine, a, b) } -> std::same_as<Weight>;
};

template <typename Heuristic, typename ID, typename Weight>
concept PathHeuristic = requires(Heuristic& heuristic, const ID& vertex, const ID& goal) {
    { std::invoke(heuristic, vertex, goal) } -> std::same_as<Weight>;
};

// graph storage stays stable during the search. copying a wrapper borrows the same
// id without copying it, and rebinding the wrapper never assigns to the id itself.
template <typename ID>
using IDRef = std::reference_wrapper<const ID>;

template <typename ID>
using OptionalIDRef = std::optional<IDRef<ID>>;

// the dictionary keeps the best known cost and predecessor for each discovered vertex
template <typename ID, SearchWeight Weight>
struct SearchRecord {
    Weight g;
    OptionalIDRef<ID> predecessor = std::nullopt;  // only the start has no predecessor
};

// every queue entry identifies a vertex, so its reference is always present
template <typename ID, SearchWeight Weight>
struct SearchState {
    IDRef<ID> id;  // swapping wrappers leaves the graph ids untouched
    Weight g;  // snapshot of the best known cost when this entry was queued

    friend void swap(SearchState& a, SearchState& b) noexcept {
        // use adl for copyable weights with a custom swap and unavailable assignment
        std::ranges::swap(a.id, b.id);
        std::ranges::swap(a.g, b.g);
    }
};

}  // namespace graph_search_detail
