#include "engine/assets/AssetFiles.h"
#include <algorithm>

namespace engine
{
std::vector<AssetFile> findAssetFiles(const std::filesystem::path &folder, std::string_view suffix)
{
    std::vector<AssetFile> files;
    if (!std::filesystem::is_directory(folder))
        return files;

    for (auto it = std::filesystem::recursive_directory_iterator(folder);
         it != std::filesystem::recursive_directory_iterator(); ++it)
    {
        const std::string name = it->path().filename().generic_string();
        if (name.starts_with('_'))
        {
            if (it->is_directory())
                it.disable_recursion_pending();
            continue;
        }
        if (!it->is_regular_file() || !name.ends_with(suffix) || name.size() == suffix.size())
            continue;

        std::string id = it->path().lexically_relative(folder).generic_string();
        id.resize(id.size() - suffix.size());
        files.push_back({std::move(id), it->path()});
    }
    // The directory order depends on the file system.
    std::sort(files.begin(), files.end(), [](const AssetFile &a, const AssetFile &b) { return a.id < b.id; });
    return files;
}

} // namespace engine
