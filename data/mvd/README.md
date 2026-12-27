# Reading the measurements

[Measurement index](../) · [Repository home](../../)

## Workload and timing boundaries

The genuine-video experiments use the original r127-real.ts capture from Soul Land 2, episode 2, approximately 10:58–11:38. The source is 1920 × 1080 High Profile H.264 at 30 FPS, 12 complete GOPs with 12 I, 594 P and 588 B pictures. The 1,194 pictures represent 39.8 seconds. The media is excluded. These tests do not include the later 11:53 sequence, audio, live HTTPS or real-time scheduling of an entire episode.

The independent decoder reconstructed all picture types on the MVD. A host-derived schedule supplied per-picture configuration. A separate parser regression used simulated hardware completion. These measurements do not establish streaming performance with live parsing. The older Ani3DS hybrid path used prediction-only reconstruction on selected pictures. Its historical playback FPS is unsuitable as a full-quality control.

The decoder writes tiled NV12. The renderer reads the same storage through texture views and converts to RGB on PICA200. A surface remains in use until prediction, display ordering and GPU completion allow recycling. The 800 × 240 screen target contains 800 × 224 active samples. The [test pattern](pattern.json) recorded 799 horizontal transitions and no duplicate pairs. A stationary r131 final-frame comparison against FFmpeg reported normal orientation, mean absolute error 1.615 and maximum 6. This is a separate check from the per-picture RGB oracle.

## Analysis rules

- In [wide.csv](wide.csv), mode 0 checks each frame and mode 2 measures throughput with the final CRC. Presentation 0 means decoder only, even when a width appears in the run name. The final numeric suffix is the job identifier within a session.
- Wall FPS uses completed pictures divided by elapsed time. The observed MVD interval includes polling and can include overlapping host work. The GPU interval includes waiting for completion. Never sum overlapping intervals to estimate frame rate.
- Each r131 CSV row identifies zero-based display and decode indices. Timing values use 268,111,856 ticks/s. Verification CRCs are for visible NV12 bytes in raster order. The two tables come from separate jobs. The offline checker now compares the complete physical CRC and identity sequence with the independently derived [software reference and packet ordering](../presentation/r131-oracle-order.csv). Regenerating pixels requires the original source.
- The paired r129 jobs ran 800 / 400 / 400 / 800. r131 reduced stored geometry from 1,437,088 to 143,680 bytes through strip reuse. r138 e6 job 2 followed e4 in the same process and may have retained shader state. Use fresh e6 job 1 for comparison. No clear end-to-end benefit from four emissions was established.
- The r131 timing job averaged 33.42 ms observed decoding and 15.97 ms GPU time. The 26.33 FPS result implies about 4.65 ms per picture still to recover on average. No panel cadence guarantee follows from these numbers.

## Other datasets

| Data | Interpretation |
|---|---|
| [Stock service](matched-stock.json) | Synthetic 48-picture and temporal-direct 120-picture test streams. Integrated RGB565 includes postprocessing. |
| [Reference controller](reference-buffer.json) | refbuf1080 is the 48-picture stream. Despite its original label, realtrace is the synthetic 120-picture temporal-direct sequence. Reference buffering reduced hardware throughput in these trials. |
| [VRAM geometry](overlap-vram.json) | Earlier 120-picture synthetic renderer. Compare serial and overlap within this file. |
| [Direct presentation](genuine-full-split.json) and [two-bank staging](genuine-pingpong.json) | Genuine clip at 400 × 224. The timing runs checked the final output CRC. |
| [Cache experiment](cache-flush.json) | Scope 0 used default flushing, scope 1 command-list flushing. Mean throughput changed by only about 0.1%. |
| [AXI burst trials](burst.json) | Keys 1 and 2 denote AVC 64 × 64 and MVC 640 × 480. Two samples per burst length. Mode 804 refers to ARM11, not a measured MVD clock. |

## Provenance

Derived from the independent1080 experiment series, the service-clock-burst results and the WiFi Interference Lab. Original input hashes are in [sources.sha256](../sources.sha256). Paths for sibling labs are reduced to filenames. The export selects numerical fields, removes operational identifiers and splits diagnostic runs from timed comparisons. The original measurements remain on the research host.

Background references include [TuxSH's MVD analysis](https://github.com/TuxSH/mvd-investigation-cleaned-up/tree/299cd4b1893fd2136a33e967e6abe28294c02913), [3dbrew](https://www.3dbrew.org/wiki/MVD_Services) and [Citro3D](https://github.com/devkitPro/citro3d). These sources describe interfaces. Measurements in this repository come from the lab.

## Wide-screen results

| Run | Active area | Wall FPS | Interpretation |
|---|---|---:|---|
| r129 | 400 × 224 | 26.25 | Mean of two timing runs |
| r129 | 800 × 224 | 26.18 | Interleaved with 400-wide runs |
| r131 | 800 × 224 | 26.33 | 1,194 frames in 45.35 seconds |
| Earlier two-bank staging | 400 × 224 | 27.39 | Different renderer, final CRC only |

The r129 width comparison differed by about 0.07 FPS on this clip. The decoder and renderer run concurrently, so doubling the number of displayed samples does not double wall time. A matched stock-versus-independent wide-mode playback comparison remains open.

[Timing ticks](r131-timing.csv) and [verification records](r131-verification.csv) share picture identities. All 1,194 verification CRCs matched with maximum RGB channel error 7/255. Run `python3 tools/verify_mvd.py` from the repository root to check the paired records and rates.

[Fixture properties, acceptance criteria and metric definitions](../../docs/benchmark-methodology.md). The historical name realtrace denotes the synthetic temporal120 fixture here, not the genuine 1,194-picture capture. The archived per-picture 48-picture [raster](../presentation/matched-high1080.json) and [tiled](../presentation/matched-tiled1080.json) records retain both reported and expected CRCs.
