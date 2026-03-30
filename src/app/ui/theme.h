#ifndef UI_THEME_H
#define UI_THEME_H

#include <QColor>
#include <Qt>

namespace ui::theme
{
inline const QColor kError(217, 102, 89);
inline const QColor kNormal(Qt::white);
inline const QColor kRequest(204, 255, 204);
inline const QColor kWarning(241, 196, 15);
inline const QColor kDisabled(115, 115, 115);
inline const QColor kSuccess(26, 127, 55);
inline const QColor kNoReply(180, 35, 24);
inline const QColor kMuted(102, 112, 133);
inline const QColor kLegacyMark(250, 214, 165);
inline const QColor kStaleDataMark(232, 236, 241);
inline const QColor kSignalDegradedYellowMark(252, 246, 214);
inline const QColor kSignalDegradedOrangeMark(252, 238, 222);
inline const QColor kSignalDegradedRedMark(250, 228, 225);
inline const QColor kTempCompInvalidMark(255, 216, 216);

inline const QColor kSysGroupCalibration(245, 248, 252);
inline const QColor kSysGroupCounters(251, 252, 245);
inline const QColor kSysGroupFlagsTemp(245, 251, 247);
inline const QColor kSysGroupTempComp(252, 247, 245);

inline const QColor kTempCompC1(22, 160, 133);
inline const QColor kTempCompC2(243, 156, 18);
inline const QColor kTempCompC3(214, 48, 49);
inline const QColor kTempCompC4(41, 128, 185);
inline const QColor kSensorTypeCO(205, 236, 255);
inline const QColor kSensorTypeCH4(255, 247, 176);

inline constexpr int kDefaultLife = 43800;
}

#endif // UI_THEME_H
