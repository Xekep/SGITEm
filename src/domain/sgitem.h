#ifndef SGITEM_H
#define SGITEM_H

#include <QObject>
#include "domain/sgitemdata.h"
#include "device/port.h"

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

class Sgitem : public QObject
{
public:
    virtual ~Sgitem() {};
    virtual bool OpenProtocol(device::Port* port, bool autoReconnect = true) = 0;
    virtual bool IsOpen() = 0;
    virtual void CloseProtocol() = 0;
    virtual void GetData() = 0;
    virtual void SendData(const SgitemData& data) = 0;
    virtual void Connect(uint8_t slaveAddr) = 0;
    virtual void Disconnect() = 0;
    virtual void SetGasMixSettings1(numeric::fixed gasMix, uint orgID) = 0;
    virtual void SetGasMixSettings2(numeric::fixed gasMix, uint orgID) = 0;
    virtual void SetGasMixSettings3(numeric::fixed gasMix, uint orgID) = 0;
    virtual void SetPrimarySettings(const PrimarySettings& settings) = 0;
    virtual void SetTempCorr(int8_t temp) = 0;
    virtual void SetTempComp(const TempComp& tempComp) = 0;
    virtual int GetGasType() = 0;
    virtual void ResetDevice() = 0;
    virtual void ResetCalibration() = 0;
    virtual DeviceState GetState() = 0;
    virtual std::unique_ptr<SgitemData> Result() = 0;
    virtual bool IsConnected() = 0;
    virtual void ResetCounters() = 0;
    virtual void ResetTempCorr() = 0;
    virtual bool IsModern() = 0;
};
} // namespace domain

#endif // SGITEM_H

