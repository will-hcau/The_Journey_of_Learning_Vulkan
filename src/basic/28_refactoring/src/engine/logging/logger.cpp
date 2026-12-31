#include "logger.hpp"

#include <atomic>
#include <chrono>
#include <ctime>
#include <iomanip>
#include <iostream>
#include <mutex>

namespace
{
std::atomic<LogLevel> minimumLevel{LogLevel::Info};
std::mutex outputMutex;

const char* levelName(LogLevel level)
{
    switch (level)
    {
    case LogLevel::Verbose:
        return "VERBOSE";
    case LogLevel::Trace:
        return "TRACE";
    case LogLevel::Debug:
        return "DEBUG";
    case LogLevel::Info:
        return "INFO";
    case LogLevel::Warning:
        return "WARNING";
    case LogLevel::Error:
        return "ERROR";
    case LogLevel::Critical:
        return "CRITICAL";
    case LogLevel::Off:
        return "OFF";
    }
    return "UNKNOWN";
}
}

void Logger::setLevel(LogLevel level)
{
    minimumLevel.store(level);
}

LogLevel Logger::level()
{
    return minimumLevel.load();
}

bool Logger::isEnabled(LogLevel level)
{
    const auto minimum = Logger::level();
    return level != LogLevel::Off && minimum != LogLevel::Off && level >= minimum;
}

void Logger::write(LogLevel level, const std::string& message)
{
    // Serialize complete lines so messages from different threads do not interleave.
    const std::lock_guard<std::mutex> lock(outputMutex);
    const auto now = std::chrono::system_clock::now();
    const auto milliseconds = std::chrono::duration_cast<std::chrono::milliseconds>(now.time_since_epoch()).count() % 1000;
    const auto time = std::chrono::system_clock::to_time_t(now);
    std::tm localTime{};
#ifdef _WIN32
    localtime_s(&localTime, &time);
#else
    localtime_r(&time, &localTime);
#endif

    auto& output = level >= LogLevel::Warning ? std::cerr : std::cout;
    output << '[' << std::put_time(&localTime, "%Y-%m-%d %H:%M:%S") << '.'
           << std::setfill('0') << std::setw(3) << milliseconds << std::setfill(' ') << ']';
    output << '[' << levelName(level) << ']';
    if (message.empty() || message.front() != '[')
        output << ' ';
    output << message << std::endl;
}
