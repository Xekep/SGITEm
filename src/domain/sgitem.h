#ifndef SGITEM_H
#define SGITEM_H

#include "domain/sgitemdata.h"

namespace domain
{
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
    numeric::fixed P1;               //	РџРѕСЂРѕРі 1
    numeric::fixed P2;               //	РџРѕСЂРѕРі 2
    numeric::fixed Pr;               //	РџРµСЂРµРіСЂСѓР·РєР°
    int8_t tP1;             //	РўРµРјРї. РџРѕСЂРѕРі 1
    int8_t tP2;             //	РўРµРјРї. РџРѕСЂРѕРі 2
    SgitemData::_Type Type; //	РўРёРї РґР°С‚С‡РёРєР°
    uint8_t Nnum;           //	РЎРµС‚РµРІРѕР№ РЅРѕРјРµСЂ
    uint8_t Valv;           //	Р Р°Р±РѕС‚Р° СЃ РєР»Р°РїР°РЅРѕРј
    uint16_t Snum;          //	РЎРµСЂРёР№РЅС‹Р№ РЅРѕРјРµСЂ
    uint16_t Livecnt;       //	РЎС‡РµС‚С‡РёРє Р¶РёР·РЅРё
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
    Busy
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

