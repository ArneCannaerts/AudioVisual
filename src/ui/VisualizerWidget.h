#pragma once
#include <QOpenGLWidget>
#include <QOpenGLFunctions>
#include <QList>
#include <memory>
#include "effects/Effect.h"

namespace wavelab {

    // Vereiste 51: 51.useful Qt class (self made)
    // VisualizerWidget is een eigen widget op basis van QOpenGLWidget. Hij beheert het actieve effect
    // en overschrijft initializeGL(), resizeGL() en paintGL() om het te tekenen. Andere eigen
    // Qt-klassen zijn NowPlayingWidget, ThemeControls, ThemeDialog, SpectrumAnalyzer en
    // SpotifyClient.
    class VisualizerWidget : public QOpenGLWidget, protected QOpenGLFunctions
    {
        Q_OBJECT
    public:
        explicit VisualizerWidget(QWidget *parent = nullptr);
        ~VisualizerWidget() override;
        void setEffect(std::unique_ptr<Effect> effect);
        void setTheme(const Theme &theme);

    public slots:
        void setBands(const QList<float> &bands);

    protected:
        void initializeGL() override;
        void resizeGL(int w, int h) override;
        void paintGL() override;

    private:
        // Vereiste 40: 40.2 useful and correct smart pointers
        // m_effect is de enige eigenaar van het actieve effect: kiest de gebruiker een ander, dan
        // verwijdert unique_ptr het oude vanzelf. De tweede is m_device in LoopbackCapture.h, die het
        // miniaudio-apparaat ook vrijgeeft als start() halverwege mislukt.
        std::unique_ptr<Effect> m_effect;
        Theme m_theme = Theme::presets().front();
        QList<float> m_bands;
        bool m_glReady = false;
    };

}
