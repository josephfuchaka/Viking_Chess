#include "game_types.hpp"

#include <algorithm>

namespace
{
constexpr int kInnerBoardPixels = MAX_BOARD_SIZE * 64;

constexpr GameVariantInfo kVariants[] = {
    {GameType::Tablut, "Tablut", "9x9 - Finnish",
     "9x9 board. Finnish variant, smaller and faster.", 9, false, false},
    {GameType::ArdRi, "Ard Ri", "7x7 - Scottish",
     "7x7 board. Scottish variant, very fast-paced.", 7, false, false},
    {GameType::Copenhagen, "Copenhagen Rules", "11x11",
     "11x11 board. Shield-wall captures and edge forts.", 11, true, true},
    {GameType::FetlarHnefatafl, "Fetlar Hnefatafl", "11x11 - Tournament",
     "11x11 board. Modern tournament standard rules.", 11, false, false},
};

void PlaceKing(Board& board, int row, int col)
{
    board[static_cast<std::size_t>(row)][static_cast<std::size_t>(col)] = Piece::King;
}

void PlaceDefenders(Board& board, const int (*positions)[2], int count)
{
    for (int i = 0; i < count; ++i)
        board[static_cast<std::size_t>(positions[i][0])][static_cast<std::size_t>(positions[i][1])] =
            Piece::Defender;
}

void FillEdgeAttackers(Board& board, int boardSize, int spanStart, int spanEnd)
{
    const int last = boardSize - 1;
    const int center = boardSize / 2;

    for (int col = spanStart; col <= spanEnd; ++col)
    {
        board[0][static_cast<std::size_t>(col)] = Piece::Attacker;
        board[static_cast<std::size_t>(last)][static_cast<std::size_t>(col)] = Piece::Attacker;
    }
    for (int row = spanStart; row <= spanEnd; ++row)
    {
        board[static_cast<std::size_t>(row)][0] = Piece::Attacker;
        board[static_cast<std::size_t>(row)][static_cast<std::size_t>(last)] = Piece::Attacker;
    }

    if (boardSize == 11)
    {
        board[1][static_cast<std::size_t>(center)] = Piece::Attacker;
        board[static_cast<std::size_t>(last - 1)][static_cast<std::size_t>(center)] = Piece::Attacker;
        board[static_cast<std::size_t>(center)][1] = Piece::Attacker;
        board[static_cast<std::size_t>(center)][static_cast<std::size_t>(last - 1)] = Piece::Attacker;
    }
}

Board MakeTablutBoard()
{
    Board board{};
    ClearBoard(board, 9);
    PlaceKing(board, 4, 4);

    const int defenders[][2] = {
        {3, 4}, {5, 4}, {4, 3}, {4, 5}, {3, 3}, {3, 5}, {5, 3}, {5, 5},
    };
    PlaceDefenders(board, defenders, 8);
    FillEdgeAttackers(board, 9, 3, 5);
    return board;
}

Board MakeArdRiBoard()
{
    Board board{};
    ClearBoard(board, 7);
    PlaceKing(board, 3, 3);

    const int defenders[][2] = {{2, 3}, {4, 3}, {3, 2}, {3, 4}};
    PlaceDefenders(board, defenders, 4);
    FillEdgeAttackers(board, 7, 2, 4);
    return board;
}

Board MakeElevenBoard()
{
    Board board{};
    ClearBoard(board, 11);
    PlaceKing(board, 5, 5);

    const int defenders[][2] = {
        {4, 5}, {6, 5}, {5, 4}, {5, 6}, {4, 4}, {4, 6}, {6, 4}, {6, 6},
        {3, 5}, {7, 5}, {5, 3}, {5, 7},
    };
    PlaceDefenders(board, defenders, 12);
    FillEdgeAttackers(board, 11, 3, 7);
    return board;
}
} // namespace

const GameVariantInfo& GetGameVariant(const GameType type)
{
    return kVariants[GameTypeToIndex(type)];
}

const GameVariantInfo& GetGameVariantByIndex(const int index)
{
    return kVariants[std::clamp(index, 0, GAME_TYPE_COUNT - 1)];
}

int GameTypeToIndex(const GameType type)
{
    return static_cast<int>(type);
}

GameType IndexToGameType(const int index)
{
    return static_cast<GameType>(std::clamp(index, 0, GAME_TYPE_COUNT - 1));
}

std::string GameTypeToSettingValue(const GameType type)
{
    switch (type)
    {
    case GameType::Tablut:           return "tablut";
    case GameType::ArdRi:            return "ard_ri";
    case GameType::Copenhagen:       return "copenhagen";
    case GameType::FetlarHnefatafl:  return "fetlar";
    }
    return "fetlar";
}

GameType GameTypeFromSettingValue(const std::string_view value)
{
    if (value == "tablut")
        return GameType::Tablut;
    if (value == "ard_ri")
        return GameType::ArdRi;
    if (value == "copenhagen")
        return GameType::Copenhagen;
    return GameType::FetlarHnefatafl;
}

int CellPixelSize(const int boardSize)
{
    return kInnerBoardPixels / boardSize;
}

Board MakeStartingBoard(const GameType type)
{
    switch (type)
    {
    case GameType::Tablut:           return MakeTablutBoard();
    case GameType::ArdRi:            return MakeArdRiBoard();
    case GameType::Copenhagen:
    case GameType::FetlarHnefatafl:  return MakeElevenBoard();
    }
    return MakeElevenBoard();
}

void ClearBoard(Board& board, const int boardSize)
{
    for (int row = 0; row < boardSize; ++row)
        for (int col = 0; col < boardSize; ++col)
            board[static_cast<std::size_t>(row)][static_cast<std::size_t>(col)] = Piece::Empty;
}

bool InBounds(const int row, const int col, const int boardSize)
{
    return row >= 0 && row < boardSize && col >= 0 && col < boardSize;
}

bool IsThrone(const int row, const int col, const int boardSize)
{
    const int center = boardSize / 2;
    return row == center && col == center;
}

bool IsCorner(const int row, const int col, const int boardSize)
{
    const int last = boardSize - 1;
    return (row == 0 || row == last) && (col == 0 || col == last);
}

std::string SerializeBoard(const Board& board, const int boardSize)
{
    std::string data;
    data.reserve(static_cast<std::size_t>(boardSize * boardSize));
    for (int row = 0; row < boardSize; ++row)
        for (int col = 0; col < boardSize; ++col)
        {
            switch (board[static_cast<std::size_t>(row)][static_cast<std::size_t>(col)])
            {
            case Piece::Defender: data.push_back('d'); break;
            case Piece::King:     data.push_back('k'); break;
            case Piece::Attacker: data.push_back('a'); break;
            default:              data.push_back('.'); break;
            }
        }
    return data;
}

bool DeserializeBoard(const std::string_view data, Board& board, const int boardSize)
{
    const int expected = boardSize * boardSize;
    if (static_cast<int>(data.size()) != expected)
        return false;

    int index = 0;
    for (int row = 0; row < boardSize; ++row)
    {
        for (int col = 0; col < boardSize; ++col)
        {
            switch (data[static_cast<std::size_t>(index++)])
            {
            case 'd': case 'D': board[static_cast<std::size_t>(row)][static_cast<std::size_t>(col)] = Piece::Defender; break;
            case 'k': case 'K': board[static_cast<std::size_t>(row)][static_cast<std::size_t>(col)] = Piece::King; break;
            case 'a': case 'A': board[static_cast<std::size_t>(row)][static_cast<std::size_t>(col)] = Piece::Attacker; break;
            default:            board[static_cast<std::size_t>(row)][static_cast<std::size_t>(col)] = Piece::Empty; break;
            }
        }
    }
    return true;
}
