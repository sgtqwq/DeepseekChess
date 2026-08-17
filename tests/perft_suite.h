#pragma once

#include <cstdint>
#include <string>
#include <utility>
#include <vector>

inline constexpr const char* START_FEN = "rnbqkbnr/pppppppp/8/8/8/8/PPPPPPPP/RNBQKBNR w KQkq - 0 1";

struct PerftPosition {
  std::string name;
  std::string fen;
  // {depth, expected node count}
  std::vector<std::pair<int, uint64_t>> expected;
};

// Standard perft positions from the Chess Programming Wiki (perft results).
inline const std::vector<PerftPosition>& perftSuite() {
  static const std::vector<PerftPosition> suite = {
      {"startpos", START_FEN,
       {{1, 20}, {2, 400}, {3, 8902}, {4, 197281}, {5, 4865609}, {6, 119060324}}},
      {"kiwipete", "r3k2r/p1ppqpb1/bn2pnp1/3PN3/1p2P3/2N2Q1p/PPPBBPPP/R3K2R w KQkq - 0 1",
       {{1, 48}, {2, 2039}, {3, 97862}, {4, 4085603}, {5, 193690690}}},
      {"position3", "8/2p5/3p4/KP5r/1R3p1k/8/4P1P1/8 w - - 0 1",
       {{1, 14}, {2, 191}, {3, 2812}, {4, 43238}, {5, 674624}, {6, 11030083}}},
      {"position4", "r3k2r/Pppp1ppp/1b3nbN/nP6/BBP1P3/q4N2/Pp1P2PP/R2Q1RK1 w kq - 0 1",
       {{1, 6}, {2, 264}, {3, 9467}, {4, 422333}, {5, 15833292}}},
      {"position5", "rnbq1k1r/pp1Pbppp/2p5/8/2B5/8/PPP1NnPP/RNBQK2R w KQ - 1 8",
       {{1, 44}, {2, 1486}, {3, 62379}, {4, 2103487}, {5, 89941194}}},
      {"position6", "r4rk1/1pp1qppp/p1np1n2/2b1p1B1/2B1P1b1/P1NP1N2/1PP1QPPP/R4RK1 w - - 0 10",
       {{1, 46}, {2, 2079}, {3, 89890}, {4, 3894594}, {5, 164075551}}},
  };
  return suite;
}
