# SGITEM Technical Roadmap

Этот документ фиксирует приоритетный технический план после аудита репозитория. Цель — не переписывать рабочую кодовую базу с нуля, а закрыть реальные риски: безопасность activation/keygen, автоматическую проверку protocol/runtime логики, отзывчивость UI и оставшийся архитектурный долг.

## P0 — Activation/keygen security

### 1. Убрать production private key из репозитория

- удалить `src/keygen/keys/activation_private.key` из текущей ветки;
- больше не использовать production private key как тестовую фикстуру;
- убрать генерацию `activation_keypair.h` из обычной сборки `SGITEM`;
- обычный клиент должен содержать только public key, необходимый для проверки лицензий;
- production key generation должна выполняться только на доверенной стороне: сервер/API или специально защищённое административное окружение;
- добавить `.gitignore`/guard, не позволяющий случайно повторно закоммитить private key;
- проверить историю распространения `KeyGenTest` и определить, покидал ли бинарник доверенный круг.

### 2. Ротация production activation key

Если `KeyGenTest` с embedded production private key распространялся за пределы доверенного круга, считать ключ скомпрометированным.

План ротации:

- выпустить новый keypair;
- старый public key оставить только для проверки уже выданных legacy-лицензий на переходный период;
- новые лицензии подписывать только новым private key;
- добавить `keyId`/версию схемы в формат лицензии;
- предусмотреть управляемое завершение поддержки старого ключа.

### 3. Activation format v2

Не ограничиваться заменой `RSA_1024` на больший размер ключа.

Целевой формат:

- канонический payload лицензии;
- `version`;
- `keyId`;
- payload data;
- стандартная цифровая подпись;
- предпочтительно Ed25519 либо RSA-PSS через нормальную криптографическую библиотеку;
- client-side verification только публичным ключом;
- private key никогда не должен попадать в клиентскую сборку, portable archive, CI artifact или test binary.

Для тестов использовать отдельный test-only keypair, который заведомо не принимается production build.

## P1 — CI и автоматическая проверка

### 4. Добавить обычный CI для PR и main

Создать отдельный workflow, запускаемый на:

- `pull_request`;
- `push` в `main`.

Минимальный gate:

- Windows build;
- Linux build;
- `ctest --output-on-failure`;
- проверка отсутствия production private key/private-key markers в исходниках и generated artifacts;
- запрет merge при красном CI.

Packaging/release workflow оставить отдельным от обычного CI.

### 5. Расширить автоматические тесты

Текущих smoke tests недостаточно для runtime/protocol слоя.

Нужен fake/in-memory transport, позволяющий без физического COM-стенда тестировать:

- modern connect/read/write;
- legacy probing/fallback;
- отключённый legacy fallback;
- timeout/no-reply;
- reconnect;
- write barrier на shared half-duplex bus;
- broadcast reset;
- addressed reset;
- cancellation/shutdown во время обмена;
- stale operation token / snapshot refresh;
- конкурентный polling нескольких sessions;
- write result propagation;
- malformed/short protocol payload;
- корректность кодирования/декодирования protocol fields.

Физический `com_bus_smoketest` оставить как отдельный стендовый интеграционный уровень, а не замену unit/integration tests.

## P1 — Runtime и отзывчивость UI

### 6. Убрать blocking read-only RPC из UI path

`DeviceBackend::Invoke()` использует `Qt::BlockingQueuedConnection` для части запросов к worker thread. Это допустимо для редких управляющих операций, но read-only состояние, используемое UI/polling coordination, не должно ждать worker queue.

В cached state перенести минимум:

- port open/closed;
- protocol open state;
- transport busy/idle;
- при необходимости другие часто читаемые runtime flags.

Цель:

- UI читает локальный snapshot/state без синхронного вызова worker thread;
- COM I/O остаётся строго на worker thread;
- открытие/закрытие/опасные mutation-команды могут иметь отдельный явно контролируемый synchronization path;
- проверить отзывчивость UI при timeout, legacy fallback и длинных write flows.

### 7. Добавить latency/regression проверки UI-runtime границы

Зафиксировать сценарии:

- worker занят timeout/retry flow, UI продолжает реагировать;
- переключение вкладок не блокируется обменом;
- открытие контекстного меню/окон не ждёт COM worker;
- polling не вызывает периодических заметных UI stalls.

## P1 — HWID v2

### 8. Сделать fingerprint устойчивее

Текущий HWID зависит от нестабильных входов вроде версии ОС и набора MAC-адресов.

Новый HWID должен:

- иметь явную версию алгоритма;
- использовать минимальный набор стабильных machine identifiers;
- не меняться из-за обычного обновления ОС;
- не зависеть от временных VPN/virtual interfaces;
- иметь понятное поведение при замене сетевой карты;
- поддерживать migration/compatibility path для уже выданных лицензий.

SHA-1 как функция хеширования заменить на современный хеш, но основной акцент сделать на стабильности входных данных, а не только на названии алгоритма.

## P2 — Архитектурная доработка

### 9. Продолжить разгрузку MainWindow

`MainWindow` должен оставаться composition root/shell, а не постепенно собирать обратно orchestration logic.

Выносить только законченные обязанности:

- remaining polling coordination;
- operation launch/feedback glue;
- device-window lifecycle;
- tab-specific state transitions;
- прочие блоки, где `MainWindow` всё ещё одновременно читает domain/runtime state и принимает бизнес-решение.

Не дробить код ради числа файлов. Новый класс вводить только при ясной ответственности и возможности отдельного тестирования.

### 10. Ограничить архитектурные зависимости сборкой

Текущие границы во многом поддерживаются соглашением.

Постепенно выделить CMake targets там, где это реально помогает enforce'ить зависимости, например:

- protocol/core;
- device runtime;
- application orchestration;
- presentation/UI.

Не превращать это в большой rewrite. Делать по мере стабилизации интерфейсов.

### 11. Разгрузить PollingOrchestrator

Разбивать только по независимым use-case/state-machine обязанностям.

Кандидаты:

- polling scheduling/cadence;
- response processing;
- chart/trend feed;
- retry/fallback policy;
- polling row/cache lifecycle.

Перед каждым выносом сначала добавить regression coverage соответствующего поведения.

## P2 — Protocol cleanup

### 12. Убрать host-layout зависимость modern payload

Постепенно отказаться от union/type-punning сериализации в пользу явного wire codec:

- `readU16LE` / `writeU16LE`;
- `readU32LE` / `writeU32LE`;
- явное чтение fixed/raw fields;
- явные offsets и bounds checks;
- round-trip tests на известные бинарные fixtures.

Особенно важно перед ARM64/новыми toolchain или изменением структуры protocol model.

Не менять wire format и не проводить этот рефакторинг без regression fixtures.

## P2 — Release engineering

### 13. Сделать выпуск повторяемым

Текущий процесс допускает ситуацию, когда tag workflow упал, тот же commit затем успешно собран вручную, но release не опубликован.

Нужно:

- разделить build/package и publish stages;
- позволить безопасно повторно публиковать artifacts для существующего tag/commit;
- проверять соответствие version/tag/commit;
- не публиковать release из произвольного HEAD;
- добавить checksum для всех распространяемых пакетов;
- после успешного релиза автоматически проверять наличие ожидаемых assets.

## P2 — Licensing/compliance

### 14. Оформить third-party licensing

Проверить и явно документировать использование:

- Qt;
- QRSAEncryption/bigint;
- mini-gmp;
- остальных vendored компонентов.

Добавить при необходимости:

- корневой `LICENSE` для собственного проекта;
- `THIRD_PARTY_NOTICES.md`;
- тексты требуемых лицензий;
- инструкции по relinking/source availability, если это требуется выбранной схемой распространения Qt/LGPL-компонентов.

Статическую Qt-сборку отдельно проверить на соответствие фактической лицензии проекта.

## Порядок выполнения

Рекомендуемая последовательность:

1. production private key removal + оценка компрометации;
2. key rotation и test-only keys;
3. activation format v2;
4. PR/main CI;
5. fake transport + protocol/runtime regression suite;
6. cached runtime state и устранение blocking read-only UI calls;
7. HWID v2;
8. release pipeline hardening;
9. дальнейшая декомпозиция `MainWindow` / `PollingOrchestrator`;
10. explicit modern wire codec;
11. third-party licensing cleanup.

## Definition of Done

План можно считать закрытым, когда:

- production private key отсутствует в repository history новых релизных веток, source tree и клиентских artifacts;
- production build не способен генерировать activation keys локально;
- новый формат лицензий использует стандартную цифровую подпись и versioned key IDs;
- PR/main имеют обязательный Windows/Linux CI;
- основные modern/legacy/runtime сценарии покрыты автоматическими тестами без физического стенда;
- UI не блокируется на read-only запросах к COM worker;
- HWID переживает штатные обновления ОС и изменение временных сетевых интерфейсов;
- release pipeline можно повторить для того же tag/commit без ручных обходов;
- `MainWindow` и polling layer сохраняют ясные границы и не накапливают обратно orchestration logic;
- third-party licensing явно задокументирован.
