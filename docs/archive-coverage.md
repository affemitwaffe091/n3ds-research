# Archive coverage and limits

[Home](../) · [Guides](./) · [Provenance](../data/archive-provenance.json)

This is a curated archive of research available on 2026-12-27, not a byte-for-byte backup of all development trees. The previous player release, evidence and measurement files remain unchanged.

| Area | Archived material | Boundary |
|---|---|---|
| Independent MVD | Standalone milestones, codec probes, MVC comparisons, selected host driver implementation and tests, timing and clock/bus experiments | Not every historical firmware or driver revision; raw photographs, captures, privileged deployment artifacts and proprietary dependencies are excluded. |
| Nintendo MVD | 33-command reference, stock recipes and selected original application probes | Recovered ABI is attributed to TuxSH; individual physical coverage is not established for every command. |
| Hybrid decoder | Revision history through r158, selected source and tests, live/shared integration variants, matched replay CSVs and r157 trace | Not a complete buildable application or every original revision. The independent integration is not physically qualified. |
| GPU | Native tiled presentation, shader and PICA probe source, numerical experiments | No full historical GPU lab trees or binary captures. |
| Memory and Wi-Fi | Heap/cache/DMA, transport and controlled contention tables, replay and memory benchmark source | Full network application entry points withheld because they contain operational patterns; no private URLs, packet captures or credentials intentionally retained. Matched 124/178 MiB startup/shutdown and restart timings were not established in the reviewed inputs. |
| Player | Existing patch, CRC evidence, release references and build instructions | Release artifacts untouched; no new console run or release build. |

The provenance manifest records original and archived SHA-256 digests and any transformation for each imported file. The report fingerprint list identifies original inputs by relative path; it is not a claim that every line of every historical tree was audited. The archive intentionally excludes commercial media, Nintendo system binaries, proprietary SDK material, device-specific operational logs, raw screen photographs and redundant output artifacts. Synthetic small decoder fixtures are retained where needed for host tests. Experimental run labels and picture ordinals are retained to support reproducibility.

The original DroidDeck projects remain authoritative for unarchived work. No new hardware experiments, console changes or firmware modifications were performed during archival. Source excerpts are not necessarily independently buildable; only the included host-core tests and repository offline checks are qualified here. Existing source licensing and third-party notices are retained where identified; inclusion in a private research archive is not a new redistribution license.
