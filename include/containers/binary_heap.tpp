#pragma once

#include "binary_heap.hpp"

#include "containers/dynamic_array.hpp"

#include <exception>
#include <stdexcept>
#include <functional>
#include <memory>
#include <type_traits>
#include <utility>

template <heap_detail::HeapElement T, heap_detail::HeapComparator<T> Compare>
BinaryHeap<T, Compare>::BinaryHeap(Compare comp) 
    : comp_(std::move_if_noexcept(comp))
    {};

template <heap_detail::HeapElement T, heap_detail::HeapComparator<T> Compare>
BinaryHeap<T, Compare>::BinaryHeap(Compare comp, DynamicArray<T> arr)
    : comp_(std::move_if_noexcept(comp))
    , data_(std::move(arr))
{
    heapify();
}

template <heap_detail::HeapElement T, heap_detail::HeapComparator<T> Compare>
BinaryHeap<T, Compare>::BinaryHeap(const BinaryHeap& other)
    requires (
        std::is_copy_constructible_v<T> &&
        std::is_copy_constructible_v<Compare>
    ) = default;

template <heap_detail::HeapElement T, heap_detail::HeapComparator<T> Compare>
BinaryHeap<T, Compare>::BinaryHeap(BinaryHeap&& other) 
    noexcept(
        std::is_nothrow_move_constructible_v<Compare> ||
        std::is_nothrow_copy_constructible_v<Compare>
    )
    requires heap_detail::HeapRelocatable<Compare>
    : comp_(std::move_if_noexcept(other.comp_))
    , data_(std::move(other.data_)) // DynamicArray move constructor is noexcept
{} 

template <heap_detail::HeapElement T, heap_detail::HeapComparator<T> Compare>
BinaryHeap<T, Compare>& BinaryHeap<T, Compare>::operator=(const BinaryHeap& other) 
    requires (
        heap_detail::HeapCopyable<T, Compare> &&
        heap_detail::NoThrowSwappable<Compare>
    )
{
    if (this != &other) {
        BinaryHeap<T, Compare> copy(other);
        swap_state(copy);
    }

    return *this;
}

template <heap_detail::HeapElement T, heap_detail::HeapComparator<T> Compare>
BinaryHeap<T, Compare>& BinaryHeap<T, Compare>::operator=(BinaryHeap&& other) noexcept 
    requires heap_detail::NoThrowSwappable<Compare>
{
    if (this != &other) {
        swap_state(other);
        other.clear();
    }

    return *this;
}

template <heap_detail::HeapElement T, heap_detail::HeapComparator<T> Compare>
const T& BinaryHeap<T, Compare>::top() const {
    if (empty()) {
        throw std::logic_error("can't get top from the empty heap");
    }
    return data_[0];
}

template <heap_detail::HeapElement T, heap_detail::HeapComparator<T> Compare>
void BinaryHeap<T, Compare>::pop() {
    if (empty()) {
        throw std::logic_error("can't pop from the empty heap");
    }
    
    if (size() == 1) {
        data_.pop_back();
        return;
    }

    std::ranges::swap(data_[0], data_[size() - 1]);
    data_.pop_back();

    sift_down(0);
}

template <heap_detail::HeapElement T, heap_detail::HeapComparator<T> Compare>
T BinaryHeap<T, Compare>::extract() {
    if (empty()) {
        throw std::logic_error("can't extract from the empty heap");
    }

    // remove the root only after the result has been successfully constructed
    struct PopOnSuccess {
        BinaryHeap& heap;
        int exception_count = std::uncaught_exceptions();

        ~PopOnSuccess() noexcept {
            // a new uncaught exception means that result construction failed
            if (std::uncaught_exceptions() == exception_count) {
                // pop removes the possibly moved-from root before comparing elements
                heap.pop();
            }
        }
    } guard{*this};

    // copy if moving may throw, preserving the root if construction fails
    // direct construction supports explicit copy/move constructors and needs no NRVO
    return T(std::move_if_noexcept(data_[0]));
}

template <heap_detail::HeapElement T, heap_detail::HeapComparator<T> Compare>
const T& BinaryHeap<T, Compare>::ranked_at(std::size_t index) const {
    if (index >= size()) {
        throw std::out_of_range("heap rank out of range");
    }
    if (index == 0) {
        return data_[0];
    }

    const T* result = nullptr;
    for_each_ranked(index, index + 1, [&](const T& value) {
        result = std::addressof(value);  // because & can be overloaded and do everything
    });
    return *result;
}

template <heap_detail::HeapElement T, heap_detail::HeapComparator<T> Compare>
const T& BinaryHeap<T, Compare>::lowest_priority() const {
    if (empty()) {
        throw std::out_of_range("heap is empty");
    }

    // The last element in ranked order is a leaf
    std::size_t lowest = size() / 2;
    for (std::size_t index = lowest + 1; index < size(); ++index) {
        if (ranks_before(lowest, index)) {
            lowest = index;
        }
    }
    return data_[lowest];
}

template <heap_detail::HeapElement T, heap_detail::HeapComparator<T> Compare>
template <typename Visitor>
    requires std::invocable<Visitor&, const T&>
void BinaryHeap<T, Compare>::for_each_ranked(std::size_t first, std::size_t last,
                                            Visitor&& visitor) const {
    if (first > last || last > size()) {
        throw std::out_of_range("heap rank range out of range");
    }
    if (first == last) {
        return;
    }
    if (last == 1) {
        std::invoke(visitor, data_[0]);
        return;
    }

    auto compare_indices = [this](std::size_t a, std::size_t b) noexcept {
        return ranks_before(a, b);
    };
    BinaryHeap<std::size_t, decltype(compare_indices)> candidates(compare_indices);
    candidates.push(0);

    for (std::size_t rank = 0; rank < last; ++rank) {
        const std::size_t index = candidates.top();
        if (rank >= first) {
            std::invoke(visitor, data_[index]);
        }
        if (rank + 1 == last) {
            break;
        }

        candidates.pop();
        // Only nodes with children can expand the frontier.
        if (index < size() / 2) {
            candidates.push(left(index));
            if (right(index) < size()) {
                candidates.push(right(index));
            }
        }
    }
}

template <heap_detail::HeapElement T, heap_detail::HeapComparator<T> Compare>
std::size_t BinaryHeap<T, Compare>::size() const noexcept {
    return data_.size();
}

template <heap_detail::HeapElement T, heap_detail::HeapComparator<T> Compare>
bool BinaryHeap<T, Compare>::empty() const noexcept {
    return data_.empty();
}

template <heap_detail::HeapElement T, heap_detail::HeapComparator<T> Compare>
void BinaryHeap<T, Compare>::clear() noexcept {
    data_.clear();
    
}

template <heap_detail::HeapElement T, heap_detail::HeapComparator<T> Compare>
template<typename U>
    requires std::constructible_from<T, U&&>
void BinaryHeap<T, Compare>::push(U&& value) {
    data_.emplace_back(std::forward<U>(value)); // use emplace, because it can work with explicit constructors, and 
    sift_up(size() - 1);  // as we know the templates, it's obvious that we want exactly this type 
}

template <heap_detail::HeapElement T, heap_detail::HeapComparator<T> Compare>
template <typename... Args>
    requires std::constructible_from<T, Args&&...>
void BinaryHeap<T, Compare>::emplace(Args&&... args) {
    data_.emplace_back(std::forward<Args>(args)...);
    sift_up(size() - 1);
}


template <heap_detail::HeapElement T, heap_detail::HeapComparator<T> Compare>
bool BinaryHeap<T, Compare>::higher_priority(std::size_t a, std::size_t b) const noexcept {
    return std::invoke(comp_, data_[a], data_[b]);
}

template <heap_detail::HeapElement T, heap_detail::HeapComparator<T> Compare>
bool BinaryHeap<T, Compare>::ranks_before(std::size_t a, std::size_t b) const noexcept {
    if (higher_priority(a, b)) {
        return true;
    }
    if (higher_priority(b, a)) {
        return false;
    }
    return a < b;  // compare indexes if the elements are equal
}

template <heap_detail::HeapElement T, heap_detail::HeapComparator<T> Compare>
void BinaryHeap<T, Compare>::sift_up(std::size_t i) noexcept {
    while(i > 0) {
        const std::size_t p = parent(i);

        if (!higher_priority(i, p)) {
            break;
        }
        // ranges::swap is a functor, that allows ADL work, and works with concept 'swappable'
        std::ranges::swap(data_[i], data_[parent(i)]);  
        i = p;
    }
}

template <heap_detail::HeapElement T, heap_detail::HeapComparator<T> Compare>
void BinaryHeap<T, Compare>::sift_down(std::size_t i) noexcept {

    // while i has at least left child
    while (i < size()/2) {
        std::size_t best = i;

        const std::size_t l = left(i);
        const std::size_t r = right(i);

        if (l < size() && higher_priority(l, best)) {
            best = l;
        } 

        if (r < size() && higher_priority(r, best)) {
            best = r;
        }

        if (best == i) {
            break;
        }

        std::ranges::swap(data_[i], data_[best]);
        i = best;
    }
}

template <heap_detail::HeapElement T, heap_detail::HeapComparator<T> Compare>
void BinaryHeap<T, Compare>::heapify() noexcept {
    // here go through all nodes from the last parent of the heap
    for (std::size_t i = data_.size() / 2; i > 0; --i) {
        sift_down(i - 1);
    }
}

template <heap_detail::HeapElement T, heap_detail::HeapComparator<T> Compare>
void BinaryHeap<T, Compare>::swap_state(BinaryHeap& other) noexcept 
    requires heap_detail::NoThrowSwappable<Compare> {
        std::ranges::swap(comp_, other.comp_);
        std::ranges::swap(data_, other.data_);
    }
