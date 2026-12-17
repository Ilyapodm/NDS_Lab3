#pragma once

#include "tree/avl_tree.hpp"
#include "containers/dynamic_array.hpp"

#include <concepts>
#include <functional>
#include <type_traits>

template <typename ID, typename Value, typename Weight>
class DirectedGraph {
public:

    template <typename I, typename V>
        requires std::constructible_from<ID, I&&> 
            && std::constructible_from<Value, V>
    bool add_vertex(I&& id, V&& value);

    bool remove_vertex(const ID& id);

    template <typename W>
    bool add_arc(const ID& from, const ID& to, W&& weight);
    // check if 'from' exist, 'to' exists and they don't have the arc

    bool remove_arc(const ID& from, const ID& to);  // optimization for unsorted array: swap with 

    template <typename W>
    bool set_arc_weight(const ID& from, const ID& to, W&& weight);

    std::optional<std::reference_wrapper<const Value>> get_vertex_value(const ID& id) const;
    std::optional<std::reference_wrapper<Value>> get_vertex_value(const ID& id);  // insted of with_value

    std::optional<std::reference_wrapper<const Weight>> get_weight(const ID& from, const ID& to) const;
    std::optional<std::reference_wrapper<Weight>> get_weight(const ID& from, const ID& to);

    


private:
    struct Edge {
        ID to;
        Weight weight;
    };

    struct Vertex {
        Value value;
        DynamicArray<Edge> outgoing;
    };

    AVLTree<ID, Vertex> vertices_;
};
