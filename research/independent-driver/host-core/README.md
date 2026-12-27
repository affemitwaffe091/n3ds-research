# Host-only G1 driver core

[Independent driver research](../)

Original files retained byte-for-byte, including Linux-derived configuration and CABAC data (GPL-2.0-only; original notices preserved; [license](COPYING)). Required public register header originates in [Linux v6.12 Verisilicon](https://github.com/torvalds/linux/tree/v6.12/drivers/media/platform/verisilicon). Project-authored files had no standalone license notice; the archive does not grant a new license. Review rights before redistribution. The combined Linux-derived component is subject to GPL-2.0 terms.

Host tests use a locally generated 64×64 testsrc2 IDR and FFmpeg NV12 oracle, not movie footage. Mock backends simulate completion. No Nintendo software, console connectivity or hardware backend needed.

Run `python3 test_host.py` with C11 compiler and POSIX threads. The script runs original assertions in a temporary directory. [Provenance](../../../data/archive-provenance.json).

[Later portable components and tests](later-components.md).

The [compressed fixture](fixtures/v019-idr64.264) is a 2,450-byte synthetic H.264 IDR generated from FFmpeg testsrc2; the [oracle](fixtures/v019-idr64.nv12) is its 6,144-byte visible 64×64 NV12 decode (4,096 Y + 2,048 interleaved UV). Both originals are fingerprinted in the archive provenance and peer-review manifest. The exact original encoder command was not recovered; do not claim a bit-identical regenerated encode. The optional reference verifier checks a fresh decode of the retained compressed fixture against the retained oracle.
