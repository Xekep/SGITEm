# calibrate-sgitem-3.0

Проект переведен на CMake (Qt 6.10).

## Требования

- Windows
- Qt `6.10.2` в `C:\Qt\6.10.2\mingw_64`
- MinGW `13.1.0` в `C:\Qt\Tools\mingw1310_64`
- CMake в `C:\Qt\Tools\CMake_64\bin`
- Ninja в `C:\Qt\Tools\Ninja`

## Сборка

```powershell
$env:Path="C:\Qt\Tools\CMake_64\bin;C:\Qt\Tools\mingw1310_64\bin;C:\Qt\Tools\Ninja;$env:Path"
cmake -S .\src -B .\build-cmake -G Ninja -DCMAKE_PREFIX_PATH=C:/Qt/6.10.2/mingw_64
cmake --build .\build-cmake -j 8
```

## Что делается автоматически

- При каждой сборке инкрементируется номер сборки в `src/Build/version.cmake`.
- Генерируется `build_version.h` в каталоге сборки.
- После линковки запускается `windeployqt`, Qt DLL и runtime MinGW копируются в `build-cmake`.

## Бинарники

- `build-cmake/SGITEM.exe`
- `build-cmake/KeyGen.exe`
