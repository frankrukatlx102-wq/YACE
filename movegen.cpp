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
