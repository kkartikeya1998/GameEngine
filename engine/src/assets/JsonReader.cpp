#include "engine/assets/JsonReader.h"
#include <algorithm>
#include <format>

namespace engine
{
namespace
{
    // The offending value for a message. Objects and arrays without their
    // content, which can be long.
    std::string describe(const nlohmann::json &value)
    {
        if (value.is_object())
            return "an object";
        if (value.is_array())
            return std::format("an array of {}", value.size());
        return value.dump();
    }
}

JsonReader::JsonReader(const nlohmann::json &value, std::string path, std::vector<std::string> &errors,
                       MissingKeys missingKeys)
    : object_(value.is_object() ? &value : nullptr), path_(std::move(path)), errors_(errors),
      errorsBefore_(errors.size()), missingKeys_(missingKeys)
{
    if (!object_)
        wrongType(value, path_, "an object");
}

JsonReader::JsonReader(const nlohmann::json *value, std::string path, JsonReader &parent, std::size_t errorsBefore)
    : object_(value), path_(std::move(path)), errors_(parent.errors_), errorsBefore_(errorsBefore),
      missingKeys_(parent.missingKeys_), incomplete_(value == nullptr), parent_(&parent)
{
}

JsonReader JsonReader::child(std::string_view key)
{
    const std::size_t errorsBefore = errors_.size();
    const nlohmann::json *value = object(key);
    return JsonReader(value, pathOf(key), *this, errorsBefore);
}

void JsonReader::forEachObject(std::string_view key, const std::function<void(JsonReader &)> &read)
{
    const nlohmann::json *value = findRequired(key);
    if (!value)
        return;
    const std::string path = pathOf(key);
    if (!value->is_array())
    {
        wrongType(*value, path, "an array");
        return;
    }
    for (std::size_t i = 0; i < value->size(); ++i)
    {
        const nlohmann::json &element = value->at(i);
        std::string elementPath = std::format("{}[{}]", path, i);
        if (!element.is_object())
        {
            wrongType(element, elementPath, "an object");
            continue;
        }
        JsonReader reader(&element, std::move(elementPath), *this, errors_.size());
        read(reader);
    }
}

bool JsonReader::contains(std::string_view key) const
{
    return object_ && object_->find(std::string(key)) != object_->end();
}

std::vector<std::string> JsonReader::keys() const
{
    std::vector<std::string> names;
    if (object_)
        for (auto it = object_->begin(); it != object_->end(); ++it)
            names.push_back(it.key());
    return names;
}

void JsonReader::finish()
{
    if (!object_)
        return;
    for (auto it = object_->begin(); it != object_->end(); ++it)
        if (std::find(known_.begin(), known_.end(), it.key()) == known_.end())
            error(it.key(), "unknown key");
}

const nlohmann::json *JsonReader::find(std::string_view key)
{
    if (!object_)
        return nullptr;
    const std::string &name = known_.emplace_back(key);
    const auto it = object_->find(name);
    return it == object_->end() ? nullptr : &*it;
}

const nlohmann::json *JsonReader::findRequired(std::string_view key)
{
    const nlohmann::json *value = find(key);
    // Not when the object itself is missing: the constructor reported that.
    if (!value && object_)
    {
        if (missingKeys_ == MissingKeys::Allow)
            for (JsonReader *reader = this; reader; reader = reader->parent_)
                reader->incomplete_ = true;
        else
            error(key, "required key is missing");
    }
    return value;
}

const nlohmann::json *JsonReader::object(std::string_view key)
{
    const nlohmann::json *value = findRequired(key);
    if (value && !value->is_object())
    {
        wrongType(*value, pathOf(key), "an object");
        return nullptr;
    }
    return value;
}

std::string JsonReader::pathOf(std::string_view key) const
{
    return path_.empty() ? std::string(key) : std::format("{}.{}", path_, key);
}

void JsonReader::report(const std::string &path, std::string_view message)
{
    errors_.push_back(path.empty() ? std::string(message) : std::format("{}: {}", path, message));
}

bool JsonReader::wrongType(const nlohmann::json &value, const std::string &path, std::string_view expected)
{
    report(path, std::format("expected {}, got {}", expected, describe(value)));
    return false;
}

std::string JsonReader::countOfNumbers(std::size_t minCount, std::size_t maxCount)
{
    if (minCount == maxCount)
        return std::format("{} numbers", minCount);
    if (maxCount == minCount + 1)
        return std::format("{} or {} numbers", minCount, maxCount);
    return std::format("{} to {} numbers", minCount, maxCount);
}

bool JsonReader::outOfRange(const nlohmann::json &value, const std::string &path)
{
    report(path, std::format("{} is out of range", describe(value)));
    return false;
}

bool JsonReader::wrongChoice(const nlohmann::json &value, const std::string &path,
                             const std::vector<std::string_view> &names)
{
    std::string expected = "one of";
    for (std::size_t i = 0; i < names.size(); ++i)
        expected += std::format("{} \"{}\"", i == 0 ? "" : ",", names[i]);
    return wrongType(value, path, expected);
}

} // namespace engine
