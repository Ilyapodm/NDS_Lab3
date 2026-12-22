#include "containers/binary_heap.hpp"

#include <gtest/gtest.h>

#include <functional>
#include <initializer_list>
#include <memory>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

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

struct CopyExtractValue {
    int priority;
    const bool* fail_copy;
    int* copies;

    CopyExtractValue(int priority, const bool& fail_copy, int& copies)
        : priority(priority), fail_copy(&fail_copy), copies(&copies) {}

    explicit CopyExtractValue(const CopyExtractValue& other)
        : priority(other.priority), fail_copy(other.fail_copy), copies(other.copies) {
        if (*fail_copy) {
            throw std::runtime_error("copy failed");
        }
        ++*copies;
    }

    CopyExtractValue(CopyExtractValue&&) = delete;

    // count only extraction, not exchanges during heap maintenance
    friend void swap(CopyExtractValue& a, CopyExtractValue& b) noexcept {
        std::ranges::swap(a.priority, b.priority);
        std::ranges::swap(a.fail_copy, b.fail_copy);
        std::ranges::swap(a.copies, b.copies);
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
    EXPECT_THROW((void)heap.extract(), std::logic_error);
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
    const auto* first = moved.top().get();
    auto extracted = moved.extract();
    ASSERT_EQ(extracted.get(), first);
    EXPECT_EQ(*extracted, 2);
    EXPECT_EQ(*moved.top(), 5);
}

TEST(BinaryHeap, ExtractMovesWhenCopyWouldThrow) {
    BinaryHeap<ThrowingCopyValue, ValueComparator> heap(ValueComparator{false});
    heap.emplace(2, true);
    heap.emplace(7, true);
    heap.emplace(4, true);

    for (int expected : {7, 4, 2}) {
        ASSERT_FALSE(heap.empty());
        auto result = heap.extract();
        EXPECT_EQ(result.priority, expected);
    }
    EXPECT_TRUE(heap.empty());
}

TEST(BinaryHeap, ExtractCopiesOnceAndPreservesHeapOnFailure) {
    bool fail_copy = false;
    int copies = 0;
    auto compare = [](const CopyExtractValue& a, const CopyExtractValue& b) noexcept {
        return a.priority < b.priority;
    };
    BinaryHeap<CopyExtractValue, decltype(compare)> heap(compare);
    heap.emplace(5, fail_copy, copies);
    heap.emplace(1, fail_copy, copies);
    heap.emplace(3, fail_copy, copies);

    const auto* first = &heap.top();
    fail_copy = true;
    EXPECT_THROW((void)heap.extract(), std::runtime_error);
    ASSERT_EQ(heap.size(), 3u);
    EXPECT_EQ(&heap.top(), first);
    EXPECT_EQ(heap.top().priority, 1);

    fail_copy = false;
    copies = 0;
    auto result = heap.extract();
    EXPECT_EQ(result.priority, 1);
    EXPECT_EQ(copies, 1);
    ASSERT_EQ(heap.size(), 2u);
    EXPECT_EQ(heap.top().priority, 3);
    EXPECT_EQ(heap.extract().priority, 3);
    EXPECT_EQ(heap.extract().priority, 5);
    EXPECT_TRUE(heap.empty());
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

TEST(BinaryHeap, RankedAccessAndTraversal) {
    BinaryHeap<int, std::less<>> heap;
    for (int value : {1, 4, 2, 9, 7, 3, 5}) {
        heap.push(value);
    }

    const std::vector<int> ordered{1, 2, 3, 4, 5, 7, 9};
    for (std::size_t index = 0; index < ordered.size(); ++index) {
        EXPECT_EQ(heap.ranked_at(index), ordered[index]);
    }
    EXPECT_EQ(&heap.ranked_at(0), &heap.top());
    EXPECT_EQ(&heap.lowest_priority(), &heap.ranked_at(heap.size() - 1));

    std::vector<int> visited;
    heap.for_each_ranked(2, 5, [&](const int& value) { visited.push_back(value); });
    EXPECT_EQ(visited, (std::vector<int>{3, 4, 5}));
    EXPECT_EQ(heap.size(), ordered.size());
    for (int expected : ordered) {
        EXPECT_EQ(heap.top(), expected);
        heap.pop();
    }
}

TEST(BinaryHeap, RankedAccessDoesNotCopyAndHandlesTies) {
    auto compare = [](const std::unique_ptr<int>& a, const std::unique_ptr<int>& b) noexcept {
        return *a < *b;
    };
    BinaryHeap<std::unique_ptr<int>, decltype(compare)> heap(compare);
    heap.emplace(std::make_unique<int>(2));
    heap.emplace(std::make_unique<int>(2));
    heap.emplace(std::make_unique<int>(2));

    const auto* first = &heap.ranked_at(0);
    const auto* second = &heap.ranked_at(1);
    const auto* last = &heap.ranked_at(2);
    EXPECT_NE(first, second);
    EXPECT_NE(second, last);
    EXPECT_NE(first, last);
    EXPECT_EQ(last, &heap.lowest_priority());

    std::vector<const std::unique_ptr<int>*> visited;
    heap.for_each_ranked(0, 3, [&](const auto& value) { visited.push_back(&value); });
    EXPECT_EQ(visited, (std::vector{first, second, last}));
    EXPECT_EQ(heap.size(), 3u);
}

TEST(BinaryHeap, RankedBoundsAndThrowingVisitor) {
    BinaryHeap<int> heap;
    EXPECT_THROW((void)heap.ranked_at(0), std::out_of_range);
    EXPECT_THROW((void)heap.lowest_priority(), std::out_of_range);
    heap.for_each_ranked(0, 0, [](int) { ADD_FAILURE(); });

    heap.push(1);
    heap.push(5);
    EXPECT_THROW((void)heap.ranked_at(2), std::out_of_range);
    EXPECT_THROW(heap.for_each_ranked(1, 0, [](int) {}), std::out_of_range);
    EXPECT_THROW(heap.for_each_ranked(0, 3, [](int) {}), std::out_of_range);
    EXPECT_THROW(heap.for_each_ranked(0, 2, [](int value) {
        if (value == 1) {
            throw std::runtime_error("visitor failed");
        }
    }), std::runtime_error);
    EXPECT_EQ(heap.top(), 5);
    EXPECT_EQ(heap.size(), 2u);
}
