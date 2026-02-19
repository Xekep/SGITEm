#include "app/presentation/presenters/systeminfotablepresenter.h"

#include <QDate>
#include <QHeaderView>
#include <QTableWidget>
#include <QStringList>

#include "device/devicesession.h"
#include "domain/sgitemdata.h"

namespace app::ui::presenters
{
void SystemInfoTablePresenter::Clear(QTableWidget* table)
{
    if (table == nullptr)
        return;

    for (int i = 0; i < table->rowCount(); ++i)
        table->item(i, 0)->setText("");
}

void SystemInfoTablePresenter::Populate(QTableWidget* table,
                                        const domain::SgitemData& data,
                                        const device::DeviceCapabilities& caps,
                                        const QString& protocolName)
{
    if (table == nullptr)
        return;

    const bool hasExtendedInfo = caps.supportsExtendedSystemInfo;
    const bool hasTempComp = caps.supportsTempCompWrite;
    const bool hasTempThresholds = caps.supportsTempThresholds;
    QString str;

    QString versionText;
    if (hasExtendedInfo)
        versionText = QString("%1.%2.%3").arg(data.vMaj).arg(data.vMin).arg(data.vBuild);
    else
        versionText = QString("%1.%2 (limited)").arg(data.vMaj).arg(data.vMin);
    const QString protocolText = QString("РџСЂРѕС‚РѕРєРѕР»: %1").arg(protocolName);
    table->item(0, 0)->setText(versionText + "\n" + protocolText);
    table->item(0, 0)->setTextAlignment(Qt::AlignLeft | Qt::AlignVCenter);
    table->verticalHeader()->resizeSection(0, 44);

    table->item(1, 0)->setText(QString::fromStdString(data.PGS0.toString(4)));
    table->item(2, 0)->setText(QString::fromStdString(data.uPGS0.toString(4)));
    table->item(3, 0)->setText(QString::fromStdString(data.PGS1.toString(4)));
    table->item(4, 0)->setText(QString::fromStdString(data.uPGS1.toString(4)));
    table->item(5, 0)->setText(QString::fromStdString(data.PGS2.toString(4)));
    table->item(6, 0)->setText(QString::fromStdString(data.uPGS2.toString(4)));
    table->item(7, 0)->setText(QString::fromStdString(data.A1.toString(4)));
    table->item(8, 0)->setText(QString::fromStdString(data.B1.toString(4)));
    table->item(9, 0)->setText(QString::fromStdString(data.A2.toString(4)));
    table->item(10, 0)->setText(QString::fromStdString(data.B2.toString(4)));

    const QString format = "РѕСЂРі.: %1, С‚РёРї: %2";
    QString inf1;
    QString inf2;
    QString inf3;

    if (!hasExtendedInfo)
    {
        inf1 = "N/A";
        inf2 = "N/A";
        inf3 = "N/A";
    }
    else
    {
        if (data.ID0.raw() == 0 && data.D0.raw() == 0)
        {
            inf1 = "РќРµС‚ РґР°РЅРЅС‹С…";
        }
        else
        {
            inf1 = format.arg(data.ID0.OrgID).arg(data.ID0.Type);
            if (data.D0.raw() != 0)
            {
                const QDate date(data.D0.Year + 2020, data.D0.Month, data.D0.Day);
                inf1 += ", РґР°С‚Р°: " + date.toString("dd.MM.yyyy");
            }
        }

        if (data.ID1.raw() == 0 && data.D1.raw() == 0)
        {
            inf2 = "РќРµС‚ РґР°РЅРЅС‹С…";
        }
        else
        {
            inf2 = format.arg(data.ID1.OrgID).arg(data.ID1.Type);
            if (data.D1.raw() != 0)
            {
                const QDate date(data.D1.Year + 2020, data.D1.Month, data.D1.Day);
                inf2 += ", РґР°С‚Р°: " + date.toString("dd.MM.yyyy");
            }
        }

        if (data.ID2.raw() == 0 && data.D2.raw() == 0)
        {
            inf3 = "РќРµС‚ РґР°РЅРЅС‹С…";
        }
        else
        {
            inf3 = format.arg(data.ID2.OrgID).arg(data.ID2.Type);
            if (data.D2.raw() != 0)
            {
                const QDate date(data.D2.Year + 2020, data.D2.Month, data.D2.Day);
                inf3 += ", РґР°С‚Р°: " + date.toString("dd.MM.yyyy");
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
            str += " РґРµРЅСЊ ";
        else if (d % 10 >= 2 && d % 10 <= 4 && (d % 100 < 10 || d % 100 >= 20))
            str += " РґРЅСЏ";
        else
            str += " РґРЅРµР№";
        if (y > 0)
        {
            str += "; >" + QString::number(y);
            if (y == 1)
                str += " РіРѕРґР°";
            else
                str += " Р»РµС‚";
        }
    }
    str += ")";
    table->item(14, 0)->setText(str);

    table->item(15, 0)->setText(QString::number(data.P1cnt));
    table->item(16, 0)->setText(QString::number(data.P2cnt));
    table->item(17, 0)->setText(QString::number(data.Prcnt));
    table->item(18, 0)->setText(QString::number(data.tP1cnt));
    table->item(19, 0)->setText(hasTempThresholds ? QString::number(data.tP2cnt) : "N/A");

    str = QString::number(data.iFlags.raw());
    if (data.iFlags.raw() == 0)
    {
        str.append(" (РІСЃС‘ РІ РЅРѕСЂРјРµ)");
    }
    else
    {
        QStringList list;
        if (data.iFlags.EndOfLife)
        {
            list.append("РєРѕРЅРµС† Р¶РёР·РЅРё");
        }
        else
        {
            if (data.iFlags.SensorBroken)
                list.append("РѕР±СЂС‹РІ СЃРµРЅСЃРѕСЂР°");
            else if (data.iFlags.Overload)
                list.append("РїРµСЂРµРіСЂСѓР·РєР°");
            else if (data.iFlags.Threshold2)
                list.append("2 РїРѕСЂРѕРі");
            else if (data.iFlags.Threshold1)
                list.append("1 РїРѕСЂРѕРі");

            if (data.iFlags.EEPROMErr)
                list.append("РѕС€РёР±РєР° EEPROM");

            if (data.iFlags.ValveBroken)
                list.append("РѕР±СЂС‹РІ РєР»Р°РїР°РЅР°");
            else
            {
                if (data.iFlags.ValveOpen)
                    list.append("РєР»Р°РїР°РЅ РѕС‚РєСЂС‹С‚");
                if (data.iFlags.ValveClosed)
                    list.append("РєР»Р°РїР°РЅ Р·Р°РєСЂС‹С‚");
            }

            if (data.iFlags.TempErr)
                list.append("РѕС€РёР±РєР° С‚РµРјРїРµСЂР°С‚СѓСЂС‹");
            else if (data.iFlags.TempThreshold2)
                list.append("2 С‚РµРјРї. РїРѕСЂРѕРі");
            else if (data.iFlags.TempThreshold1)
                list.append("1 С‚РµРјРї. РїРѕСЂРѕРі");
        }
        str.append(" (" + list.join(", ") + ")");
    }

    table->item(20, 0)->setText(str);
    table->item(21, 0)->setText(QString::number(data.rT));
    table->item(22, 0)->setText(QString::number(data.dT));
    table->item(23, 0)->setText(hasTempComp ? QString::fromStdString(data.tcC0.toString(4)) : "N/A");
    table->item(24, 0)->setText(hasTempComp ? QString::fromStdString(data.tcC1.toString(4)) : "N/A");
    table->item(25, 0)->setText(hasTempComp ? QString::fromStdString(data.tcC2.toString(4)) : "N/A");
    table->item(26, 0)->setText(hasTempComp ? QString::fromStdString(data.tcC3.toString(4)) : "N/A");
    table->item(27, 0)->setText(hasTempComp ? QString::number(data.tcT0) : "N/A");
    table->item(28, 0)->setText(hasTempComp ? QString::number(data.tcT1) : "N/A");
    table->item(29, 0)->setText(hasTempComp ? QString::number(data.tcT2) : "N/A");
}
} // namespace app::ui::presenters


