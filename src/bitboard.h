#pragma once

#include <bit>
#include <cassert>
#include <string>

#include "types.h"

namespace bb {

constexpr Bitboard FILE_A_BB = 0x0101010101010101ULL;
constexpr Bitboard FILE_H_BB = 0x8080808080808080ULL;
constexpr Bitboard RANK_1_BB = 0x00000000000000FFULL;
constexpr Bitboard RANK_8_BB = 0xFF00000000000000ULL;

constexpr Bitboard bit(Square s) { return 1ULL << s; }

constexpr Bitboard rankBB(int rank) { return RANK_1_BB << (8 * rank); }
constexpr Bitboard fileBB(int file) { return FILE_A_BB << file; }

constexpr int fileOf(Square s) { return s & 7; }
constexpr int rankOf(Square s) { return s >> 3; }
constexpr Square makeSquare(int file, int rank) { return Square(rank * 8 + file); }

inline int popcount(Bitboard b) { return std::popcount(b); }
inline int lsbIndex(Bitboard b) { return std::countr_zero(b); }
inline int msbIndex(Bitboard b) { return 63 - std::countl_zero(b); }

inline Square popLsb(Bitboard& b) {
  assert(b != 0);
  Square s = Square(std::countr_zero(b));
  b &= b - 1;
  return s;
}

inline bool moreThanOne(Bitboard b) { return (b & (b - 1)) != 0; }

constexpr Bitboard shiftNorth(Bitboard b) { return b << 8; }
constexpr Bitboard shiftSouth(Bitboard b) { return b >> 8; }
constexpr Bitboard shiftEast(Bitboard b) { return (b & ~FILE_H_BB) << 1; }
constexpr Bitboard shiftWest(Bitboard b) { return (b & ~FILE_A_BB) >> 1; }
constexpr Bitboard shiftNE(Bitboard b) { return (b & ~FILE_H_BB) << 9; }
constexpr Bitboard shiftNW(Bitboard b) { return (b & ~FILE_A_BB) << 7; }
constexpr Bitboard shiftSE(Bitboard b) { return (b & ~FILE_H_BB) >> 7; }
constexpr Bitboard shiftSW(Bitboard b) { return (b & ~FILE_A_BB) >> 9; }

inline std::string squareName(Square s) {
  assert(s != SQ_NONE);
  static const char* files = "abcdefgh";
  return std::string(1, files[fileOf(s)]) + char('1' + rankOf(s));
}

}  // namespace bb
