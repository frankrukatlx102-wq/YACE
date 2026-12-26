#include "bitboard.hpp"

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

AttackTables& attacks() noexcept {
    return gAttackTables;
}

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

