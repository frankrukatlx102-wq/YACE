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
