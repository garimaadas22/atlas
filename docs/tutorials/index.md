# Tutorials

Each tutorial is built around a runnable example in `examples/`. Every example is compiled and executed by `ctest`, so the code shown here is checked on every build.

| Tutorial | Example program |
|---|---|
| [Runtime: tasks, loops, task graphs](runtime.md) | `examples/runtime/parallel_loops.cpp`, `task_graph_pipeline.cpp` |
| [Memory: pools, arenas, tracking](memory.md) | `examples/runtime/memory_pools.cpp` |
| [Numerical computing](numerical.md) | `examples/numerical/poisson_cg.cpp`, `dense_gemm.cpp` |
| [Graph computing](graph.md) | `examples/graph/graph_analytics.cpp` |
| [Profiling](profiling.md) | `examples/advanced/profiled_pipeline.cpp` |
| [Benchmarking with AtlasBench](benchmarking.md) | `atlas-bench` |

| [Your first `parallel_for`](first-parallel-for.md) | `examples/runtime/first_parallel_for.cpp` |

Include everything with `#include <atlas/atlas.hpp>`, or individual modules (`<atlas/runtime.hpp>`, `<atlas/compute.hpp>`, ...).
