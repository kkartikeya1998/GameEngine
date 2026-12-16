#pragma once
#include <filesystem>

namespace engine
{
// The folder holding the running executable, or the current directory if the
// platform can't say. Used for the default asset root and log file (no path
// depends on the working directory).
std::filesystem::path executableDir();

} // namespace engine
