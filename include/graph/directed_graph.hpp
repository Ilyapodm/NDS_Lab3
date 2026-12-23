#pragma once

#include "algorithms/shortest_path.hpp"
#include "containers/dynamic_array.hpp"
#include "tree/avl_tree.hpp"

#include <concepts>
#include <cstddef>
#include <functional>
#include <optional>
#include <type_traits>
#include <utility>

namespace graph_detail {

template <typename T>
concept StoredObject = std::is_object_v<T> &&
    !std::is_array_v<T> &&
    !std::is_const_v<T> &&
    !std::is_volatile_v<T> &&
    std::destructible<T>;  // + non throwing destructor

// each arc stores endpoint ids independently of the tree nodes + incoming & outcoming, so copies
template <typename T>
concept VertexID = StoredObject<T> && std::is_copy_constructible_v<T>;

// the complete arc must be copyable or movable without throwing for array relocation
template <typename Weight, typename ID>
concept ArcWeight = StoredObject<Weight> && VertexID<ID> &&
    (std::is_copy_constructible_v<Weight> ||  // the copyability of the ID is already ensured by the VertexID concept
     (std::is_nothrow_move_constructible_v<ID> && std::is_nothrow_move_constructible_v<Weight>));

template <typename T>
concept NoThrowSwappable = requires(T& a, T& b) {
    { std::ranges::swap(a, b) } noexcept;
};

}  // namespace graph_detail

template <graph_detail::VertexID ID, graph_detail::StoredObject Value,
          graph_detail::ArcWeight<ID> Weight>
class DirectedGraph {
    struct Arc {
        ID to;
        Weight weight;

        template <typename W>
            requires std::constructible_from<Weight, W&&>
        Arc(const ID& to, W&& weight) : to(to), weight(std::forward<W>(weight)) {}

        // allow swap-and-pop even when individual fields use custom swaps
        friend void swap(Arc& a, Arc& b) noexcept
            requires (graph_detail::NoThrowSwappable<ID> && graph_detail::NoThrowSwappable<Weight>) {
            std::ranges::swap(a.to, b.to);
            std::ranges::swap(a.weight, b.weight);
        }
    };

    struct Vertex {
        Value value;
        DynamicArray<Arc> outgoing;
        DynamicArray<ID> incoming;  // one source id for each incoming arc; its weight lives at the source

        // construct the value inside the tree node, without requiring a movable vertex
        // exclude Vertex itself: for a non-const Vertex lvalue, the forwarding constructor
        // could beat the copy constructor if Value accepts arbitrary argument types
        template <typename V>
            requires (!std::same_as<std::remove_cvref_t<V>, Vertex> && std::constructible_from<Value, V&&>)
        explicit Vertex(V&& value) : value(std::forward<V>(value)) {}
    };

    using tree_type = AVLTree<ID, Vertex>;

public:
    using id_type = ID;
    using value_type = Value;
    using weight_type = Weight;
    using comparator_type = typename tree_type::comparator_type;
    using path_result_type = PathResult<ID, Weight>;
    using search_result_type = SearchResult<ID, Weight>;
    // called synchronously once per expansion, including reopens. the id belongs to the graph.
    using expansion_observer = std::function<void(const ID&)>;

    DirectedGraph() requires std::default_initializable<tree_type> = default;  // if ID has default order (<)
    // prevent implicit conversion from a comparator to a graph
    explicit DirectedGraph(comparator_type compare);

    DirectedGraph(const DirectedGraph&) requires std::is_copy_constructible_v<tree_type> = default;  // if ID, Vertex are copyable
    DirectedGraph& operator=(const DirectedGraph&) requires std::is_copy_assignable_v<tree_type> = default;
    DirectedGraph(DirectedGraph&& other) noexcept;
    DirectedGraph& operator=(DirectedGraph&& other) noexcept;

    template <typename I, typename V>
        requires std::constructible_from<ID, I&&> && std::constructible_from<Value, V&&>
    bool add_vertex(I&& id, V&& value);

    bool remove_vertex(const ID& id);

    template <typename W>
        requires std::constructible_from<Weight, W&&>
    bool add_arc(const ID& from, const ID& to, W&& weight);

    bool remove_arc(const ID& from, const ID& to);

    template <typename W>
        requires std::is_assignable_v<Weight&, W&&>
    bool set_arc_weight(const ID& from, const ID& to, W&& weight);

    // references borrow storage from the graph and may be invalidated by changes to it
    [[nodiscard]] std::optional<std::reference_wrapper<const Value>> get_vertex_value(const ID& id) const;
    [[nodiscard]] std::optional<std::reference_wrapper<Value>> get_vertex_value(const ID& id);
    [[nodiscard]] std::optional<std::reference_wrapper<const Weight>> get_arc_weight(
        const ID& from, const ID& to) const;
    // keep the original weight accessor available
    [[nodiscard]] std::optional<std::reference_wrapper<const Weight>> get_weight(
        const ID& from, const ID& to) const {
        return get_arc_weight(from, to);
    }

    [[nodiscard]] std::size_t vertex_count() const noexcept;
    [[nodiscard]] std::size_t arc_count() const noexcept;
    [[nodiscard]] bool empty() const noexcept;
    void clear() noexcept;

    [[nodiscard]] bool contains_vertex(const ID& id) const;
    [[nodiscard]] bool contains_arc(const ID& from, const ID& to) const;
    [[nodiscard]] std::optional<std::size_t> out_degree(const ID& id) const;
    [[nodiscard]] std::optional<std::size_t> in_degree(const ID& id) const;

    // visitors must preserve the graph structure during traversal
    template <typename Visitor>
        requires std::invocable<Visitor&, const ID&, const Value&>
    void for_each_vertex(Visitor&& visitor) const;

    template <typename Visitor>
        requires std::invocable<Visitor&, const ID&, const Weight&>
    bool for_each_outgoing_arc(const ID& from, Visitor&& visitor) const;

    template <typename Visitor>
        requires std::invocable<Visitor&, const ID&, const ID&, const Weight&>
    void for_each_arc(Visitor&& visitor) const;

    // the caller supplies a neutral cost and an order-preserving aggregation that never
    // improves a path by extending it; valid weights and overflow are the caller's responsibility
    // search callables must preserve graph storage and return consistent costs and comparisons
    template <typename Combine, typename Compare = std::less<>>
        requires (graph_search_detail::SearchWeight<Weight> &&
                  graph_search_detail::PathAggregator<Combine, Weight> &&
                  heap_detail::HeapComparator<Compare, Weight>)
    [[nodiscard]] search_result_type dijkstra(const ID& from, const ID& to, const Weight& zero,
                                              Combine&& combine, Compare compare = Compare{},
                                              const expansion_observer& observe = {}) const;

    // the combined priority estimates the total cost from below, and the heuristic is neutral at the goal
    template <typename Combine, typename Heuristic, typename Compare = std::less<>>
        requires (graph_search_detail::SearchWeight<Weight> &&
                  graph_search_detail::PathAggregator<Combine, Weight> &&
                  graph_search_detail::PathHeuristic<Heuristic, ID, Weight> &&
                  heap_detail::HeapComparator<Compare, Weight>)
    [[nodiscard]] search_result_type a_star(const ID& from, const ID& to, const Weight& zero,
                                            Combine&& combine, Heuristic&& heuristic,
                                            Compare compare = Compare{},
                                            const expansion_observer& observe = {}) const;

private:
    tree_type vertices_;
    std::size_t arc_count_ = 0;

    template <typename Self>
    auto find_vertex(this Self& self, const ID& id);

    bool equivalent_id(const ID& a, const ID& b) const;
    std::optional<std::size_t> find_arc_index(const Vertex& vertex, const ID& to) const;
    std::optional<std::size_t> find_incoming_index(const Vertex& vertex, const ID& from) const;

    template <typename Element>
    static void erase_unordered(DynamicArray<Element>& elements, std::size_t index);

    void erase_connection(Vertex& source, std::size_t outgoing_index,
                          Vertex& destination, std::size_t incoming_index);

    // instantiate the search containers only for weights supported by the priority queue
    template <typename Combine, typename Better, typename PriorityOf>
    struct SearchContext;

    template <typename Context>
    static void relax_arc(Context& context, const typename Context::state_type& current,
                          const ID& neighbor, const Weight& weight);

    template <typename Context>
    search_result_type restore_path(const Context& context, const Weight& zero) const;

    template <typename Combine, typename Compare, typename PriorityOf>
    search_result_type shortest_path_impl(const ID& from, const ID& to, const Weight& zero,
                                         Combine& combine, const Compare& compare,
                                         PriorityOf& priority_of, const expansion_observer& observe) const;
};

#include "directed_graph.tpp"
#include "algorithms/shortest_path.tpp"
