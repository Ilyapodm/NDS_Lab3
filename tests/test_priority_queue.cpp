#include "containers/priority_queue.hpp"

#include <gtest/gtest.h>

#include <concepts>
#include <functional>
#include <memory>
#include <stdexcept>
#include <string>
#include <type_traits>
#include <utility>

namespace {

struct Direction {
    bool ascending;

    bool operator()(int a, int b) const noexcept {
        return ascending ? a < b : a > b;
    }
};

struct CopyOnly {
    int value;

    explicit CopyOnly(int value) : value(value) {}
    CopyOnly(const CopyOnly&) = default;
    CopyOnly(CopyOnly&&) = delete;
    CopyOnly& operator=(const CopyOnly&) = delete;
    CopyOnly& operator=(CopyOnly&&) = delete;

    friend void swap(CopyOnly& a, CopyOnly& b) noexcept {
        std::ranges::swap(a.value, b.value);
    }
};

struct CopyFragile {
    int value;
    const bool* fail_copy;
    int* copies;

    CopyFragile(int value, const bool& fail_copy, int& copies)
        : value(value), fail_copy(&fail_copy), copies(&copies) {}

    CopyFragile(const CopyFragile& other)
        : value(other.value), fail_copy(other.fail_copy), copies(other.copies) {
        if (*fail_copy) {
            throw std::runtime_error("copy failed");
        }
        ++*copies;
    }

    CopyFragile(CopyFragile&&) {
        throw std::runtime_error("move attempted");
    }

    friend void swap(CopyFragile& a, CopyFragile& b) noexcept {
        std::ranges::swap(a.value, b.value);
        std::ranges::swap(a.fail_copy, b.fail_copy);
        std::ranges::swap(a.copies, b.copies);
    }
};

struct MoveTracked {
    int value;
    int* copies;
    int* moves;

    MoveTracked(int value, int& copies, int& moves)
        : value(value), copies(&copies), moves(&moves) {}

    explicit MoveTracked(const MoveTracked& other)
        : value(other.value), copies(other.copies), moves(other.moves) {
        ++*copies;
    }

    explicit MoveTracked(MoveTracked&& other) noexcept
        : value(std::exchange(other.value, -1)), copies(other.copies), moves(other.moves) {
        ++*moves;
    }

    // isolate the construction costs of dequeue from the heap's exchanges
    friend void swap(MoveTracked& a, MoveTracked& b) noexcept {
        std::ranges::swap(a.value, b.value);
        std::ranges::swap(a.copies, b.copies);
        std::ranges::swap(a.moves, b.moves);
    }
};

struct Priority {
    int value;

    explicit Priority(int value) : value(value) {}
    Priority(const Priority&) = default;
    Priority(Priority&& other) noexcept : value(std::exchange(other.value, -100)) {}
    Priority& operator=(Priority&&) noexcept = default;
};

struct FallibleComparator {
    const bool* fail_copy;
    const bool* fail_move;

    FallibleComparator(const bool& fail_copy, const bool& fail_move)
        : fail_copy(&fail_copy), fail_move(&fail_move) {}
    FallibleComparator(const FallibleComparator& other)
        : fail_copy(other.fail_copy), fail_move(other.fail_move) {
        if (*fail_copy) {
            throw std::runtime_error("comparator copy failed");
        }
    }
    FallibleComparator(FallibleComparator&& other)
        : fail_copy(other.fail_copy), fail_move(other.fail_move) {
        if (*fail_move) {
            throw std::runtime_error("comparator move failed");
        }
    }

    bool operator()(const Priority& a, const Priority& b) const noexcept {
        return a.value < b.value;
    }
};

template <typename Q>
concept PublicAppend = requires(Q& queue, const typename Q::value_type& value) {
    queue.append(value);
};

template <typename Q>
concept PublicIndex = requires(const Q& queue) { queue[0]; };

static_assert(std::derived_from<PriorityQueue<int, int>, Sequence<int>>);
static_assert(!PublicAppend<PriorityQueue<int, int>>);
static_assert(!PublicIndex<PriorityQueue<int, int>>);
static_assert(std::is_nothrow_move_constructible_v<PriorityQueue<int, int>>);
static_assert(std::is_nothrow_move_assignable_v<PriorityQueue<int, int>>);

}  // namespace

TEST(PriorityQueue, EmptyAndBounds) {
    PriorityQueue<int, int> queue;
    EXPECT_TRUE(queue.empty());
    EXPECT_EQ(queue.size(), 0u);
    EXPECT_THROW((void)queue.peek(), std::out_of_range);
    EXPECT_THROW((void)queue.peek_first(), std::out_of_range);
    EXPECT_THROW((void)queue.peek_last(), std::out_of_range);
    EXPECT_THROW((void)queue.dequeue(), std::logic_error);
    EXPECT_TRUE(queue.get_subsequence(0, 0)->empty());
    EXPECT_THROW((void)queue.get_subsequence(0, 1), std::out_of_range);
}

TEST(PriorityQueue, MinPriorityAndRank) {
    PriorityQueue<std::string, int> queue;
    queue.enqueue("first", 1);
    queue.enqueue("last", 9);
    queue.enqueue("second", 2);
    queue.enqueue("third", 4);

    EXPECT_EQ(queue.peek_first(), "first");
    EXPECT_EQ(queue.peek(1), "second");
    EXPECT_EQ(queue.peek(2), "third");
    EXPECT_EQ(queue.peek_last(), "last");
    EXPECT_EQ(&queue.peek(), &queue.peek_first());
    EXPECT_EQ(&queue.peek(3), &queue.peek_last());
    EXPECT_EQ(queue.size(), 4u);
    EXPECT_THROW((void)queue.peek(4), std::out_of_range);

    EXPECT_EQ(queue.dequeue(), "first");
    EXPECT_EQ(queue.dequeue(), "second");
    EXPECT_EQ(queue.dequeue(), "third");
    EXPECT_EQ(queue.dequeue(), "last");
    EXPECT_TRUE(queue.empty());
}

TEST(PriorityQueue, SupportsMaxPriorityAndClear) {
    PriorityQueue<int, int, std::greater<>> queue;
    queue.enqueue(30, 1);
    queue.enqueue(20, 5);
    queue.enqueue(10, 3);

    EXPECT_EQ(queue.peek_first(), 20);
    EXPECT_EQ(queue.peek(1), 10);
    EXPECT_EQ(queue.peek_last(), 30);
    EXPECT_EQ(queue.dequeue(), 20);
    queue.clear();
    EXPECT_TRUE(queue.empty());
    queue.enqueue(7, 1);
    EXPECT_EQ(queue.dequeue(), 7);
}

TEST(PriorityQueue, SubsequenceAndEqualPriorities) {
    PriorityQueue<std::string, int> queue;
    queue.enqueue("first", 2);
    queue.enqueue("second", 2);
    queue.enqueue("third", 2);
    queue.enqueue("fourth", 2);

    auto subsequence = queue.get_subsequence(1, 4);
    EXPECT_NE((dynamic_cast<PriorityQueue<std::string, int>*>(subsequence.get())), nullptr);
    ASSERT_EQ(subsequence->size(), 3u);
    for (std::size_t index = 0; index < subsequence->size(); ++index) {
        EXPECT_EQ(subsequence->get(index), queue.peek(index + 1));
    }
    EXPECT_EQ(&queue.peek_last(), &queue.peek(3));
    EXPECT_EQ(queue.size(), 4u);

    subsequence->append("independent");
    EXPECT_EQ(subsequence->get_first(), "independent");
    EXPECT_EQ(subsequence->size(), 4u);
    EXPECT_EQ(queue.size(), 4u);
    EXPECT_TRUE(queue.get_subsequence(2, 2)->empty());
    EXPECT_THROW((void)queue.get_subsequence(3, 1), std::out_of_range);
    EXPECT_THROW((void)queue.get_subsequence(0, 5), std::out_of_range);
}

TEST(PriorityQueue, SubsequencePreservesPrioritiesAndComparator) {
    using Queue = PriorityQueue<std::string, int, Direction>;
    Queue original(6, Direction{false});
    original.enqueue("outside", 10);
    original.enqueue("high", 9);
    original.enqueue("low", 4);
    original.enqueue("outside-low", 1);

    auto sequence = original.get_subsequence(1, 3);
    auto* queue = dynamic_cast<Queue*>(sequence.get());
    ASSERT_NE(queue, nullptr);
    ASSERT_EQ(queue->size(), 2u);

    queue->enqueue("middle", 7);
    sequence->append("default");
    EXPECT_EQ(queue->dequeue(), "high");
    EXPECT_EQ(queue->dequeue(), "middle");
    EXPECT_EQ(queue->dequeue(), "default");
    EXPECT_EQ(queue->dequeue(), "low");

    EXPECT_EQ(original.size(), 4u);
    EXPECT_EQ(original.peek_first(), "outside");
}

TEST(PriorityQueue, SubsequenceWithCopyOnlyPriority) {
    auto compare = [](const CopyOnly& a, const CopyOnly& b) noexcept {
        return a.value < b.value;
    };
    using Queue = PriorityQueue<int, CopyOnly, decltype(compare)>;
    Queue original(CopyOnly{3}, compare);
    original.enqueue(10, CopyOnly{1});
    original.enqueue(20, CopyOnly{5});

    auto sequence = original.get_subsequence(0, 2);
    auto* queue = dynamic_cast<Queue*>(sequence.get());
    ASSERT_NE(queue, nullptr);
    sequence->append(30);
    EXPECT_EQ(queue->dequeue(), 10);
    EXPECT_EQ(queue->dequeue(), 30);
    EXPECT_EQ(queue->dequeue(), 20);
}

TEST(PriorityQueue, OperationsThroughSequenceBase) {
    PriorityQueue<std::string, int> queue(10);
    Sequence<std::string>& sequence = queue;
    queue.enqueue("highest", 1);
    queue.enqueue("lowest", 20);
    sequence.append("appended");
    sequence.prepend("prepended");

    EXPECT_EQ(sequence.get_first(), "highest");
    EXPECT_EQ(sequence.get_last(), "lowest");
    EXPECT_EQ(&sequence.get(1), &queue.peek(1));
    ASSERT_TRUE(sequence.try_get(2).has_value());
    EXPECT_EQ(&sequence.try_get(2)->get(), &queue.peek(2));

    EXPECT_THROW(sequence.insert_at(1, "no"), std::logic_error);
    EXPECT_THROW(sequence.remove_at(0), std::logic_error);
    EXPECT_THROW(sequence.remove("appended"), std::logic_error);
    EXPECT_EQ(queue.size(), 4u);
}

TEST(PriorityQueue, ExplicitConstructionAndCopyOnlyDequeue) {
    PriorityQueue<CopyOnly, int> queue;
    queue.enqueue(1, 5);
    queue.enqueue(CopyOnly{2}, 1);

    EXPECT_EQ(queue.peek().value, 2);
    CopyOnly first = queue.dequeue();
    EXPECT_EQ(first.value, 2);
    EXPECT_EQ(queue.peek().value, 1);
    EXPECT_EQ(queue.dequeue().value, 1);
}

TEST(PriorityQueue, DequeueMovesWithoutCopyingWhenMoveIsNoThrow) {
    int copies = 0;
    int moves = 0;
    PriorityQueue<MoveTracked, int> queue;
    queue.enqueue(MoveTracked{10, copies, moves}, 2);
    queue.enqueue(MoveTracked{20, copies, moves}, 1);

    copies = 0;
    moves = 0;
    auto result = queue.dequeue();
    EXPECT_EQ(result.value, 20);
    EXPECT_EQ(copies, 0);
    EXPECT_EQ(moves, 2);
    ASSERT_EQ(queue.size(), 1u);
    EXPECT_EQ(queue.peek_first().value, 10);
    EXPECT_EQ(queue.dequeue().value, 10);
    EXPECT_TRUE(queue.empty());
}

TEST(PriorityQueue, DequeueWithThrowingPriorityCopyPreservesQueueOnFailure) {
    int copies = 0;
    int moves = 0;
    int priority_copies = 0;
    bool fail_copy = false;
    auto compare = [](const CopyFragile& a, const CopyFragile& b) noexcept {
        return a.value < b.value;
    };
    PriorityQueue<MoveTracked, CopyFragile, decltype(compare)> queue(
        CopyFragile{0, fail_copy, priority_copies}, compare);
    queue.enqueue(MoveTracked{10, copies, moves}, CopyFragile{2, fail_copy, priority_copies});
    queue.enqueue(MoveTracked{20, copies, moves}, CopyFragile{1, fail_copy, priority_copies});

    fail_copy = true;
    EXPECT_THROW((void)queue.dequeue(), std::runtime_error);
    ASSERT_EQ(queue.size(), 2u);
    EXPECT_EQ(queue.peek_first().value, 20);
    EXPECT_EQ(queue.peek_last().value, 10);

    fail_copy = false;
    copies = 0;
    moves = 0;
    priority_copies = 0;
    auto result = queue.dequeue();
    EXPECT_EQ(result.value, 20);
    EXPECT_EQ(copies, 1);
    EXPECT_EQ(moves, 1);
    EXPECT_EQ(priority_copies, 1);
    ASSERT_EQ(queue.size(), 1u);
    EXPECT_EQ(queue.peek_first().value, 10);
}

TEST(PriorityQueue, PeekAndDequeueExceptionGuarantees) {
    bool fail_copy = false;
    int copies = 0;
    PriorityQueue<CopyFragile, int> queue;
    queue.enqueue(CopyFragile{1, fail_copy, copies}, 2);
    queue.enqueue(CopyFragile{2, fail_copy, copies}, 1);
    const auto* first = &queue.peek_first();
    copies = 0;
    fail_copy = true;

    EXPECT_EQ(queue.peek(1).value, 1);
    EXPECT_EQ(queue.peek_last().value, 1);
    EXPECT_EQ(copies, 0);
    EXPECT_THROW((void)queue.dequeue(), std::runtime_error);
    EXPECT_THROW((void)queue.get_subsequence(0, 2), std::runtime_error);
    ASSERT_EQ(queue.size(), 2u);
    EXPECT_EQ(&queue.peek_first(), first);
    EXPECT_EQ(queue.peek_first().value, 2);

    fail_copy = false;
    auto result = queue.dequeue();
    EXPECT_EQ(result.value, 2);
    EXPECT_EQ(copies, 1);
    ASSERT_EQ(queue.size(), 1u);
    EXPECT_EQ(queue.peek_first().value, 1);
}

TEST(PriorityQueue, CopiesAndMovesComparatorAndDefaultPriority) {
    PriorityQueue<int, int, Direction> original(3, Direction{true});
    original.enqueue(10, 5);
    original.enqueue(20, 1);

    auto copy = original;
    Sequence<int>& copy_base = copy;
    copy_base.append(30);
    EXPECT_EQ(copy.peek(1), 30);
    EXPECT_EQ(original.size(), 2u);

    PriorityQueue<int, int, Direction> assigned(100, Direction{false});
    assigned.enqueue(-1, 100);
    assigned = original;
    Sequence<int>& assigned_base = assigned;
    assigned_base.append(40);
    EXPECT_EQ(assigned.peek_first(), 20);
    EXPECT_EQ(assigned.peek(1), 40);

    auto moved = std::move(assigned);
    EXPECT_TRUE(assigned.empty());
    PriorityQueue<int, int, Direction> target(50, Direction{false});
    target = std::move(moved);
    EXPECT_TRUE(moved.empty());
    Sequence<int>& target_base = target;
    target_base.append(50);
    EXPECT_EQ(target.peek_first(), 20);
    EXPECT_EQ(target.peek_last(), 10);
    EXPECT_EQ(target.size(), 4u);
}

TEST(PriorityQueue, FailedCopyAssignmentPreservesDefaultPriorityAndOrder) {
    bool fail_destination_copy = false;
    bool fail_source_copy = false;
    int copies = 0;
    PriorityQueue<CopyFragile, int, Direction> destination(8, Direction{false});
    destination.enqueue(CopyFragile{1, fail_destination_copy, copies}, 9);
    destination.enqueue(CopyFragile{2, fail_destination_copy, copies}, 7);
    PriorityQueue<CopyFragile, int, Direction> source(0, Direction{true});
    source.enqueue(CopyFragile{3, fail_source_copy, copies}, 1);
    fail_source_copy = true;

    EXPECT_THROW(destination = source, std::runtime_error);
    Sequence<CopyFragile>& base = destination;
    const CopyFragile value{4, fail_destination_copy, copies};
    base.append(value);
    EXPECT_EQ(destination.peek_first().value, 1);
    EXPECT_EQ(destination.peek(1).value, 4);
    EXPECT_EQ(destination.peek_last().value, 2);
    EXPECT_EQ(source.size(), 1u);
}

TEST(PriorityQueue, FailedMoveConstructionPreservesSourceDefaultPriority) {
    bool fail_copy = false;
    bool fail_move = true;
    using Queue = PriorityQueue<int, Priority, FallibleComparator>;
    static_assert(std::is_move_constructible_v<Queue>);
    static_assert(!std::is_nothrow_move_constructible_v<Queue>);
    Queue source(Priority{3}, FallibleComparator{fail_copy, fail_move});
    source.enqueue(10, 1);
    source.enqueue(20, 5);

    EXPECT_EQ(source.get_subsequence(0, 1)->get_first(), 10);
    fail_copy = true;
    EXPECT_THROW((void)source.get_subsequence(0, 1), std::runtime_error);
    EXPECT_THROW(Queue(std::move(source)), std::runtime_error);
    Sequence<int>& base = source;
    base.append(30);
    EXPECT_EQ(source.peek_first(), 10);
    EXPECT_EQ(source.peek(1), 30);
    EXPECT_EQ(source.peek_last(), 20);
}

TEST(PriorityQueue, RejectsNullFunctionComparator) {
    using Function = bool (*)(int, int) noexcept;
    using Queue = PriorityQueue<int, int, Function>;
    EXPECT_THROW(Queue(0, nullptr), std::invalid_argument);
    Queue queue(0, +[](int a, int b) noexcept { return a < b; });
    queue.enqueue(1, 1);
    EXPECT_EQ(queue.dequeue(), 1);
}

TEST(PriorityQueue, RankedAccessWithMoveOnlyComparator) {
    auto compare = [ascending = std::make_unique<bool>(true)](int a, int b) noexcept {
        return *ascending ? a < b : a > b;
    };
    using Queue = PriorityQueue<int, int, decltype(compare)>;
    static_assert(!std::is_copy_constructible_v<Queue>);
    static_assert(std::is_nothrow_move_constructible_v<Queue>);

    Queue queue(0, std::move(compare));
    queue.enqueue(30, 3);
    queue.enqueue(10, 1);
    queue.enqueue(20, 2);
    EXPECT_EQ(queue.peek(1), 20);
    EXPECT_EQ(queue.peek_last(), 30);
    EXPECT_THROW((void)queue.get_subsequence(0, 2), std::logic_error);
    EXPECT_EQ(queue.size(), 3u);

    auto moved = std::move(queue);
    EXPECT_TRUE(queue.empty());
    EXPECT_EQ(moved.dequeue(), 10);
}
