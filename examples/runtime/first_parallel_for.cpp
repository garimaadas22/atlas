// first_parallel_for: minimal tutorial example showing ThreadPool,
// parallel_for over a vector, and parallel_reduce across thread counts.

#include <iostream>
#include <vector>

#include "atlas/atlas.hpp"

using namespace atlas::runtime;

int main() {
  const std::size_t n = 10000;
  std::vector<double> data(n);

  const std::vector<std::size_t> thread_counts = {1, 2, 4};
  double reference_sum = 0.0;
  bool has_reference = false;

  for (std::size_t threads : thread_counts) {
    ThreadPool pool({.num_threads = threads});
    const ExecutionPolicy policy(pool, {.schedule = Schedule::dynamic, .grain = 64});

    parallel_for(policy, 0, n, [&](std::size_t i) {
      data[i] = static_cast<double>(i % 100) * 0.5;
    });

    const double sum = parallel_reduce(
        policy, 0, n, 0.0,
        [&](std::size_t b, std::size_t e, double acc) {
          for (std::size_t i = b; i < e; ++i) {
            acc += data[i];
          }
          return acc;
        },
        std::plus<>{});

    pool.wait_idle();

    if (!has_reference) {
      reference_sum = sum;
      has_reference = true;
    } else if (sum != reference_sum) {
      std::cerr << "Mismatch for threads=" << threads << ": got " << sum
                << ", expected " << reference_sum << '\n';
      return 1;
    }

    std::cout << "threads=" << threads << " sum=" << sum << '\n';
  }

  return 0;
}
