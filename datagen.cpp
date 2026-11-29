#include "datagen.hpp"

#include "bitboard.hpp"
#include "board.hpp"
#include "movegen.hpp"
#include "search.hpp"
#include "types.hpp"

#include <algorithm>
#include <atomic>
#include <cstdint>
#include <fstream>
#include <iostream>
#include <mutex>
#include <random>
#include <sstream>
#include <string>
#include <thread>
#include <vector>

#pragma pack(push, 1)
struct BulletRecord {
    std::uint64_t occ;
    std::uint8_t pcs[16];
    std::int16_t score;
    std::uint8_t result;
    std::uint8_t ksq;
    std::uint8_t opp_ksq;
    std::uint8_t extra[3];
};
#pragma pack(pop)

static_assert(sizeof(BulletRecord) == 32);

namespace yace::datagen {

namespace {

std::string readFen(const std::string& line) {
    if (line.empty() || line[0] == '#') {
        return {};
    }
    std::istringstream stream(line);
    std::vector<std::string> fields;
    std::string token;
    while (fields.size() < 4 && stream >> token) {
        fields.push_back(token);
    }
    if (fields.size() < 4) {
        return {};
    }
    return fields[0] + " " + fields[1] + " " + fields[2] + " " + fields[3] + " 0 1";
}

std::vector<std::string> loadBook(const std::string& path) {
    std::vector<std::string> book;
    std::ifstream file(path);
    std::string line;
    Board validator;
    while (std::getline(file, line)) {
        const std::string fen = readFen(line);
        if (fen.empty()) {
            continue;
        }
        if (validator.setFen(fen)) {
            book.push_back(fen);
        }
    }
    return book;
}

BulletRecord makeRecord(const Board& board, int whiteScore) {
    BulletRecord record{};
    record.occ = board.occupied();
    Bitboard pieces = record.occ;
    int pieceIndex = 0;
    while (pieces != 0) {
        const Square square = popLeastSignificantBit(pieces);
        const Piece piece = board.pieceOn(square);
        const std::uint8_t code = static_cast<std::uint8_t>(piece);
        const int byteIndex = pieceIndex / 2;
        if ((pieceIndex & 1) == 0) {
            record.pcs[byteIndex] |= static_cast<std::uint8_t>(code & 0x0f);
        } else {
            record.pcs[byteIndex] |= static_cast<std::uint8_t>((code & 0x0f) << 4);
        }
        ++pieceIndex;
    }
    record.score = static_cast<std::int16_t>(std::clamp(whiteScore, -32000, 32000));
    record.result = 1;
    record.ksq = static_cast<std::uint8_t>(board.kingSquare(board.sideToMove()));
    record.opp_ksq = static_cast<std::uint8_t>(board.kingSquare(opposite(board.sideToMove())));
    return record;
}

bool hasTacticalMove(const Board& board) {
    MoveList list;
    movegen::generateLegal(board, list);
    for (int index = 0; index < list.size; ++index) {
        const Move move = list.moves[static_cast<std::size_t>(index)];
        if (move.isCapture() || move.isPromotion()) {
            return true;
        }
    }
    return false;
}

std::uint8_t gameResult(const Board& board, int lastWhiteScore) {
    if (board.isInsufficientMaterial() || board.isFiftyMoveDraw() || board.isThreefoldRepetition()) {
        return 1;
    }
    if (lastWhiteScore > 250) {
        return 2;
    }
    if (lastWhiteScore < -250) {
        return 0;
    }
    return 1;
}

void worker(int id, int threadCount, const std::vector<std::string>& book,
            std::ofstream& output, std::mutex& outputMutex,
            std::atomic<std::uint64_t>& games, std::mutex& printMutex) {
    std::mt19937_64 random(0x9e3779b97f4a7c15ULL + static_cast<std::uint64_t>(id) * 0xd1b54a32d192ed03ULL);
    SearchManager manager;
    manager.resizeTable(16);
    manager.setInfoSink([](const std::string&) {});
    SearchSettings settings;
    settings.threads = 1;
    settings.hashMegabytes = 16;
    settings.aggression = 160;
    settings.contempt = 100;
    settings.sacrificeBias = 120;
    SearchLimits limits;
    limits.depth = 8;

    while (true) {
        Board board;
        if (book.empty()) {
            board.setStartPosition();
        } else {
            const std::string& fen = book[static_cast<std::size_t>(random() % book.size())];
            if (!board.setFen(fen)) {
                continue;
            }
        }
        const int openingMoves = 2 + static_cast<int>(random() % 3);
        bool openingPlayed = true;
        for (int moveIndex = 0; moveIndex < openingMoves; ++moveIndex) {
            MoveList legal;
            movegen::generateLegal(board, legal);
            if (legal.size == 0) {
                openingPlayed = false;
                break;
            }
            const Move move = legal.moves[static_cast<std::size_t>(random() % static_cast<std::uint64_t>(legal.size))];
            board.makeMove(move);
        }
        if (!openingPlayed) {
            continue;
        }

        manager.clearTable();
        std::vector<BulletRecord> records;
        records.reserve(160);
        std::uint8_t result = 1;
        bool decided = false;
        int lastWhiteScore = 0;
        for (int ply = 0; ply < 320; ++ply) {
            MoveList legal;
            movegen::generateLegal(board, legal);
            if (legal.size == 0) {
                result = board.inCheck()
                    ? static_cast<std::uint8_t>(board.sideToMove() == White ? 0 : 2)
                    : 1;
                decided = true;
                break;
            }
            if (board.isThreefoldRepetition() || board.isFiftyMoveDraw() || board.isInsufficientMaterial()) {
                result = 1;
                decided = true;
                break;
            }
            const SearchResult searchResult = manager.search(board, limits, settings);
            if (searchResult.bestMove.isNone()) {
                result = board.inCheck()
                    ? static_cast<std::uint8_t>(board.sideToMove() == White ? 0 : 2)
                    : 1;
                decided = true;
                break;
            }
            const int whiteScore = board.sideToMove() == White ? searchResult.score : -searchResult.score;
            lastWhiteScore = whiteScore;
            if (!board.inCheck() && !hasTacticalMove(board)) {
                records.push_back(makeRecord(board, whiteScore));
            }
            board.makeMove(searchResult.bestMove);
        }
        if (!decided) {
            result = gameResult(board, lastWhiteScore);
        }
        for (BulletRecord& record : records) {
            record.result = result;
        }
        if (!records.empty()) {
            std::lock_guard<std::mutex> lock(outputMutex);
            output.write(reinterpret_cast<const char*>(records.data()),
                         static_cast<std::streamsize>(records.size() * sizeof(BulletRecord)));
            output.flush();
        }
        const std::uint64_t gameNumber = games.fetch_add(1, std::memory_order_relaxed) + 1;
        if (gameNumber % 4 == 0 || (gameNumber < 8 && id == threadCount - 1)) {
            std::lock_guard<std::mutex> lock(printMutex);
            std::cout << "datagen games " << gameNumber
                      << " positions " << records.size() << std::endl;
        }
    }
}

}

int run(int threads, const std::string& bookPath, const std::string& outputPath) {
    const int threadCount = std::clamp(threads, 1, 128);
    std::vector<std::string> book = loadBook(bookPath);
    std::ofstream output(outputPath, std::ios::binary | std::ios::trunc);
    if (!output) {
        std::cerr << "unable to open output " << outputPath << std::endl;
        return 1;
    }
    std::atomic<std::uint64_t> games{0};
    std::mutex outputMutex;
    std::mutex printMutex;
    std::vector<std::thread> workers;
    workers.reserve(static_cast<std::size_t>(threadCount));
    for (int id = 0; id < threadCount; ++id) {
        workers.emplace_back(worker, id, threadCount, std::cref(book),
                             std::ref(output), std::ref(outputMutex),
                             std::ref(games), std::ref(printMutex));
    }
    for (std::thread& thread : workers) {
        thread.join();
    }
    return 0;
}

}
