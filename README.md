# SGITEm

`SGITEm` — настольное приложение для настройки, опроса, записи параметров и градуировки приборов SGITEm.

Проект собирается на:

- `Windows` с `Qt 6.12.1`, `MinGW 15.1.0`, `CMake`
- `Linux` / `WSL` с `Qt 6.12.1`, включая вариант со статическим `Qt`

Основной стек:

- `Qt 6.12.1`
- `C++23`
- `CMake 3.21+`

## Что есть в репозитории

- `src/`
  - исходный код приложения, тестов и вспомогательных утилит
- `win-installer/`
  - сборка Windows installer через `Inno Setup`
- `linux-installer/`
  - сборка Linux bundle и `AppImage`
- `.github/workflows/`
  - CI-сборки и публикация release-артефактов
- `src/docs/`
  - живая техническая документация по архитектуре, runbook и регрессионной проверке

## Готовые артефакты

По релизному тегу вида `v*` GitHub Actions автоматически собирает и публикует:

- Windows installer `.exe`
- Linux `AppImage`
- Linux `.tar.gz` bundle
- файлы контрольных сумм `.sha256`

Если нужен ручной запуск пайплайнов:

- основной packaging workflow: `.github/workflows/build_packages.yml`
- экспериментальный static Qt workflow для Linux: `.github/workflows/build_static_qt_linux.yml`

## Быстрый старт

### Windows

Сборка release:

```powershell
.\build_release.bat
```

Сборка debug:

```powershell
.\build_debug.bat
```

По умолчанию ожидается:

- `Qt 6.12.1` в `C:\Qt\6.12.1\mingw_64`
- `MinGW 15.1.0` в `C:\Qt\Tools\mingw1510_64`
- `CMake` в `C:\Qt\Tools\CMake_64\bin`

Для локальной сборки установщика установите LibreOffice Writer и Inno Setup.

```powershell
python manual/export_pdf.py
.\win-installer\build_installer.ps1
```

В CI руководство экспортируется из `manual/Руководство.docx` и упаковывается в Windows-установщик как `manual.pdf`. Linux-пакеты содержат его в `share/doc/sgitem/manual.pdf`.

### Linux / WSL

Сборка release:

```bash
./build_release.sh
```

Сборка debug:

```bash
./build_debug.sh
```

Подробная инструкция по Linux-сборке, статическому `Qt`, bundle и `AppImage` лежит в [LINUX-BUILD.md](./LINUX-BUILD.md).

## Выход сборки

Основные бинарники складываются в `src/build`.

Ключевые файлы:

- `src/build/SGITEM.exe` или `src/build/SGITEM`
- `src/build/KeyGenTest.exe` или `src/build/KeyGenTest` — только после локальной Debug-сборки
- `src/build/com_bus_smoketest`

Отдельные Linux-пакеты складываются в `linux-installer/out`.

## Версионирование

- базовая версия приложения задаётся в `src/CMakeLists.txt`
- номер сборки хранится в `src/.state/build.txt`
- при сборке генерируется `build_version.h`
- Windows installer подтягивает версию из собранного `SGITEM.exe`

## Полезные документы

- [LINUX-BUILD.md](./LINUX-BUILD.md)
  - пошаговая Linux-сборка, static Qt, bundle, `AppImage`
- [src/docs/README.md](./src/docs/README.md)
  - обзор постоянной документации проекта
- [src/docs/architecture-overview.md](./src/docs/architecture-overview.md)
  - актуальная архитектурная карта
- [src/docs/RUNBOOK.md](./src/docs/RUNBOOK.md)
  - практический сценарий запуска, опроса и базовой диагностики
- [src/docs/regression-checklist.md](./src/docs/regression-checklist.md)
  - ручной чеклист после рискованных изменений

## Замечания по Linux

- текущая Linux-схема поддерживает вариант со статическим `Qt`
- это не fully-static ELF: системные `glibc`, `OpenGL/EGL` и часть runtime-зависимостей остаются внешними
- Linux `bundle` и `AppImage` пакуют основное приложение `SGITEM`; локальный `KeyGenTest` в Linux-пакеты не входит
- для доставки доступны два практических формата:
  - переносимый `.tar.gz` bundle
  - `AppImage`

## Лицензии и сторонние компоненты

Проект использует `Qt`, `OpenSSL` и другие системные/сторонние зависимости. При упаковке и публикации релизов стоит учитывать их лицензионные требования отдельно от кода приложения.
