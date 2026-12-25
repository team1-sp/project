"""Runs the comparison: run_trials.py BUILD_FOLDER RESULTS_FOLDER

Trials 100 to 119 are used: the strategies were debugged on trials 0 to 7 only.
"""
import subprocess
import sys
from concurrent.futures import ThreadPoolExecutor
from pathlib import Path

BUDGET, PER_RUN, TRIALS, WORKERS = 300_000, 10_000, range(100, 120), 4
STRATEGIES = ["random", "objective", "rulebreak", "rl-goal", "rl-novelty"]
HEADER = ("map,bug,strategy,trial,ticks,runs,found,bug_tick,objective_tick,"
          "runs_with_objective,cells,seconds\n")


def call(build, *args):
    return subprocess.run([str(build / "strategy_trials"), *map(str, args)],
                          check=True, capture_output=True, text=True).stdout


def main():
    here = Path(__file__).parent
    build, out = Path(sys.argv[1]), Path(sys.argv[2])
    scenes = build / "scenes"
    subprocess.run([sys.executable, here / "make_scenes.py", scenes, str(TRIALS.stop)], check=True)
    ok, broken = build / "rules_ok.so", build / "rules_no_key_check.so"
    jobs = []
    for level in ("small", "large"):
        for strategy in STRATEGIES:
            for t in TRIALS:
                tail = (strategy, t, BUDGET, PER_RUN)
                if t < 105:
                    jobs.append((level, "none", scenes / f"{level}_none.scene", ok, *tail))
                jobs.append((level, "no-key-check", scenes / f"{level}_none.scene", broken, *tail))
                for bug in ("gap-near", "gap-far", "ghost-wall"):
                    jobs.append((level, bug, scenes / f"{level}_{bug}_{t}.scene", ok, *tail))
    with ThreadPoolExecutor(WORKERS) as pool:
        with open(out / "trials.csv", "w") as f:
            f.write(HEADER)
            for job, line in zip(jobs, pool.map(lambda j: call(build, *j[2:]), jobs)):
                f.write(f"{job[0]},{job[1]},{line}")
                f.flush()
        # How long the goal-seeking learner needs, and what a level change does to it.
        learn = [(level, s, budget, every)
                 for level, budget, every, seeds in (("small", 300_000, 10_000, range(1, 11)),
                                                     ("large", 2_000_000, 100_000, range(1, 5)))
                 for s in seeds]
        with open(out / "learning.csv", "w") as f:
            f.write("map,strategy,seed,scene,trained_ticks,reached,ticks\n")
            for (level, *_), text in zip(learn, pool.map(lambda j: call(
                    build, scenes / f"{j[0]}_none.scene", ok, "rl-goal", j[1], j[2], PER_RUN,
                    "--score", j[3], "--then", scenes / f"{j[0]}_key-moved.scene"), learn)):
                for line in text.splitlines():
                    f.write(f"{level},{line.replace(str(scenes) + '/', '')}\n")


main()
