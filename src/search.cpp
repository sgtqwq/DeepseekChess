#include "search.h"

#include <chrono>
#include <cstdarg>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>

#include "movegen.h"
#include "tt.h"

std::atomic<bool> g_stop{false};
std::mutex g_out;
int g_generation = 0;
TranspositionTable g_tt;

namespace {

int64_t g_nodes = 0;
int64_t g_startMs = 0;
int64_t g_timeLimitMs = 0;  // soft limit: stop between iterations
int64_t g_maxLimitMs = 0;   // hard limit: stop inside the search
int64_t g_lastInfoMs = 0;

int64_t nowMs() {
  using namespace std::chrono;
  return duration_cast<milliseconds>(steady_clock::now().time_since_epoch()).count();
}

void trace(const char* fmt, ...) {
  if (!std::getenv("DEEPSEEK_TRACE"))
    return;
  FILE* f = std::fopen("search_trace.log", "a");
  if (!f)
    return;
  va_list ap;
  va_start(ap, fmt);
  std::vfprintf(f, fmt, ap);
  va_end(ap);
  std::fprintf(f, " time=%lld\n", (long long)(nowMs() - g_startMs));
  std::fclose(f);
}

constexpr int MATE = 100000;
constexpr int MAX_PLY = 64;
constexpr int INF = 2000000000;

constexpr int MG_VALUE[PIECE_TYPE_NB] = {0, 82, 337, 365, 477, 1025, 0};
constexpr int EG_VALUE[PIECE_TYPE_NB] = {0, 94, 281, 297, 512, 936, 0};
constexpr int PHASE[PIECE_TYPE_NB] = {0, 0, 1, 1, 2, 4, 0};
constexpr int TEMPO = 10;

// Piece-square tables from white's perspective, rank 8 first.
// White piece on sq uses index sq ^ 56, black piece uses sq.
constexpr int PST_MG[PIECE_TYPE_NB][64] = {
    {},  // no piece type
    {  0,   0,   0,   0,   0,   0,  0,   0,
      98, 134,  61,  95,  68, 126, 34, -11,
      -6,   7,  26,  31,  65,  56, 25, -20,
     -14,  13,   6,  21,  23,  12, 17, -23,
     -27,  -2,  -5,  12,  17,   6, 10, -25,
     -26,  -4,  -4, -10,   3,   3, 33, -12,
     -35,  -1, -20, -23, -15,  24, 38, -22,
       0,   0,   0,   0,   0,   0,  0,   0 },
    { -167, -89, -34, -49,  61, -97, -15, -107,
       -73, -41,  72,  36,  23,  62,   7,  -17,
       -47,  60,  37,  65,  84, 129,  73,   44,
        -9,  17,  19,  53,  37,  69,  18,   22,
       -13,   4,  16,  13,  28,  19,  21,   -8,
       -23,  -9,  12,  10,  19,  17,  25,  -16,
       -29, -53, -12,  -3,  -1,  18, -14,  -19,
      -105, -21, -58, -33, -17, -28, -19,  -23 },
    {  -29,   4, -82, -37, -25, -42,   7,  -8,
       -26,  16, -18, -13,  30,  59,  18, -47,
       -16,  37,  43,  40,  35,  50,  37,  -2,
        -4,   5,  19,  50,  37,  37,   7,  -2,
       -16,  37,  13,  33,  33,   3,  37,  -1,
       -14,  21,  18,  30,  21,  22,  11,  -1,
       -40,   5,  -1,  22,  17,   4,  -5, -13,
       -46,   1, -32, -16, -18, -23, -32,  -8 },
    {  32,  42,  32,  51,  63,   9,  31,  43,
       27,  32,  58,  62,  80,  67,  26,  44,
       -5,  19,  26,  36,  17,  45,  61,  16,
      -24, -11,   7,  26,  24,  35,  -8, -20,
      -36, -26, -12,  -1,   9,  -7,   6, -23,
      -45, -25, -16, -17,   3,   0,  -5, -33,
      -44, -16, -20,  -9,  -1,  11,  -6, -71,
      -19, -13,   1,  17,  16,   7, -37, -26 },
    { -28,   0,  29,  12,  59,  44,  43,  45,
      -24, -39,  -5,  -1, -16,  57,  33,  23,
      -23, -15,  21,   3,  13,  28,   4,   1,
       -9,  10,  16,   0,   8,  21,  -1,   1,
       -5,   6,   8,  10,  12,   6,   4, -10,
       -2,   2,   7,   6,   5,   1,   6,  -3,
        5,  -1,  -5,   0,   0,   8,   6,   4,
      -24, -16,  -5,  -3,   0,  -2,  -6,  -7 },
    { -65,  23,  16, -15, -56, -34,   2,  13,
       29,  -1, -20,  -7,  -8,  -4, -38, -29,
       -9,  24,   2, -16, -20,   6,  22, -22,
      -17, -20, -12, -27, -30, -25, -14, -36,
      -49,  -1, -27, -39, -46, -44, -33, -51,
      -14, -14, -22, -46, -44, -30, -15, -27,
        1,   7,  -8, -64, -43, -16,   9,   8,
      -15,  36,  12, -54,   8, -28,  24,  14 },
};

constexpr int PST_EG[PIECE_TYPE_NB][64] = {
    {},  // no piece type
    {  0,   0,   0,   0,   0,   0,  0,   0,
     178, 173, 158, 134, 147, 132, 165, 187,
      94, 100,  85,  67,  56,  53,  82,  84,
      32,  24,  13,   5,  -2,   4,  17,  17,
      13,   9,  -3,  -7,  -7,  -8,   3,  -1,
       4,   7,  -6,   1,   0,  -5,  -1,  -8,
      13,   8,   8,  10,  13,  19,  31,   8,
       0,   0,   0,   0,   0,   0,  0,   0 },
    { -58, -38, -13, -28, -31, -27, -63, -99,
      -25,  -8, -25,  -2,  -9, -25, -24, -52,
      -24, -20,  10,   9,  -1,  -9, -19, -41,
      -17,   3,  22,  22,  22,  11,   8, -18,
      -18,  -6,  16,  25,  16,  17,   4, -18,
      -23,  -3,  -1,  15,  10,  -3, -20, -22,
      -42, -20, -10,  -5,  -2, -20, -23, -44,
      -29, -51, -23, -15, -22, -18, -50, -64 },
    { -14, -21, -11,  -8,  -7,  -9, -17, -24,
       -8,  -4,   7, -12,  -3, -13,  -4, -14,
        2,  -8,   0,  -1,  -2,   6,   0,   4,
       -3,   9,  12,   9,  14,  10,   3,   2,
       -6,   3,  13,  19,   7,  10,  -3,  -9,
      -12,  -3,   8,  10,  13,   3,  -7, -15,
      -14, -18,  -7,   4,   8,  -2,  -5, -19,
      -23,  -9,  23,   9, -14,  26,  10, -25 },
    { 13,  10,  18,  15,  12,  12,   8,   5,
      11,  13,  13,  11,  -3,   3,   8,   3,
       7,   7,   7,   5,   4,  -3,  -5,  -3,
       4,   3,  13,   1,   2,   1,  -1,   2,
       3,   5,   8,   4,  -5,  -6,  -8, -11,
      -4,   0,  -5,  -1,  -7, -12,  -8, -16,
      -6,  -6,   0,   2,  -9,  -9, -11,  -3,
      -9,   2,   3,  -1,  -5, -13,   4, -20 },
    { -9,  22,  22,  27,  27,  19,  10,  20,
     -17,  20,  32,  41,  58,  25,  30,   0,
     -20,   6,   9,  49,  47,  35,  19,   9,
       3,  22,  24,  45,  57,  40,  57,  36,
     -18,  28,  19,  47,  31,  34,  39,  23,
     -16, -27,  15,   6,   9,  17,  10,   5,
     -22, -23, -30, -16, -16, -23, -36, -32,
     -33, -28, -22, -43,  -5, -32, -20, -41 },
    { -74, -35, -18, -18, -11,  15,   4, -17,
     -12,  17,  14,  17,  17,  38,  23,  11,
      10,  17,  23,  15,  20,  45,  44,  13,
      -8,  22,  24,  27,  26,  33,  26,   3,
     -18,  -4,  21,  24,  27,  23,   9, -11,
     -19,  -3,  11,  21,  23,  16,   7,  -9,
     -27, -11,   4,  13,  14,   4,  -5, -17,
     -53, -34, -21, -11, -28, -14, -24, -43 },
};

// Tapered material + piece-square evaluation from white's perspective,
// returned from the side-to-move perspective.
int evaluate(const Position& pos) {
  int mg[2] = {0, 0}, eg[2] = {0, 0};
  int phase = 0;
  for (int c = WHITE; c <= BLACK; ++c) {
    for (int t = PAWN; t <= KING; ++t) {
      Bitboard b = pos.pieces(PieceType(t), Color(c));
      while (b) {
        const Square s = bb::popLsb(b);
        const int idx = c == WHITE ? (s ^ 56) : s;
        mg[c] += MG_VALUE[t] + PST_MG[t][idx];
        eg[c] += EG_VALUE[t] + PST_EG[t][idx];
        phase += PHASE[t];
      }
    }
  }
  if (phase > 24)
    phase = 24;

  // Bishop pair.
  for (int c = WHITE; c <= BLACK; ++c)
    if (bb::popcount(pos.pieces(BISHOP, Color(c))) >= 2) {
      mg[c] += 30;
      eg[c] += 45;
    }

  // Passed pawns: no enemy pawn on the same or adjacent files ahead.
  for (int c = WHITE; c <= BLACK; ++c) {
    Bitboard pawns = pos.pieces(PAWN, Color(c));
    while (pawns) {
      const Square s = bb::popLsb(pawns);
      const int f = bb::fileOf(s);
      const int dist = c == WHITE ? 7 - bb::rankOf(s) : bb::rankOf(s);
      const Bitboard files = bb::fileBB(f) | (f > 0 ? bb::fileBB(f - 1) : 0) |
                             (f < 7 ? bb::fileBB(f + 1) : 0);
      Bitboard ahead = 0;
      for (int r = bb::rankOf(s) + (c == WHITE ? 1 : -1);
           c == WHITE ? r <= 7 : r >= 0; r += (c == WHITE ? 1 : -1))
        ahead |= bb::rankBB(r);
      if (!(pos.pieces(PAWN, opposite(Color(c))) & files & ahead)) {
        static constexpr int PASSED_MG[7] = {0, 130, 90, 60, 40, 25, 15};
        static constexpr int PASSED_EG[7] = {0, 340, 240, 160, 100, 60, 35};
        mg[c] += PASSED_MG[dist];
        eg[c] += PASSED_EG[dist];
      }
    }
  }

  // King safety (middlegame only): pawn shield in front of the king plus
  // tropism of the enemy pieces toward the king.
  for (int c = WHITE; c <= BLACK; ++c) {
    const Square ksq = pos.kingSquare(Color(c));
    if (ksq == SQ_NONE)
      continue;
    const int f = bb::fileOf(ksq), r = bb::rankOf(ksq);
    const int dir = c == WHITE ? 1 : -1;
    const Bitboard shieldFiles = bb::fileBB(f) | (f > 0 ? bb::fileBB(f - 1) : 0) |
                                 (f < 7 ? bb::fileBB(f + 1) : 0);
    Bitboard shield = 0;
    const int r1 = r + dir, r2 = r + 2 * dir;
    if (r1 >= 0 && r1 <= 7)
      shield |= bb::rankBB(r1);
    if (r2 >= 0 && r2 <= 7)
      shield |= bb::rankBB(r2);
    mg[c] += 15 * bb::popcount(pos.pieces(PAWN, Color(c)) & shieldFiles & shield);

    static constexpr int TROPISM_W[PIECE_TYPE_NB] = {0, 0, 4, 3, 4, 6, 0};
    for (int t = KNIGHT; t <= QUEEN; ++t) {
      Bitboard b = pos.pieces(PieceType(t), opposite(Color(c)));
      while (b) {
        const Square s = bb::popLsb(b);
        const int d = std::abs(bb::fileOf(s) - f) + std::abs(bb::rankOf(s) - r);
        const int v = 14 - 2 * d;
        if (v > 0)
          mg[c] += v * TROPISM_W[t];
      }
    }
  }

  const int score =
      ((mg[WHITE] - mg[BLACK]) * phase + (eg[WHITE] - eg[BLACK]) * (24 - phase)) / 24;
  const int stmScore = pos.sideToMove() == WHITE ? score : -score;
  return stmScore + TEMPO;
}

// MVV-LVA-ish ordering key: captures first, cheap attackers first.
int orderValue(const Position& pos, Move m) {
  if (m.flag() == Move::PROMOTION)
    return 100000 + MG_VALUE[m.promotionType()];
  const Piece victim = pos.pieceOn(m.to());
  if (victim == NO_PIECE)
    return 0;
  return 100000 + 100 * MG_VALUE[typeOf(victim)] - MG_VALUE[typeOf(pos.pieceOn(m.from()))];
}

// History heuristic and killer moves for quiet-move ordering.
// Updated on fail highs in negamax, kept across searches, cleared per game.
int g_history[COLOR_NB][64][64];
Move g_killers[2][MAX_PLY];

void orderMoves(const Position& pos, MoveList& ml, Move ttMove, int ply) {
  if (ml.size < 2)
    return;
  const Color stm = pos.sideToMove();
  int key[256];
  for (int i = 0; i < ml.size; ++i) {
    const Move m = ml[i];
    int v;
    if (m == ttMove)
      v = 400000;
    else if (m.flag() == Move::PROMOTION)
      v = 100000 + MG_VALUE[m.promotionType()];
    else if (pos.pieceOn(m.to()) != NO_PIECE)
      v = 100000 + 100 * MG_VALUE[typeOf(pos.pieceOn(m.to()))] -
          MG_VALUE[typeOf(pos.pieceOn(m.from()))];
    else if (m == g_killers[0][ply])
      v = 90000;
    else if (m == g_killers[1][ply])
      v = 80000;
    else {
      const int h = g_history[stm][m.from()][m.to()];
      v = h > 60000 ? 60000 : h;
    }
    key[i] = v;
  }
  for (int i = 1; i < ml.size; ++i) {
    Move m = ml[i];
    const int v = key[i];
    int j = i - 1;
    while (j >= 0 && key[j] < v) {
      ml[j + 1] = ml[j];
      key[j + 1] = key[j];
      --j;
    }
    ml[j + 1] = m;
    key[j + 1] = v;
  }
}

struct PV {
  Move line[MAX_PLY];
  int len = 0;
};

// Capture/promotion-only tactical search to see through the horizon.
// In check all legal moves are searched, otherwise only captures/promotions.
int quiescence(Position& pos, int alpha, int beta, int ply, PV& pv) {
  pv.len = 0;
  if (g_stop.load(std::memory_order_relaxed))
    return 0;
  if ((++g_nodes & 1023) == 0 && g_maxLimitMs > 0 &&
      nowMs() - g_startMs >= g_maxLimitMs) {
    g_stop.store(true, std::memory_order_relaxed);
    return 0;
  }
  if (ply >= MAX_PLY)
    return evaluate(pos);

  const bool inCheck = pos.inCheck();
  MoveList ml;
  generateLegalMoves(pos, ml);
  if (ml.size == 0)
    return inCheck ? -MATE + ply : 0;

  int best = -INF;
  if (!inCheck) {
    best = evaluate(pos);
    if (best >= beta)
      return best;
    if (best > alpha)
      alpha = best;
  }

  int n = 0;
  for (int i = 0; i < ml.size; ++i) {
    const Move m = ml[i];
    if (inCheck || pos.pieceOn(m.to()) != NO_PIECE || m.flag() == Move::PROMOTION)
      ml[n++] = m;
  }
  ml.size = n;
  orderMoves(pos, ml, Move(), ply);

  PV bestPv;
  for (int i = 0; i < ml.size; ++i) {
    pos.makeMove(ml[i]);
    PV childPv;
    const int s = -quiescence(pos, -beta, -alpha, ply + 1, childPv);
    pos.unmakeMove(ml[i]);

    if (s > best) {
      best = s;
      bestPv.len = childPv.len + 1;
      bestPv.line[0] = ml[i];
      std::memcpy(bestPv.line + 1, childPv.line, childPv.len * sizeof(Move));
    }
    if (best > alpha)
      alpha = best;
    if (alpha >= beta)
      break;
  }
  pv = bestPv;
  return best;
}

int negamax(Position& pos, int depth, int alpha, int beta, int ply, PV& pv) {
  pv.len = 0;
  if (g_stop.load(std::memory_order_relaxed))
    return 0;
  if ((++g_nodes & 1023) == 0 && g_maxLimitMs > 0 &&
      nowMs() - g_startMs >= g_maxLimitMs) {
    g_stop.store(true, std::memory_order_relaxed);
    return 0;
  }
  if ((g_nodes & ((1 << 20) - 1)) == 0 && std::getenv("DEEPSEEK_TRACE")) {
    FILE* f = std::fopen("search_trace.log", "a");
    if (f) {
      std::fprintf(f, "nodes=%lld time=%lld depth=%d ply=%d\n", (long long)g_nodes,
                   (long long)(nowMs() - g_startMs), depth, ply);
      std::fclose(f);
    }
  }

  const int alphaOrig = alpha;
  Move ttMove;
  if (g_tt.size()) {
    int ttScore;
    int ttDepth;
    uint8_t ttBound;
    if (g_tt.probe(pos.key(), ttMove, ttScore, ttDepth, ttBound)) {
      if (ttScore >= MATE - MAX_PLY)
        ttScore -= ply;
      else if (ttScore <= -MATE + MAX_PLY)
        ttScore += ply;
      if (ttDepth >= depth) {
        if (ttBound == TranspositionTable::BOUND_EXACT)
          return ttScore;
        if (ttBound == TranspositionTable::BOUND_LOWER && ttScore >= beta)
          return ttScore;
        if (ttBound == TranspositionTable::BOUND_UPPER && ttScore <= alpha)
          return ttScore;
      }
    }
  }

  // Null move pruning: if we're already clearly above beta and not in a
  // pawn-only endgame, verify by passing the turn instead of searching.
  if (depth >= 3 && !pos.inCheck()) {
    const Bitboard nonPawn =
        (pos.pieces(KNIGHT) | pos.pieces(BISHOP) | pos.pieces(ROOK) |
         pos.pieces(QUEEN)) &
        pos.pieces(pos.sideToMove());
    if (nonPawn && evaluate(pos) >= beta) {
      pos.makeNullMove();
      PV childPv;
      const int s = -negamax(pos, depth - 3, -beta, -beta + 1, ply + 1, childPv);
      pos.unmakeNullMove();
      if (s >= beta) {
        int adj = s;
        if (adj >= MATE - MAX_PLY)
          adj = beta;
        return adj;
      }
    }
  }

  MoveList ml;
  generateLegalMoves(pos, ml);
  if (ml.size == 0)
    return pos.inCheck() ? -MATE + ply : 0;

  if (depth <= 0)
    return quiescence(pos, alpha, beta, ply, pv);

  orderMoves(pos, ml, ttMove, ply);

  const bool inCheck = pos.inCheck();

  int best = -INF;
  PV bestPv;
  for (int i = 0; i < ml.size; ++i) {
    const bool quiet = pos.pieceOn(ml[i].to()) == NO_PIECE &&
                       ml[i].flag() != Move::PROMOTION;
    pos.makeMove(ml[i]);
    PV childPv;
    int s;
    if (i == 0) {
      s = -negamax(pos, depth - 1, -beta, -alpha, ply + 1, childPv);
    } else {
      int d = depth - 1;
      if (depth >= 3 && i >= 2 && quiet && !inCheck && ml[i] != ttMove)
        d -= 1 + (i >= 4 ? 1 : 0) + (i >= 8 ? 1 : 0);
      s = -negamax(pos, d, -alpha - 1, -alpha, ply + 1, childPv);
      if (s > alpha)
        s = -negamax(pos, depth - 1, -beta, -alpha, ply + 1, childPv);
    }
    pos.unmakeMove(ml[i]);

    if (s > best) {
      best = s;
      bestPv.len = childPv.len + 1;
      bestPv.line[0] = ml[i];
      std::memcpy(bestPv.line + 1, childPv.line, childPv.len * sizeof(Move));
    }
    if (best > alpha)
      alpha = best;
    if (alpha >= beta) {
      if (pos.pieceOn(ml[i].to()) == NO_PIECE && ml[i].flag() != Move::PROMOTION) {
        const Color stm = pos.sideToMove();
        g_history[stm][ml[i].from()][ml[i].to()] += depth * depth;
        if (g_killers[0][ply] != ml[i]) {
          g_killers[1][ply] = g_killers[0][ply];
          g_killers[0][ply] = ml[i];
        }
      }
      break;
    }
  }
  pv = bestPv;

  if (!g_stop.load(std::memory_order_relaxed) && g_tt.size()) {
    uint8_t bound = TranspositionTable::BOUND_EXACT;
    if (best <= alphaOrig)
      bound = TranspositionTable::BOUND_UPPER;
    else if (best >= beta)
      bound = TranspositionTable::BOUND_LOWER;
    int stored = best;
    if (stored >= MATE - MAX_PLY)
      stored += ply;
    else if (stored <= -MATE + MAX_PLY)
      stored -= ply;
    g_tt.store(pos.key(), bestPv.line[0], stored, depth, bound);
  }
  return best;
}

std::string scoreStr(int s) {
  if (s >= MATE - MAX_PLY)
    return "mate " + std::to_string((MATE - s + 1) / 2);
  if (s <= -MATE + MAX_PLY)
    return "mate " + std::to_string(-(MATE + s + 1) / 2);
  return "cp " + std::to_string(s);
}

void rootSearch(Position& pos, int maxDepth, int64_t timeLimit, SearchResult& out) {
  trace("rootSearch enter");
  MoveList ml;
  generateLegalMoves(pos, ml);
  if (ml.size == 0) {
    out.best = Move();
    out.score = pos.inCheck() ? -MATE : 0;
    return;
  }

  Move bestMove = ml[0];
  int bestScore = 0;

  for (int d = 1; d <= maxDepth; ++d) {
    orderMoves(pos, ml, Move(), 0);
    if (d > 1) {
      int idx = 0;
      for (; idx < ml.size; ++idx)
        if (ml[idx] == bestMove)
          break;
      if (idx > 0)
        std::swap(ml[0], ml[idx]);
    }

    int alpha = -INF, beta = INF;
    int score = -INF;
    PV rootPv;
    bool completed = true;
    for (int i = 0; i < ml.size; ++i) {
      if (g_stop.load(std::memory_order_relaxed)) {
        completed = false;
        break;
      }
      if (timeLimit > 0 && nowMs() - g_startMs >= timeLimit) {
        g_stop.store(true, std::memory_order_relaxed);
        completed = false;
        break;
      }
      pos.makeMove(ml[i]);
      PV childPv;
      const int s = -negamax(pos, d - 1, -beta, -alpha, 1, childPv);
      pos.unmakeMove(ml[i]);

      if (s > score) {
        score = s;
        bestMove = ml[i];
        rootPv.len = childPv.len + 1;
        rootPv.line[0] = ml[i];
        std::memcpy(rootPv.line + 1, childPv.line, childPv.len * sizeof(Move));
      }
      if (score > alpha)
        alpha = score;
      if (alpha >= beta)
        break;
    }
    if (!completed)
      break;
    bestScore = score;
    trace("iter d=%d score=%d", d, bestScore);

    const int64_t elapsed = nowMs() - g_startMs;
    const int64_t sinceLast = elapsed - g_lastInfoMs;
    if (sinceLast >= 30 || g_lastInfoMs == 0) {
      std::lock_guard<std::mutex> lk(g_out);
      std::printf("info depth %d score %s nodes %lld time %lld nps %lld pv ", d,
                  scoreStr(bestScore).c_str(), (long long)g_nodes, (long long)elapsed,
                  (long long)(elapsed > 0 ? g_nodes * 1000 / elapsed : 0));
      for (int i = 0; i < rootPv.len; ++i)
        std::printf("%s ", toUci(rootPv.line[i]).c_str());
      std::printf("\n");
      std::fflush(stdout);
      g_lastInfoMs = elapsed;
    }

    if (g_stop.load(std::memory_order_relaxed))
      break;
    if (timeLimit > 0 && nowMs() - g_startMs >= timeLimit)
      break;
    if (bestScore >= MATE - MAX_PLY)
      break;
  }

  out.best = bestMove;
  out.score = bestScore;
}

}  // namespace

void ttClear() { g_tt.clear(); }

void historyClear() {
  std::memset(g_history, 0, sizeof(g_history));
  for (auto& k : g_killers)
    std::fill(k, k + MAX_PLY, Move());
}

void searchPosition(Position& pos, const SearchLimits& lim, SearchResult& out) {
  g_nodes = 0;
  g_startMs = nowMs();
  g_lastInfoMs = 0;

  const int maxDepth = lim.depth > 0 ? lim.depth : MAX_PLY;
  g_timeLimitMs = g_maxLimitMs = 0;
  if (!lim.infinite) {
    if (lim.movetime > 0) {
      g_timeLimitMs = g_maxLimitMs = lim.movetime;
    } else if (lim.wtime > 0 || lim.btime > 0) {
      const int64_t t = pos.sideToMove() == WHITE ? lim.wtime : lim.btime;
      const int64_t inc = pos.sideToMove() == WHITE ? lim.winc : lim.binc;
      // Budget as if ~50 moves remain, counting the increment income.
      const int64_t timeLeft = t + 50 * (inc > 6 ? inc - 6 : 0);
      int64_t optimal = timeLeft * 22 / 1000;
      if (optimal > t * 20 / 100)
        optimal = t * 20 / 100;
      int64_t maxUsage = 5 * optimal;
      if (maxUsage > t * 80 / 100)
        maxUsage = t * 80 / 100;
      if (maxUsage < 20)
        maxUsage = 20;
      g_timeLimitMs = optimal;
      g_maxLimitMs = maxUsage;
    }
  }

  rootSearch(pos, maxDepth, g_timeLimitMs, out);
}