#pragma once

#include "containers/dynamic_array.hpp"
#include "directed_graph.hpp"

#include <cassert>
#include <memory>

// let the tree validate and own the comparator so all ids share the same ordering
template <graph_detail::VertexID ID, graph_detail::StoredObject Value,
          graph_detail::ArcWeight<ID> Weight>
DirectedGraph<ID, Value, Weight>::DirectedGraph(comparator_type compare)
    : vertices_(std::move(compare)) {}

template <graph_detail::VertexID ID, graph_detail::StoredObject Value,
          graph_detail::ArcWeight<ID> Weight>
DirectedGraph<ID, Value, Weight>::DirectedGraph(DirectedGraph&& other) noexcept
    : vertices_(std::move(other.vertices_))
    , arc_count_(std::exchange(other.arc_count_, 0)) {}  // the moved-from tree is empty

template <graph_detail::VertexID ID, graph_detail::StoredObject Value,
          graph_detail::ArcWeight<ID> Weight>
DirectedGraph<ID, Value, Weight>& DirectedGraph<ID, Value, Weight>::operator=(DirectedGraph&& other) noexcept {
    if (this != &other) {
        vertices_ = std::move(other.vertices_);
        arc_count_ = std::exchange(other.arc_count_, 0);
    }
    return *this;
}

template <graph_detail::VertexID ID, graph_detail::StoredObject Value,
          graph_detail::ArcWeight<ID> Weight>
template <typename Self>  // explicit object parametr instead of 2 overrides
auto DirectedGraph<ID, Value, Weight>::find_vertex(this Self& self, const ID& id) {
    using vertex_type = std::conditional_t<std::is_const_v<Self>, const Vertex, Vertex>;
    vertex_type* result = nullptr;
    // preserve constness while borrowing the stable address of an AVL value
    self.vertices_.with_value(id, [&](vertex_type& vertex) {
        result = std::addressof(vertex);
    });
    return result;
}

template <graph_detail::VertexID ID, graph_detail::StoredObject Value,
          graph_detail::ArcWeight<ID> Weight>
bool DirectedGraph<ID, Value, Weight>::equivalent_id(const ID& a, const ID& b) const {
    // use the same equivalence as the tree, including user-defined comparators
    const auto& comp = vertices_.key_comp();
    return !comp(a, b) && !comp(b, a);
}

template <graph_detail::VertexID ID, graph_detail::StoredObject Value,
          graph_detail::ArcWeight<ID> Weight>
std::optional<std::size_t> DirectedGraph<ID, Value, Weight>::find_arc_index(const Vertex& vertex, const ID& to) const {
    for (std::size_t i = 0; i < vertex.outgoing.size(); ++i) {
        if (equivalent_id(vertex.outgoing[i].to, to)) {
            return i;
        }
    }
    return std::nullopt;
}

template <graph_detail::VertexID ID, graph_detail::StoredObject Value,
          graph_detail::ArcWeight<ID> Weight>
std::optional<std::size_t> DirectedGraph<ID, Value, Weight>::find_incoming_index(
    const Vertex& vertex, const ID& from) const {
    for (std::size_t i = 0; i < vertex.incoming.size(); ++i) {
        if (equivalent_id(vertex.incoming[i], from)) {
            return i;
        }
    }
    return std::nullopt;
}

template <graph_detail::VertexID ID, graph_detail::StoredObject Value,
          graph_detail::ArcWeight<ID> Weight>
template <typename I, typename V>
    requires std::constructible_from<ID, I&&> && std::constructible_from<Value, V&&>
bool DirectedGraph<ID, Value, Weight>::add_vertex(I&& id, V&& value) {
    // tree insertion normalizes the id and constructs Vertex only after finding a free slot
    return vertices_.insert(std::forward<I>(id), std::forward<V>(value));
}

template <graph_detail::VertexID ID, graph_detail::StoredObject Value,
          graph_detail::ArcWeight<ID> Weight>
template <typename W>
    requires std::constructible_from<Weight, W&&>
bool DirectedGraph<ID, Value, Weight>::add_arc(const ID& from, const ID& to, W&& weight) {
    Vertex* source = find_vertex(from);
    if (!source || find_arc_index(*source, to)) {
        return false;
    }
    Vertex* destination = find_vertex(to);
    if (!destination) {
        return false;
    }

    // store canonical ids from the tree even if the supplied ids are equivalent aliases
    const ID& source_id = vertices_.find_key(from)->get();
    const ID& destination_id = vertices_.find_key(to)->get();

    destination->incoming.emplace_back(source_id);
    try {
        source->outgoing.emplace_back(destination_id, std::forward<W>(weight));
    } catch (...) {
        // roll back the reverse index without allocation or throwing operations
        destination->incoming.pop_back();
        throw;
    }
    ++arc_count_;
    return true;
}

template <graph_detail::VertexID ID, graph_detail::StoredObject Value,
          graph_detail::ArcWeight<ID> Weight>
template <typename Element>
void DirectedGraph<ID, Value, Weight>::erase_unordered(DynamicArray<Element>& elements, std::size_t index) {
    assert(index < elements.size());
    const auto last = elements.size() - 1;
    if (index == last) {
        elements.pop_back();
        return;
    }

    if constexpr (graph_detail::NoThrowSwappable<Element>) {
        // adjacency order is arbitrary, so one exchange is enough
        std::ranges::swap(elements[index], elements[last]);
        elements.pop_back();
    } else {
        // the array can safely rebuild when exchanging elements could throw
        elements.erase(index);
    }
}

template <graph_detail::VertexID ID, graph_detail::StoredObject Value,
          graph_detail::ArcWeight<ID> Weight>
void DirectedGraph<ID, Value, Weight>::erase_connection(
    Vertex& source, std::size_t outgoing_index, Vertex& destination, std::size_t incoming_index) {
    if constexpr (!graph_detail::NoThrowSwappable<ID>) {
        if (incoming_index != destination.incoming.size() - 1) {  // pop_back is noexcept
            // prepare the reverse index if its removal might throw, then commit it by moving the buffer
            DynamicArray<ID> pending = destination.incoming;
            erase_unordered(pending, incoming_index);
            erase_unordered(source.outgoing, outgoing_index);
            destination.incoming = std::move(pending);
            --arc_count_;
            return;
        }
    }

    // remove the potentially throwing outgoing entry first (we have weight there also); the reverse removal is now nonthrowing
    erase_unordered(source.outgoing, outgoing_index);
    erase_unordered(destination.incoming, incoming_index);
    --arc_count_;
}

template <graph_detail::VertexID ID, graph_detail::StoredObject Value,
          graph_detail::ArcWeight<ID> Weight>
bool DirectedGraph<ID, Value, Weight>::remove_arc(const ID& from, const ID& to) {
    Vertex* source = find_vertex(from);
    if (!source) {
        return false;
    }
    const auto outgoing_index = find_arc_index(*source, to);
    if (!outgoing_index) {
        return false;
    }

    // the graph invariant guarantees a destination and a matching reverse entry
    Vertex* destination = find_vertex(to);
    assert(destination);
    const auto incoming_index = find_incoming_index(*destination, from);
    assert(incoming_index);
    erase_connection(*source, *outgoing_index, *destination, *incoming_index);
    return true;
}

template <graph_detail::VertexID ID, graph_detail::StoredObject Value,
          graph_detail::ArcWeight<ID> Weight>
bool DirectedGraph<ID, Value, Weight>::remove_vertex(const ID& id) {
    const auto key = vertices_.find_key(id);
    if (!key) {
        return false;
    }
    // borrow the stable tree key, since the supplied id could refer to an adjacent arc
    const ID& vertex_id = key->get();
    Vertex* vertex = find_vertex(vertex_id);
    assert(vertex);

    // take the last entry each time to avoid searching the removed vertex's own arrays
    while (!vertex->outgoing.empty()) {
        const auto outgoing_index = vertex->outgoing.size() - 1;
        Vertex* destination = find_vertex(vertex->outgoing[outgoing_index].to);
        assert(destination);
        const auto incoming_index = find_incoming_index(*destination, vertex_id);
        assert(incoming_index);
        erase_connection(*vertex, outgoing_index, *destination, *incoming_index);
    }

    // self-loops were already removed from both arrays in the outgoing pass
    while (!vertex->incoming.empty()) {
        const auto incoming_index = vertex->incoming.size() - 1;
        Vertex* source = find_vertex(vertex->incoming[incoming_index]);
        assert(source);
        const auto outgoing_index = find_arc_index(*source, vertex_id);
        assert(outgoing_index);
        erase_connection(*source, *outgoing_index, *vertex, incoming_index);
    }

    // leave the vertex in the tree until all incident arcs are gone, even if a removal fails
    return vertices_.erase(vertex_id);
}

template <graph_detail::VertexID ID, graph_detail::StoredObject Value,
          graph_detail::ArcWeight<ID> Weight>
template <typename W>
    requires std::is_assignable_v<Weight&, W&&>  // weight already exists
bool DirectedGraph<ID, Value, Weight>::set_arc_weight(const ID& from, const ID& to, W&& weight) {
    Vertex* source = find_vertex(from);
    if (!source) {
        return false;
    }
    const auto index = find_arc_index(*source, to);
    if (!index) {
        return false;
    }
    source->outgoing[*index].weight = std::forward<W>(weight);
    return true;
}

template <graph_detail::VertexID ID, graph_detail::StoredObject Value,
          graph_detail::ArcWeight<ID> Weight>
std::optional<std::reference_wrapper<const Value>>
DirectedGraph<ID, Value, Weight>::get_vertex_value(const ID& id) const {
    const Vertex* vertex = find_vertex(id);
    if (vertex) {
        return std::cref(vertex->value);
    }
    return std::nullopt;
}

template <graph_detail::VertexID ID, graph_detail::StoredObject Value,
          graph_detail::ArcWeight<ID> Weight>
std::optional<std::reference_wrapper<Value>>
DirectedGraph<ID, Value, Weight>::get_vertex_value(const ID& id) {
    Vertex* vertex = find_vertex(id);
    if (vertex) {
        return std::ref(vertex->value);
    }
    return std::nullopt;
}

template <graph_detail::VertexID ID, graph_detail::StoredObject Value,
          graph_detail::ArcWeight<ID> Weight>
std::optional<std::reference_wrapper<const Weight>>
DirectedGraph<ID, Value, Weight>::get_arc_weight(const ID& from, const ID& to) const {
    const Vertex* source = find_vertex(from);
    if (!source) {
        return std::nullopt;
    }
    const auto index = find_arc_index(*source, to);
    if (!index) {
        return std::nullopt;
    }
    return std::cref(source->outgoing[*index].weight);
}

template <graph_detail::VertexID ID, graph_detail::StoredObject Value,
          graph_detail::ArcWeight<ID> Weight>
std::size_t DirectedGraph<ID, Value, Weight>::vertex_count() const noexcept {
    return vertices_.size();
}

template <graph_detail::VertexID ID, graph_detail::StoredObject Value,
          graph_detail::ArcWeight<ID> Weight>
std::size_t DirectedGraph<ID, Value, Weight>::arc_count() const noexcept {
    return arc_count_;
}

template <graph_detail::VertexID ID, graph_detail::StoredObject Value,
          graph_detail::ArcWeight<ID> Weight>
bool DirectedGraph<ID, Value, Weight>::empty() const noexcept {
    return vertices_.empty();
}

template <graph_detail::VertexID ID, graph_detail::StoredObject Value,
          graph_detail::ArcWeight<ID> Weight>
void DirectedGraph<ID, Value, Weight>::clear() noexcept {
    vertices_.clear();
    arc_count_ = 0;
}

template <graph_detail::VertexID ID, graph_detail::StoredObject Value,
          graph_detail::ArcWeight<ID> Weight>
bool DirectedGraph<ID, Value, Weight>::contains_vertex(const ID& id) const {
    return vertices_.contains(id);
}

template <graph_detail::VertexID ID, graph_detail::StoredObject Value,
          graph_detail::ArcWeight<ID> Weight>
bool DirectedGraph<ID, Value, Weight>::contains_arc(const ID& from, const ID& to) const {
    const Vertex* source = find_vertex(from);
    return source && find_arc_index(*source, to).has_value();
}

template <graph_detail::VertexID ID, graph_detail::StoredObject Value,
          graph_detail::ArcWeight<ID> Weight>
std::optional<std::size_t> DirectedGraph<ID, Value, Weight>::out_degree(const ID& id) const {
    const Vertex* vertex = find_vertex(id);
    if (vertex) {
        return vertex->outgoing.size();
    }
    return std::nullopt;
}

template <graph_detail::VertexID ID, graph_detail::StoredObject Value,
          graph_detail::ArcWeight<ID> Weight>
std::optional<std::size_t> DirectedGraph<ID, Value, Weight>::in_degree(const ID& id) const {
    const Vertex* vertex = find_vertex(id);
    if (vertex) {
        return vertex->incoming.size();
    }
    return std::nullopt;
}

template <graph_detail::VertexID ID, graph_detail::StoredObject Value,
          graph_detail::ArcWeight<ID> Weight>
template <typename Visitor>
    requires std::invocable<Visitor&, const ID&, const Value&>
void DirectedGraph<ID, Value, Weight>::for_each_vertex(Visitor&& visitor) const {
    vertices_.for_each(TraversalOrder::LKP, [&](const ID& id, const Vertex& vertex) {
        std::invoke(visitor, id, vertex.value);
    });
}

template <graph_detail::VertexID ID, graph_detail::StoredObject Value,
          graph_detail::ArcWeight<ID> Weight>
template <typename Visitor>
    requires std::invocable<Visitor&, const ID&, const Weight&>
bool DirectedGraph<ID, Value, Weight>::for_each_outgoing_arc(const ID& from, Visitor&& visitor) const {
    const Vertex* vertex = find_vertex(from);
    if (!vertex) {
        return false;
    }
    // invoke the same visitor as an lvalue for every arc
    for (std::size_t i = 0; i < vertex->outgoing.size(); ++i) {
        const Arc& arc = vertex->outgoing[i];
        std::invoke(visitor, arc.to, arc.weight);
    }
    return true;
}

template <graph_detail::VertexID ID, graph_detail::StoredObject Value,
          graph_detail::ArcWeight<ID> Weight>
template <typename Visitor>
    requires std::invocable<Visitor&, const ID&, const ID&, const Weight&>
void DirectedGraph<ID, Value, Weight>::for_each_arc(Visitor&& visitor) const {
    vertices_.for_each(TraversalOrder::LKP, [&](const ID& from, const Vertex& vertex) {
        for (std::size_t i = 0; i < vertex.outgoing.size(); ++i) {
            const Arc& arc = vertex.outgoing[i];
            std::invoke(visitor, from, arc.to, arc.weight);
        }
    });
}
