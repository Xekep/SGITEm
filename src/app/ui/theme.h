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

inline const QColor kTempCompC1(22, 160, 133);
inline const QColor kTempCompC2(243, 156, 18);
inline const QColor kTempCompC3(214, 48, 49);
inline const QColor kTempCompC4(41, 128, 185);

inline constexpr int kDefaultLife = 43800;
}

#endif // UI_THEME_H
