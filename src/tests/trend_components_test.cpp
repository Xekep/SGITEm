#include <QtTest>

#include <QBuffer>
#include <QGuiApplication>
#include <QImage>
#include <QPainter>

#include "app/core/utf8text.h"
#include "app/ui/trend/trendinfoformatter.h"
#include "app/ui/trend/trendplotrenderer.h"
#include "app/ui/trend/trendruler.h"
#include "app/ui/trend/trendstatistics.h"
#include "app/ui/trend/trendviewport.h"

namespace
{
using namespace app::ui::trend;

TrendSample Sample(qint64 time, double concentration = 0.0, double voltage = 0.0)
{
    return {QDateTime::fromMSecsSinceEpoch(time, QTimeZone::UTC), concentration, voltage};
}

const TrendDisplaySpec kDisplay{
    {QStringLiteral("C"), QStringLiteral("ppm"), {}},
    {QStringLiteral("U"), QStringLiteral("V"), {}}
};

class TrendComponentsTest : public QObject
{
    Q_OBJECT

private slots:
    void retainsHistoryWhileDataArrives();
    void clampsPanAndZoomToSupportedViewport();
    void measuresRenderedValuesAndHidesSecondaryDelta();
    void calculatesStatisticsForVisibleSamples();
    void rendersPlotAndReturnsHitTargets();
    void rendersSmoothedSeriesAndEventMarkers();
};

void TrendComponentsTest::retainsHistoryWhileDataArrives()
{
    TrendViewport viewport;
    viewport.UpdateDataBounds({Sample(1000), Sample(100000)});
    QVERIFY(viewport.IsInitialized());
    QVERIFY(viewport.IsFollowingLatest());
    QCOMPARE(viewport.VisibleRange().startMs, 70000);
    QCOMPARE(viewport.VisibleRange().endMs, 100000);

    viewport.Zoom(-10000, 1.0);
    QCOMPARE(viewport.VisibleRange().Span(), 40000);
    viewport.BeginPan();
    viewport.Pan(100.0, 400.0);
    QVERIFY(!viewport.IsFollowingLatest());
    QCOMPARE(viewport.VisibleRange().startMs, 50000);
    QCOMPARE(viewport.VisibleRange().endMs, 90000);

    viewport.UpdateDataBounds({Sample(1000), Sample(100000), Sample(130000)});
    QCOMPARE(viewport.VisibleRange().endMs, 90000);
    viewport.Zoom(10000, 0.5);
    QCOMPARE(viewport.VisibleRange().startMs, 55000);
    QCOMPARE(viewport.VisibleRange().endMs, 85000);
    QVERIFY(!viewport.IsFollowingLatest());

    viewport.FollowLatest();
    viewport.UpdateDataBounds({Sample(1000), Sample(130000)});
    QCOMPARE(viewport.VisibleRange().startMs, 100000);
    QCOMPARE(viewport.VisibleRange().endMs, 130000);
}

void TrendComponentsTest::clampsPanAndZoomToSupportedViewport()
{
    TrendViewport viewport;
    viewport.UpdateDataBounds({Sample(1000), Sample(100000)});
    viewport.BeginPan();
    viewport.Pan(10000.0, 100.0);
    QCOMPARE(viewport.VisibleRange().startMs, 1000);
    QCOMPARE(viewport.VisibleRange().endMs, 31000);
    viewport.Pan(-10000.0, 100.0);
    QCOMPARE(viewport.VisibleRange().endMs, 100000);
    QVERIFY(!viewport.IsFollowingLatest());

    viewport.Zoom(60000, 1.0);
    QCOMPARE(viewport.VisibleRange().Span(), 30000);
    viewport.Zoom(-10000000, 1.0);
    QCOMPARE(viewport.VisibleRange().Span(), 3600000);
    viewport.RestoreLatestWindow();
    QVERIFY(viewport.IsFollowingLatest());
    QCOMPARE(viewport.VisibleRange().endMs, 100000);
}

void TrendComponentsTest::measuresRenderedValuesAndHidesSecondaryDelta()
{
    const QVector<TrendSample> samples{Sample(1000, 1.0, 1.5), Sample(3000, 2.0, 2.5), Sample(5000, 3.0, 4.0)};
    const QVector<QPair<qint64, double>> primarySeries{{1000, 10.0}, {5000, 50.0}};
    const TrendPlotCoordinates plot{QRectF(10.0, 10.0, 120.0, 100.0), {1000, 5000}, 0.0, 60.0};
    const auto pick = [&](qreal x) { return TrendRuler::PickPoint(samples, primarySeries, {}, plot.area, plot.time, {x, 75.0}); };

    const auto left = pick(40.0);
    const auto middle = pick(70.0);
    const auto right = pick(160.0);
    QVERIFY(left && middle && right);
    QCOMPARE(left->TimeMs(), 1000);
    QCOMPARE(middle->TimeMs(), 3000);
    QCOMPARE(middle->primaryValue, 30.0);
    QCOMPARE(middle->secondaryValue, 2.5);
    QCOMPARE(right->TimeMs(), 5000);

    TrendRuler ruler;
    ruler.PlaceNearest(*left);
    QVERIFY(ruler.HitTest({16.0, 75.0}, plot) == TrendRuler::Handle::A);
    ruler.PlaceNearest(*right);
    QVERIFY(ruler.HitTest({124.0, 75.0}, plot) == TrendRuler::Handle::B);
    ruler.PlaceNearest(*middle);
    QVERIFY(ruler.HitTest({70.0, 75.0}, plot) == TrendRuler::Handle::A);
    QVERIFY(!ruler.HitTest({16.0, 75.0}, plot));
    const QString withVoltage = ruler.Readout(kDisplay, true);
    QVERIFY(withVoltage.contains(QStringLiteral("&Delta;U =")));
    QVERIFY(ruler.Readout(kDisplay, false).contains(QStringLiteral("&Delta;C =")));
    QVERIFY(!ruler.Readout(kDisplay, false).contains(QStringLiteral("&Delta;U =")));
    ruler.Clear();
    QVERIFY(!ruler.HasPoints());
    QCOMPARE(ruler.Readout(kDisplay, true), TrendInfoFormatter::BuildRulerHintHtml());
}

void TrendComponentsTest::calculatesStatisticsForVisibleSamples()
{
    QVector<TrendSample> samples{Sample(1000, 100.0, 0.5), Sample(60000, 1.0, 2.0), Sample(120000, 7.0, 4.0)};
    TrendStatistics statistics;
    const QString visible = statistics.BuildHtml(samples, {60000, 120000}, kDisplay, true, 5000);
    QVERIFY(visible.contains(TrendInfoFormatter::BuildMetricBadgeHtml(QStringLiteral("4.000 ppm"), false)));
    QVERIFY(visible.contains(TrendInfoFormatter::BuildMetricBadgeHtml(QStringLiteral("6.000 ppm/min"), false)));
    QVERIFY(visible.contains(TrendInfoFormatter::BuildMetricBadgeHtml(QStringLiteral("3.000 V"), false)));
    QVERIFY(!visible.contains(QStringLiteral("100.000 ppm")));

    samples.back().concentration = 9.0;
    const QString changed = statistics.BuildHtml(samples, {60000, 120000}, kDisplay, false, 5200);
    QVERIFY(changed.contains(TrendInfoFormatter::BuildMetricBadgeHtml(QStringLiteral("5.000 ppm"), true)));
    QVERIFY(!changed.contains(QStringLiteral("3.000 V")));
    const QString stable = statistics.BuildHtml(samples, {60000, 120000}, kDisplay, false, 6400);
    QVERIFY(stable.contains(TrendInfoFormatter::BuildMetricBadgeHtml(QStringLiteral("5.000 ppm"), false)));
    QCOMPARE(statistics.BuildHtml(samples, {200000, 210000}, kDisplay, false, 6600),
             TrendInfoFormatter::BuildEmptyStatsHtml(kDisplay, false));
}

void TrendComponentsTest::rendersPlotAndReturnsHitTargets()
{
    const QVector<TrendSample> samples{
        Sample(5000, 2.0, 1.0), Sample(12000, 3.0, 1.5), Sample(20000, 5.0, 2.0), Sample(27000, 4.0, 1.75)
    };
    const QVector<TrendEventPoint> events{
        {Sample(15000).time, 8.0, QStringLiteral("threshold"), 1, TrendEventCategory::GasThreshold},
        {Sample(32000).time, 1.0, QStringLiteral("outside"), 0, TrendEventCategory::Sensor}
    };
    QImage image(700, 340, QImage::Format_ARGB32_Premultiplied);
    image.fill(Qt::magenta);
    const auto plot = TrendPlotArea(image.rect(), true);
    const TrendPlotView view{image.rect(), {plot, {1000, 31000}, 0.0, 12.0}, 5000, true, true};
    TrendRuler ruler;
    ruler.PlaceNearest({samples.first().time, samples.first().concentration, samples.first().voltage});
    ruler.PlaceNearest({samples.last().time, samples.last().concentration, samples.last().voltage});
    const auto cursor = view.coordinates.Project(20000, 5.0);
    TrendPlotHitTargets targets;
    {
        QPainter painter(&image);
        targets = DrawTrendPlot(painter, view, samples, events, kDisplay, ruler, {cursor, std::nullopt});
    }

    QCOMPARE(targets.primarySeries.size(), samples.size());
    QCOMPARE(targets.secondarySeries.size(), samples.size());
    QCOMPARE(targets.primaryMarkers.size(), samples.size());
    QCOMPARE(targets.secondaryMarkers.size(), samples.size());
    QCOMPARE(targets.eventMarkers.size(), 1);
    QCOMPARE(targets.eventMarkers.front().first, view.coordinates.Project(15000, 8.0));
    QVERIFY(targets.eventMarkers.front().second.contains(QStringLiteral("threshold")));
    QVERIFY(targets.eventMarkers.front().second.contains(app::core::utf8::u8s(u8"Время:")));
    const auto thresholdPixel = image.pixelColor(targets.eventMarkers.front().first.toPoint());
    QVERIFY(thresholdPixel.red() > thresholdPixel.blue());
    QCOMPARE(image.pixelColor(0, 0), QColor(Qt::white));

    QByteArray png;
    QBuffer output(&png);
    QVERIFY(output.open(QIODevice::WriteOnly));
    QVERIFY(image.save(&output, "PNG"));
    QCOMPARE(QImage::fromData(png, "PNG").size(), image.size());

    const auto widePlot = TrendPlotArea(image.rect(), false);
    QVERIFY(widePlot.width() > plot.width());
    const TrendPlotView hidden{image.rect(), {widePlot, view.coordinates.time, 0.0, 12.0}, 5000, true, false};
    QPainter painter(&image);
    targets = DrawTrendPlot(painter, hidden, samples, events, kDisplay, ruler, {});
    QVERIFY(targets.secondarySeries.isEmpty());
    QVERIFY(targets.secondaryMarkers.isEmpty());
}

void TrendComponentsTest::rendersSmoothedSeriesAndEventMarkers()
{
    QVector<TrendSample> samples;
    for (int i = 0; i <= 12; ++i)
        samples.append(Sample(1000 + i * 5000, i, i * 0.1));

    const QVector<TrendEventPoint> events{
        {samples.at(5).time, 5.0, QStringLiteral("event"), 0, TrendEventCategory::Sensor}
    };
    QImage image(700, 340, QImage::Format_ARGB32_Premultiplied);
    const auto plot = TrendPlotArea(image.rect(), true);
    const TrendPlotView view{image.rect(), {plot, {1000, 61000}, 0.0, 12.0}, 1000, false, true};
    QPainter painter(&image);
    const auto targets = DrawTrendPlot(painter, view, samples, events, kDisplay, {}, {});

    QCOMPARE(targets.primarySeries.size(), samples.size());
    QCOMPARE(targets.primarySeries.at(3).second, 1.5);
    QVERIFY(targets.primaryMarkers.isEmpty());
    QCOMPARE(targets.eventMarkers.size(), 1);
    QCOMPARE(targets.eventMarkers.front().first.y(), plot.top() + 8.0);
}
} // namespace

int main(int argc, char** argv)
{
    if (qEnvironmentVariableIsEmpty("QT_QPA_PLATFORM"))
        qputenv("QT_QPA_PLATFORM", "offscreen");
    QGuiApplication application(argc, argv);
    TrendComponentsTest test;
    return QTest::qExec(&test, argc, argv);
}

#include "trend_components_test.moc"
