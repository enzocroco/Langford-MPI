// OpenMP driver.
//   langford_omp --n 15 --algo v3 --strategy dynamic --depth 4 --chunk 1 [--threads 8]
//   langford_omp --n 15 --algo godfrey --strategy static [--ranges 64]

#include <omp.h>

#include <cstdio>
#include <exception>

#include "langford/bench.hpp"
#include "langford/parallel.hpp"

int main(int argc, char** argv) {
    using namespace langford;
    try {
        const Args args(argc, argv);
        const int n = static_cast<int>(args.get_int("n", 12));
        const std::string algo = args.get("algo", "v3");
        const std::string strategy = args.get("strategy", algo == "godfrey" ? "static" : "dynamic");
        const int depth = static_cast<int>(args.get_int("depth", 4));
        const int chunk = static_cast<int>(args.get_int("chunk", 1));
        const auto ranges = static_cast<std::uint64_t>(args.get_int("ranges", 0));
        const int reps = static_cast<int>(args.get_int("reps", 1));
        if (args.has("threads")) omp_set_num_threads(static_cast<int>(args.get_int("threads", 1)));
        if (algo != "v3" && algo != "godfrey") {
            std::fprintf(stderr, "--algo must be v3 or godfrey\n");
            return 2;
        }
        if (args.has("header")) std::puts(csv_header());

        bool ok = true;
        for (int rep = 0; rep < reps; ++rep) {
            const double t0 = omp_get_wtime();
            const ParallelResult res = (algo == "godfrey") ? omp_godfrey(n, strategy, ranges)
                                                           : omp_backtrack(n, depth, strategy, chunk);
            const double t1 = omp_get_wtime();
            Record r;
            r.impl = "omp";
            r.algo = algo;
            r.strategy = strategy;
            r.n = n;
            r.threads = static_cast<int>(res.workers.size());
            r.depth = (algo == "godfrey") ? 0 : depth;
            r.chunk = (algo == "godfrey") ? static_cast<long long>(res.tasks) : chunk;
            if (args.has("tag")) r.strategy += "@" + args.get("tag", "");
            r.rep = rep;
            r.time_s = t1 - t0;
            r.count = res.count;
            r.tasks = res.tasks;
            r.imbalance = res.imbalance();
            ok = print_record(r) && ok;
        }
        return ok ? 0 : 1;
    } catch (const std::exception& e) {
        std::fprintf(stderr, "error: %s\n", e.what());
        return 2;
    }
}
