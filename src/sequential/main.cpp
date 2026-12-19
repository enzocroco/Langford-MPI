// Sequential driver.
//   langford_seq --n 12 --algo v4 [--reps 5] [--stats] [--header]

#include <cstdio>
#include <exception>

#include "langford/bench.hpp"
#include "langford/sequential.hpp"

int main(int argc, char** argv) {
    using namespace langford;
    try {
        const Args args(argc, argv);
        const int n = static_cast<int>(args.get_int("n", 12));
        const std::string algo = args.get("algo", "v4");
        const int reps = static_cast<int>(args.get_int("reps", 1));
        const bool stats = args.has("stats");

        const Solver solve = find_solver(algo);
        if (!solve) {
            std::fprintf(stderr, "unknown --algo %s (v0 v1 v2 v3 v4 godfrey)\n", algo.c_str());
            return 2;
        }
        if (args.has("header")) std::puts(csv_header());

        bool ok = true;
        for (int rep = 0; rep < reps; ++rep) {
            const double t0 = now_seconds();
            const SolveResult res = solve(n, stats);
            const double t1 = now_seconds();
            Record r;
            r.impl = "seq";
            r.algo = algo;
            r.strategy = "none";
            r.n = n;
            r.rep = rep;
            r.time_s = t1 - t0;
            r.count = res.count;
            r.nodes = res.nodes;
            ok = print_record(r) && ok;
        }
        return ok ? 0 : 1;
    } catch (const std::exception& e) {
        std::fprintf(stderr, "error: %s\n", e.what());
        return 2;
    }
}
