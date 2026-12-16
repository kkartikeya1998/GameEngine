// Tests for LifetimeToken (engine/utility/LifetimeToken.h).
#include <doctest/doctest.h>

#include <functional>
#include <memory>
#include <optional>
#include <string>
#include <type_traits>

#include "engine/utility/LifetimeToken.h"

namespace engine
{
TEST_SUITE("LifetimeToken")
{
    TEST_CASE("a guarded callable calls through while the token exists")
    {
        LifetimeToken token;
        int calls = 0;
        std::function<void()> fn = token.guard([&] { ++calls; });
        fn();
        fn();
        CHECK(calls == 2);
    }

    TEST_CASE("a guarded callable does nothing once the token is gone")
    {
        int calls = 0;
        std::function<void()> fn;
        {
            LifetimeToken token;
            fn = token.guard([&] { ++calls; });
        }
        fn();
        CHECK(calls == 0);
    }

    TEST_CASE("a guarded callable forwards its arguments")
    {
        LifetimeToken token;
        std::string got;
        std::function<void(int, const std::string &)> fn =
            token.guard([&](int n, const std::string &text) { got = text + std::to_string(n); });
        fn(7, "x");
        CHECK(got == "x7");
    }

    TEST_CASE("a guarded callable keeps what it captured by value after the token is gone")
    {
        auto shared = std::make_shared<int>(3);
        std::weak_ptr<int> weak = shared;
        std::optional<std::function<void()>> fn;
        {
            LifetimeToken token;
            fn = token.guard([shared = std::move(shared)] { (void)shared; });
        }
        CHECK_FALSE(weak.expired()); // the callable owns its copy of the lambda
        fn.reset();
        CHECK(weak.expired());
    }

    TEST_CASE("a Watch expires with its token, and a default Watch is expired")
    {
        LifetimeToken::Watch watch;
        CHECK(watch.expired());
        {
            LifetimeToken token;
            watch = token.watch();
            LifetimeToken::Watch copy = watch;
            CHECK_FALSE(watch.expired());
            CHECK_FALSE(copy.expired());
        }
        CHECK(watch.expired());
    }

    TEST_CASE("each token has its own lifetime")
    {
        std::optional<LifetimeToken> first;
        first.emplace();
        LifetimeToken second;
        const LifetimeToken::Watch a = first->watch();
        const LifetimeToken::Watch b = second.watch();
        first.reset();
        CHECK(a.expired());
        CHECK_FALSE(b.expired());
    }

    TEST_CASE("LifetimeToken is neither copyable nor movable")
    {
        CHECK_FALSE(std::is_copy_constructible_v<LifetimeToken>);
        CHECK_FALSE(std::is_copy_assignable_v<LifetimeToken>);
        CHECK_FALSE(std::is_move_constructible_v<LifetimeToken>);
        CHECK_FALSE(std::is_move_assignable_v<LifetimeToken>);
    }
}

} // namespace engine
