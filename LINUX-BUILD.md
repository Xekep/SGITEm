# Linux Build

Этот документ описывает рабочий процесс сборки `SGITEm` под Linux или в `WSL` с использованием `Qt 6.10`.

Здесь собран весь путь целиком:

- подготовка Linux-окружения;
- сборка статического `Qt 6.10.2`;
- сборка проекта;
- сборка переносимого `.tar.gz` bundle;
- сборка `AppImage`.

## Важное ограничение

В текущей схеме мы собираем:

- **статический Qt**;
- но **не** полностью статический Linux-бинарник.

Итоговые приложения всё равно используют системные:

- `glibc`;
- `OpenGL/EGL`;
- часть системных runtime-библиотек.

Это нормальный и практичный вариант для Linux, но его важно не путать с truly static ELF.

## 1. Подготовить Linux-окружение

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

Если сборка идёт в `WSL`, репозиторий может лежать на Windows-диске, например:

```bash
/mnt/c/vscode/SGITEm
```

## 2. Скачать исходники Qt 6.10.2

На практике удобнее скачать архив на Windows и потом скопировать его в Linux:

```bash
mkdir -p /root/qt-src
cp /mnt/c/Users/Я/Downloads/qt-everywhere-src-6.10.2.tar.xz /root/qt-src/
cd /root/qt-src
tar -xf qt-everywhere-src-6.10.2.tar.xz
```

После распаковки исходники окажутся здесь:

```bash
/root/qt-src/qt-everywhere-src-6.10.2
```

## 3. Собрать статический Qt 6.10.2

```bash
mkdir -p /root/qt-build-static-ssl
cd /root/qt-build-static-ssl

/root/qt-src/qt-everywhere-src-6.10.2/configure \
  -prefix /root/Qt/6.10.2-static-ssl \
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

Проверка:

```bash
test -f /root/Qt/6.10.2-static-ssl/lib/cmake/Qt6/Qt6Config.cmake
```

## 4. Собрать проект

### Вариант А. Через helper-скрипты в корне репозитория

Release:

```bash
cd /mnt/c/vscode/SGITEm
QT_PREFIX=/root/Qt/6.10.2-static-ssl ./build_release.sh
```

Debug:

```bash
cd /mnt/c/vscode/SGITEm
QT_PREFIX=/root/Qt/6.10.2-static-ssl ./build_debug.sh
```

### Вариант Б. Через прямой `cmake`

```bash
cmake -S /mnt/c/vscode/SGITEm/src \
  -B /mnt/c/vscode/SGITEm/src/build-linux-static-ssl \
  -G Ninja \
  -DCMAKE_BUILD_TYPE=Release \
  -DQt6_DIR=/root/Qt/6.10.2-static-ssl/lib/cmake/Qt6

cmake --build /mnt/c/vscode/SGITEm/src/build-linux-static-ssl --parallel "$(nproc)"
```

Из-за настроек проекта итоговые Linux-бинарники лежат в:

```bash
/mnt/c/vscode/SGITEm/src/build
```

Главный бинарник:

```bash
/mnt/c/vscode/SGITEm/src/build/SGITEM
```

## 5. Проверить, что Linux-бинарник собрался

```bash
file /mnt/c/vscode/SGITEm/src/build/SGITEM
ldd /mnt/c/vscode/SGITEm/src/build/SGITEM
```

Ожидаемо там останутся системные зависимости вроде:

- `libssl.so.3`;
- `libcrypto.so.3`;
- `libOpenGL.so.0`;
- `libEGL.so.1`;
- `libc.so.6`.

Это нормально для текущей схемы.

## 6. Собрать переносимый bundle

```bash
cd /mnt/c/vscode/SGITEm/linux-installer
./build_portable_bundle.sh
```

Если нужно сначала пересобрать Linux release:

```bash
BUILD_FIRST=1 ./build_portable_bundle.sh
```

Результат:

- `linux-installer/out/SGITEm-linux-x86_64-<version>.tar.gz`
- `linux-installer/out/SGITEm-linux-x86_64-<version>.tar.gz.sha256`

## 7. Проверить bundle

```bash
cd /mnt/c/vscode/SGITEm/linux-installer
tar -xzf out/SGITEm-linux-x86_64-<version>.tar.gz
cd SGITEm-linux-x86_64-<version>
./install.sh --prefix /tmp/sgitem-test
/tmp/sgitem-test/uninstall.sh
```

## 8. Собрать AppImage

Для `AppImage` нужен `appimagetool`.

Поддерживаются три варианта:

1. `appimagetool` уже есть в `PATH`;
2. передан через переменную окружения `APPIMAGETOOL=/путь/к/appimagetool`;
3. лежит здесь:

```bash
linux-installer/tools/appimagetool-x86_64.AppImage
```

Сборка:

```bash
cd /mnt/c/vscode/SGITEm/linux-installer
./build_appimage.sh
```

Если нужно сначала только подготовить `AppDir`, без упаковки:

```bash
PREPARE_ONLY=1 ./build_appimage.sh
```

Если нужно сначала пересобрать Linux release:

```bash
BUILD_FIRST=1 ./build_appimage.sh
```

Результат:

- `linux-installer/out/SGITEM-<version>-x86_64.AppImage`

## 9. Что лучше использовать

Если нужна максимально простая ручная поставка на разные системы:

- используй `.tar.gz` bundle с `install.sh`

Если нужен один переносимый файл:

- используй `AppImage`

Если нужен системный пакет под конкретный дистрибутив:

- это уже отдельная задача под `deb`/`rpm`, и текущие скрипты её не покрывают.
