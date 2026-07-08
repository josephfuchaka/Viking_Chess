#include "system_log.hpp"

#include "raylib.h"

#include <cstdio>

SystemLog* SystemLog::activeInstance_ = nullptr;

SystemLog::SystemLog(GameDatabase& database) : database_(database)
{
    activeInstance_ = this;
}

void SystemLog::Write(LogLevel level, std::string_view category, std::string_view message,
                      std::string_view details)
{
    database_.WriteLog(level, category, message, details);
}

void SystemLog::Debug(std::string_view category, std::string_view message, std::string_view details)
{
    Write(LogLevel::Debug, category, message, details);
}

void SystemLog::Info(std::string_view category, std::string_view message, std::string_view details)
{
    Write(LogLevel::Info, category, message, details);
}

void SystemLog::Warning(std::string_view category, std::string_view message,
                        std::string_view details)
{
    Write(LogLevel::Warning, category, message, details);
}

void SystemLog::Error(std::string_view category, std::string_view message, std::string_view details)
{
    Write(LogLevel::Error, category, message, details);
}

void SystemLog::Critical(std::string_view category, std::string_view message,
                         std::string_view details)
{
    Write(LogLevel::Critical, category, message, details);
}

void SystemLog::RaylibTraceCallback(int msgType, const char* text, va_list args)
{
    if (activeInstance_ == nullptr)
        return;

    char buffer[2048];
    vsnprintf(buffer, sizeof(buffer), text, args);
    buffer[sizeof(buffer) - 1] = '\0';

    LogLevel level = LogLevel::Info;
    const char* category = "raylib";

    switch (msgType)
    {
    case LOG_TRACE:
    case LOG_DEBUG:
        level = LogLevel::Debug;
        category = "raylib.debug";
        break;
    case LOG_INFO:
        level = LogLevel::Info;
        category = "raylib.info";
        break;
    case LOG_WARNING:
        level = LogLevel::Warning;
        category = "raylib.warning";
        break;
    case LOG_ERROR:
        level = LogLevel::Error;
        category = "raylib.error";
        break;
    case LOG_FATAL:
        level = LogLevel::Critical;
        category = "raylib.fatal";
        break;
    default:
        break;
    }

    activeInstance_->Write(level, category, buffer, {});
}

void SystemLog::InstallRaylibCallback()
{
    SetTraceLogCallback(RaylibTraceCallback);
    SetTraceLogLevel(LOG_ALL);
}
