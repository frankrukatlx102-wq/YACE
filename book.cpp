#include "book.hpp"

#include "board.hpp"
#include "movegen.hpp"

#include <algorithm>
#include <array>
#include <cctype>
#include <cstdint>
#include <random>
#include <sstream>
#include <string>
#include <unordered_map>
#include <vector>

namespace yace::book {

namespace {

struct FamilyDef {
    const char* id;
    const char* label;
    Color side;
};

struct LineDef {
    const char* family;
    Color side;
    const char* moves;
};

struct Entry {
    Move move;
    const char* family;
    const char* label;
    int depth;
    int weight;
};

struct Table {
    std::unordered_map<std::uint64_t, std::vector<Entry>> positions;
};

constexpr FamilyDef Families[] = {
    {"Italian_Game", "Italian Game", White},
    {"Ruy_Lopez", "Ruy Lopez", White},
    {"Scotch_Game", "Scotch Game", White},
    {"Scotch_Gambit", "Scotch Gambit", White},
    {"Vienna_Game", "Vienna Game", White},
    {"Kings_Gambit", "King's Gambit", White},
    {"Queens_Gambit", "Queen's Gambit", White},
    {"London_System", "London System", White},
    {"English_Opening", "English Opening", White},
    {"Reti_Opening", "Reti Opening", White},
    {"Kings_Indian_Attack", "King's Indian Attack", White},
    {"Catalan_Opening", "Catalan Opening", White},
    {"Alien_Gambit", "Alien Gambit", White},
    {"Sicilian_Defence", "Sicilian Defence", Black},
    {"Caro_Kann_Defence", "Caro-Kann Defence", Black},
    {"French_Defence", "French Defence", Black},
    {"Scandinavian_Defence", "Scandinavian Defence", Black},
    {"Alekhine_Defence", "Alekhine Defence", Black},
    {"Pirc_Defence", "Pirc Defence", Black},
    {"Modern_Defence", "Modern Defence", Black},
    {"Kings_Indian_Defence", "King's Indian Defence", Black},
    {"Nimzo_Indian_Defence", "Nimzo-Indian Defence", Black},
    {"Queens_Gambit_Declined", "Queen's Gambit Declined", Black},
    {"Slav_Defence", "Slav Defence", Black},
    {"Dutch_Defence", "Dutch Defence", Black},
    {"Benoni_Defence", "Benoni Defence", Black},
    {"Grunfeld_Defence", "Grunfeld Defence", Black},
    {"Queens_Indian_Defence", "Queen's Indian Defence", Black},
};

constexpr LineDef Lines[] = {
    {"Italian_Game", White, "e2e4 e7e5 g1f3 b8c6 f1c4 f8c5 c2c3 g8f6 d2d3 d7d6"},
    {"Italian_Game", White, "e2e4 e7e5 g1f3 b8c6 f1c4 g8f6 d2d3 f8c5 c2c3 d7d6"},
    {"Italian_Game", White, "e2e4 e7e5 g1f3 b8c6 f1c4 f8e7 d2d3 g8f6 c2c3 d7d6"},
    {"Italian_Game", White, "e2e4 e7e5 g1f3 b8c6 f1c4 g8f6 d2d3 d7d6 c2c3 f8e7"},
    {"Italian_Game", White, "e2e4 e7e5 g1f3 b8c6 f1c4 g8f6 d2d3 h7h6 c2c3 f8c5"},
    {"Ruy_Lopez", White, "e2e4 e7e5 g1f3 b8c6 f1b5 a7a6 b5a4 g8f6 e1g1 f8e7 f1e1 b7b5 a4b3 d7d6 c2c3 e8g8 h2h3"},
    {"Ruy_Lopez", White, "e2e4 e7e5 g1f3 b8c6 f1b5 g8f6 e1g1 f6e4 d2d4 e4d6 b5c6 d7c6 d4e5 d6f5"},
    {"Ruy_Lopez", White, "e2e4 e7e5 g1f3 b8c6 f1b5 a7a6 b5c6 d7c6 e1g1 f8e7 d2d3 g8f6 b1c3 e8g8"},
    {"Scotch_Game", White, "e2e4 e7e5 g1f3 b8c6 d2d4 e5d4 f3d4 f8c5 d4b3 c5b6"},
    {"Scotch_Game", White, "e2e4 e7e5 g1f3 b8c6 d2d4 e5d4 f3d4 g8f6 d4c6 b7c6 e4e5 d8e7 d1e2 f6d5"},
    {"Scotch_Gambit", White, "e2e4 e7e5 g1f3 b8c6 d2d4 e5d4 f1c4 f8c5 c2c3 d4c3 c4f7 e8f7 d1d5 f7e8 d5h5 e8f8 h5c5"},
    {"Scotch_Gambit", White, "e2e4 e7e5 g1f3 b8c6 d2d4 e5d4 f1c4 f8c5 c2c3 g8f6 c3d4 c5b4 c1d2"},
    {"Scotch_Gambit", White, "e2e4 e7e5 g1f3 b8c6 d2d4 e5d4 f1c4 g8f6 e4e5 d7d5 c4b5 f6e4 f3d4"},
    {"Vienna_Game", White, "e2e4 e7e5 b1c3 g8f6 f2f4 d7d5 f4e5 f6e4 g1f3 f8e7 d2d4 e8g8"},
    {"Vienna_Game", White, "e2e4 e7e5 b1c3 b8c6 f2f4 e5f4 g1f3 g7g5 h2h4 g5g4 f3g5 h7h6"},
    {"Kings_Gambit", White, "e2e4 e7e5 f2f4 e5f4 g1f3 d7d5 e4d5 g8f6 f1b5 c7c6 d5c6 b7c6"},
    {"Kings_Gambit", White, "e2e4 e7e5 f2f4 e5f4 g1f3 g8f6 e4e5 f6h5 d2d4 d7d6 g2g4 h5g3"},
    {"Queens_Gambit", White, "d2d4 d7d5 c2c4 e7e6 b1c3 g8f6 c1g5 f8e7 e2e3 e8g8 g1f3 b8d7 f1d3 c7c5"},
    {"Queens_Gambit", White, "d2d4 d7d5 c2c4 c7c6 g1f3 g8f6 b1c3 d5c4 a2a4 c8f5 e2e3 e7e6 f1c4 f8b4"},
    {"Queens_Gambit", White, "d2d4 d7d5 c2c4 d5c4 g1f3 g8f6 e2e3 e7e6 f1c4 c7c5 e1g1 a7a6 d1e2 b7b5 c4b3 c8b7"},
    {"Queens_Gambit", White, "d2d4 d7d5 c2c4 e7e6 b1c3 g8f6 g1f3 f8b4 c1g5 h7h6 g5h4 g7g5 h4g3 f6e4"},
    {"London_System", White, "d2d4 d7d5 g1f3 g8f6 c1f4 c7c5 e2e3 b8c6 c2c3 e7e6 b1d2 f8d6 f4g3 e8g8"},
    {"London_System", White, "d2d4 g8f6 g1f3 e7e6 c1f4 b7b6 e2e3 c8b7 f1d3 f8e7 b1d2 e8g8"},
    {"London_System", White, "d2d4 d7d5 c1f4 g8f6 e2e3 c7c5 c2c3 b8c6 b1d2 c8f5"},
    {"English_Opening", White, "c2c4 e7e5 b1c3 g8f6 g1f3 b8c6 g2g3 d7d5 c4d5 f6d5 f1g2 d5b6 e1g1 f8e7"},
    {"English_Opening", White, "c2c4 c7c5 g1f3 g8f6 b1c3 b8c6 g2g3 d7d5 c4d5 f6d5 f1g2 d5c7 e1g1 e7e6"},
    {"English_Opening", White, "c2c4 e7e6 b1c3 d7d5 d2d4 g8f6 g1f3 f8e7 c1f4 e8g8 e2e3 c7c5"},
    {"English_Opening", White, "c2c4 g8f6 b1c3 e7e5 g2g3 c7c6 f1g2 d7d5 c4d5 c6d5 d2d4 e5d4 d1d4 b8c6"},
    {"Reti_Opening", White, "g1f3 d7d5 c2c4 e7e6 g2g3 g8f6 f1g2 f8e7 e1g1 e8g8 b2b3 b7b6 c1b2 c8b7"},
    {"Reti_Opening", White, "g1f3 g8f6 c2c4 e7e6 b1c3 d7d5 d2d4 f8e7 c1f4 e8g8 e2e3 c7c5"},
    {"Kings_Indian_Attack", White, "g1f3 g8f6 g2g3 g7g6 f1g2 f8g7 e1g1 e8g8 d2d3 d7d6 b1d2 b8d7 e2e4 e7e5"},
    {"Kings_Indian_Attack", White, "g1f3 d7d5 g2g3 g8f6 f1g2 e7e6 e1g1 f8e7 d2d3 e8g8 b1d2 b8d7 e2e4 c7c5"},
    {"Kings_Indian_Attack", White, "g1f3 g8f6 g2g3 d7d5 f1g2 c7c6 e1g1 c8f5 d2d3 e7e6 b1d2 f8e7"},
    {"Catalan_Opening", White, "d2d4 g8f6 c2c4 e7e6 g1f3 d7d5 g2g3 f8e7 f1g2 e8g8 e1g1 d5c4 d1c2 a7a6"},
    {"Catalan_Opening", White, "d2d4 g8f6 g1f3 e7e6 g2g3 d7d5 f1g2 f8e7 e1g1 e8g8 c2c4 d5c4 d1c2 b7b6"},
    {"Alien_Gambit", White, "e2e4 c7c6 d2d4 d7d5 b1c3 d5e4 c3e4 g8f6 e4g5 h7h6 g5f7 e8f7 g1f3 c6c5 f1c4 e7e6 d1e2 c5d4 c1d2 b8c6 e1c1"},
    {"Alien_Gambit", White, "e2e4 c7c6 d2d4 d7d5 b1c3 d5e4 c3e4 g8f6 e4g5 h7h6 g5f7 e8f7 g1f3 c8g4 f3e5 f7g8 e5g4"},
    {"Alien_Gambit", White, "e2e4 c7c6 d2d4 d7d5 b1c3 d5e4 c3e4 g8f6 e4g5 h7h6 g5f7 e8f7 g1f3 c8g4 f3e5 f7e8 f1c4 g4d1 c4f7"},
    {"Alien_Gambit", White, "e2e4 c7c6 d2d4 d7d5 b1c3 d5e4 c3e4 g8f6 e4g5 h7h6 g5f7 e8f7 g1f3 c8f5 f3e5 f7g8 f1c4 e7e6 g2g4"},
    {"Alien_Gambit", White, "e2e4 c7c6 d2d4 d7d5 b1d2 d5e4 d2e4 g8f6 e4g5 h7h6 g5f7 e8f7 g1f3 c6c5 f1c4 e7e6 d1e2 c5d4 c1d2 b8c6 e1c1"},
    {"Sicilian_Defence", Black, "e2e4 c7c5 g1f3 d7d6 d2d4 c5d4 f3d4 g8f6 b1c3 a7a6 c1e3 e7e5 d4b3 c8e6"},
    {"Sicilian_Defence", Black, "e2e4 c7c5 g1f3 b8c6 d2d4 c5d4 f3d4 g8f6 b1c3 e7e5 d4b5 d7d6 c1g5 a7a6"},
    {"Sicilian_Defence", Black, "e2e4 c7c5 g1f3 d7d6 d2d4 c5d4 f3d4 g8f6 b1c3 a7a6 c1g5 e7e6 f2f4 f8e7 d1f3 d8c7"},
    {"Sicilian_Defence", Black, "e2e4 c7c5 g1f3 d7d6 d2d4 c5d4 f3d4 g8f6 b1c3 g7g6 c1e3 f8g7 f2f3 e8g8 d1d2 b8c6"},
    {"Sicilian_Defence", Black, "e2e4 c7c5 g1f3 b8c6 d2d4 c5d4 f3d4 g8f6 b1c3 e7e5 d4b5 d7d6 c1g5 a7a6 g5f6 g7f6"},
    {"Sicilian_Defence", Black, "e2e4 c7c5 b1c3 b8c6 g2g3 g7g6 f1g2 f8g7 d2d3 d7d6 f2f4 e7e6 g1f3 g8e7 e1g1 e8g8"},
    {"Caro_Kann_Defence", Black, "e2e4 c7c6 d2d4 d7d5 e4e5 c8f5 g1f3 e7e6 f1e2 c6c5 c2c3 b8c6 e1g1 g8e7"},
    {"Caro_Kann_Defence", Black, "e2e4 c7c6 d2d4 d7d5 b1c3 d5e4 c3e4 c8f5 e4g3 f5g6 g1f3 b8d7 h2h4 h7h6 h4h5 g6h7 f1d3 h7d3 d1d3 e7e6"},
    {"Caro_Kann_Defence", Black, "e2e4 c7c6 d2d4 d7d5 b1c3 g8f6 e4e5 f6d7 f2f4 e7e6 g1f3 c6c5 c1e3 c5d4"},
    {"French_Defence", Black, "e2e4 e7e6 d2d4 d7d5 b1c3 g8f6 c1g5 f8e7 e4e5 f6d7 g5e7 d8e7 g1f3 e8g8 f1d3 c7c5"},
    {"French_Defence", Black, "e2e4 e7e6 d2d4 d7d5 b1c3 g8f6 e4e5 f6d7 f2f4 c7c5 g1f3 b8c6 c1e3 f8e7 d1d2 e8g8"},
    {"French_Defence", Black, "e2e4 e7e6 d2d4 d7d5 b1d2 g8f6 e4e5 f6d7 f1d3 c7c5 c2c3 b8c6 g1e2 c5d4"},
    {"French_Defence", Black, "e2e4 e7e6 d2d4 d7d5 e4e5 c7c5 c2c3 b8c6 g1f3 d8b6 a2a3 c8d7 b2b4 c5d4 c3d4"},
    {"Scandinavian_Defence", Black, "e2e4 d7d5 e4d5 d8d5 b1c3 d5a5 d2d4 g8f6 g1f3 c8f5 f1c4 e7e6 c1d2 f8b4 d1e2 b8c6"},
    {"Scandinavian_Defence", Black, "e2e4 d7d5 e4d5 g8f6 d2d4 d8d5 g1f3 c8g4 f1e2 b8c6 e1g1 e7e6 c2c4 d5a5"},
    {"Scandinavian_Defence", Black, "e2e4 d7d5 e4d5 d8d5 b1c3 d5d8 d2d4 g8f6 g1f3 c8f5 f1c4 e7e6 e1g1 f8d6"},
    {"Scandinavian_Defence", Black, "e2e4 d7d5 e4d5 g8f6 d2d4 f6d5 g1f3 c8g4 f1e2 e7e6 e1g1 f8e7 c2c4 d5b6"},
    {"Alekhine_Defence", Black, "e2e4 g8f6 e4e5 f6d5 d2d4 d7d6 c2c4 d5b6 g1f3 g7g6 c1e3 f8g7 b1c3 b8c6"},
    {"Alekhine_Defence", Black, "e2e4 g8f6 e4e5 f6d5 g1f3 d7d6 d2d4 d6e5 f3e5 c8d7 f1c4 e7e6 b1c3 b8c6"},
    {"Alekhine_Defence", Black, "e2e4 g8f6 e4e5 f6d5 d2d4 d7d6 g1f3 d6e5 f3e5 e7e6 f1d3 b8c6 d1e2"},
    {"Pirc_Defence", Black, "e2e4 d7d6 d2d4 g8f6 b1c3 g7g6 f2f4 f8g7 g1f3 e8g8 f1d3 b8c6 e1g1 c8g4"},
    {"Pirc_Defence", Black, "e2e4 d7d6 d2d4 g8f6 b1c3 g7g6 g1f3 f8g7 f1e2 e8g8 e1g1 b8c6 c1e3 c8g4"},
    {"Pirc_Defence", Black, "e2e4 d7d6 d2d4 g8f6 b1c3 g7g6 c1e3 f8g7 d1d2 c7c6 f1d3 b8d7 g1f3 e8g8"},
    {"Modern_Defence", Black, "e2e4 g7g6 d2d4 f8g7 b1c3 d7d6 g1f3 c7c6 f1c4 g8f6 d1e2 e8g8"},
    {"Modern_Defence", Black, "e2e4 g7g6 d2d4 f8g7 g1f3 d7d6 c2c4 g8f6 b1c3 e8g8 f1e2 c8g4"},
    {"Modern_Defence", Black, "e2e4 g7g6 d2d4 f8g7 b1c3 d7d6 c1e3 g8f6 d1d2 e8g8 g1f3 c7c6"},
    {"Kings_Indian_Defence", Black, "d2d4 g8f6 c2c4 g7g6 b1c3 f8g7 e2e4 d7d6 g1f3 e8g8 f1e2 e7e5 e1g1 b8c6 d4d5 c6e7"},
    {"Kings_Indian_Defence", Black, "d2d4 g8f6 c2c4 g7g6 b1c3 f8g7 e2e4 d7d6 f2f3 e8g8 c1e3 e7e5 d4d5 c7c6 g1e2 c6d5"},
    {"Kings_Indian_Defence", Black, "d2d4 g8f6 c2c4 g7g6 b1c3 f8g7 g1f3 e8g8 e2e4 d7d6 f1e2 e7e5 e1g1 b8c6 d4d5 c6e7"},
    {"Kings_Indian_Defence", Black, "d2d4 g8f6 g1f3 g7g6 c2c4 f8g7 b1c3 e8g8 e2e4 d7d6 f1e2 e7e5 e1g1 b8c6 d4d5 c6e7"},
    {"Nimzo_Indian_Defence", Black, "d2d4 g8f6 c2c4 e7e6 b1c3 f8b4 e2e3 e8g8 f1d3 d7d5 g1f3 c7c5 e1g1 b8c6 a2a3 b4c3 b2c3 d5c4 d3c4 d8c7"},
    {"Nimzo_Indian_Defence", Black, "d2d4 g8f6 c2c4 e7e6 b1c3 f8b4 d1c2 e8g8 a2a3 b4c3 c2c3 b7b6 c1g5 c8b7 e2e3 c7c5"},
    {"Nimzo_Indian_Defence", Black, "d2d4 g8f6 c2c4 e7e6 b1c3 f8b4 e2e3 b7b6 f1d3 c8b7 g1f3 e8g8 e1g1 d7d5 c4d5 e6d5"},
    {"Queens_Gambit_Declined", Black, "d2d4 d7d5 c2c4 e7e6 b1c3 g8f6 c1g5 f8e7 e2e3 e8g8 g1f3 b8d7 f1d3 c7c5 e1g1 d5c4 d3c4 a7a6"},
    {"Queens_Gambit_Declined", Black, "d2d4 d7d5 c2c4 e7e6 g1f3 g8f6 b1c3 f8e7 c1f4 e8g8 e2e3 c7c5 d4c5 e7c5 d1c2 b8c6"},
    {"Queens_Gambit_Declined", Black, "d2d4 d7d5 c2c4 e7e6 b1c3 g8f6 g1f3 f8e7 c1g5 e8g8 e2e3 b8d7 f1d3 c7c5 e1g1 d5c4 d3c4 a7a6"},
    {"Queens_Gambit_Declined", Black, "d2d4 d7d5 c2c4 e7e6 b1c3 g8f6 g1f3 f8e7 c1f4 e8g8 e2e3 c7c5 d4c5 e7c5 d1c2 b8c6"},
    {"Slav_Defence", Black, "d2d4 d7d5 c2c4 c7c6 g1f3 g8f6 b1c3 e7e6 c1g5 h7h6 g5h4 d5c4 e2e4 g7g5 h4g3 b7b5"},
    {"Slav_Defence", Black, "d2d4 d7d5 c2c4 c7c6 g1f3 g8f6 b1c3 d5c4 a2a4 c8f5 e2e3 e7e6 f1c4 f8b4 e1g1 e8g8"},
    {"Slav_Defence", Black, "d2d4 d7d5 c2c4 c7c6 b1c3 g8f6 g1f3 e7e6 c1f4 f8e7 e2e3 e8g8 f1d3 b7b6"},
    {"Slav_Defence", Black, "d2d4 d7d5 c2c4 c7c6 g1f3 g8f6 b1c3 e7e6 e2e3 b8d7 f1d3 f8d6 e1g1 e8g8"},
    {"Dutch_Defence", Black, "d2d4 f7f5 g2g3 g8f6 f1g2 e7e6 g1f3 f8e7 e1g1 e8g8 c2c4 d7d6 b1c3 d8e8"},
    {"Dutch_Defence", Black, "d2d4 f7f5 g1f3 g8f6 c2c4 e7e6 g2g3 f8e7 f1g2 e8g8 e1g1 d7d6 b1c3 d8e8"},
    {"Dutch_Defence", Black, "d2d4 f7f5 c2c4 g8f6 b1c3 e7e6 g1f3 f8b4 c1g5 h7h6 g5h4 e8g8 e2e3 b7b6"},
    {"Benoni_Defence", Black, "d2d4 g8f6 c2c4 c7c5 d4d5 e7e6 b1c3 e6d5 c4d5 d7d6 e2e4 g7g6 g1f3 f8g7 f1e2 e8g8 e1g1 f6e8"},
    {"Benoni_Defence", Black, "d2d4 g8f6 c2c4 c7c5 d4d5 e7e6 b1c3 e6d5 c4d5 d7d6 e2e4 g7g6 g1f3 f8g7 f1e2 c8d7 e1g1 e8g8"},
    {"Grunfeld_Defence", Black, "d2d4 g8f6 c2c4 g7g6 b1c3 d7d5 c4d5 f6d5 e2e4 d5c3 b2c3 f8g7 g1f3 e8g8 f1c4 c7c5 e1g1 c5d4 c3d4"},
    {"Grunfeld_Defence", Black, "d2d4 g8f6 c2c4 g7g6 b1c3 d7d5 c4d5 f6d5 e2e4 d5c3 b2c3 f8g7 c1e3 c7c5 g1f3 d8a5 d1d2 c5d4"},
    {"Queens_Indian_Defence", Black, "d2d4 g8f6 c2c4 e7e6 g1f3 b7b6 g2g3 c8b7 f1g2 f8e7 e1g1 e8g8 b1c3 d7d5 c4d5 e6d5 c1f4 b8d7"},
    {"Queens_Indian_Defence", Black, "d2d4 g8f6 c2c4 e7e6 g1f3 b7b6 b1c3 f8b4 d1c2 c8b7 e2e4 d7d5 e4e5 f6e4 f1d3 h7h6"},
};

std::string lowerCopy(const std::string& text) {
    std::string result = text;
    for (char& character : result) {
        character = static_cast<char>(std::tolower(static_cast<unsigned char>(character)));
    }
    return result;
}

bool sameFamily(const char* family, const std::string& selected) {
    if (selected.empty() || lowerCopy(selected) == "auto") {
        return true;
    }
    return lowerCopy(family) == lowerCopy(selected);
}

Table buildTable() {
    Table table;
    for (const LineDef& line : Lines) {
        Board position;
        position.setStartPosition();
        std::istringstream stream(line.moves);
        std::string token;
        int ply = 0;
        while (stream >> token) {
            MoveList legal;
            movegen::generateLegal(position, legal);
            Move found = Move::none();
            for (int index = 0; index < legal.size; ++index) {
                const Move candidate = legal.moves[static_cast<std::size_t>(index)];
                if (moveName(candidate) == token) {
                    found = candidate;
                    break;
                }
            }
            if (found.isNone()) {
                break;
            }
            std::vector<Entry>& entries = table.positions[position.key()];
            bool merged = false;
            for (Entry& entry : entries) {
                if (entry.move == found && std::string(entry.family) == line.family) {
                    ++entry.weight;
                    merged = true;
                    break;
                }
            }
            if (!merged) {
                const char* label = line.family;
                for (const FamilyDef& family : Families) {
                    if (std::string(family.id) == line.family) {
                        label = family.label;
                        break;
                    }
                }
                entries.push_back({found, line.family, label, ply, 1});
            }
            position.makeMove(found);
            ++ply;
        }
    }
    return table;
}

const Table& table() {
    static const Table built = buildTable();
    return built;
}

std::vector<FamilyOption> optionsFor(Color side) {
    std::vector<FamilyOption> result;
    for (const FamilyDef& family : Families) {
        if (family.side == side) {
            result.push_back({family.id, family.label});
        }
    }
    return result;
}

struct Candidate {
    Move move;
    const char* label;
    int weight;
    int depth;
};

std::vector<Candidate> collect(const std::vector<Entry>& entries, const std::string& selected,
                               int bookDepth) {
    std::vector<Candidate> candidates;
    auto add = [&candidates, bookDepth](const Entry& entry) {
        if (entry.depth >= bookDepth) {
            return;
        }
        for (Candidate& candidate : candidates) {
            if (candidate.move == entry.move) {
                candidate.weight += entry.weight;
                return;
            }
        }
        candidates.push_back({entry.move, entry.label, entry.weight, entry.depth});
    };
    if (selected.empty() || lowerCopy(selected) == "auto") {
        for (const Entry& entry : entries) {
            add(entry);
        }
        return candidates;
    }
    bool matched = false;
    for (const Entry& entry : entries) {
        if (sameFamily(entry.family, selected)) {
            add(entry);
            matched = true;
        }
    }
    if (!matched) {
        for (const Entry& entry : entries) {
            add(entry);
        }
    }
    return candidates;
}

}

std::vector<FamilyOption> openingOptions() {
    return optionsFor(White);
}

std::vector<FamilyOption> defenseOptions() {
    return optionsFor(Black);
}

Move chooseMove(const Board& board, bool ownBook, int bookDepth, int bookVariety,
                const std::string& opening, const std::string& defense,
                std::string& info) {
    if (!ownBook || bookDepth <= 0) {
        return Move::none();
    }
    const Table& bookTable = table();
    const auto found = bookTable.positions.find(board.key());
    if (found == bookTable.positions.end()) {
        return Move::none();
    }
    const Color side = board.sideToMove();
    const std::string& selected = side == White ? opening : defense;
    std::vector<Candidate> candidates = collect(found->second, selected, bookDepth);
    if (candidates.empty()) {
        return Move::none();
    }
    MoveList legal;
    movegen::generateLegal(board, legal);
    std::vector<Candidate> legalCandidates;
    for (const Candidate& candidate : candidates) {
        bool isLegal = false;
        for (int index = 0; index < legal.size; ++index) {
            if (legal.moves[static_cast<std::size_t>(index)] == candidate.move) {
                isLegal = true;
                break;
            }
        }
        if (isLegal) {
            legalCandidates.push_back(candidate);
        }
    }
    if (legalCandidates.empty()) {
        return Move::none();
    }
    std::stable_sort(legalCandidates.begin(), legalCandidates.end(),
                     [](const Candidate& first, const Candidate& second) {
                         if (first.weight != second.weight) {
                             return first.weight > second.weight;
                         }
                         return first.move.raw() < second.move.raw();
                     });
    Candidate selectedCandidate = legalCandidates.front();
    if (bookVariety > 0 && legalCandidates.size() > 1) {
        thread_local std::mt19937 generator(std::random_device{}());
        std::uniform_int_distribution<int> chance(0, 99);
        if (chance(generator) < bookVariety) {
            std::vector<Candidate> alternatives(legalCandidates.begin() + 1, legalCandidates.end());
            int totalWeight = 0;
            for (const Candidate& candidate : alternatives) {
                totalWeight += candidate.weight;
            }
            std::uniform_int_distribution<int> pick(0, std::max(0, totalWeight - 1));
            int roll = pick(generator);
            for (const Candidate& candidate : alternatives) {
                roll -= candidate.weight;
                if (roll < 0) {
                    selectedCandidate = candidate;
                    break;
                }
            }
        }
    }
    info = std::string("book move ") + moveName(selectedCandidate.move) + " (" + selectedCandidate.label + ")";
    return selectedCandidate.move;
}

}
