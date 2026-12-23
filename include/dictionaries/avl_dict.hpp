#pragma once

#include "idict.hpp"
#include "tree/avl_tree.hpp"

#include <utility>

template <dict_detail::CopyableKey Key, typename Value>
class AvlDict final : public IDict<Key, Value> {
    using base_type = IDict<Key, Value>;
    using typename base_type::value_action;
    using typename base_type::range_visitor;

public:
    using typename base_type::comparator_type;
    using typename base_type::find_result;
    using base_type::insert;

    AvlDict() requires dict_detail::default_ordered<Key> = default;
    explicit AvlDict(comparator_type compare) : tree_(std::move(compare)) {}

    [[nodiscard]] find_result find(const Key& key) const override {
        return tree_.find(key);
    }

    [[nodiscard]] std::size_t size() const noexcept override {
        return tree_.size();
    }

    bool insert(const Key& key, Value&& value) override {
        return tree_.insert(key, std::move_if_noexcept(value));
    }

    bool erase(const Key& key) override {
        return tree_.erase(key);
    }

private:
    AVLTree<Key, Value> tree_;

    bool modify_value(const Key& key, const value_action& action) override {
        return tree_.with_value(key, action);
    }

    void visit_range(const Key& lower, const Key& upper, const range_visitor& visitor) const override {
        tree_.for_each_range(lower, upper, visitor);
    }
};
