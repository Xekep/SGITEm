# Regression Smoke Report (No Hardware)

Date: 2026-02-20  
Revision: `ed40a84`

## Executed checks

1. Build
- Command: `cmake --build src/build -j 8`
- Result: PASS

2. Application startup smoke
- Command: launch `src/build/SGITEM.exe`, wait 4 seconds, verify process is alive, terminate process
- Result: PASS (`START_OK_RUNNING`)

## Not covered in this smoke run

- Polling behavior with real devices (modern/legacy fallback).
- Read/write primary settings to devices.
- Calibration/reset flows on real line.
- Trend/system info live updates with active polling.
- End-to-end access-right checks with real license scopes.

## Conclusion

The build and basic startup are healthy.  
Production readiness still depends on manual hardware regression from `docs/regression-checklist.md`.

