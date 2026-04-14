#include "app/ui/trend/trendeventdetector.h"

#include "app/core/utf8text.h"
#include "protocol/model/sgitempayload.h"

namespace app::ui::trend
{

QVector<TrendEventPoint> TrendEventDetector::Detect(uint16_t currentFlags,
                                                    const QDateTime& now,
                                                    double concentration)
{
    QVector<TrendEventPoint> events;
    if (!previousFlags_.has_value())
    {
        previousFlags_ = currentFlags;
        return events;
    }

    auto addEvent = [&](const QString& text,
                        int thresholdLevel = 0,
                        TrendEventCategory category = TrendEventCategory::General) {
        events.push_back({now, concentration, text, thresholdLevel, category});
    };

    const auto prev = protocol::model::SgitemData::_iFlags::fromUINT16(previousFlags_.value());
    const auto curr = protocol::model::SgitemData::_iFlags::fromUINT16(currentFlags);

    const auto hasThreshold1 = [](const protocol::model::SgitemData::_iFlags& f) {
        return f.Threshold1 || f.Threshold2 || f.Overload;
    };
    const auto hasThreshold2 = [](const protocol::model::SgitemData::_iFlags& f) {
        return f.Threshold2 || f.Overload;
    };

    if (prev.Overload && !curr.Overload)
        addEvent(app::core::utf8::u8s(u8"Перегрузка снята"), 2, TrendEventCategory::GasThreshold);
    if (hasThreshold2(prev) && !hasThreshold2(curr))
        addEvent(app::core::utf8::u8s(u8"Порог 2 снят"), 2, TrendEventCategory::GasThreshold);
    if (hasThreshold1(prev) && !hasThreshold1(curr))
        addEvent(app::core::utf8::u8s(u8"Порог 1 снят"), 1, TrendEventCategory::GasThreshold);

    if (curr.Threshold1 && !hasThreshold1(prev))
        addEvent(app::core::utf8::u8s(u8"Порог 1"), 1, TrendEventCategory::GasThreshold);
    else if (curr.Threshold2 && !hasThreshold2(prev))
        addEvent(app::core::utf8::u8s(u8"Порог 2"), 2, TrendEventCategory::GasThreshold);
    else if (curr.Overload && !prev.Overload)
        addEvent(app::core::utf8::u8s(u8"Перегрузка"), 2, TrendEventCategory::GasThreshold);

    const auto hasTempThreshold1 = [](const protocol::model::SgitemData::_iFlags& f) {
        return f.TempThreshold1 || f.TempThreshold2;
    };
    const auto hasTempThreshold2 = [](const protocol::model::SgitemData::_iFlags& f) {
        return f.TempThreshold2;
    };

    if (hasTempThreshold2(prev) && !hasTempThreshold2(curr))
        addEvent(app::core::utf8::u8s(u8"Темп. порог 2 снят"), 0, TrendEventCategory::TemperatureThreshold);
    if (hasTempThreshold1(prev) && !hasTempThreshold1(curr))
        addEvent(app::core::utf8::u8s(u8"Темп. порог 1 снят"), 0, TrendEventCategory::TemperatureThreshold);

    if (curr.TempThreshold1 && !hasTempThreshold1(prev))
        addEvent(app::core::utf8::u8s(u8"Темп. порог 1"), 0, TrendEventCategory::TemperatureThreshold);
    else if (curr.TempThreshold2 && !hasTempThreshold2(prev))
        addEvent(app::core::utf8::u8s(u8"Темп. порог 2"), 0, TrendEventCategory::TemperatureThreshold);

    if (prev.ValveOpen != curr.ValveOpen)
        addEvent(curr.ValveOpen
                     ? app::core::utf8::u8s(u8"Клапан открыт")
                     : app::core::utf8::u8s(u8"Открытие клапана снято"),
                 0,
                 TrendEventCategory::ValveState);
    if (prev.ValveClosed != curr.ValveClosed)
        addEvent(curr.ValveClosed
                     ? app::core::utf8::u8s(u8"Клапан закрыт")
                     : app::core::utf8::u8s(u8"Закрытие клапана снято"),
                 0,
                 TrendEventCategory::ValveState);
    if (!prev.ValveBroken && curr.ValveBroken)
        addEvent(app::core::utf8::u8s(u8"Неисправность клапана"), 0, TrendEventCategory::ValveState);
    if (!prev.SensorBroken && curr.SensorBroken)
        addEvent(app::core::utf8::u8s(u8"Обрыв датчика"), 0, TrendEventCategory::Sensor);
    if (!prev.EndOfLife && curr.EndOfLife)
        addEvent(app::core::utf8::u8s(u8"Конец срока службы"), 0, TrendEventCategory::Sensor);

    previousFlags_ = currentFlags;
    return events;
}
} // namespace app::ui::trend
