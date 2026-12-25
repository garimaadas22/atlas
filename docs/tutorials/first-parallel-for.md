# Your first `parallel_for`

This tutorial walks through a small C++ program using Atlas to:

1. Create a `ThreadPool`.
2. Fill a `std::vector` in parallel with `parallel_for`.
3. Compute a reduction with `parallel_reduce` and verify the result across thread counts.

Example source: `examples/runtime/first_parallel_for.cpp`.

## 1. Create a `ThreadPool`

```cpp
#include <atlas/runtime.hpp>

using namespace atlas::runtime;

ThreadPool pool({.num_threads = 4});
