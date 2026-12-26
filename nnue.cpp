#include "nnue.hpp"

#include "board.hpp"

#ifdef USE_EMBEDDED_NET
#include "incbin.h"
INCBIN(EmbeddedNet, "yace.nnue");
#endif

#if defined(__AVX2__)
#include <immintrin.h>
#endif

#include <algorithm>
#include <cassert>
#include <cstring>
#include <limits>
#include <utility>

namespace yace::nnue {

namespace {

constexpr std::array<int, 6> FallbackMaterial = {100, 320, 330, 500, 900, 0};

Network makeFallbackNetwork() {
    Network network{};
    std::uint32_t state = 0x9e3779b9U;
    for (std::int16_t& weight : network.featureWeights) {
        state = state * 1664525U + 1013904223U;
        weight = static_cast<std::int16_t>((state >> 24) % 9) - 4;
    }
    for (std::int16_t& bias : network.featureBias) {
        state = state * 1664525U + 1013904223U;
        bias = static_cast<std::int16_t>((state >> 24) % 17) - 8;
    }
    for (std::int16_t& weight : network.outputWeights) {
        state = state * 1664525U + 1013904223U;
        weight = static_cast<std::int16_t>((state >> 24) % 33) - 16;
    }
    network.outputBias = 0;
    return network;
}

const Network* gActiveNetwork = nullptr;

const Network& activeNetwork() noexcept {
    if (gActiveNetwork == nullptr) {
#ifdef USE_EMBEDDED_NET
        if (gEmbeddedNetSize >= NetworkSize) {
            gActiveNetwork = reinterpret_cast<const Network*>(gEmbeddedNetData);
            return *gActiveNetwork;
        }
#endif
        static const Network fallback = makeFallbackNetwork();
        gActiveNetwork = &fallback;
    }
    return *gActiveNetwork;
}

const int16_t* featureRow(const Network& network, int index) noexcept {
    return network.featureWeights.data() + static_cast<std::size_t>(index) * HiddenSize;
}

int fallbackPieceSquare(PieceType type, Square square, Color color) noexcept {
    const int relativeRank = color == White ? rankOf(square) : 7 - rankOf(square);
    const int file = fileOf(square);
    const int distanceFromCenter = std::abs(file * 2 - 7) + std::abs(relativeRank * 2 - 7);
    int bonus = (14 - distanceFromCenter) * 2;
    if (type == Pawn) {
        bonus = relativeRank * 7 + (file >= 2 && file <= 5 ? 8 : 0);
    } else if (type == King) {
        bonus = relativeRank <= 1 ? 12 - std::abs(file * 2 - 6) : -relativeRank * 3;
    }
    return bonus;
}

int evaluateFallback(const Board& board) noexcept {
    int evaluation = 0;
    for (int index = 0; index < 64; ++index) {
        const Square square = static_cast<Square>(index);
        const Piece piece = board.pieceOn(square);
        if (piece == Empty) {
            continue;
        }
        const Color color = colorOf(piece);
        const PieceType type = typeOf(piece);
        const int sign = color == White ? 1 : -1;
        evaluation += sign * (FallbackMaterial[static_cast<int>(type)]
                              + fallbackPieceSquare(type, square, color));
    }
    evaluation += board.sideToMove() == White ? 12 : -12;
    return board.sideToMove() == White ? evaluation : -evaluation;
}

#if !defined(__AVX2__)
std::int64_t dotProductScalar(const std::int16_t* values, const std::int16_t* weights) noexcept {
    std::int64_t sum = 0;
    for (int index = 0; index < HiddenSize; ++index) {
        const std::int32_t value = std::clamp(static_cast<std::int32_t>(values[index]), 0, Qa);
        sum += static_cast<std::int64_t>(value * value) * weights[index];
    }
    return sum;
}
#endif

std::int64_t dotProduct(const std::int16_t* values, const std::int16_t* weights) noexcept {
#if defined(__AVX2__)
    const __m256i zero = _mm256_setzero_si256();
    const __m256i low = _mm256_setzero_si256();
    const __m256i high = _mm256_set1_epi16(Qa);
    __m256i sums = zero;
    for (int index = 0; index < HiddenSize; index += 16) {
        const __m256i accumulator = _mm256_loadu_si256(reinterpret_cast<const __m256i*>(values + index));
        const __m256i weightVector = _mm256_loadu_si256(reinterpret_cast<const __m256i*>(weights + index));
        const __m256i clamped = _mm256_min_epi16(_mm256_max_epi16(accumulator, low), high);
        const __m256i product = _mm256_mullo_epi16(clamped, weightVector);
        sums = _mm256_add_epi32(sums, _mm256_madd_epi16(product, clamped));
    }
    std::array<std::int32_t, 8> lanes{};
    _mm256_storeu_si256(reinterpret_cast<__m256i*>(lanes.data()), sums);
    std::int64_t total = 0;
    for (std::int32_t lane : lanes) {
        total += lane;
    }
    return total;
#else
    return dotProductScalar(values, weights);
#endif
}

void addRow(std::array<std::int16_t, HiddenSize>& accumulator, const std::int16_t* row) noexcept {
#if defined(__AVX2__)
    for (int index = 0; index < HiddenSize; index += 16) {
        __m256i value = _mm256_load_si256(reinterpret_cast<__m256i*>(accumulator.data() + index));
        const __m256i addition = _mm256_loadu_si256(reinterpret_cast<const __m256i*>(row + index));
        value = _mm256_adds_epi16(value, addition);
        _mm256_store_si256(reinterpret_cast<__m256i*>(accumulator.data() + index), value);
    }
#else
    for (int index = 0; index < HiddenSize; ++index) {
        const std::int32_t value = static_cast<std::int32_t>(accumulator[static_cast<std::size_t>(index)]) + row[index];
        accumulator[static_cast<std::size_t>(index)] = static_cast<std::int16_t>(
            std::clamp(value, static_cast<std::int32_t>(std::numeric_limits<std::int16_t>::min()),
                       static_cast<std::int32_t>(std::numeric_limits<std::int16_t>::max())));
    }
#endif
}

void subtractRow(std::array<std::int16_t, HiddenSize>& accumulator, const std::int16_t* row) noexcept {
#if defined(__AVX2__)
    for (int index = 0; index < HiddenSize; index += 16) {
        __m256i value = _mm256_load_si256(reinterpret_cast<__m256i*>(accumulator.data() + index));
        const __m256i subtraction = _mm256_loadu_si256(reinterpret_cast<const __m256i*>(row + index));
        value = _mm256_subs_epi16(value, subtraction);
        _mm256_store_si256(reinterpret_cast<__m256i*>(accumulator.data() + index), value);
    }
#else
    for (int index = 0; index < HiddenSize; ++index) {
        const std::int32_t value = static_cast<std::int32_t>(accumulator[static_cast<std::size_t>(index)]) - row[index];
        accumulator[static_cast<std::size_t>(index)] = static_cast<std::int16_t>(
            std::clamp(value, static_cast<std::int32_t>(std::numeric_limits<std::int16_t>::min()),
                       static_cast<std::int32_t>(std::numeric_limits<std::int16_t>::max())));
    }
#endif
}

AccPair indices(Piece piece, Square square) noexcept {
    const int base = static_cast<int>(typeOf(piece));
    const int color = static_cast<int>(colorOf(piece));
    const int white = color * 384 + base * 64 + static_cast<int>(square);
    const int black = (color ^ 1) * 384 + base * 64 + (static_cast<int>(square) ^ 56);
    return {static_cast<std::uint16_t>(white), static_cast<std::uint16_t>(black)};
}

}

bool usesEmbeddedNetwork() noexcept {
#ifdef USE_EMBEDDED_NET
    return gEmbeddedNetSize >= NetworkSize;
#else
    return false;
#endif
}

void Delta::addFeature(Piece piece, Square square) noexcept {
    if (addedCount < static_cast<int>(added.size())) {
        added[static_cast<std::size_t>(addedCount++)] = indices(piece, square);
    }
}

void Delta::removeFeature(Piece piece, Square square) noexcept {
    if (removedCount < static_cast<int>(removed.size())) {
        removed[static_cast<std::size_t>(removedCount++)] = indices(piece, square);
    }
}

void State::refresh(const Board& board) noexcept {
    const Network& network = activeNetwork();
    stack_[0].white = network.featureBias;
    stack_[0].black = network.featureBias;
    stack_[0].ready = true;
    for (int index = 0; index < 64; ++index) {
        const Square square = static_cast<Square>(index);
        const Piece piece = board.pieceOn(square);
        if (piece == Empty) {
            continue;
        }
        const AccPair features = indices(piece, square);
        addRow(stack_[0].white, featureRow(network, features.white));
        addRow(stack_[0].black, featureRow(network, features.black));
    }
    index_ = 0;
}

void State::push(const Delta& delta) noexcept {
    if (index_ + 1 >= static_cast<int>(stack_.size())) {
        return;
    }
    const Network& network = activeNetwork();
    Accumulator& target = stack_[static_cast<std::size_t>(index_ + 1)];
    const Accumulator& source = stack_[static_cast<std::size_t>(index_)];
    target = source;
    for (int index = 0; index < delta.addedCount; ++index) {
        const AccPair features = delta.added[static_cast<std::size_t>(index)];
        addRow(target.white, featureRow(network, features.white));
        addRow(target.black, featureRow(network, features.black));
    }
    for (int index = 0; index < delta.removedCount; ++index) {
        const AccPair features = delta.removed[static_cast<std::size_t>(index)];
        subtractRow(target.white, featureRow(network, features.white));
        subtractRow(target.black, featureRow(network, features.black));
    }
    target.ready = true;
    ++index_;
}

void State::pop() noexcept {
    if (index_ > 0) {
        --index_;
    }
}

void State::reset() noexcept {
    index_ = 0;
    stack_[0].ready = false;
}

int State::evaluate(Color sideToMove) const noexcept {
    if (!usesEmbeddedNetwork()) {
        return 0;
    }
    const Network& network = activeNetwork();
    const Accumulator& accumulator = current();
    const std::int16_t* us = sideToMove == White ? accumulator.white.data() : accumulator.black.data();
    const std::int16_t* them = sideToMove == White ? accumulator.black.data() : accumulator.white.data();
    const std::int64_t raw = dotProduct(us, network.outputWeights.data())
                           + dotProduct(them, network.outputWeights.data() + HiddenSize);
    const std::int64_t biased = raw + static_cast<std::int64_t>(network.outputBias) * Qa;
    return static_cast<int>((biased * Scale) / (static_cast<std::int64_t>(Qa) * Qa * Qb));
}

}

namespace yace::nnue {

int evaluateForBoard(const Board& board) noexcept {
    if (!usesEmbeddedNetwork()) {
        return evaluateFallback(board);
    }
    return board.nnueState().evaluate(board.sideToMove());
}

}
