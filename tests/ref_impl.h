#pragma once
#include <vector>

#include "move.h"
#include "position.h"

namespace ref {
void genLegal(const Position& pos, std::vector<Move>& out);
}
