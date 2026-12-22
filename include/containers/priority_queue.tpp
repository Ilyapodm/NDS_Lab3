#pragma once

#include "priority_queue.hpp"

#include <exception>
#include <stdexcept>

template <priority_queue_detail::QueueElement T, priority_queue_detail::QueueElement Priority,
          heap_detail::HeapComparator<Priority> Compare>
PriorityQueue<T, Priority, Compare>::PriorityQueue(Priority default_priority, Compare compare)
    : default_priority_(std::move_if_noexcept(default_priority))
    , heap_(EntryCompare(std::move(compare))) {}  // Compare is move_constructible

// if move constr of heap can throw, we copy the priority
template <priority_queue_detail::QueueElement T, priority_queue_detail::QueueElement Priority,
          heap_detail::HeapComparator<Priority> Compare>
decltype(auto) PriorityQueue<T, Priority, Compare>::priority_for_move(Priority& priority) noexcept {
    if constexpr (std::is_nothrow_move_constructible_v<heap_type>) {
        // the subsequent heap construction cannot throw, so prefer a nonthrowing move
        return std::move_if_noexcept(priority);
    } else {
        // copy the priority to preserve the source if moving its heap can throw
        return std::as_const(priority);
    }
}

template <priority_queue_detail::QueueElement T, priority_queue_detail::QueueElement Priority,
          heap_detail::HeapComparator<Priority> Compare>
PriorityQueue<T, Priority, Compare>::PriorityQueue(PriorityQueue&& other)
    noexcept(std::is_nothrow_move_constructible_v<heap_type> &&
             (std::is_nothrow_move_constructible_v<Priority> ||
              std::is_nothrow_copy_constructible_v<Priority>))
    requires std::is_move_constructible_v<heap_type>
    : default_priority_(priority_for_move(other.default_priority_))
    , heap_(std::move(other.heap_)) {}

template <priority_queue_detail::QueueElement T, priority_queue_detail::QueueElement Priority,
          heap_detail::HeapComparator<Priority> Compare>
PriorityQueue<T, Priority, Compare>& PriorityQueue<T, Priority, Compare>::operator=(const PriorityQueue& other)
    requires std::is_copy_assignable_v<heap_type> {
    if (this != &other) {
        // prepare the priority before touching the destination heap
        Priority pending(other.default_priority_);
        heap_ = other.heap_;
        // commit the prepared priority only after the heap copy has succeeded
        std::ranges::swap(default_priority_, pending);
    }
    return *this;
}

template <priority_queue_detail::QueueElement T, priority_queue_detail::QueueElement Priority,
          heap_detail::HeapComparator<Priority> Compare>
PriorityQueue<T, Priority, Compare>& PriorityQueue<T, Priority, Compare>::operator=(
    PriorityQueue&& other) noexcept requires std::is_nothrow_move_assignable_v<heap_type> {
    if (this != &other) {
        heap_ = std::move(other.heap_);
        std::ranges::swap(default_priority_, other.default_priority_);
    }
    return *this;
}

template <priority_queue_detail::QueueElement T, priority_queue_detail::QueueElement Priority,
          heap_detail::HeapComparator<Priority> Compare>
template <typename U, typename P>
void PriorityQueue<T, Priority, Compare>::enqueue(U&& value, P&& priority)
    requires std::constructible_from<Entry, U&&, P&&> {
    heap_.emplace(std::forward<U>(value), std::forward<P>(priority));
}

template <priority_queue_detail::QueueElement T, priority_queue_detail::QueueElement Priority,
          heap_detail::HeapComparator<Priority> Compare>
T PriorityQueue<T, Priority, Compare>::dequeue() {
    if constexpr (std::is_nothrow_move_constructible_v<T>) {
        // extract preserves the heap on failure, and constructing T from the extracted value cannot throw
        // direct construction accepts explicit move constructors; the value of the temporary entry is an xvalue
        return T(heap_.extract().value);
    } else {
        // copy only the value, since copying it after extracting the entry could lose the element on failure
        const T& value = heap_.top().value;

        struct PopOnSuccess {
            heap_type& heap;
            int exception_count = std::uncaught_exceptions();

            ~PopOnSuccess() noexcept {
                // during unwinding a newly thrown exception increases this count
                if (std::uncaught_exceptions() == exception_count) {
                    heap.pop();
                }
            }
        } guard{heap_};

        // direct construction supports explicit copy constructors and finishes before the guard removes the root
        return T(value);
    }
}

template <priority_queue_detail::QueueElement T, priority_queue_detail::QueueElement Priority,
          heap_detail::HeapComparator<Priority> Compare>
const T& PriorityQueue<T, Priority, Compare>::peek(std::size_t index) const {
    return get(index);
}

template <priority_queue_detail::QueueElement T, priority_queue_detail::QueueElement Priority,
          heap_detail::HeapComparator<Priority> Compare>
const T& PriorityQueue<T, Priority, Compare>::peek_first() const {
    return get_first();
}

template <priority_queue_detail::QueueElement T, priority_queue_detail::QueueElement Priority,
          heap_detail::HeapComparator<Priority> Compare>
const T& PriorityQueue<T, Priority, Compare>::peek_last() const {
    return get_last();
}

template <priority_queue_detail::QueueElement T, priority_queue_detail::QueueElement Priority,
          heap_detail::HeapComparator<Priority> Compare>
std::size_t PriorityQueue<T, Priority, Compare>::size() const noexcept {
    return heap_.size();
}

template <priority_queue_detail::QueueElement T, priority_queue_detail::QueueElement Priority,
          heap_detail::HeapComparator<Priority> Compare>
void PriorityQueue<T, Priority, Compare>::clear() noexcept {
    heap_.clear();
}

template <priority_queue_detail::QueueElement T, priority_queue_detail::QueueElement Priority,
          heap_detail::HeapComparator<Priority> Compare>
std::unique_ptr<Sequence<T>> PriorityQueue<T, Priority, Compare>::get_subsequence(
    std::size_t first, std::size_t last) const {
    if (first > last || last > size()) {
        throw std::out_of_range("priority queue range out of range");
    }

    if constexpr (std::is_copy_constructible_v<Compare>) {
        // direct prvalue construction also supports copy-only priorities with deleted moves
        auto result = std::unique_ptr<PriorityQueue>(new PriorityQueue(
            Priority(default_priority_), Compare(heap_.comparator().comp)));
        heap_.for_each_ranked(first, last, [&](const Entry& entry) {
            result->enqueue(entry.value, entry.priority);
        });
        return result;
    } else {
        // the virtual sequence interface cannot be conditionally disabled
        throw std::logic_error("priority queue subsequence requires a copyable comparator");
    }
}

template <priority_queue_detail::QueueElement T, priority_queue_detail::QueueElement Priority,
          heap_detail::HeapComparator<Priority> Compare>
const T& PriorityQueue<T, Priority, Compare>::get(std::size_t index) const {
    return heap_.ranked_at(index).value;
}

template <priority_queue_detail::QueueElement T, priority_queue_detail::QueueElement Priority,
          heap_detail::HeapComparator<Priority> Compare>
const T& PriorityQueue<T, Priority, Compare>::get_first() const {
    return heap_.ranked_at(0).value;
}

template <priority_queue_detail::QueueElement T, priority_queue_detail::QueueElement Priority,
          heap_detail::HeapComparator<Priority> Compare>
const T& PriorityQueue<T, Priority, Compare>::get_last() const {
    return heap_.lowest_priority().value;
}

template <priority_queue_detail::QueueElement T, priority_queue_detail::QueueElement Priority,
          heap_detail::HeapComparator<Priority> Compare>
void PriorityQueue<T, Priority, Compare>::append(const T& value) {
    enqueue(value, std::as_const(default_priority_));
}

template <priority_queue_detail::QueueElement T, priority_queue_detail::QueueElement Priority,
          heap_detail::HeapComparator<Priority> Compare>
void PriorityQueue<T, Priority, Compare>::prepend(const T& value) {
    enqueue(value, std::as_const(default_priority_));
}

template <priority_queue_detail::QueueElement T, priority_queue_detail::QueueElement Priority,
          heap_detail::HeapComparator<Priority> Compare>
void PriorityQueue<T, Priority, Compare>::insert_at(std::size_t, const T&) {
    throw std::logic_error("priority queue does not support insertion at an arbitrary index");
}

template <priority_queue_detail::QueueElement T, priority_queue_detail::QueueElement Priority,
          heap_detail::HeapComparator<Priority> Compare>
void PriorityQueue<T, Priority, Compare>::remove_at(std::size_t) {
    throw std::logic_error("priority queue does not support removal at an arbitrary index");
}

template <priority_queue_detail::QueueElement T, priority_queue_detail::QueueElement Priority,
          heap_detail::HeapComparator<Priority> Compare>
void PriorityQueue<T, Priority, Compare>::remove(const T&) {
    throw std::logic_error("priority queue does not support removal by value");
}
