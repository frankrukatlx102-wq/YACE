#include "search.hpp"

#include "movegen.hpp"
#include "nnue.hpp"

#include <algorithm>
#include <array>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <iomanip>
#include <limits>
#include <sstream>
#include <string>
#include <thread>
#include <utility>

namespace yace {

namespace {

constexpr int BoundUpper = 1;
constexpr int BoundLower = 2;
constexpr int BoundExact = 3;
constexpr int MaxHistory = 16384;

std::int16_t narrowScore(int value) noexcept {
    return static_cast<std::int16_t>(std::clamp(value, -32000, 32000));
}

std::uint64_t packEntryData(Move move, int score, int evaluation, int depth, int bound, int generation) noexcept {
    std::uint64_t data = move.raw();
    data |= static_cast<std::uint64_t>(static_cast<std::uint16_t>(narrowScore(score))) << 16;
    data |= static_cast<std::uint64_t>(static_cast<std::uint16_t>(narrowScore(evaluation))) << 32;
    data |= static_cast<std::uint64_t>(std::clamp(depth, 0, 255)) << 48;
    data |= static_cast<std::uint64_t>(std::clamp(bound, 0, 3)) << 56;
    data |= static_cast<std::uint64_t>(generation & 63) << 58;
    return data;
}

int unpackScore(std::uint64_t data) noexcept {
    return static_cast<std::int16_t>((data >> 16) & 0xffff);
}

int unpackEvaluation(std::uint64_t data) noexcept {
    return static_cast<std::int16_t>((data >> 32) & 0xffff);
}

int unpackDepth(std::uint64_t data) noexcept {
    return static_cast<int>((data >> 48) & 0xff);
}

int unpackBound(std::uint64_t data) noexcept {
    return static_cast<int>((data >> 56) & 3);
}

int unpackGeneration(std::uint64_t data) noexcept {
    return static_cast<int>((data >> 58) & 63);
}

std::string scoreText(int score) {
    if (score >= MateBound) {
        return "mate " + std::to_string((MateScore - score + 1) / 2);
    }
    if (score <= -MateBound) {
        return "mate " + std::to_string(-(MateScore + score + 1) / 2);
    }
    return "cp " + std::to_string(score);
}

}

TranspositionTable::TranspositionTable() {
    resize(1);
}

void TranspositionTable::resize(std::size_t megabytes) {
    const std::size_t bytes = std::max<std::size_t>(1, megabytes) * 1024 * 1024;
    std::size_t requested = std::max<std::size_t>(1, bytes / sizeof(TranspositionEntry));
    std::size_t count = 1;
    while (count <= requested / 2 && count < (std::size_t{1} << 26)) {
        count <<= 1;
    }
    count_ = count;
    mask_ = count_ - 1;
    entries_ = std::make_unique<TranspositionEntry[]>(count_);
    generation_ = 0;
}

void TranspositionTable::clear() {
    for (std::size_t index = 0; index < count_; ++index) {
        entries_[index].key.store(0, std::memory_order_relaxed);
        entries_[index].data.store(0, std::memory_order_relaxed);
    }
    generation_ = 0;
}

void TranspositionTable::newSearch() {
    generation_ = static_cast<std::uint8_t>((generation_ + 1) & 63);
}

TranspositionProbe TranspositionTable::probe(std::uint64_t key) const {
    TranspositionProbe result;
    if (count_ == 0) {
        return result;
    }
    const TranspositionEntry& entry = entries_[key & mask_];
    const std::uint64_t storedKey = entry.key.load(std::memory_order_relaxed);
    if (storedKey == 0 || storedKey != key) {
        return result;
    }
    const std::uint64_t data = entry.data.load(std::memory_order_relaxed);
    result.hit = true;
    result.move = Move(static_cast<std::uint16_t>(data & 0xffff));
    result.score = unpackScore(data);
    result.evaluation = unpackEvaluation(data);
    result.depth = unpackDepth(data);
    result.bound = unpackBound(data);
    result.generation = unpackGeneration(data);
    return result;
}

void TranspositionTable::store(std::uint64_t key, Move move, int score, int evaluation, int depth, int bound) {
    if (count_ == 0) {
        return;
    }
    TranspositionEntry& entry = entries_[key & mask_];
    const std::uint64_t oldKey = entry.key.load(std::memory_order_relaxed);
    const std::uint64_t oldData = entry.data.load(std::memory_order_relaxed);
    if (oldKey != 0 && oldKey != key) {
        const int oldDepth = unpackDepth(oldData);
        const int oldGeneration = unpackGeneration(oldData);
        if (oldGeneration == generation_ && depth + 2 < oldDepth) {
            return;
        }
    }
    const std::uint64_t data = packEntryData(move, score, evaluation, depth, bound, generation_);
    entry.data.store(data, std::memory_order_relaxed);
    entry.key.store(key, std::memory_order_relaxed);
}

int TranspositionTable::hashfull() const {
    if (count_ == 0) {
        return 0;
    }
    const std::size_t sample = std::min<std::size_t>(count_, 1000);
    int occupied = 0;
    for (std::size_t index = 0; index < sample; ++index) {
        const std::uint64_t data = entries_[index].data.load(std::memory_order_relaxed);
        if (unpackGeneration(data) == generation_ && unpackDepth(data) > 0) {
            ++occupied;
        }
    }
    return occupied * 1000 / static_cast<int>(sample);
}

class SearchWorker {
public:
    SearchWorker(SearchManager& manager, const Board& root, const SearchSettings& settings,
                 const SearchLimits& limits, int id, bool main)
        : manager_(manager),
          board_(root),
          settings_(settings),
          limits_(limits),
          id_(id),
          main_(main),
          rootColor_(root.sideToMove()),
          rootMaterial_(root.materialDifference(rootColor_)),
          rootHadQueen_(root.hasQueen(root.sideToMove())) {
        history_.fill({});
        captureHistory_.fill({});
        killers_.fill(std::array<Move, 2>{Move::none(), Move::none()});
        counterMoves_.fill({});
        continuationHistory_.fill(0);
        rootMoves_.fill(Move::none());
        moveStack_.fill(Move::none());
        staticEvaluations_.fill(NoScore);
        rootPv_.fill(Move::none());
        pvLength_.fill(0);
        for (auto& line : pvTable_) {
            line.fill(Move::none());
        }
    }

    SearchResult run();

private:
    int negamax(int depth, int alpha, int beta, int ply, bool isPv, bool cutNode);
    int quiescence(int alpha, int beta, int ply);
    int rootSearch(int depth, int alpha, int beta);
    int evaluate();
    int aggressiveBonus(int evaluationFromRoot);
    int kingDangerForRoot(int& attackedZoneSquares) const;
    int pawnStormForRoot() const;
    int openLineBonusForRoot() const;
    int complexityForRoot() const;
    int effectiveContempt() const;
    int drawValue() const;
    int searchDepthLimit() const;
    bool targetInEnemyKingZone(Move move) const;
    bool seeAtLeast(Move move, int threshold) const;
    int seeValue(Move move) const;
    Bitboard attackersTo(Square square, Color color, Bitboard occupancy, Bitboard ignored) const;
    int leastValuableAttacker(Bitboard attackers, Color color, Square& square, PieceType& type) const;
    void scoreMoves(std::array<ScoredMove, MaxMoves>& moves, int& count, Move ttMove, int ply);
    void updateQuietHistory(Color side, Move move, int bonus);
    void updateCaptureHistory(Color side, Move move, PieceType captured, int bonus);
    int& continuationEntry(Piece piece, Square to, Piece previousPiece, Square previousTo);
    void updateContinuation(Piece piece, Square to, Piece previousPiece, Square previousTo, int bonus);
    void checkLimits();
    void reportIteration(int depth, int score, int elapsedMilliseconds, bool mainWorker);
    void buildPrincipalVariation(Move bestMove);
    void orderRootMoves(Move ttMove);
    void addNode();

    SearchManager& manager_;
    Board board_;
    SearchSettings settings_;
    SearchLimits limits_;
    int id_ = 0;
    bool main_ = false;
    Color rootColor_ = White;
    int rootMaterial_ = 0;
    bool rootHadQueen_ = false;

    std::uint64_t localNodes_ = 0;
    int selectiveDepth_ = 0;
    int completedDepth_ = 0;
    int bestScore_ = -Infinity;
    Move bestMove_ = Move::none();
    Move currentBestMove_ = Move::none();
    bool stopped_ = false;

    std::array<Move, MaxMoves> rootMoves_{};
    int rootCount_ = 0;

    std::array<std::array<std::array<int, 64>, 64>, 2> history_{};
    std::array<std::array<std::array<int, 6>, 64>, 2> captureHistory_{};
    std::array<std::array<Move, 2>, MaxSearchPly + 8> killers_{};
    std::array<std::array<std::array<Move, 64>, 64>, 2> counterMoves_{};
    std::array<int, 12 * 64 * 12 * 64> continuationHistory_{};
    std::array<Move, MaxSearchPly + 8> moveStack_{};
    std::array<int, MaxSearchPly + 8> staticEvaluations_{};
    std::array<std::array<Move, MaxPvLength>, MaxPvLength> pvTable_{};
    std::array<int, MaxPvLength> pvLength_{};
    std::array<Move, MaxPvLength> rootPv_{};
    int rootPvLength_ = 0;
};

void SearchWorker::addNode() {
    ++localNodes_;
    if ((localNodes_ & 1023) == 0) {
        manager_.addNodes(1024);
        if (manager_.shouldStop()) {
            stopped_ = true;
        }
    }
}

void SearchWorker::checkLimits() {
    if (manager_.stop_.load(std::memory_order_relaxed)) {
        stopped_ = true;
    }
}

int SearchWorker::searchDepthLimit() const {
    return std::clamp(limits_.depth, 1, MaxSearchPly - 8);
}

void SearchWorker::orderRootMoves(Move ttMove) {
    std::array<ScoredMove, MaxMoves> scored{};
    for (int index = 0; index < rootCount_; ++index) {
        const Move move = rootMoves_[static_cast<std::size_t>(index)];
        int score = 0;
        if (move == ttMove) {
            score = 1'000'000;
        } else if (move.isCapture()) {
            const Piece victim = board_.pieceOn(move.to());
            score = 500'000 + (victim == Empty ? 100 : pieceValue(typeOf(victim)));
        } else if (move.isPromotion()) {
            score = 600'000 + pieceValue(move.promotionType());
        } else {
            score = history_[static_cast<std::size_t>(rootColor_)][move.from()][move.to()];
            if (targetInEnemyKingZone(move)) {
                score += 2'000;
            }
        }
        scored[static_cast<std::size_t>(index)] = {move, score};
    }
    std::stable_sort(scored.begin(), scored.begin() + rootCount_,
                     [](const ScoredMove& first, const ScoredMove& second) {
                         return first.score > second.score;
                     });
    for (int index = 0; index < rootCount_; ++index) {
        rootMoves_[static_cast<std::size_t>(index)] = scored[static_cast<std::size_t>(index)].move;
    }
}

void SearchWorker::updateQuietHistory(Color side, Move move, int bonus) {
    int& entry = history_[static_cast<std::size_t>(side)][move.from()][move.to()];
    entry += bonus - entry * std::abs(bonus) / MaxHistory;
    entry = std::clamp(entry, -MaxHistory, MaxHistory);
}

void SearchWorker::updateCaptureHistory(Color side, Move move, PieceType captured, int bonus) {
    int& entry = captureHistory_[static_cast<std::size_t>(side)][move.to()][static_cast<std::size_t>(captured)];
    entry += bonus - entry * std::abs(bonus) / MaxHistory;
    entry = std::clamp(entry, -MaxHistory, MaxHistory);
}

int& SearchWorker::continuationEntry(Piece piece, Square to, Piece previousPiece, Square previousTo) {
    const std::size_t index = ((static_cast<std::size_t>(piece) * 64 + static_cast<std::size_t>(to)) * 12
                             + static_cast<std::size_t>(previousPiece)) * 64
                            + static_cast<std::size_t>(previousTo);
    return continuationHistory_[index];
}

void SearchWorker::updateContinuation(Piece piece, Square to, Piece previousPiece, Square previousTo, int bonus) {
    if (!isPiece(piece) || !isPiece(previousPiece)) {
        return;
    }
    int& entry = continuationEntry(piece, to, previousPiece, previousTo);
    entry += bonus - entry * std::abs(bonus) / MaxHistory;
    entry = std::clamp(entry, -MaxHistory, MaxHistory);
}

void SearchWorker::reportIteration(int depth, int score, int elapsedMilliseconds, bool mainWorker) {
    if (!mainWorker) {
        return;
    }
    const std::uint64_t nodes = std::max<std::uint64_t>(1, manager_.nodes() + (localNodes_ & 1023));
    const std::uint64_t nps = nodes * 1000 / static_cast<std::uint64_t>(std::max(1, elapsedMilliseconds));
    std::ostringstream stream;
    stream << "info depth " << depth
           << " seldepth " << std::max(depth, selectiveDepth_)
           << " score " << scoreText(score)
           << " nodes " << nodes
           << " nps " << nps
           << " hashfull " << manager_.table_.hashfull()
           << " time " << elapsedMilliseconds
           << " pv";
    for (int index = 0; index < pvLength_[0]; ++index) {
        const Move move = pvTable_[0][static_cast<std::size_t>(index)];
        if (move.isNone()) {
            break;
        }
        stream << ' ' << moveName(move);
    }
    manager_.publish(stream.str());
}

void SearchWorker::buildPrincipalVariation(Move bestMove) {
    pvTable_[0][0] = bestMove;
    pvLength_[0] = std::max(1, rootPvLength_);
    for (int index = 0; index < rootPvLength_; ++index) {
        pvTable_[0][static_cast<std::size_t>(index)] = rootPv_[static_cast<std::size_t>(index)];
    }
    pvTable_[0][0] = bestMove;
}

SearchResult SearchWorker::run() {
    MoveList legal;
    movegen::generateLegal(board_, legal);
    rootCount_ = legal.size;
    for (int index = 0; index < rootCount_; ++index) {
        rootMoves_[static_cast<std::size_t>(index)] = legal.moves[static_cast<std::size_t>(index)];
    }
    if (rootCount_ == 0) {
        SearchResult result;
        result.score = board_.inCheck() ? matedDistance(0) : -effectiveContempt();
        result.completed = true;
        result.nodes = manager_.nodes();
        if (main_) {
            manager_.stop_.store(true, std::memory_order_relaxed);
        }
        return result;
    }
    if (id_ > 0 && rootCount_ > 1) {
        std::rotate(rootMoves_.begin(), rootMoves_.begin() + (id_ % rootCount_), rootMoves_.begin() + rootCount_);
    }
    orderRootMoves(manager_.table_.probe(board_.key()).move);
    bestMove_ = rootMoves_[0];
    currentBestMove_ = bestMove_;

    const int maxDepth = searchDepthLimit();
    int previousScore = 0;
    for (int depth = 1; depth <= maxDepth; ++depth) {
        if (manager_.stop_.load(std::memory_order_relaxed) || stopped_) {
            break;
        }
        orderRootMoves(manager_.table_.probe(board_.key()).move);
        int alpha = -Infinity;
        int beta = Infinity;
        int window = 18;
        if (depth >= 4) {
            alpha = std::max(-Infinity, previousScore - window);
            beta = std::min(Infinity, previousScore + window);
        }
        int score = 0;
        int aspirationFailures = 0;
        while (true) {
            score = rootSearch(depth, alpha, beta);
            if (stopped_ || manager_.stop_.load(std::memory_order_relaxed)) {
                break;
            }
            if (score <= alpha) {
                beta = (alpha + beta) / 2;
                alpha = std::max(-Infinity, score - window);
                window = std::min(400, window * 2);
                ++aspirationFailures;
            } else if (score >= beta) {
                beta = std::min(Infinity, score + window);
                window = std::min(400, window * 2);
                ++aspirationFailures;
            } else {
                break;
            }
            if (aspirationFailures > 8) {
                alpha = -Infinity;
                beta = Infinity;
            }
        }
        if (stopped_ || manager_.stop_.load(std::memory_order_relaxed)) {
            break;
        }
        previousScore = score;
        bestScore_ = score;
        bestMove_ = currentBestMove_;
        completedDepth_ = depth;
        buildPrincipalVariation(bestMove_);
        const auto elapsed = std::chrono::duration_cast<std::chrono::milliseconds>(
            std::chrono::steady_clock::now() - manager_.startTime_).count();
        reportIteration(depth, score, static_cast<int>(elapsed), main_);
        if (main_ && manager_.softDeadlineActive_ && std::chrono::steady_clock::now() >= manager_.softDeadline_) {
            break;
        }
        if (!limits_.infinite
            && (score >= MateBound - MaxSearchPly || score <= -MateBound + MaxSearchPly)) {
            break;
        }
    }
    if (main_) {
        manager_.addNodes(localNodes_ & 1023);
        manager_.stop_.store(true, std::memory_order_relaxed);
    }
    SearchResult result;
    result.bestMove = bestMove_;
    result.score = bestScore_ == -Infinity ? 0 : bestScore_;
    result.depth = completedDepth_;
    result.nodes = manager_.nodes();
    result.completed = completedDepth_ > 0;
    return result;
}

int SearchWorker::effectiveContempt() const {
    const int scale = std::clamp((board_.phase() - 4) * 100 / 20, 0, 100);
    return std::max(0, settings_.contempt) * scale / 100;
}

int SearchWorker::drawValue() const {
    const int contempt = effectiveContempt();
    return board_.sideToMove() == rootColor_ ? -contempt : contempt;
}

int SearchWorker::evaluate() {
    int evaluation = nnue::evaluateForBoard(board_);
    if (nnue::usesEmbeddedNetwork()) {
        evaluation = evaluation * (700 + board_.totalMaterial() / 32) / 1024;
    }
    evaluation += 9;
    const int whiteEvaluation = board_.sideToMove() == White ? evaluation : -evaluation;
    const int rootEvaluation = rootColor_ == White ? whiteEvaluation : -whiteEvaluation;
    const int bonus = aggressiveBonus(rootEvaluation);
    const int adjustedWhite = whiteEvaluation + (rootColor_ == White ? bonus : -bonus);
    const int result = board_.sideToMove() == White ? adjustedWhite : -adjustedWhite;
    return std::clamp(result, -MateBound + 1, MateBound - 1);
}

bool SearchWorker::targetInEnemyKingZone(Move move) const {
    const Square king = board_.kingSquare(opposite(rootColor_));
    const Bitboard zone = kingAttacks(king) | squareBit(king);
    return (zone & squareBit(move.to())) != 0;
}

int SearchWorker::kingDangerForRoot(int& attackedZoneSquares) const {
    attackedZoneSquares = 0;
    const Color enemy = opposite(rootColor_);
    const Square king = board_.kingSquare(enemy);
    const Bitboard zone = kingAttacks(king) | squareBit(king);
    int weight = 0;
    int otherPieces = 0;
    int pawns = 0;
    bool queen = false;
    for (PieceType type : {Knight, Bishop, Rook, Queen}) {
        Bitboard pieces = board_.pieces(rootColor_, type);
        while (pieces != 0) {
            const Square square = popLeastSignificantBit(pieces);
            Bitboard attacks = 0;
            if (type == Knight) {
                attacks = knightAttacks(square);
            } else if (type == Bishop) {
                attacks = bishopAttacks(square, board_.occupied());
            } else if (type == Rook) {
                attacks = rookAttacks(square, board_.occupied());
            } else {
                attacks = queenAttacks(square, board_.occupied());
            }
            const Bitboard hit = attacks & zone;
            if (hit != 0) {
                attackedZoneSquares += popcount(hit);
                if (type == Queen) {
                    queen = true;
                    weight += 5;
                } else if (type == Rook) {
                    weight += 3;
                    ++otherPieces;
                } else {
                    weight += 2;
                    ++otherPieces;
                }
            }
        }
    }
    Bitboard pawnPieces = board_.pieces(rootColor_, Pawn);
    while (pawnPieces != 0) {
        const Square square = popLeastSignificantBit(pawnPieces);
        if ((pawnAttacks(rootColor_, square) & zone) != 0) {
            ++pawns;
        }
    }
    int danger = weight * 9 + attackedZoneSquares * 9 + pawns * 5;
    if (queen && otherPieces >= 2) {
        danger += danger * danger / 600;
    }
    return danger;
}

int SearchWorker::pawnStormForRoot() const {
    const Color enemy = opposite(rootColor_);
    const Square enemyKing = board_.kingSquare(enemy);
    if (relativeRank(enemy, enemyKing) > 1) {
        return 0;
    }
    const int kingFile = fileOf(enemyKing);
    int bonus = 0;
    for (int file = std::max(0, kingFile - 1); file <= std::min(7, kingFile + 1); ++file) {
        Bitboard pawns = board_.pieces(rootColor_, Pawn) & fileBitboard(file);
        while (pawns != 0) {
            const Square square = popLeastSignificantBit(pawns);
            const int relative = relativeRank(rootColor_, square);
            if (relative >= 4) {
                bonus += (relative - 3) * 9;
            }
            if (file == kingFile) {
                bonus += 4;
            }
        }
    }
    return std::min(80, bonus);
}

int SearchWorker::openLineBonusForRoot() const {
    const Color enemy = opposite(rootColor_);
    const Square enemyKing = board_.kingSquare(enemy);
    const int kingFile = fileOf(enemyKing);
    const Bitboard majors = board_.pieces(rootColor_, Rook) | board_.pieces(rootColor_, Queen);
    int bonus = 0;
    for (int file = std::max(0, kingFile - 1); file <= std::min(7, kingFile + 1); ++file) {
        const Bitboard fileBoard = fileBitboard(file);
        const Bitboard allPawns = board_.pieces(Pawn) & fileBoard;
        const Bitboard ownPawns = board_.pieces(rootColor_, Pawn) & fileBoard;
        if (allPawns == 0) {
            bonus += 14;
        } else if (ownPawns == 0) {
            bonus += 7;
        }
        if (ownPawns == 0 && (majors & fileBoard) != 0) {
            bonus += 8;
        }
    }
    return std::min(50, bonus);
}

int SearchWorker::complexityForRoot() const {
    int complexity = 0;
    const Color enemy = opposite(rootColor_);
    for (Color color : {White, Black}) {
        for (PieceType type : {Knight, Bishop, Rook, Queen}) {
            Bitboard pieces = board_.pieces(color, type);
            while (pieces != 0) {
                const Square square = popLeastSignificantBit(pieces);
                if (board_.isSquareAttacked(square, opposite(color))) {
                    const bool defended = board_.isSquareAttacked(square, color);
                    const int weight = color == enemy ? 2 : 1;
                    complexity += weight * (defended ? 1 : 2);
                }
            }
        }
    }
    for (int file = 2; file <= 5; ++file) {
        if ((board_.pieces(Pawn) & fileBitboard(file)) == 0) {
            complexity += 2;
        }
    }
    return std::min(36, complexity);
}

int SearchWorker::aggressiveBonus(int evaluationFromRoot) {
    const int aggression = std::max(0, settings_.aggression);
    const int sacrificeBias = std::max(0, settings_.sacrificeBias);
    if (aggression == 0 && sacrificeBias == 0) {
        return 0;
    }
    int attackedSquares = 0;
    const int danger = kingDangerForRoot(attackedSquares);
    const int storm = pawnStormForRoot();
    const int lines = openLineBonusForRoot();
    const int complexity = complexityForRoot();
    const int attack = danger + storm * 2 + lines + complexity;
    int bonus = attack * aggression / 180;
    const int currentMaterial = board_.materialDifference(rootColor_);
    const int deficit = rootMaterial_ - currentMaterial;
    if (deficit > 60 && board_.totalMaterial() > 2200) {
        const int trust = std::max(0, evaluationFromRoot + attack / 2 + 60);
        const std::int64_t amount = static_cast<std::int64_t>(sacrificeBias)
                                  * std::min(deficit, 600)
                                  * std::min(trust, 500)
                                  / (600 * 300);
        bonus += static_cast<int>(std::min<std::int64_t>(180, amount));
    }
    if (rootHadQueen_ && !board_.hasQueen(rootColor_)
        && danger < 70 && std::abs(currentMaterial) < 350
        && board_.totalMaterial() > 1800) {
        bonus -= 45;
    }
    return std::clamp(bonus, -180, 450);
}

Bitboard SearchWorker::attackersTo(Square square, Color color, Bitboard occupancy, Bitboard ignored) const {
    Bitboard result = 0;
    result |= pawnAttacks(opposite(color), square) & board_.pieces(color, Pawn);
    result |= knightAttacks(square) & board_.pieces(color, Knight);
    result |= kingAttacks(square) & board_.pieces(color, King);
    result |= bishopAttacks(square, occupancy) & (board_.pieces(color, Bishop) | board_.pieces(color, Queen));
    result |= rookAttacks(square, occupancy) & (board_.pieces(color, Rook) | board_.pieces(color, Queen));
    return result & ~ignored;
}

int SearchWorker::leastValuableAttacker(Bitboard attackers, Color color, Square& square, PieceType& type) const {
    for (PieceType candidate : {Pawn, Knight, Bishop, Rook, Queen, King}) {
        const Bitboard subset = attackers & board_.pieces(color, candidate);
        if (subset != 0) {
            square = static_cast<Square>(leastSignificantBit(subset));
            type = candidate;
            return candidate == King ? 10000 : pieceValue(candidate);
        }
    }
    return 0;
}

int SearchWorker::seeValue(Move move) const {
    if (!move.isCapture() && !move.isPromotion()) {
        return 0;
    }
    const Square from = move.from();
    const Square to = move.to();
    const Piece moving = board_.pieceOn(from);
    const bool enPassant = move.flag() == EnPassantCapture;
    const Square capturedSquare = enPassant
        ? static_cast<Square>(static_cast<int>(to) + (board_.sideToMove() == White ? -8 : 8))
        : to;
    const Piece captured = enPassant ? makePiece(opposite(board_.sideToMove()), Pawn) : board_.pieceOn(to);
    const PieceType promotion = move.promotionType();
    int gain[32]{};
    gain[0] = captured == Empty ? 0 : pieceValue(typeOf(captured));
    if (promotion != PieceTypeNone) {
        gain[0] += pieceValue(promotion) - pieceValue(Pawn);
    }
    Bitboard occupancy = board_.occupied();
    occupancy &= ~squareBit(from);
    occupancy &= ~squareBit(capturedSquare);
    occupancy |= squareBit(to);
    Color side = opposite(board_.sideToMove());
    int lastValue = promotion == PieceTypeNone ? pieceValue(typeOf(moving)) : pieceValue(promotion);
    int depth = 0;
    const Bitboard ignored = enPassant ? squareBit(capturedSquare) : 0;
    while (depth < 30) {
        ++depth;
        const Bitboard attackers = attackersTo(to, side, occupancy, ignored);
        if (attackers == 0) {
            break;
        }
        Square attackerSquare = SquareNone;
        PieceType attackerType = PieceTypeNone;
        const int attackerValue = leastValuableAttacker(attackers, side, attackerSquare, attackerType);
        gain[depth] = lastValue - gain[depth - 1];
        if (std::max(-gain[depth - 1], gain[depth]) < 0) {
            --depth;
            break;
        }
        occupancy &= ~squareBit(attackerSquare);
        lastValue = attackerType == King ? 10000 : attackerValue;
        side = opposite(side);
    }
    while (--depth > 0) {
        gain[depth - 1] = -std::max(-gain[depth - 1], gain[depth]);
    }
    return gain[0];
}

bool SearchWorker::seeAtLeast(Move move, int threshold) const {
    return seeValue(move) >= threshold;
}

void SearchWorker::scoreMoves(std::array<ScoredMove, MaxMoves>& moves, int& count, Move ttMove, int ply) {
    MoveList list;
    movegen::generateLegal(board_, list);
    count = 0;
    const Color side = board_.sideToMove();
    const Square enemyKing = board_.kingSquare(opposite(side));
    const Bitboard kingZone = kingAttacks(enemyKing) | squareBit(enemyKing);
    const Move previous = ply > 0 ? moveStack_[static_cast<std::size_t>(ply - 1)] : Move::none();
    const Piece previousPiece = previous != Move::none() ? board_.pieceOn(previous.to()) : Empty;
    for (int index = 0; index < list.size; ++index) {
        const Move move = list.moves[static_cast<std::size_t>(index)];
        int score = 0;
        if (move == ttMove) {
            score = 2'000'000'000;
        } else if (move.isPromotion()) {
            score = 1'500'000 + pieceValue(move.promotionType());
            if (move.isCapture()) {
                score += 100'000;
            }
        } else if (move.isCapture()) {
            const Piece victim = board_.pieceOn(move.to());
            const Piece attacker = board_.pieceOn(move.from());
            const int victimValue = move.flag() == EnPassantCapture ? pieceValue(Pawn)
                                                                   : pieceValue(typeOf(victim));
            const int attackerValue = pieceValue(typeOf(attacker));
            const bool defended = board_.isSquareAttacked(move.to(), opposite(side));
            const bool goodCapture = !defended || victimValue >= attackerValue;
            score = (goodCapture ? 1'000'000 : 50'000) + victimValue * 16 - attackerValue;
            const int captureHistory = captureHistory_[static_cast<std::size_t>(side)][move.to()]
                                                      [static_cast<std::size_t>(move.flag() == EnPassantCapture ? Pawn : typeOf(victim))];
            score += captureHistory / 16;
        } else {
            score = history_[static_cast<std::size_t>(side)][move.from()][move.to()];
            if (previousPiece != Empty) {
                score += continuationEntry(board_.pieceOn(move.from()), move.to(), previousPiece, previous.to()) / 2;
            }
            if (move == killers_[static_cast<std::size_t>(ply)][0]) {
                score += 800'000;
            } else if (move == killers_[static_cast<std::size_t>(ply)][1]) {
                score += 700'000;
            }
            if (previous != Move::none()
                && counterMoves_[static_cast<std::size_t>(side)][previous.to()][move.from()] == move) {
                score += 600'000;
            }
            if ((kingZone & squareBit(move.to())) != 0) {
                score += 10'000;
            }
            if (distanceBetween(move.to(), enemyKing) < distanceBetween(move.from(), enemyKing)) {
                score += 4'000;
            }
        }
        moves[static_cast<std::size_t>(count++)] = {move, score};
    }
    std::stable_sort(moves.begin(), moves.begin() + count,
                     [](const ScoredMove& first, const ScoredMove& second) {
                         return first.score > second.score;
                     });
}

int SearchWorker::quiescence(int alpha, int beta, int ply) {
    if (stopped_ || manager_.stop_.load(std::memory_order_relaxed)) {
        return 0;
    }
    addNode();
    checkLimits();
    if (stopped_) {
        return 0;
    }
    if (ply >= MaxSearchPly - 2) {
        return evaluate();
    }
    pvLength_[static_cast<std::size_t>(ply)] = ply;
    selectiveDepth_ = std::max(selectiveDepth_, ply);
    if (board_.isRepetition() || board_.isFiftyMoveDraw() || board_.isInsufficientMaterial()) {
        return drawValue();
    }
    const bool inCheck = board_.inCheck();
    int bestScore = inCheck ? -Infinity : evaluate();
    if (!inCheck) {
        if (bestScore >= beta) {
            return bestScore;
        }
        if (bestScore > alpha) {
            alpha = bestScore;
        }
    }
    const TranspositionProbe earlier = manager_.table_.probe(board_.key());
    if (earlier.hit && !inCheck) {
        const int ttScore = scoreFromTt(earlier.score, ply);
        if ((earlier.bound == BoundExact)
            || (earlier.bound == BoundLower && ttScore >= beta)
            || (earlier.bound == BoundUpper && ttScore <= alpha)) {
            return ttScore;
        }
    }
    MoveList list;
    if (inCheck) {
        movegen::generatePseudoLegal(board_, list);
    } else {
        movegen::generateCaptures(board_, list);
    }
    std::array<ScoredMove, MaxMoves> moves{};
    int count = 0;
    for (int index = 0; index < list.size; ++index) {
        const Move move = list.moves[static_cast<std::size_t>(index)];
        if (!board_.isLegal(move)) {
            continue;
        }
        if (!inCheck && move.isCapture() && !board_.givesCheck(move)) {
            const int threshold = targetInEnemyKingZone(move) ? -250 : 0;
            if (!seeAtLeast(move, threshold)) {
                continue;
            }
        }
        const Piece victim = move.flag() == EnPassantCapture
            ? makePiece(opposite(board_.sideToMove()), Pawn)
            : board_.pieceOn(move.to());
        int score = move.isPromotion() ? 100'000 + pieceValue(move.promotionType()) : 0;
        if (victim != Empty) {
            score += pieceValue(typeOf(victim)) * 16 - pieceValue(typeOf(board_.pieceOn(move.from())));
        }
        moves[static_cast<std::size_t>(count++)] = {move, score};
    }
    if (inCheck && count == 0) {
        return matedDistance(ply);
    }
    std::stable_sort(moves.begin(), moves.begin() + count,
                     [](const ScoredMove& first, const ScoredMove& second) {
                         return first.score > second.score;
                     });
    Move bestMove = Move::none();
    for (int index = 0; index < count; ++index) {
        const Move move = moves[static_cast<std::size_t>(index)].move;
        if (!inCheck) {
            const Piece victim = move.flag() == EnPassantCapture
                ? makePiece(opposite(board_.sideToMove()), Pawn)
                : board_.pieceOn(move.to());
            if (!move.isPromotion() && victim != Empty && !board_.givesCheck(move)
                && bestScore + pieceValue(typeOf(victim)) + 180 <= alpha) {
                continue;
            }
        }
        board_.makeMove(move);
        moveStack_[static_cast<std::size_t>(ply)] = move;
        const int score = -quiescence(-beta, -alpha, ply + 1);
        board_.unmakeMove();
        if (stopped_) {
            return 0;
        }
        if (score > bestScore) {
            bestScore = score;
            bestMove = move;
            if (score > alpha) {
                alpha = score;
            }
        }
        if (alpha >= beta) {
            break;
        }
    }
    if (!inCheck && bestMove.isNone()) {
        return bestScore;
    }
    const int bound = bestScore >= beta ? BoundLower : BoundUpper;
    manager_.table_.store(board_.key(), bestMove, scoreToTt(bestScore, ply),
                          inCheck ? 0 : bestScore, 0, bound);
    return bestScore;
}

int SearchWorker::negamax(int depth, int alpha, int beta, int ply, bool isPv, bool cutNode) {
    if (stopped_ || manager_.stop_.load(std::memory_order_relaxed)) {
        return 0;
    }
    addNode();
    checkLimits();
    if (stopped_) {
        return 0;
    }
    if (ply >= MaxSearchPly - 2) {
        return evaluate();
    }
    pvLength_[static_cast<std::size_t>(ply)] = ply;
    selectiveDepth_ = std::max(selectiveDepth_, ply);
    if (board_.isRepetition() || board_.isFiftyMoveDraw() || board_.isInsufficientMaterial()) {
        return drawValue();
    }
    if (ply > 0) {
        alpha = std::max(alpha, matedDistance(ply));
        beta = std::min(beta, mateDistance(ply + 1));
        if (alpha >= beta) {
            return alpha;
        }
    }
    bool inCheck = board_.inCheck();
    if (inCheck) {
        ++depth;
    }
    if (depth <= 0) {
        return quiescence(alpha, beta, ply);
    }
    const bool isPvNode = beta - alpha > 1;
    const TranspositionProbe earlier = manager_.table_.probe(board_.key());
    const Move ttMove = earlier.hit ? earlier.move : Move::none();
    if (earlier.hit && earlier.depth >= depth && !isPvNode) {
        const int ttScore = scoreFromTt(earlier.score, ply);
        if (earlier.bound == BoundExact
            || (earlier.bound == BoundLower && ttScore >= beta)
            || (earlier.bound == BoundUpper && ttScore <= alpha)) {
            return ttScore;
        }
    }
    const int staticEval = (earlier.hit && earlier.evaluation != -32000)
        ? std::clamp(earlier.evaluation, -MateBound + 1, MateBound - 1)
        : evaluate();
    staticEvaluations_[static_cast<std::size_t>(ply)] = staticEval;
    const bool improving = ply >= 2 && staticEvaluations_[static_cast<std::size_t>(ply - 2)] != NoScore
        && staticEval > staticEvaluations_[static_cast<std::size_t>(ply - 2)];
    if (!isPvNode && !inCheck) {
        if (depth <= 10 && beta > -MateBound && staticEval - (improving ? 125 : 105) * depth >= beta) {
            return staticEval;
        }
        if (depth >= 3 && beta > -MateBound && staticEval >= beta && board_.hasNonPawnMaterial(board_.sideToMove())) {
            const int reduction = 3 + depth / 6;
            board_.makeNullMove();
            const int nullScore = -negamax(depth - 1 - reduction, -beta, -beta + 1, ply + 1, false, !cutNode);
            board_.unmakeNullMove();
            if (stopped_ || manager_.stop_.load(std::memory_order_relaxed)) {
                return 0;
            }
            if (nullScore >= beta) {
                return nullScore >= MateBound ? beta : nullScore;
            }
            if (depth >= 6 && nullScore < staticEval - 160) {
                ++depth;
            }
        }
    }
    if (!isPvNode && !inCheck && depth <= 2 && staticEval + 280 * depth <= alpha) {
        const int razorScore = quiescence(alpha, beta, ply);
        if (stopped_) {
            return 0;
        }
        if (razorScore < alpha) {
            return razorScore;
        }
    }
    const bool futility = !isPvNode && !inCheck && depth <= 10
        && staticEval + 140 * depth + 50 <= alpha;
    if (!isPvNode && !inCheck && ttMove.isNone() && depth >= 4) {
        --depth;
    }
    std::array<ScoredMove, MaxMoves> moves{};
    int moveCount = 0;
    scoreMoves(moves, moveCount, ttMove, ply);
    if (moveCount == 0) {
        return inCheck ? matedDistance(ply) : drawValue();
    }
    bool singular = false;
    if (!isPvNode && ttMove != Move::none() && earlier.hit && earlier.depth >= depth - 3
        && earlier.bound == BoundExact && depth >= 8 && depth <= 14 && ply <= 6 && !inCheck && std::abs(earlier.score) < MateBound) {
        singular = true;
        const int singularBeta = scoreFromTt(earlier.score, ply) - 20;
        const int reducedDepth = std::max(1, (depth - 1) / 2);
        for (int index = 0; index < moveCount; ++index) {
            const Move move = moves[static_cast<std::size_t>(index)].move;
            if (move == ttMove) {
                continue;
            }
            board_.makeMove(move);
            moveStack_[static_cast<std::size_t>(ply)] = move;
            const int score = -negamax(reducedDepth, -singularBeta, -singularBeta + 1,
                                       ply + 1, false, true);
            board_.unmakeMove();
            if (stopped_ || manager_.stop_.load(std::memory_order_relaxed)) {
                return 0;
            }
            if (score >= singularBeta) {
                singular = false;
                break;
            }
        }
    }
    const Color side = board_.sideToMove();
    const Square enemyKing = board_.kingSquare(opposite(side));
    const Move previousMove = ply > 0 ? moveStack_[static_cast<std::size_t>(ply - 1)] : Move::none();
    const Piece previousPiece = previousMove != Move::none() ? board_.pieceOn(previousMove.to()) : Empty;
    const Bitboard ownSliders = board_.pieces(side, Rook) | board_.pieces(side, Bishop) | board_.pieces(side, Queen);
    int bestScore = -Infinity;
    Move bestMove = Move::none();
    const int originalAlpha = alpha;
    int played = 0;
    std::array<Move, MaxMoves> searchedQuiets{};
    int quietCount = 0;
    for (int index = 0; index < moveCount; ++index) {
        const Move move = moves[static_cast<std::size_t>(index)].move;
        const bool capture = move.isCapture();
        const bool quiet = move.isQuiet();
        const bool givesCheck = board_.givesCheck(move);
        const bool nearKingMove = distanceBetween(move.to(), enemyKing) <= 2;
        const PieceType movingType = typeOf(board_.pieceOn(move.from()));
        const bool dangerousQuiet = givesCheck || nearKingMove
            || movingType == Queen || movingType == King;
        if (!isPvNode && !inCheck && quiet && depth <= 7 && !dangerousQuiet
            && played > 5 + 2 * depth * depth) {
            continue;
        }
        if (futility && quiet && !dangerousQuiet && played > 0) {
            continue;
        }
        if (!isPvNode && capture && !givesCheck && played > 0 && depth <= 12) {
            const int threshold = targetInEnemyKingZone(move) ? -250 : -60 * depth;
            if (seeValue(move) < threshold) {
                continue;
            }
        }
        const Move counter = previousMove != Move::none()
            ? counterMoves_[static_cast<std::size_t>(side)][previousMove.to()][move.from()]
            : Move::none();
        bool opensLine = false;
        const Bitboard line = lineSquares(move.from(), enemyKing);
        if (line != 0 && (line & squareBit(move.to())) == 0 && (line & ownSliders) != 0) {
            opensLine = true;
        }
        const int extension = (singular && move == ttMove) ? 1 : 0;
        const int newDepth = std::max(0, depth - 1 + extension);
        int score = 0;
        board_.makeMove(move);
        moveStack_[static_cast<std::size_t>(ply)] = move;
        if (played == 0) {
            score = -negamax(newDepth, -beta, -alpha, ply + 1, isPv, false);
        } else {
            int reduction = 0;
            if (quiet && !inCheck && depth >= 3 && played >= 2) {
                reduction = 1 + static_cast<int>(std::log(static_cast<double>(depth))
                                               * std::log(static_cast<double>(played)) / 2.1);
                const bool nearKing = distanceBetween(move.to(), enemyKing) <= 2
                    || distanceBetween(move.to(), enemyKing) < distanceBetween(move.from(), enemyKing);
                const bool dangerous = givesCheck || opensLine || counter == move
                    || movingType == Queen || movingType == King;
                if (dangerous || nearKing) {
                    reduction = 0;
                }
                if (!isPv) {
                    ++reduction;
                } else {
                    --reduction;
                }
                reduction = std::clamp(reduction, 0, std::max(0, newDepth - 1));
            }
            score = -negamax(newDepth - reduction, -alpha - 1, -alpha, ply + 1, false, true);
            if (reduction > 0 && score > alpha) {
                score = -negamax(newDepth, -alpha - 1, -alpha, ply + 1, false, !cutNode);
            }
            if (isPv && score > alpha && score < beta) {
                score = -negamax(newDepth, -beta, -alpha, ply + 1, true, false);
            }
        }
        board_.unmakeMove();
        if (stopped_) {
            return 0;
        }
        if (quiet) {
            searchedQuiets[static_cast<std::size_t>(quietCount++)] = move;
        }
        ++played;
        if (score > bestScore) {
            bestScore = score;
            bestMove = move;
        }
        if (score > alpha) {
            alpha = score;
            if (isPv) {
                pvTable_[static_cast<std::size_t>(ply)][static_cast<std::size_t>(ply)] = move;
                const int childLength = pvLength_[static_cast<std::size_t>(ply + 1)];
                int indexPv = ply + 1;
                for (; indexPv < childLength; ++indexPv) {
                    pvTable_[static_cast<std::size_t>(ply)][static_cast<std::size_t>(indexPv)] =
                        pvTable_[static_cast<std::size_t>(ply + 1)][static_cast<std::size_t>(indexPv)];
                }
                pvLength_[static_cast<std::size_t>(ply)] = std::max(ply + 1, childLength);
            }
            if (alpha >= beta) {
                if (quiet) {
                    if (killers_[static_cast<std::size_t>(ply)][0] != move) {
                        killers_[static_cast<std::size_t>(ply)][1] = killers_[static_cast<std::size_t>(ply)][0];
                        killers_[static_cast<std::size_t>(ply)][0] = move;
                    }
                    int bonus = std::min(1600, depth * depth * 24);
                    if (givesCheck) {
                        bonus += 400;
                    }
                    updateQuietHistory(side, move, bonus);
                    if (previousPiece != Empty) {
                        updateContinuation(board_.pieceOn(move.from()), move.to(), previousPiece, previousMove.to(), bonus);
                    }
                    for (int quietIndex = 0; quietIndex < quietCount - 1; ++quietIndex) {
                        const Move quietMove = searchedQuiets[static_cast<std::size_t>(quietIndex)];
                        updateQuietHistory(side, quietMove, -bonus);
                        if (previousPiece != Empty) {
                            updateContinuation(board_.pieceOn(quietMove.from()), quietMove.to(),
                                               previousPiece, previousMove.to(), -bonus);
                        }
                    }
                    if (previousMove != Move::none()) {
                        counterMoves_[static_cast<std::size_t>(side)][previousMove.to()][move.from()] = move;
                    }
                } else if (capture) {
                    const Piece victim = move.flag() == EnPassantCapture
                        ? makePiece(opposite(side), Pawn)
                        : board_.pieceOn(move.to());
                    int bonus = std::min(1600, depth * depth * 20);
                    if (victim != Empty && seeValue(move) < 0) {
                        bonus += bonus / 2;
                    }
                    updateCaptureHistory(side, move, typeOf(victim), bonus);
                }
                break;
            }
        }
    }
    const int bound = bestScore >= beta ? BoundLower : (bestScore > originalAlpha ? BoundExact : BoundUpper);
    manager_.table_.store(board_.key(), bestMove, scoreToTt(bestScore, ply), staticEval, depth, bound);
    return bestScore;
}

int SearchWorker::rootSearch(int depth, int alpha, int beta) {
    int best = -Infinity;
    currentBestMove_ = Move::none();
    for (int index = 0; index < rootCount_; ++index) {
        const Move move = rootMoves_[static_cast<std::size_t>(index)];
        board_.makeMove(move);
        moveStack_[0] = move;
        int score = 0;
        if (index == 0) {
            score = -negamax(depth - 1, -beta, -alpha, 1, true, false);
        } else {
            score = -negamax(depth - 1, -alpha - 1, -alpha, 1, false, true);
            if (score > alpha && score < beta) {
                score = -negamax(depth - 1, -beta, -alpha, 1, true, false);
            }
        }
        board_.unmakeMove();
        if (stopped_ || manager_.stop_.load(std::memory_order_relaxed)) {
            break;
        }
        if (score > best) {
            best = score;
            currentBestMove_ = move;
            rootPvLength_ = std::max(1, pvLength_[1]);
            if (rootPvLength_ > 0) {
                rootPv_[0] = move;
            }
            for (int pvIndex = 1; pvIndex < rootPvLength_ && pvIndex < MaxPvLength; ++pvIndex) {
                rootPv_[static_cast<std::size_t>(pvIndex)] = pvTable_[1][static_cast<std::size_t>(pvIndex)];
            }
        }
        if (score > alpha) {
            alpha = score;
        }
        if (alpha >= beta) {
            break;
        }
    }
    if (currentBestMove_.isNone() && !stopped_) {
        currentBestMove_ = rootMoves_[0];
        if (best == -Infinity) {
            best = alpha;
        }
    }
    return best;
}

SearchManager::SearchManager() {
    table_.resize(static_cast<std::size_t>(hashMegabytes_));
    infoSink_ = [](const std::string&) {};
}

void SearchManager::setInfoSink(std::function<void(const std::string&)> sink) {
    infoSink_ = std::move(sink);
}

void SearchManager::clearTable() {
    table_.clear();
}

void SearchManager::resizeTable(std::size_t megabytes) {
    hashMegabytes_ = static_cast<int>(std::clamp<std::size_t>(megabytes, 1, 32768));
    table_.resize(megabytes);
}

void SearchManager::stop() noexcept {
    stop_.store(true, std::memory_order_relaxed);
}

std::uint64_t SearchManager::nodes() const noexcept {
    return nodes_.load(std::memory_order_relaxed);
}

void SearchManager::addNodes(std::uint64_t count) noexcept {
    nodes_.fetch_add(count, std::memory_order_relaxed);
}

void SearchManager::publish(const std::string& text) {
    infoSink_(text);
}

void SearchManager::prepareTiming(const Board& root, const SearchLimits& limits) {
    startTime_ = std::chrono::steady_clock::now();
    softDeadlineActive_ = false;
    hardDeadlineActive_ = false;
    softDeadline_ = startTime_;
    hardDeadline_ = startTime_;
    if (limits.infinite) {
        return;
    }
    std::int64_t soft = 0;
    std::int64_t hard = 0;
    if (limits.movetimeMilliseconds > 0) {
        soft = std::max<std::int64_t>(1, limits.movetimeMilliseconds - 20);
        hard = std::max<std::int64_t>(1, limits.movetimeMilliseconds);
    } else {
        const std::int64_t timeLeft = root.sideToMove() == White
            ? limits.whiteTimeMilliseconds : limits.blackTimeMilliseconds;
        const std::int64_t increment = root.sideToMove() == White
            ? limits.whiteIncrementMilliseconds : limits.blackIncrementMilliseconds;
        if (timeLeft > 0) {
            const int moves = limits.movesToGo > 0 ? std::min(limits.movesToGo, 60) : 20;
            soft = timeLeft / moves + increment * 3 / 4;
            soft = std::max<std::int64_t>(1, std::min(soft, timeLeft * 2 / 3));
            hard = std::max<std::int64_t>(1, std::min(timeLeft - 30, soft * 4 + increment * 2));
            hard = std::max(soft, hard);
        }
    }
    if (soft > 0) {
        softDeadline_ = startTime_ + std::chrono::milliseconds(soft);
        softDeadlineActive_ = true;
    }
    if (hard > 0) {
        hardDeadline_ = startTime_ + std::chrono::milliseconds(hard);
        hardDeadlineActive_ = true;
    }
}

bool SearchManager::shouldStop() noexcept {
    if (stop_.load(std::memory_order_relaxed)) {
        return true;
    }
    if (limits_.nodes != 0 && nodes_.load(std::memory_order_relaxed) >= limits_.nodes) {
        stop_.store(true, std::memory_order_relaxed);
        return true;
    }
    if (hardDeadlineActive_ && std::chrono::steady_clock::now() >= hardDeadline_) {
        stop_.store(true, std::memory_order_relaxed);
        return true;
    }
    return false;
}

SearchResult SearchManager::search(const Board& root, const SearchLimits& limits,
                                   const SearchSettings& settings) {
    stop_.store(false, std::memory_order_relaxed);
    nodes_.store(0, std::memory_order_relaxed);
    if (settings.hashMegabytes > 0 && settings.hashMegabytes != hashMegabytes_) {
        resizeTable(static_cast<std::size_t>(settings.hashMegabytes));
    }
    limits_ = limits;
    prepareTiming(root, limits);
    table_.newSearch();

    const int threads = std::clamp(settings.threads, 1, 128);
    std::vector<std::unique_ptr<SearchWorker>> workers;
    workers.reserve(static_cast<std::size_t>(threads));
    for (int index = 0; index < threads; ++index) {
        workers.push_back(std::make_unique<SearchWorker>(*this, root, settings, limits, index, index == 0));
    }
    std::vector<std::thread> helpers;
    helpers.reserve(static_cast<std::size_t>(threads - 1));
    for (int index = 1; index < threads; ++index) {
        helpers.emplace_back([&workers, index]() {
            workers[static_cast<std::size_t>(index)]->run();
        });
    }
    SearchResult result = workers[0]->run();
    stop_.store(true, std::memory_order_relaxed);
    for (std::thread& helper : helpers) {
        helper.join();
    }
    result.nodes = nodes_.load(std::memory_order_relaxed);
    return result;
}

}





