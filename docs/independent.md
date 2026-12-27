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

### Actual r131 allocation and derivation

| Field from wide-r131-strips/sets.h | Bytes |
|---|---:|
| Compressed staging capacity | 229,376 |
| Auxiliary offset | 233,472 |
| First picture offset | 241,664 |
| Padded 1920 × 1088 NV12 | 3,133,440 |
| Motion-vector area, 8,160 macroblocks × 64 | 522,240 |
| Multicore-status allowance inherited from reference DPB layout | 32 |
| Picture allocation | 3,655,712 |
| Aligned slot stride | 3,661,824 |
| Six slots plus initial region | 22,212,608 |

The 1920×1080 visible picture occupies 120×68 macroblocks because the coded height rounds up to 1088 (68×16). Eight bottom rows are cropped for display. NV12 is 8-bit 4:2:0: 384 bytes per macroblock (256 Y + 128 interleaved UV), hence 8,160×384 = 3,133,440 bytes. Only 3,110,400 bytes are visible. The reference SDK High Profile DPB layout additionally reserves 64 bytes per macroblock for direct-motion metadata (522,240 bytes) and 32 bytes for multicore synchronization/status. The latter is inherited allocation convention, not a measured New 3DS requirement. Together: 3,655,712 bytes.

The original generator aligns the largest normalized packet (225,440 bytes, across 1,218 packet records) plus 64 padding bytes to 4 KiB: 229,376 bytes. Stream capacity includes the padding, not an extra 64 bytes outside it. A further 4 KiB separates it from the auxiliary region (4,040 bytes); the first picture begins 8 KiB after the auxiliary offset. These are implementation-specific separation/rounding precautions, not proof of hardware-mandated guard pages. The original source uses `stride = ((frame_size + 4095) & ~4095) + 4096`: 3,657,728 rounded bytes plus 4,096 = 3,661,824. Six such slots plus 241,664 bytes before the first slot total 22,212,608 bytes (21.1836 MiB). This includes a final separation allowance; no implication that all padding is accessed.

```text
stream [0,229376) | separation 4096 | auxiliary [233472,237512)
remaining auxiliary separation/padding | first picture 241664
six picture slots of 3661824 bytes, each containing 3655712 bytes of allocated picture/MV/status
arena end 22212608
```

The six slots are from the fixed schedule's SDK allocation trace, with five SPS reference frames and finite reordering. DPB capacity, actual reference lifetimes, delayed output, field coding, possible extra display consumers and producer/consumer overlap determine allocation requirements; advertised reference count alone is not the allocation count. No general six-slot guarantee follows. Source storage, separate control page, GPU geometry and framebuffers are extra. This is not the stock service work-block layout. See [fixture metadata](../data/presentation/fixture-metadata.json) and [technical audit source hashes](technical-audit-inputs.sha256).

### Which change mattered?

On the same synthetic 48-picture 1920×1080 High Profile Level 4.0 sequence (four SPS reference frames) the independent decoder changed from 20.87 to 32.55 hardware FPS when the reference and output layout changed from raster to 8 × 4 tiled NV12. Continuous tiled throughput was 30.03 FPS. On the synthetic 120-picture 1920×1080 High Profile Level 4.0 temporal-direct fixture (four SPS references), stock tiled reached 31.86 continuous FPS and the independent tiled path reached 32.16. Changing the memory layout had a much larger measured effect than changing the driver on these examples. No equivalent stock-versus-independent 800-wide playback advantage has been established.

The historical hardware FPS above is the inverse mean observed completion interval, including observation overhead; continuous FPS is completed pictures per decoder-loop wall second. Neither includes full A/V playback. See [48-picture raster data](../data/presentation/matched-high1080.json), [tiled data](../data/presentation/matched-tiled1080.json), [stock rates](../data/mvd/matched-stock.json), [methodology](benchmark-methodology.md) and [offline verification](../tools/verify_technical.py).

## MVC dependent anchor

**Stock control.** The v0.4 client initialized AVC with `MVDSTD_H264Initialize(1,0,0,0)` (command 0x05, header 0x00050100), then called `MVDSTD_H264EnableMvc()` (command 0x06, header 0x00060000). The latter returned `0xD9617384` before picture submission. libctru Result decoding gives level 27 (RL_PERMANENT), summary 11 (RS_INTERNAL), module 92 (RM_MVD), description 900. “Unsupported format” is the recovered MVD mapping from the native H264DEC_FORMAT_NOT_SUPPORTED (-1000), not the generic summary RS_NOTSUPPORTED. TuxSH's pinned [MVC state analysis](https://github.com/TuxSH/mvd-investigation/blob/c9c5c9868a5b42f7d5d81bec02081d99529d2a39/RE/h264-mvc-state.md) traces the software capability check; the [capability reader](https://github.com/TuxSH/mvd-investigation/blob/c9c5c9868a5b42f7d5d81bec02081d99529d2a39/RE/hardware.md) reports MVC as zero unconditionally in the analyzed build. The physical synthesis and fuse reports each advertise MVC (1). These are different layers. Neither an API error nor a result level named “permanent” proves irreversible hardware disablement.

**Prepare two oracles.** Extract the AVC-compatible SPS, PPS and IDR of the base view. Decode it separately and check it against the pinned MVC base oracle. Use a distinct MVC-aware dependent-view reference. The base and dependent pictures differed in 427,975 of 460,800 bytes. A correct base frame cannot pass the dependent check.

**Build the reference on the hardware.** Decode the 640 × 480 base first. Retain its full allocation, including 460,800 visible NV12 bytes, 76,800 motion-vector bytes and 32 additional bytes. Keep a second snapshot of all 537,632 bytes. Retaining the whole decoded allocation preserves non-pixel state and avoids an untested change to the reference. Comparing the complete snapshot before/after establishes no observed writes, not which bytes were read or required; the necessity of the motion-vector tail was not isolated.

**Route the dependent view.** The fixed candidate in preparation/candidate.c used a 40 × 30 macroblock picture, PPS ID 1, a valid-reference mask of 0x00010000 and the base picture as the backing address for all 16 reference entries. The Linux-derived G1_REG_VALID_REF byte offset 0x09C identifies the same 32-bit register word as SDK HWIF_REFER_VALID_E (swreg 39, width 32, bit offset 0). In the pinned local-only G1 SDK h264hwd_asic.c the frame-picture inter-view branch sets bit 16 (0x00010000) in the reference-valid field (field-picture handling uses a different mask); the SDK also marks the inter-view reference long-term for colZeroFlag behavior. This is an inter-view validity convention, not evidence of 17 independent frame references. The lists and validity determine actual selections. The candidate does not reproduce every SDK decision, including the long-term marking convention, so success applies only to this tested anchor. It used separate dependent input, output, motion-vector tail and auxiliary storage. These values describe one anchor's configuration and cannot be generalized to later stereo pictures.

**Verify the result.** The lab completed a fresh job, released it and prepared another in the same module lifetime. Both returned status 0x00001100 (DEC_RDY_INT | DEC_IRQ) with all 460,800 dependent bytes matching, and the complete base allocation remained unchanged. The dependent NV12 SHA-256 was
`3aa80eac452d14a024f768e56a8cb34b346fe69120a3a121ecb9fa379c1b0cbb`.
This establishes two separately submitted decodes of the same first dependent anchor during one module lifetime, not two distinct dependent pictures. It leaves sustained stereo playback, other view structures and fault recovery open.

## VP8, WebP and negative controls

The independent path tested two 64 × 64 keyframe transactions using the raw VP8 frame and the VP8 payload extracted from WebP. Read the resulting NV12 planes back and compare with FFmpeg NV12. An initial planar YUV420P comparison falsely flagged chroma differences. Both corrected comparisons matched all 6,144 bytes. Dedicated WebP mode on the independent path and independent VP6 were not qualified.

The later legacy-codec-probe recorded a 64 × 64 MPEG-4 Part 2 Simple Profile submission returning 0x00010100 and unchanged output. The job was quarantined. That result cannot distinguish a configuration error from hardware enforcement. H.263 and Sorenson Spark subsequently each returned 0x00010100 on the first poll with no output changes. For all three codecs these are physical failures, not merely host preparations. None uniquely distinguishes configuration error from hardware enforcement; an enabled physical comparator is missing. See [legacy records](../data/codecs/legacy/). [VP7 initialization](../data/codecs/vp7-init.json) was rejected by the stock service before decode with 0xD9617384; its reported synthesis/fuse fields were zero, unlike MVC.

See [source fingerprints](inputs.sha256) for the initial guides, [technical audit inputs](technical-audit-inputs.sha256) for the later arithmetic/fixture review, and [peer-review inputs](peer-review-inputs.sha256) for the additional source checks. Paths in these manifests are relative to the original research host root and are local-only unless separately linked to public sources.

[Standalone timeline](hardware/standalone.md) · [Host core](../research/independent-driver/host-core/) · [Hardware data](hardware/).

[Driver progression and source inventory](hardware/driver-progression.md) · [Original contributions](../CONTRIBUTIONS.md) · [Attribution](../ACKNOWLEDGMENTS.md).
