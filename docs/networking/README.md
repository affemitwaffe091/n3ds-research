# Networking and decoder interference

[Guides](../) · [Wi-Fi data](../../data/wifi/) · [Memory contention](../memory/)

Networking competes for CPU time, memory bandwidth, caches and service work. The original socket implementation uses a 1,536 KiB ring per stream and curl workers; the ring, curl buffer, IPC SOC pool and advertised TCP window are different quantities. Reusing an idle connection pool is not parallel fetch. Controlled LAN probes distinguish raw TCP, HTTP, HTTPS, RAM copies and in-memory AES-GCM. The AES control is not a complete TLS stack.

## Controlled transport and reservation

At zero Core1 reservation, matched approximately 0.6 MB/s, isolated MVD PP 37.237/37.245 ms; TCP 38.0363, HTTP 38.3381, HTTPS 38.4855, RAM 37.3037, AES-GCM 37.3081. Small isolated screening, no full hybrid CPU load. Under synthetic Core2 trace at ~0.396 MB/s, baseline curl easy 43.9477/43.9756 ms, tuned multi 43.8145/43.8011 (about 0.35% gain). Core1 reservation, affinity and service scheduling are distinct. See original [transport tables](../../data/wifi/transport/) and [interference data](../../data/wifi/).

Receiver quota tests under the fixed trace at ~0.392 MB/s reduced callback bytes during hard AUs by 83.87% using fixture-specific prediction, but mean MVD gain only 0.106%, p95 gain 3.03%, worst latency not improved. Receiver pause does not prove radio quiescence. Event-gap correlation does not prove RF or SDIO cause.

## Network-fed 180-picture fixture

10 physical matched LAN HTTPS cases, exact 59,193,440 received bytes including seeds, 180 sampled picture hashes per run. All start with 1.5 MiB seed. Comparison of continuous easy/multi, parallel ranges, bounded persistent requests and prospective AU-aware deferral. Average active fetch A/B/C/D/E 1.0198/1.0995/1.0847/1.0945/0.8851 MB/s; MVD mean 44.0494/43.9795/44.3577/44.2170/44.1574 ms. Bounded requests reduced logical peak reserve to 1.5 MiB without reducing allocated object memory; AU-aware E caused seven waits totaling 967.79 ms in one run. Proxy consumer holds are not actual LCD/audio playback. [Original matched data](../../data/wifi/video-system.csv).

## Offload and limitations

Atheros AR6014 stock firmware already performs link-layer offload; no verified supported application interface for custom TCP/TLS/checksum execution on the chip. Model-specific Linux port uses legacy metadata; generic newer-chip WMI constants do not prove AR6014 capability. No additional offload throughput attributed to it. PICA200/DSP/hash experiments require exact controls and must not be conflated with radio work. Network-offload v08 FS hardware hashing build installed but no physical result recovered; v07 remains the earlier qualified checkpoint. Offline NWM/SOC reverse engineering is not physical throughput verification. No firmware or system binaries archived.

In real hybrid playback, a full compressed queue can coexist with decoded-reserve starvation. Prior controlled stress identified large dirty CPU writes and DMA contention as plausible mechanisms. The observed Wi-Fi interference does not prove a specific hardware bus cause. The actual r148/r157 playback limitations are in the [hybrid guide](../hybrid-decoding/).

The per-strategy network-fed rates are arithmetic means of two runs; fetch MB/s is decimal bytes/s during active fetch, not including seed/idle by default. The total 59,193,440 bytes is ten transfers of 5,919,344 bytes including seeds, not simultaneously buffered memory. Relative gain in MVD mean latency is not the same as gain in throughput. See [measurement methodology](../benchmark-methodology.md).
