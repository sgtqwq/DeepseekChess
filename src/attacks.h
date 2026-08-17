#pragma once

#include "bitboard.h"

namespace attacks {

// Call once at startup. Generates all attack tables and magic bitboards.
void init();

// Precomputed non-sliding attack tables.
extern Bitboard PawnAttacks[COLOR_NB][64];
extern Bitboard KnightAttacks[64];
extern Bitboard KingAttacks[64];

// Magic bitboard attacks for sliding pieces.
Bitboard rookAttacks(Square s, Bitboard occ);
Bitboard bishopAttacks(Square s, Bitboard occ);

}  // namespace attacks
