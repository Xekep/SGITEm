#ifndef SGITEM_H
#define SGITEM_H

#include <cstdint>

#include "domain/fixed.h"

namespace domain
{
struct DeviceType
{
    uint8_t SensorType = 0;
    uint8_t DeviceClass = 1;
};

struct TempComp
{
    int8_t temp1;
    int8_t temp2;
    int8_t temp3;
    numeric::fixed tempC1;
    numeric::fixed tempC2;
    numeric::fixed tempC3;
    numeric::fixed tempC4;
};

struct PrimarySettings
{
    numeric::fixed P1;               //	Порог 1
    numeric::fixed P2;               //	Порог 2
    numeric::fixed Pr;               //	Перегрузка
    int8_t tP1;             //	Темп. Порог 1
    int8_t tP2;             //	Темп. Порог 2
    DeviceType Type;        //	Тип датчика
    uint8_t Nnum;           //	Сетевой номер
    uint8_t Valv;           //	Работа с клапаном
    uint16_t Snum;          //	Серийный номер
    uint16_t Livecnt;       //	Счетчик жизни
    struct {
        unsigned short Thresholds:1;
        unsigned short TempThresholds:1;
        unsigned short SensorType:1;
        unsigned short DeviceClass:1;
        unsigned short Valve:1;
        unsigned short SerialNumber:1;
        unsigned short LiveCounter:1;
        unsigned short ResetCalibration:1;
        unsigned short ResetTCompensation:1;
        unsigned short ResetCounters:1;
        unsigned short ResetTempCorr:1;
    } flags;
};

enum class DeviceOpResult
{
    Unknown = 0,
    Success,
    Timeout,
    ProtocolError,
    TransportError,
    Unsupported,
    Busy,
    Sent // Transport completed an operation with no protocol acknowledgement.
};

struct DeviceState
{
    unsigned short Connected:1;
    unsigned short Busy:1;
    unsigned short NoError:1;
    DeviceOpResult lastWriteResult = DeviceOpResult::Unknown;
};

} // namespace domain

#endif // SGITEM_H
