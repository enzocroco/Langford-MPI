#pragma once
// Command-line parsing, timing and CSV output shared by all executables.
// Every program prints one CSV line per repetition so that the benchmark
// scripts can concatenate outputs from any implementation.

#include <chrono>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <map>
#include <stdexcept>
#include <string>
#include <string_view>

#include "langford/types.hpp"

namespace langford {

class Args {
public:
    Args(int argc, char** argv) {
        for (int i = 1; i < argc; ++i) {
            std::string a = argv[i];
            if (a.rfind("--", 0) != 0) throw std::invalid_argument("unexpected argument: " + a);
            a.erase(0, 2);
            const auto eq = a.find('=');
            if (eq != std::string::npos) {
                values_[a.substr(0, eq)] = a.substr(eq + 1);
            } else if (i + 1 < argc && std::string_view(argv[i + 1]).rfind("--", 0) != 0) {
                values_[a] = argv[++i];
            } else {
                values_[a] = "1";  // boolean flag
            }
        }
    }
    bool has(const std::string& key) const { return values_.count(key) != 0; }
    std::string get(const std::string& key, const std::string& def) const {
        const auto it = values_.find(key);
        return it == values_.end() ? def : it->second;
    }
    long long get_int(const std::string& key, long long def) const {
        const auto it = values_.find(key);
        return it == values_.end() ? def : std::stoll(it->second);
    }

private:
    std::map<std::string, std::string> values_;
};

inline double now_seconds() {
    using clock = std::chrono::steady_clock;
    return std::chrono::duration<double>(clock::now().time_since_epoch()).count();
}

struct Record {
    std::string impl;      // seq, omp, mpi, hybrid
    std::string algo;      // v0..v4, godfrey
    std::string strategy;  // scheduling / distribution strategy
    int n = 0;
    int procs = 1;
    int threads = 1;
    int depth = 0;
    long long chunk = 0;
    int rep = 0;
    double time_s = 0.0;
    Count count = 0;
    std::uint64_t nodes = 0;
    std::uint64_t tasks = 0;
    double imbalance = 1.0;  // max worker busy time / mean worker busy time
    bool check = true;       // false for partial runs (weak scaling): no reference
};

inline const char* csv_header() {
    return "impl,algo,strategy,n,procs,threads,depth,chunk,rep,time_s,count,expected,valid,"
           "nodes,tasks,imbalance";
}

// Prints the record; returns false if the count disagrees with the reference.
inline bool print_record(const Record& r) {
    const auto ref = r.check ? reference_count(r.n) : std::nullopt;
    const bool valid = !ref || *ref == r.count;
    std::printf("%s,%s,%s,%d,%d,%d,%d,%lld,%d,%.6f,%llu,%s,%d,%llu,%llu,%.4f\n", r.impl.c_str(),
                r.algo.c_str(), r.strategy.c_str(), r.n, r.procs, r.threads, r.depth, r.chunk, r.rep,
                r.time_s, static_cast<unsigned long long>(r.count),
                ref ? std::to_string(*ref).c_str() : "NA", valid ? 1 : 0,
                static_cast<unsigned long long>(r.nodes), static_cast<unsigned long long>(r.tasks),
                r.imbalance);
    std::fflush(stdout);
    return valid;
}

}  // namespace langford
