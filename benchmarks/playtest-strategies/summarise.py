"""Prints the result tables of a results folder: summarise.py RESULTS_FOLDER"""
import csv
import statistics
import sys
from collections import defaultdict
from pathlib import Path

BUDGET = 300_000
STRATEGIES = ["random", "objective", "rulebreak", "rl-goal", "rl-novelty"]


def main():
    folder = Path(sys.argv[1])
    groups = defaultdict(list)
    for row in csv.DictReader(open(folder / "trials.csv")):
        groups[row["map"], row["bug"], row["strategy"]].append(row)
    print("Trials that found the planted bug, and the (upper) median ticks until then (a trial without")
    print(f"the bug counts as more than {BUDGET}).\n")
    print("| Map | Bug | " + " | ".join(STRATEGIES) + " |")
    print("| --- | --- |" + " ---: |" * len(STRATEGIES))
    for level in ("small", "large"):
        for bug in ("no-key-check", "gap-near", "gap-far", "ghost-wall"):
            cells = []
            for s in STRATEGIES:
                rows = groups[level, bug, s]
                ticks = [int(r["bug_tick"]) if r["found"] != "none" else BUDGET + 1 for r in rows]
                hits = sum(r["found"] != "none" for r in rows)
                middle = statistics.median_high(ticks) if ticks else 0
                text = "never" if not hits else (
                    f">{BUDGET:,}" if middle > BUDGET else f"{middle:,.0f}")
                cells.append(f"{hits}/{len(rows)}, {text}")
            print(f"| {level} | {bug} | " + " | ".join(cells) + " |")
    print("\nWithout a planted bug (300,000 ticks per trial): false alarms, median 1 m cells")
    print("visited, median ticks to the first Objective, ticks per second.\n")
    for level in ("small", "large"):
        for s in STRATEGIES:
            rows = groups[level, "none", s]
            first = [int(r["objective_tick"]) for r in rows if int(r["objective_tick"]) >= 0]
            print(f"{level:6}{s:11} alarms {sum(r['found'] != 'none' for r in rows)}/{len(rows)}"
                  f"  cells {statistics.median(int(r['cells']) for r in rows):5.0f}"
                  f"  objective in {len(first)}/{len(rows)} trials"
                  f", median {statistics.median(first) if first else '-'}"
                  f"  ticks/s {statistics.median(int(r['ticks']) / float(r['seconds']) for r in rows):,.0f}")
    if not (folder / "learning.csv").exists():
        return
    print("\nThe trained rl-goal agent playing without exploration: learners that reach the")
    print("Objective, by training ticks. key-moved continues with what was learned on none.\n")
    learned = defaultdict(list)
    for row in csv.DictReader(open(folder / "learning.csv")):
        learned[row["map"], row["scene"], int(row["trained_ticks"]) // 10_000 * 10_000].append(row)
    for key, rows in learned.items():
        good = [int(r["ticks"]) for r in rows if r["reached"] == "1"]
        print(f"{key[1]:24} {key[2]:>9,}  {len(good)}/{len(rows)}"
              f"  median run {statistics.median(good) if good else '-'}")


main()
