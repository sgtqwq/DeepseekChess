#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <iostream>
#include <string>
#include <thread>
#include <vector>

#ifdef _WIN32
#include <windows.h>
#endif

#include "attacks.h"
#include "movegen.h"
#include "search.h"

namespace {

const char* START_FEN = "rnbqkbnr/pppppppp/8/8/8/8/PPPPPPPP/RNBQKBNR w KQkq - 0 1";

Position g_pos;
SearchLimits g_lim;
SearchResult g_result;
std::thread g_thread;

void applyMoves(Position& pos, const std::vector<std::string>& toks, int i) {
  MoveList ml;
  for (; i < (int)toks.size(); ++i) {
    const std::string& u = toks[i];
    if (u.size() < 4 || u.size() > 5)
      return;
    const int from = (u[0] - 'a') + 8 * (u[1] - '1');
    const int to = (u[2] - 'a') + 8 * (u[3] - '1');
    if (from < 0 || from >= 64 || to < 0 || to >= 64)
      return;
    PieceType promo = NO_PIECE_TYPE;
    if (u.size() == 5) {
      switch (u[4]) {
        case 'n': promo = KNIGHT; break;
        case 'b': promo = BISHOP; break;
        case 'r': promo = ROOK; break;
        case 'q': promo = QUEEN; break;
        default: return;
      }
    }
    generateLegalMoves(pos, ml);
    Move found;
    bool ok = false;
    for (int j = 0; j < ml.size; ++j)
      if (ml[j].from() == from && ml[j].to() == to && ml[j].promotionType() == promo) {
        found = ml[j];
        ok = true;
        break;
      }
    if (!ok)
      return;
    pos.makeMove(found);
    ml.size = 0;
  }
}

std::vector<std::string> tokenize(const std::string& line) {
  std::vector<std::string> toks;
  size_t p = 0;
  while (p < line.size()) {
    while (p < line.size() && line[p] == ' ')
      ++p;
    size_t q = line.find(' ', p);
    if (q == std::string::npos)
      q = line.size();
    if (q > p)
      toks.push_back(line.substr(p, q - p));
    p = q + 1;
  }
  return toks;
}

int64_t parseMs(const std::string& s) { return std::strtoll(s.c_str(), nullptr, 10); }

void searchWorker() {
  const int myGen = g_generation;
  g_result = SearchResult{};
  searchPosition(g_pos, g_lim, g_result);
  if (myGen != g_generation)
    return;
  std::lock_guard<std::mutex> lk(g_out);
  if (g_result.best == Move())
    std::printf("bestmove 0000\n");
  else
    std::printf("bestmove %s\n", toUci(g_result.best).c_str());
  std::fflush(stdout);
}

void waitForSearch() {
  if (g_thread.joinable())
    g_thread.join();
}

}  // namespace

int main(int argc, char** argv) {
  attacks::init();
  g_pos.setFen(START_FEN);
  g_tt.resize(32);
  setbuf(stdout, nullptr);

  std::ofstream cmdLog;
  if (const char* logPath = std::getenv("DEEPSEEK_LOG")) {
    cmdLog.open(logPath, std::ios::app);
    cmdLog << "=== engine start pid=" << (long long)GetCurrentProcessId() << "\n";
  }

  std::string line;
  while (std::getline(std::cin, line)) {
    const auto now = std::chrono::duration_cast<std::chrono::milliseconds>(
                         std::chrono::steady_clock::now().time_since_epoch())
                         .count();
    if (cmdLog.is_open())
      cmdLog << "[" << now << "] " << line << "\n";
    const std::vector<std::string> toks = tokenize(line);
    if (toks.empty())
      continue;
    const std::string& cmd = toks[0];

    if (cmd == "uci") {
      std::printf("id name DeepseekChess 0.1\nid author Deepseek\nuciok\n");
      std::fflush(stdout);
    } else if (cmd == "isready") {
      std::printf("readyok\n");
      std::fflush(stdout);
    } else if (cmd == "ucinewgame") {
      g_stop = true;
      waitForSearch();
      ttClear();
      historyClear();
      g_pos.setFen(START_FEN);
    } else if (cmd == "position") {
      if (g_thread.joinable())
        g_thread.join();
      if (toks.size() > 1 && toks[1] == "startpos") {
        g_pos.setFen(START_FEN);
        int i = 2;
        if (i < (int)toks.size() && toks[i] == "moves")
          ++i;
        applyMoves(g_pos, toks, i);
      } else if (toks.size() > 1 && toks[1] == "fen") {
        std::string fen;
        int i = 2;
        for (; i < (int)toks.size() && toks[i] != "moves"; ++i) {
          if (i > 2)
            fen += ' ';
          fen += toks[i];
        }
        g_pos.setFen(fen.empty() ? START_FEN : fen);
        if (i < (int)toks.size() && toks[i] == "moves")
          applyMoves(g_pos, toks, i + 1);
      }
    } else if (cmd == "go") {
      g_lim = SearchLimits{};
      for (int i = 1; i < (int)toks.size(); ++i) {
        const std::string& t = toks[i];
        if (t == "infinite") {
          g_lim.infinite = true;
        } else if (t == "depth" && i + 1 < (int)toks.size()) {
          g_lim.depth = std::atoi(toks[++i].c_str());
        } else if (t == "movetime" && i + 1 < (int)toks.size()) {
          g_lim.movetime = parseMs(toks[++i]);
        } else if (t == "wtime" && i + 1 < (int)toks.size()) {
          g_lim.wtime = parseMs(toks[++i]);
        } else if (t == "btime" && i + 1 < (int)toks.size()) {
          g_lim.btime = parseMs(toks[++i]);
        } else if (t == "winc" && i + 1 < (int)toks.size()) {
          g_lim.winc = parseMs(toks[++i]);
        } else if (t == "binc" && i + 1 < (int)toks.size()) {
          g_lim.binc = parseMs(toks[++i]);
        }
      }
      ++g_generation;
      g_stop = true;
      waitForSearch();
      g_stop = false;
      g_thread = std::thread(searchWorker);
    } else if (cmd == "stop") {
      g_stop = true;
      waitForSearch();
    } else if (cmd == "quit") {
      g_stop = true;
      waitForSearch();
      break;
    }
  }
  return 0;
}