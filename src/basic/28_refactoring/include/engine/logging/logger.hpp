#pragma once

#include <sstream>
#include <string>
#include <utility>

enum class LogLevel
{
    Verbose,
    Trace,
    Debug,
    Info,
    Warning,
    Error,
    Critical,
    Off
};

class Logger
{
public:
    // Messages below the selected level are discarded. Off disables output.
    static void setLevel(LogLevel level);
    static LogLevel level();
    static bool isEnabled(LogLevel level);

    template <typename... Args>
    static void log(LogLevel level, Args&&... args)
    {
        if (!isEnabled(level))
            return;

        std::ostringstream message;
        (message << ... << std::forward<Args>(args));
        write(level, message.str());
    }

private:
    static void write(LogLevel level, const std::string& message);
};
