#pragma once

#include "dynamic_array.hpp"

#include <cassert>
#include <stdexcept>
#include <utility>

template <typename T>
void DynamicArray<T>::BufferDeleter::destroy_elements(T* data) noexcept {
    while (size != 0) {
        --size;
        std::destroy_at(data + size);
    }
}

template <typename T>
void DynamicArray<T>::BufferDeleter::operator()(T* data) noexcept {
    destroy_elements(data);
    std::allocator<T>{}.deallocate(data, capacity);
}

template <typename T>
DynamicArray<T>::DynamicArray(const DynamicArray& other)
    requires std::is_copy_constructible_v<T>
    : buffer_(allocate_buffer(other.size())) {
    for (std::size_t index = 0; index < other.size(); ++index) {
        append_to(buffer_, other[index]);
    }
}

template <typename T>
DynamicArray<T>& DynamicArray<T>::operator=(const DynamicArray& other)
    requires std::is_copy_constructible_v<T> {
    if (this != &other) {
        DynamicArray copy(other);
        buffer_.swap(copy.buffer_);
    }
    return *this;
}

template <typename T>
DynamicArray<T>::DynamicArray(DynamicArray&& other) noexcept {
    buffer_.swap(other.buffer_);
}

template <typename T>
DynamicArray<T>& DynamicArray<T>::operator=(DynamicArray&& other) noexcept {
    if (this != &other) {
        DynamicArray moved(std::move(other));
        buffer_.swap(moved.buffer_);
    }
    return *this;
}

template <typename T>
std::size_t DynamicArray<T>::size() const noexcept {
    return buffer_.get_deleter().size;
}

template <typename T>
std::size_t DynamicArray<T>::capacity() const noexcept {
    return buffer_.get_deleter().capacity;
}

template <typename T>
bool DynamicArray<T>::empty() const noexcept {
    return size() == 0;
}

template <typename T>
T& DynamicArray<T>::operator[](std::size_t index) noexcept {
    assert(index < size());  // assert here, because without debug it will be removed
    return buffer_[index];
}

template <typename T>
const T& DynamicArray<T>::operator[](std::size_t index) const noexcept {
    assert(index < size());
    return buffer_[index];
}

template <typename T>
T& DynamicArray<T>::at(std::size_t index) {
    check_index(index);
    return buffer_[index];
}

template <typename T>
const T& DynamicArray<T>::at(std::size_t index) const {
    check_index(index);
    return buffer_[index];
}

template <typename T>
void DynamicArray<T>::check_index(std::size_t index) const {
    if (index >= size()) {
        throw std::out_of_range("dynamic array index out of range");
    }
}

template <typename T>
DynamicArray<T>::buffer_type DynamicArray<T>::allocate_buffer(std::size_t capacity) {
    if (capacity == 0) {
        return {};
    }
    std::allocator<T> allocator;
    if (capacity > std::allocator_traits<std::allocator<T>>::max_size(allocator)) {
        throw std::length_error("dynamic array capacity exceeds allocator limit");
    }
    return buffer_type(allocator.allocate(capacity), BufferDeleter{capacity, 0});
}

template <typename T>
std::size_t DynamicArray<T>::next_capacity() const {
    const auto limit = std::allocator_traits<std::allocator<T>>::max_size(std::allocator<T>{});
    const auto current = capacity();
    if (current == limit) {
        throw std::length_error("dynamic array capacity exceeds allocator limit");
    }
    if (current == 0) {
        return 1;
    }
    return current > limit / 2 ? limit : current * 2;
}

template <typename T>
template <typename... Args>
void DynamicArray<T>::append_to(buffer_type& buffer, Args&&... args) {
    auto& size = buffer.get_deleter().size;
    std::construct_at(buffer.get() + size, std::forward<Args>(args)...);
    ++size;
}

template <typename T>
void DynamicArray<T>::reserve(std::size_t requested_capacity) requires can_relocate {
    if (requested_capacity <= capacity()) {
        return;
    }
    auto next = allocate_buffer(requested_capacity);
    for (std::size_t index = 0; index < size(); ++index) {
        append_to(next, std::move_if_noexcept(buffer_[index]));
    }
    buffer_.swap(next);
}

template <typename T>
void DynamicArray<T>::push_back(const T& value) requires std::is_copy_constructible_v<T> {
    push_back_impl(value);
}

template <typename T>
void DynamicArray<T>::push_back(T&& value) requires can_relocate {
    // copy when moving may throw or is unavailable, including when value aliases an element
    push_back_impl(std::move_if_noexcept(value));
}

template <typename T>
template <typename U>
void DynamicArray<T>::push_back_impl(U&& value) {
    if (size() == capacity()) {
        insert_in_new_buffer(size(), next_capacity(), std::forward<U>(value));
    } else {
        append_to(buffer_, std::forward<U>(value));
    }
}

template <typename T>
template <typename... Args>
void DynamicArray<T>::emplace_back(Args&&... args) 
    requires (can_relocate && std::constructible_from<T, Args&&...>)
{
    if (size() == capacity()) {
        insert_in_new_buffer(size(), next_capacity(), std::forward<Args>(args)...);
    } else {
        append_to(buffer_, std::forward<Args>(args)...);
    }
}

template <typename T>
template <typename U>
void DynamicArray<T>::insert(std::size_t index, U&& value)
    requires (can_relocate &&
              (std::is_constructible_v<T, U&&> || std::same_as<U&&, T&&>)) {
    if constexpr (std::same_as<U&&, T&&>) {
        // As with push_back, copy if moving an existing element could throw.
        insert_impl(index, std::move_if_noexcept(value));
    } else {
        insert_impl(index, std::forward<U>(value));
    }
}

template <typename T>
template <typename U>
void DynamicArray<T>::insert_impl(std::size_t index, U&& value) {
    const auto previous_size = size();
    if (index > previous_size) {
        throw std::out_of_range("dynamic array insertion index out of range");
    }
    if (index == previous_size) {
        push_back_impl(std::forward<U>(value));
        return;
    }
    if constexpr (can_shift) {
        if (previous_size < capacity()) {
            T pending(std::forward<U>(value));
            // construct the last slot, then assign into the remaining live objects
            std::construct_at(buffer_.get() + previous_size, std::move(buffer_[previous_size - 1]));
            for (std::size_t position = previous_size - 1; position > index; --position) {
                buffer_[position] = std::move(buffer_[position - 1]);
            }
            buffer_[index] = std::move(pending);
            ++buffer_.get_deleter().size;
            return;
        }
    }

    const std::size_t new_capacity = (previous_size == capacity()) ? next_capacity() : capacity();
    insert_in_new_buffer(index, new_capacity, std::forward<U>(value));
}

template <typename T>
template <typename... Args>
void DynamicArray<T>::insert_in_new_buffer(std::size_t index, std::size_t new_capacity,
                                           Args&&... args) {
    // allocate before consuming an argument that may be an element of this array
    auto next = allocate_buffer(new_capacity);
    T pending(std::forward<Args>(args)...);
    for (std::size_t position = 0; position < index; ++position) {
        append_to(next, std::move_if_noexcept(buffer_[position]));
    }
    append_to(next, std::move_if_noexcept(pending));
    for (std::size_t position = index; position < size(); ++position) {
        append_to(next, std::move_if_noexcept(buffer_[position]));
    }
    buffer_.swap(next);
}

template <typename T>
void DynamicArray<T>::erase(std::size_t index)
    requires (can_relocate || std::is_nothrow_move_assignable_v<T>) {
    check_index(index);
    if (index == size() - 1) {
        pop_back();
        return;
    }

    if constexpr (std::is_nothrow_move_assignable_v<T>) {
        for (std::size_t position = index; position + 1 < size(); ++position) {
            buffer_[position] = std::move(buffer_[position + 1]);
        }
        pop_back();
    } else {
        auto next = allocate_buffer(capacity());
        for (std::size_t position = 0; position < index; ++position) {
            append_to(next, std::move_if_noexcept(buffer_[position]));
        }
        for (std::size_t position = index + 1; position < size(); ++position) {
            append_to(next, std::move_if_noexcept(buffer_[position]));
        }
        buffer_.swap(next);
    }
}

template <typename T>
void DynamicArray<T>::pop_back() noexcept {
    assert(!empty());
    auto& size = buffer_.get_deleter().size;
    --size;
    std::destroy_at(buffer_.get() + size);
}

template <typename T>
void DynamicArray<T>::clear() noexcept {
    buffer_.get_deleter().destroy_elements(buffer_.get());
}
