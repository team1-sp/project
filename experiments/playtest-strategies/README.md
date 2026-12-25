# Playtest strategies: a preliminary comparison

Research code and results of 2026-12-25, not part of the product or its build. Question: how do the
Playtest Agent's two strategies compare with a rule-breaking one and with simple reinforcement
learning (RL) at triggering bugs? Based on the open PR #551 (`8d236a5`).

## Setup

- **Game:** the real Engine and Box2D, headless, with the key-and-door test rules.
- **Maps:** small (10 x 8 m, two rooms) and large (32 x 21 m, several rooms). Each has one key, one
  locked door and one Objective.
- **Agents:** `random` and `objective` are the product's strategies, unchanged. `rulebreak` is
  experimental: it tries the door without the key, slides along every map edge pushing outward, then
  goes for the Objective. `rl-goal` and `rl-novelty` are tabular Q-learning (state: 0.5 m cell, key
  held, door open; one decision per 6 ticks), rewarded for the Objective, or for rarely visited states.
- **Planted bugs:** `no-key-check` (the door opens without the key), `gap-near` and `gap-far` (a
  1.5 m hole in the outer wall before or behind the door), `ghost-wall` (1.5 m of inner wall is a
  sensor by mistake).
- **Detection:** the Engine's out-of-bounds check for the gaps. The other two are found by checks in
  `strategy_trials.cpp`: Unlocked without the item, and Objective reached with the door locked.
- **Trial:** one agent, one map, one bug, until the bug is found or 300,000 ticks. A run ends at the
  Objective or after 10,000 ticks. RL starts untrained, and its training counts. 20 trials per
  combination; wall bugs are at a new random place in each, the same for all agents. The
  strategies were debugged on other trials (0 to 7; the runs use 100 to 119).

## Results

[results/summary.md](results/summary.md) has all tables. In short:

- `rulebreak` found the bug in 135 of 160 trials, `random` in 110, `rl-novelty` in 108, `rl-goal` in
  82 and `objective` in 14. No agent raised a false alarm in its 10 bug-free trials.
- `gap-far` on the large map was found only by `rulebreak` (20 of 20).
- `rl-novelty` beat `random` at the harder bugs of the small map, but not on the large map.
- `ghost-wall`: both planners miss it when no whole grid cell fits through the hole. On the
  small map `rl-novelty` (20 of 20) and `random` (19 of 20) did best.
- `rl-goal` learned the small map in about 170,000 ticks. `objective` needs no training: 151 ticks.
  In 2,000,000 ticks no `rl-goal` learner solved the large map (0 of 4).
- After the key moved, trained learners did not recover in 300,000 ticks (0 of 10), in either
  order of the two maps (`learning.csv`, `learning-reversed.csv`), although each map alone can be
  learned from scratch. With 1,500,000 ticks per map, all 4 recovered after 400,000 to 700,000 (`learning-long.csv`).

## Limits

- The same author chose the bugs and wrote `rulebreak`, which targets three of the four.
- Tabular Q-learning with little tuning says little about deep RL such as PPO.
- Two simple maps, one door each. A bug's place varies; its kind does not.
- `no-key-check` uses the same map in every trial, and `objective` and `rulebreak` hardly depend on
  the seed there, so their 20 trials are close to one trial repeated.

## Run it again

```
cmake -S experiments/playtest-strategies -B build/strategies -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build build/strategies --target strategy_trials rules_ok rules_no_key_check
cd experiments/playtest-strategies
python3 run_trials.py ../../build/strategies results   # about 30 minutes on 4 cores
python3 summarise.py results
```

`learning-reversed.csv` and `learning-long.csv` come from `strategy_trials ... --score N --then
SCENE` by hand: the first with the two small maps swapped, the second with 1,500,000 ticks per map.
