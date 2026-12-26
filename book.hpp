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
