#include "ui/ThemePalette.h"

namespace wavelab {

    QColor toQColor(const Color &color)
    {
        return QColor(color.red(), color.green(), color.blue());
    }

    Color fromQColor(const QColor &color)
    {
        return Color(static_cast<std::uint8_t>(color.red()), static_cast<std::uint8_t>(color.green()),
                     static_cast<std::uint8_t>(color.blue()));
    }

    bool isDark(const Color &color)
    {
        // Het oog is het gevoeligst voor groen en het minst voor blauw
        return 0.299 * color.red() + 0.587 * color.green() + 0.114 * color.blue() < 140.0;
    }

    QPalette makePalette(const Theme &theme)
    {
        const auto textOn = [](const Color &color) {
            return isDark(color) ? Color(0xF2F2F2) : Color(0x1A1A1A);
        };
        const Color text = textOn(theme.background);
        const auto shade = [&](float amount) { return toQColor(mix(theme.background, text, amount)); };

        QPalette palette(shade(0.2f), shade(0.0f));  // knop en venster; Qt leidt de randen daarvan af
        palette.setColor(QPalette::WindowText, toQColor(text));
        palette.setColor(QPalette::Text, toQColor(text));
        palette.setColor(QPalette::ButtonText, toQColor(text));
        palette.setColor(QPalette::Base, shade(0.17f));
        palette.setColor(QPalette::AlternateBase, shade(0.21f));
        palette.setColor(QPalette::ToolTipBase, shade(0.14f));
        palette.setColor(QPalette::ToolTipText, toQColor(text));
        palette.setColor(QPalette::PlaceholderText, shade(0.5f));
        palette.setColor(QPalette::Highlight, toQColor(theme.low));
        palette.setColor(QPalette::HighlightedText, toQColor(textOn(theme.low)));
        palette.setColor(QPalette::Accent, toQColor(theme.low));
        palette.setColor(QPalette::Link, toQColor(theme.low));
        for (QPalette::ColorRole role : {QPalette::WindowText, QPalette::Text, QPalette::ButtonText})
            palette.setColor(QPalette::Disabled, role, shade(0.4f));
        return palette;
    }

}
