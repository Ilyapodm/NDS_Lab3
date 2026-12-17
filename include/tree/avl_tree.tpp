#pragma once

#include "avl_tree.hpp"
#include "containers/queue.hpp"

#include <algorithm>
#include <stdexcept>
#include <utility>

template <typename Key, typename Value>
AVLTree<Key, Value>::AVLTree() requires avl_detail::DefaultOrdered<Key>
    : AVLTree(comparator_type{std::less<Key>{}}) {}

template <typename Key, typename Value>
AVLTree<Key, Value>::AVLTree(comparator_type comp) : comp_(std::move(comp)) {
    if (!comp_) {
        throw std::invalid_argument("empty comparator");
    }
}

template <typename Key, typename Value>
AVLTree<Key, Value>::AVLTree(const AVLTree& other) requires (copyable)
    : comp_(other.comp_), root_(clone(other.root_)), size_(other.size_) {}

// for Set in uniou_with
template <typename Key, typename Value>
AVLTree<Key, Value>::AVLTree(const AVLTree& other, comparator_type comp) requires (copyable)
    : AVLTree(std::move(comp)) {
    root_ = clone(other.root_);
    size_ = other.size_;
}

template <typename Key, typename Value>
AVLTree<Key, Value>::AVLTree(AVLTree&& other) noexcept
    : comp_(std::move(other.comp_))
    , root_(std::move(other.root_))
    , size_(std::exchange(other.size_, 0)) {
    // A moved std::function has unspecified contents; enforce our empty-source contract.
    other.comp_ = nullptr;
}

template <typename Key, typename Value>
AVLTree<Key, Value>& AVLTree<Key, Value>::operator=(const AVLTree& other) requires copyable {
    if (this != &other) {
        AVLTree copy(other);
        swap_state(copy);
    }
    return *this;
}

template <typename Key, typename Value>
AVLTree<Key, Value>& AVLTree<Key, Value>::operator=(AVLTree&& other) noexcept {
    if (this != &other) {
        // Swap matching comparator/root pairs without copying either comparator.
        swap_state(other);
        other.clear();
        other.comp_ = nullptr;
    }
    return *this;
}

template <typename Key, typename Value>
void AVLTree<Key, Value>::swap_state(AVLTree& other) noexcept {
    comp_.swap(other.comp_);
    root_.swap(other.root_);
    std::swap(size_, other.size_);
}

template <typename Key, typename Value>
void AVLTree<Key, Value>::require_comparator() const {
    if (!comp_) {
        throw std::logic_error("container has no comparator; call set_comparator after moving");
    }
}

template <typename Key, typename Value>
void AVLTree<Key, Value>::set_comparator(comparator_type comp) {
    if (comp_) {
        throw std::logic_error("comparator is already installed");
    }
    if (!comp) {
        throw std::invalid_argument("empty comparator");
    }
    comp_.swap(comp);
}

template <typename Key, typename Value>
const typename AVLTree<Key, Value>::comparator_type&
AVLTree<Key, Value>::key_comp() const noexcept {
    return comp_;
}

template <typename Key, typename Value>
AVLTree<Key, Value> AVLTree<Key, Value>::empty_like() const {
    require_comparator();
    return AVLTree(comp_);
}

template <typename Key, typename Value>
typename AVLTree<Key, Value>::node_link
AVLTree<Key, Value>::clone(const node_link& link) requires copyable {
    if (!link) {
        return nullptr;
    }
    const node_type& node = *link;
    auto copy = std::make_unique<node_type>(node.key, node.value);
    copy->left = clone(node.left);
    copy->right = clone(node.right);
    copy->height = node.height;
    return copy;
}

template <typename Key, typename Value>
std::size_t AVLTree<Key, Value>::count_nodes(const node_link& link) noexcept {
    return link ? 1 + count_nodes(link->left) + count_nodes(link->right) : 0;
}

template <typename Key, typename Value>
template <typename K, typename V>
    requires std::constructible_from<Key, K&&>
          && std::constructible_from<Value, V&&>
bool AVLTree<Key, Value>::insert(K&& key, V&& value) {
    require_comparator();
    // std::remove_cvref_t - removes &, &&, const, volatile; we get a pure type
    if constexpr (!std::same_as<std::remove_cvref_t<K>, std::remove_cv_t<Key>>
                  || !std::convertible_to<K&, const Key&>) {
        // Convert exactly once: lvalue/rvalue conversions may produce different keys.
        // Normalization may consume the argument even on a duplicate.
        Key normalized(std::forward<K>(key));
        return insert(std::move_if_noexcept(normalized), std::forward<V>(value));
    } else {
        // For an actual Key, borrow it for lookup and move only when a slot is found.
        const Key& lookup_key = key;
        if (!insert_impl(root_, lookup_key, std::forward<K>(key), std::forward<V>(value))) {
            return false;
        }
        ++size_;
        return true;
    }
}

template <typename Key, typename Value>
template <typename K, typename V>
bool AVLTree<Key, Value>::insert_impl(node_link& link, const Key& lookup_key, K&& key, V&& value) {
    if (!link) {
        // finish allocation and both constructions before publishing the new link
        link = std::make_unique<node_type>(std::forward<K>(key), std::forward<V>(value));
        return true;
    }
    if (comp_(lookup_key, link->key)) {
        if (!insert_impl(link->left, lookup_key, std::forward<K>(key), std::forward<V>(value))) {
            return false;
        }
    } else if (comp_(link->key, lookup_key)) {
        if (!insert_impl(link->right, lookup_key, std::forward<K>(key), std::forward<V>(value))) {
            return false;
        }
    } else {
        return false;
    }

    rebalance(link);
    return true;
}

template <typename Key, typename Value>
bool AVLTree<Key, Value>::erase(const Key& key) {
    require_comparator();
    if (!erase_impl(root_, key)) {
        return false;
    }
    --size_;
    return true;
}

template <typename Key, typename Value>
bool AVLTree<Key, Value>::erase_impl(node_link& link, const Key& key) {
    if (!link) {
        return false;
    }
    if (comp_(key, link->key)) {
        if (!erase_impl(link->left, key)) {
            return false;
        }
    } else if (comp_(link->key, key)) {
        if (!erase_impl(link->right, key)) {
            return false;
        }
    } else {
        auto removed = std::move(link);

        // only one child
        if (!removed->left) {
            link = std::move(removed->right);
            return true;
        }
        if (!removed->right) {
            link = std::move(removed->left);
            return true;
        }
        // Transplant the successor node: Key/Value need neither assignment nor moves,
        // and references to every surviving node retain their addresses.
        auto successor = detach_min(removed->right);
        successor->left = std::move(removed->left);
        successor->right = std::move(removed->right);
        link = std::move(successor);
    }
    rebalance(link);
    return true;
}

template <typename Key, typename Value>
const typename AVLTree<Key, Value>::node_link&
AVLTree<Key, Value>::find_link(const Key& key) const {
    return find_link_impl(root_, key);
}

template <typename Key, typename Value>
const typename AVLTree<Key, Value>::node_link&
AVLTree<Key, Value>::find_link_impl(const node_link& link, const Key& key) const {
    // Return an existing owning link by reference, including an empty child link.
    if (!link) {
        return link;
    }
    const node_type& node = *link;
    if (comp_(key, node.key)) {
        return find_link_impl(node.left, key);
    }
    if (comp_(node.key, key)) {
        return find_link_impl(node.right, key);
    }
    return link;
}

template <typename Key, typename Value>
typename AVLTree<Key, Value>::find_result AVLTree<Key, Value>::find(const Key& key) const {
    require_comparator();
    const auto& link = find_link(key);
    return link ? find_result{std::cref(link->value)} : std::nullopt;
}

template <typename Key, typename Value>
typename AVLTree<Key, Value>::find_key_result
AVLTree<Key, Value>::find_key(const Key& key) const {
    require_comparator();
    const auto& link = find_link(key);
    return link ? find_key_result{std::cref(link->key)} : std::nullopt;
}

template <typename Key, typename Value>
bool AVLTree<Key, Value>::contains(const Key& key) const {
    require_comparator();
    return static_cast<bool>(find_link(key));
}

template <typename Key, typename Value>
template <typename Self, typename Action>
    requires std::same_as<std::remove_cv_t<Self>, AVLTree<Key, Value>>  // Match this exact specialization after removing cv qualifiers.
          && std::invocable<Action&,
               std::conditional_t<std::is_const_v<Self>, const Value&, Value&>>  // set the Value to const or not depending on constance of AVLTree
bool AVLTree<Key, Value>::with_value(this Self& self, const Key& key, Action&& action) {
    // C++ 23 wtf are you doing
    // Deduce constness from the object instead of probing both overloads: checking a
    // mutable generic lambda against const Value can itself instantiate an invalid body.
    self.require_comparator();
    const auto& link = self.find_link(key);
    if (!link) {
        return false;
    }
    using value_reference = std::conditional_t<std::is_const_v<Self>, const Value&, Value&>;  // Select a reference type at compile time.
    std::invoke(action, static_cast<value_reference>(link->value));
    return true;
}

template <typename Key, typename Value>
std::size_t AVLTree<Key, Value>::size() const noexcept {
    return size_;
}

template <typename Key, typename Value>
bool AVLTree<Key, Value>::empty() const noexcept {
    return size_ == 0;
}

template <typename Key, typename Value>
void AVLTree<Key, Value>::clear() noexcept {
    root_.reset();
    size_ = 0;
}

template <typename Key, typename Value>
std::size_t AVLTree<Key, Value>::height(const node_link& link) noexcept {
    return link ? link->height : 0;
}

template <typename Key, typename Value>
int AVLTree<Key, Value>::balance_factor(const node_type& node) noexcept {
    return static_cast<int>(height(node.left)) - static_cast<int>(height(node.right));
}

template <typename Key, typename Value>
void AVLTree<Key, Value>::update_height(node_type& node) noexcept {
    node.height = 1 + std::max(height(node.left), height(node.right));
}

template <typename Key, typename Value>
void AVLTree<Key, Value>::rotate_left(node_link& link) noexcept {
    auto root = std::move(link->right);
    link->right = std::move(root->left);
    update_height(*link);
    root->left = std::move(link);
    update_height(*root);
    link = std::move(root);
}

template <typename Key, typename Value>
void AVLTree<Key, Value>::rotate_right(node_link& link) noexcept {
    auto root = std::move(link->left);
    link->left = std::move(root->right);
    update_height(*link);
    root->right = std::move(link);
    update_height(*root);
    link = std::move(root);
}

template <typename Key, typename Value>
void AVLTree<Key, Value>::rebalance(node_link& link) noexcept {
    update_height(*link);
    const int balance = balance_factor(*link);
    if (balance > 1) {
        if (balance_factor(*link->left) < 0) {
            rotate_left(link->left);
        }
        rotate_right(link);
    } else if (balance < -1) {
        if (balance_factor(*link->right) > 0) {
            rotate_right(link->right);
        }
        rotate_left(link);
    }
}

template <typename Key, typename Value>
typename AVLTree<Key, Value>::node_link AVLTree<Key, Value>::detach_min(node_link& link) noexcept {
    if (!link->left) {
        auto node = std::move(link);
        link = std::move(node->right);
        return node;
    }
    auto node = detach_min(link->left);
    rebalance(link);
    return node;
}

template <typename Key, typename Value>
void AVLTree<Key, Value>::validate_order(TraversalOrder order) {
    switch (order) {
    case TraversalOrder::KLP: case TraversalOrder::KPL:
    case TraversalOrder::LPK: case TraversalOrder::LKP:
    case TraversalOrder::PLK: case TraversalOrder::PKL:
        return;
    }
    throw std::invalid_argument("invalid traversal order");
}

template <typename Key, typename Value>
template <typename Visitor> requires std::invocable<Visitor&, const Key&, const Value&>
void AVLTree<Key, Value>::for_each(TraversalOrder order, Visitor&& visitor) const {
    validate_order(order);
    traverse_impl(root_, order, visitor);
}

template <typename Key, typename Value>
template <typename Visitor>
void AVLTree<Key, Value>::traverse_impl(
    const node_link& link, TraversalOrder order, Visitor& visitor) {
    if (!link) {
        return;
    }

    const node_type& node = *link;

    const bool left_first = order == TraversalOrder::KLP || order == TraversalOrder::LKP || order == TraversalOrder::LPK;

    const auto& first = left_first ? node.left : node.right;
    const auto& second = left_first ? node.right : node.left;

    if (order == TraversalOrder::KLP || order == TraversalOrder::KPL) {
        std::invoke(visitor, node.key, node.value);
    }
    traverse_impl(first, order, visitor);
    if (order == TraversalOrder::LKP || order == TraversalOrder::PKL) {
        std::invoke(visitor, node.key, node.value);
    }
    traverse_impl(second, order, visitor);
    if (order == TraversalOrder::LPK || order == TraversalOrder::PLK) {
        std::invoke(visitor, node.key, node.value);
    }
}

template <typename Key, typename Value>
template <typename Visitor> requires std::invocable<Visitor&, const Key&, const Value&>
void AVLTree<Key, Value>::for_each_bfs(Visitor&& visitor) const {
    Queue<std::reference_wrapper<const node_type>> pending;
    if (root_) {
        pending.push(std::cref(*root_));
    }
    while (!pending.empty()) {
        const node_type& node = pending.front().get();
        pending.pop();
        std::invoke(visitor, node.key, node.value);
        if (node.left) {
            pending.push(std::cref(*node.left));
        }
        if (node.right) {
            pending.push(std::cref(*node.right));
        }
    }
}

template <typename Key, typename Value>
template <typename Predicate> requires std::predicate<Predicate&, const Key&, const Value&>  // can be called and return interpred like a bool
bool AVLTree<Key, Value>::all_of(Predicate&& predicate) const {
    return all_of_impl(root_, predicate);
}

// we use forwarding reference to accept any types (const/lvalue/rvalue)
// in impl we simply reuse it by using general references
template <typename Key, typename Value>
template <typename Predicate>
bool AVLTree<Key, Value>::all_of_impl(const node_link& link, Predicate& predicate) {
    if (!link) {
        return true;
    }
    const node_type& node = *link;
    // early stop with predicate
    return all_of_impl(node.left, predicate)
        && std::invoke(predicate, node.key, node.value)
        && all_of_impl(node.right, predicate);
}

template <typename Key, typename Value>
template <typename Visitor> requires std::invocable<Visitor&, const Key&, const Value&>
void AVLTree<Key, Value>::for_each_range(const Key& lower, const Key& upper, Visitor&& visitor) const {
    require_comparator();
    if (comp_(upper, lower)) {
        throw std::invalid_argument("reversed key range");
    }
    range_impl(root_, lower, upper, visitor);
}

template <typename Key, typename Value>
template <typename Visitor>
void AVLTree<Key, Value>::range_impl(const node_link& link, const Key& lower, const Key& upper, Visitor& visitor) const {
    if (!link) {
        return;
    }
    const node_type& node = *link;
    if (comp_(node.key, lower)) {
        range_impl(node.right, lower, upper, visitor);
    } else if (comp_(upper, node.key)) {
        range_impl(node.left, lower, upper, visitor);
    } else {
        range_impl(node.left, lower, upper, visitor);
        std::invoke(visitor, node.key, node.value);
        range_impl(node.right, lower, upper, visitor);
    }
}

template <typename Key, typename Value>
template <typename Mapper>
    requires std::is_copy_constructible_v<Key>  // keys are copied
          && (std::is_move_constructible_v<Value> || std::is_copy_constructible_v<Value>) // values are copied or moved
          && std::invocable<Mapper&, const Key&, const Value&>
          && std::same_as<std::invoke_result_t<Mapper&, const Key&, const Value&>, Value>
AVLTree<Key, Value> AVLTree<Key, Value>::map(Mapper&& mapper) const {
    auto result = empty_like();
    result.root_ = map_impl(root_, mapper);
    result.size_ = size_;
    return result;
}

template <typename Key, typename Value>
template <typename Mapper>
typename AVLTree<Key, Value>::node_link AVLTree<Key, Value>::map_impl(const node_link& link, Mapper& mapper) {
    if (!link) {
        return nullptr;
    }
    const node_type& node = *link;
    // Build the left result first to preserve the promised inorder callback order.
    auto left = map_impl(node.left, mapper);
    Value mapped = std::invoke(mapper, node.key, node.value);
    auto result = std::make_unique<node_type>(node.key, std::move_if_noexcept(mapped));
    result->left = std::move(left);
    result->right = map_impl(node.right, mapper);
    result->height = node.height;
    return result;
}

template <typename Key, typename Value>
template <typename Predicate>
    requires std::is_copy_constructible_v<Key> && std::is_copy_constructible_v<Value>
          && std::predicate<Predicate&, const Key&, const Value&>
AVLTree<Key, Value> AVLTree<Key, Value>::where(Predicate&& predicate) const {
    auto result = empty_like();
    for_each(TraversalOrder::LKP, [&](const Key& key, const Value& value) {
        if (std::invoke(predicate, key, value)) {
            result.insert(key, value);
        }
    });
    return result;
}

template <typename Key, typename Value>
template <typename Accumulator, typename Reducer>
    requires std::invocable<Reducer&, Accumulator&&, const Key&, const Value&>
          && std::assignable_from<Accumulator&,  // can do: initial = result
               std::invoke_result_t<Reducer&, Accumulator&&, const Key&, const Value&>>
Accumulator AVLTree<Key, Value>::reduce(Accumulator initial, Reducer&& reducer, TraversalOrder order) const {
    for_each(order, [&](const Key& key, const Value& value) {
        initial = std::invoke(reducer, std::move(initial), key, value);
    });
    return std::move_if_noexcept(initial);
}

template <typename Key, typename Value>
AVLTree<Key, Value> AVLTree<Key, Value>::get_subtree(const Key& key) const requires copyable {
    require_comparator();
    const auto& link = find_link(key);
    if (!link) {
        throw std::out_of_range("subtree root was not found");
    }

    auto result = empty_like();
    result.root_ = clone(link);
    result.size_ = count_nodes(link);
    return result;
}

