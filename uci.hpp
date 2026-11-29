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
