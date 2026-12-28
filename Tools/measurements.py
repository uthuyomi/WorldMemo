#!/usr/bin/env python3
"""Validate completed Field Lab bench folders. Export only counts, phases and measurements."""
import argparse
import csv
import json
import math
from pathlib import Path
from statistics import median

SIZES = (100, 1000, 10000)
PHASES = ("idle", "notebook", "markers")
TIMINGS = ("frame_mean_ms", "frame_p95_ms", "game_mean_ms", "gpu_mean_ms",
           "cpu_process_percent", "rss_mib", "private_mib")
STORAGE = ("mean_commit_ms", "mean_first32_ms", "mean_search_ms", "notebook_first_paint_ms")


def number(raw):
    value = float(raw)
    if not math.isfinite(value) or value <= 0:
        raise ValueError("absent or invalid counter")
    return value


def load(folder):
    with (folder/"timings.csv").open(encoding="utf-8-sig", newline="") as handle:
        table = list(csv.DictReader(handle))
    frames = {}
    for row in table:
        key = int(row["count"]), row["phase"]
        if key in frames or int(row["frames"])!=600:
            raise ValueError("duplicated phase or unexpected sample count")
        frames[key] = {k:number(row[k]) for k in TIMINGS}
    if set(frames) != {(n,phase) for n in SIZES for phase in PHASES}:
        raise ValueError("incomplete or unexpected frame table")
    text = (folder/"result.txt").read_text(encoding="utf-8-sig")
    if "PASS benchmark" not in text.splitlines() or any(s.startswith("FAIL ") for s in text.splitlines()):
        raise ValueError("benchmark did not complete")
    results = {n:{} for n in SIZES}
    for line in text.splitlines():
        if not line.startswith("n="):
            continue
        first, *pairs = line.split()
        n = int(first[2:])
        for item in pairs:
            name, value = item.split("=")
            if n not in results or name not in STORAGE or name in results[n]:
                raise ValueError("unexpected operation")
            results[n][name] = number(value)
    if any(set(results[n])!=set(STORAGE) for n in SIZES):
        raise ValueError("incomplete store measurements")
    return frames,results


def summarize(paths, destination=None):
    if not paths or len({p.resolve() for p in paths})!=len(paths):
        raise ValueError("choose separate sessions")
    trials=[load(path) for path in paths]
    frames, store = [], []
    for i,(times,operations) in enumerate(trials, 1):
        for n in SIZES:
            for phase in PHASES:
                frames.append(dict(run=i,count=n,phase=phase,frames=600,**times[n,phase]))
            store.append(dict(run=i,count=n,**operations[n]))
    if destination:
        destination.mkdir(parents=True,exist_ok=False)
        for name,rows in [("frames",frames),("operations",store)]:
            with (destination/(name+".csv")).open("x",encoding="ascii",newline="") as handle:
                writer=csv.DictWriter(handle, fieldnames=tuple(rows[0]),lineterminator="\n")
                writer.writeheader()
                writer.writerows(rows)
    results = {}
    for n in SIZES:
        result = {k:median(ops[n][k] for _,ops in trials) for k in STORAGE}
        for phase in PHASES:
            values = {k:median(t[n,phase][k] for t,_ in trials) for k in TIMINGS}
            values["paired_delta_ms"] = round(median(t[n,phase]["frame_mean_ms"]-t[n,"idle"]["frame_mean_ms"]
                                                     for t,_ in trials), 5)
            result[phase] = values
        results[n]=result
    return results


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("folders",nargs="+",type=Path,help="the bench subfolders of independent Lab sessions")
    parser.add_argument("--csv",type=Path,help="a fresh folder for per-run data")
    args = parser.parse_args()
    try:
        print(json.dumps(summarize(args.folders, args.csv), indent=2))
    except (ValueError, KeyError, TypeError, OSError, csv.Error) as err:
        parser.exit(1, "Review the test inputs and counters ("+type(err).__name__+").\n")
