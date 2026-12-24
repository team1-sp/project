#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <span>
#include <type_traits>

namespace engine {

// A list of at most N values stored inside the object, the list counterpart of FixedString: a
// component that holds it stays trivially copyable (an unmanaged component, D-14). Unused places
// are always zero. The layout is fixed, N values followed by the 64-bit count, because reflection
// reads and writes it as raw bytes (field.cpp).
template <typename T, std::size_t N>
class FixedArray {
    static_assert(N > 0 && std::is_trivially_copyable_v<T> && sizeof(T) == sizeof(std::uint64_t),
                  "reflection knows lists of 64-bit values only");

public:
    static constexpr std::size_t capacity = N;

    // Adds a value at the end. A full list refuses it: nothing changes and the result is false.
    constexpr bool add(T value) {
        if (count_ == N) {
            return false;
        }
        values_[static_cast<std::size_t>(count_)] = value;
        ++count_;
        return true;
    }

    [[nodiscard]] constexpr std::span<const T> view() const { return {values_.data(), size()}; }
    [[nodiscard]] constexpr std::size_t size() const { return static_cast<std::size_t>(count_); }
    [[nodiscard]] constexpr bool empty() const { return count_ == 0; }

    friend constexpr bool operator==(const FixedArray&, const FixedArray&) = default;

private:
    std::array<T, N> values_{};
    std::uint64_t count_ = 0;
};

} // namespace engine
