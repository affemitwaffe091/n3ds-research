# Native NV12 to the New 3DS display

[Guides](./) · [Repository home](../)

The MVD reconstructs the full 1920 × 1080 picture. The screen test samples that surface at 800 × 224 inside an 800 × 240 target, or 400 × 224 in normal mode. This is spatial sampling for display. It does not discard B pictures or omit coded residuals.

## Recover the visible NV12 bytes

For the tested progressive surfaces the byte pitch is 1,920. Luma occupies 1,088 stored rows, then chroma occupies 544. Use the full **2,088,960-byte** luma allocation to locate UV. Cropping before computing that address shifts chroma by eight luma rows.

The following expression addresses a byte within either plane. All divisions round down. The 8 × 4 tiles are 32 bytes each.

```python
def offset(x, y, pitch=1920):
    return (y // 4) * pitch * 4 + (x // 8) * 32 + (y % 4) * 8 + x % 8
```

For linear output use `y*pitch+x`. For either layout take 1,080 Y rows followed by 540 UV rows in raster order and compute CRC32 over these 3,110,400 visible bytes. Exclude motion vectors, padding and guards. The archived [CRC rows](../data/mvd/r131-verification.csv) are in display order with decode identity preserved.

## Direct PICA200 sampling in r131

The later strip renderer uses **LA8** aliases. Older RGBA8 mapping experiments used different component selection. A texture view reinterprets existing bytes and does not change their order.

1. For output column i and row j choose `X = 2 * (((2*i+1)*960) // (2*width))` and `Y = ((2*j+1)*1080) // 448`. The CPU oracle reads luma at X+1, U at X and V at X+1 in chroma row Y//2. Both texture lookups start on an even byte. In the LA8 view the higher byte supplies luminance and the lower byte supplies alpha.
2. Bind nearest-filtered, edge-clamped 1024 × 512 LA8 views. The first luma view starts at the surface base. For rows 112–223 switch to a view starting 1920 × 540 bytes later and subtract that displacement from the local luma byte offset. The UV view starts at 1920 × 1088. Validate each sampled address against the underlying storage.
3. Translate each local MVD byte offset to PICA texture coordinates. Let `t = byte_offset // 2`, `k = t // 64`, `m = t % 64`. The 8 × 8 texture tile starts at `(8*(k%128), 8*(k//128))`. Add bits 0,2,4 of m packed into x bits 0,1,2 and bits 1,3,5 packed into y. Sample texel centers. Apply the texture-coordinate vertical convention once.
4. Precompute 2 × 2 screen groups. If the bottom-right Y and UV coordinates both equal top-right + bottom-left − top-left, interpolate the rectangle. Otherwise split into two horizontal pairs. Retain the static descriptors in VRAM. Emit rectangles with the geometry shader.
5. Reuse an 80-column strip. At strip origin s add `s*7680 // width` **bytes** to all three view bases and reuse strip-local coordinates. That is a 768-byte step at width 800 and 1,536 at width 400. Translate the rotated viewport for each strip. The lab used viewport (0, width−80−s, 256, 128), clipped to the 240 × width target. Geometry storage fell from 1,437,088 to 143,680 bytes.
6. Bind Y to texture 0 and UV to texture 1. Start with texture 0 green multiplied by 0xff4a4a4a. Four multiply-add stages accumulate texture 1 red, inverse red, alpha and inverse alpha with packed constants 0xff000066, 0xff003400, 0xff810000 and 0xff001900 respectively. Finish by subtracting 0xff452b38 and scaling by four. These are the Citro3D packed values from gpu.h. Compare against the integer oracle below before timing.

```python
l = 298 * (y - 16)
r = (l + 409*(v-128) + 128) >> 8
g = (l - 100*(u-128) - 208*(v-128) + 128) >> 8
b = (l + 516*(u-128) + 128) >> 8
```

Clamp each channel to 0–255. For the unflipped capture the rotated framebuffer index was `i*240 + 231-j`. The matrix and range reflect this oracle. Other input colorimetry can require different coefficients.

## What to check

- Run `python3 tools/test_layout.py` from the repository root. This checks host address calculations for every visible sample at both widths using generated data. It does not run the shader.
- With a single captured padded Y+UV surface, run `python3 tools/mvd_layout.py detile frame.bin visible.nv12`. The tool prints CRC32. For the VP6 AVI captures use `python3 tools/mvd_layout.py flip-vp6 raw.nv12 upright.nv12`.
- Verify orientation and the wide test pattern. The physical result recorded 799 horizontal transitions and no duplicated pairs. The separate 1,194-frame r131 verification job measured maximum RGB channel error 7/255. Exact NV12 CRCs and approximate RGB conversion are different checks.
- During timing, overlap completed-picture rendering with subsequent decoding and retain each surface until its last prediction and GPU use. Record wall time independently. The [r131 timing run](../data/mvd/wide.csv) reached 26.33 FPS. It did not establish panel cadence, live parsing or sustained 30 FPS with audio and Wi-Fi.


## Later independent renderer and negative controls

Direct GPU v2 sampled 268,800 Y/U/V values exactly at 400×224. BT.601 limited-range RGB MAE 0.74818/255, maximum 6; conversion 10.550 ms. Initial float mesh had mapping mismatches; compact short-indexed attempt produced black output and its roughly 5 ms timing is invalid. Y2R padded receive-gap passed sampled YUV and guard checks with RGB565 quantization error at most 1, but CPU extraction cost 14.80/22.11 ms (400/800 wide), plus 5.23/7.24 ms Y2R.

Float-indexed v4 renderer: 89,912 vertices, 176.132 ms one-time mesh generation and 9.677 ms repeated conversion plus 1.5298 ms LCD submission/fence. Repeated draws of one decoded picture, not concurrent full playback. Final picture CRC matched; LCD screenshot not pixel-wise oracle.

Wide revisions r128–r139 explored luma aliases, dual display width, 16-byte indexed controls, geometry shader 32-byte rectangles, VRAM geometry, reusable strips and emitter variants. r132/r135 stock prototypes added actual RGB565-to-LCD rendering and pixel checks. Independent producer and renderer overlap: do not sum overlapping time counters. r131 schedule benchmark excludes audio and networking, and its 800-wide MVD interval already exceeds the 30 Hz budget.

Matched 48/120-picture stock tiled wall rates 28.4780/31.8643 FPS; independent tiled 30.0345/32.1624 FPS. Arena placement and instrumentation differ. Layout gain versus raster is much larger than observed stock/independent gap; no proof of independent-driver speed advantage in full playback.

[Additional presentation data](../data/presentation/) · [Hardware/reference-buffer guide](hardware/).

## Upstream attribution and additional renderer evidence

The padded texture receive-gap technique was studied from [Topos converter.c, commit 06019d1](https://github.com/mockmodular/topos_3ds-video-player/blob/06019d12959a11b1d5a67227dc93ab310db2b901/source/system/util/converter.c#L747-L875); the original r117 notes credit this reference. Citro3D/Citro2D and libctru provide the GPU/platform infrastructure. Our direct native tiled aliases, geometry reuse and measured hardware comparisons are separate original research. The player Y2R selector is unqualified; see [player](../player/).

The independent full-split 400-wide path completed all 1,194 CRC and RGB oracle comparisons, with separate overlap 26.657 versus serial 24.459 FPS timing. A 120-picture VRAM geometry experiment had overlap 27.062 versus serial 25.104 FPS, separate 120/120 correctness run. The 800-wide r131 result remains separate; later r138 emitter optimization reduced P3D time without establishing wall-throughput gain, and r139 was only built in the reviewed checkpoint. [Full-split](../data/mvd/genuine-full-split.json) · [VRAM](../data/mvd/overlap-vram.json) · [Continuation](../data/presentation/continuation-20261227/) · [Source](../research/gpu-presentation/) · [Acknowledgments](../ACKNOWLEDGMENTS.md).

The original r131 800-wide verification and timing jobs are separate. A 400×224 active image is not the same rendering workload as 800×224. 8×4 is the MVD byte-tile geometry, not PICA200 texel tile geometry. Direct GPU sampling selects representative source samples; it is not an output of a full-resolution RGB frame, nor a quality-equivalent arbitrary scaler. Y2R padded transfer-gap is a separate route; conversion results and full-pipeline performance cannot be interchanged. See [benchmark methodology](benchmark-methodology.md).
