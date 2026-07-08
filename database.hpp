#pragma once

#include <optional>
#include <string>
#include <string_view>
#include <vector>

struct GameSnapshot
{
    std::string board;
    int currentSide = 0;
    std::string attackerName;
    std::string defenderName;
};

struct GameHistoryEntry
{
    std::string attacker;
    std::string defender;
    std::string winner;
    std::string gameType;
    std::string date;
};

enum class LogLevel
{
    Debug,
    Info,
    Warning,
    Error,
    Critical,
};

class GameDatabase
{
public:
    GameDatabase() = default;
    ~GameDatabase();

    GameDatabase(const GameDatabase&) = delete;
    GameDatabase& operator=(const GameDatabase&) = delete;

    bool Open(std::string_view path, std::string_view encryptionKey);
    void Close();

    [[nodiscard]] bool IsOpen() const { return db_ != nullptr; }
    [[nodiscard]] const std::string& LastError() const { return lastError_; }

    std::optional<std::string> GetSetting(std::string_view key) const;
    bool SetSetting(std::string_view key, std::string_view value);

    bool SaveAutosave(const GameSnapshot& snapshot);
    std::optional<GameSnapshot> LoadAutosave();
    bool RecordCompletedGame(std::string_view attackerName, std::string_view defenderName,
                             std::string_view winner, std::string_view gameType);
    std::vector<GameHistoryEntry> GetGameHistory() const;

    bool WriteLog(LogLevel level, std::string_view category, std::string_view message,
                  std::string_view details = {});

private:
    struct sqlite3* db_ = nullptr;
    std::string lastError_;

    bool InitSchema();
    void SetError(std::string message);
};
