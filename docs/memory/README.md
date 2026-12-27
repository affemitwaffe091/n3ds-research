# Memory architecture and contention

[Guides](../) · [Data](../../data/memory/) · [Hybrid](../hybrid-decoding/)

New 3DS physical FCRAM is 256 MiB; application budget is a separate partition. The verified stock player release uses 124 MiB, while r122 hybrid physical startup committed the 178 MiB application region (96 MiB ordinary heap and 72,449 KiB initial free LINEAR). LINEAR is a contiguous allocation/address-space convention in FCRAM used for DMA-accessible buffers, not separate silicon; cache coherence and mapping/access permissions still depend on the platform and device. 6 MiB VRAM is distinct. Ordinary heap allocation limits and largest contiguous free block matter as much as total free bytes. The [controlled memory-mode experiment](lifecycle.md) compares startup, shutdown and restart observations for otherwise identical 124/178 MiB packaging.

## Cache and CPU mode

Counterbalanced physical pointer-chase with one node per 32 bytes found approximately 21 ns at 4–8 KiB, 27 ns at 16 KiB, 155 ns at 24 KiB and 241–245 ns above 256 KiB in the initial mode. Explicit PTM modes were independently checked; RSF declarations alone did not guarantee L2 behavior.

| CPU mode | Dependent adds M/s | 512 KiB chase ns | 1 MiB copy MB/s |
|---|---:|---:|---:|
| 0 | 210.3 | 242.1 | 103.3 |
| 1 | 638.0 | 195.3 | 135.3 |
| 2 | 210.6 | 107.5 | 149.8 |
| 3 | 638.2 | 35.4 | 418.4 |

Effective wall timing includes loop and scheduling overhead; not raw DRAM bandwidth. Core 0/2/1 register arithmetic at 30% Core1 reservation measured 210.54/214.00/58.21 M adds/s in initial slow mode. Core3 not tested.

## Matched decode interference

180-AU r117 fixture, fixed integrated MVD PP workload, sampled output hashes and order checks, not all-frame pixel oracle. At explicit 804 MHz/L2, isolated MVD PP 37.259 ms/picture; saturated 4 MiB writes about 76.4 ms (105.1% excess). 8 KiB writes negligible. Core2 arithmetic 37.253 ms, 4 MiB reads 42.376, memcpy 56.534, native-tile gather 44.497, contiguous PPF 52.679, gap PPF 45.043. 512 KiB paced writes 2/5/10 ms yielded 45.313/40.907/39.181 ms, but also lower worker output. No claim that these stress workloads exactly reproduce real hybrid playback.

Both VRAM banks qualified as GPU transfer destinations; earlier CPU stores into unmapped VRAM aborted. Allocation success is not access permission. Reference texture lifetime, cache synchronization and heap fragmentation are separate from physical capacity.

See [controlled data](../../data/memory/) and [hybrid guide](../hybrid-decoding/) for allocation pools and packet ownership.

[Controlled lifecycle measurements](lifecycle.md).

The initial-mode pointer chase reports effective dependent-load latency, not a direct measurement of cache hardware capacity. The 268,111,856 ticks/s conversion is the recorded timer convention; core clock mode and clock gating do not determine the MVD frequency. See [benchmark methodology](../benchmark-methodology.md).
