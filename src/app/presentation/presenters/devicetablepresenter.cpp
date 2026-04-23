#include "app/presentation/presenters/devicetablepresenter.h"

#include <QCoreApplication>
#include <QTableWidget>

#include "app/core/calibrationstatuschecker.h"
#include "app/presentation/presenters/tablerowstatepresenter.h"
#include "app/ui/theme.h"
#include "protocol/model/sgitempayload.h"
#include "app/core/utf8text.h"

namespace app::presentation::presenters
{
namespace
{
QString formatSensorResourceHours(uint16_t sensorResourceHours)
{
    return QCoreApplication::translate("DeviceTablePresenter", "%1 ч").arg(sensorResourceHours);
}

QString fixedToDisplay(const protocol::model::SgitemData& data,
                       numeric::fixed value,
                       protocol::model::SgitemData::ParseError parseError)
{
    if (data.HasParseError(parseError))
        return "NaN";
    return QString::fromStdString(value);
}

void setItemText(QTableWidget* table, int row, int column, const QString& text)
{
    if (table == nullptr || row < 0 || row >= table->rowCount() || column < 0 || column >= table->columnCount())
        return;

    auto* item = table->item(row, column);
    if (item != nullptr)
        item->setText(text);
}

QTableWidgetItem* ensureItem(QTableWidget* table, int row, int column)
{
    if (table == nullptr || row < 0 || row >= table->rowCount() || column < 0 || column >= table->columnCount())
        return nullptr;

    auto* item = table->item(row, column);
    if (item == nullptr)
    {
        item = new QTableWidgetItem();
        item->setTextAlignment(Qt::AlignCenter);
        table->setItem(row, column, item);
    }
    return item;
}
} // namespace

void DeviceTablePresenter::ApplyPollingSuccess(QTableWidget* table,
                                               int row,
                                               int absoluteAddr,
                                               const protocol::model::SgitemData& data,
                                               bool deprecatedProtocol,
                                               bool markTempCompInvalid,
                                               bool isWorkMode)
{
    if (table == nullptr || row < 0 || row >= table->rowCount())
        return;

    QString sensorLabel = "N/A";
    if (data.Type.SensorType == FLAG_CO_TYPE)
        sensorLabel = "CO";
    else if (data.Type.SensorType == FLAG_CH4_TYPE)
        sensorLabel = "CH4";

    setItemText(table, row, 0, sensorLabel);
    setItemText(table, row, 1, QString::number(data.Snum));
    setItemText(table, row, 2, fixedToDisplay(data, data.U, protocol::model::SgitemData::ParseErrorU));

    const bool calibrationInvalid =
        !app::core::CalibrationStatusChecker::IsCalibrationValid(data, deprecatedProtocol);
    const bool methaneSensorBroken =
        data.Type.SensorType == FLAG_CH4_TYPE &&
        data.iFlags.SensorBroken;

    QString concentrationText = fixedToDisplay(data, data.C, protocol::model::SgitemData::ParseErrorC);
    if (calibrationInvalid || methaneSensorBroken)
        concentrationText += "*";
    setItemText(table, row, 3, concentrationText);

    if (data.Type.SensorType == FLAG_CH4_TYPE)
        setItemText(table, row, 4, QString::number(data.T));
    else
        setItemText(table, row, 4, "-");

    if (data.iFlags.Overload)
        setItemText(table, row, 5, app::core::utf8::u8s(u8"Пр."));
    else if (data.iFlags.Threshold2)
        setItemText(table, row, 5, app::core::utf8::u8s(u8"П II"));
    else if (data.iFlags.Threshold1)
        setItemText(table, row, 5, app::core::utf8::u8s(u8"П I"));
    else
        setItemText(table, row, 5, "");

    if (isWorkMode)
    {
        if (data.iFlags.TempThreshold1)
            setItemText(table, row, 6, app::core::utf8::u8s(u8"ТП I"));
        else if (data.iFlags.TempThreshold2)
            setItemText(table, row, 6, app::core::utf8::u8s(u8"ТП II"));
        else
            setItemText(table, row, 6, "");

    }
    else
    {
        if (auto* lifeItem = ensureItem(table, row, 6))
        {
            lifeItem->setText(formatSensorResourceHours(data.Livecnt));
            const double days = static_cast<double>(data.Livecnt) / 24.0;
            lifeItem->setToolTip(
                QCoreApplication::translate("DeviceTablePresenter", "Ресурс сенсора: %1 ч\nПримерно: %2 д")
                    .arg(data.Livecnt)
                    .arg(QString::number(days, 'f', days >= 100.0 ? 0 : 1)));
        }
    }

    auto* headerItem = table->verticalHeaderItem(row);
    if (headerItem != nullptr)
        headerItem->setText(QString::number(data.Nnum != 0 ? data.Nnum : absoluteAddr));

    if (markTempCompInvalid)
        app::presentation::presenters::TableRowStatePresenter::SetRowColor(table, row, ::ui::theme::kTempCompInvalidMark);
    else if (deprecatedProtocol)
        app::presentation::presenters::TableRowStatePresenter::SetRowColor(table, row, ::ui::theme::kLegacyMark);
}

void DeviceTablePresenter::ApplyPollingNoReply(QTableWidget* table, int row, int absoluteAddr)
{
    if (table == nullptr || row < 0 || row >= table->rowCount())
        return;

    app::presentation::presenters::TableRowStatePresenter::ClearRow(table, row);
    setItemText(table, row, 0, app::core::utf8::u8s(u8"ОБРЫВ"));

    auto* headerItem = table->verticalHeaderItem(row);
    if (headerItem != nullptr)
        headerItem->setText(QString::number(absoluteAddr));

    app::presentation::presenters::TableRowStatePresenter::SetRowColor(table, row, ::ui::theme::kNoReply);
}
} // namespace app::presentation::presenters

