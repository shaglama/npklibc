"""Measure fresh processes for the static and dynamic startup benchmarks."""
import os
from statistics import median
from time import perf_counter_ns


def sample(path):
    # wait4 reports this child's user + system CPU. The parent stays out
    # of that measurement. Record wall time separately, including spawn.
    times = []
    for _ in range(31):
        start = perf_counter_ns()
        pid = os.posix_spawn(path, [str(path)], {"LC_ALL": "C"})
        _, status, usage = os.wait4(pid, 0)
        times.append(((usage.ru_utime + usage.ru_stime)*1e6, (perf_counter_ns()-start)/1000))
        if status:
            raise SystemExit(f"{path} failed with wait status {status}")
    return [round(median(group), 3) for group in zip(*times)]
