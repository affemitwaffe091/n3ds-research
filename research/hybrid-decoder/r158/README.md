# r158 source snapshot

[Hybrid source index](../) · [Architecture](../../../docs/hybrid-decoding/)

Original selected GPL source files; see [license](LICENSE). Integration requires the original application and dependency versions.

Run the portable suite from the repository root with `python3 tools/verify_host.py`. The restored original headers and test helpers make 16 C test programs and two Python test suites self-contained. The spatial-direct test additionally needs the exact FFmpeg source tree checked by `tools/test-r133-spatial.py` (see its three SHA-256 pins). Supply it to the root runner with `--ffmpeg /path/to/FFmpeg`. No generated FFmpeg extracts are distributed. These are host algorithm, bounds and receipt tests, not ARM timing or LCD verification.

The audit also ran the optional pinned-source test successfully: 300,000 macroblock cases each for flags 3 and 7, with exact tested reference/MV/type/subtype equality.
