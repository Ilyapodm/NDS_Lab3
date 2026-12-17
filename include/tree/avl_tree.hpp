#pragma once

#include "node.hpp"
#include "traversal_order.hpp"

#include <concepts>
#include <cstddef>
#include <functional>
#include <memory>
#include <optional>
#include <type_traits>

template <typename Key, typename Value>
class AVLTree {
    static_assert(std::is_object_v<Key> && std::is_object_v<Value>,
                  "AVLTree stores object types, not reference, void or function types");
    // or we can't guarantee that 'clear' will work properly
    static_assert(std::is_nothrow_destructible_v<Key> && std::is_nothrow_destructible_v<Value>,
                  "AVLTree requires nonthrowing key and value destructors");

    static constexpr bool copyable = std::is_copy_constructible_v<Key>
                                  && std::is_copy_constructible_v<Value>;
    static constexpr bool empty_value = std::is_same_v<Value, avl_detail::Empty>;

public:
    using key_type = Key;
    using mapped_type = Value;
    using comparator_type = std::function<bool(const Key&, const Key&)>;
    using find_result = std::optional<std::reference_wrapper<const Value>>;
    using find_key_result = std::optional<std::reference_wrapper<const Key>>;

    AVLTree() requires avl_detail::DefaultOrdered<Key>;  // need < for key for default std::less comparator
    explicit AVLTree(comparator_type comp);
    AVLTree(const AVLTree& other) requires (copyable);
    // The supplied comparator must define the source tree's order and equivalence.
    AVLTree(const AVLTree& other, comparator_type comp) requires (copyable);
    AVLTree(AVLTree&& other) noexcept;
    AVLTree& operator=(const AVLTree& other) requires copyable;
    AVLTree& operator=(AVLTree&& other) noexcept;

    // Recovery after a move only; replacing an installed comparator is forbidden.
    void set_comparator(comparator_type comp);
    const comparator_type& key_comp() const noexcept;

    template <typename K, typename V>
        requires std::constructible_from<Key, K&&>  // is_constructible_v + destructible
              && std::constructible_from<Value, V&&>
    bool insert(K&& key, V&& value);
    bool erase(const Key& key);

    // Inserts and rotations preserve references; erasing invalidates only that entry.
    find_result find(const Key& key) const;
    find_key_result find_key(const Key& key) const;
    bool contains(const Key& key) const;
    AVLTree get_subtree(const Key& key) const requires copyable;

    std::size_t size() const noexcept;
    bool empty() const noexcept;
    void clear() noexcept;

    template <typename Self, typename Action>
        requires std::same_as<std::remove_cv_t<Self>, AVLTree>
              && std::invocable<Action&,
                   std::conditional_t<std::is_const_v<Self>, const Value&, Value&>>
    // The action may modify Value, but must not end or replace its lifetime.
    bool with_value(this Self& self, const Key& key, Action&& action);

    template <typename Predicate> requires std::predicate<Predicate&, const Key&, const Value&>
    bool all_of(Predicate&& predicate) const;

    // Visitors must not structurally modify this tree through another reference.
    template <typename Visitor> requires std::invocable<Visitor&, const Key&, const Value&>
    void for_each(TraversalOrder order, Visitor&& visitor) const;

    template <typename Visitor> requires std::invocable<Visitor&, const Key&, const Value&>
    void for_each_bfs(Visitor&& visitor) const;

    template <typename Visitor> requires std::invocable<Visitor&, const Key&, const Value&>
    void for_each_range(const Key& lower, const Key& upper, Visitor&& visitor) const;

    template <typename Mapper>
        requires std::is_copy_constructible_v<Key>
              && (std::is_move_constructible_v<Value> || std::is_copy_constructible_v<Value>)
              && std::invocable<Mapper&, const Key&, const Value&>
              && std::same_as<std::invoke_result_t<Mapper&, const Key&, const Value&>, Value>
    AVLTree map(Mapper&& mapper) const;

    template <typename Predicate>
        requires std::is_copy_constructible_v<Key> && std::is_copy_constructible_v<Value>
              && std::predicate<Predicate&, const Key&, const Value&>
    AVLTree where(Predicate&& predicate) const;

    template <typename Accumulator, typename Reducer>
        requires std::invocable<Reducer&, Accumulator&&, const Key&, const Value&>
              && std::assignable_from<Accumulator&,
                   std::invoke_result_t<Reducer&, Accumulator&&, const Key&, const Value&>>
    Accumulator reduce(Accumulator initial, Reducer&& reducer,
                       TraversalOrder order = TraversalOrder::LKP) const;

private:
    using node_type = Node<Key, Value>;
    using node_link = std::unique_ptr<node_type>;
    using key_bound = std::optional<std::reference_wrapper<const Key>>;

    comparator_type comp_;
    node_link root_;
    std::size_t size_ = 0;

    void require_comparator() const;
    AVLTree empty_like() const;
    void swap_state(AVLTree& other) noexcept;
    static node_link clone(const node_link& link) requires copyable;
    static std::size_t count_nodes(const node_link& link) noexcept;

    static std::size_t height(const node_link& link) noexcept;
    static int balance_factor(const node_type& node) noexcept;
    static void update_height(node_type& node) noexcept;
    static void rotate_left(node_link& link) noexcept;
    static void rotate_right(node_link& link) noexcept;
    static void rebalance(node_link& link) noexcept;
    static node_link detach_min(node_link& link) noexcept;

    const node_link& find_link(const Key& key) const;
    const node_link& find_link_impl(const node_link& link, const Key& key) const;
    template <typename K, typename V>
    bool insert_impl(node_link& link, const Key& lookup_key, K&& key, V&& value);
    bool erase_impl(node_link& link, const Key& key);

    static void validate_order(TraversalOrder order);
    template <typename Visitor>
    static void traverse_impl(const node_link& link, TraversalOrder order, Visitor& visitor);
    template <typename Predicate>
    static bool all_of_impl(const node_link& link, Predicate& predicate);
    template <typename Visitor>
    void range_impl(const node_link& link, const Key& lower, const Key& upper,
                    Visitor& visitor) const;
    template <typename Mapper>
    static node_link map_impl(const node_link& link, Mapper& mapper);
};

#include "avl_tree.tpp"
