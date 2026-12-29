#include "audio/AudioCapture.h"
#include "ui/MainWindow.h"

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

}

QTEST_MAIN(wavelab::MainWindowTest)
#include "MainWindowTest.moc"
