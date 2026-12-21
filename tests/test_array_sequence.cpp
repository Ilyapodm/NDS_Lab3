#include "containers/array_sequence.hpp"

#include <gtest/gtest.h>

#include <concepts>
#include <stdexcept>
#include <string>
#include <utility>

namespace {

struct Task {
    int priority;
    std::string name;

    explicit Task(int priority, std::string name = {})
        : priority(priority), name(std::move(name)) {}

    Task(long priority) : priority(static_cast<int>(priority) + 1000) {}
};

struct NonAssignable {
    int value;
    bool fail_copy;

    explicit NonAssignable(int value, bool fail_copy = false)
        : value(value), fail_copy(fail_copy) {}

    NonAssignable(const NonAssignable& other)
        : value(other.value), fail_copy(other.fail_copy) {
        if (fail_copy) {
            throw std::runtime_error("copy failed");
        }
    }

    NonAssignable(NonAssignable&& other)
        : value(std::exchange(other.value, -1)), fail_copy(other.fail_copy) {
        throw std::runtime_error("move failed");
    }
    NonAssignable& operator=(const NonAssignable&) = delete;
    NonAssignable& operator=(NonAssignable&&) = delete;
};

struct CopyOnly {
    int value;

    explicit CopyOnly(int value) : value(value) {}
    CopyOnly(const CopyOnly&) = default;
    CopyOnly(CopyOnly&&) = delete;
    CopyOnly& operator=(const CopyOnly&) = delete;
    CopyOnly& operator=(CopyOnly&&) = delete;
};

static_assert(std::derived_from<ArraySequence<int>, Sequence<int>>);
static_assert(sequence_detail::SequenceElement<NonAssignable>);
static_assert(sequence_detail::SequenceElement<CopyOnly>);

}  // namespace

TEST(ArraySequence, EmptyAndBounds) {
    ArraySequence<int> sequence;
    EXPECT_TRUE(sequence.empty());
    EXPECT_FALSE(sequence.try_get_first().has_value());
    EXPECT_FALSE(sequence.try_get_last().has_value());
    EXPECT_THROW((void)sequence.get_first(), std::out_of_range);
    EXPECT_THROW((void)sequence.get_last(), std::out_of_range);
    EXPECT_THROW(sequence.insert_at(1, 5), std::out_of_range);
    EXPECT_THROW(sequence.remove_at(0), std::out_of_range);
}

TEST(ArraySequence, OperationsThroughBaseInterface) {
    ArraySequence<int> array;
    Sequence<int>& sequence = array;

    sequence.append(2);
    sequence.prepend(1);
    sequence.insert_at(1, 3);
    sequence.append(3);

    EXPECT_EQ(sequence.size(), 4u);
    EXPECT_EQ(sequence.get_first(), 1);
    EXPECT_EQ(sequence.get_last(), 3);
    ASSERT_TRUE(sequence.try_get(2).has_value());
    EXPECT_EQ(sequence.try_get(2)->get(), 2);
    EXPECT_FALSE(sequence.try_get(4).has_value());

    sequence.remove(3);
    EXPECT_EQ(sequence.get(1), 2);
    EXPECT_EQ(sequence.size(), 3u);
    sequence.remove(99);
    EXPECT_EQ(sequence.size(), 3u);
    sequence.remove_at(0);
    EXPECT_EQ(sequence.get_first(), 2);
    EXPECT_EQ(sequence.get_last(), 3);
}

TEST(ArraySequence, BaseAccessReturnsBorrowedReferences) {
    ArraySequence<int> array;
    array.append(4);
    array.append(8);
    const Sequence<int>& sequence = array;

    static_assert(std::same_as<decltype(sequence.get(0)), const int&>);
    EXPECT_EQ(&sequence.get_first(), &array[0]);
    EXPECT_EQ(&sequence.get_last(), &array[1]);
    EXPECT_EQ(&sequence[1], &array[1]);

    auto reference = sequence.try_get(1);
    ASSERT_TRUE(reference.has_value());
    EXPECT_EQ(&reference->get(), &array[1]);
    array[1] = 9;
    EXPECT_EQ(reference->get(), 9);
    EXPECT_EQ(sequence.try_get_last()->get(), 9);
}

TEST(ArraySequence, PreservesArrayAccessAndEmplace) {
    ArraySequence<Task> sequence;
    sequence.reserve(4);
    sequence.append(2);
    sequence.emplace(3, "task");
    sequence.insert_at(1, 1);

    ASSERT_EQ(sequence.size(), 3u);
    EXPECT_GE(sequence.capacity(), 4u);
    EXPECT_EQ(sequence.at(0).priority, 2);
    EXPECT_EQ(sequence.at(1).priority, 1);
    EXPECT_EQ(sequence.at(2).name, "task");
    sequence[0].priority = 8;
    EXPECT_EQ(sequence.get_first().priority, 8);

    EXPECT_THROW(sequence.remove(Task{8}), std::logic_error);
    sequence.erase_at(1);
    sequence.pop_back();
    ASSERT_EQ(sequence.size(), 1u);
    sequence.clear();
    EXPECT_TRUE(sequence.empty());
}

TEST(ArraySequence, SubsequenceIsIndependentAndHalfOpen) {
    ArraySequence<int> sequence;
    sequence.append(1);
    sequence.append(2);
    sequence.append(3);
    sequence.append(4);

    auto subsequence = sequence.get_subsequence(1, 3);
    ASSERT_EQ(subsequence->size(), 2u);
    EXPECT_EQ(subsequence->get_first(), 2);
    EXPECT_EQ(subsequence->get_last(), 3);

    subsequence->append(5);
    sequence[1] = 9;
    EXPECT_EQ(subsequence->get_first(), 2);
    EXPECT_EQ(sequence.size(), 4u);
    EXPECT_TRUE(sequence.get_subsequence(4, 4)->empty());
    EXPECT_THROW((void)sequence.get_subsequence(3, 2), std::out_of_range);
    EXPECT_THROW((void)sequence.get_subsequence(0, 5), std::out_of_range);
}

TEST(ArraySequence, SupportsCopyableNonAssignableElements) {
    ArraySequence<NonAssignable> sequence;
    sequence.emplace(1);
    sequence.emplace(3);
    sequence.insert_at(1, 2);

    ASSERT_EQ(sequence.size(), 3u);
    EXPECT_EQ(sequence[0].value, 1);
    EXPECT_EQ(sequence[1].value, 2);
    EXPECT_EQ(sequence[2].value, 3);

    sequence.erase_at(1);
    ASSERT_EQ(sequence.size(), 2u);
    EXPECT_EQ(sequence[0].value, 1);
    EXPECT_EQ(sequence[1].value, 3);
}

TEST(ArraySequence, SupportsCopyOnlyElements) {
    ArraySequence<CopyOnly> sequence;
    Sequence<CopyOnly>& base = sequence;
    sequence.append(CopyOnly{1});
    sequence.emplace(3);
    sequence.insert_at(1, CopyOnly{2});

    ASSERT_EQ(base.size(), 3u);
    EXPECT_EQ(base.get(1).value, 2);
    auto subsequence = base.get_subsequence(1, 3);
    EXPECT_EQ(subsequence->get_first().value, 2);

    base.remove_at(0);
    EXPECT_EQ(base.get_first().value, 2);
}

TEST(ArraySequence, FailedRebuildPreservesOriginalSequence) {
    ArraySequence<NonAssignable> sequence;
    sequence.reserve(4);
    sequence.emplace(1);
    sequence.emplace(3, true);

    EXPECT_THROW(sequence.insert_at(1, std::move(sequence[0])), std::runtime_error);
    EXPECT_THROW(sequence.erase_at(0), std::runtime_error);
    ASSERT_EQ(sequence.size(), 2u);
    EXPECT_EQ(sequence[0].value, 1);
    EXPECT_EQ(sequence[1].value, 3);
    ASSERT_TRUE(sequence.try_get_last().has_value());
    EXPECT_EQ(&sequence.try_get_last()->get(), &sequence[1]);
}
