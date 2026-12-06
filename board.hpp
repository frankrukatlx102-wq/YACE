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
