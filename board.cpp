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
