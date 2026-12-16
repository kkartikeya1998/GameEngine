#pragma once
#include <cstdint>
#include <limits>

namespace engine
{
// ---------------------------------------------------------------------------
// AssetHandle<T> — a typed index into AssetDatabase's repository of T.
//
// Get one with AssetDatabase::handle<T>(id) (invalid if the id is unknown)
// and read through AssetDatabase::get<T>(handle). The database is immutable
// after finalize(), so a handle stays valid for the database's lifetime. A
// handle is only meaningful for the database that issued it.
// ---------------------------------------------------------------------------
template <typename T>
struct AssetHandle
{
    static constexpr std::uint32_t kInvalid = std::numeric_limits<std::uint32_t>::max();

    std::uint32_t index = kInvalid;

    bool valid() const { return index != kInvalid; }
    explicit operator bool() const { return valid(); }
    friend bool operator==(AssetHandle, AssetHandle) = default;
};

} // namespace engine
