# Decoder status and service results

[Hardware](./) · [IPC](../ipc/) · [Codecs](../codecs.md)

Use eight uppercase hexadecimal digits for 32-bit values in new prose; original logs retain original formatting. Hardware status is not a Nintendo IPC Result. The public [Linux v6.12 G1 register definitions](https://github.com/torvalds/linux/blob/v6.12/drivers/media/platform/verisilicon/hantro_g1_regs.h) give the following decoder-interrupt fields:

| Observed hardware status | Set bits | Interpretation |
|---|---|---|
| 0x00001100 | DEC_RDY_INT (12), DEC_IRQ (8) | Decoder ready interrupt observed; acceptance also requires integrity and pixel oracle checks. |
| 0x01001100 | DEC_PIC_INF (24), DEC_RDY_INT (12), DEC_IRQ (8) | Ready plus picture-information flag, observed on B pictures in the 48-picture tests; the additional bit alone does not establish a specific picture type generally. |
| 0x00010100 | DEC_ERROR_INT (16), DEC_IRQ (8) | Decoder error observed; cause not encoded by this bit pair. |
| 0x00000000 | no listed bits | In a sampled cleared/idle state, not positive proof that all DMA has drained. |

Other public fields include DEC_TIMEOUT (18), DEC_SLICE_INT (17), DEC_ASO_INT (15), DEC_BUFFER_INT (14), DEC_BUS_INT (13), DEC_IRQ_DIS (4), DEC_E (0). This is a naming reference, not a claim that every field has been independently exercised. Error/completion tests in archived host code are simulated unless explicitly linked to physical evidence.

The stock service uses codec events 0x00017000–0x00017004 (OK, stream processed, picture ready, picture decoded, headers ready). Transport results, native decoder events and raw hardware status are different domains. A successful result is not necessarily a ready picture.

The MVC enable Result 0xD9617384 decodes using [libctru result.h](https://github.com/devkitPro/libctru/blob/0a376398d19505df3c236342827a3a72a42dd41e/libctru/include/3ds/result.h): level 27 (permanent), summary 11 (internal), module 92 (MVD), description 900. The native unsupported-format meaning follows the [recovered MVD result mapping](https://github.com/TuxSH/mvd-investigation/blob/c9c5c9868a5b42f7d5d81bec02081d99529d2a39/RE/memory-and-results.md), not the generic summary enumeration. Do not equate the result level name with hardware permanence.

[Legacy physical submissions](../../data/codecs/legacy/) returned DEC_ERROR_INT with no observed output changes. This narrows the evidence to a failed tested transaction; it does not identify whether the cause was configuration, software assumptions, hardware capability enforcement, or another mechanism. No enabled physical comparator was available.
