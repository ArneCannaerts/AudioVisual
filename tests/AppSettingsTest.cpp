#include "settings/AppSettings.h"

#include <QTemporaryDir>
#include <QtTest>
#include <filesystem>
#include <fstream>
#include <stdexcept>
#include <string>

namespace wavelab {

    // Controleert dat instellingen correct bewaard worden en dat een beschadigd bestand
    // geen crash, onzinnige waarden of verlies van de andere instellingen geeft.
    class AppSettingsTest : public QObject
    {
        Q_OBJECT
    private slots:
        void missingFileGivesDefaults();
        void saveThenLoadRestoresValues();
        void badLineIsSkipped_data();
        void badLineIsSkipped();
        void windowSizeIsLimited();
        void unreadableFileThrows();
        void unknownKeysAreIgnored();
        void saveToInvalidLocationThrows();
        void saveLeavesNoTemporaryFile();
        void failedSaveKeepsOldFile();

    private:
        std::filesystem::path path(const char *name) const;
        static void write(const std::filesystem::path &file, const std::string &content);

        QTemporaryDir m_dir;
    };

    std::filesystem::path AppSettingsTest::path(const char *name) const
    {
        return std::filesystem::path(m_dir.path().toStdWString()) / name;
    }

    void AppSettingsTest::write(const std::filesystem::path &file, const std::string &content)
    {
        std::ofstream(file) << content;
    }

    void AppSettingsTest::missingFileGivesDefaults()
    {
        const AppSettings settings = AppSettings::load(path("bestaat-niet.ini"));
        QCOMPARE(settings.effectName(), std::string("Bars"));
        QCOMPARE(settings.windowWidth(), 1000);
        QCOMPARE(settings.windowHeight(), 600);
    }

    void AppSettingsTest::saveThenLoadRestoresValues()
    {
        AppSettings settings;
        settings.setEffectName("Radial");
        settings.setWindowSize(1280, 720);
        settings.setSpotifyClientId("0123456789abcdef");
        const std::vector<Theme> themes{{"Mijn, thema = \u00e9\u00e9n", Color(1, 2, 3), Color(0xFFFFFF),
                                         Color(0x00FF7F), Color(0)}};
        settings.setCustomThemes(themes);
        settings.setThemeName(themes.front().name);
        settings.setFollowCover(true);
        const std::filesystem::path file = path("submap") / "settings.ini";  // map bestaat nog niet
        settings.save(file);

        const AppSettings loaded = AppSettings::load(file);
        QCOMPARE(loaded.effectName(), std::string("Radial"));
        QCOMPARE(loaded.windowWidth(), 1280);
        QCOMPARE(loaded.windowHeight(), 720);
        QCOMPARE(loaded.spotifyClientId(), std::string("0123456789abcdef"));
        QVERIFY(loaded.customThemes() == themes);
        QCOMPARE(loaded.themeName(), themes.front().name);
        QVERIFY(loaded.followCover());
    }

    void AppSettingsTest::badLineIsSkipped_data()
    {
        QTest::addColumn<QString>("content");
        QTest::newRow("geen =") << "effect Bars";
        QTest::newRow("geen getal") << "width=breed";
        QTest::newRow("tekst na getal") << "width=600abc";
        QTest::newRow("getal te groot voor int") << "width=99999999999999";
        QTest::newRow("thema zonder naam") << "customTheme=#000000,#000000,#000000,#000000,";
        QTest::newRow("thema met foute kleur") << "customTheme=#00000g,#000000,#000000,#000000,X";
    }

    // Ticket #6: de regels voor en na de foute regel moeten bewaard blijven
    void AppSettingsTest::badLineIsSkipped()
    {
        QFETCH(QString, content);
        const std::filesystem::path file = path("corrupt.ini");
        write(file, "effect=Radial\n" + content.toStdString()
                        + "\nheight=700\nspotifyClientId=mijn-id\n"
                          "customTheme=#101010,#202020,#303030,#404040,Eigen\n");
        std::vector<std::string> problems;
        const AppSettings settings = AppSettings::load(file, &problems);
        QCOMPARE(problems.size(), std::size_t(1));
        QCOMPARE(settings.effectName(), std::string("Radial"));
        QCOMPARE(settings.windowWidth(), 1000);  // de standaardwaarde
        QCOMPARE(settings.windowHeight(), 700);
        QCOMPARE(settings.spotifyClientId(), std::string("mijn-id"));
        QCOMPARE(settings.customThemes().size(), std::size_t(1));
    }

    void AppSettingsTest::windowSizeIsLimited()
    {
        AppSettings settings;
        settings.setWindowSize(5, 20000);
        QCOMPARE(settings.windowWidth(), 200);
        QCOMPARE(settings.windowHeight(), 10000);
    }

    void AppSettingsTest::unreadableFileThrows()
    {
        const std::filesystem::path folder = path("map.ini");  // een map kan je niet als bestand lezen
        std::filesystem::create_directory(folder);
        QVERIFY_THROWS_EXCEPTION(std::runtime_error, AppSettings::load(folder));
    }

    void AppSettingsTest::unknownKeysAreIgnored()
    {
        const std::filesystem::path file = path("nieuwer.ini");
        write(file, "kleur=rood\neffect=Radial\n");
        QCOMPARE(AppSettings::load(file).effectName(), std::string("Radial"));
    }

    void AppSettingsTest::saveToInvalidLocationThrows()
    {
        const std::filesystem::path blocker = path("bestand");
        write(blocker, "x");  // een bestand kan geen map zijn
        QVERIFY_THROWS_EXCEPTION(std::runtime_error, AppSettings().save(blocker / "settings.ini"));
    }

    void AppSettingsTest::saveLeavesNoTemporaryFile()
    {
        const std::filesystem::path file = path("netjes.ini");
        AppSettings settings;
        settings.save(file);
        settings.setEffectName("Radial");
        settings.save(file);  // vervangt het bestaande bestand
        QCOMPARE(AppSettings::load(file).effectName(), std::string("Radial"));
        QVERIFY(!std::filesystem::exists(path("netjes.ini.tmp")));
    }

    void AppSettingsTest::failedSaveKeepsOldFile()
    {
        const std::filesystem::path file = path("veilig.ini");
        AppSettings settings;
        settings.setSpotifyClientId("mijn-id");
        settings.save(file);

        std::filesystem::create_directory(path("veilig.ini.tmp"));  // nu mislukt het schrijven
        settings.setSpotifyClientId("nieuw");
        QVERIFY_THROWS_EXCEPTION(std::runtime_error, settings.save(file));
        QCOMPARE(AppSettings::load(file).spotifyClientId(), std::string("mijn-id"));
    }

}

QTEST_GUILESS_MAIN(wavelab::AppSettingsTest)
#include "AppSettingsTest.moc"
