#pragma once
#include <QMainWindow>
#include <QList>
#include <QThread>
#include "effects/EffectFactory.h"
#include "settings/AppSettings.h"
#include "spotify/PlaybackState.h"

class QCloseEvent;
class QComboBox;
class QProgressBar;
class QPushButton;

// Vereiste 36: 36.everything in one or more self-made useful namespace(s)
// Alle eigen klassen en functies staan in de namespace wavelab, ook de unit tests; enkel main() moet er
// van C++ buiten blijven. Algemene namen zoals Color, Track en Theme kunnen zo niet botsen met Qt,
// miniaudio of Windows. Hulpfuncties voor één bestand staan in een anonieme namespace.
namespace wavelab {

    class VisualizerWidget;
    class AudioCapture;
    class SpectrumAnalyzer;
    class NowPlayingWidget;
    class ThemeControls;
    class SpotifyClient;

    class MainWindow : public QMainWindow
    {
        Q_OBJECT
    public:
        explicit MainWindow(QWidget *parent = nullptr);
        ~MainWindow() override;

    protected:
        void closeEvent(QCloseEvent *event) override;

    private slots:
        void toggleCapture();
        void onSamples(const QList<float> &samples);
        void onCaptureError(const QString &message);
        void onEffectChanged(const QString &name);
        void connectSpotify();
        void applyTheme(const wavelab::Theme &theme);
        void onPlaybackChanged(const wavelab::PlaybackState &state);

    private:
        void loadSettings();
        void saveSettings();

        // Vereiste 6: 6.useful and correct object composition (explain why)
        // MainWindow is opgebouwd uit de onderdelen van de app: een audiobron (m_capture), de
        // FFT-analyse (m_analyzer), het OpenGL-scherm (m_visualizer), de effectfabriek (m_effects)
        // en de koppeling met Spotify (m_spotify, getoond door m_nowPlaying).
        // MainWindow maakt ze aan in zijn constructor en bezit ze: m_visualizer, m_capture, m_spotify
        // en m_nowPlaying krijgen 'this' als parent en worden door Qt verwijderd, m_analyzer draait in
        // een eigen thread en wordt in de destructor verwijderd, m_effects is een gewone member.
        // Elk onderdeel doet één taak; MainWindow verbindt ze enkel met signals/slots.
        VisualizerWidget *m_visualizer;
        AudioCapture *m_capture;
        SpectrumAnalyzer *m_analyzer;
        SpotifyClient *m_spotify;
        NowPlayingWidget *m_nowPlaying;
        ThemeControls *m_themeControls;
        QProgressBar *m_levelBar;
        QPushButton *m_toggleButton;
        QComboBox *m_effectBox;
        EffectFactory m_effects;
        AppSettings m_settings;
        bool m_settingsReadable = true;  // false: het bestand met rust laten
        QThread m_analysisThread;
        float m_level = 0.0f;
    };

}