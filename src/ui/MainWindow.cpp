#include "ui/MainWindow.h"
#include "ui/NowPlayingWidget.h"
#include "ui/ThemeControls.h"
#include "ui/ThemePalette.h"
#include "ui/VisualizerWidget.h"
#include "audio/LoopbackCapture.h"
#include "dsp/SpectrumAnalyzer.h"
#include "spotify/SpotifyClient.h"

#include <QApplication>
#include <QCloseEvent>
#include <QComboBox>
#include <QDebug>
#include <QDesktopServices>
#include <QHBoxLayout>
#include <QIcon>
#include <QInputDialog>
#include <QLabel>
#include <QMessageBox>
#include <QProgressBar>
#include <QPushButton>
#include <QStandardPaths>
#include <QStatusBar>
#include <QStyleHints>
#include <QVBoxLayout>
#include <algorithm>
#include <cmath>
#include <exception>
#include <filesystem>
#include <memory>
#include <string>
#include <vector>

namespace wavelab {

    namespace {
        // Per gebruiker, bv. C:/Users/<naam>/AppData/Local/AudioVisual/settings.ini
        std::filesystem::path settingsFile()
        {
            const QString folder = QStandardPaths::writableLocation(QStandardPaths::AppConfigLocation);
            return std::filesystem::path(folder.toStdWString()) / "settings.ini";
        }
    }

    // Vereiste 41: 41.dynamic memory allocation (new)
    // De widgets en m_capture worden met new op de heap gemaakt, want ze moeten blijven bestaan nadat
    // deze constructor klaar is. Ze krijgen 'this' als parent, zodat Qt ze samen met het venster
    // verwijdert. m_analyzer heeft geen parent en wordt zelf verwijderd (zie vereiste 42).
    MainWindow::MainWindow(QWidget *parent)
        : QMainWindow(parent), m_visualizer(new VisualizerWidget(this)),
          m_capture(new LoopbackCapture(this)), m_analyzer(new SpectrumAnalyzer(2048, 32)),
          m_spotify(new SpotifyClient(this)), m_nowPlaying(new NowPlayingWidget(this)),
          m_themeControls(new ThemeControls(this)),
          m_levelBar(new QProgressBar(this)),
          m_toggleButton(new QPushButton("Start capture", this)),
          m_effectBox(new QComboBox(this))
    {
        setWindowTitle("WaveLab");
        setWindowIcon(QIcon(":/wavelab.ico"));
        setMinimumSize(480, 360);
        QApplication::setStyle("Fusion");  // de Windows-stijl negeert een deel van de themakleuren

        m_effectBox->addItems(m_effects.names());
        loadSettings();
        onEffectChanged(m_effectBox->currentText());
        applyTheme(m_themeControls->activeTheme());

        m_levelBar->setObjectName("levelBar");
        m_levelBar->setRange(0,100);
        m_levelBar->setTextVisible(false);

        // Vereiste 56: 56.meaningful usage of a GUI (not just a screen that shows some text and a textfield)
        // Met de GUI bedien je het hele programma: capture starten, live van effect wisselen, een
        // thema kiezen of maken, en Spotify volgen en bedienen. Het venster toont een OpenGL-animatie
        // op de muziek, een volumemeter en het huidige nummer met cover. De layouts passen alles aan
        // de venstergrootte aan.
        auto *central = new QWidget(this);
        auto *layout = new QVBoxLayout(central);
        layout->addWidget(m_visualizer, 1);
        layout->addWidget(m_levelBar);
        layout->addWidget(m_nowPlaying);
        auto *controls = new QHBoxLayout;
        controls->addWidget(new QLabel("Effect:", this));
        controls->addWidget(m_effectBox);
        controls->addStretch(1);
        controls->addWidget(m_toggleButton);
        layout->addLayout(controls);
        layout->addWidget(m_themeControls);
        setCentralWidget(central);

        // Vereiste 52: 52.useful usage of signals/slots
        // De onderdelen kennen elkaar niet, enkel MainWindow verbindt ze. samplesReady() gaat bv.
        // naar de volumemeter en naar de FFT, zonder dat LoopbackCapture weet wie er luistert. De
        // signals werken ook veilig tussen threads (zie vereiste 50).
        connect(m_toggleButton, &QPushButton::clicked, this, &MainWindow::toggleCapture);
        connect(m_effectBox, &QComboBox::currentTextChanged, this, &MainWindow::onEffectChanged);
        connect(m_capture, &AudioCapture::samplesReady, this, &MainWindow::onSamples);
        connect(m_capture, &AudioCapture::errorOccurred, this, &MainWindow::onCaptureError);
        connect(m_capture, &AudioCapture::samplesReady, m_analyzer, &SpectrumAnalyzer::addSamples);
        connect(m_analyzer, &SpectrumAnalyzer::bandsReady, m_visualizer, &VisualizerWidget::setBands);

        connect(m_nowPlaying, &NowPlayingWidget::connectClicked, this, &MainWindow::connectSpotify);
        connect(m_nowPlaying, &NowPlayingWidget::disconnectClicked, m_spotify, &SpotifyClient::logout);
        connect(m_nowPlaying, &NowPlayingWidget::playClicked, m_spotify, &SpotifyClient::play);
        connect(m_nowPlaying, &NowPlayingWidget::pauseClicked, m_spotify, &SpotifyClient::pause);
        connect(m_nowPlaying, &NowPlayingWidget::nextClicked, m_spotify, &SpotifyClient::next);
        connect(m_nowPlaying, &NowPlayingWidget::previousClicked, m_spotify, &SpotifyClient::previous);
        connect(m_spotify, &SpotifyClient::browserRequested, this,
                [](const QUrl &url) { QDesktopServices::openUrl(url); });
        connect(m_spotify, &SpotifyClient::loggedOut, m_nowPlaying, &NowPlayingWidget::showDisconnected);
        connect(m_spotify, &SpotifyClient::playbackChanged, m_nowPlaying, &NowPlayingWidget::showPlayback);
        connect(m_spotify, &SpotifyClient::coverChanged, m_nowPlaying, &NowPlayingWidget::setCover);
        connect(m_spotify, &SpotifyClient::errorOccurred, this,
                [this](const QString &message) { statusBar()->showMessage(message, 15000); });

        connect(m_themeControls, &ThemeControls::themeChanged, this, &MainWindow::applyTheme);
        connect(m_themeControls, &ThemeControls::customThemesChanged, this, &MainWindow::saveSettings);
        connect(m_spotify, &SpotifyClient::playbackChanged, this, &MainWindow::onPlaybackChanged);
        connect(m_spotify, &SpotifyClient::coverChanged, m_themeControls, &ThemeControls::setCover);
        connect(m_spotify, &SpotifyClient::loggedOut, m_themeControls, &ThemeControls::clearCover);

        // Vereiste 50: 50.useful usage of threads
        // De FFT-analyse draait in een eigen thread, zodat het rekenwerk (~94 FFT's per seconde) de
        // GUI-thread niet belast en de knoppen en de animatie vlot blijven. Omdat m_analyzer in
        // m_analysisThread leeft, zet Qt samplesReady en bandsReady automatisch in de wachtrij van de
        // ontvangende thread. Beide threads raken zo nooit tegelijk dezelfde data aan (geen mutex
        // nodig).
        m_analyzer->moveToThread(&m_analysisThread);
        m_analysisThread.start();
    }

    MainWindow::~MainWindow()
    {
        m_capture->stop();  // eerst de bron stoppen, dan pas de verwerking
        m_analysisThread.quit();
        m_analysisThread.wait();

        // Vereiste 42: 42.dynamic memory removing (delete or kill children)
        // m_analyzer heeft geen parent, want een QObject met een parent kan niet naar een andere
        // thread verhuizen. Qt ruimt het dus niet op en dat moet hier met delete. Dat is pas veilig
        // na wait(): dan is de thread gestopt en gebruikt niemand het object nog.
        delete m_analyzer;
    }

    void MainWindow::closeEvent(QCloseEvent *event)
    {
        saveSettings();
        QMainWindow::closeEvent(event);
    }

    void MainWindow::loadSettings()
    {
        // Vereiste 48: 48.useful exception handling
        // AppSettings::load() gooit een exception als het bestand niet gelezen kan worden (bv. omdat een
        // ander programma het vergrendelt). Zonder catch zou WaveLab dan niet opstarten. Hier vangen we
        // de fout op, gebruiken we de standaardwaarden en krijgt de gebruiker een melding. Het bestand
        // zelf kan nog in orde zijn, dus saveSettings() overschrijft het dan niet.
        try {
            std::vector<std::string> problems;
            m_settings = AppSettings::load(settingsFile(), &problems);
            for (const std::string &problem : problems)
                qWarning() << problem.c_str();
            if (!problems.empty())
                statusBar()->showMessage("Een deel van de instellingen was ongeldig en is overgeslagen.",
                                         10000);
        } catch (const std::exception &error) {
            m_settingsReadable = false;
            qWarning() << error.what();
            statusBar()->showMessage("Instellingen niet leesbaar. Wijzigingen worden nu niet bewaard.",
                                     10000);
        }
        resize(m_settings.windowWidth(), m_settings.windowHeight());
        // Bestaat het bewaarde effect niet meer, dan blijft het eerste effect geselecteerd
        // Vereiste 38: 38.at least 4 useful const references for variables
        // effectName is een andere naam voor de string in m_settings: geen kopie, en per ongeluk
        // wijzigen kan niet. De andere: 'colors' in BarsEffect.cpp en RadialEffect.cpp (het gedeelde
        // kleurenschema), 'creator' in EffectFactory.cpp (kopieert geen std::function) en 'error' in de
        // catch-blokken van dit bestand (een kopie zou het echte type van de exception verliezen).
        const std::string &effectName = m_settings.effectName();
        const int index = m_effectBox->findText(QString::fromStdString(effectName));
        if (index >= 0)
            m_effectBox->setCurrentIndex(index);
        m_themeControls->restore(m_settings);
    }

    void MainWindow::saveSettings()
    {
        if (!m_settingsReadable)
            return;
        try {
            const QSize size = isMaximized() ? normalGeometry().size() : this->size();
            // Eerst op een kopie: gaat er iets mis, dan blijft m_settings ongewijzigd
            AppSettings updated(m_settings);
            updated.setEffectName(m_effectBox->currentText().toStdString());
            updated.setWindowSize(size.width(), size.height());
            m_themeControls->store(updated);
            updated.save(settingsFile());
            m_settings = updated;
        } catch (const std::exception &error) {
            // Niet kunnen opslaan mag het afsluiten niet tegenhouden
            qWarning() << error.what();
        }
    }

    void MainWindow::toggleCapture(){

        if(m_capture->isRunning()){
            m_capture->stop();
            m_toggleButton->setText("Start capture");
            m_level = 0.0f;
            m_levelBar->setValue(0);
            // Via de wachtrij, want m_analyzer leeft in een andere thread
            QMetaObject::invokeMethod(m_analyzer, &SpectrumAnalyzer::reset);
        }
        else if (m_capture->start()) {
            const int rate = m_capture->sampleRate();
            QMetaObject::invokeMethod(m_analyzer, [analyzer = m_analyzer, rate] {
                analyzer->setSampleRate(rate);
            });
            m_toggleButton->setText("Stop capture");
        }
    }

    void MainWindow::onSamples(const QList<float> &samples){
        // De samples komen via de wachtrij van de audiothread. Na "Stop capture" kunnen er nog enkele
        // aankomen; die mogen de meter niet opnieuw omhoog zetten (ticket #4).
        if (samples.isEmpty() || !m_capture->isRunning())
            return;

        // RMS-niveau omzetten naar dB en schalen van -60..0 dB naar 0..100
        double sum = 0.0;
        for (float s : samples)
            sum += static_cast<double>(s) * s;
        const double rms = std::sqrt(sum / samples.size());
        const double db = 20.0 * std::log10(std::max(rms, 1e-6));
        const float value = static_cast<float>(std::clamp((db + 60.0) / 60.0 * 100.0, 0.0, 100.0));

        // Snel omhoog, langzaam omlaag
        m_level = std::max(value, m_level * 0.92f);
        m_levelBar->setValue(static_cast<int>(m_level));
    }

    // Vereiste 27: 27.useful proven (dynamic) polymorphism
    // m_effects.create() geeft altijd een unique_ptr<Effect> terug, maar het object erachter is een
    // BarsEffect of een RadialEffect. Welk van de twee staat pas vast als de gebruiker kiest, dus
    // tijdens het draaien. Bewijs: wissel in de combobox en dezelfde oproep m_effect->render() in
    // VisualizerWidget::paintGL() tekent iets anders.
    void MainWindow::onEffectChanged(const QString &name){
        if (auto effect = m_effects.create(name))
            m_visualizer->setEffect(std::move(effect));
    }

    void MainWindow::applyTheme(const Theme &theme)
    {
        // Ook de titelbalk van Windows volgt: donker of licht
        QGuiApplication::styleHints()->setColorScheme(
            isDark(theme.background) ? Qt::ColorScheme::Dark : Qt::ColorScheme::Light);
        QApplication::setPalette(makePalette(theme));
        m_visualizer->setTheme(theme);
    }

    void MainWindow::onPlaybackChanged(const PlaybackState &state)
    {
        if (state.track.coverUrl().isEmpty())
            m_themeControls->clearCover();
    }

    void MainWindow::connectSpotify()
    {
        // Altijd vragen, met de vorige waarde ingevuld: zo kan je een foute Client ID verbeteren
        bool accepted = false;
        const QString clientId =
            QInputDialog::getText(this, "Verbind met Spotify",
                                  "Client ID van je Spotify-app (zie README):", QLineEdit::Normal,
                                  QString::fromStdString(m_settings.spotifyClientId()), &accepted)
                .trimmed();
        if (!accepted || clientId.isEmpty())
            return;

        m_settings.setSpotifyClientId(clientId.toStdString());
        m_spotify->login(clientId);
        m_nowPlaying->showConnecting();
    }

    void MainWindow::onCaptureError(const QString &message){
        QMessageBox::warning(this, "WaveLab", message);
    }

}