#pragma once

#include <concepts>
#include <cstddef>
#include <functional>
#include <optional>
#include <type_traits>
#include <utility>

namespace dict_detail {

template <typename Key>
concept default_ordered = requires(const Key& left, const Key& right) {
    { left < right } -> std::convertible_to<bool>;
};

template <typename Key>
concept CopyableKey = std::is_copy_constructible_v<Key>;

} // namespace dict_detail

template <dict_detail::CopyableKey Key, typename Value>
class IDict {
public:
    using comparator_type = std::function<bool(const Key&, const Key&)>;
    using find_result = std::optional<std::reference_wrapper<const Value>>;

    virtual ~IDict() = default;
    IDict(const IDict&) = delete;
    IDict& operator=(const IDict&) = delete;

    // the shared contract only borrows a result until the next dictionary mutation
    [[nodiscard]] virtual find_result find(const Key& key) const = 0;
    [[nodiscard]] virtual std::size_t size() const noexcept = 0;
    [[nodiscard]] bool empty() const noexcept {
        return size() == 0;
    }

    virtual bool insert(const Key& key, Value&& value) = 0;
    // check for duplicates before copying a value through the common interface
    bool insert(const Key& key, const Value& value) requires std::is_copy_constructible_v<Value> {
        if (find(key)) {
            return false;
        }
        Value copy(value);
        return insert(key, std::move(copy));
    }

    virtual bool erase(const Key& key) = 0;

    // deducing the object's constness checks generic lambdas against a single reference type
    template <typename Self, typename Action>
        requires std::invocable<Action&, std::conditional_t<std::is_const_v<Self>, const Value&, Value&>>
    bool with_value(this Self& self, const Key& key, Action&& action) {
        if constexpr (std::is_const_v<Self>) {
            const auto found = static_cast<const IDict&>(self).find(key);
            if (!found) {
                return false;
            }
            std::invoke(action, found->get());
            return true;
        } else {
            // std::function does not allocate when it stores a reference wrapper
            return static_cast<IDict&>(self).modify_value(key, std::ref(action));
        }
    }

    // callbacks run synchronously and must leave the dictionary structure unchanged
    template <typename Visitor>
        requires std::invocable<Visitor&, const Key&, const Value&>
    void for_each_range(const Key& lower, const Key& upper, Visitor&& visitor) const {
        visit_range(lower, upper, std::ref(visitor));
    }

protected:
    IDict() = default;

    using value_action = std::function<void(Value&)>;
    using range_visitor = std::function<void(const Key&, const Value&)>;

private:
    virtual bool modify_value(const Key& key, const value_action& action) = 0;
    virtual void visit_range(const Key& lower, const Key& upper, const range_visitor& visitor) const = 0;
};
