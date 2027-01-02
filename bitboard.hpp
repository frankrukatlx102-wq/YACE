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
