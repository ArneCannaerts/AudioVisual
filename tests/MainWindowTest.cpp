#include "audio/AudioCapture.h"
#include "settings/AppSettings.h"
#include "ui/MainWindow.h"

#include <QDir>
#include <QFile>
#include <QProgressBar>
#include <QStandardPaths>
#include <QtTest>
#include <thread>

namespace wavelab {

    class MainWindowTest : public QObject
    {
        Q_OBJECT
    private slots:
        void initTestCase();
        void lateSamplesDoNotMoveLevelBar();
        void badSettingsLineKeepsOtherSettings();
        void unreadableSettingsAreNotOverwritten();
    };

    void MainWindowTest::initTestCase()
    {
        QStandardPaths::setTestModeEnabled(true);  // niet de echte instellingen van de gebruiker lezen
    }

    // Ticket #4: samples die bij "Stop capture" nog in de wachtrij zaten, zetten de volumemeter weer
    // omhoog. Hier komen ze net als in het echt van een andere thread terwijl de capture niet loopt.
    void MainWindowTest::lateSamplesDoNotMoveLevelBar()
    {
        MainWindow window;
        auto *capture = window.findChild<AudioCapture *>();
        auto *levelBar = window.findChild<QProgressBar *>("levelBar");
        QVERIFY(capture && levelBar);
        QVERIFY(!capture->isRunning());
        QVERIFY(levelBar->value() <= 0);  // -1 zolang er nog geen waarde ingesteld is

        std::thread audioThread([capture] { emit capture->samplesReady(QList<float>(480, 0.5f)); });
        audioThread.join();
        QCoreApplication::processEvents();

        QVERIFY2(levelBar->value() <= 0, qPrintable(QString::number(levelBar->value())));
    }

    // Ticket #6: één foute regel in settings.ini wiste bij het afsluiten ook alle andere instellingen
    void MainWindowTest::badSettingsLineKeepsOtherSettings()
    {
        const QDir folder(QStandardPaths::writableLocation(QStandardPaths::AppConfigLocation));
        QVERIFY(folder.mkpath("."));
        const QString path = folder.filePath("settings.ini");
        QFile file(path);
        QVERIFY(file.open(QIODevice::WriteOnly | QIODevice::Truncate));
        file.write("effect=Radial\nwidth=breed\nspotifyClientId=mijn-id\ntheme=Eigen\n"
                   "customTheme=#101010,#202020,#303030,#404040,Eigen\n");
        file.close();

        {
            MainWindow window;
            window.close();  // bewaart de instellingen
        }

        const AppSettings saved = AppSettings::load(path.toStdWString());
        QFile::remove(path);
        QCOMPARE(saved.effectName(), std::string("Radial"));
        QCOMPARE(saved.spotifyClientId(), std::string("mijn-id"));
        QCOMPARE(saved.themeName(), std::string("Eigen"));
        QCOMPARE(saved.customThemes().size(), std::size_t(1));
    }

    void MainWindowTest::unreadableSettingsAreNotOverwritten()
    {
        const QDir folder(QStandardPaths::writableLocation(QStandardPaths::AppConfigLocation));
        QVERIFY(folder.mkpath("settings.ini"));  // een map: bestaat wel, maar is niet te lezen
        {
            MainWindow window;
            window.close();
        }
        QVERIFY(!folder.exists("settings.ini.tmp"));  // er is niet geprobeerd om te bewaren
        QVERIFY(folder.rmdir("settings.ini"));
    }

}

QTEST_MAIN(wavelab::MainWindowTest)
#include "MainWindowTest.moc"
