// Characterization tests for Result (engine/utility/Result.h).
#include <doctest/doctest.h>

#include <string>
#include <utility>

#include "engine/utility/Result.h"

namespace engine
{
namespace
{
    struct TestError
    {
        int code = 0;
    };
}

TEST_SUITE("Result")
{
    TEST_CASE("Ok holds a value")
    {
        auto r = Result<int, TestError>::Ok(42);
        CHECK(r.ok());
        CHECK(static_cast<bool>(r));
        CHECK(r.value() == 42);
        CHECK(r.valueOr(7) == 42);
    }

    TEST_CASE("Err holds an error and valueOr returns the fallback")
    {
        auto r = Result<int, TestError>::Err(TestError{3});
        CHECK_FALSE(r.ok());
        CHECK_FALSE(static_cast<bool>(r));
        CHECK(r.error().code == 3);
        CHECK(r.valueOr(7) == 7);
    }

    TEST_CASE("value() on an lvalue is mutable, and on an rvalue it moves out")
    {
        auto r = Result<std::string, TestError>::Ok("hello");
        r.value() += " world";
        CHECK(r.value() == "hello world");

        std::string moved = std::move(r).value();
        CHECK(moved == "hello world");

        const auto &cr = r;
        CHECK(cr.ok());
    }

    TEST_CASE("Result<void, E> Ok and Err")
    {
        auto ok = Result<void, TestError>::Ok();
        CHECK(ok.ok());
        CHECK(static_cast<bool>(ok));

        auto err = Result<void, TestError>::Err(TestError{9});
        CHECK_FALSE(err.ok());
        CHECK(err.error().code == 9);
    }
}

} // namespace engine
