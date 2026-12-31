# ADR 0007 — Give mixer writes one owner

**Status** — Proposed · [Decision index](README.md)

## Context

The prototype reads the gains from instrument input 1 to outputs 1 and 2, silences the routes for software monitoring and writes the saved values on exit. On the reference unit, gain queries repeatedly returned zero. Zero encodes unity gain. Restoring it could make a previously muted route audible. [Independent observations on firmware 1.51](https://github.com/vjustov/m-audio-fast-track-ultra-macos-driver/blob/main/docs/protocol.md#get-behavior) support this concern.

## Proposal

Let the device service serialize mixer and effect changes. The UI, diagnostics and ASIO adapter request changes through a versioned local interface. Model each route as unknown until there is reliable evidence for its value. Record a successful write as a sent command, distinct from a measured level or a verified hardware state.

Invalidate the session cache on disconnect, reset or loss of control ownership. Restore a temporary setting only when the previous value was known, the same device session is active and no later user change superseded it. If the previous setting is unknown, do not silently override it to start software monitoring. Report the condition and offer explicit routing controls.

## Alternatives and consequences

Independent writes from every tool make restoration ambiguous. Treating every zero as a valid gain risks a level jump. A single owner adds a control dependency, so streaming must tolerate service failure and report a degraded control state.

## Verification

Compare a muted route and a known attenuated route before, during and after monitoring. Test competing changes, failed transfers, panel closure, service restart and unplug during a temporary override. Confirm on hardware that control transfers can coexist with the ASIO and MIDI paths before accepting the proposal.
