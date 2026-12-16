#pragma once

#include <concepts>
#include <functional>
#include <string>
#include <type_traits>
#include <typeindex>
#include <typeinfo>
#include <unordered_map>
#include <utility>
#include <vector>

namespace engine
{
/// @file
/// TypeDispatcher — handlers keyed by the dynamic type of a polymorphic value
/// (restructure §4.1).

/// A handler per type derived from `TBase`, found by the dynamic type of a
/// value (`typeid`). For data read from content as a `TBase` (a game's
/// interaction steps, item effects, move motions) whose behaviour lives
/// elsewhere: the data says what, the handler says how.
///
///     TypeDispatcher<Shape, float, float> area;
///     area.add<Circle>([](const Circle &c, float scale) { return 3.14f * c.r * c.r * scale; });
///     if (const auto *handler = area.find(shape))
///         total += (*handler)(shape, 2.f);
///
/// Only the exact type is matched: a type derived from a handled type has no
/// handler of its own until one is added. A game wraps one in a class of its
/// own (by deriving) to give it a factory with its built-in handlers.
///
/// @tparam TBase  the polymorphic base of the values
/// @tparam R      what a handler returns
/// @tparam Args   what a handler takes after the value
template <class TBase, class R, class... Args>
    requires std::is_polymorphic_v<TBase>
class TypeDispatcher
{
public:
    /// The handler of one type `T`.
    template <class T>
    using Handler = std::function<R(const T &value, Args... args)>;
    /// A handler as stored: it takes the base and casts it to its type.
    using AnyHandler = std::function<R(const TBase &value, Args... args)>;

    /// Sets the handler of `T`, replacing any earlier one.
    template <class T>
        requires std::derived_from<T, TBase>
    void add(Handler<T> handler)
    {
        handlers_[std::type_index(typeid(T))] = [handler = std::move(handler)](const TBase &value, Args... args)
        { return handler(static_cast<const T &>(value), std::forward<Args>(args)...); }; // found by typeid(value)
    }

    /// The handler of `value`'s dynamic type, or nullptr. The pointer is
    /// valid until the next add().
    const AnyHandler *find(const TBase &value) const
    {
        const auto it = handlers_.find(std::type_index(typeid(value)));
        return it == handlers_.end() ? nullptr : &it->second;
    }

    /// The names of the `types` (a name and a C++ type each, as a game's
    /// content registry lists them) that have no handler, in their order.
    std::vector<std::string> missing(const std::vector<std::pair<std::string, std::type_index>> &types) const
    {
        std::vector<std::string> names;
        for (const auto &[name, type] : types)
            if (!handlers_.contains(type))
                names.push_back(name);
        return names;
    }

private:
    std::unordered_map<std::type_index, AnyHandler> handlers_;
};

} // namespace engine
