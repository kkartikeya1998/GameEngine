// Tests for TypeDispatcher (engine/utility/TypeDispatcher.h).
#include <doctest/doctest.h>

#include <string>
#include <typeindex>
#include <utility>
#include <vector>

#include "engine/utility/TypeDispatcher.h"

namespace engine
{
namespace
{
    struct Shape
    {
        virtual ~Shape() = default;
    };

    struct Circle : Shape
    {
        float r = 1.f;
    };

    struct Square : Shape
    {
        float side = 1.f;
    };

    struct BigCircle : Circle
    {
    };

    using Area = TypeDispatcher<Shape, float, float>;
}

TEST_SUITE("TypeDispatcher")
{
    TEST_CASE("find returns the handler of the value's dynamic type, which gets the value and the arguments")
    {
        Area area;
        area.add<Circle>([](const Circle &c, float scale) { return c.r * scale; });
        area.add<Square>([](const Square &s, float scale) { return s.side * s.side * scale; });

        Circle circle;
        circle.r = 3.f;
        Square square;
        square.side = 2.f;
        const Shape &a = circle;
        const Shape &b = square;

        const Area::AnyHandler *onCircle = area.find(a);
        const Area::AnyHandler *onSquare = area.find(b);
        REQUIRE(onCircle);
        REQUIRE(onSquare);
        CHECK((*onCircle)(a, 2.f) == 6.f);
        CHECK((*onSquare)(b, 0.5f) == 2.f);
    }

    TEST_CASE("a type without a handler has none, also one derived from a handled type")
    {
        Area area;
        area.add<Circle>([](const Circle &, float) { return 1.f; });
        CHECK(area.find(Square{}) == nullptr);
        CHECK(area.find(BigCircle{}) == nullptr);
    }

    TEST_CASE("add replaces the earlier handler of the same type")
    {
        Area area;
        area.add<Circle>([](const Circle &, float) { return 1.f; });
        area.add<Circle>([](const Circle &, float) { return 2.f; });
        const Circle circle;
        REQUIRE(area.find(circle));
        CHECK((*area.find(circle))(circle, 0.f) == 2.f);
    }

    TEST_CASE("reference arguments reach the handler as the same object")
    {
        TypeDispatcher<Shape, void, std::vector<std::string> &> log;
        log.add<Square>([](const Square &, std::vector<std::string> &out) { out.push_back("square"); });
        std::vector<std::string> out;
        const Square square;
        (*log.find(square))(square, out);
        CHECK(out == std::vector<std::string>{"square"});
    }

    TEST_CASE("missing lists the named types without a handler, in the order given")
    {
        Area area;
        area.add<Square>([](const Square &, float) { return 0.f; });
        const std::vector<std::pair<std::string, std::type_index>> types{
            {"circle", typeid(Circle)}, {"square", typeid(Square)}, {"big", typeid(BigCircle)}};
        CHECK(area.missing(types) == std::vector<std::string>{"circle", "big"});

        area.add<Circle>([](const Circle &, float) { return 0.f; });
        area.add<BigCircle>([](const BigCircle &, float) { return 0.f; });
        CHECK(area.missing(types).empty());
    }
}

} // namespace engine
