#include "search.hpp"

#include "movegen.hpp"
#include "nnue.hpp"

#include <algorithm>
#include <array>
#include <cctype>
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

std::uint64_t packEntryData(Move move, int score, int depth, int bound, int generation,
                            std::uint64_t key) noexcept {
    std::uint64_t data = move.raw();
    data |= static_cast<std::uint64_t>(static_cast<std::uint16_t>(narrowScore(score))) << 16;
    data |= static_cast<std::uint64_t>(std::clamp(depth, 0, 255)) << 32;
    data |= static_cast<std::uint64_t>(std::clamp(bound, 0, 3)) << 40;
    data |= static_cast<std::uint64_t>(generation & 63) << 42;
    data |= (key & 0xffff) << 48;
    return data;
}

int unpackScore(std::uint64_t data) noexcept {
    return static_cast<std::int16_t>((data >> 16) & 0xffff);
}

int unpackDepth(std::uint64_t data) noexcept {
    return static_cast<int>((data >> 32) & 0xff);
}

int unpackBound(std::uint64_t data) noexcept {
    return static_cast<int>((data >> 40) & 3);
}

int unpackGeneration(std::uint64_t data) noexcept {
    return static_cast<int>((data >> 42) & 63);
}

std::uint64_t unpackFingerprint(std::uint64_t data) noexcept {
    return data >> 48;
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

void sortScored(std::array<ScoredMove, MaxMoves>& moves, int count) noexcept {
    for (int index = 1; index < count; ++index) {
        const ScoredMove key = moves[static_cast<std::size_t>(index)];
        int position = index - 1;
        while (position >= 0 && moves[static_cast<std::size_t>(position)].score < key.score) {
            moves[static_cast<std::size_t>(position + 1)] = moves[static_cast<std::size_t>(position)];
            --position;
        }
        moves[static_cast<std::size_t>(position + 1)] = key;
    }
}

struct QMove {
    Move move;
    int score;
    PieceType victim;
    bool check;
};

void sortQMoves(std::array<QMove, MaxMoves>& moves, int count) noexcept {
    for (int index = 1; index < count; ++index) {
        const QMove key = moves[static_cast<std::size_t>(index)];
        int position = index - 1;
        while (position >= 0 && moves[static_cast<std::size_t>(position)].score < key.score) {
            moves[static_cast<std::size_t>(position + 1)] = moves[static_cast<std::size_t>(position)];
            --position;
        }
        moves[static_cast<std::size_t>(position + 1)] = key;
    }
}

const std::array<std::array<int, 64>, 64>& lmrTable() noexcept {
    static const std::array<std::array<int, 64>, 64> table = []() {
        std::array<std::array<int, 64>, 64> result{};
        for (int depth = 1; depth < 64; ++depth) {
            for (int played = 1; played < 64; ++played) {
                const double value = 1.0 + std::log(static_cast<double>(depth))
                                   * std::log(static_cast<double>(played)) / 2.1;
                result[static_cast<std::size_t>(depth)][static_cast<std::size_t>(played)] =
                    static_cast<int>(value);
            }
        }
        return result;
    }();
    return table;
}

struct ThinkProfile {
    const char* name;
    double timeScale;
    int maxDepth;
    int maxTimeMilliseconds;
};

ThinkProfile resolveThinkProfile(const std::string& requested) {
    std::string lowered;
    lowered.reserve(requested.size());
    for (const char character : requested) {
        lowered.push_back(static_cast<char>(std::tolower(static_cast<unsigned char>(character))));
    }
    if (lowered == "instant") {
        return {"Instant", 0.10, 6, 250};
    }
    if (lowered == "fast") {
        return {"Fast", 0.35, 12, 1200};
    }
    if (lowered == "balanced") {
        return {"Balanced", 1.0, 0, 0};
    }
    if (lowered == "deep") {
        return {"Deep", 2.0, 0, 0};
    }
    if (lowered == "maximum") {
        return {"Maximum", 4.0, 0, 0};
    }
    return {"Auto", 1.0, 0, 0};
}

int combineCap(int first, int second) noexcept {
    if (first <= 0) {
        return second > 0 ? second : 0;
    }
    if (second <= 0) {
        return first;
    }
    return std::min(first, second);
}

}

TranspositionTable::TranspositionTable() {
    resize(1);
}

void TranspositionTable::resize(std::size_t megabytes) {
    const std::size_t bytes = std::max<std::size_t>(1, megabytes) * 1024 * 1024;
    std::size_t requested = std::max<std::size_t>(1, bytes / sizeof(TranspositionBucket));
    std::size_t count = 1;
    while (count <= requested / 2 && count < (std::size_t{1} << 26)) {
        count <<= 1;
    }
    count_ = count;
    mask_ = count_ - 1;
    buckets_ = std::make_unique<TranspositionBucket[]>(count_);
    generation_ = 0;
}

void TranspositionTable::clear() {
    for (std::size_t index = 0; index < count_; ++index) {
        buckets_[index].first.key.store(0, std::memory_order_relaxed);
        buckets_[index].first.data.store(0, std::memory_order_relaxed);
        buckets_[index].second.key.store(0, std::memory_order_relaxed);
        buckets_[index].second.data.store(0, std::memory_order_relaxed);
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
    const TranspositionBucket& bucket = buckets_[key & mask_];
    const TranspositionEntry* candidates[2] = {&bucket.first, &bucket.second};
    for (const TranspositionEntry* candidate : candidates) {
        const std::uint64_t storedKey = candidate->key.load(std::memory_order_relaxed);
        if (storedKey == 0 || storedKey != key) {
            continue;
        }
        const std::uint64_t data = candidate->data.load(std::memory_order_relaxed);
        if (unpackFingerprint(data) != (key & 0xffff)) {
            continue;
        }
        result.hit = true;
        result.move = Move(static_cast<std::uint16_t>(data & 0xffff));
        result.score = unpackScore(data);
        result.depth = unpackDepth(data);
        result.bound = unpackBound(data);
        result.generation = unpackGeneration(data);
        return result;
    }
    return result;
}

void TranspositionTable::store(std::uint64_t key, Move move, int score, int depth, int bound) {
    if (count_ == 0) {
        return;
    }
    TranspositionBucket& bucket = buckets_[key & mask_];
    TranspositionEntry* target = nullptr;
    std::uint64_t targetOldData = 0;
    TranspositionEntry* candidates[2] = {&bucket.first, &bucket.second};
    for (TranspositionEntry* candidate : candidates) {
        if (candidate->key.load(std::memory_order_relaxed) == key) {
            target = candidate;
            targetOldData = candidate->data.load(std::memory_order_relaxed);
            break;
        }
    }
    if (target == nullptr) {
        const std::uint64_t firstData = bucket.first.data.load(std::memory_order_relaxed);
        const std::uint64_t secondData = bucket.second.data.load(std::memory_order_relaxed);
        const bool firstValid = bucket.first.key.load(std::memory_order_relaxed) != 0;
        const bool secondValid = bucket.second.key.load(std::memory_order_relaxed) != 0;
        const int firstKeep = (firstValid ? unpackDepth(firstData) : -1)
                            + (firstValid && unpackGeneration(firstData) == generation_ ? 10000 : 0);
        const int secondKeep = (secondValid ? unpackDepth(secondData) : -1)
                             + (secondValid && unpackGeneration(secondData) == generation_ ? 10000 : 0);
        target = firstKeep <= secondKeep ? &bucket.first : &bucket.second;
        targetOldData = target == &bucket.first ? firstData : secondData;
    } else if (depth < unpackDepth(targetOldData) - 2) {
        return;
    }
    Move storedMove = move;
    if (storedMove.isNone() && target->key.load(std::memory_order_relaxed) == key
        && unpackFingerprint(targetOldData) == (key & 0xffff)) {
        storedMove = Move(static_cast<std::uint16_t>(targetOldData & 0xffff));
    }
    const std::uint64_t data = packEntryData(storedMove, score, depth, bound, generation_, key);
    target->data.store(data, std::memory_order_relaxed);
    target->key.store(key, std::memory_order_relaxed);
}

int TranspositionTable::hashfull() const {
    if (count_ == 0) {
        return 0;
    }
    const std::size_t sample = std::min<std::size_t>(count_, 1000);
    int occupied = 0;
    for (std::size_t index = 0; index < sample; ++index) {
        const TranspositionBucket& bucket = buckets_[index];
        if (bucket.first.key.load(std::memory_order_relaxed) != 0) {
            ++occupied;
        }
        if (bucket.second.key.load(std::memory_order_relaxed) != 0) {
            ++occupied;
        }
    }
    return occupied * 1000 / static_cast<int>(sample * 2);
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
        if (settings_.aggression || settings_.sacrificeBias || settings_.contempt) {
            const auto context = static_cast<std::uint64_t>(rootMaterial_ + 65536) * 4
                               + rootColor_ * 2 + rootHadQueen_;
            rootSalt_ = context * 0xD6E8FEB86659FD93ULL;
        }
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
    int quiescence(int alpha, int beta, int ply, int qdepth = 0);
    int rootSearch(int depth, int alpha, int beta);
    int evaluate();
    int mopUpBonus() const;
    int strategicScore(Move move);
    Move chooseRootMove();
    int verifyMove(Move move, int depth);
    Plan nextPlan();
    bool offersMaterial(Move move);
    int aggressiveBonus(int evaluationFromRoot);
    int kingDangerForRoot() const;
    int pawnStormForRoot() const;
    int openLineBonusForRoot() const;

    int effectiveContempt() const;
    int drawValue() const;
    std::uint64_t ttKey() const;
    int probeScore(TranspositionProbe entry, int ply) const;
    int searchDepthLimit() const;
    bool targetInEnemyKingZone(Move move, Color mover) const;
    bool seeAtLeast(Move move, int threshold) const;
    int seeValue(Move move) const;
    Bitboard attackersTo(Square square, Color color, Bitboard occupancy, Bitboard ignored) const;
    int leastValuableAttacker(Bitboard attackers, Color color, Square& square, PieceType& type) const;
    void scoreMoves(std::array<ScoredMove, MaxMoves>& moves, int& count, Move ttMove, int ply, bool inCheck);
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
    std::uint64_t rootSalt_ = 0;

    std::uint64_t localNodes_ = 0;
    int selectiveDepth_ = 0;
    int completedDepth_ = 0;
    int bestScore_ = -Infinity;
    Move bestMove_ = Move::none();
    Move currentBestMove_ = Move::none();
    bool stopped_ = false;

    std::array<Move, MaxMoves> rootMoves_{};
    int rootCount_ = 0;
    std::array<int, MaxMoves> rootScores_{};
    std::array<Move, MaxMoves> completedMoves_{};
    std::array<int, MaxMoves> completedScores_{};
    int completedCount_ = 0;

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
        if (move == bestMove_) {
            score = 2'000'000;
        } else if (move == ttMove) {
            score = 1'000'000;
        } else if (move.isCapture()) {
            const Piece victim = board_.pieceOn(move.to());
            score = 500'000 + (victim == Empty ? 100 : pieceValue(typeOf(victim)));
        } else if (move.isPromotion()) {
            score = 600'000 + pieceValue(move.promotionType());
        } else {
            score = history_[static_cast<std::size_t>(rootColor_)][move.from()][move.to()];
            if (targetInEnemyKingZone(move, rootColor_)) {
                score += 2'000;
            }
            if (settings_.aggression >= 180 && board_.givesCheck(move)) {
                score += 10'000;
            }
        }
        scored[static_cast<std::size_t>(index)] = {move, score};
    }
    sortScored(scored, rootCount_);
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
    orderRootMoves(manager_.table_.probe(ttKey()).move);
    bestMove_ = rootMoves_[0];
    currentBestMove_ = bestMove_;

    const int maxDepth = searchDepthLimit();
    int previousScore = 0;
    int lastMateScore = 0;
    for (int depth = 1; depth <= maxDepth; ++depth) {
        if (manager_.stop_.load(std::memory_order_relaxed) || stopped_) {
            break;
        }
        orderRootMoves(manager_.table_.probe(ttKey()).move);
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
        completedCount_ = rootCount_;
        for (int index = 0; index < rootCount_; ++index) {
            completedMoves_[static_cast<std::size_t>(index)] = rootMoves_[static_cast<std::size_t>(index)];
            completedScores_[static_cast<std::size_t>(index)] = rootScores_[static_cast<std::size_t>(index)];
        }
        if (main_) {
            manager_.table_.store(ttKey(), bestMove_, scoreToTt(score, 0), depth, BoundExact);
        }
        buildPrincipalVariation(bestMove_);
        const auto elapsed = std::chrono::duration_cast<std::chrono::milliseconds>(
            std::chrono::steady_clock::now() - manager_.startTime_).count();
        reportIteration(depth, score, static_cast<int>(elapsed), main_);
        if (main_ && manager_.softDeadlineActive_ && std::chrono::steady_clock::now() >= manager_.softDeadline_) {
            break;
        }
        if (!limits_.infinite && std::abs(score) >= MateBound) {
            const int matePlies = MateScore - std::abs(score);
            if (score == lastMateScore && depth > matePlies) {
                break;
            }
            lastMateScore = score;
        } else {
            lastMateScore = 0;
        }
    }
    const Move selected = chooseRootMove();
    if (main_) {
        manager_.addNodes(localNodes_ & 1023);
        manager_.stop_.store(true, std::memory_order_relaxed);
    }
    SearchResult result;
    result.bestMove = selected;
    result.score = bestScore_ == -Infinity ? 0 : bestScore_;
    result.depth = completedDepth_;
    result.nodes = manager_.nodes();
    result.completed = completedDepth_ > 0;
    if (result.completed && settings_.planRerank) {
        result.nextPlan = nextPlan();
    }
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

std::uint64_t SearchWorker::ttKey() const {
    const int clock = board_.halfmoveClock();
    if (clock < 14) {
        return board_.key() ^ rootSalt_;
    }
    const std::uint64_t bucket = static_cast<std::uint64_t>((clock - 14) / 8 + 1);
    return board_.key() ^ rootSalt_ ^ (bucket * 0x9E3779B97F4A7C15ULL);
}

int SearchWorker::probeScore(TranspositionProbe entry, int ply) const {
    int score = scoreFromTt(entry.score, ply);
    const int remaining = std::max(0, 100 - board_.halfmoveClock());
    if (score >= MateBound && MateScore - score > remaining) {
        return MateBound - 1;
    }
    if (score <= -MateBound && MateScore + score > remaining) {
        return -MateBound + 1;
    }
    return score;
}

int SearchWorker::mopUpBonus() const {
    const int difference = board_.material(White) - board_.material(Black);
    if (std::abs(difference) < 400) {
        return 0;
    }
    const Color strong = difference > 0 ? White : Black;
    const Color weak = opposite(strong);
    if (board_.pieces(strong, Pawn) != 0 || board_.pieces(weak, Pawn) != 0
        || board_.material(weak) > 400) {
        return 0;
    }
    const Square weakKing = board_.kingSquare(weak);
    const Square strongKing = board_.kingSquare(strong);
    const int edgeDistance = std::abs(fileOf(weakKing) * 2 - 7)
                           + std::abs(rankOf(weakKing) * 2 - 7);
    const int kingDistance = distanceBetween(strongKing, weakKing);
    const int bonus = std::clamp(edgeDistance * 8 + (14 - kingDistance) * 6, 0, 180);
    return strong == White ? bonus : -bonus;
}

int SearchWorker::evaluate() {
    int evaluation = nnue::evaluateForBoard(board_);
    if (nnue::usesEmbeddedNetwork()) {
        evaluation = evaluation * (700 + board_.totalMaterial() / 32) / 1024;
        evaluation = evaluation * settings_.evalScale / 1000;
    }
    evaluation += 9;
    int whiteEvaluation = board_.sideToMove() == White ? evaluation : -evaluation;
    whiteEvaluation += mopUpBonus();
    const int rootEvaluation = rootColor_ == White ? whiteEvaluation : -whiteEvaluation;
    const int bonus = aggressiveBonus(rootEvaluation);
    const int adjustedWhite = whiteEvaluation + (rootColor_ == White ? bonus : -bonus);
    const int result = board_.sideToMove() == White ? adjustedWhite : -adjustedWhite;
    return std::clamp(result, -MateBound + 1, MateBound - 1);
}

int SearchWorker::strategicScore(Move move) {
    const Color us = rootColor_;
    const Color them = opposite(us);
    const PieceType movedType = typeOf(board_.pieceOn(move.from()));
    const Move ownPrevious = board_.previousMove(2);
    const int initialDanger = settings_.aggression ? kingDangerForRoot() : 0;
    board_.makeMove(move);
    int score = 0;
    const Bitboard ownPawns = board_.pieces(us, Pawn);
    const Bitboard enemyPawns = board_.pieces(them, Pawn);
    const Bitboard ownRooks = board_.pieces(us, Rook);
    const Bitboard queenside = fileBitboard(0) | fileBitboard(1) | fileBitboard(2);
    Bitboard rooks = ownRooks;
    while (rooks != 0) {
        const Square rook = popLeastSignificantBit(rooks);
        const Bitboard file = fileBitboard(fileOf(rook));
        if ((file & ownPawns) == 0) {
            score += (file & enemyPawns) == 0 ? 24 : 14;
        }
        const int relativeRank = us == White ? rankOf(rook) : 7 - rankOf(rook);
        if (relativeRank == 6) {
            score += 20;
        } else if (relativeRank == 3 || relativeRank == 4) {
            score += 5;
        }
    }
    if (movedType == Pawn) {
        const int fromFile = fileOf(move.from());
        const int toFile = fileOf(move.to());
        for (int file : {fromFile, toFile}) {
            const Bitboard mask = fileBitboard(file);
            if ((mask & ownPawns) == 0 && (mask & ownRooks) != 0) {
                score += 22;
                break;
            }
        }
        const Bitboard attacks = pawnAttacks(us, move.to());
        if ((attacks & enemyPawns) != 0) {
            score += 12;
        }
        if ((attacks & enemyPawns & queenside) != 0) {
            score += 8;
        }
        const int relativeRank = us == White ? rankOf(move.to()) : 7 - rankOf(move.to());
        if (relativeRank >= 3 && (passedPawnSpan(us, move.to()) & enemyPawns) == 0) {
            score += 8;
        }
    } else if (movedType == Knight || movedType == Bishop) {
        const Square target = us == White ? b7 : b2;
        if (board_.isSquareAttacked(target, us)) {
            score += 7;
        }
    }
    if (ownPrevious != Move::none() && move.isQuiet()) {
        if (ownPrevious.from() == move.to() && ownPrevious.to() == move.from()) {
            score -= 35;
        } else if (ownPrevious.to() == move.from()) {
            score -= 8;
        }
    }
    if (settings_.aggression) {
        const int pressure = kingDangerForRoot() - initialDanger;
        score += std::clamp(pressure, -40, 40) * settings_.aggression / 200;
    }
    board_.unmakeMove();
    return score;
}

Plan SearchWorker::nextPlan() {
    Plan plan{};
    if (pvLength_[0] < 3 || std::abs(bestScore_) >= MateBound) {
        return plan;
    }
    const auto& previous = settings_.plan;
    const bool continuing = previous[0].position == board_.key() && previous[0].move == pvTable_[0][0];
    int made = 0;
    for (int i = 0; i < static_cast<int>(plan.size()) && made + 2 < pvLength_[0]; ++i) {
        board_.makeMove(pvTable_[0][made++]);
        board_.makeMove(pvTable_[0][made++]);
        plan[i] = {board_.key(), pvTable_[0][made]};
        if (continuing && i + 1 < static_cast<int>(previous.size())
            && previous[i + 1].position == board_.key()) {
            plan[i] = previous[i + 1];
            if (plan[i].move != pvTable_[0][made]) {
                break;
            }
        }
    }
    for (int i = 0; i < made; ++i) {
        board_.unmakeMove();
    }
    return plan;
}

bool SearchWorker::offersMaterial(Move move) {
    if (move.isCastle() || move.isPromotion() || seeValue(move) >= 0) {
        return false;
    }
    board_.makeMove(move);
    MoveList replies;
    movegen::generateCaptures(board_, replies);
    movegen::filterLegal(board_, replies, 0, board_.inCheck());
    bool offered = false;
    for (int i = 0; i < replies.size; ++i) {
        const Move reply = replies.moves[i];
        if (reply.to() != move.to()) {
            continue;
        }
        board_.makeMove(reply);
        const int deficit = rootMaterial_ - board_.materialDifference(rootColor_);
        MoveList recaptures;
        movegen::generateCaptures(board_, recaptures);
        movegen::filterLegal(board_, recaptures, 0, board_.inCheck());
        offered = deficit > 0;
        for (int j = 0; j < recaptures.size; ++j) {
            if (recaptures.moves[j].to() == reply.to()) {
                offered = false;
                break;
            }
        }
        board_.unmakeMove();
        if (offered) {
            break;
        }
    }
    board_.unmakeMove();
    return offered;
}

int SearchWorker::verifyMove(Move move, int depth) {
    board_.makeMove(move);
    moveStack_[0] = move;
    const int score = -negamax(depth - 1, -Infinity, Infinity, 1, true, false);
    board_.unmakeMove();
    return score;
}

Move SearchWorker::chooseRootMove() {
    if (!main_ || stopped_ || manager_.stop_.load(std::memory_order_relaxed)
        || !settings_.planRerank || bestMove_.isNone() || limits_.nodes != 0
        || completedCount_ < 2 || completedDepth_ < 7 || std::abs(bestScore_) >= MateBound) {
        return bestMove_;
    }
    const Move planned = settings_.plan[0].position == board_.key() ? settings_.plan[0].move : Move::none();
    const int bias = settings_.sacrificeBias;
    const int bestPlan = strategicScore(bestMove_);
    const bool riskyBest = bias > 0 && board_.phase() > 8 && offersMaterial(bestMove_);
    Move alternative = Move::none();
    int alternativeScore = -Infinity;
    std::array<ScoredMove, MaxMoves> candidates;
    int count = 0;
    for (int i = 0; i < completedCount_; ++i) {
        const Move move = completedMoves_[i];
        const int score = completedScores_[i];
        if (move == bestMove_ || std::abs(score) >= MateBound || score < bestScore_ - 65) {
            continue;
        }
        const bool sacrifice = bias > 0 && board_.phase() > 8 && offersMaterial(move);
        if (riskyBest && !sacrifice && score > alternativeScore) {
            alternative = move;
            alternativeScore = score;
        }
        const int margin = move == planned ? 55 : sacrifice ? 20 + bias / 8 : 18;
        if (score < bestScore_ - margin) {
            continue;
        }
        const int plan = strategicScore(move) - bestPlan;
        const int priority = score - bestScore_ + plan + (move == planned ? 100 : 0)
                           + (sacrifice ? bias / 4 : 0);
        if (priority > 10) {
            candidates[count++] = {move, priority};
        }
    }
    if (!count && alternative.isNone()) {
        return bestMove_;
    }
    sortScored(candidates, count);

    const int aggression = settings_.aggression;
    const int contempt = settings_.contempt;
    settings_.aggression = settings_.sacrificeBias = settings_.contempt = 0;
    const auto salt = rootSalt_;
    rootSalt_ = 0;
    const int depth = std::clamp(completedDepth_ - 2, 5, 7);
    const int reference = verifyMove(bestMove_, depth);
    const bool checkAlternative = riskyBest && !alternative.isNone() && reference < -35;
    if (checkAlternative) {
        candidates[0] = {alternative, 0};
        count = 1;
    }
    Move chosen = bestMove_;
    for (int i = 0; i < std::min(count, 3) && !stopped_ && std::abs(reference) < MateBound; ++i) {
        const Move move = candidates[i].move;
        const bool sacrifice = bias > 0 && board_.phase() > 8 && offersMaterial(move);
        const int score = verifyMove(move, depth);
        if (stopped_ || manager_.stop_.load(std::memory_order_relaxed)) {
            break;
        }
        if (sacrifice && (pvLength_[1] < 3 || !pvTable_[1][1].isCapture()
                          || pvTable_[1][1].to() != move.to())) {
            continue;
        }
        const int tolerance = sacrifice ? 22 : move == planned ? 45 : 12;
        if (std::abs(score) >= MateBound || score < reference - tolerance
            || (reference >= -40 && score < -60) || (sacrifice && score < -35)
            || (checkAlternative && score < reference + 45)) {
            continue;
        }
        chosen = move;
        bestScore_ = score;
        pvTable_[0][0] = chosen;
        pvLength_[0] = std::max(1, pvLength_[1]);
        for (int ply = 1; ply < pvLength_[0]; ++ply) {
            pvTable_[0][ply] = pvTable_[1][ply];
        }
        const char* reason = checkAlternative ? "avoid sacrifice " : move == planned ? "continue plan "
                           : sacrifice ? "verified sacrifice " : "plan rerank ";
        manager_.publish(std::string("info string ") + reason + moveName(chosen));
        const int elapsed = static_cast<int>(std::chrono::duration_cast<std::chrono::milliseconds>(
            std::chrono::steady_clock::now() - manager_.startTime_).count());
        reportIteration(depth, score, elapsed, true);
        break;
    }
    rootSalt_ = salt;
    settings_.aggression = aggression;
    settings_.sacrificeBias = bias;
    settings_.contempt = contempt;
    return chosen;
}

bool SearchWorker::targetInEnemyKingZone(Move move, Color mover) const {
    const Square king = board_.kingSquare(opposite(mover));
    const Bitboard zone = kingAttacks(king) | squareBit(king);
    return (zone & squareBit(move.to())) != 0;
}

int SearchWorker::kingDangerForRoot() const {
    const Square king = board_.kingSquare(opposite(rootColor_));
    const Bitboard zone = kingAttacks(king) | squareBit(king);
    const Bitboard occupied = board_.occupied();
    Bitboard covered = 0;
    Bitboard doubled = 0;
    int attackers = 0;
    for (PieceType type : {Pawn, Knight, Bishop, Rook, Queen}) {
        Bitboard pieces = board_.pieces(rootColor_, type);
        while (pieces) {
            const Square square = popLeastSignificantBit(pieces);
            Bitboard attacks = 0;
            switch (type) {
            case Pawn: attacks = pawnAttacks(rootColor_, square); break;
            case Knight: attacks = knightAttacks(square); break;
            case Bishop: attacks = bishopAttacks(square, occupied); break;
            case Rook: attacks = rookAttacks(square, occupied); break;
            case Queen: attacks = queenAttacks(square, occupied); break;
            default: break;
            }
            const Bitboard hit = attacks & zone;
            if (hit) {
                doubled |= covered & hit;
                covered |= hit;
                attackers += type != Pawn;
            }
        }
    }
    if (!attackers) {
        return 0;
    }
    const int pressure = 4 * popcount(covered) + 7 * popcount(doubled) + 5 * attackers;
    return attackers == 1 ? pressure / 2 : pressure;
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

int SearchWorker::aggressiveBonus(int evaluationFromRoot) {
    if ((!settings_.aggression && !settings_.sacrificeBias) || board_.phase() <= 4) {
        return 0;
    }
    const int danger = kingDangerForRoot();
    const int attack = danger + pawnStormForRoot() / 3 + openLineBonusForRoot() / 4;
    int bonus = std::min(85, attack * settings_.aggression / 240);
    const int deficit = rootMaterial_ - board_.materialDifference(rootColor_);
    if (deficit > 60 && danger >= 20 && evaluationFromRoot > -180) {
        const int trust = std::clamp(evaluationFromRoot + 180, 0, 180);
        const int compensation = std::min(deficit, 400) * std::min(danger, 80) * trust / (400 * 180);
        bonus += compensation * settings_.sacrificeBias / 300;
    }
    if (rootHadQueen_ && !board_.hasQueen(rootColor_) && std::abs(evaluationFromRoot) < 150) {
        bonus -= settings_.aggression / 12;
    }
    const int phase = std::min(12, board_.phase() - 4);
    return std::clamp(bonus, -25, 115) * phase / 12;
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
    if (move.isCastle()) {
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
    Bitboard ignored = squareBit(from) | squareBit(capturedSquare);
    while (depth < 30) {
        ++depth;
        const Bitboard attackers = attackersTo(to, side, occupancy, ignored);
        if (attackers == 0) {
            break;
        }
        Square attackerSquare = SquareNone;
        PieceType attackerType = PieceTypeNone;
        const int attackerValue = leastValuableAttacker(attackers, side, attackerSquare, attackerType);
        if (attackerType == King && attackersTo(to, opposite(side), occupancy, ignored)) {
            break;
        }
        gain[depth] = lastValue - gain[depth - 1];
        if (std::max(-gain[depth - 1], gain[depth]) < 0) {
            --depth;
            break;
        }
        occupancy &= ~squareBit(attackerSquare);
        ignored |= squareBit(attackerSquare);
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

void SearchWorker::scoreMoves(std::array<ScoredMove, MaxMoves>& moves, int& count, Move ttMove, int ply, bool inCheck) {
    MoveList list;
    movegen::generateLegal(board_, list, inCheck);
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
            const bool goodCapture = victimValue >= attackerValue || seeValue(move) >= 0;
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
                score += 1'500;
            }
            if (distanceBetween(move.to(), enemyKing) + 2 < distanceBetween(move.from(), enemyKing)) {
                score += 300;
            }
        }
        moves[static_cast<std::size_t>(count++)] = {move, score};
    }
    sortScored(moves, count);
}

int SearchWorker::quiescence(int alpha, int beta, int ply, int qdepth) {
    if (stopped_ || manager_.stop_.load(std::memory_order_relaxed)) {
        return 0;
    }
    addNode();
    checkLimits();
    if (stopped_) {
        return 0;
    }
    if (ply >= MaxSearchPly - 2 || qdepth >= 24) {
        return evaluate();
    }
    pvLength_[static_cast<std::size_t>(ply)] = ply;
    selectiveDepth_ = std::max(selectiveDepth_, ply);
    const bool inCheck = board_.inCheck();
    if (board_.isRepetition() || board_.isInsufficientMaterial()
        || (board_.isFiftyMoveDraw() && !inCheck)) {
        return drawValue();
    }
    int bestScore = inCheck ? -Infinity : evaluate();
    if (!inCheck) {
        if (bestScore >= beta) {
            return bestScore;
        }
        if (bestScore > alpha) {
            alpha = bestScore;
        }
    }
    const TranspositionProbe earlier = manager_.table_.probe(ttKey());
    if (earlier.hit && !inCheck) {
        const int ttScore = probeScore(earlier, ply);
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
    movegen::filterLegal(board_, list, 0, inCheck);
    const Color side = board_.sideToMove();
    std::array<QMove, MaxMoves> moves;
    int count = 0;
    for (int index = 0; index < list.size; ++index) {
        const Move move = list.moves[static_cast<std::size_t>(index)];
        PieceType victimType = PieceTypeNone;
        int victimValue = 0;
        if (move.isCapture()) {
            victimType = move.flag() == EnPassantCapture
                ? Pawn
                : typeOf(board_.pieceOn(move.to()));
            victimValue = pieceValue(victimType);
        }
        const int attackerValue = pieceValue(typeOf(board_.pieceOn(move.from())));
        bool check = false;
        if (!inCheck && move.isCapture()) {
            check = board_.givesCheck(move);
            if (!check) {
                const int threshold = targetInEnemyKingZone(move, side) ? -250 : 0;
                if (victimValue - attackerValue < threshold && !seeAtLeast(move, threshold)) {
                    continue;
                }
            }
        }
        int score = move.isPromotion() ? 100'000 + pieceValue(move.promotionType()) : 0;
        if (victimType != PieceTypeNone) {
            score += victimValue * 16 - attackerValue;
        }
        moves[static_cast<std::size_t>(count++)] = {move, score, victimType, check};
    }
    if (inCheck && count == 0) {
        return matedDistance(ply);
    }
    sortQMoves(moves, count);
    Move bestMove = Move::none();
    for (int index = 0; index < count; ++index) {
        const QMove& entry = moves[static_cast<std::size_t>(index)];
        const Move move = entry.move;
        if (!inCheck && entry.victim != PieceTypeNone && !move.isPromotion() && !entry.check
            && bestScore + pieceValue(entry.victim) + 180 <= alpha) {
            continue;
        }
        board_.makeMove(move);
        moveStack_[static_cast<std::size_t>(ply)] = move;
        const int score = -quiescence(-beta, -alpha, ply + 1, qdepth + 1);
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
    manager_.table_.store(ttKey(), bestMove, scoreToTt(bestScore, ply), 0, bound);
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
    const bool inCheck = board_.inCheck();
    if (board_.isRepetition() || board_.isInsufficientMaterial()
        || (board_.isFiftyMoveDraw() && !inCheck)) {
        return drawValue();
    }
    if (ply > 0) {
        alpha = std::max(alpha, matedDistance(ply));
        beta = std::min(beta, mateDistance(ply + 1));
        if (alpha >= beta) {
            return alpha;
        }
    }
    if (inCheck && ply < 48) {
        ++depth;
    }
    if (depth <= 0) {
        return quiescence(alpha, beta, ply);
    }
    const bool isPvNode = beta - alpha > 1;
    const TranspositionProbe earlier = manager_.table_.probe(ttKey());
    const Move ttMove = (earlier.hit && earlier.move != Move::none()
                         && board_.isLegal(earlier.move)) ? earlier.move : Move::none();
    if (earlier.hit && earlier.depth >= depth && !isPvNode) {
        const int ttScore = probeScore(earlier, ply);
        if (earlier.bound == BoundExact
            || (earlier.bound == BoundLower && ttScore >= beta)
            || (earlier.bound == BoundUpper && ttScore <= alpha)) {
            return ttScore;
        }
    }
    const int staticEval = evaluate();
    staticEvaluations_[static_cast<std::size_t>(ply)] = staticEval;
    const bool improving = ply >= 2 && staticEvaluations_[static_cast<std::size_t>(ply - 2)] != NoScore
        && staticEval > staticEvaluations_[static_cast<std::size_t>(ply - 2)];
    if (!isPvNode && !inCheck) {
        if (depth <= 7 && beta > -MateBound && staticEval - (improving ? 85 : 70) * depth >= beta) {
            return staticEval;
        }
        if (depth >= 3 && beta > -MateBound && staticEval >= beta
            && board_.hasNonPawnMaterial(board_.sideToMove())
            && (ply == 0 || !moveStack_[ply - 1].isNone())) {
            const int reduction = 3 + depth / 4
                               + std::min(3, std::max(0, (staticEval - beta) / 200));
            moveStack_[static_cast<std::size_t>(ply)] = Move::none();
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
        const int razorScore = quiescence(alpha, alpha + 1, ply);
        if (stopped_) {
            return 0;
        }
        if (razorScore <= alpha) {
            return razorScore;
        }
    }
    const bool futility = !isPvNode && !inCheck && depth <= 10
        && staticEval + 140 * depth + 50 <= alpha;
    if (!isPvNode && !inCheck && ttMove.isNone() && depth >= 4) {
        --depth;
    }
    std::array<ScoredMove, MaxMoves> moves;
    int moveCount = 0;
    scoreMoves(moves, moveCount, ttMove, ply, inCheck);
    if (moveCount == 0) {
        return inCheck ? matedDistance(ply) : drawValue();
    }
    if (inCheck && moveCount == 1 && ply < 48) {
        ++depth;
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
    std::array<Move, MaxMoves> searchedQuiets;
    int quietCount = 0;
    for (int index = 0; index < moveCount; ++index) {
        const Move move = moves[static_cast<std::size_t>(index)].move;
        const bool capture = move.isCapture();
        const bool quiet = move.isQuiet();
        const bool attacking = side == rootColor_ && settings_.aggression >= 180
                            && board_.phase() > 8 && targetInEnemyKingZone(move, side);
        const bool givesCheck = (quiet || (!isPvNode && capture && played > 0 && depth <= 12))
                             && board_.givesCheck(move);
        if (!isPvNode && !inCheck && quiet && depth <= 7 && !givesCheck && !attacking
            && played >= (3 + depth * depth) / (improving ? 1 : 2)) {
            continue;
        }
        if (futility && quiet && !givesCheck && !attacking && played > 0) {
            continue;
        }
        if (!isPvNode && capture && !givesCheck && played > 0 && depth <= 12) {
            const int threshold = targetInEnemyKingZone(move, side) ? -250 : -60 * depth;
            if (seeValue(move) < threshold) {
                continue;
            }
        }
        if (!isPvNode && !inCheck && quiet && !givesCheck && played > 0 && depth <= 8
            && board_.isSquareAttacked(move.to(), opposite(side))) {
            const int threshold = -20 * depth * depth - (attacking ? 150 : 0);
            if (seeValue(move) < threshold) {
                continue;
            }
        }
        const Move counter = previousMove != Move::none()
            ? counterMoves_[static_cast<std::size_t>(side)][previousMove.to()][move.from()]
            : Move::none();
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
                reduction = lmrTable()[static_cast<std::size_t>(std::clamp(depth, 1, 63))]
                                      [static_cast<std::size_t>(std::clamp(played, 1, 63))];
                bool opensLine = false;
                const Bitboard line = lineSquares(move.from(), enemyKing);
                if (line != 0 && (line & squareBit(move.to())) == 0) {
                    const Bitboard behind = betweenSquares(enemyKing, move.from()) & ownSliders;
                    opensLine = behind != 0;
                }
                if (givesCheck || opensLine || counter == move) {
                    reduction = 0;
                } else {
                    const int historyScore = history_[static_cast<std::size_t>(side)]
                                                      [move.from()][move.to()];
                    reduction -= std::clamp(historyScore / 4000, -2, 2);
                    if (attacking || distanceBetween(move.to(), enemyKing) <= 2) {
                        --reduction;
                    }
                }
                if (!isPv && reduction > 0) {
                    ++reduction;
                } else if (isPv) {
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
    manager_.table_.store(ttKey(), bestMove, scoreToTt(bestScore, ply), depth, bound);
    return bestScore;
}

int SearchWorker::rootSearch(int depth, int alpha, int beta) {
    int best = -Infinity;
    currentBestMove_ = Move::none();
    rootScores_.fill(-Infinity);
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
        rootScores_[static_cast<std::size_t>(index)] = score;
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

void SearchManager::prepareTiming(const Board& root, const SearchLimits& limits, double timeScale,
                                  int timeCapMs) {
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
        const std::int64_t budget = limits.movetimeMilliseconds;
        const std::int64_t reserve = std::clamp<std::int64_t>(budget / 20, 25, 150);
        soft = std::max<std::int64_t>(1, budget - reserve);
        hard = std::max<std::int64_t>(1, budget - reserve);
    } else {
        const std::int64_t timeLeft = root.sideToMove() == White
            ? limits.whiteTimeMilliseconds : limits.blackTimeMilliseconds;
        const std::int64_t increment = root.sideToMove() == White
            ? limits.whiteIncrementMilliseconds : limits.blackIncrementMilliseconds;
        if (timeLeft > 0) {
            const int moves = limits.movesToGo > 0 ? std::min(limits.movesToGo, 60) : 45;
            soft = timeLeft / moves + increment * 3 / 4;
            soft = std::max<std::int64_t>(1, std::min(soft, timeLeft / 3));
            soft = std::max<std::int64_t>(1, static_cast<std::int64_t>(soft * timeScale));
            hard = soft * 3 + increment * 2;
            hard = std::max<std::int64_t>(1, static_cast<std::int64_t>(hard * timeScale));
            if (timeCapMs > 0) {
                const std::int64_t cap = timeCapMs;
                soft = std::min(soft, cap);
                hard = std::min(hard, cap);
            }
            hard = std::min(timeLeft - 30, hard);
            hard = std::max(soft, hard);
            hard = std::max<std::int64_t>(1, hard);
        } else if (timeCapMs > 0) {
            soft = timeCapMs;
            hard = timeCapMs;
        }
    }
    if (timeCapMs > 0 && hard > 0) {
        soft = std::min(soft, static_cast<std::int64_t>(timeCapMs));
        hard = std::min(hard, static_cast<std::int64_t>(timeCapMs));
    }
    if (soft > 0 && hard > 0) {
        soft = std::min(soft, hard);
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

SearchResult SearchManager::search(const Board& root, const SearchLimits& requestedLimits,
                                   const SearchSettings& settings) {
    stop_.store(false, std::memory_order_relaxed);
    nodes_.store(0, std::memory_order_relaxed);
    if (settings.hashMegabytes > 0 && settings.hashMegabytes != hashMegabytes_) {
        resizeTable(static_cast<std::size_t>(settings.hashMegabytes));
    }
    const ThinkProfile profile = resolveThinkProfile(settings.thinkMode);
    const int depthCap = combineCap(profile.maxDepth, settings.thinkDepth);
    const int timeCapMs = combineCap(profile.maxTimeMilliseconds, settings.thinkTime);
    SearchLimits limits = requestedLimits;
    if (!limits.ponder) {
        if (limits.infinite) {
            if (depthCap > 0) {
                limits.depth = std::min(limits.depth, depthCap);
            }
            if (timeCapMs > 0) {
                limits.infinite = false;
                limits.movetimeMilliseconds = timeCapMs;
            }
        } else {
            if (depthCap > 0) {
                limits.depth = std::min(limits.depth, depthCap);
            }
            if (limits.movetimeMilliseconds > 0) {
                if (profile.timeScale != 1.0 || timeCapMs > 0) {
                    const double scaled = static_cast<double>(limits.movetimeMilliseconds) * profile.timeScale;
                    std::int64_t effective = std::max<std::int64_t>(1, static_cast<std::int64_t>(scaled));
                    if (timeCapMs > 0) {
                        effective = std::min<std::int64_t>(effective, timeCapMs);
                    }
                    limits.movetimeMilliseconds = effective;
                }
            } else if (timeCapMs > 0 && limits.whiteTimeMilliseconds <= 0
                       && limits.blackTimeMilliseconds <= 0) {
                limits.movetimeMilliseconds = timeCapMs;
            }
        }
    }
    limits_ = limits;
    prepareTiming(root, limits, profile.timeScale, timeCapMs);
    if (settings.planRerank && limits.movetimeMilliseconds >= 80) {
        softDeadline_ = startTime_ + (hardDeadline_ - startTime_) * 85 / 100;
    }
    {
        std::ostringstream thought;
        const int percent = static_cast<int>(profile.timeScale * 100.0 + 0.5);
        thought << "info string think mode " << profile.name
                << " timeScale " << percent << "%"
                << " depthCap " << (limits_.ponder ? 0 : depthCap)
                << " timeCap " << (limits_.ponder ? 0 : timeCapMs);
        publish(thought.str());
    }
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





