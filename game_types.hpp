#pragma once

#include <array>
#include <string>
#include <string_view>

enum class Piece : unsigned char { Empty, Defender, King, Attacker };
enum class Side : unsigned char { Defender, Attacker };
enum class GameType : unsigned char { Tablut, ArdRi, Copenhagen, FetlarHnefatafl };
enum class GameMode : unsigned char { HumanVsHuman, HumanVsAI, AIVsHuman, AIVsAI };
enum class AIPersonality : unsigned char { Berserker, Shieldmaiden, Seer };

inline const char* AIPersonalityToString(AIPersonality personality)
{
    switch (personality)
    {
    case AIPersonality::Berserker:    return "The Berserker";
    case AIPersonality::Shieldmaiden: return "The Shieldmaiden";
    case AIPersonality::Seer:         return "The Seer";
    }
    return "Unknown";
}

inline const char* GameModeToString(GameMode mode)
{
    switch (mode)
    {
    case GameMode::HumanVsHuman: return "Human vs Human";
    case GameMode::HumanVsAI:    return "Human vs AI";
    case GameMode::AIVsHuman:    return "AI vs Human";
    case GameMode::AIVsAI:       return "AI vs AI";
    }
    return "Unknown";
}

constexpr int MAX_BOARD_SIZE = 11;

using Board = std::array<std::array<Piece, MAX_BOARD_SIZE>, MAX_BOARD_SIZE>;

struct GameVariantInfo
{
    GameType type;
    const char* name;
    const char* subtitle;
    const char* description;
    int boardSize;
    bool shieldWallCaptures;
    bool edgeForts;
};

constexpr int GAME_TYPE_COUNT = 4;

const GameVariantInfo& GetGameVariant(GameType type);
const GameVariantInfo& GetGameVariantByIndex(int index);
int GameTypeToIndex(GameType type);
GameType IndexToGameType(int index);
std::string GameTypeToSettingValue(GameType type);
GameType GameTypeFromSettingValue(std::string_view value);

int CellPixelSize(int boardSize);
Board MakeStartingBoard(GameType type);
void ClearBoard(Board& board, int boardSize);

bool InBounds(int row, int col, int boardSize);
bool IsThrone(int row, int col, int boardSize);
bool IsCorner(int row, int col, int boardSize);

std::string SerializeBoard(const Board& board, int boardSize);
bool DeserializeBoard(std::string_view data, Board& board, int boardSize);
