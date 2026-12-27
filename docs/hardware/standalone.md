# Standalone and independent-driver milestones

[Hardware](./) · [Host implementation](../../research/independent-driver/) · [Physical records](../../data/hardware/standalone/)

| Revision | Result and scope |
|---|---|
| v026 | Reproducible standalone preparation, host emulation and read-only boot preflight; no submitted picture. |
| v027 | Managed OS observation and exact 6,144-byte IDR, not independent dispatch. |
| v028–029 | New 3DS mode-entry observation, ASIC readable and arena preparation validated; no DMA qualification. |
| v030 | Physical standalone 64×64 H.264 IDR: 6,144 compared bytes, no mismatch, status 0x00001100, guards intact; on-device comparison rather than exported pixels. |
| v031–032 | Private IPC prototype, managed/host path distinct from independent hardware qualification. |
| v033–038 | Host service, adapter, asynchronous worker, ownership backend and headless/managed milestones; compilation alone is not physical qualification. |
| v045 | Under Nintendo OS independent single IDR: 6,144 bytes exactly match fresh FFmpeg; elapsed 207 µs. |
| v047 | One exact hardware result with 64 subsequent stability observations; not 64 decode transactions. |
| v048 | Host evidence serialization/storage adapter. v048c repeat stopped before submission at a timer guard. v048d completed 100 operations alternating two output regions; 614,400 bytes compared, no mismatches/integrity errors. Photo evidence, no exported raw per-job output/timing. |
| v049 | Independent AVC-compatible MVC base anchor: 460,800 visible bytes exact; complete reference allocation 537,632 bytes; no dependent decode in standalone test. Later service experiments decoded dependent anchor twice. |
| v050 | Read-only early capability observation before ordinary Nintendo OS; identical fuse report, no codec submission. |

## Ownership and recovery

Separate normal completion from abnormal recovery. Host driver tracks ownership, initialization, bounded allocation, input/auxiliary/output lifetime and quarantine when backend cannot establish quiescence. Successful guards and normal acknowledgments do not prove DMA stops after timeout, ambiguous submission or owner death. Process-owned memory may be reclaimed at owner termination. No fully qualified platform recovery contract is established.

Deployable system modules, boot payloads, private operational state and raw movie output are not included. Host mocks simulate completion rather than establish hardware recovery.

For the status-bit names and separate service Result domain see [decoder status](status-and-results.md). A success IRQ and correct pixels do not qualify fault recovery.
