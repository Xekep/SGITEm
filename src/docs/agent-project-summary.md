# SGITEm: рабочее саммари (для разработки)

## Что это
- Desktop-приложение на Qt 6/C++23 для настройки, опроса и градуировки приборов SGITEm по COM-шине.
- В репозитории два exe:
  - `SGITEM.exe` (основной UI + опрос/запись устройств).
  - `KeyGen.exe` (генератор/проверка ключей лицензий + API к БД ключей).

## Сборка и запуск
- CMake-проект в `src/`, выход в `src/build`.
- Версия инкрементится автоматически через `src/tools/increment_build.cmake` и `.state/build.txt`.
- Главный CMake: `src/CMakeLists.txt`.
- Точка входа SGITEM: `src/main.cpp`.
- Точка входа KeyGen: `src/keygen/main.cpp`.

## Слои SGITEM (по факту кода)
- `app/ui/windows/mainwindow.*`
  - Композиционный root UI, таймеры, signal/slot, связывание контроллеров/презентеров/feature.
  - Все табы: рабочий режим, первичные настройки, градуировка.
- `app/features/*`
  - Сценарная оркестрация (polling, primary settings, windows).
- `app/presentation/controllers/*`
  - Координация потоков (polling engine/orchestration, очереди операций, контекстные меню, табы).
- `app/presentation/presenters/*`
  - Трансформация состояния в UI, валидация/отрисовка/статус.
- `device/*`
  - Транспорт и сессии устройств (`DeviceBackend`, `DeviceSession`, threaded sessions).
- `protocol/*`
  - Modern/Legacy протоколы, registry/strategy, codec, fallback, write/read.
- `workflow/*`
  - Машина режимов опроса/записи/сбросов.

## Ключевой runtime-поток
- `MainWindow` запускает 2 тика (`timerOverflow1`, `timerOverflow2`):
  - settings-поток (dedicated session index = 16),
  - range/polling-поток (таблицы work/calibration).
- Оба потока проходят через `PollingOrchestrationController` -> `PollingFeature` -> `PollingEngineController`.
- Операции записи/сбросов ставятся в `OperationQueueController`; запуск через `OperationQueuePresenter`.
- Текущий режим хранится в `workflow.currentMode` (`workflow/workflowtypes.h`).

## Протоколы и шина
- В `SgitemProtocol` зарегистрированы modern + legacy через `ProtocolRegistry`.
- Чтение: modern-first c fallback на legacy (если fallback разрешен в настройках).
- Запись: канал выбирается `ProtocolWriteStrategy` по активному протоколу/состоянию.
- В `DeviceBackend` есть write-barrier для half-duplex шины:
  - на write блокируются чтения других сессий,
  - принудительный drain/quiet window перед write.

## Что уже зафиксировано в docs
- Архитектура: `src/docs/architecture-overview.md`.
- Runbook: `src/docs/RUNBOOK.md`.
- План рефакторинга протоколов: `src/docs/n-protocol-refactor-plan.md`.
  - Шаги 1-4 выполнены, 5-8 pending.
- Регресс чеклист: `src/docs/regression-checklist.md` (много ручных hardware-check пунктов pending).
- Freeze notes: `src/docs/refactor-freeze-notes.md`.

## Важные практические наблюдения
- `MainWindow` остается очень большим и все еще содержит значимую часть orchestration.
- `DeviceBackend` специально вынесен в worker thread; снапшоты состояния синхронизируются через mutex.
- Для legacy write используются дополнительные проверки свежести/валидности raw payload, чтобы снизить риск порчи данных.
- Для первичных настроек в UI есть unified table + синхронизация с legacy-полями.

## KeyGen модуль
- UI и логика в `src/keygen/*`.
- Доступ к API через `Requester` (`QNetworkAccessManager`), токен в header `Authorization: token ...`.
- По умолчанию API host/port:
  - `SGITEM_KEYGEN_API_HOST` (default `192.168.0.89`)
  - `SGITEM_KEYGEN_API_PORT` (default `8080`)
- Web-часть (PHP/SQL) лежит в `src/keygen/web/*`.

## Где смотреть в первую очередь при типовых задачах
- Проблемы UI-потоков/кнопок/табов: `app/ui/windows/mainwindow.cpp` + `app/presentation/controllers/*`.
- Проблемы опроса/режимов: `workflow/*`, `pollingfeature.*`, `pollingenginecontroller.*`.
- Проблемы COM/подвисаний/параллелизма: `device/devicebackend.*`, `device/threadeddevicesession.*`.
- Проблемы modern/legacy/fallback/записи: `protocol/sgitemprotocol.*`, `protocol/protocolregistry.*`, `protocol/protocolwritestrategy.*`.
