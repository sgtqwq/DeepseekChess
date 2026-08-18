#include "tt.h"

#include <cstdlib>
#include <cstring>

TranspositionTable::~TranspositionTable() { std::free(table_); }

void TranspositionTable::resize(uint64_t mb) {
  uint64_t entries = 1;
  while (entries * sizeof(Entry) < mb * 1024 * 1024)
    entries <<= 1;
  if (entries == size_)
    return;
  std::free(table_);
  table_ = static_cast<Entry*>(std::calloc(entries, sizeof(Entry)));
  size_ = entries;
  mask_ = entries - 1;
}

void TranspositionTable::clear() {
  if (table_)
    std::memset(table_, 0, size_ * sizeof(Entry));
}

void TranspositionTable::store(uint64_t key, Move m, int score, int depth, uint8_t bound) {
  Entry& e = table_[key & mask_];
  uint64_t data = 0;
  data |= static_cast<uint64_t>(m.data) & 0x3FFFF;
  data |= static_cast<uint64_t>(static_cast<uint32_t>(score)) << 18;
  data |= static_cast<uint64_t>(static_cast<uint8_t>(depth)) << 50;
  data |= static_cast<uint64_t>(bound) << 58;
  e.key = key;
  e.data = data;
}

bool TranspositionTable::probe(uint64_t key, Move& m, int& score, int& depth,
                               uint8_t& bound) const {
  const Entry& e = table_[key & mask_];
  if (e.key != key)
    return false;
  m = Move();
  m.data = static_cast<uint32_t>(e.data & 0x3FFFF);
  score = static_cast<int32_t>(e.data >> 18);
  depth = static_cast<int>((e.data >> 50) & 0xFF);
  bound = static_cast<uint8_t>((e.data >> 58) & 0x3);
  return true;
}