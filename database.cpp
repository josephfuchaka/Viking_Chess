#include "database.hpp"

#include <sqlite3.h>

#include <filesystem>
#include <utility>

namespace
{
constexpr const char* kSchemaSql = R"sql(
PRAGMA foreign_keys = ON;

CREATE TABLE IF NOT EXISTS settings (
    key TEXT PRIMARY KEY NOT NULL,
    value TEXT NOT NULL
);

CREATE TABLE IF NOT EXISTS games (
    id INTEGER PRIMARY KEY AUTOINCREMENT,
    slot TEXT NOT NULL UNIQUE,
    board TEXT NOT NULL,
    current_side INTEGER NOT NULL,
    attacker_name TEXT,
    defender_name TEXT,
    updated_at TEXT NOT NULL DEFAULT (datetime('now', 'localtime'))
);

CREATE TABLE IF NOT EXISTS game_history (
    id INTEGER PRIMARY KEY AUTOINCREMENT,
    attacker_name TEXT NOT NULL,
    defender_name TEXT NOT NULL,
    winner TEXT NOT NULL,
    game_type TEXT NOT NULL,
    date TEXT NOT NULL DEFAULT (datetime('now', 'localtime'))
);

CREATE TABLE IF NOT EXISTS system_log (
    id INTEGER PRIMARY KEY AUTOINCREMENT,
    logged_at TEXT NOT NULL DEFAULT (strftime('%Y-%m-%d %H:%M:%S', 'now', 'localtime')),
    level TEXT NOT NULL,
    category TEXT NOT NULL,
    message TEXT NOT NULL,
    details TEXT
);

CREATE INDEX IF NOT EXISTS idx_system_log_logged_at ON system_log (logged_at DESC);
CREATE INDEX IF NOT EXISTS idx_system_log_level ON system_log (level);
CREATE INDEX IF NOT EXISTS idx_system_log_category ON system_log (category);

INSERT OR IGNORE INTO settings (key, value) VALUES ('schema_version', '2');
)sql";

const char* LogLevelToString(LogLevel level)
{
    switch (level)
    {
    case LogLevel::Debug:    return "DEBUG";
    case LogLevel::Info:     return "INFO";
    case LogLevel::Warning:  return "WARNING";
    case LogLevel::Error:    return "ERROR";
    case LogLevel::Critical: return "CRITICAL";
    }
    return "INFO";
}

bool ExecSql(sqlite3* db, const char* sql, std::string& error)
{
    char* errMsg = nullptr;
    const int rc = sqlite3_exec(db, sql, nullptr, nullptr, &errMsg);
    if (rc != SQLITE_OK)
    {
        error = errMsg ? errMsg : sqlite3_errstr(rc);
        sqlite3_free(errMsg);
        return false;
    }
    return true;
}
} // namespace

GameDatabase::~GameDatabase()
{
    Close();
}

void GameDatabase::SetError(std::string message)
{
    lastError_ = std::move(message);
}

bool GameDatabase::Open(std::string_view path, std::string_view encryptionKey)
{
    Close();

    if (encryptionKey.empty())
    {
        SetError("Encryption key must not be empty");
        return false;
    }

    const std::filesystem::path dbPath(path);
    if (const auto parent = dbPath.parent_path(); !parent.empty())
        std::filesystem::create_directories(parent);

    const std::string dbPathStr(dbPath.string());
    if (sqlite3_open_v2(dbPathStr.c_str(), &db_,
                        SQLITE_OPEN_READWRITE | SQLITE_OPEN_CREATE, nullptr) != SQLITE_OK)
    {
        SetError(db_ ? sqlite3_errmsg(db_) : "Failed to open database");
        Close();
        return false;
    }

    if (sqlite3_key(db_, encryptionKey.data(),
                    static_cast<int>(encryptionKey.size())) != SQLITE_OK)
    {
        SetError("Failed to apply database encryption key");
        Close();
        return false;
    }

    if (!ExecSql(db_, "SELECT count(*) FROM sqlite_master;", lastError_))
    {
        SetError("Database encryption key is invalid or file is corrupt");
        Close();
        return false;
    }

    return InitSchema();
}

void GameDatabase::Close()
{
    if (db_ != nullptr)
    {
        sqlite3_close(db_);
        db_ = nullptr;
    }
}

bool GameDatabase::InitSchema()
{
    bool ok = ExecSql(db_, kSchemaSql, lastError_);
    if (ok)
    {
        std::string dummyError;
        ExecSql(db_, "ALTER TABLE games ADD COLUMN attacker_name TEXT;", dummyError);
        ExecSql(db_, "ALTER TABLE games ADD COLUMN defender_name TEXT;", dummyError);
    }
    return ok;
}

std::optional<std::string> GameDatabase::GetSetting(std::string_view key) const
{
    if (!IsOpen())
        return std::nullopt;

    const char* sql = "SELECT value FROM settings WHERE key = ? LIMIT 1;";
    sqlite3_stmt* stmt = nullptr;
    if (sqlite3_prepare_v2(db_, sql, -1, &stmt, nullptr) != SQLITE_OK)
        return std::nullopt;

    sqlite3_bind_text(stmt, 1, key.data(), static_cast<int>(key.size()), SQLITE_TRANSIENT);

    std::optional<std::string> value;
    if (sqlite3_step(stmt) == SQLITE_ROW)
    {
        const unsigned char* text = sqlite3_column_text(stmt, 0);
        if (text != nullptr)
            value = reinterpret_cast<const char*>(text);
    }

    sqlite3_finalize(stmt);
    return value;
}

bool GameDatabase::SetSetting(std::string_view key, std::string_view value)
{
    if (!IsOpen())
    {
        SetError("Database is not open");
        return false;
    }

    const char* sql =
        "INSERT INTO settings (key, value) VALUES (?, ?) "
        "ON CONFLICT(key) DO UPDATE SET value = excluded.value;";
    sqlite3_stmt* stmt = nullptr;
    if (sqlite3_prepare_v2(db_, sql, -1, &stmt, nullptr) != SQLITE_OK)
    {
        SetError(sqlite3_errmsg(db_));
        return false;
    }

    sqlite3_bind_text(stmt, 1, key.data(), static_cast<int>(key.size()), SQLITE_TRANSIENT);
    sqlite3_bind_text(stmt, 2, value.data(), static_cast<int>(value.size()), SQLITE_TRANSIENT);

    const bool ok = sqlite3_step(stmt) == SQLITE_DONE;
    if (!ok)
        SetError(sqlite3_errmsg(db_));

    sqlite3_finalize(stmt);
    return ok;
}

bool GameDatabase::SaveAutosave(const GameSnapshot& snapshot)
{
    if (!IsOpen())
    {
        SetError("Database is not open");
        return false;
    }

    const char* sql =
        "INSERT INTO games (slot, board, current_side, attacker_name, defender_name, updated_at) "
        "VALUES ('autosave', ?, ?, ?, ?, datetime('now', 'localtime')) "
        "ON CONFLICT(slot) DO UPDATE SET "
        "board = excluded.board, "
        "current_side = excluded.current_side, "
        "attacker_name = excluded.attacker_name, "
        "defender_name = excluded.defender_name, "
        "updated_at = datetime('now', 'localtime');";

    sqlite3_stmt* stmt = nullptr;
    if (sqlite3_prepare_v2(db_, sql, -1, &stmt, nullptr) != SQLITE_OK)
    {
        SetError(sqlite3_errmsg(db_));
        return false;
    }

    sqlite3_bind_text(stmt, 1, snapshot.board.c_str(), static_cast<int>(snapshot.board.size()),
                      SQLITE_TRANSIENT);
    sqlite3_bind_int(stmt, 2, snapshot.currentSide);
    sqlite3_bind_text(stmt, 3, snapshot.attackerName.c_str(), static_cast<int>(snapshot.attackerName.size()),
                      SQLITE_TRANSIENT);
    sqlite3_bind_text(stmt, 4, snapshot.defenderName.c_str(), static_cast<int>(snapshot.defenderName.size()),
                      SQLITE_TRANSIENT);

    const bool ok = sqlite3_step(stmt) == SQLITE_DONE;
    if (!ok)
        SetError(sqlite3_errmsg(db_));

    sqlite3_finalize(stmt);
    return ok;
}

std::optional<GameSnapshot> GameDatabase::LoadAutosave()
{
    if (!IsOpen())
        return std::nullopt;

    const char* sql =
        "SELECT board, current_side, attacker_name, defender_name FROM games WHERE slot = 'autosave' LIMIT 1;";
    sqlite3_stmt* stmt = nullptr;
    if (sqlite3_prepare_v2(db_, sql, -1, &stmt, nullptr) != SQLITE_OK)
        return std::nullopt;

    std::optional<GameSnapshot> snapshot;
    if (sqlite3_step(stmt) == SQLITE_ROW)
    {
        const unsigned char* boardText = sqlite3_column_text(stmt, 0);
        if (boardText != nullptr)
        {
            GameSnapshot loaded;
            loaded.board = reinterpret_cast<const char*>(boardText);
            loaded.currentSide = sqlite3_column_int(stmt, 1);
            const unsigned char* attText = sqlite3_column_text(stmt, 2);
            if (attText != nullptr)
                loaded.attackerName = reinterpret_cast<const char*>(attText);
            const unsigned char* defText = sqlite3_column_text(stmt, 3);
            if (defText != nullptr)
                loaded.defenderName = reinterpret_cast<const char*>(defText);
            snapshot = std::move(loaded);
        }
    }

    sqlite3_finalize(stmt);
    return snapshot;
}

bool GameDatabase::WriteLog(LogLevel level, std::string_view category, std::string_view message,
                            std::string_view details)
{
    if (!IsOpen())
    {
        SetError("Database is not open");
        return false;
    }

    const char* sql =
        "INSERT INTO system_log (logged_at, level, category, message, details) "
        "VALUES (strftime('%Y-%m-%d %H:%M:%S', 'now', 'localtime'), ?, ?, ?, ?);";

    sqlite3_stmt* stmt = nullptr;
    if (sqlite3_prepare_v2(db_, sql, -1, &stmt, nullptr) != SQLITE_OK)
    {
        SetError(sqlite3_errmsg(db_));
        return false;
    }

    sqlite3_bind_text(stmt, 1, LogLevelToString(level), -1, SQLITE_STATIC);
    sqlite3_bind_text(stmt, 2, category.data(), static_cast<int>(category.size()), SQLITE_TRANSIENT);
    sqlite3_bind_text(stmt, 3, message.data(), static_cast<int>(message.size()), SQLITE_TRANSIENT);

    if (details.empty())
        sqlite3_bind_null(stmt, 4);
    else
        sqlite3_bind_text(stmt, 4, details.data(), static_cast<int>(details.size()), SQLITE_TRANSIENT);

    const bool ok = sqlite3_step(stmt) == SQLITE_DONE;
    if (!ok)
        SetError(sqlite3_errmsg(db_));

    sqlite3_finalize(stmt);
    return ok;
}

bool GameDatabase::RecordCompletedGame(std::string_view attackerName, std::string_view defenderName,
                                       std::string_view winner, std::string_view gameType)
{
    if (!IsOpen())
        return false;

    const char* sql =
        "INSERT INTO game_history (attacker_name, defender_name, winner, game_type, date) "
        "VALUES (?, ?, ?, ?, datetime('now', 'localtime'));";

    sqlite3_stmt* stmt = nullptr;
    if (sqlite3_prepare_v2(db_, sql, -1, &stmt, nullptr) != SQLITE_OK)
        return false;

    sqlite3_bind_text(stmt, 1, attackerName.data(), static_cast<int>(attackerName.size()), SQLITE_TRANSIENT);
    sqlite3_bind_text(stmt, 2, defenderName.data(), static_cast<int>(defenderName.size()), SQLITE_TRANSIENT);
    sqlite3_bind_text(stmt, 3, winner.data(), static_cast<int>(winner.size()), SQLITE_TRANSIENT);
    sqlite3_bind_text(stmt, 4, gameType.data(), static_cast<int>(gameType.size()), SQLITE_TRANSIENT);

    const bool ok = sqlite3_step(stmt) == SQLITE_DONE;
    sqlite3_finalize(stmt);
    return ok;
}

std::vector<GameHistoryEntry> GameDatabase::GetGameHistory() const
{
    std::vector<GameHistoryEntry> history;
    if (!IsOpen()) return history;

    const char* sql = "SELECT attacker_name, defender_name, winner, game_type, date FROM game_history ORDER BY date DESC;";
    sqlite3_stmt* stmt = nullptr;
    if (sqlite3_prepare_v2(db_, sql, -1, &stmt, nullptr) != SQLITE_OK)
    {
        return history;
    }

    while (sqlite3_step(stmt) == SQLITE_ROW)
    {
        GameHistoryEntry entry;
        const unsigned char* att = sqlite3_column_text(stmt, 0);
        const unsigned char* def = sqlite3_column_text(stmt, 1);
        const unsigned char* win = sqlite3_column_text(stmt, 2);
        const unsigned char* type = sqlite3_column_text(stmt, 3);
        const unsigned char* dt = sqlite3_column_text(stmt, 4);

        if (att) entry.attacker = reinterpret_cast<const char*>(att);
        if (def) entry.defender = reinterpret_cast<const char*>(def);
        if (win) entry.winner = reinterpret_cast<const char*>(win);
        if (type) entry.gameType = reinterpret_cast<const char*>(type);
        if (dt) entry.date = reinterpret_cast<const char*>(dt);

        history.push_back(std::move(entry));
    }

    sqlite3_finalize(stmt);
    return history;
}
