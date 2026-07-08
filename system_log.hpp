#pragma once

#include "database.hpp"

#include <cstdarg>
#include <string_view>

class SystemLog
{
public:
    explicit SystemLog(GameDatabase& database);

    void Debug(std::string_view category, std::string_view message, std::string_view details = {});
    void Info(std::string_view category, std::string_view message, std::string_view details = {});
    void Warning(std::string_view category, std::string_view message, std::string_view details = {});
    void Error(std::string_view category, std::string_view message, std::string_view details = {});
    void Critical(std::string_view category, std::string_view message, std::string_view details = {});

    void InstallRaylibCallback();

private:
    GameDatabase& database_;

    void Write(LogLevel level, std::string_view category, std::string_view message,
               std::string_view details);

    static void RaylibTraceCallback(int msgType, const char* text, va_list args);

    static SystemLog* activeInstance_;
};
