#pragma once

#include <functional>
#include <memory>
#include <utility>

namespace engine
{
/// @file
/// LifetimeToken — tells a callback whether the object that made it still
/// exists (ARCHITECTURE §7.6, restructure §4.2).

/// Marks the lifetime of the object that owns it, for callbacks that capture
/// `this` and may be called after that object is gone (a screen's done
/// callback outliving its session, say).
///
///     DoneFn done() { return token_.guard([this] { finish(); }); }
///
/// Keep it as a member of the object whose `this` the callbacks capture,
/// declared after every member they reach, so it expires before those
/// members are destroyed. Not copyable and not movable: a copy or a move
/// would describe some other object's lifetime.
///
/// Not thread-safe: make, call and destroy on one thread.
class LifetimeToken
{
public:
    /// A copyable view of a token: expired once the token is destroyed. For
    /// code outside the owner that must check before each call (it doesn't
    /// keep the owner alive). A default-constructed Watch is expired.
    class Watch
    {
    public:
        Watch() = default;

        /// True once the token (and so its owner) is gone.
        bool expired() const { return alive_.expired(); }

    private:
        friend class LifetimeToken;
        explicit Watch(std::weak_ptr<const int> alive) : alive_(std::move(alive)) {}

        std::weak_ptr<const int> alive_;
    };

    LifetimeToken() = default;
    LifetimeToken(const LifetimeToken &) = delete;
    LifetimeToken &operator=(const LifetimeToken &) = delete;

    /// A Watch of this token.
    Watch watch() const { return Watch(alive_); }

    /// Wraps `fn` in a callable that takes the same arguments and calls `fn`
    /// with them while this token exists, and does nothing after. It returns
    /// nothing (`fn`'s result is discarded). It holds a copy of `fn`, so what
    /// `fn` captures by value lives as long as the callable.
    template <class Fn>
    [[nodiscard]] auto guard(Fn fn) const
    {
        return [alive = watch(), fn = std::move(fn)](auto &&...args) mutable -> void
        {
            if (!alive.expired())
                (void)std::invoke(fn, std::forward<decltype(args)>(args)...);
        };
    }

private:
    std::shared_ptr<const int> alive_ = std::make_shared<const int>(0); // shared only so a Watch can see it go
};

} // namespace engine
