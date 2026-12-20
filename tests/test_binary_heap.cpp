#include "containers/binary_heap.hpp"

#include <gtest/gtest.h>

#include <functional>
#include <initializer_list>
#include <memory>
#include <stdexcept>
#include <string>
#include <utility>

namespace {

struct Direction {
    bool ascending;

    bool operator()(int a, int b) const noexcept {
        return ascending ? a < b : a > b;
    }
};

struct Task {
    int priority;
    std::string name;

    explicit Task(int priority, std::string name = {})
        : priority(priority), name(std::move(name)) {}
};

struct ThrowingCopyValue {
    int priority;
    bool fail_copy;

    explicit ThrowingCopyValue(int priority, bool fail_copy = false)
        : priority(priority), fail_copy(fail_copy) {}

    ThrowingCopyValue(const ThrowingCopyValue& other)
        : priority(other.priority), fail_copy(other.fail_copy) {
        if (fail_copy) {
            throw std::runtime_error("copy failed");
        }
    }

    ThrowingCopyValue(ThrowingCopyValue&&) noexcept = default;
    ThrowingCopyValue& operator=(ThrowingCopyValue&&) noexcept = default;
};

struct ValueComparator {
    bool ascending;

    bool operator()(const ThrowingCopyValue& a, const ThrowingCopyValue& b) const noexcept {
        return ascending ? a.priority < b.priority : a.priority > b.priority;
    }
};

struct ThrowingMoveComparator {
    const bool* fail_move;

    explicit ThrowingMoveComparator(const bool& fail_move) : fail_move(&fail_move) {}
    ThrowingMoveComparator(const ThrowingMoveComparator&) noexcept = default;

    ThrowingMoveComparator(ThrowingMoveComparator&& other) : fail_move(other.fail_move) {
        if (*fail_move) {
            throw std::runtime_error("move failed");
        }
    }

    bool operator()(int a, int b) const noexcept {
        return a > b;
    }
};

}  // namespace

TEST(BinaryHeap, EmptyHeap) {
    BinaryHeap<int> heap;

    EXPECT_TRUE(heap.empty());
    EXPECT_EQ(heap.size(), 0u);
    EXPECT_THROW(heap.top(), std::logic_error);
    EXPECT_THROW(heap.pop(), std::logic_error);
}

TEST(BinaryHeap, PushAndPopMaxHeap) {
    BinaryHeap<int> heap;
    for (int value : {3, -1, 8, 3, 4}) {
        heap.push(value);
    }

    EXPECT_EQ(heap.size(), 5u);
    for (int value : {8, 4, 3, 3, -1}) {
        ASSERT_FALSE(heap.empty());
        EXPECT_EQ(heap.top(), value);
        heap.pop();
    }
    EXPECT_TRUE(heap.empty());
}

TEST(BinaryHeap, HeapifyMinHeap) {
    DynamicArray<int> values;
    for (int value : {7, 2, 5, -1, 2}) {
        values.push_back(value);
    }

    BinaryHeap<int, std::less<>> heap(std::less<>{}, std::move(values));
    for (int value : {-1, 2, 2, 5, 7}) {
        ASSERT_FALSE(heap.empty());
        EXPECT_EQ(heap.top(), value);
        heap.pop();
    }
    EXPECT_TRUE(heap.empty());
}

TEST(BinaryHeap, HeapifyEmptyAndSingleElement) {
    BinaryHeap<int> empty_heap(std::greater<>{}, DynamicArray<int>{});
    EXPECT_TRUE(empty_heap.empty());

    DynamicArray<int> values;
    values.push_back(42);
    BinaryHeap<int> heap(std::greater<>{}, std::move(values));
    ASSERT_EQ(heap.size(), 1u);
    EXPECT_EQ(heap.top(), 42);
    heap.pop();
    EXPECT_TRUE(heap.empty());
}

TEST(BinaryHeap, ClearAndReuse) {
    BinaryHeap<int> heap;
    heap.push(3);
    heap.push(8);
    heap.clear();

    EXPECT_TRUE(heap.empty());
    heap.push(1);
    EXPECT_EQ(heap.top(), 1);
    EXPECT_EQ(heap.size(), 1u);
}

TEST(BinaryHeap, PushAndEmplaceCustomType) {
    auto compare = [](const Task& a, const Task& b) noexcept {
        return a.priority < b.priority;
    };
    BinaryHeap<Task, decltype(compare)> heap(compare);

    heap.push(3);
    heap.emplace(1, "first");
    ASSERT_EQ(heap.size(), 2u);
    EXPECT_EQ(heap.top().priority, 1);
    EXPECT_EQ(heap.top().name, "first");
    heap.pop();
    EXPECT_EQ(heap.top().priority, 3);
}

TEST(BinaryHeap, CopyConstructionAndAssignment) {
    BinaryHeap<int, Direction> original(Direction{true});
    original.push(9);
    original.push(1);

    auto copy = original;
    EXPECT_EQ(copy.top(), 1);
    copy.push(0);
    EXPECT_EQ(copy.top(), 0);
    copy.pop();
    copy.pop();
    EXPECT_EQ(copy.top(), 9);
    EXPECT_EQ(original.top(), 1);
    EXPECT_EQ(original.size(), 2u);

    BinaryHeap<int, Direction> assigned(Direction{false});
    assigned.push(42);
    assigned = original;
    assigned.push(0);
    EXPECT_EQ(assigned.top(), 0);
    EXPECT_EQ(original.top(), 1);
}

TEST(BinaryHeap, MoveConstructionAndAssignment) {
    BinaryHeap<int, Direction> original(Direction{true});
    original.push(9);
    original.push(1);

    auto moved = std::move(original);
    EXPECT_TRUE(original.empty());
    ASSERT_EQ(moved.size(), 2u);
    EXPECT_EQ(moved.top(), 1);
    moved.push(0);
    EXPECT_EQ(moved.top(), 0);
    moved.pop();

    BinaryHeap<int, Direction> assigned(Direction{false});
    assigned.push(42);
    assigned = std::move(moved);
    EXPECT_TRUE(moved.empty());
    ASSERT_EQ(assigned.size(), 2u);
    assigned.push(0);
    EXPECT_EQ(assigned.top(), 0);
    assigned.pop();
    EXPECT_EQ(assigned.top(), 1);
    assigned.pop();
    EXPECT_EQ(assigned.top(), 9);
}

TEST(BinaryHeap, MoveOnlyValues) {
    auto compare = [](const std::unique_ptr<int>& a, const std::unique_ptr<int>& b) noexcept {
        return *a < *b;
    };
    BinaryHeap<std::unique_ptr<int>, decltype(compare)> heap(compare);
    heap.push(std::make_unique<int>(5));
    heap.emplace(std::make_unique<int>(2));

    auto moved = std::move(heap);
    EXPECT_TRUE(heap.empty());
    ASSERT_EQ(moved.size(), 2u);
    EXPECT_EQ(*moved.top(), 2);
    moved.pop();
    EXPECT_EQ(*moved.top(), 5);
}

TEST(BinaryHeap, FailedCopyAssignmentPreservesHeap) {
    BinaryHeap<ThrowingCopyValue, ValueComparator> destination(ValueComparator{false});
    destination.emplace(9);
    destination.emplace(1);

    BinaryHeap<ThrowingCopyValue, ValueComparator> source(ValueComparator{true});
    source.emplace(2, true);
    source.emplace(8);

    EXPECT_THROW(destination = source, std::runtime_error);

    ASSERT_EQ(destination.size(), 2u);
    destination.emplace(5);
    EXPECT_EQ(destination.top().priority, 9);
    destination.pop();
    EXPECT_EQ(destination.top().priority, 5);
    ASSERT_EQ(source.size(), 2u);
    EXPECT_EQ(source.top().priority, 2);
}

TEST(BinaryHeap, MoveConstructionUsesComparatorCopyWhenMoveCanThrow) {
    bool fail_move = false;
    BinaryHeap<int, ThrowingMoveComparator> original(ThrowingMoveComparator{fail_move});
    original.push(3);
    original.push(7);

    fail_move = true;
    auto moved = std::move(original);

    EXPECT_TRUE(original.empty());
    ASSERT_EQ(moved.size(), 2u);
    EXPECT_EQ(moved.top(), 7);
}
