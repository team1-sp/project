Trials that found the planted bug, and the (upper) median ticks until then (a trial without
the bug counts as more than 300000).

| Map | Bug | random | objective | rulebreak | rl-goal | rl-novelty |
| --- | --- | ---: | ---: | ---: | ---: | ---: |
| small | no-key-check | 20/20, 590 | 0/20, never | 20/20, 34 | 20/20, 1,477 | 20/20, 1,333 |
| small | gap-near | 20/20, 7,049 | 0/20, never | 20/20, 341 | 20/20, 5,862 | 20/20, 5,268 |
| small | gap-far | 13/20, 218,817 | 0/20, never | 19/20, 1,309 | 5/20, >300,000 | 19/20, 94,615 |
| small | ghost-wall | 19/20, 45,953 | 4/20, >300,000 | 4/20, >300,000 | 17/20, 36,456 | 20/20, 21,531 |
| large | no-key-check | 20/20, 38,666 | 0/20, never | 20/20, 370 | 8/20, >300,000 | 15/20, 177,519 |
| large | gap-near | 15/20, 104,274 | 0/20, never | 20/20, 2,159 | 12/20, 139,228 | 13/20, 88,700 |
| large | gap-far | 0/20, never | 0/20, never | 20/20, 5,425 | 0/20, never | 0/20, never |
| large | ghost-wall | 3/20, >300,000 | 10/20, >300,000 | 12/20, 6,246 | 0/20, never | 1/20, >300,000 |

Without a planted bug (300,000 ticks per trial): false alarms, median 1 m cells
visited, median ticks to the first Objective, ticks per second.

small random      alarms 0/5  cells    73  objective in 5/5 trials, median 3244  ticks/s 41,265
small objective   alarms 0/5  cells    13  objective in 5/5 trials, median 151  ticks/s 36,058
small rulebreak   alarms 0/5  cells    47  objective in 5/5 trials, median 1536  ticks/s 46,948
small rl-goal     alarms 0/5  cells    64  objective in 5/5 trials, median 23651  ticks/s 38,511
small rl-novelty  alarms 0/5  cells    72  objective in 5/5 trials, median 9521  ticks/s 44,183
large random      alarms 0/5  cells   506  objective in 0/5 trials, median -  ticks/s 27,372
large objective   alarms 0/5  cells    79  objective in 5/5 trials, median 1119  ticks/s 25,751
large rulebreak   alarms 0/5  cells   249  objective in 5/5 trials, median 5846  ticks/s 26,155
large rl-goal     alarms 0/5  cells   441  objective in 0/5 trials, median -  ticks/s 30,120
large rl-novelty  alarms 0/5  cells   484  objective in 0/5 trials, median -  ticks/s 30,000

The trained rl-goal agent playing without exploration: learners that reach the
Objective, by training ticks. key-moved continues with what was learned on none.

small_none.scene                 0  4/10  median run 5782.0
small_none.scene            10,000  1/10  median run 1452
small_none.scene            20,000  0/10  median run -
small_none.scene            30,000  0/10  median run -
small_none.scene            40,000  0/10  median run -
small_none.scene            50,000  0/10  median run -
small_none.scene            60,000  0/10  median run -
small_none.scene            70,000  0/10  median run -
small_none.scene            80,000  0/10  median run -
small_none.scene            90,000  0/10  median run -
small_none.scene           100,000  0/10  median run -
small_none.scene           110,000  0/10  median run -
small_none.scene           120,000  0/10  median run -
small_none.scene           130,000  4/10  median run 162.0
small_none.scene           140,000  5/10  median run 162
small_none.scene           150,000  6/10  median run 162.0
small_none.scene           160,000  9/10  median run 162
small_none.scene           170,000  10/10  median run 162.0
small_none.scene           180,000  10/10  median run 162.0
small_none.scene           190,000  10/10  median run 162.0
small_none.scene           200,000  10/10  median run 162.0
small_none.scene           210,000  10/10  median run 162.0
small_none.scene           220,000  10/10  median run 162.0
small_none.scene           230,000  10/10  median run 162.0
small_none.scene           240,000  9/10  median run 162
small_none.scene           250,000  9/10  median run 162
small_none.scene           260,000  9/10  median run 162
small_none.scene           270,000  8/10  median run 162.0
small_none.scene           280,000  9/10  median run 162
small_none.scene           290,000  9/10  median run 162
small_none.scene           300,000  9/10  median run 162
small_key-moved.scene            0  0/10  median run -
small_key-moved.scene       10,000  0/10  median run -
small_key-moved.scene       20,000  0/10  median run -
small_key-moved.scene       30,000  0/10  median run -
small_key-moved.scene       40,000  0/10  median run -
small_key-moved.scene       50,000  0/10  median run -
small_key-moved.scene       60,000  0/10  median run -
small_key-moved.scene       70,000  0/10  median run -
small_key-moved.scene       80,000  0/10  median run -
small_key-moved.scene       90,000  0/10  median run -
small_key-moved.scene      100,000  0/10  median run -
small_key-moved.scene      110,000  0/10  median run -
small_key-moved.scene      120,000  0/10  median run -
small_key-moved.scene      130,000  0/10  median run -
small_key-moved.scene      140,000  0/10  median run -
small_key-moved.scene      150,000  0/10  median run -
small_key-moved.scene      160,000  0/10  median run -
small_key-moved.scene      170,000  0/10  median run -
small_key-moved.scene      180,000  0/10  median run -
small_key-moved.scene      190,000  0/10  median run -
small_key-moved.scene      200,000  0/10  median run -
small_key-moved.scene      210,000  0/10  median run -
small_key-moved.scene      220,000  0/10  median run -
small_key-moved.scene      230,000  0/10  median run -
small_key-moved.scene      240,000  0/10  median run -
small_key-moved.scene      250,000  0/10  median run -
small_key-moved.scene      260,000  0/10  median run -
small_key-moved.scene      270,000  0/10  median run -
small_key-moved.scene      280,000  0/10  median run -
small_key-moved.scene      290,000  0/10  median run -
small_key-moved.scene      300,000  0/10  median run -
large_none.scene                 0  0/4  median run -
large_none.scene           100,000  0/4  median run -
large_none.scene           200,000  0/4  median run -
large_none.scene           300,000  0/4  median run -
large_none.scene           400,000  0/4  median run -
large_none.scene           500,000  0/4  median run -
large_none.scene           600,000  0/4  median run -
large_none.scene           700,000  0/4  median run -
large_none.scene           800,000  0/4  median run -
large_none.scene           900,000  0/4  median run -
large_none.scene         1,000,000  0/4  median run -
large_none.scene         1,100,000  0/4  median run -
large_none.scene         1,200,000  0/4  median run -
large_none.scene         1,300,000  0/4  median run -
large_none.scene         1,400,000  0/4  median run -
large_none.scene         1,500,000  0/4  median run -
large_none.scene         1,600,000  0/4  median run -
large_none.scene         1,700,000  0/4  median run -
large_none.scene         1,800,000  0/4  median run -
large_none.scene         1,900,000  0/4  median run -
large_none.scene         2,000,000  0/4  median run -
large_key-moved.scene            0  0/4  median run -
large_key-moved.scene      100,000  0/4  median run -
large_key-moved.scene      200,000  0/4  median run -
large_key-moved.scene      300,000  0/4  median run -
large_key-moved.scene      400,000  0/4  median run -
large_key-moved.scene      500,000  0/4  median run -
large_key-moved.scene      600,000  0/4  median run -
large_key-moved.scene      700,000  0/4  median run -
large_key-moved.scene      800,000  0/4  median run -
large_key-moved.scene      900,000  0/4  median run -
large_key-moved.scene    1,000,000  0/4  median run -
large_key-moved.scene    1,100,000  0/4  median run -
large_key-moved.scene    1,200,000  0/4  median run -
large_key-moved.scene    1,300,000  0/4  median run -
large_key-moved.scene    1,400,000  0/4  median run -
large_key-moved.scene    1,500,000  0/4  median run -
large_key-moved.scene    1,600,000  0/4  median run -
large_key-moved.scene    1,700,000  0/4  median run -
large_key-moved.scene    1,800,000  0/4  median run -
large_key-moved.scene    1,900,000  0/4  median run -
large_key-moved.scene    2,000,000  0/4  median run -
