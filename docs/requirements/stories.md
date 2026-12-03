# User Story Index

One row per user story, in the order of the epic files (DEC-195.1). It holds what the SRS files do not: the story points (SRS A Section 10.2), the milestone a planned story is in, and the GitHub issue that tracks it. `tools/sync_stories.py` reads this table and the epic files and keeps the issues and the Projects board's items in step (see [README](README.md#user-stories-and-github)).

| Column | Holds |
| --- | --- |
| Story | The story id, the same as its `## US-<n>.<k>` heading. Renumbered with the headings. |
| Points | Story points, a whole number. |
| Milestone | The GitHub milestone of a planned story, or `—` for a later story. |
| Issue | The story's issue as `#<number>`, `new` to let the sync create it, or `—` when it has none. |
| Requirements | `all`, or the ids the issue covers when it covers only part of the story (the issue title then says "(in part)"). |

A later story (no issue) is a checklist line in its epic issue's "Later stories". To plan one, give it a milestone and `new`; the sync after the merge creates the issue under its epic and prints its number, which the next change records here.

| Story | Points | Milestone | Issue | Requirements |
| --- | --- | --- | --- | --- |
| US-1.1 | 3 | Increment 1 | #41 | all |
| US-1.2 | 3 | Increment 1 | #42 | all |
| US-1.3 | 2 | Increment 1 | #43 | all |
| US-1.4 | 2 | Increment 1 | #44 | all |
| US-1.5 | 2 | — | — | all |
| US-2.1 | 5 | Increment 1 | #46 | all |
| US-2.2 | 5 | Increment 1 | #47 | all |
| US-2.3 | 5 | Increment 1 | #48 | all |
| US-2.4 | 3 | Increment 1 | #49 | all |
| US-2.5 | 5 | — | — | all |
| US-2.6 | 8 | — | — | all |
| US-2.7 | 5 | Increment 1 | new | all |
| US-2.8 | 5 | Increment 1 | #50 | all |
| US-2.9 | 5 | — | — | all |
| US-2.10 | 5 | — | — | all |
| US-2.11 | 5 | Increment 1 | new | all |
| US-2.12 | 5 | Increment 1 | #51 | all |
| US-2.13 | 2 | Increment 1 | new | all |
| US-2.14 | 5 | — | — | all |
| US-2.15 | 5 | — | — | all |
| US-2.16 | 1 | — | — | all |
| US-2.17 | 2 | — | — | all |
| US-2.18 | 3 | — | — | all |
| US-2.19 | 5 | — | — | all |
| US-2.20 | 5 | — | — | all |
| US-2.21 | 1 | — | — | all |
| US-2.22 | 3 | — | — | all |
| US-2.23 | 3 | — | — | all |
| US-2.24 | 5 | — | — | all |
| US-2.25 | 3 | — | — | all |
| US-2.26 | 2 | — | — | all |
| US-2.27 | 1 | — | — | all |
| US-2.28 | 1 | — | — | all |
| US-2.29 | 2 | — | — | all |
| US-2.30 | 1 | — | — | all |
| US-2.31 | 2 | — | — | all |
| US-2.32 | 1 | — | — | all |
| US-2.33 | 1 | — | — | all |
| US-2.34 | 1 | — | — | all |
| US-2.35 | 1 | — | — | all |
| US-3.1 | 8 | Increment 1 | #53 | all |
| US-3.2 | 5 | Increment 1 | #54 | all |
| US-3.3 | 3 | Increment 1 | #55 | all |
| US-3.4 | 5 | Increment 1 | #56 | all |
| US-3.5 | 2 | — | — | all |
| US-3.6 | 5 | — | — | all |
| US-3.7 | 5 | — | — | all |
| US-3.8 | 3 | — | — | all |
| US-3.9 | 1 | — | — | all |
| US-3.10 | 2 | — | — | all |
| US-3.11 | 1 | — | — | all |
| US-3.12 | 3 | — | — | all |
| US-3.13 | 2 | — | — | all |
| US-3.14 | 1 | — | — | all |
| US-3.15 | 1 | — | — | all |
| US-3.16 | 1 | — | — | all |
| US-3.17 | 2 | — | — | all |
| US-3.18 | 2 | — | — | all |
| US-3.19 | 1 | — | — | all |
| US-3.20 | 1 | — | — | all |
| US-4.1 | 3 | Increment 1 | #58 | all |
| US-4.2 | 3 | Increment 1 | #59 | all |
| US-4.3 | 3 | — | — | all |
| US-4.4 | 3 | — | — | all |
| US-4.5 | 2 | — | — | all |
| US-4.6 | 1 | — | — | all |
| US-4.7 | 1 | — | — | all |
| US-5.1 | 3 | Increment 1 | #61 | all |
| US-5.2 | 2 | — | — | all |
| US-5.3 | 2 | — | — | all |
| US-5.4 | 3 | — | — | all |
| US-5.5 | 3 | — | — | all |
| US-5.6 | 2 | — | — | all |
| US-5.7 | 1 | — | — | all |
| US-5.8 | 1 | — | — | all |
| US-5.9 | 1 | — | — | all |
| US-6.1 | 2 | Increment 1 | #63 | all |
| US-6.2 | 2 | Increment 1 | #64 | all |
| US-6.3 | 2 | Increment 1 | #65 | all |
| US-6.4 | 1 | — | — | all |
| US-7.1 | 5 | — | — | all |
| US-7.2 | 5 | — | — | all |
| US-7.3 | 2 | — | — | all |
| US-7.4 | 3 | — | — | all |
| US-7.5 | 5 | — | — | all |
| US-7.6 | 2 | — | — | all |
| US-7.7 | 2 | — | — | all |
| US-7.8 | 1 | — | — | all |
| US-7.9 | 2 | — | — | all |
| US-7.10 | 1 | — | — | all |
| US-7.11 | 1 | — | — | all |
| US-7.12 | 1 | — | — | all |
| US-7.13 | 1 | — | — | all |
| US-8.1 | 5 | — | — | all |
| US-8.2 | 5 | — | — | all |
| US-8.3 | 5 | — | — | all |
| US-8.4 | 2 | — | — | all |
| US-8.5 | 3 | — | — | all |
| US-8.6 | 1 | — | — | all |
| US-8.7 | 1 | — | — | all |
| US-8.8 | 2 | — | — | all |
| US-8.9 | 1 | — | — | all |
| US-8.10 | 1 | — | — | all |
| US-8.11 | 1 | — | — | all |
| US-8.12 | 1 | — | — | all |
| US-9.1 | 3 | — | — | all |
| US-9.2 | 8 | — | — | all |
| US-9.3 | 5 | — | — | all |
| US-9.4 | 5 | — | — | all |
| US-9.5 | 3 | — | — | all |
| US-9.6 | 3 | — | — | all |
| US-9.7 | 5 | — | — | all |
| US-9.8 | 3 | — | — | all |
| US-9.9 | 2 | — | — | all |
| US-9.10 | 1 | — | — | all |
| US-9.11 | 1 | — | — | all |
| US-9.12 | 2 | — | — | all |
| US-9.13 | 1 | — | — | all |
| US-9.14 | 2 | — | — | all |
| US-9.15 | 1 | — | — | all |
| US-9.16 | 1 | — | — | all |
| US-9.17 | 1 | — | — | all |
| US-9.18 | 1 | — | — | all |
| US-9.19 | 1 | — | — | all |
| US-10.1 | 5 | — | — | all |
| US-10.2 | 2 | — | — | all |
| US-10.3 | 3 | — | — | all |
| US-10.4 | 1 | — | — | all |
| US-11.1 | 5 | Increment 1 | #71 | all |
| US-11.2 | 3 | Increment 1 | #72 | all |
| US-12.1 | 1 | — | — | all |
| US-12.2 | 2 | Increment 1 | #74 | all |
| US-12.3 | 2 | — | — | all |
| US-12.4 | 1 | — | — | all |
| US-12.5 | 3 | — | — | all |
| US-12.6 | 2 | — | — | all |
| US-12.7 | 1 | — | — | all |
| US-13.1 | 2 | — | — | all |
| US-13.2 | 5 | — | — | all |
| US-13.3 | 2 | — | — | all |
| US-13.4 | 5 | — | — | all |
| US-13.5 | 1 | — | — | all |
| US-13.6 | 5 | — | — | all |
| US-13.7 | 5 | — | — | all |
| US-13.8 | 5 | — | — | all |
| US-13.9 | 1 | — | — | all |
| US-13.10 | 1 | — | — | all |
| US-13.11 | 1 | — | — | all |
| US-13.12 | 1 | — | — | all |
| US-13.13 | 1 | — | — | all |
| US-14.1 | 2 | Increment 1 | #77 | all |
| US-14.2 | 2 | Increment 1 | #78 | all |
| US-14.3 | 3 | — | — | all |
| US-14.4 | 3 | — | — | all |
| US-14.5 | 2 | — | — | all |
| US-14.6 | 2 | — | — | all |
| US-14.7 | 2 | Increment 1 | new | all |
| US-15.1 | 3 | Increment 1 | #80 | all |
| US-15.2 | 2 | Increment 1 | #125 | srs.fr.15.13, srs.fr.15.14 |
| US-15.3 | 2 | — | — | all |
| US-15.4 | 1 | — | — | all |
| US-15.5 | 1 | — | — | all |
| US-15.6 | 1 | — | — | all |
| US-15.7 | 1 | — | — | all |
| US-15.8 | 1 | — | — | all |
| US-16.1 | 2 | Increment 1 | #82 | all |
| US-16.2 | 2 | — | — | all |
| US-16.3 | 3 | — | — | all |
| US-16.4 | 1 | — | — | all |
| US-16.5 | 1 | — | — | all |
| US-17.1 | 3 | Increment 1 | #84 | all |
| US-17.2 | 3 | Increment 1 | #85 | all |
| US-17.3 | 2 | — | — | all |
| US-17.4 | 2 | Increment 1 | new | all |
| US-17.5 | 1 | — | — | all |
| US-17.6 | 1 | — | — | all |
| US-18.1 | 3 | Increment 1 | #87 | all |
| US-18.2 | 2 | Increment 1 | #88 | all |
| US-18.3 | 2 | — | — | all |
| US-18.4 | 3 | Increment 1 | #89 | all |
| US-18.5 | 5 | — | — | all |
| US-18.6 | 2 | — | — | all |
| US-19.1 | 2 | Increment 1 | #91 | all |
| US-19.2 | 2 | Increment 1 | #92 | all |
| US-19.3 | 1 | — | — | all |
| US-19.4 | 3 | — | — | all |
| US-20.1 | 3 | Increment 1 | #94 | all |
| US-21.1 | 3 | Increment 1 | #96 | all |
| US-21.2 | 2 | — | — | all |
| US-21.3 | 1 | — | — | all |
| US-22.1 | 3 | Increment 1 | #98 | all |
| US-22.2 | 5 | Increment 1 | #99 | all |
| US-22.3 | 5 | Increment 1 | #100 | all |
| US-22.4 | 5 | — | — | all |
| US-22.5 | 3 | Increment 1 | #101 | all |
| US-22.6 | 1 | — | — | all |
| US-23.1 | 5 | — | — | all |
| US-23.2 | 5 | — | — | all |
| US-23.3 | 3 | — | — | all |
| US-23.4 | 3 | — | — | all |
| US-23.5 | 1 | — | — | all |
| US-23.6 | 1 | — | — | all |
| US-23.7 | 1 | — | — | all |
| US-23.8 | 1 | — | — | all |
| US-23.9 | 1 | — | — | all |
| US-24.1 | 5 | Increment 1 | #104 | all |
| US-24.2 | 3 | — | — | all |
| US-25.1 | 2 | — | — | all |
| US-25.2 | 1 | — | — | all |
| US-25.3 | 1 | — | — | all |
| US-26.1 | 3 | — | — | all |
| US-26.2 | 3 | — | — | all |
| US-26.3 | 1 | — | — | all |
| US-27.1 | 2 | — | — | all |
| US-27.2 | 2 | — | — | all |
| US-27.3 | 3 | — | — | all |
| US-27.4 | 2 | — | — | all |
| US-27.5 | 2 | — | — | all |
| US-27.6 | 1 | — | — | all |
| US-27.7 | 3 | — | — | all |
| US-27.8 | 3 | — | — | all |
| US-27.9 | 1 | — | — | all |
| US-27.10 | 1 | — | — | all |
| US-27.11 | 1 | — | — | all |
| US-27.12 | 1 | — | — | all |
| US-28.1 | 5 | Increment 1 | #109 | all |
| US-28.2 | 3 | Increment 1 | #110 | all |
| US-28.3 | 1 | Increment 1 | #111 | all |
| US-28.4 | 1 | Increment 1 | #112 | all |
| US-29.1 | 5 | — | — | all |
| US-29.2 | 3 | — | — | all |
| US-29.3 | 3 | — | — | all |
| US-29.4 | 1 | — | — | all |
| US-29.5 | 1 | — | — | all |
| US-30.1 | 2 | — | — | all |
| US-30.2 | 5 | — | — | all |
| US-30.3 | 2 | — | — | all |
| US-30.4 | 3 | — | — | all |
| US-30.5 | 3 | — | — | all |
| US-30.6 | 1 | — | — | all |
| US-31.1 | 2 | — | — | all |
| US-31.2 | 5 | — | — | all |
| US-31.3 | 3 | — | — | all |
| US-31.4 | 1 | — | — | all |
| US-31.5 | 1 | — | — | all |
| US-31.6 | 3 | — | — | all |
| US-32.1 | 3 | — | — | all |
| US-32.2 | 8 | — | — | all |
| US-32.3 | 3 | — | — | all |
| US-32.4 | 1 | — | — | all |
| US-33.1 | 3 | Increment 1 | #118 | all |
| US-33.2 | 8 | Increment 1 | #119 | all |
| US-33.3 | 5 | — | — | all |
| US-33.4 | 3 | Increment 1 | #120 | all |
| US-33.5 | 3 | Increment 1 | #121 | all |
| US-33.6 | 8 | — | — | all |
| US-33.7 | 8 | — | — | all |
| US-33.8 | 3 | — | — | all |
| US-33.9 | 1 | — | — | all |
| US-33.10 | 1 | — | — | all |
| US-33.11 | 1 | — | — | all |
| US-34.1 | 2 | — | — | all |
| US-34.2 | 2 | — | — | all |
| US-35.1 | 2 | — | — | all |
| US-35.2 | 2 | — | — | all |
| US-35.3 | 2 | — | — | all |
| US-35.4 | 2 | — | — | all |
| US-35.5 | 1 | — | — | all |
| US-35.6 | 1 | — | — | all |
| US-35.7 | 1 | — | — | all |
| US-35.8 | 1 | — | — | all |
| US-35.9 | 1 | — | — | all |
| US-36.1 | 5 | — | — | all |
| US-36.2 | 8 | — | — | all |
| US-36.3 | 5 | — | — | all |
| US-36.4 | 2 | — | — | all |
| US-36.5 | 3 | — | — | all |
| US-36.6 | 3 | — | — | all |
| US-36.7 | 3 | — | — | all |
| US-36.8 | 3 | — | — | all |
| US-36.9 | 5 | — | — | all |
| US-36.10 | 2 | — | — | all |
| US-36.11 | 2 | — | — | all |
| US-36.12 | 1 | — | — | all |
| US-36.13 | 2 | — | — | all |
| US-36.14 | 1 | — | — | all |
| US-36.15 | 1 | — | — | all |
| US-36.16 | 1 | — | — | all |
| US-36.17 | 1 | — | — | all |
| US-36.18 | 1 | — | — | all |
| US-36.19 | 1 | — | — | all |
| US-36.20 | 2 | — | — | all |
