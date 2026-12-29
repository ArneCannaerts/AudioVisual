#include "ui/VisualizerWidget.h"

namespace wavelab {

    VisualizerWidget::VisualizerWidget(QWidget *parent)
        : QOpenGLWidget(parent)
    {
    }

    VisualizerWidget::~VisualizerWidget()
    {
        // OpenGL-resources van het effect moeten opgeruimd worden terwijl de context actief is
        makeCurrent();
        m_effect.reset();
        doneCurrent();
    }

    void VisualizerWidget::setEffect(std::unique_ptr<Effect> effect)
    {
        makeCurrent();
        m_effect = std::move(effect);
        if (m_effect)
            m_effect->setTheme(m_theme);
        // Bestaat de context al, initialiseer dan meteen; anders gebeurt dat in initializeGL()
        if (m_glReady && m_effect) {
            m_effect->initialize();
            m_effect->resize(width(), height());
        }
        doneCurrent();
        update();
    }

    void VisualizerWidget::setTheme(const Theme &theme)
    {
        m_theme = theme;
        if (m_effect)
            m_effect->setTheme(theme);
        update();
    }

    void VisualizerWidget::setBands(const QList<float> &bands)
    {
        m_bands = bands;
        update();
    }

    void VisualizerWidget::initializeGL()
    {
        initializeOpenGLFunctions();
        m_glReady = true;
        if (m_effect)
            m_effect->initialize();
    }

    void VisualizerWidget::resizeGL(int w, int h)
    {
        glViewport(0, 0, w, h);
        if (m_effect)
            m_effect->resize(w, h);
    }

    void VisualizerWidget::paintGL()
    {
        const Color &background = m_theme.background;
        glClearColor(background.red() / 255.0f, background.green() / 255.0f,
                     background.blue() / 255.0f, 1.0f);
        glClear(GL_COLOR_BUFFER_BIT);
        // Vereiste 5: 5.useful and correct polymorphism (explain why)
        // m_effect is een unique_ptr<Effect>; welk effect erachter zit (BarsEffect of RadialEffect)
        // kiest de gebruiker tijdens het draaien in de combobox. Door de virtuele functie render()
        // tekent deze ene regel altijd het juiste effect, zonder if/switch op het type. Een nieuw
        // effect toevoegen vraagt daardoor geen enkele aanpassing in VisualizerWidget.
        if (m_effect)
            m_effect->render(m_bands);
    }
}
