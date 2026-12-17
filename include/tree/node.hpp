#pragma once

#include <concepts>
#include <cstddef>
#include <memory>
#include <utility>

namespace avl_detail {

struct Empty {};

template <typename Key>
concept DefaultOrdered = requires(const Key& left, const Key& right) {
    { left < right } -> std::convertible_to<bool>;
};

}  // namespace avl_detail

template <typename Key, typename Value>
struct Node {
    Key key;
    Value value;
    std::unique_ptr<Node> left;
    std::unique_ptr<Node> right;
    std::size_t height = 1;

    template <typename K, typename V>
        requires std::constructible_from<Key, K&&> && std::constructible_from<Value, V&&>
    Node(K&& key, V&& value)
        : key(std::forward<K>(key)), value(std::forward<V>(value)) {}  // std::forward saves the category of the origin args
};
