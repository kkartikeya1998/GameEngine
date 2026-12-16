#pragma once

#include <filesystem>

#include "flappy/domain/IBestScoreStore.h"

namespace flappy
{
// The best score in a one-line text file. A missing file reads as 0 (the
// first run); an unreadable one reads as 0 with a warning. A failed write is
// logged as a warning and the game goes on.
class FileBestScoreStore final : public IBestScoreStore
{
public:
    explicit FileBestScoreStore(std::filesystem::path file);

    int load() override;
    void save(int best) override;

    const std::filesystem::path &file() const { return file_; }

private:
    std::filesystem::path file_;
};

} // namespace flappy
