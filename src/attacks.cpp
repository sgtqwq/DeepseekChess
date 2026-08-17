#include "attacks.h"

#include <cstdlib>
#include <vector>

namespace attacks {

Bitboard PawnAttacks[COLOR_NB][64];
Bitboard KnightAttacks[64];
Bitboard KingAttacks[64];

namespace {

// --- Deterministic PRNG (splitmix64) for magic number search ---

uint64_t rngState = 0x9E3779B97F4A7C15ULL;

uint64_t splitmix64() {
  uint64_t z = (rngState += 0x9E3779B97F4A7C15ULL);
  z = (z ^ (z >> 30)) * 0xBF58476D1CE4E5B9ULL;
  z = (z ^ (z >> 27)) * 0x94D049BB133111EBULL;
  return z ^ (z >> 31);
}

// Sparse random numbers (few bits set) are much better magic candidates.
uint64_t randSparse() { return splitmix64() & splitmix64() & splitmix64(); }

// --- Magic bitboard machinery ---

struct MagicEntry {
  Bitboard mask;
  uint64_t magic;
  unsigned shift;
  Bitboard* attacks;
};

MagicEntry RookMagics[64];
MagicEntry BishopMagics[64];

Bitboard RookAttackTable[262144];
Bitboard BishopAttackTable[32768];

constexpr int ROOK_DF[4] = {0, 0, 1, -1};
constexpr int ROOK_DR[4] = {1, -1, 0, 0};
constexpr int BISHOP_DF[4] = {1, 1, -1, -1};
constexpr int BISHOP_DR[4] = {1, -1, 1, -1};

// Reference implementation: walk the rays, stopping at the first blocker.
Bitboard slidingAttack(Square sq, Bitboard occ, const int df[], const int dr[]) {
  Bitboard attacks = 0;
  for (int i = 0; i < 4; i++) {
    for (int f = bb::fileOf(sq) + df[i], r = bb::rankOf(sq) + dr[i];
         0 <= f && f < 8 && 0 <= r && r < 8; f += df[i], r += dr[i]) {
      Square s = bb::makeSquare(f, r);
      attacks |= bb::bit(s);
      if (occ & bb::bit(s))
        break;
    }
  }
  return attacks;
}

// Relevant occupancy mask: squares attacked along the rays, excluding the
// edge squares of the board.
Bitboard relevantMask(Square sq, const int df[], const int dr[]) {
  Bitboard mask = 0;
  for (int i = 0; i < 4; i++) {
    for (int f = bb::fileOf(sq) + df[i], r = bb::rankOf(sq) + dr[i];
         0 <= f && f < 8 && 0 <= r && r < 8; f += df[i], r += dr[i]) {
      int nf = f + df[i], nr = r + dr[i];
      if (0 <= nf && nf < 8 && 0 <= nr && nr < 8)
        mask |= bb::bit(bb::makeSquare(f, r));
    }
  }
  return mask;
}

Bitboard occupancyFromIndex(Bitboard mask, int index) {
  Bitboard occ = 0;
  int i = 0;
  for (Bitboard b = mask; b; b &= b - 1, i++)
    if (index & (1 << i))
      occ |= b & -b;
  return occ;
}

// Search for a magic number that gives a bijective mapping from the
// relevant-occupancy set to a table of size 1<<bits.
bool findMagic(Bitboard mask, uint64_t& magicOut) {
  const int bits = bb::popcount(mask);
  std::vector<Bitboard> occs;
  occs.reserve(1u << bits);
  for (int idx = 0; idx < (1 << bits); idx++)
    occs.push_back(occupancyFromIndex(mask, idx));

  std::vector<int> used(1u << bits, -1);
  for (int trial = 0; trial < 1000000; trial++) {
    const uint64_t m = randSparse();
    std::fill(used.begin(), used.end(), -1);
    bool ok = true;
    for (int idx = 0; idx < (1 << bits); idx++) {
      const int key = int((occs[idx] * m) >> (64 - bits));
      if (used[key] != -1 && used[key] != idx) {
        ok = false;
        break;
      }
      used[key] = idx;
    }
    if (ok) {
      magicOut = m;
      return true;
    }
  }
  return false;
}

void initMagic(MagicEntry table[64], Bitboard* attackTable, Bitboard attackTableSize,
               const int df[], const int dr[]) {
  Bitboard* ptr = attackTable;
  for (int s = 0; s < 64; s++) {
    const Bitboard mask = relevantMask(Square(s), df, dr);
    const int bits = bb::popcount(mask);
    uint64_t m = 0;
    if (!findMagic(mask, m))
      std::abort();  // practically unreachable with sparse random magics
    table[s] = MagicEntry{mask, m, (unsigned)(64 - bits), ptr};
    for (int idx = 0; idx < (1 << bits); idx++) {
      const Bitboard occ = occupancyFromIndex(mask, idx);
      // The magic maps each occupancy to a (bijectively permuted) key;
      // the attack must be stored at the key position.
      const int key = int((occ * m) >> (64 - bits));
      ptr[key] = slidingAttack(Square(s), occ, df, dr);
    }
    ptr += 1 << bits;
  }
  (void)attackTableSize;
}

}  // namespace

void init() {
  // Pawn attacks.
  for (int s = 0; s < 64; s++) {
    const int f = bb::fileOf(Square(s)), r = bb::rankOf(Square(s));
    if (f > 0 && r < 7) PawnAttacks[WHITE][s] |= bb::bit(Square(s + 7));
    if (f < 7 && r < 7) PawnAttacks[WHITE][s] |= bb::bit(Square(s + 9));
    if (f > 0 && r > 0) PawnAttacks[BLACK][s] |= bb::bit(Square(s - 9));
    if (f < 7 && r > 0) PawnAttacks[BLACK][s] |= bb::bit(Square(s - 7));
  }

  // Knight attacks.
  constexpr int KNIGHT_DF[8] = {1, 2, 2, 1, -1, -2, -2, -1};
  constexpr int KNIGHT_DR[8] = {2, 1, -1, -2, -2, -1, 1, 2};
  for (int s = 0; s < 64; s++) {
    for (int i = 0; i < 8; i++) {
      const int f = bb::fileOf(Square(s)) + KNIGHT_DF[i];
      const int r = bb::rankOf(Square(s)) + KNIGHT_DR[i];
      if (0 <= f && f < 8 && 0 <= r && r < 8)
        KnightAttacks[s] |= bb::bit(bb::makeSquare(f, r));
    }
  }

  // King attacks.
  constexpr int KING_DF[8] = {1, 1, 1, 0, -1, -1, -1, 0};
  constexpr int KING_DR[8] = {1, 0, -1, -1, -1, 0, 1, 1};
  for (int s = 0; s < 64; s++) {
    for (int i = 0; i < 8; i++) {
      const int f = bb::fileOf(Square(s)) + KING_DF[i];
      const int r = bb::rankOf(Square(s)) + KING_DR[i];
      if (0 <= f && f < 8 && 0 <= r && r < 8)
        KingAttacks[s] |= bb::bit(bb::makeSquare(f, r));
    }
  }

  // Magic bitboards.
  initMagic(RookMagics, RookAttackTable, 262144, ROOK_DF, ROOK_DR);
  initMagic(BishopMagics, BishopAttackTable, 32768, BISHOP_DF, BISHOP_DR);
}

Bitboard rookAttacks(Square s, Bitboard occ) {
  const MagicEntry& e = RookMagics[s];
  return e.attacks[((occ & e.mask) * e.magic) >> e.shift];
}

Bitboard bishopAttacks(Square s, Bitboard occ) {
  const MagicEntry& e = BishopMagics[s];
  return e.attacks[((occ & e.mask) * e.magic) >> e.shift];
}

}  // namespace attacks
