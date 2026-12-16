#pragma once

namespace engine
{
// Range<T> — the values from min to max, both included.
template <typename T>
struct Range
{
    T min{};
    T max{};

    friend constexpr bool operator==(const Range &, const Range &) = default;
};

} // namespace engine
