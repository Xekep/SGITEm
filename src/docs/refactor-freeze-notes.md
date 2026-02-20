# Refactor Freeze Notes

Date: 2026-02-20

## Scope completed (without unit tests)

- Main window decomposition continued:
  - tab transition orchestration extracted;
  - context menu routing extracted;
  - status bar updates centralized;
  - primary settings tab flow routed via dedicated controller;
  - work/calibration tab handlers extracted;
  - temp compensation chart moved to dedicated UI service.

- Polling and workflow orchestration:
  - timer tick routing extracted to polling orchestration controller;
  - command queue access unified via command pipeline controller.

- UI state modeling:
  - polling row rendering now uses `DeviceUiState`.

- Technical debt cleanup:
  - tab-agnostic poll count API simplified;
  - naming normalization for status bar members;
  - no TODO/FIXME/HACK markers in `app`/`device` trees.

## Threading/UI blocking check (static)

- No explicit sleeps/event-loop blocking in UI layer detected.
- Serial blocking read is encapsulated in backend (`serial.waitForReadyRead`), not directly in UI handlers.
- Snapshot access in backend remains mutex-protected.

## Verification

- Build: PASS (`cmake --build src/build -j 8`).
- Working tree: clean at freeze point.
- Manual hardware regression: pending via `docs/regression-checklist.md`.
