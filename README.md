# SGITEm

Проект переведен на CMake (Qt 6.10, C++23).

## Требования

- Windows
- Qt `6.10.2` в `C:\Qt\6.10.2\mingw_64`
- MinGW `13.1.0` в `C:\Qt\Tools\mingw1310_64`
- CMake в `C:\Qt\Tools\CMake_64\bin`

## Сборка

```powershell
$env:Path="C:\Qt\Tools\CMake_64\bin;C:\Qt\Tools\mingw1310_64\bin;$env:Path"
cmake -S .\src -B .\src\.state\cmake -G "MinGW Makefiles" `
  -DCMAKE_PREFIX_PATH=C:/Qt/6.10.2/mingw_64 `
  -DCMAKE_MAKE_PROGRAM=C:/Qt/Tools/mingw1310_64/bin/mingw32-make.exe `
  -DCMAKE_C_COMPILER=C:/Qt/Tools/mingw1310_64/bin/gcc.exe `
  -DCMAKE_CXX_COMPILER=C:/Qt/Tools/mingw1310_64/bin/g++.exe
cmake --build .\src\.state\cmake --config Release -j 8
```

## Автоинкремент версии

- Номер сборки хранится в `src/.state/build.txt`.
- При каждой сборке номер автоматически увеличивается.
- Генерируется `build_version.h` в `src/build/generated`.

## Выход сборки

- Все исполняемые файлы и зависимости складываются в `src/build`.
- Основные файлы:
  - `src/build/SGITEM.exe`
  - `src/build/KeyGen.exe`
