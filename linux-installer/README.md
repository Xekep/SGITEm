# Linux Installer

Здесь лежит минимальная переносимая Linux-упаковка проекта без привязки к конкретному дистрибутиву.

## Что это такое

Основной сценарий здесь не `deb/rpm`, а self-contained bundle:

- `build_portable_bundle.sh` собирает архив `.tar.gz`
- внутри архива уже лежат:
  - `SGITEM`
  - `KeyGen`
  - нужные runtime-библиотеки
  - `install.sh`
  - `uninstall.sh`
  - `.desktop`-файлы и иконки

Это удобнее для ручной поставки на разные Linux-системы вроде Ubuntu и Alt Linux, когда не хочется вести отдельные пакетные спецификации под каждую систему.

## Как собрать bundle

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
