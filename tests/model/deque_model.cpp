// Model of the work-stealing deque for the Relacy checker. NOT part of the
// normal build: see tests/model/README.md and run_model_check.py, which
// extracts the real ChaseLevDeque from src/runtime/thread_pool.cpp.
//
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <iostream>
#include <memory>
#include <relacy/relacy.hpp>
#include <vector>
struct Item {
  rl::var<int> value;
  int id;
  int taken;
};
struct Task {
  Item* p;
};
namespace detail {
struct TaskAccess {
  static void* release(Task& t) {
    void* p = t.p;
    t.p = nullptr;
    return p;
  }
  static Task adopt(void* p) { return Task{static_cast<Item*>(p)}; }
};
}  // namespace detail
constexpr std::size_t cache_line_size = 64;
#include DEQUE_INC

template <class S, int Threads, int Items>
struct Base : rl::test_suite<S, Threads> {
  std::unique_ptr<ChaseLevDeque> d;
  Item items[Items];
  void before() {
    d = std::make_unique<ChaseLevDeque>();
    for (int i = 0; i < Items; ++i) {
      items[i].id = i;
      items[i].taken = 0;
    }
  }
  void push(int i) {
    items[i].value($) = 100 + i;
    Task t{&items[i]};
    d->push(t);
  }
  void take(void* p) {
    if (!p)
      return;
    Item* it = static_cast<Item*>(p);
    RL_ASSERT(it->value($) == 100 + it->id);
    RL_ASSERT(++it->taken == 1);
  }
  void after() {
    while (void* p = d->pop())
      take(p);
    for (auto& i : items)
      RL_ASSERT(i.taken == 1);
    d.reset();
  }
};
// Owner and one thief race for the last elements.
struct Last : Base<Last, 2, 2> {
  void thread(unsigned i) {
    if (i == 0) {
      push(0);
      push(1);
      take(d->pop());
      take(d->pop());
    } else {
      take(d->steal());
      take(d->steal());
    }
  }
};
// The array grows (2 -> 4) while a thief is active.
struct Grow : Base<Grow, 2, 3> {
  void thread(unsigned i) {
    if (i == 0) {
      push(0);
      push(1);
      push(2);
      take(d->pop());
    } else {
      take(d->steal());
      take(d->steal());
    }
  }
};
// Two thieves and the owner compete.
struct Thieves : Base<Thieves, 3, 2> {
  void thread(unsigned i) {
    if (i == 0) {
      push(0);
      push(1);
      take(d->pop());
    } else
      take(d->steal());
  }
};
// A slot is reused after pops, without growth.
struct Reuse : Base<Reuse, 2, 3> {
  void thread(unsigned i) {
    if (i == 0) {
      push(0);
      push(1);
      take(d->pop());
      push(2);
      take(d->pop());
    } else {
      take(d->steal());
      take(d->steal());
    }
  }
};
template <class T>
bool run(const char* n, const char* mode, unsigned long long k) {
  rl::test_params p;
  // Not a string stream: Relacy replaces operator new, so a buffer that grows
  // during the simulation cannot be freed after it. Set TRACE to see the trace.
  std::ostream silent(nullptr);
  std::ostream& os = getenv("TRACE") ? std::cout : silent;
  p.output_stream = &os;
  p.progress_stream = &os;
  if (!strcmp(mode, "full"))
    p.search_type = rl::sched_full;
  else if (!strcmp(mode, "bound")) {
    p.search_type = rl::sched_bound;
    p.context_bound = (unsigned)k;
  } else {
    p.search_type = rl::sched_random;
    p.iteration_count = k;
  }
  bool ok = rl::simulate<T>(p);
  printf("%s %s %s: %s executions=%llu\n", n, mode, k ? std::to_string(k).c_str() : "",
         ok ? "ok" : rl::test_result_str(p.test_result), (unsigned long long)p.stop_iteration);
  return ok;
}
int main(int c, char** v) {
  std::string s = v[1];
  const char* m = v[2];
  unsigned long long k = c > 3 ? strtoull(v[3], 0, 10) : 0;
  if (s == "Last")
    return !run<Last>("Last", m, k);
  if (s == "Grow")
    return !run<Grow>("Grow", m, k);
  if (s == "Thieves")
    return !run<Thieves>("Thieves", m, k);
  return !run<Reuse>("Reuse", m, k);
}
