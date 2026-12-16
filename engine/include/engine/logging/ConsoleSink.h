#pragma once
#include "engine/logging/ILogSink.h"

namespace engine
{
class ConsoleSink : public ILogSink {
public:
    void write(const LogRecord& record) override;
    void flush() override;
};

} // namespace engine
