#pragma once

#include <cstdint>

#include "move.h"

// Fixed-address transposition table. Entry layout:
//   data[0:18]  move
//   data[18:50] score (int32)
//   data[50:58] depth
//   data[58:60] bound
class TranspositionTable {
public:
  enum Bound : uint8_t { BOUND_EXACT = 0, BOUND_LOWER = 1, BOUND_UPPER = 2 };

  TranspositionTable() = default;
  ~TranspositionTable();
  TranspositionTable(const TranspositionTable&) = delete;
  TranspositionTable& operator=(const TranspositionTable&) = delete;

  void resize(uint64_t mb);
  void clear();
  void store(uint64_t key, Move m, int score, int depth, uint8_t bound);
  bool probe(uint64_t key, Move& m, int& score, int& depth, uint8_t& bound) const;
  uint64_t size() const { return size_; }

private:
  struct Entry {
    uint64_t key;
    uint64_t data;
  };

  Entry* table_ = nullptr;
  uint64_t size_ = 0;
  uint64_t mask_ = 0;
};