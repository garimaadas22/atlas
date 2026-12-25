#!/usr/bin/env python3
"""Check the Chase-Lev deque in src/runtime/thread_pool.cpp with Relacy.

The class is copied from the real source, so the check follows the code. Only
the atomic types, the initial capacity and the slot initialisation change.
Each planted bug below is then checked as well: a checker that cannot find a
known bug proves little. See tests/model/README.md.

Usage: python tests/model/run_model_check.py --relacy DIR [--cxx g++] [--jobs N]
"""

import argparse
import os
import re
import subprocess
import sys
import tempfile
from concurrent.futures import ThreadPoolExecutor
from pathlib import Path

HERE = Path(__file__).resolve().parent
SOURCE = HERE.parents[1] / "src" / "runtime" / "thread_pool.cpp"
SCENARIOS = ["Last", "Grow", "Thieves", "Reuse"]
CONTEXT_BOUND = 3
RANDOM_RUNS = 200_000
MO = "std::memory_order_"
PUSH, POP, STEAL, GROW = "void push(", "void* pop(", "void* steal(", "Array* grow("

# name: (function, original text, replacement, whether Relacy must catch it)
PLANTED_BUGS = {
    "push_bottom_relaxed": (PUSH, f"bottom_.store(b + 1, {MO}release)", f"bottom_.store(b + 1, {MO}relaxed)", True),
    "pop_bottom_release": (POP, f"bottom_.store(b, {MO}seq_cst)", f"bottom_.store(b, {MO}release)", True),
    "pop_top_acquire": (POP, f"top_.load({MO}seq_cst)", f"top_.load({MO}acquire)", True),
    "pop_without_cas": (
        POP,
        f"top_.compare_exchange_strong(t, t + 1, {MO}seq_cst,\n"
        f"                                        {MO}relaxed)",
        f"(top_.store(t + 1, {MO}seq_cst), true)",
        True,
    ),
    "steal_bottom_relaxed": (STEAL, f"bottom_.load({MO}seq_cst)", f"bottom_.load({MO}relaxed)", True),
    "steal_bottom_acquire": (STEAL, f"bottom_.load({MO}seq_cst)", f"bottom_.load({MO}acquire)", True),
    "steal_array_relaxed": (STEAL, f"array_.load({MO}acquire)", f"array_.load({MO}relaxed)", True),
    "grow_array_relaxed": (GROW, f"array_.store(raw, {MO}release)", f"array_.store(raw, {MO}relaxed)", True),
    "grow_skips_first": (GROW, "i = t; i < b", "i = t + 1; i < b", True),
    # Not caught: reported so that the gap stays visible.
    "steal_top_relaxed": (STEAL, f"top_.load({MO}seq_cst)", f"top_.load({MO}relaxed)", False),
    "push_top_relaxed": (PUSH, f"top_.load({MO}acquire)", f"top_.load({MO}relaxed)", False),
}


def replace_once(text, old, new):
    if text.count(old) != 1:
        sys.exit(f"error: expected exactly one {old!r} in the deque; update {Path(__file__).name}")
    return text.replace(old, new)


def extract(bug=None):
    match = re.search(r"^class ChaseLevDeque \{.*?^\};$", SOURCE.read_text(encoding="utf-8"), re.S | re.M)
    if not match:
        sys.exit(f"error: class ChaseLevDeque not found in {SOURCE}")
    code = replace_once(match.group(0), "kInitialCapacity = 256", "kInitialCapacity = 2")
    # C++20 zero-initialises the slots; Relacy has to be told.
    code = replace_once(
        code,
        "static_cast<std::size_t>(cap))) {}",
        "static_cast<std::size_t>(cap))) {\n"
        f"      for (std::int64_t i = 0; i < cap; ++i) slots[i].store(nullptr, {MO}relaxed);\n    }}",
    )
    if bug:
        function, old, new, _ = PLANTED_BUGS[bug]
        start = code.index(function)
        end = code.index("\n  }\n", start)
        code = code[:start] + replace_once(code[start:end], old, new) + code[end:]
    return code.replace(MO, "rl::mo_").replace("std::atomic<", "rl::atomic<") + "\n"


def build(args, work, bug):
    name = bug or "atlas"
    inc = work / f"{name}.inc"
    exe = work / f"{name}.exe"
    inc.write_text(extract(bug), encoding="utf-8")
    # -fpermissive: Relacy casts a pointer to long, which is 32 bits on Windows.
    # _FORTIFY_SOURCE (on by default on Ubuntu) aborts on the longjmp calls that
    # Relacy uses to switch between its simulated threads.
    subprocess.run(
        [args.cxx, "-std=c++20", "-O2", "-w", "-fpermissive", "-U_FORTIFY_SOURCE",
         f'-DDEQUE_INC="{inc.as_posix()}"',
         f"-I{args.relacy}", str(HERE / "deque_model.cpp"), "-o", str(exe)],
        check=True,
    )
    return exe


def run(job):
    exe, scenario, mode, amount = job
    done = subprocess.run([str(exe), scenario, mode, str(amount)], capture_output=True, text=True, timeout=600)
    if done.returncode not in (0, 1) or not done.stdout.startswith(scenario):
        sys.exit(f"error: {exe.stem} {scenario} stopped with code {done.returncode}: {done.stderr}")
    return done.returncode == 0, done.stdout.strip()


def main():
    parser = argparse.ArgumentParser(description=__doc__.split("\n")[0])
    parser.add_argument("--relacy", required=True, type=Path, help="directory that contains relacy/relacy.hpp")
    parser.add_argument("--cxx", default="g++")
    parser.add_argument("--jobs", type=int, default=max(1, (os.cpu_count() or 2) // 2))
    args = parser.parse_args()
    if not (args.relacy / "relacy" / "relacy.hpp").is_file():
        parser.error(f"no relacy/relacy.hpp in {args.relacy}")

    failed = False
    with tempfile.TemporaryDirectory() as tmp, ThreadPoolExecutor(args.jobs) as pool:
        names = [None, *PLANTED_BUGS]
        exes = dict(zip(names, pool.map(lambda bug: build(args, Path(tmp), bug), names)))
        real_jobs = [(exes[None], s, *m) for s in SCENARIOS for m in (("bound", CONTEXT_BOUND), ("random", RANDOM_RUNS))]
        real = pool.map(run, real_jobs)
        planted = {
            bug: [pool.submit(run, (exes[bug], s, "random", RANDOM_RUNS)) for s in SCENARIOS] for bug in PLANTED_BUGS
        }
        print("Atlas deque")
        for ok, line in real:
            print(f"  {line}")
            failed |= not ok
        print("Planted bugs")
        for bug, runs in planted.items():
            found = [s for s, r in zip(SCENARIOS, runs) if not r.result()[0]]
            expected = PLANTED_BUGS[bug][3]
            note = "" if bool(found) == expected else "  <- UNEXPECTED"
            print(f"  {bug}: {'caught by ' + ', '.join(found) if found else 'not caught'}{note}")
            failed |= bool(found) != expected
    print("FAILED" if failed else "PASSED")
    return failed


if __name__ == "__main__":
    sys.exit(main())
