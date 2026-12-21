#pragma once

#include <cstddef>
#include <memory>
#include <type_traits>
#include <concepts>

template <typename T>
class DynamicArray {
    static_assert(std::is_object_v<T> && !std::is_array_v<T>
                      && !std::is_const_v<T> && !std::is_volatile_v<T>,
                  "DynamicArray requires a non-cv-qualified, non-array object type");
    static_assert(std::is_nothrow_destructible_v<T>,
                  "DynamicArray requires a nonthrowing destructor");

    // a throwing move can only be avoided when the element is copy constructible
    static constexpr bool can_relocate =
        std::is_nothrow_move_constructible_v<T> || std::is_copy_constructible_v<T>;
    // insertion constructs the old tail in spare storage and assigns into live slots
    static constexpr bool can_shift =
        std::is_nothrow_move_constructible_v<T> && std::is_nothrow_move_assignable_v<T>;

public:
    DynamicArray() noexcept = default;
    DynamicArray(const DynamicArray& other) requires std::is_copy_constructible_v<T>;
    DynamicArray& operator=(const DynamicArray& other) requires std::is_copy_constructible_v<T>;
    DynamicArray(DynamicArray&& other) noexcept;
    DynamicArray& operator=(DynamicArray&& other) noexcept;

    [[nodiscard]] std::size_t size() const noexcept;
    [[nodiscard]] std::size_t capacity() const noexcept;
    [[nodiscard]] bool empty() const noexcept;

    T& operator[](std::size_t index) noexcept;
    const T& operator[](std::size_t index) const noexcept;
    T& at(std::size_t index);
    const T& at(std::size_t index) const;

    void reserve(std::size_t requested_capacity) requires can_relocate;
    void push_back(const T& value) requires std::is_copy_constructible_v<T>;
    void push_back(T&& value) requires can_relocate;

    template <typename... Args>
    void emplace_back(Args&&... args) requires (can_relocate && std::constructible_from<T, Args&&...>);

    template <typename U>
    void insert(std::size_t index, U&& value)
        requires (can_relocate &&
                  (std::is_constructible_v<T, U&&> || std::same_as<U&&, T&&>));

    void erase(std::size_t index) requires (can_relocate || std::is_nothrow_move_assignable_v<T>);

    // requires a nonempty array and never allocates during rollback
    void pop_back() noexcept;
    void clear() noexcept;

private:
    // keep the live count with the allocation so a failed build cleans up its own prefix
    // use agrecation as well
    struct BufferDeleter {
        std::size_t capacity = 0;
        std::size_t size = 0;

        void destroy_elements(T* data) noexcept;
        void operator()(T* data) noexcept;
    };

    using buffer_type = std::unique_ptr<T[], BufferDeleter>;
    buffer_type buffer_;

    static buffer_type allocate_buffer(std::size_t capacity);
    [[nodiscard]] std::size_t next_capacity() const;
    void check_index(std::size_t index) const;

    template <typename... Args>
    static void append_to(buffer_type& buffer, Args&&... args);

    template <typename U>
    void push_back_impl(U&& value);

    template <typename U>
    void insert_impl(std::size_t index, U&& value);

    template <typename... Args>
    void insert_in_new_buffer(std::size_t index, std::size_t new_capacity, Args&&... args);
};

#include "dynamic_array.tpp"
