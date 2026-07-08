#include "raylib.h"

#include "cegui_app.hpp"
#include "database.hpp"
#include "game_types.hpp"
#include "paths.hpp"
#include "system_log.hpp"
#include "win_dialog.hpp"
#include "video_recorder.hpp"
#include <ctime>

#include <cstdlib>
#include <optional>
#include <string>
#include <vector>
#include <cmath>
#include <algorithm>
#include <filesystem>

namespace
{
constexpr int MARGIN = 50;
constexpr int BOARD_AREA = MAX_BOARD_SIZE * 64 + 2 * MARGIN;
constexpr int SCREEN_WIDTH = BOARD_AREA + 320;
constexpr int SCREEN_HEIGHT = BOARD_AREA + 40;
constexpr int SIDE_PANEL_X = BOARD_AREA;

struct Move
{
    int fromRow, fromCol;
    int toRow, toCol;
    int score = 0;
};

struct PieceAnimation
{
    bool active = false;
    Piece piece = Piece::Empty;
    int fromRow = -1, fromCol = -1;
    int toRow = -1, toCol = -1;
    float progress = 0.0f;
    float speed = 3.0f;
};

struct Particle
{
    Vector2 position;
    Vector2 velocity;
    Color color;
    float alpha;
    float size;
    float rotation;
    float rotationSpeed;
    float life;
};

struct GameStateRecord
{
    Board board;
    Side currentSide;
};

std::string GetDatabaseKey()
{
    if (const char* envKey = std::getenv("VIKING_CHESS_DB_KEY"); envKey != nullptr && envKey[0] != '\0')
        return envKey;
    return "V&@lq'$roCnz'>~]D;C=Nc$w.2wQz,Wbp{{jScPUI1L2?oX7FdRo~!Jqj<*#SF";
}

Side SideFromInt(const int value) { return value == 1 ? Side::Attacker : Side::Defender; }
int SideToInt(const Side side) { return side == Side::Attacker ? 1 : 0; }

Side PieceSide(const Piece piece)
{
    return piece == Piece::Attacker ? Side::Attacker : Side::Defender;
}

bool LoadGameState(GameDatabase& database, const int boardSize, Board& board, Side& currentSide, std::string& attackerName, std::string& defenderName)
{
    const auto snapshot = database.LoadAutosave();
    if (!snapshot)
        return false;
    if (!DeserializeBoard(snapshot->board, board, boardSize))
        return false;
    currentSide = SideFromInt(snapshot->currentSide);
    if (!snapshot->attackerName.empty())
        attackerName = snapshot->attackerName;
    if (!snapshot->defenderName.empty())
        defenderName = snapshot->defenderName;
    return true;
}

void SaveGameState(GameDatabase& database, SystemLog& log, const Board& board, const int boardSize,
                   const Side currentSide, const GameType gameType, const std::string& attackerName, const std::string& defenderName)
{
    database.SetSetting("game_type", GameTypeToSettingValue(gameType));
    database.SetSetting("autosave_board_size", std::to_string(boardSize));
    GameSnapshot snapshot;
    snapshot.board = SerializeBoard(board, boardSize);
    snapshot.currentSide = SideToInt(currentSide);
    snapshot.attackerName = attackerName;
    snapshot.defenderName = defenderName;
    if (!database.SaveAutosave(snapshot))
        log.Warning("game", "Autosave failed", database.LastError());
}

void StartNewGame(Board& board, Side& currentSide, const GameType gameType)
{
    board = MakeStartingBoard(gameType);
    currentSide = Side::Defender;
}

bool IsOrthogonal(const int fromRow, const int fromCol, const int toRow, const int toCol)
{
    return (fromRow == toRow && fromCol != toCol) ||
           (fromCol == toCol && fromRow != toRow);
}

bool PathClear(const Board& board, const int fromRow, const int fromCol, const int toRow,
               const int toCol)
{
    if (fromRow == toRow)
    {
        const int step = (toCol > fromCol) ? 1 : -1;
        for (int col = fromCol + step; col != toCol; col += step)
            if (board[static_cast<std::size_t>(fromRow)][static_cast<std::size_t>(col)] !=
                Piece::Empty)
                return false;
    }
    else
    {
        const int step = (toRow > fromRow) ? 1 : -1;
        for (int row = fromRow + step; row != toRow; row += step)
            if (board[static_cast<std::size_t>(row)][static_cast<std::size_t>(fromCol)] !=
                Piece::Empty)
                return false;
    }
    return true;
}

bool CanOccupy(const Board& board, const int row, const int col, const Piece piece,
               const int boardSize)
{
    if (!InBounds(row, col, boardSize))
        return false;
    if (board[static_cast<std::size_t>(row)][static_cast<std::size_t>(col)] != Piece::Empty)
        return false;
    if (IsThrone(row, col, boardSize) && piece != Piece::King)
        return false;
    if (IsCorner(row, col, boardSize) && piece != Piece::King)
        return false;
    return true;
}

bool IsLegalMove(const Board& board, const Side side, const Move& move, const int boardSize)
{
    const Piece piece =
        board[static_cast<std::size_t>(move.fromRow)][static_cast<std::size_t>(move.fromCol)];
    if (piece == Piece::Empty)
        return false;
    if (PieceSide(piece) != side)
        return false;
    if (!IsOrthogonal(move.fromRow, move.fromCol, move.toRow, move.toCol))
        return false;
    if (piece == Piece::King)
    {
        if (std::abs(move.fromRow - move.toRow) > 3 || std::abs(move.fromCol - move.toCol) > 3)
            return false;
    }
    if (!PathClear(board, move.fromRow, move.fromCol, move.toRow, move.toCol))
        return false;
    return CanOccupy(board, move.toRow, move.toCol, piece, boardSize);
}

void ApplyMove(Board& board, const Move& move)
{
    board[static_cast<std::size_t>(move.toRow)][static_cast<std::size_t>(move.toCol)] =
        board[static_cast<std::size_t>(move.fromRow)][static_cast<std::size_t>(move.fromCol)];
    board[static_cast<std::size_t>(move.fromRow)][static_cast<std::size_t>(move.fromCol)] =
        Piece::Empty;
}

bool CheckCaptures(Board& board, const int boardSize, const int row, const int col, const Side currentSide, bool& gameOver, Side& winner, std::string& message,
                    std::vector<Particle>& particles, float& shakeIntensity, float& shakeDuration, const int cellSize)
{
    Side opponent = (currentSide == Side::Attacker) ? Side::Defender : Side::Attacker;
    int dirs[4][2] = {{-1, 0}, {0, 1}, {1, 0}, {0, -1}};
    bool capturedAny = false;

    for (int d = 0; d < 4; ++d)
    {
        int capRow = row + dirs[d][0];
        int capCol = col + dirs[d][1];

        if (InBounds(capRow, capCol, boardSize))
        {
            Piece capPiece = board[static_cast<std::size_t>(capRow)][static_cast<std::size_t>(capCol)];
            if (capPiece != Piece::Empty && PieceSide(capPiece) == opponent)
            {
                int sandRow = capRow + dirs[d][0];
                int sandCol = capCol + dirs[d][1];

                if (InBounds(sandRow, sandCol, boardSize))
                {
                    bool captured = false;
                    if (capPiece == Piece::King)
                    {
                        int kingCaptureCount = 0;
                        bool againstThrone = false;
                        bool againstCorner = false;

                        for (int kd = 0; kd < 4; ++kd)
                        {
                            int adjRow = capRow + dirs[kd][0];
                            int adjCol = capCol + dirs[kd][1];

                            if (InBounds(adjRow, adjCol, boardSize))
                            {
                                Piece adjPiece = board[static_cast<std::size_t>(adjRow)][static_cast<std::size_t>(adjCol)];
                                if (adjPiece == Piece::Attacker)
                                {
                                    kingCaptureCount++;
                                }
                                else if (IsThrone(adjRow, adjCol, boardSize))
                                {
                                    againstThrone = true;
                                    kingCaptureCount++;
                                }
                                else if (IsCorner(adjRow, adjCol, boardSize))
                                {
                                    againstCorner = true;
                                    kingCaptureCount++;
                                }
                            }
                            else
                            {
                                kingCaptureCount++;
                            }
                        }

                        if (kingCaptureCount >= 4 ||
                            (againstThrone && kingCaptureCount >= 3) ||
                            (againstCorner && kingCaptureCount >= 3))
                        {
                            board[static_cast<std::size_t>(capRow)][static_cast<std::size_t>(capCol)] = Piece::Empty;
                            gameOver = true;
                            winner = Side::Attacker;
                            message = "King captured! Attackers win!";
                            captured = true;
                        }
                    }
                    else
                    {
                        Piece sandPiece = board[static_cast<std::size_t>(sandRow)][static_cast<std::size_t>(sandCol)];
                        if ((sandPiece != Piece::Empty && PieceSide(sandPiece) == currentSide) ||
                            IsCorner(sandRow, sandCol, boardSize) ||
                            IsThrone(sandRow, sandCol, boardSize) ||
                            (currentSide == Side::Defender && sandPiece == Piece::King))
                        {
                            board[static_cast<std::size_t>(capRow)][static_cast<std::size_t>(capCol)] = Piece::Empty;
                            captured = true;
                        }
                    }

                    if (captured)
                    {
                        capturedAny = true;
                        shakeIntensity = 8.0f;
                        shakeDuration = 0.25f;

                        float cx = MARGIN + capCol * cellSize + cellSize / 2.0f;
                        float cy = MARGIN + capRow * cellSize + cellSize / 2.0f;
                        for (int i = 0; i < 25; ++i)
                        {
                            Particle p;
                            p.position = Vector2{cx, cy};
                            float angle = GetRandomValue(0, 360) * DEG2RAD;
                            float speed = GetRandomValue(120, 280);
                            p.velocity = Vector2{cosf(angle) * speed, sinf(angle) * speed};
                            int woodType = GetRandomValue(0, 2);
                            if (woodType == 0) p.color = Color{139, 90, 43, 255};
                            else if (woodType == 1) p.color = Color{205, 133, 63, 255};
                            else p.color = Color{222, 184, 135, 255};
                            p.alpha = 1.0f;
                            p.size = GetRandomValue(3, 7);
                            p.rotation = GetRandomValue(0, 360);
                            p.rotationSpeed = GetRandomValue(-400, 400);
                            p.life = 1.0f;
                            particles.push_back(p);
                        }

                        if (gameOver)
                            return true;
                    }
                }
            }
        }
    }
    return capturedAny;
}

bool CheckGameOver(const Board& board, const int boardSize, bool& gameOver, Side& winner, std::string& message)
{
    bool kingFound = false;
    bool attackersFound = false;
    bool defendersFound = false;

    for (int r = 0; r < boardSize; ++r)
    {
        for (int c = 0; c < boardSize; ++c)
        {
            Piece piece = board[static_cast<std::size_t>(r)][static_cast<std::size_t>(c)];
            if (piece == Piece::King)
            {
                kingFound = true;
                if (IsCorner(r, c, boardSize))
                {
                    gameOver = true;
                    winner = Side::Defender;
                    message = "King escaped! Defenders win!";
                    return true;
                }
            }
            else if (piece == Piece::Attacker)
            {
                attackersFound = true;
            }
            else if (piece == Piece::Defender)
            {
                defendersFound = true;
            }
        }
    }

    if (!kingFound)
    {
        gameOver = true;
        winner = Side::Attacker;
        message = "King captured! Attackers win!";
        return true;
    }

    if (!attackersFound)
    {
        gameOver = true;
        winner = Side::Defender;
        message = "All attackers captured! Defenders win!";
        return true;
    }

    if (!defendersFound)
    {
        int mid = boardSize / 2;
        if (board[static_cast<std::size_t>(mid)][static_cast<std::size_t>(mid)] == Piece::King)
        {
            if ((mid > 0 && board[static_cast<std::size_t>(mid - 1)][static_cast<std::size_t>(mid)] == Piece::Attacker) &&
                (mid < boardSize - 1 && board[static_cast<std::size_t>(mid)][static_cast<std::size_t>(mid + 1)] == Piece::Attacker) &&
                (mid < boardSize - 1 && board[static_cast<std::size_t>(mid + 1)][static_cast<std::size_t>(mid)] == Piece::Attacker) &&
                (mid > 0 && board[static_cast<std::size_t>(mid)][static_cast<std::size_t>(mid - 1)] == Piece::Attacker))
            {
                gameOver = true;
                winner = Side::Attacker;
                message = "King surrounded! Attackers win!";
                return true;
            }
        }
    }

    return false;
}

std::vector<Move> GetAllValidMoves(const Board& board, const int boardSize, const Side currentSide)
{
    std::vector<Move> moves;
    int dirs[4][2] = {{0, -1}, {1, 0}, {0, 1}, {-1, 0}};

    for (int r = 0; r < boardSize; ++r)
    {
        for (int c = 0; c < boardSize; ++c)
        {
            Piece piece = board[static_cast<std::size_t>(r)][static_cast<std::size_t>(c)];
            if (piece != Piece::Empty && PieceSide(piece) == currentSide)
            {
                for (int d = 0; d < 4; ++d)
                {
                    int steps = 1;
                    while (true)
                    {
                        int nr = r + dirs[d][0] * steps;
                        int nc = c + dirs[d][1] * steps;

                        Move move{r, c, nr, nc, 0};
                        if (!IsLegalMove(board, currentSide, move, boardSize))
                            break;

                        moves.push_back(move);
                        steps++;
                    }
                }
            }
        }
    }
    return moves;
}

int EvaluateBoard(const Board& board, const int boardSize, const Side turnSide, const AIPersonality personality)
{
    int score = 0;
    int attackerCount = 0;
    int defenderCount = 0;
    int kingRow = -1;
    int kingCol = -1;
    int attackersNearKing = 0;
    int defendersNearKing = 0;
    int defenderEscapePaths = 0;

    for (int r = 0; r < boardSize; ++r)
    {
        for (int c = 0; c < boardSize; ++c)
        {
            Piece p = board[static_cast<std::size_t>(r)][static_cast<std::size_t>(c)];
            if (p == Piece::Attacker)
            {
                attackerCount++;
            }
            else if (p == Piece::Defender || p == Piece::King)
            {
                defenderCount++;
                if (p == Piece::King)
                {
                    kingRow = r;
                    kingCol = c;
                }
            }
        }
    }

    if (kingRow != -1)
    {
        for (int r = 0; r < boardSize; ++r)
        {
            for (int c = 0; c < boardSize; ++c)
            {
                Piece p = board[static_cast<std::size_t>(r)][static_cast<std::size_t>(c)];
                if (p == Piece::Attacker)
                {
                    if (std::abs(r - kingRow) <= 2 && std::abs(c - kingCol) <= 2)
                        attackersNearKing++;
                }
                else if (p == Piece::Defender)
                {
                    if (std::abs(r - kingRow) <= 1 && std::abs(c - kingCol) <= 1)
                        defendersNearKing++;
                }
            }
        }
    }

    int materialDiff = (turnSide == Side::Attacker) ? (attackerCount - defenderCount) : (defenderCount - attackerCount);
    if (personality == AIPersonality::Berserker)
    {
        score += materialDiff * 150;
    }
    else if (personality == AIPersonality::Shieldmaiden)
    {
        score += materialDiff * 8;
    }
    else
    {
        score += materialDiff * 15;
    }

    if (kingRow != -1)
    {
        if (IsCorner(kingRow, kingCol, boardSize))
        {
            return (turnSide == Side::Attacker) ? -100000 : 100000;
        }

        int distToCorners[4] = {
            kingRow + kingCol,
            kingRow + (boardSize - 1 - kingCol),
            (boardSize - 1 - kingRow) + kingCol,
            (boardSize - 1 - kingRow) + (boardSize - 1 - kingCol)
        };
        int kingDistanceToCorner = *std::min_element(distToCorners, distToCorners + 4);
        int kingDistanceToCenter = std::abs(kingRow - boardSize / 2) + std::abs(kingCol - boardSize / 2);

        if (turnSide == Side::Defender)
        {
            score -= kingDistanceToCorner * 50;

            if (kingRow == 0) defenderEscapePaths++;
            if (kingRow == boardSize - 1) defenderEscapePaths++;
            if (kingCol == 0) defenderEscapePaths++;
            if (kingCol == boardSize - 1) defenderEscapePaths++;

            score -= defenderEscapePaths * 30;

            if (personality == AIPersonality::Shieldmaiden)
            {
                score += defendersNearKing * 120;

                int protectionCount = 0;
                int dr[4] = {-1, 1, 0, 0};
                int dc[4] = {0, 0, -1, 1};
                for (int i = 0; i < 4; ++i)
                {
                    int nr = kingRow + dr[i];
                    int nc = kingCol + dc[i];
                    if (InBounds(nr, nc, boardSize))
                    {
                        if (board[static_cast<std::size_t>(nr)][static_cast<std::size_t>(nc)] == Piece::Defender)
                            protectionCount++;
                    }
                }
                score += protectionCount * 250;
            }
        }
        else
        {
            score += kingDistanceToCenter * 20;
            score += attackersNearKing * 15;
            score -= defendersNearKing * 20;

            if (personality == AIPersonality::Berserker)
            {
                score += attackersNearKing * 40;
            }
        }
    }

    return score;
}

int MinimaxAlphaBeta(const Board& board, int boardSize, int depth, int alpha, int beta, bool maximizingPlayer, Side currentSide, AIPersonality personality)
{
    bool gameOver = false;
    Side winner = Side::Defender;
    std::string dummyMsg;
    CheckGameOver(board, boardSize, gameOver, winner, dummyMsg);
    if (gameOver)
    {
        if (winner == currentSide)
            return 100000 + depth;
        else
            return -100000 - depth;
    }

    if (depth == 0)
    {
        return EvaluateBoard(board, boardSize, currentSide, personality);
    }

    Side turnSide = maximizingPlayer ? currentSide : ((currentSide == Side::Defender) ? Side::Attacker : Side::Defender);
    std::vector<Move> moves = GetAllValidMoves(board, boardSize, turnSide);
    if (moves.empty())
    {
        if (maximizingPlayer)
            return -100000;
        else
            return 100000;
    }

    if (maximizingPlayer)
    {
        int maxEval = -1000000;
        for (const auto& mv : moves)
        {
            Board nextBoard = board;
            nextBoard[static_cast<std::size_t>(mv.toRow)][static_cast<std::size_t>(mv.toCol)] =
                nextBoard[static_cast<std::size_t>(mv.fromRow)][static_cast<std::size_t>(mv.fromCol)];
            nextBoard[static_cast<std::size_t>(mv.fromRow)][static_cast<std::size_t>(mv.fromCol)] = Piece::Empty;

            bool testGameOver = false;
            Side testWinner = Side::Defender;
            std::string testMsg;
            std::vector<Particle> dummyParticles;
            float dummyShakeIntensity = 0.0f;
            float dummyShakeDuration = 0.0f;
            CheckCaptures(nextBoard, boardSize, mv.toRow, mv.toCol, turnSide, testGameOver, testWinner, testMsg,
                          dummyParticles, dummyShakeIntensity, dummyShakeDuration, 1);

            int eval = MinimaxAlphaBeta(nextBoard, boardSize, depth - 1, alpha, beta, false, currentSide, personality);
            maxEval = std::max(maxEval, eval);
            alpha = std::max(alpha, eval);
            if (beta <= alpha)
                break;
        }
        return maxEval;
    }
    else
    {
        int minEval = 1000000;
        for (const auto& mv : moves)
        {
            Board nextBoard = board;
            nextBoard[static_cast<std::size_t>(mv.toRow)][static_cast<std::size_t>(mv.toCol)] =
                nextBoard[static_cast<std::size_t>(mv.fromRow)][static_cast<std::size_t>(mv.fromCol)];
            nextBoard[static_cast<std::size_t>(mv.fromRow)][static_cast<std::size_t>(mv.fromCol)] = Piece::Empty;

            bool testGameOver = false;
            Side testWinner = Side::Defender;
            std::string testMsg;
            std::vector<Particle> dummyParticles;
            float dummyShakeIntensity = 0.0f;
            float dummyShakeDuration = 0.0f;
            CheckCaptures(nextBoard, boardSize, mv.toRow, mv.toCol, turnSide, testGameOver, testWinner, testMsg,
                          dummyParticles, dummyShakeIntensity, dummyShakeDuration, 1);

            int eval = MinimaxAlphaBeta(nextBoard, boardSize, depth - 1, alpha, beta, true, currentSide, personality);
            minEval = std::min(minEval, eval);
            beta = std::min(beta, eval);
            if (beta <= alpha)
                break;
        }
        return minEval;
    }
}

Move FindBestMove(const Board& board, const int boardSize, const Side currentSide, const AIPersonality personality)
{
    int kingRow = -1;
    int kingCol = -1;
    for (int r = 0; r < boardSize; ++r)
    {
        for (int c = 0; c < boardSize; ++c)
        {
            if (board[static_cast<std::size_t>(r)][static_cast<std::size_t>(c)] == Piece::King)
            {
                kingRow = r;
                kingCol = c;
                break;
            }
        }
    }

    std::vector<Move> moveList = GetAllValidMoves(board, boardSize, currentSide);
    if (moveList.empty())
    {
        return Move{-1, -1, -1, -1, -1000000};
    }

    if (personality == AIPersonality::Seer)
    {
        for (auto& mv : moveList)
        {
            Board testBoard = board;
            testBoard[static_cast<std::size_t>(mv.toRow)][static_cast<std::size_t>(mv.toCol)] =
                testBoard[static_cast<std::size_t>(mv.fromRow)][static_cast<std::size_t>(mv.fromCol)];
            testBoard[static_cast<std::size_t>(mv.fromRow)][static_cast<std::size_t>(mv.fromCol)] = Piece::Empty;

            bool testGameOver = false;
            Side testWinner = Side::Defender;
            std::string testMsg;
            std::vector<Particle> dummyParticles;
            float dummyShakeIntensity = 0.0f;
            float dummyShakeDuration = 0.0f;
            CheckCaptures(testBoard, boardSize, mv.toRow, mv.toCol, currentSide, testGameOver, testWinner, testMsg,
                          dummyParticles, dummyShakeIntensity, dummyShakeDuration, 1);

            int score = MinimaxAlphaBeta(testBoard, boardSize, 2, -1000000, 1000000, false, currentSide, personality);
            mv.score = score;
        }
    }
    else
    {
        for (auto& mv : moveList)
        {
            Board testBoard = board;
            testBoard[static_cast<std::size_t>(mv.toRow)][static_cast<std::size_t>(mv.toCol)] =
                testBoard[static_cast<std::size_t>(mv.fromRow)][static_cast<std::size_t>(mv.fromCol)];
            testBoard[static_cast<std::size_t>(mv.fromRow)][static_cast<std::size_t>(mv.fromCol)] = Piece::Empty;

            bool testGameOver = false;
            Side testWinner = Side::Defender;
            std::string testMsg;
            std::vector<Particle> dummyParticles;
            float dummyShakeIntensity = 0.0f;
            float dummyShakeDuration = 0.0f;
            bool captured = CheckCaptures(testBoard, boardSize, mv.toRow, mv.toCol, currentSide, testGameOver, testWinner, testMsg,
                                          dummyParticles, dummyShakeIntensity, dummyShakeDuration, 1);

            int currentScore = EvaluateBoard(testBoard, boardSize, currentSide, personality);

            if (personality == AIPersonality::Berserker && captured)
            {
                currentScore += 600;
            }

            if (currentSide == Side::Defender)
            {
                if (board[static_cast<std::size_t>(mv.fromRow)][static_cast<std::size_t>(mv.fromCol)] == Piece::King)
                {
                    int oldCornerDists[4] = {
                        mv.fromRow + mv.fromCol,
                        mv.fromRow + (boardSize - 1 - mv.fromCol),
                        (boardSize - 1 - mv.fromRow) + mv.fromCol,
                        (boardSize - 1 - mv.fromRow) + (boardSize - 1 - mv.fromCol)
                    };
                    int oldDist = *std::min_element(oldCornerDists, oldCornerDists + 4);

                    int newCornerDists[4] = {
                        mv.toRow + mv.toCol,
                        mv.toRow + (boardSize - 1 - mv.toCol),
                        (boardSize - 1 - mv.toRow) + mv.toCol,
                        (boardSize - 1 - mv.toRow) + (boardSize - 1 - mv.toCol)
                    };
                    int newDist = *std::min_element(newCornerDists, newCornerDists + 4);

                    if (newDist < oldDist)
                        currentScore += 100;

                    if (mv.toRow == 0 || mv.toRow == boardSize - 1 || mv.toCol == 0 || mv.toCol == boardSize - 1)
                        currentScore += 50;
                }
                else
                {
                    if (kingRow != -1 && (mv.toRow == kingRow || mv.toCol == kingCol))
                        currentScore += 30;

                    if (personality == AIPersonality::Shieldmaiden && kingRow != -1)
                    {
                        int distToKing = std::abs(mv.toRow - kingRow) + std::abs(mv.toCol - kingCol);
                        if (distToKing == 1)
                        {
                            currentScore += 150;
                        }
                    }
                }
            }
            else
            {
                if (kingRow != -1)
                {
                    int oldDist = std::abs(mv.fromRow - kingRow) + std::abs(mv.fromCol - kingCol);
                    int newDist = std::abs(mv.toRow - kingRow) + std::abs(mv.toCol - kingCol);

                    if (newDist < oldDist)
                        currentScore += 40;

                    if (newDist <= 1)
                        currentScore += 60;
                }

                for (int r = 0; r < boardSize; ++r)
                {
                    for (int c = 0; c < boardSize; ++c)
                    {
                        if (board[static_cast<std::size_t>(r)][static_cast<std::size_t>(c)] == Piece::Defender)
                        {
                            if ((std::abs(mv.toRow - r) == 1 && mv.toCol == c) ||
                                (std::abs(mv.toCol - c) == 1 && mv.toRow == r))
                            {
                                currentScore += 20;
                            }
                        }
                    }
                }
            }

            CheckGameOver(testBoard, boardSize, testGameOver, testWinner, testMsg);
            if (testGameOver)
            {
                if (testWinner == currentSide)
                    currentScore = 100000;
                else
                    currentScore = -100000;
            }

            mv.score = currentScore;
        }
    }

    Move bestMove = moveList[0];
    for (const auto& mv : moveList)
    {
        if (mv.score > bestMove.score)
        {
            bestMove = mv;
        }
    }
    return bestMove;
}

std::optional<std::pair<int, int>> CellFromMouse(const Vector2 mouse, const int boardSize,
                                                 const int cellSize)
{
    const int gridPixels = boardSize * cellSize;
    if (mouse.x < MARGIN || mouse.y < MARGIN || mouse.x >= MARGIN + gridPixels ||
        mouse.y >= MARGIN + gridPixels)
        return std::nullopt;

    const int col = static_cast<int>((mouse.x - MARGIN) / cellSize);
    const int row = static_cast<int>((mouse.y - MARGIN) / cellSize);
    if (!InBounds(row, col, boardSize))
        return std::nullopt;
    return std::pair{row, col};
}

Color SquareColor(const int row, const int col, const int boardSize)
{
    if (IsThrone(row, col, boardSize))
        return {210, 180, 120, 255};
    if (IsCorner(row, col, boardSize))
        return {180, 200, 230, 255};
    return ((row + col) % 2 == 0) ? Color{222, 184, 135, 255} : Color{205, 170, 125, 255};
}

char FileLetter(const int col) { return static_cast<char>('A' + col); }

void DrawCenteredLabel(const char* text, const int centerX, const int centerY, const int fontSize,
                       const Color color)
{
    const int width = MeasureText(text, fontSize);
    DrawText(text, centerX - width / 2, centerY - fontSize / 2, fontSize, color);
}

void DrawBoardMargins()
{
    DrawRectangle(0, 0, BOARD_AREA, BOARD_AREA, Color{210, 190, 155, 255});
    DrawRectangleLines(0, 0, BOARD_AREA, BOARD_AREA, Color{90, 70, 45, 255});
}

void DrawBoardCoordinates(const int boardSize, const int cellSize)
{
    constexpr int labelSize = 22;
    constexpr Color labelColor{30, 22, 12, 255};
    const int topLabelY = MARGIN / 2;
    const int bottomLabelY = MARGIN + boardSize * cellSize + MARGIN / 2;
    const int leftLabelX = MARGIN / 2;
    const int rightLabelX = MARGIN + boardSize * cellSize + MARGIN / 2;

    for (int col = 0; col < boardSize; ++col)
    {
        const int centerX = MARGIN + col * cellSize + cellSize / 2;
        char file[2] = {FileLetter(col), '\0'};
        DrawCenteredLabel(file, centerX, topLabelY, labelSize, labelColor);
        DrawCenteredLabel(file, centerX, bottomLabelY, labelSize, labelColor);
    }

    for (int row = 0; row < boardSize; ++row)
    {
        const int centerY = MARGIN + row * cellSize + cellSize / 2;
        const std::string rank = std::to_string(row + 1);
        DrawCenteredLabel(rank.c_str(), leftLabelX, centerY, labelSize, labelColor);
        DrawCenteredLabel(rank.c_str(), rightLabelX, centerY, labelSize, labelColor);
    }
}

void DrawBoard(const Board& board, const int boardSize, const int cellSize,
               const std::optional<std::pair<int, int>>& selected,
               Texture2D attackerTex, Texture2D defenderTex, Texture2D kingTex,
               const PieceAnimation& activeAnim, Side currentSide)
{
    DrawBoardMargins();

    for (int row = 0; row < boardSize; ++row)
    {
        for (int col = 0; col < boardSize; ++col)
        {
            const int x = MARGIN + col * cellSize;
            const int y = MARGIN + row * cellSize;
            DrawRectangle(x, y, cellSize, cellSize, SquareColor(row, col, boardSize));
            DrawRectangleLines(x, y, cellSize, cellSize, Color{80, 60, 40, 255});

            if (selected)
            {
                if (IsLegalMove(board, currentSide, Move{selected->first, selected->second, row, col}, boardSize))
                {
                    float pulse = (sinf(GetTime() * 6.0f) + 1.0f) / 2.0f;
                    Color glowColor = Color{100, 200, 120, static_cast<unsigned char>(30 + pulse * 40)};
                    DrawRectangle(x, y, cellSize, cellSize, glowColor);
                    DrawRectangleLinesEx(Rectangle{(float)x, (float)y, (float)cellSize, (float)cellSize}, 2.0f, Color{100, 200, 120, static_cast<unsigned char>(100 + pulse * 100)});
                }
            }

            if (selected && selected->first == row && selected->second == col)
            {
                DrawRectangleLinesEx(
                    Rectangle{static_cast<float>(x + 3), static_cast<float>(y + 3),
                              static_cast<float>(cellSize - 6), static_cast<float>(cellSize - 6)},
                    3.0f, GOLD);
            }

            const float cx = static_cast<float>(x + cellSize / 2);
            const float cy = static_cast<float>(y + cellSize / 2);
            const float radius = static_cast<float>(cellSize) * 0.34f;
            const Piece piece =
                board[static_cast<std::size_t>(row)][static_cast<std::size_t>(col)];

            bool skipPieceDrawing = (activeAnim.active && row == activeAnim.toRow && col == activeAnim.toCol);

            if (!skipPieceDrawing)
            {
                switch (piece)
                {
                case Piece::Defender:
                    if (defenderTex.id != 0)
                    {
                        const float size = static_cast<float>(cellSize) * 0.8f;
                        const float px = static_cast<float>(x) + (static_cast<float>(cellSize) - size) / 2.0f;
                        const float py = static_cast<float>(y) + (static_cast<float>(cellSize) - size) / 2.0f;
                        DrawTexturePro(defenderTex,
                                       Rectangle{0, 0, static_cast<float>(defenderTex.width), static_cast<float>(defenderTex.height)},
                                       Rectangle{px, py, size, size},
                                       Vector2{0, 0}, 0.0f, WHITE);
                    }
                    else
                    {
                        DrawCircle(cx, cy, radius, Color{240, 240, 245, 255});
                        DrawCircleLines(cx, cy, radius, Color{60, 60, 80, 255});
                    }
                    break;
                case Piece::King:
                    if (kingTex.id != 0)
                    {
                        const float size = static_cast<float>(cellSize) * 0.8f;
                        const float px = static_cast<float>(x) + (static_cast<float>(cellSize) - size) / 2.0f;
                        const float py = static_cast<float>(y) + (static_cast<float>(cellSize) - size) / 2.0f;
                        DrawTexturePro(kingTex,
                                       Rectangle{0, 0, static_cast<float>(kingTex.width), static_cast<float>(kingTex.height)},
                                       Rectangle{px, py, size, size},
                                       Vector2{0, 0}, 0.0f, WHITE);
                    }
                    else
                    {
                        DrawCircle(cx, cy, radius, Color{255, 215, 0, 255});
                        DrawCircleLines(cx, cy, radius, Color{120, 90, 0, 255});
                        DrawCircle(cx, cy, radius * 0.45f, Color{180, 140, 0, 255});
                    }
                    break;
                case Piece::Attacker:
                    if (attackerTex.id != 0)
                    {
                        const float size = static_cast<float>(cellSize) * 0.8f;
                        const float px = static_cast<float>(x) + (static_cast<float>(cellSize) - size) / 2.0f;
                        const float py = static_cast<float>(y) + (static_cast<float>(cellSize) - size) / 2.0f;
                        DrawTexturePro(attackerTex,
                                       Rectangle{0, 0, static_cast<float>(attackerTex.width), static_cast<float>(attackerTex.height)},
                                       Rectangle{px, py, size, size},
                                       Vector2{0, 0}, 0.0f, WHITE);
                    }
                    else
                    {
                        DrawCircle(cx, cy, radius, Color{50, 50, 55, 255});
                        DrawCircleLines(cx, cy, radius, Color{180, 180, 190, 255});
                    }
                    break;
                default:
                    break;
                }
            }
        }
    }

    DrawBoardCoordinates(boardSize, cellSize);

    if (selected)
    {
        if (auto hoveredCell = CellFromMouse(GetMousePosition(), boardSize, cellSize))
        {
            if (IsLegalMove(board, currentSide, Move{selected->first, selected->second, hoveredCell->first, hoveredCell->second}, boardSize))
            {
                float fromX = MARGIN + selected->second * cellSize + cellSize / 2.0f;
                float fromY = MARGIN + selected->first * cellSize + cellSize / 2.0f;
                float toX = MARGIN + hoveredCell->second * cellSize + cellSize / 2.0f;
                float toY = MARGIN + hoveredCell->first * cellSize + cellSize / 2.0f;

                DrawLineEx(Vector2{fromX, fromY}, Vector2{toX, toY}, 4.0f, Color{255, 215, 0, 130});

                float timeVal = GetTime();
                float dist = sqrtf((toX - fromX)*(toX - fromX) + (toY - fromY)*(toY - fromY));
                int dots = static_cast<int>(dist / 16.0f);
                for (int i = 0; i < dots; ++i)
                {
                    float offset = fmodf(static_cast<float>(i) / dots + timeVal * 0.6f, 1.0f);
                    float dx = fromX + (toX - fromX) * offset;
                    float dy = fromY + (toY - fromY) * offset;
                    DrawCircle(dx, dy, 3.5f, GOLD);
                }
            }
        }
    }

    if (activeAnim.active)
    {
        float fromX = MARGIN + activeAnim.fromCol * cellSize;
        float fromY = MARGIN + activeAnim.fromRow * cellSize;
        float toX = MARGIN + activeAnim.toCol * cellSize;
        float toY = MARGIN + activeAnim.toRow * cellSize;
        float currentX = fromX + (toX - fromX) * activeAnim.progress;
        float currentY = fromY + (toY - fromY) * activeAnim.progress;

        float size = static_cast<float>(cellSize) * 0.8f;
        float px = currentX + (static_cast<float>(cellSize) - size) / 2.0f;
        float py = currentY + (static_cast<float>(cellSize) - size) / 2.0f;

        Texture2D tex = {0};
        if (activeAnim.piece == Piece::Attacker) tex = attackerTex;
        else if (activeAnim.piece == Piece::Defender) tex = defenderTex;
        else if (activeAnim.piece == Piece::King) tex = kingTex;

        if (tex.id != 0)
        {
            DrawTexturePro(tex,
                           Rectangle{0, 0, static_cast<float>(tex.width), static_cast<float>(tex.height)},
                           Rectangle{px, py, size, size},
                           Vector2{0, 0}, 0.0f, WHITE);
        }
        else
        {
            float cx = currentX + cellSize / 2.0f;
            float cy = currentY + cellSize / 2.0f;
            float radius = static_cast<float>(cellSize) * 0.34f;
            if (activeAnim.piece == Piece::Defender)
            {
                DrawCircle(cx, cy, radius, Color{240, 240, 245, 255});
                DrawCircleLines(cx, cy, radius, Color{60, 60, 80, 255});
            }
            else if (activeAnim.piece == Piece::King)
            {
                DrawCircle(cx, cy, radius, Color{255, 215, 0, 255});
                DrawCircleLines(cx, cy, radius, Color{120, 90, 0, 255});
                DrawCircle(cx, cy, radius * 0.45f, Color{180, 140, 0, 255});
            }
            else if (activeAnim.piece == Piece::Attacker)
            {
                DrawCircle(cx, cy, radius, Color{50, 50, 55, 255});
                DrawCircleLines(cx, cy, radius, Color{180, 180, 190, 255});
            }
        }
    }
}

static VideoRecorder* g_activeRecorder = nullptr;
static void RecordAudioCallback(void* buffer, unsigned int frames)
{
    if (g_activeRecorder)
    {
        g_activeRecorder->PushAudioSamples(static_cast<const float*>(buffer), frames * 2);
    }
}
} // namespace

static void ApplyGameTypeChange(GameType newType, GameDatabase& database, SystemLog& log,
                                Board& board, Side& currentSide, int& boardSize, int& cellSize,
                                std::optional<std::pair<int, int>>& selected,
                                const std::string& attackerName, const std::string& defenderName)
{
    const GameVariantInfo& newVariant = GetGameVariant(newType);
    boardSize = newVariant.boardSize;
    cellSize = CellPixelSize(boardSize);
    StartNewGame(board, currentSide, newType);
    selected.reset();
    database.SetSetting("game_type", GameTypeToSettingValue(newType));
    database.SetSetting("resume_autosave", "1");
    SaveGameState(database, log, board, boardSize, currentSide, newType, attackerName, defenderName);
    log.Info("game", "Game type changed", newVariant.name);
}

enum class PlayState
{
    Playing,
    Replaying
};

static std::string SquareToNotation(int row, int col)
{
    char file = static_cast<char>('A' + col);
    std::string rank = std::to_string(row + 1);
    return std::string(1, file) + rank;
}

static std::string MoveToNotation(const Move& m)
{
    return SquareToNotation(m.fromRow, m.fromCol) + "-" + SquareToNotation(m.toRow, m.toCol);
}

static bool ParseNotationSquare(const std::string& s, int& row, int& col)
{
    if (s.empty()) return false;
    char file = std::toupper(s[0]);
    if (file < 'A' || file > 'Z') return false;
    col = file - 'A';
    try
    {
        row = std::stoi(s.substr(1)) - 1;
    }
    catch (...)
    {
        return false;
    }
    return true;
}

static bool ParseNotationMove(const std::string& moveStr, Move& m)
{
    size_t hyphen = moveStr.find('-');
    if (hyphen == std::string::npos) return false;
    std::string fromStr = moveStr.substr(0, hyphen);
    std::string toStr = moveStr.substr(hyphen + 1);
    
    auto trim = [](std::string& str) {
        str.erase(0, str.find_first_not_of(" \t\r\n"));
        if (str.find_last_not_of(" \t\r\n") != std::string::npos)
            str.erase(str.find_last_not_of(" \t\r\n") + 1);
    };
    trim(fromStr);
    trim(toStr);

    return ParseNotationSquare(fromStr, m.fromRow, m.fromCol) && ParseNotationSquare(toStr, m.toRow, m.toCol);
}

static std::string GetDefaultSaveFilename()
{
    std::time_t t = std::time(nullptr);
    std::tm* tm = std::localtime(&t);
    char buf[64];
    std::strftime(buf, sizeof(buf), "viking_chess_%Y%m%d_%H%M%S.hnef", tm);
    return buf;
}

static std::string GenerateGameNotation(const std::vector<Move>& history, GameType variant, const std::string& attacker, const std::string& defender, const std::string& result)
{
    std::time_t t = std::time(nullptr);
    std::tm* tm = std::localtime(&t);
    char dateBuf[32];
    std::strftime(dateBuf, sizeof(dateBuf), "%Y.%m.%d", tm);
    char timeBuf[32];
    std::strftime(timeBuf, sizeof(timeBuf), "%H:%M:%S", tm);

    std::stringstream ss;
    ss << "[Variant \"" << GetGameVariant(variant).name << "\"]\n";
    ss << "[Date \"" << dateBuf << "\"]\n";
    ss << "[Time \"" << timeBuf << "\"]\n";
    ss << "[Attacker \"" << attacker << "\"]\n";
    ss << "[Defender \"" << defender << "\"]\n";
    ss << "[Result \"" << result << "\"]\n\n";

    for (size_t i = 0; i < history.size(); ++i)
    {
        if (i % 2 == 0)
        {
            ss << (i / 2 + 1) << ". " << MoveToNotation(history[i]);
        }
        else
        {
            ss << " " << MoveToNotation(history[i]) << "\n";
        }
    }
    if (history.size() % 2 != 0)
    {
        ss << "\n";
    }
    return ss.str();
}

static bool ParseGameNotation(const std::string& text, GameType& variant, std::string& attacker, std::string& defender, std::vector<Move>& moves)
{
    std::stringstream ss(text);
    std::string line;
    moves.clear();
    attacker = "Player 1";
    defender = "Player 2";
    variant = GameType::FetlarHnefatafl;

    while (std::getline(ss, line))
    {
        line.erase(0, line.find_first_not_of(" \t\r\n"));
        if (line.empty()) continue;

        if (line[0] == '[')
        {
            size_t space = line.find(' ');
            if (space != std::string::npos)
            {
                std::string key = line.substr(1, space - 1);
                size_t quoteStart = line.find('"', space);
                size_t quoteEnd = line.find('"', quoteStart + 1);
                if (quoteStart != std::string::npos && quoteEnd != std::string::npos)
                {
                    std::string value = line.substr(quoteStart + 1, quoteEnd - quoteStart - 1);
                    if (key == "Variant")
                    {
                        for (int i = 0; i < GAME_TYPE_COUNT; ++i)
                        {
                            GameType gt = IndexToGameType(i);
                            if (GetGameVariant(gt).name == value)
                            {
                                variant = gt;
                                break;
                            }
                        }
                    }
                    else if (key == "Attacker")
                    {
                        attacker = value;
                    }
                    else if (key == "Defender")
                    {
                        defender = value;
                    }
                }
            }
        }
        else
        {
            std::stringstream lineStream(line);
            std::string token;
            while (lineStream >> token)
            {
                if (token.back() == '.') continue;
                Move m;
                if (ParseNotationMove(token, m))
                {
                    moves.push_back(m);
                }
            }
        }
    }
    return !moves.empty();
}

#include <sstream>
#include <fstream>

int main()
{
    paths::EnsureDataDirectories();

    GameDatabase database;
    if (!database.Open(paths::kDatabase, GetDatabaseKey()))
    {
        win_dialog::ShowError("Viking Chess",
                              "Could not open encrypted database:\n" + database.LastError());
        return 1;
    }

    SystemLog log(database);
    log.InstallRaylibCallback();
    log.Info("startup", "Application started");
    log.Info("database", "Encrypted database opened", paths::kDatabase);

    GameType gameType = GameType::FetlarHnefatafl;
    if (const auto savedType = database.GetSetting("game_type"))
        gameType = GameTypeFromSettingValue(*savedType);

    GameMode gameMode = GameMode::HumanVsHuman;
    if (const auto savedMode = database.GetSetting("game_mode"))
        gameMode = static_cast<GameMode>(std::stoi(*savedMode));

    AIPersonality aiPersonality = AIPersonality::Berserker;
    if (const auto savedPersonality = database.GetSetting("ai_personality"))
        aiPersonality = static_cast<AIPersonality>(std::stoi(*savedPersonality));

    const GameVariantInfo& variant = GetGameVariant(gameType);
    int boardSize = variant.boardSize;
    int cellSize = CellPixelSize(boardSize);

    Board board = MakeStartingBoard(gameType);
    Side currentSide = Side::Defender;

    std::string attackerName = "Player 1";
    if (const auto savedAtt = database.GetSetting("attacker_name"))
        attackerName = *savedAtt;

    std::string defenderName = "Player 2";
    if (const auto savedDef = database.GetSetting("defender_name"))
        defenderName = *savedDef;

    if (const auto resume = database.GetSetting("resume_autosave"); resume && *resume == "1")
    {
        const auto savedSize = database.GetSetting("autosave_board_size");
        if (savedSize && std::stoi(*savedSize) == boardSize &&
            LoadGameState(database, boardSize, board, currentSide, attackerName, defenderName))
        {
            log.Info("game", "Autosave restored", GetGameVariant(gameType).name);
        }
        else
        {
            log.Warning("game", "Autosave resume skipped for current game type");
        }
    }
    std::optional<std::pair<int, int>> selected;

    PlayState playState = PlayState::Playing;
    std::vector<Move> moveHistory;
    std::vector<Move> redoMoveHistory;
    std::vector<Move> replayMoves;
    int replayCurrentIndex = -1;

    SetConfigFlags(FLAG_WINDOW_HIDDEN);
    InitWindow(SCREEN_WIDTH, SCREEN_HEIGHT, "Viking Chess");
    SetTargetFPS(60);

    // Set Window Icon
    Image iconImg = LoadImage("data/assets/images/viking_chess_logo_nobg.png");
    if (iconImg.data != nullptr)
    {
        SetWindowIcon(iconImg);
        UnloadImage(iconImg);
    }

    // Warm-up and clear both double buffers to the dark theme while hidden
    BeginDrawing();
    ClearBackground(Color{45, 40, 35, 255});
    EndDrawing();
    BeginDrawing();
    ClearBackground(Color{45, 40, 35, 255});
    EndDrawing();

    // Make the window visible now that the background is fully prepared
    ClearWindowState(FLAG_WINDOW_HIDDEN);

    // Load splash logo texture
    Texture2D logoTex = LoadTexture("data/assets/images/viking_chess_logo_nobg.png");
    bool logoLoaded = (logoTex.id != 0);

    // Draw a themed loading screen for 2 seconds to act as a splash screen
    double startTime = GetTime();
    while (GetTime() - startTime < 2.0)
    {
        BeginDrawing();
        ClearBackground(Color{45, 40, 35, 255}); // Warm dark background matching board

        if (logoLoaded)
        {
            float logoSize = 256.0f;
            float logoX = (SCREEN_WIDTH - logoSize) / 2.0f;
            float logoY = (SCREEN_HEIGHT - logoSize) / 2.0f - 80.0f;
            DrawTexturePro(logoTex,
                           Rectangle{0.0f, 0.0f, (float)logoTex.width, (float)logoTex.height},
                           Rectangle{logoX, logoY, logoSize, logoSize},
                           Vector2{0.0f, 0.0f}, 0.0f, WHITE);
        }

        int titleWidth = MeasureText("VIKING CHESS", 32);
        int subWidth = MeasureText("Loading game interface...", 16);
        const char* creditText = "Programming by josephfuchaka@hotmail.com";
        int creditWidth = MeasureText(creditText, 14);

        DrawText("VIKING CHESS", SCREEN_WIDTH / 2 - titleWidth / 2, SCREEN_HEIGHT / 2 + 88, 32, Color{220, 200, 170, 255});
        DrawText("Loading game interface...", SCREEN_WIDTH / 2 - subWidth / 2, SCREEN_HEIGHT / 2 + 143, 16, Color{150, 140, 130, 255});
        DrawText(creditText, SCREEN_WIDTH / 2 - creditWidth / 2, SCREEN_HEIGHT / 2 + 183, 14, Color{150, 140, 130, 255});
        EndDrawing();

        if (WindowShouldClose())
        {
            if (logoLoaded) UnloadTexture(logoTex);
            CloseWindow();
            return 0;
        }
    }

    if (logoLoaded)
    {
        UnloadTexture(logoTex);
    }

    CeguiApp gui;
    if (!gui.Init(SCREEN_WIDTH, SCREEN_HEIGHT))
    {
        win_dialog::ShowError("Viking Chess", "Failed to initialize CEGUI.");
        CloseWindow();
        return 1;
    }

    Texture2D attackerTex = LoadTexture("data/assets/images/attacker.png");
    Texture2D defenderTex = LoadTexture("data/assets/images/defender.png");
    Texture2D kingTex = LoadTexture("data/assets/images/king.png");

    InitAudioDevice();

    Sound moveSound = LoadSound("data/assets/sounds/move.wav");
    if (moveSound.frameCount == 0) moveSound = LoadSound("data/assets/sounds/move.mp3");

    Sound captureSound = LoadSound("data/assets/sounds/capture.wav");
    if (captureSound.frameCount == 0) captureSound = LoadSound("data/assets/sounds/capture.mp3");

    Sound winSound = LoadSound("data/assets/sounds/win.wav");
    if (winSound.frameCount == 0) winSound = LoadSound("data/assets/sounds/win.mp3");

    std::string musicFile = "";
    if (std::filesystem::exists("data/assets/music"))
    {
        for (const auto& entry : std::filesystem::directory_iterator("data/assets/music"))
        {
            if (entry.is_regular_file() && entry.path().extension() == ".mp3")
            {
                musicFile = entry.path().string();
                break;
            }
        }
    }

    Music bgMusic;
    bool bgMusicLoaded = false;
    if (!musicFile.empty())
    {
        bgMusic = LoadMusicStream(musicFile.c_str());
        if (bgMusic.stream.buffer != nullptr)
        {
            PlayMusicStream(bgMusic);
            bgMusicLoaded = true;
            log.Info("audio", "Loaded background music", musicFile);
        }
    }

    double lastMoveTime = GetTime();
    PieceAnimation activeAnim;
    std::vector<Particle> particles;
    float screenShakeIntensity = 0.0f;
    float screenShakeDuration = 0.0f;
    Move pendingMove;
    Side pendingMoveSide = Side::Defender;

    std::vector<GameStateRecord> undoStack;
    std::vector<GameStateRecord> redoStack;

    auto UpdateUndoRedoButtons = [&](CeguiApp& guiInstance) {
        guiInstance.SetUndoEnabled(!undoStack.empty());
        guiInstance.SetRedoEnabled(!redoStack.empty());
    };

    auto PerformUndo = [&]() {
        bool hasAI = (gameMode == GameMode::HumanVsAI || gameMode == GameMode::AIVsHuman);
        int steps = (hasAI && undoStack.size() >= 2) ? 2 : 1;
        
        if (undoStack.empty()) return;
        
        for (int i = 0; i < steps; ++i)
        {
            if (undoStack.empty()) break;
            redoStack.push_back(GameStateRecord{board, currentSide});
            auto prev = undoStack.back();
            undoStack.pop_back();
            board = prev.board;
            currentSide = prev.currentSide;
            if (!moveHistory.empty())
            {
                redoMoveHistory.push_back(moveHistory.back());
                moveHistory.pop_back();
            }
        }
        
        selected.reset();
        activeAnim.active = false;
        particles.clear();
        screenShakeIntensity = 0.0f;
        screenShakeDuration = 0.0f;
        lastMoveTime = GetTime();
        
        SaveGameState(database, log, board, boardSize, currentSide, gameType, attackerName, defenderName);
        database.SetSetting("resume_autosave", "1");
        UpdateUndoRedoButtons(gui);
        log.Info("game", "Undo performed. Steps: " + std::to_string(steps));
    };

    auto PerformRedo = [&]() {
        bool hasAI = (gameMode == GameMode::HumanVsAI || gameMode == GameMode::AIVsHuman);
        int steps = (hasAI && redoStack.size() >= 2) ? 2 : 1;
        
        if (redoStack.empty()) return;
        
        for (int i = 0; i < steps; ++i)
        {
            if (redoStack.empty()) break;
            undoStack.push_back(GameStateRecord{board, currentSide});
            auto next = redoStack.back();
            redoStack.pop_back();
            board = next.board;
            currentSide = next.currentSide;
            if (!redoMoveHistory.empty())
            {
                moveHistory.push_back(redoMoveHistory.back());
                redoMoveHistory.pop_back();
            }
        }
        
        selected.reset();
        activeAnim.active = false;
        particles.clear();
        screenShakeIntensity = 0.0f;
        screenShakeDuration = 0.0f;
        lastMoveTime = GetTime();
        
        SaveGameState(database, log, board, boardSize, currentSide, gameType, attackerName, defenderName);
        database.SetSetting("resume_autosave", "1");
        UpdateUndoRedoButtons(gui);
        log.Info("game", "Redo performed. Steps: " + std::to_string(steps));
    };

    VideoRecorder recorder;

    gui.SetSelectedGameType(gameType);
    gui.SetAttackerName(attackerName);
    gui.SetDefenderName(defenderName);

    gui.SetGameTypeChangedHandler([&](const GameType newType) {
        gameType = newType;
        ApplyGameTypeChange(newType, database, log, board, currentSide, boardSize, cellSize,
                            selected, attackerName, defenderName);
        undoStack.clear();
        redoStack.clear();
        moveHistory.clear();
        redoMoveHistory.clear();
        UpdateUndoRedoButtons(gui);
    });

    gui.SetSelectedGameMode(gameMode);
    gui.SetGameModeChangedHandler([&](const GameMode newMode) {
        gameMode = newMode;
        database.SetSetting("game_mode", std::to_string(static_cast<int>(newMode)));
        log.Info("game", "Game mode changed", GameModeToString(newMode));
        undoStack.clear();
        redoStack.clear();
        UpdateUndoRedoButtons(gui);
    });

    gui.SetSelectedAIPersonality(aiPersonality);
    gui.SetAIPersonalityChangedHandler([&](const AIPersonality newPersonality) {
        aiPersonality = newPersonality;
        database.SetSetting("ai_personality", std::to_string(static_cast<int>(newPersonality)));
        log.Info("game", "AI personality changed", AIPersonalityToString(newPersonality));
    });

    gui.SetAttackerNameChangedHandler([&](const std::string& name) {
        attackerName = name;
        database.SetSetting("attacker_name", name);
        SaveGameState(database, log, board, boardSize, currentSide, gameType, attackerName, defenderName);
    });

    gui.SetDefenderNameChangedHandler([&](const std::string& name) {
        defenderName = name;
        database.SetSetting("defender_name", name);
        SaveGameState(database, log, board, boardSize, currentSide, gameType, attackerName, defenderName);
    });

    gui.SetStartRestartHandler([&]() {
        StartNewGame(board, currentSide, gameType);
        selected.reset();
        SaveGameState(database, log, board, boardSize, currentSide, gameType, attackerName, defenderName);
        database.SetSetting("resume_autosave", "1");
        log.Info("game", "Start/Restart button clicked. Game started/restarted.");
        activeAnim.active = false;
        particles.clear();
        screenShakeIntensity = 0.0f;
        screenShakeDuration = 0.0f;
        lastMoveTime = GetTime();
        undoStack.clear();
        redoStack.clear();
        moveHistory.clear();
        redoMoveHistory.clear();
        UpdateUndoRedoButtons(gui);
    });

    gui.SetUndoHandler(PerformUndo);
    gui.SetRedoHandler(PerformRedo);
    UpdateUndoRedoButtons(gui);

    gui.SetRecordHandler([&]() {
        if (recorder.IsRecording()) return;

        // Generate timestamped filename
        time_t t = time(nullptr);
        struct tm* tm = localtime(&t);
        char buf[128];
        strftime(buf, sizeof(buf), "recordings/viking_chess_%Y%m%d_%H%M%S.mp4", tm);
        
        std::filesystem::create_directories("recordings");

        if (recorder.Start(buf, SCREEN_WIDTH, SCREEN_HEIGHT, 30))
        {
            g_activeRecorder = &recorder;
            AttachAudioMixedProcessor(RecordAudioCallback);
            log.Info("video", "Started recording", buf);
            gui.UpdateRecordButtonsState(true, false, true);
        }
        else
        {
            log.Error("video", "Failed to start recording");
            win_dialog::ShowError("Viking Chess", "Failed to start video recording.\nMake sure FFmpeg libraries/DLLs are in the environment PATH.");
            gui.UpdateRecordButtonsState(false, false, false);
        }
    });

    gui.SetRecordPauseHandler([&]() {
        if (!recorder.IsRecording()) return;
        if (recorder.IsPaused())
        {
            recorder.Resume();
            log.Info("video", "Resumed recording");
        }
        else
        {
            recorder.Pause();
            log.Info("video", "Paused recording");
        }
        gui.UpdateRecordButtonsState(true, recorder.IsPaused(), true);
    });

    gui.SetRecordStopHandler([&]() {
        if (!recorder.IsRecording()) return;
        DetachAudioMixedProcessor(RecordAudioCallback);
        g_activeRecorder = nullptr;
        recorder.Stop();
        std::string absPath = std::filesystem::absolute(recorder.GetLastFilename()).string();
        log.Info("video", "Stopped recording", absPath);
        gui.UpdateRecordButtonsState(false, false, true);
        win_dialog::ShowInfo("Viking Chess", ("Video saved successfully to:\n" + absPath).c_str());
    });

    gui.SetRecordPlayHandler([&]() {
        if (recorder.IsRecording()) return;
        recorder.Play();
        log.Info("video", "Playing recording", recorder.GetLastFilename());
    });

    gui.UpdateRecordButtonsState(false, false, false);

    gui.SetViewSavedGamesHandler([&]() {
        gui.ShowHistoryWindow(database.GetGameHistory());
    });

    gui.SetImportHandler([&]() {
        std::string filepath = win_dialog::OpenFileDialog();
        if (filepath.empty()) return;

        std::ifstream file(filepath);
        if (!file.is_open())
        {
            win_dialog::ShowError("Import Game", "Could not open file:\n" + filepath);
            return;
        }

        std::string content((std::istreambuf_iterator<char>(file)), std::istreambuf_iterator<char>());
        file.close();

        GameType importedVariant;
        std::string importedAttacker, importedDefender;
        std::vector<Move> importedMoves;

        if (!ParseGameNotation(content, importedVariant, importedAttacker, importedDefender, importedMoves))
        {
            win_dialog::ShowError("Import Game", "Failed to parse game notation. Make sure the file format is correct.");
            return;
        }

        gameType = importedVariant;
        attackerName = importedAttacker;
        defenderName = importedDefender;
        boardSize = GetGameVariant(gameType).boardSize;
        cellSize = CellPixelSize(boardSize);
        StartNewGame(board, currentSide, gameType);

        undoStack.clear();
        redoStack.clear();
        moveHistory.clear();
        redoMoveHistory.clear();

        replayMoves = importedMoves;
        replayCurrentIndex = -1;
        playState = PlayState::Replaying;

        gui.SetSelectedGameType(gameType);
        gui.SetAttackerName(attackerName);
        gui.SetDefenderName(defenderName);
        gui.SetReplayModeActive(true);
        
        auto updateStatus = [&]() {
            std::string txt = "Moves: " + std::to_string(replayCurrentIndex + 1) + " / " + std::to_string(replayMoves.size());
            if (replayCurrentIndex >= 0 && replayCurrentIndex < (int)replayMoves.size())
            {
                txt += "\nLast: " + MoveToNotation(replayMoves[replayCurrentIndex]);
            }
            gui.SetReplayStatusText(txt);
            gui.SetReplayNavigationEnabled(replayCurrentIndex >= 0, replayCurrentIndex + 1 < (int)replayMoves.size());
        };
        updateStatus();
        
        log.Info("game", "Game notation imported successfully", filepath);
    });

    gui.SetExportHandler([&]() {
        if (moveHistory.empty())
        {
            win_dialog::ShowInfo("Export Game", "No moves have been played yet. Play some moves first!");
            return;
        }

        std::string defaultFilename = GetDefaultSaveFilename();
        std::string filepath = win_dialog::SaveFileDialog(defaultFilename);
        if (filepath.empty()) return;

        std::string result = "Ongoing";
        std::string notation = GenerateGameNotation(moveHistory, gameType, attackerName, defenderName, result);
        std::ofstream file(filepath);
        if (!file.is_open())
        {
            win_dialog::ShowError("Export Game", "Could not create file:\n" + filepath);
            return;
        }
        file << notation;
        file.close();

        win_dialog::ShowInfo("Export Game", "Game exported successfully to:\n" + filepath);
        log.Info("game", "Game notation exported successfully", filepath);
    });

    auto ReplayStepForward = [&]() {
        if (playState != PlayState::Replaying || replayCurrentIndex + 1 >= (int)replayMoves.size()) return;

        int nextIdx = replayCurrentIndex + 1;
        Move m = replayMoves[nextIdx];
        undoStack.push_back(GameStateRecord{board, currentSide});
        ApplyMove(board, m);

        bool gameOver = false;
        Side winner = Side::Defender;
        std::string gameOverMsg;
        float shakeIntensity = 0.0f;
        float shakeDuration = 0.0f;
        std::vector<Particle> dummyParticles;

        bool captured = CheckCaptures(board, boardSize, m.toRow, m.toCol, currentSide, gameOver, winner, gameOverMsg, dummyParticles, shakeIntensity, shakeDuration, cellSize);
        if (captured)
        {
            PlaySound(captureSound);
        }
        PlaySound(moveSound);

        currentSide = (currentSide == Side::Defender) ? Side::Attacker : Side::Defender;
        replayCurrentIndex++;

        std::string txt = "Moves: " + std::to_string(replayCurrentIndex + 1) + " / " + std::to_string(replayMoves.size());
        if (replayCurrentIndex >= 0 && replayCurrentIndex < (int)replayMoves.size())
        {
            txt += "\nLast: " + MoveToNotation(replayMoves[replayCurrentIndex]);
        }
        gui.SetReplayStatusText(txt);
        gui.SetReplayNavigationEnabled(replayCurrentIndex >= 0, replayCurrentIndex + 1 < (int)replayMoves.size());
    };

    auto ReplayStepBackward = [&]() {
        if (playState != PlayState::Replaying || replayCurrentIndex < 0) return;

        if (!undoStack.empty())
        {
            redoStack.push_back(GameStateRecord{board, currentSide});
            auto prev = undoStack.back();
            undoStack.pop_back();
            board = prev.board;
            currentSide = prev.currentSide;
        }

        replayCurrentIndex--;

        std::string txt = "Moves: " + std::to_string(replayCurrentIndex + 1) + " / " + std::to_string(replayMoves.size());
        if (replayCurrentIndex >= 0 && replayCurrentIndex < (int)replayMoves.size())
        {
            txt += "\nLast: " + MoveToNotation(replayMoves[replayCurrentIndex]);
        }
        gui.SetReplayStatusText(txt);
        gui.SetReplayNavigationEnabled(replayCurrentIndex >= 0, replayCurrentIndex + 1 < (int)replayMoves.size());
    };

    gui.SetReplayNextHandler(ReplayStepForward);
    gui.SetReplayPrevHandler(ReplayStepBackward);

    gui.SetReplayFirstHandler([&]() {
        if (playState != PlayState::Replaying) return;
        while (replayCurrentIndex >= 0)
        {
            if (!undoStack.empty())
            {
                redoStack.push_back(GameStateRecord{board, currentSide});
                auto prev = undoStack.back();
                undoStack.pop_back();
                board = prev.board;
                currentSide = prev.currentSide;
            }
            replayCurrentIndex--;
        }
        std::string txt = "Moves: " + std::to_string(replayCurrentIndex + 1) + " / " + std::to_string(replayMoves.size());
        gui.SetReplayStatusText(txt);
        gui.SetReplayNavigationEnabled(false, !replayMoves.empty());
    });

    gui.SetReplayLastHandler([&]() {
        if (playState != PlayState::Replaying) return;
        while (replayCurrentIndex + 1 < (int)replayMoves.size())
        {
            int nextIdx = replayCurrentIndex + 1;
            Move m = replayMoves[nextIdx];
            undoStack.push_back(GameStateRecord{board, currentSide});
            ApplyMove(board, m);

            bool gameOver = false;
            Side winner = Side::Defender;
            std::string gameOverMsg;
            float shakeIntensity = 0.0f;
            float shakeDuration = 0.0f;
            std::vector<Particle> dummyParticles;

            CheckCaptures(board, boardSize, m.toRow, m.toCol, currentSide, gameOver, winner, gameOverMsg, dummyParticles, shakeIntensity, shakeDuration, cellSize);
            currentSide = (currentSide == Side::Defender) ? Side::Attacker : Side::Defender;
            replayCurrentIndex++;
        }
        std::string txt = "Moves: " + std::to_string(replayCurrentIndex + 1) + " / " + std::to_string(replayMoves.size());
        if (replayCurrentIndex >= 0 && replayCurrentIndex < (int)replayMoves.size())
        {
            txt += "\nLast: " + MoveToNotation(replayMoves[replayCurrentIndex]);
        }
        gui.SetReplayStatusText(txt);
        gui.SetReplayNavigationEnabled(!replayMoves.empty(), false);
    });

    gui.SetReplayExitHandler([&]() {
        playState = PlayState::Playing;
        gui.SetReplayModeActive(false);
        StartNewGame(board, currentSide, gameType);
        undoStack.clear();
        redoStack.clear();
        moveHistory.clear();
        redoMoveHistory.clear();
        UpdateUndoRedoButtons(gui);
        log.Info("game", "Replay mode exited. New game started.");
    });

    while (!WindowShouldClose())
    {
        if (bgMusicLoaded)
        {
            UpdateMusicStream(bgMusic);
        }

        gui.BeginFrame(GetFrameTime());
        const bool guiConsumedInput = gui.InjectInput();

        // Update particles
        for (auto it = particles.begin(); it != particles.end(); )
        {
            it->position.x += it->velocity.x * GetFrameTime();
            it->position.y += it->velocity.y * GetFrameTime();
            it->velocity.y += 400.0f * GetFrameTime(); // Gravity
            it->rotation += it->rotationSpeed * GetFrameTime();
            it->life -= GetFrameTime() * 2.0f;
            if (it->life <= 0.0f)
            {
                it = particles.erase(it);
            }
            else
            {
                it->alpha = it->life;
                ++it;
            }
        }

        bool isComputerTurn = false;
        if (playState != PlayState::Replaying)
        {
            if (gameMode == GameMode::HumanVsAI && currentSide == Side::Attacker) isComputerTurn = true;
            else if (gameMode == GameMode::AIVsHuman && currentSide == Side::Defender) isComputerTurn = true;
            else if (gameMode == GameMode::AIVsAI) isComputerTurn = true;
        }

        if (activeAnim.active)
        {
            activeAnim.progress += GetFrameTime() * activeAnim.speed;
            if (activeAnim.progress >= 1.0f)
            {
                activeAnim.active = false;

                bool gameOver = false;
                Side winner = Side::Defender;
                std::string gameOverMsg;

                bool captured = CheckCaptures(board, boardSize, pendingMove.toRow, pendingMove.toCol, pendingMoveSide, gameOver, winner, gameOverMsg, particles, screenShakeIntensity, screenShakeDuration, cellSize);
                if (captured)
                {
                    PlaySound(captureSound);
                }

                CheckGameOver(board, boardSize, gameOver, winner, gameOverMsg);

                if (gameOver)
                {
                    std::string winnerName = (winner == Side::Attacker) ? attackerName : defenderName;
                    database.RecordCompletedGame(attackerName, defenderName, winnerName, GetGameVariant(gameType).name);
                    PlaySound(winSound);
                    win_dialog::ShowInfo("Game Over", gameOverMsg);
                    StartNewGame(board, currentSide, gameType);
                    selected.reset();
                    database.SetSetting("resume_autosave", "0");
                    log.Info("game", "Game over. Restarted.");
                }
                else
                {
                    currentSide = (currentSide == Side::Defender) ? Side::Attacker : Side::Defender;
                    SaveGameState(database, log, board, boardSize, currentSide, gameType, attackerName, defenderName);
                    database.SetSetting("resume_autosave", "1");
                }
                lastMoveTime = GetTime();
            }
        }
        else if (isComputerTurn)
        {
            if (GetTime() - lastMoveTime >= 1.5)
            {
                Move bestMove = FindBestMove(board, boardSize, currentSide, aiPersonality);
                if (bestMove.fromRow != -1)
                {
                    undoStack.push_back(GameStateRecord{board, currentSide});
                    redoStack.clear();
                    UpdateUndoRedoButtons(gui);
                    ApplyMove(board, bestMove);
                    moveHistory.push_back(bestMove);
                    redoMoveHistory.clear();
                    log.Info("game", "AI made a move", "from=" + std::to_string(bestMove.fromRow) + "," + std::to_string(bestMove.fromCol));

                    // Start animation
                    activeAnim.active = true;
                    activeAnim.piece = board[bestMove.toRow][bestMove.toCol];
                    activeAnim.fromRow = bestMove.fromRow;
                    activeAnim.fromCol = bestMove.fromCol;
                    activeAnim.toRow = bestMove.toRow;
                    activeAnim.toCol = bestMove.toCol;
                    activeAnim.progress = 0.0f;
                    activeAnim.speed = 3.0f;

                    PlaySound(moveSound);

                    pendingMove = bestMove;
                    pendingMoveSide = currentSide;
                }
                else
                {
                    bool gameOver = true;
                    Side winner = (currentSide == Side::Attacker) ? Side::Defender : Side::Attacker;
                    std::string gameOverMsg = (currentSide == Side::Attacker) ? "Attackers have no moves! Defenders win!" : "Defenders have no moves! Attackers win!";
                    std::string winnerName = (winner == Side::Attacker) ? attackerName : defenderName;
                    database.RecordCompletedGame(attackerName, defenderName, winnerName, GetGameVariant(gameType).name);
                    PlaySound(winSound);
                    win_dialog::ShowInfo("Game Over", gameOverMsg);
                    StartNewGame(board, currentSide, gameType);
                    selected.reset();
                    database.SetSetting("resume_autosave", "0");
                }
                lastMoveTime = GetTime();
            }
        }
        else if (playState != PlayState::Replaying && !guiConsumedInput && IsMouseButtonPressed(MOUSE_BUTTON_LEFT))
        {
            if (const auto cell = CellFromMouse(GetMousePosition(), boardSize, cellSize))
            {
                const auto [row, col] = *cell;
                const Piece clicked =
                    board[static_cast<std::size_t>(row)][static_cast<std::size_t>(col)];

                if (!selected)
                {
                    if (clicked != Piece::Empty && PieceSide(clicked) == currentSide)
                        selected = {row, col};
                }
                else
                {
                    const Move move{selected->first, selected->second, row, col};
                    if (move.fromRow == row && move.fromCol == col)
                    {
                        selected.reset();
                    }
                    else if (IsLegalMove(board, currentSide, move, boardSize))
                    {
                        undoStack.push_back(GameStateRecord{board, currentSide});
                        redoStack.clear();
                        UpdateUndoRedoButtons(gui);
                        ApplyMove(board, move);
                        moveHistory.push_back(move);
                        redoMoveHistory.clear();
                        selected.reset();

                        // Start animation
                        activeAnim.active = true;
                        activeAnim.piece = board[move.toRow][move.toCol];
                        activeAnim.fromRow = move.fromRow;
                        activeAnim.fromCol = move.fromCol;
                        activeAnim.toRow = move.toRow;
                        activeAnim.toCol = move.toCol;
                        activeAnim.progress = 0.0f;
                        activeAnim.speed = 3.0f;

                        PlaySound(moveSound);

                        pendingMove = move;
                        pendingMoveSide = currentSide;
                    }
                    else if (clicked != Piece::Empty && PieceSide(clicked) == currentSide)
                    {
                        selected = {row, col};
                    }
                    else
                    {
                        selected.reset();
                    }
                }
            }
        }

        if (!gui.IsKeyboardCaptured() && IsKeyPressed(KEY_N))
        {
            StartNewGame(board, currentSide, gameType);
            selected.reset();
            SaveGameState(database, log, board, boardSize, currentSide, gameType, attackerName, defenderName);
            database.SetSetting("resume_autosave", "1");
            log.Info("game", "New game started", GetGameVariant(gameType).name);
            activeAnim.active = false;
            particles.clear();
            screenShakeIntensity = 0.0f;
            screenShakeDuration = 0.0f;
            lastMoveTime = GetTime();
            moveHistory.clear();
            redoMoveHistory.clear();
        }

        if (!gui.IsKeyboardCaptured() && IsKeyPressed(KEY_R))
        {
            StartNewGame(board, currentSide, gameType);
            selected.reset();
            database.SetSetting("resume_autosave", "0");
            log.Info("game", "Board reset without resume on next launch");
            activeAnim.active = false;
            particles.clear();
            screenShakeIntensity = 0.0f;
            screenShakeDuration = 0.0f;
            lastMoveTime = GetTime();
            moveHistory.clear();
            redoMoveHistory.clear();
        }

        const char* turnText = (currentSide == Side::Defender)
                                   ? "Defenders (light) to move"
                                   : "Attackers (dark) to move";
        gui.SetTurnText(turnText);

        float shakeOffsetX = 0.0f;
        float shakeOffsetY = 0.0f;
        if (screenShakeDuration > 0.0f)
        {
            screenShakeDuration -= GetFrameTime();
            shakeOffsetX = GetRandomValue(-screenShakeIntensity, screenShakeIntensity);
            shakeOffsetY = GetRandomValue(-screenShakeIntensity, screenShakeIntensity);
        }

        Camera2D camera = { 0 };
        camera.zoom = 1.0f;
        camera.offset = Vector2{ shakeOffsetX, shakeOffsetY };

        BeginDrawing();
        ClearBackground(Color{45, 40, 35, 255});

        BeginMode2D(camera);
        DrawBoard(board, boardSize, cellSize, selected, attackerTex, defenderTex, kingTex, activeAnim, currentSide);

        for (const auto& p : particles)
        {
            DrawRectanglePro(Rectangle{p.position.x, p.position.y, p.size, p.size * 2.5f},
                             Vector2{p.size / 2.0f, p.size * 1.25f}, p.rotation,
                             Fade(p.color, p.alpha));
        }
        EndMode2D();

        DrawRectangle(0, BOARD_AREA, SCREEN_WIDTH, SCREEN_HEIGHT - BOARD_AREA,
                      Color{30, 28, 25, 255});
        DrawText("josephfuchaka@hotmail.com", MARGIN, BOARD_AREA + 12, 16,
                 Color{200, 200, 200, 255});

        gui.Render();

        if (recorder.IsRecording() && !recorder.IsPaused())
        {
            Image screen = LoadImageFromScreen();
            recorder.RecordFrame((const unsigned char*)screen.data);
            UnloadImage(screen);
        }

        if (recorder.IsRecording())
        {
            if (recorder.IsPaused())
            {
                DrawText("|| PAUSED", BOARD_AREA + 100, BOARD_AREA + 12, 16, Color{255, 200, 0, 255});
            }
            else
            {
                float alpha = (sinf(GetTime() * 8.0f) + 1.0f) / 2.0f;
                DrawCircle(BOARD_AREA + 110, BOARD_AREA + 20, 6, Color{255, 50, 50, static_cast<unsigned char>(100 + alpha * 155)});
                DrawText("REC", BOARD_AREA + 125, BOARD_AREA + 12, 16, Color{255, 50, 50, 255});
            }
        }

        EndDrawing();
    }

    if (recorder.IsRecording())
    {
        DetachAudioMixedProcessor(RecordAudioCallback);
        g_activeRecorder = nullptr;
        recorder.Stop();
    }

    database.SetSetting("game_mode", std::to_string(static_cast<int>(gameMode)));
    database.SetSetting("ai_personality", std::to_string(static_cast<int>(aiPersonality)));
    SaveGameState(database, log, board, boardSize, currentSide, gameType, attackerName, defenderName);
    database.SetSetting("resume_autosave", "1");
    log.Info("shutdown", "Application closing");

    UnloadTexture(attackerTex);
    UnloadTexture(defenderTex);
    UnloadTexture(kingTex);

    UnloadSound(moveSound);
    UnloadSound(captureSound);
    UnloadSound(winSound);
    if (bgMusicLoaded)
    {
        UnloadMusicStream(bgMusic);
    }
    CloseAudioDevice();

    gui.Shutdown();
    CloseWindow();
    return 0;
}
