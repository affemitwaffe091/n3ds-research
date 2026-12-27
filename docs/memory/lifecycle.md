# Controlled application memory modes

[Memory guide](./) · [Evidence](../../data/memory/lifecycle/)

The two CIA configurations at player checkpoint ff06ec9 differ only in SystemModeExt (124MB vs 178MB). Both declare 804 MHz, L2, Core 2 and special memory arrangement. Observed application allocations were 126,976 and 182,272 KiB. The checkpoint manifest and source hashes were rechecked; the shared ELF fingerprint is retained. The upstream player already documented that its high-RAM CIA reboots at opening/closing; this experiment adds controlled quantitative observations.

## Internal application timings

Milliseconds from main.enter to first menu frame and menu.exit.begin to menu.exit.return, calculated from application logs. First menu frame is an internal marker, not a measured LCD scanout.

| Mode | Workload | First menu frame (ms) | Shutdown (ms) | Video exit (ms) | Settings exit (ms) |
|---|---|---:|---:|---:|---:|
| 124 MiB | idle | 562.026 | 269.966 | 0.212 | 146.225 |
| 124 MiB | software | 479.921 | 409.646 | 168.092 | 156.513 |
| 124 MiB | hardware | 546.530 | 403.816 | 150.628 | 143.951 |
| 178 MiB | idle | 481.375 | 6972.124 | 0.212 | 6829.055 |
| 178 MiB | software | 498.287 | 13813.001 | 6869.261 | 6792.911 |
| 178 MiB | hardware | 483.009 | 13857.036 | 6903.735 | 6802.322 |

## External transition observations

Times in seconds from the observer clock reset before the input (for older exit captures, from the recorded confirmation procedure). App state is observed only when a response arrives. The interval spans last opposite state to first target state, not an exact transition time; unsuccessful requests may hide much of the transition.

| Mode | Workload | Startup: absent → present | Exit: present → absent | Exit capture returned |
|---|---|---|---|---|
| 124 MiB | idle | 2.239–2.881 | 0.327–0.957 | 7.339 |
| 124 MiB | software | Not retained | 0.873–1.262 | No timed successful capture |
| 124 MiB | hardware | Not retained | 0.686–1.066 | No timed successful capture |
| 178 MiB | idle | 3.639–26.632 | 7.386–35.900 | 36.918 |
| 178 MiB | software | 3.509–25.460 | 13.933–42.339 | 43.409 |
| 178 MiB | hardware | 3.523–25.633 | 14.359–42.451 | 43.455 |

124 MiB idle HOME capture returned at 7.339 s after a screenshot timeout; this is an observation upper bound, not a measured HOME-render latency. Hardware HOME screenshot was saved later without a synchronized timing marker; software exit had no timed successful screen capture. 178 MiB exit captures returned at 36.918, 43.409 and 43.455 s (idle/software/hardware). Capture returns include bridge time; do not identify screenshot completion with first HOME frame. 178 MiB startup first confirmed process at 25.460–26.632 s, with capture responses afterward.

## Restart evidence and practical consequences

178 MiB pre/post uptime fell from 318→25, 59→23 and 52→23 seconds on startup; exit uptime fell from 54→23, 165→23 and 183→23 seconds. Together with the bridge interruption and known high-RAM behavior this supports system restart during both transitions. 124 MiB idle start uptime rose 319→324 and idle exit 353→361, with no reset observed; the older 124 software/hardware exit traces have no pre-uptime. A polling gap is not a measurement of reboot duration.

Internal first-frame times are comparable (roughly 0.48–0.56 s); the long 178 MiB external startup cannot be attributed to application initialization alone. Internal exit is also much slower at 178 MiB, particularly video and settings teardown after playback; the logs identify measured intervals, not a proven mechanism. The 178 MiB VP8 320×240 run matched 1,560 frame CRCs, so this is not evidence that the larger mode breaks decoding.

For Ani3DS and other homebrew, prefer 124 MiB when the workload actually fits, particularly for frequently opened applications. Use 178 MiB where the larger working set is necessary; the hybrid decoder has a distinct memory requirement. These results are one controlled checkpoint and device, one run per workload/mode; no population-level timing, universally applicable reboot duration, or proof that all homebrew behaves identically.

[Original upstream high-RAM note](https://github.com/Core-2-Extreme/Video_player_for_3DS/releases) · [Archive coverage](../archive-coverage.md).

The offline lifecycle verifier checks all nine internal CSVs (647 rows including the three duplicated startup prefixes), the source-specific 268,123,480 ticks/s conversion and three-decimal rounding, and ten external records. The three 178 MiB startup files are identical to the startup portions of their corresponding exit files, not three additional launches. Missing 124 MiB external starts and pre-uptime observations remain unavailable.
