#include "ref_impl.h"
#include "position.h"
#include "attacks.h"
#include "bitboard.h"

namespace ref {

bool onBoard(int f, int r) { return f >= 0 && f < 8 && r >= 0 && r < 8; }

void genPseudo(const Position& pos, std::vector<Move>& out) {
  const Color us = pos.sideToMove();
  const Color them = opposite(us);
  const Bitboard own = pos.pieces(us);
  const Square ksq = pos.kingSquare(us);
  const Square ep = pos.epSquare();

  for (int s = 0; s < 64; s++) {
    const Square from = Square(s);
    const Piece p = pos.pieceOn(from);
    if (p == NO_PIECE || colorOf(p) != us)
      continue;
    const int f0 = bb::fileOf(from), r0 = bb::rankOf(from);
    switch (typeOf(p)) {
      case PAWN: {
        const int dir = us == WHITE ? 1 : -1;
        const int pr = r0 + dir;
        if (onBoard(f0, pr) && pos.pieceOn(bb::makeSquare(f0, pr)) == NO_PIECE) {
          const Square to = bb::makeSquare(f0, pr);
          if ((us == WHITE && r0 == 6) || (us == BLACK && r0 == 1)) {
            for (PieceType pt : {QUEEN, ROOK, BISHOP, KNIGHT})
              out.push_back(Move(from, to, Move::PROMOTION, pt));
          } else {
            out.push_back(Move(from, to));
            if ((us == WHITE && r0 == 1 && pos.pieceOn(bb::makeSquare(f0, 3)) == NO_PIECE) ||
                (us == BLACK && r0 == 6 && pos.pieceOn(bb::makeSquare(f0, 4)) == NO_PIECE))
              out.push_back(Move(from, bb::makeSquare(f0, pr + dir), Move::DOUBLE_PUSH));
          }
        }
        for (int df : {-1, 1}) {
          const int f1 = f0 + df, r1 = pr;
          if (!onBoard(f1, r1))
            continue;
          const Square to = bb::makeSquare(f1, r1);
          const Piece tgt = pos.pieceOn(to);
          if (tgt != NO_PIECE && colorOf(tgt) != us) {
            if ((us == WHITE && r0 == 6) || (us == BLACK && r0 == 1)) {
              for (PieceType pt : {QUEEN, ROOK, BISHOP, KNIGHT})
                out.push_back(Move(from, to, Move::PROMOTION, pt));
            } else {
              out.push_back(Move(from, to));
            }
          }
        }
        if (ep != SQ_NONE) {
          const int er = bb::rankOf(ep);
          const bool epRankOk = (us == WHITE && r0 == 4 && er == 5) ||
                                (us == BLACK && r0 == 3 && er == 2);
          if (epRankOk && (bb::fileOf(ep) == f0 - 1 || bb::fileOf(ep) == f0 + 1)) {
            // Guard against phantom ep squares: the double-pushed pawn must
            // actually stand behind the ep square.
            const Square capSq = Square(ep + (us == WHITE ? -8 : 8));
            if (pos.pieceOn(capSq) == makePiece(them, PAWN))
              out.push_back(Move(from, ep, Move::EN_PASSANT));
          }
        }
        break;
      }
      case KNIGHT: {
        for (int df : {-2, -1, 1, 2})
          for (int dr : {-2, -1, 1, 2}) {
            if (df * df == dr * dr)
              continue;
            const int f1 = f0 + df, r1 = r0 + dr;
            if (!onBoard(f1, r1))
              continue;
            const Square to = bb::makeSquare(f1, r1);
            if (!(own & bb::bit(to)))
              out.push_back(Move(from, to));
          }
        break;
      }
      case KING: {
        for (int df : {-1, 0, 1})
          for (int dr : {-1, 0, 1}) {
            if (df == 0 && dr == 0)
              continue;
            const int f1 = f0 + df, r1 = r0 + dr;
            if (!onBoard(f1, r1))
              continue;
            const Square to = bb::makeSquare(f1, r1);
            if (!(own & bb::bit(to)))
              out.push_back(Move(from, to));
          }
        break;
      }
      case BISHOP: {
        for (int df : {-1, 1})
          for (int dr : {-1, 1})
            for (int f1 = f0 + df, r1 = r0 + dr; onBoard(f1, r1); f1 += df, r1 += dr) {
              const Square to = bb::makeSquare(f1, r1);
              const Piece tgt = pos.pieceOn(to);
              if (!(own & bb::bit(to)))
                out.push_back(Move(from, to));
              if (tgt != NO_PIECE)
                break;
            }
        break;
      }
      case ROOK: {
        for (int df : {-1, 0, 1})
          for (int dr : {-1, 0, 1}) {
            if ((df == 0) == (dr == 0))
              continue;
            for (int f1 = f0 + df, r1 = r0 + dr; onBoard(f1, r1); f1 += df, r1 += dr) {
              const Square to = bb::makeSquare(f1, r1);
              const Piece tgt = pos.pieceOn(to);
              if (!(own & bb::bit(to)))
                out.push_back(Move(from, to));
              if (tgt != NO_PIECE)
                break;
            }
          }
        break;
      }
      case QUEEN: {
        for (int df : {-1, 0, 1})
          for (int dr : {-1, 0, 1}) {
            if (df == 0 && dr == 0)
              continue;
            for (int f1 = f0 + df, r1 = r0 + dr; onBoard(f1, r1); f1 += df, r1 += dr) {
              const Square to = bb::makeSquare(f1, r1);
              const Piece tgt = pos.pieceOn(to);
              if (!(own & bb::bit(to)))
                out.push_back(Move(from, to));
              if (tgt != NO_PIECE)
                break;
            }
          }
        break;
      }
      default:
        break;
    }
  }

  // Castling. Requires: squares empty, king not in check, and neither the
  // transit square nor the destination attacked.
  if (us == WHITE) {
    if (pos.castlingRight(WHITE, true) && pos.pieceOn(e1) == W_KING && pos.pieceOn(h1) == W_ROOK &&
        pos.pieceOn(f1) == NO_PIECE && pos.pieceOn(g1) == NO_PIECE && !pos.inCheck() &&
        !pos.isSquareAttacked(f1, BLACK, e1) && !pos.isSquareAttacked(g1, BLACK, e1))
      out.push_back(Move(e1, g1, Move::CASTLE));
    if (pos.castlingRight(WHITE, false) && pos.pieceOn(e1) == W_KING && pos.pieceOn(a1) == W_ROOK &&
        pos.pieceOn(b1) == NO_PIECE && pos.pieceOn(c1) == NO_PIECE && pos.pieceOn(d1) == NO_PIECE &&
        !pos.inCheck() && !pos.isSquareAttacked(d1, BLACK, e1) &&
        !pos.isSquareAttacked(c1, BLACK, e1))
      out.push_back(Move(e1, c1, Move::CASTLE));
  } else {
    if (pos.castlingRight(BLACK, true) && pos.pieceOn(e8) == B_KING && pos.pieceOn(h8) == B_ROOK &&
        pos.pieceOn(f8) == NO_PIECE && pos.pieceOn(g8) == NO_PIECE && !pos.inCheck() &&
        !pos.isSquareAttacked(f8, WHITE, e8) && !pos.isSquareAttacked(g8, WHITE, e8))
      out.push_back(Move(e8, g8, Move::CASTLE));
    if (pos.castlingRight(BLACK, false) && pos.pieceOn(e8) == B_KING && pos.pieceOn(a8) == B_ROOK &&
        pos.pieceOn(b8) == NO_PIECE && pos.pieceOn(c8) == NO_PIECE && pos.pieceOn(d8) == NO_PIECE &&
        !pos.inCheck() && !pos.isSquareAttacked(d8, WHITE, e8) &&
        !pos.isSquareAttacked(c8, WHITE, e8))
      out.push_back(Move(e8, c8, Move::CASTLE));
  }
}

void genLegal(const Position& pos, std::vector<Move>& out) {
  out.clear();
  std::vector<Move> pseudo;
  genPseudo(pos, pseudo);
  Position& p = const_cast<Position&>(pos);
  const Color us = pos.sideToMove();
  for (Move m : pseudo) {
    p.makeMove(m);
    // Legality: the mover's own king must not be attacked. (inCheck() alone
    // checks the *opponent's* king after makeMove, so it cannot be used here.)
    const Square ksq = p.kingSquare(us);
    const bool legal = ksq != SQ_NONE && !p.isSquareAttacked(ksq, opposite(us));
    p.unmakeMove(m);
    if (legal)
      out.push_back(m);
  }
}


}  // namespace ref
