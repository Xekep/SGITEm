# SGITEM Architecture Overview

## Layers

- `app/ui`
  - Qt windows, widgets, event wiring.
  - `MainWindow` is the composition root for UI components and delegates flows.

- `app/presentation/controllers`
  - UI orchestration and routing:
    - `TabFlowCoordinator`
    - `ContextMenuCoordinator`
    - `WorkTabController`
    - `CalibrationTabController`
    - `PrimarySettingsTabController`
    - `HeaderDragSelectionController`
    - `StatusBarCoordinator`
    - `PrimarySettingsCoordinator`
    - `PollingOrchestrationController`
    - `CommandPipelineController`
    - `OperationQueueController`

- `app/presentation/presenters`
  - Table rendering and UI transformation logic without transport concerns.
  - Includes polling row styling, settings/polling presenters, validation presenters.

- `app/features`
  - Use-case level composition over controllers/presenters.
  - `polling` and `primarysettings` features encapsulate scenario logic.

- `device`
  - Backend protocol sessions, transport, protocol fallback behavior.

- `workflow`
  - Mode/state enums and workflow state machine primitives.

## Protocol extensibility

- Protocol probing/selection is decoupled from table rendering.
- Deprecated protocol handling is modeled in UI state (`DeviceUiState`).
- Adding another protocol should primarily touch `device` and probing strategy, not UI orchestration.

## Operation pipeline

- All queued operations are enqueued through `CommandPipelineController` into `OperationQueueController`.
- Polling ticks consume queue requests through `PollingFeature` contexts.

## MainWindow role (current)

- Initializes UI and composes dependencies.
- Owns Qt signal/slot bindings.
- Delegates major flows to coordinators and presenters.

## Tab split status

- Work tab actions are routed via `WorkTabController`.
- Calibration tab actions are routed via `CalibrationTabController`.
- Primary settings read/write/finalize flow is routed via `PrimarySettingsTabController`.
- Temp compensation chart dialog creation is moved to `TempCompChartService`.

## Next decomposition candidates

- Move chart dialog construction from `MainWindow::showTempCompChartFromContext` into a dedicated UI factory/service.
- Move remaining table interaction handlers into focused controllers.
- Add unit tests around coordinator decision branches.
