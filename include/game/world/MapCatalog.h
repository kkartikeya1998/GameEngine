#pragma once

#include <filesystem>
#include <vector>

// ---------------------------------------------------------------------------
// MapCatalog — which file holds which map id. Scans one folder once, at
// construction (until the asset manifest replaces it, S20).
//
// A map is a *.json file whose top-level object has an integer "id". Other
// JSON in the folder (tile and object metadata) is skipped: the scan stops at
// the "id" key and never builds a JSON tree. So a syntax error before the id
// is logged (ERROR) and the file skipped, while one after it is found by
// MapParser when that map loads. If two files claim one id, the first by file
// name wins (WARN).
// ---------------------------------------------------------------------------
class MapCatalog
{
public:
    // Throws std::filesystem::filesystem_error if `dir` can't be listed.
    explicit MapCatalog(const std::filesystem::path &dir);

    // The file for `id`, or nullptr if no scanned file has that id.
    const std::filesystem::path *find(int id) const;
    std::size_t size() const { return maps_.size(); }

private:
    struct Entry
    {
        int id;
        std::filesystem::path path;
    };
    std::vector<Entry> maps_;
};
