#pragma once
#include <filesystem>
#include <fstream>
#include <mutex>
#include <source_location>
#include <stdexcept>
#include <string>

namespace maptool
{
// Hourly log file. Calls do nothing until open(). close() stops later calls.
class Log
{
public:
    static void open(const std::filesystem::path& directory);
    static void close();
    static void setInfoEnabled(bool enabled);
    static void info(const std::string& message, const std::source_location& location = std::source_location::current());
    static void warning(const std::string& message, const std::source_location& location = std::source_location::current());
    static void error(const std::string& message, const std::source_location& location = std::source_location::current());
    static bool enabled();

private:
    static Log& instance();
    static void write(const char* level, const std::string& message, const std::source_location& location);
    void openFile(const std::string& stamp);

    std::mutex mutex_;
    std::filesystem::path directory_;
    std::string stamp_;
    std::ofstream file_;
    bool enabled_ = false;
    bool infoEnabled_ = true;
    bool created_ = false;
    bool wrote_ = false;
};

// Swallows the error log while a test expects fail() to throw.
class SuppressFailLog
{
public:
    SuppressFailLog() noexcept { ++depth_; }
    ~SuppressFailLog() { --depth_; }
    SuppressFailLog(const SuppressFailLog&) = delete;
    SuppressFailLog& operator=(const SuppressFailLog&) = delete;
    static bool active() noexcept { return depth_ > 0; }

private:
    static inline int depth_ = 0;
};

[[noreturn]] inline void fail(const std::string& message, const std::source_location& location = std::source_location::current())
{
    if (!SuppressFailLog::active()) Log::error(message, location);
    throw std::runtime_error(message);
}

[[noreturn]] inline void failRange(const std::string& message, const std::source_location& location = std::source_location::current())
{
    Log::error(message, location);
    throw std::out_of_range(message);
}

[[noreturn]] inline void failArgument(const std::string& message, const std::source_location& location = std::source_location::current())
{
    Log::error(message, location);
    throw std::invalid_argument(message);
}
}
