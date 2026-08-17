#include "movegen.h"

#include <cassert>

#include "attacks.h"

namespace {

using attacks::bishopAttacks;
using attacks::KingAttacks;
using attacks::KnightAttacks;
using attacks::rookAttacks;

void addPromotions(MoveList& ml, Square from, Square to) {
  ml.add(Move(from, to, Move::PROMOTION, QUEEN));
  ml.add(Move(from, to, Move::PROMOTION, ROOK));
  ml.add(Move(from, to, Move::PROMOTION, BISHOP));
  ml.add(Move(from, to, Move::PROMOTION, KNIGHT));
}

void generatePseudoMoves(const Position& pos, MoveList& ml) {
  const Color us = pos.sideToMove();
  const Color them = opposite(us);
  const Bitboard own = pos.pieces(us);
  const Bitboard enemy = pos.pieces(them);
  const Bitboard occ = own | enemy;
  const Bitboard empty = ~occ;
  const Square ksq = pos.kingSquare(us);

  // --- Pawns ---
  Bitboard b = pos.pieces(PAWN, us);
  while (b) {
    const Square from = bb::popLsb(b);
    const int f = bb::fileOf(from);

    if (us == WHITE) {
      const Square push = Square(from + 8);
      if (empty & bb::bit(push)) {
        if (bb::rankOf(from) == 6)
          addPromotions(ml, from, push);
        else {
          ml.add(Move(from, push));
          const Square push2 = Square(from + 16);
          if (bb::rankOf(from) == 1 && (empty & bb::bit(push2)))
            ml.add(Move(from, push2, Move::DOUBLE_PUSH));
        }
      }
      if (f > 0) {
        const Square cap = Square(from + 7);
        if (enemy & bb::bit(cap))
          bb::rankOf(from) == 6 ? addPromotions(ml, from, cap) : (void)ml.add(Move(from, cap));
      }
      if (f < 7) {
        const Square cap = Square(from + 9);
        if (enemy & bb::bit(cap))
          bb::rankOf(from) == 6 ? addPromotions(ml, from, cap) : (void)ml.add(Move(from, cap));
      }
    } else {
      const Square push = Square(from - 8);
      if (empty & bb::bit(push)) {
        if (bb::rankOf(from) == 1)
          addPromotions(ml, from, push);
        else {
          ml.add(Move(from, push));
          const Square push2 = Square(from - 16);
          if (bb::rankOf(from) == 6 && (empty & bb::bit(push2)))
            ml.add(Move(from, push2, Move::DOUBLE_PUSH));
        }
      }
      if (f > 0) {
        const Square cap = Square(from - 9);
        if (enemy & bb::bit(cap))
          bb::rankOf(from) == 1 ? addPromotions(ml, from, cap) : (void)ml.add(Move(from, cap));
      }
      if (f < 7) {
        const Square cap = Square(from - 7);
        if (enemy & bb::bit(cap))
          bb::rankOf(from) == 1 ? addPromotions(ml, from, cap) : (void)ml.add(Move(from, cap));
      }
    }

    // En passant: the captured pawn must actually stand behind the ep square
    // (guards against "phantom" ep squares in crafted FENs).
    const Square ep = pos.epSquare();
    if (ep != SQ_NONE) {
      const Square capSq = Square(ep + (us == WHITE ? -8 : 8));
      if (pos.pieces(PAWN, them) & bb::bit(capSq)) {
        if (us == WHITE) {
          if (f > 0 && from + 7 == ep) ml.add(Move(from, ep, Move::EN_PASSANT));
          if (f < 7 && from + 9 == ep) ml.add(Move(from, ep, Move::EN_PASSANT));
        } else {
          if (f > 0 && from - 9 == ep) ml.add(Move(from, ep, Move::EN_PASSANT));
          if (f < 7 && from - 7 == ep) ml.add(Move(from, ep, Move::EN_PASSANT));
        }
      }
    }
  }

  // --- Knights ---
  b = pos.pieces(KNIGHT, us);
  while (b) {
    const Square from = bb::popLsb(b);
    Bitboard atks = KnightAttacks[from] & ~own;
    while (atks)
      ml.add(Move(from, bb::popLsb(atks)));
  }

  // --- Bishops ---
  b = pos.pieces(BISHOP, us);
  while (b) {
    const Square from = bb::popLsb(b);
    Bitboard atks = bishopAttacks(from, occ) & ~own;
    while (atks)
      ml.add(Move(from, bb::popLsb(atks)));
  }

  // --- Rooks ---
  b = pos.pieces(ROOK, us);
  while (b) {
    const Square from = bb::popLsb(b);
    Bitboard atks = rookAttacks(from, occ) & ~own;
    while (atks)
      ml.add(Move(from, bb::popLsb(atks)));
  }

  // --- Queens ---
  b = pos.pieces(QUEEN, us);
  while (b) {
    const Square from = bb::popLsb(b);
    Bitboard atks = (bishopAttacks(from, occ) | rookAttacks(from, occ)) & ~own;
    while (atks)
      ml.add(Move(from, bb::popLsb(atks)));
  }

  // --- King ---
  {
    Bitboard atks = KingAttacks[ksq] & ~own;
    while (atks)
      ml.add(Move(ksq, bb::popLsb(atks)));
  }

  // --- Castling ---
  // The king must not be in check, the squares between king and rook must be
  // empty, and the squares the king passes through/lands on must not be
  // attacked (evaluated with the king square treated as empty).
  const bool inCheck = pos.inCheck();
  if (us == WHITE) {
    if (pos.castlingRight(WHITE, true) && !inCheck && pos.pieceOn(e1) == W_KING &&
        pos.pieceOn(h1) == W_ROOK &&
        !(occ & (bb::bit(f1) | bb::bit(g1))) &&
        !pos.isSquareAttacked(f1, them, e1) && !pos.isSquareAttacked(g1, them, e1))
      ml.add(Move(e1, g1, Move::CASTLE));
    if (pos.castlingRight(WHITE, false) && !inCheck && pos.pieceOn(e1) == W_KING &&
        pos.pieceOn(a1) == W_ROOK &&
        !(occ & (bb::bit(b1) | bb::bit(c1) | bb::bit(d1))) &&
        !pos.isSquareAttacked(d1, them, e1) && !pos.isSquareAttacked(c1, them, e1))
      ml.add(Move(e1, c1, Move::CASTLE));
  } else {
    if (pos.castlingRight(BLACK, true) && !inCheck && pos.pieceOn(e8) == B_KING &&
        pos.pieceOn(h8) == B_ROOK &&
        !(occ & (bb::bit(f8) | bb::bit(g8))) &&
        !pos.isSquareAttacked(f8, them, e8) && !pos.isSquareAttacked(g8, them, e8))
      ml.add(Move(e8, g8, Move::CASTLE));
    if (pos.castlingRight(BLACK, false) && !inCheck && pos.pieceOn(e8) == B_KING &&
        pos.pieceOn(a8) == B_ROOK &&
        !(occ & (bb::bit(b8) | bb::bit(c8) | bb::bit(d8))) &&
        !pos.isSquareAttacked(d8, them, e8) && !pos.isSquareAttacked(c8, them, e8))
      ml.add(Move(e8, c8, Move::CASTLE));
  }
}

}  // namespace

void generateLegalMoves(Position& pos, MoveList& ml) {
  const Color us = pos.sideToMove();
  const Color them = opposite(us);

  MoveList pseudo;
  generatePseudoMoves(pos, pseudo);

  ml.size = 0;
  for (int i = 0; i < pseudo.size; i++) {
    const Move m = pseudo[i];
    pos.makeMove(m);
    // After making the move the side to move is `them`; legality is about
    // the king of the side that JUST MOVED not being in check.
    const Square ksq = pos.kingSquare(us);
    const bool legal = ksq != SQ_NONE && !pos.isSquareAttacked(ksq, them);
    pos.unmakeMove(m);
    if (legal)
      ml.add(m);
  }
}
