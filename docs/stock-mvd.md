# Using the Nintendo MVD service

[Guides](./) · [Repository home](../)

For a player targeting New 3DS, start here. The stock module decoded AVC at 1920 × 1080 and handled VP6, VP8 and a lossy WebP payload. None of those tests required the independent decoder module. [MVC took a different path](independent.md).

These are lab recipes for bounded inputs. Names below follow the recovered [libctru-mvd client](https://github.com/TuxSH/mvd-investigation/tree/c9c5c9868a5b42f7d5d81bec02081d99529d2a39/libctru-mvd). The lab built that client separately. Check its header against the [research manifest](inputs.sha256) before using the signatures. A standard libctru installation may lack these entry points. The matched AVC lab issued the equivalent service requests directly. The snippets show call order and are not a complete 3DS application.

## Session and memory

1. Use a New 3DS application with access to `mvd:STD`, GSP and sufficient LINEAR heap. Run one decoder session at a time. Allocate separate work and input blocks with `linearAlloc`. Verify allocation success and the input length **before** copying. Keep both blocks alive for the session.
2. Zero the work block and flush it with `GSPGPU_FlushDataCache`. Call `mvdstdOpen()`, then `MVDSTD_Initialize((u32*)osConvertOldLINEARMemToNew(work), work_bytes)`. Check each result. The v0.4 VP6 and v0.2 VP8/WebP labs used 16 MiB of work memory and 128 KiB + 64 bytes of input space.
3. Initialize the codec below. For each packet copy the payload into LINEAR input, append 64 zeros, flush the payload plus padding and submit only the payload length. The service VA is the new LINEAR alias and the bus address is `osConvertVirtToPhys(input)` for that same allocation.
4. Distinguish IPC failures from codec events. In these tests OK was 0x00017000, stream processed 0x00017001, picture ready 0x00017002, picture decoded 0x00017003 and headers ready 0x00017004. Additional recovered events and the VP8-class normalization exception are listed in [status and result codes](hardware/status-and-results.md). A successful transport alone says nothing about picture availability.
5. Call the codec's NextPicture with end-of-stream false repeatedly until OK. Consume each picture-ready result before its storage can be reused. At EOF repeat with true to drain delayed pictures. Bound the loops and reject unexpected statuses, size/layout changes, concealed macroblocks, duplicate IDs and out-of-range planes. Check both the start and the complete extent against the work allocation. Invalidate written ranges before CPU inspection.
6. On normal completion call the matching codec Release, then `MVDSTD_Shutdown()`, close the session and free allocations. Track which initializations succeeded. Never recycle storage still owned by a producer or GPU consumer.

## H.264 AVC at 1080p

The stock benchmark used an explicit work allocation, separate NAL submission and native output retrieval. No change of H.264 level, resolution or clock was needed for the two matched fixtures. The 1,194-picture run in the main report used the independent path.

| Setting | Value used by matched-stock |
|---|---|
| Visible vs coded | 1920 × 1080 visible, 1920 × 1088 stored, progressive 8-bit 4:2:0 |
| Macroblocks | 120 × 68 = 8,160 |
| Work bytes | `(448*8160 + 32)*6 + 0x2000 + 448*8160 + 4096` = 25,602,240 |
| Input | 384 KiB plus 64 padding bytes |
| Initialize | `MVDSTD_H264Initialize(0, 0, 0, 1)` for tiled, last argument 0 for raster |
| Flags | Output reordering allowed, freeze concealment and display smoothing off, skip-nonreference 0 |

This sizing reproduced those fixtures. Derive a separate budget for different reference counts, larger NALs, field coding or additional outputs. A 1920 × 1080 RGB display buffer is unnecessary for native YUV output.

Demux first. Convert length-prefixed AVC to Annex B if necessary. The matched inputs used separate SPS, PPS and single-slice picture NALs with a three-byte `00 00 01` prefix. Preserve decode order and map the packet ID back to its picture and presentation timestamp. An arbitrary multi-slice stream needs access-unit grouping.

```text
for each normalized packet in decode order:
    stage packet and its zero padding
    repeat at most eight submissions:
        flush staged input
        rc = MVDSTD_ProcessNALUnit(va, bus, n, packet_id, 0, &progress)
        if headers ready: call MVDSTD_H264GetInfo and validate geometry
        otherwise require OK, stream processed or picture decoded
        left = progress.remaining_size
        if left == 0: drain MVDSTD_H264NextPicture(false, &picture) and break
        reject left > n or left == n without a header transition
        move the last left bytes to input start, set n = left and repad
    fail if input remains after the bound
drain MVDSTD_H264NextPicture(true, &picture)
```

Advance within the original allocation. The progress reply's end_vaddr refers to service scratch storage and must never be dereferenced. For each returned picture validate its ID, coding properties, layout and output address. Read the actual layout even when tiled was requested. See [the padded NV12 and PICA200 recipe](presentation.md) for crop and CRC order.

The 48-picture and 120-picture stock runs gave 20.16/24.13 FPS raster and 28.48/31.86 FPS tiled. The integrated BGR565 configuration added postprocessing to 400 × 224 and measured 24.60/26.11 FPS. These counters cover different output work. See [the measurements](../data/mvd/matched-stock.json).

## VP6

Use the first eight demuxed video packets of each AVI sample named in the [FFmpeg VP6 corpus](https://samples.ffmpeg.org/V-codecs/VP6/), `predator2_vp60.avi` and `predator2_vp61.avi`. Start a fresh session per sample. With libavformat, select the video stream and use each AVPacket's data and size. Exclude AVI headers and audio.

- Call `MVDSTD_Vp6Initialize(0, 6, 0)` and `MVDSTD_Vp6Decode(va, bus, n)`.
- On headers ready call `MVDSTD_Vp6GetInfo`, require 320 × 240 and resubmit the same packet once. The service reported version 6 with profiles 0 and 3. Reject a repeated header transition for that packet.
- Drain `MVDSTD_Vp6NextPicture` as above. Each raster NV12 picture contained 76,800 Y bytes and 38,400 interleaved UV bytes.
- For these AVI references, reverse the **rows of each plane independently**. Reversing the entire frame also reverses U/V ordering. Compare against FFmpeg NV12. Both runs matched all eight pictures, 1,843,200 bytes combined. End with `MVDSTD_Vp6Release()`.

## VP8 and lossy WebP

| Input | Packet submitted | Initialization |
|---|---|---|
| VP8 IVF | One raw frame after each 12-byte IVF frame header | `MVDSTD_Vp8Initialize(MVD_VP8, 0, 6, 0)` |
| Simple lossy WebP | Contents of the RIFF `VP8 ` chunk, excluding the chunk header and odd-byte pad | `MVDSTD_Vp8Initialize(MVD_WEBP, 0, 1, 0)` |

The recovered enum values are 2 and 3 respectively. Start VP8 with a keyframe. The lab checked bit 0 of byte 0 was clear, bytes 3–5 were 9d 01 2a and both 14-bit dimensions were 64. Keep the session open for dependent frames.

```c
MVDSTD_Vp8Input in = {
    .stream_vaddr = (u32)osConvertOldLINEARMemToNew(input),
    .stream_bus_address = osConvertVirtToPhys(input),
    .size = n
};
Result event = MVDSTD_Vp8Decode(&in);
```

On headers ready call `MVDSTD_Vp8GetInfo`, check coded dimensions and refeed this frame once. Drain with `MVDSTD_Vp8NextPicture`. Read luma and chroma from their **separately reported** addresses and strides. The lab required both strides to equal 64. For its planar FFmpeg comparison, copy Y, then even UV bytes into U and odd bytes into V. End with `MVDSTD_Vp8Release()`.

Eight VP8 frames matched 49,152 bytes. The WebP matched 6,144 bytes. These results cover neither VP8L, alpha and animation nor a complete WebM demuxer.

## Generate equivalent small inputs

Run from the repository root with FFmpeg including libvpx, libwebp and libx264. These commands create new examples. Compare to references decoded from those same files. No video is distributed here.

```sh
ffmpeg -f lavfi -i testsrc2=size=64x64:rate=8 -frames:v 8 -c:v libvpx -g 8 video.ivf
ffmpeg -f lavfi -i testsrc2=size=64x64 -frames:v 1 -c:v libwebp -lossless 0 test.webp
python3 tools/mvd_layout.py pack video.ivf video.pack
python3 tools/mvd_layout.py pack test.webp image.pack
ffmpeg -i video.ivf -pix_fmt yuv420p -f rawvideo video.yuv
ffmpeg -i test.webp -pix_fmt yuv420p -f rawvideo image.yuv
ffmpeg -f lavfi -i testsrc2=size=1920x1080:rate=30 -frames:v 48 -c:v libx264 -profile:v high -pix_fmt yuv420p -x264-params threads=1:ref=3:bframes=3:keyint=48 -f h264 example.264
ffmpeg -i example.264 -pix_fmt nv12 -f rawvideo reference.nv12
```

The pack helper writes a little-endian 32-bit length followed by each payload. Strip that length before submission. It only unwraps containers and does not validate the compressed syntax. Use known valid inputs and validate resource limits separately.

The recovered command definitions are TuxSH’s prior reverse engineering; the physical qualification and bounded recipes here are our experimental work. [Acknowledgments](../ACKNOWLEDGMENTS.md).

The two matched AVC fixtures are both High Profile Level 4.0, with 4 SPS references. The 48-picture mix is 1 I / 12 P / 35 B; the 120-picture mix is 2 I / 52 P / 66 B. The 25,602,240-byte stock work budget is the tested sizing expression, not a universal service requirement. The generated examples above are new inputs, not bit-identical benchmark fixtures. See [benchmark methodology](benchmark-methodology.md).

## VP7 negative initialization control

The [original physical record](../data/codecs/vp7-init.json) reports MVDSTD_Vp8Initialize(MVD_VP7, 0, 6, 0) returning 0xD9617384 with zero frames, before picture submission. VP7 was not advertised by synthesis or fuse; MVC returned the same service error despite both MVC fields being enabled. The latter was independently reconstructed for the tested anchor only. Neither service result by itself establishes hardware enforcement.
