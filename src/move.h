#pragma once

#include <cstdint>
#include <string>

#include "bitboard.h"

struct Move {
  enum Flag : uint8_t {
    NORMAL = 0,
    DOUBLE_PUSH = 1,
    CASTLE = 2,
    EN_PASSANT = 3,
    PROMOTION = 4
  };

  uint32_t data = 0;

  constexpr Move() = default;
  constexpr Move(Square f, Square t, Flag fl = NORMAL, PieceType promo = NO_PIECE_TYPE)
      : data(uint32_t(f) | (uint32_t(t) << 6) | (uint32_t(fl) << 12) | (uint32_t(promo) << 15)) {}

  constexpr Square from() const { return Square(data & 63); }
  constexpr Square to() const { return Square((data >> 6) & 63); }
  constexpr Flag flag() const { return Flag((data >> 12) & 7); }
  constexpr PieceType promotionType() const { return PieceType((data >> 15) & 7); }

  constexpr bool operator==(const Move& other) const { return data == other.data; }
};

inline std::string toUci(const Move& m) {
  std::string s = bb::squareName(m.from()) + bb::squareName(m.to());
  if (m.flag() == Move::PROMOTION)
    s += std::string("nbrq")[m.promotionType() - KNIGHT];
  return s;
}
