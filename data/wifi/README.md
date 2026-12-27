# Wi-Fi interference on New 3DS

[Measurement index](../) · [Repository home](../../)

These are separate controlled LAN experiments. The hybrid CPU pressure is synthetic. The results cannot be combined directly with the display benchmarks.

- [Qualified runs](qualified.csv) and [controls](controls.csv) record MVD operation times and application delivery rates. Compare actual rates during decode. A matched flag describes the rate criterion. Controls include idle and worker-only cases.
- [Zero reservation](zero.csv) uses a 0% Core 1 application reservation; it has mode, pressure, method, recv/send, rate and matched fields, not a budget column. The separate [controls](controls.csv) table includes budget (Core 1 reservation percent) and mode codes 0 idle, 1 HTTP, 2 HTTPS, 3 copy, 4 authenticated decryption, 5 raw TCP, 6 sleeping worker and 7 compute worker. Do not interpret method and mode as the same enumeration. Rate in zero.csv is bytes/s; mean/p95/maximum are milliseconds.
- [Network-fed runs](video-system.csv) use a 5,919,344-byte object containing 180 H.264 pictures and an initial 1.5 MiB buffer. Each strategy ran twice. A uses the original transport settings, B optimized persistent HTTPS, C parallel connections, D watermarks and E decoder-aware scheduling. Only E recorded input stalls in this sample. The proxy metrics model presentation and do not measure an LCD.

The network-fed tests verified the downloaded object and sampled picture hashes. Compare input stalls and latency together. A lower decoder time can reflect receiving fewer bytes. Preserve the unmatched runs when reviewing latency spikes. Each file retains original row order and test indices. Host job identifiers are omitted.

[Additional transport and core placement](transport/) · [Per-AU interference](interference/) · [Networking guide](../../docs/networking/).
