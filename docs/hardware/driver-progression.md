# Independent driver progression and completeness

[Hardware guide](./) · [Independent driver guide](../independent.md) · [Source index](../../research/independent-driver/) · [Source inventory](driver-source-inventory.sha256)

This is the development lineage, not a set of deployment instructions. Original source and evidence remain in the research trees; the inventory fingerprints selected original source and reports, including later implementations not distributed here.

| Stage | Implementation and evidence |
|---|---|
| v020–025 | Portable parser, configuration, buffer and transaction lifecycle work using existing G1 and FFmpeg references; synthetic backends and compilation are not physical decoding. |
| v026–030 | Boot-context observations, validated arena and fixed standalone 64×64 IDR. v030 physically matched 6,144 bytes; no repeated or fault-recovery qualification yet. |
| v031–038 | Managed service observer, portable protocol, asynchronous host/service models and abstract ownership, headless and managed tests. Preserved original buffer arena, wire adapter, callback owner model and host tests. |
| v039–046 | OS research-module iterations: fixture storage, compact module and shared arena, compatibility and reply handling. v045 independent 64×64 H.264 exact output; v046 MVC candidate, not an independently proven dependent picture by that checkpoint. |
| v047–050 | Standalone observation and evidence format, repeat-test guard failure then v048d 100 fixed-IDR normal completions, v049 exact base-view anchor, v050 early capability sample. No general recovery contract. |
| Integrated physical lab, Dec 26 | Repeated independent MVC dependent anchor (two fresh jobs), independent VP8/WebP payload, negative legacy-codec tests, HEVC admission observation and clock/bus controls. |
| Independent1080, Dec 27 | Full-quality 1080p fixed-schedule AVC, raster/tiled matched controls, reference memory comparisons, deferred invalidation, mapped split arenas, direct GPU conversion and concurrent presentation. |
| Wide r131–r139 | r131 physically qualified 800-wide rendering (1,194 CRC/RGB comparisons); r138 four-emission pattern and timing, no throughput gain established; r139 locked selection built but not physically qualified at the reviewed checkpoint. |
| Later parser/shared hybrid work | Host parser model matched 2,508 jobs and outputs with simulated completion; actual shared service bindings and complete live playback unqualified. |

## Physical versus simulated evidence

The later independent1080 renderer used precomputed fixed-picture schedules, not a fully general live parser. Separate raw hardware reconstruction, decode-loop throughput, rendering wall throughput and complete playback must not be conflated. [Matched 400-wide and 800-wide evidence](../presentation.md), [reference-buffer measurements](../../data/mvd/reference-buffer.json) and [host parser comparison](../../data/presentation/matched-r127-summary.json) provide those distinctions.

The full-split 400-wide path independently reconstructed and compared all 1,194 pictures; timed overlap 26.657 FPS vs serial 24.459 FPS, with no audio/networking. The 800-wide r131 path is a separate experiment: 26.329 FPS in the timed pass and separate all-picture correctness pass. Fresh-process r138 four-emission showed reduced P3D time (10.076 vs 13.218 ms for six-emission control), but similar wall FPS (26.048 vs 26.398). Same-process shader comparisons were confounded; all-picture r138 correctness pending in the reviewed continuation. See [wide benchmark](../../data/mvd/wide.csv) and [continuation data](../../data/presentation/continuation-20261227/).

## Source coverage and reproducibility

Portable components and tests are preserved in [host-core](../../research/independent-driver/host-core/) and [evidence-format](../../research/independent-driver/evidence-format/). The [MVC software reference adapter](../../research/independent-driver/mvc-software-adapter/) and [host parser model](../../research/independent-driver/parser-model/) require separately obtained reference implementations and local oracles. GPU application source excerpts are in [GPU research](../../research/gpu-presentation/).

Actual low-level device-owner bindings, standalone payloads, full experimental system-module trees and vendor reference dependencies are retained locally rather than packaged as a deployable driver. Reasons: mixed upstream licensing/provenance, hardware ownership and unresolved abnormal recovery, generated fixture data, and platform-specific deployment artifacts. Their architecture, results, original project-relative source fingerprints and required dependencies are retained. The independent physical decode evidence is not a claim that the archived host components alone reproduce hardware operation. See [coverage](../archive-coverage.md).
