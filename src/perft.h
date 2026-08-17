#pragma once

#include <cstdint>
#include <iostream>

#include "movegen.h"

// Node count at the given depth (bulk counting at depth 1).
uint64_t perft(Position& pos, int depth);

// Prints per-move node counts (like "divide") and returns the total.
uint64_t perftDivide(Position& pos, int depth);
