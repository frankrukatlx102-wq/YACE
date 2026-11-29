#include "bitboard.hpp"
#include "datagen.hpp"
#include "uci.hpp"

#include <cstdlib>
#include <iostream>
#include <string>
#include <thread>

int main(int argc, char** argv) {
    yace::initializeBitboards();
    if (argc >= 5 && std::string(argv[1]) == "--datagen") {
        const int threads = std::atoi(argv[2]);
        const std::string bookPath = argv[3];
        const std::string outputPath = argv[4];
        return yace::datagen::run(threads, bookPath, outputPath);
    }
    if (argc >= 2) {
        std::cerr << "usage: yace [--datagen <threads> <book.epd> <output.bin>]" << std::endl;
        return 1;
    }
    yace::UciEngine engine;
    std::thread reader([&engine]() { engine.readLoop(); });
    reader.join();
    return 0;
}
