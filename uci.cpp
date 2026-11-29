#include "uci.hpp"

#include "bitboard.hpp"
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
    settings_.threads = 1;
    settings_.hashMegabytes = 128;
    settings_.contempt = 85;
    settings_.aggression = 160;
    settings_.sacrificeBias = 100;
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
    println("id name YACE 1.1.0");
    println("id author YACE contributors");
    println("option name Hash type spin default 128 min 1 max 32768");
    println("option name Threads type spin default 1 min 1 max 128");
    println("option name Aggression type spin default 160 min 0 max 300");
    println("option name Contempt type spin default 85 min 0 max 200");
    println("option name SacrificeBias type spin default 100 min 0 max 300");
    println("uciok");
}

void UciEngine::handleSetOption(const std::string& line) {
    std::istringstream stream(line);
    std::vector<std::string> tokens;
    std::string token;
    while (stream >> token) {
        tokens.push_back(token);
    }
    std::string name;
    std::string value;
    for (std::size_t index = 0; index < tokens.size(); ++index) {
        if (tokens[index] == "name" && index + 1 < tokens.size()) {
            name = tokens[index + 1];
        }
        if (tokens[index] == "value" && index + 1 < tokens.size()) {
            value = tokens[index + 1];
        }
    }
    if (name.empty() || value.empty()) {
        return;
    }
    quiesce();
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
    searchThread_ = std::thread([this, root, limits, settings]() {
        const SearchResult result = manager_.search(root, limits, settings);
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
            specified = true;
        }
    }
    if (!specified) {
        limits.infinite = true;
    }
    startSearch(limits);
}

}
