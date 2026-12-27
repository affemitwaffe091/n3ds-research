# Nintendo MVD service command inventory

[Guides](../) · [Stock decode recipes](../stock-mvd.md) · [Output layout](../presentation.md)

All 33 command identities, headers and wire parameters originate from **TuxSH's reverse engineering**, not from this project's discovery: [mvd-investigation-cleaned-up](https://github.com/TuxSH/mvd-investigation-cleaned-up). Local reference mvd-investigation commit c9c5c9868a5b42f7d5d81bec02081d99529d2a39 (RE/mvd-std.md). 'Observed' means a command participates in a recorded recipe, not independently exhaustive parameter coverage. Other commands need individual trace qualification.

| ID | IPC header | Purpose | Request | Reply | Our evidence classification |
|---|---|---|---|---|---|
| `0x01` | `0x00010082` | Initialize | client work-buffer VA, size; process handle | result | Observed in managed decode/PP recipes |
| `0x02` | `0x00020000` | Shutdown | — | result | Observed in managed decode/PP recipes |
| `0x03` | `0x00030300` | CalculateWorkBufSize | 12-word packed request; see recovered ABI reference | result, byte count | Recovered ABI; individual physical coverage not established here |
| `0x04` | `0x000400C0` | CalculateImageSize | width, height, output format | result, byte count | Recovered ABI; individual physical coverage not established here |
| `0x05` | `0x00050100` | H264Initialize | s8 noOutputReordering, s8 freezeConcealment, s8 displaySmoothing, referenceFrameFormat | result | Observed in managed decode/PP recipes |
| `0x06` | `0x00060000` | H264EnableMvc | — | result | Physical service rejection before MVC submission |
| `0x07` | `0x00070000` | H264Release | — | result | Observed in managed decode/PP recipes |
| `0x08` | `0x00080142` | H264Decode / ProcessNALUnit | stream VA, bus address, size, picture ID, skipNonReference; process handle | result, current stream VA, current bus address, bytes left | Observed in managed decode/PP recipes |
| `0x09` | `0x00090042` | H264NextPicture / ControlFrameRendering | s8 endOfStream; process handle | result, 0x40-byte picture | Observed in managed decode/PP recipes |
| `0x0A` | `0x000A0000` | H264GetInfo | — | result, 0x40-byte info | Observed in managed decode/PP recipes |
| `0x0B` | `0x000B0000` | H264Peek | — | result, 0x40-byte picture | Recovered ABI; individual physical coverage not established here |
| `0x0C` | `0x000C0100` | Vp8Initialize | u8 format, s8 freezeConcealment, frame-buffer count, referenceFrameFormat | result | Observed in managed decode/PP recipes |
| `0x0D` | `0x000D0000` | Vp8Release | — | result | Observed in managed decode/PP recipes |
| `0x0E` | `0x000E0202` | Vp8Decode | 8-word VP8DecInput; process handle | result, one output word | Observed in managed decode/PP recipes |
| `0x0F` | `0x000F0042` | Vp8NextPicture | s8 endOfStream; process handle | result, 0x40-byte picture | Observed in managed decode/PP recipes |
| `0x10` | `0x00100000` | Vp8GetInfo | — | result, 0x28-byte info | Observed in managed decode/PP recipes |
| `0x11` | `0x00110000` | Vp8Peek | — | result, 0x40-byte picture | Recovered ABI; individual physical coverage not established here |
| `0x12` | `0x001200C0` | Vp6Initialize | s8 freezeConcealment, frame-buffer count, referenceFrameFormat | result | Observed in managed decode/PP recipes |
| `0x13` | `0x00130000` | Vp6Release | — | result | Observed in managed decode/PP recipes |
| `0x14` | `0x001400C2` | Vp6Decode | stream VA, bus address, size; process handle | result, one output word | Observed in managed decode/PP recipes |
| `0x15` | `0x00150042` | Vp6NextPicture | s8 endOfStream; process handle | result, 0x24-byte picture | Observed in managed decode/PP recipes |
| `0x16` | `0x00160000` | Vp6GetInfo | — | result, 0x24-byte info | Observed in managed decode/PP recipes |
| `0x17` | `0x00170000` | Vp6Peek | — | result, 0x24-byte picture | Recovered ABI; individual physical coverage not established here |
| `0x18` | `0x00180000` | PpInitialize | — | result | Observed in managed decode/PP recipes |
| `0x19` | `0x00190000` | PpRelease | — | result | Observed in managed decode/PP recipes |
| `0x1A` | `0x001A0000` | PpGetResult / standalone conversion | — | result | Observed in managed decode/PP recipes |
| `0x1B` | `0x001B0040` | PpEnableCombinedMode | u8 decoder type | result | Observed in managed decode/PP recipes |
| `0x1C` | `0x001C0000` | PpDisableCombinedMode | — | result | Observed in managed decode/PP recipes |
| `0x1D` | `0x001D0042` | PpGetConfig | size word; writable mapped buffer | result; returned mapped-buffer descriptor/address | Recovered ABI; individual physical coverage not established here |
| `0x1E` | `0x001E0044` | PpSetConfig | size word; process handle; readable mapped buffer | result; returned mapped-buffer descriptor/address | Observed in managed decode/PP recipes |
| `0x1F` | `0x001F0902` | SetupOutputBuffers | count, 17 VA pairs, per-buffer size; process handle | result | Observed in managed decode/PP recipes |
| `0x20` | `0x00200002` | GetNextOutput | process handle | result, luma/RGB client VA, chroma client VA | Observed in managed decode/PP recipes |
| `0x21` | `0x00210100` | OverrideOutputBuffers | current luma VA, current chroma VA, replacement luma VA, replacement chroma VA | result | Recovered ABI; individual physical coverage not established here |

## Reply structures and lifecycle

See [stock guide](../stock-mvd.md) for initialization, events (0x00017000–0x00017004), packet packing, normal draining/release and 25,602,240-byte 1080p work configuration. Transport success differs from picture readiness.

Recovered H.264 info and picture replies each 64 bytes. Info contains stored dimensions, color range/matrix, crop, output pixel format, aspect, monochrome/interlace, DPB storage mode and buffer counts. Picture contains stored dimensions/crop, output VA and bus address, ID/IDR, concealment, field state, MVC view and layout byte. VP8 info 40 bytes and picture 64 bytes, separate luma/chroma addresses and strides; VP6 info/picture 36 bytes each. VP6/VP8 info includes a success-path zero byte with padding, not a proven semantic field. Peek/dequeue need not fill identical fields. Use actual reference layout and crop.

Linked/separate PP paths produced matching 64×64 VP8 YUYV outputs (65,536 bytes); summed IPC times 21.2323 vs 22.7448 ms for eight frames. First 720p linked attempt received ordinary no-picture-ready, not decoder rejection. A bounded PP DMA test compared all 8,192 destination bytes to an independent oracle with unchanged input and guards; not general decoder DMA isolation. Two normal service sessions (four 64×64 pictures, 24,576 bytes exact) established lifecycle behavior, not independent ownership.

Original source analysis and recovered libctru declarations remain authoritative static references for full structure offsets. No Nintendo binaries or IDA database redistributed.

The recovered command ABI is TuxSH’s prior work, and our additional contribution is physical validation and practical implementation of selected paths, not discovery of all 33 commands. [Acknowledgments](../../ACKNOWLEDGMENTS.md) · [Contributions](../../CONTRIBUTIONS.md).

The MVC command 0x06 returned 0xD9617384 after AVC initialization. See [status and result codes](../hardware/status-and-results.md) and [the MVC evidence](../independent.md). The recovered software MVC capability gate is distinct from measured synthesis/fuse bits.
