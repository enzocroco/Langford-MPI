#pragma once
// MPI helpers shared by the MPI and hybrid drivers.

#include <mpi.h>

#include <cstdint>
#include <stdexcept>
#include <string>
#include <vector>

#include "langford/godfrey.hpp"
#include "langford/parallel.hpp"

namespace langford::mpi {

// Global work counter living on rank 0, incremented with MPI_Fetch_and_op
// (MPI-3 one-sided atomics). Any rank or thread grabs the next `chunk` task
// indices without involving rank 0's CPU: dynamic balancing, no master.
class SharedCounter {
public:
    explicit SharedCounter(MPI_Comm comm) {
        int rank = 0;
        MPI_Comm_rank(comm, &rank);
        const MPI_Aint size = (rank == 0) ? sizeof(std::int64_t) : 0;
        MPI_Win_allocate(size, sizeof(std::int64_t), MPI_INFO_NULL, comm, &base_, &win_);
        if (rank == 0) *base_ = 0;
        MPI_Barrier(comm);
        MPI_Win_lock_all(MPI_MODE_NOCHECK, win_);
    }
    ~SharedCounter() {
        MPI_Win_unlock_all(win_);
        MPI_Win_free(&win_);
    }
    SharedCounter(const SharedCounter&) = delete;
    SharedCounter& operator=(const SharedCounter&) = delete;

    std::int64_t fetch_add(std::int64_t inc) {
        std::int64_t old = 0;
        MPI_Fetch_and_op(&inc, &old, MPI_INT64_T, 0, 0, MPI_SUM, win_);
        MPI_Win_flush(0, win_);
        return old;
    }

private:
    MPI_Win win_{};
    std::int64_t* base_ = nullptr;
};

// Sums 128-bit partial sums on rank 0 (MPI has no 128-bit integer type, the
// two 64-bit halves are gathered and added there).
inline Wide reduce_wide(Wide local, MPI_Comm comm) {
    int rank = 0, size = 1;
    MPI_Comm_rank(comm, &rank);
    MPI_Comm_size(comm, &size);
    const std::uint64_t halves[2] = {static_cast<std::uint64_t>(local),
                                     static_cast<std::uint64_t>(local >> 64)};
    std::vector<std::uint64_t> all(rank == 0 ? 2 * static_cast<std::size_t>(size) : 0);
    MPI_Gather(halves, 2, MPI_UINT64_T, all.data(), 2, MPI_UINT64_T, 0, comm);
    Wide total = 0;
    if (rank == 0)
        for (int r = 0; r < size; ++r) total += (static_cast<Wide>(all[2 * r + 1]) << 64) | all[2 * r];
    return total;
}

// Gathers every worker's statistics on rank 0.
inline std::vector<WorkerStats> gather_stats(const std::vector<WorkerStats>& local, MPI_Comm comm) {
    int rank = 0, size = 1;
    MPI_Comm_rank(comm, &rank);
    MPI_Comm_size(comm, &size);
    std::vector<double> buf;
    for (const auto& w : local) {
        buf.push_back(w.busy_s);
        buf.push_back(static_cast<double>(w.work_items));
    }
    const int count = static_cast<int>(buf.size());
    std::vector<double> all(rank == 0 ? static_cast<std::size_t>(count) * size : 0);
    MPI_Gather(buf.data(), count, MPI_DOUBLE, all.data(), count, MPI_DOUBLE, 0, comm);
    std::vector<WorkerStats> out;
    if (rank == 0)
        for (std::size_t i = 0; i + 1 < all.size(); i += 2)
            out.push_back(WorkerStats{all[i], static_cast<std::uint64_t>(all[i + 1])});
    return out;
}

}  // namespace langford::mpi
