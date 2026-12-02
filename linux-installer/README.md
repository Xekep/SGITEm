# Linux Installer

Здесь лежит минимальная переносимая Linux-упаковка проекта без привязки к конкретному дистрибутиву.

Подробная пошаговая инструкция по Linux-сборке лежит в [../LINUX-BUILD.md](../LINUX-BUILD.md).

## Что это такое

Основной сценарий здесь не `deb/rpm`, а self-contained bundle:

- `build_portable_bundle.sh` собирает архив `.tar.gz`
- внутри архива уже лежат:
  - `SGITEM`
  - нужные runtime-библиотеки
  - `install.sh`
  - `uninstall.sh`
  - `.desktop`-файлы и иконки
  - руководство `share/doc/sgitem/manual.pdf`

Это удобнее для ручной поставки на разные Linux-системы вроде Ubuntu и Alt Linux, когда не хочется вести отдельные пакетные спецификации под каждую систему.

## Как собрать bundle

Перед локальной упаковкой установите LibreOffice Writer и сформируйте PDF.

~~~bash
python3 manual/export_pdf.py
~~~

Оба скрипта упаковки используют `manual/.state/manual.pdf`. Путь к готовому файлу можно передать в `MANUAL_PDF`. В AppImage руководство лежит по пути `usr/share/doc/sgitem/manual.pdf`.

Запускать под Linux или в WSL:

```bash
cd /mnt/c/vscode/SGITEm/linux-installer
./build_portable_bundle.sh
```

Если нужно сначала пересобрать Linux release-бинарники:

```bash
BUILD_FIRST=1 ./build_portable_bundle.sh
```

Если Linux build уже лежит не в `src/build`, можно переопределить путь:

```bash
BUILD_OUTPUT_DIR=/путь/к/linux/build ./build_portable_bundle.sh
```

## Как собрать AppImage

Для этого нужен `appimagetool`.

Поддерживаются варианты:

- `appimagetool` уже есть в `PATH`;
- путь задан через `APPIMAGETOOL=/путь/к/appimagetool`;
- файл лежит по пути `linux-installer/tools/appimagetool-x86_64.AppImage`.

Сборка:

```bash
cd /mnt/c/vscode/SGITEm/linux-installer
./build_appimage.sh
```

Если нужно только подготовить `AppDir`, без финальной упаковки:

```bash
PREPARE_ONLY=1 ./build_appimage.sh
```

## Пошаговая сборка из исходников под Linux

Ниже описан проверенный путь для Linux-сборки проекта с `Qt 6.12` и статической сборкой самого `Qt`.

Важно:

- здесь речь именно про **статический Qt**, а не про полностью статический ELF-бинарник приложения;
- итоговые `SGITEM`-бинарники всё равно будут использовать системные `glibc`, `OpenGL/EGL` и часть других системных библиотек;
- для WSL команды те же самые, просто выполнять их нужно внутри Ubuntu.

### 1. Подготовить Linux-окружение

Для Ubuntu 24.04:

```bash
sudo apt-get update
sudo apt-get install -y \
  build-essential \
  cmake \
  ninja-build \
  pkg-config \
  python3 \
  git \
  perl \
  bison \
  flex \
  gperf \
  libgl1-mesa-dev \
  libegl1 \
  libx11-dev \
  libx11-xcb-dev \
  libxext-dev \
  libxfixes-dev \
  libxi-dev \
  libxrender-dev \
  libxrandr-dev \
  libxcb1-dev \
  libxkbcommon-dev \
  libxkbcommon-x11-dev \
  libfontconfig1-dev \
  libdbus-1-dev \
  libnss3-dev \
  libasound2-dev \
  libpulse-dev \
  libssl-dev
```

### 2. Скачать исходники Qt 6.12

Самый простой путь:

1. скачать архив `qt-everywhere-src-6.12.1.tar.xz` на Windows;
2. положить его, например, в `C:\Users\Я\Downloads`;
3. внутри Linux/WSL распаковать:

```bash
mkdir -p /root/qt-src
cp /mnt/c/Users/Я/Downloads/qt-everywhere-src-6.12.1.tar.xz /root/qt-src/
cd /root/qt-src
tar -xf qt-everywhere-src-6.12.1.tar.xz
```

Если архив уже лежит в другом месте, просто подставь свой путь.

### 3. Собрать статический Qt 6.12.1

```bash
mkdir -p /root/qt-build-static-ssl
cd /root/qt-build-static-ssl

/root/qt-src/qt-everywhere-src-6.12.1/configure \
  -prefix /root/Qt/6.12.1-static-ssl \
  -static \
  -release \
  -opensource \
  -confirm-license \
  -nomake examples \
  -nomake tests \
  -submodules qtbase,qtserialport,qtsvg \
  -openssl-linked

cmake --build . --parallel "$(nproc)"
cmake --install .
```

После установки `Qt6Config.cmake` должен лежать здесь:

```bash
/root/Qt/6.12.1-static-ssl/lib/cmake/Qt6/Qt6Config.cmake
```

### 4. Собрать проект SGITEm под Linux

Есть два варианта.

Вариант 1. Через готовый root-скрипт:

```bash
cd /mnt/c/vscode/SGITEm
QT_PREFIX=/root/Qt/6.12.1-static-ssl ./build_release.sh
```

Вариант 2. Через прямой вызов `cmake`:

```bash
cmake -S /mnt/c/vscode/SGITEm/src \
  -B /mnt/c/vscode/SGITEm/src/build-linux-static-ssl \
  -G Ninja \
  -DCMAKE_BUILD_TYPE=Release \
  -DQt6_DIR=/root/Qt/6.12.1-static-ssl/lib/cmake/Qt6

cmake --build /mnt/c/vscode/SGITEm/src/build-linux-static-ssl --parallel "$(nproc)"
```

После успешной сборки Linux-бинарники будут лежать в:

```bash
/mnt/c/vscode/SGITEm/src/build
```

Главный бинарник:

```bash
/mnt/c/vscode/SGITEm/src/build/SGITEM
```

### 5. Собрать переносимый Linux bundle

```bash
cd /mnt/c/vscode/SGITEm/linux-installer
./build_portable_bundle.sh
```

Если перед упаковкой нужно автоматически пересобрать Linux release:

```bash
BUILD_FIRST=1 ./build_portable_bundle.sh
```

### 6. Что получится на выходе

На выходе будут:

- архив `out/SGITEm-linux-x86_64-<version>.tar.gz`
- файл контрольной суммы `out/SGITEm-linux-x86_64-<version>.tar.gz.sha256`

### 7. Проверить bundle на Linux

```bash
tar -xzf out/SGITEm-linux-x86_64-<version>.tar.gz
cd SGITEm-linux-x86_64-<version>
./install.sh --prefix /tmp/sgitem-test
/tmp/sgitem-test/bin/sgitem --help || true
/tmp/sgitem-test/uninstall.sh
```

### 8. Что важно помнить

- Это хороший переносимый вариант для `Ubuntu`, `Alt Linux` и похожих систем.
- Это **не** `deb` и **не** `rpm`.
- Это **не** полностью статический Linux-бинарник.
- Если нужна максимальная переносимость, bundle лучше собирать на не слишком новой Linux-базе.

## Что получится

На выходе:

- `out/SGITEm-linux-x86_64-<version>.tar.gz`
- `out/SGITEm-linux-x86_64-<version>.tar.gz.sha256`

## Как поставить на целевой Linux

1. Распаковать архив
2. Выполнить:

```bash
./install.sh
```

По умолчанию:

- без `root`: установка в `~/.local/opt/SGITEm`
- с `root`: установка в `/opt/SGITEm`

После установки команда:

```bash
sgitem
```

должна запускать приложение из консоли.

Для пользовательской установки installer при необходимости сам добавит `~/.local/bin` в `PATH` через shell startup-файлы пользователя (`~/.bashrc`, `~/.profile`, а при наличии и `~/.zshrc`).

Также для пользовательской установки создаётся ярлык `SGITEM.desktop` на рабочем столе с явным путём к иконке приложения, чтобы значок отображался корректно.

## Что делать, если при запуске пишется про `Qt platform plugin`

В актуальном bundle уже лежат основные `xcb/X11` runtime-библиотеки, нужные для запуска GUI под Linux.

Если такое сообщение всё равно появляется, обычно причина одна из двух:

1. приложение запускается не в графической сессии;
2. на системе нет рабочего `X11`/`XWayland` окружения.

Для обычного настольного Linux это означает:

- запускать приложение из графической сессии пользователя;
- под `Wayland` должен быть доступен `XWayland`, потому что текущая Linux-сборка использует `xcb` platform plugin.

В headless-среде, SSH-сессии без проброшенного дисплея или в WSL без GUI backend это сообщение ожидаемо и не означает, что bundle собран неправильно.

Можно явно выбрать режим:

```bash
./install.sh --user
./install.sh --system
./install.sh --prefix /opt/sgitem-custom
```

Удаление:

```bash
/opt/SGITEm/uninstall.sh
```

или для пользовательской установки:

```bash
~/.local/opt/SGITEm/uninstall.sh
```

## Ограничения

- Это не fully-static Linux binary.
- GUI/OpenGL/glibc остаются системными.
- Для максимальной переносимости bundle лучше собирать на не слишком новой Linux-базе.
