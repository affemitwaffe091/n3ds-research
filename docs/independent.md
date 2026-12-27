# Independent Hantro G1 experiments

[Guides](./) · [Repository home](../)

The stock service was sufficient for [AVC, VP6, VP8 and lossy WebP](stock-mvd.md). MVC is the example where the independent path made a qualitative difference. These notes describe the measured implementation. They do not include a deployable system module or the third-party SDK.

## From one IDR to a sequence

1. **Establish an oracle.** Decode the same compressed input with FFmpeg to raster NV12. Keep coded and visible dimensions, decode index, picture type and display position separately. The early 64 × 64 IDR expected 6,144 visible bytes. Its PPS initial QP was 20 and slice delta −3. The generator needed 20 for INIT_QP, even though the effective slice QP was 17.
2. **Reproduce the input.** Compare against a successful managed decode. The lab normalized the IDR to a three-byte Annex B prefix, matched all 1,858 input bytes, and generated a 4,040-byte auxiliary region comprising 3,680 bytes of CABAC data, 136 of picture order counts and 224 for scaling lists. It matched 45 non-address configuration words. Buffer addresses were derived from the current allocations.
3. **Prove actual reconstruction.** The standalone test decoded one IDR and compared all visible bytes. A later test alternated destinations over 100 successful operations and checked prior output and guards. The earlier 64 stability observations had sampled one completed operation. These tests establish normal completion only.
4. **Separate the display client and decoder owner.** Under Nintendo OS the research module handled hardware work and the app submitted jobs, retrieved output and presented pictures. Early jobs used module-owned memory. Large 1080p tests used an application-owned contiguous arena, with compressed source storage separate. Keep mappings and buffers alive across outstanding work. Successful completion testing cannot establish safe reuse after a timeout or unexpected process exit.
5. **Replace the single picture with a schedule.** For the long r131 fixture, host processing prepared per-picture configuration, reference lists, auxiliary data and output order. At run time validate the selected stream span, slot, dimensions and offsets against the arena. Resolve each address from the active mapping, stage the packet, synchronize CPU-written data, submit and record completion against the current job. Verify output independently of the expected result. The separate live-parser regression used simulated completion.
6. **Keep reference and display lifetimes separate.** Decode in dependency order. Publish completed pictures in display order, preserve references for later P/B pictures and wait for the renderer's fence before recycling a surface. A decoding slot can be free of display work and still be a prediction reference.

### Actual r131 allocation

| Field from wide-r131-strips/sets.h | Bytes |
|---|---:|
| Compressed staging capacity | 229,376 |
| Auxiliary offset | 233,472 |
| First picture offset | 241,664 |
| Padded 1920 × 1088 NV12 | 3,133,440 |
| Motion-vector area, 8,160 macroblocks × 64 | 522,240 |
| Additional allowance | 32 |
| Picture allocation | 3,655,712 |
| Aligned slot stride | 3,661,824 |
| Six slots plus initial region | 22,212,608 |

This fixture's arena differs from the work block passed to the stock service. Source storage, GPU geometry and framebuffers are extra. Avoid treating six slots as an H.264 rule.

### Which change mattered?

On the same 48-picture High Profile sequence the independent decoder changed from 20.87 to 32.55 hardware FPS when the reference and output layout changed from raster to 8 × 4 tiled NV12. Continuous tiled throughput was 30.03 FPS. On the 120-picture fixture stock tiled reached 31.86 continuous FPS and the independent tiled path reached 32.16. Changing the memory layout had a much larger measured effect than changing the driver on these examples. No equivalent stock-versus-independent 800-wide playback advantage has been established.

## MVC dependent anchor

**Stock control.** The v0.4 client initialized AVC with `MVDSTD_H264Initialize(1,0,0,0)` and called `MVDSTD_H264EnableMvc()`. The service returned `0xd9617384` before picture submission. Both reported MVC capability fields were 1. The decisive evidence was a reconstructed dependent picture.

**Prepare two oracles.** Extract the AVC-compatible SPS, PPS and IDR of the base view. Decode it separately and check it against the pinned MVC base oracle. Use a distinct MVC-aware dependent-view reference. The base and dependent pictures differed in 427,975 of 460,800 bytes. A correct base frame cannot pass the dependent check.

**Build the reference on the hardware.** Decode the 640 × 480 base first. Retain its full allocation, including 460,800 visible NV12 bytes, 76,800 motion-vector bytes and 32 additional bytes. Keep a second snapshot of all 537,632 bytes. Replacing the decoded allocation with software YUV alone would leave the non-pixel state untested.

**Route the dependent view.** The fixed candidate in preparation/candidate.c used a 40 × 30 macroblock picture, PPS ID 1, a valid-reference mask of 0x00010000 and the base picture as the backing address for all 16 reference entries. The reference mask and lists determine which entries are active. It used separate dependent input, output, motion-vector tail and auxiliary storage. These values describe one anchor's configuration and cannot be generalized to later stereo pictures.

**Verify the result.** The lab completed a fresh job, released it and prepared another in the same module lifetime. Both returned status 0x1100 with all 460,800 dependent bytes matching, and the complete base allocation remained unchanged. The dependent NV12 SHA-256 was
`3aa80eac452d14a024f768e56a8cb34b346fe69120a3a121ecb9fa379c1b0cbb`.
This establishes a first dependent anchor twice. It leaves sustained stereo playback, other view structures and fault recovery open.

## VP8, WebP and negative controls

The independent path tested two 64 × 64 keyframe transactions using the raw VP8 frame and the VP8 payload extracted from WebP. Read the resulting NV12 planes back and compare with FFmpeg NV12. An initial planar YUV420P comparison falsely flagged chroma differences. Both corrected comparisons matched all 6,144 bytes. Dedicated WebP mode on the independent path and independent VP6 were not qualified.

The later legacy-codec-probe recorded a 64 × 64 MPEG-4 Part 2 Simple Profile submission returning 0x00010100 and unchanged output. The job was quarantined. That result cannot distinguish a configuration error from hardware enforcement. H.263 and Sorenson Spark subsequently each returned 0x10100 on the first poll with no output changes. These are physical failures, not merely host preparations. See [legacy records](../data/codecs/legacy/). VP7 initialization was rejected by the stock service before decode.

See [source fingerprints](inputs.sha256) for local evidence identifiers.

[Standalone timeline](hardware/standalone.md) · [Host core](../research/independent-driver/host-core/) · [Hardware data](hardware/).

[Driver progression and source inventory](hardware/driver-progression.md) · [Original contributions](../CONTRIBUTIONS.md) · [Attribution](../ACKNOWLEDGMENTS.md).
