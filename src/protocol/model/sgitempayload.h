#ifndef SGITEMPAYLOAD_H
#define SGITEMPAYLOAD_H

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

namespace protocol::model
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

    struct _eFlags      //	Внешние флаги
    {
        bool Threshold1:1;       //	0 - Первый порог
        bool Threshold2:1;       //	1 - Второй порог
        bool TempThreshold1:1;   //	2 - 1 темп. порог
        bool TempThreshold2:1;   //	3 - 2 темп. порог
        bool SensorBroken:1;    //	4 - Обрыв сенсора
        bool ValveOpened:1;     //	5 - Клапан открыт
        bool ValveClosed:1;     //	6 - Клапан закрыт
        bool EndOfLife:1;        //	7 - Конец жизни
                                // Взведены 0 и 1 - перегрузка, 5 и 6 - обрыв клапана,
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

    struct _iFlags      //	Внутренние флаги
    {
        bool EndOfLife:1;       // 0 - Конец жизни
        bool Overload:1;        // 1 - Перегрузка
        bool SensorBroken:1;    // 2 - Обрыв сенсора
        bool EEPROMErr:1;       // 3 - Ошибка EEPROM
        bool Threshold1:1;       // 4 - 1 порог
        bool Threshold2:1;       // 5 - 2 порог
        bool ValveBroken:1;     // 6 - Обрыв клапана
        bool TempErr:1;         // 7 - Ошибка температуры
        bool TempThreshold1:1;         // 8 - 1 темп. порог
        bool TempThreshold2:1;         // 9 - 2 темп. порог
        bool ValveOpen:1;         // 10 - Клапан открыт
        bool ValveClosed:1;         // 11 - Клапан закрыт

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

    struct _Type        //	Тип датчика
    {
        unsigned short SensorType:4;    //	0 - Тип сенсора: 0 - CH4; 1 - CO
        unsigned short DeviceClass:2;   //	4 - Класс датчика: 1 - Бытовой; 2 - Промышленный.
        unsigned short Reserved1:2;     //	6 - Резерв 1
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

    struct _Date        //	Дата градуировки
    {
        unsigned short Day:5;           //	0 - День
        unsigned short Month:4;         //	5 - Месяц
        unsigned short Year:7;          //	9 - Год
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

    struct _ID          //	ID организации и тип средства градуировки и настройки
    {
        unsigned short OrgID:11;        //	0 - ID организации
        unsigned short Type:5;          //	11 - Тип средства градуировки и настройки:
                                        //	тип 0 - резерв;
                                        //	тип 1 - Программа настройки и градуировки СГИТЭм;
                                        //	тип 2 - МСС;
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

    uint32_t vBuild;    //	Версия ПО build
    uint8_t vMaj;       //	Версия ПО major
    uint8_t vMin;       //	Версия ПО minor
    char reserved1;     //	Резерв 1
    _eFlags eFlags;     //	Внешние флаги
    _iFlags iFlags;     //	Внутренние флаги
    int8_t rT;          //	Истинная температура
    int8_t T;           //	Рассчетная температура
    //float U;            //	Напряжение сенсора
    //float rC;           //	Истинная концентрация
    //float C;            //	Рассчетная концентрация
    numeric::fixed U;            //	Напряжение сенсора
    numeric::fixed rC;           //	Истинная концентрация
    numeric::fixed C;            //	Рассчетная концентрация
    char reserved2;     //	Резерв 2
    char reserved3;     //	Резерв 3
    char reserved4;     //	Резерв 4
    char reserved5;     //	Резерв 5
    //float P1;           //	Порог 1
    //float P2;           //	Порог 2
    //float Pr;           //	Перегрузка
    numeric::fixed P1;           //	Порог 1
    numeric::fixed P2;           //	Порог 2
    numeric::fixed Pr;           //	Перегрузка
    int8_t tP1;         //	Темп. Порог 1
    int8_t tP2;         //	Темп. Порог 2
    int8_t dT;          //	Дельта температуры
    char reserved6;     //	Резерв 6
    //float  tcC0;        //	Термокомп. Коэфф. 0
    //float  tcC1;        //	Термокомп. Коэфф. 1
    //float  tcC2;        //	Термокомп. Коэфф. 2
    //float  tcC3;        //	Термокомп. Коэфф. 2
    numeric::fixed  tcC0;        //	Термокомп. Коэфф. 0
    numeric::fixed  tcC1;        //	Термокомп. Коэфф. 1
    numeric::fixed  tcC2;        //	Термокомп. Коэфф. 2
    numeric::fixed  tcC3;        //	Термокомп. Коэфф. 2
    int8_t tcT0;        //	Термокомп. Порог 0
    int8_t tcT1;        //	Термокомп. Порог 1
    int8_t tcT2;        //	Термокомп. Порог 2
    _Type Type;         //	Тип датчика
    uint8_t Nnum;       //	Сетевой номер
    uint8_t Valv;       //	Работа с клапаном
    uint16_t Snum;      //	Серийный номер
    uint16_t P1cnt;     //	Счетчик Порог 1
    uint16_t P2cnt;     //	Счетчик Порог 2
    uint16_t Prcnt;     //	Счетчик Перегрузка
    uint16_t tP1cnt;    //	Счетчик ТП1
    uint16_t tP2cnt;    //	Счетчик ТП2
    uint16_t Livecnt;   //	Счетчик жизни
    //float PGS0;         //	PGS0
    //float uPGS0;        //	PGSU0
    numeric::fixed PGS0;         //	PGS0
    numeric::fixed uPGS0;        //	PGSU0
    _ID ID0;            //	ID0 организации и тип средства градуировки и настройки
    _Date D0;           //	Дата градуировки
    //float A1;           //	A1
    //float B1;           //	B1
    //float PGS1;         //	PGS1
    //float uPGS1;        //	PGSU1
    numeric::fixed A1;           //	A1
    numeric::fixed B1;           //	B1
    numeric::fixed PGS1;         //	PGS1
    numeric::fixed uPGS1;        //	PGSU1
    _ID ID1;            //	ID1 организации и тип средства градуировки и настройки
    _Date D1;           //	Дата градуировки
    //float A2;           //	A2
    //float B2;           //	B2
    //float PGS2;         //	PGS2
    //float uPGS2;        //	PGSU2
    numeric::fixed A2;           //	A2
    numeric::fixed B2;           //	B2
    numeric::fixed PGS2;         //	PGS2
    numeric::fixed uPGS2;        //	PGSU2
    _ID ID2;            //	ID2 организации и тип средства градуировки и настройки
    _Date D2;          //	Дата градуировки
    uint32_t parseErrorMask = ParseErrorNone;

    bool HasParseError(ParseError error) const
    {
        return (parseErrorMask & static_cast<uint32_t>(error)) != 0;
    }

    const SgitemDataUnion toSgitemDataUnion() const
    {
        SgitemDataUnion result;
        result.uint32[0] = vBuild;          //	Версия ПО build
        result.uint8[4] = vMaj;             //	Версия ПО major
        result.uint8[5] = vMin;             //	Версия ПО minor
        result.char8[6] = reserved1;        //	Резерв 1
        result.uint8[7] = eFlags.raw();     //	Внешние флаги
        result.uint16[4] = iFlags.raw();    //	Внутренние флаги
        result.int8[10] = rT;               //	Истинная температура
        result.int8[11] = T;                //	Рассчетная температура
       // if(typeid(X) == typeid(numeric::fixed))
       // {
            result.uint32[3] = U.toRaw();              //	Напряжение сенсора
            result.uint32[4] = rC.toRaw();             //	Истинная концентрация
            result.uint32[5] = C.toRaw();              //	Рассчетная концентрация
        /*}
        else
        {
           result.float32[3] = U;              //	Напряжение сенсора
            result.float32[4] = rC;             //	Истинная концентрация
            result.float32[5] = C;              //	Рассчетная концентрация
        }*/
        result.char8[24] = reserved2;       //	Резерв 2
        result.char8[25] = reserved3;       //	Резерв 3
        result.char8[26] = reserved4;       //	Резерв 4
        result.char8[27] = reserved5;       //	Резерв 4
       // if(typeid(X) == typeid(numeric::fixed))
       // {
            result.uint32[7] = P1.toRaw();             //	Порог 1
            result.uint32[8] = P2.toRaw();             //	Порог 2
            result.uint32[9] = Pr.toRaw();             //	Перегрузка
        /*}
        else
        {
            result.float32[7] = P1;             //	Порог 1
            result.float32[8] = P2;             //	Порог 2
            result.float32[9] = Pr;             //	Перегрузка
        }*/
        result.int8[40] = tP1;              //	Темп. Порог 1
        result.int8[41] = tP2;              //	Темп. Порог 2
        result.int8[42] = dT;               //	Дельта температуры
        result.char8[43] = reserved6;       //	Резерв 6
       // if(typeid(X) == typeid(numeric::fixed))
       // {
            result.uint32[11] = tcC0.toRaw();          //	Термокомп. Коэфф. 0
            result.uint32[12] = tcC1.toRaw();          //	Термокомп. Коэфф. 1
            result.uint32[13] = tcC2.toRaw();          //	Термокомп. Коэфф. 2
            result.uint32[14] = tcC3.toRaw();          //	Термокомп. Коэфф. 3
        /*}
        else
        {
            result.float32[11] = tcC0;          //	Термокомп. Коэфф. 0
            result.float32[12] = tcC1;          //	Термокомп. Коэфф. 1
            result.float32[13] = tcC2;          //	Термокомп. Коэфф. 2
            result.float32[14] = tcC3;          //	Термокомп. Коэфф. 3
        }*/
        result.int8[60] = tcT0;             //	Термокомп. Порог 0
        result.int8[61] = tcT1;             //	Термокомп. Порог 1
        result.int8[62] = tcT2;             //	Термокомп. Порог 2
        result.uint8[63] = Type.raw();      //	Тип датчика
        result.uint8[64] = Nnum;            //	Сетевой номер
        result.uint8[65] = Valv;            //	Работа с клапаном
        result.uint16[33] = Snum;           //	Серийный номер
        result.uint16[34] = P1cnt;          //	Счетчик Порог 1
        result.uint16[35] = P2cnt;          //	Счетчик Порог 2
        result.uint16[36] = Prcnt;          //	Счетчик Перегрузка
        result.uint16[37] = tP1cnt;         //	Счетчик ТП1
        result.uint16[38] = tP2cnt;         //	Счетчик ТП2
        result.uint16[39] = Livecnt;        //	Счетчик жизни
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
        result.uint16[44] = ID0.raw();      //	ID0 организации и тип средства градуировки и настройки
        result.uint16[45] = D0.raw();       //	Дата градуировки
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
        result.uint16[54] = ID1.raw();      //	ID1 организации и тип средства градуировки и настройки
        result.uint16[55] = D1.raw();       //	Дата градуировки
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
        result.uint16[64] = ID2.raw();      //	ID2 организации и тип средства градуировки и настройки
        result.uint16[65] = D2.raw();      //	Дата градуировки

        return result;
    }

    const std::vector<uint16_t> toVector() const
    {
        SgitemDataUnion u = toSgitemDataUnion();
        std::vector<uint16_t> result;
        // Записываем в вектор только то,
        // что доступно для записи в прибор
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

        this->vBuild = u.uint32[0];          //	Версия ПО build
        this->vMaj = u.uint8[4];             //	Версия ПО major
        this->vMin = u.uint8[5];             //	Версия ПО minor
        this->reserved1 = u.char8[6];        //	Резерв 1
        this->eFlags = _eFlags::fromUINT8(u.uint8[7]);     //	Внешние флаги
        this->iFlags = _iFlags::fromUINT16(u.uint16[4]);    //	Внутренние флаги
        this->rT = u.int8[10];               //	Истинная температура
        this->T = u.int8[11];                //	Рассчетная температура
        //this->U = u.float32[3];              //	Напряжение сенсора
        //this->rC = u.float32[4];             //	Истинная концентрация
        //this->C = u.float32[5];              //	Рассчетная концентрация
        this->U = numeric::fixed::fromRaw(u.uint32[3]);              //	Напряжение сенсора
        this->rC = numeric::fixed::fromRaw(u.uint32[4]);             //	Истинная концентрация
        this->C = numeric::fixed::fromRaw(u.uint32[5]);              //	Рассчетная концентрация
        this->reserved2 = u.char8[24];       //	Резерв 2
        this->reserved3 = u.char8[25];       //	Резерв 3
        this->reserved4 = u.char8[26];       //	Резерв 4
        this->reserved5 = u.char8[27];       //	Резерв 4
        //this->P1 = u.float32[7];             //	Порог 1
        //this->P2 = u.float32[8];             //	Порог 2
        //this->Pr = u.float32[9];             //	Перегрузка
        this->P1 = numeric::fixed::fromRaw(u.uint32[7]);             //	Порог 1
        this->P2 = numeric::fixed::fromRaw(u.uint32[8]);             //	Порог 2
        this->Pr = numeric::fixed::fromRaw(u.uint32[9]);             //	Перегрузка
        this->tP1 = u.int8[40];              //	Темп. Порог 1
        this->tP2 = u.int8[41];              //	Темп. Порог 2
        this->dT = u.int8[42];               //	Дельта температуры
        this->reserved6 = u.char8[43];       //	Резерв 6
        //this->tcC0 = u.float32[11];          //	Термокомп. Коэфф. 0
        //this->tcC1 = u.float32[12];          //	Термокомп. Коэфф. 1
        //this->tcC2 = u.float32[13];          //	Термокомп. Коэфф. 2
        //this->tcC3 = u.float32[14];          //	Термокомп. Коэфф. 3
        this->tcC0 = numeric::fixed::fromRaw(u.uint32[11]);          //	Термокомп. Коэфф. 0
        this->tcC1 = numeric::fixed::fromRaw(u.uint32[12]);          //	Термокомп. Коэфф. 1
        this->tcC2 = numeric::fixed::fromRaw(u.uint32[13]);          //	Термокомп. Коэфф. 2
        this->tcC3 = numeric::fixed::fromRaw(u.uint32[14]);          //	Термокомп. Коэфф. 3
        this->tcT0 = u.int8[60];             //	Термокомп. Порог 0
        this->tcT1 = u.int8[61];             //	Термокомп. Порог 1
        this->tcT2 = u.int8[62];             //	Термокомп. Порог 2
        this->Type = _Type::fromUINT8(u.uint8[63]);      //	Тип датчика
        this->Nnum = u.uint8[64];            //	Сетевой номер
        this->Valv = u.uint8[65];            //	Работа с клапаном
        this->Snum = u.uint16[33];           //	Серийный номер
        this->P1cnt = u.uint16[34];          //	Счетчик Порог 1
        this->P2cnt = u.uint16[35];          //	Счетчик Порог 2
        this->Prcnt = u.uint16[36];          //	Счетчик Перегрузка
        this->tP1cnt = u.uint16[37];         //	Счетчик ТП1
        this->tP2cnt = u.uint16[38];         //	Счетчик ТП2
        this->Livecnt = u.uint16[39];        //	Счетчик жизни
        //this->PGS0 = u.float32[20];          //	PGS0
        //this->uPGS0 = u.float32[21];         //	PGSU0
        this->PGS0 = numeric::fixed::fromRaw(u.uint32[20]);          //	PGS0
        this->uPGS0 = numeric::fixed::fromRaw(u.uint32[21]);         //	PGSU0
        this->ID0 = _ID::fromUINT16(u.uint16[44]);      //	ID0 организации и тип средства градуировки и настройки
        this->D0 = _Date::fromUINT16(u.uint16[45]);       //	Дата градуировки
        //this->A1 = u.float32[23];            //	A1
        //this->B1 = u.float32[24];            //	B1
        //this->PGS1 = u.float32[25];          //	PGS1
        //this->uPGS1 = u.float32[26];         //	PGSU1
        this->A1 = numeric::fixed::fromRaw(u.uint32[23]);            //	A1
        this->B1 = numeric::fixed::fromRaw(u.uint32[24]);            //	B1
        this->PGS1 = numeric::fixed::fromRaw(u.uint32[25]);          //	PGS1
        this->uPGS1 = numeric::fixed::fromRaw(u.uint32[26]);         //	PGSU1
        this->ID1 = _ID::fromUINT16(u.uint16[54]);      //	ID1 организации и тип средства градуировки и настройки
        this->D1 = _Date::fromUINT16(u.uint16[55]);       //	Дата градуировки
        //this->A2 = u.float32[28];            //	A2
        //this->B2 = u.float32[29];            //	B2
        //this->PGS2 = u.float32[30];          //	PGS2
        //this->uPGS2 = u.float32[31];         //	PGSU2
        this->A2 = numeric::fixed::fromRaw(u.uint32[28]);            //	A2
        this->B2 = numeric::fixed::fromRaw(u.uint32[29]);            //	B2
        this->PGS2 = numeric::fixed::fromRaw(u.uint32[30]);          //	PGS2
        this->uPGS2 = numeric::fixed::fromRaw(u.uint32[31]);         //	PGSU2
        this->ID2 = _ID::fromUINT16(u.uint16[64]);      //	ID2 организации и тип средства градуировки и настройки
        this->D2 = _Date::fromUINT16(u.uint16[65]);      //	Дата градуировки
    }
};
} // namespace protocol::model

namespace domain
{
using SgitemDataUnion = ::protocol::model::SgitemDataUnion;
using SgitemData = ::protocol::model::SgitemData;
} // namespace domain

#endif // SGITEMPAYLOAD_H

