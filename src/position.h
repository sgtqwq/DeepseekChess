#pragma once

#include <array>
#include <string>

#include "move.h"

class Position {
public:
  void clear();
  void setFen(const std::string& fen);
  std::string fen() const;

  Piece pieceOn(Square s) const { return board_[s]; }
  Bitboard pieces(PieceType t) const { return byType_[t]; }
  Bitboard pieces(Color c) const { return byColor_[c]; }
  Bitboard pieces(PieceType t, Color c) const { return byType_[t] & byColor_[c]; }
  Bitboard occupied() const { return byColor_[WHITE] | byColor_[BLACK]; }

  Color sideToMove() const { return stm_; }
  uint64_t key() const { return key_; }
  bool castlingRight(Color c, bool kingside) const {
    return castling_ & (kingside ? (c == WHITE ? WHITE_OO : BLACK_OO)
                                 : (c == WHITE ? WHITE_OOO : BLACK_OOO));
  }
  int castlingRights() const { return castling_; }
  Square epSquare() const { return ep_; }
  int halfmoveClock() const { return halfmoveClock_; }
  int fullmoveNumber() const { return fullmoveNumber_; }

  Square kingSquare(Color c) const {
    const Bitboard k = byType_[KING] & byColor_[c];
    return k ? Square(bb::lsbIndex(k)) : SQ_NONE;
  }

  // true if square s is attacked by a piece of color `by`.
  // ignoreKing: treat that square as empty when tracing slider lines
  // (used for castling legality checks).
  bool isSquareAttacked(Square s, Color by, Square ignoreKing = SQ_NONE) const;

  bool inCheck() const { return isSquareAttacked(kingSquare(stm_), opposite(stm_)); }

  void makeMove(Move m);
  void unmakeMove(Move m);

  // Null move: pass the turn without touching the board (search only).
  void makeNullMove();
  void unmakeNullMove();

private:
  void addPiece(Square s, Piece p);
  void removePiece(Square s, Piece p);

  std::array<Bitboard, PIECE_TYPE_NB> byType_;
  std::array<Bitboard, COLOR_NB> byColor_;
  std::array<Piece, 64> board_;

  Color stm_;
  int castling_;
  Square ep_;
  int halfmoveClock_;
  int fullmoveNumber_;

  struct State {
    Square ep;
    int castling;
    int halfmoveClock;
    int fullmoveNumber;
    Piece captured;
    uint64_t keyDelta;
  };
  State history_[1024];
  int ply_ = 0;
  uint64_t key_ = 0;
};
