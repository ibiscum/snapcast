/***
    This file is part of snapcast
    Copyright (C) 2014-2026  Johannes Pohl

    This program is free software: you can redistribute it and/or modify
    it under the terms of the GNU General Public License as published by
    the Free Software Foundation, either version 3 of the License, or
    (at your option) any later version.

    This program is distributed in the hope that it will be useful,
    but WITHOUT ANY WARRANTY; without even the implied warranty of
    MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
    GNU General Public License for more details.

    You should have received a copy of the GNU General Public License
    along with this program.  If not, see <http://www.gnu.org/licenses/>.
***/

#ifndef SNAPCAST_LOGGING_HPP
#define SNAPCAST_LOGGING_HPP

#include <algorithm>
#include <chrono>
#include <cctype>
#include <cstdint>
#include <ctime>
#include <functional>
#include <iomanip>
#include <map>
#include <memory>
#include <mutex>
#include <optional>
#include <sstream>
#include <string>
#include <string_view>
#include <type_traits>
#include <utility>
#include <vector>

#include <spdlog/logger.h>
#include <spdlog/sinks/basic_file_sink.h>
#include <spdlog/sinks/null_sink.h>
#include <spdlog/sinks/stdout_color_sinks.h>
#if !defined(_WIN32) && !defined(__ANDROID__)
#include <syslog.h>
#include <spdlog/sinks/syslog_sink.h>
#endif

#ifdef _WIN32
#pragma push_macro("ERROR")
#pragma push_macro("DEBUG")
#undef ERROR
#undef DEBUG
#endif

enum SEVERITY
{
    TRACE = 0,
    DEBUG = 1,
    INFO = 2,
    NOTICE = 3,
    WARNING = 4,
    ERROR = 5,
    FATAL = 6
};

namespace snapcast::logging
{

enum class Severity : std::int8_t
{
    trace = SEVERITY::TRACE,
    debug = SEVERITY::DEBUG,
    info = SEVERITY::INFO,
    notice = SEVERITY::NOTICE,
    warning = SEVERITY::WARNING,
    error = SEVERITY::ERROR,
    fatal = SEVERITY::FATAL
};

inline Severity to_severity(std::string severity, Severity def = Severity::info)
{
    std::transform(severity.begin(), severity.end(), severity.begin(), [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
    if (severity == "trace")
        return Severity::trace;
    if (severity == "debug")
        return Severity::debug;
    if (severity == "info")
        return Severity::info;
    if (severity == "notice")
        return Severity::notice;
    if (severity == "warning")
        return Severity::warning;
    if (severity == "error")
        return Severity::error;
    if (severity == "fatal")
        return Severity::fatal;
    return def;
}

inline std::string to_string(Severity logSeverity)
{
    switch (logSeverity)
    {
        case Severity::trace:
            return "Trace";
        case Severity::debug:
            return "Debug";
        case Severity::info:
            return "Info";
        case Severity::notice:
            return "Notice";
        case Severity::warning:
            return "Warn";
        case Severity::error:
            return "Error";
        case Severity::fatal:
            return "Fatal";
        default:
            return "Info";
    }
}

struct Conditional
{
    using EvalFunc = std::function<bool()>;

    Conditional() : func_([] { return true; })
    {
    }

    explicit Conditional(EvalFunc func) : func_(std::move(func))
    {
    }

    explicit Conditional(bool value) : func_([value] { return value; })
    {
    }

    virtual ~Conditional() = default;

    virtual bool is_true() const
    {
        return func_();
    }

protected:
    EvalFunc func_;
};

struct Timestamp
{
    using time_point_sys_clock = std::chrono::time_point<std::chrono::system_clock>;

    explicit Timestamp(std::nullptr_t) : is_null_(true)
    {
    }

    Timestamp() : Timestamp(nullptr)
    {
    }

    explicit Timestamp(const time_point_sys_clock& time_point) : time_point(time_point), is_null_(false)
    {
    }

    explicit Timestamp(time_point_sys_clock&& time_point) : time_point(time_point), is_null_(false)
    {
    }

    explicit operator bool() const
    {
        return !is_null_;
    }

    std::string to_string(const std::string& format = "%Y-%m-%d %H-%M-%S.#ms") const
    {
        if (is_null_)
            return format;

        const std::time_t now_c = std::chrono::system_clock::to_time_t(time_point);
        std::tm now_tm{};
#ifdef _WIN32
        localtime_s(&now_tm, &now_c);
#else
        localtime_r(&now_c, &now_tm);
#endif
        char buffer[256]{};
        std::strftime(buffer, sizeof(buffer), format.c_str(), &now_tm);
        std::string result(buffer);
        const auto pos = result.find("#ms");
        if (pos != std::string::npos)
        {
            const auto ms = std::chrono::duration_cast<std::chrono::milliseconds>(time_point.time_since_epoch()) % std::chrono::seconds(1);
            std::stringstream ss;
            ss << std::setfill('0') << std::setw(3) << ms.count();
            result.replace(pos, 3, ss.str());
        }
        return result;
    }

    time_point_sys_clock time_point{};

private:
    bool is_null_{true};
};

struct Tag
{
    explicit Tag(std::nullptr_t) : is_null_(true)
    {
    }

    Tag() : Tag(nullptr)
    {
    }

    explicit Tag(const char* text) : text(text == nullptr ? "" : text), is_null_(text == nullptr)
    {
    }

    explicit Tag(const std::string& text) : text(text), is_null_(false)
    {
    }

    explicit Tag(std::string&& text) : text(std::move(text)), is_null_(false)
    {
    }

    explicit operator bool() const
    {
        return !is_null_;
    }

    bool operator<(const Tag& other) const
    {
        return text < other.text;
    }

    std::string text;

private:
    bool is_null_{true};
};

struct Function
{
    Function(const char* name, const char* file, size_t line) : name(name == nullptr ? "" : name), file(file == nullptr ? "" : file), line(line), is_null_(false)
    {
    }

    explicit Function(std::nullptr_t) : line(0), is_null_(true)
    {
    }

    Function() : Function(nullptr)
    {
    }

    explicit operator bool() const
    {
        return !is_null_;
    }

    std::string name;
    std::string file;
    size_t line{0};

private:
    bool is_null_{true};
};

struct Metadata
{
    Severity severity{Severity::trace};
    Tag tag{nullptr};
    Function function{nullptr};
    Timestamp timestamp{nullptr};
};

class Filter
{
public:
    Filter() = default;

    explicit Filter(Severity severity)
    {
        add_filter(severity);
    }

    bool match(const Metadata& metadata) const
    {
        if (tag_filter_.empty())
            return true;

        auto iter = tag_filter_.find(metadata.tag);
        if (iter != tag_filter_.end())
            return metadata.severity >= iter->second;

        iter = tag_filter_.find(Tag("*"));
        if (iter != tag_filter_.end())
            return metadata.severity >= iter->second;

        return false;
    }

    void add_filter(const Tag& tag, Severity severity)
    {
        tag_filter_[tag] = severity;
    }

    void add_filter(Severity severity)
    {
        tag_filter_[Tag("*")] = severity;
    }

    void add_filter(const std::string& filter)
    {
        const auto pos = filter.find(':');
        if (pos != std::string::npos)
            add_filter(Tag(filter.substr(0, pos)), to_severity(filter.substr(pos + 1)));
        else
            add_filter(to_severity(filter));
    }

private:
    std::map<Tag, Severity> tag_filter_;
};

class Log
{
public:
    static constexpr const char* default_format = "%Y-%m-%d %H-%M-%S.#ms [#severity] (#tag_func)";

    static void init_stdout(const Filter& filter = Filter(), const std::string& format = default_format)
    {
        std::lock_guard<std::mutex> lock(mutex());
        initConsole(true, filter, format);
    }

    static void init_stdout(Severity severity)
    {
        std::lock_guard<std::mutex> lock(mutex());
        initConsole(true, severity);
    }

    static void init_stderr(const Filter& filter = Filter(), const std::string& format = default_format)
    {
        std::lock_guard<std::mutex> lock(mutex());
        initConsole(false, filter, format);
    }

    static void init_stderr(Severity severity)
    {
        std::lock_guard<std::mutex> lock(mutex());
        initConsole(false, severity);
    }

    static void init_file(const Filter& filter, const std::string& filename, const std::string& format = default_format)
    {
        std::lock_guard<std::mutex> lock(mutex());
        initFile(filter, filename, format);
    }

    static void init_native(const std::string& ident, const Filter& filter)
    {
        std::lock_guard<std::mutex> lock(mutex());
        initNative(ident, filter);
    }

    static void init_null()
    {
        std::lock_guard<std::mutex> lock(mutex());
        auto sink = std::make_shared<spdlog::sinks::null_sink_mt>();
        config().logger = std::make_shared<spdlog::logger>("snapcast-null", sink);
        config().logger->set_pattern("%v");
        config().filter = Filter();
        config().format = default_format;
        config().enabled = false;
    }

    static std::shared_ptr<spdlog::logger> logger()
    {
        std::lock_guard<std::mutex> lock(mutex());
        if (!config().logger)
        {
            auto sink = std::make_shared<spdlog::sinks::stderr_color_sink_mt>();
            config().logger = std::make_shared<spdlog::logger>("snapcast-stderr", sink);
            config().logger->set_pattern("%v");
            config().format = default_format;
            config().filter = Filter();
            config().enabled = true;
        }
        return config().logger;
    }

    static Filter filter()
    {
        std::lock_guard<std::mutex> lock(mutex());
        return config().filter;
    }

    static std::string format()
    {
        std::lock_guard<std::mutex> lock(mutex());
        return config().format;
    }

    static bool enabled()
    {
        std::lock_guard<std::mutex> lock(mutex());
        return config().enabled;
    }

private:
    struct Config
    {
        std::shared_ptr<spdlog::logger> logger;
        Filter filter{};
        std::string format{default_format};
        bool enabled{true};
    };

    static Config& config()
    {
        static Config cfg;
        return cfg;
    }

    static std::mutex& mutex()
    {
        static std::mutex mtx;
        return mtx;
    }

    static void initConsole(bool stdout_sink, const Filter& filter = Filter(), const std::string& format = default_format)
    {
        std::shared_ptr<spdlog::sinks::sink> sink =
            stdout_sink ? std::static_pointer_cast<spdlog::sinks::sink>(std::make_shared<spdlog::sinks::stdout_color_sink_mt>())
                        : std::static_pointer_cast<spdlog::sinks::sink>(std::make_shared<spdlog::sinks::stderr_color_sink_mt>());
        config().logger = std::make_shared<spdlog::logger>(stdout_sink ? "snapcast-stdout" : "snapcast-stderr", sink);
        config().logger->set_pattern("%v");
        config().filter = filter;
        config().format = format;
        config().enabled = true;
    }

    static void initConsole(bool stdout_sink, Severity severity)
    {
        Filter filter;
        filter.add_filter(severity);
        initConsole(stdout_sink, filter, default_format);
    }

    static void initFile(const Filter& filter, const std::string& filename, const std::string& format = default_format)
    {
        auto sink = std::make_shared<spdlog::sinks::basic_file_sink_mt>(filename, true);
        config().logger = std::make_shared<spdlog::logger>("snapcast-file", sink);
        config().logger->set_pattern("%v");
        config().filter = filter;
        config().format = format;
        config().enabled = true;
    }

    static void initNative(const std::string& ident, const Filter& filter)
    {
#if !defined(_WIN32) && !defined(__ANDROID__)
        auto sink = std::make_shared<spdlog::sinks::syslog_sink_mt>(ident, LOG_PID, LOG_USER, true);
        config().logger = std::make_shared<spdlog::logger>("snapcast-native", sink);
#else
        auto sink = std::make_shared<spdlog::sinks::stderr_color_sink_mt>();
        config().logger = std::make_shared<spdlog::logger>("snapcast-native", sink);
#endif
        config().logger->set_pattern("%v");
        config().filter = filter;
        config().format = default_format;
        config().enabled = true;
    }
};

class LogLine
{
public:
    LogLine(Severity severity, const char* function_name, const char* file_name, size_t line_number)
        : metadata_{severity, Tag(nullptr), Function(function_name, file_name, line_number), Timestamp(std::chrono::system_clock::now())}
    {
    }

    LogLine(Severity severity, std::nullptr_t, const char* function_name, const char* file_name, size_t line_number) : metadata_{severity, Tag(nullptr), Function(function_name, file_name, line_number), Timestamp(std::chrono::system_clock::now())}
    {
    }

    LogLine(Severity severity, const char* tag, const char* function_name, const char* file_name, size_t line_number)
        : metadata_{severity, Tag(tag), Function(function_name, file_name, line_number), Timestamp(std::chrono::system_clock::now())}
    {
    }

    LogLine(Severity severity, const std::string& tag, const char* function_name, const char* file_name, size_t line_number)
        : metadata_{severity, Tag(tag), Function(function_name, file_name, line_number), Timestamp(std::chrono::system_clock::now())}
    {
    }

    ~LogLine()
    {
        if (!enabled_ || !Log::enabled())
            return;

        const Filter filter = Log::filter();
        if (!filter.match(metadata_))
            return;

        std::string message = stream_.str();
        if (!message.empty() && (message.back() == '\n'))
            message.pop_back();
        const std::string output = format_message(Log::format(), metadata_, message);

        auto logger = Log::logger();
        logger->log(map_level(metadata_.severity), "{}", output);
    }

    LogLine& operator<<(const Conditional& conditional)
    {
        enabled_ = enabled_ && conditional.is_true();
        return *this;
    }

    LogLine& tag(std::string_view value)
    {
        metadata_.tag = Tag(std::string(value));
        return *this;
    }

    template <typename T, typename = std::enable_if_t<!std::is_base_of_v<Conditional, std::decay_t<T>>>>
    LogLine& operator<<(const T& value)
    {
        if (enabled_)
            stream_ << value;
        return *this;
    }

private:
    static spdlog::level::level_enum map_level(Severity severity)
    {
        switch (severity)
        {
            case Severity::trace:
                return spdlog::level::trace;
            case Severity::debug:
                return spdlog::level::debug;
            case Severity::info:
            case Severity::notice:
                return spdlog::level::info;
            case Severity::warning:
                return spdlog::level::warn;
            case Severity::error:
                return spdlog::level::err;
            case Severity::fatal:
                return spdlog::level::critical;
            default:
                return spdlog::level::info;
        }
    }

    static void replace_all(std::string& text, const std::string& from, const std::string& to)
    {
        size_t pos = 0;
        while ((pos = text.find(from, pos)) != std::string::npos)
        {
            text.replace(pos, from.size(), to);
            pos += to.size();
        }
    }

    static std::string format_message(const std::string& format, const Metadata& metadata, const std::string& message)
    {
        std::string result = metadata.timestamp ? metadata.timestamp.to_string(format) : format;
        replace_all(result, "#severity", to_string(metadata.severity));

        const std::string tag_func = metadata.tag ? metadata.tag.text : (metadata.function ? metadata.function.name : "log");
        replace_all(result, "#tag_func", tag_func);
        replace_all(result, "#tag", metadata.tag ? metadata.tag.text : "");
        replace_all(result, "#function", metadata.function ? metadata.function.name : "");

        const auto pos = result.find("#message");
        if (pos != std::string::npos)
            result.replace(pos, 8, message);
        else if (result.empty() || (result.back() == ' '))
            result += message;
        else
            result += " " + message;

        return result;
    }

    Metadata metadata_{};
    bool enabled_{true};
    std::ostringstream stream_;
};

inline std::ostream& operator<<(std::ostream& os, const Severity& log_severity)
{
    os << to_string(log_severity);
    return os;
}

inline std::ostream& operator<<(std::ostream& os, const Tag& tag)
{
    if (tag)
        os << tag.text;
    return os;
}

inline std::ostream& operator<<(std::ostream& os, const Function& function)
{
    if (function)
        os << function.name;
    return os;
}

inline std::ostream& operator<<(std::ostream& os, const Timestamp& timestamp)
{
    if (timestamp)
        os << timestamp.to_string();
    return os;
}

inline LogLine make_logline(Severity severity, const char* function_name, const char* file_name, size_t line_number)
{
    return LogLine(severity, function_name, file_name, line_number);
}

} // namespace snapcast::logging

#define LOG(SEVERITY_) snapcast::logging::make_logline(static_cast<snapcast::logging::Severity>(SEVERITY_), __func__, __FILE__, __LINE__)

#ifdef _WIN32
#pragma pop_macro("DEBUG")
#pragma pop_macro("ERROR")
#endif

#endif
