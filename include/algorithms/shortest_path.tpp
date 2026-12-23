#pragma once

#include "graph/directed_graph.hpp"
#include "dictionaries/avl_dict.hpp"

#include <cassert>
#include <stdexcept>

namespace graph_search_detail {

// a requires-expression checks the call signature without evaluating the call.
// a pointer with the right signature can still be null at runtime, so reject it before
// std::invoke would cause undefined behavior. skip the null check for function objects.
template <typename Callable>
void require_callable(const Callable& callable) {
    if constexpr (std::is_pointer_v<Callable> || std::is_member_pointer_v<Callable>) {
        if (callable == nullptr) {
            throw std::invalid_argument("null search callable");
        }
    }
}

}  // namespace graph_search_detail

template <graph_detail::VertexID ID, graph_detail::StoredObject Value,
          graph_detail::ArcWeight<ID> Weight>
template <typename Combine, typename Compare>
    requires (graph_search_detail::SearchWeight<Weight> &&
              graph_search_detail::PathAggregator<Combine, Weight> &&
              heap_detail::HeapComparator<Compare, Weight>)
DirectedGraph<ID, Value, Weight>::search_result_type
DirectedGraph<ID, Value, Weight>::dijkstra(const ID& from, const ID& to, const Weight& zero,
                                         Combine&& combine, Compare compare,
                                         const expansion_observer& observe) const {
    // dijkstra uses its known cost directly and needs no extra aggregation with the neutral weight
    auto priority_of = [](const ID&, const ID&, const Weight& g) noexcept -> const Weight& {
        return g;
    };
    return shortest_path_impl(from, to, zero, combine, compare, priority_of, observe);
}

template <graph_detail::VertexID ID, graph_detail::StoredObject Value,
          graph_detail::ArcWeight<ID> Weight>
template <typename Combine, typename Heuristic, typename Compare>
    requires (graph_search_detail::SearchWeight<Weight> &&
              graph_search_detail::PathAggregator<Combine, Weight> &&
              graph_search_detail::PathHeuristic<Heuristic, ID, Weight> &&
              heap_detail::HeapComparator<Compare, Weight>)
DirectedGraph<ID, Value, Weight>::search_result_type
DirectedGraph<ID, Value, Weight>::a_star(const ID& from, const ID& to, const Weight& zero,
                                       Combine&& combine, Heuristic&& heuristic, Compare compare,
                                         const expansion_observer& observe) const {
    // check the heuristic here because the shared search only sees the priority lambda
    graph_search_detail::require_callable(heuristic);
    // a* differs only in priority: estimate the total cost by extending g with h
    auto priority_of = [&](const ID& vertex, const ID& goal, const Weight& g) -> Weight {
        const Weight h = std::invoke(heuristic, vertex, goal);
        return std::invoke(combine, g, h);
    };
    return shortest_path_impl(from, to, zero, combine, compare, priority_of, observe);
}

template <graph_detail::VertexID ID, graph_detail::StoredObject Value,
          graph_detail::ArcWeight<ID> Weight>
template <typename Combine, typename Better, typename PriorityOf>
struct DirectedGraph<ID, Value, Weight>::SearchContext {
    using record_type = graph_search_detail::SearchRecord<ID, Weight>;
    using state_type = graph_search_detail::SearchState<ID, Weight>;

    // own the mutable state of one search and borrow its goal and operations until it returns
    AvlDict<ID, record_type> records;
    PriorityQueue<state_type, Weight, Better> open;
    const ID& goal;
    Combine& combine;
    const Better& better;
    PriorityOf& priority_of;
    SearchStatistics statistics{};
};

template <graph_detail::VertexID ID, graph_detail::StoredObject Value,
          graph_detail::ArcWeight<ID> Weight>
template <typename Combine, typename Compare, typename PriorityOf>
DirectedGraph<ID, Value, Weight>::search_result_type  // "аггрегатор, компаратор и функция вычисления приоритета" - last 3
DirectedGraph<ID, Value, Weight>::shortest_path_impl(const ID& from, const ID& to, const Weight& zero,
                                                   Combine& combine, const Compare& compare,
                                                   PriorityOf& priority_of,
                                                   const expansion_observer& observe) const {
    graph_search_detail::require_callable(combine);
    graph_search_detail::require_callable(compare);

    // use canonical keys to keep endpoint aliases consistent with outgoing arcs and the dictionary
    const auto from_key = vertices_.find_key(from);
    const auto to_key = vertices_.find_key(to);
    if (!from_key || !to_key) {
        throw std::out_of_range("search endpoint does not exist");
    }
    const ID& start = from_key->get();
    const ID& goal = to_key->get();

    // the queue and relaxation share one comparator instance, even for stateful or move-only comparisons
    auto better = [&compare](const Weight& a, const Weight& b) noexcept -> bool {
        return std::invoke(compare, a, b);
    };

    using context_type = SearchContext<Combine, decltype(better), PriorityOf>;
    using record_type = typename context_type::record_type;
    using state_type = typename context_type::state_type;

    // use the graph's id equivalence for every dictionary lookup, including endpoint aliases
    context_type context{
        .records = AvlDict<ID, record_type>(vertices_.key_comp()),
        .open = PriorityQueue<state_type, Weight, decltype(better)>(Weight(zero), better),
        .goal = goal,
        .combine = combine,
        .better = better,
        .priority_of = priority_of
    };

    // the start has the user-supplied neutral cost; missing records represent undiscovered vertices
    context.records.insert(start, record_type{Weight(zero), std::nullopt});
    context.open.enqueue(state_type{std::cref(start), Weight(zero)},
                         std::invoke(priority_of, start, goal, zero));
    ++context.statistics.queue_pushes;

    while (!context.open.empty()) {
        state_type current = context.open.dequeue();
        ++context.statistics.queue_pops;
        const ID& id = current.id.get();

        const auto best = context.records.find(id);
        assert(best);  // every queued vertex has a record by the time we pop it
        // lazy duplicates keep their original costs; skip an entry if a strictly better path was found later
        if (better(best->get().g, current.g)) {
            ++context.statistics.stale_pops;
            continue;
        }

        // only terminate when a current entry for the goal is extracted, before expanding its arcs
        if (equivalent_id(id, goal)) {
            return restore_path(context, zero);
        }

        ++context.statistics.expanded_vertices;
        // skip stale entries and the goal exactly as the expansion counter does
        if (observe) {
            observe(id);
        }
        for_each_outgoing_arc(id, [&](const ID& neighbor, const Weight& weight) {
            relax_arc(context, current, neighbor, weight);
        });
    }

    // unreachable goals still return the work performed; the local search state is discarded on exit
    return {std::nullopt, context.statistics};
}

template <graph_detail::VertexID ID, graph_detail::StoredObject Value,
          graph_detail::ArcWeight<ID> Weight>
template <typename Context>
void DirectedGraph<ID, Value, Weight>::relax_arc(Context& context, const typename Context::state_type& current,
                                                const ID& neighbor, const Weight& weight) {
    using state_type = typename Context::state_type;
    using record_type = typename Context::record_type;

    ++context.statistics.examined_arcs;

    // the caller defines cost aggregation and guarantees valid, order-preserving extensions
    Weight candidate = std::invoke(context.combine, current.g, weight);
    const auto previous = context.records.find(neighbor);

    // equivalent costs are not improvements; this also prevents requeueing zero-cost cycles
    if (previous && !context.better(candidate, previous->get().g)) {
        return;
    }

    // enqueue a snapshot instead of updating an existing heap entry; an improved vertex may reopen
    context.open.enqueue(state_type{std::cref(neighbor), Weight(candidate)},
                         std::invoke(context.priority_of, neighbor, context.goal, std::as_const(candidate)));
    ++context.statistics.queue_pushes;

    // copy the wrapper so the record still refers to the graph id after current is destroyed
    if (previous) {
        context.records.with_value(neighbor, [&](record_type& record) {
            // swap the new cost into the dictionary, supporting weights without assignment
            std::ranges::swap(record.g, candidate);
            record.predecessor = current.id;
        });
    } else {
        context.records.insert(neighbor,
                               record_type{Weight(std::move_if_noexcept(candidate)), current.id});
    }
    ++context.statistics.successful_relaxations;
}

template <graph_detail::VertexID ID, graph_detail::StoredObject Value,
          graph_detail::ArcWeight<ID> Weight>
template <typename Context>
DirectedGraph<ID, Value, Weight>::search_result_type
DirectedGraph<ID, Value, Weight>::restore_path(const Context& context, const Weight& zero) const {
    using graph_search_detail::IDRef;
    using graph_search_detail::OptionalIDRef;

    // predecessors lead from the goal to the start, and the path length is unknown.
    // collect borrowed references in one pass so growing the buffer never copies an id
    // and we do not need a second walk through the avl dictionary to fill the result.
    DynamicArray<IDRef<ID>> reverse_path;
    OptionalIDRef<ID> vertex_id = std::cref(context.goal);
    while (vertex_id) {
        reverse_path.push_back(*vertex_id);  // only the traversal can run out of predecessors
        const auto record = context.records.find(vertex_id->get());
        assert(record);
        vertex_id = record->get().predecessor;
    }

    // reserve allocates storage without constructing ids. append in forward order so
    // each id is copy-constructed once, even if it cannot be assigned or swapped.
    // the result owns these copies and remains valid after the graph is destroyed.
    DynamicArray<ID> path;
    path.reserve(reverse_path.size());
    Weight cost(zero);
    for (std::size_t i = reverse_path.size(); i > 0; --i) {
        const ID& id = reverse_path[i - 1].get();
        path.push_back(id);
        // a reopened predecessor may yield an equivalent cost with a different Weight value
        // aggregate the actual reconstructed path so its cost matches the returned ids
        if (i != reverse_path.size()) {
            const auto weight = get_arc_weight(reverse_path[i].get(), id);
            assert(weight);
            Weight next = std::invoke(context.combine, std::as_const(cost), weight->get());
            std::ranges::swap(cost, next);
        }
    }
    return {std::optional<path_result_type>(std::in_place, std::move(path), cost),
            context.statistics};
}
