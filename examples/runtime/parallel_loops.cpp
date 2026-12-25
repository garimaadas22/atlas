// parallel_loops: compares loop schedules on an irregular workload where
// iteration i costs O(i) work. Static blocks give the last worker the most
// work; dynamic, guided and recursive schedules rebalance.
//
// Timings printed here are from a single run on your machine and are only
// illustrative; use AtlasBench for repeated, reproducible measurements.

#include <cmath>
#include <iomanip>
#include <iostream>
#include <vector>

#include "atlas/atlas.hpp"

using namespace atlas;

int main() {
  runtime::ThreadPool pool({.num_threads = 4, .enable_timing = true});
  const std::size_t n = 4000;
  std::vector<double> out(n);

  auto irregular = [&](std::size_t i) {
    double acc = 0.0;
    for (std::size_t k = 0; k < i * 50; ++k)
      acc += std::sqrt(static_cast<double>(k));
    out[i] = acc;
  };

  std::vector<double> reference(n);
  {
    runtime::parallel_for(runtime::seq, 0, n, irregular);
    reference = out;
  }

  bool all_correct = true;
  for (auto schedule : {runtime::Schedule::static_block, runtime::Schedule::dynamic,
                        runtime::Schedule::guided, runtime::Schedule::recursive}) {
    std::fill(out.begin(), out.end(), 0.0);
    pool.reset_stats();
    Stopwatch timer;
    runtime::parallel_for(runtime::ExecutionPolicy(pool, {.schedule = schedule, .grain = 16}), 0, n,
                          irregular);
    const double ms = timer.elapsed_seconds() * 1e3;
    pool.wait_idle();
    const auto stats = pool.stats();
    const bool correct = out == reference;
    all_correct &= correct;
    std::cout << std::setw(10) << runtime::to_string(schedule) << ": " << std::fixed
              << std::setprecision(2) << ms << " ms, tasks=" << stats.tasks_executed
              << ", utilization=" << std::setprecision(2) << stats.utilization().value_or(0.0)
              << (correct ? "" : "  WRONG RESULT") << '\n';
  }
  return all_correct ? 0 : 1;
}
