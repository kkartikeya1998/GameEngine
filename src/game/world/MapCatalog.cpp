#include "game/world/MapCatalog.h"

#include <algorithm>
#include <format>
#include <limits>
#include <fstream>
#include <optional>
#include <string>

#include "engine/logging/Logger.h"
#include "external/json.hpp"

using json = nlohmann::json;

namespace
{
    // SAX handler that finds the top-level "id" and stops. Every callback
    // returning false ends the parse, so a map file (id first) costs a few
    // tokens and a metadata file is tokenized without building a tree.
    class TopLevelIdReader final : public nlohmann::json_sax<json>
    {
    public:
        std::optional<int> id;
        std::optional<std::string> error; // set by a syntax error

        bool null() override { return value(); }
        bool boolean(bool) override { return value(); }
        bool number_integer(number_integer_t v) override { return integer(v); }
        bool number_unsigned(number_unsigned_t v) override { return integer(static_cast<number_integer_t>(v)); }
        bool number_float(number_float_t, const string_t &) override { return value(); }
        bool string(string_t &) override { return value(); }
        bool binary(binary_t &) override { return value(); }

        bool start_object(std::size_t) override
        {
            if (expectingId_)
                return false; // "id" is not an integer: not a map
            ++depth_;
            return true;
        }
        bool end_object() override
        {
            --depth_;
            return true;
        }
        bool start_array(std::size_t) override
        {
            if (depth_ == 0 || expectingId_)
                return false; // top level is not an object, or "id" is not an integer
            ++depth_;
            return true;
        }
        bool end_array() override
        {
            --depth_;
            return true;
        }
        bool key(string_t &k) override
        {
            expectingId_ = depth_ == 1 && k == "id";
            return true;
        }
        bool parse_error(std::size_t, const std::string &, const nlohmann::detail::exception &e) override
        {
            error = e.what();
            return false;
        }

    private:
        int depth_ = 0;
        bool expectingId_ = false;

        bool value() { return !expectingId_ && depth_ > 0; }
        bool integer(number_integer_t v)
        {
            if (!expectingId_)
                return depth_ > 0;
            if (v >= std::numeric_limits<int>::min() && v <= std::numeric_limits<int>::max())
                id = static_cast<int>(v);
            return false; // found it (or an id out of int range: not a map)
        }
    };
}

MapCatalog::MapCatalog(const std::filesystem::path &dir)
{
    namespace fs = std::filesystem;

    std::vector<fs::path> files;
    for (const auto &entry : fs::directory_iterator(dir))
        if (entry.is_regular_file() && entry.path().extension() == ".json")
            files.push_back(entry.path());
    std::sort(files.begin(), files.end()); // a fixed order, so duplicate ids resolve the same way everywhere

    for (const fs::path &path : files)
    {
        std::ifstream file(path);
        if (!file)
            continue;

        TopLevelIdReader reader;
        (void)json::sax_parse(file, &reader); // false whenever the reader stops early, found or not
        if (reader.error)
        {
            LOG_ERROR(std::format("MapCatalog: skipping malformed JSON {} — {}", path.string(), *reader.error));
            continue;
        }
        if (!reader.id)
            continue; // not a map

        if (const fs::path *existing = find(*reader.id))
        {
            LOG_WARNING(std::format("MapCatalog: map id {} in {} is already used by {} — ignored", *reader.id,
                                    path.string(), existing->string()));
            continue;
        }
        maps_.push_back(Entry{*reader.id, path});
    }
}

const std::filesystem::path *MapCatalog::find(int id) const
{
    auto it = std::find_if(maps_.begin(), maps_.end(), [id](const Entry &e) { return e.id == id; });
    return it == maps_.end() ? nullptr : &it->path;
}
