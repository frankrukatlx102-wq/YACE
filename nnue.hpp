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
constexpr int HiddenSize = 512;
constexpr int OutputSize = 1;
constexpr int Qa = 255;
constexpr int Qb = 64;
constexpr int Scale = 400;
constexpr std::size_t NetworkSize = static_cast<std::size_t>(InputSize) * HiddenSize * sizeof(std::int16_t)
                                   + HiddenSize * sizeof(std::int16_t)
                                   + 2 * HiddenSize * sizeof(std::int16_t)
                                   + sizeof(std::int16_t);

struct Network {
    std::array<std::int16_t, InputSize * HiddenSize> featureWeights;
    std::array<std::int16_t, HiddenSize> featureBias;
    std::array<std::int16_t, HiddenSize * 2> outputWeights;
    std::int16_t outputBias;
};

static_assert(sizeof(Network) == NetworkSize);

struct AccPair {
    std::uint16_t white;
    std::uint16_t black;
};

struct Delta {
    std::array<AccPair, 4> added{};
    std::array<AccPair, 4> removed{};
    int addedCount = 0;
    int removedCount = 0;

    void addFeature(Piece piece, Square square) noexcept;
    void removeFeature(Piece piece, Square square) noexcept;
};

struct alignas(64) Accumulator {
    std::array<std::int16_t, HiddenSize> white{};
    std::array<std::int16_t, HiddenSize> black{};
    bool ready = false;
};

class State {
public:
    State() : stack_(MaxGamePly + 8) {}

    void refresh(const Board& board) noexcept;
    void push(const Delta& delta) noexcept;
    void pop() noexcept;
    void reset() noexcept;

    const Accumulator& current() const noexcept {
        return stack_[static_cast<std::size_t>(index_)];
    }

    int evaluate(Color sideToMove) const noexcept;

private:
    std::vector<Accumulator> stack_;
    int index_ = 0;
};

bool usesEmbeddedNetwork() noexcept;
int evaluateForBoard(const Board& board) noexcept;

}

}
