#include "containers/dynamic_array.hpp"

#include <gtest/gtest.h>

#include <memory>
#include <stdexcept>
#include <utility>

namespace {

struct CopyOnly {
    int value;

    explicit CopyOnly(int value) : value(value) {}
    CopyOnly(const CopyOnly&) = default;
    CopyOnly(CopyOnly&&) = delete;
    CopyOnly& operator=(const CopyOnly&) = delete;
    CopyOnly& operator=(CopyOnly&&) = delete;
};

struct MoveOnlyNonAssignable {
    std::unique_ptr<int> value;

    explicit MoveOnlyNonAssignable(int value) : value(std::make_unique<int>(value)) {}
    MoveOnlyNonAssignable(MoveOnlyNonAssignable&&) noexcept = default;
    MoveOnlyNonAssignable& operator=(MoveOnlyNonAssignable&&) = delete;
};

struct CopyPreferred {
    static inline int live_count = 0;
    int value;
    bool fail_copy;

    explicit CopyPreferred(int value, bool fail_copy = false)
        : value(value), fail_copy(fail_copy) {
        ++live_count;
    }

    CopyPreferred(const CopyPreferred& other)
        : value(other.value), fail_copy(other.fail_copy) {
        if (fail_copy) {
            throw std::runtime_error("copy failed");
        }
        ++live_count;
    }

    CopyPreferred(CopyPreferred&& other)
        : value(std::exchange(other.value, -1)), fail_copy(other.fail_copy) {
        throw std::runtime_error("move failed");
    }

    CopyPreferred& operator=(const CopyPreferred&) = delete;
    CopyPreferred& operator=(CopyPreferred&&) = delete;
    ~CopyPreferred() { --live_count; }
};

}  // namespace

TEST(DynamicArray, InsertAndEraseStayInPlaceWithSpareCapacity) {
    DynamicArray<int> array;
    array.reserve(8);
    array.push_back(1);
    array.push_back(3);
    auto* first = &array[0];

    array.insert(1, 2);
    ASSERT_EQ(array.size(), 3u);
    EXPECT_EQ(&array[0], first);
    EXPECT_EQ(array[0], 1);
    EXPECT_EQ(array[1], 2);
    EXPECT_EQ(array[2], 3);

    array.erase(1);
    EXPECT_EQ(array.size(), 2u);
    EXPECT_EQ(&array[0], first);
    EXPECT_EQ(array[1], 3);
    EXPECT_EQ(array.capacity(), 8u);
}

TEST(DynamicArray, CopyOnlyElementsWithSpareCapacity) {
    DynamicArray<CopyOnly> array;
    array.reserve(5);
    array.emplace_back(1);
    array.emplace_back(3);

    array.insert(1, CopyOnly{2});
    ASSERT_EQ(array.size(), 3u);
    EXPECT_EQ(array.capacity(), 5u);
    EXPECT_EQ(array[0].value, 1);
    EXPECT_EQ(array[1].value, 2);
    EXPECT_EQ(array[2].value, 3);

    array.erase(1);
    ASSERT_EQ(array.size(), 2u);
    EXPECT_EQ(array.capacity(), 5u);
    EXPECT_EQ(array[0].value, 1);
    EXPECT_EQ(array[1].value, 3);
}

TEST(DynamicArray, CopyOnlyElementsWithGrowth) {
    DynamicArray<CopyOnly> array;
    array.reserve(1);
    array.emplace_back(3);

    array.insert(0, array[0]);
    array.insert(array.size(), CopyOnly{4});

    ASSERT_EQ(array.size(), 3u);
    EXPECT_GE(array.capacity(), 3u);
    EXPECT_EQ(array[0].value, 3);
    EXPECT_EQ(array[1].value, 3);
    EXPECT_EQ(array[2].value, 4);
}

TEST(DynamicArray, RelocatesMoveOnlyNonAssignableElements) {
    DynamicArray<MoveOnlyNonAssignable> array;
    array.reserve(4);
    array.emplace_back(1);
    array.emplace_back(3);

    array.insert(1, 2);
    ASSERT_EQ(array.size(), 3u);
    EXPECT_EQ(*array[0].value, 1);
    EXPECT_EQ(*array[1].value, 2);
    EXPECT_EQ(*array[2].value, 3);

    array.erase(0);
    ASSERT_EQ(array.size(), 2u);
    EXPECT_EQ(*array[0].value, 2);
    EXPECT_EQ(*array[1].value, 3);
}

TEST(DynamicArray, InsertCopiesWhenMoveCouldThrow) {
    DynamicArray<CopyPreferred> array;
    array.reserve(4);
    array.emplace_back(1);
    array.emplace_back(3);

    array.insert(1, std::move(array[0]));
    ASSERT_EQ(array.size(), 3u);
    EXPECT_EQ(array[0].value, 1);
    EXPECT_EQ(array[1].value, 1);
    EXPECT_EQ(array[2].value, 3);
}

TEST(DynamicArray, FailedRebuildPreservesStorageAndValues) {
    for (std::size_t capacity : {2u, 4u}) {
        DynamicArray<CopyPreferred> array;
        array.reserve(capacity);
        array.emplace_back(1);
        array.emplace_back(3, true);
        auto* first = &array[0];
        const int live_before = CopyPreferred::live_count;

        EXPECT_THROW(array.insert(1, std::move(array[0])), std::runtime_error);
        EXPECT_EQ(CopyPreferred::live_count, live_before);
        EXPECT_THROW(array.erase(0), std::runtime_error);
        EXPECT_EQ(CopyPreferred::live_count, live_before);
        ASSERT_EQ(array.size(), 2u);
        EXPECT_EQ(array.capacity(), capacity);
        EXPECT_EQ(&array[0], first);
        EXPECT_EQ(array[0].value, 1);
        EXPECT_EQ(array[1].value, 3);

        array.erase(1);
        ASSERT_EQ(array.size(), 1u);
        EXPECT_EQ(&array[0], first);
        EXPECT_EQ(array[0].value, 1);
    }
    EXPECT_EQ(CopyPreferred::live_count, 0);
}
