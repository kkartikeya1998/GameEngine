#pragma once
#include <cstdint>

namespace pokemon_rpg
{
// Bitmask of the ways of moving a tile permits, or an entity is capable of.
// Not mutually exclusive: a tile (or entity) can support several at once.
enum class Traversal : uint8_t {
    None    = 0,
    Walking = 1 << 0,
    Surfing = 1 << 1,
    Flying  = 1 << 2,
};

constexpr Traversal operator|(Traversal a, Traversal b) {
    return static_cast<Traversal>(static_cast<uint8_t>(a) | static_cast<uint8_t>(b));
}
constexpr Traversal operator&(Traversal a, Traversal b) {
    return static_cast<Traversal>(static_cast<uint8_t>(a) & static_cast<uint8_t>(b));
}
constexpr bool any(Traversal t) { return static_cast<uint8_t>(t) != 0; }

} // namespace pokemon_rpg
