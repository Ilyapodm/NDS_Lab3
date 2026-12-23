#pragma once

#include "binary_heap.hpp"
#include "sequence.hpp"

#include <concepts>
#include <cstddef>
#include <functional>
#include <memory>
#include <stdexcept>
#include <type_traits>
#include <utility>

namespace priority_queue_detail {

// sequence elements must be copyable, and heap entries must be swappable without throwing
template <typename T>
concept QueueElement = sequence_detail::SequenceElement<T> && heap_detail::NoThrowSwappable<T>;

// !!!a same-type rvalue can also be copied when its move constructor is deleted
template <typename T, typename U>
concept EntryArgument = std::constructible_from<T, U&&> ||
    (std::same_as<U&&, T&&> && std::is_copy_constructible_v<T>);

// a little bit of theory
// type trait 'is_copy_constructible_v' means copy constructor works
// while concept "copy_constructible" means copy + move constructors

template <typename T, typename U>
    requires EntryArgument<T, U>
decltype(auto) forward_entry_argument(U&& value) noexcept {  // return types: T&; const T&; T&&
    // decltype(auto) preserves the reference returned by move_if_noexcept or forward
    if constexpr (std::same_as<U&&, T&&>) {
        // returns const T& if moving may throw and copying is available
        return std::move_if_noexcept(value);  
    } else {
        // preserve the argument category for direct construction from other types
        return std::forward<U>(value);
    }
}

}  // namespace priority_queue_detail

template <priority_queue_detail::QueueElement T,
          priority_queue_detail::QueueElement Priority,
          heap_detail::HeapComparator<Priority> Compare = std::less<>>
class PriorityQueue final : public Sequence<T> {
    struct Entry {
        T value;
        Priority priority;

        template <typename U, typename P>
            requires (priority_queue_detail::EntryArgument<T, U> &&
                      priority_queue_detail::EntryArgument<Priority, P>)
        Entry(U&& item, P&& item_priority)
            : value(priority_queue_detail::forward_entry_argument<T>(std::forward<U>(item)))
            , priority(priority_queue_detail::forward_entry_argument<Priority>(std::forward<P>(item_priority))) {}

        // use adl to exchange both fields even when move assignment is unavailable
        friend void swap(Entry& a, Entry& b) noexcept {
            std::ranges::swap(a.value, b.value);
            std::ranges::swap(a.priority, b.priority);
        }
    };

    struct EntryCompare {
        Compare comp;

        // prefer copying if moving the comparator may throw
        explicit EntryCompare(Compare&& compare) : comp(std::move_if_noexcept(compare)) {
            if constexpr (std::is_pointer_v<Compare> || std::is_member_pointer_v<Compare>) {
                // concepts check the callable type, but a pointer value can still be null
                if (comp == nullptr) {
                    throw std::invalid_argument("null priority comparator");
                }
            }
        }

        bool operator()(const Entry& a, const Entry& b) const noexcept {
            return std::invoke(comp, a.priority, b.priority);
        }

        // forward a nonthrowing comparator swap for heap assignment
        friend void swap(EntryCompare& a, EntryCompare& b) noexcept
            requires heap_detail::NoThrowSwappable<Compare> {
            std::ranges::swap(a.comp, b.comp);
        }
    };

    using heap_type = BinaryHeap<Entry, EntryCompare>;

public:
    using priority_type = Priority;
    using comparator_type = Compare;

    // prevent implicit conversion from a priority to a queue
    explicit PriorityQueue(Priority default_priority = Priority{}, Compare compare = Compare{});

    // memberwise copying preserves the default priority, heap entries and comparator state
    PriorityQueue(const PriorityQueue& other)  // Priority copy is guaranteed already
        requires std::is_copy_constructible_v<heap_type> = default;

    // moving is noexcept only if construction of both members cannot throw
    PriorityQueue(PriorityQueue&& other)
        noexcept(std::is_nothrow_move_constructible_v<heap_type> &&
                 (std::is_nothrow_move_constructible_v<Priority> ||
                  std::is_nothrow_copy_constructible_v<Priority>))
        requires std::is_move_constructible_v<heap_type>;

    // heap copy assignment already provides the strong exception guarantee
    PriorityQueue& operator=(const PriorityQueue& other)
        requires std::is_copy_assignable_v<heap_type>;

    // both the heap assignment and the default priority swap must be nonthrowing
    PriorityQueue& operator=(PriorityQueue&& other) noexcept
        requires std::is_nothrow_move_assignable_v<heap_type>;

    // reuse the entry constructor's argument constraints
    template <typename U, typename P>
    void enqueue(U&& value, P&& priority)
        requires std::constructible_from<Entry, U&&, P&&>;

    [[nodiscard]] T dequeue();

    [[nodiscard]] const T& peek(std::size_t index = 0) const;
    [[nodiscard]] const T& peek_first() const;
    [[nodiscard]] const T& peek_last() const;

    [[nodiscard]] std::size_t size() const noexcept override;
    void clear() noexcept;

    // an independent priority queue requires a copy of the comparator state
    [[nodiscard]] std::unique_ptr<Sequence<T>> get_subsequence(
        std::size_t first, std::size_t last) const override;

private:
    // used only by sequence operations that do not receive a priority
    Priority default_priority_;
    heap_type heap_;

    static decltype(auto) priority_for_move(Priority& priority) noexcept;

    const T& get(std::size_t index) const override;
    const T& get_first() const override;
    const T& get_last() const override;

    void append(const T& value) override;
    void prepend(const T& value) override;
    void insert_at(std::size_t, const T&) override;
    void remove_at(std::size_t) override;
    void remove(const T&) override;

    using Sequence<T>::operator[];
    using Sequence<T>::try_get;
    using Sequence<T>::try_get_first;
    using Sequence<T>::try_get_last;
};

#include "priority_queue.tpp"
