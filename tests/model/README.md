# Model check of the work-stealing deque

`run_model_check.py` checks the Chase–Lev deque in `src/runtime/thread_pool.cpp` with [Relacy](https://github.com/dvyukov/relacy), a checker that simulates threads and the C++ memory model. Unlike a stress test, it chooses the thread schedule and decides which earlier value a weakly ordered load may return.

The script copies the class out of the real source file, so the check follows the code. It changes three things: the atomic types become Relacy's, the initial capacity drops from 256 to 2 so that growth is reachable, and the slots are set to null explicitly.

```sh
git clone https://github.com/dvyukov/relacy
git -C relacy checkout 8fa4178d8c1c4106cd941d17da1e26b2cc9e377b
python tests/model/run_model_check.py --relacy relacy
```

It takes under a minute on a 16-thread laptop. It needs Python 3 and GCC, and it is not part of the normal test run.

## What is checked

Every item must be taken exactly once, by the owner or by a thief, and its contents must be visible to whoever takes it.

| Scenario | Threads | What happens |
|---|---|---|
| Last | 2 | Owner pushes 2 and pops 2; a thief steals twice |
| Grow | 2 | Owner pushes 3, so the array grows; a thief steals twice |
| Thieves | 3 | Owner pushes 2 and pops 1; two thieves steal once each |
| Reuse | 2 | Owner pushes and pops so that a slot is used again |

Each scenario runs twice: a systematic search of all executions with at most 3 forced context switches, and 200,000 random executions with no such limit.

The script then plants 11 bugs, one at a time, and checks that the expected ones are caught.

## Limits

- This is evidence, not a proof. The scenarios are small, and executions that need more than 3 forced switches are only sampled.
- Two weakened orderings are **not** caught: a relaxed load of `top_` in `steal()` and in `push()`. Either this checker cannot show the failure or these scenarios do not reach it. Do not read the result as permission to weaken them.
- Relacy runs an execution as one sequence of steps, so it cannot produce every behaviour that the C++ memory model allows.
- Only the deque is covered. The sleep and wake-up protocol, the inbox, `TaskGroup` and `TaskGraph` are not.
