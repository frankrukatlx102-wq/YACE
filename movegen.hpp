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
