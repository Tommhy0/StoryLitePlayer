"""Recompute the published memory and cadence statistics with the Python standard library."""
from collections import defaultdict
from pathlib import Path
import csv
import math

HERE = Path(__file__).resolve().parent
MIB = 1 << 20


def rows(name):
    with (HERE / name).open(encoding="utf-8", newline="") as source:
        yield from csv.DictReader(source)


def memory():
    starts = {}
    samples = defaultdict(list)
    for row in rows("memory.csv"):
        key = row["build"], row["profile"]
        samples[key].append(tuple(int(row[k]) for k in ("ms", "peak_bytes", "working_bytes", "processes")))
    print("Build,profile,last_ms,peak_30s_MiB,peak_MiB,working_set_MiB,processes,elapsed_s")
    for job in rows("process.csv"):
        key = job["build"], job["profile"]
        data = samples[key]
        assert int(job["exit"]) == 0
        assert int(job["cpu_per_10000"]) == 625 and int(job["cap_bytes"]) == 1 << 30
        assert all(a[0] < b[0] and a[1] <= b[1] for a, b in zip(data, data[1:]))
        peak = int(job["peak_bytes"])
        assert data[-1][1] <= peak <= int(job["cap_bytes"])
        t, early, *_ = max(row for row in data if row[0] <= 30000)
        assert t > 29800
        starts[key] = early
        print(*key, t, round(early / MIB, 1), round(peak / MIB, 1),
              round(max(row[2] for row in data) / MIB, 1),
              max(row[3] for row in data), job["seconds"], sep=",")
    for p in ("standard", "light"):
        ratio = 1 - starts["cpp", p] / starts["web", p]
        print(f"30 s commit reduction ({p}): {ratio:.2%}")


def cpu():
    samples = defaultdict(list)
    for row in rows("cpu.csv"):
        key = row["build"], row["profile"]
        samples[key].append((float(row["elapsed_s"]), int(row["user_100ns"]),
                             int(row["kernel_100ns"]), float(row["peak_MiB"])))
    assert len(samples) == 4
    print("build,profile,elapsed_s,user_s,kernel_s,total_cpu_s,one_core_pct,peak_MiB")
    for key, data in samples.items():
        assert all(all(b[i] >= a[i] for i in range(4)) for a, b in zip(data, data[1:]))
        elapsed, user, kernel, peak = data[-1]
        assert abs(elapsed - 30) < .2
        total = (user + kernel) / 10_000_000
        print(*key, elapsed, user / 10_000_000, kernel / 10_000_000, total,
              round(total / elapsed * 100, 3), peak, sep=",")


def timing():
    stages = defaultdict(list)
    for row in rows("timing.csv"):
        key = row["event"], row["profile"], int(row["phase"])
        stages[key].append(int(row["time_us"]))
    print("event,profile,phase,intervals,per_second,P50_ms,P95_ms,P99_ms,max_ms,over_50ms,over_100ms")
    for key, ts in stages.items():
        gaps = sorted(b - a for a, b in zip(ts, ts[1:]))
        # The two transitions have too few observations for a rate estimate.
        if not gaps or key[2] in (10, 11):
            continue
        assert gaps[0] >= 0 and ts[-1] > ts[0]
        n = len(gaps)
        quantiles = [gaps[math.ceil(p * n) - 1] / 1000 for p in (.5, .95, .99, 1)]
        print(*key, n, round(n * 1_000_000 / (ts[-1] - ts[0]), 3),
              *quantiles, sum(t > 50000 for t in gaps), sum(t > 100000 for t in gaps), sep=",")
    for kind in ("standard", "light"):
        for phase in range(1, 10):
            assert len(stages["swap", kind, phase]) > 10
            assert len(stages["raf" if phase <= 2 else "paint", kind, phase]) > 10


if __name__ == "__main__":
    memory()
    cpu()
    timing()