#pragma once
#include <concepts>
#include <cstdint>
#include <functional>
#include <initializer_list>
#include <limits>
#include <string>
#include <string_view>
#include <type_traits>
#include <utility>
#include <vector>
#include "engine/math/Range.h"
#include "engine/math/Rect.h"
#include "engine/math/Vec2.h"
#include "external/json.hpp"

namespace engine
{
// ---------------------------------------------------------------------------
// JsonReader — strict access to one JSON object of a content file.
//
// Every problem is appended to the caller's list as "<path>: <message>"
// (e.g. "components.collider.size: required key is missing"), and reading goes
// on, so one pass reports everything wrong with the object. After an error a
// read returns the default (optional) or an empty value (required): don't use
// the result unless ok().
//
// Call finish() after the last read. It reports every key nobody asked for, so
// a misspelt key is an error and not a silent default.
//
// Types are exact: 1.5 is not an integer and true is not a number, but an
// integer is accepted where a float is wanted. Supported: bool, integers,
// floats, std::string, Vec2 ([x, y]) and std::vector of these, and arrays of
// a given number of numbers (numbers()).
// ---------------------------------------------------------------------------
class JsonReader
{
public:
    // What a missing required key means. Allow is for a template, which is
    // completed elsewhere: nothing is reported, but ok() is false, because the
    // values read so far don't make a whole object.
    enum class MissingKeys
    {
        Report,
        Allow
    };

    // `value` is the object to read and `path` its place in the file ("" for
    // the file's root). Both `value` and `errors` must outlive the reader,
    // which is meant to live for one parse call. A value that isn't an object
    // is reported once, here; the reads then return their defaults.
    JsonReader(const nlohmann::json &value, std::string path, std::vector<std::string> &errors,
               MissingKeys missingKeys = MissingKeys::Report);

    JsonReader(const JsonReader &) = delete;
    JsonReader &operator=(const JsonReader &) = delete;

    template <typename T>
    T required(std::string_view key)
    {
        T out{};
        if (const nlohmann::json *value = findRequired(key))
            read(*value, pathOf(key), out);
        return out;
    }

    template <typename T>
    T optional(std::string_view key, T defaultValue)
    {
        T out{};
        const nlohmann::json *value = find(key);
        return value && read(*value, pathOf(key), out) ? out : defaultValue;
    }

    // A required nested object, as raw JSON for code that reads it itself.
    // Null after reporting that it's missing or isn't an object.
    const nlohmann::json *object(std::string_view key);

    // A reader for a required nested object, reporting to the same list. An
    // error in it makes this reader not ok() too. Call its finish() as well; it
    // must not outlive this reader.
    JsonReader child(std::string_view key);

    // Calls read with a reader for each object of a required array, at the path
    // "<key>[<index>]" and reporting to the same list. An element that isn't an
    // object is reported and skipped. read calls the element's finish().
    void forEachObject(std::string_view key, const std::function<void(JsonReader &)> &read);

    // Whether the key is there, for a nested value that is optional as a whole.
    // Asking doesn't mark it as known.
    bool contains(std::string_view key) const;

    // Every key of the object, in name order, for objects whose keys are names
    // the author chose. Asking for them doesn't mark them as known.
    std::vector<std::string> keys() const;

    // [x, y]
    template <typename T = float>
    Vec2<T> vec2(std::string_view key)
    {
        Vec2<T> out;
        if (const nlohmann::json *value = findRequired(key))
            readVec2(*value, pathOf(key), out);
        return out;
    }

    template <typename T = float>
    Vec2<T> vec2(std::string_view key, Vec2<T> defaultValue)
    {
        Vec2<T> out;
        const nlohmann::json *value = find(key);
        return value && readVec2(*value, pathOf(key), out) ? out : defaultValue;
    }

    // An array of minCount to maxCount numbers, e.g. [x, y] or [x, y, z].
    // Empty after an error.
    template <typename T = float>
    std::vector<T> numbers(std::string_view key, std::size_t minCount, std::size_t maxCount)
    {
        std::vector<T> out;
        if (const nlohmann::json *value = findRequired(key))
            readNumbers(*value, pathOf(key), minCount, maxCount, out);
        return out;
    }

    template <typename T = float>
    std::vector<T> numbers(std::string_view key, std::size_t minCount, std::size_t maxCount,
                           std::vector<T> defaultValue)
    {
        std::vector<T> out;
        const nlohmann::json *value = find(key);
        return value && readNumbers(*value, pathOf(key), minCount, maxCount, out) ? out : defaultValue;
    }

    // [min, max], where min isn't above max.
    template <typename T>
    Range<T> range(std::string_view key)
    {
        Range<T> out;
        if (const nlohmann::json *value = findRequired(key))
            readRange(*value, pathOf(key), out);
        return out;
    }

    template <typename T>
    Range<T> range(std::string_view key, Range<T> defaultValue)
    {
        Range<T> out;
        const nlohmann::json *value = find(key);
        return value && readRange(*value, pathOf(key), out) ? out : defaultValue;
    }

    // [x, y, w, h]
    template <typename T = float>
    Rect<T> rect(std::string_view key)
    {
        Rect<T> out;
        if (const nlohmann::json *value = findRequired(key))
            readRect(*value, pathOf(key), out);
        return out;
    }

    template <typename T = float>
    Rect<T> rect(std::string_view key, Rect<T> defaultValue)
    {
        Rect<T> out;
        const nlohmann::json *value = find(key);
        return value && readRect(*value, pathOf(key), out) ? out : defaultValue;
    }

    // A string that names one of `choices`. Name the enum at the call:
    //   in.oneOf<Terrain>("terrain", {{"ground", Terrain::Ground}, {"wall", Terrain::Wall}})
    template <typename E>
    using Choices = std::initializer_list<std::pair<std::string_view, E>>;

    template <typename E>
    E oneOf(std::string_view key, Choices<E> choices)
    {
        E out{};
        if (const nlohmann::json *value = findRequired(key))
            readChoice(*value, pathOf(key), choices, out);
        return out;
    }

    template <typename E>
    E oneOf(std::string_view key, Choices<E> choices, E defaultValue)
    {
        E out{};
        const nlohmann::json *value = find(key);
        return value && readChoice(*value, pathOf(key), choices, out) ? out : defaultValue;
    }

    // Reports a problem this class can't see, at one key of the object.
    void error(std::string_view key, std::string_view message) { report(pathOf(key), message); }

    // Reports every key that was never asked for.
    void finish();

    // Whether everything read so far was there and valid.
    bool ok() const { return !incomplete_ && errors_.size() == errorsBefore_; }

    const std::string &path() const { return path_; }

private:
    template <typename T>
    struct IsVector : std::false_type
    {
    };
    template <typename T>
    struct IsVector<std::vector<T>> : std::true_type
    {
    };

    template <typename T>
    struct IsVec2 : std::false_type
    {
    };
    template <typename T>
    struct IsVec2<Vec2<T>> : std::true_type
    {
    };

    // For child(); `value` is null after a reported (or allowed) problem.
    JsonReader(const nlohmann::json *value, std::string path, JsonReader &parent, std::size_t errorsBefore);

    // Both mark the key as known. Null when the key is absent, which
    // findRequired reports.
    const nlohmann::json *find(std::string_view key);
    const nlohmann::json *findRequired(std::string_view key);

    std::string pathOf(std::string_view key) const;
    void report(const std::string &path, std::string_view message);
    bool wrongType(const nlohmann::json &value, const std::string &path, std::string_view expected);
    bool wrongChoice(const nlohmann::json &value, const std::string &path, const std::vector<std::string_view> &names);

    // The read functions return false after reporting what is wrong.
    template <typename T>
    bool read(const nlohmann::json &value, const std::string &path, T &out)
    {
        if constexpr (std::same_as<T, bool>)
        {
            if (!value.is_boolean())
                return wrongType(value, path, "true or false");
            out = value.get<bool>();
            return true;
        }
        else if constexpr (std::integral<T>)
        {
            if (!value.is_number_integer())
                return wrongType(value, path, "an integer");
            const bool fits = value.is_number_unsigned() ? store(value.get<std::uint64_t>(), out)
                                                         : store(value.get<std::int64_t>(), out);
            return fits || outOfRange(value, path);
        }
        else if constexpr (std::floating_point<T>)
        {
            if (!value.is_number())
                return wrongType(value, path, "a number");
            const double number = value.get<double>();
            if (number < -static_cast<double>(std::numeric_limits<T>::max()) ||
                number > static_cast<double>(std::numeric_limits<T>::max()))
                return outOfRange(value, path);
            out = static_cast<T>(number);
            return true;
        }
        else if constexpr (std::same_as<T, std::string>)
        {
            if (!value.is_string())
                return wrongType(value, path, "a string");
            out = value.get<std::string>();
            return true;
        }
        else if constexpr (IsVec2<T>::value)
        {
            return readVec2(value, path, out);
        }
        else
        {
            static_assert(IsVector<T>::value, "JsonReader: unsupported type");
            return readArray(value, path, out);
        }
    }

    template <typename Wide, typename T>
    static bool store(Wide number, T &out)
    {
        if (!std::in_range<T>(number))
            return false;
        out = static_cast<T>(number);
        return true;
    }

    bool outOfRange(const nlohmann::json &value, const std::string &path);

    // Reads every element, so each bad one is reported, as "<path>[<index>]".
    template <typename T>
    bool readArray(const nlohmann::json &value, const std::string &path, std::vector<T> &out)
    {
        if (!value.is_array())
            return wrongType(value, path, "an array");
        bool good = true;
        for (std::size_t i = 0; i < value.size(); ++i)
        {
            T element{};
            good &= read(value.at(i), path + "[" + std::to_string(i) + "]", element);
            out.push_back(std::move(element));
        }
        return good;
    }

    template <typename T>
    bool readVec2(const nlohmann::json &value, const std::string &path, Vec2<T> &out)
    {
        if (!value.is_array() || value.size() != 2)
            return wrongType(value, path, "[x, y]");
        std::vector<T> parts;
        if (!readArray(value, path, parts))
            return false;
        out = {parts[0], parts[1]};
        return true;
    }

    // "2 numbers", "2 or 3 numbers", "2 to 4 numbers".
    static std::string countOfNumbers(std::size_t minCount, std::size_t maxCount);

    template <typename T>
    bool readNumbers(const nlohmann::json &value, const std::string &path, std::size_t minCount,
                     std::size_t maxCount, std::vector<T> &out)
    {
        static_assert(std::is_arithmetic_v<T> && !std::same_as<T, bool>, "JsonReader::numbers reads numbers");
        if (!value.is_array() || value.size() < minCount || value.size() > maxCount)
            return wrongType(value, path, countOfNumbers(minCount, maxCount));
        if (readArray(value, path, out))
            return true;
        out.clear();
        return false;
    }

    template <typename T>
    bool readRange(const nlohmann::json &value, const std::string &path, Range<T> &out)
    {
        if (!value.is_array() || value.size() != 2)
            return wrongType(value, path, "[min, max]");
        std::vector<T> parts;
        if (!readArray(value, path, parts))
            return false;
        if (parts[0] > parts[1])
        {
            report(path, "min is above max");
            return false;
        }
        out = {parts[0], parts[1]};
        return true;
    }

    template <typename T>
    bool readRect(const nlohmann::json &value, const std::string &path, Rect<T> &out)
    {
        if (!value.is_array() || value.size() != 4)
            return wrongType(value, path, "[x, y, w, h]");
        std::vector<T> parts;
        if (!readArray(value, path, parts))
            return false;
        out = {{parts[0], parts[1]}, {parts[2], parts[3]}};
        return true;
    }

    template <typename E>
    bool readChoice(const nlohmann::json &value, const std::string &path, Choices<E> choices, E &out)
    {
        std::vector<std::string_view> names;
        for (const auto &[name, choice] : choices)
        {
            if (value.is_string() && value.get_ref<const std::string &>() == name)
            {
                out = choice;
                return true;
            }
            names.push_back(name);
        }
        return wrongChoice(value, path, names);
    }

    const nlohmann::json *object_; // null when the value isn't an object
    std::string path_;
    std::vector<std::string> &errors_; // the caller's list; the reader lives for one parse call
    std::size_t errorsBefore_;
    MissingKeys missingKeys_;
    bool incomplete_ = false;      // a required key was missing and that is allowed
    JsonReader *parent_ = nullptr; // set by child(); outlives this reader
    std::vector<std::string> known_; // every key asked for, present or not
};

} // namespace engine
