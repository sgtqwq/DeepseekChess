#pragma once

#include <cstdint>

using Bitboard = uint64_t;

enum Color : int { WHITE = 0, BLACK = 1, COLOR_NB = 2 };

enum PieceType : int {
  NO_PIECE_TYPE = 0,
  PAWN = 1,
  KNIGHT = 2,
  BISHOP = 3,
  ROOK = 4,
  QUEEN = 5,
  KING = 6,
  PIECE_TYPE_NB = 7
};

enum Square : int {
  a1, b1, c1, d1, e1, f1, g1, h1,
  a2, b2, c2, d2, e2, f2, g2, h2,
  a3, b3, c3, d3, e3, f3, g3, h3,
  a4, b4, c4, d4, e4, f4, g4, h4,
  a5, b5, c5, d5, e5, f5, g5, h5,
  a6, b6, c6, d6, e6, f6, g6, h6,
  a7, b7, c7, d7, e7, f7, g7, h7,
  a8, b8, c8, d8, e8, f8, g8, h8,
  SQ_NONE = 64
};

enum Piece : int {
  NO_PIECE = 0,
  W_PAWN = 1,
  W_KNIGHT = 2,
  W_BISHOP = 3,
  W_ROOK = 4,
  W_QUEEN = 5,
  W_KING = 6,
  B_PAWN = 9,
  B_KNIGHT = 10,
  B_BISHOP = 11,
  B_ROOK = 12,
  B_QUEEN = 13,
  B_KING = 14,
  PIECE_NB = 15
};

enum CastlingRight : int {
  WHITE_OO = 1,
  WHITE_OOO = 2,
  BLACK_OO = 4,
  BLACK_OOO = 8,
  ALL_CASTLING = 15
};

inline constexpr Color opposite(Color c) { return Color(c ^ 1); }

inline constexpr PieceType typeOf(Piece p) { return PieceType(p & 7); }
inline constexpr Color colorOf(Piece p) { return Color(p >> 3); }
inline constexpr Piece makePiece(Color c, PieceType t) { return Piece((c << 3) | t); }
