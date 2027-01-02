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

const Network& activeNetwork() noexcept {
#ifdef USE_EMBEDDED_NET
    return *reinterpret_cast<const Network*>(gEmbeddedNetData);
#else
    static const Network empty{};
    return empty;
#endif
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

#if defined(__AVX2__)
void updateAccumulator(const std::int16_t* source, std::int16_t* target,
                       const std::int16_t* added, const std::int16_t* removed,
                       const std::int16_t* captured) noexcept {
    for (int index = 0; index < HiddenSize; index += 16) {
        __m256i value = _mm256_load_si256(reinterpret_cast<const __m256i*>(source + index));
        value = _mm256_adds_epi16(value, _mm256_loadu_si256(reinterpret_cast<const __m256i*>(added + index)));
        value = _mm256_subs_epi16(value, _mm256_loadu_si256(reinterpret_cast<const __m256i*>(removed + index)));
        if (captured) {
            value = _mm256_subs_epi16(value, _mm256_loadu_si256(reinterpret_cast<const __m256i*>(captured + index)));
        }
        _mm256_store_si256(reinterpret_cast<__m256i*>(target + index), value);
    }
}
#endif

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

int kingBucket(const Board& board, Color perspective) noexcept {
    const Square king = board.kingSquare(perspective);
    const int rank = relativeRank(perspective, king);
    const int file = fileOf(king);
    const int inner = file >= 2 && file <= 5;
    const int bucket = rank >= 3 ? 4 : (rank == 0 ? 0 : 2) + inner;
    return bucket * 2 + (file >= 4);
}

const std::int16_t* weightsFor(Feature feature, Color perspective, int bucket) noexcept {
    const int mirror = (perspective == Black ? 56 : 0) ^ ((bucket & 1) ? 7 : 0);
    const int color = colorOf(feature.piece) == perspective ? 0 : 1;
    const int index = (bucket / 2) * InputSize + color * 384
                    + typeOf(feature.piece) * 64 + (feature.square ^ mirror);
    return featureRow(activeNetwork(), index);
}

using Layer = std::array<std::int16_t, HiddenSize>;

void rebuild(const Board& board, Color perspective, int bucket, Layer& target) noexcept {
    target = activeNetwork().featureBias;
    Bitboard pieces = board.occupied();
    while (pieces) {
        const Square square = popLeastSignificantBit(pieces);
        addRow(target, weightsFor({board.pieceOn(square), square}, perspective, bucket));
    }
}

void update(const Board& board, const Delta& delta, Color perspective,
            const Accumulator& source, Accumulator& target) noexcept {
    const int bucket = kingBucket(board, perspective);
    target.kingBuckets[perspective] = bucket;
    Layer& output = perspective == White ? target.white : target.black;
    if (bucket != source.kingBuckets[perspective]) {
        rebuild(board, perspective, bucket, output);
        return;
    }
    const Layer& input = perspective == White ? source.white : source.black;
#if defined(__AVX2__)
    if (delta.addedCount == 1 && (delta.removedCount == 1 || delta.removedCount == 2)) {
        updateAccumulator(input.data(), output.data(),
                          weightsFor(delta.added[0], perspective, bucket),
                          weightsFor(delta.removed[0], perspective, bucket),
                          delta.removedCount == 2 ? weightsFor(delta.removed[1], perspective, bucket) : nullptr);
        return;
    }
#endif
    output = input;
    for (int i = 0; i < delta.addedCount; ++i) {
        addRow(output, weightsFor(delta.added[i], perspective, bucket));
    }
    for (int i = 0; i < delta.removedCount; ++i) {
        subtractRow(output, weightsFor(delta.removed[i], perspective, bucket));
    }
}

}

bool usesEmbeddedNetwork() noexcept {
#ifdef USE_EMBEDDED_NET
    return gEmbeddedNetSize == (NetworkSize + 63) / 64 * 64;
#else
    return false;
#endif
}

void Delta::addFeature(Piece piece, Square square) noexcept {
    if (addedCount < static_cast<int>(added.size())) {
        added[static_cast<std::size_t>(addedCount++)] = {piece, square};
    }
}

void Delta::removeFeature(Piece piece, Square square) noexcept {
    if (removedCount < static_cast<int>(removed.size())) {
        removed[static_cast<std::size_t>(removedCount++)] = {piece, square};
    }
}

void State::refresh(const Board& board) noexcept {
    index_ = 0;
    if (!usesEmbeddedNetwork()) {
        return;
    }
    Accumulator& initial = stack_[0];
    for (Color side : {White, Black}) {
        initial.kingBuckets[side] = kingBucket(board, side);
        rebuild(board, side, initial.kingBuckets[side], side == White ? initial.white : initial.black);
    }
}

void State::push(const Board& board, const Delta& delta) noexcept {
    if (!usesEmbeddedNetwork() || index_ + 1 >= static_cast<int>(stack_.size())) {
        return;
    }
    const Accumulator& source = stack_[index_];
    Accumulator& target = stack_[++index_];
    if (delta.addedCount == 0 && delta.removedCount == 0) {
        target = source;
        return;
    }
    update(board, delta, White, source, target);
    update(board, delta, Black, source, target);
}

void State::pop() noexcept {
    if (index_ > 0) {
        --index_;
    }
}

void State::reset() noexcept {
    index_ = 0;
}

int State::evaluate(const Board& board) const noexcept {
    const Color sideToMove = board.sideToMove();
    if (!usesEmbeddedNetwork()) {
        return 0;
    }
    const Network& network = activeNetwork();
    const Accumulator& accumulator = current();
    const std::int16_t* us = sideToMove == White ? accumulator.white.data() : accumulator.black.data();
    const std::int16_t* them = sideToMove == White ? accumulator.black.data() : accumulator.white.data();
    const int bucket = (popcount(board.occupied()) - 2) / 4;
    const auto* weights = network.outputWeights.data() + bucket * 2 * HiddenSize;
    const std::int64_t raw = dotProduct(us, weights) + dotProduct(them, weights + HiddenSize);
    const std::int64_t biased = raw / Qa + network.outputBias[bucket];
    return static_cast<int>(biased * Scale / (Qa * Qb));
}

}

namespace yace::nnue {

int evaluateForBoard(const Board& board) noexcept {
    if (!usesEmbeddedNetwork()) {
        return evaluateFallback(board);
    }
    return board.nnueState().evaluate(board);
}

}
