#pragma once

#include "board.hpp"
#include "types.hpp"

#include <atomic>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <string>
#include <vector>

namespace yace {

struct SearchLimits {
    int depth = MaxSearchPly;
    std::uint64_t nodes = 0;
    std::int64_t movetimeMilliseconds = 0;
    std::int64_t whiteTimeMilliseconds = 0;
    std::int64_t blackTimeMilliseconds = 0;
    std::int64_t whiteIncrementMilliseconds = 0;
    std::int64_t blackIncrementMilliseconds = 0;
    int movesToGo = 0;
    bool infinite = false;
    bool ponder = false;
};

struct Continuation {
    std::uint64_t position = 0;
    Move move = Move::none();
};

using Plan = std::array<Continuation, 3>;

struct SearchSettings {
    int threads = 1;
    int hashMegabytes = 128;
    int contempt = 15;
    int aggression = 240;
    int sacrificeBias = 240;
    int evalScale = 625;
    bool planRerank = true;
    Plan plan{};
    bool ownBook = true;
    int bookDepth = 20;
    int bookVariety = 25;
    std::string opening = "Auto";
    std::string defense = "Auto";
    std::string thinkMode = "Auto";
    int thinkDepth = 0;
    int thinkTime = 0;
};

struct SearchResult {
    Move bestMove = Move::none();
    int score = 0;
    int depth = 0;
    std::uint64_t nodes = 0;
    bool completed = false;
    Plan nextPlan{};
};

struct TranspositionEntry {
    std::atomic<std::uint64_t> key{0};
    std::atomic<std::uint64_t> data{0};
};

static_assert(sizeof(TranspositionEntry) == 16);

struct TranspositionBucket {
    TranspositionEntry first;
    TranspositionEntry second;
};

static_assert(sizeof(TranspositionBucket) == 32);

struct TranspositionProbe {
    bool hit = false;
    int score = 0;
    int depth = 0;
    int bound = 0;
    int generation = 0;
    Move move = Move::none();
};

class TranspositionTable {
public:
    TranspositionTable();

    void resize(std::size_t megabytes);
    void clear();
    void newSearch();
    [[nodiscard]] TranspositionProbe probe(std::uint64_t key) const;
    void store(std::uint64_t key, Move move, int score, int depth, int bound);
    [[nodiscard]] int hashfull() const;

private:
    std::unique_ptr<TranspositionBucket[]> buckets_;
    std::size_t count_ = 0;
    std::size_t mask_ = 0;
    std::uint8_t generation_ = 0;
};

class SearchManager {
public:
    SearchManager();

    SearchResult search(const Board& root, const SearchLimits& limits, const SearchSettings& settings);
    void stop() noexcept;
    void clearTable();
    void resizeTable(std::size_t megabytes);
    void setInfoSink(std::function<void(const std::string&)> sink);
    [[nodiscard]] std::uint64_t nodes() const noexcept;

private:
    friend class SearchWorker;

    bool shouldStop() noexcept;
    void addNodes(std::uint64_t count) noexcept;
    void publish(const std::string& text);
    void prepareTiming(const Board& root, const SearchLimits& limits, double timeScale, int timeCapMs);

    TranspositionTable table_;
    std::atomic<bool> stop_{false};
    std::atomic<std::uint64_t> nodes_{0};
    std::function<void(const std::string&)> infoSink_;
    SearchLimits limits_{};
    std::chrono::steady_clock::time_point startTime_{};
    std::chrono::steady_clock::time_point softDeadline_{};
    std::chrono::steady_clock::time_point hardDeadline_{};
    bool softDeadlineActive_ = false;
    bool hardDeadlineActive_ = false;
    int hashMegabytes_ = 128;
};

}
