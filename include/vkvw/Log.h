// Licensed under MIT License
// Copyright (c) 2026 Martin Varga
//
// Log.h
// Core logging library

#pragma once
#include <string_view>
#include <format>
#include <string>
#include <source_location>

namespace vkvw {
    enum class LogLevel {
        Trace,
        Debug,
        Info,
        Warn,
        Error,
        Fatal
    };

    class Logger {
    public:
        static void Log(LogLevel level,
                        std::string_view category,
                        std::string_view message,
                        const std::source_location& loc = std::source_location::current());

        template<typename... Args>
        static void FormatLog(LogLevel level,
                              std::string_view category,
                              const std::source_location& loc,
                              std::format_string<Args...> fmt,
                              Args&&... args) {
            std::string msg = std::format(fmt, std::forward<Args>(args)...);
            Log(level, category, msg, loc);
        }
    };
}

// Defines log macros (trace and debug logs only in debug mode)
#ifndef NDEBUG
    #define LOG_TRACE(Category, Fmt, ...) ::vkvw::Logger::FormatLog(::vkvw::LogLevel::Trace, Category, std::source_location::current(), Fmt __VA_OPT__(,) __VA_ARGS__)
    #define LOG_DEBUG(Category, Fmt, ...) ::vkvw::Logger::FormatLog(::vkvw::LogLevel::Debug, Category, std::source_location::current(), Fmt __VA_OPT__(,) __VA_ARGS__)
#else
    #define LOG_TRACE(Category, Fmt, ...) do { (void)sizeof(Category); } while(false)
    #define LOG_DEBUG(Category, Fmt, ...) do { (void)sizeof(Category); } while(false)
#endif
#define LOG_INFO(Category, Fmt, ...)  ::vkvw::Logger::FormatLog(::vkvw::LogLevel::Info,  Category, std::source_location::current(), Fmt __VA_OPT__(,) __VA_ARGS__)
#define LOG_WARN(Category, Fmt, ...)  ::vkvw::Logger::FormatLog(::vkvw::LogLevel::Warn,  Category, std::source_location::current(), Fmt __VA_OPT__(,) __VA_ARGS__)
#define LOG_ERROR(Category, Fmt, ...) ::vkvw::Logger::FormatLog(::vkvw::LogLevel::Error, Category, std::source_location::current(), Fmt __VA_OPT__(,) __VA_ARGS__)
#define LOG_FATAL(Category, Fmt, ...) ::vkvw::Logger::FormatLog(::vkvw::LogLevel::Fatal, Category, std::source_location::current(), Fmt __VA_OPT__(,) __VA_ARGS__)
