#pragma once

#include <concepts>
#include <cstddef>
#include <functional>
#include <memory>
#include <optional>
#include <stdexcept>
#include <type_traits>

namespace sequence_detail {

template <typename T>
concept SequenceElement =
    std::is_object_v<T> &&
    !std::is_array_v<T> &&
    !std::is_const_v<T> &&
    !std::is_volatile_v<T> &&
    std::destructible<T> &&
    std::is_copy_constructible_v<T>;

}  // namespace sequence_detail

template <sequence_detail::SequenceElement T>
class Sequence {
public:
    using value_type = T;
    using size_type = std::size_t;
    using reference_result = std::optional<std::reference_wrapper<const T>>;

    virtual ~Sequence() = default;

    [[nodiscard]] virtual std::size_t size() const noexcept = 0;
    [[nodiscard]] bool empty() const noexcept { return size() == 0; }

    // Borrowed references may be invalidated by modifications to the sequence.
    [[nodiscard]] virtual const T& get(std::size_t index) const = 0;

    [[nodiscard]] virtual const T& get_first() const {
        return get(0);
    }

    [[nodiscard]] virtual const T& get_last() const {
        if (empty()) {
            throw std::out_of_range("sequence is empty");
        }
        return get(size() - 1);
    }

    [[nodiscard]] reference_result try_get(std::size_t index) const {
        if (index >= size()) {
            return std::nullopt;
        }
        return std::cref(get(index));
    }

    [[nodiscard]] reference_result try_get_first() const {
        return try_get(0);
    }

    [[nodiscard]] reference_result try_get_last() const {
        if (empty()) {
            return std::nullopt;
        }
        return std::cref(get_last());
    }

    [[nodiscard]] const T& operator[](std::size_t index) const { return get(index); }

    virtual void append(const T& value) = 0;
    virtual void prepend(const T& value) = 0;
    virtual void insert_at(std::size_t index, const T& value) = 0;
    virtual void remove_at(std::size_t index) = 0;

    // Remove the first matching element, if any. A sequence may reject unsupported operations.
    virtual void remove(const T& value) = 0;

    // Return an independent sequence containing the half-open range [first, last).
    [[nodiscard]] virtual std::unique_ptr<Sequence<T>> get_subsequence(
        std::size_t first, std::size_t last) const = 0;
};
