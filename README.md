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

## Метрики

Cmin      = min(Ci)
Cmax      = max(Ci)
Cavg      = (1/N) * sum(Ci)
RangeC    = Cmax - Cmin
dC        = Clast - Cfirst
dCdt      = (Clast - Cfirst) / (tlast - tfirst)

Umin      = min(Ui)
Umax      = max(Ui)
Uavg      = (1/N) * sum(Ui)
RangeU    = Umax - Umin
dU        = Ulast - Ufirst
dUdt      = (Ulast - Ufirst) / (tlast - tfirst)

StdC      = sqrt((1/N) * sum((Ci - Cavg)^2))
StdU      = sqrt((1/N) * sum((Ui - Uavg)^2))
NoiseRMS  = sqrt((1/N) * sum((Ui - Uref)^2))
DriftC    = (Clast - Cfirst) / (tlast - tfirst)
DriftU    = (Ulast - Ufirst) / (tlast - tfirst)

Sensitivity = (Umax - Umin) / (Cmax - Cmin)
SNR         = (Umax - Umin) / NoiseRMS
CorrCU      = corr(C, U)
R2          = 1 - sum((Ci - Ĉi)^2) / sum((Ci - Cavg)^2)

GasOn     : C(t) > Cbase + ThresholdC
T10       = t(U = Ubase + 0.1*(Ufinal - Ubase)) - ton
T50       = t(U = Ubase + 0.5*(Ufinal - Ubase)) - ton
T90       = t(U = Ubase + 0.9*(Ufinal - Ubase)) - ton
RecoveryTime = t(U = Ubase + 0.1*(Ufinal - Ubase)) - toff

Err       = Ccalc - Cref
MAE       = (1/N) * sum(abs(Ccalc - Cref))
RMSE      = sqrt((1/N) * sum((Ccalc - Cref)^2))
MaxErr    = max(abs(Ccalc - Cref))