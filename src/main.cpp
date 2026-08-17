#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <string>
#include <vector>

#include "attacks.h"
#include "perft.h"
#include "perft_suite.h"

namespace {

double nowSeconds() {
  using namespace std::chrono;
  return duration<double>(steady_clock::now().time_since_epoch()).count();
}

std::string joinFen(const std::vector<std::string>& args, int start) {
  std::string fen;
  for (int i = start; i < (int)args.size(); i++) {
    if (i > start)
      fen += ' ';
    fen += args[i];
  }
  return fen.empty() ? START_FEN : fen;
}

void printUsage() {
  std::printf("Usage:\n"
              "  perft --suite              Run the full perft test suite\n"
              "  perft --quick              Run the fast part of the suite (depth <= 4)\n"
              "  perft <depth> [fen]        Run perft from a position (default: startpos)\n"
              "  perft divide <depth> [fen] Print per-move node counts\n");
}

int runSuite(bool quick) {
  int failures = 0;
  int totalChecks = 0;
  for (const PerftPosition& p : perftSuite()) {
    Position pos;
    pos.setFen(p.fen);
    for (const auto& [depth, expected] : p.expected) {
      if (quick && depth > 4)
        continue;
      totalChecks++;
      const double t0 = nowSeconds();
      const uint64_t nodes = perft(pos, depth);
      const double dt = nowSeconds() - t0;
      const bool ok = nodes == expected;
      if (!ok)
        failures++;
      std::printf("%-11s depth %d: %12llu nodes (expected %12llu) %s  [%6.2f s, %8.1f Mnps]\n",
                  p.name.c_str(), depth, (unsigned long long)nodes, (unsigned long long)expected,
                  ok ? "OK" : "FAIL", dt, nodes / dt / 1e6);
      std::fflush(stdout);
    }
  }
  std::printf("\n%d/%d checks passed\n", totalChecks - failures, totalChecks);
  return failures == 0 ? 0 : 1;
}

}  // namespace

int main(int argc, char** argv) {
  attacks::init();

  std::vector<std::string> args(argv + 1, argv + argc);

  if (args.empty() || args[0] == "--help" || args[0] == "-h") {
    printUsage();
    return 0;
  }

  if (args[0] == "--suite")
    return runSuite(false);
  if (args[0] == "--quick")
    return runSuite(true);

  if (args[0] == "divide") {
    const int depth = args.size() > 1 ? std::stoi(args[1]) : 5;
    const std::string fen = joinFen(args, 2);
    Position pos;
    pos.setFen(fen);
    perftDivide(pos, depth);
    return 0;
  }

  const int depth = std::stoi(args[0]);
  const std::string fen = joinFen(args, 1);
  Position pos;
  pos.setFen(fen);

  const double t0 = nowSeconds();
  const uint64_t nodes = perft(pos, depth);
  const double dt = nowSeconds() - t0;
  std::printf("perft %s depth %d: %llu nodes [%.2f s, %.1f Mnps]\n", fen.c_str(), depth,
              (unsigned long long)nodes, dt, nodes / dt / 1e6);
  return 0;
}
