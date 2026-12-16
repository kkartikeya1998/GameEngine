#pragma once

namespace engine
{
// ---------------------------------------------------------------------------
// Vec2<T> — a 2D vector in engine units (world or screen pixels). Same layout
// as the backend's vector type, so SFMLRenderer converts it field by field;
// nothing in the engine's public API uses the backend type (D34).
// ---------------------------------------------------------------------------
template <typename T>
struct Vec2
{
    T x{};
    T y{};

    constexpr Vec2() = default;
    constexpr Vec2(T xValue, T yValue) : x(xValue), y(yValue) {}

    template <typename U>
    constexpr explicit Vec2(const Vec2<U> &other) : x(static_cast<T>(other.x)), y(static_cast<T>(other.y)) {}

    constexpr Vec2 &operator+=(const Vec2 &o) { x += o.x; y += o.y; return *this; }
    constexpr Vec2 &operator-=(const Vec2 &o) { x -= o.x; y -= o.y; return *this; }
    constexpr Vec2 &operator*=(T s) { x *= s; y *= s; return *this; }

    friend constexpr Vec2 operator+(Vec2 a, const Vec2 &b) { return a += b; }
    friend constexpr Vec2 operator-(Vec2 a, const Vec2 &b) { return a -= b; }
    friend constexpr Vec2 operator-(const Vec2 &a) { return Vec2{-a.x, -a.y}; }
    friend constexpr Vec2 operator*(Vec2 a, T s) { return a *= s; }
    friend constexpr Vec2 operator*(T s, Vec2 a) { return a *= s; }
    friend constexpr bool operator==(const Vec2 &, const Vec2 &) = default;
};

using Vec2f = Vec2<float>;
using Vec2i = Vec2<int>;
using Vec2u = Vec2<unsigned int>;

} // namespace engine
