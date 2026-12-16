#pragma once

#include "engine/logging/ILogSink.h"
#include <fstream>
#include <filesystem>

namespace engine
{
class FileSink : public ILogSink {
public:
    explicit FileSink(const std::filesystem::path& path);
    void write(const LogRecord& record) override;
    void flush() override;

private:
    std::ofstream file_;
};

} // namespace engine
