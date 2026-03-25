#include "app/presentation/presenters/devicetablepresenter.h"

#include <QCoreApplication>
#include <QTableWidget>

#include "app/core/calibrationstatuschecker.h"
#include "app/presentation/presenters/tablerowstatepresenter.h"
#include "app/ui/theme.h"
#include "protocol/model/sgitempayload.h"

namespace app::presentation::presenters
{
namespace
{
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
        setItemText(table, row, 5, QCoreApplication::translate("DeviceTablePresenter", "Пр."));
    else if (data.iFlags.Threshold2)
        setItemText(table, row, 5, QCoreApplication::translate("DeviceTablePresenter", "П II"));
    else if (data.iFlags.Threshold1)
        setItemText(table, row, 5, QCoreApplication::translate("DeviceTablePresenter", "П I"));
    else
        setItemText(table, row, 5, "");

    if (isWorkMode)
    {
        if (data.iFlags.TempThreshold1)
            setItemText(table, row, 6, QCoreApplication::translate("DeviceTablePresenter", "ТП I"));
        else if (data.iFlags.TempThreshold2)
            setItemText(table, row, 6, QCoreApplication::translate("DeviceTablePresenter", "ТП II"));
        else
            setItemText(table, row, 6, "");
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
    setItemText(table, row, 0, QCoreApplication::translate("DeviceTablePresenter", "ОБРЫВ"));

    auto* headerItem = table->verticalHeaderItem(row);
    if (headerItem != nullptr)
        headerItem->setText(QString::number(absoluteAddr));

    app::presentation::presenters::TableRowStatePresenter::SetRowColor(table, row, ::ui::theme::kNoReply);
}
} // namespace app::presentation::presenters




