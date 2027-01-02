#pragma once

#include "types.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <vector>

namespace yace {

class Board;

namespace nnue {

constexpr int InputSize = 768;
constexpr int HiddenSize = 640;
constexpr int InputBuckets = 5;
constexpr int OutputBuckets = 8;
constexpr int Qa = 255;
constexpr int Qb = 64;
constexpr int Scale = 400;
constexpr std::size_t NetworkSize = static_cast<std::size_t>(InputBuckets) * InputSize * HiddenSize * sizeof(std::int16_t)
                                   + HiddenSize * sizeof(std::int16_t)
                                   + OutputBuckets * 2 * HiddenSize * sizeof(std::int16_t)
                                   + OutputBuckets * sizeof(std::int16_t);

struct Network {
    std::array<std::int16_t, InputBuckets * InputSize * HiddenSize> featureWeights;
    std::array<std::int16_t, HiddenSize> featureBias;
    std::array<std::int16_t, OutputBuckets * HiddenSize * 2> outputWeights;
    std::array<std::int16_t, OutputBuckets> outputBias;
};

static_assert(sizeof(Network) == NetworkSize);

struct Feature {
    Piece piece;
    Square square;
};

struct Delta {
    std::array<Feature, 4> added{};
    std::array<Feature, 4> removed{};
    int addedCount = 0;
    int removedCount = 0;

    void addFeature(Piece piece, Square square) noexcept;
    void removeFeature(Piece piece, Square square) noexcept;
};

struct alignas(64) Accumulator {
    std::array<std::int16_t, HiddenSize> white{};
    std::array<std::int16_t, HiddenSize> black{};
    std::array<int, 2> kingBuckets{};
};

class State {
public:
    State() : stack_(MaxGamePly + 8) {}

    void refresh(const Board& board) noexcept;
    void push(const Board& board, const Delta& delta) noexcept;
    void pop() noexcept;
    void reset() noexcept;

    const Accumulator& current() const noexcept {
        return stack_[static_cast<std::size_t>(index_)];
    }

    int evaluate(const Board& board) const noexcept;

private:
    std::vector<Accumulator> stack_;
    int index_ = 0;
};

bool usesEmbeddedNetwork() noexcept;
int evaluateForBoard(const Board& board) noexcept;

}

}
