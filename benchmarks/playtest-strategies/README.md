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
- `rl-novelty` found more than `random` on the small map (79 of 80 against 72), and less on the large
  one (29 against 38). With 20 trials per bug, differences of a few trials can be chance.
- `ghost-wall`: both planners miss it when no whole grid cell fits through the hole. On the
  small map `rl-novelty` (20 of 20) and `random` (19 of 20) did best.
- `rl-goal` learned the small map in about 170,000 ticks. `objective` needs no training: 151 ticks.
  In 2,000,000 ticks no `rl-goal` learner solved the large map (0 of 4).
- After the key moved, trained learners did not recover in 300,000 ticks (0 of 10), in either
  order of the two maps (`learning.csv`, `learning-reversed.csv`), although each map alone can be
  learned from scratch. With 1,500,000 ticks per map, all 4 recovered after 400,000 to 700,000 (`learning-long.csv`).

## Next to the papers

The papers are reviewed in `docs/research/rl-testing-lit.md`
([PR #25](https://github.com/team1-sp/project/pull/25), sections 2 and 7); the paper numbers below
come from there. The trials give no clear winner between random play and RL, and neither do the papers.

| Question | These trials | Papers | Do they agree? |
| --- | --- | --- | --- |
| Does RL beat random play? | It depends on the map. Small: `rl-novelty` 79 of 80, `random` 72. Large: `rl-novelty` 29 of 80, `random` 38. In total 108 and 110 of 160. | No general winner. EA 2021: RL with curiosity clearly won. Microsoft 2022: random ended slightly ahead (about 92% to 85% of the target points) once both could restart from saved positions. | Yes: it depends on the setting. |
| Which reward? | New places found more than the goal: 108 against 82 of 160. | NetEase 2020: RL with curiosity found all 7 bugs, RL rewarded only for progress found 1, random found 2. | Yes on the reward. No on random, which kept up with curiosity here. |
| Does planning suit keys and doors? | For finishing, yes: `objective` reached the Objective in every bug-free trial, without training. For finding bugs, no: 14 of 160. | Utrecht 2022: an agent that planned which button opens which door solved all 8 levels. Random solved a level about half the time. | Yes for finishing. The paper does not test finding planted bugs this way. |
| What does RL cost? | About 170,000 ticks to learn the small map. After a level change, no learner recovered in 300,000. | EA 2021: 320 agents for about 24 hours on a large 3D map. | Both show a training cost. The numbers cannot be compared. |
| Does breaking rules on purpose help? | Yes: 135 of 160, on bugs that mostly fit the strategy. | The review proposes it (section 7.4) but cites no direct test of it. | Only these trials support it. |

**What this means for Aegis:** keep random exploration, add the rule-breaking strategy
([PR #564](https://github.com/team1-sp/project/pull/564) drafts the requirement), and leave RL as an
optional experiment, because of its training cost and not because it was shown to be worse. If RL is
tried, reward new places and not only the goal. No agent here could restart from a saved position,
which is where most of the gain in the Microsoft study came from, so that is worth testing first.

## Limits

- The same author chose the bugs and wrote `rulebreak`, which targets three of the four.
- Tabular Q-learning with little tuning says little about deep RL such as PPO.
- Two simple maps, one door each. A bug's place varies; its kind does not.
- `no-key-check` uses the same map in every trial, and `objective` and `rulebreak` hardly depend on
  the seed there, so their 20 trials are close to one trial repeated.

## Run it again

```
cmake -S benchmarks/playtest-strategies -B build/strategies -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build build/strategies --target strategy_trials rules_ok rules_no_key_check
cd benchmarks/playtest-strategies
python3 run_trials.py ../../build/strategies results   # about 30 minutes on 4 cores
python3 summarise.py results
```

`learning-reversed.csv` and `learning-long.csv` come from `strategy_trials ... --score N --then
SCENE` by hand: the first with the two small maps swapped, the second with 1,500,000 ticks per map.
