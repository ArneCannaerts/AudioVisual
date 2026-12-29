#pragma once
#include <QWidget>
#include <optional>
#include <string>
#include <vector>
#include "theme/Theme.h"

class QCheckBox;
class QComboBox;
class QImage;
class QPushButton;

namespace wavelab {

    class AppSettings;

    // Rij met knoppen om een thema te kiezen, te maken of de kleuren van de cover te volgen.
    // Beslist welk thema actief is en meldt dat met themeChanged().
    class ThemeControls : public QWidget
    {
        Q_OBJECT
    public:
        explicit ThemeControls(QWidget *parent = nullptr);

        // Vereiste 39: 39.at least 4 useful const references for functions
        // restore(), setCover(), activate() en fillBox() krijgen hun parameter als const referentie:
        // er wordt niets gekopieerd en de functie kan het origineel niet wijzigen. Ook activeTheme()
        // en selectedTheme() geven een const referentie terug, zodat de oproeper het thema kan lezen
        // zonder kopie.
        void restore(const AppSettings &settings);
        void store(AppSettings &settings) const;

        const Theme &activeTheme() const;

    public slots:
        void setCover(const QImage &cover);
        void clearCover();  // er speelt niets meer: terug naar het gekozen thema

    signals:
        void themeChanged(const wavelab::Theme &theme);
        void customThemesChanged();

    private:
        void editTheme();
        void removeTheme();
        void fillBox(const std::string &selectedName);
        void refresh();
        void activate(const Theme &theme);
        const Theme &selectedTheme() const;
        bool isCustomSelected() const;
        std::string unusedName() const;

        QComboBox *m_box;
        QPushButton *m_removeButton;
        QCheckBox *m_followCover;
        std::vector<Theme> m_customThemes;
        std::optional<Theme> m_coverTheme;  // leeg zolang er geen cover is
        Theme m_active;
    };

}
