# N-Protocol Refactor Plan

## Goal
Remove protocol-specific branching from UI/presenters, keep protocol selection inside device/protocol layer, and make write operations reliable on shared half-duplex bus.

## Steps
1. Protocol registry
- Register every protocol with metadata: codec, transport channel, deprecated flag, priority.
- Build read probe chain from registry (no hardcoded Modern/Legacy pair).

2. Write strategy
- Resolve write channel by active protocol/session state via strategy object.
- Replace scattered `if (IsModern/IsLegacy)` with centralized strategy usage.

3. Device operation result model
- Introduce `DeviceOpResult` in device state.
- Map protocol-level write completion/errors to unified result codes.

4. Presenter cleanup
- Remove legacy-specific success heuristics from presenters.
- Use only `DeviceOpResult` for write success/failure decisions.

5. Single-writer bus phase
- During write transaction, block new read requests until write is completed/failed.
- Keep polling resume explicit and deterministic.

6. Frame acceptance hardening
- Ignore foreign-address frames in protocol parsers.
- Accept only valid frame shapes needed by specific protocol operation.

7. Operation correlation
- Add operation token (`operationId`) to prevent stale/foreign completion from affecting current operation.

8. Integration test harness
- Fake-port scenarios: mixed modern+legacy polling, interleaved frames, delayed acks, retries.

## Current status
- [x] Step 1 implemented (`ProtocolRegistry`).
- [x] Step 2 implemented (`ProtocolWriteStrategy`) and integrated into `SgitemProtocol`.
- [x] Step 3 implemented (`DeviceOpResult` in `domain::DeviceState`).
- [x] Step 4 implemented for settings/write presenters.
- [ ] Steps 5-8 pending.
