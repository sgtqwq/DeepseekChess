// Independent reference move generator for cross-checking the fast bitboard
// movegen. Deliberately uses a completely different algorithm: loop over all
// from/to square pairs with on-the-fly ray walking (no magic tables).
#include <cstdio>
#include <cstdlib>
#include <string>
#include <vector>

#include "attacks.h"
#include "movegen.h"
#include "perft_suite.h"
#include "ref_impl.h"



int main() {
  setvbuf(stdout, nullptr, _IONBF, 0);
  attacks::init();

  // 1) Compare move lists on the suite positions and a bunch of random-ish
  //    positions reached by playing random legal moves.
  int mismatches = 0, comparisons = 0;
  for (int round = 0; round < 50; round++) {
    printf("round %d\n", round);
    Position pos;
    if (round < (int)perftSuite().size()) {
      pos.setFen(perftSuite()[round].fen);
    } else {
      pos.setFen(perftSuite()[round % perftSuite().size()].fen);
      // play a few random moves to scramble
      for (int i = 0; i < 5; i++) {
        printf("  scramble ply %d: ", i + 1);
        std::fflush(stdout);
        printf("fen=%s\n", pos.fen().c_str());
        MoveList ml;
        generateLegalMoves(pos, ml);
        if (ml.size == 0) {
          printf("no moves\n");
          break;
        }
        printf("make %s (%d legal)\n", toUci(ml[(round + i) * 7 % ml.size]).c_str(), ml.size);
        pos.makeMove(ml[(round + i) * 7 % ml.size]);
      }
    }

    MoveList fast;
    generateLegalMoves(pos, fast);
    std::vector<Move> refMoves;
    ref::genLegal(pos, refMoves);
    comparisons++;

    if (fast.size != (int)refMoves.size()) {
      printf("SIZE MISMATCH round=%d fast=%d ref=%zu fen=%s\n", round, fast.size, refMoves.size(),
             pos.fen().c_str());
      mismatches++;
    }
    for (Move m : refMoves) {
      bool found = false;
      for (int i = 0; i < fast.size; i++)
        if (fast[i] == m) {
          found = true;
          break;
        }
      if (!found) {
        printf("fast MISSING %s round=%d\n", toUci(m).c_str(), round);
        mismatches++;
      }
    }
    for (int i = 0; i < fast.size; i++) {
      bool found = false;
      for (Move m : refMoves)
        if (m == fast[i]) {
          found = true;
          break;
        }
      if (!found) {
        printf("fast EXTRA %s round=%d\n", toUci(fast[i]).c_str(), round);
        mismatches++;
      }
    }
  }
  printf("done: %d comparisons, %d mismatches\n", comparisons, mismatches);
  return mismatches ? 1 : 0;
}

