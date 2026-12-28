# New 3DS module maps

[Measurement notes](../) · [Build identities and segment layout](builds.json) · [Importer](../../../../tools/import_module_labels.py)

These static maps describe four individual ARM11 module builds. Each uses a text base of `0x00100000`. Select by **expanded code SHA-256** in the build file. A system update number or region alone cannot establish a match. Addresses are hexadecimal virtual addresses. Keep leading zeros when loading tables.

| Module | Title ID | Version | Candidate labels | Direct edges | Dispatch evidence |
|---|---|---:|---:|---:|---|
| PTM | 0004013020002202 | 11264 | [742](ptm/symbols.tsv) | [1,536](ptm/edges.tsv) | [104 cases](ptm/dispatch.tsv) |
| MCU | 0004013020001f02 | 9216 | [248](mcu/symbols.tsv) | [495](mcu/edges.tsv) | [161 branches](../power/branch-inventory.tsv) |
| PDN | 0004013000002102 | 2048 | [101](pdn/symbols.tsv) | [97](pdn/edges.tsv) | [5 service handlers](pdn/services.json) |
| MVD | 0004013020004102 | 1024 | [677](mvd/symbols.tsv) | [1,231](mvd/edges.tsv) | [107 switch entries](mvd/dispatch.tsv) |

## Start with PTM

The expanded image has 61,440 bytes, including 50,416 bytes of text. Its SHA-256 is `920abbf491f85333fdfda1fcd65f6dc156de0c873ce4f0b0b287f94ac9d9d8aa`. The original entry map spans `00100000` through `0010c4d8`. Treat it as an annotation aid for mixed ARM and Thumb code. Two switch-heavy entries lacked a complete decompilation.

1. Browse [43 case entries](ptm/highlights.tsv) covering time, alarms, indicators and power telemetry. The full dispatch matrix includes four default cases. A command ID is local to a service group. A case entry may lie inside a function.
2. Follow the [case-local call sites](ptm/case-calls.tsv) into the [role index](../ptm/roles.csv). The initialization group describes startup logic. Call sites can recur across cases, and some targets lack a mapped procedure.
3. Look up the eight-digit candidate ID in [fields.jsonl](ptm/fields.jsonl). Each line gives one candidate with 19 fields, each carrying a value, confidence and scope. These include argument and output descriptions, types, status meanings, structures, enums, units, side effects, service relationships, callers, dependencies, application relevance and documentation references. The [four extra candidates](ptm/additional.jsonl) remain separate from all main-map totals and imports.

For example, the `ptm:gets` case `0x401` starts at `0x10a6d6`. Compare its time-read path with the [UTC lifecycle](../ptm/lifecycle.tsv) and [observed getter results](../ptm/getters.json). Static reachability alone cannot explain the live error.

Purpose grades comprise 113 confirmed, 53 strongly inferred and 576 partially understood. A confirmed local role does not recover the original symbol or establish a complete ABI. Only four structure fields are confirmed. The other 738 are unknown. Missing values cannot establish absence of parameters or effects. Public service descriptions draw on [3dbrew](https://www.3dbrew.org/wiki/PTM_Services). Complete IPC headers, bitfields and layouts remain unresolved for PTM.

## Import labels

Use a copy of an analysis database created from the matching raw expanded image loaded at the stated base. Keep this directory intact. In Ghidra run the Python script through Script Manager with the Jython provider. In IDA run it as an IDAPython script. Choose the desired module's `symbols.tsv` when prompted. The script checks the original input digest, base and map bytes, then skips unmapped addresses and existing user names. Preserve LF endings for checksums.

Labels use a module prefix and address to disambiguate descriptive names. Generic candidate labels mark entries without a reviewed name. The importer leaves instruction mode, function boundaries and types unchanged. Its two API paths were exercised with test doubles. Native GUI integration remains unverified.

## Other evidence and limits

- [MCU services](mcu/services.json) trace the ARM11 service layer and eight bounded status paths. [Receiver evidence](mcu/receiver.json) covers shared state. Embedded controller firmware is outside this analysis.
- [PDN roles](pdn/roles.tsv) give per-entry rationale and confidence. The graph uses the recorded direct callee lists.
- [MVD dependencies](mvd/dependencies.json) combine phase 19 and 27 inventories. [Case comparisons](mvd/stock-vs-public-cases.json) corroborate 33 handlers from [TuxSH's original work](../../../../docs/ipc/). Switch indices include converter groups. [Workspace estimates](mvd/worksize-parity.json) model ordinary dimensions only. Thumb function pointers in [the service table](mvd/services.json) can have bit zero set.
- Edges are unique ordered pairs within a module. PTM includes recorded tail transfers. MCU and MVD include direct calls and unconditional jumps between distinct known entries in the same source inventory. Indirect paths can be missing. Counts across modules reflect different analyses.

[Source fingerprints](inputs.json) identify analysis inputs by workspace-relative path. [Checksums](checksums.json) cover exported data. Run `python3 verify.py` at repository root for offline validation. This export excludes binary images, instruction listings, private decompilations and per-body digests.
