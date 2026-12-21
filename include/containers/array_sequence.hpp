#pragma once

#include "dynamic_array.hpp"
#include "sequence.hpp"

#include <concepts>
#include <cstddef>
#include <memory>
#include <stdexcept>
#include <type_traits>
#include <utility>

template <sequence_detail::SequenceElement T>
class ArraySequence : public Sequence<T> {
public:
    [[nodiscard]] std::size_t size() const noexcept override {
        return elements_.size();
    }

    [[nodiscard]] std::size_t capacity() const noexcept {
        return elements_.capacity();
    }

    T& operator[](std::size_t index) noexcept {
        return elements_[index];
    }

    const T& operator[](std::size_t index) const noexcept {
        return elements_[index];
    }

    T& at(std::size_t index) {
        return elements_.at(index);
    }

    const T& at(std::size_t index) const {
        return elements_.at(index);
    }

    [[nodiscard]] const T& get(std::size_t index) const override {
        return at(index);
    }

    void reserve(std::size_t capacity) {
        elements_.reserve(capacity);
    }

    void append(const T& value) override {
        elements_.push_back(value);
    }

    void append(T&& value) {
        elements_.push_back(std::move(value));
    }

    template <typename U>
        requires (std::constructible_from<T, U&&> &&
                  !std::same_as<std::remove_cvref_t<U>, T>)
    void append(U&& value) {
        emplace(std::forward<U>(value));
    }

    template <typename... Args>
        requires std::constructible_from<T, Args&&...>
    void emplace(Args&&... args) {
        elements_.emplace_back(std::forward<Args>(args)...);
    }

    void prepend(const T& value) override {
        insert_at(0, value);
    }

    void insert_at(std::size_t index, const T& value) override {
        elements_.insert(index, value);
    }

    template <typename U>
        requires requires(DynamicArray<T>& array, std::size_t index, U&& item) {
            array.insert(index, std::forward<U>(item));
        }
    void insert_at(std::size_t index, U&& value) {
        elements_.insert(index, std::forward<U>(value));
    }

    void remove_at(std::size_t index) override {
        erase_at(index);
    }

    void erase_at(std::size_t index) {
        elements_.erase(index);
    }

    void remove(const T& value) override {
        if constexpr (std::equality_comparable<T>) {
            for (std::size_t index = 0; index < size(); ++index) {
                if (std::as_const(elements_)[index] == value) {
                    erase_at(index);
                    return;
                }
            }
        } else {
            throw std::logic_error("removal by value requires equality comparison");
        }
    }

    [[nodiscard]] std::unique_ptr<Sequence<T>> get_subsequence(
        std::size_t first, std::size_t last) const override {
        if (first > last || last > size()) {
            throw std::out_of_range("sequence range out of range");
        }
        auto result = std::make_unique<ArraySequence<T>>();
        result->reserve(last - first);
        for (std::size_t index = first; index < last; ++index) {
            result->append(elements_[index]);
        }
        return result;
    }

    // Requires a nonempty sequence, as in DynamicArray::pop_back().
    void pop_back() noexcept { elements_.pop_back(); }
    void clear() noexcept { elements_.clear(); }

private:
    DynamicArray<T> elements_;
};
