# Incremental MVC software stream adapter

[Driver index](../) · [Independent MVC evidence](../../../docs/independent.md)

Original wrapper and test around the edge264 reference decoder. It retains fragmented Annex-B NAL boundaries and emits synchronous display-order NV12 pairs. Original tests covered a nine-pair MVCDS-4 fixture, seven fragment sizes, callback rejection and input/output bounds. UBSan tested the wrapper, not the prebuilt library; ARM compilation only covered the wrapper object. This is SOFTWARE reference infrastructure, not independent hardware MVC or 3DS playback. Build requires the original edge264 header/library and locally supplied fixture/oracles; they are not redistributed. See the [attribution guide](../../../ACKNOWLEDGMENTS.md).
