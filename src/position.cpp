#include "position.h"

#include <cctype>
#include <sstream>

#include "attacks.h"

namespace {

// Zobrist hashing. Keys are generated deterministically so that behaviour is
// reproducible across runs.
uint64_t g_rngState = 0x9E3779B97F4A7C15ULL;
uint64_t nextZobrist() {
  uint64_t z = (g_rngState += 0x9E3779B97F4A7C15ULL);
  z = (z ^ (z >> 30)) * 0xBF58476D1CE4E5B9ULL;
  z = (z ^ (z >> 27)) * 0x94D049BB133111EBULL;
  return z ^ (z >> 31);
}

uint64_t ZobristPiece[PIECE_NB][64];
uint64_t ZobristSide;
uint64_t ZobristCastle[16];
uint64_t ZobristEp[8];
const bool zobristReady = [] {
  for (int p = 1; p < PIECE_NB; ++p)
    for (int s = 0; s < 64; ++s)
      ZobristPiece[p][s] = nextZobrist();
  ZobristSide = nextZobrist();
  for (int c = 0; c < 16; ++c)
    ZobristCastle[c] = nextZobrist();
  for (int f = 0; f < 8; ++f)
    ZobristEp[f] = nextZobrist();
  return true;
}();

// Castling rights that survive a move involving the given square:
// king start squares clear both rights for that color, rook squares clear
// one, everything else changes nothing.
const int CASTLE_MASK[64] = {
    13, 15, 15, 15, 12, 15, 15, 14, 15, 15, 15, 15, 15, 15, 15, 15,
    15, 15, 15, 15, 15, 15, 15, 15, 15, 15, 15, 15, 15, 15, 15, 15,
    15, 15, 15, 15, 15, 15, 15, 15, 15, 15, 15, 15, 15, 15, 15, 15,
    15, 15, 15, 15, 15, 15, 15, 15, 7,  15, 15, 15, 3,  15, 15, 11};

constexpr char PIECE_CHAR[PIECE_NB] = {
    '.', 'P', 'N', 'B', 'R', 'Q', 'K', '?', '?', 'p', 'n', 'b', 'r', 'q', 'k'};

Square parseSquare(const std::string& s) {
  if (s.size() < 2)
    return SQ_NONE;
  const int f = s[0] - 'a';
  const int r = s[1] - '1';
  if (f < 0 || f > 7 || r < 0 || r > 7)
    return SQ_NONE;
  return bb::makeSquare(f, r);
}

}  // namespace

void Position::clear() {
  byType_.fill(0);
  byColor_.fill(0);
  board_.fill(NO_PIECE);
  stm_ = WHITE;
  castling_ = 0;
  ep_ = SQ_NONE;
  halfmoveClock_ = 0;
  fullmoveNumber_ = 1;
  ply_ = 0;
}

void Position::addPiece(Square s, Piece p) {
  board_[s] = p;
  const Bitboard b = bb::bit(s);
  byType_[typeOf(p)] |= b;
  byColor_[colorOf(p)] |= b;
}

void Position::removePiece(Square s, Piece p) {
  board_[s] = NO_PIECE;
  const Bitboard b = bb::bit(s);
  byType_[typeOf(p)] ^= b;
  byColor_[colorOf(p)] ^= b;
}

void Position::setFen(const std::string& fen) {
  clear();

  std::istringstream iss(fen);
  std::string boardPart, stmPart, castlingPart, epPart;
  if (!(iss >> boardPart >> stmPart >> castlingPart >> epPart))
    return;

  int rank = 7, file = 0;
  for (char ch : boardPart) {
    if (ch == '/') {
      rank--;
      file = 0;
    } else if (std::isdigit(static_cast<unsigned char>(ch))) {
      file += ch - '0';
    } else {
      const Color c = std::isupper(static_cast<unsigned char>(ch)) ? WHITE : BLACK;
      PieceType t = NO_PIECE_TYPE;
      switch (std::tolower(static_cast<unsigned char>(ch))) {
        case 'p': t = PAWN; break;
        case 'n': t = KNIGHT; break;
        case 'b': t = BISHOP; break;
        case 'r': t = ROOK; break;
        case 'q': t = QUEEN; break;
        case 'k': t = KING; break;
        default: break;
      }
      if (t != NO_PIECE_TYPE && 0 <= rank && rank < 8 && 0 <= file && file < 8)
        addPiece(bb::makeSquare(file, rank), makePiece(c, t));
      file++;
    }
  }

  stm_ = (stmPart == "b") ? BLACK : WHITE;

  castling_ = 0;
  for (char ch : castlingPart) {
    switch (ch) {
      case 'K': castling_ |= WHITE_OO; break;
      case 'Q': castling_ |= WHITE_OOO; break;
      case 'k': castling_ |= BLACK_OO; break;
      case 'q': castling_ |= BLACK_OOO; break;
      default: break;
    }
  }

  ep_ = SQ_NONE;
  if (epPart != "-") {
    const Square s = parseSquare(epPart);
    // An en-passant square is only plausible on the 6th rank (white to move)
    // or 3rd rank (black to move).
    const int expected = stm_ == WHITE ? 5 : 2;
    if (s != SQ_NONE && bb::rankOf(s) == expected)
      ep_ = s;
  }

  std::string rest;
  if (iss >> rest)
    halfmoveClock_ = std::stoi(rest);
  if (iss >> rest)
    fullmoveNumber_ = std::stoi(rest);

  key_ = 0;
  for (int s = 0; s < 64; ++s)
    if (board_[s] != NO_PIECE)
      key_ ^= ZobristPiece[board_[s]][s];
  if (stm_ == BLACK)
    key_ ^= ZobristSide;
  key_ ^= ZobristCastle[castling_];
  if (ep_ != SQ_NONE)
    key_ ^= ZobristEp[bb::fileOf(ep_)];
}

std::string Position::fen() const {
  std::string s;
  for (int r = 7; r >= 0; r--) {
    int empty = 0;
    for (int f = 0; f < 8; f++) {
      const Piece p = board_[bb::makeSquare(f, r)];
      if (p == NO_PIECE) {
        empty++;
      } else {
        if (empty) {
          s += char('0' + empty);
          empty = 0;
        }
        s += PIECE_CHAR[p];
      }
    }
    if (empty)
      s += char('0' + empty);
    if (r)
      s += '/';
  }

  s += (stm_ == WHITE) ? " w " : " b ";
  if (castling_) {
    if (castling_ & WHITE_OO) s += 'K';
    if (castling_ & WHITE_OOO) s += 'Q';
    if (castling_ & BLACK_OO) s += 'k';
    if (castling_ & BLACK_OOO) s += 'q';
  } else {
    s += '-';
  }
  s += ' ';
  s += (ep_ == SQ_NONE) ? "-" : bb::squareName(ep_);
  s += ' ' + std::to_string(halfmoveClock_) + ' ' + std::to_string(fullmoveNumber_);
  return s;
}

bool Position::isSquareAttacked(Square s, Color by, Square ignoreKing) const {
  Bitboard occ = byColor_[WHITE] | byColor_[BLACK];
  if (ignoreKing != SQ_NONE)
    occ &= ~bb::bit(ignoreKing);

  if (attacks::PawnAttacks[opposite(by)][s] & byType_[PAWN] & byColor_[by])
    return true;
  if (attacks::KnightAttacks[s] & byType_[KNIGHT] & byColor_[by])
    return true;
  if (attacks::KingAttacks[s] & byType_[KING] & byColor_[by])
    return true;
  if (attacks::bishopAttacks(s, occ) & byType_[BISHOP] & byColor_[by])
    return true;
  if (attacks::rookAttacks(s, occ) & byType_[ROOK] & byColor_[by])
    return true;
  if ((attacks::bishopAttacks(s, occ) | attacks::rookAttacks(s, occ)) & byType_[QUEEN] &
      byColor_[by])
    return true;
  return false;
}

void Position::makeMove(Move m) {
  State& st = history_[ply_++];
  st.ep = ep_;
  st.castling = castling_;
  st.halfmoveClock = halfmoveClock_;
  st.fullmoveNumber = fullmoveNumber_;

  const Square from = m.from(), to = m.to();
  const Color us = stm_, them = opposite(us);
  const Piece pc = board_[from];
  Piece captured = NO_PIECE;
  Square capSq = SQ_NONE;
  uint64_t delta = 0;

  if (m.flag() == Move::EN_PASSANT) {
    // The captured pawn sits on the same rank as the capturing pawn.
    capSq = Square((from & ~7) | (to & 7));
    captured = board_[capSq];
    removePiece(capSq, captured);
  } else {
    captured = board_[to];
    if (captured != NO_PIECE)
      removePiece(to, captured);
  }
  st.captured = captured;

  Piece newToPiece = pc;
  if (m.flag() == Move::CASTLE) {
    removePiece(from, pc);
    addPiece(to, pc);
    // Kingside: rook h1/h8 -> f1/f8. Queenside: rook a1/a8 -> d1/d8.
    const Square rFrom = Square(to > from ? to + 1 : to - 2);
    const Square rTo = Square(to > from ? from + 1 : from - 1);
    const Piece rook = board_[rFrom];
    removePiece(rFrom, rook);
    addPiece(rTo, rook);
    delta ^= ZobristPiece[rook][rFrom] ^ ZobristPiece[rook][rTo];
  } else {
    removePiece(from, pc);
    if (m.flag() == Move::PROMOTION) {
      newToPiece = makePiece(us, m.promotionType());
      addPiece(to, newToPiece);
    } else {
      addPiece(to, pc);
    }
  }

  const int newCastling = castling_ & CASTLE_MASK[from] & CASTLE_MASK[to];
  delta ^= ZobristCastle[castling_] ^ ZobristCastle[newCastling];
  castling_ = newCastling;

  const Square newEp = (m.flag() == Move::DOUBLE_PUSH) ? Square((from + to) / 2) : SQ_NONE;
  if (ep_ != SQ_NONE)
    delta ^= ZobristEp[bb::fileOf(ep_)];
  if (newEp != SQ_NONE)
    delta ^= ZobristEp[bb::fileOf(newEp)];
  ep_ = newEp;

  delta ^= ZobristSide;
  delta ^= ZobristPiece[pc][from] ^ ZobristPiece[newToPiece][to];
  if (captured != NO_PIECE)
    delta ^= ZobristPiece[captured][capSq == SQ_NONE ? to : capSq];
  key_ ^= delta;
  st.keyDelta = delta;

  if (typeOf(pc) == PAWN || captured != NO_PIECE)
    halfmoveClock_ = 0;
  else
    halfmoveClock_++;

  if (us == BLACK)
    fullmoveNumber_++;

  stm_ = them;
}

void Position::unmakeMove(Move m) {
  State& st = history_[--ply_];
  const Color mover = opposite(stm_);
  const Square from = m.from(), to = m.to();

  ep_ = st.ep;
  castling_ = st.castling;
  halfmoveClock_ = st.halfmoveClock;
  fullmoveNumber_ = st.fullmoveNumber;
  key_ ^= st.keyDelta;

  if (m.flag() == Move::CASTLE) {
    const Piece king = board_[to];
    removePiece(to, king);
    addPiece(from, makePiece(mover, KING));
    // The rook currently sits on rTo (f1/f8 or d1/d8); move it back to rFrom.
    const Square rFrom = Square(to > from ? to + 1 : to - 2);
    const Square rTo = Square(to > from ? from + 1 : from - 1);
    const Piece rook = board_[rTo];
    removePiece(rTo, rook);
    addPiece(rFrom, rook);
  } else {
    const Piece moving = board_[to];
    removePiece(to, moving);
    if (m.flag() == Move::PROMOTION)
      addPiece(from, makePiece(mover, PAWN));
    else
      addPiece(from, moving);

    if (m.flag() == Move::EN_PASSANT) {
      const Square capSq = Square((from & ~7) | (to & 7));
      addPiece(capSq, makePiece(opposite(mover), PAWN));
    } else if (st.captured != NO_PIECE) {
      addPiece(to, st.captured);
    }
  }

  stm_ = mover;
}

void Position::makeNullMove() {
  State& st = history_[ply_++];
  st.ep = ep_;
  st.castling = castling_;
  st.halfmoveClock = halfmoveClock_;
  st.fullmoveNumber = fullmoveNumber_;
  st.captured = NO_PIECE;

  uint64_t delta = ZobristSide;
  if (ep_ != SQ_NONE) {
    delta ^= ZobristEp[bb::fileOf(ep_)];
    ep_ = SQ_NONE;
  }
  key_ ^= delta;
  st.keyDelta = delta;
  stm_ = opposite(stm_);
}

void Position::unmakeNullMove() {
  State& st = history_[--ply_];
  ep_ = st.ep;
  castling_ = st.castling;
  halfmoveClock_ = st.halfmoveClock;
  fullmoveNumber_ = st.fullmoveNumber;
  key_ ^= st.keyDelta;
  stm_ = opposite(stm_);
}
