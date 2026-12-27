# Evidence serialization and analysis (v048)

[Driver index](../) · [Standalone results](../../../docs/hardware/standalone.md)

Portable evidence writer, test and offline analyzer preserved byte-for-byte. The format records origin, stage, JSON metadata, bounded raw bytes, completion marker and CRC32. CRC is not authentication; a source label alone cannot establish physical provenance. The writer depends on a caller-provided storage-safe condition. No filesystem adapter, bridge collector, raw captures or hardware dispatch included.

Host test: compile evidence.c and test_evidence.c with a C11 compiler, run in an empty temporary directory. The test creates synthetic records. Analyze existing lawful local captures with analyze.py (requires matching fixture manifest and locally supplied oracles); consult its help. Original v048 cross-compilation and synthetic transport were not standalone physical storage qualification.

The original analyzer defaults expect fixture-manifest.json and compare_sequence.py expects sequence-manifest.json; these local manifests/oracles are not distributed. Supply an explicit local manifest using --manifest (see --help) rather than assuming this archive contains the media or all dependencies.
