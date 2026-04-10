#include "app/presentation/presenters/systeminfotablepresenter.h"

#include <QDate>
#include <QHeaderView>
#include <QTableWidget>
#include <QStringList>

#include "app/ui/theme.h"
#include "device/devicesession.h"
#include "protocol/model/sgitempayload.h"
#include "app/core/utf8text.h"

namespace app::presentation::presenters
{
void SystemInfoTablePresenter::Clear(QTableWidget* table)
{
    if (table == nullptr)
        return;

    const QColor normalBg = table->palette().base().color();
    for (int i = 0; i < table->rowCount(); ++i)
    {
        auto* item = table->item(i, 0);
        if (item == nullptr)
            continue;
        item->setText("");
        item->setBackground(normalBg);
    }
}

void SystemInfoTablePresenter::Populate(QTableWidget* table,
                                        const protocol::model::SgitemData& data,
                                        const device::DeviceCapabilities& caps,
                                        const QString& protocolName)
{
    if (table == nullptr)
        return;

    const bool hasExtendedInfo = caps.supportsExtendedSystemInfo;
    const bool hasTempComp = caps.supportsTempCompWrite;
    const bool hasTempThresholds = caps.supportsTempThresholds;
    QString str;
    const QColor normalBg = table->palette().base().color();
    const QColor errorBg = ::ui::theme::kError;

    const auto setFixedWithParseState = [&](int row,
                                            numeric::fixed value,
                                            protocol::model::SgitemData::ParseError parseError)
    {
        auto* item = table->item(row, 0);
        if (item == nullptr)
            return;

        const bool hasParseError = data.HasParseError(parseError);
        item->setText(hasParseError ? QStringLiteral("NaN")
                                    : QString::fromStdString(value.toString(4)));
        item->setBackground(hasParseError ? errorBg : normalBg);
    };

    QString versionText;
    if (hasExtendedInfo)
        versionText = QString("%1.%2.%3").arg(data.vMaj).arg(data.vMin).arg(data.vBuild);
    else
        versionText = QString("%1.%2 (limited)").arg(data.vMaj).arg(data.vMin);
    const QString protocolText = app::core::utf8::u8s(u8"Протокол: %1").arg(protocolName);
    table->item(0, 0)->setText(versionText + "\n" + protocolText);
    table->item(0, 0)->setTextAlignment(Qt::AlignLeft | Qt::AlignVCenter);
    table->verticalHeader()->resizeSection(0, 44);

    setFixedWithParseState(1, data.PGS0, protocol::model::SgitemData::ParseErrorPGS0);
    setFixedWithParseState(2, data.uPGS0, protocol::model::SgitemData::ParseErrorUPGS0);
    setFixedWithParseState(3, data.PGS1, protocol::model::SgitemData::ParseErrorPGS1);
    setFixedWithParseState(4, data.uPGS1, protocol::model::SgitemData::ParseErrorUPGS1);
    setFixedWithParseState(5, data.PGS2, protocol::model::SgitemData::ParseErrorPGS2);
    setFixedWithParseState(6, data.uPGS2, protocol::model::SgitemData::ParseErrorUPGS2);
    setFixedWithParseState(7, data.A1, protocol::model::SgitemData::ParseErrorA1);
    setFixedWithParseState(8, data.B1, protocol::model::SgitemData::ParseErrorB1);
    setFixedWithParseState(9, data.A2, protocol::model::SgitemData::ParseErrorA2);
    setFixedWithParseState(10, data.B2, protocol::model::SgitemData::ParseErrorB2);

    const QString format = app::core::utf8::u8s(u8"орг.: %1, тип: %2");
    QString inf1;
    QString inf2;
    QString inf3;

    if (!hasExtendedInfo)
    {
        inf1 = QStringLiteral("N/A");
        inf2 = QStringLiteral("N/A");
        inf3 = QStringLiteral("N/A");
    }
    else
    {
        if (data.ID0.raw() == 0 && data.D0.raw() == 0)
        {
            inf1 = app::core::utf8::u8s(u8"Нет данных");
        }
        else
        {
            inf1 = format.arg(data.ID0.OrgID).arg(data.ID0.Type);
            if (data.D0.raw() != 0)
            {
                const QDate date(data.D0.Year + 2020, data.D0.Month, data.D0.Day);
                inf1 += app::core::utf8::u8s(u8", дата: ") + date.toString(QStringLiteral("dd.MM.yyyy"));
            }
        }

        if (data.ID1.raw() == 0 && data.D1.raw() == 0)
        {
            inf2 = app::core::utf8::u8s(u8"Нет данных");
        }
        else
        {
            inf2 = format.arg(data.ID1.OrgID).arg(data.ID1.Type);
            if (data.D1.raw() != 0)
            {
                const QDate date(data.D1.Year + 2020, data.D1.Month, data.D1.Day);
                inf2 += app::core::utf8::u8s(u8", дата: ") + date.toString(QStringLiteral("dd.MM.yyyy"));
            }
        }

        if (data.ID2.raw() == 0 && data.D2.raw() == 0)
        {
            inf3 = app::core::utf8::u8s(u8"Нет данных");
        }
        else
        {
            inf3 = format.arg(data.ID2.OrgID).arg(data.ID2.Type);
            if (data.D2.raw() != 0)
            {
                const QDate date(data.D2.Year + 2020, data.D2.Month, data.D2.Day);
                inf3 += app::core::utf8::u8s(u8", дата: ") + date.toString(QStringLiteral("dd.MM.yyyy"));
            }
        }
    }

    table->item(11, 0)->setText(inf1);
    table->item(12, 0)->setText(inf2);
    table->item(13, 0)->setText(inf3);

    str = QString::number(data.Livecnt) + " (";
    const unsigned int d = data.Livecnt / 24;
    const unsigned int y = d / 365;
    if (d != 0)
    {
        str += QString::number(d);
        if (d % 10 == 1 && d % 100 != 11)
            str += app::core::utf8::u8s(u8" день ");
        else if (d % 10 >= 2 && d % 10 <= 4 && (d % 100 < 10 || d % 100 >= 20))
            str += app::core::utf8::u8s(u8" дня");
        else
            str += app::core::utf8::u8s(u8" дней");
        if (y > 0)
        {
            str += "; >" + QString::number(y);
            if (y == 1)
                str += app::core::utf8::u8s(u8" года");
            else
                str += app::core::utf8::u8s(u8" лет");
        }
    }
    str += ")";
    table->item(14, 0)->setText(str);

    table->item(15, 0)->setText(QString::number(data.P1cnt));
    table->item(16, 0)->setText(QString::number(data.P2cnt));
    table->item(17, 0)->setText(QString::number(data.Prcnt));
    table->item(18, 0)->setText(QString::number(data.tP1cnt));
    table->item(19, 0)->setText(hasTempThresholds ? QString::number(data.tP2cnt) : QStringLiteral("N/A"));

    str = QString::number(data.iFlags.raw());
    if (data.iFlags.raw() == 0)
    {
        str.append(app::core::utf8::u8s(u8" (всё в норме)"));
    }
    else
    {
        QStringList list;
        if (data.iFlags.EndOfLife)
        {
            list.append(app::core::utf8::u8s(u8"конец жизни"));
        }
        else
        {
            if (data.iFlags.SensorBroken)
                list.append(app::core::utf8::u8s(u8"обрыв сенсора"));
            else if (data.iFlags.Overload)
                list.append(app::core::utf8::u8s(u8"перегрузка"));
            else if (data.iFlags.Threshold2)
                list.append(app::core::utf8::u8s(u8"2 порог"));
            else if (data.iFlags.Threshold1)
                list.append(app::core::utf8::u8s(u8"1 порог"));

            if (data.iFlags.EEPROMErr)
                list.append(app::core::utf8::u8s(u8"ошибка EEPROM"));

            if (data.iFlags.ValveBroken)
                list.append(app::core::utf8::u8s(u8"обрыв клапана"));
            else
            {
                if (data.iFlags.ValveOpen)
                    list.append(app::core::utf8::u8s(u8"клапан открыт"));
                if (data.iFlags.ValveClosed)
                    list.append(app::core::utf8::u8s(u8"клапан закрыт"));
            }

            if (data.iFlags.TempErr)
                list.append(app::core::utf8::u8s(u8"ошибка температуры"));
            else if (data.iFlags.TempThreshold2)
                list.append(app::core::utf8::u8s(u8"2 темп. порог"));
            else if (data.iFlags.TempThreshold1)
                list.append(app::core::utf8::u8s(u8"1 темп. порог"));
        }
        str.append(" (" + list.join(QStringLiteral(", ")) + ")");
    }

    table->item(20, 0)->setText(str);
    table->item(21, 0)->setText(QString::number(data.rT));
    table->item(22, 0)->setText(QString::number(data.dT));
    table->item(23, 0)->setText(hasTempComp ? QString::fromStdString(data.tcC0.toString(4)) : QStringLiteral("N/A"));
    table->item(24, 0)->setText(hasTempComp ? QString::fromStdString(data.tcC1.toString(4)) : QStringLiteral("N/A"));
    table->item(25, 0)->setText(hasTempComp ? QString::fromStdString(data.tcC2.toString(4)) : QStringLiteral("N/A"));
    table->item(26, 0)->setText(hasTempComp ? QString::fromStdString(data.tcC3.toString(4)) : QStringLiteral("N/A"));
    table->item(27, 0)->setText(hasTempComp ? QString::number(data.tcT0) : QStringLiteral("N/A"));
    table->item(28, 0)->setText(hasTempComp ? QString::number(data.tcT1) : QStringLiteral("N/A"));
    table->item(29, 0)->setText(hasTempComp ? QString::number(data.tcT2) : QStringLiteral("N/A"));

    // Re-apply NaN highlighting for values represented as text.
    for (int row = 0; row < table->rowCount(); ++row)
    {
        auto* item = table->item(row, 0);
        if (item == nullptr)
            continue;
        const QString text = item->text().trimmed();
        const bool isNaN = text.compare(QStringLiteral("NaN"), Qt::CaseInsensitive) == 0;
        item->setBackground(isNaN ? errorBg : normalBg);
    }
}
} // namespace app::presentation::presenters



