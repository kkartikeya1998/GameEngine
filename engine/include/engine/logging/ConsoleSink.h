#pragma once
#include "engine/logging/ILogSink.h"

namespace engine
{
class ConsoleSink : public ILogSink {
public:
    void Write(const LogRecord& record) override;
    void Flush() override;
};

} // namespace engine
