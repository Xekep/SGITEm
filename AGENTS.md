# SGITEm Agent Notes

## Project Summary
- `SGITEm` is a desktop utility for setup, polling, diagnostics, activation, and calibration of SGITEm gas detectors.
- The app works with mixed fleets:
  - modern protocol devices
  - legacy protocol devices
- Main user flows:
  - continuous polling over shared serial bus
  - primary settings read/write
  - addressed and broadcast reset flows
  - single and batch calibration
  - temperature correction
  - trend/system-info/characteristic windows

## Main Stack
- Language: `C++`
- UI: `Qt Widgets`
- Build system: `CMake`
- Windows packaging: `Inno Setup`
- Key generation/web helper code:
  - desktop `Qt`
  - web `PHP`

## Runtime Architecture
- `MainWindow` is the shell, but domain logic should stay outside it whenever practical.
- Preferred layering:
  - `ui`
  - `features / orchestrators / presenters`
  - `device session manager / backend`
  - `protocol`
- Shared serial bus behavior matters:
  - writes must respect exclusive write windows
  - mixed polling/write flows must not race each other
  - legacy and modern behavior must be handled explicitly, not by accident

## Programming Principles
- Keep behavior explicit and boring.
- Prefer small targeted fixes over broad refactors in hot paths.
- Do not introduce async complexity into serial/polling/write lifecycle unless the gain is very clear and validated on hardware.
- Preserve working operator UX over architectural purity.
- Avoid hidden state transitions. If a workflow state changes, it should be easy to trace.
- New abstractions must reduce coupling, not just move code around.

## Performance and Stability Rules
- Polling must stay responsive under mixed modern/legacy traffic.
- Never add blocking UI waits around worker/backend operations unless bounded and justified.
- Loading/progress dialogs must always have a deterministic completion path.
- Batch operations must not interfere with normal polling visuals more than necessary.
- Prefer cached snapshot reads for UI over synchronous worker queries.

## UI / UX Rules
- Gray row means stale or not currently trustworthy data.
- Do not silently repaint rows to white during tab switches or batch operations.
- `*` near concentration is a warning marker, not decoration.
- For `CH4`, the characteristic is expected to be logarithmic-like:
  - if the curve bends in the wrong direction, concentration must also be marked with `*`
- Avoid duplicated status text in multiple places.
- Keep operator actions obvious and reversible where possible.

## Device Rules
- Modern protocol is primary.
- Legacy fallback must be deliberate and stable.
- Broadcast-only operations for legacy must be treated as such in both code and UX.
- Any logic touching write confirmation, reset flows, or calibration must be treated as high-risk and verified carefully.

## Practical Workflow
- Before changing polling/write/reset logic, inspect the current call chain end-to-end.
- After risky runtime changes, run:
  - `build_debug.bat`
  - targeted smoke/manual regression on affected flow
- Keep commits scoped by behavior, not by file type.

## Safe Refactor Scope
- Safe by default:
  - UI layout tweaks
  - typed `connect` in UI code
  - small helper extraction without behavior changes
  - string/codepage cleanup
  - docs and runbook updates
  - snapshot-based UI optimizations that do not alter protocol semantics
- Higher-risk and should be changed only with hardware validation:
  - `devicebackend.cpp`
  - `protocol/modern/*`
  - `protocol/legacy/*`
  - write confirmation / idle / barrier logic
  - broad `workflow` state-machine refactors

## What to Avoid
- Broad "cleanup" passes in serial/protocol/write code without hardware validation.
- Refactors that increase lifecycle complexity around:
  - port open/close
  - polling start/stop
  - write completion
  - reset confirmation
- Mixing ownership changes, workflow changes, and UI changes in one patch unless unavoidable.
