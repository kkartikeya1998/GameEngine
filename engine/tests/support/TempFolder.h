#pragma once
#include <filesystem>
#include <fstream>
#include <string>

namespace engine
{
// A folder under the system's temp directory for one test case, deleted at the
// end. ctest may run cases in parallel, so each case needs its own name.
class TempFolder
{
public:
    explicit TempFolder(const std::string &name)
        : path_(std::filesystem::temp_directory_path() / ("engine_tests_" + name))
    {
        std::filesystem::remove_all(path_); // left over from a crashed run
        std::filesystem::create_directories(path_);
    }
    ~TempFolder()
    {
        std::error_code ignored; // a destructor must not throw; the next run cleans up
        std::filesystem::remove_all(path_, ignored);
    }
    TempFolder(const TempFolder &) = delete;
    TempFolder &operator=(const TempFolder &) = delete;

    void write(const std::string &file, const std::string &text) const
    {
        std::filesystem::create_directories((path_ / file).parent_path());
        std::ofstream(path_ / file) << text;
    }

    const std::filesystem::path &path() const { return path_; }

private:
    std::filesystem::path path_;
};

} // namespace engine
