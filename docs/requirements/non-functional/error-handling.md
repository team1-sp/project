# Error Handling Requirements

The table below states how Aegis responds to each type of error. *Actor errors* come from the user or from another system; *system errors* come from a defect or failure inside Aegis.

**Table 49** Error Handling Requirements

| ID | Error | Source | Response |
| --- | --- | --- | --- |
| srs.nfr.5.1 | Build fails | Actor | Warn user: the build dialog shows the error count and Show Errors sends the errors to the Console. |
| srs.nfr.5.2 | The simulation cannot keep up with real time | System | Log and proceed: extra ticks are dropped and a warning is logged (srs.fr.1.4). |
