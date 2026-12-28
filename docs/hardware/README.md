# Hardware characterization

[PTM, MCU, PDN and MVD maps · build hashes, dispatch tables and label importer](../../data/hardware/2026-12-28/modules/)

[28 December 2026 · PTM procedure index, MCU, counters and G1 playback tests](../../data/hardware/2026-12-28/)

[Guides](../) · [Hardware data](../../data/hardware/) · [Independent driver](../independent.md)

The observed ASIC ID is 0x67312398 (Hantro G1/9190 family). Decoder synthesis: 0x07b4af80, 0xc09a0000; fuse report: 0x8516ffff. PP synthesis/fuse: 0xff874780 / 0xffffffff. Six stable words were read twice by the application capability probe. An ordinary application without the applicable mapping could not see either queried decoder region.

Synthesis describes the IP configuration advertised by the register fields; fuse fields report capability masks. Software may further restrict these values (as the recovered Nintendo MVC capability reader does). Neither establishes the die floorplan, physical removal, source or permanence of configuration. MVC synthesis and fuse are both 1, contrary to earlier synthesis-zero notes. H.264 tier is 3; VP6, VP8 and WebP advertised. MPEG-4 and Sorenson synthesis present with their fuse bits clear. JPEG, MPEG-2, VC-1, VP7, RealVideo and AVS parent capabilities not advertised. H.263 shares legacy MPEG-4-family preparation rather than having a confirmed separate bit. See [codec evidence](../codecs.md).

The v050 early measurement matched ordinary OS ASIC, synthesis and fuse words before Nintendo OS initialization, but after earlier boot stages. Thus ordinary Nintendo kernel/module initialization is not necessary for that reported value; this does not prove permanent physical fuses or establish a writable control. [Early record](../../data/hardware/early-boot-capabilities.json) · [Standalone timeline](standalone.md).

## Clock, AXI and reference memory

16 clock-gating audit transactions were byte-exact. Gating changes had nearly identical completion latency. ARM 268/804 MHz modes are not a measurement of decoder frequency. No G1 divider identified. The 12 exact 4/8/16-beat AXI transactions at 804 MHz/L2 differed by less than 0.12% for MVC 640×480. The separate tiled 1080p 48-picture sweep measured 32.526/32.435/31.759 hardware FPS for 16/8/4 beats respectively.

Matched 48-picture reference-buffer factorial: baseline, APF=8, reference buffering and both achieved 32.542/32.556/30.754/30.751 hardware FPS. All 192 correctness pictures matched; timed baseline 30.065 FPS versus combined 28.512. Temporal 120-picture timed baseline 32.162 FPS versus adaptive deferred 31.678; baseline deferred invalidation 32.285. Reference hit counts are not percentages. No reference-buffer advantage established for these fixtures. [Presentation data](../../data/presentation/) · [Memory contention](../memory/).

Source report fingerprints: [archive inputs](../archive-inputs.sha256).

[Independent driver progression and source coverage](driver-progression.md).

See [status-register terminology](status-and-results.md) for the distinction between decoder IRQ flags, stock MVD service events and Nintendo Result codes.

The [recovered VP7 initialization record](../../data/codecs/vp7-init.json) documents the stock unsupported-format Result and zero frames. [Status mapping](status-and-results.md) distinguishes it from the same Result for MVC.
