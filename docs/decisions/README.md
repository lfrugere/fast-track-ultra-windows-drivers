# Architecture decision records

[Project home](../../README.md) · [Architecture](../architecture/overview.md) · [Test strategy](../testing/strategy.md)

An architecture decision record (ADR) explains a choice, the alternatives considered and the evidence that could change it. Status describes a design decision. It does not claim that code has shipped or passed hardware tests.

| ADR | Decision | Status |
| --- | --- | --- |
| [0001](0001-use-rust-and-cpp.md) | Keep the Rust engine and a thin C++ ASIO adapter | Accepted |
| [0002](0002-use-libusbk.md) | Use libusbK on the desktop interface function | Accepted |
| [0003](0003-implicit-feedback.md) | Derive playback packet sizes from capture | Accepted |
| [0004](0004-containerized-builds.md) | Build in disposable Podman containers and test hardware on Windows | Superseded by [0011](0011-native-windows-builds.md) |
| [0005](0005-single-repository.md) | Organize one repository under `src/` with shared libraries in `src/libs/` | Accepted |
| [0006](0006-plug-and-play.md) | Enable automatic device availability with an optional panel | Accepted requirement, proposed service |
| [0007](0007-mixer-ownership.md) | Give mixer writes one owner and track uncertain state | Proposed |
| [0008](0008-windows-audio.md) | Provide standard Windows audio endpoints | Accepted goal, driver model open |
| [0009](0009-windows-signing.md) | Separate application signing from driver package signing | Proposed |
| [0010](0010-multiclient-audio.md) | Share the interface between ASIO and Windows Audio in v1.0.0 | Accepted goal, engine placement open |
| [0011](0011-native-windows-builds.md) | Build natively with portable Windows tools | Accepted |

## Maintaining the record

Use **Accepted** for the design baseline, **Proposed** for an approach awaiting a decision or experiment and **Deferred** for work deliberately left open. For a changed decision, add a numbered record and link both records using **Superseded by** and **Supersedes**. Preserve the earlier rationale.

Keep the [overview](../architecture/overview.md), [component contracts](../architecture/components.md), [layout](../architecture/repository-structure.md) and public README consistent with the decision. Record actual test outcomes separately from design intent.
