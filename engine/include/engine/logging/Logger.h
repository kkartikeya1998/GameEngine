#pragma once

#include <vector>
#include <memory>
#include <mutex>
#include <source_location>
#include "engine/logging/LogLevel.h"
#include "engine/logging/ILogSink.h"
#include "engine/logging/LogRecord.h"

namespace engine
{
/**
 * @brief Logger — static logging system.
 * Dispatches log records to registered sinks. Captures source location automatically.
 */
class Logger
{
public:
    static void setLevel(LogLevel level);
    static void addSink(std::unique_ptr<ILogSink> sink);
    static void setFrameNumber(uint64_t frame);

    /**
     * @brief Core logging function.
     * @param level Importance of the message.
     * @param message The log message.
     * @param location Captured source location (file, line, function).
     */
    static void log(LogLevel level, std::string_view message,
                    std::source_location location = std::source_location::current());

    /**
     * @brief Flushes all registered sinks.
     */
    static void flush();

private:
    static LogLevel minLevel_;
    static std::vector<std::unique_ptr<ILogSink>> sinks_;
    static std::mutex mutex_;
    static uint64_t currentFrame_; // cached from GameClock, not a clock reference
};

#ifdef ENGINE_DEBUG
#define LOG_TRACE(msg) ::engine::Logger::log(::engine::LogLevel::Trace, msg)
#define LOG_DEBUG(msg) ::engine::Logger::log(::engine::LogLevel::Debug, msg)
#else
#define LOG_TRACE(msg) ((void)0)
#define LOG_DEBUG(msg) ((void)0)
#endif

#define LOG_INFO(msg) ::engine::Logger::log(::engine::LogLevel::Info, msg)
#define LOG_WARNING(msg) ::engine::Logger::log(::engine::LogLevel::Warning, msg)
#define LOG_ERROR(msg) ::engine::Logger::log(::engine::LogLevel::Error, msg)
#define LOG_FATAL(msg) ::engine::Logger::log(::engine::LogLevel::Fatal, msg)

} // namespace engine
