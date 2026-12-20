#include "Log.hpp"
#include <ctime>
#include <stdexcept>
#include <string>
#include <string_view>
#include <system_error>

namespace maptool
{
namespace
{
std::tm localTime()
{
    const auto now = std::time(nullptr);
    std::tm local{};
    if (localtime_s(&local, &now) != 0) throw std::runtime_error("failed to read the local time");
    return local;
}

std::string formatTime(const std::tm& local, const char* pattern)
{
    char text[32];
    if (std::strftime(text, sizeof text, pattern, &local) == 0)
        throw std::runtime_error("failed to format the log time");
    return text;
}

std::string locationText(const std::source_location& location)
{
    std::string file = location.file_name();
    for (char& letter : file)
        if (letter == '\\') letter = '/';
    const auto source = file.rfind("src/");
    if (source != std::string::npos) file.erase(0, source);
    return file + ":" + std::to_string(location.line()) + " " + location.function_name();
}
}

Log& Log::instance()
{
    static Log log;
    return log;
}

void Log::openFile(const std::string& stamp)
{
    if (file_.is_open() && stamp == stamp_) return;
    const auto path = directory_ / (stamp + ".log");
    const bool existed = std::filesystem::is_regular_file(path);
    if (file_.is_open()) file_.close();
    file_.clear();
    file_.open(path, std::ios::app);
    if (!file_) throw std::runtime_error("failed to open " + path.generic_string());
    stamp_ = stamp;
    created_ = !existed;
}

void Log::open(const std::filesystem::path& directory)
{
    std::error_code error;
    std::filesystem::create_directories(directory, error);
    if (error) throw std::runtime_error("failed to create " + directory.generic_string());
    auto& log = instance();
    std::lock_guard lock(log.mutex_);
    log.directory_ = directory;
    log.openFile(formatTime(localTime(), "%y%m%d%H"));
    log.enabled_ = true;
}

void Log::close()
{
    auto& log = instance();
    std::lock_guard lock(log.mutex_);
    log.enabled_ = false;
    const auto path = log.directory_ / (log.stamp_ + ".log");
    const bool removeFile = log.created_ && !log.wrote_ && !log.stamp_.empty();
    if (log.file_.is_open()) log.file_.close();
    log.created_ = false;
    if (!removeFile) return;
    std::error_code error;
    std::filesystem::remove(path, error);
}

void Log::setInfoEnabled(bool enabled)
{
    auto& log = instance();
    std::lock_guard lock(log.mutex_);
    log.infoEnabled_ = enabled;
}

void Log::info(const std::string& message, const std::source_location& location)
{
    write("info", message, location);
}

void Log::warning(const std::string& message, const std::source_location& location)
{
    write("warning", message, location);
}

void Log::error(const std::string& message, const std::source_location& location)
{
    write("error", message, location);
}

void Log::write(const char* level, const std::string& message, const std::source_location& location)
{
    auto& log = instance();
    std::lock_guard lock(log.mutex_);
    if (!log.enabled_ || (!log.infoEnabled_ && std::string_view(level) == "info")) return;
    const auto local = localTime();
    log.openFile(formatTime(local, "%y%m%d%H"));
    log.file_ << '[' << formatTime(local, "%y-%m-%d %H:%M:%S") << "] [" << level << "] [" << locationText(location) << "] " << message << '\n';
    log.file_.flush();
    log.wrote_ = true;
}

bool Log::enabled()
{
    return instance().enabled_;
}
}
