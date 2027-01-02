# YACE Full Source Bundle

This bundle contains the complete compilable source in dependency order. The compiled project uses the individual files in the project root.

## `types.hpp`

```cpp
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
    std::array<Move, MaxMoves> moves;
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
```

## `bitboard.hpp`

```cpp
#pragma once

#include "types.hpp"

#include <array>

namespace yace {

constexpr Bitboard FileA = 0x0101010101010101ULL;
constexpr Bitboard FileB = FileA << 1;
constexpr Bitboard FileC = FileA << 2;
constexpr Bitboard FileD = FileA << 3;
constexpr Bitboard FileE = FileA << 4;
constexpr Bitboard FileF = FileA << 5;
constexpr Bitboard FileG = FileA << 6;
constexpr Bitboard FileH = FileA << 7;
constexpr Bitboard Rank1 = 0x00000000000000FFULL;
constexpr Bitboard Rank2 = Rank1 << 8;
constexpr Bitboard Rank3 = Rank1 << 16;
constexpr Bitboard Rank4 = Rank1 << 24;
constexpr Bitboard Rank5 = Rank1 << 32;
constexpr Bitboard Rank6 = Rank1 << 40;
constexpr Bitboard Rank7 = Rank1 << 48;
constexpr Bitboard Rank8 = Rank1 << 56;

constexpr std::array<Bitboard, 8> Files = {FileA, FileB, FileC, FileD, FileE, FileF, FileG, FileH};
constexpr std::array<Bitboard, 8> Ranks = {Rank1, Rank2, Rank3, Rank4, Rank5, Rank6, Rank7, Rank8};

constexpr Bitboard fileBitboard(int file) noexcept {
    return Files[static_cast<std::size_t>(file)];
}

constexpr Bitboard rankBitboard(int rank) noexcept {
    return Ranks[static_cast<std::size_t>(rank)];
}

struct MagicEntry {
    Bitboard mask = 0;
    Bitboard magic = 0;
    int shift = 0;
};

namespace detail {

struct AttackTables {
    std::array<Bitboard, 64> knight{};
    std::array<Bitboard, 64> king{};
    std::array<std::array<Bitboard, 64>, 2> pawn{};
    std::array<MagicEntry, 64> rookMagic{};
    std::array<MagicEntry, 64> bishopMagic{};
    std::array<std::array<Bitboard, 4096>, 64> rookAttacks{};
    std::array<std::array<Bitboard, 512>, 64> bishopAttacks{};
    std::array<std::array<Bitboard, 64>, 64> between{};
    std::array<std::array<Bitboard, 64>, 64> line{};
};

extern AttackTables gAttackTables;

inline AttackTables& attacks() noexcept {
    return gAttackTables;
}

}

void initializeBitboards();

inline Bitboard knightAttacks(Square square) noexcept {
    return detail::attacks().knight[static_cast<std::size_t>(square)];
}

inline Bitboard kingAttacks(Square square) noexcept {
    return detail::attacks().king[static_cast<std::size_t>(square)];
}

inline Bitboard pawnAttacks(Color color, Square square) noexcept {
    return detail::attacks().pawn[static_cast<std::size_t>(color)][static_cast<std::size_t>(square)];
}

inline Bitboard bishopAttacks(Square square, Bitboard occupancy) noexcept {
    const MagicEntry& entry = detail::attacks().bishopMagic[static_cast<std::size_t>(square)];
    const unsigned index = static_cast<unsigned>(
        ((occupancy & entry.mask) * entry.magic) >> static_cast<unsigned>(entry.shift));
    return detail::attacks().bishopAttacks[static_cast<std::size_t>(square)][index];
}

inline Bitboard rookAttacks(Square square, Bitboard occupancy) noexcept {
    const MagicEntry& entry = detail::attacks().rookMagic[static_cast<std::size_t>(square)];
    const unsigned index = static_cast<unsigned>(
        ((occupancy & entry.mask) * entry.magic) >> static_cast<unsigned>(entry.shift));
    return detail::attacks().rookAttacks[static_cast<std::size_t>(square)][index];
}

inline Bitboard queenAttacks(Square square, Bitboard occupancy) noexcept {
    return bishopAttacks(square, occupancy) | rookAttacks(square, occupancy);
}

inline Bitboard betweenSquares(Square first, Square second) noexcept {
    return detail::attacks().between[static_cast<std::size_t>(first)][static_cast<std::size_t>(second)];
}

inline Bitboard lineSquares(Square first, Square second) noexcept {
    return detail::attacks().line[static_cast<std::size_t>(first)][static_cast<std::size_t>(second)];
}

inline bool aligned(Square first, Square second, Square third) noexcept {
    return (lineSquares(first, second) & squareBit(third)) != 0;
}

inline bool multiple(Bitboard value) noexcept {
    return (value & (value - 1)) != 0;
}

inline int popcount(Bitboard value) noexcept {
    return std::popcount(value);
}

inline int leastSignificantBit(Bitboard value) noexcept {
    return std::countr_zero(value);
}

inline Square popLeastSignificantBit(Bitboard& value) noexcept {
    const Square square = static_cast<Square>(std::countr_zero(value));
    value &= value - 1;
    return square;
}

inline Bitboard shiftNorth(Bitboard value) noexcept {
    return value << 8;
}

inline Bitboard shiftSouth(Bitboard value) noexcept {
    return value >> 8;
}

inline Bitboard shiftEast(Bitboard value) noexcept {
    return (value & ~FileH) << 1;
}

inline Bitboard shiftWest(Bitboard value) noexcept {
    return (value & ~FileA) >> 1;
}

inline Bitboard shiftNorthEast(Bitboard value) noexcept {
    return (value & ~FileH) << 9;
}

inline Bitboard shiftNorthWest(Bitboard value) noexcept {
    return (value & ~FileA) << 7;
}

inline Bitboard shiftSouthEast(Bitboard value) noexcept {
    return (value & ~FileH) >> 7;
}

inline Bitboard shiftSouthWest(Bitboard value) noexcept {
    return (value & ~FileA) >> 9;
}

inline Bitboard shiftTowards(Color color, Bitboard value) noexcept {
    return color == White ? shiftNorth(value) : shiftSouth(value);
}

inline Bitboard pawnAttacksFrom(Color color, Bitboard pawns) noexcept {
    if (color == White) {
        return shiftNorthWest(pawns) | shiftNorthEast(pawns);
    }
    return shiftSouthWest(pawns) | shiftSouthEast(pawns);
}

inline Bitboard passedPawnSpan(Color color, Square square) noexcept {
    const Bitboard file = fileBitboard(fileOf(square));
    const Bitboard adjacent = file | shiftEast(file) | shiftWest(file);
    const int rank = rankOf(square);
    Bitboard ranks = 0;
    if (color == White) {
        for (int current = rank + 1; current < 8; ++current) {
            ranks |= rankBitboard(current);
        }
    } else {
        for (int current = rank - 1; current >= 0; --current) {
            ranks |= rankBitboard(current);
        }
    }
    return adjacent & ranks;
}

}
```

## `bitboard.cpp`

```cpp
﻿#include "bitboard.hpp"

#include <cassert>

namespace yace {

namespace {

constexpr std::array<std::uint64_t, 64> RookMagics = {
    0x0a8002c000108020ULL, 0x06c00049b0002001ULL, 0x0100200010090040ULL, 0x2480041000800801ULL,
    0x0280028004000800ULL, 0x0900410008040022ULL, 0x0280020001001080ULL, 0x2880002041000080ULL,
    0xa000800080400034ULL, 0x0004808020004000ULL, 0x2290802004801000ULL, 0x0411000d00100020ULL,
    0x0402800800040080ULL, 0x000b000401004208ULL, 0x2409000100040200ULL, 0x0001002100004082ULL,
    0x0022878001e24000ULL, 0x1090810021004010ULL, 0x0801030040200012ULL, 0x0500808008001000ULL,
    0x0a08018014000880ULL, 0x8000808004000200ULL, 0x0201008080010200ULL, 0x0801020000441091ULL,
    0x0000800080204005ULL, 0x1040200040100048ULL, 0x0000120200402082ULL, 0x0d14880480100080ULL,
    0x0012040280080080ULL, 0x0100040080020080ULL, 0x9020010080800200ULL, 0x0813241200148449ULL,
    0x0491604001800080ULL, 0x0100401000402001ULL, 0x4820010021001040ULL, 0x0400402202000812ULL,
    0x0209009005000802ULL, 0x0810800601800400ULL, 0x4301083214000150ULL, 0x204026458e001401ULL,
    0x0040204000808000ULL, 0x8001008040010020ULL, 0x8410820820420010ULL, 0x1003001000090020ULL,
    0x0804040008008080ULL, 0x0012000810020004ULL, 0x1000100200040208ULL, 0x430000a044020001ULL,
    0x0280009023410300ULL, 0x00e0100040002240ULL, 0x0000200100401700ULL, 0x2244100408008080ULL,
    0x0008000400801980ULL, 0x0002000810040200ULL, 0x8010100228810400ULL, 0x2000009044210200ULL,
    0x4080008040102101ULL, 0x0040002080411d01ULL, 0x2005524060000901ULL, 0x0502001008400422ULL,
    0x489a000810200402ULL, 0x0001004400080a13ULL, 0x4000011008020084ULL, 0x0026002114058042ULL
};

constexpr std::array<std::uint64_t, 64> BishopMagics = {
    0x89a1121896040240ULL, 0x2004844802002010ULL, 0x2068080051921000ULL, 0x62880a0220200808ULL,
    0x0004042004000000ULL, 0x0100822020200011ULL, 0xc00444222012000aULL, 0x0028808801216001ULL,
    0x0400492088408100ULL, 0x0201c401040c0084ULL, 0x00840800910a0010ULL, 0x0000082080240060ULL,
    0x2000840504006000ULL, 0x30010c4108405004ULL, 0x1008005410080802ULL, 0x8144042209100900ULL,
    0x0208081020014400ULL, 0x004800201208ca00ULL, 0x0f18140408012008ULL, 0x1004002802102001ULL,
    0x0841000820080811ULL, 0x0040200200a42008ULL, 0x0000800054042000ULL, 0x88010400410c9000ULL,
    0x0520040470104290ULL, 0x1004040051500081ULL, 0x2002081833080021ULL, 0x000400c00c010142ULL,
    0x941408200c002000ULL, 0x0658810000806011ULL, 0x0188071040440a00ULL, 0x4800404002011c00ULL,
    0x0104442040404200ULL, 0x0511080202091021ULL, 0x0004022401120400ULL, 0x80c0040400080120ULL,
    0x8040010040820802ULL, 0x0480810700020090ULL, 0x0102008e00040242ULL, 0x0809005202050100ULL,
    0x8002024220104080ULL, 0x0431008804142000ULL, 0x0019001802081400ULL, 0x0200014208040080ULL,
    0x3308082008200100ULL, 0x041010500040c020ULL, 0x4012020c04210308ULL, 0x208220a202004080ULL,
    0x0111040120082000ULL, 0x6803040141280a00ULL, 0x2101004202410000ULL, 0x8200000041108022ULL,
    0x0000021082088000ULL, 0x0002410204010040ULL, 0x0040100400809000ULL, 0x0822088220820214ULL,
    0x0040808090012004ULL, 0x00910224040218c9ULL, 0x0402814422015008ULL, 0x0090014004842410ULL,
    0x0001000042304105ULL, 0x0010008830412a00ULL, 0x2520081090008908ULL, 0x40102000a0a60140ULL
};

constexpr int rookDirections[4][2] = {{1, 0}, {-1, 0}, {0, 1}, {0, -1}};
constexpr int bishopDirections[4][2] = {{1, 1}, {1, -1}, {-1, 1}, {-1, -1}};
constexpr int knightOffsets[8][2] = {{1, 2}, {2, 1}, {2, -1}, {1, -2}, {-1, -2}, {-2, -1}, {-2, 1}, {-1, 2}};
constexpr int kingOffsets[8][2] = {{1, 0}, {1, 1}, {0, 1}, {-1, 1}, {-1, 0}, {-1, -1}, {0, -1}, {1, -1}};

Bitboard stepAttacks(Square square, const int offsets[8][2]) noexcept {
    Bitboard result = 0;
    const int originFile = fileOf(square);
    const int originRank = rankOf(square);
    for (int index = 0; index < 8; ++index) {
        const int file = originFile + offsets[index][0];
        const int rank = originRank + offsets[index][1];
        if (file >= 0 && file < 8 && rank >= 0 && rank < 8) {
            result |= squareBit(makeSquare(file, rank));
        }
    }
    return result;
}

Bitboard rayAttacks(Square square, Bitboard occupancy, const int directions[4][2]) noexcept {
    Bitboard result = 0;
    const int originFile = fileOf(square);
    const int originRank = rankOf(square);
    for (int direction = 0; direction < 4; ++direction) {
        int file = originFile + directions[direction][0];
        int rank = originRank + directions[direction][1];
        while (file >= 0 && file < 8 && rank >= 0 && rank < 8) {
            const Square target = makeSquare(file, rank);
            result |= squareBit(target);
            if ((occupancy & squareBit(target)) != 0) {
                break;
            }
            file += directions[direction][0];
            rank += directions[direction][1];
        }
    }
    return result;
}

Bitboard occupancyMask(Square square, const int directions[4][2]) noexcept {
    Bitboard mask = 0;
    const int originFile = fileOf(square);
    const int originRank = rankOf(square);
    for (int direction = 0; direction < 4; ++direction) {
        int file = originFile + directions[direction][0];
        int rank = originRank + directions[direction][1];
        while (file >= 0 && file < 8 && rank >= 0 && rank < 8) {
            mask |= squareBit(makeSquare(file, rank));
            file += directions[direction][0];
            rank += directions[direction][1];
        }
    }
    Bitboard edges = 0;
    if (originFile != 0) {
        edges |= FileA;
    }
    if (originFile != 7) {
        edges |= FileH;
    }
    if (originRank != 0) {
        edges |= Rank1;
    }
    if (originRank != 7) {
        edges |= Rank8;
    }
    return mask & ~edges;
}

void initializeMagic(std::array<MagicEntry, 64>& entries,
                     std::array<std::array<Bitboard, 4096>, 64>& rookTable,
                     std::array<std::array<Bitboard, 512>, 64>& bishopTable,
                     bool rook) noexcept {
    for (int squareIndex = 0; squareIndex < 64; ++squareIndex) {
        const Square square = static_cast<Square>(squareIndex);
        const auto& directions = rook ? rookDirections : bishopDirections;
        MagicEntry& entry = entries[static_cast<std::size_t>(squareIndex)];
        entry.mask = occupancyMask(square, directions);
        entry.magic = rook ? RookMagics[static_cast<std::size_t>(squareIndex)]
                           : BishopMagics[static_cast<std::size_t>(squareIndex)];
        entry.shift = 64 - popcount(entry.mask);
        const int combinationCount = 1 << popcount(entry.mask);
        std::array<bool, 4096> used{};
        std::array<Bitboard, 4096> reference{};
        for (int combination = 0; combination < combinationCount; ++combination) {
            Bitboard occupancy = 0;
            Bitboard bits = entry.mask;
            for (int bit = 0; bit < popcount(entry.mask); ++bit) {
                if ((combination & (1 << bit)) != 0) {
                    occupancy |= bits & (~bits + 1);
                }
                bits &= bits - 1;
            }
            const unsigned index = static_cast<unsigned>(
                ((occupancy & entry.mask) * entry.magic) >> static_cast<unsigned>(entry.shift));
            const Bitboard value = rayAttacks(square, occupancy, directions);
            if (used[index] && reference[index] != value) {
                std::abort();
            }
            used[index] = true;
            reference[index] = value;
            if (rook) {
                rookTable[static_cast<std::size_t>(squareIndex)][index] = value;
            } else {
                bishopTable[static_cast<std::size_t>(squareIndex)][index] = value;
            }
        }
    }
}

void initializeRays() noexcept {
    for (int firstIndex = 0; firstIndex < 64; ++firstIndex) {
        for (int secondIndex = 0; secondIndex < 64; ++secondIndex) {
            const Square first = static_cast<Square>(firstIndex);
            const Square second = static_cast<Square>(secondIndex);
            const int firstFile = fileOf(first);
            const int firstRank = rankOf(first);
            const int secondFile = fileOf(second);
            const int secondRank = rankOf(second);
            const int fileStep = (secondFile > firstFile) - (secondFile < firstFile);
            const int rankStep = (secondRank > firstRank) - (secondRank < firstRank);
            if (first == second || (fileStep != 0 && rankStep != 0 && std::abs(secondFile - firstFile) != std::abs(secondRank - firstRank))) {
                detail::attacks().between[static_cast<std::size_t>(firstIndex)][static_cast<std::size_t>(secondIndex)] = 0;
                detail::attacks().line[static_cast<std::size_t>(firstIndex)][static_cast<std::size_t>(secondIndex)] = 0;
                continue;
            }
            Bitboard between = 0;
            int file = firstFile + fileStep;
            int rank = firstRank + rankStep;
            while (file != secondFile || rank != secondRank) {
                between |= squareBit(makeSquare(file, rank));
                file += fileStep;
                rank += rankStep;
            }
            Bitboard line = 0;
            int lineFile = firstFile;
            int lineRank = firstRank;
            while (lineFile - fileStep >= 0 && lineFile - fileStep < 8 && lineRank - rankStep >= 0 && lineRank - rankStep < 8) {
                lineFile -= fileStep;
                lineRank -= rankStep;
            }
            while (lineFile >= 0 && lineFile < 8 && lineRank >= 0 && lineRank < 8) {
                line |= squareBit(makeSquare(lineFile, lineRank));
                lineFile += fileStep;
                lineRank += rankStep;
            }
            detail::attacks().between[static_cast<std::size_t>(firstIndex)][static_cast<std::size_t>(secondIndex)] = between;
            detail::attacks().line[static_cast<std::size_t>(firstIndex)][static_cast<std::size_t>(secondIndex)] = line;
        }
    }
}

}

namespace detail {

AttackTables gAttackTables;

}

void initializeBitboards() {
    auto& tables = detail::attacks();
    for (int squareIndex = 0; squareIndex < 64; ++squareIndex) {
        const Square square = static_cast<Square>(squareIndex);
        tables.knight[static_cast<std::size_t>(squareIndex)] = stepAttacks(square, knightOffsets);
        tables.king[static_cast<std::size_t>(squareIndex)] = stepAttacks(square, kingOffsets);
        for (int colorIndex = 0; colorIndex < 2; ++colorIndex) {
            const Color color = static_cast<Color>(colorIndex);
            const int rankOffset = color == White ? 1 : -1;
            Bitboard pawns = 0;
            const int file = fileOf(square);
            const int rank = rankOf(square);
            for (int deltaFile = -1; deltaFile <= 1; deltaFile += 2) {
                const int targetFile = file + deltaFile;
                const int targetRank = rank + rankOffset;
                if (targetFile >= 0 && targetFile < 8 && targetRank >= 0 && targetRank < 8) {
                    pawns |= squareBit(makeSquare(targetFile, targetRank));
                }
            }
            tables.pawn[static_cast<std::size_t>(colorIndex)][static_cast<std::size_t>(squareIndex)] = pawns;
        }
    }
    initializeMagic(tables.rookMagic, tables.rookAttacks, tables.bishopAttacks, true);
    initializeMagic(tables.bishopMagic, tables.rookAttacks, tables.bishopAttacks, false);
    initializeRays();
}

}
```

## `board.hpp`

```cpp
#pragma once

#include "bitboard.hpp"
#include "nnue.hpp"
#include "types.hpp"

#include <array>
#include <string>
#include <string_view>

namespace yace {

struct UndoInfo {
    std::uint64_t key = 0;
    std::uint8_t castling = 0;
    Square epSquare = SquareNone;
    int halfmoveClock = 0;
    int fullmoveNumber = 1;
    Move move = Move::none();
    Piece moving = Empty;
    Piece placed = Empty;
    Piece captured = Empty;
    Square capturedSquare = SquareNone;
};

class Board {
public:
    Board() noexcept;

    Board(const Board&) = default;
    Board& operator=(const Board&) = default;

    void setStartPosition() noexcept;
    bool setFen(std::string_view fen);
    std::string fen() const;

    void makeMove(Move move) noexcept;
    void unmakeMove() noexcept;
    void makeNullMove() noexcept;
    void unmakeNullMove() noexcept;

    [[nodiscard]] Piece pieceOn(Square square) const noexcept {
        return board_[static_cast<std::size_t>(square)];
    }

    [[nodiscard]] Bitboard occupied() const noexcept {
        return occupancy_;
    }

    [[nodiscard]] Bitboard pieces(Color color) const noexcept {
        return colorOccupancy_[static_cast<std::size_t>(color)];
    }

    [[nodiscard]] Bitboard pieces(Color color, PieceType type) const noexcept {
        return pieceOccupancy_[static_cast<std::size_t>(color)][static_cast<std::size_t>(type)];
    }

    [[nodiscard]] Bitboard pieces(PieceType type) const noexcept {
        return pieceOccupancy_[0][static_cast<std::size_t>(type)]
             | pieceOccupancy_[1][static_cast<std::size_t>(type)];
    }

    [[nodiscard]] Color sideToMove() const noexcept {
        return side_;
    }

    [[nodiscard]] Square epSquare() const noexcept {
        return epSquare_;
    }

    [[nodiscard]] int castlingRights() const noexcept {
        return castling_;
    }

    [[nodiscard]] int halfmoveClock() const noexcept {
        return halfmoveClock_;
    }

    [[nodiscard]] int fullmoveNumber() const noexcept {
        return fullmoveNumber_;
    }

    [[nodiscard]] std::uint64_t key() const noexcept {
        return key_;
    }

    [[nodiscard]] Square kingSquare(Color color) const noexcept {
        return static_cast<Square>(leastSignificantBit(pieces(color, King)));
    }

    [[nodiscard]] int material(Color color) const noexcept {
        return material_[static_cast<std::size_t>(color)];
    }

    [[nodiscard]] int materialDifference(Color perspective) const noexcept {
        const int difference = material(White) - material(Black);
        return perspective == White ? difference : -difference;
    }

    [[nodiscard]] int totalMaterial() const noexcept {
        return material(White) + material(Black);
    }

    [[nodiscard]] int phase() const noexcept {
        return phase_;
    }

    [[nodiscard]] bool hasQueen(Color color) const noexcept {
        return pieces(color, Queen) != 0;
    }

    [[nodiscard]] bool hasNonPawnMaterial(Color color) const noexcept {
        return (pieces(color, Knight) | pieces(color, Bishop)
              | pieces(color, Rook) | pieces(color, Queen)) != 0;
    }

    [[nodiscard]] bool inCheck() const noexcept {
        return inCheck(side_);
    }

    [[nodiscard]] bool inCheck(Color color) const noexcept {
        return isSquareAttacked(kingSquare(color), opposite(color));
    }

    [[nodiscard]] bool isSquareAttacked(Square square, Color byColor) const noexcept;
    [[nodiscard]] bool isLegal(Move move) const noexcept;
    [[nodiscard]] bool givesCheck(Move move) const noexcept;

    [[nodiscard]] int repetitionCount() const noexcept;
    [[nodiscard]] bool isRepetition() const noexcept {
        return repetitionCount() >= 2;
    }
    [[nodiscard]] bool isThreefoldRepetition() const noexcept {
        return repetitionCount() >= 3;
    }
    [[nodiscard]] bool isFiftyMoveDraw() const noexcept {
        return halfmoveClock_ >= 100;
    }
    [[nodiscard]] bool isInsufficientMaterial() const noexcept;

    [[nodiscard]] nnue::State& nnueState() noexcept {
        return nnueState_;
    }

    [[nodiscard]] const nnue::State& nnueState() const noexcept {
        return nnueState_;
    }

    [[nodiscard]] int historyPly() const noexcept {
        return undoCount_;
    }

    [[nodiscard]] Move previousMove(int back = 1) const noexcept {
        const int index = undoCount_ - back;
        return index >= 0 ? undo_[static_cast<std::size_t>(index)].move : Move::none();
    }

private:
    void clear() noexcept;
    void addPiece(Piece piece, Square square) noexcept;
    void removePiece(Square square) noexcept;
    void clearCastlingForSquare(Square square) noexcept;
    [[nodiscard]] bool attackedBy(Square square, Color byColor, Bitboard occupancy, Bitboard ignored) const noexcept;
    [[nodiscard]] std::uint64_t computeKey() const noexcept;

    std::array<Piece, 64> board_{};
    std::array<std::array<Bitboard, 6>, 2> pieceOccupancy_{};
    std::array<Bitboard, 2> colorOccupancy_{};
    Bitboard occupancy_ = 0;
    std::array<int, 2> material_{};
    int phase_ = 0;
    Color side_ = White;
    int castling_ = CastlingNone;
    Square epSquare_ = SquareNone;
    int halfmoveClock_ = 0;
    int fullmoveNumber_ = 1;
    std::uint64_t key_ = 0;
    std::array<UndoInfo, MaxGamePly + 8> undo_{};
    int undoCount_ = 0;
    std::array<std::uint64_t, MaxGamePly + 8> keyHistory_{};
    int keyHistoryCount_ = 0;
    nnue::State nnueState_{};
};

}
```

## `board.cpp`

```cpp
#include "board.hpp"

#include <algorithm>
#include <cassert>
#include <cctype>
#include <sstream>
#include <string>

namespace yace {

namespace {

struct ZobristTables {
    std::array<std::array<std::uint64_t, 64>, 12> piece{};
    std::array<std::uint64_t, 16> castling{};
    std::array<std::uint64_t, 8> epFile{};
    std::uint64_t side = 0;

    ZobristTables() noexcept {
        std::uint64_t state = 0x243f6a8885a308d3ULL;
        auto next = [&state]() noexcept {
            state += 0x9e3779b97f4a7c15ULL;
            std::uint64_t value = state;
            value = (value ^ (value >> 30)) * 0xbf58476d1ce4e5b9ULL;
            value = (value ^ (value >> 27)) * 0x94d049bb133111ebULL;
            return value ^ (value >> 31);
        };
        for (auto& piece : this->piece) {
            for (std::uint64_t& value : piece) {
                value = next();
            }
        }
        for (std::uint64_t& value : castling) {
            value = next();
        }
        for (std::uint64_t& value : epFile) {
            value = next();
        }
        side = next();
    }
};

const ZobristTables gZobristTables;

const ZobristTables& zobrist() noexcept {
    return gZobristTables;
}

}

Board::Board() noexcept {
    setStartPosition();
}

void Board::clear() noexcept {
    board_.fill(Empty);
    for (auto& colorPieces : pieceOccupancy_) {
        colorPieces.fill(0);
    }
    colorOccupancy_.fill(0);
    occupancy_ = 0;
    material_.fill(0);
    phase_ = 0;
    side_ = White;
    castling_ = CastlingNone;
    epSquare_ = SquareNone;
    halfmoveClock_ = 0;
    fullmoveNumber_ = 1;
    key_ = 0;
    undoCount_ = 0;
    keyHistoryCount_ = 0;
    nnueState_.reset();
}

void Board::setStartPosition() noexcept {
    static constexpr std::string_view StartFen = "rnbqkbnr/pppppppp/8/8/8/8/PPPPPPPP/RNBQKBNR w KQkq - 0 1";
    setFen(StartFen);
}

bool Board::setFen(std::string_view fenText) {
    clear();
    std::istringstream stream{std::string(fenText)};
    std::string placement;
    std::string side;
    std::string castling;
    std::string ep;
    int halfmove = 0;
    int fullmove = 1;
    if (!(stream >> placement >> side >> castling >> ep)) {
        return false;
    }
    stream >> halfmove >> fullmove;

    int rank = 7;
    int file = 0;
    for (char character : placement) {
        if (character == '/') {
            if (file != 8) {
                return false;
            }
            --rank;
            file = 0;
            if (rank < 0) {
                return false;
            }
            continue;
        }
        if (character >= '1' && character <= '8') {
            file += character - '0';
            if (file > 8) {
                return false;
            }
            continue;
        }
        Piece piece = Empty;
        switch (character) {
        case 'P': piece = WhitePawn; break;
        case 'N': piece = WhiteKnight; break;
        case 'B': piece = WhiteBishop; break;
        case 'R': piece = WhiteRook; break;
        case 'Q': piece = WhiteQueen; break;
        case 'K': piece = WhiteKing; break;
        case 'p': piece = BlackPawn; break;
        case 'n': piece = BlackKnight; break;
        case 'b': piece = BlackBishop; break;
        case 'r': piece = BlackRook; break;
        case 'q': piece = BlackQueen; break;
        case 'k': piece = BlackKing; break;
        default: return false;
        }
        if (file >= 8 || rank < 0) {
            return false;
        }
        addPiece(piece, makeSquare(file, rank));
        ++file;
    }
    if (rank != 0 || file != 8 || popcount(pieces(White, King)) != 1
        || popcount(pieces(Black, King)) != 1 || popcount(occupied()) > 32) {
        return false;
    }
    if (side == "w") {
        side_ = White;
    } else if (side == "b") {
        side_ = Black;
    } else {
        return false;
    }
    for (char character : castling) {
        switch (character) {
        case 'K': castling_ |= WhiteKingSide; break;
        case 'Q': castling_ |= WhiteQueenSide; break;
        case 'k': castling_ |= BlackKingSide; break;
        case 'q': castling_ |= BlackQueenSide; break;
        case '-': break;
        default: return false;
        }
    }
    if (ep.size() == 2) {
        const Square square = parseSquare(ep);
        if (square == SquareNone) {
            return false;
        }
        epSquare_ = square;
        if ((pieces(side_, Pawn) & pawnAttacks(opposite(side_), epSquare_)) == 0) {
            epSquare_ = SquareNone;
        }
    } else if (ep != "-") {
        return false;
    }
    halfmoveClock_ = std::max(0, halfmove);
    fullmoveNumber_ = std::max(1, fullmove);
    key_ = computeKey();
    keyHistory_[static_cast<std::size_t>(keyHistoryCount_++)] = key_;
    nnueState_.refresh(*this);
    return true;
}

std::string Board::fen() const {
    std::string result;
    for (int rank = 7; rank >= 0; --rank) {
        int empty = 0;
        for (int file = 0; file < 8; ++file) {
            const Piece piece = board_[static_cast<std::size_t>(makeSquare(file, rank))];
            if (piece == Empty) {
                ++empty;
                continue;
            }
            if (empty != 0) {
                result.push_back(static_cast<char>('0' + empty));
                empty = 0;
            }
            constexpr char symbols[12] = {'P', 'N', 'B', 'R', 'Q', 'K', 'p', 'n', 'b', 'r', 'q', 'k'};
            result.push_back(symbols[static_cast<int>(piece)]);
        }
        if (empty != 0) {
            result.push_back(static_cast<char>('0' + empty));
        }
        if (rank != 0) {
            result.push_back('/');
        }
    }
    result.push_back(' ');
    result.push_back(side_ == White ? 'w' : 'b');
    result.push_back(' ');
    if (castling_ == CastlingNone) {
        result.push_back('-');
    } else {
        if ((castling_ & WhiteKingSide) != 0) result.push_back('K');
        if ((castling_ & WhiteQueenSide) != 0) result.push_back('Q');
        if ((castling_ & BlackKingSide) != 0) result.push_back('k');
        if ((castling_ & BlackQueenSide) != 0) result.push_back('q');
    }
    result.push_back(' ');
    if (epSquare_ == SquareNone) {
        result.push_back('-');
    } else {
        result += squareName(epSquare_);
    }
    result += ' ' + std::to_string(halfmoveClock_) + ' ' + std::to_string(fullmoveNumber_);
    return result;
}

void Board::addPiece(Piece piece, Square square) noexcept {
    const std::size_t index = static_cast<std::size_t>(square);
    board_[index] = piece;
    const Bitboard bit = squareBit(square);
    const Color color = colorOf(piece);
    const PieceType type = typeOf(piece);
    pieceOccupancy_[static_cast<std::size_t>(color)][static_cast<std::size_t>(type)] |= bit;
    colorOccupancy_[static_cast<std::size_t>(color)] |= bit;
    occupancy_ |= bit;
    material_[static_cast<std::size_t>(color)] += pieceValue(type);
    phase_ += piecePhase(type);
    key_ ^= zobrist().piece[static_cast<std::size_t>(piece)][index];
}

void Board::removePiece(Square square) noexcept {
    const std::size_t index = static_cast<std::size_t>(square);
    const Piece piece = board_[index];
    if (piece == Empty) {
        return;
    }
    board_[index] = Empty;
    const Bitboard bit = squareBit(square);
    const Color color = colorOf(piece);
    const PieceType type = typeOf(piece);
    pieceOccupancy_[static_cast<std::size_t>(color)][static_cast<std::size_t>(type)] &= ~bit;
    colorOccupancy_[static_cast<std::size_t>(color)] &= ~bit;
    occupancy_ &= ~bit;
    material_[static_cast<std::size_t>(color)] -= pieceValue(type);
    phase_ -= piecePhase(type);
    key_ ^= zobrist().piece[static_cast<std::size_t>(piece)][index];
}

void Board::clearCastlingForSquare(Square square) noexcept {
    switch (square) {
    case a1: castling_ &= ~WhiteQueenSide; break;
    case h1: castling_ &= ~WhiteKingSide; break;
    case a8: castling_ &= ~BlackQueenSide; break;
    case h8: castling_ &= ~BlackKingSide; break;
    default: break;
    }
}

void Board::makeMove(Move move) noexcept {
    UndoInfo undo;
    undo.key = key_;
    undo.castling = static_cast<std::uint8_t>(castling_);
    undo.epSquare = epSquare_;
    undo.halfmoveClock = halfmoveClock_;
    undo.fullmoveNumber = fullmoveNumber_;
    undo.move = move;
    undo.moving = pieceOn(move.from());
    undo.placed = undo.moving;
    undo.captured = Empty;
    undo.capturedSquare = SquareNone;

    const Color us = side_;
    const Color them = opposite(us);
    const int oldCastling = castling_;
    const Square oldEp = epSquare_;
    const bool isEnPassant = move.flag() == EnPassantCapture;
    const bool isCastle = move.isCastle();
    Square capturedSquare = move.to();
    if (isEnPassant) {
        capturedSquare = static_cast<Square>(static_cast<int>(move.to()) + (us == White ? -8 : 8));
        undo.captured = makePiece(them, Pawn);
    } else if (move.isCapture()) {
        undo.captured = pieceOn(capturedSquare);
    }
    undo.capturedSquare = undo.captured == Empty ? SquareNone : capturedSquare;

    key_ ^= zobrist().castling[static_cast<std::size_t>(oldCastling)];
    if (oldEp != SquareNone) {
        key_ ^= zobrist().epFile[static_cast<std::size_t>(fileOf(oldEp))];
    }

    removePiece(move.from());
    if (undo.captured != Empty) {
        removePiece(capturedSquare);
    }

    if (isCastle) {
        const Square rookFrom = move.flag() == KingCastle
            ? static_cast<Square>(relativeSquare(us, h1))
            : static_cast<Square>(relativeSquare(us, a1));
        const Square rookTo = move.flag() == KingCastle
            ? static_cast<Square>(relativeSquare(us, f1))
            : static_cast<Square>(relativeSquare(us, d1));
        removePiece(rookFrom);
        addPiece(makePiece(us, Rook), rookTo);
    }

    Piece placed = undo.moving;
    if (move.isPromotion()) {
        placed = makePiece(us, move.promotionType());
    }
    addPiece(placed, move.to());
    undo.placed = placed;

    if (undo.moving == makePiece(us, King)) {
        castling_ &= ~(static_cast<int>(kingSideRight(us)) | static_cast<int>(queenSideRight(us)));
    } else if (undo.moving == makePiece(us, Rook)) {
        clearCastlingForSquare(move.from());
    }
    if (undo.captured == makePiece(them, Rook)) {
        clearCastlingForSquare(capturedSquare);
    }

    epSquare_ = SquareNone;
    if (move.isDoublePush()) {
        const Square candidate = static_cast<Square>(static_cast<int>(move.to()) + (us == White ? -8 : 8));
        if ((pieces(them, Pawn) & pawnAttacks(us, candidate)) != 0) {
            epSquare_ = candidate;
        }
    }

    const bool resetsClock = typeOf(undo.moving) == Pawn || undo.captured != Empty;
    halfmoveClock_ = resetsClock ? 0 : halfmoveClock_ + 1;
    if (us == Black) {
        ++fullmoveNumber_;
    }
    side_ = them;

    key_ ^= zobrist().castling[static_cast<std::size_t>(castling_)];
    if (epSquare_ != SquareNone) {
        key_ ^= zobrist().epFile[static_cast<std::size_t>(fileOf(epSquare_))];
    }
    key_ ^= zobrist().side;

    if (undoCount_ < static_cast<int>(undo_.size())) {
        undo_[static_cast<std::size_t>(undoCount_++)] = undo;
    }
    if (keyHistoryCount_ < static_cast<int>(keyHistory_.size())) {
        keyHistory_[static_cast<std::size_t>(keyHistoryCount_++)] = key_;
    }

    nnue::Delta delta;
    delta.removeFeature(undo.moving, move.from());
    delta.addFeature(placed, move.to());
    if (undo.captured != Empty) {
        delta.removeFeature(undo.captured, capturedSquare);
    }
    if (isCastle) {
        const Square rookFrom = move.flag() == KingCastle
            ? static_cast<Square>(relativeSquare(us, h1))
            : static_cast<Square>(relativeSquare(us, a1));
        const Square rookTo = move.flag() == KingCastle
            ? static_cast<Square>(relativeSquare(us, f1))
            : static_cast<Square>(relativeSquare(us, d1));
        delta.removeFeature(makePiece(us, Rook), rookFrom);
        delta.addFeature(makePiece(us, Rook), rookTo);
    }
    nnueState_.push(*this, delta);
}

void Board::unmakeMove() noexcept {
    if (undoCount_ <= 0) {
        return;
    }
    const UndoInfo undo = undo_[static_cast<std::size_t>(--undoCount_)];
    const Color us = opposite(side_);
    if (!undo.move.isNone()) {
        removePiece(undo.move.to());
        addPiece(undo.moving, undo.move.from());
        if (undo.captured != Empty) {
            addPiece(undo.captured, undo.capturedSquare);
        }
        if (undo.move.isCastle()) {
            const Square rookFrom = undo.move.flag() == KingCastle
                ? static_cast<Square>(relativeSquare(us, h1))
                : static_cast<Square>(relativeSquare(us, a1));
            const Square rookTo = undo.move.flag() == KingCastle
                ? static_cast<Square>(relativeSquare(us, f1))
                : static_cast<Square>(relativeSquare(us, d1));
            removePiece(rookTo);
            addPiece(makePiece(us, Rook), rookFrom);
        }
    }
    key_ = undo.key;
    castling_ = undo.castling;
    epSquare_ = undo.epSquare;
    halfmoveClock_ = undo.halfmoveClock;
    fullmoveNumber_ = undo.fullmoveNumber;
    side_ = opposite(side_);
    if (keyHistoryCount_ > 1) {
        --keyHistoryCount_;
    }
    nnueState_.pop();
}

void Board::makeNullMove() noexcept {
    UndoInfo undo;
    undo.key = key_;
    undo.castling = static_cast<std::uint8_t>(castling_);
    undo.epSquare = epSquare_;
    undo.halfmoveClock = halfmoveClock_;
    undo.fullmoveNumber = fullmoveNumber_;
    undo.move = Move::none();
    undo.moving = Empty;
    undo.placed = Empty;
    undo.captured = Empty;
    undo.capturedSquare = SquareNone;

    key_ ^= zobrist().side;
    if (epSquare_ != SquareNone) {
        key_ ^= zobrist().epFile[static_cast<std::size_t>(fileOf(epSquare_))];
    }
    epSquare_ = SquareNone;
    ++halfmoveClock_;
    if (side_ == Black) {
        ++fullmoveNumber_;
    }
    side_ = opposite(side_);

    if (undoCount_ < static_cast<int>(undo_.size())) {
        undo_[static_cast<std::size_t>(undoCount_++)] = undo;
    }
    if (keyHistoryCount_ < static_cast<int>(keyHistory_.size())) {
        keyHistory_[static_cast<std::size_t>(keyHistoryCount_++)] = key_;
    }
    nnueState_.push(*this, nnue::Delta{});
}

void Board::unmakeNullMove() noexcept {
    if (undoCount_ <= 0) {
        return;
    }
    const UndoInfo undo = undo_[static_cast<std::size_t>(--undoCount_)];
    key_ = undo.key;
    castling_ = undo.castling;
    epSquare_ = undo.epSquare;
    halfmoveClock_ = undo.halfmoveClock;
    fullmoveNumber_ = undo.fullmoveNumber;
    side_ = opposite(side_);
    if (keyHistoryCount_ > 1) {
        --keyHistoryCount_;
    }
    nnueState_.pop();
}

bool Board::attackedBy(Square square, Color byColor, Bitboard occupancy, Bitboard ignored) const noexcept {
    const std::size_t colorIndex = static_cast<std::size_t>(byColor);
    if ((pawnAttacks(opposite(byColor), square) & pieceOccupancy_[colorIndex][static_cast<std::size_t>(Pawn)] & ~ignored) != 0) {
        return true;
    }
    if ((knightAttacks(square) & pieceOccupancy_[colorIndex][static_cast<std::size_t>(Knight)] & ~ignored) != 0) {
        return true;
    }
    if ((kingAttacks(square) & pieceOccupancy_[colorIndex][static_cast<std::size_t>(King)] & ~ignored) != 0) {
        return true;
    }
    const Bitboard diagonal = pieceOccupancy_[colorIndex][static_cast<std::size_t>(Bishop)]
                            | pieceOccupancy_[colorIndex][static_cast<std::size_t>(Queen)];
    if ((bishopAttacks(square, occupancy) & diagonal & ~ignored) != 0) {
        return true;
    }
    const Bitboard straight = pieceOccupancy_[colorIndex][static_cast<std::size_t>(Rook)]
                            | pieceOccupancy_[colorIndex][static_cast<std::size_t>(Queen)];
    return (rookAttacks(square, occupancy) & straight & ~ignored) != 0;
}

bool Board::isSquareAttacked(Square square, Color byColor) const noexcept {
    return attackedBy(square, byColor, occupancy_, 0);
}

bool Board::isLegal(Move move) const noexcept {
    if (move.isNone() || !isValidSquare(move.from()) || !isValidSquare(move.to())) {
        return false;
    }
    const Piece moving = pieceOn(move.from());
    if (moving == Empty || colorOf(moving) != side_) {
        return false;
    }
    if (move.isCastle()) {
        if (inCheck()) {
            return false;
        }
        if (move.flag() == KingCastle) {
            if ((castling_ & kingSideRight(side_)) == 0) {
                return false;
            }
            if (pieceOn(move.to()) != Empty) {
                return false;
            }
            const Square first = static_cast<Square>(relativeSquare(side_, f1));
            const Square second = static_cast<Square>(relativeSquare(side_, g1));
            const Bitboard occupancy = occupancy_ & ~squareBit(move.from());
            const Bitboard ignored = 0;
            return !attackedBy(first, opposite(side_), occupancy, ignored)
                && !attackedBy(second, opposite(side_), occupancy, ignored);
        }
        if ((castling_ & queenSideRight(side_)) == 0) {
            return false;
        }
        if (pieceOn(move.to()) != Empty) {
            return false;
        }
        const Square first = static_cast<Square>(relativeSquare(side_, d1));
        const Square second = static_cast<Square>(relativeSquare(side_, c1));
        const Bitboard occupancy = occupancy_ & ~squareBit(move.from());
        return !attackedBy(first, opposite(side_), occupancy, 0)
            && !attackedBy(second, opposite(side_), occupancy, 0);
    }

    const bool isEnPassant = move.flag() == EnPassantCapture;
    Square capturedSquare = move.to();
    Bitboard ignored = 0;
    if (isEnPassant) {
        capturedSquare = static_cast<Square>(static_cast<int>(move.to()) + (side_ == White ? -8 : 8));
    }
    if (move.isCapture()) {
        ignored = squareBit(capturedSquare);
    }
    const Square king = typeOf(moving) == King ? move.to() : kingSquare(side_);
    Bitboard occupancy = occupancy_;
    occupancy &= ~squareBit(move.from());
    occupancy &= ~squareBit(capturedSquare);
    occupancy |= squareBit(move.to());
    return !attackedBy(king, opposite(side_), occupancy, ignored);
}

bool Board::givesCheck(Move move) const noexcept {
    const Square from = move.from();
    const Square to = move.to();
    if (!isValidSquare(from) || !isValidSquare(to)) {
        return false;
    }
    const Piece moving = board_[static_cast<std::size_t>(from)];
    if (moving == Empty) {
        return false;
    }
    const Color us = side_;
    const Square enemyKing = kingSquare(opposite(us));
    const Bitboard enemyKingBit = squareBit(enemyKing);
    const Bitboard fromBit = squareBit(from);
    const Bitboard toBit = squareBit(to);
    const bool enPassant = move.flag() == EnPassantCapture;
    const Square capturedSquare = enPassant
        ? static_cast<Square>(static_cast<int>(to) + (us == White ? -8 : 8))
        : to;
    Bitboard occupancy = occupancy_;
    occupancy &= ~fromBit;
    if (move.isCapture()) {
        occupancy &= ~squareBit(capturedSquare);
    }
    occupancy |= toBit;

    const PieceType placedType = move.isPromotion() ? move.promotionType() : typeOf(moving);
    if (placedType == Pawn && (pawnAttacks(us, to) & enemyKingBit) != 0) {
        return true;
    }
    if (placedType == Knight && (knightAttacks(to) & enemyKingBit) != 0) {
        return true;
    }
    const bool sliderPlaced = placedType == Bishop || placedType == Rook || placedType == Queen;
    if (!move.isCastle() && !(sliderPlaced && lineSquares(enemyKing, to) != 0)
        && lineSquares(enemyKing, from) == 0) {
        return false;
    }

    Bitboard ownBishops = (pieceOccupancy_[static_cast<std::size_t>(us)][static_cast<std::size_t>(Bishop)] & ~fromBit)
                        | (placedType == Bishop ? toBit : 0);
    Bitboard ownRooks = (pieceOccupancy_[static_cast<std::size_t>(us)][static_cast<std::size_t>(Rook)] & ~fromBit)
                      | (placedType == Rook ? toBit : 0);
    const Bitboard ownQueens = (pieceOccupancy_[static_cast<std::size_t>(us)][static_cast<std::size_t>(Queen)] & ~fromBit)
                             | (placedType == Queen ? toBit : 0);
    if (move.isCastle()) {
        const Square rookFrom = move.flag() == KingCastle
            ? static_cast<Square>(relativeSquare(us, h1))
            : static_cast<Square>(relativeSquare(us, a1));
        const Square rookTo = move.flag() == KingCastle
            ? static_cast<Square>(relativeSquare(us, f1))
            : static_cast<Square>(relativeSquare(us, d1));
        const Bitboard rookFromBit = squareBit(rookFrom);
        const Bitboard rookToBit = squareBit(rookTo);
        ownRooks = (ownRooks & ~rookFromBit) | rookToBit;
        occupancy &= ~rookFromBit;
        occupancy |= rookToBit;
    }
    if ((bishopAttacks(enemyKing, occupancy) & (ownBishops | ownQueens)) != 0) {
        return true;
    }
    return (rookAttacks(enemyKing, occupancy) & (ownRooks | ownQueens)) != 0;
}

int Board::repetitionCount() const noexcept {
    if (keyHistoryCount_ <= 1) {
        return keyHistoryCount_;
    }
    int count = 1;
    const int limit = std::min(halfmoveClock_, keyHistoryCount_ - 1);
    for (int back = 2; back <= limit; back += 2) {
        if (keyHistory_[static_cast<std::size_t>(keyHistoryCount_ - 1 - back)] == key_) {
            ++count;
        }
    }
    return count;
}

bool Board::isInsufficientMaterial() const noexcept {
    if ((pieces(Pawn) | pieces(Rook) | pieces(Queen)) != 0) {
        return false;
    }
    const int knights = popcount(pieces(Knight));
    const int bishops = popcount(pieces(Bishop));
    if (knights + bishops <= 1) {
        return true;
    }
    if (knights == 0) {
        constexpr Bitboard LightSquares = 0x55aa55aa55aa55aaULL;
        const Bitboard bishopSquares = pieces(Bishop);
        return (bishopSquares & LightSquares) == 0 || (bishopSquares & ~LightSquares) == 0;
    }
    return false;
}

std::uint64_t Board::computeKey() const noexcept {
    std::uint64_t key = 0;
    for (int index = 0; index < 64; ++index) {
        const Piece piece = board_[static_cast<std::size_t>(index)];
        if (piece != Empty) {
            key ^= zobrist().piece[static_cast<std::size_t>(piece)][static_cast<std::size_t>(index)];
        }
    }
    key ^= zobrist().castling[static_cast<std::size_t>(castling_)];
    if (epSquare_ != SquareNone) {
        key ^= zobrist().epFile[static_cast<std::size_t>(fileOf(epSquare_))];
    }
    if (side_ == Black) {
        key ^= zobrist().side;
    }
    return key;
}

}
```

## `movegen.hpp`

```cpp
#pragma once

#include "board.hpp"
#include "types.hpp"

namespace yace::movegen {

int generatePseudoLegal(const Board& board, MoveList& list) noexcept;
int generateLegal(const Board& board, MoveList& list) noexcept;
int generateLegal(const Board& board, MoveList& list, bool inCheck) noexcept;
void filterLegal(const Board& board, MoveList& list, int start, bool inCheck) noexcept;
int generateCaptures(const Board& board, MoveList& list) noexcept;
bool hasLegalMove(const Board& board) noexcept;

}
```

## `movegen.cpp`

```cpp
#include "movegen.hpp"

namespace yace::movegen {

namespace {

void addPromotions(MoveList& list, Square from, Square to, bool capture) noexcept {
    const MoveFlag base = capture ? CapturePromoteKnight : PromoteKnight;
    list.add(Move::create(from, to, base));
    list.add(Move::create(from, to, static_cast<MoveFlag>(static_cast<int>(base) + 1)));
    list.add(Move::create(from, to, static_cast<MoveFlag>(static_cast<int>(base) + 2)));
    list.add(Move::create(from, to, static_cast<MoveFlag>(static_cast<int>(base) + 3)));
}

void generatePawnMoves(const Board& board, MoveList& list, bool capturesOnly) noexcept {
    const Color color = board.sideToMove();
    const Color enemy = opposite(color);
    const Bitboard pawns = board.pieces(color, Pawn);
    const Bitboard empty = ~board.occupied();
    const Bitboard enemies = board.pieces(enemy);
    const int direction = color == White ? 8 : -8;
    const int startRank = color == White ? 1 : 6;
    const int promotionRank = color == White ? 6 : 1;

    Bitboard remaining = pawns;
    while (remaining != 0) {
        const Square from = popLeastSignificantBit(remaining);
        const int fromRank = rankOf(from);
        const Square oneStep = static_cast<Square>(static_cast<int>(from) + direction);
        if (isValidSquare(oneStep) && (empty & squareBit(oneStep)) != 0) {
            if (fromRank == promotionRank) {
                addPromotions(list, from, oneStep, false);
            } else if (!capturesOnly) {
                list.add(Move::create(from, oneStep, QuietMove));
                if (fromRank == startRank) {
                    const Square twoStep = static_cast<Square>(static_cast<int>(from) + direction * 2);
                    if ((empty & squareBit(twoStep)) != 0) {
                        list.add(Move::create(from, twoStep, DoublePawnPush));
                    }
                }
            }
        }
        Bitboard attacks = pawnAttacks(color, from) & enemies;
        while (attacks != 0) {
            const Square to = popLeastSignificantBit(attacks);
            if (fromRank == promotionRank) {
                addPromotions(list, from, to, true);
            } else {
                list.add(Move::create(from, to, CaptureMove));
            }
        }
        const Square ep = board.epSquare();
        if (ep != SquareNone && (pawnAttacks(color, from) & squareBit(ep)) != 0) {
            const Square capturedPawnSquare = static_cast<Square>(static_cast<int>(ep) - direction);
            if ((board.pieces(enemy, Pawn) & squareBit(capturedPawnSquare)) != 0) {
                list.add(Move::create(from, ep, EnPassantCapture));
            }
        }
    }
}

void generateKnightMoves(const Board& board, MoveList& list, bool capturesOnly) noexcept {
    const Color color = board.sideToMove();
    const Bitboard own = board.pieces(color);
    const Bitboard enemies = board.pieces(opposite(color));
    Bitboard knights = board.pieces(color, Knight);
    while (knights != 0) {
        const Square from = popLeastSignificantBit(knights);
        Bitboard targets = knightAttacks(from) & ~own;
        if (capturesOnly) {
            targets &= enemies;
        }
        while (targets != 0) {
            const Square to = popLeastSignificantBit(targets);
            list.add(Move::create(from, to, (enemies & squareBit(to)) != 0 ? CaptureMove : QuietMove));
        }
    }
}

template<PieceType SliderType>
void generateSliderMoves(const Board& board, MoveList& list, bool capturesOnly) noexcept {
    const Color color = board.sideToMove();
    const Bitboard own = board.pieces(color);
    const Bitboard enemies = board.pieces(opposite(color));
    Bitboard pieces = board.pieces(color, SliderType);
    while (pieces != 0) {
        const Square from = popLeastSignificantBit(pieces);
        Bitboard targets = 0;
        if constexpr (SliderType == Bishop) {
            targets = bishopAttacks(from, board.occupied());
        } else if constexpr (SliderType == Rook) {
            targets = rookAttacks(from, board.occupied());
        } else {
            targets = queenAttacks(from, board.occupied());
        }
        targets &= ~own;
        if (capturesOnly) {
            targets &= enemies;
        }
        while (targets != 0) {
            const Square to = popLeastSignificantBit(targets);
            list.add(Move::create(from, to, (enemies & squareBit(to)) != 0 ? CaptureMove : QuietMove));
        }
    }
}

void generateKingMoves(const Board& board, MoveList& list, bool capturesOnly) noexcept {
    const Color color = board.sideToMove();
    const Bitboard own = board.pieces(color);
    const Bitboard enemies = board.pieces(opposite(color));
    const Square from = board.kingSquare(color);
    Bitboard targets = kingAttacks(from) & ~own;
    if (capturesOnly) {
        targets &= enemies;
    }
    while (targets != 0) {
        const Square to = popLeastSignificantBit(targets);
        list.add(Move::create(from, to, (enemies & squareBit(to)) != 0 ? CaptureMove : QuietMove));
    }
    if (capturesOnly) {
        return;
    }
    if ((board.castlingRights() & kingSideRight(color)) != 0) {
        const Square rookFrom = static_cast<Square>(relativeSquare(color, h1));
        const Square first = static_cast<Square>(relativeSquare(color, f1));
        const Square second = static_cast<Square>(relativeSquare(color, g1));
        if (board.pieceOn(rookFrom) == makePiece(color, Rook)
            && board.pieceOn(first) == Empty && board.pieceOn(second) == Empty) {
            list.add(Move::create(from, second, KingCastle));
        }
    }
    if ((board.castlingRights() & queenSideRight(color)) != 0) {
        const Square rookFrom = static_cast<Square>(relativeSquare(color, a1));
        const Square first = static_cast<Square>(relativeSquare(color, d1));
        const Square second = static_cast<Square>(relativeSquare(color, c1));
        const Square third = static_cast<Square>(relativeSquare(color, b1));
        if (board.pieceOn(rookFrom) == makePiece(color, Rook)
            && board.pieceOn(first) == Empty && board.pieceOn(second) == Empty
            && board.pieceOn(third) == Empty) {
            list.add(Move::create(from, second, QueenCastle));
        }
    }
}

}

int generatePseudoLegal(const Board& board, MoveList& list) noexcept {
    const int start = list.size;
    generatePawnMoves(board, list, false);
    generateKnightMoves(board, list, false);
    generateSliderMoves<Bishop>(board, list, false);
    generateSliderMoves<Rook>(board, list, false);
    generateSliderMoves<Queen>(board, list, false);
    generateKingMoves(board, list, false);
    return list.size - start;
}

int generateCaptures(const Board& board, MoveList& list) noexcept {
    const int start = list.size;
    generatePawnMoves(board, list, true);
    generateKnightMoves(board, list, true);
    generateSliderMoves<Bishop>(board, list, true);
    generateSliderMoves<Rook>(board, list, true);
    generateSliderMoves<Queen>(board, list, true);
    generateKingMoves(board, list, true);
    return list.size - start;
}

int generateLegal(const Board& board, MoveList& list) noexcept {
    return generateLegal(board, list, board.inCheck());
}

int generateLegal(const Board& board, MoveList& list, bool inCheck) noexcept {
    const int start = list.size;
    generatePseudoLegal(board, list);
    filterLegal(board, list, start, inCheck);
    return list.size - start;
}

void filterLegal(const Board& board, MoveList& list, int start, bool inCheck) noexcept {
    const Square king = board.kingSquare(board.sideToMove());
    const Bitboard sensitive = inCheck ? ~Bitboard{0}
        : queenAttacks(king, board.occupied()) | squareBit(king);
    int write = start;
    for (int read = start; read < list.size; ++read) {
        const Move move = list.moves[static_cast<std::size_t>(read)];
        const bool needsCheck = (sensitive & squareBit(move.from())) != 0
                             || move.flag() == EnPassantCapture;
        if (!needsCheck || board.isLegal(move)) {
            list.moves[static_cast<std::size_t>(write++)] = move;
        }
    }
    list.size = write;
}

bool hasLegalMove(const Board& board) noexcept {
    MoveList list;
    generatePseudoLegal(board, list);
    for (int index = 0; index < list.size; ++index) {
        if (board.isLegal(list.moves[static_cast<std::size_t>(index)])) {
            return true;
        }
    }
    return false;
}

}
```

## `nnue.hpp`

```cpp
#pragma once

#include "types.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <vector>

namespace yace {

class Board;

namespace nnue {

constexpr int InputSize = 768;
constexpr int HiddenSize = 640;
constexpr int InputBuckets = 5;
constexpr int OutputBuckets = 8;
constexpr int Qa = 255;
constexpr int Qb = 64;
constexpr int Scale = 400;
constexpr std::size_t NetworkSize = static_cast<std::size_t>(InputBuckets) * InputSize * HiddenSize * sizeof(std::int16_t)
                                   + HiddenSize * sizeof(std::int16_t)
                                   + OutputBuckets * 2 * HiddenSize * sizeof(std::int16_t)
                                   + OutputBuckets * sizeof(std::int16_t);

struct Network {
    std::array<std::int16_t, InputBuckets * InputSize * HiddenSize> featureWeights;
    std::array<std::int16_t, HiddenSize> featureBias;
    std::array<std::int16_t, OutputBuckets * HiddenSize * 2> outputWeights;
    std::array<std::int16_t, OutputBuckets> outputBias;
};

static_assert(sizeof(Network) == NetworkSize);

struct Feature {
    Piece piece;
    Square square;
};

struct Delta {
    std::array<Feature, 4> added{};
    std::array<Feature, 4> removed{};
    int addedCount = 0;
    int removedCount = 0;

    void addFeature(Piece piece, Square square) noexcept;
    void removeFeature(Piece piece, Square square) noexcept;
};

struct alignas(64) Accumulator {
    std::array<std::int16_t, HiddenSize> white{};
    std::array<std::int16_t, HiddenSize> black{};
    std::array<int, 2> kingBuckets{};
};

class State {
public:
    State() : stack_(MaxGamePly + 8) {}

    void refresh(const Board& board) noexcept;
    void push(const Board& board, const Delta& delta) noexcept;
    void pop() noexcept;
    void reset() noexcept;

    const Accumulator& current() const noexcept {
        return stack_[static_cast<std::size_t>(index_)];
    }

    int evaluate(const Board& board) const noexcept;

private:
    std::vector<Accumulator> stack_;
    int index_ = 0;
};

bool usesEmbeddedNetwork() noexcept;
int evaluateForBoard(const Board& board) noexcept;

}

}
```

## `nnue.cpp`

```cpp
#include "nnue.hpp"

#include "board.hpp"

#ifdef USE_EMBEDDED_NET
#include "incbin.h"
INCBIN(EmbeddedNet, "yace.nnue");
#endif

#if defined(__AVX2__)
#include <immintrin.h>
#endif

#include <algorithm>
#include <cassert>
#include <cstring>
#include <limits>
#include <utility>

namespace yace::nnue {

namespace {

constexpr std::array<int, 6> FallbackMaterial = {100, 320, 330, 500, 900, 0};

const Network& activeNetwork() noexcept {
#ifdef USE_EMBEDDED_NET
    return *reinterpret_cast<const Network*>(gEmbeddedNetData);
#else
    static const Network empty{};
    return empty;
#endif
}

const int16_t* featureRow(const Network& network, int index) noexcept {
    return network.featureWeights.data() + static_cast<std::size_t>(index) * HiddenSize;
}

int fallbackPieceSquare(PieceType type, Square square, Color color) noexcept {
    const int relativeRank = color == White ? rankOf(square) : 7 - rankOf(square);
    const int file = fileOf(square);
    const int distanceFromCenter = std::abs(file * 2 - 7) + std::abs(relativeRank * 2 - 7);
    int bonus = (14 - distanceFromCenter) * 2;
    if (type == Pawn) {
        bonus = relativeRank * 7 + (file >= 2 && file <= 5 ? 8 : 0);
    } else if (type == King) {
        bonus = relativeRank <= 1 ? 12 - std::abs(file * 2 - 6) : -relativeRank * 3;
    }
    return bonus;
}

int evaluateFallback(const Board& board) noexcept {
    int evaluation = 0;
    for (int index = 0; index < 64; ++index) {
        const Square square = static_cast<Square>(index);
        const Piece piece = board.pieceOn(square);
        if (piece == Empty) {
            continue;
        }
        const Color color = colorOf(piece);
        const PieceType type = typeOf(piece);
        const int sign = color == White ? 1 : -1;
        evaluation += sign * (FallbackMaterial[static_cast<int>(type)]
                              + fallbackPieceSquare(type, square, color));
    }
    evaluation += board.sideToMove() == White ? 12 : -12;
    return board.sideToMove() == White ? evaluation : -evaluation;
}

#if !defined(__AVX2__)
std::int64_t dotProductScalar(const std::int16_t* values, const std::int16_t* weights) noexcept {
    std::int64_t sum = 0;
    for (int index = 0; index < HiddenSize; ++index) {
        const std::int32_t value = std::clamp(static_cast<std::int32_t>(values[index]), 0, Qa);
        sum += static_cast<std::int64_t>(value * value) * weights[index];
    }
    return sum;
}
#endif

std::int64_t dotProduct(const std::int16_t* values, const std::int16_t* weights) noexcept {
#if defined(__AVX2__)
    const __m256i zero = _mm256_setzero_si256();
    const __m256i low = _mm256_setzero_si256();
    const __m256i high = _mm256_set1_epi16(Qa);
    __m256i sums = zero;
    for (int index = 0; index < HiddenSize; index += 16) {
        const __m256i accumulator = _mm256_loadu_si256(reinterpret_cast<const __m256i*>(values + index));
        const __m256i weightVector = _mm256_loadu_si256(reinterpret_cast<const __m256i*>(weights + index));
        const __m256i clamped = _mm256_min_epi16(_mm256_max_epi16(accumulator, low), high);
        const __m256i product = _mm256_mullo_epi16(clamped, weightVector);
        sums = _mm256_add_epi32(sums, _mm256_madd_epi16(product, clamped));
    }
    std::array<std::int32_t, 8> lanes{};
    _mm256_storeu_si256(reinterpret_cast<__m256i*>(lanes.data()), sums);
    std::int64_t total = 0;
    for (std::int32_t lane : lanes) {
        total += lane;
    }
    return total;
#else
    return dotProductScalar(values, weights);
#endif
}

void addRow(std::array<std::int16_t, HiddenSize>& accumulator, const std::int16_t* row) noexcept {
#if defined(__AVX2__)
    for (int index = 0; index < HiddenSize; index += 16) {
        __m256i value = _mm256_load_si256(reinterpret_cast<__m256i*>(accumulator.data() + index));
        const __m256i addition = _mm256_loadu_si256(reinterpret_cast<const __m256i*>(row + index));
        value = _mm256_adds_epi16(value, addition);
        _mm256_store_si256(reinterpret_cast<__m256i*>(accumulator.data() + index), value);
    }
#else
    for (int index = 0; index < HiddenSize; ++index) {
        const std::int32_t value = static_cast<std::int32_t>(accumulator[static_cast<std::size_t>(index)]) + row[index];
        accumulator[static_cast<std::size_t>(index)] = static_cast<std::int16_t>(
            std::clamp(value, static_cast<std::int32_t>(std::numeric_limits<std::int16_t>::min()),
                       static_cast<std::int32_t>(std::numeric_limits<std::int16_t>::max())));
    }
#endif
}

#if defined(__AVX2__)
void updateAccumulator(const std::int16_t* source, std::int16_t* target,
                       const std::int16_t* added, const std::int16_t* removed,
                       const std::int16_t* captured) noexcept {
    for (int index = 0; index < HiddenSize; index += 16) {
        __m256i value = _mm256_load_si256(reinterpret_cast<const __m256i*>(source + index));
        value = _mm256_adds_epi16(value, _mm256_loadu_si256(reinterpret_cast<const __m256i*>(added + index)));
        value = _mm256_subs_epi16(value, _mm256_loadu_si256(reinterpret_cast<const __m256i*>(removed + index)));
        if (captured) {
            value = _mm256_subs_epi16(value, _mm256_loadu_si256(reinterpret_cast<const __m256i*>(captured + index)));
        }
        _mm256_store_si256(reinterpret_cast<__m256i*>(target + index), value);
    }
}
#endif

void subtractRow(std::array<std::int16_t, HiddenSize>& accumulator, const std::int16_t* row) noexcept {
#if defined(__AVX2__)
    for (int index = 0; index < HiddenSize; index += 16) {
        __m256i value = _mm256_load_si256(reinterpret_cast<__m256i*>(accumulator.data() + index));
        const __m256i subtraction = _mm256_loadu_si256(reinterpret_cast<const __m256i*>(row + index));
        value = _mm256_subs_epi16(value, subtraction);
        _mm256_store_si256(reinterpret_cast<__m256i*>(accumulator.data() + index), value);
    }
#else
    for (int index = 0; index < HiddenSize; ++index) {
        const std::int32_t value = static_cast<std::int32_t>(accumulator[static_cast<std::size_t>(index)]) - row[index];
        accumulator[static_cast<std::size_t>(index)] = static_cast<std::int16_t>(
            std::clamp(value, static_cast<std::int32_t>(std::numeric_limits<std::int16_t>::min()),
                       static_cast<std::int32_t>(std::numeric_limits<std::int16_t>::max())));
    }
#endif
}

int kingBucket(const Board& board, Color perspective) noexcept {
    const Square king = board.kingSquare(perspective);
    const int rank = relativeRank(perspective, king);
    const int file = fileOf(king);
    const int inner = file >= 2 && file <= 5;
    const int bucket = rank >= 3 ? 4 : (rank == 0 ? 0 : 2) + inner;
    return bucket * 2 + (file >= 4);
}

const std::int16_t* weightsFor(Feature feature, Color perspective, int bucket) noexcept {
    const int mirror = (perspective == Black ? 56 : 0) ^ ((bucket & 1) ? 7 : 0);
    const int color = colorOf(feature.piece) == perspective ? 0 : 1;
    const int index = (bucket / 2) * InputSize + color * 384
                    + typeOf(feature.piece) * 64 + (feature.square ^ mirror);
    return featureRow(activeNetwork(), index);
}

using Layer = std::array<std::int16_t, HiddenSize>;

void rebuild(const Board& board, Color perspective, int bucket, Layer& target) noexcept {
    target = activeNetwork().featureBias;
    Bitboard pieces = board.occupied();
    while (pieces) {
        const Square square = popLeastSignificantBit(pieces);
        addRow(target, weightsFor({board.pieceOn(square), square}, perspective, bucket));
    }
}

void update(const Board& board, const Delta& delta, Color perspective,
            const Accumulator& source, Accumulator& target) noexcept {
    const int bucket = kingBucket(board, perspective);
    target.kingBuckets[perspective] = bucket;
    Layer& output = perspective == White ? target.white : target.black;
    if (bucket != source.kingBuckets[perspective]) {
        rebuild(board, perspective, bucket, output);
        return;
    }
    const Layer& input = perspective == White ? source.white : source.black;
#if defined(__AVX2__)
    if (delta.addedCount == 1 && (delta.removedCount == 1 || delta.removedCount == 2)) {
        updateAccumulator(input.data(), output.data(),
                          weightsFor(delta.added[0], perspective, bucket),
                          weightsFor(delta.removed[0], perspective, bucket),
                          delta.removedCount == 2 ? weightsFor(delta.removed[1], perspective, bucket) : nullptr);
        return;
    }
#endif
    output = input;
    for (int i = 0; i < delta.addedCount; ++i) {
        addRow(output, weightsFor(delta.added[i], perspective, bucket));
    }
    for (int i = 0; i < delta.removedCount; ++i) {
        subtractRow(output, weightsFor(delta.removed[i], perspective, bucket));
    }
}

}

bool usesEmbeddedNetwork() noexcept {
#ifdef USE_EMBEDDED_NET
    return gEmbeddedNetSize == (NetworkSize + 63) / 64 * 64;
#else
    return false;
#endif
}

void Delta::addFeature(Piece piece, Square square) noexcept {
    if (addedCount < static_cast<int>(added.size())) {
        added[static_cast<std::size_t>(addedCount++)] = {piece, square};
    }
}

void Delta::removeFeature(Piece piece, Square square) noexcept {
    if (removedCount < static_cast<int>(removed.size())) {
        removed[static_cast<std::size_t>(removedCount++)] = {piece, square};
    }
}

void State::refresh(const Board& board) noexcept {
    index_ = 0;
    if (!usesEmbeddedNetwork()) {
        return;
    }
    Accumulator& initial = stack_[0];
    for (Color side : {White, Black}) {
        initial.kingBuckets[side] = kingBucket(board, side);
        rebuild(board, side, initial.kingBuckets[side], side == White ? initial.white : initial.black);
    }
}

void State::push(const Board& board, const Delta& delta) noexcept {
    if (!usesEmbeddedNetwork() || index_ + 1 >= static_cast<int>(stack_.size())) {
        return;
    }
    const Accumulator& source = stack_[index_];
    Accumulator& target = stack_[++index_];
    if (delta.addedCount == 0 && delta.removedCount == 0) {
        target = source;
        return;
    }
    update(board, delta, White, source, target);
    update(board, delta, Black, source, target);
}

void State::pop() noexcept {
    if (index_ > 0) {
        --index_;
    }
}

void State::reset() noexcept {
    index_ = 0;
}

int State::evaluate(const Board& board) const noexcept {
    const Color sideToMove = board.sideToMove();
    if (!usesEmbeddedNetwork()) {
        return 0;
    }
    const Network& network = activeNetwork();
    const Accumulator& accumulator = current();
    const std::int16_t* us = sideToMove == White ? accumulator.white.data() : accumulator.black.data();
    const std::int16_t* them = sideToMove == White ? accumulator.black.data() : accumulator.white.data();
    const int bucket = (popcount(board.occupied()) - 2) / 4;
    const auto* weights = network.outputWeights.data() + bucket * 2 * HiddenSize;
    const std::int64_t raw = dotProduct(us, weights) + dotProduct(them, weights + HiddenSize);
    const std::int64_t biased = raw / Qa + network.outputBias[bucket];
    return static_cast<int>(biased * Scale / (Qa * Qb));
}

}

namespace yace::nnue {

int evaluateForBoard(const Board& board) noexcept {
    if (!usesEmbeddedNetwork()) {
        return evaluateFallback(board);
    }
    return board.nnueState().evaluate(board);
}

}
```

## `search.hpp`

```cpp
#pragma once

#include "board.hpp"
#include "types.hpp"

#include <atomic>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <string>
#include <vector>

namespace yace {

struct SearchLimits {
    int depth = MaxSearchPly;
    std::uint64_t nodes = 0;
    std::int64_t movetimeMilliseconds = 0;
    std::int64_t whiteTimeMilliseconds = 0;
    std::int64_t blackTimeMilliseconds = 0;
    std::int64_t whiteIncrementMilliseconds = 0;
    std::int64_t blackIncrementMilliseconds = 0;
    int movesToGo = 0;
    bool infinite = false;
    bool ponder = false;
};

struct Continuation {
    std::uint64_t position = 0;
    Move move = Move::none();
};

using Plan = std::array<Continuation, 3>;

struct SearchSettings {
    int threads = 1;
    int hashMegabytes = 128;
    int contempt = 15;
    int aggression = 240;
    int sacrificeBias = 240;
    int evalScale = 625;
    bool planRerank = true;
    Plan plan{};
    bool ownBook = true;
    int bookDepth = 20;
    int bookVariety = 25;
    std::string opening = "Auto";
    std::string defense = "Auto";
    std::string thinkMode = "Auto";
    int thinkDepth = 0;
    int thinkTime = 0;
};

struct SearchResult {
    Move bestMove = Move::none();
    int score = 0;
    int depth = 0;
    std::uint64_t nodes = 0;
    bool completed = false;
    Plan nextPlan{};
};

struct TranspositionEntry {
    std::atomic<std::uint64_t> key{0};
    std::atomic<std::uint64_t> data{0};
};

static_assert(sizeof(TranspositionEntry) == 16);

struct TranspositionBucket {
    TranspositionEntry first;
    TranspositionEntry second;
};

static_assert(sizeof(TranspositionBucket) == 32);

struct TranspositionProbe {
    bool hit = false;
    int score = 0;
    int depth = 0;
    int bound = 0;
    int generation = 0;
    Move move = Move::none();
};

class TranspositionTable {
public:
    TranspositionTable();

    void resize(std::size_t megabytes);
    void clear();
    void newSearch();
    [[nodiscard]] TranspositionProbe probe(std::uint64_t key) const;
    void store(std::uint64_t key, Move move, int score, int depth, int bound);
    [[nodiscard]] int hashfull() const;

private:
    std::unique_ptr<TranspositionBucket[]> buckets_;
    std::size_t count_ = 0;
    std::size_t mask_ = 0;
    std::uint8_t generation_ = 0;
};

class SearchManager {
public:
    SearchManager();

    SearchResult search(const Board& root, const SearchLimits& limits, const SearchSettings& settings);
    void stop() noexcept;
    void clearTable();
    void resizeTable(std::size_t megabytes);
    void setInfoSink(std::function<void(const std::string&)> sink);
    [[nodiscard]] std::uint64_t nodes() const noexcept;

private:
    friend class SearchWorker;

    bool shouldStop() noexcept;
    void addNodes(std::uint64_t count) noexcept;
    void publish(const std::string& text);
    void prepareTiming(const Board& root, const SearchLimits& limits, double timeScale, int timeCapMs);

    TranspositionTable table_;
    std::atomic<bool> stop_{false};
    std::atomic<std::uint64_t> nodes_{0};
    std::function<void(const std::string&)> infoSink_;
    SearchLimits limits_{};
    std::chrono::steady_clock::time_point startTime_{};
    std::chrono::steady_clock::time_point softDeadline_{};
    std::chrono::steady_clock::time_point hardDeadline_{};
    bool softDeadlineActive_ = false;
    bool hardDeadlineActive_ = false;
    int hashMegabytes_ = 128;
};

}
```

## `search.cpp`

```cpp
#include "search.hpp"

#include "movegen.hpp"
#include "nnue.hpp"

#include <algorithm>
#include <array>
#include <cctype>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <iomanip>
#include <limits>
#include <sstream>
#include <string>
#include <thread>
#include <utility>

namespace yace {

namespace {

constexpr int BoundUpper = 1;
constexpr int BoundLower = 2;
constexpr int BoundExact = 3;
constexpr int MaxHistory = 16384;


std::int16_t narrowScore(int value) noexcept {
    return static_cast<std::int16_t>(std::clamp(value, -32000, 32000));
}

std::uint64_t packEntryData(Move move, int score, int depth, int bound, int generation,
                            std::uint64_t key) noexcept {
    std::uint64_t data = move.raw();
    data |= static_cast<std::uint64_t>(static_cast<std::uint16_t>(narrowScore(score))) << 16;
    data |= static_cast<std::uint64_t>(std::clamp(depth, 0, 255)) << 32;
    data |= static_cast<std::uint64_t>(std::clamp(bound, 0, 3)) << 40;
    data |= static_cast<std::uint64_t>(generation & 63) << 42;
    data |= (key & 0xffff) << 48;
    return data;
}

int unpackScore(std::uint64_t data) noexcept {
    return static_cast<std::int16_t>((data >> 16) & 0xffff);
}

int unpackDepth(std::uint64_t data) noexcept {
    return static_cast<int>((data >> 32) & 0xff);
}

int unpackBound(std::uint64_t data) noexcept {
    return static_cast<int>((data >> 40) & 3);
}

int unpackGeneration(std::uint64_t data) noexcept {
    return static_cast<int>((data >> 42) & 63);
}

std::uint64_t unpackFingerprint(std::uint64_t data) noexcept {
    return data >> 48;
}

std::string scoreText(int score) {
    if (score >= MateBound) {
        return "mate " + std::to_string((MateScore - score + 1) / 2);
    }
    if (score <= -MateBound) {
        return "mate " + std::to_string(-(MateScore + score + 1) / 2);
    }
    return "cp " + std::to_string(score);
}

void sortScored(std::array<ScoredMove, MaxMoves>& moves, int count) noexcept {
    for (int index = 1; index < count; ++index) {
        const ScoredMove key = moves[static_cast<std::size_t>(index)];
        int position = index - 1;
        while (position >= 0 && moves[static_cast<std::size_t>(position)].score < key.score) {
            moves[static_cast<std::size_t>(position + 1)] = moves[static_cast<std::size_t>(position)];
            --position;
        }
        moves[static_cast<std::size_t>(position + 1)] = key;
    }
}

struct QMove {
    Move move;
    int score;
    PieceType victim;
    bool check;
};

void sortQMoves(std::array<QMove, MaxMoves>& moves, int count) noexcept {
    for (int index = 1; index < count; ++index) {
        const QMove key = moves[static_cast<std::size_t>(index)];
        int position = index - 1;
        while (position >= 0 && moves[static_cast<std::size_t>(position)].score < key.score) {
            moves[static_cast<std::size_t>(position + 1)] = moves[static_cast<std::size_t>(position)];
            --position;
        }
        moves[static_cast<std::size_t>(position + 1)] = key;
    }
}

const std::array<std::array<int, 64>, 64>& lmrTable() noexcept {
    static const std::array<std::array<int, 64>, 64> table = []() {
        std::array<std::array<int, 64>, 64> result{};
        for (int depth = 1; depth < 64; ++depth) {
            for (int played = 1; played < 64; ++played) {
                const double value = 1.0 + std::log(static_cast<double>(depth))
                                   * std::log(static_cast<double>(played)) / 2.1;
                result[static_cast<std::size_t>(depth)][static_cast<std::size_t>(played)] =
                    static_cast<int>(value);
            }
        }
        return result;
    }();
    return table;
}

struct ThinkProfile {
    const char* name;
    double timeScale;
    int maxDepth;
    int maxTimeMilliseconds;
};

ThinkProfile resolveThinkProfile(const std::string& requested) {
    std::string lowered;
    lowered.reserve(requested.size());
    for (const char character : requested) {
        lowered.push_back(static_cast<char>(std::tolower(static_cast<unsigned char>(character))));
    }
    if (lowered == "instant") {
        return {"Instant", 0.10, 6, 250};
    }
    if (lowered == "fast") {
        return {"Fast", 0.35, 12, 1200};
    }
    if (lowered == "balanced") {
        return {"Balanced", 1.0, 0, 0};
    }
    if (lowered == "deep") {
        return {"Deep", 2.0, 0, 0};
    }
    if (lowered == "maximum") {
        return {"Maximum", 4.0, 0, 0};
    }
    return {"Auto", 1.0, 0, 0};
}

int combineCap(int first, int second) noexcept {
    if (first <= 0) {
        return second > 0 ? second : 0;
    }
    if (second <= 0) {
        return first;
    }
    return std::min(first, second);
}

}

TranspositionTable::TranspositionTable() {
    resize(1);
}

void TranspositionTable::resize(std::size_t megabytes) {
    const std::size_t bytes = std::max<std::size_t>(1, megabytes) * 1024 * 1024;
    std::size_t requested = std::max<std::size_t>(1, bytes / sizeof(TranspositionBucket));
    std::size_t count = 1;
    while (count <= requested / 2 && count < (std::size_t{1} << 26)) {
        count <<= 1;
    }
    count_ = count;
    mask_ = count_ - 1;
    buckets_ = std::make_unique<TranspositionBucket[]>(count_);
    generation_ = 0;
}

void TranspositionTable::clear() {
    for (std::size_t index = 0; index < count_; ++index) {
        buckets_[index].first.key.store(0, std::memory_order_relaxed);
        buckets_[index].first.data.store(0, std::memory_order_relaxed);
        buckets_[index].second.key.store(0, std::memory_order_relaxed);
        buckets_[index].second.data.store(0, std::memory_order_relaxed);
    }
    generation_ = 0;
}

void TranspositionTable::newSearch() {
    generation_ = static_cast<std::uint8_t>((generation_ + 1) & 63);
}

TranspositionProbe TranspositionTable::probe(std::uint64_t key) const {
    TranspositionProbe result;
    if (count_ == 0) {
        return result;
    }
    const TranspositionBucket& bucket = buckets_[key & mask_];
    const TranspositionEntry* candidates[2] = {&bucket.first, &bucket.second};
    for (const TranspositionEntry* candidate : candidates) {
        const std::uint64_t storedKey = candidate->key.load(std::memory_order_relaxed);
        if (storedKey == 0 || storedKey != key) {
            continue;
        }
        const std::uint64_t data = candidate->data.load(std::memory_order_relaxed);
        if (unpackFingerprint(data) != (key & 0xffff)) {
            continue;
        }
        result.hit = true;
        result.move = Move(static_cast<std::uint16_t>(data & 0xffff));
        result.score = unpackScore(data);
        result.depth = unpackDepth(data);
        result.bound = unpackBound(data);
        result.generation = unpackGeneration(data);
        return result;
    }
    return result;
}

void TranspositionTable::store(std::uint64_t key, Move move, int score, int depth, int bound) {
    if (count_ == 0) {
        return;
    }
    TranspositionBucket& bucket = buckets_[key & mask_];
    TranspositionEntry* target = nullptr;
    std::uint64_t targetOldData = 0;
    TranspositionEntry* candidates[2] = {&bucket.first, &bucket.second};
    for (TranspositionEntry* candidate : candidates) {
        if (candidate->key.load(std::memory_order_relaxed) == key) {
            target = candidate;
            targetOldData = candidate->data.load(std::memory_order_relaxed);
            break;
        }
    }
    if (target == nullptr) {
        const std::uint64_t firstData = bucket.first.data.load(std::memory_order_relaxed);
        const std::uint64_t secondData = bucket.second.data.load(std::memory_order_relaxed);
        const bool firstValid = bucket.first.key.load(std::memory_order_relaxed) != 0;
        const bool secondValid = bucket.second.key.load(std::memory_order_relaxed) != 0;
        const int firstKeep = (firstValid ? unpackDepth(firstData) : -1)
                            + (firstValid && unpackGeneration(firstData) == generation_ ? 10000 : 0);
        const int secondKeep = (secondValid ? unpackDepth(secondData) : -1)
                             + (secondValid && unpackGeneration(secondData) == generation_ ? 10000 : 0);
        target = firstKeep <= secondKeep ? &bucket.first : &bucket.second;
        targetOldData = target == &bucket.first ? firstData : secondData;
    } else if (depth < unpackDepth(targetOldData) - 2) {
        return;
    }
    Move storedMove = move;
    if (storedMove.isNone() && target->key.load(std::memory_order_relaxed) == key
        && unpackFingerprint(targetOldData) == (key & 0xffff)) {
        storedMove = Move(static_cast<std::uint16_t>(targetOldData & 0xffff));
    }
    const std::uint64_t data = packEntryData(storedMove, score, depth, bound, generation_, key);
    target->data.store(data, std::memory_order_relaxed);
    target->key.store(key, std::memory_order_relaxed);
}

int TranspositionTable::hashfull() const {
    if (count_ == 0) {
        return 0;
    }
    const std::size_t sample = std::min<std::size_t>(count_, 1000);
    int occupied = 0;
    for (std::size_t index = 0; index < sample; ++index) {
        const TranspositionBucket& bucket = buckets_[index];
        if (bucket.first.key.load(std::memory_order_relaxed) != 0) {
            ++occupied;
        }
        if (bucket.second.key.load(std::memory_order_relaxed) != 0) {
            ++occupied;
        }
    }
    return occupied * 1000 / static_cast<int>(sample * 2);
}

class SearchWorker {
public:
    SearchWorker(SearchManager& manager, const Board& root, const SearchSettings& settings,
                 const SearchLimits& limits, int id, bool main)
        : manager_(manager),
          board_(root),
          settings_(settings),
          limits_(limits),
          id_(id),
          main_(main),
          rootColor_(root.sideToMove()),
          rootMaterial_(root.materialDifference(rootColor_)),
          rootHadQueen_(root.hasQueen(root.sideToMove())) {
        if (settings_.aggression || settings_.sacrificeBias || settings_.contempt) {
            const auto context = static_cast<std::uint64_t>(rootMaterial_ + 65536) * 4
                               + rootColor_ * 2 + rootHadQueen_;
            rootSalt_ = context * 0xD6E8FEB86659FD93ULL;
        }
        history_.fill({});
        captureHistory_.fill({});
        killers_.fill(std::array<Move, 2>{Move::none(), Move::none()});
        counterMoves_.fill({});
        continuationHistory_.fill(0);
        rootMoves_.fill(Move::none());
        moveStack_.fill(Move::none());
        staticEvaluations_.fill(NoScore);
        rootPv_.fill(Move::none());
        pvLength_.fill(0);
        for (auto& line : pvTable_) {
            line.fill(Move::none());
        }
    }

    SearchResult run();

private:
    int negamax(int depth, int alpha, int beta, int ply, bool isPv, bool cutNode);
    int quiescence(int alpha, int beta, int ply, int qdepth = 0);
    int rootSearch(int depth, int alpha, int beta);
    int evaluate();
    int mopUpBonus() const;
    int strategicScore(Move move);
    Move chooseRootMove();
    int verifyMove(Move move, int depth);
    Plan nextPlan();
    bool offersMaterial(Move move);
    int aggressiveBonus(int evaluationFromRoot);
    int kingDangerForRoot() const;
    int pawnStormForRoot() const;
    int openLineBonusForRoot() const;

    int effectiveContempt() const;
    int drawValue() const;
    std::uint64_t ttKey() const;
    int probeScore(TranspositionProbe entry, int ply) const;
    int searchDepthLimit() const;
    bool targetInEnemyKingZone(Move move, Color mover) const;
    bool seeAtLeast(Move move, int threshold) const;
    int seeValue(Move move) const;
    Bitboard attackersTo(Square square, Color color, Bitboard occupancy, Bitboard ignored) const;
    int leastValuableAttacker(Bitboard attackers, Color color, Square& square, PieceType& type) const;
    void scoreMoves(std::array<ScoredMove, MaxMoves>& moves, int& count, Move ttMove, int ply, bool inCheck);
    void updateQuietHistory(Color side, Move move, int bonus);
    void updateCaptureHistory(Color side, Move move, PieceType captured, int bonus);
    int& continuationEntry(Piece piece, Square to, Piece previousPiece, Square previousTo);
    void updateContinuation(Piece piece, Square to, Piece previousPiece, Square previousTo, int bonus);
    void checkLimits();
    void reportIteration(int depth, int score, int elapsedMilliseconds, bool mainWorker);
    void buildPrincipalVariation(Move bestMove);
    void orderRootMoves(Move ttMove);
    void addNode();

    SearchManager& manager_;
    Board board_;
    SearchSettings settings_;
    SearchLimits limits_;
    int id_ = 0;
    bool main_ = false;
    Color rootColor_ = White;
    int rootMaterial_ = 0;
    bool rootHadQueen_ = false;
    std::uint64_t rootSalt_ = 0;

    std::uint64_t localNodes_ = 0;
    int selectiveDepth_ = 0;
    int completedDepth_ = 0;
    int bestScore_ = -Infinity;
    Move bestMove_ = Move::none();
    Move currentBestMove_ = Move::none();
    bool stopped_ = false;

    std::array<Move, MaxMoves> rootMoves_{};
    int rootCount_ = 0;
    std::array<int, MaxMoves> rootScores_{};
    std::array<Move, MaxMoves> completedMoves_{};
    std::array<int, MaxMoves> completedScores_{};
    int completedCount_ = 0;

    std::array<std::array<std::array<int, 64>, 64>, 2> history_{};
    std::array<std::array<std::array<int, 6>, 64>, 2> captureHistory_{};
    std::array<std::array<Move, 2>, MaxSearchPly + 8> killers_{};
    std::array<std::array<std::array<Move, 64>, 64>, 2> counterMoves_{};
    std::array<int, 12 * 64 * 12 * 64> continuationHistory_{};
    std::array<Move, MaxSearchPly + 8> moveStack_{};
    std::array<int, MaxSearchPly + 8> staticEvaluations_{};
    std::array<std::array<Move, MaxPvLength>, MaxPvLength> pvTable_{};
    std::array<int, MaxPvLength> pvLength_{};
    std::array<Move, MaxPvLength> rootPv_{};
    int rootPvLength_ = 0;
};

void SearchWorker::addNode() {
    ++localNodes_;
    if ((localNodes_ & 1023) == 0) {
        manager_.addNodes(1024);
        if (manager_.shouldStop()) {
            stopped_ = true;
        }
    }
}

void SearchWorker::checkLimits() {
    if (manager_.stop_.load(std::memory_order_relaxed)) {
        stopped_ = true;
    }
}

int SearchWorker::searchDepthLimit() const {
    return std::clamp(limits_.depth, 1, MaxSearchPly - 8);
}

void SearchWorker::orderRootMoves(Move ttMove) {
    std::array<ScoredMove, MaxMoves> scored{};
    for (int index = 0; index < rootCount_; ++index) {
        const Move move = rootMoves_[static_cast<std::size_t>(index)];
        int score = 0;
        if (move == bestMove_) {
            score = 2'000'000;
        } else if (move == ttMove) {
            score = 1'000'000;
        } else if (move.isCapture()) {
            const Piece victim = board_.pieceOn(move.to());
            score = 500'000 + (victim == Empty ? 100 : pieceValue(typeOf(victim)));
        } else if (move.isPromotion()) {
            score = 600'000 + pieceValue(move.promotionType());
        } else {
            score = history_[static_cast<std::size_t>(rootColor_)][move.from()][move.to()];
            if (targetInEnemyKingZone(move, rootColor_)) {
                score += 2'000;
            }
            if (settings_.aggression >= 180 && board_.givesCheck(move)) {
                score += 10'000;
            }
        }
        scored[static_cast<std::size_t>(index)] = {move, score};
    }
    sortScored(scored, rootCount_);
    for (int index = 0; index < rootCount_; ++index) {
        rootMoves_[static_cast<std::size_t>(index)] = scored[static_cast<std::size_t>(index)].move;
    }
}

void SearchWorker::updateQuietHistory(Color side, Move move, int bonus) {
    int& entry = history_[static_cast<std::size_t>(side)][move.from()][move.to()];
    entry += bonus - entry * std::abs(bonus) / MaxHistory;
    entry = std::clamp(entry, -MaxHistory, MaxHistory);
}

void SearchWorker::updateCaptureHistory(Color side, Move move, PieceType captured, int bonus) {
    int& entry = captureHistory_[static_cast<std::size_t>(side)][move.to()][static_cast<std::size_t>(captured)];
    entry += bonus - entry * std::abs(bonus) / MaxHistory;
    entry = std::clamp(entry, -MaxHistory, MaxHistory);
}

int& SearchWorker::continuationEntry(Piece piece, Square to, Piece previousPiece, Square previousTo) {
    const std::size_t index = ((static_cast<std::size_t>(piece) * 64 + static_cast<std::size_t>(to)) * 12
                             + static_cast<std::size_t>(previousPiece)) * 64
                            + static_cast<std::size_t>(previousTo);
    return continuationHistory_[index];
}

void SearchWorker::updateContinuation(Piece piece, Square to, Piece previousPiece, Square previousTo, int bonus) {
    if (!isPiece(piece) || !isPiece(previousPiece)) {
        return;
    }
    int& entry = continuationEntry(piece, to, previousPiece, previousTo);
    entry += bonus - entry * std::abs(bonus) / MaxHistory;
    entry = std::clamp(entry, -MaxHistory, MaxHistory);
}

void SearchWorker::reportIteration(int depth, int score, int elapsedMilliseconds, bool mainWorker) {
    if (!mainWorker) {
        return;
    }
    const std::uint64_t nodes = std::max<std::uint64_t>(1, manager_.nodes() + (localNodes_ & 1023));
    const std::uint64_t nps = nodes * 1000 / static_cast<std::uint64_t>(std::max(1, elapsedMilliseconds));
    std::ostringstream stream;
    stream << "info depth " << depth
           << " seldepth " << std::max(depth, selectiveDepth_)
           << " score " << scoreText(score)
           << " nodes " << nodes
           << " nps " << nps
           << " hashfull " << manager_.table_.hashfull()
           << " time " << elapsedMilliseconds
           << " pv";
    for (int index = 0; index < pvLength_[0]; ++index) {
        const Move move = pvTable_[0][static_cast<std::size_t>(index)];
        if (move.isNone()) {
            break;
        }
        stream << ' ' << moveName(move);
    }
    manager_.publish(stream.str());
}

void SearchWorker::buildPrincipalVariation(Move bestMove) {
    pvTable_[0][0] = bestMove;
    pvLength_[0] = std::max(1, rootPvLength_);
    for (int index = 0; index < rootPvLength_; ++index) {
        pvTable_[0][static_cast<std::size_t>(index)] = rootPv_[static_cast<std::size_t>(index)];
    }
    pvTable_[0][0] = bestMove;
}

SearchResult SearchWorker::run() {
    MoveList legal;
    movegen::generateLegal(board_, legal);
    rootCount_ = legal.size;
    for (int index = 0; index < rootCount_; ++index) {
        rootMoves_[static_cast<std::size_t>(index)] = legal.moves[static_cast<std::size_t>(index)];
    }
    if (rootCount_ == 0) {
        SearchResult result;
        result.score = board_.inCheck() ? matedDistance(0) : -effectiveContempt();
        result.completed = true;
        result.nodes = manager_.nodes();
        if (main_) {
            manager_.stop_.store(true, std::memory_order_relaxed);
        }
        return result;
    }
    if (id_ > 0 && rootCount_ > 1) {
        std::rotate(rootMoves_.begin(), rootMoves_.begin() + (id_ % rootCount_), rootMoves_.begin() + rootCount_);
    }
    orderRootMoves(manager_.table_.probe(ttKey()).move);
    bestMove_ = rootMoves_[0];
    currentBestMove_ = bestMove_;

    const int maxDepth = searchDepthLimit();
    int previousScore = 0;
    int lastMateScore = 0;
    for (int depth = 1; depth <= maxDepth; ++depth) {
        if (manager_.stop_.load(std::memory_order_relaxed) || stopped_) {
            break;
        }
        orderRootMoves(manager_.table_.probe(ttKey()).move);
        int alpha = -Infinity;
        int beta = Infinity;
        int window = 18;
        if (depth >= 4) {
            alpha = std::max(-Infinity, previousScore - window);
            beta = std::min(Infinity, previousScore + window);
        }
        int score = 0;
        int aspirationFailures = 0;
        while (true) {
            score = rootSearch(depth, alpha, beta);
            if (stopped_ || manager_.stop_.load(std::memory_order_relaxed)) {
                break;
            }
            if (score <= alpha) {
                beta = (alpha + beta) / 2;
                alpha = std::max(-Infinity, score - window);
                window = std::min(400, window * 2);
                ++aspirationFailures;
            } else if (score >= beta) {
                beta = std::min(Infinity, score + window);
                window = std::min(400, window * 2);
                ++aspirationFailures;
            } else {
                break;
            }
            if (aspirationFailures > 8) {
                alpha = -Infinity;
                beta = Infinity;
            }
        }
        if (stopped_ || manager_.stop_.load(std::memory_order_relaxed)) {
            break;
        }
        previousScore = score;
        bestScore_ = score;
        bestMove_ = currentBestMove_;
        completedDepth_ = depth;
        completedCount_ = rootCount_;
        for (int index = 0; index < rootCount_; ++index) {
            completedMoves_[static_cast<std::size_t>(index)] = rootMoves_[static_cast<std::size_t>(index)];
            completedScores_[static_cast<std::size_t>(index)] = rootScores_[static_cast<std::size_t>(index)];
        }
        if (main_) {
            manager_.table_.store(ttKey(), bestMove_, scoreToTt(score, 0), depth, BoundExact);
        }
        buildPrincipalVariation(bestMove_);
        const auto elapsed = std::chrono::duration_cast<std::chrono::milliseconds>(
            std::chrono::steady_clock::now() - manager_.startTime_).count();
        reportIteration(depth, score, static_cast<int>(elapsed), main_);
        if (main_ && manager_.softDeadlineActive_ && std::chrono::steady_clock::now() >= manager_.softDeadline_) {
            break;
        }
        if (!limits_.infinite && std::abs(score) >= MateBound) {
            const int matePlies = MateScore - std::abs(score);
            if (score == lastMateScore && depth > matePlies) {
                break;
            }
            lastMateScore = score;
        } else {
            lastMateScore = 0;
        }
    }
    const Move selected = chooseRootMove();
    if (main_) {
        manager_.addNodes(localNodes_ & 1023);
        manager_.stop_.store(true, std::memory_order_relaxed);
    }
    SearchResult result;
    result.bestMove = selected;
    result.score = bestScore_ == -Infinity ? 0 : bestScore_;
    result.depth = completedDepth_;
    result.nodes = manager_.nodes();
    result.completed = completedDepth_ > 0;
    if (result.completed && settings_.planRerank) {
        result.nextPlan = nextPlan();
    }
    return result;
}

int SearchWorker::effectiveContempt() const {
    const int scale = std::clamp((board_.phase() - 4) * 100 / 20, 0, 100);
    return std::max(0, settings_.contempt) * scale / 100;
}

int SearchWorker::drawValue() const {
    const int contempt = effectiveContempt();
    return board_.sideToMove() == rootColor_ ? -contempt : contempt;
}

std::uint64_t SearchWorker::ttKey() const {
    const int clock = board_.halfmoveClock();
    if (clock < 14) {
        return board_.key() ^ rootSalt_;
    }
    const std::uint64_t bucket = static_cast<std::uint64_t>((clock - 14) / 8 + 1);
    return board_.key() ^ rootSalt_ ^ (bucket * 0x9E3779B97F4A7C15ULL);
}

int SearchWorker::probeScore(TranspositionProbe entry, int ply) const {
    int score = scoreFromTt(entry.score, ply);
    const int remaining = std::max(0, 100 - board_.halfmoveClock());
    if (score >= MateBound && MateScore - score > remaining) {
        return MateBound - 1;
    }
    if (score <= -MateBound && MateScore + score > remaining) {
        return -MateBound + 1;
    }
    return score;
}

int SearchWorker::mopUpBonus() const {
    const int difference = board_.material(White) - board_.material(Black);
    if (std::abs(difference) < 400) {
        return 0;
    }
    const Color strong = difference > 0 ? White : Black;
    const Color weak = opposite(strong);
    if (board_.pieces(strong, Pawn) != 0 || board_.pieces(weak, Pawn) != 0
        || board_.material(weak) > 400) {
        return 0;
    }
    const Square weakKing = board_.kingSquare(weak);
    const Square strongKing = board_.kingSquare(strong);
    const int edgeDistance = std::abs(fileOf(weakKing) * 2 - 7)
                           + std::abs(rankOf(weakKing) * 2 - 7);
    const int kingDistance = distanceBetween(strongKing, weakKing);
    const int bonus = std::clamp(edgeDistance * 8 + (14 - kingDistance) * 6, 0, 180);
    return strong == White ? bonus : -bonus;
}

int SearchWorker::evaluate() {
    int evaluation = nnue::evaluateForBoard(board_);
    if (nnue::usesEmbeddedNetwork()) {
        evaluation = evaluation * (700 + board_.totalMaterial() / 32) / 1024;
        evaluation = evaluation * settings_.evalScale / 1000;
    }
    evaluation += 9;
    int whiteEvaluation = board_.sideToMove() == White ? evaluation : -evaluation;
    whiteEvaluation += mopUpBonus();
    const int rootEvaluation = rootColor_ == White ? whiteEvaluation : -whiteEvaluation;
    const int bonus = aggressiveBonus(rootEvaluation);
    const int adjustedWhite = whiteEvaluation + (rootColor_ == White ? bonus : -bonus);
    const int result = board_.sideToMove() == White ? adjustedWhite : -adjustedWhite;
    return std::clamp(result, -MateBound + 1, MateBound - 1);
}

int SearchWorker::strategicScore(Move move) {
    const Color us = rootColor_;
    const Color them = opposite(us);
    const PieceType movedType = typeOf(board_.pieceOn(move.from()));
    const Move ownPrevious = board_.previousMove(2);
    const int initialDanger = settings_.aggression ? kingDangerForRoot() : 0;
    board_.makeMove(move);
    int score = 0;
    const Bitboard ownPawns = board_.pieces(us, Pawn);
    const Bitboard enemyPawns = board_.pieces(them, Pawn);
    const Bitboard ownRooks = board_.pieces(us, Rook);
    const Bitboard queenside = fileBitboard(0) | fileBitboard(1) | fileBitboard(2);
    Bitboard rooks = ownRooks;
    while (rooks != 0) {
        const Square rook = popLeastSignificantBit(rooks);
        const Bitboard file = fileBitboard(fileOf(rook));
        if ((file & ownPawns) == 0) {
            score += (file & enemyPawns) == 0 ? 24 : 14;
        }
        const int relativeRank = us == White ? rankOf(rook) : 7 - rankOf(rook);
        if (relativeRank == 6) {
            score += 20;
        } else if (relativeRank == 3 || relativeRank == 4) {
            score += 5;
        }
    }
    if (movedType == Pawn) {
        const int fromFile = fileOf(move.from());
        const int toFile = fileOf(move.to());
        for (int file : {fromFile, toFile}) {
            const Bitboard mask = fileBitboard(file);
            if ((mask & ownPawns) == 0 && (mask & ownRooks) != 0) {
                score += 22;
                break;
            }
        }
        const Bitboard attacks = pawnAttacks(us, move.to());
        if ((attacks & enemyPawns) != 0) {
            score += 12;
        }
        if ((attacks & enemyPawns & queenside) != 0) {
            score += 8;
        }
        const int relativeRank = us == White ? rankOf(move.to()) : 7 - rankOf(move.to());
        if (relativeRank >= 3 && (passedPawnSpan(us, move.to()) & enemyPawns) == 0) {
            score += 8;
        }
    } else if (movedType == Knight || movedType == Bishop) {
        const Square target = us == White ? b7 : b2;
        if (board_.isSquareAttacked(target, us)) {
            score += 7;
        }
    }
    if (ownPrevious != Move::none() && move.isQuiet()) {
        if (ownPrevious.from() == move.to() && ownPrevious.to() == move.from()) {
            score -= 35;
        } else if (ownPrevious.to() == move.from()) {
            score -= 8;
        }
    }
    if (settings_.aggression) {
        const int pressure = kingDangerForRoot() - initialDanger;
        score += std::clamp(pressure, -40, 40) * settings_.aggression / 200;
    }
    board_.unmakeMove();
    return score;
}

Plan SearchWorker::nextPlan() {
    Plan plan{};
    if (pvLength_[0] < 3 || std::abs(bestScore_) >= MateBound) {
        return plan;
    }
    const auto& previous = settings_.plan;
    const bool continuing = previous[0].position == board_.key() && previous[0].move == pvTable_[0][0];
    int made = 0;
    for (int i = 0; i < static_cast<int>(plan.size()) && made + 2 < pvLength_[0]; ++i) {
        board_.makeMove(pvTable_[0][made++]);
        board_.makeMove(pvTable_[0][made++]);
        plan[i] = {board_.key(), pvTable_[0][made]};
        if (continuing && i + 1 < static_cast<int>(previous.size())
            && previous[i + 1].position == board_.key()) {
            plan[i] = previous[i + 1];
            if (plan[i].move != pvTable_[0][made]) {
                break;
            }
        }
    }
    for (int i = 0; i < made; ++i) {
        board_.unmakeMove();
    }
    return plan;
}

bool SearchWorker::offersMaterial(Move move) {
    if (move.isCastle() || move.isPromotion() || seeValue(move) >= 0) {
        return false;
    }
    board_.makeMove(move);
    MoveList replies;
    movegen::generateCaptures(board_, replies);
    movegen::filterLegal(board_, replies, 0, board_.inCheck());
    bool offered = false;
    for (int i = 0; i < replies.size; ++i) {
        const Move reply = replies.moves[i];
        if (reply.to() != move.to()) {
            continue;
        }
        board_.makeMove(reply);
        const int deficit = rootMaterial_ - board_.materialDifference(rootColor_);
        MoveList recaptures;
        movegen::generateCaptures(board_, recaptures);
        movegen::filterLegal(board_, recaptures, 0, board_.inCheck());
        offered = deficit > 0;
        for (int j = 0; j < recaptures.size; ++j) {
            if (recaptures.moves[j].to() == reply.to()) {
                offered = false;
                break;
            }
        }
        board_.unmakeMove();
        if (offered) {
            break;
        }
    }
    board_.unmakeMove();
    return offered;
}

int SearchWorker::verifyMove(Move move, int depth) {
    board_.makeMove(move);
    moveStack_[0] = move;
    const int score = -negamax(depth - 1, -Infinity, Infinity, 1, true, false);
    board_.unmakeMove();
    return score;
}

Move SearchWorker::chooseRootMove() {
    if (!main_ || stopped_ || manager_.stop_.load(std::memory_order_relaxed)
        || !settings_.planRerank || bestMove_.isNone() || limits_.nodes != 0
        || completedCount_ < 2 || completedDepth_ < 7 || std::abs(bestScore_) >= MateBound) {
        return bestMove_;
    }
    const Move planned = settings_.plan[0].position == board_.key() ? settings_.plan[0].move : Move::none();
    const int bias = settings_.sacrificeBias;
    const int bestPlan = strategicScore(bestMove_);
    const bool riskyBest = bias > 0 && board_.phase() > 8 && offersMaterial(bestMove_);
    Move alternative = Move::none();
    int alternativeScore = -Infinity;
    std::array<ScoredMove, MaxMoves> candidates;
    int count = 0;
    for (int i = 0; i < completedCount_; ++i) {
        const Move move = completedMoves_[i];
        const int score = completedScores_[i];
        if (move == bestMove_ || std::abs(score) >= MateBound || score < bestScore_ - 65) {
            continue;
        }
        const bool sacrifice = bias > 0 && board_.phase() > 8 && offersMaterial(move);
        if (riskyBest && !sacrifice && score > alternativeScore) {
            alternative = move;
            alternativeScore = score;
        }
        const int margin = move == planned ? 55 : sacrifice ? 20 + bias / 8 : 18;
        if (score < bestScore_ - margin) {
            continue;
        }
        const int plan = strategicScore(move) - bestPlan;
        const int priority = score - bestScore_ + plan + (move == planned ? 100 : 0)
                           + (sacrifice ? bias / 4 : 0);
        if (priority > 10) {
            candidates[count++] = {move, priority};
        }
    }
    if (!count && alternative.isNone()) {
        return bestMove_;
    }
    sortScored(candidates, count);

    const int aggression = settings_.aggression;
    const int contempt = settings_.contempt;
    settings_.aggression = settings_.sacrificeBias = settings_.contempt = 0;
    const auto salt = rootSalt_;
    rootSalt_ = 0;
    const int depth = std::clamp(completedDepth_ - 2, 5, 7);
    const int reference = verifyMove(bestMove_, depth);
    const bool checkAlternative = riskyBest && !alternative.isNone() && reference < -35;
    if (checkAlternative) {
        candidates[0] = {alternative, 0};
        count = 1;
    }
    Move chosen = bestMove_;
    for (int i = 0; i < std::min(count, 3) && !stopped_ && std::abs(reference) < MateBound; ++i) {
        const Move move = candidates[i].move;
        const bool sacrifice = bias > 0 && board_.phase() > 8 && offersMaterial(move);
        const int score = verifyMove(move, depth);
        if (stopped_ || manager_.stop_.load(std::memory_order_relaxed)) {
            break;
        }
        if (sacrifice && (pvLength_[1] < 3 || !pvTable_[1][1].isCapture()
                          || pvTable_[1][1].to() != move.to())) {
            continue;
        }
        const int tolerance = sacrifice ? 22 : move == planned ? 45 : 12;
        if (std::abs(score) >= MateBound || score < reference - tolerance
            || (reference >= -40 && score < -60) || (sacrifice && score < -35)
            || (checkAlternative && score < reference + 45)) {
            continue;
        }
        chosen = move;
        bestScore_ = score;
        pvTable_[0][0] = chosen;
        pvLength_[0] = std::max(1, pvLength_[1]);
        for (int ply = 1; ply < pvLength_[0]; ++ply) {
            pvTable_[0][ply] = pvTable_[1][ply];
        }
        const char* reason = checkAlternative ? "avoid sacrifice " : move == planned ? "continue plan "
                           : sacrifice ? "verified sacrifice " : "plan rerank ";
        manager_.publish(std::string("info string ") + reason + moveName(chosen));
        const int elapsed = static_cast<int>(std::chrono::duration_cast<std::chrono::milliseconds>(
            std::chrono::steady_clock::now() - manager_.startTime_).count());
        reportIteration(depth, score, elapsed, true);
        break;
    }
    rootSalt_ = salt;
    settings_.aggression = aggression;
    settings_.sacrificeBias = bias;
    settings_.contempt = contempt;
    return chosen;
}

bool SearchWorker::targetInEnemyKingZone(Move move, Color mover) const {
    const Square king = board_.kingSquare(opposite(mover));
    const Bitboard zone = kingAttacks(king) | squareBit(king);
    return (zone & squareBit(move.to())) != 0;
}

int SearchWorker::kingDangerForRoot() const {
    const Square king = board_.kingSquare(opposite(rootColor_));
    const Bitboard zone = kingAttacks(king) | squareBit(king);
    const Bitboard occupied = board_.occupied();
    Bitboard covered = 0;
    Bitboard doubled = 0;
    int attackers = 0;
    for (PieceType type : {Pawn, Knight, Bishop, Rook, Queen}) {
        Bitboard pieces = board_.pieces(rootColor_, type);
        while (pieces) {
            const Square square = popLeastSignificantBit(pieces);
            Bitboard attacks = 0;
            switch (type) {
            case Pawn: attacks = pawnAttacks(rootColor_, square); break;
            case Knight: attacks = knightAttacks(square); break;
            case Bishop: attacks = bishopAttacks(square, occupied); break;
            case Rook: attacks = rookAttacks(square, occupied); break;
            case Queen: attacks = queenAttacks(square, occupied); break;
            default: break;
            }
            const Bitboard hit = attacks & zone;
            if (hit) {
                doubled |= covered & hit;
                covered |= hit;
                attackers += type != Pawn;
            }
        }
    }
    if (!attackers) {
        return 0;
    }
    const int pressure = 4 * popcount(covered) + 7 * popcount(doubled) + 5 * attackers;
    return attackers == 1 ? pressure / 2 : pressure;
}

int SearchWorker::pawnStormForRoot() const {
    const Color enemy = opposite(rootColor_);
    const Square enemyKing = board_.kingSquare(enemy);
    if (relativeRank(enemy, enemyKing) > 1) {
        return 0;
    }
    const int kingFile = fileOf(enemyKing);
    int bonus = 0;
    for (int file = std::max(0, kingFile - 1); file <= std::min(7, kingFile + 1); ++file) {
        Bitboard pawns = board_.pieces(rootColor_, Pawn) & fileBitboard(file);
        while (pawns != 0) {
            const Square square = popLeastSignificantBit(pawns);
            const int relative = relativeRank(rootColor_, square);
            if (relative >= 4) {
                bonus += (relative - 3) * 9;
            }
            if (file == kingFile) {
                bonus += 4;
            }
        }
    }
    return std::min(80, bonus);
}

int SearchWorker::openLineBonusForRoot() const {
    const Color enemy = opposite(rootColor_);
    const Square enemyKing = board_.kingSquare(enemy);
    const int kingFile = fileOf(enemyKing);
    const Bitboard majors = board_.pieces(rootColor_, Rook) | board_.pieces(rootColor_, Queen);
    int bonus = 0;
    for (int file = std::max(0, kingFile - 1); file <= std::min(7, kingFile + 1); ++file) {
        const Bitboard fileBoard = fileBitboard(file);
        const Bitboard allPawns = board_.pieces(Pawn) & fileBoard;
        const Bitboard ownPawns = board_.pieces(rootColor_, Pawn) & fileBoard;
        if (allPawns == 0) {
            bonus += 14;
        } else if (ownPawns == 0) {
            bonus += 7;
        }
        if (ownPawns == 0 && (majors & fileBoard) != 0) {
            bonus += 8;
        }
    }
    return std::min(50, bonus);
}

int SearchWorker::aggressiveBonus(int evaluationFromRoot) {
    if ((!settings_.aggression && !settings_.sacrificeBias) || board_.phase() <= 4) {
        return 0;
    }
    const int danger = kingDangerForRoot();
    const int attack = danger + pawnStormForRoot() / 3 + openLineBonusForRoot() / 4;
    int bonus = std::min(85, attack * settings_.aggression / 240);
    const int deficit = rootMaterial_ - board_.materialDifference(rootColor_);
    if (deficit > 60 && danger >= 20 && evaluationFromRoot > -180) {
        const int trust = std::clamp(evaluationFromRoot + 180, 0, 180);
        const int compensation = std::min(deficit, 400) * std::min(danger, 80) * trust / (400 * 180);
        bonus += compensation * settings_.sacrificeBias / 300;
    }
    if (rootHadQueen_ && !board_.hasQueen(rootColor_) && std::abs(evaluationFromRoot) < 150) {
        bonus -= settings_.aggression / 12;
    }
    const int phase = std::min(12, board_.phase() - 4);
    return std::clamp(bonus, -25, 115) * phase / 12;
}

Bitboard SearchWorker::attackersTo(Square square, Color color, Bitboard occupancy, Bitboard ignored) const {
    Bitboard result = 0;
    result |= pawnAttacks(opposite(color), square) & board_.pieces(color, Pawn);
    result |= knightAttacks(square) & board_.pieces(color, Knight);
    result |= kingAttacks(square) & board_.pieces(color, King);
    result |= bishopAttacks(square, occupancy) & (board_.pieces(color, Bishop) | board_.pieces(color, Queen));
    result |= rookAttacks(square, occupancy) & (board_.pieces(color, Rook) | board_.pieces(color, Queen));
    return result & ~ignored;
}

int SearchWorker::leastValuableAttacker(Bitboard attackers, Color color, Square& square, PieceType& type) const {
    for (PieceType candidate : {Pawn, Knight, Bishop, Rook, Queen, King}) {
        const Bitboard subset = attackers & board_.pieces(color, candidate);
        if (subset != 0) {
            square = static_cast<Square>(leastSignificantBit(subset));
            type = candidate;
            return candidate == King ? 10000 : pieceValue(candidate);
        }
    }
    return 0;
}

int SearchWorker::seeValue(Move move) const {
    if (move.isCastle()) {
        return 0;
    }
    const Square from = move.from();
    const Square to = move.to();
    const Piece moving = board_.pieceOn(from);
    const bool enPassant = move.flag() == EnPassantCapture;
    const Square capturedSquare = enPassant
        ? static_cast<Square>(static_cast<int>(to) + (board_.sideToMove() == White ? -8 : 8))
        : to;
    const Piece captured = enPassant ? makePiece(opposite(board_.sideToMove()), Pawn) : board_.pieceOn(to);
    const PieceType promotion = move.promotionType();
    int gain[32]{};
    gain[0] = captured == Empty ? 0 : pieceValue(typeOf(captured));
    if (promotion != PieceTypeNone) {
        gain[0] += pieceValue(promotion) - pieceValue(Pawn);
    }
    Bitboard occupancy = board_.occupied();
    occupancy &= ~squareBit(from);
    occupancy &= ~squareBit(capturedSquare);
    occupancy |= squareBit(to);
    Color side = opposite(board_.sideToMove());
    int lastValue = promotion == PieceTypeNone ? pieceValue(typeOf(moving)) : pieceValue(promotion);
    int depth = 0;
    Bitboard ignored = squareBit(from) | squareBit(capturedSquare);
    while (depth < 30) {
        ++depth;
        const Bitboard attackers = attackersTo(to, side, occupancy, ignored);
        if (attackers == 0) {
            break;
        }
        Square attackerSquare = SquareNone;
        PieceType attackerType = PieceTypeNone;
        const int attackerValue = leastValuableAttacker(attackers, side, attackerSquare, attackerType);
        if (attackerType == King && attackersTo(to, opposite(side), occupancy, ignored)) {
            break;
        }
        gain[depth] = lastValue - gain[depth - 1];
        if (std::max(-gain[depth - 1], gain[depth]) < 0) {
            --depth;
            break;
        }
        occupancy &= ~squareBit(attackerSquare);
        ignored |= squareBit(attackerSquare);
        lastValue = attackerType == King ? 10000 : attackerValue;
        side = opposite(side);
    }
    while (--depth > 0) {
        gain[depth - 1] = -std::max(-gain[depth - 1], gain[depth]);
    }
    return gain[0];
}

bool SearchWorker::seeAtLeast(Move move, int threshold) const {
    return seeValue(move) >= threshold;
}

void SearchWorker::scoreMoves(std::array<ScoredMove, MaxMoves>& moves, int& count, Move ttMove, int ply, bool inCheck) {
    MoveList list;
    movegen::generateLegal(board_, list, inCheck);
    count = 0;
    const Color side = board_.sideToMove();
    const Square enemyKing = board_.kingSquare(opposite(side));
    const Bitboard kingZone = kingAttacks(enemyKing) | squareBit(enemyKing);
    const Move previous = ply > 0 ? moveStack_[static_cast<std::size_t>(ply - 1)] : Move::none();
    const Piece previousPiece = previous != Move::none() ? board_.pieceOn(previous.to()) : Empty;
    for (int index = 0; index < list.size; ++index) {
        const Move move = list.moves[static_cast<std::size_t>(index)];
        int score = 0;
        if (move == ttMove) {
            score = 2'000'000'000;
        } else if (move.isPromotion()) {
            score = 1'500'000 + pieceValue(move.promotionType());
            if (move.isCapture()) {
                score += 100'000;
            }
        } else if (move.isCapture()) {
            const Piece victim = board_.pieceOn(move.to());
            const Piece attacker = board_.pieceOn(move.from());
            const int victimValue = move.flag() == EnPassantCapture ? pieceValue(Pawn)
                                                                   : pieceValue(typeOf(victim));
            const int attackerValue = pieceValue(typeOf(attacker));
            const bool goodCapture = victimValue >= attackerValue || seeValue(move) >= 0;
            score = (goodCapture ? 1'000'000 : 50'000) + victimValue * 16 - attackerValue;
            const int captureHistory = captureHistory_[static_cast<std::size_t>(side)][move.to()]
                                                      [static_cast<std::size_t>(move.flag() == EnPassantCapture ? Pawn : typeOf(victim))];
            score += captureHistory / 16;
        } else {
            score = history_[static_cast<std::size_t>(side)][move.from()][move.to()];
            if (previousPiece != Empty) {
                score += continuationEntry(board_.pieceOn(move.from()), move.to(), previousPiece, previous.to()) / 2;
            }
            if (move == killers_[static_cast<std::size_t>(ply)][0]) {
                score += 800'000;
            } else if (move == killers_[static_cast<std::size_t>(ply)][1]) {
                score += 700'000;
            }
            if (previous != Move::none()
                && counterMoves_[static_cast<std::size_t>(side)][previous.to()][move.from()] == move) {
                score += 600'000;
            }
            if ((kingZone & squareBit(move.to())) != 0) {
                score += 1'500;
            }
            if (distanceBetween(move.to(), enemyKing) + 2 < distanceBetween(move.from(), enemyKing)) {
                score += 300;
            }
        }
        moves[static_cast<std::size_t>(count++)] = {move, score};
    }
    sortScored(moves, count);
}

int SearchWorker::quiescence(int alpha, int beta, int ply, int qdepth) {
    if (stopped_ || manager_.stop_.load(std::memory_order_relaxed)) {
        return 0;
    }
    addNode();
    checkLimits();
    if (stopped_) {
        return 0;
    }
    if (ply >= MaxSearchPly - 2 || qdepth >= 24) {
        return evaluate();
    }
    pvLength_[static_cast<std::size_t>(ply)] = ply;
    selectiveDepth_ = std::max(selectiveDepth_, ply);
    const bool inCheck = board_.inCheck();
    if (board_.isRepetition() || board_.isInsufficientMaterial()
        || (board_.isFiftyMoveDraw() && !inCheck)) {
        return drawValue();
    }
    int bestScore = inCheck ? -Infinity : evaluate();
    if (!inCheck) {
        if (bestScore >= beta) {
            return bestScore;
        }
        if (bestScore > alpha) {
            alpha = bestScore;
        }
    }
    const TranspositionProbe earlier = manager_.table_.probe(ttKey());
    if (earlier.hit && !inCheck) {
        const int ttScore = probeScore(earlier, ply);
        if ((earlier.bound == BoundExact)
            || (earlier.bound == BoundLower && ttScore >= beta)
            || (earlier.bound == BoundUpper && ttScore <= alpha)) {
            return ttScore;
        }
    }
    MoveList list;
    if (inCheck) {
        movegen::generatePseudoLegal(board_, list);
    } else {
        movegen::generateCaptures(board_, list);
    }
    movegen::filterLegal(board_, list, 0, inCheck);
    const Color side = board_.sideToMove();
    std::array<QMove, MaxMoves> moves;
    int count = 0;
    for (int index = 0; index < list.size; ++index) {
        const Move move = list.moves[static_cast<std::size_t>(index)];
        PieceType victimType = PieceTypeNone;
        int victimValue = 0;
        if (move.isCapture()) {
            victimType = move.flag() == EnPassantCapture
                ? Pawn
                : typeOf(board_.pieceOn(move.to()));
            victimValue = pieceValue(victimType);
        }
        const int attackerValue = pieceValue(typeOf(board_.pieceOn(move.from())));
        bool check = false;
        if (!inCheck && move.isCapture()) {
            check = board_.givesCheck(move);
            if (!check) {
                const int threshold = targetInEnemyKingZone(move, side) ? -250 : 0;
                if (victimValue - attackerValue < threshold && !seeAtLeast(move, threshold)) {
                    continue;
                }
            }
        }
        int score = move.isPromotion() ? 100'000 + pieceValue(move.promotionType()) : 0;
        if (victimType != PieceTypeNone) {
            score += victimValue * 16 - attackerValue;
        }
        moves[static_cast<std::size_t>(count++)] = {move, score, victimType, check};
    }
    if (inCheck && count == 0) {
        return matedDistance(ply);
    }
    sortQMoves(moves, count);
    Move bestMove = Move::none();
    for (int index = 0; index < count; ++index) {
        const QMove& entry = moves[static_cast<std::size_t>(index)];
        const Move move = entry.move;
        if (!inCheck && entry.victim != PieceTypeNone && !move.isPromotion() && !entry.check
            && bestScore + pieceValue(entry.victim) + 180 <= alpha) {
            continue;
        }
        board_.makeMove(move);
        moveStack_[static_cast<std::size_t>(ply)] = move;
        const int score = -quiescence(-beta, -alpha, ply + 1, qdepth + 1);
        board_.unmakeMove();
        if (stopped_) {
            return 0;
        }
        if (score > bestScore) {
            bestScore = score;
            bestMove = move;
            if (score > alpha) {
                alpha = score;
            }
        }
        if (alpha >= beta) {
            break;
        }
    }
    if (!inCheck && bestMove.isNone()) {
        return bestScore;
    }
    const int bound = bestScore >= beta ? BoundLower : BoundUpper;
    manager_.table_.store(ttKey(), bestMove, scoreToTt(bestScore, ply), 0, bound);
    return bestScore;
}

int SearchWorker::negamax(int depth, int alpha, int beta, int ply, bool isPv, bool cutNode) {
    if (stopped_ || manager_.stop_.load(std::memory_order_relaxed)) {
        return 0;
    }
    addNode();
    checkLimits();
    if (stopped_) {
        return 0;
    }
    if (ply >= MaxSearchPly - 2) {
        return evaluate();
    }
    pvLength_[static_cast<std::size_t>(ply)] = ply;
    selectiveDepth_ = std::max(selectiveDepth_, ply);
    const bool inCheck = board_.inCheck();
    if (board_.isRepetition() || board_.isInsufficientMaterial()
        || (board_.isFiftyMoveDraw() && !inCheck)) {
        return drawValue();
    }
    if (ply > 0) {
        alpha = std::max(alpha, matedDistance(ply));
        beta = std::min(beta, mateDistance(ply + 1));
        if (alpha >= beta) {
            return alpha;
        }
    }
    if (inCheck && ply < 48) {
        ++depth;
    }
    if (depth <= 0) {
        return quiescence(alpha, beta, ply);
    }
    const bool isPvNode = beta - alpha > 1;
    const TranspositionProbe earlier = manager_.table_.probe(ttKey());
    const Move ttMove = (earlier.hit && earlier.move != Move::none()
                         && board_.isLegal(earlier.move)) ? earlier.move : Move::none();
    if (earlier.hit && earlier.depth >= depth && !isPvNode) {
        const int ttScore = probeScore(earlier, ply);
        if (earlier.bound == BoundExact
            || (earlier.bound == BoundLower && ttScore >= beta)
            || (earlier.bound == BoundUpper && ttScore <= alpha)) {
            return ttScore;
        }
    }
    const int staticEval = evaluate();
    staticEvaluations_[static_cast<std::size_t>(ply)] = staticEval;
    const bool improving = ply >= 2 && staticEvaluations_[static_cast<std::size_t>(ply - 2)] != NoScore
        && staticEval > staticEvaluations_[static_cast<std::size_t>(ply - 2)];
    if (!isPvNode && !inCheck) {
        if (depth <= 7 && beta > -MateBound && staticEval - (improving ? 85 : 70) * depth >= beta) {
            return staticEval;
        }
        if (depth >= 3 && beta > -MateBound && staticEval >= beta
            && board_.hasNonPawnMaterial(board_.sideToMove())
            && (ply == 0 || !moveStack_[ply - 1].isNone())) {
            const int reduction = 3 + depth / 4
                               + std::min(3, std::max(0, (staticEval - beta) / 200));
            moveStack_[static_cast<std::size_t>(ply)] = Move::none();
            board_.makeNullMove();
            const int nullScore = -negamax(depth - 1 - reduction, -beta, -beta + 1, ply + 1, false, !cutNode);
            board_.unmakeNullMove();
            if (stopped_ || manager_.stop_.load(std::memory_order_relaxed)) {
                return 0;
            }
            if (nullScore >= beta) {
                return nullScore >= MateBound ? beta : nullScore;
            }
            if (depth >= 6 && nullScore < staticEval - 160) {
                ++depth;
            }
        }
    }
    if (!isPvNode && !inCheck && depth <= 2 && staticEval + 280 * depth <= alpha) {
        const int razorScore = quiescence(alpha, alpha + 1, ply);
        if (stopped_) {
            return 0;
        }
        if (razorScore <= alpha) {
            return razorScore;
        }
    }
    const bool futility = !isPvNode && !inCheck && depth <= 10
        && staticEval + 140 * depth + 50 <= alpha;
    if (!isPvNode && !inCheck && ttMove.isNone() && depth >= 4) {
        --depth;
    }
    std::array<ScoredMove, MaxMoves> moves;
    int moveCount = 0;
    scoreMoves(moves, moveCount, ttMove, ply, inCheck);
    if (moveCount == 0) {
        return inCheck ? matedDistance(ply) : drawValue();
    }
    if (inCheck && moveCount == 1 && ply < 48) {
        ++depth;
    }
    bool singular = false;
    if (!isPvNode && ttMove != Move::none() && earlier.hit && earlier.depth >= depth - 3
        && earlier.bound == BoundExact && depth >= 8 && depth <= 14 && ply <= 6 && !inCheck && std::abs(earlier.score) < MateBound) {
        singular = true;
        const int singularBeta = scoreFromTt(earlier.score, ply) - 20;
        const int reducedDepth = std::max(1, (depth - 1) / 2);
        for (int index = 0; index < moveCount; ++index) {
            const Move move = moves[static_cast<std::size_t>(index)].move;
            if (move == ttMove) {
                continue;
            }
            board_.makeMove(move);
            moveStack_[static_cast<std::size_t>(ply)] = move;
            const int score = -negamax(reducedDepth, -singularBeta, -singularBeta + 1,
                                       ply + 1, false, true);
            board_.unmakeMove();
            if (stopped_ || manager_.stop_.load(std::memory_order_relaxed)) {
                return 0;
            }
            if (score >= singularBeta) {
                singular = false;
                break;
            }
        }
    }
    const Color side = board_.sideToMove();
    const Square enemyKing = board_.kingSquare(opposite(side));
    const Move previousMove = ply > 0 ? moveStack_[static_cast<std::size_t>(ply - 1)] : Move::none();
    const Piece previousPiece = previousMove != Move::none() ? board_.pieceOn(previousMove.to()) : Empty;
    const Bitboard ownSliders = board_.pieces(side, Rook) | board_.pieces(side, Bishop) | board_.pieces(side, Queen);
    int bestScore = -Infinity;
    Move bestMove = Move::none();
    const int originalAlpha = alpha;
    int played = 0;
    std::array<Move, MaxMoves> searchedQuiets;
    int quietCount = 0;
    for (int index = 0; index < moveCount; ++index) {
        const Move move = moves[static_cast<std::size_t>(index)].move;
        const bool capture = move.isCapture();
        const bool quiet = move.isQuiet();
        const bool attacking = side == rootColor_ && settings_.aggression >= 180
                            && board_.phase() > 8 && targetInEnemyKingZone(move, side);
        const bool givesCheck = (quiet || (!isPvNode && capture && played > 0 && depth <= 12))
                             && board_.givesCheck(move);
        if (!isPvNode && !inCheck && quiet && depth <= 7 && !givesCheck && !attacking
            && played >= (3 + depth * depth) / (improving ? 1 : 2)) {
            continue;
        }
        if (futility && quiet && !givesCheck && !attacking && played > 0) {
            continue;
        }
        if (!isPvNode && capture && !givesCheck && played > 0 && depth <= 12) {
            const int threshold = targetInEnemyKingZone(move, side) ? -250 : -60 * depth;
            if (seeValue(move) < threshold) {
                continue;
            }
        }
        if (!isPvNode && !inCheck && quiet && !givesCheck && played > 0 && depth <= 8
            && board_.isSquareAttacked(move.to(), opposite(side))) {
            const int threshold = -20 * depth * depth - (attacking ? 150 : 0);
            if (seeValue(move) < threshold) {
                continue;
            }
        }
        const Move counter = previousMove != Move::none()
            ? counterMoves_[static_cast<std::size_t>(side)][previousMove.to()][move.from()]
            : Move::none();
        const int extension = (singular && move == ttMove) ? 1 : 0;
        const int newDepth = std::max(0, depth - 1 + extension);
        int score = 0;
        board_.makeMove(move);
        moveStack_[static_cast<std::size_t>(ply)] = move;
        if (played == 0) {
            score = -negamax(newDepth, -beta, -alpha, ply + 1, isPv, false);
        } else {
            int reduction = 0;
            if (quiet && !inCheck && depth >= 3 && played >= 2) {
                reduction = lmrTable()[static_cast<std::size_t>(std::clamp(depth, 1, 63))]
                                      [static_cast<std::size_t>(std::clamp(played, 1, 63))];
                bool opensLine = false;
                const Bitboard line = lineSquares(move.from(), enemyKing);
                if (line != 0 && (line & squareBit(move.to())) == 0) {
                    const Bitboard behind = betweenSquares(enemyKing, move.from()) & ownSliders;
                    opensLine = behind != 0;
                }
                if (givesCheck || opensLine || counter == move) {
                    reduction = 0;
                } else {
                    const int historyScore = history_[static_cast<std::size_t>(side)]
                                                      [move.from()][move.to()];
                    reduction -= std::clamp(historyScore / 4000, -2, 2);
                    if (attacking || distanceBetween(move.to(), enemyKing) <= 2) {
                        --reduction;
                    }
                }
                if (!isPv && reduction > 0) {
                    ++reduction;
                } else if (isPv) {
                    --reduction;
                }
                reduction = std::clamp(reduction, 0, std::max(0, newDepth - 1));
            }
            score = -negamax(newDepth - reduction, -alpha - 1, -alpha, ply + 1, false, true);
            if (reduction > 0 && score > alpha) {
                score = -negamax(newDepth, -alpha - 1, -alpha, ply + 1, false, !cutNode);
            }
            if (isPv && score > alpha && score < beta) {
                score = -negamax(newDepth, -beta, -alpha, ply + 1, true, false);
            }
        }
        board_.unmakeMove();
        if (stopped_) {
            return 0;
        }
        if (quiet) {
            searchedQuiets[static_cast<std::size_t>(quietCount++)] = move;
        }
        ++played;
        if (score > bestScore) {
            bestScore = score;
            bestMove = move;
        }
        if (score > alpha) {
            alpha = score;
            if (isPv) {
                pvTable_[static_cast<std::size_t>(ply)][static_cast<std::size_t>(ply)] = move;
                const int childLength = pvLength_[static_cast<std::size_t>(ply + 1)];
                int indexPv = ply + 1;
                for (; indexPv < childLength; ++indexPv) {
                    pvTable_[static_cast<std::size_t>(ply)][static_cast<std::size_t>(indexPv)] =
                        pvTable_[static_cast<std::size_t>(ply + 1)][static_cast<std::size_t>(indexPv)];
                }
                pvLength_[static_cast<std::size_t>(ply)] = std::max(ply + 1, childLength);
            }
            if (alpha >= beta) {
                if (quiet) {
                    if (killers_[static_cast<std::size_t>(ply)][0] != move) {
                        killers_[static_cast<std::size_t>(ply)][1] = killers_[static_cast<std::size_t>(ply)][0];
                        killers_[static_cast<std::size_t>(ply)][0] = move;
                    }
                    int bonus = std::min(1600, depth * depth * 24);
                    if (givesCheck) {
                        bonus += 400;
                    }
                    updateQuietHistory(side, move, bonus);
                    if (previousPiece != Empty) {
                        updateContinuation(board_.pieceOn(move.from()), move.to(), previousPiece, previousMove.to(), bonus);
                    }
                    for (int quietIndex = 0; quietIndex < quietCount - 1; ++quietIndex) {
                        const Move quietMove = searchedQuiets[static_cast<std::size_t>(quietIndex)];
                        updateQuietHistory(side, quietMove, -bonus);
                        if (previousPiece != Empty) {
                            updateContinuation(board_.pieceOn(quietMove.from()), quietMove.to(),
                                               previousPiece, previousMove.to(), -bonus);
                        }
                    }
                    if (previousMove != Move::none()) {
                        counterMoves_[static_cast<std::size_t>(side)][previousMove.to()][move.from()] = move;
                    }
                } else if (capture) {
                    const Piece victim = move.flag() == EnPassantCapture
                        ? makePiece(opposite(side), Pawn)
                        : board_.pieceOn(move.to());
                    int bonus = std::min(1600, depth * depth * 20);
                    if (victim != Empty && seeValue(move) < 0) {
                        bonus += bonus / 2;
                    }
                    updateCaptureHistory(side, move, typeOf(victim), bonus);
                }
                break;
            }
        }
    }
    const int bound = bestScore >= beta ? BoundLower : (bestScore > originalAlpha ? BoundExact : BoundUpper);
    manager_.table_.store(ttKey(), bestMove, scoreToTt(bestScore, ply), depth, bound);
    return bestScore;
}

int SearchWorker::rootSearch(int depth, int alpha, int beta) {
    int best = -Infinity;
    currentBestMove_ = Move::none();
    rootScores_.fill(-Infinity);
    for (int index = 0; index < rootCount_; ++index) {
        const Move move = rootMoves_[static_cast<std::size_t>(index)];
        board_.makeMove(move);
        moveStack_[0] = move;
        int score = 0;
        if (index == 0) {
            score = -negamax(depth - 1, -beta, -alpha, 1, true, false);
        } else {
            score = -negamax(depth - 1, -alpha - 1, -alpha, 1, false, true);
            if (score > alpha && score < beta) {
                score = -negamax(depth - 1, -beta, -alpha, 1, true, false);
            }
        }
        rootScores_[static_cast<std::size_t>(index)] = score;
        board_.unmakeMove();
        if (stopped_ || manager_.stop_.load(std::memory_order_relaxed)) {
            break;
        }
        if (score > best) {
            best = score;
            currentBestMove_ = move;
            rootPvLength_ = std::max(1, pvLength_[1]);
            if (rootPvLength_ > 0) {
                rootPv_[0] = move;
            }
            for (int pvIndex = 1; pvIndex < rootPvLength_ && pvIndex < MaxPvLength; ++pvIndex) {
                rootPv_[static_cast<std::size_t>(pvIndex)] = pvTable_[1][static_cast<std::size_t>(pvIndex)];
            }
        }
        if (score > alpha) {
            alpha = score;
        }
        if (alpha >= beta) {
            break;
        }
    }
    if (currentBestMove_.isNone() && !stopped_) {
        currentBestMove_ = rootMoves_[0];
        if (best == -Infinity) {
            best = alpha;
        }
    }
    return best;
}

SearchManager::SearchManager() {
    table_.resize(static_cast<std::size_t>(hashMegabytes_));
    infoSink_ = [](const std::string&) {};
}

void SearchManager::setInfoSink(std::function<void(const std::string&)> sink) {
    infoSink_ = std::move(sink);
}

void SearchManager::clearTable() {
    table_.clear();
}

void SearchManager::resizeTable(std::size_t megabytes) {
    hashMegabytes_ = static_cast<int>(std::clamp<std::size_t>(megabytes, 1, 32768));
    table_.resize(megabytes);
}

void SearchManager::stop() noexcept {
    stop_.store(true, std::memory_order_relaxed);
}

std::uint64_t SearchManager::nodes() const noexcept {
    return nodes_.load(std::memory_order_relaxed);
}

void SearchManager::addNodes(std::uint64_t count) noexcept {
    nodes_.fetch_add(count, std::memory_order_relaxed);
}

void SearchManager::publish(const std::string& text) {
    infoSink_(text);
}

void SearchManager::prepareTiming(const Board& root, const SearchLimits& limits, double timeScale,
                                  int timeCapMs) {
    startTime_ = std::chrono::steady_clock::now();
    softDeadlineActive_ = false;
    hardDeadlineActive_ = false;
    softDeadline_ = startTime_;
    hardDeadline_ = startTime_;
    if (limits.infinite) {
        return;
    }
    std::int64_t soft = 0;
    std::int64_t hard = 0;
    if (limits.movetimeMilliseconds > 0) {
        const std::int64_t budget = limits.movetimeMilliseconds;
        const std::int64_t reserve = std::clamp<std::int64_t>(budget / 20, 25, 150);
        soft = std::max<std::int64_t>(1, budget - reserve);
        hard = std::max<std::int64_t>(1, budget - reserve);
    } else {
        const std::int64_t timeLeft = root.sideToMove() == White
            ? limits.whiteTimeMilliseconds : limits.blackTimeMilliseconds;
        const std::int64_t increment = root.sideToMove() == White
            ? limits.whiteIncrementMilliseconds : limits.blackIncrementMilliseconds;
        if (timeLeft > 0) {
            const int moves = limits.movesToGo > 0 ? std::min(limits.movesToGo, 60) : 45;
            soft = timeLeft / moves + increment * 3 / 4;
            soft = std::max<std::int64_t>(1, std::min(soft, timeLeft / 3));
            soft = std::max<std::int64_t>(1, static_cast<std::int64_t>(soft * timeScale));
            hard = soft * 3 + increment * 2;
            hard = std::max<std::int64_t>(1, static_cast<std::int64_t>(hard * timeScale));
            if (timeCapMs > 0) {
                const std::int64_t cap = timeCapMs;
                soft = std::min(soft, cap);
                hard = std::min(hard, cap);
            }
            hard = std::min(timeLeft - 30, hard);
            hard = std::max(soft, hard);
            hard = std::max<std::int64_t>(1, hard);
        } else if (timeCapMs > 0) {
            soft = timeCapMs;
            hard = timeCapMs;
        }
    }
    if (timeCapMs > 0 && hard > 0) {
        soft = std::min(soft, static_cast<std::int64_t>(timeCapMs));
        hard = std::min(hard, static_cast<std::int64_t>(timeCapMs));
    }
    if (soft > 0 && hard > 0) {
        soft = std::min(soft, hard);
    }
    if (soft > 0) {
        softDeadline_ = startTime_ + std::chrono::milliseconds(soft);
        softDeadlineActive_ = true;
    }
    if (hard > 0) {
        hardDeadline_ = startTime_ + std::chrono::milliseconds(hard);
        hardDeadlineActive_ = true;
    }
}

bool SearchManager::shouldStop() noexcept {
    if (stop_.load(std::memory_order_relaxed)) {
        return true;
    }
    if (limits_.nodes != 0 && nodes_.load(std::memory_order_relaxed) >= limits_.nodes) {
        stop_.store(true, std::memory_order_relaxed);
        return true;
    }
    if (hardDeadlineActive_ && std::chrono::steady_clock::now() >= hardDeadline_) {
        stop_.store(true, std::memory_order_relaxed);
        return true;
    }
    return false;
}

SearchResult SearchManager::search(const Board& root, const SearchLimits& requestedLimits,
                                   const SearchSettings& settings) {
    stop_.store(false, std::memory_order_relaxed);
    nodes_.store(0, std::memory_order_relaxed);
    if (settings.hashMegabytes > 0 && settings.hashMegabytes != hashMegabytes_) {
        resizeTable(static_cast<std::size_t>(settings.hashMegabytes));
    }
    const ThinkProfile profile = resolveThinkProfile(settings.thinkMode);
    const int depthCap = combineCap(profile.maxDepth, settings.thinkDepth);
    const int timeCapMs = combineCap(profile.maxTimeMilliseconds, settings.thinkTime);
    SearchLimits limits = requestedLimits;
    if (!limits.ponder) {
        if (limits.infinite) {
            if (depthCap > 0) {
                limits.depth = std::min(limits.depth, depthCap);
            }
            if (timeCapMs > 0) {
                limits.infinite = false;
                limits.movetimeMilliseconds = timeCapMs;
            }
        } else {
            if (depthCap > 0) {
                limits.depth = std::min(limits.depth, depthCap);
            }
            if (limits.movetimeMilliseconds > 0) {
                if (profile.timeScale != 1.0 || timeCapMs > 0) {
                    const double scaled = static_cast<double>(limits.movetimeMilliseconds) * profile.timeScale;
                    std::int64_t effective = std::max<std::int64_t>(1, static_cast<std::int64_t>(scaled));
                    if (timeCapMs > 0) {
                        effective = std::min<std::int64_t>(effective, timeCapMs);
                    }
                    limits.movetimeMilliseconds = effective;
                }
            } else if (timeCapMs > 0 && limits.whiteTimeMilliseconds <= 0
                       && limits.blackTimeMilliseconds <= 0) {
                limits.movetimeMilliseconds = timeCapMs;
            }
        }
    }
    limits_ = limits;
    prepareTiming(root, limits, profile.timeScale, timeCapMs);
    if (settings.planRerank && limits.movetimeMilliseconds >= 80) {
        softDeadline_ = startTime_ + (hardDeadline_ - startTime_) * 85 / 100;
    }
    {
        std::ostringstream thought;
        const int percent = static_cast<int>(profile.timeScale * 100.0 + 0.5);
        thought << "info string think mode " << profile.name
                << " timeScale " << percent << "%"
                << " depthCap " << (limits_.ponder ? 0 : depthCap)
                << " timeCap " << (limits_.ponder ? 0 : timeCapMs);
        publish(thought.str());
    }
    table_.newSearch();

    const int threads = std::clamp(settings.threads, 1, 128);
    std::vector<std::unique_ptr<SearchWorker>> workers;
    workers.reserve(static_cast<std::size_t>(threads));
    for (int index = 0; index < threads; ++index) {
        workers.push_back(std::make_unique<SearchWorker>(*this, root, settings, limits, index, index == 0));
    }
    std::vector<std::thread> helpers;
    helpers.reserve(static_cast<std::size_t>(threads - 1));
    for (int index = 1; index < threads; ++index) {
        helpers.emplace_back([&workers, index]() {
            workers[static_cast<std::size_t>(index)]->run();
        });
    }
    SearchResult result = workers[0]->run();
    stop_.store(true, std::memory_order_relaxed);
    for (std::thread& helper : helpers) {
        helper.join();
    }
    result.nodes = nodes_.load(std::memory_order_relaxed);
    return result;
}

}
```

## `datagen.hpp`

```cpp
#pragma once

#include <string>

namespace yace::datagen {

int run(int threads, const std::string& bookPath, const std::string& outputPath);

}
```

## `datagen.cpp`

```cpp
#include "datagen.hpp"

#include "bitboard.hpp"
#include "board.hpp"
#include "movegen.hpp"
#include "search.hpp"
#include "types.hpp"

#include <algorithm>
#include <atomic>
#include <cstdint>
#include <fstream>
#include <iostream>
#include <mutex>
#include <random>
#include <sstream>
#include <string>
#include <thread>
#include <vector>

#pragma pack(push, 1)
struct BulletRecord {
    std::uint64_t occ;
    std::uint8_t pcs[16];
    std::int16_t score;
    std::uint8_t result;
    std::uint8_t ksq;
    std::uint8_t opp_ksq;
    std::uint8_t extra[3];
};
#pragma pack(pop)

static_assert(sizeof(BulletRecord) == 32);

namespace yace::datagen {

namespace {

std::string readFen(const std::string& line) {
    if (line.empty() || line[0] == '#') {
        return {};
    }
    std::istringstream stream(line);
    std::vector<std::string> fields;
    std::string token;
    while (fields.size() < 4 && stream >> token) {
        fields.push_back(token);
    }
    if (fields.size() < 4) {
        return {};
    }
    return fields[0] + " " + fields[1] + " " + fields[2] + " " + fields[3] + " 0 1";
}

std::vector<std::string> loadBook(const std::string& path) {
    std::vector<std::string> book;
    std::ifstream file(path);
    std::string line;
    Board validator;
    while (std::getline(file, line)) {
        const std::string fen = readFen(line);
        if (fen.empty()) {
            continue;
        }
        if (validator.setFen(fen)) {
            book.push_back(fen);
        }
    }
    return book;
}

BulletRecord makeRecord(const Board& board, int whiteScore) {
    BulletRecord record{};
    record.occ = board.occupied();
    Bitboard pieces = record.occ;
    int pieceIndex = 0;
    while (pieces != 0) {
        const Square square = popLeastSignificantBit(pieces);
        const Piece piece = board.pieceOn(square);
        const std::uint8_t code = static_cast<std::uint8_t>(piece);
        const int byteIndex = pieceIndex / 2;
        if ((pieceIndex & 1) == 0) {
            record.pcs[byteIndex] |= static_cast<std::uint8_t>(code & 0x0f);
        } else {
            record.pcs[byteIndex] |= static_cast<std::uint8_t>((code & 0x0f) << 4);
        }
        ++pieceIndex;
    }
    record.score = static_cast<std::int16_t>(std::clamp(whiteScore, -32000, 32000));
    record.result = 1;
    record.ksq = static_cast<std::uint8_t>(board.kingSquare(board.sideToMove()));
    record.opp_ksq = static_cast<std::uint8_t>(board.kingSquare(opposite(board.sideToMove())));
    return record;
}

bool hasTacticalMove(const Board& board) {
    MoveList list;
    movegen::generateLegal(board, list);
    for (int index = 0; index < list.size; ++index) {
        const Move move = list.moves[static_cast<std::size_t>(index)];
        if (move.isCapture() || move.isPromotion()) {
            return true;
        }
    }
    return false;
}

std::uint8_t gameResult(const Board& board, int lastWhiteScore) {
    if (board.isInsufficientMaterial() || board.isFiftyMoveDraw() || board.isThreefoldRepetition()) {
        return 1;
    }
    if (lastWhiteScore > 250) {
        return 2;
    }
    if (lastWhiteScore < -250) {
        return 0;
    }
    return 1;
}

void worker(int id, int threadCount, const std::vector<std::string>& book,
            std::ofstream& output, std::mutex& outputMutex,
            std::atomic<std::uint64_t>& games, std::mutex& printMutex) {
    std::mt19937_64 random(0x9e3779b97f4a7c15ULL + static_cast<std::uint64_t>(id) * 0xd1b54a32d192ed03ULL);
    SearchManager manager;
    manager.resizeTable(16);
    manager.setInfoSink([](const std::string&) {});
    SearchSettings settings;
    settings.threads = 1;
    settings.hashMegabytes = 16;
    settings.aggression = 160;
    settings.contempt = 100;
    settings.sacrificeBias = 120;
    SearchLimits limits;
    limits.depth = 8;

    while (true) {
        Board board;
        if (book.empty()) {
            board.setStartPosition();
        } else {
            const std::string& fen = book[static_cast<std::size_t>(random() % book.size())];
            if (!board.setFen(fen)) {
                continue;
            }
        }
        const int openingMoves = 2 + static_cast<int>(random() % 3);
        bool openingPlayed = true;
        for (int moveIndex = 0; moveIndex < openingMoves; ++moveIndex) {
            MoveList legal;
            movegen::generateLegal(board, legal);
            if (legal.size == 0) {
                openingPlayed = false;
                break;
            }
            const Move move = legal.moves[static_cast<std::size_t>(random() % static_cast<std::uint64_t>(legal.size))];
            board.makeMove(move);
        }
        if (!openingPlayed) {
            continue;
        }

        manager.clearTable();
        std::vector<BulletRecord> records;
        records.reserve(160);
        std::uint8_t result = 1;
        bool decided = false;
        int lastWhiteScore = 0;
        for (int ply = 0; ply < 320; ++ply) {
            MoveList legal;
            movegen::generateLegal(board, legal);
            if (legal.size == 0) {
                result = board.inCheck()
                    ? static_cast<std::uint8_t>(board.sideToMove() == White ? 0 : 2)
                    : 1;
                decided = true;
                break;
            }
            if (board.isThreefoldRepetition() || board.isFiftyMoveDraw() || board.isInsufficientMaterial()) {
                result = 1;
                decided = true;
                break;
            }
            const SearchResult searchResult = manager.search(board, limits, settings);
            if (searchResult.bestMove.isNone()) {
                result = board.inCheck()
                    ? static_cast<std::uint8_t>(board.sideToMove() == White ? 0 : 2)
                    : 1;
                decided = true;
                break;
            }
            const int whiteScore = board.sideToMove() == White ? searchResult.score : -searchResult.score;
            lastWhiteScore = whiteScore;
            if (!board.inCheck() && !hasTacticalMove(board)) {
                records.push_back(makeRecord(board, whiteScore));
            }
            board.makeMove(searchResult.bestMove);
        }
        if (!decided) {
            result = gameResult(board, lastWhiteScore);
        }
        for (BulletRecord& record : records) {
            record.result = result;
        }
        if (!records.empty()) {
            std::lock_guard<std::mutex> lock(outputMutex);
            output.write(reinterpret_cast<const char*>(records.data()),
                         static_cast<std::streamsize>(records.size() * sizeof(BulletRecord)));
            output.flush();
        }
        const std::uint64_t gameNumber = games.fetch_add(1, std::memory_order_relaxed) + 1;
        if (gameNumber % 4 == 0 || (gameNumber < 8 && id == threadCount - 1)) {
            std::lock_guard<std::mutex> lock(printMutex);
            std::cout << "datagen games " << gameNumber
                      << " positions " << records.size() << std::endl;
        }
    }
}

}

int run(int threads, const std::string& bookPath, const std::string& outputPath) {
    const int threadCount = std::clamp(threads, 1, 128);
    std::vector<std::string> book = loadBook(bookPath);
    std::ofstream output(outputPath, std::ios::binary | std::ios::trunc);
    if (!output) {
        std::cerr << "unable to open output " << outputPath << std::endl;
        return 1;
    }
    std::atomic<std::uint64_t> games{0};
    std::mutex outputMutex;
    std::mutex printMutex;
    std::vector<std::thread> workers;
    workers.reserve(static_cast<std::size_t>(threadCount));
    for (int id = 0; id < threadCount; ++id) {
        workers.emplace_back(worker, id, threadCount, std::cref(book),
                             std::ref(output), std::ref(outputMutex),
                             std::ref(games), std::ref(printMutex));
    }
    for (std::thread& thread : workers) {
        thread.join();
    }
    return 0;
}

}
```

## `book.hpp`

```cpp
#pragma once

#include "types.hpp"

#include <string>
#include <vector>

namespace yace {

class Board;

namespace book {

struct FamilyOption {
    const char* id;
    const char* label;
};

std::vector<FamilyOption> openingOptions();
std::vector<FamilyOption> defenseOptions();

Move chooseMove(const Board& board, bool ownBook, int bookDepth, int bookVariety,
                const std::string& opening, const std::string& defense,
                std::string& info);

}

}
```

## `book.cpp`

```cpp
#include "book.hpp"

#include "board.hpp"
#include "movegen.hpp"

#include <algorithm>
#include <array>
#include <cctype>
#include <cstdint>
#include <random>
#include <sstream>
#include <string>
#include <unordered_map>
#include <vector>

namespace yace::book {

namespace {

struct FamilyDef {
    const char* id;
    const char* label;
    Color side;
};

struct LineDef {
    const char* family;
    Color side;
    const char* moves;
};

struct Entry {
    Move move;
    const char* family;
    const char* label;
    int depth;
    int weight;
};

struct Table {
    std::unordered_map<std::uint64_t, std::vector<Entry>> positions;
};

constexpr FamilyDef Families[] = {
    {"Italian_Game", "Italian Game", White},
    {"Ruy_Lopez", "Ruy Lopez", White},
    {"Scotch_Game", "Scotch Game", White},
    {"Scotch_Gambit", "Scotch Gambit", White},
    {"Vienna_Game", "Vienna Game", White},
    {"Kings_Gambit", "King's Gambit", White},
    {"Queens_Gambit", "Queen's Gambit", White},
    {"London_System", "London System", White},
    {"English_Opening", "English Opening", White},
    {"Reti_Opening", "Reti Opening", White},
    {"Kings_Indian_Attack", "King's Indian Attack", White},
    {"Catalan_Opening", "Catalan Opening", White},
    {"Alien_Gambit", "Alien Gambit", White},
    {"Sicilian_Defence", "Sicilian Defence", Black},
    {"Caro_Kann_Defence", "Caro-Kann Defence", Black},
    {"French_Defence", "French Defence", Black},
    {"Scandinavian_Defence", "Scandinavian Defence", Black},
    {"Alekhine_Defence", "Alekhine Defence", Black},
    {"Pirc_Defence", "Pirc Defence", Black},
    {"Modern_Defence", "Modern Defence", Black},
    {"Kings_Indian_Defence", "King's Indian Defence", Black},
    {"Nimzo_Indian_Defence", "Nimzo-Indian Defence", Black},
    {"Queens_Gambit_Declined", "Queen's Gambit Declined", Black},
    {"Slav_Defence", "Slav Defence", Black},
    {"Dutch_Defence", "Dutch Defence", Black},
    {"Benoni_Defence", "Benoni Defence", Black},
    {"Grunfeld_Defence", "Grunfeld Defence", Black},
    {"Queens_Indian_Defence", "Queen's Indian Defence", Black},
};

constexpr LineDef Lines[] = {
    {"Italian_Game", White, "e2e4 e7e5 g1f3 b8c6 f1c4 f8c5 c2c3 g8f6 d2d3 d7d6"},
    {"Italian_Game", White, "e2e4 e7e5 g1f3 b8c6 f1c4 g8f6 d2d3 f8c5 c2c3 d7d6"},
    {"Italian_Game", White, "e2e4 e7e5 g1f3 b8c6 f1c4 f8e7 d2d3 g8f6 c2c3 d7d6"},
    {"Italian_Game", White, "e2e4 e7e5 g1f3 b8c6 f1c4 g8f6 d2d3 d7d6 c2c3 f8e7"},
    {"Italian_Game", White, "e2e4 e7e5 g1f3 b8c6 f1c4 g8f6 d2d3 h7h6 c2c3 f8c5"},
    {"Ruy_Lopez", White, "e2e4 e7e5 g1f3 b8c6 f1b5 a7a6 b5a4 g8f6 e1g1 f8e7 f1e1 b7b5 a4b3 d7d6 c2c3 e8g8 h2h3"},
    {"Ruy_Lopez", White, "e2e4 e7e5 g1f3 b8c6 f1b5 g8f6 e1g1 f6e4 d2d4 e4d6 b5c6 d7c6 d4e5 d6f5"},
    {"Ruy_Lopez", White, "e2e4 e7e5 g1f3 b8c6 f1b5 a7a6 b5c6 d7c6 e1g1 f8e7 d2d3 g8f6 b1c3 e8g8"},
    {"Scotch_Game", White, "e2e4 e7e5 g1f3 b8c6 d2d4 e5d4 f3d4 f8c5 d4b3 c5b6"},
    {"Scotch_Game", White, "e2e4 e7e5 g1f3 b8c6 d2d4 e5d4 f3d4 g8f6 d4c6 b7c6 e4e5 d8e7 d1e2 f6d5"},
    {"Scotch_Gambit", White, "e2e4 e7e5 g1f3 b8c6 d2d4 e5d4 f1c4 f8c5 c2c3 d4c3 c4f7 e8f7 d1d5 f7e8 d5h5 e8f8 h5c5"},
    {"Scotch_Gambit", White, "e2e4 e7e5 g1f3 b8c6 d2d4 e5d4 f1c4 f8c5 c2c3 g8f6 c3d4 c5b4 c1d2"},
    {"Scotch_Gambit", White, "e2e4 e7e5 g1f3 b8c6 d2d4 e5d4 f1c4 g8f6 e4e5 d7d5 c4b5 f6e4 f3d4"},
    {"Vienna_Game", White, "e2e4 e7e5 b1c3 g8f6 f2f4 d7d5 f4e5 f6e4 g1f3 f8e7 d2d4 e8g8"},
    {"Vienna_Game", White, "e2e4 e7e5 b1c3 b8c6 f2f4 e5f4 g1f3 g7g5 h2h4 g5g4 f3g5 h7h6"},
    {"Kings_Gambit", White, "e2e4 e7e5 f2f4 e5f4 g1f3 d7d5 e4d5 g8f6 f1b5 c7c6 d5c6 b7c6"},
    {"Kings_Gambit", White, "e2e4 e7e5 f2f4 e5f4 g1f3 g8f6 e4e5 f6h5 d2d4 d7d6 g2g4 h5g3"},
    {"Queens_Gambit", White, "d2d4 d7d5 c2c4 e7e6 b1c3 g8f6 c1g5 f8e7 e2e3 e8g8 g1f3 b8d7 f1d3 c7c5"},
    {"Queens_Gambit", White, "d2d4 d7d5 c2c4 c7c6 g1f3 g8f6 b1c3 d5c4 a2a4 c8f5 e2e3 e7e6 f1c4 f8b4"},
    {"Queens_Gambit", White, "d2d4 d7d5 c2c4 d5c4 g1f3 g8f6 e2e3 e7e6 f1c4 c7c5 e1g1 a7a6 d1e2 b7b5 c4b3 c8b7"},
    {"Queens_Gambit", White, "d2d4 d7d5 c2c4 e7e6 b1c3 g8f6 g1f3 f8b4 c1g5 h7h6 g5h4 g7g5 h4g3 f6e4"},
    {"London_System", White, "d2d4 d7d5 g1f3 g8f6 c1f4 c7c5 e2e3 b8c6 c2c3 e7e6 b1d2 f8d6 f4g3 e8g8"},
    {"London_System", White, "d2d4 g8f6 g1f3 e7e6 c1f4 b7b6 e2e3 c8b7 f1d3 f8e7 b1d2 e8g8"},
    {"London_System", White, "d2d4 d7d5 c1f4 g8f6 e2e3 c7c5 c2c3 b8c6 b1d2 c8f5"},
    {"English_Opening", White, "c2c4 e7e5 b1c3 g8f6 g1f3 b8c6 g2g3 d7d5 c4d5 f6d5 f1g2 d5b6 e1g1 f8e7"},
    {"English_Opening", White, "c2c4 c7c5 g1f3 g8f6 b1c3 b8c6 g2g3 d7d5 c4d5 f6d5 f1g2 d5c7 e1g1 e7e6"},
    {"English_Opening", White, "c2c4 e7e6 b1c3 d7d5 d2d4 g8f6 g1f3 f8e7 c1f4 e8g8 e2e3 c7c5"},
    {"English_Opening", White, "c2c4 g8f6 b1c3 e7e5 g2g3 c7c6 f1g2 d7d5 c4d5 c6d5 d2d4 e5d4 d1d4 b8c6"},
    {"Reti_Opening", White, "g1f3 d7d5 c2c4 e7e6 g2g3 g8f6 f1g2 f8e7 e1g1 e8g8 b2b3 b7b6 c1b2 c8b7"},
    {"Reti_Opening", White, "g1f3 g8f6 c2c4 e7e6 b1c3 d7d5 d2d4 f8e7 c1f4 e8g8 e2e3 c7c5"},
    {"Kings_Indian_Attack", White, "g1f3 g8f6 g2g3 g7g6 f1g2 f8g7 e1g1 e8g8 d2d3 d7d6 b1d2 b8d7 e2e4 e7e5"},
    {"Kings_Indian_Attack", White, "g1f3 d7d5 g2g3 g8f6 f1g2 e7e6 e1g1 f8e7 d2d3 e8g8 b1d2 b8d7 e2e4 c7c5"},
    {"Kings_Indian_Attack", White, "g1f3 g8f6 g2g3 d7d5 f1g2 c7c6 e1g1 c8f5 d2d3 e7e6 b1d2 f8e7"},
    {"Catalan_Opening", White, "d2d4 g8f6 c2c4 e7e6 g1f3 d7d5 g2g3 f8e7 f1g2 e8g8 e1g1 d5c4 d1c2 a7a6"},
    {"Catalan_Opening", White, "d2d4 g8f6 g1f3 e7e6 g2g3 d7d5 f1g2 f8e7 e1g1 e8g8 c2c4 d5c4 d1c2 b7b6"},
    {"Alien_Gambit", White, "e2e4 c7c6 d2d4 d7d5 b1c3 d5e4 c3e4 g8f6 e4g5 h7h6 g5f7 e8f7 g1f3 c6c5 f1c4 e7e6 d1e2 c5d4 c1d2 b8c6 e1c1"},
    {"Alien_Gambit", White, "e2e4 c7c6 d2d4 d7d5 b1c3 d5e4 c3e4 g8f6 e4g5 h7h6 g5f7 e8f7 g1f3 c8g4 f3e5 f7g8 e5g4"},
    {"Alien_Gambit", White, "e2e4 c7c6 d2d4 d7d5 b1c3 d5e4 c3e4 g8f6 e4g5 h7h6 g5f7 e8f7 g1f3 c8g4 f3e5 f7e8 f1c4 g4d1 c4f7"},
    {"Alien_Gambit", White, "e2e4 c7c6 d2d4 d7d5 b1c3 d5e4 c3e4 g8f6 e4g5 h7h6 g5f7 e8f7 g1f3 c8f5 f3e5 f7g8 f1c4 e7e6 g2g4"},
    {"Alien_Gambit", White, "e2e4 c7c6 d2d4 d7d5 b1d2 d5e4 d2e4 g8f6 e4g5 h7h6 g5f7 e8f7 g1f3 c6c5 f1c4 e7e6 d1e2 c5d4 c1d2 b8c6 e1c1"},
    {"Sicilian_Defence", Black, "e2e4 c7c5 g1f3 d7d6 d2d4 c5d4 f3d4 g8f6 b1c3 a7a6 c1e3 e7e5 d4b3 c8e6"},
    {"Sicilian_Defence", Black, "e2e4 c7c5 g1f3 b8c6 d2d4 c5d4 f3d4 g8f6 b1c3 e7e5 d4b5 d7d6 c1g5 a7a6"},
    {"Sicilian_Defence", Black, "e2e4 c7c5 g1f3 d7d6 d2d4 c5d4 f3d4 g8f6 b1c3 a7a6 c1g5 e7e6 f2f4 f8e7 d1f3 d8c7"},
    {"Sicilian_Defence", Black, "e2e4 c7c5 g1f3 d7d6 d2d4 c5d4 f3d4 g8f6 b1c3 g7g6 c1e3 f8g7 f2f3 e8g8 d1d2 b8c6"},
    {"Sicilian_Defence", Black, "e2e4 c7c5 g1f3 b8c6 d2d4 c5d4 f3d4 g8f6 b1c3 e7e5 d4b5 d7d6 c1g5 a7a6 g5f6 g7f6"},
    {"Sicilian_Defence", Black, "e2e4 c7c5 b1c3 b8c6 g2g3 g7g6 f1g2 f8g7 d2d3 d7d6 f2f4 e7e6 g1f3 g8e7 e1g1 e8g8"},
    {"Caro_Kann_Defence", Black, "e2e4 c7c6 d2d4 d7d5 e4e5 c8f5 g1f3 e7e6 f1e2 c6c5 c2c3 b8c6 e1g1 g8e7"},
    {"Caro_Kann_Defence", Black, "e2e4 c7c6 d2d4 d7d5 b1c3 d5e4 c3e4 c8f5 e4g3 f5g6 g1f3 b8d7 h2h4 h7h6 h4h5 g6h7 f1d3 h7d3 d1d3 e7e6"},
    {"Caro_Kann_Defence", Black, "e2e4 c7c6 d2d4 d7d5 b1c3 g8f6 e4e5 f6d7 f2f4 e7e6 g1f3 c6c5 c1e3 c5d4"},
    {"French_Defence", Black, "e2e4 e7e6 d2d4 d7d5 b1c3 g8f6 c1g5 f8e7 e4e5 f6d7 g5e7 d8e7 g1f3 e8g8 f1d3 c7c5"},
    {"French_Defence", Black, "e2e4 e7e6 d2d4 d7d5 b1c3 g8f6 e4e5 f6d7 f2f4 c7c5 g1f3 b8c6 c1e3 f8e7 d1d2 e8g8"},
    {"French_Defence", Black, "e2e4 e7e6 d2d4 d7d5 b1d2 g8f6 e4e5 f6d7 f1d3 c7c5 c2c3 b8c6 g1e2 c5d4"},
    {"French_Defence", Black, "e2e4 e7e6 d2d4 d7d5 e4e5 c7c5 c2c3 b8c6 g1f3 d8b6 a2a3 c8d7 b2b4 c5d4 c3d4"},
    {"Scandinavian_Defence", Black, "e2e4 d7d5 e4d5 d8d5 b1c3 d5a5 d2d4 g8f6 g1f3 c8f5 f1c4 e7e6 c1d2 f8b4 d1e2 b8c6"},
    {"Scandinavian_Defence", Black, "e2e4 d7d5 e4d5 g8f6 d2d4 d8d5 g1f3 c8g4 f1e2 b8c6 e1g1 e7e6 c2c4 d5a5"},
    {"Scandinavian_Defence", Black, "e2e4 d7d5 e4d5 d8d5 b1c3 d5d8 d2d4 g8f6 g1f3 c8f5 f1c4 e7e6 e1g1 f8d6"},
    {"Scandinavian_Defence", Black, "e2e4 d7d5 e4d5 g8f6 d2d4 f6d5 g1f3 c8g4 f1e2 e7e6 e1g1 f8e7 c2c4 d5b6"},
    {"Alekhine_Defence", Black, "e2e4 g8f6 e4e5 f6d5 d2d4 d7d6 c2c4 d5b6 g1f3 g7g6 c1e3 f8g7 b1c3 b8c6"},
    {"Alekhine_Defence", Black, "e2e4 g8f6 e4e5 f6d5 g1f3 d7d6 d2d4 d6e5 f3e5 c8d7 f1c4 e7e6 b1c3 b8c6"},
    {"Alekhine_Defence", Black, "e2e4 g8f6 e4e5 f6d5 d2d4 d7d6 g1f3 d6e5 f3e5 e7e6 f1d3 b8c6 d1e2"},
    {"Pirc_Defence", Black, "e2e4 d7d6 d2d4 g8f6 b1c3 g7g6 f2f4 f8g7 g1f3 e8g8 f1d3 b8c6 e1g1 c8g4"},
    {"Pirc_Defence", Black, "e2e4 d7d6 d2d4 g8f6 b1c3 g7g6 g1f3 f8g7 f1e2 e8g8 e1g1 b8c6 c1e3 c8g4"},
    {"Pirc_Defence", Black, "e2e4 d7d6 d2d4 g8f6 b1c3 g7g6 c1e3 f8g7 d1d2 c7c6 f1d3 b8d7 g1f3 e8g8"},
    {"Modern_Defence", Black, "e2e4 g7g6 d2d4 f8g7 b1c3 d7d6 g1f3 c7c6 f1c4 g8f6 d1e2 e8g8"},
    {"Modern_Defence", Black, "e2e4 g7g6 d2d4 f8g7 g1f3 d7d6 c2c4 g8f6 b1c3 e8g8 f1e2 c8g4"},
    {"Modern_Defence", Black, "e2e4 g7g6 d2d4 f8g7 b1c3 d7d6 c1e3 g8f6 d1d2 e8g8 g1f3 c7c6"},
    {"Kings_Indian_Defence", Black, "d2d4 g8f6 c2c4 g7g6 b1c3 f8g7 e2e4 d7d6 g1f3 e8g8 f1e2 e7e5 e1g1 b8c6 d4d5 c6e7"},
    {"Kings_Indian_Defence", Black, "d2d4 g8f6 c2c4 g7g6 b1c3 f8g7 e2e4 d7d6 f2f3 e8g8 c1e3 e7e5 d4d5 c7c6 g1e2 c6d5"},
    {"Kings_Indian_Defence", Black, "d2d4 g8f6 c2c4 g7g6 b1c3 f8g7 g1f3 e8g8 e2e4 d7d6 f1e2 e7e5 e1g1 b8c6 d4d5 c6e7"},
    {"Kings_Indian_Defence", Black, "d2d4 g8f6 g1f3 g7g6 c2c4 f8g7 b1c3 e8g8 e2e4 d7d6 f1e2 e7e5 e1g1 b8c6 d4d5 c6e7"},
    {"Nimzo_Indian_Defence", Black, "d2d4 g8f6 c2c4 e7e6 b1c3 f8b4 e2e3 e8g8 f1d3 d7d5 g1f3 c7c5 e1g1 b8c6 a2a3 b4c3 b2c3 d5c4 d3c4 d8c7"},
    {"Nimzo_Indian_Defence", Black, "d2d4 g8f6 c2c4 e7e6 b1c3 f8b4 d1c2 e8g8 a2a3 b4c3 c2c3 b7b6 c1g5 c8b7 e2e3 c7c5"},
    {"Nimzo_Indian_Defence", Black, "d2d4 g8f6 c2c4 e7e6 b1c3 f8b4 e2e3 b7b6 f1d3 c8b7 g1f3 e8g8 e1g1 d7d5 c4d5 e6d5"},
    {"Queens_Gambit_Declined", Black, "d2d4 d7d5 c2c4 e7e6 b1c3 g8f6 c1g5 f8e7 e2e3 e8g8 g1f3 b8d7 f1d3 c7c5 e1g1 d5c4 d3c4 a7a6"},
    {"Queens_Gambit_Declined", Black, "d2d4 d7d5 c2c4 e7e6 g1f3 g8f6 b1c3 f8e7 c1f4 e8g8 e2e3 c7c5 d4c5 e7c5 d1c2 b8c6"},
    {"Queens_Gambit_Declined", Black, "d2d4 d7d5 c2c4 e7e6 b1c3 g8f6 g1f3 f8e7 c1g5 e8g8 e2e3 b8d7 f1d3 c7c5 e1g1 d5c4 d3c4 a7a6"},
    {"Queens_Gambit_Declined", Black, "d2d4 d7d5 c2c4 e7e6 b1c3 g8f6 g1f3 f8e7 c1f4 e8g8 e2e3 c7c5 d4c5 e7c5 d1c2 b8c6"},
    {"Slav_Defence", Black, "d2d4 d7d5 c2c4 c7c6 g1f3 g8f6 b1c3 e7e6 c1g5 h7h6 g5h4 d5c4 e2e4 g7g5 h4g3 b7b5"},
    {"Slav_Defence", Black, "d2d4 d7d5 c2c4 c7c6 g1f3 g8f6 b1c3 d5c4 a2a4 c8f5 e2e3 e7e6 f1c4 f8b4 e1g1 e8g8"},
    {"Slav_Defence", Black, "d2d4 d7d5 c2c4 c7c6 b1c3 g8f6 g1f3 e7e6 c1f4 f8e7 e2e3 e8g8 f1d3 b7b6"},
    {"Slav_Defence", Black, "d2d4 d7d5 c2c4 c7c6 g1f3 g8f6 b1c3 e7e6 e2e3 b8d7 f1d3 f8d6 e1g1 e8g8"},
    {"Dutch_Defence", Black, "d2d4 f7f5 g2g3 g8f6 f1g2 e7e6 g1f3 f8e7 e1g1 e8g8 c2c4 d7d6 b1c3 d8e8"},
    {"Dutch_Defence", Black, "d2d4 f7f5 g1f3 g8f6 c2c4 e7e6 g2g3 f8e7 f1g2 e8g8 e1g1 d7d6 b1c3 d8e8"},
    {"Dutch_Defence", Black, "d2d4 f7f5 c2c4 g8f6 b1c3 e7e6 g1f3 f8b4 c1g5 h7h6 g5h4 e8g8 e2e3 b7b6"},
    {"Benoni_Defence", Black, "d2d4 g8f6 c2c4 c7c5 d4d5 e7e6 b1c3 e6d5 c4d5 d7d6 e2e4 g7g6 g1f3 f8g7 f1e2 e8g8 e1g1 f6e8"},
    {"Benoni_Defence", Black, "d2d4 g8f6 c2c4 c7c5 d4d5 e7e6 b1c3 e6d5 c4d5 d7d6 e2e4 g7g6 g1f3 f8g7 f1e2 c8d7 e1g1 e8g8"},
    {"Grunfeld_Defence", Black, "d2d4 g8f6 c2c4 g7g6 b1c3 d7d5 c4d5 f6d5 e2e4 d5c3 b2c3 f8g7 g1f3 e8g8 f1c4 c7c5 e1g1 c5d4 c3d4"},
    {"Grunfeld_Defence", Black, "d2d4 g8f6 c2c4 g7g6 b1c3 d7d5 c4d5 f6d5 e2e4 d5c3 b2c3 f8g7 c1e3 c7c5 g1f3 d8a5 d1d2 c5d4"},
    {"Queens_Indian_Defence", Black, "d2d4 g8f6 c2c4 e7e6 g1f3 b7b6 g2g3 c8b7 f1g2 f8e7 e1g1 e8g8 b1c3 d7d5 c4d5 e6d5 c1f4 b8d7"},
    {"Queens_Indian_Defence", Black, "d2d4 g8f6 c2c4 e7e6 g1f3 b7b6 b1c3 f8b4 d1c2 c8b7 e2e4 d7d5 e4e5 f6e4 f1d3 h7h6"},
};

std::string lowerCopy(const std::string& text) {
    std::string result = text;
    for (char& character : result) {
        character = static_cast<char>(std::tolower(static_cast<unsigned char>(character)));
    }
    return result;
}

bool sameFamily(const char* family, const std::string& selected) {
    if (selected.empty() || lowerCopy(selected) == "auto") {
        return true;
    }
    return lowerCopy(family) == lowerCopy(selected);
}

Table buildTable() {
    Table table;
    for (const LineDef& line : Lines) {
        Board position;
        position.setStartPosition();
        std::istringstream stream(line.moves);
        std::string token;
        int ply = 0;
        while (stream >> token) {
            MoveList legal;
            movegen::generateLegal(position, legal);
            Move found = Move::none();
            for (int index = 0; index < legal.size; ++index) {
                const Move candidate = legal.moves[static_cast<std::size_t>(index)];
                if (moveName(candidate) == token) {
                    found = candidate;
                    break;
                }
            }
            if (found.isNone()) {
                break;
            }
            std::vector<Entry>& entries = table.positions[position.key()];
            bool merged = false;
            for (Entry& entry : entries) {
                if (entry.move == found && std::string(entry.family) == line.family) {
                    ++entry.weight;
                    merged = true;
                    break;
                }
            }
            if (!merged) {
                const char* label = line.family;
                for (const FamilyDef& family : Families) {
                    if (std::string(family.id) == line.family) {
                        label = family.label;
                        break;
                    }
                }
                entries.push_back({found, line.family, label, ply, 1});
            }
            position.makeMove(found);
            ++ply;
        }
    }
    return table;
}

const Table& table() {
    static const Table built = buildTable();
    return built;
}

std::vector<FamilyOption> optionsFor(Color side) {
    std::vector<FamilyOption> result;
    for (const FamilyDef& family : Families) {
        if (family.side == side) {
            result.push_back({family.id, family.label});
        }
    }
    return result;
}

struct Candidate {
    Move move;
    const char* label;
    int weight;
    int depth;
};

std::vector<Candidate> collect(const std::vector<Entry>& entries, const std::string& selected,
                               int bookDepth) {
    std::vector<Candidate> candidates;
    auto add = [&candidates, bookDepth](const Entry& entry) {
        if (entry.depth >= bookDepth) {
            return;
        }
        for (Candidate& candidate : candidates) {
            if (candidate.move == entry.move) {
                candidate.weight += entry.weight;
                return;
            }
        }
        candidates.push_back({entry.move, entry.label, entry.weight, entry.depth});
    };
    if (selected.empty() || lowerCopy(selected) == "auto") {
        for (const Entry& entry : entries) {
            add(entry);
        }
        return candidates;
    }
    bool matched = false;
    for (const Entry& entry : entries) {
        if (sameFamily(entry.family, selected)) {
            add(entry);
            matched = true;
        }
    }
    if (!matched) {
        for (const Entry& entry : entries) {
            add(entry);
        }
    }
    return candidates;
}

}

std::vector<FamilyOption> openingOptions() {
    return optionsFor(White);
}

std::vector<FamilyOption> defenseOptions() {
    return optionsFor(Black);
}

Move chooseMove(const Board& board, bool ownBook, int bookDepth, int bookVariety,
                const std::string& opening, const std::string& defense,
                std::string& info) {
    if (!ownBook || bookDepth <= 0) {
        return Move::none();
    }
    const Table& bookTable = table();
    const auto found = bookTable.positions.find(board.key());
    if (found == bookTable.positions.end()) {
        return Move::none();
    }
    const Color side = board.sideToMove();
    const std::string& selected = side == White ? opening : defense;
    std::vector<Candidate> candidates = collect(found->second, selected, bookDepth);
    if (candidates.empty()) {
        return Move::none();
    }
    MoveList legal;
    movegen::generateLegal(board, legal);
    std::vector<Candidate> legalCandidates;
    for (const Candidate& candidate : candidates) {
        bool isLegal = false;
        for (int index = 0; index < legal.size; ++index) {
            if (legal.moves[static_cast<std::size_t>(index)] == candidate.move) {
                isLegal = true;
                break;
            }
        }
        if (isLegal) {
            legalCandidates.push_back(candidate);
        }
    }
    if (legalCandidates.empty()) {
        return Move::none();
    }
    std::stable_sort(legalCandidates.begin(), legalCandidates.end(),
                     [](const Candidate& first, const Candidate& second) {
                         if (first.weight != second.weight) {
                             return first.weight > second.weight;
                         }
                         return first.move.raw() < second.move.raw();
                     });
    Candidate selectedCandidate = legalCandidates.front();
    if (bookVariety > 0 && legalCandidates.size() > 1) {
        thread_local std::mt19937 generator(std::random_device{}());
        std::uniform_int_distribution<int> chance(0, 99);
        if (chance(generator) < bookVariety) {
            std::vector<Candidate> alternatives(legalCandidates.begin() + 1, legalCandidates.end());
            int totalWeight = 0;
            for (const Candidate& candidate : alternatives) {
                totalWeight += candidate.weight;
            }
            std::uniform_int_distribution<int> pick(0, std::max(0, totalWeight - 1));
            int roll = pick(generator);
            for (const Candidate& candidate : alternatives) {
                roll -= candidate.weight;
                if (roll < 0) {
                    selectedCandidate = candidate;
                    break;
                }
            }
        }
    }
    info = std::string("book move ") + moveName(selectedCandidate.move) + " (" + selectedCandidate.label + ")";
    return selectedCandidate.move;
}

}
```

## `uci.hpp`

```cpp
#pragma once

#include "board.hpp"
#include "search.hpp"
#include "types.hpp"

#include <atomic>
#include <mutex>
#include <string>
#include <thread>

namespace yace {

class UciEngine {
public:
    UciEngine();
    ~UciEngine();

    void readLoop();
    void stopSearch();

private:
    void handleCommand(const std::string& line);
    void handlePosition(const std::string& line);
    void handleGo(const std::string& line);
    void handleSetOption(const std::string& line);
    void handleUci();
    void startSearch(const SearchLimits& limits);
    void println(const std::string& text);
    Move parseMove(const std::string& text) const;
    void quiesce();

    Board board_;
    SearchManager manager_;
    SearchSettings settings_{};
    std::thread searchThread_;
    std::atomic<bool> quit_{false};
    std::mutex outputMutex_;
    std::mutex commandMutex_;
};

}
```

## `uci.cpp`

```cpp
#include "uci.hpp"

#include "bitboard.hpp"
#include "book.hpp"
#include "movegen.hpp"

#include <algorithm>
#include <cctype>
#include <cstdlib>
#include <iostream>
#include <sstream>
#include <string>
#include <vector>

namespace yace {

UciEngine::UciEngine() {
    board_.setStartPosition();
    manager_.resizeTable(128);
    manager_.setInfoSink([this](const std::string& text) { println(text); });
}

UciEngine::~UciEngine() {
    quit_.store(true, std::memory_order_relaxed);
    quiesce();
}

void UciEngine::println(const std::string& text) {
    std::lock_guard<std::mutex> lock(outputMutex_);
    std::cout << text << '\n' << std::flush;
}

void UciEngine::stopSearch() {
    manager_.stop();
}

void UciEngine::quiesce() {
    if (searchThread_.joinable()) {
        manager_.stop();
        searchThread_.join();
    }
}

void UciEngine::readLoop() {
    std::string line;
    while (!quit_.load(std::memory_order_relaxed) && std::getline(std::cin, line)) {
        handleCommand(line);
    }
    quit_.store(true, std::memory_order_relaxed);
    quiesce();
}

void UciEngine::handleCommand(const std::string& line) {
    std::istringstream stream(line);
    std::string command;
    if (!(stream >> command)) {
        return;
    }
    if (command == "uci") {
        handleUci();
    } else if (command == "isready") {
        println("readyok");
    } else if (command == "setoption") {
        handleSetOption(line);
    } else if (command == "ucinewgame") {
        quiesce();
        settings_.plan = {};
        board_.setStartPosition();
        manager_.clearTable();
    } else if (command == "position") {
        handlePosition(line);
    } else if (command == "go") {
        handleGo(line);
    } else if (command == "stop") {
        stopSearch();
    } else if (command == "quit") {
        quit_.store(true, std::memory_order_relaxed);
        manager_.stop();
        quiesce();
    }
}

void UciEngine::handleUci() {
    println("id name YACE 1.5.1");
    println("id author YACE contributors");
    println("option name Hash type spin default 128 min 1 max 32768");
    println("option name Threads type spin default 1 min 1 max 128");
    println("option name Aggression type spin default 240 min 0 max 300");
    println("option name Contempt type spin default 15 min 0 max 200");
    println("option name SacrificeBias type spin default 240 min 0 max 300");
    println("option name EvalScale type spin default 625 min 200 max 2000");
    println("option name PlanRerank type spin default 1 min 0 max 1");
    println("option name OwnBook type check default true");
    println("option name BookDepth type spin default 20 min 1 max 40");
    println("option name BookVariety type spin default 25 min 0 max 100");
    std::string openingLine = "option name Opening type combo default Auto var Auto";
    for (const book::FamilyOption& option : book::openingOptions()) {
        openingLine += " var ";
        openingLine += option.id;
    }
    println(openingLine);
    std::string defenseLine = "option name Defense type combo default Auto var Auto";
    for (const book::FamilyOption& option : book::defenseOptions()) {
        defenseLine += " var ";
        defenseLine += option.id;
    }
    println(defenseLine);
    println("option name ThinkMode type combo default Auto var Auto var Instant var Fast var Balanced var Deep var Maximum");
    println("option name ThinkDepth type spin default 0 min 0 max 64");
    println("option name ThinkTime type spin default 0 min 0 max 300000");
    println("option name Clear Hash type button");
    println("uciok");
}

void UciEngine::handleSetOption(const std::string& line) {
    std::istringstream stream(line);
    std::vector<std::string> tokens;
    std::string token;
    while (stream >> token) {
        tokens.push_back(token);
    }
    auto join = [&tokens](std::size_t first, std::size_t last) {
        std::string result;
        for (std::size_t index = first; index < last; ++index) {
            if (!result.empty()) {
                result += ' ';
            }
            result += tokens[index];
        }
        return result;
    };
    std::string name;
    std::string value;
    std::size_t nameBegin = tokens.size();
    std::size_t valueBegin = tokens.size();
    for (std::size_t index = 0; index < tokens.size(); ++index) {
        if (tokens[index] == "name") {
            nameBegin = index + 1;
        } else if (tokens[index] == "value") {
            valueBegin = index + 1;
        }
    }
    if (valueBegin < tokens.size()) {
        name = join(nameBegin, valueBegin - 1);
        value = join(valueBegin, tokens.size());
    } else if (nameBegin < tokens.size()) {
        name = join(nameBegin, tokens.size());
    }
    if (name.empty()) {
        return;
    }
    quiesce();
    if (name == "Clear Hash") {
        manager_.clearTable();
        return;
    }
    if (value.empty()) {
        return;
    }
    if (name == "Aggression" || name == "Contempt" || name == "SacrificeBias" || name == "EvalScale") {
        manager_.clearTable();
    }
    settings_.plan = {};
    if (name == "Hash") {
        const int megabytes = std::clamp(std::atoi(value.c_str()), 1, 32768);
        settings_.hashMegabytes = megabytes;
        manager_.resizeTable(static_cast<std::size_t>(megabytes));
    } else if (name == "Threads") {
        settings_.threads = std::clamp(std::atoi(value.c_str()), 1, 128);
    } else if (name == "Aggression") {
        settings_.aggression = std::clamp(std::atoi(value.c_str()), 0, 300);
    } else if (name == "Contempt") {
        settings_.contempt = std::clamp(std::atoi(value.c_str()), 0, 200);
    } else if (name == "SacrificeBias") {
        settings_.sacrificeBias = std::clamp(std::atoi(value.c_str()), 0, 300);
    } else if (name == "EvalScale") {
        settings_.evalScale = std::clamp(std::atoi(value.c_str()), 200, 2000);
    } else if (name == "PlanRerank") {
        settings_.planRerank = std::clamp(std::atoi(value.c_str()), 0, 1) != 0;
    } else if (name == "OwnBook") {
        const std::string lowered = [&value]() {
            std::string text = value;
            for (char& character : text) {
                character = static_cast<char>(std::tolower(static_cast<unsigned char>(character)));
            }
            return text;
        }();
        settings_.ownBook = lowered == "true" || lowered == "1" || lowered == "yes" || lowered == "on";
    } else if (name == "BookDepth") {
        settings_.bookDepth = std::clamp(std::atoi(value.c_str()), 1, 40);
    } else if (name == "BookVariety") {
        settings_.bookVariety = std::clamp(std::atoi(value.c_str()), 0, 100);
    } else if (name == "Opening") {
        settings_.opening = value;
    } else if (name == "Defense") {
        settings_.defense = value;
    } else if (name == "ThinkMode") {
        std::string lowered = value;
        for (char& character : lowered) {
            character = static_cast<char>(std::tolower(static_cast<unsigned char>(character)));
        }
        if (lowered == "instant") {
            settings_.thinkMode = "Instant";
        } else if (lowered == "fast") {
            settings_.thinkMode = "Fast";
        } else if (lowered == "balanced") {
            settings_.thinkMode = "Balanced";
        } else if (lowered == "deep") {
            settings_.thinkMode = "Deep";
        } else if (lowered == "maximum") {
            settings_.thinkMode = "Maximum";
        } else {
            settings_.thinkMode = "Auto";
        }
    } else if (name == "ThinkDepth") {
        settings_.thinkDepth = std::clamp(std::atoi(value.c_str()), 0, 64);
    } else if (name == "ThinkTime") {
        settings_.thinkTime = std::clamp(std::atoi(value.c_str()), 0, 300000);
    }
}

Move UciEngine::parseMove(const std::string& text) const {
    std::string normalized = text;
    for (char& character : normalized) {
        character = static_cast<char>(std::tolower(static_cast<unsigned char>(character)));
    }
    MoveList list;
    movegen::generateLegal(board_, list);
    for (int index = 0; index < list.size; ++index) {
        if (moveName(list.moves[static_cast<std::size_t>(index)]) == normalized) {
            return list.moves[static_cast<std::size_t>(index)];
        }
    }
    return Move::none();
}

void UciEngine::handlePosition(const std::string& line) {
    quiesce();
    std::istringstream stream(line);
    std::string token;
    stream >> token;
    std::string setup;
    if (!(stream >> setup)) {
        return;
    }
    bool movesFollow = false;
    if (setup == "startpos") {
        board_.setStartPosition();
        if (stream >> token) {
            movesFollow = token == "moves";
        }
    } else if (setup == "fen") {
        std::vector<std::string> fields;
        while (stream >> token) {
            if (token == "moves") {
                movesFollow = true;
                break;
            }
            fields.push_back(token);
        }
        if (fields.size() < 4) {
            return;
        }
        std::string fenText;
        for (std::size_t index = 0; index < fields.size(); ++index) {
            if (index != 0) {
                fenText.push_back(' ');
            }
            fenText += fields[index];
        }
        if (!board_.setFen(fenText)) {
            board_.setStartPosition();
            println("info string invalid fen");
            return;
        }
    } else {
        return;
    }
    if (!movesFollow) {
        return;
    }
    std::string moveText;
    while (stream >> moveText) {
        const Move move = parseMove(moveText);
        if (move.isNone()) {
            break;
        }
        board_.makeMove(move);
    }
}

void UciEngine::startSearch(const SearchLimits& limits) {
    const Board root = board_;
    const SearchSettings settings = settings_;
    settings_.plan = {};
    searchThread_ = std::thread([this, root, limits, settings]() {
        if (!limits.infinite) {
            std::string bookInfo;
            const bool attacking = settings.aggression >= 180;
            const bool white = root.sideToMove() == White;
            const std::string& family = white ? settings.opening : settings.defense;
            const bool autoAttack = attacking && (family == "Auto" || family == "auto");
            const std::string opening = autoAttack && white
                ? (settings.sacrificeBias >= 200 ? "Scotch_Gambit" : "Scotch_Game")
                : settings.opening;
            const std::string defense = autoAttack && !white
                ? (root.pieces(White, Pawn) & squareBit(e4) ? "Sicilian_Defence" : "Kings_Indian_Defence")
                : settings.defense;
            const Move bookMove = book::chooseMove(root, settings.ownBook, settings.bookDepth,
                                                   settings.bookVariety, opening, defense, bookInfo);
            if (!bookMove.isNone()) {
                println("info string " + bookInfo);
                println("bestmove " + moveName(bookMove));
                return;
            }
        }
        const SearchResult result = manager_.search(root, limits, settings);
        if (!limits.infinite && settings.planRerank) {
            settings_.plan = result.nextPlan;
        }
        if (result.bestMove.isNone()) {
            println("bestmove 0000");
        } else {
            println("bestmove " + moveName(result.bestMove));
        }
    });
}

void UciEngine::handleGo(const std::string& line) {
    if (searchThread_.joinable()) {
        quiesce();
    }
    SearchLimits limits;
    limits.infinite = false;
    std::istringstream stream(line);
    std::string token;
    stream >> token;
    bool specified = false;
    while (stream >> token) {
        if (token == "depth") {
            int value = 0;
            if (stream >> value) {
                limits.depth = std::clamp(value, 1, MaxSearchPly - 8);
                specified = true;
            }
        } else if (token == "nodes") {
            std::uint64_t value = 0;
            if (stream >> value) {
                limits.nodes = value;
                specified = true;
            }
        } else if (token == "movetime") {
            std::int64_t value = 0;
            if (stream >> value) {
                limits.movetimeMilliseconds = std::max<std::int64_t>(1, value);
                specified = true;
            }
        } else if (token == "wtime") {
            std::int64_t value = 0;
            if (stream >> value) {
                limits.whiteTimeMilliseconds = std::max<std::int64_t>(0, value);
                specified = true;
            }
        } else if (token == "btime") {
            std::int64_t value = 0;
            if (stream >> value) {
                limits.blackTimeMilliseconds = std::max<std::int64_t>(0, value);
                specified = true;
            }
        } else if (token == "winc") {
            std::int64_t value = 0;
            if (stream >> value) {
                limits.whiteIncrementMilliseconds = std::max<std::int64_t>(0, value);
                specified = true;
            }
        } else if (token == "binc") {
            std::int64_t value = 0;
            if (stream >> value) {
                limits.blackIncrementMilliseconds = std::max<std::int64_t>(0, value);
                specified = true;
            }
        } else if (token == "movestogo") {
            int value = 0;
            if (stream >> value) {
                limits.movesToGo = std::max(0, value);
            }
        } else if (token == "infinite") {
            limits.infinite = true;
            specified = true;
        } else if (token == "ponder") {
            limits.infinite = true;
            limits.ponder = true;
            specified = true;
        }
    }
    if (!specified) {
        limits.infinite = true;
    }
    startSearch(limits);
}

}
```

## `main.cpp`

```cpp
#include "bitboard.hpp"
#include "datagen.hpp"
#include "uci.hpp"

#include <cstdlib>
#include <iostream>
#include <string>
#include <thread>

int main(int argc, char** argv) {
    yace::initializeBitboards();
    if (argc >= 5 && std::string(argv[1]) == "--datagen") {
        const int threads = std::atoi(argv[2]);
        const std::string bookPath = argv[3];
        const std::string outputPath = argv[4];
        return yace::datagen::run(threads, bookPath, outputPath);
    }
    if (argc >= 2) {
        std::cerr << "usage: yace [--datagen <threads> <book.epd> <output.bin>]" << std::endl;
        return 1;
    }
    yace::UciEngine engine;
    std::thread reader([&engine]() { engine.readLoop(); });
    reader.join();
    return 0;
}
```

## `incbin.h`

```cpp
#pragma once

#ifndef INCBIN_H
#define INCBIN_H

#define INCBIN_STRINGIZE_INNER(value) #value
#define INCBIN_STRINGIZE(value) INCBIN_STRINGIZE_INNER(value)
#define INCBIN_JOIN_INNER(first, second) first##second
#define INCBIN_JOIN(first, second) INCBIN_JOIN_INNER(first, second)
#define INCBIN_SYMBOL(NAME, SUFFIX) INCBIN_JOIN(INCBIN_JOIN(INCBIN_PREFIX, NAME), SUFFIX)
#define INCBIN_TEXT(NAME, SUFFIX) INCBIN_STRINGIZE(INCBIN_SYMBOL(NAME, SUFFIX))

#ifndef INCBIN_PREFIX
#define INCBIN_PREFIX g
#endif

#define INCBIN(NAME, FILENAME)                                                                  \
    __asm__(".section .rodata\n"                                                               \
            ".global " INCBIN_TEXT(NAME, Data) "\n"                                             \
            ".balign 64\n"                                                                      \
            INCBIN_TEXT(NAME, Data) ":\n"                                                       \
            ".incbin \"" FILENAME "\"\n"                                                        \
            ".global " INCBIN_TEXT(NAME, End) "\n"                                              \
            ".balign 64\n"                                                                      \
            INCBIN_TEXT(NAME, End) ":\n"                                                        \
            ".global " INCBIN_TEXT(NAME, Size) "\n"                                             \
            ".balign 8\n"                                                                       \
            INCBIN_TEXT(NAME, Size) ":\n"                                                       \
            ".int " INCBIN_TEXT(NAME, End) " - " INCBIN_TEXT(NAME, Data) "\n"                  \
            ".text\n");                                                                         \
    extern "C" const unsigned char INCBIN_SYMBOL(NAME, Data)[];                                \
    extern "C" const unsigned char* const INCBIN_SYMBOL(NAME, End);                            \
    extern "C" const unsigned int INCBIN_SYMBOL(NAME, Size)

#endif
```

