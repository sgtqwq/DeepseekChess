#include "perft.h"

uint64_t perft(Position& pos, int depth) {
  MoveList ml;
  generateLegalMoves(pos, ml);

  if (depth == 1)
    return ml.size;

  uint64_t nodes = 0;
  for (int i = 0; i < ml.size; i++) {
    pos.makeMove(ml[i]);
    nodes += perft(pos, depth - 1);
    pos.unmakeMove(ml[i]);
  }
  return nodes;
}

uint64_t perftDivide(Position& pos, int depth) {
  MoveList ml;
  generateLegalMoves(pos, ml);

  uint64_t total = 0;
  for (int i = 0; i < ml.size; i++) {
    const Move m = ml[i];
    pos.makeMove(m);
    const uint64_t n = (depth > 1) ? perft(pos, depth - 1) : 1;
    pos.unmakeMove(m);
    total += n;
    std::cout << toUci(m) << ": " << n << '\n';
  }
  std::cout << "\nTotal: " << total << '\n';
  return total;
}
