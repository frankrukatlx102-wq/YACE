#pragma once

#include <algorithm>
#include <array>
#include <bit>
#include <cstdint>
#include <cstdlib>
#include <string>
#include <string_view>

namespace yace {

using Bitboard = std::uint64_t;

constexpr int MaxSearchPly = 160;
constexpr int MaxGamePly = 1024;
constexpr int MaxMoves = 256;
constexpr int MaxPvLength = MaxSearchPly + 8;
constexpr int Infinity = 32700;
constexpr int MateScore = 32000;
constexpr int MateBound = MateScore - MaxSearchPly;
constexpr int NoScore = 32701;
constexpr int DrawScore = 0;

enum Color : std::uint8_t {
    White = 0,
    Black = 1,
    ColorNone = 2
};

constexpr Color opposite(Color color) noexcept {
    return static_cast<Color>(color ^ 1);
}

enum PieceType : std::uint8_t {
    Pawn = 0,
    Knight = 1,
    Bishop = 2,
    Rook = 3,
    Queen = 4,
    King = 5,
    PieceTypeNone = 6
};

enum Piece : std::uint8_t {
    WhitePawn = 0,
    WhiteKnight = 1,
    WhiteBishop = 2,
    WhiteRook = 3,
    WhiteQueen = 4,
    WhiteKing = 5,
    BlackPawn = 6,
    BlackKnight = 7,
    BlackBishop = 8,
    BlackRook = 9,
    BlackQueen = 10,
    BlackKing = 11,
    Empty = 12,
    PieceNone = 12
};

constexpr Piece makePiece(Color color, PieceType type) noexcept {
    return static_cast<Piece>(static_cast<int>(color) * 6 + static_cast<int>(type));
}

constexpr PieceType typeOf(Piece piece) noexcept {
    return static_cast<PieceType>(static_cast<int>(piece) % 6);
}

constexpr Color colorOf(Piece piece) noexcept {
    return static_cast<Color>(static_cast<int>(piece) / 6);
}

constexpr bool isPiece(Piece piece) noexcept {
    return piece < Empty;
}

enum Square : std::uint8_t {
    a1 = 0, b1, c1, d1, e1, f1, g1, h1,
    a2, b2, c2, d2, e2, f2, g2, h2,
    a3, b3, c3, d3, e3, f3, g3, h3,
    a4, b4, c4, d4, e4, f4, g4, h4,
    a5, b5, c5, d5, e5, f5, g5, h5,
    a6, b6, c6, d6, e6, f6, g6, h6,
    a7, b7, c7, d7, e7, f7, g7, h7,
    a8, b8, c8, d8, e8, f8, g8, h8,
    SquareNone = 64
};

constexpr int fileOf(Square square) noexcept {
    return static_cast<int>(square) & 7;
}

constexpr int rankOf(Square square) noexcept {
    return static_cast<int>(square) >> 3;
}

constexpr Square makeSquare(int file, int rank) noexcept {
    return static_cast<Square>((rank << 3) | file);
}

constexpr Square relativeSquare(Color color, Square square) noexcept {
    return color == White ? square : static_cast<Square>(static_cast<int>(square) ^ 56);
}

constexpr int relativeRank(Color color, Square square) noexcept {
    return color == White ? rankOf(square) : 7 - rankOf(square);
}

constexpr Square flipSquare(Square square) noexcept {
    return static_cast<Square>(static_cast<int>(square) ^ 56);
}

constexpr Bitboard squareBit(Square square) noexcept {
    return Bitboard{1} << static_cast<int>(square);
}

constexpr bool isValidSquare(Square square) noexcept {
    return square < SquareNone;
}

constexpr int distanceBetween(Square first, Square second) noexcept {
    const int fileDistance = std::abs(fileOf(first) - fileOf(second));
    const int rankDistance = std::abs(rankOf(first) - rankOf(second));
    return std::max(fileDistance, rankDistance);
}

enum CastlingRight : std::uint8_t {
    WhiteKingSide = 1,
    WhiteQueenSide = 2,
    BlackKingSide = 4,
    BlackQueenSide = 8,
    CastlingNone = 0,
    CastlingAll = 15
};

constexpr CastlingRight kingSideRight(Color color) noexcept {
    return static_cast<CastlingRight>(1u << (static_cast<int>(color) * 2));
}

constexpr CastlingRight queenSideRight(Color color) noexcept {
    return static_cast<CastlingRight>(2u << (static_cast<int>(color) * 2));
}

enum MoveFlag : std::uint8_t {
    QuietMove = 0,
    DoublePawnPush = 1,
    KingCastle = 2,
    QueenCastle = 3,
    CaptureMove = 4,
    EnPassantCapture = 5,
    PromoteKnight = 6,
    PromoteBishop = 7,
    PromoteRook = 8,
    PromoteQueen = 9,
    CapturePromoteKnight = 10,
    CapturePromoteBishop = 11,
    CapturePromoteRook = 12,
    CapturePromoteQueen = 13
};

class Move {
public:
    constexpr Move() noexcept = default;
    explicit constexpr Move(std::uint16_t raw) noexcept : raw_(raw) {}

    static constexpr Move create(Square from, Square to, MoveFlag flag = QuietMove) noexcept {
        return Move(static_cast<std::uint16_t>(
            static_cast<std::uint16_t>(from) |
            (static_cast<std::uint16_t>(to) << 6) |
            (static_cast<std::uint16_t>(flag) << 12)));
    }

    static constexpr Move none() noexcept {
        return Move{};
    }

    constexpr Square from() const noexcept {
        return static_cast<Square>(raw_ & 63);
    }

    constexpr Square to() const noexcept {
        return static_cast<Square>((raw_ >> 6) & 63);
    }

    constexpr MoveFlag flag() const noexcept {
        return static_cast<MoveFlag>((raw_ >> 12) & 15);
    }

    constexpr std::uint16_t raw() const noexcept {
        return raw_;
    }

    constexpr bool isNone() const noexcept {
        return raw_ == 0;
    }

    constexpr bool isCapture() const noexcept {
        const int value = static_cast<int>(flag());
        return value == CaptureMove || value == EnPassantCapture || value >= CapturePromoteKnight;
    }

    constexpr bool isPromotion() const noexcept {
        return static_cast<int>(flag()) >= PromoteKnight;
    }

    constexpr bool isCastle() const noexcept {
        return flag() == KingCastle || flag() == QueenCastle;
    }

    constexpr bool isQuiet() const noexcept {
        return !isCapture() && !isPromotion();
    }

    constexpr bool isDoublePush() const noexcept {
        return flag() == DoublePawnPush;
    }

    constexpr PieceType promotionType() const noexcept {
        const int value = static_cast<int>(flag());
        if (value < PromoteKnight) {
            return PieceTypeNone;
        }
        const int base = value >= CapturePromoteKnight ? value - CapturePromoteKnight : value - PromoteKnight;
        return static_cast<PieceType>(base + Knight);
    }

    constexpr bool operator==(const Move& other) const noexcept {
        return raw_ == other.raw_;
    }

    constexpr bool operator!=(const Move& other) const noexcept {
        return raw_ != other.raw_;
    }

    constexpr explicit operator bool() const noexcept {
        return raw_ != 0;
    }

private:
    std::uint16_t raw_ = 0;
};

static_assert(sizeof(Move) == 2);

constexpr int pieceValue(PieceType type) noexcept {
    constexpr int values[6] = {100, 320, 330, 500, 900, 0};
    return values[static_cast<int>(type)];
}

constexpr int piecePhase(PieceType type) noexcept {
    constexpr int phases[6] = {0, 1, 1, 2, 4, 0};
    return phases[static_cast<int>(type)];
}

constexpr int phaseMaximum = 24;

constexpr int scoreToTt(int score, int ply) noexcept {
    if (score >= MateBound) {
        return score + ply;
    }
    if (score <= -MateBound) {
        return score - ply;
    }
    return score;
}

constexpr int scoreFromTt(int score, int ply) noexcept {
    if (score >= MateBound) {
        return score - ply;
    }
    if (score <= -MateBound) {
        return score + ply;
    }
    return score;
}

constexpr char fileCharacter(int file) noexcept {
    return static_cast<char>('a' + file);
}

constexpr char rankCharacter(int rank) noexcept {
    return static_cast<char>('1' + rank);
}

inline std::string squareName(Square square) {
    std::string name;
    name.push_back(fileCharacter(fileOf(square)));
    name.push_back(rankCharacter(rankOf(square)));
    return name;
}

inline std::string moveName(Move move) {
    std::string name = squareName(move.from()) + squareName(move.to());
    if (move.isPromotion()) {
        constexpr char symbols[4] = {'n', 'b', 'r', 'q'};
        name.push_back(symbols[static_cast<int>(move.promotionType()) - static_cast<int>(Knight)]);
    }
    return name;
}

inline Square parseSquare(std::string_view text) {
    if (text.size() < 2) {
        return SquareNone;
    }
    const int file = text[0] - 'a';
    const int rank = text[1] - '1';
    if (file < 0 || file > 7 || rank < 0 || rank > 7) {
        return SquareNone;
    }
    return makeSquare(file, rank);
}

struct ScoredMove {
    Move move;
    int score;
};

struct MoveList {
    std::array<Move, MaxMoves> moves{};
    int size = 0;

    void add(Move move) noexcept {
        if (size < MaxMoves) {
            moves[static_cast<std::size_t>(size++)] = move;
        }
    }

    bool contains(Move move) const noexcept {
        for (int index = 0; index < size; ++index) {
            if (moves[static_cast<std::size_t>(index)] == move) {
                return true;
            }
        }
        return false;
    }
};

struct SearchScore {
    int value = 0;
    int bound = 0;
    Move move = Move::none();
};

constexpr int mateDistance(int ply) noexcept {
    return MateScore - ply;
}

constexpr int matedDistance(int ply) noexcept {
    return -MateScore + ply;
}

constexpr bool isMateScore(int score) noexcept {
    return score >= MateBound || score <= -MateBound;
}

}
