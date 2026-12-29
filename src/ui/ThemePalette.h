#pragma once
#include <QColor>
#include <QPalette>
#include "theme/Theme.h"

namespace wavelab {

    // Vertaalt een thema naar de kleuren van Qt
    QColor toQColor(const Color &color);
    Color fromQColor(const QColor &color);
    bool isDark(const Color &color);
    QPalette makePalette(const Theme &theme);

}
