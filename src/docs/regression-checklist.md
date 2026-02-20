# SGITEM Regression Checklist

Date: 2026-02-20

## Build and startup
- [x] Configure/build `src/build` succeeds for SGITEM.
- [ ] Manual launch of `SGITEM.exe`.
- [ ] Manual close with opened child windows (trend/system info) exits process fully.

## Polling and protocols
- [ ] Start/stop polling on work tab.
- [ ] Start/stop polling on calibration tab.
- [ ] Switching work <-> calibration keeps polling continuity.
- [ ] Modern-first probing with legacy fallback on no response.
- [ ] Legacy disabled setting blocks legacy probing.
- [ ] Legacy device rows marked as deprecated (yellow), no-reply rows red.

## Primary settings
- [ ] Read settings by dedicated address.
- [ ] Address `0` behavior on primary settings (broadcast read path).
- [ ] Write allowed fields by license scope only.
- [ ] CO/CH4 switching updates dependent fields and defaults.
- [ ] Temp compensation write blocked for CO.

## Calibration and resets
- [ ] Calibrate selected rows only.
- [ ] Calibrate polled rows mode when selection mode disabled.
- [ ] Legacy calibration reset (no address corruption).
- [ ] Toolbar broadcast reset works during polling.
- [ ] Context menu reset is addressed (not broadcast).

## Windows and context menus
- [ ] Trend window opens by double click for eligible rows only.
- [ ] System info opens from context menu and updates while polling.
- [ ] Access-gated menu items follow license capabilities.

## Status bar
- [ ] Shows pending/query/response transitions without stale text.
- [ ] No misleading `N/A` spam in normal polling flow.

## Current automated status
- Build: PASS (`cmake --build src/build -j 8`)
- Startup smoke (no hardware): PASS (`SGITEM.exe` started and stayed alive for 4s)
- Revision under check: `ed40a84`
- Manual scenario execution: PENDING (requires hardware stand)
