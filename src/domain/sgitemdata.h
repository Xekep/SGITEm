#ifndef SGITEMDATA_H
#define SGITEMDATA_H

#include <cstdint>
#include <vector>
#include <QByteArray>
#include <QtEndian>
#include "domain/fixed.h"


#define SgitemDataSize 132
#define FLAG_CH4_TYPE 0
#define FLAG_CO_TYPE 1
#define FLAG_DOMESTIC 1
#define FLAG_INDUSTRIAL 2

namespace domain
{
union SgitemDataUnion
{
    float    float32[33];
    uint32_t uint32[33];
    uint16_t uint16[66];
    int16_t  int16[66];
    int8_t   int8[132];
    char   char8[132];
    uint8_t  uint8[132];
};

struct SgitemData final
{
    enum ParseError : uint32_t
    {
        ParseErrorNone = 0,
        ParseErrorU = 1u << 0,
        ParseErrorRC = 1u << 1,
        ParseErrorC = 1u << 2,
        ParseErrorP1 = 1u << 3,
        ParseErrorP2 = 1u << 4,
        ParseErrorPr = 1u << 5,
        ParseErrorPGS0 = 1u << 6,
        ParseErrorUPGS0 = 1u << 7,
        ParseErrorPGS1 = 1u << 8,
        ParseErrorUPGS1 = 1u << 9,
        ParseErrorPGS2 = 1u << 10,
        ParseErrorUPGS2 = 1u << 11,
        ParseErrorA1 = 1u << 12,
        ParseErrorB1 = 1u << 13,
        ParseErrorA2 = 1u << 14,
        ParseErrorB2 = 1u << 15
    };

    struct _eFlags      //	Р’РЅРµС€РЅРёРµ С„Р»Р°РіРё
    {
        bool Threshold1:1;       //	0 - РџРµСЂРІС‹Р№ РїРѕСЂРѕРі
        bool Threshold2:1;       //	1 - Р’С‚РѕСЂРѕР№ РїРѕСЂРѕРі
        bool TempThreshold1:1;   //	2 - 1 С‚РµРјРї. РїРѕСЂРѕРі
        bool TempThreshold2:1;   //	3 - 2 С‚РµРјРї. РїРѕСЂРѕРі
        bool SensorBroken:1;    //	4 - РћР±СЂС‹РІ СЃРµРЅСЃРѕСЂР°
        bool ValveOpened:1;     //	5 - РљР»Р°РїР°РЅ РѕС‚РєСЂС‹С‚
        bool ValveClosed:1;     //	6 - РљР»Р°РїР°РЅ Р·Р°РєСЂС‹С‚
        bool EndOfLife:1;        //	7 - РљРѕРЅРµС† Р¶РёР·РЅРё
                                // Р’Р·РІРµРґРµРЅС‹ 0 Рё 1 - РїРµСЂРµРіСЂСѓР·РєР°, 5 Рё 6 - РѕР±СЂС‹РІ РєР»Р°РїР°РЅР°,
        uint8_t raw() const
        {
            uint8_t r = 0;
            r |= Threshold1 << 0;
            r |= Threshold2 << 1;
            r |= TempThreshold1 << 2;
            r |= TempThreshold2 << 3;
            r |= SensorBroken << 4;
            r |= ValveOpened << 5;
            r |= ValveClosed << 6;
            r |= EndOfLife << 7;
            return r;
        }

        _eFlags static fromUINT8(uint8_t n)
        {
            _eFlags r;
            r.Threshold1 = n & 0b1;
            r.Threshold2 = (n >> 1) & 0b1;
            r.TempThreshold1 = (n >> 2) & 0b1;
            r.TempThreshold2 = (n >> 3) & 0b1;
            r.SensorBroken = (n >> 4) & 0b1;
            r.ValveOpened = (n >> 5) & 0b1;
            r.ValveClosed = (n >> 6) & 0b1;
            r.EndOfLife = (n >> 7) & 0b1;
            return r;
        }
    };

    struct _iFlags      //	Р’РЅСѓС‚СЂРµРЅРЅРёРµ С„Р»Р°РіРё
    {
        bool EndOfLife:1;       // 0 - РљРѕРЅРµС† Р¶РёР·РЅРё
        bool Overload:1;        // 1 - РџРµСЂРµРіСЂСѓР·РєР°
        bool SensorBroken:1;    // 2 - РћР±СЂС‹РІ СЃРµРЅСЃРѕСЂР°
        bool EEPROMErr:1;       // 3 - РћС€РёР±РєР° EEPROM
        bool Threshold1:1;       // 4 - 1 РїРѕСЂРѕРі
        bool Threshold2:1;       // 5 - 2 РїРѕСЂРѕРі
        bool ValveBroken:1;     // 6 - РћР±СЂС‹РІ РєР»Р°РїР°РЅР°
        bool TempErr:1;         // 7 - РћС€РёР±РєР° С‚РµРјРїРµСЂР°С‚СѓСЂС‹
        bool TempThreshold1:1;         // 8 - 1 С‚РµРјРї. РїРѕСЂРѕРі
        bool TempThreshold2:1;         // 9 - 2 С‚РµРјРї. РїРѕСЂРѕРі
        bool ValveOpen:1;         // 10 - РљР»Р°РїР°РЅ РѕС‚РєСЂС‹С‚
        bool ValveClosed:1;         // 11 - РљР»Р°РїР°РЅ Р·Р°РєСЂС‹С‚

        uint16_t raw() const
        {
            uint16_t r = 0;
            r |= EndOfLife << 0;
            r |= Overload << 1;
            r |= SensorBroken << 2;
            r |= EEPROMErr << 3;
            r |= Threshold1 << 4;
            r |= Threshold2 << 5;
            r |= ValveBroken << 6;
            r |= TempErr << 7;
            r |= TempThreshold1 << 8;
            r |= TempThreshold2 << 9;
            r |= ValveOpen << 10;
            r |= ValveClosed << 11;

            return r;
        }

        _iFlags static fromUINT16(uint16_t n)
        {
            _iFlags r;
            r.EndOfLife = n & 0b1;
            r.Overload = (n >> 1) & 0b1;
            r.SensorBroken = (n >> 2) & 0b1;
            r.EEPROMErr = (n >> 3) & 0b1;
            r.Threshold1 = (n >> 4) & 0b1;
            r.Threshold2 = (n >> 5) & 0b1;
            r.ValveBroken = (n >> 6) & 0b1;
            r.TempErr = (n >> 7) & 0b1;
            r.TempThreshold1 = (n >> 8) & 0b1;
            r.TempThreshold2 = (n >> 9) & 0b1;
            r.ValveOpen = (n >> 10) & 0b1;
            r.ValveClosed = (n >> 11) & 0b1;
            return r;
        }
    };

    struct _Type        //	РўРёРї РґР°С‚С‡РёРєР°
    {
        unsigned short SensorType:4;    //	0 - РўРёРї СЃРµРЅСЃРѕСЂР°: 0 - CH4; 1 - CO
        unsigned short DeviceClass:2;   //	4 - РљР»Р°СЃСЃ РґР°С‚С‡РёРєР°: 1 - Р‘С‹С‚РѕРІРѕР№; 2 - РџСЂРѕРјС‹С€Р»РµРЅРЅС‹Р№.
        unsigned short Reserved1:2;     //	6 - Р РµР·РµСЂРІ 1
        uint8_t raw() const
        {
            uint8_t r = 0;
            r |= SensorType << 0;
            r |= DeviceClass << 4;
            r |= Reserved1 << 6;
            return r;
        }

        _Type static fromUINT8(uint8_t n)
        {
            _Type r;
            r.SensorType = n & 0b1111;
            r.DeviceClass = (n >> 4) & 0b11;
            r.Reserved1 = (n >> 6) & 0b11;
            return r;
        }
    };

    struct _Date        //	Р”Р°С‚Р° РіСЂР°РґСѓРёСЂРѕРІРєРё
    {
        unsigned short Day:5;           //	0 - Р”РµРЅСЊ
        unsigned short Month:4;         //	5 - РњРµСЃСЏС†
        unsigned short Year:7;          //	9 - Р“РѕРґ
        uint16_t raw() const
        {
            uint16_t r = 0;
            r |= Day << 0;
            r |= Month << 5;
            r |= Year << 9;
            return r;
        }

        _Date static fromUINT16(uint16_t n)
        {
            _Date r;
            r.Day = n & 0b11111;
            r.Month = (n >> 5) & 0b1111;
            r.Year = (n >> 9) & 0b1111111;
            return r;
        }
        QString toDateString()
        {
            return QString("%1.%2.%3").arg(static_cast<int>(Day),
                                           static_cast<int>(Month),
                                           static_cast<int>(Year));
        }
    };

    struct _ID          //	ID РѕСЂРіР°РЅРёР·Р°С†РёРё Рё С‚РёРї СЃСЂРµРґСЃС‚РІР° РіСЂР°РґСѓРёСЂРѕРІРєРё Рё РЅР°СЃС‚СЂРѕР№РєРё
    {
        unsigned short OrgID:11;        //	0 - ID РѕСЂРіР°РЅРёР·Р°С†РёРё
        unsigned short Type:5;          //	11 - РўРёРї СЃСЂРµРґСЃС‚РІР° РіСЂР°РґСѓРёСЂРѕРІРєРё Рё РЅР°СЃС‚СЂРѕР№РєРё:
                                        //	С‚РёРї 0 - СЂРµР·РµСЂРІ;
                                        //	С‚РёРї 1 - РџСЂРѕРіСЂР°РјРјР° РЅР°СЃС‚СЂРѕР№Рё Рё РіСЂР°РґСѓРёСЂРѕРІРєРё РЎР“РРўР­Рј;
                                        //	С‚РёРї 2 - РњРЎРЎ;
        uint16_t raw() const
        {
            uint16_t r = 0;
            r |= OrgID << 0;
            r |= Type << 11;
            return r;
        }

        _ID static fromUINT16(uint16_t n)
        {
            _ID r;
            r.OrgID = n & 0b11111111111;
            r.Type = (n >> 11) & 0b11111;
            return r;
        }
    };

    uint32_t vBuild;    //	Р’РµСЂСЃРёСЏ РџРћ build
    uint8_t vMaj;       //	Р’РµСЂСЃРёСЏ РџРћ major
    uint8_t vMin;       //	Р’РµСЂСЃРёСЏ РџРћ minor
    char reserved1;     //	Р РµР·РµСЂРІ 1
    _eFlags eFlags;     //	Р’РЅРµС€РЅРёРµ С„Р»Р°РіРё
    _iFlags iFlags;     //	Р’РЅСѓС‚СЂРµРЅРЅРёРµ С„Р»Р°РіРё
    int8_t rT;          //	РСЃС‚РёРЅРЅР°СЏ С‚РµРјРїРµСЂР°С‚СѓСЂР°
    int8_t T;           //	Р Р°СЃСЃС‡РµС‚РЅР°СЏ С‚РµРјРїРµСЂР°С‚СѓСЂР°
    //float U;            //	РќР°РїСЂСЏР¶РµРЅРёРµ СЃРµРЅСЃРѕСЂР°
    //float rC;           //	РСЃС‚РёРЅРЅР°СЏ РєРѕРЅС†РµРЅС‚СЂР°С†РёСЏ
    //float C;            //	Р Р°СЃСЃС‡РµС‚РЅР°СЏ РєРѕРЅС†РµРЅС‚СЂР°С†РёСЏ
    numeric::fixed U;            //	РќР°РїСЂСЏР¶РµРЅРёРµ СЃРµРЅСЃРѕСЂР°
    numeric::fixed rC;           //	РСЃС‚РёРЅРЅР°СЏ РєРѕРЅС†РµРЅС‚СЂР°С†РёСЏ
    numeric::fixed C;            //	Р Р°СЃСЃС‡РµС‚РЅР°СЏ РєРѕРЅС†РµРЅС‚СЂР°С†РёСЏ
    char reserved2;     //	Р РµР·РµСЂРІ 2
    char reserved3;     //	Р РµР·РµСЂРІ 3
    char reserved4;     //	Р РµР·РµСЂРІ 4
    char reserved5;     //	Р РµР·РµСЂРІ 5
    //float P1;           //	РџРѕСЂРѕРі 1
    //float P2;           //	РџРѕСЂРѕРі 2
    //float Pr;           //	РџРµСЂРµРіСЂСѓР·РєР°
    numeric::fixed P1;           //	РџРѕСЂРѕРі 1
    numeric::fixed P2;           //	РџРѕСЂРѕРі 2
    numeric::fixed Pr;           //	РџРµСЂРµРіСЂСѓР·РєР°
    int8_t tP1;         //	РўРµРјРї. РџРѕСЂРѕРі 1
    int8_t tP2;         //	РўРµРјРї. РџРѕСЂРѕРі 2
    int8_t dT;          //	Р”РµР»СЊС‚Р° С‚РµРјРїРµСЂР°С‚СѓСЂС‹
    char reserved6;     //	Р РµР·РµСЂРІ 6
    //float  tcC0;        //	РўРµСЂРјРѕРєРѕРјРї. РљРѕСЌС„С„. 0
    //float  tcC1;        //	РўРµСЂРјРѕРєРѕРјРї. РљРѕСЌС„С„. 1
    //float  tcC2;        //	РўРµСЂРјРѕРєРѕРјРї. РљРѕСЌС„С„. 2
    //float  tcC3;        //	РўРµСЂРјРѕРєРѕРјРї. РљРѕСЌС„С„. 2
    numeric::fixed  tcC0;        //	РўРµСЂРјРѕРєРѕРјРї. РљРѕСЌС„С„. 0
    numeric::fixed  tcC1;        //	РўРµСЂРјРѕРєРѕРјРї. РљРѕСЌС„С„. 1
    numeric::fixed  tcC2;        //	РўРµСЂРјРѕРєРѕРјРї. РљРѕСЌС„С„. 2
    numeric::fixed  tcC3;        //	РўРµСЂРјРѕРєРѕРјРї. РљРѕСЌС„С„. 2
    int8_t tcT0;        //	РўРµСЂРјРѕРєРѕРјРї. РџРѕСЂРѕРі 0
    int8_t tcT1;        //	РўРµСЂРјРѕРєРѕРјРї. РџРѕСЂРѕРі 1
    int8_t tcT2;        //	РўРµСЂРјРѕРєРѕРјРї. РџРѕСЂРѕРі 2
    _Type Type;         //	РўРёРї РґР°С‚С‡РёРєР°
    uint8_t Nnum;       //	РЎРµС‚РµРІРѕР№ РЅРѕРјРµСЂ
    uint8_t Valv;       //	Р Р°Р±РѕС‚Р° СЃ РєР»Р°РїР°РЅРѕРј
    uint16_t Snum;      //	РЎРµСЂРёР№РЅС‹Р№ РЅРѕРјРµСЂ
    uint16_t P1cnt;     //	РЎС‡РµС‚С‡РёРє РџРѕСЂРѕРі 1
    uint16_t P2cnt;     //	РЎС‡РµС‚С‡РёРє РџРѕСЂРѕРі 2
    uint16_t Prcnt;     //	РЎС‡РµС‚С‡РёРє РџРµСЂРµРіСЂСѓР·РєР°
    uint16_t tP1cnt;    //	РЎС‡РµС‚С‡РёРє РўРџ1
    uint16_t tP2cnt;    //	РЎС‡РµС‚С‡РёРє РўРџ2
    uint16_t Livecnt;   //	РЎС‡РµС‚С‡РёРє Р¶РёР·РЅРё
    //float PGS0;         //	PGS0
    //float uPGS0;        //	PGSU0
    numeric::fixed PGS0;         //	PGS0
    numeric::fixed uPGS0;        //	PGSU0
    _ID ID0;            //	ID0 РѕСЂРіР°РЅРёР·Р°С†РёРё Рё С‚РёРї СЃСЂРµРґСЃС‚РІР° РіСЂР°РґСѓРёСЂРѕРІРєРё Рё РЅР°СЃС‚СЂРѕР№РєРё
    _Date D0;           //	Р”Р°С‚Р° РіСЂР°РґСѓРёСЂРѕРІРєРё
    //float A1;           //	A1
    //float B1;           //	B1
    //float PGS1;         //	PGS1
    //float uPGS1;        //	PGSU1
    numeric::fixed A1;           //	A1
    numeric::fixed B1;           //	B1
    numeric::fixed PGS1;         //	PGS1
    numeric::fixed uPGS1;        //	PGSU1
    _ID ID1;            //	ID1 РѕСЂРіР°РЅРёР·Р°С†РёРё Рё С‚РёРї СЃСЂРµРґСЃС‚РІР° РіСЂР°РґСѓРёСЂРѕРІРєРё Рё РЅР°СЃС‚СЂРѕР№РєРё
    _Date D1;           //	Р”Р°С‚Р° РіСЂР°РґСѓРёСЂРѕРІРєРё
    //float A2;           //	A2
    //float B2;           //	B2
    //float PGS2;         //	PGS2
    //float uPGS2;        //	PGSU2
    numeric::fixed A2;           //	A2
    numeric::fixed B2;           //	B2
    numeric::fixed PGS2;         //	PGS2
    numeric::fixed uPGS2;        //	PGSU2
    _ID ID2;            //	ID2 РѕСЂРіР°РЅРёР·Р°С†РёРё Рё С‚РёРї СЃСЂРµРґСЃС‚РІР° РіСЂР°РґСѓРёСЂРѕРІРєРё Рё РЅР°СЃС‚СЂРѕР№РєРё
    _Date D2;          //	Р”Р°С‚Р° РіСЂР°РґСѓРёСЂРѕРІРєРё
    uint32_t parseErrorMask = ParseErrorNone;

    bool HasParseError(ParseError error) const
    {
        return (parseErrorMask & static_cast<uint32_t>(error)) != 0;
    }

    const SgitemDataUnion toSgitemDataUnion() const
    {
        SgitemDataUnion result;
        result.uint32[0] = vBuild;          //	Р’РµСЂСЃРёСЏ РџРћ build
        result.uint8[4] = vMaj;             //	Р’РµСЂСЃРёСЏ РџРћ major
        result.uint8[5] = vMin;             //	Р’РµСЂСЃРёСЏ РџРћ minor
        result.char8[6] = reserved1;        //	Р РµР·РµСЂРІ 1
        result.uint8[7] = eFlags.raw();     //	Р’РЅРµС€РЅРёРµ С„Р»Р°РіРё
        result.uint16[4] = iFlags.raw();    //	Р’РЅСѓС‚СЂРµРЅРЅРёРµ С„Р»Р°РіРё
        result.int8[10] = rT;               //	РСЃС‚РёРЅРЅР°СЏ С‚РµРјРїРµСЂР°С‚СѓСЂР°
        result.int8[11] = T;                //	Р Р°СЃСЃС‡РµС‚РЅР°СЏ С‚РµРјРїРµСЂР°С‚СѓСЂР°
       // if(typeid(X) == typeid(numeric::fixed))
       // {
            result.uint32[3] = U.toRaw();              //	РќР°РїСЂСЏР¶РµРЅРёРµ СЃРµРЅСЃРѕСЂР°
            result.uint32[4] = rC.toRaw();             //	РСЃС‚РёРЅРЅР°СЏ РєРѕРЅС†РµРЅС‚СЂР°С†РёСЏ
            result.uint32[5] = C.toRaw();              //	Р Р°СЃСЃС‡РµС‚РЅР°СЏ РєРѕРЅС†РµРЅС‚СЂР°С†РёСЏ
        /*}
        else
        {
           result.float32[3] = U;              //	РќР°РїСЂСЏР¶РµРЅРёРµ СЃРµРЅСЃРѕСЂР°
            result.float32[4] = rC;             //	РСЃС‚РёРЅРЅР°СЏ РєРѕРЅС†РµРЅС‚СЂР°С†РёСЏ
            result.float32[5] = C;              //	Р Р°СЃСЃС‡РµС‚РЅР°СЏ РєРѕРЅС†РµРЅС‚СЂР°С†РёСЏ
        }*/
        result.char8[24] = reserved2;       //	Р РµР·РµСЂРІ 2
        result.char8[25] = reserved3;       //	Р РµР·РµСЂРІ 3
        result.char8[26] = reserved4;       //	Р РµР·РµСЂРІ 4
        result.char8[27] = reserved5;       //	Р РµР·РµСЂРІ 4
       // if(typeid(X) == typeid(numeric::fixed))
       // {
            result.uint32[7] = P1.toRaw();             //	РџРѕСЂРѕРі 1
            result.uint32[8] = P2.toRaw();             //	РџРѕСЂРѕРі 2
            result.uint32[9] = Pr.toRaw();             //	РџРµСЂРµРіСЂСѓР·РєР°
        /*}
        else
        {
            result.float32[7] = P1;             //	РџРѕСЂРѕРі 1
            result.float32[8] = P2;             //	РџРѕСЂРѕРі 2
            result.float32[9] = Pr;             //	РџРµСЂРµРіСЂСѓР·РєР°
        }*/
        result.int8[40] = tP1;              //	РўРµРјРї. РџРѕСЂРѕРі 1
        result.int8[41] = tP2;              //	РўРµРјРї. РџРѕСЂРѕРі 2
        result.int8[42] = dT;               //	Р”РµР»СЊС‚Р° С‚РµРјРїРµСЂР°С‚СѓСЂС‹
        result.char8[43] = reserved6;       //	Р РµР·РµСЂРІ 6
       // if(typeid(X) == typeid(numeric::fixed))
       // {
            result.uint32[11] = tcC0.toRaw();          //	РўРµСЂРјРѕРєРѕРјРї. РљРѕСЌС„С„. 0
            result.uint32[12] = tcC1.toRaw();          //	РўРµСЂРјРѕРєРѕРјРї. РљРѕСЌС„С„. 1
            result.uint32[13] = tcC2.toRaw();          //	РўРµСЂРјРѕРєРѕРјРї. РљРѕСЌС„С„. 2
            result.uint32[14] = tcC3.toRaw();          //	РўРµСЂРјРѕРєРѕРјРї. РљРѕСЌС„С„. 3
        /*}
        else
        {
            result.float32[11] = tcC0;          //	РўРµСЂРјРѕРєРѕРјРї. РљРѕСЌС„С„. 0
            result.float32[12] = tcC1;          //	РўРµСЂРјРѕРєРѕРјРї. РљРѕСЌС„С„. 1
            result.float32[13] = tcC2;          //	РўРµСЂРјРѕРєРѕРјРї. РљРѕСЌС„С„. 2
            result.float32[14] = tcC3;          //	РўРµСЂРјРѕРєРѕРјРї. РљРѕСЌС„С„. 3
        }*/
        result.int8[60] = tcT0;             //	РўРµСЂРјРѕРєРѕРјРї. РџРѕСЂРѕРі 0
        result.int8[61] = tcT1;             //	РўРµСЂРјРѕРєРѕРјРї. РџРѕСЂРѕРі 1
        result.int8[62] = tcT2;             //	РўРµСЂРјРѕРєРѕРјРї. РџРѕСЂРѕРі 2
        result.uint8[63] = Type.raw();      //	РўРёРї РґР°С‚С‡РёРєР°
        result.uint8[64] = Nnum;            //	РЎРµС‚РµРІРѕР№ РЅРѕРјРµСЂ
        result.uint8[65] = Valv;            //	Р Р°Р±РѕС‚Р° СЃ РєР»Р°РїР°РЅРѕРј
        result.uint16[33] = Snum;           //	РЎРµСЂРёР№РЅС‹Р№ РЅРѕРјРµСЂ
        result.uint16[34] = P1cnt;          //	РЎС‡РµС‚С‡РёРє РџРѕСЂРѕРі 1
        result.uint16[35] = P2cnt;          //	РЎС‡РµС‚С‡РёРє РџРѕСЂРѕРі 2
        result.uint16[36] = Prcnt;          //	РЎС‡РµС‚С‡РёРє РџРµСЂРµРіСЂСѓР·РєР°
        result.uint16[37] = tP1cnt;         //	РЎС‡РµС‚С‡РёРє РўРџ1
        result.uint16[38] = tP2cnt;         //	РЎС‡РµС‚С‡РёРє РўРџ2
        result.uint16[39] = Livecnt;        //	РЎС‡РµС‚С‡РёРє Р¶РёР·РЅРё
        //if(typeid(X) == typeid(numeric::fixed))
        //{
            result.uint32[20] = PGS0.toRaw();          //	PGS0
            result.uint32[21] = uPGS0.toRaw();         //	PGSU0
        /*}
        else
        {
            result.float32[20] = PGS0;          //	PGS0
            result.float32[21] = uPGS0;         //	PGSU0
        }*/
        result.uint16[44] = ID0.raw();      //	ID0 РѕСЂРіР°РЅРёР·Р°С†РёРё Рё С‚РёРї СЃСЂРµРґСЃС‚РІР° РіСЂР°РґСѓРёСЂРѕРІРєРё Рё РЅР°СЃС‚СЂРѕР№РєРё
        result.uint16[45] = D0.raw();       //	Р”Р°С‚Р° РіСЂР°РґСѓРёСЂРѕРІРєРё
        //if(typeid(X) == typeid(numeric::fixed))
        //{
            result.uint32[23] = A1.toRaw();            //	A1
            result.uint32[24] = B1.toRaw();            //	B1
            result.uint32[25] = PGS1.toRaw();          //	PGS1
            result.uint32[26] = uPGS1.toRaw();         //	PGSU1
        /*}
        else
        {
            result.float32[23] = A1;            //	A1
            result.float32[24] = B1;            //	B1
            result.float32[25] = PGS1;          //	PGS1
            result.float32[26] = uPGS1;         //	PGSU1
        }*/
        result.uint16[54] = ID1.raw();      //	ID1 РѕСЂРіР°РЅРёР·Р°С†РёРё Рё С‚РёРї СЃСЂРµРґСЃС‚РІР° РіСЂР°РґСѓРёСЂРѕРІРєРё Рё РЅР°СЃС‚СЂРѕР№РєРё
        result.uint16[55] = D1.raw();       //	Р”Р°С‚Р° РіСЂР°РґСѓРёСЂРѕРІРєРё
        //if(typeid(X) == typeid(numeric::fixed))
        //{
            result.uint32[28] = A2.toRaw();            //	A2
            result.uint32[29] = B2.toRaw();            //	B2
            result.uint32[30] = PGS2.toRaw();          //	PGS2
            result.uint32[31] = uPGS2.toRaw();         //	PGSU2
        /*}
        else
        {
            result.float32[28] = A2;            //	A2
            result.float32[29] = B2;            //	B2
            result.float32[30] = PGS2;          //	PGS2
            result.float32[31] = uPGS2;         //	PGSU2
        }*/
        result.uint16[64] = ID2.raw();      //	ID2 РѕСЂРіР°РЅРёР·Р°С†РёРё Рё С‚РёРї СЃСЂРµРґСЃС‚РІР° РіСЂР°РґСѓРёСЂРѕРІРєРё Рё РЅР°СЃС‚СЂРѕР№РєРё
        result.uint16[65] = D2.raw();      //	Р”Р°С‚Р° РіСЂР°РґСѓРёСЂРѕРІРєРё

        return result;
    }

    const std::vector<uint16_t> toVector() const
    {
        SgitemDataUnion u = toSgitemDataUnion();
        std::vector<uint16_t> result;
        // Р—Р°РїРёСЃС‹РІР°РµРј РІ РІРµРєС‚РѕСЂ С‚РѕР»СЊРєРѕ С‚Рѕ,
        // С‡С‚Рѕ РґРѕСЃС‚СѓРїРЅРѕ РґР»СЏ Р·Р°РїРёСЃРё РІ РїСЂРёР±РѕСЂ
        for (int i = 14; i < SgitemDataSize/2; i++)
            result.push_back(u.uint16[i]);

        return result;
    }

    const std::vector<uint16_t> toVector(int start, int quantity) const
    {
        SgitemDataUnion u = toSgitemDataUnion();
        std::vector<uint16_t> result;

        if(start >= SgitemDataSize/2) return result;
        if(start + quantity > SgitemDataSize/2) return result;

        for (int i = start; i < start + quantity; i++)
            result.push_back(u.uint16[i]);

        return result;
    }

    static SgitemDataUnion unionFromByteArray(const QByteArray& array)
    {
        SgitemDataUnion result;
        for (int i = 0; i < SgitemDataSize; i++)
            result.char8[i] = array.at(i);

        return result;
    }

    void fromByteArray(const QByteArray& array)
    {
        if (array.size() != SgitemDataSize) return;
        this->parseErrorMask = ParseErrorNone;
        SgitemDataUnion u = unionFromByteArray(array);

        this->vBuild = u.uint32[0];          //	Р’РµСЂСЃРёСЏ РџРћ build
        this->vMaj = u.uint8[4];             //	Р’РµСЂСЃРёСЏ РџРћ major
        this->vMin = u.uint8[5];             //	Р’РµСЂСЃРёСЏ РџРћ minor
        this->reserved1 = u.char8[6];        //	Р РµР·РµСЂРІ 1
        this->eFlags = _eFlags::fromUINT8(u.uint8[7]);     //	Р’РЅРµС€РЅРёРµ С„Р»Р°РіРё
        this->iFlags = _iFlags::fromUINT16(u.uint16[4]);    //	Р’РЅСѓС‚СЂРµРЅРЅРёРµ С„Р»Р°РіРё
        this->rT = u.int8[10];               //	РСЃС‚РёРЅРЅР°СЏ С‚РµРјРїРµСЂР°С‚СѓСЂР°
        this->T = u.int8[11];                //	Р Р°СЃСЃС‡РµС‚РЅР°СЏ С‚РµРјРїРµСЂР°С‚СѓСЂР°
        //this->U = u.float32[3];              //	РќР°РїСЂСЏР¶РµРЅРёРµ СЃРµРЅСЃРѕСЂР°
        //this->rC = u.float32[4];             //	РСЃС‚РёРЅРЅР°СЏ РєРѕРЅС†РµРЅС‚СЂР°С†РёСЏ
        //this->C = u.float32[5];              //	Р Р°СЃСЃС‡РµС‚РЅР°СЏ РєРѕРЅС†РµРЅС‚СЂР°С†РёСЏ
        this->U = numeric::fixed::fromRaw(u.uint32[3]);              //	РќР°РїСЂСЏР¶РµРЅРёРµ СЃРµРЅСЃРѕСЂР°
        this->rC = numeric::fixed::fromRaw(u.uint32[4]);             //	РСЃС‚РёРЅРЅР°СЏ РєРѕРЅС†РµРЅС‚СЂР°С†РёСЏ
        this->C = numeric::fixed::fromRaw(u.uint32[5]);              //	Р Р°СЃСЃС‡РµС‚РЅР°СЏ РєРѕРЅС†РµРЅС‚СЂР°С†РёСЏ
        this->reserved2 = u.char8[24];       //	Р РµР·РµСЂРІ 2
        this->reserved3 = u.char8[25];       //	Р РµР·РµСЂРІ 3
        this->reserved4 = u.char8[26];       //	Р РµР·РµСЂРІ 4
        this->reserved5 = u.char8[27];       //	Р РµР·РµСЂРІ 4
        //this->P1 = u.float32[7];             //	РџРѕСЂРѕРі 1
        //this->P2 = u.float32[8];             //	РџРѕСЂРѕРі 2
        //this->Pr = u.float32[9];             //	РџРµСЂРµРіСЂСѓР·РєР°
        this->P1 = numeric::fixed::fromRaw(u.uint32[7]);             //	РџРѕСЂРѕРі 1
        this->P2 = numeric::fixed::fromRaw(u.uint32[8]);             //	РџРѕСЂРѕРі 2
        this->Pr = numeric::fixed::fromRaw(u.uint32[9]);             //	РџРµСЂРµРіСЂСѓР·РєР°
        this->tP1 = u.int8[40];              //	РўРµРјРї. РџРѕСЂРѕРі 1
        this->tP2 = u.int8[41];              //	РўРµРјРї. РџРѕСЂРѕРі 2
        this->dT = u.int8[42];               //	Р”РµР»СЊС‚Р° С‚РµРјРїРµСЂР°С‚СѓСЂС‹
        this->reserved6 = u.char8[43];       //	Р РµР·РµСЂРІ 6
        //this->tcC0 = u.float32[11];          //	РўРµСЂРјРѕРєРѕРјРї. РљРѕСЌС„С„. 0
        //this->tcC1 = u.float32[12];          //	РўРµСЂРјРѕРєРѕРјРї. РљРѕСЌС„С„. 1
        //this->tcC2 = u.float32[13];          //	РўРµСЂРјРѕРєРѕРјРї. РљРѕСЌС„С„. 2
        //this->tcC3 = u.float32[14];          //	РўРµСЂРјРѕРєРѕРјРї. РљРѕСЌС„С„. 3
        this->tcC0 = numeric::fixed::fromRaw(u.uint32[11]);          //	РўРµСЂРјРѕРєРѕРјРї. РљРѕСЌС„С„. 0
        this->tcC1 = numeric::fixed::fromRaw(u.uint32[12]);          //	РўРµСЂРјРѕРєРѕРјРї. РљРѕСЌС„С„. 1
        this->tcC2 = numeric::fixed::fromRaw(u.uint32[13]);          //	РўРµСЂРјРѕРєРѕРјРї. РљРѕСЌС„С„. 2
        this->tcC3 = numeric::fixed::fromRaw(u.uint32[14]);          //	РўРµСЂРјРѕРєРѕРјРї. РљРѕСЌС„С„. 3
        this->tcT0 = u.int8[60];             //	РўРµСЂРјРѕРєРѕРјРї. РџРѕСЂРѕРі 0
        this->tcT1 = u.int8[61];             //	РўРµСЂРјРѕРєРѕРјРї. РџРѕСЂРѕРі 1
        this->tcT2 = u.int8[62];             //	РўРµСЂРјРѕРєРѕРјРї. РџРѕСЂРѕРі 2
        this->Type = _Type::fromUINT8(u.uint8[63]);      //	РўРёРї РґР°С‚С‡РёРєР°
        this->Nnum = u.uint8[64];            //	РЎРµС‚РµРІРѕР№ РЅРѕРјРµСЂ
        this->Valv = u.uint8[65];            //	Р Р°Р±РѕС‚Р° СЃ РєР»Р°РїР°РЅРѕРј
        this->Snum = u.uint16[33];           //	РЎРµСЂРёР№РЅС‹Р№ РЅРѕРјРµСЂ
        this->P1cnt = u.uint16[34];          //	РЎС‡РµС‚С‡РёРє РџРѕСЂРѕРі 1
        this->P2cnt = u.uint16[35];          //	РЎС‡РµС‚С‡РёРє РџРѕСЂРѕРі 2
        this->Prcnt = u.uint16[36];          //	РЎС‡РµС‚С‡РёРє РџРµСЂРµРіСЂСѓР·РєР°
        this->tP1cnt = u.uint16[37];         //	РЎС‡РµС‚С‡РёРє РўРџ1
        this->tP2cnt = u.uint16[38];         //	РЎС‡РµС‚С‡РёРє РўРџ2
        this->Livecnt = u.uint16[39];        //	РЎС‡РµС‚С‡РёРє Р¶РёР·РЅРё
        //this->PGS0 = u.float32[20];          //	PGS0
        //this->uPGS0 = u.float32[21];         //	PGSU0
        this->PGS0 = numeric::fixed::fromRaw(u.uint32[20]);          //	PGS0
        this->uPGS0 = numeric::fixed::fromRaw(u.uint32[21]);         //	PGSU0
        this->ID0 = _ID::fromUINT16(u.uint16[44]);      //	ID0 РѕСЂРіР°РЅРёР·Р°С†РёРё Рё С‚РёРї СЃСЂРµРґСЃС‚РІР° РіСЂР°РґСѓРёСЂРѕРІРєРё Рё РЅР°СЃС‚СЂРѕР№РєРё
        this->D0 = _Date::fromUINT16(u.uint16[45]);       //	Р”Р°С‚Р° РіСЂР°РґСѓРёСЂРѕРІРєРё
        //this->A1 = u.float32[23];            //	A1
        //this->B1 = u.float32[24];            //	B1
        //this->PGS1 = u.float32[25];          //	PGS1
        //this->uPGS1 = u.float32[26];         //	PGSU1
        this->A1 = numeric::fixed::fromRaw(u.uint32[23]);            //	A1
        this->B1 = numeric::fixed::fromRaw(u.uint32[24]);            //	B1
        this->PGS1 = numeric::fixed::fromRaw(u.uint32[25]);          //	PGS1
        this->uPGS1 = numeric::fixed::fromRaw(u.uint32[26]);         //	PGSU1
        this->ID1 = _ID::fromUINT16(u.uint16[54]);      //	ID1 РѕСЂРіР°РЅРёР·Р°С†РёРё Рё С‚РёРї СЃСЂРµРґСЃС‚РІР° РіСЂР°РґСѓРёСЂРѕРІРєРё Рё РЅР°СЃС‚СЂРѕР№РєРё
        this->D1 = _Date::fromUINT16(u.uint16[55]);       //	Р”Р°С‚Р° РіСЂР°РґСѓРёСЂРѕРІРєРё
        //this->A2 = u.float32[28];            //	A2
        //this->B2 = u.float32[29];            //	B2
        //this->PGS2 = u.float32[30];          //	PGS2
        //this->uPGS2 = u.float32[31];         //	PGSU2
        this->A2 = numeric::fixed::fromRaw(u.uint32[28]);            //	A2
        this->B2 = numeric::fixed::fromRaw(u.uint32[29]);            //	B2
        this->PGS2 = numeric::fixed::fromRaw(u.uint32[30]);          //	PGS2
        this->uPGS2 = numeric::fixed::fromRaw(u.uint32[31]);         //	PGSU2
        this->ID2 = _ID::fromUINT16(u.uint16[64]);      //	ID2 РѕСЂРіР°РЅРёР·Р°С†РёРё Рё С‚РёРї СЃСЂРµРґСЃС‚РІР° РіСЂР°РґСѓРёСЂРѕРІРєРё Рё РЅР°СЃС‚СЂРѕР№РєРё
        this->D2 = _Date::fromUINT16(u.uint16[65]);      //	Р”Р°С‚Р° РіСЂР°РґСѓРёСЂРѕРІРєРё
    }
};
} // namespace domain

#endif // SGITEMDATA_H

