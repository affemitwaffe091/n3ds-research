# Later host-side components

[Host core](./) · [Independent driver progression](../../../docs/hardware/driver-progression.md)

The original portable buffer arena, v034 wire adapter, v036 callback-only owner backend, offline fixed MVC/AVC preparation and completion state bookkeeping are preserved in their original relative source layout. The owner backend requires an authorized platform adapter; none is provided. No hardware privileges, firmware, physical mappings or reset implementation are part of the host tests. The original comments and GPL-2.0 notices on Linux-derived configuration are retained.

Run `python3 test_later.py` from this directory. The script compiles and executes the original tests in a temporary directory, using the existing synthetic AVC fixture. A successful mock fence is not evidence that real hardware writes have drained. The MVC preparation test uses synthetic addresses and compares data only; actual physical evidence is separate.

The later test runner also builds the portable v048 evidence writer and v033 protocol model.
