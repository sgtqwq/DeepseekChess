#pragma once

#include <atomic>
#include <cstdint>
#include <mutex>

#include "move.h"
#include "position.h"
#include "tt.h"

struct SearchLimits {
  int depth = 0;        // 0 = unlimited
  int64_t movetime = 0; // ms
  int64_t wtime = 0;
  int64_t btime = 0;
  int64_t winc = 0;
  int64_t binc = 0;
  bool infinite = false;
};

struct SearchResult {
  Move best;
  int score = 0; // centipawns from white's perspective
};

extern std::atomic<bool> g_stop;
extern std::mutex g_out;
extern int g_generation;
extern TranspositionTable g_tt;

void ttClear();
void historyClear();
void searchPosition(Position& pos, const SearchLimits& lim, SearchResult& out);