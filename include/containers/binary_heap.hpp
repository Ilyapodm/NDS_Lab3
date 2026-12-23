#pragma once

#include "dynamic_array.hpp"

#include <functional>
#include <concepts>
#include <cstddef>
#include <type_traits>

namespace heap_detail {
    template <typename T>
    concept StorableObject =
        std::is_object_v<T> &&  // not a function, void or reference
        !std::is_array_v<T> &&  // not a built-in c++ array "[]"
        !std::is_const_v<T> &&
        !std::is_volatile_v<T> &&
        std::destructible<T>;

    template <typename T>
    concept HeapRelocatable =
        std::is_nothrow_move_constructible_v<T> ||
        std::is_copy_constructible_v<T>;

    template <typename T>
    concept NoThrowSwappable = requires(T& a, T& b) { // requires expression
        { std::ranges::swap(a, b) } noexcept;  // ADL
    };

    template <typename T, typename Compare>
    concept HeapCopyable = 
        std::is_copy_constructible_v<T> &&
        std::is_copy_constructible_v<Compare>;

    template <typename T>
    concept HeapElement = StorableObject<T> && HeapRelocatable<T> && NoThrowSwappable<T>;

    template <typename Compare, typename T>
    concept HeapComparator = 
        std::is_object_v<Compare> &&
        std::constructible_from<Compare, Compare&&> &&  // for BinaryHeap constructor
        std::strict_weak_order<const Compare&, const T&, const T&> &&
        std::is_nothrow_invocable_r_v<bool, const Compare&, const T&, const T&>;  // invoke and cast to bool will not throw
        // but std::greater<int, int> and etc is no noexcept, so use partial specialization <>, which is noexcept

    // Comparator uses counter or smth like that, in should make it mutable, and set operator() to const
    
    /*
    this Comparator's operator() will broke the BinaryHeap's invariant, the order is changing between calls
    bool operator()(int a, int b) {
        ascending = !ascending;
        return ascending ? a < b : a > b;
    }
    */

} // heap_detail

// difference with static_assert is that 'sa' will fail during the instancing the body of the function/class/method, while
// concepts will exclude from the overloades.

// or you can write a struct with priority and comparator for it
template <heap_detail::HeapElement T, heap_detail::HeapComparator<T> Compare = std::greater<>>
class BinaryHeap{
public:
    using value_type = T;
    using comparator_type = Compare;

    // prevent implicit conversion from a comparator to a heap
    explicit BinaryHeap(Compare comp = Compare{});
    BinaryHeap(Compare comp, DynamicArray<T> arr);

    BinaryHeap(const BinaryHeap& other) requires (
        std::is_copy_constructible_v<T> &&
        std::is_copy_constructible_v<Compare>
    );

    BinaryHeap(BinaryHeap&& other) 
        noexcept(
            std::is_nothrow_move_constructible_v<Compare> ||
            std::is_nothrow_copy_constructible_v<Compare>
        )
        requires heap_detail::HeapRelocatable<Compare>;

    BinaryHeap& operator=(const BinaryHeap& other) 
        requires (
            heap_detail::HeapCopyable<T, Compare> && 
            heap_detail::NoThrowSwappable<Compare>
        );

    BinaryHeap& operator=(BinaryHeap&& other) noexcept 
        requires heap_detail::NoThrowSwappable<Compare>;

    const T& top() const;
    void pop();
    [[nodiscard]] T extract();

    // preserve comparator state when constructing another heap-backed container
    [[nodiscard]] const Compare& comparator() const noexcept { return comp_; }

    // Borrowed references in priority order, with physical index breaking ties.
    [[nodiscard]] const T& ranked_at(std::size_t index) const;
    [[nodiscard]] const T& lowest_priority() const;

    // Visit the half-open rank range [first, last); the visitor must not modify this heap.
    template <typename Visitor>
        requires std::invocable<Visitor&, const T&>
    void for_each_ranked(std::size_t first, std::size_t last, Visitor&& visitor) const;

    std::size_t size() const noexcept;
    bool empty() const noexcept;
    void clear() noexcept;

    template<typename U>
        requires std::constructible_from<T, U&&>
    void push(U&& value);

    template <typename... Args>
        requires std::constructible_from<T, Args&&...>
    void emplace(Args&&... args);

private:
    Compare comp_{};  // comp(a, b) == true -> a is higher priority than b
    DynamicArray<T> data_{};    

    static constexpr std::size_t left(std::size_t i) noexcept { return 2 * i + 1; }
    static constexpr std::size_t right(std::size_t i) noexcept { return 2 * i + 2; } 
    static constexpr std::size_t parent(std::size_t i) noexcept { return (i - 1) / 2; }  // i > 0

    bool higher_priority(std::size_t a, std::size_t b) const noexcept;
    bool ranks_before(std::size_t a, std::size_t b) const noexcept;

    void sift_up(std::size_t i) noexcept;
    void sift_down(std::size_t i) noexcept;
    void heapify() noexcept;

    void swap_state(BinaryHeap& other) noexcept 
        requires heap_detail::NoThrowSwappable<Compare>;
};

#include "binary_heap.tpp"
