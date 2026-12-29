#include "theme/CoverTheme.h"
#include "theme/Theme.h"
#include "ui/ThemePalette.h"

#include <QImage>
#include <QPainter>
#include <QtTest>
#include <algorithm>
#include <cmath>
#include <set>

namespace wavelab {

    class ThemeTest : public QObject
    {
        Q_OBJECT
    private slots:
        void presetNamesAreUnique();
        void presetsSurviveSaving();
        void textIsReadable();
        void coverHueIsUsed_data();
        void coverHueIsUsed();
        void secondCoverColorBecomesHigh();
        void smallBrightAreaBeatsBlack();
        void grayCoverGivesGrayTheme();
        void missingCoverGivesGrayTheme();

    private:
        static QImage cover(const QColor &color);
        static int hueDifference(const Color &color, int hue);
        static double contrast(const QColor &a, const QColor &b);
    };

    QImage ThemeTest::cover(const QColor &color)
    {
        QImage image(300, 300, QImage::Format_RGB32);
        image.fill(color);
        return image;
    }

    int ThemeTest::hueDifference(const Color &color, int hue)
    {
        const int difference = std::abs(toQColor(color).hsvHue() - hue);
        return std::min(difference, 360 - difference);
    }

    // Contrastverhouding volgens de WCAG-richtlijn (1 = onleesbaar, 21 = zwart op wit)
    double ThemeTest::contrast(const QColor &a, const QColor &b)
    {
        const auto luminance = [](const QColor &c) {
            const auto linear = [](double v) {
                return v <= 0.03928 ? v / 12.92 : std::pow((v + 0.055) / 1.055, 2.4);
            };
            return 0.2126 * linear(c.redF()) + 0.7152 * linear(c.greenF()) + 0.0722 * linear(c.blueF());
        };
        const double x = luminance(a) + 0.05;
        const double y = luminance(b) + 0.05;
        return std::max(x, y) / std::min(x, y);
    }

    void ThemeTest::presetNamesAreUnique()
    {
        std::set<std::string> names;
        for (const Theme &theme : Theme::presets())
            QVERIFY(names.insert(theme.name).second);
    }

    void ThemeTest::presetsSurviveSaving()
    {
        for (const Theme &theme : Theme::presets())
            QVERIFY(Theme::fromString(theme.toString()) == theme);
    }

    void ThemeTest::textIsReadable()
    {
        std::vector<Theme> themes = Theme::presets();
        for (int hue = 0; hue < 360; hue += 30)
            themes.push_back(themeFromCover(cover(QColor::fromHsv(hue, 220, 230))));
        for (const Theme &theme : themes) {
            const QPalette palette = makePalette(theme);
            const double window = contrast(palette.color(QPalette::WindowText), palette.color(QPalette::Window));
            const double button = contrast(palette.color(QPalette::ButtonText), palette.color(QPalette::Button));
            QVERIFY2(window >= 4.5 && button >= 4.5, theme.toString().c_str());
        }
    }

    void ThemeTest::coverHueIsUsed_data()
    {
        QTest::addColumn<int>("hue");
        for (int hue = 0; hue < 360; hue += 45)
            QTest::newRow(qPrintable(QString::number(hue))) << hue;
    }

    void ThemeTest::coverHueIsUsed()
    {
        QFETCH(int, hue);
        const Theme theme = themeFromCover(cover(QColor::fromHsv(hue, 200, 200)));
        QVERIFY(hueDifference(theme.low, hue) <= 10);
        QVERIFY(hueDifference(theme.base, hue) <= 10);
        QVERIFY(isDark(theme.background));
    }

    void ThemeTest::secondCoverColorBecomesHigh()
    {
        QImage image = cover(QColor::fromHsv(220, 255, 255));
        QPainter(&image).fillRect(0, 0, 300, 90, QColor::fromHsv(30, 255, 255));
        const Theme theme = themeFromCover(image);
        QVERIFY(hueDifference(theme.low, 220) <= 10);
        QVERIFY(hueDifference(theme.high, 30) <= 10);
    }

    void ThemeTest::smallBrightAreaBeatsBlack()
    {
        QImage image = cover(Qt::black);
        QPainter(&image).fillRect(100, 100, 100, 100, QColor::fromHsv(120, 255, 255));
        QVERIFY(hueDifference(themeFromCover(image).low, 120) <= 10);
    }

    void ThemeTest::grayCoverGivesGrayTheme()
    {
        for (const QColor &color : {QColor(Qt::black), QColor(Qt::white), QColor(130, 128, 129)})
            QCOMPARE(toQColor(themeFromCover(cover(color)).low).hsvSaturation(), 0);
    }

    void ThemeTest::missingCoverGivesGrayTheme()
    {
        QCOMPARE(toQColor(themeFromCover(QImage()).low).hsvSaturation(), 0);
    }

}

QTEST_GUILESS_MAIN(wavelab::ThemeTest)
#include "ThemeTest.moc"
