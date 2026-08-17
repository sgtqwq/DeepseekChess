#pragma once

#include "move.h"
#include "position.h"

struct MoveList {
  Move moves[256];
  int size = 0;

  Move& operator[](int i) { return moves[i]; }
  const Move& operator[](int i) const { return moves[i]; }
  void add(Move m) { moves[size++] = m; }
};

// Generates all fully legal moves for the side to move.
// Leaves the position unchanged.
void generateLegalMoves(Position& pos, MoveList& ml);
