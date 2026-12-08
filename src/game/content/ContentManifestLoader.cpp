#include "game/content/ContentManifestLoader.h"

#include <format>
#include <optional>
#include <set>
#include <string>
#include <vector>

#include "engine/assets/IAssetResolver.h"
#include "engine/assets/source/JsonMetadataSource.h"
#include "engine/logging/Logger.h"
#include "engine/utility/EngineExceptions.h"

namespace ContentManifestLoader
{
    namespace
    {
        using json = nlohmann::json;

        // Collects every problem, then throws them together.
        class Reader
        {
        public:
            Reader(const IAssetResolver &resolver, std::string file) : resolver_(resolver), file_(std::move(file)) {}

            // A string naming a file that must exist inside the asset root;
            // empty path on error.
            std::filesystem::path file(const json *value, const std::string &where)
            {
                if (!value || !value->is_string())
                {
                    error(where + " must be a string");
                    return {};
                }
                const std::string reference = value->get<std::string>();
                std::filesystem::path path = resolver_.resolve(reference);
                // check() covers both with a root; the second test keeps
                // the existence check when the root is empty.
                if (std::optional<std::string> problem = resolver_.check(reference))
                    error(where + " " + *problem);
                else if (!std::filesystem::is_regular_file(path))
                    error(std::format("{} names a missing file: {}", where, path.generic_string()));
                return path;
            }

            void error(std::string message) { errors_.push_back(file_ + ": " + std::move(message)); }

            void throwIfErrors() const
            {
                if (errors_.empty())
                    return;
                std::string message = std::format("ContentManifest: {} error{}:", errors_.size(),
                                                  errors_.size() == 1 ? "" : "s");
                for (const std::string &e : errors_)
                    message += "\n  " + e;
                throw AssetLoadException(message);
            }

        private:
            const IAssetResolver &resolver_;
            std::string file_;
            std::vector<std::string> errors_;
        };

        const json *member(const json &object, const char *key)
        {
            auto it = object.find(key);
            return it == object.end() ? nullptr : &*it;
        }
    }

    ContentManifest load(const IAssetResolver &resolver, const std::filesystem::path &path)
    {
        LOG_INFO(std::format("Loading content manifest: {}", path.generic_string()));
        Result<json, AssetError> loaded = JsonMetadataSource{}.load(path);
        if (!loaded)
            throw AssetLoadException("ContentManifest: " + loaded.error().toString());
        const json &root = loaded.value();

        Reader reader(resolver, path.generic_string());
        ContentManifest manifest;
        if (!root.is_object())
        {
            reader.error("the top level must be an object");
            reader.throwIfErrors();
        }

        const json *metadata = member(root, "metadata");
        if (!metadata || !metadata->is_array() || metadata->empty())
            reader.error("\"metadata\" must be a non-empty array of files");
        else
            for (std::size_t i = 0; i < metadata->size(); ++i)
                manifest.metadata.push_back(reader.file(&(*metadata)[i], std::format("metadata[{}]", i)));

        const json *maps = member(root, "maps");
        if (!maps || !maps->is_array() || maps->empty())
            reader.error("\"maps\" must be a non-empty array of {\"id\", \"path\"}");
        else
        {
            std::set<int> ids;
            for (std::size_t i = 0; i < maps->size(); ++i)
            {
                const json &entry = (*maps)[i];
                const std::string where = std::format("maps[{}]", i);
                const json *id = entry.is_object() ? member(entry, "id") : nullptr;
                if (!id || !id->is_number_integer())
                {
                    reader.error(where + ".id must be an integer");
                    continue;
                }
                const int mapId = id->get<int>();
                if (!ids.insert(mapId).second)
                    reader.error(std::format("{}: map id {} is listed twice", where, mapId));
                manifest.maps.push_back(MapRef{mapId, reader.file(member(entry, "path"), where + ".path")});
            }
        }

        manifest.tileSheet = reader.file(member(root, "tileSheet"), "tileSheet");

        const json *fonts = member(root, "fonts");
        manifest.uiFont = reader.file(fonts && fonts->is_object() ? member(*fonts, "ui") : nullptr, "fonts.ui");

        reader.throwIfErrors();
        return manifest;
    }

    ContentManifest load(const IAssetResolver &resolver)
    {
        return load(resolver, resolver.resolve(kManifestReference));
    }
}
