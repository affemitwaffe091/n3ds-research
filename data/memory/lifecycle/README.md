# Controlled 124/178 MiB lifecycle experiment

[Memory guide](../../../docs/memory/lifecycle.md) · [Data index](../)

Checkpoint ff06ec9407120fab0d1839c6dd07fc6cf89057c8, 2026-12-27. All original checkpoint SHA-256 entries were verified on the research host. The manifest lists retained local artifacts (including source archives, screenshots and builds); those listed files are not all distributed here.

Internal CSVs preserve original tick and millisecond values. External JSON preserves all observation times and categorical results while removing device IDs, paths, battery, storage and network details. Startup traces for 124 software/hardware were not captured externally; internal first-frame markers survive in the exit logs. The 124 idle startup lifecycle retrieval failed, but the subsequent exit trace contains the same startup. External timestamps are bridge response times; input return is not the physical button event. No exact frame scanout time is inferred. The derived summary is reproducible with the verification script. VP8 178 MiB frame log is represented as lossless JSON rows; all 1,560 CRCs match the existing 320×240 oracle.

Full RSFs differ only in SystemModeExt; selected configuration fields are archived separately. Original RSF, binary and ELF hashes are retained. The source archive and screenshots remain on DroidDeck. No new console interaction occurred.
